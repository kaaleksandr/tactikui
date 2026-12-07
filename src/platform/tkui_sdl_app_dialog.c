/** @file tkui_sdl_app_dialog.c @brief The owner input queue of the system SDL dialog. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>

/**
 * @brief Assigns the logical and system SDL owner of the window without loops and modal reentry.
 * @param window Live UI thread window; not NULL, ownership is not passed.
 * @param owner Live window of the same app or NULL; borrowed until app is deleted.
 * @return OK or argument/stream/SDK error; failure retains previous owner.
 */
tkui_status tkui_window_set_owner(tkui_window *window, tkui_window *owner)
{
    tkui_status status = tkui_sdl_app_widget_check(window);
    tkui_window *ancestor;
    void *native = NULL, *parent = NULL;
    tkui_sdl_app_sdk_guard guard;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (window->state.kind != TKUI_WINDOW || window->modal_active || window->public_modal ||
        (owner && (tkui_sdl_app_widget_check(owner) != TKUI_OK ||
                   owner->state.kind != TKUI_WINDOW || owner->state.app != window->state.app)))
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (ancestor = owner; ancestor; ancestor = ancestor->dialog_owner)
    {
        if (ancestor == window)
        {
            return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    guard = tkui_sdl_app_sdk_enter(window->state.app);
    if (tkui_sdl_window_native_handle(window->native, &native) != TKUI_SDL_OK ||
        (owner && tkui_sdl_window_native_handle(owner->native, &parent) != TKUI_SDL_OK) ||
        !SDL_SetWindowParent((SDL_Window *)native, (SDL_Window *)parent))
    {
        status = TKUI_ERROR_PLATFORM;
    }
    else
    {
        window->dialog_owner = owner;
    }
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    return tkui_sdl_app_remember(window->state.app, status);
}

/**
 * @brief Returns a live assigned owner without holding the system window.
 * @param window Live UI thread window; NULL returns NULL.
 * @return Borrowed owner or NULL when deleted, in the wrong window or thread.
 */
tkui_window *tkui_window_get_owner(const tkui_window *window)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)window) != TKUI_OK ||
        window->state.kind != TKUI_WINDOW)
    {
        return NULL;
    }
    return window->dialog_owner && !window->dialog_owner->state.dead ? window->dialog_owner : NULL;
}

/**
 * @brief Creates a hidden SDL dialog with its own UTF-8 copy of the header.
 * @param app A live UI thread application; not NULL, owns the returned window.
 * @param owner Live window app is either NULL; borrows, does not become the parent of the tree.
 * @param title Strict UTF-8 with zero up to 65536 bytes; not NULL, copied.
 * @param width Client width 1..16000 DIP.
 * @param height Client height 1..16000 DIP.
 * @return The hidden window is owned by the app or NULL; error is written to the app.
 */
tkui_window *tkui_dialog_create_utf8(
    tkui_app *app, tkui_window *owner, const char *title, int width, int height)
{
    tkui_window *window;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return NULL;
    }
    if (owner && (tkui_sdl_app_widget_check(owner) != TKUI_OK || owner->state.kind != TKUI_WINDOW ||
                  owner->state.app != app))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    window = tkui_window_create_utf8(app, title, width, height);
    if (window)
    {
        status = tkui_window_set_flags(window, 0);
        if (status == TKUI_ERROR_UNSUPPORTED)
        {
            /* Outside Windows, the buttons are managed by compositor; the size of the dialog is fixed via SDL. */
            status = tkui_window_set_flags(
                window, TKUI_WINDOW_MINIMIZE_BUTTON | TKUI_WINDOW_MAXIMIZE_BUTTON);
        }
        if (status != TKUI_OK || tkui_window_set_owner(window, owner) != TKUI_OK)
        {
            tkui_status failure = tkui_app_last_status(app);
            tkui_window_destroy(window);
            tkui_sdl_app_remember(app, failure);
            return NULL;
        }
        window->dialog_window = 1;
    }
    return window;
}

/**
 * @brief Saves the result of the window and requests the reversible end of the public view.
 * @param window Live UI thread window; not NULL, borrowed.
 * @param result The value NONE..NO; NONE does not end the mode display.
 * @return OK or argument/stream error; reject retains the previous result.
 */
tkui_status tkui_window_set_dialog_result(tkui_window *window, tkui_dialog_result result)
{
    tkui_status status = tkui_sdl_app_widget_check(window);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (window->state.kind != TKUI_WINDOW || result < TKUI_DIALOG_NONE || result > TKUI_DIALOG_NO)
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    window->dialog_result = result;
    if (window->public_modal && window->modal_active && result != TKUI_DIALOG_NONE)
    {
        return tkui_window_close(window);
    }
    return tkui_sdl_app_remember(window->state.app, TKUI_OK);
}

/**
 * @brief Reads the output of the window, including tombstone after system resources are removed.
 * @param window App window record of current UI thread or NULL; app still exists.
 * @return The saved result is either NONE if type/stream/NULL is incorrect.
 */
tkui_dialog_result tkui_window_get_dialog_result(const tkui_window *window)
{
    if (!window || tkui_sdl_check_thread() != TKUI_SDL_OK || window->state.kind != TKUI_WINDOW)
    {
        return TKUI_DIALOG_NONE;
    }
    return window->dialog_result;
}

/**
 * @brief Assigns a response to the normal SDL button, keeping it for non-modal CLICK.
 * @param button Live TKUI_BUTTON UI thread; not NULL, borrowed.
 * @param result NONE..NO; NONE unremarks the assignment.
 * @return OK or argument/stream error without changing the assignment.
 */
tkui_status tkui_button_set_dialog_result(tkui_widget *button, tkui_dialog_result result)
{
    tkui_status status = tkui_sdl_app_widget_check(button);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (button->state.kind != TKUI_BUTTON || result < TKUI_DIALOG_NONE || result > TKUI_DIALOG_NO)
    {
        return tkui_sdl_app_remember(button->state.app, TKUI_ERROR_ARGUMENT);
    }
    button->dialog_result = result;
    return tkui_sdl_app_remember(button->state.app, TKUI_OK);
}

/**
 * @brief Reads the assigned response of the available regular button record.
 * @param button Live TKUI_BUTTON of the UI thread or NULL; ownership is retained.
 * @return The assigned response is either NONE for an incorrect/deleted button or stream.
 */
tkui_dialog_result tkui_button_get_dialog_result(const tkui_widget *button)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)button) != TKUI_OK ||
        button->state.kind != TKUI_BUTTON)
    {
        return TKUI_DIALOG_NONE;
    }
    return button->dialog_result;
}

/**
 * @brief Assigns the normal Enter/Escape button only in the same logical window.
 * @param window Live UI thread window; not NULL, borrowed.
 * @param button Live TKUI_BUTTON of the same window or NULL to un-assign.
 * @param cancel A non-zero value selects Escape and assigns CANCEL to the previous NONE.
 * @return OK or argument/stream error; failure does not change the button ID and result.
 */
static tkui_status dialog_set_button(tkui_window *window, tkui_widget *button, int cancel)
{
    tkui_status status = tkui_sdl_app_widget_check(window);
    tkui_widget_id id;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (window->state.kind != TKUI_WINDOW ||
        (button &&
         (tkui_sdl_app_widget_check(button) != TKUI_OK || button->state.kind != TKUI_BUTTON ||
          tkui_core_tree_root(&tkui_sdl_app_tree, button) != window)))
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    id = button ? button->state.id : TKUI_WIDGET_ID_NONE;
    if (cancel)
    {
        window->dialog_cancel = id;
        if (button && button->dialog_result == TKUI_DIALOG_NONE)
        {
            button->dialog_result = TKUI_DIALOG_CANCEL;
        }
    }
    else
    {
        window->dialog_accept = id;
    }
    return tkui_sdl_app_remember(window->state.app, TKUI_OK);
}

/**
 * @brief Assigns the confirmation button of the window without changing its response and layout.
 * @param window Live UI thread window; not NULL, borrowed.
 * @param button The normal button of the same window or NULL; ownership is retained.
 * @return OK or argument/stream error; Enter gives way to active editor, popup, and buttons.
 */
tkui_status tkui_window_set_accept_button(tkui_window *window, tkui_widget *button)
{
    return dialog_set_button(window, button, 0);
}

/**
 * @brief Returns the saved confirmation button by a persistent ID.
 * @param window Live UI thread window or NULL; borrowed.
 * @return A borrowed button is either NULL after being deleted/unassigned or in case of error.
 */
tkui_widget *tkui_window_get_accept_button(const tkui_window *window)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)window) != TKUI_OK ||
        window->state.kind != TKUI_WINDOW)
    {
        return NULL;
    }
    return (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->dialog_accept);
}

/**
 * @brief Assigns the Escape button, selecting CANCEL only if the previous response was NONE.
 * @param window Live UI thread window; not NULL, borrowed.
 * @param button The normal button of the same window or NULL; ownership is retained.
 * @return OK or argument/stream error; popup/IME and incomplete gesture get Escape earlier.
 */
tkui_status tkui_window_set_cancel_button(tkui_window *window, tkui_widget *button)
{
    return dialog_set_button(window, button, 1);
}

/**
 * @brief Returns the saved undo button by a persistent ID.
 * @param window Live UI thread window or NULL; borrowed.
 * @return A borrowed button is either NULL after being deleted/unassigned or in case of error.
 */
tkui_widget *tkui_window_get_cancel_button(const tkui_window *window)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)window) != TKUI_OK ||
        window->state.kind != TKUI_WINDOW)
    {
        return NULL;
    }
    return (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->dialog_cancel);
}

/** @brief Borrowing window and start of synchronous display in SDL nanoseconds. */
typedef struct dialog_input_scope
{
    SDL_Window *window;
    uint64_t started;
} dialog_input_scope;

/**
 * @brief Removes only the owner input that was made during the system dialog.
 * @param context Borrowed dialog_input_scope before returning FilterEvents; not NULL.
 * @param event Borrowed SDL queue record; not NULL, not changing.
 * @return false for blocked input, true for other records with the previous order.
 */
static bool SDLCALL dialog_keep_event(void *context, SDL_Event *event)
{
    const dialog_input_scope *scope = (const dialog_input_scope *)context;
    if (event->common.timestamp < scope->started)
    {
        return true;
    }
    switch (event->type)
    {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_TEXT_EDITING:
        case SDL_EVENT_TEXT_EDITING_CANDIDATES:
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_MOUSE_WHEEL:
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_CANCELED:
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP:
        case SDL_EVENT_PEN_BUTTON_DOWN:
        case SDL_EVENT_PEN_BUTTON_UP:
        case SDL_EVENT_PEN_MOTION:
        case SDL_EVENT_PEN_AXIS:
        case SDL_EVENT_DROP_BEGIN:
        case SDL_EVENT_DROP_FILE:
        case SDL_EVENT_DROP_TEXT:
        case SDL_EVENT_DROP_COMPLETE:
        case SDL_EVENT_DROP_POSITION:
            return SDL_GetWindowFromEvent(event) != scope->window;
        default:
            /* CLOSE/QUIT, focus, resize and system notifications are needed by a normal runner. */
            return true;
    }
}

/**
 * @brief Removes pending system messages and eliminates the owner's deferred input.
 * @param native Borrowed from SDL_Window owner or NULL for non-modal display.
 * @param started Start time of display by SDL_GetTicksNS, in nanoseconds; not the time of creation of options.
 * @return Nothing is returned; no TUI memory is allocated, no public callbacks are called.
 */
void tkui_sdl_app_dialog_discard_input(void *native, uint64_t started)
{
    dialog_input_scope scope = { (SDL_Window *)native, started };
    if (native)
    {
        /* Even an immediate SDK callback can leave OS messages still outside the SDL queue. */
        SDL_PumpEvents();
        SDL_FilterEvents(dialog_keep_event, &scope);
    }
}
