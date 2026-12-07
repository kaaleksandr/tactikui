/** @file test_sdl_app_picker_input.c @brief Accept and clear SDL pickers, events, OOM and reentry. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

/** @brief The violation counter is independent of NDEBUG. */
static int failures;

/** @brief The scene owns the window; a callback can destroy it. */
typedef struct picker_scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *node;
    int changes, activations, action;
    int expected_has_value;
    tkui_date expected_date;
    tkui_time expected_time;
} picker_scene;

/**
 * @brief Accounts for a violation with the source string diagnostics.
 * @param valid Nonzero on success.
 * @param line The number of the row to check.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Picker input: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the expression once, including in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Fills in the date or time programmatically, without user events.
 * @param scene Live UI thread scene, not NULL.
 * @return OK or error of preparation; on success the field has a non-empty value.
 */
static tkui_status fill(picker_scene *scene)
{
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 23, 45 };
    return scene->node->state.kind == TKUI_TIME_PICKER
               ? tkui_time_picker_set_time(scene->node, &time)
               : tkui_date_picker_set_date(scene->node, &date);
}

/**
 * @brief Checks the event snapshot and executes the specified reentry script.
 * @param scene The scene held by the external dispatch is not NULL.
 * @param type CHANGE or ACTIVATE.
 * @param source Borrowing event source, not NULL.
 * @param has_value A sign of value that is checked against the expectation of the scene.
 * @param date A snapshot of the accepted date or a null value.
 * @param time A snapshot of the time taken or a zero value.
 * @param index Expected -1, as in the native event.
 * @return Returns nothing; the callback can change/hide/delete the source.
 */
static void receive_value(picker_scene *scene,
                          tkui_event_type type,
                          tkui_widget *source,
                          int has_value,
                          tkui_date date,
                          tkui_time time,
                          int index)
{
    CHECK(source == scene->node && has_value == scene->expected_has_value && index == -1);
    CHECK(date.year == scene->expected_date.year && date.month == scene->expected_date.month &&
          date.day == scene->expected_date.day);
    CHECK(time.hour == scene->expected_time.hour && time.minute == scene->expected_time.minute);
    if (type == TKUI_CHANGE)
    {
        ++scene->changes;
        if (scene->action == 1)
        {
            CHECK(fill(scene) == TKUI_OK);
        }
        else if (scene->action == 2)
        {
            tkui_window_destroy(scene->window);
        }
        else if (scene->action == 3)
        {
            tkui_set_visible(scene->node, 0);
        }
        else if (scene->action == 5)
        {
            tkui_set_enabled(scene->node, 0);
        }
        else if (scene->action == 6)
        {
            /* Nested acceptance of the same value creates only its own ACTIVATE. */
            CHECK(tkui_sdl_app_picker_accept(scene->node, &date, &time, has_value) == TKUI_OK);
        }
    }
    else
    {
        ++scene->activations;
        if (scene->action == 4)
        {
            tkui_window_destroy(scene->window);
        }
    }
}

/**
 * @brief Accepts UTF-8 event and checks the integrity of the snapshot after reentry.
 * @param event The borrowed event before returning, not NULL.
 * @param context Retained scene, not NULL.
 * @return Returns nothing; other events are ignored.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE)
    {
        CHECK(!event->text && !event->data);
        receive_value(context,
                      event->type,
                      event->source,
                      event->has_value,
                      event->date,
                      event->time,
                      event->index);
        CHECK(event->has_value == ((picker_scene *)context)->expected_has_value);
        CHECK(event->date.year == ((picker_scene *)context)->expected_date.year);
        CHECK(event->time.hour == ((picker_scene *)context)->expected_time.hour);
    }
}

/**
 * @brief Accepts a classic event through the same check script.
 * @param event The borrowed event before returning, not NULL.
 * @param context Retained scene, not NULL.
 * @return Returns nothing; other events are ignored.
 */
static void receive_classic(tkui_event *event, void *context)
{
    if (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE)
    {
        receive_value(context,
                      event->type,
                      event->source,
                      event->has_value,
                      event->date,
                      event->time,
                      event->index);
    }
}

/**
 * @brief Passes Delete to the current router under the application guards.
 * @param scene Scene held; callback can remove window.
 * @param repeat A non-zero value simulates a system autorepeat.
 * @return The status of the input after the collector is completed.
 */
static tkui_status delete_key(picker_scene *scene, int repeat)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_DELETE;
    event.repeat = repeat;
    event.window = scene->window->native;
    tkui_sdl_app_dispatch_begin(scene->app);
    guard = tkui_sdl_app_sdk_enter(scene->app);
    scene->window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&scene->window->input, &event) == TKUI_SDL_OK);
    status = scene->window->input_status;
    tkui_sdl_app_sdk_leave(scene->app, guard);
    return tkui_sdl_app_dispatch_end(scene->app, status);
}

/**
 * @brief Creates a focused scene with an explicit date/time value.
 * @param scene Obligatory exit, owns a window.
 * @param app A non-null, live application on its UI thread.
 * @param factory Factory of one of three pickers, not NULL.
 * @param classic A non-zero value is chosen by classic callback.
 * @return Returns nothing; records creation/focus violations.
 */
static void create_scene(picker_scene *scene,
                         tkui_app *app,
                         tkui_widget *(*factory)(tkui_widget *),
                         int classic)
{
    memset(scene, 0, sizeof(*scene));
    scene->app = app;
    scene->window = tkui_window_create_utf8(app, "Picker input", 360, 160);
    scene->node = factory(scene->window);
    CHECK(scene->window && scene->node);
    CHECK(fill(scene) == TKUI_OK);
    CHECK((classic ? tkui_on_event(scene->node, receive_classic, scene, NULL)
                   : tkui_on_event_utf8(scene->node, receive, scene, NULL)) == TKUI_OK);
    scene->window->state.visible = 1;
    scene->window->input.visible = scene->window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&scene->window->input, scene->node->state.id) == TKUI_SDL_OK);
}

/**
 * @brief Checks events, autorepeat, empty/disabled field, and reentry of both APIs.
 * @param app A non-null, live application on its UI thread.
 * @param factory Factory of one of three pickers, not NULL.
 * @return Nothing is returned; each scene is completely released.
 */
static void input_cases(tkui_app *app, tkui_widget *(*factory)(tkui_widget *))
{
    picker_scene scene;
    int classic, action;
    for (classic = 0; classic != 2; ++classic)
    {
        for (action = 0; action != 5; ++action)
        {
            create_scene(&scene, app, factory, classic);
            scene.action = action;
            CHECK(delete_key(&scene, 1) == TKUI_OK);
            CHECK(scene.node->state.datetime.has_value && !scene.changes);
            CHECK(delete_key(&scene, 0) == TKUI_OK);
            CHECK(scene.changes == 1);
            CHECK(scene.activations == (action == 0 || action == 4));
            if (action == 0)
            {
                CHECK(!scene.node->state.datetime.has_value);
                CHECK(delete_key(&scene, 0) == TKUI_OK);
                CHECK(scene.changes == 1 && scene.activations == 1);
                CHECK(fill(&scene) == TKUI_OK);
                tkui_set_enabled(scene.node, 0);
                CHECK(delete_key(&scene, 0) == TKUI_OK);
                CHECK(scene.node->state.datetime.has_value && scene.changes == 1);
            }
            tkui_window_destroy(scene.window);
        }
    }
}

/**
 * @brief Accepts new working selection with rounding check and date restriction.
 * @param scene A live scene with a set expected event, not NULL.
 * @return Atomic publishing and event status; callbacks can close the window.
 */
static tkui_status accept_value(picker_scene *scene)
{
    tkui_date date = { 2025, 12, 31 };
    tkui_time time = { 13, 59 };
    return tkui_sdl_app_picker_accept(scene->node, &date, &time, 1);
}

/**
 * @brief Tests the acceptance of the working value, repeat, alias, events and reentry of both APIs.
 * @param app A non-null, live application on its UI thread.
 * @param factory Factory of one of three pickers, not NULL.
 * @return Returns nothing; incorrect inputs do not change the model or create events.
 */
static void acceptance_cases(tkui_app *app, tkui_widget *(*factory)(tkui_widget *))
{
    picker_scene scene;
    tkui_date maximum = { 2025, 6, 15 };
    int classic, action;
    for (classic = 0; classic != 2; ++classic)
    {
        for (action = 0; action != 7; ++action)
        {
            create_scene(&scene, app, factory, classic);
            scene.action = action;
            scene.expected_has_value = 1;
            if (scene.node->state.kind == TKUI_TIME_PICKER)
            {
                CHECK(tkui_time_picker_set_minute_increment(scene.node, 7) == TKUI_OK);
                scene.expected_time = (tkui_time){ 13, 56 };
            }
            else
            {
                CHECK(tkui_date_picker_set_range(scene.node, NULL, &maximum) == TKUI_OK);
                scene.expected_date = maximum;
            }
            CHECK(accept_value(&scene) == TKUI_OK);
            CHECK(scene.changes == 1);
            CHECK(scene.activations == (action == 0 || action == 4 || action == 6));
            if (action == 0)
            {
                tkui_calendar_state calendar = scene.node->state.calendar;
                tkui_datetime_state datetime = scene.node->state.datetime;
                CHECK(tkui_sdl_app_picker_accept(scene.node, NULL, NULL, 1) == TKUI_ERROR_ARGUMENT);
                CHECK(!memcmp(&calendar, &scene.node->state.calendar, sizeof(calendar)));
                CHECK(!memcmp(&datetime, &scene.node->state.datetime, sizeof(datetime)));
                CHECK(accept_value(&scene) == TKUI_OK);
                CHECK(scene.changes == 1 && scene.activations == 2);
                CHECK(tkui_sdl_app_picker_accept(scene.node,
                                                 &scene.node->state.calendar.date,
                                                 &scene.node->state.datetime.time,
                                                 1) == TKUI_OK);
                CHECK(scene.changes == 1 && scene.activations == 3);
            }
            tkui_window_destroy(scene.window);
        }
    }
}

/**
 * @brief Retrieves all custom cleanup failures with model/frame saving and replay.
 * @param app A non-null, live application on its UI thread.
 * @param factory Factory of one of three pickers, not NULL.
 * @param accept A non-zero value checks for acceptance of a new choice instead of clearing.
 * @return Returns nothing; checks for resource recovery after each failover.
 */
static void allocation_cases(tkui_app *app, tkui_widget *(*factory)(tkui_widget *), int accept)
{
    picker_scene scene;
    long index;
    create_scene(&scene, app, factory, 0);
    if (accept)
    {
        scene.expected_has_value = 1;
        if (scene.node->state.kind == TKUI_TIME_PICKER)
        {
            scene.expected_time = (tkui_time){ 13, 59 };
        }
        else
        {
            scene.expected_date = (tkui_date){ 2025, 12, 31 };
        }
    }
    for (index = 0; index < 2048; ++index)
    {
        tkui_sdl_picker_view *view = scene.node->picker->view;
        tkui_calendar_state calendar = scene.node->state.calendar;
        tkui_datetime_state datetime = scene.node->state.datetime;
        tkui_core_rect bounds = scene.node->state.layout_bounds;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = accept ? accept_value(&scene) : delete_key(&scene, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(scene.changes == 1 && scene.activations == 1);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(!scene.changes && !scene.activations && view == scene.node->picker->view);
        CHECK(!memcmp(&calendar, &scene.node->state.calendar, sizeof(calendar)));
        CHECK(!memcmp(&datetime, &scene.node->state.datetime, sizeof(datetime)));
        CHECK(!memcmp(&bounds, &scene.node->state.layout_bounds, sizeof(bounds)));
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(index < 2048);
    tkui_window_destroy(scene.window);
}

/**
 * @brief Performs checks of all three pickers and complete release of own blocks.
 * @return Zero on success, one on failure; system resources are released by the application.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        input_cases(app, tkui_date_picker);
        input_cases(app, tkui_calendar_date_picker);
        input_cases(app, tkui_time_picker);
        acceptance_cases(app, tkui_date_picker);
        acceptance_cases(app, tkui_calendar_date_picker);
        acceptance_cases(app, tkui_time_picker);
        allocation_cases(app, tkui_date_picker, 0);
        allocation_cases(app, tkui_calendar_date_picker, 0);
        allocation_cases(app, tkui_time_picker, 0);
        allocation_cases(app, tkui_date_picker, 1);
        allocation_cases(app, tkui_calendar_date_picker, 1);
        allocation_cases(app, tkui_time_picker, 1);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
