/** @file test_sdl_app_calendar.c @brief Public Picker factory, atomic framework and design. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_date.h>
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with the line number and SDL diagnostics.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "SDL Picker: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks all factory failures and the commit frame/geometry preservation of the neighboring Label.
 * @param app A non-null, live application on its UI thread.
 * @param factory A borrowed factory of one of the three types of picker, not NULL.
 * @return Returns nothing; the incomplete host and its ID are not published on failure.
 */
static void factory_cases(tkui_app *app, tkui_widget *(*factory)(tkui_widget *))
{
    tkui_window *window = tkui_window_create_utf8(app, "Picker factory", 360, 400);
    tkui_widget *label = tkui_label_utf8(window, "Neighbour AgЙру");
    tkui_label_view *previous_view;
    tkui_core_rect previous_bounds;
    tkui_widget_id id;
    size_t baseline, attempt;
    int success = 0;
    CHECK(window && label);
    if (!window || !label)
    {
        tkui_window_destroy(window);
        return;
    }
    previous_view = label->label->view;
    previous_bounds = label->state.layout_bounds;
    id = app->state.last_widget_id;
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 20000; ++attempt)
    {
        tkui_widget *node;
        tkui_test_fail_allocations_after(attempt);
        node = factory(window);
        tkui_test_reset_allocations();
        if (node)
        {
            CHECK(node->picker && node->picker->view && !node->picker->pending);
            CHECK(node->state.id == id + 1 && app->state.last_widget_id == id + 1);
            CHECK(tkui_core_date_valid(node->state.calendar.date));
            CHECK(node->state.calendar.date.year == node->state.calendar.year);
            CHECK(node->state.calendar.date.month == node->state.calendar.month);
            CHECK(!node->state.datetime.has_value);
            CHECK(node->state.datetime.minute_increment == 1);
            CHECK(node->state.datetime.clock == TKUI_CLOCK_12_HOUR);
            CHECK(node->state.datetime.date_fields == TKUI_DATE_FIELD_ALL);
            CHECK(
                node->state.calendar.minimum.year ==
                (node->state.kind == TKUI_DATE_PICKER ? node->state.calendar.date.year - 100 : 1));
            CHECK(node->state.focus_policy == TKUI_FOCUS_STRONG);
            success = 1;
            break;
        }
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        CHECK(app->state.last_widget_id == id && tkui_test_live_allocations() == baseline);
        CHECK(tkui_window_root(window)->state.first_child == label && !label->state.next);
        CHECK(label->label->view == previous_view && !label->label->pending_view);
        CHECK(!memcmp(&label->state.layout_bounds, &previous_bounds, sizeof(previous_bounds)));
    }
    CHECK(success);
    tkui_window_destroy(window);
}

/**
 * @brief Checks all style/alignment change failures and publishing in the update package.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; previous frames, properties, and adjacent geometry are preserved.
 */
static void appearance_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Picker appearance", 360, 400);
    tkui_widget *node = tkui_date_picker(window);
    tkui_widget *label = tkui_label_utf8(window, "Neighbour caption");
    tkui_style original, replacement = { 0 };
    int operation;
    CHECK(node && label);
    if (!node || !label)
    {
        tkui_window_destroy(window);
        return;
    }
    original = node->state.style;
    replacement.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_BACKGROUND;
    replacement.font_size = 20;
    replacement.padding = 25;
    replacement.background = 0x123456;
    for (operation = 0; operation < 2; ++operation)
    {
        size_t attempt;
        int success = 0;
        for (attempt = 0; attempt < 20000; ++attempt)
        {
            tkui_sdl_picker_view *previous_view = node->picker->view;
            tkui_label_view *previous_label = label->label->view;
            tkui_core_rect bounds = node->state.layout_bounds,
                           neighbour = label->state.layout_bounds;
            tkui_style previous_style = node->state.style;
            tkui_text_align previous_alignment = node->state.text_align;
            size_t baseline = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = operation ? tkui_set_text_align(node, TKUI_TEXT_RIGHT)
                               : tkui_set_style(node, &replacement);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(node->picker->view == previous_view && !node->picker->pending);
            CHECK(label->label->view == previous_label && !label->label->pending_view);
            CHECK(!memcmp(&node->state.style, &previous_style, sizeof(previous_style)));
            CHECK(node->state.text_align == previous_alignment);
            CHECK(!memcmp(&node->state.layout_bounds, &bounds, sizeof(bounds)));
            CHECK(!memcmp(&label->state.layout_bounds, &neighbour, sizeof(neighbour)));
            CHECK(tkui_test_live_allocations() == baseline);
        }
        CHECK(success);
    }
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_set_style(node, &original) == TKUI_OK);
    CHECK(tkui_set_text_align(node, TKUI_TEXT_CENTER) == TKUI_OK);
    CHECK(window->state.layout_pending);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(!node->picker->pending && !node->picker->staged);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the common CPU frame, partial redrawing, disable and hide public picker.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; draw does not allocate memory, glyph checks of the general snapshot are not duplicated.
 */
static void rendering_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Picker rendering", 360, 400);
    tkui_widget *node = tkui_date_picker(window);
    tkui_raster_surface surface = { 0 };
    uint32_t *pixels = (uint32_t *)malloc(2 * 360 * 400 * sizeof(*pixels));
    int index;
    CHECK(node && pixels);
    if (node && pixels)
    {
        for (index = 0; index < 2 * 360 * 400; ++index)
        {
            pixels[index] = 0xff123456u;
        }
        surface.pixels = pixels;
        surface.width = 360;
        surface.height = 400;
        surface.stride_pixels = 360;
        surface.alpha = 0xff000000u;
        surface.clip.right = 360;
        surface.clip.bottom = 400;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        surface.pixels = pixels + 360 * 400;
        surface.clip.left = 17;
        surface.clip.top = 13;
        surface.clip.right = 310;
        surface.clip.bottom = 287;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        for (index = 0; index < 360 * 400; ++index)
        {
            int x = index % 360, y = index / 360;
            int inside = x >= 17 && x < 310 && y >= 13 && y < 287;
            CHECK(pixels[360 * 400 + index] == (inside ? pixels[index] : 0xff123456u));
        }
        tkui_set_enabled(node, 0);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        surface.clip.left = 0;
        surface.clip.top = 0;
        surface.clip.right = 360;
        surface.clip.bottom = 400;
        /* Canvas cleans the dirty background before AA; the direct draw test reproduces this contract. */
        for (index = 0; index < 360 * 400; ++index)
        {
            surface.pixels[index] = 0xff123456u;
        }
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        CHECK(memcmp(pixels, pixels + 360 * 400, 360 * 400 * sizeof(*pixels)));
        tkui_set_enabled(node, 1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        for (index = 0; index < 360 * 400; ++index)
        {
            surface.pixels[index] = 0xff123456u;
        }
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK(!memcmp(pixels, pixels + 360 * 400, 360 * 400 * sizeof(*pixels)));
        CHECK(tkui_set_validation_error_utf8(node, "Ошибка") == TKUI_OK);
        for (index = 0; index < 360 * 400; ++index)
        {
            surface.pixels[index] = 0xff123456u;
        }
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        CHECK(memcmp(pixels, pixels + 360 * 400, 360 * 400 * sizeof(*pixels)));
        CHECK(tkui_set_validation_error_utf8(node, NULL) == TKUI_OK);
        tkui_set_visible(node, 0);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
    }
    free(pixels);
    tkui_window_destroy(window);
}

/**
 * @brief Performs one public operation to retrieve all training failures.
 * @param node A live field of the appropriate type with a non-NULL base value.
 * @param operation Number 0..13; the last two operations change the calendar popup settings.
 * @return The public API status; values and strings are borrowed only until returned.
 */
static tkui_status mutate(tkui_widget *node, int operation)
{
    tkui_date date = { 2025, 3, 10 }, maximum = { 2025, 4, 5 };
    tkui_time time = { 23, 57 };
    switch (operation)
    {
        case 0:
            return tkui_date_picker_set_date(node, &date);
        case 1:
            return tkui_date_picker_set_date(node, NULL);
        case 2:
            return tkui_date_picker_set_range(node, &date, &maximum);
        case 3:
            return tkui_date_picker_set_fields(node, TKUI_DATE_FIELD_MONTH | TKUI_DATE_FIELD_DAY);
        case 4:
            return tkui_time_picker_set_time(node, &time);
        case 5:
            return tkui_time_picker_set_time(node, NULL);
        case 6:
            return tkui_time_picker_set_clock_format(node, TKUI_CLOCK_24_HOUR);
        case 7:
            return tkui_time_picker_set_minute_increment(node, 7);
        case 8:
            return tkui_date_picker_set_locale_utf8(node, "en-US");
        case 9:
            return tkui_date_picker_set_locale(node, L"en-US");
        case 10:
            return tkui_picker_set_placeholder_utf8(node, "Дата AgЙру 😀");
        case 11:
            return tkui_picker_set_placeholder(node, L"Время AgЙру \U0001f600");
        case 12:
            return tkui_calendar_date_picker_set_first_day_of_week(node, 0);
        default:
            return tkui_calendar_date_picker_set_today_visible(node, 0);
    }
}

/**
 * @brief Counts the choice events that the program state change should not create.
 * @param event A borrowed snapshot of the current event, not NULL.
 * @param context Borrowing counter int before binding removal, not NULL.
 * @return Returns nothing; the model and window remain unchanged.
 */
static void count_selection(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        ++*(int *)context;
    }
}

/**
 * @brief Selects each OOM value/format/string and checks the agreed window return.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; each script deletes the window and checks for no CHANGE.
 */
static void model_cases(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 14; ++operation)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Picker state", 360, 240);
        tkui_widget *label = tkui_label_utf8(window, "Neighbour AgЙру");
        tkui_widget *node = operation >= 4 && operation <= 7 ? tkui_time_picker(window)
                            : operation >= 12                ? tkui_calendar_date_picker(window)
                                                             : tkui_date_picker(window);
        tkui_date date = { 2024, 2, 29 }, readback;
        tkui_time time = { 12, 59 }, clock;
        int success = 0, events = 0, has_value;
        size_t attempt;
        CHECK(window && label && node);
        if (!window || !label || !node)
        {
            tkui_window_destroy(window);
            continue;
        }
        if (node->state.kind == TKUI_TIME_PICKER)
        {
            CHECK(tkui_time_picker_set_time(node, &time) == TKUI_OK);
        }
        else
        {
            CHECK(tkui_date_picker_set_date(node, &date) == TKUI_OK);
        }
        if (operation == 10 || operation == 11)
        {
            CHECK(tkui_date_picker_set_date(node, NULL) == TKUI_OK);
        }
        CHECK(tkui_on_event_utf8(node, count_selection, &events, NULL) == TKUI_OK);
        for (attempt = 0; attempt < 20000; ++attempt)
        {
            tkui_calendar_state calendar = node->state.calendar;
            tkui_datetime_state datetime = node->state.datetime;
            tkui_sdl_picker_view *view = node->picker->view;
            tkui_label_view *other_view = label->label->view;
            tkui_calendar_locale *locale = node->picker->locale;
            char *name = node->picker->locale_name, *placeholder = node->picker->placeholder;
            tkui_core_rect bounds = node->state.layout_bounds, other = label->state.layout_bounds;
            size_t baseline = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = mutate(node, operation);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&calendar, &node->state.calendar, sizeof(calendar)));
            CHECK(!memcmp(&datetime, &node->state.datetime, sizeof(datetime)));
            CHECK(node->picker->view == view && !node->picker->pending);
            CHECK(label->label->view == other_view && !label->label->pending_view);
            CHECK(node->picker->locale == locale && node->picker->locale_name == name);
            CHECK(node->picker->placeholder == placeholder);
            CHECK(!memcmp(&bounds, &node->state.layout_bounds, sizeof(bounds)));
            CHECK(!memcmp(&other, &label->state.layout_bounds, sizeof(other)));
            CHECK(tkui_test_live_allocations() == baseline);
        }
        CHECK(success && !events);
        if (operation == 0 || operation == 2)
        {
            CHECK(tkui_date_picker_get_date(node, &readback, &has_value) == TKUI_OK);
            CHECK(has_value && readback.year == 2025 && readback.month == 3 && readback.day == 10);
        }
        if (operation == 1)
        {
            CHECK(tkui_date_picker_get_date(node, &readback, &has_value) == TKUI_OK);
            CHECK(!has_value && !readback.year && !readback.month && !readback.day);
            CHECK(node->state.calendar.date.year == 2024);
        }
        if (operation == 3)
        {
            CHECK(tkui_date_picker_get_fields(node) ==
                  (TKUI_DATE_FIELD_MONTH | TKUI_DATE_FIELD_DAY));
        }
        if (operation >= 4 && operation <= 7)
        {
            CHECK(tkui_time_picker_get_time(node, &clock, &has_value) == TKUI_OK);
            CHECK(has_value == (operation != 5));
            CHECK(clock.hour == (operation == 4 ? 23 : operation == 5 ? 0 : 12));
            CHECK(clock.minute == (operation == 4   ? 57
                                   : operation == 5 ? 0
                                   : operation == 7 ? 56
                                                    : 59));
            CHECK(tkui_time_picker_get_clock_format(node) ==
                  (operation == 6 ? TKUI_CLOCK_24_HOUR : TKUI_CLOCK_12_HOUR));
            CHECK(tkui_time_picker_get_minute_increment(node) == (operation == 7 ? 7 : 1));
        }
        if (operation == 8 || operation == 9)
        {
            char buffer[12] = "unchanged";
            wchar_t wide[12] = L"unchanged";
            CHECK(tkui_date_picker_get_locale_utf8(node, NULL, 0) == 6);
            CHECK(tkui_date_picker_get_locale_utf8(node, buffer, 2) == 6);
            CHECK(!strcmp(buffer, "unchanged"));
            CHECK(tkui_date_picker_get_locale(node, wide, 2) == 6 && wide[0] == L'u');
            CHECK(tkui_date_picker_get_locale_utf8(node, buffer, sizeof(buffer)) == 6);
            CHECK(!strcmp(buffer, "en-US"));
            CHECK(tkui_date_picker_set_locale_utf8(node, "\xc0\x80") == TKUI_ERROR_ARGUMENT);
            CHECK(tkui_date_picker_set_locale_utf8(node, "missing-locale") == TKUI_ERROR_ARGUMENT);
        }
        if (operation == 10 || operation == 11)
        {
            char text[128] = "unchanged";
            wchar_t wide[128] = L"unchanged";
            size_t bytes = tkui_picker_get_placeholder_utf8(node, NULL, 0);
            size_t units = tkui_picker_get_placeholder(node, NULL, 0);
            CHECK(bytes > 12 && units > 8);
            CHECK(tkui_picker_get_placeholder_utf8(node, text, 2) == bytes);
            CHECK(!strcmp(text, "unchanged"));
            CHECK(tkui_picker_get_placeholder(node, wide, 2) == units && wide[0] == L'u');
            CHECK(tkui_picker_get_placeholder_utf8(node, text, sizeof(text)) == bytes);
            CHECK(tkui_picker_get_placeholder(node, wide, 128) == units);
            CHECK(tkui_utf8_to_wide(text, NULL, 0) == units);
            CHECK(tkui_picker_set_placeholder_utf8(node, "\xc0\x80") == TKUI_ERROR_ARGUMENT);
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_picker_set_placeholder_utf8(node, text) == TKUI_OK);
            tkui_test_reset_allocations();
            CHECK(tkui_picker_set_placeholder_utf8(node, "") == TKUI_OK);
            CHECK(tkui_picker_get_placeholder_utf8(node, text, sizeof(text)) == 1 && !*text);
            CHECK(tkui_picker_set_placeholder_utf8(node, NULL) == TKUI_OK);
            CHECK(tkui_picker_get_placeholder_utf8(node, text, sizeof(text)) == 14);
            CHECK(!strcmp(text, "Select a date"));
        }
        if (operation == 12)
        {
            CHECK(tkui_calendar_date_picker_get_first_day_of_week(node) == 0);
        }
        if (operation == 13)
        {
            CHECK(!tkui_calendar_date_picker_get_today_visible(node));
        }
        /* Scalar repeats and short outputs work without memory allocation. */
        if (operation < 8 || operation >= 12)
        {
            tkui_test_fail_allocations_after(0);
            CHECK(mutate(node, operation) == TKUI_OK);
            tkui_test_reset_allocations();
        }
        CHECK(tkui_window_begin_update(window) == TKUI_OK);
        CHECK(tkui_picker_set_placeholder_utf8(node, "Пакет 😀") == TKUI_OK);
        CHECK(tkui_set_text_align(node, TKUI_TEXT_RIGHT) == TKUI_OK);
        CHECK(tkui_window_end_update(window) == TKUI_OK);
        CHECK(!node->picker->pending && !node->picker->staged && !events);
        tkui_window_destroy(window);
    }
}

/**
 * @brief Checks the public contract boundaries, alias inputs, and batch value updates.
 * @param app A non-null, live application on its UI thread.
 * @return Does not return anything; false calls save outputs and do not change the model.
 */
static void contract_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Picker contract", 360, 240);
    tkui_widget *date = tkui_date_picker(window), *time = tkui_time_picker(window);
    tkui_widget *calendar = tkui_calendar_date_picker(window);
    tkui_date leap = { 2024, 2, 29 }, minimum = { 2025, 3, 10 }, maximum = { 2025, 4, 5 };
    tkui_date readback = { 1980, 1, 2 }, low, high;
    tkui_time clock = { 23, 59 }, bad_time = { 24, 0 };
    wchar_t malformed[] = { (wchar_t)0xd800, 0 };
    int has_value = 99;
    CHECK(window && date && time && calendar);
    if (!window || !date || !time || !calendar)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_date_picker_get_date(date, &readback, &has_value) == TKUI_OK);
    CHECK(!has_value && !readback.year && !readback.month && !readback.day);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_date_picker_set_date(date, &leap) == TKUI_OK);
    CHECK(tkui_date_picker_set_date(date, &date->state.calendar.date) == TKUI_OK);
    CHECK(tkui_date_picker_set_date(date, NULL) == TKUI_OK);
    CHECK(tkui_date_picker_set_range(date, &minimum, &maximum) == TKUI_OK);
    CHECK(!date->state.datetime.has_value && date->state.calendar.date.year == 2025);
    CHECK(tkui_date_picker_set_range(
              date, &date->state.calendar.minimum, &date->state.calendar.maximum) == TKUI_OK);
    CHECK(tkui_date_picker_get_range(date, &low, &high) == TKUI_OK);
    CHECK(!memcmp(&low, &minimum, sizeof(low)) && !memcmp(&high, &maximum, sizeof(high)));
    CHECK(tkui_date_picker_set_date(date, &leap) == TKUI_OK);
    CHECK(tkui_date_picker_get_date(date, &readback, &has_value) == TKUI_OK);
    CHECK(has_value && !memcmp(&readback, &minimum, sizeof(readback)));
    CHECK(tkui_date_picker_set_range(date, NULL, NULL) == TKUI_OK);
    CHECK(tkui_date_picker_get_range(date, &low, &high) == TKUI_OK);
    CHECK(low.year == 1 && high.year == 9999);
    CHECK(tkui_time_picker_set_time(time, &clock) == TKUI_OK);
    CHECK(tkui_time_picker_set_minute_increment(time, 59) == TKUI_OK);
    CHECK(tkui_time_picker_set_time(time, &time->state.datetime.time) == TKUI_OK);
    CHECK(tkui_time_picker_set_time(time, NULL) == TKUI_OK);
    CHECK(tkui_time_picker_set_minute_increment(time, 7) == TKUI_OK);
    CHECK(!time->state.datetime.has_value && time->state.datetime.time.minute == 56);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(tkui_date_picker_set_date(time, &leap) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_set_time(date, &clock) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_set_fields(calendar, TKUI_DATE_FIELD_ALL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_calendar_date_picker_set_today_visible(date, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_calendar_date_picker_set_first_day_of_week(calendar, 7) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_set_clock_format(time, (tkui_clock_format)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_set_minute_increment(time, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_set_minute_increment(time, 60) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_set_time(time, &bad_time) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_set_fields(date, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_set_fields(date, ~0u) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_set_range(date, &maximum, &minimum) == TKUI_ERROR_ARGUMENT);
    leap.month = 13;
    CHECK(tkui_date_picker_set_date(date, &leap) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_get_date(date, NULL, &has_value) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_get_date(date, &readback, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_get_range(date, NULL, &high) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_get_range(date, &low, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_get_time(time, NULL, &has_value) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_time_picker_get_time(time, &clock, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_picker_set_placeholder(date, malformed) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_set_locale(date, malformed) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_date_picker_set_locale_utf8(time, "en-US") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_picker_set_placeholder_utf8(NULL, "text") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_picker_get_placeholder_utf8(time, NULL, 0) == 14);
    CHECK(tkui_date_picker_set_locale_utf8(calendar, "en-US") == TKUI_OK);
    CHECK(tkui_date_picker_set_locale_utf8(calendar, NULL) == TKUI_OK);
    CHECK(tkui_date_picker_get_locale_utf8(calendar, NULL, 0) == 1);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the factories and transactions of closed fields, then the balance of own resources.
 * @return Zero for success, one for violations; the application is destroyed before leak testing.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factory_cases(app, tkui_date_picker);
        factory_cases(app, tkui_calendar_date_picker);
        factory_cases(app, tkui_time_picker);
        appearance_cases(app);
        rendering_cases(app);
        model_cases(app);
        contract_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
