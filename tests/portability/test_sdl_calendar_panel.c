/** @file test_sdl_calendar_panel.c @brief Real Calendar popup, photos, OOM and timeframes. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_calendar_panel.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <float.h>

/** @brief The violation counter is independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a violation with SDL diagnostics.
 * @param valid Nonzero on success.
 * @param line The number of the row to check.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar panel %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression exactly once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Prepares calendar settings with a fixed date and system locale.
 * @param theme Mandatory output of light theme.
 * @param style Mandatory style output without redefinitions.
 * @param widget Mandatory output of the general Calendar model.
 * @param path The borrowed path of the fixture font, not NULL.
 * @return Parameters borrow from caller outputs; they must remain alive before the panel is created.
 */
static tkui_sdl_calendar_panel_options options(tkui_theme *theme,
                                               tkui_style *style,
                                               tkui_widget_state *widget,
                                               const char *path)
{
    tkui_sdl_calendar_panel_options result = { 0 };
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    tkui_widget_state_init(widget, NULL, NULL, TKUI_CALENDAR, 1);
    widget->calendar.date = (tkui_date){ 2024, 2, 29 };
    widget->calendar.year = 2024;
    widget->calendar.month = 2;
    result.theme = theme;
    result.style = style;
    result.state = &widget->calendar;
    result.today = (tkui_date){ 2024, 2, 20 };
    result.path = path;
    result.animate = 1;
    return result;
}

/**
 * @brief Checks real windows, caller independence, levels and one-time deadlines.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; popups are destroyed by owner without saving any own blocks.
 */
static void lifecycle_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
    tkui_sdl_calendar_panel *panel = NULL;
    tkui_calendar_state saved = widget.calendar;
    uint64_t deadline;
    int view;
    size_t baseline = tkui_test_live_allocations();
    CHECK(tkui_sdl_calendar_panel_create(owner, 10, 20, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_window_destroy(owner) == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_calendar_panel_show(panel) == TKUI_OK);
    memset(&theme, 0, sizeof(theme));
    memset(&style, 0, sizeof(style));
    memset(&widget, 0, sizeof(widget));
    CHECK(!memcmp(&panel->state, &saved, sizeof(saved)));
    CHECK(panel->path != path && !strcmp(panel->path, path));
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_calendar_panel_frame(panel, 100, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    /* Already placed frames and transitions do not require new custom allocations. */
    tkui_test_fail_allocations_after(0);
    panel->hovered = TKUI_CORE_CALENDAR_HEADER;
    CHECK(tkui_sdl_calendar_panel_frame(panel, 110, &deadline) == TKUI_OK);
    CHECK(deadline == 125);
    panel->pressed = TKUI_CORE_CALENDAR_HEADER;
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_calendar_panel_frame(panel, 170, &deadline) == TKUI_OK);
    CHECK(deadline == 185);
    panel->hovered = panel->pressed = TKUI_CORE_CALENDAR_NONE;
    CHECK(tkui_sdl_calendar_panel_frame(panel, 190, NULL) == TKUI_OK);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_calendar_panel_frame(panel, 400, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !panel->motion_active);
    tkui_test_reset_allocations();
    for (view = TKUI_CALENDAR_DAYS; view <= TKUI_CALENDAR_YEARS; ++view)
    {
        tkui_calendar_state candidate = saved;
        CHECK(tkui_core_calendar_set_view(&candidate, (tkui_calendar_view)view));
        CHECK(tkui_sdl_calendar_panel_update(panel, &candidate) == TKUI_OK);
        memset(&candidate, 0, sizeof(candidate));
        CHECK(panel->state.view == (tkui_calendar_view)view);
        CHECK(tkui_sdl_calendar_panel_frame(panel, 500, NULL) == TKUI_OK);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_calendar_panel_update(panel, &panel->state) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks the recreation of the frame after the real resize popup and rebound during OOM preparation.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; geometry is checked against confirmed WM dimensions.
 */
static void resize_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
    tkui_sdl_calendar_panel *panel = NULL;
    int index;
    CHECK(tkui_sdl_calendar_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_calendar_panel_show(panel) == TKUI_OK);
    for (index = 0; index < 3; ++index)
    {
        tkui_sdl_size actual, previous = panel->size;
        tkui_sdl_calendar_view *view = panel->view;
        tkui_calendar_layout layout;
        int width, height;
        CHECK(tkui_sdl_window_resize(panel->native, 40 + index * 160, 32 + index * 180) ==
              TKUI_SDL_OK);
        CHECK(tkui_sdl_window_size(panel->native, &actual) == TKUI_SDL_OK);
        if (actual.pixel_width != previous.pixel_width ||
            actual.pixel_height != previous.pixel_height)
        {
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_sdl_calendar_panel_frame(panel, 100, NULL) == TKUI_ERROR_MEMORY);
            tkui_test_reset_allocations();
            CHECK(view == panel->view && !memcmp(&previous, &panel->size, sizeof(previous)));
        }
        CHECK(tkui_sdl_calendar_panel_frame(panel, 100, NULL) == TKUI_OK);
        CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
        CHECK(layout.bounds.right == panel->size.pixel_width);
        CHECK(layout.bounds.bottom == panel->size.pixel_height);
    }
    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
}

/**
 * @brief Checks the display of all light/dark, HC, clear style and reduced motion presets.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; glyph/partial checks of the common renderer are not duplicated here.
 */
static void appearance_cases(tkui_sdl_window *owner, const char *path)
{
    int preset, mode, variant;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            for (variant = 0; variant < 3; ++variant)
            {
                tkui_theme theme;
                tkui_style style;
                tkui_widget_state widget;
                tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
                tkui_sdl_calendar_panel *panel = NULL;
                uint64_t deadline = UINT64_MAX;
                CHECK(tkui_theme_resolve_preset(
                          &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
                config.high_contrast = variant == 1;
                config.animate = variant != 2;
                if (variant)
                {
                    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_BACKGROUND |
                                          TKUI_STYLE_TEXT | TKUI_STYLE_FONT_SIZE;
                    style.padding = 20;
                    style.font_size = 24;
                    style.background = 0x123456;
                    style.text = 0xffffff;
                }
                CHECK(tkui_sdl_calendar_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
                if (panel)
                {
                    CHECK(tkui_sdl_calendar_panel_show(panel) == TKUI_OK);
                    panel->hovered = panel->pressed = TKUI_CORE_CALENDAR_HEADER;
                    CHECK(tkui_sdl_calendar_panel_frame(panel, 100, &deadline) == TKUI_OK);
                    CHECK((deadline != UINT64_MAX) == !variant);
                    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
                }
            }
        }
    }
}

/**
 * @brief Lists all custom snapshot creation and replacement failures.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; the model/frame and block balance are preserved on each failure.
 */
static void allocation_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
    tkui_sdl_calendar_panel *panel = NULL;
    tkui_calendar_state candidate;
    size_t baseline = tkui_test_live_allocations();
    int index;
    for (index = 0; index < 4096; ++index)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_calendar_panel_create(owner, 0, 0, &config, &panel);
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
    candidate = panel->state;
    CHECK(tkui_core_calendar_set_date(&candidate, (tkui_date){ 2025, 1, 1 }));
    for (index = 0; index < 4096; ++index)
    {
        tkui_sdl_calendar_view *view = panel->view;
        tkui_calendar_state previous = panel->state;
        tkui_sdl_size size = panel->size;
        size_t blocks = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_calendar_panel_update(panel, &candidate);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && view == panel->view);
        CHECK(!memcmp(&previous, &panel->state, sizeof(previous)));
        CHECK(!memcmp(&size, &panel->size, sizeof(size)));
        CHECK(tkui_test_live_allocations() == blocks);
    }
    CHECK(index < 4096 && panel->state.date.year == 2025);
    CHECK(tkui_sdl_calendar_panel_update(panel, NULL) == TKUI_ERROR_ARGUMENT);
    candidate.month = 13;
    CHECK(tkui_sdl_calendar_panel_update(panel, &candidate) != TKUI_OK);
    CHECK(panel->state.month == 1);
    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Passes the key directly to the independent popup controller.
 * @param panel Live displayed UI thread panel, not NULL.
 * @param key SDL special key or space.
 * @param modifiers Ctrl/Shift/Alt/Super flags of the common SDL adapter.
 * @param repeat A non-zero value simulates autorepeat.
 * @return ACCEPT/CANCEL or zero; errors are recorded by the test.
 */
static unsigned key(tkui_sdl_calendar_panel *panel, uint32_t key, unsigned modifiers, int repeat)
{
    tkui_sdl_event event = { 0 };
    unsigned actions = 99;
    event.window = panel->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.modifiers = modifiers;
    event.repeat = repeat;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    return actions;
}

/**
 * @brief Passes a pointer event to the center of the physical area of the current snapshot.
 * @param panel Live UI thread panel, not NULL.
 * @param rect Borrowed non-empty physical domain, not NULL.
 * @param type POINTER_DOWN/UP/MOVE.
 * @param expected Expected status, including intended OOM.
 * @return ACCEPT/CANCEL or zero; errors are recorded by the test.
 */
static unsigned pointer(tkui_sdl_calendar_panel *panel,
                        const tkui_core_rect *rect,
                        tkui_sdl_event_type type,
                        tkui_status expected)
{
    tkui_sdl_event event = { 0 };
    unsigned actions = 99;
    event.window = panel->native;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = (float)(((double)rect->left + rect->right) * 0.5 * panel->size.width /
                      panel->size.pixel_width);
    event.y = (float)(((double)rect->top + rect->bottom) * 0.5 * panel->size.height /
                      panel->size.pixel_height);
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == expected);
    return actions;
}

/**
 * @brief Tests working navigation, accept/cancel commands and completion of pointer gestures.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; the original model of the field is always preserved.
 */
static void input_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
    tkui_calendar_state saved = widget.calendar;
    tkui_sdl_calendar_panel *panel = NULL;
    tkui_calendar_layout layout;
    tkui_core_rect cell;
    tkui_sdl_event event = { 0 };
    unsigned actions;
    int width, height;
    CHECK(tkui_sdl_calendar_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_calendar_panel_show(panel) == TKUI_OK);
    CHECK(!key(panel, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_ALT, 0));
    CHECK(panel->state.date.month == 2 && panel->state.date.day == 29);
    CHECK(!key(panel, TKUI_SDL_KEY_RIGHT, 0, 0));
    CHECK(panel->state.date.month == 3 && panel->state.date.day == 1);
    CHECK(!key(panel, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL, 0));
    CHECK(panel->state.view == TKUI_CALENDAR_MONTHS);
    CHECK(!key(panel, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL, 0));
    CHECK(panel->state.view == TKUI_CALENDAR_YEARS);
    CHECK(!key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0));
    CHECK(panel->state.view == TKUI_CALENDAR_MONTHS);
    CHECK(!key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0));
    CHECK(panel->state.view == TKUI_CALENDAR_DAYS);
    CHECK(key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_CALENDAR_PANEL_CANCEL);
    CHECK(!key(panel, TKUI_SDL_KEY_ENTER, 0, 1));
    CHECK(key(panel, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_CALENDAR_PANEL_ACCEPT);
    CHECK(key(panel, ' ', 0, 0) == TKUI_CALENDAR_PANEL_ACCEPT);
    CHECK(key(panel, TKUI_SDL_KEY_TAB, 0, 0) == TKUI_CALENDAR_PANEL_CANCEL);
    CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(!pointer(panel, &layout.next, TKUI_SDL_EVENT_POINTER_MOVE, TKUI_OK));
    CHECK(!pointer(panel, &layout.next, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK));
    CHECK(panel->state.month == 3 && panel->state.view == TKUI_CALENDAR_DAYS);
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK));
    CHECK(panel->state.view == TKUI_CALENDAR_MONTHS);
    CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
    CHECK(tkui_core_calendar_cell_rect(&layout.picker, 1, 5, &cell));
    CHECK(!pointer(panel, &cell, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(!pointer(panel, &cell, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK));
    CHECK(panel->state.view == TKUI_CALENDAR_DAYS && panel->state.month == 6);
    CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
    CHECK(tkui_core_calendar_cell_rect(&layout.grid, 0, 15, &cell));
    CHECK(!pointer(panel, &cell, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    tkui_test_fail_allocations_after(0);
    CHECK(!pointer(panel, &cell, TKUI_SDL_EVENT_POINTER_UP, TKUI_ERROR_MEMORY));
    tkui_test_reset_allocations();
    CHECK(panel->state.date.month == 3 && panel->pressed == TKUI_CORE_CALENDAR_NONE);
    CHECK(!pointer(panel, &cell, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(pointer(panel, &cell, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK) == TKUI_CALENDAR_PANEL_ACCEPT);
    CHECK(panel->state.date.month == 6 && !panel->captured);
    CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
    CHECK(!pointer(panel, &layout.today, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(pointer(panel, &layout.today, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK) ==
          TKUI_CALENDAR_PANEL_ACCEPT);
    CHECK(panel->state.date.month == 2 && panel->state.date.day == 20);
    CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    {
        tkui_calendar_state candidate = panel->state;
        CHECK(tkui_core_calendar_set_view(&candidate, TKUI_CALENDAR_MONTHS));
        CHECK(tkui_sdl_calendar_panel_update(panel, &candidate) == TKUI_OK);
        CHECK(panel->pressed == TKUI_CORE_CALENDAR_NONE && !panel->captured);
        CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK));
        CHECK(panel->state.view == TKUI_CALENDAR_MONTHS);
        CHECK(!key(panel, TKUI_SDL_KEY_ESCAPE, 0, 0));
    }
    CHECK(tkui_sdl_calendar_view_metrics(panel->view, &layout, &width, &height) == TKUI_OK);
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(tkui_sdl_calendar_panel_frame(panel, tkui_sdl_ticks(), NULL) == TKUI_OK);
    event.window = panel->native;
    event.type = TKUI_SDL_EVENT_FOCUS_LOST;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    CHECK(actions == TKUI_CALENDAR_PANEL_CANCEL && !panel->captured);
    CHECK(panel->pressed == TKUI_CORE_CALENDAR_NONE);
    {
        uint64_t deadline = UINT64_MAX;
        CHECK(tkui_sdl_calendar_panel_frame(panel, tkui_sdl_ticks(), &deadline) == TKUI_OK);
        CHECK(deadline == UINT64_MAX && !panel->motion_active);
    }
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_UP, TKUI_OK));
    CHECK(panel->state.view == TKUI_CALENDAR_DAYS);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = NAN;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_ERROR_ARGUMENT);
    CHECK(!actions);
    event.window = owner;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK && !actions);
    CHECK(!memcmp(&widget.calendar, &saved, sizeof(saved)));
    CHECK(!pointer(panel, &layout.title, TKUI_SDL_EVENT_POINTER_DOWN, TKUI_OK));
    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
}

/**
 * @brief Lists all custom failures of the working keyboard navigation.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; error does not create ACCEPT and saves model/snapshot/assets.
 */
static void input_allocation_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
    tkui_sdl_calendar_panel *panel = NULL;
    tkui_sdl_event event = { 0 };
    int index;
    CHECK(tkui_sdl_calendar_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    event.window = panel->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_RIGHT;
    for (index = 0; index < 4096; ++index)
    {
        tkui_calendar_state previous = panel->state;
        tkui_sdl_calendar_view *view = panel->view;
        size_t baseline = tkui_test_live_allocations();
        unsigned actions = 99;
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_calendar_panel_handle(panel, &event, &actions);
        tkui_test_reset_allocations();
        CHECK(!actions);
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && view == panel->view);
        CHECK(!memcmp(&previous, &panel->state, sizeof(previous)));
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(index < 4096 && panel->state.date.month == 3);
    tkui_test_fail_allocations_after(0);
    CHECK(key(panel, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_CALENDAR_PANEL_ACCEPT);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
}

/**
 * @brief Checks the fragmented popup scroll, cancel, levels and each frame training failure.
 * @param owner Live displayed owner of the UI thread, not NULL.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; the date field and ACCEPT are not changed, the own resources are released.
 */
static void wheel_cases(tkui_sdl_window *owner, const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_widget_state widget;
    tkui_sdl_calendar_panel_options config = options(&theme, &style, &widget, path);
    tkui_sdl_calendar_panel *panel = NULL;
    tkui_sdl_event event = { 0 };
    tkui_calendar_state previous;
    unsigned actions = 99;
    int index, view;
    size_t baseline = tkui_test_live_allocations();
    CHECK(tkui_sdl_calendar_panel_create(owner, 0, 0, &config, &panel) == TKUI_OK);
    if (!panel)
    {
        return;
    }
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.window = panel->native;
    event.delta_y = -0.25f;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!actions && panel->wheel_y == 0.25 && panel->state.month == 2);
    event.delta_y = -0.75f;
    previous = panel->state;
    for (index = 0; index < 4096; ++index)
    {
        tkui_sdl_calendar_view *saved = panel->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_calendar_panel_handle(panel, &event, &actions);
        tkui_test_reset_allocations();
        CHECK(!actions);
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && saved == panel->view);
        CHECK(!memcmp(&previous, &panel->state, sizeof(previous)));
        CHECK(panel->wheel_y == 0.25 && tkui_test_live_allocations() == live);
    }
    CHECK(index < 4096 && panel->state.month == 3 && !panel->wheel_y);
    CHECK(!memcmp(&previous.date, &panel->state.date, sizeof(previous.date)));
    for (view = TKUI_CALENDAR_DAYS; view <= TKUI_CALENDAR_YEARS; ++view)
    {
        tkui_calendar_state candidate = widget.calendar;
        CHECK(tkui_core_calendar_set_view(&candidate, (tkui_calendar_view)view));
        CHECK(tkui_sdl_calendar_panel_update(panel, &candidate) == TKUI_OK);
        event.delta_y = -FLT_MAX;
        CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
        CHECK(!actions && !panel->wheel_y && !tkui_core_calendar_can_browse(&panel->state, 1));
        event.delta_y = FLT_MAX;
        CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
        CHECK(!actions && !panel->wheel_y && !tkui_core_calendar_can_browse(&panel->state, -1));
    }
    previous = panel->state;
    event.delta_y = NAN;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    event.delta_y = INFINITY;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    event.delta_y = -INFINITY;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    event.delta_y = 0;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    event.window = owner;
    event.delta_y = -1;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    CHECK(!memcmp(&previous, &panel->state, sizeof(previous)) && !actions);
    CHECK(tkui_sdl_calendar_panel_update(panel, &widget.calendar) == TKUI_OK);
    event.window = panel->native;
    event.delta_y = -0.25f;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    CHECK(key(panel, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL, 0) == 0);
    CHECK(!panel->wheel_y && panel->state.view == TKUI_CALENDAR_MONTHS);
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_FOCUS_LOST;
    CHECK(tkui_sdl_calendar_panel_handle(panel, &event, &actions) == TKUI_OK);
    CHECK(actions == TKUI_CALENDAR_PANEL_CANCEL && !panel->wheel_y);
    CHECK(tkui_sdl_calendar_panel_destroy(panel) == TKUI_OK);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Launches real popup checks of input, wheels and frames with fixed font.
 * @param argc The program name and the fixture path are required.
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
    CHECK(tkui_sdl_window_create("Calendar popup", 400, 400, TKUI_SDL_WINDOW_HIDDEN, &owner) ==
          TKUI_SDL_OK);
    if (owner)
    {
        CHECK(tkui_sdl_window_show(owner, 1) == TKUI_SDL_OK);
        lifecycle_cases(owner, argv[1]);
        resize_cases(owner, argv[1]);
        appearance_cases(owner, argv[1]);
        allocation_cases(owner, argv[1]);
        input_cases(owner, argv[1]);
        input_allocation_cases(owner, argv[1]);
        wheel_cases(owner, argv[1]);
    }
    CHECK(tkui_sdl_calendar_panel_destroy(NULL) == TKUI_OK);
    CHECK(tkui_sdl_window_destroy(owner) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
