/** @file test_sdl_app_modal.c @brief Internal common SDL dialog: owner, runner and lifetime. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression The borrowed static text of the condition, not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Sets the target Escape of the dialog without global input.
 * @param window Live UI thread window; not NULL, borrowed.
 * @return Returns nothing; checks SDK status.
 */
static void queue_escape(tkui_window *window)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.key.key = SDLK_ESCAPE;
    CHECK(SDL_PushEvent(&event));
}

/** @brief The context lives until all three windows and their handlers are cleaned. */
typedef struct modal_case
{
    tkui_window *owner, *dialog, *peer;
    tkui_dialog_result result;
    int action, calls;
} modal_case;

/**
 * @brief Sets a flagged input to check the limit of the modal interval.
 * @param window Live UI thread window, not NULL; ownership is not passed.
 * @param timestamp SDL monotonous nanoseconds; 1 indicates an old event.
 * @return Returns nothing; F24 allows you to distinguish the record from the system events of the test.
 */
static void queue_marked_key(tkui_window *window, uint64_t timestamp)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.key.key = SDLK_F24;
    event.common.timestamp = timestamp;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks the owner lock from the independent window event and stops displaying.
 * @param event Borrowed peer event; not NULL, CLOSE is cancelled.
 * @param context Borrowed modal_case; not NULL, lives until windows are removed.
 * @return Returns nothing; checks completion, runner errors, SDK guard, and owner queue.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    modal_case *value = (modal_case *)context;
    tkui_dialog_result nested = TKUI_DIALOG_NONE;
    tkui_window *nested_window;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->calls;
    CHECK(!tkui_core_tree_enabled(&tkui_sdl_app_tree, value->owner));
    CHECK(!tkui_get_enabled(value->owner) && value->owner->state.enabled);
    CHECK(tkui_core_tree_enabled(&tkui_sdl_app_tree, value->peer));
    CHECK(tkui_core_tree_enabled(&tkui_sdl_app_tree, value->dialog));
    CHECK(value->dialog->state.visible);
    nested_window = tkui_window_create_utf8(value->owner->state.app, "nested", 180, 120);
    CHECK(nested_window);
    /* The system SDK preserves a single session, even within a shared modal host. */
    CHECK(tkui_sdl_app_dialog_begin(value->owner->state.app) == TKUI_OK);
    CHECK(tkui_sdl_app_modal_run(nested_window, NULL, &nested) == TKUI_ERROR_ARGUMENT);
    CHECK(nested == TKUI_DIALOG_NONE);
    CHECK(!nested_window->modal_active);
    CHECK(tkui_sdl_app_dialog_prepare(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_dialog_end(value->owner->state.app, TKUI_OK) == TKUI_OK);
    tkui_window_destroy(nested_window);
    if (value->action == 1)
    {
        tkui_set_enabled(value->owner, 0);
    }
    else if (value->action == 2)
    {
        tkui_window_destroy(value->owner);
        CHECK(value->owner->state.dead && value->owner->native);
    }
    else if (value->action == 3)
    {
        tkui_app_quit(value->owner->state.app, 7);
    }
    else if (value->action == 4)
    {
        tkui_set_visible(value->dialog, 0);
    }
    else if (value->action == 5)
    {
        tkui_window_destroy(value->dialog);
    }
    else if (value->action == 6)
    {
        CHECK(tkui_window_begin_update(value->peer) == TKUI_OK);
    }
    else if (value->action == 7)
    {
        queue_escape(value->dialog);
    }
    else if (value->action == 8)
    {
        SDL_Event resize = { 0 };
        void *native = NULL;
        /* The input remains after the dialog is finished and does not pass the normal disabled router. */
        queue_marked_key(value->owner, 1);
        queue_marked_key(value->owner, SDL_GetTicksNS());
        queue_marked_key(value->peer, SDL_GetTicksNS());
        CHECK(tkui_sdl_window_native_handle(value->owner->native, &native) == TKUI_SDL_OK);
        resize.type = SDL_EVENT_WINDOW_RESIZED;
        resize.window.windowID = SDL_GetWindowID((SDL_Window *)native);
        resize.window.data1 = 321;
        resize.window.data2 = 213;
        CHECK(SDL_PushEvent(&resize));
    }
    value->result = value->action >= 4 && value->action != 8 ? TKUI_DIALOG_NONE : TKUI_DIALOG_OK;
}

/**
 * @brief Checks the removal of only the locked owner entry from the unfinished queue tail.
 * @param value Borrowed completed script 8 with live owner/peer, not NULL.
 * @return Returns nothing; the old input, the input of another window, and the resize should be preserved.
 */
static void check_pending_input(modal_case *value)
{
    SDL_Event event;
    void *owner = NULL, *peer = NULL;
    Uint32 owner_id, peer_id;
    int taken, old = 0, blocked = 0, independent = 0, resized = 0;
    CHECK(tkui_sdl_window_native_handle(value->owner->native, &owner) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_native_handle(value->peer->native, &peer) == TKUI_SDL_OK);
    owner_id = SDL_GetWindowID((SDL_Window *)owner);
    peer_id = SDL_GetWindowID((SDL_Window *)peer);
    while ((taken = SDL_PeepEvents(
                &event, 1, SDL_GETEVENT, SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_DOWN)) > 0)
    {
        if (event.key.key == SDLK_F24 && event.key.windowID == owner_id)
        {
            old += event.common.timestamp == 1;
            blocked += event.common.timestamp != 1;
        }
        else if (event.key.key == SDLK_F24 && event.key.windowID == peer_id)
        {
            ++independent;
        }
    }
    if (taken != 0 || old != 1 || blocked != 0 || independent != 1)
    {
        fprintf(stderr,
                "modal queue: taken=%d old=%d blocked=%d independent=%d\n",
                taken,
                old,
                blocked,
                independent);
    }
    CHECK(taken == 0 && old == 1 && blocked == 0 && independent == 1);
    while ((taken = SDL_PeepEvents(
                &event, 1, SDL_GETEVENT, SDL_EVENT_WINDOW_RESIZED, SDL_EVENT_WINDOW_RESIZED)) > 0)
    {
        resized += event.window.windowID == owner_id && event.window.data1 == 321 &&
                   event.window.data2 == 213;
    }
    CHECK(taken == 0 && resized == 1);
}

/**
 * @brief Sets the address CLOSE of the own SDL window without moving the system focus.
 * @param window Live UI thread window; not NULL, ownership is not passed.
 * @return Returns nothing; checks SDK status.
 */
static void queue_close(tkui_window *window)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks independent windows, change enabled, quit, hide and deferred destroy.
 * @param action Completion type 0..8, specified by receive; 8 checks the input after the result.
 * @return Returns nothing; removes the application and checks its own resource balance.
 */
static void test_run(int action)
{
    modal_case value = { 0 };
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (!app)
    {
        return;
    }
    value.owner = tkui_window_create_utf8(app, "modal owner", 180, 120);
    value.dialog = tkui_window_create_utf8(app, "common dialog", 180, 120);
    value.peer = tkui_window_create_utf8(app, "independent peer", 180, 120);
    value.action = action;
    CHECK(value.owner && value.dialog && value.peer);
    if (value.owner && value.dialog && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        /* The old HIDDEN before Show should not override the already shown mode window. */
        if (action == 0)
        {
            SDL_Event hidden = { 0 };
            void *native = NULL;
            CHECK(tkui_sdl_window_native_handle(value.dialog->native, &native) == TKUI_SDL_OK);
            hidden.type = SDL_EVENT_WINDOW_HIDDEN;
            hidden.window.windowID = SDL_GetWindowID((SDL_Window *)native);
            CHECK(SDL_PushEvent(&hidden));
        }
        queue_close(value.peer);
        CHECK(tkui_sdl_app_modal_run(value.dialog, value.owner, &value.result) ==
              (action == 6 ? TKUI_ERROR_ARGUMENT : TKUI_OK));
        CHECK(value.calls == 1);
        CHECK(value.result == (action == 6                  ? TKUI_DIALOG_NONE
                               : action >= 2 && action != 8 ? TKUI_DIALOG_CANCEL
                                                            : TKUI_DIALOG_OK));
        CHECK(!value.owner->dialog_blocked);
        CHECK(value.owner->state.enabled == (action != 1));
        CHECK(!value.dialog->state.visible || value.dialog->state.dead);
        if (!value.dialog->state.dead)
        {
            void *native = NULL;
            CHECK(tkui_sdl_window_native_handle(value.dialog->native, &native) == TKUI_SDL_OK);
            CHECK(!SDL_GetWindowParent((SDL_Window *)native));
            CHECK(!(SDL_GetWindowFlags((SDL_Window *)native) & SDL_WINDOW_MODAL));
        }
        if (action == 2)
        {
            CHECK(!value.owner->native);
        }
        if (action == 6)
        {
            CHECK(tkui_window_end_update(value.peer) == TKUI_OK);
        }
        if (action == 8)
        {
            check_pending_input(&value);
        }
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks for early failures and reuse of ownerless window after Escape.
 * @return Returns nothing; errors preserve the result, visibility, and accessibility of the windows.
 */
static void test_validation(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window, *owner;
    tkui_dialog_result result = TKUI_DIALOG_NONE;
    int run;
    CHECK(app);
    if (!app)
    {
        return;
    }
    window = tkui_window_create_utf8(app, "reusable", 180, 120);
    owner = tkui_window_create_utf8(app, "owner", 180, 120);
    CHECK(window && owner);
    if (window && owner)
    {
        CHECK(tkui_sdl_app_modal_run(window, window, &result) == TKUI_ERROR_ARGUMENT);
        tkui_set_enabled(owner, 0);
        CHECK(tkui_sdl_app_modal_run(window, owner, &result) == TKUI_ERROR_ARGUMENT);
        tkui_set_enabled(owner, 1);
        CHECK(tkui_window_begin_update(window) == TKUI_OK);
        CHECK(tkui_sdl_app_modal_run(window, owner, &result) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_window_end_update(window) == TKUI_OK);
        CHECK(result == TKUI_DIALOG_NONE && !owner->dialog_blocked);
        for (run = 0; run < 2; ++run)
        {
            queue_escape(window);
            CHECK(tkui_sdl_app_modal_run(window, NULL, &result) == TKUI_OK);
            CHECK(result == TKUI_DIALOG_CANCEL);
            CHECK(!window->state.dead && !window->state.visible);
            result = TKUI_DIALOG_NONE;
        }
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/** @brief The two shared hosts hold independent results and SDK owners until full return. */
typedef struct nested_case
{
    tkui_app *app, *inner_app;
    tkui_window *owner, *outer, *inner, *inner_owner, *starter, *controller, *scratch;
    tkui_widget *focus_target;
    tkui_dialog_result outer_result, inner_result;
    tkui_widget_id focus;
    int action, cross_app, outer_calls, inner_calls, disposed;
} nested_case;

/**
 * @brief Checks the prohibition of new display from the final collector and the clearing of the window reservation.
 * @param context Borrowing nested_case before app_destroy, not NULL.
 * @return Returns nothing; the SDK guard and the shared host guard should keep the window hidden.
 */
static void nested_dispose(void *context)
{
    nested_case *value = (nested_case *)context;
    tkui_dialog_result result = TKUI_DIALOG_NONE;
    tkui_status status;
    ++value->disposed;
    CHECK(!value->outer->modal_active);
    CHECK(tkui_sdl_app_dialog_prepare(NULL) == TKUI_ERROR_ARGUMENT);
    status = tkui_sdl_app_dialog_begin(value->app);
    CHECK(status == TKUI_ERROR_ARGUMENT);
    if (status == TKUI_OK)
    {
        /* Even if the fixture check is broken, it does not leave the active SDK session. */
        tkui_sdl_app_dialog_end(value->app, TKUI_OK);
    }
    queue_escape(value->scratch);
    CHECK(tkui_sdl_app_modal_run(value->scratch, NULL, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(!value->scratch->modal_active && !value->scratch->state.visible);
}

/**
 * @brief Ends the internal show and changes the lifetime of different participants of two levels.
 * @param event Borrowed CLOSE from independent controller, not NULL; canceled.
 * @param context Borrowed nested_case before application removal, not NULL.
 * @return Returns nothing; checks for locks, depths, and retention of SDK on destroy.
 */
static void nested_inner(tkui_event_utf8 *event, void *context)
{
    nested_case *value = (nested_case *)context;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->inner_calls;
    CHECK(value->owner->dialog_blocked && value->inner_owner->dialog_blocked);
    CHECK(value->outer->modal_active && value->inner->modal_active);
    CHECK(value->app->state.modal_depth == (value->cross_app ? 1 : 2));
    CHECK(value->inner_app->state.modal_depth == (value->cross_app ? 1 : 2));
    CHECK(tkui_get_enabled(value->inner) && tkui_get_enabled(value->controller));
    if (value->action == 1)
    {
        tkui_window_destroy(value->owner);
        CHECK(value->owner->native);
    }
    else if (value->action == 2)
    {
        tkui_app_quit(value->inner_app, 9);
    }
    else if (value->action == 3)
    {
        tkui_window_destroy(value->outer);
        CHECK(value->outer->native);
    }
    else if (value->action == 4)
    {
        tkui_window_destroy(value->inner);
        CHECK(value->inner->native);
    }
    else if (value->action == 5)
    {
        tkui_set_visible(value->inner, 0);
    }
    else if (value->action == 6)
    {
        tkui_set_enabled(value->inner_owner, 0);
    }
    value->inner_result = value->action == 5 ? TKUI_DIALOG_NONE : TKUI_DIALOG_OK;
}

/**
 * @brief Opens a child shared host from an external public callback and saves the external scope.
 * @param event Borrowed CLOSE starter, not NULL; canceled.
 * @param context Borrowing nested_case before collector after external display, not NULL.
 * @return Returns nothing; the external owner remains locked after the child is returned.
 */
static void nested_outer(tkui_event_utf8 *event, void *context)
{
    nested_case *value = (nested_case *)context;
    tkui_dialog_result invalid = TKUI_DIALOG_NONE;
    tkui_dialog_result expected;
    tkui_status status;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->outer_calls;
    CHECK(value->outer->modal_active && value->owner->dialog_blocked);
    if (!value->cross_app)
    {
        CHECK(tkui_sdl_app_modal_run(value->inner, value->owner, &invalid) == TKUI_ERROR_ARGUMENT);
        CHECK(invalid == TKUI_DIALOG_NONE && !value->inner->modal_active);
    }
    if (value->focus_target)
    {
        tkui_focus(value->focus_target);
        CHECK(value->inner_owner->input.focused == value->focus_target->state.id);
        value->focus = value->inner_owner->input.focused;
    }
    queue_close(value->controller);
    status = tkui_sdl_app_modal_run(value->inner, value->inner_owner, &value->inner_result);
    expected = value->action == 2 || value->action == 4 || value->action == 5 ||
                       (value->action == 3 && !value->cross_app)
                   ? TKUI_DIALOG_CANCEL
                   : TKUI_DIALOG_OK;
    if (status != TKUI_OK || value->inner_result != expected)
    {
        fprintf(stderr,
                "nested: action=%d cross_app=%d status=%d result=%d expected=%d\n",
                value->action,
                value->cross_app,
                status,
                value->inner_result,
                expected);
    }
    CHECK(status == TKUI_OK);
    CHECK(value->inner_result == expected);
    CHECK(!value->inner->modal_active && value->outer->modal_active);
    CHECK(value->owner->dialog_blocked && !value->inner_owner->dialog_blocked);
    if (!value->inner_owner->state.dead && value->action != 2 && value->action != 6)
    {
        CHECK(value->inner_owner->input.focused == value->focus);
    }
    /* Retired binding is released only after the outer scope, not after the inner scope. */
    CHECK(tkui_on_event_utf8(value->starter, NULL, NULL, NULL) == TKUI_OK);
    CHECK(!value->disposed);
    value->outer_result = TKUI_DIALOG_OK;
}

/**
 * @brief Tests two shared host levels in one or different applications of the shared SDL queue.
 * @param action Action 0..6: OK, destroy owner, quit, destroy outer/inner, hide or disable owner.
 * @param cross_app A non-zero value places the internal host/owner in a separate application.
 * @return Returns nothing; both native bindings are removed, tombstones and bindings are released.
 */
static void test_nested(int action, int cross_app)
{
    size_t live = tkui_test_live_allocations();
    nested_case value = { 0 };
    int index;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    value.inner_app = cross_app ? tkui_app_create() : value.app;
    CHECK(value.inner_app);
    if (!value.inner_app)
    {
        tkui_app_destroy(value.app);
        return;
    }
    value.action = action;
    value.cross_app = cross_app;
    value.owner = tkui_window_create_utf8(value.app, "outer owner", 180, 120);
    value.outer = tkui_window_create_utf8(value.app, "outer dialog", 180, 120);
    value.starter = tkui_window_create_utf8(value.app, "nested starter", 180, 120);
    value.scratch = tkui_window_create_utf8(value.app, "collector target", 180, 120);
    value.inner = tkui_window_create_utf8(value.inner_app, "inner dialog", 180, 120);
    value.controller = tkui_window_create_utf8(value.inner_app, "inner controller", 180, 120);
    value.inner_owner =
        cross_app ? tkui_window_create_utf8(value.inner_app, "independent inner owner", 180, 120)
                  : value.outer;
    CHECK(value.owner && value.outer && value.starter && value.scratch && value.inner &&
          value.controller && value.inner_owner);
    if (value.owner && value.outer && value.starter && value.scratch && value.inner &&
        value.controller && value.inner_owner)
    {
        tkui_window *completed[2] = { value.outer, value.inner };
#ifdef TACTIK_SDL_APP_TEXT
        value.focus_target = tkui_button_utf8(value.inner_owner, "Restore focus");
        CHECK(value.focus_target);
#endif
        CHECK(tkui_on_event_utf8(value.starter, nested_outer, &value, nested_dispose) == TKUI_OK);
        CHECK(tkui_on_event_utf8(value.controller, nested_inner, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.starter);
        tkui_window_show(value.controller);
        if (cross_app)
        {
            tkui_window_show(value.inner_owner);
        }
        queue_close(value.starter);
        CHECK(tkui_sdl_app_modal_run(value.outer, value.owner, &value.outer_result) == TKUI_OK);
        CHECK(value.outer_result == (action == 1 || action == 3 || (action == 2 && !cross_app)
                                         ? TKUI_DIALOG_CANCEL
                                         : TKUI_DIALOG_OK));
        CHECK(value.outer_calls == 1 && value.inner_calls == 1 && value.disposed == 1);
        CHECK(!value.owner->dialog_blocked && !value.inner_owner->dialog_blocked);
        CHECK(!value.app->state.modal_depth && !value.inner_app->state.modal_depth);
        CHECK(tkui_sdl_app_dialog_prepare(NULL) == TKUI_OK);
        for (index = 0; index < 2; ++index)
        {
            CHECK(!completed[index]->modal_active);
            if (!completed[index]->state.dead)
            {
                void *native = NULL;
                CHECK(!completed[index]->state.visible);
                CHECK(tkui_sdl_window_native_handle(completed[index]->native, &native) ==
                      TKUI_SDL_OK);
                CHECK(!SDL_GetWindowParent((SDL_Window *)native));
                CHECK(!(SDL_GetWindowFlags((SDL_Window *)native) & SDL_WINDOW_MODAL));
            }
        }
    }
    if (cross_app)
    {
        tkui_app_destroy(value.inner_app);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}

#ifdef TACTIK_SDL_APP_TEXT
/** @brief The owner preparation keeps the still hidden dialog record until callbacks are returned. */
typedef struct preparation_case
{
    tkui_window *window;
    int action, completed;
} preparation_case;

/**
 * @brief Checks re-login and change of hidden window from undo owner gesture.
 * @param event Borrowed SLIDER_DRAG_COMPLETED, not NULL; other events are ignored.
 * @param context Borrowing preparation_case before the application is removed, not NULL.
 * @return Returns nothing; changes the window according to the action up to the first native modal.
 */
static void preparation_receive(tkui_event_utf8 *event, void *context)
{
    preparation_case *value = (preparation_case *)context;
    tkui_dialog_result nested = TKUI_DIALOG_NONE;
    if (event->type != TKUI_SLIDER_DRAG_COMPLETED)
    {
        return;
    }
    ++value->completed;
    CHECK(event->cancel && value->window->modal_active && !value->window->state.visible);
    CHECK(tkui_sdl_app_modal_run(value->window, NULL, &nested) == TKUI_ERROR_ARGUMENT);
    CHECK(nested == TKUI_DIALOG_NONE && value->window->modal_active);
    if (value->action == 1)
    {
        tkui_window_destroy(value->window);
        CHECK(value->window->native);
    }
    else if (value->action == 2)
    {
        tkui_set_enabled(value->window, 0);
    }
    else if (value->action == 3)
    {
        CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    }
    else if (value->action == 4)
    {
        tkui_window_show(value->window);
    }
    queue_escape(value->window);
}

/**
 * @brief Checks reservation before owner callbacks and rechecks the window before Show.
 * @param action Action 0..4: no change, destroy, disable, update or normal Show.
 * @return Returns nothing; preparation errors save NONE; live window allows repeat.
 */
static void test_preparation(int action)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner;
    tkui_widget *slider;
    tkui_dialog_result result = TKUI_DIALOG_NONE;
    preparation_case value = { 0 };
    CHECK(app);
    if (!app)
    {
        return;
    }
    owner = tkui_window_create_utf8(app, "preparation owner", 180, 120);
    value.window = tkui_window_create_utf8(app, "reserved dialog", 180, 120);
    value.action = action;
    slider = owner ? tkui_slider(owner, 25) : NULL;
    CHECK(owner && value.window && slider);
    if (owner && value.window && slider)
    {
        CHECK(tkui_on_event_utf8(slider, preparation_receive, &value, NULL) == TKUI_OK);
        tkui_window_show(owner);
        /* It simulates an existing gesture without moving the cursor or global capture. */
        owner->input.captured = slider->state.id;
        slider->state.pressed = 1;
        slider->state.slider.dragging = 1;
        queue_escape(value.window);
        CHECK(tkui_sdl_app_modal_run(value.window, owner, &result) ==
              (action ? TKUI_ERROR_ARGUMENT : TKUI_OK));
        CHECK(result == (action ? TKUI_DIALOG_NONE : TKUI_DIALOG_CANCEL));
        CHECK(value.completed == 1 && !value.window->modal_active && !owner->dialog_blocked);
        if (action == 1)
        {
            CHECK(value.window->state.dead && !value.window->native);
        }
        else if (action)
        {
            if (action == 2)
            {
                tkui_set_enabled(value.window, 1);
            }
            else if (action == 3)
            {
                CHECK(tkui_window_end_update(value.window) == TKUI_OK);
            }
            else
            {
                CHECK(value.window->state.visible);
                tkui_set_visible(value.window, 0);
            }
            queue_escape(value.window);
            CHECK(tkui_sdl_app_modal_run(value.window, owner, &result) == TKUI_OK);
            CHECK(result == TKUI_DIALOG_CANCEL && !value.window->modal_active);
        }
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}
#endif

/**
 * @brief Checks public dialog factories, owner chains, and save results.
 * @return Returns nothing; checks for selection failures, strict strings, and no leaks.
 */
static void test_public_records(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_app *other = tkui_app_create();
    tkui_window *owner = tkui_window_create_utf8(app, "owner", 180, 120);
    tkui_window *foreign = tkui_window_create_utf8(other, "foreign", 180, 120);
    tkui_window *dialog = tkui_dialog_create_utf8(app, owner, "\xD0\x94\xF0\x9F\x98\x80", 180, 120);
    tkui_window *classic = tkui_dialog_create(app, dialog, L"\x414\U0001F600", 180, 120);
    int allocation, succeeded = 0;
    CHECK(app && other && owner && foreign && dialog && classic);
    CHECK(dialog->dialog_window && !dialog->state.visible);
    CHECK(tkui_window_get_owner(dialog) == owner);
    CHECK(tkui_window_get_owner(classic) == dialog);
    CHECK(tkui_window_set_owner(owner, classic) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_owner(dialog, dialog) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_owner(dialog, foreign) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_owner(dialog) == owner);
    CHECK(tkui_window_set_owner(classic, NULL) == TKUI_OK);
    CHECK(!tkui_window_get_owner(classic));
    CHECK(tkui_window_set_owner(classic, dialog) == TKUI_OK);
    CHECK(tkui_window_set_dialog_result(dialog, TKUI_DIALOG_RETRY) == TKUI_OK);
    CHECK(tkui_window_get_dialog_result(dialog) == TKUI_DIALOG_RETRY);
    CHECK(tkui_window_set_dialog_result(dialog, (tkui_dialog_result)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_dialog_result(dialog, (tkui_dialog_result)999) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_dialog_result(dialog) == TKUI_DIALOG_RETRY);
    CHECK(tkui_window_set_dialog_result(tkui_window_root(dialog), TKUI_DIALOG_OK) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_dialog_create_utf8(app, foreign, "bad owner", 180, 120));
    CHECK(!tkui_dialog_create_utf8(app, owner, "\xC0\x80", 180, 120));
    CHECK(!tkui_dialog_create(app, owner, L"\xD800", 180, 120));
    CHECK(!tkui_dialog_create_utf8(app, owner, "bad size", 0, 120));
    CHECK(tkui_window_set_owner(NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_dialog_result(NULL, TKUI_DIALOG_OK) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_dialog_result(NULL) == TKUI_DIALOG_NONE);
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_widget *button = tkui_button_utf8(tkui_window_root(dialog), "OK");
        tkui_widget *toggle = tkui_toggle_button_utf8(tkui_window_root(dialog), "toggle");
        CHECK(button && toggle);
        CHECK(tkui_button_set_dialog_result(button, TKUI_DIALOG_OK) == TKUI_OK);
        CHECK(tkui_button_get_dialog_result(button) == TKUI_DIALOG_OK);
        CHECK(tkui_button_set_dialog_result(button, (tkui_dialog_result)999) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(tkui_button_get_dialog_result(button) == TKUI_DIALOG_OK);
        CHECK(tkui_button_set_dialog_result(toggle, TKUI_DIALOG_OK) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_button_get_dialog_result(toggle) == TKUI_DIALOG_NONE);
        CHECK(tkui_button_set_dialog_result(NULL, TKUI_DIALOG_OK) == TKUI_ERROR_ARGUMENT);
    }
#endif
    for (allocation = 0; allocation < 100; ++allocation)
    {
        tkui_window *probe;
        size_t before = tkui_test_live_allocations();
        tkui_test_fail_allocations_after((size_t)allocation);
        probe = tkui_dialog_create(app, owner, L"allocation", 180, 120);
        tkui_test_reset_allocations();
        if (probe)
        {
            CHECK(tkui_window_get_owner(probe) == owner);
            tkui_window_destroy(probe);
            succeeded = 1;
            break;
        }
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == before);
    }
    CHECK(succeeded);
    tkui_window_destroy(owner);
    CHECK(!tkui_window_get_owner(dialog));
    tkui_window_destroy(dialog);
    CHECK(!tkui_window_get_owner(classic));
    CHECK(tkui_window_get_dialog_result(dialog) == TKUI_DIALOG_RETRY);
    tkui_app_destroy(other);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks SDK ownership, temporary modal owner and explicit removal of logical owner.
 * @return Returns nothing; the independent window is preserved, the logical parent is deleted.
 */
static void test_public_native_owner(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner = tkui_window_create_utf8(app, "native owner", 180, 120);
    tkui_window *other = tkui_window_create_utf8(app, "temporary owner", 180, 120);
    tkui_window *dialog = tkui_dialog_create_utf8(app, owner, "owned", 180, 120);
    tkui_window *leaf = tkui_dialog_create_utf8(app, dialog, "leaf", 180, 120);
    SDL_Window *native = (SDL_Window *)tkui_native_handle(dialog);
    SDL_Window *owner_native = (SDL_Window *)tkui_native_handle(owner);
    SDL_Window *other_native = (SDL_Window *)tkui_native_handle(other);
    SDL_Window *leaf_native = (SDL_Window *)tkui_native_handle(leaf);
    CHECK(app && owner && other && dialog && leaf && native && owner_native && other_native);
    CHECK(SDL_GetWindowParent(native) == owner_native);
    CHECK(SDL_GetWindowParent(leaf_native) == native);
    CHECK(tkui_window_set_owner(dialog, other) == TKUI_OK);
    CHECK(SDL_GetWindowParent(native) == other_native);
    CHECK(tkui_window_set_owner(dialog, leaf) == TKUI_ERROR_ARGUMENT);
    CHECK(SDL_GetWindowParent(native) == other_native);
    CHECK(tkui_window_set_owner(dialog, NULL) == TKUI_OK);
    CHECK(!SDL_GetWindowParent(native));
    CHECK(tkui_window_set_owner(dialog, owner) == TKUI_OK);
    tkui_window_show(owner);
    tkui_window_show(other);
    queue_close(dialog);
    CHECK(tkui_window_show_dialog(dialog, other) == TKUI_DIALOG_CANCEL);
    CHECK(tkui_window_get_owner(dialog) == owner);
    CHECK(SDL_GetWindowParent(native) == owner_native);
    CHECK(!(SDL_GetWindowFlags(native) & SDL_WINDOW_MODAL));
    CHECK(tkui_window_set_owner(dialog, NULL) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    tkui_window_destroy(owner);
    tkui_test_reset_allocations();
    CHECK(!tkui_window_get_owner(dialog));
    CHECK(!SDL_GetWindowParent(native));
    CHECK(tkui_native_handle(dialog) == native && tkui_window_root(dialog));
    CHECK(SDL_GetWindowParent(leaf_native) == native);
    tkui_window_show(dialog);
    CHECK(tkui_get_visible(dialog));
    CHECK(tkui_window_set_owner(dialog, other) == TKUI_OK);
    CHECK(SDL_GetWindowParent(native) == other_native);
    tkui_test_fail_allocations_after(0);
    tkui_window_destroy(dialog);
    tkui_test_reset_allocations();
    CHECK(!tkui_window_get_owner(leaf));
    CHECK(leaf->state.dead && !leaf->native && !tkui_window_root(leaf));
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks all combinations of frames, size saving, failures, and values of factory dialogs.
 * @return Returns nothing; application and resources are deleted, leaks are accounted for.
 */
static void test_public_frame(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window = tkui_window_create_utf8(app, "frame", 180, 120);
    tkui_window *dialog = tkui_dialog_create_utf8(app, window, "fixed dialog", 180, 120);
    SDL_Window *native = (SDL_Window *)tkui_native_handle(window);
    int native_buttons = !strcmp(SDL_GetCurrentVideoDriver(), "windows");
    int width, height;
    unsigned flags;
    CHECK(app && window && dialog && native);
    CHECK(tkui_window_get_flags(window) == 7);
    CHECK(tkui_window_get_flags(dialog) == (native_buttons ? 0u : 6u));
    CHECK(tkui_window_get_client_size(window, &width, &height) == TKUI_OK);
    for (flags = 0; flags < 16; ++flags)
    {
        unsigned before = tkui_window_get_flags(window);
        tkui_status status;
        int actual_width, actual_height;
        /* The framework does not require TUI allocations even when new resources are disabled. */
        tkui_test_fail_allocations_after(0);
        status = tkui_window_set_flags(window, flags);
        tkui_test_reset_allocations();
        if (!native_buttons && (flags & 6u) != 6u)
        {
            CHECK(status == TKUI_ERROR_UNSUPPORTED);
            CHECK(tkui_window_get_flags(window) == before);
        }
        else if (status == TKUI_ERROR_PLATFORM || status == TKUI_ERROR_UNSUPPORTED)
        {
            /* For example, compositor may not support TOPMOST. */
            CHECK(!native_buttons && (flags & TKUI_WINDOW_TOPMOST));
            CHECK(tkui_window_get_flags(window) == before);
        }
        else
        {
            CHECK(status == TKUI_OK && tkui_window_get_flags(window) == flags);
            CHECK(((SDL_GetWindowFlags(native) & SDL_WINDOW_RESIZABLE) != 0) ==
                  ((flags & TKUI_WINDOW_RESIZABLE) != 0));
            CHECK(((SDL_GetWindowFlags(native) & SDL_WINDOW_ALWAYS_ON_TOP) != 0) ==
                  ((flags & TKUI_WINDOW_TOPMOST) != 0));
        }
        CHECK(tkui_window_get_client_size(window, &actual_width, &actual_height) == TKUI_OK);
        CHECK(width == actual_width && height == actual_height);
    }
    flags = tkui_window_get_flags(window);
    CHECK(tkui_window_set_flags(window, 16) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_flags(window) == flags);
    CHECK(tkui_window_set_flags(tkui_window_root(window), 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_flags(tkui_window_root(window)) == 0);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_flags(NULL, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_flags(NULL) == 0);
    tkui_window_destroy(window);
    CHECK(tkui_window_set_flags(window, 7) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_flags(window) == 0);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks the shared modal host, preparation, nesting, frame, and independent applications.
 * @return Zero on success, one on failure; all tests are performed in the UI thread.
 */
int main(void)
{
    int action;
    for (action = 0; action < 9; ++action)
    {
        test_run(action);
    }
    test_validation();
    test_public_records();
    test_public_native_owner();
    test_public_frame();
    for (action = 0; action < 7; ++action)
    {
        test_nested(action, 0);
        test_nested(action, 1);
    }
#ifdef TACTIK_SDL_APP_TEXT
    for (action = 0; action < 5; ++action)
    {
        test_preparation(action);
    }
#endif
    return failures ? 1 : 0;
}
