/** @file test_sdl_app_calendar.c @brief Public Calendar factory, atomic frames and decoration. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_calendar_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_date.h>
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
        fprintf(stderr, "SDL Calendar: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks all factory failures and the commit frame/geometry preservation of the neighboring Label.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the incomplete host and its ID are not published on failure.
 */
static void factory_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Calendar factory", 360, 400);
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
        node = tkui_calendar(window);
        tkui_test_reset_allocations();
        if (node)
        {
            CHECK(node->calendar && node->calendar->view && !node->calendar->pending);
            CHECK(node->state.id == id + 1 && app->state.last_widget_id == id + 1);
            CHECK(tkui_core_date_valid(node->state.calendar.date));
            CHECK(node->state.calendar.date.year == node->state.calendar.year);
            CHECK(node->state.calendar.date.month == node->state.calendar.month);
            CHECK(node->state.calendar.minimum.year == 1 &&
                  node->state.calendar.maximum.year == 9999);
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
    tkui_window *window = tkui_window_create_utf8(app, "Calendar appearance", 360, 400);
    tkui_widget *node = tkui_calendar(window);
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
            tkui_sdl_calendar_view *previous_view = node->calendar->view;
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
            CHECK(node->calendar->view == previous_view && !node->calendar->pending);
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
    CHECK(!node->calendar->pending && !node->calendar->staged);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the common CPU frame, partial redrawing, disable and hide public Calendar.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; draw does not allocate memory, glyph checks of the general snapshot are not duplicated.
 */
static void rendering_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Calendar rendering", 360, 400);
    tkui_widget *node = tkui_calendar(window);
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
        CHECK(tkui_sdl_calendar_view_hit(node->calendar->view,
                                         node->state.layout_bounds.left + 10,
                                         node->state.layout_bounds.top + 10) ==
              TKUI_CORE_CALENDAR_NONE);
        CHECK(memcmp(pixels, pixels + 360 * 400, 360 * 400 * sizeof(*pixels)));
        tkui_set_enabled(node, 1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        for (index = 0; index < 360 * 400; ++index)
        {
            surface.pixels[index] = 0xff123456u;
        }
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK(!memcmp(pixels, pixels + 360 * 400, 360 * 400 * sizeof(*pixels)));
        tkui_set_visible(node, 0);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
    }
    free(pixels);
    tkui_window_destroy(window);
}

/**
 * @brief Performs one state change to retrieve all training failures.
 * @param node Live Calendar with base date 29.02.2024, not NULL.
 * @param operation Operation number 0..7; other values choose classic locale.
 * @return The result of the public API; the range is copied before returning.
 */
static tkui_status mutate(tkui_widget *node, int operation)
{
    tkui_date minimum = { 2025, 3, 10 }, maximum = { 2025, 4, 5 };
    switch (operation)
    {
        case 0:
            return tkui_calendar_set_date(node, minimum);
        case 1:
            return tkui_calendar_set_range(node, &minimum, &maximum);
        case 2:
            return tkui_calendar_set_displayed_month(node, 2025, 12);
        case 3:
            return tkui_calendar_set_view(node, TKUI_CALENDAR_YEARS);
        case 4:
            return tkui_calendar_set_first_day_of_week(node, 6);
        case 5:
            return tkui_calendar_set_today_visible(node, 0);
        case 6:
            return tkui_calendar_set_locale_utf8(node, "en-US");
        default:
            return tkui_calendar_set_locale(node, L"en-US");
    }
}

/**
 * @brief Counts selection events; program changes should not create them.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed int counter on test stack, not NULL.
 * @return Returns nothing; increases the counter only for CHANGE/ACTIVATE.
 */
static void count_selection(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE)
    {
        ++*(int *)context;
    }
}

/**
 * @brief Checks the atomic API model/locale and update packages on each memory failure.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; compares the model, resources, and geometry with the source.
 */
static void model_cases(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 8; ++operation)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Calendar mutations", 360, 500);
        tkui_widget *label = tkui_label_utf8(window, "Neighbour");
        tkui_widget *node = tkui_calendar(window);
        tkui_date original = { 2024, 2, 29 }, readback;
        size_t attempt;
        int success = 0, events = 0;
        CHECK(window && label && node);
        if (!window || !label || !node)
        {
            tkui_window_destroy(window);
            continue;
        }
        CHECK(tkui_calendar_set_date(node, original) == TKUI_OK);
        CHECK(tkui_on_event_utf8(node, count_selection, &events, NULL) == TKUI_OK);
        CHECK(tkui_calendar_get_date(node, &readback) == TKUI_OK);
        CHECK(!memcmp(&readback, &original, sizeof(original)));
        for (attempt = 0; attempt < 20000; ++attempt)
        {
            tkui_calendar_state previous = node->state.calendar;
            tkui_sdl_calendar_view *view = node->calendar->view;
            tkui_calendar_locale *locale = node->calendar->locale;
            char *name = node->calendar->locale_name;
            tkui_label_view *neighbour = label->label->view;
            tkui_core_rect bounds = node->state.layout_bounds, other = label->state.layout_bounds;
            uint64_t serial = node->calendar->input_serial;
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
            CHECK(!memcmp(&previous, &node->state.calendar, sizeof(previous)));
            CHECK(view == node->calendar->view && !node->calendar->pending);
            CHECK(locale == node->calendar->locale && name == node->calendar->locale_name);
            CHECK(serial == node->calendar->input_serial);
            CHECK(neighbour == label->label->view && !label->label->pending_view);
            CHECK(!memcmp(&bounds, &node->state.layout_bounds, sizeof(bounds)));
            CHECK(!memcmp(&other, &label->state.layout_bounds, sizeof(other)));
            CHECK(baseline == tkui_test_live_allocations());
        }
        CHECK(success && !events);
        if (operation == 0 || operation == 1)
        {
            CHECK(tkui_calendar_get_date(node, &readback) == TKUI_OK);
            CHECK(readback.year == 2025 && readback.month == 3 && readback.day == 10);
        }
        if (operation == 2)
        {
            CHECK(tkui_calendar_get_displayed_month(node, &readback) == TKUI_OK);
            CHECK(readback.year == 2025 && readback.month == 12 && readback.day == 1);
            CHECK(tkui_calendar_get_date(node, &readback) == TKUI_OK && readback.day == 29);
        }
        if (operation == 3)
        {
            CHECK(tkui_calendar_get_view(node) == TKUI_CALENDAR_YEARS);
        }
        if (operation == 4)
        {
            CHECK(tkui_calendar_get_first_day_of_week(node) == 6);
        }
        if (operation == 5)
        {
            CHECK(tkui_calendar_get_today_visible(node) == 0);
        }
        if (operation >= 6)
        {
            char buffer[12] = "unchanged";
            wchar_t wide[12] = L"unchanged";
            CHECK(tkui_calendar_get_locale_utf8(node, NULL, 0) == 6);
            CHECK(tkui_calendar_get_locale_utf8(node, buffer, 2) == 6);
            CHECK(!strcmp(buffer, "unchanged"));
            CHECK(tkui_calendar_get_locale(node, wide, 2) == 6 && wide[0] == L'u');
            CHECK(tkui_calendar_get_locale_utf8(node, buffer, sizeof(buffer)) == 6);
            CHECK(!strcmp(buffer, "en-US"));
            CHECK(tkui_calendar_get_locale(node, wide, 12) == 6 && wide[0] == L'e');
            CHECK(tkui_calendar_set_locale_utf8(node, "\xc0\x80") == TKUI_ERROR_ARGUMENT);
            CHECK(tkui_calendar_set_locale_utf8(node, "missing-locale") == TKUI_ERROR_ARGUMENT);
            CHECK(tkui_calendar_get_locale_utf8(node, buffer, sizeof(buffer)) == 6);
            CHECK(!strcmp(buffer, "en-US"));
        }
        CHECK(tkui_window_begin_update(window) == TKUI_OK);
        CHECK(tkui_calendar_set_range(node, NULL, NULL) == TKUI_OK);
        CHECK(tkui_calendar_set_date(node, original) == TKUI_OK);
        CHECK(tkui_calendar_set_view(node, TKUI_CALENDAR_MONTHS) == TKUI_OK);
        CHECK(tkui_calendar_set_first_day_of_week(node, 0) == TKUI_OK);
        CHECK(tkui_calendar_set_today_visible(node, 1) == TKUI_OK);
        CHECK(tkui_calendar_set_locale_utf8(node, NULL) == TKUI_OK);
        CHECK(tkui_window_end_update(window) == TKUI_OK);
        CHECK(!node->calendar->pending && !node->calendar->staged);
        CHECK(tkui_calendar_get_locale_utf8(node, NULL, 0) == 1);
        CHECK(tkui_calendar_get_first_day_of_week(node) == 0);
        CHECK(tkui_calendar_get_today_visible(node) == 1);
        CHECK(tkui_calendar_get_range(node, &readback, NULL) == TKUI_OK && readback.year == 1);
        CHECK(tkui_calendar_get_range(node, NULL, &readback) == TKUI_OK && readback.year == 9999);
        CHECK(tkui_calendar_get_range(node, NULL, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_calendar_get_date(node, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_calendar_get_displayed_month(node, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_calendar_set_view(node, (tkui_calendar_view)-1) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_calendar_set_first_day_of_week(node, 7) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_calendar_set_date(label, original) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_calendar_get_date(NULL, &readback) == TKUI_ERROR_ARGUMENT);
        CHECK(!events);
        tkui_window_destroy(window);
    }
}

/**
 * @brief Runs public Calendar checks with all own resources.
 * @return Zero for success, one for violations; the application is released until leak checked.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factory_cases(app);
        appearance_cases(app);
        rendering_cases(app);
        model_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
