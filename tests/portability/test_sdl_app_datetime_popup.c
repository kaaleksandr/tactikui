/** @file test_sdl_app_datetime_popup.c @brief Public list popup, callbacks and OOM. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../../src/platform/tkui_sdl_calendar_panel.h"
#include "../../src/platform/tkui_sdl_datetime_panel.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief The state of a single form; callback borrows the record before the window is destroyed. */
typedef struct popup_scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *picker;
    tkui_widget_kind kind;
    int changes, activations, callback_mode;
} popup_scene;

/**
 * @brief Addresses a line number violation and SDL diagnostics.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime popup %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the independent payload and closes the popup before the user callback.
 * @param event Borrowing date/time snapshot, not NULL; not saved after return.
 * @param context The form state under the external lifetime guard is not NULL.
 * @return Returns nothing; mode 1 deletes the owner, mode 2 opens a new work session.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    popup_scene *scene = (popup_scene *)context;
    if (event->type != TKUI_CHANGE && event->type != TKUI_ACTIVATE)
    {
        return;
    }
    CHECK(!tkui_picker_get_open(event->source));
    CHECK(event->has_value && event->index == -1);
    if (scene->kind == TKUI_TIME_PICKER)
    {
        CHECK(!event->date.year && !event->date.month && !event->date.day);
        CHECK(event->time.hour == scene->picker->state.datetime.time.hour);
        CHECK(event->time.minute == scene->picker->state.datetime.time.minute);
    }
    else
    {
        CHECK(!event->time.hour && !event->time.minute);
        CHECK(!memcmp(&event->date, &scene->picker->state.calendar.date, sizeof(event->date)));
    }
    if (event->type == TKUI_CHANGE)
    {
        ++scene->changes;
        if (scene->callback_mode == 1)
        {
            tkui_window_destroy(scene->window);
        }
        else if (scene->callback_mode == 2)
        {
            CHECK(tkui_picker_set_open(scene->picker, 1) == TKUI_OK);
        }
    }
    else
    {
        ++scene->activations;
    }
}

/**
 * @brief Creates the shown form with a short range and a preset value.
 * @param scene Mandatory exit of the state that lives until the window is destroyed.
 * @param app A non-null, live application on its UI thread.
 * @param kind DATE_PICKER or TIME_PICKER.
 * @return One for successful preparation, zero for failure to create form/component.
 */
static int create_scene(popup_scene *scene, tkui_app *app, tkui_widget_kind kind)
{
    tkui_date minimum = { 2023, 1, 1 }, maximum = { 2025, 12, 31 };
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 23, 45 };
    memset(scene, 0, sizeof(*scene));
    scene->app = app;
    scene->kind = kind;
    scene->window = tkui_window_create_utf8(app, "Date/time working popup", 420, 180);
    CHECK(scene->window);
    if (!scene->window)
    {
        return 0;
    }
    scene->picker = kind == TKUI_DATE_PICKER ? tkui_date_picker(scene->window)
                                             : tkui_time_picker(scene->window);
    CHECK(scene->picker);
    if (!scene->picker)
    {
        tkui_window_destroy(scene->window);
        return 0;
    }
    if (kind == TKUI_DATE_PICKER)
    {
        CHECK(tkui_date_picker_set_range(scene->picker, &minimum, &maximum) == TKUI_OK);
        CHECK(tkui_date_picker_set_date(scene->picker, &date) == TKUI_OK);
        CHECK(tkui_date_picker_set_locale_utf8(scene->picker, "en-US") == TKUI_OK);
    }
    else
    {
        CHECK(tkui_time_picker_set_minute_increment(scene->picker, 15) == TKUI_OK);
        CHECK(tkui_time_picker_set_clock_format(scene->picker, TKUI_CLOCK_12_HOUR) == TKUI_OK);
        CHECK(tkui_time_picker_set_time(scene->picker, &time) == TKUI_OK);
    }
    CHECK(tkui_on_event_utf8(scene->picker, receive, scene, NULL) == TKUI_OK);
    tkui_window_show(scene->window);
    tkui_focus(scene->picker);
    CHECK(scene->window->input.focused == scene->picker->state.id);
    return 1;
}

/**
 * @brief Deliver the event by the same handler that handles the popup in the runner.
 * @param app A non-null, live application on its UI thread.
 * @param event The borrowed panel/nested list/owner event is not NULL.
 * @param expect_handled A non-zero value requires event absorption.
 * @return Processing status; the callback can remove the window or open a new panel.
 */
static tkui_status dispatch(tkui_app *app, const tkui_sdl_event *event, int expect_handled)
{
    int handled = 0;
    tkui_status status = tkui_sdl_app_picker_popup_event(app, event, &handled);
    if (expect_handled)
    {
        CHECK(handled);
    }
    return status;
}

/**
 * @brief Deliver the key of the current main or nested panel.
 * @param app A live application with its own list bar, not NULL.
 * @param code The TKUI_SDL_KEY_* key code or space.
 * @param modifiers Shift/Alt/Control/Super bits of the current command.
 * @param repeat A non-zero value simulates autorepeat.
 * @return Processing status; the status of the old panel after return is not used.
 */
static tkui_status key(tkui_app *app, uint32_t code, unsigned modifiers, int repeat)
{
    tkui_sdl_datetime_panel *panel = app->picker_list_popup;
    tkui_sdl_event event = { 0 };
    CHECK(panel);
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    event.window = panel->combo ? panel->combo->native : panel->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = code;
    event.modifiers = modifiers;
    event.repeat = repeat;
    return dispatch(app, &event, 1);
}

/**
 * @brief Clicks on a visible part or button of the overall geometry of the finished frame.
 * @param app A live application with a list bar, not NULL.
 * @param target Field 0..2, Apply=3 or Cancel=4.
 * @return Processing status down/up; callback can destroy the panel on release.
 */
static tkui_status click(tkui_app *app, int target)
{
    tkui_sdl_datetime_panel *panel = app->picker_list_popup;
    tkui_core_rect bounds;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    CHECK(panel && tkui_sdl_datetime_view_rect(panel->view, target, &bounds));
    if (!panel || !tkui_sdl_datetime_view_rect(panel->view, target, &bounds))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    event.window = panel->native;
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = (float)(((double)bounds.left + bounds.right) * panel->size.width /
                      (2 * panel->size.pixel_width));
    event.y = (float)(((double)bounds.top + bounds.bottom) * panel->size.height /
                      (2 * panel->size.pixel_height));
    status = dispatch(app, &event, 1);
    if (status == TKUI_OK)
    {
        event.type = TKUI_SDL_EVENT_POINTER_UP;
        status = dispatch(app, &event, 1);
    }
    return status;
}

/**
 * @brief Selects the end value of the current nested list using its keyboard.
 * @param app A live application with a list bar, not NULL.
 * @param field Visible part 0..2 of current view.
 * @param last A non-zero value selects the last item, a zero value selects the first.
 * @return Returns nothing; the main panel remains open without CHANGE/ACTIVATE.
 */
static void choose(tkui_app *app, int field, int last)
{
    CHECK(click(app, field) == TKUI_OK);
    CHECK(app->picker_list_popup && app->picker_list_popup->combo);
    CHECK(key(app, last ? TKUI_SDL_KEY_END : TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(app->picker_list_popup && !app->picker_list_popup->combo);
}

/**
 * @brief Checks independent working date, dependent days, cancellation, and re-confirm.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; change year corrects February 29 without events before Apply.
 */
static void date_lifecycle(tkui_app *app)
{
    popup_scene scene;
    tkui_date date;
    int has_value;
    if (!create_scene(&scene, app, TKUI_DATE_PICKER))
    {
        return;
    }
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    CHECK(tkui_picker_get_open(scene.picker) && app->picker_list_popup && !app->picker_popup);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    choose(app, TKUI_DATETIME_YEAR, 0);
    CHECK(app->picker_list_popup->lists->date.year == 2023);
    CHECK(app->picker_list_popup->lists->date.day == 28);
    CHECK(app->picker_list_popup->lists->fields[TKUI_DATETIME_DAY].count == 28);
    CHECK(tkui_date_picker_get_date(scene.picker, &date, &has_value) == TKUI_OK);
    CHECK(has_value && date.year == 2024 && date.day == 29);
    CHECK(!scene.changes && !scene.activations);
    CHECK(key(app, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    CHECK(!tkui_picker_get_open(scene.picker));
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    CHECK(app->picker_list_popup->lists->date.year == 2024);
    choose(app, TKUI_DATETIME_YEAR, 0);
    CHECK(click(app, 3) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.activations == 1);
    CHECK(tkui_date_picker_get_date(scene.picker, &date, &has_value) == TKUI_OK);
    CHECK(date.year == 2023 && date.month == 2 && date.day == 28);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    /* Enter on the field confirms the entire panel, as in the native implementation. */
    CHECK(key(app, TKUI_SDL_KEY_ENTER, 0, 1) == TKUI_OK && tkui_picker_get_open(scene.picker));
    CHECK(key(app, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.activations == 2);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    CHECK(click(app, TKUI_DATETIME_MONTH) == TKUI_OK && app->picker_list_popup->combo);
    CHECK(key(app, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    CHECK(tkui_picker_get_open(scene.picker) && !app->picker_list_popup->combo);
    CHECK(click(app, 4) == TKUI_OK && !tkui_picker_get_open(scene.picker));
    CHECK(scene.changes == 1 && scene.activations == 2);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Checks the AM/PM, step minute, and hidden period of the 24-hour public field.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the preset does not change the accepted hours and minutes.
 */
static void time_lifecycle(tkui_app *app)
{
    popup_scene scene;
    tkui_time time;
    int has_value;
    if (!create_scene(&scene, app, TKUI_TIME_PICKER))
    {
        return;
    }
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    choose(app, TKUI_DATETIME_HOUR, 1);
    choose(app, TKUI_DATETIME_MINUTE, 0);
    choose(app, TKUI_DATETIME_PERIOD, 0);
    CHECK(tkui_time_picker_get_time(scene.picker, &time, &has_value) == TKUI_OK);
    CHECK(has_value && time.hour == 23 && time.minute == 45);
    CHECK(!scene.changes && !scene.activations);
    CHECK(click(app, 3) == TKUI_OK);
    CHECK(tkui_time_picker_get_time(scene.picker, &time, &has_value) == TKUI_OK);
    CHECK(time.hour == 0 && time.minute == 0 && scene.changes == 1 && scene.activations == 1);
    CHECK(tkui_time_picker_set_clock_format(scene.picker, TKUI_CLOCK_24_HOUR) == TKUI_OK);
    CHECK(tkui_time_picker_set_minute_increment(scene.picker, 17) == TKUI_OK);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    CHECK(app->picker_list_popup->lists->count == 2);
    CHECK(app->picker_list_popup->lists->fields[TKUI_DATETIME_HOUR].count == 24);
    CHECK(app->picker_list_popup->lists->fields[TKUI_DATETIME_MINUTE].count == 4);
    choose(app, TKUI_DATETIME_HOUR, 1);
    choose(app, TKUI_DATETIME_MINUTE, 1);
    CHECK(click(app, 3) == TKUI_OK);
    CHECK(tkui_time_picker_get_time(scene.picker, &time, &has_value) == TKUI_OK);
    CHECK(time.hour == 23 && time.minute == 51 && scene.changes == 2 && scene.activations == 2);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    CHECK(click(app, 3) == TKUI_OK && scene.changes == 2 && scene.activations == 3);
    CHECK(tkui_time_picker_set_time(scene.picker, NULL) == TKUI_OK);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    CHECK(tkui_time_picker_get_time(scene.picker, &time, &has_value) == TKUI_OK && !has_value);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_picker_set_open(scene.picker, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!tkui_picker_get_open(scene.picker));
    tkui_window_destroy(scene.window);
}

/**
 * @brief Deliver the field event to the actual owner router under lifetime/SDK guards.
 * @param window Live UI thread window, not NULL.
 * @param event Borrowed snapshot of the window, not NULL.
 * @return Returns nothing; checks the status of the input and collector.
 */
static void route(tkui_window *window, const tkui_sdl_event *event)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, event) == TKUI_SDL_OK);
    CHECK(window->input_status == TKUI_OK);
    tkui_sdl_app_sdk_leave(app, guard);
    CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
}

/**
 * @brief Tests F4/Down, release Enter/Space and click through the common router of both types.
 * @param app A non-null, live application on its UI thread.
 * @param kind The DATE_PICKER or TIME_PICKER to be checked.
 * @return Returns nothing; autorepeat does not open the field and does not save the key_owner.
 */
static void router_cases(tkui_app *app, tkui_widget_kind kind)
{
    popup_scene scene;
    tkui_sdl_event event = { 0 };
    uint32_t codes[4] = { TKUI_SDL_KEY_F4, TKUI_SDL_KEY_DOWN, TKUI_SDL_KEY_ENTER, ' ' };
    int index;
    if (!create_scene(&scene, app, kind))
    {
        return;
    }
    scene.window->input.keyboard_active = scene.window->input.visible = 1;
    event.window = scene.window->native;
    for (index = 0; index < 4; ++index)
    {
        event.type = TKUI_SDL_EVENT_KEY_DOWN;
        event.key = codes[index];
        event.repeat = 1;
        route(scene.window, &event);
        CHECK(!tkui_picker_get_open(scene.picker));
        event.repeat = 0;
        route(scene.window, &event);
        if (index >= 2)
        {
            CHECK(!tkui_picker_get_open(scene.picker) && scene.picker->state.pressed);
            event.type = TKUI_SDL_EVENT_KEY_UP;
            route(scene.window, &event);
        }
        CHECK(tkui_picker_get_open(scene.picker) && !scene.picker->state.pressed);
        CHECK(!scene.window->input.key_owner);
        CHECK(tkui_picker_set_open(scene.picker, 0) == TKUI_OK);
    }
    /* Mouse open uses the same completed gesture, not a separate popup shortcut. */
    event.key = 0;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = (float)(((double)scene.picker->state.layout_bounds.left +
                       scene.picker->state.layout_bounds.right) *
                      scene.window->size.width / (2 * scene.window->size.pixel_width));
    event.y = (float)(((double)scene.picker->state.layout_bounds.top +
                       scene.picker->state.layout_bounds.bottom) *
                      scene.window->size.height / (2 * scene.window->size.pixel_height));
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    route(scene.window, &event);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    route(scene.window, &event);
    CHECK(!tkui_picker_get_open(scene.picker) && scene.picker->state.pressed);
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    route(scene.window, &event);
    CHECK(tkui_picker_get_open(scene.picker) && !scene.picker->state.pressed);
    CHECK(tkui_picker_set_open(scene.picker, 0) == TKUI_OK);
    CHECK(!scene.changes && !scene.activations);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Checks the owner closure and new work session from CHANGE without the obsolete ACTIVATE.
 * @param app A non-null, live application on its UI thread.
 * @param kind The type of list picker to check.
 * @return Returns nothing; panels are released to the system window even under OOM.
 */
static void reentry_cases(tkui_app *app, tkui_widget_kind kind)
{
    popup_scene scene;
    if (!create_scene(&scene, app, kind))
    {
        return;
    }
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    choose(app, 0, 0);
    scene.callback_mode = 2;
    CHECK(click(app, 3) == TKUI_OK);
    CHECK(scene.changes == 1 && !scene.activations && tkui_picker_get_open(scene.picker));
    CHECK(app->picker_list_popup && !app->picker_popup);
    CHECK(key(app, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    scene.callback_mode = 1;
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    choose(app, 0, 1);
    CHECK(click(app, 3) == TKUI_OK);
    CHECK(scene.changes == 2 && !scene.activations && scene.window->state.dead);
    CHECK(!app->picker_list_popup && !app->picker_popup && !app->picker_active);
}

/**
 * @brief Checks masks/locale and cancels sessions when accessibility, layout or owner changes.
 * @param app A non-null, live application on its UI thread.
 * @param kind The type of list picker to check.
 * @return Does not return anything; undo does not confirm the value or create events.
 */
static void invalidation_cases(tkui_app *app, tkui_widget_kind kind)
{
    popup_scene scene;
    tkui_style style = { 0 };
    tkui_sdl_event event = { 0 };
    if (!create_scene(&scene, app, kind))
    {
        return;
    }
    CHECK(tkui_window_begin_update(scene.window) == TKUI_OK);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(scene.window) == TKUI_OK);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    tkui_set_enabled(scene.picker, 0);
    CHECK(!tkui_picker_get_open(scene.picker));
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_ERROR_ARGUMENT);
    tkui_set_enabled(scene.picker, 1);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    tkui_set_visible(scene.picker, 0);
    CHECK(!tkui_picker_get_open(scene.picker));
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_ERROR_ARGUMENT);
    tkui_set_visible(scene.picker, 1);
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 19;
    CHECK(tkui_set_style(scene.picker, &style) == TKUI_OK);
    CHECK(!tkui_picker_get_open(scene.picker));
    if (kind == TKUI_DATE_PICKER)
    {
#ifdef _WIN32
        const char *locale = "ja-JP";
        int first_field = TKUI_DATETIME_YEAR, second_field = TKUI_DATETIME_DAY;
#else
        /* The basic Linux environment requires only C.UTF-8 and en_US, without the Japanese locale package. */
        const char *locale = "C.UTF-8";
        int first_field = TKUI_DATETIME_DAY, second_field = TKUI_DATETIME_YEAR;
#endif
        CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
        CHECK(tkui_date_picker_set_fields(scene.picker,
                                          TKUI_DATE_FIELD_YEAR | TKUI_DATE_FIELD_DAY) == TKUI_OK);
        CHECK(!tkui_picker_get_open(scene.picker));
        CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
        CHECK(app->picker_list_popup->lists->count == 2);
        CHECK(tkui_date_picker_set_locale_utf8(scene.picker, locale) == TKUI_OK);
        CHECK(!tkui_picker_get_open(scene.picker));
        CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
        CHECK(app->picker_list_popup->lists->order[0] == first_field);
        CHECK(app->picker_list_popup->lists->order[1] == second_field);
    }
    else
    {
        CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
        CHECK(tkui_time_picker_set_clock_format(scene.picker, TKUI_CLOCK_24_HOUR) == TKUI_OK);
        CHECK(!tkui_picker_get_open(scene.picker));
        CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    }
    event.type = TKUI_SDL_EVENT_SETTINGS_CHANGED;
    CHECK(dispatch(app, &event, 0) == TKUI_OK && !tkui_picker_get_open(scene.picker));
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    event.window = scene.window->native;
    event.type = TKUI_SDL_EVENT_RESIZED;
    CHECK(dispatch(app, &event, 0) == TKUI_OK && !tkui_picker_get_open(scene.picker));
    CHECK(tkui_picker_set_open(scene.picker, 1) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    tkui_window_destroy(scene.window);
    tkui_test_reset_allocations();
    CHECK(scene.window->state.dead && !app->picker_list_popup && !app->picker_active);
    CHECK(!scene.changes && !scene.activations);
}

/**
 * @brief Replaces open and confirm failures with model, staff, and resources.
 * @param app A non-null, live application on its UI thread.
 * @param kind DATE_PICKER or TIME_PICKER for both payload paths.
 * @return Returns nothing; after OOM the working selection is available for re-Apply.
 */
static void allocation_cases(tkui_app *app, tkui_widget_kind kind)
{
    popup_scene scene;
    size_t budget;
    if (!create_scene(&scene, app, kind))
    {
        return;
    }
    for (budget = 0; budget < 4096; ++budget)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(budget);
        status = tkui_picker_set_open(scene.picker, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !app->picker_list_popup && !app->picker_active);
        CHECK(tkui_test_live_allocations() == live && !tkui_picker_get_open(scene.picker));
    }
    CHECK(budget < 4096 && app->picker_list_popup);
    if (!app->picker_list_popup)
    {
        tkui_window_destroy(scene.window);
        return;
    }
    choose(app, 0, 0);
    for (budget = 0; budget < 4096; ++budget)
    {
        tkui_sdl_datetime_panel *panel = app->picker_list_popup;
        tkui_sdl_datetime_lists *lists = panel->lists;
        tkui_sdl_picker_view *view = scene.picker->picker->view;
        tkui_date accepted_date = scene.picker->state.calendar.date;
        tkui_time accepted_time = scene.picker->state.datetime.time;
        tkui_status status;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(budget);
        status = click(app, 3);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && app->picker_list_popup == panel);
        CHECK(panel->lists == lists && scene.picker->picker->view == view);
        CHECK(!memcmp(&accepted_date, &scene.picker->state.calendar.date, sizeof(accepted_date)));
        CHECK(!memcmp(&accepted_time, &scene.picker->state.datetime.time, sizeof(accepted_time)));
        CHECK(tkui_test_live_allocations() == live && !scene.changes && !scene.activations);
    }
    CHECK(budget < 4096 && !app->picker_list_popup);
    CHECK(scene.changes == 1 && scene.activations == 1);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Checks the Calendar/list popup mutual replacement and reverses all failures to prepare the replacement.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the previous calendar remains open with the working selection at OOM.
 */
static void replacement_cases(tkui_app *app)
{
    popup_scene scene;
    tkui_widget *calendar, *time;
    tkui_sdl_calendar_panel *previous;
    tkui_sdl_event event = { 0 };
    tkui_date date = { 2024, 2, 29 };
    size_t budget;
    if (!create_scene(&scene, app, TKUI_DATE_PICKER))
    {
        return;
    }
    calendar = tkui_calendar_date_picker(scene.window);
    time = tkui_time_picker(scene.window);
    CHECK(calendar && time);
    CHECK(tkui_date_picker_set_date(calendar, &date) == TKUI_OK);
    CHECK(tkui_picker_set_open(calendar, 1) == TKUI_OK);
    CHECK(app->picker_popup && !app->picker_list_popup);
    previous = app->picker_popup;
    event.window = previous->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_RIGHT;
    CHECK(dispatch(app, &event, 1) == TKUI_OK);
    for (budget = 0; budget < 4096; ++budget)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(budget);
        status = tkui_picker_set_open(scene.picker, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && app->picker_popup == previous);
        CHECK(!app->picker_list_popup && tkui_picker_get_open(calendar));
        CHECK(previous->state.date.month == 3 && tkui_test_live_allocations() == live);
    }
    CHECK(budget < 4096 && app->picker_list_popup && !app->picker_popup);
    CHECK(tkui_picker_get_open(scene.picker) && !tkui_picker_get_open(calendar));
    CHECK(tkui_picker_set_open(time, 1) == TKUI_OK);
    CHECK(app->picker_active == time && !tkui_picker_get_open(scene.picker));
    CHECK(tkui_picker_set_open(calendar, 1) == TKUI_OK);
    CHECK(app->picker_popup && !app->picker_list_popup && !tkui_picker_get_open(time));
    tkui_window_destroy(scene.window);
}

/**
 * @brief Runs public list picker checks with real SDL popup windows.
 * @return Zero for success, one for breach of contract or leakage of own resources.
 */
int main(void)
{
    tkui_app *app;
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
    app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        date_lifecycle(app);
        time_lifecycle(app);
        router_cases(app, TKUI_DATE_PICKER);
        router_cases(app, TKUI_TIME_PICKER);
        reentry_cases(app, TKUI_DATE_PICKER);
        reentry_cases(app, TKUI_TIME_PICKER);
        invalidation_cases(app, TKUI_DATE_PICKER);
        invalidation_cases(app, TKUI_TIME_PICKER);
        allocation_cases(app, TKUI_DATE_PICKER);
        allocation_cases(app, TKUI_TIME_PICKER);
        replacement_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
