/** @file test_sdl_datetime_panel.c @brief Working SDL DatePicker/TimePicker popup and nested lists. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_datetime_panel.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations that is independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a failure with a diagnostic of the current SDL state.
 * @param valid A non-zero value indicates a successful verification.
 * @param line The number of the row to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime panel %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression exactly once also in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Prepares fixed working date/time with a small range of years.
 * @param theme Mandatory output of light theme.
 * @param style Mandatory style output without redefinitions.
 * @param widget Required exit of DatePicker/TimePicker general settings.
 * @param kind The type of DATE_PICKER or TIME_PICKER to check.
 * @param path The borrowed path of the fixed font, not NULL.
 * @return Parameters borrow the caller outputs before the panel is created.
 */
static tkui_sdl_datetime_panel_options options(tkui_theme *theme,
                                               tkui_style *style,
                                               tkui_widget_state *widget,
                                               tkui_widget_kind kind,
                                               const char *path)
{
    tkui_sdl_datetime_panel_options result = { 0 };
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    tkui_widget_state_init(widget, NULL, NULL, kind, 1);
    widget->calendar.minimum = (tkui_date){ 2023, 1, 1 };
    widget->calendar.maximum = (tkui_date){ 2025, 12, 31 };
    result.theme = theme;
    result.style = style;
    result.calendar = &widget->calendar;
    result.datetime = &widget->datetime;
    result.kind = kind;
    result.date = (tkui_date){ 2024, 2, 29 };
    result.time = (tkui_time){ 23, 59 };
    result.path = path;
    result.animate = 1;
    return result;
}

/**
 * @brief Deliver the key to the main or nested toolbar.
 * @param panel Live displayed UI thread panel, not NULL.
 * @param code SDL special key or space.
 * @param modifiers Shift/Control/Alt/Super flags.
 * @param repeat Sign autorepeat keys.
 * @return The ACCEPT/CANCEL command is either zero; errors are counted in failures.
 */
static unsigned key(tkui_sdl_datetime_panel *panel, uint32_t code, unsigned modifiers, int repeat)
{
    tkui_sdl_event event = { 0 };
    unsigned actions = 99;
    event.window = panel->combo ? panel->combo->native : panel->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = code;
    event.modifiers = modifiers;
    event.repeat = repeat;
    CHECK(tkui_sdl_datetime_panel_handle(panel, &event, &actions) == TKUI_OK);
    return actions;
}

/**
 * @brief Deliver a pointer event to the center of the same area that the renderer uses.
 * @param panel Live displayed UI thread panel, not NULL.
 * @param target Visible part or button 0..4.
 * @param type POINTER_MOVE/DOWN/UP.
 * @return The ACCEPT/CANCEL command is either zero; errors are counted in failures.
 */
static unsigned pointer(tkui_sdl_datetime_panel *panel, int target, tkui_sdl_event_type type)
{
    tkui_sdl_event event = { 0 };
    tkui_core_rect rect;
    unsigned actions = 99;
    CHECK(tkui_sdl_datetime_view_rect(panel->view, target, &rect));
    event.window = panel->native;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = (float)((rect.left + rect.right) * 0.5 * panel->size.width / panel->size.pixel_width);
    event.y =
        (float)((rect.top + rect.bottom) * 0.5 * panel->size.height / panel->size.pixel_height);
    CHECK(tkui_sdl_datetime_panel_handle(panel, &event, &actions) == TKUI_OK);
    return actions;
}

/**
 * @brief Checks independent date, nested selection, clamp, focus and panel completion.
 * @param owner Live displayed UI thread window, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; each popup is released to owner.
 */
static void date_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_datetime_panel_options config =
        options(&theme, &style, &widget, TKUI_DATE_PICKER, path);
    tkui_sdl_datetime_panel *panel = NULL;
    tkui_calendar_state saved = widget.calendar;
    size_t baseline = tkui_test_live_allocations();
    int start, index;
    CHECK(tkui_sdl_datetime_panel_create(owner, 10, 20, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_window_destroy(owner) == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_datetime_panel_show(panel) == TKUI_OK);
    memset(&theme, 0, sizeof(theme));
    memset(&style, 0, sizeof(style));
    memset(&widget, 0, sizeof(widget));
    CHECK(!memcmp(&panel->calendar, &saved, sizeof(saved)));
    CHECK(panel->path != path && !strcmp(panel->path, path));
    CHECK(panel->lists->date.day == 29 && panel->lists->date.year == 2024);
    start = panel->focus;
    for (index = 0; index < panel->lists->count + 2; ++index)
    {
        CHECK(!key(panel, TKUI_SDL_KEY_TAB, 0, 0));
    }
    CHECK(panel->focus == start);
    CHECK(!key(panel, TKUI_SDL_KEY_TAB, TKUI_SDL_MOD_SHIFT, 0) && panel->focus == 4);
    CHECK(!key(panel, TKUI_SDL_KEY_TAB, 0, 0) && panel->focus == start);
    CHECK(!key(panel, TKUI_SDL_KEY_ENTER, 0, 1));
    CHECK(!key(panel, TKUI_SDL_KEY_ENTER, TKUI_SDL_MOD_CONTROL, 0));
    panel->focus = 0;
    CHECK(!key(panel, TKUI_SDL_KEY_F4, 0, 0) && panel->combo);
    CHECK(tkui_sdl_window_destroy(panel->native) == TKUI_SDL_BUSY);
    CHECK(!key(panel, TKUI_SDL_KEY_HOME, 0, 0));
    CHECK(!key(panel, TKUI_SDL_KEY_ENTER, 0, 1) && panel->combo);
    CHECK(!key(panel, TKUI_SDL_KEY_ENTER, 0, 0) && !panel->combo);
    CHECK(panel->lists->date.year == 2023 && panel->lists->date.month == 2 &&
          panel->lists->date.day == 28);
    CHECK(panel->calendar.date.year == saved.date.year &&
          panel->calendar.date.month == saved.date.month &&
          panel->calendar.date.day == saved.date.day);
    CHECK(!pointer(panel, 1, TKUI_SDL_EVENT_POINTER_DOWN));
    CHECK(!pointer(panel, 1, TKUI_SDL_EVENT_POINTER_UP) && panel->combo);
    CHECK(!key(panel, TKUI_SDL_KEY_END, 0, 0));
    CHECK(!key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0) && !panel->combo);
    CHECK(panel->lists->date.month == 2);
    CHECK(!pointer(panel, 3, TKUI_SDL_EVENT_POINTER_DOWN));
    CHECK(!pointer(panel, 4, TKUI_SDL_EVENT_POINTER_UP));
    CHECK(!panel->captured && panel->pressed == -1);
    CHECK(!pointer(panel, 3, TKUI_SDL_EVENT_POINTER_DOWN));
    CHECK(pointer(panel, 3, TKUI_SDL_EVENT_POINTER_UP) == TKUI_DATETIME_PANEL_ACCEPT);
    CHECK(tkui_sdl_datetime_panel_destroy(panel) == TKUI_OK);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Tests the midnight/noon transition and minute steps through the general working model.
 * @param owner Live displayed UI thread window, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; the hidden period of the 24-hour format is not available for selection.
 */
static void time_cases(tkui_sdl_window *owner, const char *path)
{
    static const int increments[] = { 1, 7, 59 };
    int format, increment;
    for (format = TKUI_CLOCK_12_HOUR; format <= TKUI_CLOCK_24_HOUR; ++format)
    {
        for (increment = 0; increment < 3; ++increment)
        {
            tkui_theme theme;
            tkui_style style;
            tkui_widget_state widget;
            tkui_sdl_datetime_panel *panel = NULL;
            tkui_sdl_datetime_panel_options config =
                options(&theme, &style, &widget, TKUI_TIME_PICKER, path);
            widget.datetime.clock = (tkui_clock_format)format;
            widget.datetime.minute_increment = increments[increment];
            CHECK(tkui_sdl_datetime_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
            if (!panel)
            {
                continue;
            }
            CHECK(tkui_sdl_datetime_panel_show(panel) == TKUI_OK);
            CHECK(panel->lists->time.hour == 23);
            CHECK(panel->lists->time.minute == 59 - 59 % increments[increment]);
            if (format == TKUI_CLOCK_12_HOUR)
            {
                CHECK(tkui_sdl_datetime_panel_select(panel, 0, 11) == TKUI_OK);
                CHECK(panel->lists->time.hour == 12);
                CHECK(tkui_sdl_datetime_panel_select(panel, 2, 0) == TKUI_OK);
                CHECK(panel->lists->time.hour == 0);
            }
            else
            {
                CHECK(tkui_sdl_datetime_panel_select(panel, 2, 0) == TKUI_ERROR_ARGUMENT);
                CHECK(tkui_sdl_datetime_panel_select(panel, 0, 0) == TKUI_OK);
                CHECK(panel->lists->time.hour == 0);
            }
            CHECK(tkui_sdl_datetime_panel_select(panel, 1, 0) == TKUI_OK);
            CHECK(!panel->lists->time.minute);
            CHECK(key(panel, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_DATETIME_PANEL_ACCEPT);
            CHECK(tkui_sdl_datetime_panel_destroy(panel) == TKUI_OK);
        }
    }
}

/**
 * @brief Checks the visible field mask, instant focus and transition time without idle allocations.
 * @param owner Live displayed UI thread window, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; HC/reduced motion and canceled panel leave no timeouts.
 */
static void motion_cases(tkui_sdl_window *owner, const char *path)
{
    int variant;
    for (variant = 0; variant < 3; ++variant)
    {
        tkui_theme theme;
        tkui_style style;
        tkui_widget_state widget;
        tkui_sdl_datetime_panel *panel = NULL;
        tkui_sdl_datetime_panel_options config =
            options(&theme, &style, &widget, TKUI_DATE_PICKER, path);
        uint64_t deadline = UINT64_MAX;
        int first;
        config.high_contrast = variant == 1;
        config.animate = variant != 2;
        widget.datetime.date_fields = TKUI_DATE_FIELD_YEAR;
        CHECK(tkui_sdl_datetime_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
        if (!panel)
        {
            continue;
        }
        CHECK(tkui_sdl_datetime_panel_show(panel) == TKUI_OK);
        CHECK(panel->lists->count == 1 && panel->focus == 0);
        CHECK(tkui_sdl_datetime_panel_select(panel, 1, 0) == TKUI_ERROR_ARGUMENT);
        CHECK(!key(panel, TKUI_SDL_KEY_TAB, 0, 0) && panel->focus == 3);
        CHECK(!key(panel, TKUI_SDL_KEY_TAB, 0, 0) && panel->focus == 4);
        CHECK(!key(panel, TKUI_SDL_KEY_TAB, 0, 0) && panel->focus == 0);
        CHECK(tkui_sdl_datetime_panel_frame(panel, 100, &deadline) == TKUI_OK);
        CHECK(deadline == UINT64_MAX);
        first = panel->lists->selected[0];
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_datetime_panel_select(panel, 0, first) == TKUI_OK);
        panel->hovered = 0;
        CHECK(tkui_sdl_datetime_panel_frame(panel, 110, &deadline) == TKUI_OK);
        CHECK((deadline != UINT64_MAX) == !variant);
        panel->pressed = 0;
        deadline = UINT64_MAX;
        CHECK(tkui_sdl_datetime_panel_frame(panel, 150, &deadline) == TKUI_OK);
        CHECK((deadline != UINT64_MAX) == !variant);
        panel->hovered = panel->pressed = -1;
        CHECK(tkui_sdl_datetime_panel_frame(panel, 170, NULL) == TKUI_OK);
        deadline = UINT64_MAX;
        CHECK(tkui_sdl_datetime_panel_frame(panel, 400, &deadline) == TKUI_OK);
        CHECK(deadline == UINT64_MAX && !panel->motion_active);
        tkui_test_reset_allocations();
        panel->hovered = 0;
        CHECK(tkui_sdl_datetime_panel_frame(panel, 410, NULL) == TKUI_OK);
        CHECK(key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_DATETIME_PANEL_CANCEL);
        deadline = UINT64_MAX;
        CHECK(tkui_sdl_datetime_panel_frame(panel, 415, &deadline) == TKUI_OK);
        CHECK(deadline == UINT64_MAX && !panel->motion_active);
        CHECK(tkui_sdl_datetime_panel_destroy(panel) == TKUI_OK);
    }
}

/**
 * @brief Recalls each custom failure to create and replace dependent working lists.
 * @param owner Live displayed UI thread window, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; lists, frame, and block balance are preserved on failure.
 */
static void allocation_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_datetime_panel *panel = NULL;
    tkui_sdl_datetime_panel_options config =
        options(&theme, &style, &widget, TKUI_DATE_PICKER, path);
    size_t baseline = tkui_test_live_allocations();
    int index;
    for (index = 0; index < 4096; ++index)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_datetime_panel_create(owner, 0, 0, &config, &panel);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !panel);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(panel && index < 4096);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_datetime_panel_show(panel) == TKUI_OK);
    panel->focus = 0;
    CHECK(!key(panel, TKUI_SDL_KEY_F4, 0, 0) && panel->combo);
    for (index = 0; index < 4096; ++index)
    {
        tkui_sdl_datetime_lists *lists = panel->lists;
        tkui_sdl_datetime_view *view = panel->view;
        tkui_sdl_combo_panel *combo = panel->combo;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_datetime_panel_select(panel, 0, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && panel->lists == lists && panel->view == view);
        CHECK(panel->combo == combo && panel->lists->date.year == 2024);
        CHECK(panel->lists->date.day == 29 && tkui_test_live_allocations() == live);
    }
    CHECK(index < 4096 && panel->lists->date.year == 2023 && panel->lists->date.day == 28);
    CHECK(!key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0) && !panel->combo);
    CHECK(tkui_sdl_datetime_panel_select(panel, -1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_datetime_panel_select(panel, 3, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_datetime_panel_select(panel, 0, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_datetime_panel_select(panel, 0, 9999) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_datetime_panel_destroy(panel) == TKUI_OK);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks the actual resize of WM, the rebound of OOM and the selection of the visible part in the narrow panel.
 * @param owner Live displayed UI thread window, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; also retrieves the last framebuffer allocation after the text.
 */
static void resize_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_datetime_panel *panel = NULL;
    tkui_sdl_datetime_panel_options config =
        options(&theme, &style, &widget, TKUI_DATE_PICKER, path);
    int index;
    CHECK(tkui_sdl_datetime_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_datetime_panel_show(panel) == TKUI_OK);
    for (index = 0; index < 3; ++index)
    {
        tkui_sdl_size actual, previous = panel->size;
        tkui_sdl_datetime_view *view = panel->view;
        tkui_sdl_datetime_lists *lists = panel->lists;
        CHECK(tkui_sdl_window_resize(panel->native, 40 + index * 150, 32 + index * 80) ==
              TKUI_SDL_OK);
        CHECK(tkui_sdl_window_size(panel->native, &actual) == TKUI_SDL_OK);
        if (actual.pixel_width != previous.pixel_width ||
            actual.pixel_height != previous.pixel_height)
        {
            int failure;
            for (failure = 0; failure < 4096; ++failure)
            {
                tkui_status status;
                uint64_t deadline = UINT64_MAX;
                size_t live = tkui_test_live_allocations();
                tkui_test_fail_allocations_after(failure);
                status = tkui_sdl_datetime_panel_frame(panel, 100, &deadline);
                tkui_test_reset_allocations();
                if (status == TKUI_OK)
                {
                    break;
                }
                CHECK(status == TKUI_ERROR_MEMORY && panel->view == view && panel->lists == lists);
                CHECK(!memcmp(&panel->size, &previous, sizeof(previous)));
                CHECK(tkui_test_live_allocations() == live && deadline == UINT64_MAX);
            }
            CHECK(failure > 0 && failure < 4096);
        }
        CHECK(tkui_sdl_datetime_panel_frame(panel, 100, NULL) == TKUI_OK);
        CHECK(tkui_sdl_window_size(panel->native, &actual) == TKUI_SDL_OK);
        CHECK(!memcmp(&panel->size, &actual, sizeof(actual)));
        CHECK(tkui_sdl_datetime_panel_select(panel, 0, index % 2) == TKUI_OK);
    }
    CHECK(tkui_sdl_datetime_panel_destroy(panel) == TKUI_OK);
}

/**
 * @brief Triggers custom SDL popup list checks for date/time.
 * @param argc The program name and the font fixture path are required.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return Zero for success, one for violations, 2 for incorrect arguments.
 */
int main(int argc, char **argv)
{
    tkui_sdl_window *owner = NULL;
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 2;
    }
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Datetime popup", 500, 400, TKUI_SDL_WINDOW_HIDDEN, &owner) ==
          TKUI_SDL_OK);
    if (owner)
    {
        CHECK(tkui_sdl_window_show(owner, 1) == TKUI_SDL_OK);
        date_cases(owner, argv[1]);
        time_cases(owner, argv[1]);
        motion_cases(owner, argv[1]);
        allocation_cases(owner, argv[1]);
        resize_cases(owner, argv[1]);
    }
    CHECK(tkui_sdl_datetime_panel_destroy(NULL) == TKUI_OK);
    CHECK(tkui_sdl_window_destroy(owner) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
