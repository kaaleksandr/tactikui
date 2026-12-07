/** @file test_sdl_app_calendar_input.c @brief SDL Calendar, transitions, events and reentry input. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_calendar_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <float.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief A scene held by the test; the callback can close the window. */
typedef struct calendar_scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *node;
    int changes, activations, action;
    tkui_date received;
} calendar_scene;

/**
 * @brief Logs the violation regardless of the assembly mode.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar input: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the expression exactly once. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the UTF-8 date of the event after the source is changed or destroyed.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed calendar_scene before dispatch is complete, not NULL.
 * @return Returns nothing; only considers CHANGE/ACTIVATE.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    calendar_scene *scene = (calendar_scene *)context;
    if (event->type != TKUI_CHANGE && event->type != TKUI_ACTIVATE)
    {
        return;
    }
    CHECK(event->source == scene->node && !event->text);
    scene->received = event->date;
    if (event->type == TKUI_CHANGE)
    {
        ++scene->changes;
    }
    else
    {
        ++scene->activations;
    }
    if (scene->action == 1)
    {
        tkui_date replacement = { 2030, 1, 1 };
        CHECK(tkui_calendar_set_date(scene->node, replacement) == TKUI_OK);
    }
    else if (scene->action == 2)
    {
        tkui_window_destroy(scene->window);
    }
    CHECK(!memcmp(&scene->received, &event->date, sizeof(event->date)));
}

/**
 * @brief Checks classic event date and removes Calendar window from callback.
 * @param event Borrowed classic event, not NULL.
 * @param context Borrowed calendar_scene until the end of dispatch, not NULL.
 * @return Returns nothing; the window is deleted only on ACTIVATE.
 */
static void receive_classic(tkui_event *event, void *context)
{
    calendar_scene *scene = (calendar_scene *)context;
    if (event->type == TKUI_ACTIVATE)
    {
        ++scene->activations;
        CHECK(event->date.year == 2024 && event->date.month == 2 && event->date.day == 29);
        tkui_window_destroy(scene->window);
        CHECK(event->date.day == 29);
    }
}

/**
 * @brief Creates a scene with the logical focus router without actual system input.
 * @param scene Mandatory exit, owns the window until window_destroy.
 * @param app Borrowed live application UI thread, not NULL.
 * @return Returns nothing; base date 29/02/2024, full range.
 */
static void create_scene(calendar_scene *scene, tkui_app *app)
{
    tkui_date date = { 2024, 2, 29 };
    memset(scene, 0, sizeof(*scene));
    scene->app = app;
    scene->window = tkui_window_create_utf8(app, "Calendar input", 400, 400);
    scene->node = tkui_calendar(scene->window);
    CHECK(scene->window && scene->node);
    CHECK(tkui_calendar_set_date(scene->node, date) == TKUI_OK);
    CHECK(tkui_on_event_utf8(scene->node, receive, scene, NULL) == TKUI_OK);
    scene->window->state.visible = 1;
    scene->window->input.visible = scene->window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&scene->window->input, scene->node->state.id) == TKUI_SDL_OK);
}

/**
 * @brief Passes snapshot to real router under guards of public backend.
 * @param scene Live scene before entry; callback can remove source/window.
 * @param event Borrowing snapshot, gets native window.
 * @return The status of the event application; the collector is serviced after the external dispatch.
 */
static tkui_status send_event(calendar_scene *scene, tkui_sdl_event *event)
{
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event->window = scene->window->native;
    tkui_sdl_app_dispatch_begin(scene->app);
    guard = tkui_sdl_app_sdk_enter(scene->app);
    scene->window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&scene->window->input, event) == TKUI_SDL_OK);
    status = scene->window->input_status;
    tkui_sdl_app_sdk_leave(scene->app, guard);
    return tkui_sdl_app_dispatch_end(scene->app, status);
}

/**
 * @brief Passes the key to the real router under the guards of the public backend.
 * @param scene Live scene before entry; callback can remove source/window.
 * @param code A special TKUI_SDL_KEY or Unicode scalar value.
 * @param modifiers TKUI_SDL_MOD_* bits.
 * @param repeat A non-zero value means autorepeat KEY_DOWN.
 * @return The status of the command application; KEY_UP is not needed for immediate navigation of Calendar.
 */
static tkui_status key(calendar_scene *scene, uint32_t code, unsigned modifiers, int repeat)
{
    tkui_sdl_event event = { 0 };
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = code;
    event.modifiers = modifiers;
    event.repeat = repeat;
    return send_event(scene, &event);
}

/**
 * @brief Finds the physical target of the general layout and sends a pointer snapshot with the translation to SDL.
 * @param scene Live scene before entry, not NULL.
 * @param target The common code or index of an available cell; NONE selects an area outside of Calendar.
 * @param type POINTER_MOVE/DOWN/UP.
 * @return Backend status; callback can close the window.
 */
static tkui_status pointer(calendar_scene *scene, int target, tkui_sdl_event_type type)
{
    tkui_calendar_layout layout;
    tkui_core_rect rect = { -20, -20, -10, -10 };
    tkui_sdl_event event = { 0 };
    int width, height;
    CHECK(tkui_sdl_calendar_view_metrics(scene->node->calendar->view, &layout, &width, &height) ==
          TKUI_OK);
    if (target >= 0)
    {
        int picker = scene->node->state.calendar.view != TKUI_CALENDAR_DAYS;
        CHECK(tkui_core_calendar_cell_rect(
            picker ? &layout.picker : &layout.grid, picker, target, &rect));
    }
    else if (target == TKUI_CORE_CALENDAR_PREVIOUS)
    {
        rect = layout.previous;
    }
    else if (target == TKUI_CORE_CALENDAR_NEXT)
    {
        rect = layout.next;
    }
    else if (target == TKUI_CORE_CALENDAR_HEADER)
    {
        rect = layout.title;
    }
    else if (target == TKUI_CORE_CALENDAR_TODAY)
    {
        rect = layout.today;
    }
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.buttons = type == TKUI_SDL_EVENT_POINTER_DOWN ? TKUI_SDL_BUTTON_LEFT : 0;
    event.x = ((float)rect.left + (float)rect.right) * 0.5f * scene->window->size.width /
              scene->window->size.pixel_width;
    event.y = ((float)rect.top + (float)rect.bottom) * 0.5f * scene->window->size.height /
              scene->window->size.pixel_height;
    return send_event(scene, &event);
}

/**
 * @brief Tests capture, hover, transitions, day/level selection and undo gestures via router.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; idle does not add deadline, hide/disable removes the gesture.
 */
static void pointer_cases(tkui_app *app)
{
    calendar_scene scene;
    uint64_t deadline, now;
    int selected;
    create_scene(&scene, app);
    app->state.animate_controls = 1;
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(scene.node->state.calendar.hover == 15);
    now = tkui_sdl_ticks();
    deadline = UINT64_MAX;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_app_motion_frame(scene.window, now, &deadline) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(deadline != UINT64_MAX);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(scene.window, now + 500, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !scene.node->calendar->motion_active);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(scene.window->input.captured == scene.node->state.id && scene.node->state.pressed);
    CHECK(pointer(&scene, TKUI_CORE_CALENDAR_NONE, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(!scene.changes && !scene.activations && !scene.window->input.captured);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.activations == 1);
    selected = scene.node->state.calendar.date.day;
    CHECK(pointer(&scene, TKUI_CORE_CALENDAR_NEXT, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&scene, TKUI_CORE_CALENDAR_NEXT, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.node->state.calendar.month == 3 && scene.node->state.calendar.date.day == selected);
    CHECK(pointer(&scene, TKUI_CORE_CALENDAR_HEADER, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&scene, TKUI_CORE_CALENDAR_HEADER, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.node->state.calendar.view == TKUI_CALENDAR_MONTHS);
    CHECK(pointer(&scene, 7, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&scene, 7, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.node->state.calendar.month == 8 &&
          scene.node->state.calendar.view == TKUI_CALENDAR_DAYS);
    CHECK(scene.changes == 1 && scene.activations == 1);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(key(&scene, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    CHECK(!scene.node->state.pressed && !scene.window->input.captured);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.activations == 1);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    {
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
        CHECK(tkui_sdl_input_cancel_press(&scene.window->input, scene.node->state.id) ==
              TKUI_SDL_OK);
        tkui_sdl_app_sdk_leave(app, guard);
    }
    CHECK(!scene.node->state.pressed && !scene.window->input.captured);
    CHECK(scene.node->state.calendar.pressed == TKUI_CORE_CALENDAR_NONE);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    tkui_set_enabled(scene.node, 0);
    CHECK(!scene.node->state.pressed && !scene.window->input.captured);
    CHECK(scene.node->state.calendar.pressed == TKUI_CORE_CALENDAR_NONE);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(scene.window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    tkui_set_enabled(scene.node, 1);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    tkui_set_visible(scene.node, 0);
    CHECK(!scene.node->state.pressed && !scene.window->input.captured);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(scene.window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Checks days, periods, boundaries, repeats, modifiers, and fails to prepare.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; period navigation does not change the selected date.
 */
static void navigation_cases(tkui_app *app)
{
    calendar_scene scene;
    tkui_calendar_state previous;
    tkui_sdl_calendar_view *view;
    tkui_date minimum = { 2024, 2, 28 }, maximum = { 2024, 3, 1 };
    create_scene(&scene, app);
    CHECK(key(&scene, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.received.month == 3 && scene.received.day == 1);
    CHECK(key(&scene, TKUI_SDL_KEY_LEFT, 0, 1) == TKUI_OK);
    CHECK(scene.changes == 2 && scene.received.month == 2 && scene.received.day == 29);
    CHECK(key(&scene, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK && scene.activations == 1);
    CHECK(key(&scene, TKUI_SDL_KEY_ENTER, 0, 1) == TKUI_OK && scene.activations == 1);
    CHECK(key(&scene, ' ', 0, 0) == TKUI_OK && scene.activations == 2);
    CHECK(key(&scene, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.view == TKUI_CALENDAR_MONTHS);
    CHECK(key(&scene, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.picker_index == 2);
    CHECK(scene.node->state.calendar.date.month == 2 && scene.changes == 2);
    CHECK(key(&scene, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.view == TKUI_CALENDAR_DAYS);
    CHECK(scene.node->state.calendar.month == 3 && scene.node->state.calendar.date.month == 2);
    CHECK(key(&scene, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL, 0) == TKUI_OK);
    CHECK(key(&scene, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.view == TKUI_CALENDAR_YEARS);
    CHECK(key(&scene, TKUI_SDL_KEY_PAGE_DOWN, 0, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.year == 2034 && scene.changes == 2);
    CHECK(key(&scene, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.view == TKUI_CALENDAR_MONTHS);
    CHECK(key(&scene, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.view == TKUI_CALENDAR_DAYS);
    CHECK(tkui_calendar_set_range(scene.node, &minimum, &maximum) == TKUI_OK);
    CHECK(key(&scene, TKUI_SDL_KEY_DOWN, 0, 0) == TKUI_OK);
    CHECK(scene.node->state.calendar.date.day == 1 && scene.node->state.calendar.date.month == 3);
    previous = scene.node->state.calendar;
    view = scene.node->calendar->view;
    CHECK(key(&scene, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_ALT, 0) == TKUI_OK);
    CHECK(key(&scene, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_SUPER, 0) == TKUI_OK);
    CHECK(!memcmp(&previous, &scene.node->state.calendar, sizeof(previous)));
    tkui_test_fail_allocations_after(0);
    CHECK(key(&scene, TKUI_SDL_KEY_LEFT, 0, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&previous, &scene.node->state.calendar, sizeof(previous)));
    CHECK(view == scene.node->calendar->view);
    CHECK(scene.changes == 3 && scene.activations == 2);
    tkui_set_enabled(scene.node, 0);
    CHECK(key(&scene, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK && scene.activations == 2);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Checks date replacement, window closure, and removal of Calendar from both API events.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the source is held by the router until the dispatch is complete.
 */
static void callback_cases(tkui_app *app)
{
    calendar_scene scene;
    create_scene(&scene, app);
    scene.action = 1;
    CHECK(key(&scene, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.received.year == 2024);
    CHECK(scene.node->state.calendar.date.year == 2030);
    tkui_window_destroy(scene.window);
    create_scene(&scene, app);
    scene.action = 2;
    CHECK(key(&scene, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(scene.changes == 1 && scene.window->state.dead);
    create_scene(&scene, app);
    CHECK(tkui_on_event(scene.node, receive_classic, &scene, NULL) == TKUI_OK);
    CHECK(key(&scene, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(scene.activations == 1);
    tkui_window_destroy(scene.window);
    create_scene(&scene, app);
    scene.action = 1;
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.changes == 1 && !scene.activations && scene.node->state.calendar.date.year == 2030);
    tkui_window_destroy(scene.window);
    create_scene(&scene, app);
    scene.action = 2;
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&scene, 15, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.changes == 1 && !scene.activations && scene.window->state.dead);
}

/**
 * @brief Passes the vertical wheel in the center of Calendar through the real router.
 * @param scene Live UI thread scene, not NULL.
 * @param delta SDL Steps: A positive value looks at previous pages.
 * @return Backend result; balance changes only when an event is accepted.
 */
static tkui_status wheel(calendar_scene *scene, float delta)
{
    tkui_sdl_event event = { 0 };
    tkui_core_rect bounds = scene->node->state.layout_bounds;
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.delta_y = delta;
    event.x = ((float)bounds.left + bounds.right) * 0.5f * scene->window->size.width /
              scene->window->size.pixel_width;
    event.y = ((float)bounds.top + bounds.bottom) * 0.5f * scene->window->size.height /
              scene->window->size.pixel_height;
    return send_event(scene, &event);
}

/**
 * @brief Checks fractional balance, OOM, long steps and all wheel Calendar levels.
 * @param app A non-null, live application on its UI thread.
 * @return Does not return anything; the view does not create a CHANGE/ACTIVATE and does not change the selection.
 */
static void wheel_cases(tkui_app *app)
{
    calendar_scene scene;
    tkui_calendar_state previous;
    tkui_sdl_calendar_view *view;
    tkui_date minimum = { 2024, 2, 10 }, maximum = { 2025, 4, 5 };
    uint32_t invalid_bits = 0x7fc00000u;
    float invalid_delta;
    create_scene(&scene, app);
    CHECK(wheel(&scene, -0.25f) == TKUI_OK);
    CHECK(wheel(&scene, -0.25f) == TKUI_OK);
    CHECK(scene.node->calendar->wheel_y == 0.5 && scene.node->state.calendar.month == 2);
    previous = scene.node->state.calendar;
    view = scene.node->calendar->view;
    tkui_test_fail_allocations_after(0);
    CHECK(wheel(&scene, -0.5f) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(scene.node->calendar->wheel_y == 0.5);
    CHECK(!memcmp(&previous, &scene.node->state.calendar, sizeof(previous)));
    CHECK(view == scene.node->calendar->view);
    memcpy(&invalid_delta, &invalid_bits, sizeof(invalid_delta));
    CHECK(wheel(&scene, invalid_delta) == TKUI_OK && scene.node->calendar->wheel_y == 0.5);
    invalid_bits = 0x7f800000u;
    memcpy(&invalid_delta, &invalid_bits, sizeof(invalid_delta));
    CHECK(wheel(&scene, invalid_delta) == TKUI_OK && scene.node->calendar->wheel_y == 0.5);
    CHECK(wheel(&scene, -0.5f) == TKUI_OK && scene.node->state.calendar.month == 3);
    CHECK(wheel(&scene, 1) == TKUI_OK && scene.node->state.calendar.month == 2);
    CHECK(tkui_calendar_set_range(scene.node, &minimum, &maximum) == TKUI_OK);
    CHECK(wheel(&scene, -FLT_MAX) == TKUI_OK);
    CHECK(scene.node->state.calendar.year == 2025 && scene.node->state.calendar.month == 4);
    CHECK(scene.node->calendar->wheel_y == 0);
    CHECK(wheel(&scene, FLT_MAX) == TKUI_OK);
    CHECK(scene.node->state.calendar.year == 2024 && scene.node->state.calendar.month == 2);
    CHECK(scene.node->state.calendar.date.day == 29);
    CHECK(tkui_calendar_set_view(scene.node, TKUI_CALENDAR_MONTHS) == TKUI_OK);
    CHECK(wheel(&scene, -1) == TKUI_OK && scene.node->state.calendar.year == 2025);
    CHECK(wheel(&scene, -0.5f) == TKUI_OK && scene.node->calendar->wheel_y == 0.5);
    CHECK(tkui_calendar_set_view(scene.node, TKUI_CALENDAR_YEARS) == TKUI_OK);
    CHECK(scene.node->calendar->wheel_y == 0);
    /* Within a decade, the view of years has no adjacent accessible page. */
    CHECK(wheel(&scene, FLT_MAX) == TKUI_OK && scene.node->state.calendar.year == 2025);
    minimum.year = 2005;
    maximum.year = 2045;
    CHECK(tkui_calendar_set_range(scene.node, &minimum, &maximum) == TKUI_OK);
    CHECK(wheel(&scene, FLT_MAX) == TKUI_OK && scene.node->state.calendar.year == 2005);
    CHECK(wheel(&scene, -FLT_MAX) == TKUI_OK && scene.node->state.calendar.year == 2045);
    CHECK(!scene.changes && !scene.activations);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Runs router and general plan checks with control of all own resources.
 * @return Zero for success, one for violations; the application is released until leak checked.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        navigation_cases(app);
        callback_cases(app);
        pointer_cases(app);
        wheel_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
