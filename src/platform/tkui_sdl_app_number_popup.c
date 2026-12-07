/** @file tkui_sdl_app_number_popup.c @brief The COMPACT popup lifecycle of the public SDL NumberBox. */
#include "tkui_sdl_app_number_internal.h"
#include "tkui_sdl_app_combo_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_number_panel.h"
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
 * @brief Reads the permissible directions of the single numerical model.
 * @param widget A live NumberBox with editor, not NULL.
 * @return Bits 1=down, 2=up; read-only/disabled return zero.
 */
static unsigned popup_available(tkui_widget *widget)
{
    if (tkui_edit_model_is_read_only(widget->edit->model) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget))
    {
        return 0;
    }
    return (tkui_core_number_can_step(&widget->state.number, -1) ? 1u : 0u) |
           (tkui_core_number_can_step(&widget->state.number, 1) ? 2u : 0u);
}

/**
 * @brief Closes the popup until the field, owner or application is released.
 * @param app A non-null, live application on its UI thread.
 * @return OK or SDK error with retention of ownership for replay.
 */
tkui_status tkui_sdl_app_number_popup_cancel(tkui_app *app)
{
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    if (!app->number_popup)
    {
        app->number_active = NULL;
        return TKUI_OK;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    status = popup_status(tkui_sdl_number_panel_destroy(app->number_popup));
    if (status == TKUI_OK)
    {
        app->number_popup = NULL;
        app->number_active = NULL;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

/**
 * @brief Cancels the popup of the changing anchor or any of its parent.
 * @param root The root of the live/close branch, not NULL.
 * @return OK or SDK error; does not generate user events.
 */
tkui_status tkui_sdl_app_number_popup_cancel_branch(tkui_widget *root)
{
    tkui_widget *node;
    for (node = root->state.app->number_active; node; node = node->state.parent)
    {
        if (node == root)
        {
            return tkui_sdl_app_number_popup_cancel(root->state.app);
        }
    }
    return TKUI_OK;
}

/**
 * @brief Creates and displays a numeric bar relative to the current owner window.
 * @param widget A live NumberBox under an external lifetime guard, not NULL.
 * @return OK or error; the custom OOM preparation saves the previous popup/model/image.
 *     Reopening the same field closes the popup; SDK undoes have no general rebound.
 */
tkui_status tkui_sdl_app_number_popup_open(tkui_widget *widget)
{
    tkui_app *app = widget->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_sdl_number_panel *candidate = NULL;
    tkui_number_appearance appearance = {
        &app->state.effective_theme, &widget->state.style, 1, app->state.high_contrast, 0
    };
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    int64_t x, y;
    if (app->number_active == widget)
    {
        return tkui_sdl_app_number_popup_cancel(app);
    }
    if (widget->state.number.spin_placement != TKUI_NUMBER_SPIN_COMPACT ||
        tkui_edit_model_is_read_only(widget->edit->model) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL))
    {
        return TKUI_OK;
    }
    if (window->size.pixel_width <= 0 || window->size.pixel_height <= 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    x = ((int64_t)widget->state.layout_bounds.right - tkui_sdl_app_px(window, 32)) *
        window->size.width / window->size.pixel_width;
    y = (int64_t)widget->state.layout_bounds.bottom * window->size.height /
        window->size.pixel_height;
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    status = popup_status(tkui_sdl_number_panel_create(window->native,
                                                       (int)x,
                                                       (int)y,
                                                       &appearance,
                                                       popup_available(widget),
                                                       app->state.animate_controls,
                                                       &candidate));
    if (status == TKUI_OK)
    {
        /* Show can allocate a mapped framebuffer; the previous ownership is not changed yet. */
        status = popup_status(tkui_sdl_number_panel_show(candidate));
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel(app->state.menu_active);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_combo_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_picker_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_number_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        app->number_active = widget;
        app->number_popup = candidate;
        app->number_anchor = widget->state.layout_bounds;
    }
    else
    {
        tkui_sdl_number_panel_destroy(candidate);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

/**
 * @brief Confirms anchor and system policies before rendering the panel.
 * @param app Live application under SDK guard, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum of next frame; NULL is allowed.
 * @return OK or error; changed geometry/theme or unavailable anchor closes popup.
 */
tkui_status tkui_sdl_app_number_popup_frame(tkui_app *app, uint64_t now, uint64_t *deadline)
{
    tkui_widget *widget = app->number_active;
    tkui_window *window;
    tkui_sdl_number_panel *panel = app->number_popup;
    tkui_status status;
    if (!widget || !panel)
    {
        return TKUI_OK;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    if (widget->state.dead || !widget->edit ||
        widget->state.number.spin_placement != TKUI_NUMBER_SPIN_COMPACT ||
        tkui_edit_model_is_read_only(widget->edit->model) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL) ||
        window->input.focused != widget->state.id ||
        memcmp(&app->number_anchor, &widget->state.layout_bounds, sizeof(app->number_anchor)) ||
        memcmp(&panel->theme, &app->state.effective_theme, sizeof(panel->theme)) ||
        memcmp(&panel->style, &widget->state.style, sizeof(panel->style)) ||
        panel->high_contrast != app->state.high_contrast ||
        panel->animate != app->state.animate_controls)
    {
        return tkui_sdl_app_number_popup_cancel(app);
    }
    status = popup_status(tkui_sdl_number_panel_available(panel, popup_available(widget)));
    if (status == TKUI_OK)
    {
        status = popup_status(tkui_sdl_number_panel_frame(panel, now, deadline));
    }
    return status;
}

/**
 * @brief Returns the edit/Tab owner after closing a popup with keyboard focus.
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
 * @brief Deliveres a popup command under lifetime guard and cancels the panel on external input.
 * @param app A non-null, live application on its UI thread.
 * @param event Borrowed SDL snapshot, not NULL.
 * @param handled Required event absorption output, not NULL.
 * @return OK or error; after a numeric callback the previous panel is not used.
 */
tkui_status tkui_sdl_app_number_popup_event(tkui_app *app,
                                            const tkui_sdl_event *event,
                                            int *handled)
{
    tkui_widget *widget = app->number_active;
    tkui_sdl_number_panel *panel = app->number_popup;
    tkui_window *window;
    tkui_status status = TKUI_OK;
    *handled = 0;
    if (!widget || !panel)
    {
        return TKUI_OK;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    if (event->window == window->native && event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        int visible, focused;
        if (tkui_sdl_window_input_state(panel->native, &visible, &focused) == TKUI_SDL_OK &&
            focused)
        {
            /* Passing the keyboard to your popup does not complete numeric editing. */
            *handled = 1;
            return TKUI_OK;
        }
        return tkui_sdl_app_number_popup_cancel(app);
    }
    if (event->window == panel->native ||
        (event->window == window->native && event->type == TKUI_SDL_EVENT_KEY_DOWN))
    {
        tkui_sdl_event local = *event;
        tkui_sdl_app_sdk_guard guard;
        unsigned actions = 0;
        int relay = event->type == TKUI_SDL_EVENT_TEXT ||
                    event->type == TKUI_SDL_EVENT_COMPOSITION ||
                    (event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key != TKUI_SDL_KEY_ESCAPE &&
                     event->key != TKUI_SDL_KEY_UP && event->key != TKUI_SDL_KEY_DOWN &&
                     event->key != TKUI_SDL_KEY_PAGE_UP && event->key != TKUI_SDL_KEY_PAGE_DOWN);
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
        status = popup_status(tkui_sdl_number_panel_handle(panel, &local, &actions));
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && (relay || (actions & TKUI_NUMBER_PANEL_CANCEL)))
        {
            status = tkui_sdl_app_number_popup_cancel(app);
            if (status == TKUI_OK && relay)
            {
                status = popup_relay(window, event);
            }
        }
        else if (status == TKUI_OK && (actions & (TKUI_NUMBER_PANEL_DOWN | TKUI_NUMBER_PANEL_UP)))
        {
            status = tkui_sdl_app_number_step(widget,
                                              actions & TKUI_NUMBER_PANEL_UP ? 1 : -1,
                                              (actions & TKUI_NUMBER_PANEL_LARGE) != 0);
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
        status = tkui_sdl_app_number_popup_cancel(app);
    }
    return status;
}
