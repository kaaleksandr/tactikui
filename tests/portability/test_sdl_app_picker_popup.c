/** @file test_sdl_app_picker_popup.c @brief The public CalendarDatePicker dashboard and its owner. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../../src/platform/tkui_sdl_calendar_panel.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief Event counters; closure from CHANGE is checked by the lifetime guard. */
static int failures, changes, activations, close_on_change;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Picker popup %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the expression exactly once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the closure of popup before events and if necessary removes the window from CHANGE.
 * @param event Borrowing independent snapshot of value, not NULL.
 * @param context A live window under an external lifetime guard, not NULL.
 * @return Returns nothing; ACTIVATE after removal is not allowed.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE)
    {
        CHECK(!tkui_picker_get_open(event->source));
        CHECK(event->has_value && event->date.year == 2024 && event->index == -1);
        if (event->type == TKUI_CHANGE)
        {
            ++changes;
            if (close_on_change == 1)
            {
                tkui_window_destroy(context);
            }
            else if (close_on_change == 2)
            {
                CHECK(tkui_picker_set_open(event->source, 1) == TKUI_OK);
            }
        }
        else
        {
            ++activations;
        }
    }
}

/**
 * @brief Deliver the semantic key through the same popup handler that calls the runner.
 * @param app A live UI thread application, not NULL, with an expanded panel.
 * @param code The TKUI_SDL_KEY_* key code.
 * @return Processing status; checks if the event is absorbed, callbacks can close the owner.
 */
static tkui_status key(tkui_app *app, uint32_t code)
{
    tkui_sdl_event event = { 0 };
    int handled = 0;
    tkui_status status;
    event.window = app->picker_popup->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = code;
    status = tkui_sdl_app_picker_popup_event(app, &event, &handled);
    CHECK(handled);
    return status;
}

/**
 * @brief Creates the shown form with a fixed value and an event counter.
 * @param app A non-null, live application on its UI thread.
 * @param node Requires borrowing CalendarDatePicker to exit before deleting window.
 * @return The own window to destroy, or NULL when creating is broken.
 */
static tkui_window *scene(tkui_app *app, tkui_widget **node)
{
    tkui_date date = { 2024, 2, 29 };
    tkui_window *window = tkui_window_create_utf8(app, "Calendar picker popup", 360, 180);
    *node = tkui_calendar_date_picker(window);
    CHECK(window && *node);
    CHECK(tkui_date_picker_set_date(*node, &date) == TKUI_OK);
    CHECK(tkui_on_event_utf8(*node, receive, window, NULL) == TKUI_OK);
    tkui_window_show(window);
    tkui_focus(*node);
    return window;
}

/**
 * @brief Checks work selection, Escape, re-accept, model/disabled and owner removal.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; all panels are closed until owner is destroyed.
 */
static void lifecycle(tkui_app *app)
{
    tkui_widget *node;
    tkui_window *window = scene(app, &node);
    tkui_date date;
    int has_value;
    changes = activations = 0;
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK && tkui_picker_get_open(node));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(key(app, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(tkui_date_picker_get_date(node, &date, &has_value) == TKUI_OK);
    CHECK(has_value && date.month == 2 && date.day == 29);
    CHECK(app->picker_popup->state.date.month == 3);
    CHECK(key(app, TKUI_SDL_KEY_ESCAPE) == TKUI_OK && !tkui_picker_get_open(node));
    CHECK(!changes && !activations);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(app->picker_popup->state.date.month == 2);
    CHECK(key(app, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(changes == 1 && activations == 1 && !tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(changes == 1 && activations == 2 && !tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    close_on_change = 2;
    CHECK(key(app, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    close_on_change = 0;
    CHECK(changes == 2 && activations == 2 && tkui_picker_get_open(node));
    CHECK(key(app, TKUI_SDL_KEY_ESCAPE) == TKUI_OK);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    tkui_set_enabled(node, 0);
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_ERROR_ARGUMENT);
    tkui_set_enabled(node, 1);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    date = (tkui_date){ 2024, 6, 10 };
    CHECK(tkui_date_picker_set_date(node, &date) == TKUI_OK);
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    close_on_change = 1;
    CHECK(key(app, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    close_on_change = 0;
    CHECK(window->state.dead && !app->picker_popup && !app->picker_active);
    CHECK(changes == 3 && activations == 2);
}

/**
 * @brief Overrides open and accept failures, keeping a working popup on failed commits.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; checks the balance of each refusal's own allocations.
 */
static void allocation_cases(tkui_app *app)
{
    tkui_widget *node;
    tkui_window *window = scene(app, &node);
    int index;
    changes = activations = 0;
    for (index = 0; index < 4096; ++index)
    {
        tkui_status status;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(index);
        status = tkui_picker_set_open(node, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !app->picker_popup && !tkui_picker_get_open(node));
        CHECK(tkui_test_live_allocations() == live);
    }
    CHECK(index < 4096);
    CHECK(key(app, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    for (index = 0; index < 4096; ++index)
    {
        tkui_status status;
        tkui_sdl_calendar_panel *panel = app->picker_popup;
        tkui_sdl_picker_view *view = node->picker->view;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(index);
        status = key(app, TKUI_SDL_KEY_ENTER);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && app->picker_popup == panel);
        CHECK(node->state.calendar.date.month == 2 && panel->state.date.month == 3);
        CHECK(node->picker->view == view && tkui_test_live_allocations() == live);
        CHECK(!changes && !activations);
    }
    CHECK(index < 4096 && changes == 1 && activations == 1 && !app->picker_popup);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    tkui_window_destroy(window);
    tkui_test_reset_allocations();
    CHECK(window->state.dead && !app->picker_popup && !app->picker_active);
}

/**
 * @brief Checks all failures to replace an already opened panel with another field of the same owner.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; failed preparation preserves the previous popup and its selection.
 */
static void replacement_cases(tkui_app *app)
{
    tkui_widget *node;
    tkui_window *window = scene(app, &node);
    tkui_widget *other = tkui_calendar_date_picker(window);
    tkui_sdl_calendar_panel *previous;
    int index;
    CHECK(other);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    previous = app->picker_popup;
    for (index = 0; index < 4096; ++index)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_picker_set_open(other, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && tkui_picker_get_open(node));
        CHECK(app->picker_popup == previous && previous->state.date.month == 3);
        CHECK(tkui_test_live_allocations() == live);
    }
    CHECK(index < 4096 && !tkui_picker_get_open(node) && tkui_picker_get_open(other));
    tkui_window_destroy(window);
}

/**
 * @brief Deliver the event to the closed field via the actual router under the application guards.
 * @param window Live UI thread window, not NULL.
 * @param event A borrowed snapshot from window.native, not NULL.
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
 * @brief Tests the opening of Enter/Space after UP and the general pointer/capture gesture field.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; owner does not save pressed/capture after opening.
 */
static void router_cases(tkui_app *app)
{
    tkui_widget *node;
    tkui_window *window = scene(app, &node);
    tkui_sdl_event event = { 0 };
    int index;
    window->input.keyboard_active = window->input.visible = 1;
    event.window = window->native;
    for (index = 0; index < 2; ++index)
    {
        event.key = index ? TKUI_SDL_KEY_ENTER : ' ';
        event.type = TKUI_SDL_EVENT_KEY_DOWN;
        route(window, &event);
        CHECK(!tkui_picker_get_open(node) && node->state.pressed);
        event.type = TKUI_SDL_EVENT_KEY_UP;
        route(window, &event);
        CHECK(tkui_picker_get_open(node) && !node->state.pressed && !window->input.key_owner);
        CHECK(tkui_picker_set_open(node, 0) == TKUI_OK);
    }
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = (float)(((double)node->state.layout_bounds.left + node->state.layout_bounds.right) *
                      window->size.width / (2 * window->size.pixel_width));
    event.y = (float)(((double)node->state.layout_bounds.top + node->state.layout_bounds.bottom) *
                      window->size.height / (2 * window->size.pixel_height));
    route(window, &event);
    CHECK(!tkui_picker_get_open(node) && node->state.pressed);
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    route(window, &event);
    CHECK(tkui_picker_get_open(node) && !node->state.pressed && !window->input.captured);
    tkui_window_destroy(window);
}

/**
 * @brief Checks for empty field, range, type substitution, locale, and unallocated unreplace.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the working date is not published without confirmation.
 */
static void contract_cases(tkui_app *app)
{
    tkui_widget *node;
    tkui_window *window = scene(app, &node);
    tkui_widget *date = tkui_date_picker(window);
    tkui_widget *time = tkui_time_picker(window);
    tkui_date limit = { 2000, 1, 1 };
    tkui_style style = { 0 };
    int has_value;
    tkui_date value;
    CHECK(date && time);
    /* List boxes use the same single slot in the application's work panel. */
    CHECK(tkui_picker_set_open(date, 1) == TKUI_OK && tkui_picker_get_open(date));
    CHECK(tkui_picker_set_open(time, 1) == TKUI_OK && tkui_picker_get_open(time));
    CHECK(!tkui_picker_get_open(date));
    CHECK(tkui_picker_set_open(time, 0) == TKUI_OK);
    CHECK(tkui_picker_set_open(NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_picker_get_open(date) && !tkui_picker_get_open(time));
    CHECK(tkui_date_picker_set_date(node, NULL) == TKUI_OK);
    CHECK(tkui_date_picker_set_range(node, &limit, &limit) == TKUI_OK);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(app->picker_popup->state.date.year == 2000);
    CHECK(tkui_date_picker_get_date(node, &value, &has_value) == TKUI_OK && !has_value);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_picker_set_open(node, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_date_picker_set_date(node, &limit) == TKUI_OK);
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(tkui_date_picker_set_locale_utf8(node, "en-US") == TKUI_OK);
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 5;
    CHECK(tkui_set_style(node, &style) == TKUI_OK);
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    CHECK(key(app, TKUI_SDL_KEY_TAB) == TKUI_OK);
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_OK);
    tkui_set_visible(node, 0);
    CHECK(!tkui_picker_get_open(node));
    CHECK(tkui_picker_set_open(node, 1) == TKUI_ERROR_ARGUMENT);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the opening from the current SDL queue, runner and undo by removing owner.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the queue contains QUIT, so run is terminated without waiting.
 */
static void runner_case(tkui_app *app)
{
    tkui_widget *node;
    tkui_window *window = scene(app, &node);
    SDL_Window **windows;
    SDL_WindowID owner = 0;
    SDL_Event event = { 0 };
    int count, index;
    windows = SDL_GetWindows(&count);
    for (index = 0; windows && index < count; ++index)
    {
        if (!SDL_GetWindowParent(windows[index]))
        {
            owner = SDL_GetWindowID(windows[index]);
        }
    }
    SDL_free(windows);
    CHECK(owner);
    /* First, we process the accumulated WM events; the synthetic FOCUS then sets the context. */
    SDL_PumpEvents();
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = owner;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = owner;
    event.key.key = SDLK_F4;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(app) == 0);
    CHECK(tkui_picker_get_open(node) && app->picker_popup);
    tkui_window_destroy(window);
    CHECK(!app->picker_popup && !app->picker_active);
}

/**
 * @brief Runs public popup checks with real SDL and runner windows.
 * @return Zero for success, one for violations; leakage of own resources is monitored.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app;
    SDL_SetMainReady();
    app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        lifecycle(app);
        allocation_cases(app);
        replacement_cases(app);
        contract_cases(app);
        router_cases(app);
        runner_case(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
