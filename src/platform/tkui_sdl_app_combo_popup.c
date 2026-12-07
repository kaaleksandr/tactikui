/** @file tkui_sdl_app_combo_popup.c @brief The public lifecycle of the uncovered SDL ComboBox. */
#include "tkui_sdl_app_combo_internal.h"
#include "tkui_sdl_app_number_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_combo_panel.h"
#include "tkui_sdl_app_picker_internal.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Converts the SDL service errors to a public status.
 * @param status The result of the SDL operation.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM.
 */
static tkui_status popup_status(tkui_sdl_status status)
{
    switch (status)
    {
        case TKUI_SDL_OK:
            return TKUI_OK;
        case TKUI_SDL_ARGUMENT:
        case TKUI_SDL_BUSY:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_SDL_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_SDL_THREAD:
            return TKUI_ERROR_THREAD;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Releases the active panel before removing the anchor/window.
 * @param app A non-null, live application on its UI thread.
 * @return OK or SDK error; if failed, ownership remains for re-unreply.
 */
tkui_status tkui_sdl_app_combo_popup_cancel(tkui_app *app)
{
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    if (!app->combo_popup)
    {
        app->combo_active = NULL;
        return TKUI_OK;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_sdl_combo_panel_destroy(app->combo_popup);
    if (status == TKUI_OK)
    {
        if (app->combo_active && app->combo_active->edit)
        {
            tkui_widget *widget = app->combo_active;
            tkui_window *owner = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
            if (!widget->state.dead && !owner->state.dead)
            {
                owner->combo_restore_focus = widget->state.id;
            }
            tkui_core_combo_search_reset(&app->combo_active->edit->combo_search);
            app->combo_active->edit->combo_composing = 0;
        }
        app->combo_popup = NULL;
        app->combo_active = NULL;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

/**
 * @brief Cancels the panel when an anchor or its parent is changed/deleted.
 * @param root A live or closing branch of the UI thread, not NULL.
 * @return OK or SDK error; no selection events.
 */
tkui_status tkui_sdl_app_combo_popup_cancel_branch(tkui_widget *root)
{
    tkui_widget *node;
    for (node = root->state.app->combo_active; node; node = node->state.parent)
    {
        if (node == root)
        {
            return tkui_sdl_app_combo_popup_cancel(root->state.app);
        }
    }
    return TKUI_OK;
}

/**
 * @brief Prepares popup relative to owner and replaces the previous panel only after preparation.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @param toggle Closes the re-expansion of the same field when it is non-zero.
 * @return OK or error; custom OOM preparation saves previous popup/model/snapshot.
 *     Empty/hidden/disabled list does not create panel; SDK/IME errors do not promise session
 *     rollback.
 */
tkui_status tkui_sdl_app_combo_popup_open(tkui_widget *widget, int toggle)
{
    tkui_app *app = widget->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_sdl_combo_view_options options = { 0 };
    tkui_sdl_combo_panel *candidate = NULL;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    int visible, focused;
    int64_t x, y;
    if (app->combo_active == widget)
    {
        return toggle ? tkui_sdl_app_combo_popup_cancel(app) : TKUI_OK;
    }
    if (!widget->combo_items.count || !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL))
    {
        return TKUI_OK;
    }
    if (tkui_sdl_window_input_state(window->native, &visible, &focused) != TKUI_SDL_OK ||
        window->size.pixel_width <= 0 || window->size.pixel_height <= 0)
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (!visible)
    {
        return TKUI_OK;
    }
    options.theme = &app->state.effective_theme;
    options.style = &widget->state.style;
    options.path = widget->edit->path;
    options.face = widget->edit->face;
    options.high_contrast = app->state.high_contrast;
    options.animate = app->state.animate_controls;
    options.max_rows = widget->state.combo.max_visible_items;
    options.minimum_width = widget->state.layout_bounds.right - widget->state.layout_bounds.left;
    if (options.minimum_width < 1)
    {
        options.minimum_width = 1;
    }
    options.selected = widget->state.combo.index;
    options.alignment = (tkui_text_alignment)widget->state.text_align;
    x = (int64_t)widget->state.layout_bounds.left * window->size.width / window->size.pixel_width;
    y = (int64_t)widget->state.layout_bounds.bottom * window->size.height /
        window->size.pixel_height;
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_sdl_combo_panel_create(
        window->native, (int)x, (int)y, &widget->combo_items, &options, &candidate);
    if (status == TKUI_OK)
    {
        /* Show reconciles viewport and framebuffer: even the last OOM keeps the previous panel. */
        status = tkui_sdl_combo_panel_show(candidate);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_edit_control_focus(widget->edit->control, 0);
        if (status == TKUI_OK)
        {
            /* First stop owner IME, then allow candidate input. */
            widget->edit->focused = 0;
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel(app->state.menu_active);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_number_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_picker_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_combo_popup_cancel(app);
    }
    if (status == TKUI_OK && widget->state.combo.text_search_enabled)
    {
        /* SDL input is enabled after the previous panels are deleted; the own memory is already prepared. */
        status = popup_status(tkui_sdl_text_input(candidate->native, 1, NULL, 0));
    }
    if (status == TKUI_OK)
    {
        tkui_core_combo_search_reset(&widget->edit->combo_search);
        widget->edit->combo_composing = 0;
        app->combo_active = widget;
        app->combo_popup = candidate;
        app->combo_anchor = widget->state.layout_bounds;
        app->combo_revision = widget->combo_items.revision;
    }
    else
    {
        tkui_sdl_combo_panel_destroy(candidate);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

/**
 * @brief Checks the snapshot for updating before each frame, then updates the transitions.
 * @param app Live application under SDK guard, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum frame time.
 * @return OK or error; the outdated snapshot is cancelled without changing the selection.
 */
tkui_status tkui_sdl_app_combo_popup_frame(tkui_app *app, uint64_t now, uint64_t *deadline)
{
    tkui_widget *widget = app->combo_active;
    tkui_sdl_combo_panel *panel = app->combo_popup;
    tkui_window *window;
    if (!widget || !panel)
    {
        return TKUI_OK;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    if (widget->state.dead || !widget->edit ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL) ||
        window->input.focused != widget->state.id ||
        app->combo_revision != widget->combo_items.revision ||
        memcmp(&app->combo_anchor, &widget->state.layout_bounds, sizeof(app->combo_anchor)) ||
        memcmp(&panel->view->theme, &app->state.effective_theme, sizeof(panel->view->theme)) ||
        memcmp(&panel->view->style, &widget->state.style, sizeof(panel->view->style)) ||
        panel->view->alignment != (tkui_text_alignment)widget->state.text_align ||
        panel->view->high_contrast != app->state.high_contrast ||
        panel->view->animate != app->state.animate_controls)
    {
        return tkui_sdl_app_combo_popup_cancel(app);
    }
    return tkui_sdl_combo_panel_frame(panel, now, deadline);
}

/**
 * @brief Returns Tab/loss of focus to the owner after closing a popup with keyboard focus.
 * @param window A live window under an external lifetime guard, not NULL.
 * @param event Borrowing key, text, or focus loss is not NULL.
 * @return OK or router/controller error; callbacks may close the window.
 */
static tkui_status popup_relay(tkui_window *window, const tkui_sdl_event *event)
{
    tkui_sdl_event local = *event;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(window->state.app);
    tkui_status status;
    local.window = window->native;
    if (event->type != TKUI_SDL_EVENT_FOCUS_LOST)
    {
        /* The command came from a focused child panel of the same shape. */
        window->input.keyboard_active = 1;
    }
    window->input_status = TKUI_OK;
    status = popup_status(tkui_sdl_input_handle(&window->input, &local));
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    return status == TKUI_OK ? window->input_status : status;
}

/**
 * @brief Restores the logical focus after a delayed keyboard focus return from a popup.
 * @param app A non-null, live application.
 * @param event Borrowed snapshot, not NULL; interested in FOCUS_GAINED owner window.
 * @return OK or router error; explicit focus of another element is retained.
 */
static tkui_status restore_focus(tkui_app *app, const tkui_sdl_event *event)
{
    tkui_window *window;
    if (event->type != TKUI_SDL_EVENT_FOCUS_GAINED)
    {
        return TKUI_OK;
    }
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (!window->state.dead && window->native == event->window && window->combo_restore_focus)
        {
            tkui_widget_id id = window->combo_restore_focus;
            tkui_widget *widget;
            tkui_sdl_app_sdk_guard guard;
            tkui_status status;
            window->combo_restore_focus = 0;
            widget = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, id);
            if (window->input.focused || !widget ||
                !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
                !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL))
            {
                return TKUI_OK;
            }
            tkui_sdl_app_dispatch_begin(app);
            guard = tkui_sdl_app_sdk_enter(app);
            status = popup_status(tkui_sdl_input_focus(&window->input, id));
            tkui_sdl_app_sdk_leave(app, guard);
            return tkui_sdl_app_dispatch_end(app, status);
        }
    }
    return TKUI_OK;
}

/**
 * @brief Deliver input to the active snapshot and closes it until callbacks are selected.
 * @param app A non-null, live application on its UI thread.
 * @param event Borrowed SDL snapshot, not NULL.
 * @param handled A mandatory event absorption output.
 * @return OK or error; after callback the old popup is not used.
 */
tkui_status tkui_sdl_app_combo_popup_event(tkui_app *app, const tkui_sdl_event *event, int *handled)
{
    tkui_widget *widget = app->combo_active;
    tkui_sdl_combo_panel *panel = app->combo_popup;
    tkui_window *window;
    tkui_status status = TKUI_OK;
    *handled = 0;
    if (!widget || !panel)
    {
        return restore_focus(app, event);
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    if (app->combo_revision != widget->combo_items.revision)
    {
        *handled = event->window == panel->native;
        return tkui_sdl_app_combo_popup_cancel(app);
    }
    if (event->window == window->native && event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        int visible, focused;
        if (tkui_sdl_window_input_state(panel->native, &visible, &focused) == TKUI_SDL_OK &&
            focused)
        {
            /* Passing the keyboard to its popup keeps the logical focus of the ComboBox. */
            *handled = 1;
            return TKUI_OK;
        }
        return tkui_sdl_app_combo_popup_cancel(app);
    }
    if (event->window == panel->native ||
        (event->window == window->native &&
         (event->type == TKUI_SDL_EVENT_KEY_DOWN || event->type == TKUI_SDL_EVENT_TEXT ||
          event->type == TKUI_SDL_EVENT_COMPOSITION)))
    {
        tkui_sdl_event local = *event;
        tkui_sdl_app_sdk_guard guard;
        int command = -1;
        int relay = event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key == TKUI_SDL_KEY_TAB;
        if (event->type == TKUI_SDL_EVENT_FOCUS_LOST)
        {
            int visible, focused;
            relay =
                tkui_sdl_window_input_state(window->native, &visible, &focused) == TKUI_SDL_OK &&
                !focused;
        }
        local.window = panel->native;
        *handled = 1;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        if (event->type == TKUI_SDL_EVENT_TEXT)
        {
            status = tkui_sdl_app_combo_search(widget, event->text);
        }
        else if (event->type == TKUI_SDL_EVENT_COMPOSITION)
        {
            widget->edit->combo_composing =
                widget->state.combo.text_search_enabled && event->text && *event->text;
        }
        else if (event->type == TKUI_SDL_EVENT_KEY_DOWN && widget->edit->combo_composing)
        {
            /* Enter/Escape/arrows serves the system selection of the candidate, not the panel. */
            relay = 0;
        }
        else if (event->type == TKUI_SDL_EVENT_KEY_DOWN && (event->modifiers & TKUI_SDL_MOD_ALT) &&
                 (event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_DOWN))
        {
            command = -2;
        }
        else
        {
            status = tkui_sdl_combo_panel_handle(panel, &local, &command);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && (relay || command != -1))
        {
            status = tkui_sdl_app_combo_popup_cancel(app);
            if (status == TKUI_OK && command >= 0)
            {
                status = tkui_sdl_app_combo_accept(widget, command);
            }
            else if (status == TKUI_OK && relay)
            {
                status = popup_relay(window, event);
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
    if (event->type == TKUI_SDL_EVENT_SETTINGS_CHANGED ||
        (event->window && event->type == TKUI_SDL_EVENT_POINTER_DOWN) ||
        (event->window == window->native &&
         (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN ||
          event->type == TKUI_SDL_EVENT_RESIZED || event->type == TKUI_SDL_EVENT_SCALE_CHANGED)))
    {
        *handled = event->type == TKUI_SDL_EVENT_POINTER_DOWN;
        status = tkui_sdl_app_combo_popup_cancel(app);
    }
    return status;
}
