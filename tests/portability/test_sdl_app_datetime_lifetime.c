/** @file test_sdl_app_datetime_lifetime.c @brief SDL queue and delete list picker branch. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../../src/platform/tkui_sdl_datetime_panel.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief Borrowing handles and counters live until the external run/collector is completed. */
typedef struct lifetime_probe
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *tabs;
    int remove_on_change, changes, activations, destroyed;
} lifetime_probe;

/**
 * @brief Logs the violation with the line number and SDL diagnostics.
 * @param valid Nonzero on success.
 * @param line The number of the source line to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime lifetime %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the deferred release of the binding after the removal picker event is completed.
 * @param context The borrowed lifetime_probe, which lives until the form is deleted, is not NULL.
 * @return Returns nothing; the event is already over, no more own popups.
 */
static void dispose(void *context)
{
    lifetime_probe *probe = (lifetime_probe *)context;
    CHECK(!probe->app->picker_active && !probe->app->picker_popup &&
          !probe->app->picker_list_popup);
    ++probe->destroyed;
}

/**
 * @brief Removes the page from CHANGE, keeping the event and context until the callback returns.
 * @param event Borrowing independent UTF-8 snapshot, not NULL; not saved after return.
 * @param context Borrowing lifetime_probe on the external test stack, not NULL.
 * @return Returns nothing; ACTIVATE the remote source is not allowed.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    lifetime_probe *probe = (lifetime_probe *)context;
    if (event->type == TKUI_CHANGE)
    {
        tkui_date date = event->date;
        tkui_time time = event->time;
        ++probe->changes;
        CHECK(event->has_value && !tkui_picker_get_open(event->source));
        if (probe->remove_on_change)
        {
            CHECK(tkui_tab_view_remove_item(probe->tabs, 0) == TKUI_OK);
            CHECK(!probe->destroyed);
            CHECK(!memcmp(&event->date, &date, sizeof(date)));
            CHECK(!memcmp(&event->time, &time, sizeof(time)));
        }
    }
    else if (event->type == TKUI_ACTIVATE)
    {
        ++probe->activations;
    }
}

/**
 * @brief Creates one of the list pickers with a short range and a fixed value.
 * @param parent A live public container of the UI thread, not NULL; owns the result.
 * @param kind DATE_PICKER or TIME_PICKER.
 * @return Borrowed picker or NULL in case of factory error.
 */
static tkui_widget *create_picker(tkui_widget *parent, tkui_widget_kind kind)
{
    tkui_widget *picker =
        kind == TKUI_DATE_PICKER ? tkui_date_picker(parent) : tkui_time_picker(parent);
    tkui_date minimum = { 2023, 1, 1 }, maximum = { 2025, 12, 31 };
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 23, 45 };
    CHECK(picker);
    if (!picker)
    {
        return NULL;
    }
    if (kind == TKUI_DATE_PICKER)
    {
        CHECK(tkui_date_picker_set_range(picker, &minimum, &maximum) == TKUI_OK);
        CHECK(tkui_date_picker_set_date(picker, &date) == TKUI_OK);
        CHECK(tkui_date_picker_set_locale_utf8(picker, "en-US") == TKUI_OK);
    }
    else
    {
        CHECK(tkui_time_picker_set_clock_format(picker, TKUI_CLOCK_12_HOUR) == TKUI_OK);
        CHECK(tkui_time_picker_set_minute_increment(picker, 15) == TKUI_OK);
        CHECK(tkui_time_picker_set_time(picker, &time) == TKUI_OK);
    }
    return picker;
}

/**
 * @brief Reads the persistent ID of the current SDL window to address the synthetic input.
 * @param window Borrowed live window of UI thread service, not NULL.
 * @return Non-zero SDK ID or zero if access to the native handle is violated.
 */
static SDL_WindowID native_id(tkui_sdl_window *window)
{
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window, &native) == TKUI_SDL_OK && native);
    return native ? SDL_GetWindowID((SDL_Window *)native) : 0;
}

/**
 * @brief Places one key in the current SDL common queue.
 * @param window The non-zero SDK ID of the owner or the popup belonging to it.
 * @param code The SDLK_* key, including SDLK_SPACE and SDLK_RETURN.
 * @return Returns nothing; the SDL_PushEvent violation is taken into account by the test.
 */
static void push_key(SDL_WindowID window, SDL_Keycode code)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = window;
    event.key.key = code;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Completes the processing of an already prepared sequence without waiting for the user.
 * @param app Live application UI thread out of run, not NULL.
 * @return Returns nothing; the actual runner must end with a zero code.
 */
static void run_queued(tkui_app *app)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Removes the accumulated events of only the own test windows before the specified queue.
 * @return Returns nothing; system queues of other applications are not affected.
 */
static void reset_queue(void)
{
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

/**
 * @brief Passes the production semantic key to the handler of the current picker popup.
 * @param app A live application with an expanded list pane, not NULL.
 * @param code TKUI_SDL_KEY_* is a code or a space; it is not SDL_Keycode.
 * @return Processing status; the handler itself holds lifetime/SDK guards, callback can remove
 *     the panel. The input does not handle external WM events; the actual runner is checked by
 *     a separate group.
 */
static tkui_status semantic_key(tkui_app *app, uint32_t code)
{
    tkui_sdl_datetime_panel *panel = app->picker_list_popup;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    int handled = 0;
    CHECK(panel);
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    event.window = panel->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = code;
    status = tkui_sdl_app_picker_popup_event(app, &event, &handled);
    CHECK(handled);
    return status;
}

/**
 * @brief Tests the opening of the picker via FOCUS_GAINED/F4/QUIT of the current window runner.
 * @param kind The DATE_PICKER or TIME_PICKER to be checked.
 * @return Returns nothing; each application has an independent quit/run state.
 */
static void runner_case(tkui_widget_kind kind)
{
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    tkui_widget *picker;
    SDL_Window *native;
    SDL_Event event = { 0 };
    CHECK(app);
    if (!app)
    {
        return;
    }
    window = tkui_window_create_utf8(app, "Queued date/time picker", 400, 180);
    CHECK(window);
    if (!window)
    {
        tkui_app_destroy(app);
        return;
    }
    picker = create_picker(window, kind);
    if (!picker)
    {
        tkui_window_destroy(window);
        tkui_app_destroy(app);
        return;
    }
    tkui_window_show(window);
    tkui_focus(picker);
    native = (SDL_Window *)tkui_native_handle(window);
    CHECK(native);
    reset_queue();
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = native ? SDL_GetWindowID(native) : 0;
    CHECK(SDL_PushEvent(&event));
    push_key(event.window.windowID, SDLK_F4);
    run_queued(app);
    CHECK(tkui_picker_get_open(picker));
    CHECK(app->picker_active == picker && app->picker_list_popup && !app->picker_popup);
    tkui_window_destroy(window);
    CHECK(!app->picker_active && !app->picker_list_popup && !app->picker_popup);
    tkui_app_destroy(app);
}

/**
 * @brief Tests the removal of a page with a nested popup through production semantic input.
 * @param kind The DATE_PICKER or TIME_PICKER to be checked.
 * @param from_change A non-zero value removes the page from the callback acceptance value.
 * @return Returns nothing; both native children disappear until owner is released. CHANGE
 *     deletes the source within the same handler; the actual queue is checked by runner_case.
 */
static void subtree_case(tkui_widget_kind kind, int from_change)
{
    tkui_app *app = tkui_app_create();
    lifetime_probe probe = { 0 };
    tkui_widget *page, *remaining, *picker;
    tkui_widget_id page_id, picker_id;
    tkui_sdl_datetime_panel *panel;
    SDL_WindowID panel_id, combo_id = 0;
    tkui_layout layout = tkui_layout_default();
    CHECK(app);
    if (!app)
    {
        return;
    }
    probe.app = app;
    probe.remove_on_change = from_change;
    probe.window = tkui_window_create_utf8(app, "Picker page lifetime", 500, 320);
    CHECK(probe.window);
    if (!probe.window)
    {
        tkui_app_destroy(app);
        return;
    }
    probe.tabs = tkui_tab_view(probe.window);
    layout.width = TKUI_FILL;
    layout.height = 240;
    CHECK(probe.tabs && tkui_set_layout(probe.tabs, &layout) == TKUI_OK);
    page = tkui_tab_view_add_item_utf8(probe.tabs, "Picker page");
    remaining = tkui_tab_view_add_item_utf8(probe.tabs, "Remaining page");
    CHECK(page && remaining);
    picker = page ? create_picker(page, kind) : NULL;
    if (!page || !remaining || !picker)
    {
        tkui_window_destroy(probe.window);
        tkui_app_destroy(app);
        return;
    }
    page_id = page->state.id;
    picker_id = picker->state.id;
    CHECK(tkui_on_event_utf8(picker, receive, &probe, dispose) == TKUI_OK);
    tkui_window_show(probe.window);
    tkui_focus(picker);
    CHECK(tkui_picker_set_open(picker, 1) == TKUI_OK);
    panel = app->picker_list_popup;
    CHECK(panel);
    if (!panel)
    {
        tkui_window_destroy(probe.window);
        tkui_app_destroy(app);
        return;
    }
    panel_id = native_id(panel->native);
    /* Snapshot passes the same handler as runner, without the intervention of external WM focus. */
    CHECK(semantic_key(app, ' ') == TKUI_OK);
    CHECK(app->picker_list_popup && app->picker_list_popup->combo);
    if (!app->picker_list_popup || !app->picker_list_popup->combo)
    {
        tkui_window_destroy(probe.window);
        tkui_app_destroy(app);
        return;
    }
    combo_id = native_id(app->picker_list_popup->combo->native);
    if (from_change)
    {
        CHECK(semantic_key(app, TKUI_SDL_KEY_HOME) == TKUI_OK);
        CHECK(semantic_key(app, TKUI_SDL_KEY_ENTER) == TKUI_OK);
        CHECK(semantic_key(app, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    }
    if (!from_change)
    {
        tkui_sdl_combo_panel *combo;
        CHECK(app->picker_list_popup == panel);
        if (app->picker_list_popup != panel)
        {
            tkui_window_destroy(probe.window);
            tkui_app_destroy(app);
            return;
        }
        combo = app->picker_list_popup->combo;
        /* Public deletion prepares new frames: OOM saves the page and both popups. */
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_tab_view_remove_item(probe.tabs, 0) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(tkui_tab_view_get_count(probe.tabs) == 2 && !probe.destroyed);
        CHECK(app->picker_active == picker && app->picker_list_popup == panel);
        CHECK(app->picker_list_popup == panel && app->picker_list_popup->combo == combo &&
              tkui_picker_get_open(picker));
        CHECK(tkui_tab_view_remove_item(probe.tabs, 0) == TKUI_OK);
        CHECK(!probe.changes && !probe.activations);
    }
    else
    {
        CHECK(probe.changes == 1 && !probe.activations);
    }
    CHECK(probe.destroyed == 1 && tkui_tab_view_get_count(probe.tabs) == 1);
    CHECK(tkui_tab_view_get_item(probe.tabs, 0) == remaining);
    CHECK(!tkui_app_find_widget(app, page_id) && !tkui_app_find_widget(app, picker_id));
    CHECK(!app->picker_active && !app->picker_list_popup && !app->picker_popup);
    CHECK(!app->pending_branches && !app->state.garbage && !app->state.dispatch_depth);
    CHECK(!SDL_GetWindowFromID(panel_id));
    if (combo_id)
    {
        CHECK(!SDL_GetWindowFromID(combo_id));
    }
    CHECK(!probe.window->state.dead && probe.window->native);
    CHECK(tkui_button_utf8(remaining, "Still alive"));
    tkui_window_destroy(probe.window);
    tkui_app_destroy(app);
}

/**
 * @brief Runs real-time window checks of both list pickers and their collectors.
 * @return Zero on success, one on violation or saved own allocations.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
    runner_case(TKUI_DATE_PICKER);
    runner_case(TKUI_TIME_PICKER);
    subtree_case(TKUI_DATE_PICKER, 0);
    subtree_case(TKUI_TIME_PICKER, 0);
    subtree_case(TKUI_DATE_PICKER, 1);
    subtree_case(TKUI_TIME_PICKER, 1);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
