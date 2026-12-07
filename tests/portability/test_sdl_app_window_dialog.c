/** @file test_sdl_app_window_dialog.c @brief Public sync/async SDL dialogs and snapshots. */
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
 * @param expression Borrowed expression, not NULL.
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

/** @brief Borrowing records live until both applications are cleared after show_dialog. */
typedef struct public_dialog_case
{
    tkui_app *app, *other;
    tkui_window *owner, *dialog, *peer, *foreign, *disabled, *hidden;
    tkui_widget *button, *tabs, *editor;
    int action, closes, clicks, finished;
} public_dialog_case;

/**
 * @brief Sets CLOSE or key for a specific SDL window without system input.
 * @param window Live UI thread window, not NULL; borrowed.
 * @param type SDL_EVENT_WINDOW_CLOSE_REQUESTED or KEY_DOWN/KEY_UP.
 * @param key SDL key; ignored for CLOSE.
 * @return Returns nothing; checks that the event is queued.
 */
static void queue_event(tkui_window *window, Uint32 type, SDL_Keycode key)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    event.type = type;
    if (type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
    {
        event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    }
    else
    {
        event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
        event.key.key = key;
    }
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks the response before CLICK, rejects it and removes the assigned button from the handler.
 * @param event The borrowed button event; not NULL.
 * @param context Borrowed public_dialog_case before app_destroy; not NULL.
 * @return Returns nothing; NONE leaves the dialog until the next Escape.
 */
static void button_receive(tkui_event_utf8 *event, void *context)
{
    public_dialog_case *value = (public_dialog_case *)context;
    if (event->type == TKUI_CLICK)
    {
        ++value->clicks;
        CHECK(tkui_window_get_dialog_result(value->dialog) ==
              (value->action == 20                          ? TKUI_DIALOG_NONE
               : value->action == 13 || value->action >= 18 ? TKUI_DIALOG_NO
                                                            : TKUI_DIALOG_OK));
        if (value->action == 18)
        {
            CHECK(!value->editor->state.number.edit_dirty);
        }
        if (value->action == 19)
        {
            char text[8];
            CHECK(tkui_get_text_utf8(value->editor, text, sizeof(text)) == 2);
            CHECK(!strcmp(text, "z"));
        }
        if (value->action == 11)
        {
            CHECK(tkui_window_set_dialog_result(value->dialog, TKUI_DIALOG_NONE) == TKUI_OK);
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
        }
        else if (value->action == 17)
        {
            CHECK(tkui_tab_view_remove_item(value->tabs, 0) == TKUI_OK);
            CHECK(!tkui_window_get_accept_button(value->dialog));
        }
    }
}

/**
 * @brief Checks the snapshot lock and performs the selected closure from the present CLOSE.
 * @param event Borrowed dialog event; not NULL, cancels only in the required scenarios.
 * @param context Borrowed public_dialog_case before app_destroy; not NULL.
 * @return Returns nothing; checks for inline, reentry, and window changes from callback.
 */
static void dialog_receive(tkui_event_utf8 *event, void *context)
{
    public_dialog_case *value = (public_dialog_case *)context;
    if (event->type == TKUI_DIALOG_FINISHED)
    {
        ++value->finished;
    }
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    ++value->closes;
    CHECK(!tkui_get_enabled(value->owner));
    CHECK(!tkui_get_enabled(value->peer));
    CHECK(!tkui_get_enabled(value->foreign));
    CHECK(!tkui_get_enabled(value->disabled));
    CHECK(tkui_get_enabled(value->hidden));
    CHECK(tkui_get_enabled(value->dialog));
    CHECK(tkui_window_show_dialog(value->dialog, value->owner) == TKUI_DIALOG_NONE);
    CHECK(tkui_window_set_owner(value->dialog, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_dialog_result(value->dialog) == TKUI_DIALOG_CANCEL ||
          tkui_window_get_dialog_result(value->dialog) == TKUI_DIALOG_OK ||
          tkui_window_get_dialog_result(value->dialog) == TKUI_DIALOG_NO);
    if (value->closes > 1)
    {
        return;
    }
    if (value->action == 1)
    {
        event->cancel = 1;
        queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
    }
    else if (value->action == 2)
    {
        event->cancel = 1;
        tkui_set_visible(value->dialog, 0);
    }
    else if (value->action == 3)
    {
        tkui_window_destroy(value->dialog);
    }
    else if (value->action == 4)
    {
        tkui_window_destroy(value->owner);
    }
    else if (value->action == 5)
    {
        tkui_app_quit(value->app, 3);
    }
    else if (value->action == 6)
    {
        tkui_set_enabled(value->peer, 0);
    }
    else if (value->action == 7)
    {
        tkui_window_destroy(value->foreign);
    }
    else if (value->action == 8)
    {
        tkui_window *late = tkui_window_create_utf8(value->other, "late", 180, 120);
        CHECK(late);
        tkui_window_show(late);
        CHECK(tkui_get_enabled(late));
    }
    else if (value->action == 9)
    {
        tkui_window *inner = tkui_dialog_create_utf8(value->app, value->dialog, "inner", 180, 120);
        CHECK(inner);
        queue_event(inner, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
        CHECK(tkui_window_show_dialog(inner, value->dialog) == TKUI_DIALOG_CANCEL);
        CHECK(tkui_get_enabled(value->dialog));
        CHECK(!tkui_get_enabled(value->owner) && !tkui_get_enabled(value->foreign));
        tkui_window_destroy(inner);
    }
#ifdef TACTIK_SDL_APP_TEXT
    else if (value->action >= 10)
    {
        SDL_Event focus = { 0 };
        void *native = NULL;
        event->cancel = 1;
        if (value->action == 20)
        {
            SDL_Event repeated = { 0 };
            CHECK(tkui_button_set_dialog_result(value->button, TKUI_DIALOG_NONE) == TKUI_OK);
            CHECK(tkui_window_set_accept_button(value->dialog, value->button) == TKUI_OK);
            CHECK(tkui_sdl_input_focus(&value->dialog->input, TKUI_WIDGET_ID_NONE) == TKUI_SDL_OK);
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_RETURN);
            CHECK(tkui_sdl_window_native_handle(value->dialog->native, &native) == TKUI_SDL_OK);
            repeated.type = SDL_EVENT_KEY_DOWN;
            repeated.key.windowID = SDL_GetWindowID((SDL_Window *)native);
            repeated.key.key = SDLK_RETURN;
            repeated.key.repeat = true;
            CHECK(SDL_PushEvent(&repeated));
            CHECK(SDL_PushEvent(&repeated));
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
            return;
        }
        if (value->action >= 18)
        {
            SDL_Event text = { 0 };
            value->editor = value->action == 18 ? tkui_number_box(value->dialog, 0.0)
                                                : tkui_edit_line_utf8(value->dialog, "");
            CHECK(value->editor);
            CHECK(tkui_button_set_dialog_result(value->button, TKUI_DIALOG_NO) == TKUI_OK);
            CHECK(tkui_window_set_cancel_button(value->dialog, value->button) == TKUI_OK);
            tkui_focus(value->editor);
            CHECK(tkui_sdl_window_native_handle(value->dialog->native, &native) == TKUI_SDL_OK);
            focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
            focus.window.windowID = SDL_GetWindowID((SDL_Window *)native);
            CHECK(SDL_PushEvent(&focus));
            text.type = value->action == 18 ? SDL_EVENT_TEXT_INPUT : SDL_EVENT_TEXT_EDITING;
            if (value->action == 18)
            {
                text.text.windowID = focus.window.windowID;
                text.text.text = "7";
            }
            else
            {
                text.edit.windowID = focus.window.windowID;
                text.edit.text = "x";
                text.edit.length = 1;
            }
            CHECK(SDL_PushEvent(&text));
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
            queue_event(value->dialog, SDL_EVENT_KEY_UP, SDLK_ESCAPE);
            if (value->action == 19)
            {
                text.type = SDL_EVENT_TEXT_INPUT;
                text.text.windowID = focus.window.windowID;
                text.text.text = "z";
                CHECK(SDL_PushEvent(&text));
            }
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
            return;
        }
        if (value->action == 12 || value->action == 17)
        {
            CHECK(tkui_window_set_accept_button(value->dialog, value->button) == TKUI_OK);
            CHECK(tkui_window_get_accept_button(value->dialog) == value->button);
            CHECK(tkui_sdl_input_focus(&value->dialog->input, TKUI_WIDGET_ID_NONE) == TKUI_SDL_OK);
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_RETURN);
            return;
        }
        if (value->action == 13)
        {
            CHECK(tkui_button_set_dialog_result(value->button, TKUI_DIALOG_NO) == TKUI_OK);
            CHECK(tkui_window_set_cancel_button(value->dialog, value->button) == TKUI_OK);
            CHECK(tkui_button_get_dialog_result(value->button) == TKUI_DIALOG_NO);
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
            return;
        }
        if (value->action == 14)
        {
            tkui_widget *accept = tkui_button_utf8(value->dialog, "accept");
            CHECK(accept);
            CHECK(tkui_button_set_dialog_result(accept, TKUI_DIALOG_OK) == TKUI_OK);
            CHECK(tkui_on_event_utf8(accept, button_receive, value, NULL) == TKUI_OK);
            CHECK(tkui_window_set_accept_button(value->dialog, accept) == TKUI_OK);
            CHECK(tkui_window_set_cancel_button(value->dialog, value->button) == TKUI_OK);
            tkui_set_enabled(value->button, 0);
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_RETURN);
            return;
        }
        if (value->action == 15)
        {
            CHECK(tkui_window_set_cancel_button(value->dialog, value->button) == TKUI_OK);
            CHECK(tkui_tab_view_remove_item(value->tabs, 0) == TKUI_OK);
            CHECK(!tkui_window_get_cancel_button(value->dialog));
            queue_event(value->dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
            return;
        }
        if (value->action == 16)
        {
            tkui_widget *accept = tkui_button_utf8(value->dialog, "accept");
            CHECK(accept);
            CHECK(tkui_button_set_dialog_result(accept, TKUI_DIALOG_YES) == TKUI_OK);
            CHECK(tkui_window_set_accept_button(value->dialog, accept) == TKUI_OK);
        }
        tkui_focus(value->button);
        CHECK(tkui_sdl_window_native_handle(value->dialog->native, &native) == TKUI_SDL_OK);
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        focus.window.windowID = SDL_GetWindowID((SDL_Window *)native);
        CHECK(SDL_PushEvent(&focus));
        queue_event(
            value->dialog, SDL_EVENT_KEY_DOWN, value->action == 16 ? SDLK_RETURN : SDLK_SPACE);
        queue_event(
            value->dialog, SDL_EVENT_KEY_UP, value->action == 16 ? SDLK_RETURN : SDLK_SPACE);
    }
#endif
    else
    {
        CHECK(tkui_window_set_dialog_result(value->dialog, TKUI_DIALOG_RETRY) == TKUI_OK);
    }
}

/**
 * @brief Tests one synchronous show scenario and reuse of a saved tree.
 * @param action Completion types 0..20; 10..20 require common text included.
 * @return Does not return anything; deletes both app and checks the balance of TUI allocations.
 */
static void test_public_run(int action)
{
    size_t live = tkui_test_live_allocations();
    public_dialog_case value = { 0 };
    tkui_dialog_result result;
    value.action = action;
    value.app = tkui_app_create();
    value.other = tkui_app_create();
    value.owner = tkui_window_create_utf8(value.app, "owner", 180, 120);
    value.dialog = tkui_dialog_create_utf8(value.app, value.owner, "dialog", 180, 120);
    value.peer = tkui_window_create_utf8(value.app, "peer", 180, 120);
    value.foreign = tkui_window_create_utf8(value.other, "foreign", 180, 120);
    value.disabled = tkui_window_create_utf8(value.app, "disabled", 180, 120);
    value.hidden = tkui_window_create_utf8(value.app, "hidden", 180, 120);
    CHECK(value.app && value.other && value.owner && value.dialog && value.peer && value.foreign &&
          value.disabled && value.hidden);
    CHECK(tkui_on_event_utf8(value.dialog, dialog_receive, &value, NULL) == TKUI_OK);
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_widget *parent = value.dialog;
        if (action == 15 || action == 17)
        {
            value.tabs = tkui_tab_view(value.dialog);
            CHECK(value.tabs);
            parent = tkui_tab_view_add_item_utf8(value.tabs, "page");
            CHECK(parent);
        }
        value.button = tkui_button_utf8(parent, "OK");
    }
    CHECK(value.button);
    CHECK(tkui_button_set_dialog_result(value.button, TKUI_DIALOG_OK) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value.button, button_receive, &value, NULL) == TKUI_OK);
#else
    (void)button_receive;
#endif
    tkui_window_show(value.owner);
    tkui_window_show(value.peer);
    tkui_window_show(value.foreign);
    tkui_window_show(value.disabled);
    tkui_set_enabled(value.disabled, 0);
    CHECK(tkui_window_set_dialog_result(value.dialog, TKUI_DIALOG_YES) == TKUI_OK);
    queue_event(value.dialog, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
    result = tkui_window_show_dialog(value.dialog, action % 2 ? value.owner : NULL);
    CHECK(result == (action == 0                                    ? TKUI_DIALOG_RETRY
                     : action == 13 || action == 18 || action == 19 ? TKUI_DIALOG_NO
                     : action == 10 || action == 12 || action == 14 || action == 16 || action == 17
                         ? TKUI_DIALOG_OK
                         : TKUI_DIALOG_CANCEL));
    CHECK(tkui_window_get_dialog_result(value.dialog) == result);
    CHECK(tkui_app_last_status(value.app) == TKUI_OK);
    if (value.closes != (action == 1 || action >= 10 ? 2 : 1))
    {
        fprintf(stderr, "action=%d closes=%d clicks=%d\n", action, value.closes, value.clicks);
    }
    CHECK(value.closes == (action == 1 || action >= 10 ? 2 : 1));
    CHECK(value.finished == 0);
    CHECK(value.clicks == (action >= 10 && action != 15 ? 1 : 0));
    CHECK(!value.dialog->public_modal && !value.dialog->modal_active);
    CHECK(!value.owner->dialog_blocked && !value.peer->dialog_blocked &&
          !value.foreign->dialog_blocked);
    CHECK(!tkui_get_enabled(value.disabled));
    CHECK(value.peer->state.enabled == (action != 6));
    if (action != 3 && action != 4 && action != 5)
    {
        CHECK(!value.dialog->state.dead && !value.dialog->state.visible);
        CHECK(tkui_window_root(value.dialog));
        CHECK(tkui_window_set_accept_button(value.dialog, NULL) == TKUI_OK);
        CHECK(tkui_window_set_cancel_button(value.dialog, NULL) == TKUI_OK);
        queue_event(value.dialog, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
        CHECK(tkui_window_show_dialog(value.dialog, value.owner) == TKUI_DIALOG_CANCEL);
        CHECK(value.finished == 0);
    }
    tkui_app_destroy(value.other);
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks snapshot failure before blocking and hidden window/owner/package validation.
 * @return Does not return anything; failure does not deliver CLOSE and does not change the availability of windows.
 */
static void test_public_validation(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner = tkui_window_create_utf8(app, "owner", 180, 120);
    tkui_window *dialog = tkui_dialog_create_utf8(app, owner, "dialog", 180, 120);
    tkui_window *peer = tkui_window_create_utf8(app, "peer", 180, 120);
    CHECK(app && owner && dialog && peer);
    tkui_window_show(owner);
    tkui_window_show(peer);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_window_show_dialog(dialog, owner) == TKUI_DIALOG_NONE);
    tkui_test_reset_allocations();
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
    CHECK(tkui_get_enabled(owner) && tkui_get_enabled(peer));
    CHECK(!dialog->modal_active && !dialog->public_modal && !dialog->state.visible);
    CHECK(tkui_window_show_dialog(NULL, NULL) == TKUI_DIALOG_NONE);
    CHECK(tkui_window_show_dialog(tkui_window_root(dialog), owner) == TKUI_DIALOG_NONE);
    CHECK(tkui_window_show_dialog(dialog, dialog) == TKUI_DIALOG_NONE);
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_widget *button = tkui_button_utf8(dialog, "cancel");
        tkui_widget *foreign = tkui_button_utf8(peer, "foreign");
        CHECK(button && foreign);
        CHECK(tkui_window_set_cancel_button(dialog, button) == TKUI_OK);
        CHECK(tkui_button_get_dialog_result(button) == TKUI_DIALOG_CANCEL);
        CHECK(tkui_window_set_cancel_button(dialog, foreign) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_window_get_cancel_button(dialog) == button);
        CHECK(tkui_window_set_accept_button(dialog, tkui_window_root(dialog)) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(tkui_window_set_accept_button(NULL, button) == TKUI_ERROR_ARGUMENT);
        CHECK(!tkui_window_get_accept_button(NULL) && !tkui_window_get_cancel_button(NULL));
        CHECK(tkui_window_set_cancel_button(dialog, NULL) == TKUI_OK);
        CHECK(!tkui_window_get_cancel_button(dialog));
    }
#endif
    CHECK(tkui_window_begin_update(peer) == TKUI_OK);
    CHECK(tkui_window_show_dialog(dialog, owner) == TKUI_DIALOG_NONE);
    CHECK(tkui_window_end_update(peer) == TKUI_OK);
    tkui_set_enabled(owner, 0);
    CHECK(tkui_window_show_dialog(dialog, owner) == TKUI_DIALOG_NONE);
    tkui_set_enabled(owner, 1);
    tkui_window_show(dialog);
    CHECK(tkui_window_show_dialog(dialog, owner) == TKUI_DIALOG_NONE);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/** @brief Borrowed async-display script; all windows belong to two apps before cleanup. */
typedef struct async_dialog_case
{
    tkui_app *app, *other;
    tkui_window *owner, *dialog, *peer, *foreign, *disabled;
    int finished, closes, action, veto, restarted, binding_destroyed;
    tkui_dialog_result result;
} async_dialog_case;

/**
 * @brief Tests the deferred release of the context of the async handler being replaced.
 * @param context Borrowed async_dialog_case before app_destroy, not NULL; not released.
 * @return Returns nothing; increases the binding release counter.
 */
static void async_binding_destroy(void *context)
{
    async_dialog_case *value = (async_dialog_case *)context;
    ++value->binding_destroyed;
}

/**
 * @brief Checks CLOSE/FINISHED order, window restoration and safe re-display.
 * @param event Borrowing UTF-8 event before returning, not NULL; FINISHED is not cancelled.
 * @param context Borrowed async_dialog_case, not NULL, lives until app_destroy.
 * @return Returns nothing; the callback can either re-show or delete the source.
 */
static void async_receive(tkui_event_utf8 *event, void *context)
{
    async_dialog_case *value = (async_dialog_case *)context;
    if (event->type == TKUI_CLOSE)
    {
        ++value->closes;
        CHECK(!tkui_get_enabled(value->owner));
        if (value->veto)
        {
            --value->veto;
            event->cancel = 1;
        }
    }
    if (event->type != TKUI_DIALOG_FINISHED)
    {
        return;
    }
    ++value->finished;
    value->result = (tkui_dialog_result)event->value;
    CHECK(event->source == value->dialog);
    CHECK(!value->dialog->modal_active && !value->dialog->public_modal);
    CHECK(!value->dialog->state.visible);
    CHECK(!value->owner->dialog_blocked && !value->peer->dialog_blocked);
    CHECK(!value->foreign->dialog_blocked);
    CHECK(!tkui_get_enabled(value->disabled));
    CHECK(tkui_window_get_dialog_result(value->dialog) == value->result);
    if (value->dialog->state.dead)
    {
        CHECK(!value->dialog->native);
        CHECK(!tkui_window_root(value->dialog));
    }
    if (value->action == 7 && !value->restarted)
    {
        value->restarted = 1;
        CHECK(tkui_window_show_dialog_async(value->dialog, value->owner) == TKUI_OK);
        CHECK(tkui_window_get_dialog_result(value->dialog) == TKUI_DIALOG_NONE);
        CHECK(tkui_window_set_dialog_result(value->dialog, TKUI_DIALOG_YES) == TKUI_OK);
    }
    if (value->action == 8)
    {
        tkui_window_destroy(value->dialog);
    }
    if (value->action == 10)
    {
        CHECK(tkui_on_event_utf8(value->dialog, NULL, NULL, NULL) == TKUI_OK);
        CHECK(!value->binding_destroyed);
    }
    if (value->app->state.running)
    {
        tkui_app_quit(value->app, 7);
    }
    /* FINISHED is irreversible: this flag should not return a finished session. */
    event->cancel = 1;
}

/**
 * @brief Runs a separate async scenario with a fixed cross-application snapshot.
 * @param action 0..11: result, veto, hide, destroy, destroy owner, quit, destroy peer app,
 *     restart/delete from FINISHED, CLOSE through runner, replace binding or destroy app.
 * @return Returns nothing; checks for leaks and shows exactly one event.
 */
static void test_async_run(int action)
{
    size_t live = tkui_test_live_allocations();
    async_dialog_case value = { 0 };
    tkui_window *late;
    value.action = action;
    value.app = tkui_app_create();
    value.other = tkui_app_create();
    value.owner = tkui_window_create_utf8(value.app, "async owner", 180, 120);
    value.dialog = tkui_dialog_create_utf8(value.app, value.owner, "async dialog", 180, 120);
    value.peer = tkui_window_create_utf8(value.app, "peer", 180, 120);
    value.disabled = tkui_window_create_utf8(value.app, "disabled", 180, 120);
    value.foreign = tkui_window_create_utf8(value.other, "foreign", 180, 120);
    CHECK(value.app && value.other && value.owner && value.dialog && value.peer && value.disabled &&
          value.foreign);
    tkui_window_show(value.owner);
    tkui_window_show(value.peer);
    tkui_window_show(value.disabled);
    tkui_window_show(value.foreign);
    tkui_set_enabled(value.disabled, 0);
    CHECK(tkui_on_event_utf8(value.dialog, async_receive, &value, async_binding_destroy) ==
          TKUI_OK);
    CHECK(tkui_window_show_dialog_async(value.dialog, value.owner) == TKUI_OK);
    CHECK(value.finished == 0 && value.dialog->state.visible);
    CHECK(!tkui_get_enabled(value.owner) && !tkui_get_enabled(value.peer) &&
          !tkui_get_enabled(value.foreign));
    CHECK(tkui_window_show_dialog_async(value.dialog, value.owner) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_owner(value.dialog, NULL) == TKUI_ERROR_ARGUMENT);
    late = tkui_window_create_utf8(value.app, "late", 180, 120);
    CHECK(late);
    tkui_window_show(late);
    CHECK(tkui_get_enabled(late));
    if (action == 1)
    {
        value.veto = 1;
        CHECK(tkui_window_set_dialog_result(value.dialog, TKUI_DIALOG_OK) == TKUI_OK);
        CHECK(!value.finished && value.closes == 1);
        CHECK(value.dialog->state.visible && value.owner->dialog_blocked);
        CHECK(tkui_window_get_dialog_result(value.dialog) == TKUI_DIALOG_NONE);
        CHECK(tkui_window_set_dialog_result(value.dialog, TKUI_DIALOG_NO) == TKUI_OK);
    }
    else if (action == 2)
    {
        tkui_set_visible(value.dialog, 0);
    }
    else if (action == 3)
    {
        tkui_window_destroy(value.dialog);
    }
    else if (action == 4)
    {
        tkui_window_destroy(value.owner);
    }
    else if (action == 5)
    {
        SDL_Event quit = { 0 };
        quit.type = SDL_EVENT_QUIT;
        CHECK(SDL_PushEvent(&quit));
        CHECK(tkui_app_run(value.app) == 7);
    }
    else if (action == 6)
    {
        tkui_app_destroy(value.other);
        value.other = NULL;
    }
    else if (action == 9)
    {
        queue_event(value.dialog, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
        CHECK(tkui_app_run(value.app) == 7);
    }
    else if (action == 11)
    {
        tkui_app_destroy(value.app);
        value.app = NULL;
    }
    else
    {
        CHECK(tkui_window_set_dialog_result(value.dialog, TKUI_DIALOG_OK) == TKUI_OK);
    }
    CHECK(value.finished == (action == 7 ? 2 : 1));
    CHECK(value.result == (action == 1                                  ? TKUI_DIALOG_NO
                           : action == 7                                ? TKUI_DIALOG_YES
                           : action == 0 || action == 8 || action == 10 ? TKUI_DIALOG_OK
                                                                        : TKUI_DIALOG_CANCEL));
    if (value.app)
    {
        CHECK(!value.dialog->public_modal && !value.dialog->modal_active);
        CHECK(!value.owner->dialog_blocked && !value.peer->dialog_blocked);
    }
    tkui_app_destroy(value.other);
    tkui_app_destroy(value.app);
    CHECK(value.binding_destroyed == 1);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks for embedded async snapshots and for their unloading when an external window is deleted.
 * @return Returns nothing; the outer snapshot remains locked after the inner is completed.
 */
static void test_async_nested(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner = tkui_window_create_utf8(app, "owner", 180, 120);
    tkui_window *outer = tkui_dialog_create_utf8(app, owner, "outer", 180, 120);
    tkui_window *inner = tkui_dialog_create_utf8(app, outer, "inner", 180, 120);
    CHECK(app && owner && outer && inner);
    tkui_window_show(owner);
    CHECK(tkui_window_show_dialog_async(outer, owner) == TKUI_OK);
    CHECK(tkui_window_show_dialog_async(inner, outer) == TKUI_OK);
    CHECK(!tkui_get_enabled(owner) && !tkui_get_enabled(outer) && tkui_get_enabled(inner));
    CHECK(tkui_window_set_dialog_result(inner, TKUI_DIALOG_OK) == TKUI_OK);
    CHECK(tkui_get_enabled(outer) && !tkui_get_enabled(owner));
    CHECK(!inner->modal_active && outer->modal_active);
    CHECK(tkui_window_show_dialog_async(inner, outer) == TKUI_OK);
    tkui_window_destroy(outer);
    CHECK(!inner->modal_active && !outer->modal_active);
    CHECK(tkui_get_enabled(owner));
    CHECK(tkui_window_get_dialog_result(inner) == TKUI_DIALOG_CANCEL);
    CHECK(tkui_window_get_dialog_result(outer) == TKUI_DIALOG_CANCEL);
    CHECK(inner->state.dead && !inner->native && !outer->native);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/** @brief Mixed nesting: the common sync runner holds the async-child tree. */
typedef struct mixed_dialog_case
{
    tkui_window *owner, *outer, *inner;
    int started, finished, closes;
} mixed_dialog_case;

/**
 * @brief Starts an async child from the CLOSE synchronous dialog and closes the external one after it.
 * @param event Borrowed event before returning, not NULL; first CLOSE of external is cancelled.
 * @param context Borrowed mixed_dialog_case before app_destroy, not NULL.
 * @return Returns nothing; the queue continues to be serviced by the external sync runner.
 */
static void mixed_receive(tkui_event_utf8 *event, void *context)
{
    mixed_dialog_case *value = (mixed_dialog_case *)context;
    if (event->source == value->outer && event->type == TKUI_CLOSE)
    {
        ++value->closes;
        if (!value->started)
        {
            value->started = 1;
            event->cancel = 1;
            CHECK(tkui_window_show_dialog_async(value->inner, value->outer) == TKUI_OK);
            queue_event(value->inner, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
        }
    }
    if (event->source == value->inner && event->type == TKUI_DIALOG_FINISHED)
    {
        ++value->finished;
        CHECK(tkui_get_enabled(value->outer));
        CHECK(!tkui_get_enabled(value->owner));
        queue_event(value->outer, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
    }
}

/**
 * @brief Tests both combinations of nested sync/async displays without its own second runner.
 * @return Returns nothing; after inner only the outer dialog is restored.
 */
static void test_async_mixed(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    mixed_dialog_case value = { 0 };
    value.owner = tkui_window_create_utf8(app, "owner", 180, 120);
    value.outer = tkui_dialog_create_utf8(app, value.owner, "outer", 180, 120);
    value.inner = tkui_dialog_create_utf8(app, value.outer, "inner", 180, 120);
    CHECK(app && value.owner && value.outer && value.inner);
    tkui_window_show(value.owner);
    CHECK(tkui_window_show_dialog_async(value.outer, value.owner) == TKUI_OK);
    queue_event(value.inner, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
    CHECK(tkui_window_show_dialog(value.inner, value.outer) == TKUI_DIALOG_CANCEL);
    CHECK(value.outer->modal_active && tkui_get_enabled(value.outer));
    CHECK(!tkui_get_enabled(value.owner));
    CHECK(tkui_window_set_dialog_result(value.outer, TKUI_DIALOG_OK) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value.outer, mixed_receive, &value, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value.inner, mixed_receive, &value, NULL) == TKUI_OK);
    queue_event(value.outer, SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
    CHECK(tkui_window_show_dialog(value.outer, value.owner) == TKUI_DIALOG_CANCEL);
    CHECK(value.started && value.finished == 1 && value.closes == 2);
    CHECK(tkui_get_enabled(value.owner));
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks for async start errors and rollbacks of all snapshot/show selection failure points.
 * @return Returns nothing; fail leaves no locks, SDK modal and FINISHED.
 */
static void test_async_failures(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner = tkui_window_create_utf8(app, "owner", 180, 120);
    tkui_window *dialog = tkui_dialog_create_utf8(app, owner, "dialog", 180, 120);
    int allocation, succeeded = 0;
    CHECK(app && owner && dialog);
    tkui_window_show(owner);
    CHECK(tkui_window_show_dialog_async(NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_show_dialog_async(tkui_window_root(dialog), owner) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_show_dialog_async(dialog, dialog) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_begin_update(owner) == TKUI_OK);
    CHECK(tkui_window_show_dialog_async(dialog, owner) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(owner) == TKUI_OK);
    for (allocation = 0; allocation < 100; ++allocation)
    {
        tkui_status status;
        tkui_test_fail_allocations_after((size_t)allocation);
        status = tkui_window_show_dialog_async(dialog, owner);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(tkui_window_set_dialog_result(dialog, TKUI_DIALOG_OK) == TKUI_OK);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(!dialog->modal_active && !dialog->public_modal && !dialog->state.visible);
        CHECK(tkui_get_enabled(owner));
        CHECK(!(SDL_GetWindowFlags((SDL_Window *)tkui_native_handle(dialog)) & SDL_WINDOW_MODAL));
    }
    CHECK(succeeded);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks synchronous and asynchronous SDL dialogs, input, and inter-application snapshots.
 * @return Zero for success, one for failure.
 */
int main(void)
{
    int action;
    for (action = 0; action < 10; ++action)
    {
        test_public_run(action);
    }
#ifdef TACTIK_SDL_APP_TEXT
    for (action = 10; action < 21; ++action)
    {
        test_public_run(action);
    }
#endif
    test_public_validation();
    for (action = 0; action < 12; ++action)
    {
        test_async_run(action);
    }
    test_async_nested();
    test_async_mixed();
    test_async_failures();
    return failures ? 1 : 0;
}
