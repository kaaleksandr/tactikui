/** @file tkui_sdl_app_menu_bar_input.c @brief Keyboard, pointer and transitions of the public SDL MenuBar. */
#include "tkui_sdl_app_menu_bar_internal.h"
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_menu_search.h>

/**
 * @brief Checks the actual availability of the placed string and all its ancestors.
 * @param node Borrowed MenuBar before collector; not NULL, dead allowed.
 * @return 1 for available visible host, otherwise 0; no memory and SDK used.
 */
static int bar_available(const tkui_widget *node)
{
    return !node->state.dead && node->state.layout_placed &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
}

/**
 * @brief Converts the pointer snapshot to a physical hit of an independent horizontal view.
 * @param node Borrowed MenuBar from prepared snapshot; not NULL.
 * @param event Borrowed pointer event with SDL coordinates; not NULL.
 * @param window Live window scale; not NULL.
 * @return Available permanent ID or -1 outside viewport/within unacceptable coordinates.
 */
static int bar_pointer_hit(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    int32_t x, y;
    if (!tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y))
    {
        return -1;
    }
    return tkui_sdl_menu_bar_view_hit(node->menu_bar, x, y);
}

/**
 * @brief Continues short header channels from the current share and clears idle deadlines.
 * @param node Borrowed from MenuBar UI thread; not NULL, dead allowed before collector.
 * @param now Absolute monotonous milliseconds SDL.
 * @param deadline Minimum absolute term or NULL.
 * @param reset A non-zero value immediately terminates the channels.
 * @return 1 when transition is active, otherwise 0; memory, threads and SDL timers are not created.
 */
int tkui_sdl_app_menu_bar_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    int index, active = 0, dirty = 0;
    int available = bar_available(node);
    int snap = reset || !available || !node->state.app->state.animate_controls ||
               node->state.app->state.high_contrast;
    uint32_t remaining = 15;
    for (index = 0; node->menu_bar && index < node->menu_bar->count; ++index)
    {
        tkui_sdl_menu_bar_item *item = &node->menu_bar->items[index];
        tkui_motion_channel *channels[] = { &item->hover_motion, &item->press_motion };
        int targets[] = { available && item->enabled && node->state.hover &&
                                  node->menu_hover == item->id
                              ? 255
                              : 0,
                          available && item->enabled && node->state.pressed &&
                                  node->menu_pressed == item->id && node->menu_hover == item->id
                              ? 255
                              : 0 };
        int channel;
        for (channel = 0; channel < 2; ++channel)
        {
            tkui_motion_channel *motion = channels[channel];
            dirty |= motion->duration != 0 || motion->target != targets[channel];
            if (snap)
            {
                motion->from = motion->target = targets[channel];
                motion->duration = 0;
            }
            else if (tkui_motion_retarget(motion,
                                          targets[channel],
                                          channel ? TKUI_PRESS_DURATION_MS : TKUI_HOVER_DURATION_MS,
                                          (uint32_t)now))
            {
                uint32_t rest = motion->duration - ((uint32_t)now - motion->started);
                active = 1;
                if (rest < remaining)
                {
                    remaining = rest;
                }
            }
        }
    }
    if (dirty)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        if (window && window->canvas)
        {
            tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        }
    }
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - remaining ? UINT64_MAX : now + remaining;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return active;
}

/**
 * @brief Performs an action outside the external SDK guard, preserving the router and guards lifetime after callback.
 * @param node Live MenuBar under lifetime guard; not NULL.
 * @param id A permanent root action ID or -2 to return to the previous focus.
 * @param window Live window owner; not NULL, gets the result of the operation.
 * @return Returns nothing; callback is allowed to delete the string and window.
 */
static void bar_action(tkui_widget *node, int id, tkui_window *window)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app);
    tkui_sdl_app_sdk_guard released = { 0 };
    tkui_sdl_app_sdk_leave(app, released);
    window->input_status =
        id == -2 ? tkui_sdl_app_menu_bar_leave(node) : tkui_sdl_app_menu_bar_activate(node, id);
    tkui_sdl_app_sdk_leave(app, previous);
}

/**
 * @brief Handles raw DOWN, arrows, Unicode search and focus without deferred button CLICK.
 * @param node Live MenuBar under lifetime guard router; not NULL.
 * @param notice The type of notification router.
 * @param event Borrowed snapshot or NULL outside of raw event.
 * @param window Borrowed owner, gets input_status; not NULL.
 * @return 1 for the absorbed command, otherwise 0; after MENU callback source is not used.
 */
int tkui_sdl_app_menu_bar_notify(tkui_widget *node,
                                 tkui_sdl_input_notice notice,
                                 const tkui_sdl_event *event,
                                 tkui_window *window)
{
    int action = -1, handled = 0;
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST ||
        (notice == TKUI_SDL_INPUT_REDRAW && !node->state.hover))
    {
        node->menu_hover = node->menu_pressed = -1;
        node->state.pressed = 0;
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event && bar_available(node))
    {
        if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
            event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            int hit = bar_pointer_hit(node, event, window);
            node->menu_hover = hit;
            if (event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT)
            {
                handled = 1;
                node->menu_pressed = hit;
                node->state.pressed = hit >= 0;
                if (hit >= 0)
                {
                    if (window->input.focused != node->state.id &&
                        node->state.app->state.menu_active != node &&
                        (window->input.focused || window->menu_restore_focus != node->state.id))
                    {
                        /* The native popup temporarily removes the owner focus, but does not start a new login. */
                        node->menu_previous_focus = window->input.focused;
                    }
                    window->input_status = TKUI_OK;
                    if (tkui_sdl_input_focus(&window->input, node->state.id) != TKUI_SDL_OK)
                    {
                        window->input_status = TKUI_ERROR_PLATFORM;
                    }
                    if (!node->state.dead && window->input_status == TKUI_OK &&
                        bar_available(node) && window->input.focused == node->state.id &&
                        tkui_core_menu_selectable(&node->state.menu, hit))
                    {
                        action = hit;
                    }
                }
            }
            else if (event->type == TKUI_SDL_EVENT_POINTER_UP)
            {
                node->menu_pressed = -1;
                node->state.pressed = 0;
            }
        }
        else if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            node->menu_hover = node->menu_pressed = -1;
            node->state.pressed = 0;
            switch (event->key)
            {
                case TKUI_SDL_KEY_LEFT:
                case TKUI_SDL_KEY_RIGHT:
                    node->menu_current =
                        tkui_core_menu_next(&node->state.menu,
                                            -1,
                                            node->menu_current,
                                            event->key == TKUI_SDL_KEY_RIGHT ? 1 : -1);
                    handled = 1;
                    break;
                case TKUI_SDL_KEY_HOME:
                case TKUI_SDL_KEY_END:
                    node->menu_current = tkui_core_menu_next(
                        &node->state.menu, -1, -1, event->key == TKUI_SDL_KEY_HOME ? 1 : -1);
                    handled = 1;
                    break;
                case TKUI_SDL_KEY_ENTER:
                case ' ':
                case TKUI_SDL_KEY_DOWN:
                case TKUI_SDL_KEY_UP:
                    handled = 1;
                    if (!event->repeat)
                    {
                        action = node->menu_current;
                    }
                    break;
                case TKUI_SDL_KEY_ESCAPE:
                    handled = 1;
                    if (!event->repeat)
                    {
                        action = -2;
                    }
                    break;
                default:
                    if (!(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SUPER)))
                    {
                        int matches,
                            id = tkui_core_menu_find_character(
                                &node->state.menu, -1, node->menu_current, event->key, &matches);
                        if (id >= 0)
                        {
                            node->menu_current = id;
                            handled = 1;
                            if (matches == 1 && !event->repeat)
                            {
                                action = id;
                            }
                        }
                    }
                    break;
            }
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_menu_bar_motion(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    if (action != -1)
    {
        bar_action(node, action, window);
    }
    return handled;
}

/**
 * @brief Exit the MenuBar keyboard mode without returning to the unavailable or removed host.
 * @param menu Live MenuBar under external lifetime guard; not NULL, outside SDK guard.
 * @return OK or error closing/router; focus callbacks are held until operation is complete.
 */
tkui_status tkui_sdl_app_menu_bar_leave(tkui_widget *menu)
{
    tkui_app *app = menu->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, menu);
    tkui_widget_id id = menu->menu_previous_focus;
    tkui_widget *previous = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, id);
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    int owned = window->input.focused == menu->state.id ||
                (!window->input.focused && window->menu_restore_focus == menu->state.id);
    menu->menu_previous_focus = TKUI_WIDGET_ID_NONE;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_sdl_app_menu_cancel(menu);
    if (status == TKUI_OK && owned && !window->state.dead)
    {
        tkui_sdl_status focus_status;
        if (!previous || !bar_available(previous))
        {
            id = TKUI_WIDGET_ID_NONE;
        }
        window->menu_restore_focus = id;
        window->input_status = TKUI_OK;
        focus_status = tkui_sdl_input_focus(&window->input, id);
        if (focus_status == TKUI_SDL_ARGUMENT)
        {
            /* The previous selectable Label could lose the ability to take focus. */
            window->menu_restore_focus = TKUI_WIDGET_ID_NONE;
            focus_status = tkui_sdl_input_focus(&window->input, TKUI_WIDGET_ID_NONE);
        }
        status = focus_status == TKUI_SDL_OK ? window->input_status : TKUI_ERROR_PLATFORM;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Switches the headers from the owner pointer of the stream while popup owns the keyboard.
 * @param menu Live active MenuBar UI thread; not NULL.
 * @param event Borrowed pointer snapshot owner; not NULL.
 * @param handled Required output, 1 above available header, otherwise 0.
 * @return OK or error; callback action can delete menu, source after it is not read.
 */
tkui_status tkui_sdl_app_menu_bar_pointer(tkui_widget *menu,
                                          const tkui_sdl_event *event,
                                          int *handled)
{
    tkui_app *app = menu->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, menu);
    int hit = bar_pointer_hit(menu, event, window);
    tkui_sdl_app_sdk_guard previous;
    tkui_status status = TKUI_OK;
    *handled = 0;
    if (hit < 0 || !bar_available(menu))
    {
        menu->menu_hover = -1;
        menu->state.hover = 0;
        tkui_sdl_app_menu_bar_motion(menu, tkui_sdl_ticks(), NULL, 0);
        return TKUI_OK;
    }
    *handled = 1;
    tkui_sdl_app_dispatch_begin(app);
    previous = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    menu->state.hover = 1;
    tkui_sdl_app_menu_bar_notify(menu, TKUI_SDL_INPUT_EVENT, event, window);
    if (!menu->state.dead && event->type == TKUI_SDL_EVENT_POINTER_MOVE &&
        hit != menu->menu_current)
    {
        if (tkui_core_menu_node_at(&menu->state.menu, hit)->item.kind == TKUI_MENU_SUBMENU)
        {
            bar_action(menu, hit, window);
            status = window->input_status;
        }
        else
        {
            status = tkui_sdl_app_menu_cancel(menu);
            if (status == TKUI_OK)
            {
                menu->menu_current = hit;
            }
        }
    }
    else
    {
        status = window->input_status;
    }
    tkui_sdl_app_sdk_leave(app, previous);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Enters MenuBar by F10/Alt, returns focus or performs Alt+Unicode mnemonics.
 * @param app Borrowed live app UI thread; not NULL.
 * @param event Borrowed SDL snapshot; not NULL.
 * @param handled Mandatory absorption output, zero for the rest of the keys.
 * @return OK or focus error; Shift+F10 is not intercepted.
 */
tkui_status tkui_sdl_app_menu_bar_global(tkui_app *app, const tkui_sdl_event *event, int *handled)
{
    tkui_widget *window, *node;
    int accelerator =
        (event->modifiers & TKUI_SDL_MOD_ALT) && event->key >= 0x20 && event->key <= 0x10ffff;
    *handled = 0;
    if (event->type != TKUI_SDL_EVENT_KEY_DOWN || event->repeat ||
        (!accelerator && event->key != TKUI_SDL_KEY_F10 && event->key != TKUI_SDL_KEY_ALT) ||
        (event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SUPER)) ||
        (!accelerator && (event->modifiers & TKUI_SDL_MOD_SHIFT)))
    {
        return TKUI_OK;
    }
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (!window->state.dead && window->native == event->window)
        {
            for (node = window; node;
                 node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
            {
                if (node->menu_bar && bar_available(node) &&
                    tkui_core_menu_next(&node->state.menu, -1, -1, 1) >= 0)
                {
                    tkui_status status = TKUI_OK;
                    int matches = 0, id = -1;
                    int owned =
                        window->input.focused == node->state.id ||
                        (!window->input.focused && window->menu_restore_focus == node->state.id);
                    if (accelerator)
                    {
                        id = tkui_core_menu_find_character(&node->state.menu,
                                                           -1,
                                                           owned ? node->menu_current : -1,
                                                           event->key,
                                                           &matches);
                        if (id < 0)
                        {
                            continue;
                        }
                    }
                    *handled = 1;
                    tkui_sdl_app_dispatch_begin(app);
                    if (owned && !accelerator)
                    {
                        status = tkui_sdl_app_menu_bar_leave(node);
                        return tkui_sdl_app_dispatch_end(app, status);
                    }
                    if (!owned)
                    {
                        node->menu_previous_focus = window->input.focused;
                        tkui_focus(node);
                        status = tkui_app_last_status(app);
                    }
                    if (status == TKUI_OK && accelerator && !node->state.dead &&
                        window->input.focused == node->state.id &&
                        tkui_core_menu_selectable(&node->state.menu, id))
                    {
                        node->menu_current = id;
                        node->menu_hover = node->menu_pressed = -1;
                        node->state.pressed = 0;
                        tkui_sdl_app_menu_bar_motion(node, tkui_sdl_ticks(), NULL, 0);
                        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
                        if (matches == 1)
                        {
                            status = tkui_sdl_app_menu_bar_activate(node, id);
                        }
                    }
                    return tkui_sdl_app_dispatch_end(app, status);
                }
            }
        }
    }
    return TKUI_OK;
}
