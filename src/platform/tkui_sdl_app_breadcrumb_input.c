/** @file tkui_sdl_app_breadcrumb_input.c @brief Mouse, keyboard and menu ancestors SDL BreadcrumbBar. */
#include "tkui_sdl_app_breadcrumb_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_events.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

void tkui_sdl_app_breadcrumb_cancel(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    if (node->state.pressed || node->breadcrumb->key_pressed ||
        window->input.captured == node->state.id)
    {
        ++node->breadcrumb->input_serial;
    }
    node->breadcrumb->pressed = TKUI_CORE_BREADCRUMB_NONE;
    node->breadcrumb->key_pressed = 0;
    node->state.pressed = 0;
    if (window->input.captured == node->state.id)
    {
        int native_capture = window->input.native_capture;
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(node->state.app);
        window->input.captured = 0;
        window->input.native_capture = 0;
        if (native_capture)
        {
            tkui_sdl_window_capture_pointer(window->native, 0);
        }
        tkui_sdl_app_sdk_leave(node->state.app, guard);
    }
}

/**
 * @brief Finds the target by the current snapshot and SDL coordinates, taking into account the window scale.
 * @param node A live path string, not NULL.
 * @param window Live window router, not NULL.
 * @param x Horizontal coordinate in SDL units.
 * @param y Vertical coordinate in SDL units.
 * @return The source index, OVERFLOW or NONE on failure.
 */
static int breadcrumb_hit(tkui_widget *node, tkui_window *window, float x, float y)
{
    int32_t px, py;
    if (!tkui_core_point_to_pixels(x,
                                   y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &px,
                                   &py))
    {
        return TKUI_CORE_BREADCRUMB_NONE;
    }
    return tkui_sdl_breadcrumb_view_hit(node->breadcrumb->view, px, py);
}

int tkui_sdl_app_breadcrumb_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int available, active;
    if (!resource || !resource->view)
    {
        return 0;
    }
    available = !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    resource->hover =
        available && node->state.hover && window->input.pointer_valid
            ? breadcrumb_hit(node, window, window->input.pointer_x, window->input.pointer_y)
            : TKUI_CORE_BREADCRUMB_NONE;
    if (!available || reset || (!resource->key_pressed && window->input.captured != node->state.id))
    {
        tkui_sdl_app_breadcrumb_cancel(node);
    }
    active = tkui_sdl_breadcrumb_view_motion(resource->view,
                                             resource->hover,
                                             resource->pressed,
                                             available,
                                             !reset && node->state.app->state.animate_controls,
                                             (uint32_t)now);
    if (active || resource->motion_active || reset)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    resource->motion_active = active;
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return active;
}

/**
 * @brief Returns independent text and data paths after the gesture is completed.
 * @param node Live source under lifetime guard outside SDK guard, not NULL.
 * @param index The checked base index from zero.
 * @return OK or MEMORY; callback can change path or destroy source.
 */
static tkui_status breadcrumb_emit(tkui_widget *node, int index)
{
    tkui_binding *binding = node->state.binding;
    tkui_combo_model *model = &node->breadcrumb->model;
    tkui_app *app = node->state.app;
    char *text;
    wchar_t *wide = NULL;
    void *data;
    size_t bytes;
    if (!binding || index < 0 || index >= model->count)
    {
        return TKUI_OK;
    }
    bytes = strlen(model->items[index].text) + 1;
    text = (char *)tkui_alloc(bytes);
    if (!text)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(text, model->items[index].text, bytes);
    data = model->items[index].data;
    if (binding->handler)
    {
        size_t units = tkui_utf8_to_wide(text, NULL, 0);
        wide =
            units <= SIZE_MAX / sizeof(*wide) ? (wchar_t *)tkui_alloc(units * sizeof(*wide)) : NULL;
        if (!wide)
        {
            tkui_free(text);
            return TKUI_ERROR_MEMORY;
        }
        tkui_utf8_to_wide(text, wide, units);
    }
    if (binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = TKUI_BREADCRUMB_ITEM_CLICKED;
        event.source = node;
        event.index = event.value = index;
        event.text = text;
        event.data = data;
        tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
    }
    else if (binding->handler)
    {
        tkui_event event = { 0 };
        event.type = TKUI_BREADCRUMB_ITEM_CLICKED;
        event.source = node;
        event.index = event.value = index;
        event.text = wide;
        event.data = data;
        tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
    }
    tkui_free(wide);
    tkui_free(text);
    return TKUI_OK;
}

/**
 * @brief Redirects the current menu command to the source path event.
 * @param event The retained UTF-8 menu event is not NULL.
 * @param context Borrowed source-ancestral menu, not NULL and alive until the end of dispatch.
 * @return Returns nothing; an outdated revision does not activate a new path.
 */
static void breadcrumb_menu_event(tkui_event_utf8 *event, void *context)
{
    tkui_widget *node = (tkui_widget *)context;
    if (event->type == TKUI_MENU && !node->state.dead &&
        node->breadcrumb->menu_id == event->source->state.id &&
        node->breadcrumb->menu_revision == node->breadcrumb->model.revision &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
        tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
    {
        tkui_sdl_app_remember(node->state.app, breadcrumb_emit(node, event->value));
    }
}

/**
 * @brief Opens a separate model of hidden ancestors with literal ampersands.
 * @param node The live path string under the lifetime guard outside the SDK guard, not NULL.
 * @return OK or resource error/popup; incomplete model released without publication.
 */
static tkui_status breadcrumb_overflow(tkui_widget *node)
{
    tkui_breadcrumb_layout layout;
    tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_menu_model candidate;
    tkui_widget *menu;
    tkui_status status = TKUI_OK;
    int width, height, index;
    tkui_sdl_breadcrumb_view_metrics(resource->view, &layout, &width, &height);
    if (!layout.first_visible)
    {
        return TKUI_OK;
    }
    tkui_core_menu_model_init(&candidate);
    for (index = 0; status == TKUI_OK && index < layout.first_visible; ++index)
    {
        const char *source = resource->model.items[index].text;
        size_t length = strlen(source), first, next = 0, units;
        char *escaped = length <= (SIZE_MAX - 1) / 2 ? (char *)tkui_alloc(length * 2 + 1) : NULL;
        wchar_t *wide;
        tkui_menu_item item = tkui_menu_item_default(), owned = { 0 };
        int added;
        if (!escaped)
        {
            status = TKUI_ERROR_MEMORY;
            break;
        }
        /* Menu treats & as a mnemonic; the path caption should retain the literal character. */
        for (first = 0; first < length; ++first)
        {
            escaped[next++] = source[first];
            if (source[first] == '&')
            {
                escaped[next++] = '&';
            }
        }
        escaped[next] = 0;
        units = tkui_utf8_to_wide(escaped, NULL, 0);
        wide =
            units <= SIZE_MAX / sizeof(*wide) ? (wchar_t *)tkui_alloc(units * sizeof(*wide)) : NULL;
        if (!wide)
        {
            tkui_free(escaped);
            status = TKUI_ERROR_MEMORY;
            break;
        }
        tkui_utf8_to_wide(escaped, wide, units);
        tkui_free(escaped);
        item.text = wide;
        item.command_id = index;
        item.data = resource->model.items[index].data;
        status = tkui_core_menu_item_copy(&item, &owned);
        tkui_free(wide);
        if (status == TKUI_OK)
        {
            status = tkui_core_menu_append_owned(&candidate, -1, &owned, &added);
        }
        tkui_core_menu_item_dispose(&owned);
    }
    if (status != TKUI_OK)
    {
        tkui_core_menu_model_dispose(&candidate);
        return status;
    }
    menu = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, resource->menu_id);
    if (!menu)
    {
        menu = tkui_menu(node);
        if (!menu)
        {
            tkui_core_menu_model_dispose(&candidate);
            return tkui_app_last_status(node->state.app);
        }
        /* The only hidden owner is reused and released with the window. */
        resource->menu_id = menu->state.id;
    }
    status = tkui_on_event_utf8(menu, breadcrumb_menu_event, node, NULL);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel(menu);
    }
    if (status != TKUI_OK)
    {
        tkui_core_menu_model_dispose(&candidate);
        return status;
    }
    tkui_core_menu_model_dispose(&menu->state.menu);
    menu->state.menu = candidate;
    menu->state.style = node->state.style;
    menu->state.text_align = node->state.text_align;
    resource->menu_revision = resource->model.revision;
    return tkui_menu_show(menu, node);
}

/**
 * @brief Activates a visible target or opens the hidden ancestors menu.
 * @param node A live path string outside the SDK guard, not NULL.
 * @param target Source index either OVERFLOW/NONE.
 * @return OK or error event/menu; the base model is not changed automatically.
 */
static tkui_status breadcrumb_activate(tkui_widget *node, int target)
{
    return target == TKUI_CORE_BREADCRUMB_OVERFLOW ? breadcrumb_overflow(node)
                                                   : breadcrumb_emit(node, target);
}

/**
 * @brief Executes a keyboard command of the general layout with activation on release.
 * @param node A live path outside the SDK guard, not NULL.
 * @param event Borrowing KEY_DOWN/KEY_UP snapshot, not NULL.
 * @param window Live window, not NULL; gets input_status.
 * @return 1 for processed key, otherwise 0; re-activations do not create re-activation.
 */
static int breadcrumb_key(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
    tkui_breadcrumb_layout layout;
    tkui_breadcrumb_navigation command = TKUI_BREADCRUMB_NORMALIZE;
    int width, height;
    tkui_sdl_breadcrumb_view_metrics(resource->view, &layout, &width, &height);
    resource->current = tkui_core_breadcrumb_navigate(
        resource->model.count, layout.first_visible, resource->current, TKUI_BREADCRUMB_NORMALIZE);
    if (event->type == TKUI_SDL_EVENT_KEY_UP)
    {
        if (resource->key_pressed && (uint32_t)resource->key_pressed == event->key)
        {
            int target = resource->pressed;
            tkui_sdl_app_breadcrumb_cancel(node);
            window->input_status = breadcrumb_activate(node, target);
            return 1;
        }
        return 0;
    }
    if (event->key == TKUI_SDL_KEY_LEFT)
    {
        command = TKUI_BREADCRUMB_LEFT;
    }
    else if (event->key == TKUI_SDL_KEY_RIGHT)
    {
        command = TKUI_BREADCRUMB_RIGHT;
    }
    else if (event->key == TKUI_SDL_KEY_HOME)
    {
        command = TKUI_BREADCRUMB_HOME;
    }
    else if (event->key == TKUI_SDL_KEY_END)
    {
        command = TKUI_BREADCRUMB_END;
    }
    if (command != TKUI_BREADCRUMB_NORMALIZE)
    {
        resource->current = tkui_core_breadcrumb_navigate(
            resource->model.count, layout.first_visible, resource->current, command);
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_ENTER || event->key == ' ')
    {
        if (!event->repeat && !resource->key_pressed)
        {
            resource->current = tkui_core_breadcrumb_navigate(resource->model.count,
                                                              layout.first_visible,
                                                              resource->current,
                                                              TKUI_BREADCRUMB_NORMALIZE);
            resource->key_pressed = event->key;
            resource->pressed = resource->current;
            node->state.pressed = resource->pressed != TKUI_CORE_BREADCRUMB_NONE;
        }
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_DOWN && resource->current == TKUI_CORE_BREADCRUMB_OVERFLOW)
    {
        window->input_status = breadcrumb_overflow(node);
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_ESCAPE &&
        (node->state.pressed || resource->key_pressed || window->input.captured == node->state.id))
    {
        tkui_sdl_app_breadcrumb_cancel(node);
        return 1;
    }
    return 0;
}

int tkui_sdl_app_breadcrumb_notify(tkui_widget *node,
                                   tkui_sdl_input_notice notice,
                                   const tkui_sdl_event *event,
                                   tkui_window *window)
{
    int handled = 0;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(node->state.app), released = { 0, 0 };
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_leave(app, released);
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_sdl_app_breadcrumb_cancel(node);
    }
    else if (notice == TKUI_SDL_INPUT_FOCUS_GAINED)
    {
        tkui_breadcrumb_layout layout;
        int width, height;
        tkui_sdl_breadcrumb_view_metrics(node->breadcrumb->view, &layout, &width, &height);
        node->breadcrumb->current = tkui_core_breadcrumb_navigate(node->breadcrumb->model.count,
                                                                  layout.first_visible,
                                                                  node->breadcrumb->current,
                                                                  TKUI_BREADCRUMB_NORMALIZE);
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN || event->type == TKUI_SDL_EVENT_KEY_UP)
        {
            handled = breadcrumb_key(node, event, window);
        }
        else if ((event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                  event->type == TKUI_SDL_EVENT_POINTER_UP) &&
                 event->button == TKUI_SDL_BUTTON_LEFT)
        {
            uint64_t serial = ++node->breadcrumb->input_serial;
            if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
            {
                tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
                tkui_sdl_status status = TKUI_SDL_OK;
                if (node->state.focus_policy & TKUI_FOCUS_CLICK)
                {
                    status = tkui_sdl_input_focus(&window->input, node->state.id);
                }
                tkui_sdl_app_sdk_leave(app, guard);
                if (status != TKUI_SDL_OK)
                {
                    window->input_status = TKUI_ERROR_PLATFORM;
                }
                else if (!node->state.dead && serial == node->breadcrumb->input_serial &&
                         (!(node->state.focus_policy & TKUI_FOCUS_CLICK) ||
                          window->input.focused == node->state.id) &&
                         tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                         tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) &&
                         (!window->input.captured || window->input.captured == node->state.id))
                {
                    int target = breadcrumb_hit(node, window, event->x, event->y);
                    if (target != TKUI_CORE_BREADCRUMB_NONE)
                    {
                        guard = tkui_sdl_app_sdk_enter(app);
                        node->breadcrumb->current = node->breadcrumb->pressed = target;
                        node->breadcrumb->key_pressed = 0;
                        node->state.pressed = 1;
                        window->input.captured = node->state.id;
                        window->input.native_capture =
                            tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
                        tkui_sdl_app_sdk_leave(app, guard);
                    }
                }
            }
            else
            {
                int target = breadcrumb_hit(node, window, event->x, event->y);
                int activate = node->state.pressed && window->input.captured == node->state.id &&
                               target == node->breadcrumb->pressed;
                tkui_sdl_app_breadcrumb_cancel(node);
                if (activate)
                {
                    window->input_status = breadcrumb_activate(node, target);
                }
            }
            handled = 1;
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_breadcrumb_motion(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    tkui_sdl_app_sdk_leave(app, previous);
    return handled;
}
#endif
