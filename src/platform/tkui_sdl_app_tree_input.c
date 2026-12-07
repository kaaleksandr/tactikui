/** @file tkui_sdl_app_tree_input.c @brief Apply the general plan of the public SDL TreeView. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_tree_internal.h"
#include <tactik/core/tkui_tree_input.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_scroll_motion.h>
#include <tactik/core/tkui_number_model.h>
#include <limits.h>

/**
 * @brief Translates a physical command key into a semantic tree command.
 * @param key The TKUI_SDL_KEY special key or Unicode scalar.
 * @return Tree command; OTHER passes the key to the shared router.
 */
static tkui_tree_key_command tree_command(uint32_t key)
{
    switch (key)
    {
        case TKUI_SDL_KEY_F2:
            return TKUI_TREE_KEY_EDIT;
        case 'a':
        case 'A':
            return TKUI_TREE_KEY_SELECT_ALL;
        case TKUI_SDL_KEY_ENTER:
            return TKUI_TREE_KEY_ACTIVATE;
        case ' ':
            return TKUI_TREE_KEY_TOGGLE;
        case '*':
            return TKUI_TREE_KEY_EXPAND_SUBTREE;
        case '+':
            return TKUI_TREE_KEY_EXPAND;
        case '-':
            return TKUI_TREE_KEY_COLLAPSE;
        case TKUI_SDL_KEY_LEFT:
            return TKUI_TREE_KEY_LEFT;
        case TKUI_SDL_KEY_RIGHT:
            return TKUI_TREE_KEY_RIGHT;
        case TKUI_SDL_KEY_UP:
            return TKUI_TREE_KEY_UP;
        case TKUI_SDL_KEY_DOWN:
            return TKUI_TREE_KEY_DOWN;
        case TKUI_SDL_KEY_HOME:
            return TKUI_TREE_KEY_HOME;
        case TKUI_SDL_KEY_END:
            return TKUI_TREE_KEY_END;
        case TKUI_SDL_KEY_PAGE_UP:
            return TKUI_TREE_KEY_PAGE_UP;
        case TKUI_SDL_KEY_PAGE_DOWN:
            return TKUI_TREE_KEY_PAGE_DOWN;
        default:
            return TKUI_TREE_KEY_OTHER;
    }
}

/**
 * @brief Reveals existing branch IDs, rereads links after callbacks.
 * @param node Live TreeView under lifetime guard outside SDK guard, not NULL.
 * @param root The live persistent ID of the branch's source root.
 * @return OK or first error; new lazy IDs are not included, CHANGE is merged with the group.
 */
static tkui_status tree_expand_branch(tkui_widget *node, int root)
{
    int item, limit = node->tree->model.next_id;
    tkui_status status = tkui_tree_view_begin_update(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    for (item = 0; item < limit && !node->state.dead && status == TKUI_OK; ++item)
    {
        const tkui_core_tree_item *entry = tkui_core_tree_model_item(&node->tree->model, item);
        if (entry && (entry->first_child >= 0 || entry->has_children_hint) &&
            tkui_core_tree_model_contains(&node->tree->model, root, item))
        {
            status = tkui_tree_view_set_expanded(node, item, 1);
        }
    }
    if (!node->state.dead)
    {
        tkui_status finished = tkui_tree_view_end_update(node);
        if (status == TKUI_OK)
        {
            status = finished;
        }
    }
    return status;
}

/**
 * @brief Limits scroll offset to a non-negative int without overflows.
 * @param value Intermediate character position in strings or physical px.
 * @return Position 0..INT_MAX; renderer additionally limits content.
 */
static int tree_position_limit(int64_t value)
{
    return value < 0 ? 0 : (value > INT_MAX ? INT_MAX : (int)value);
}

/**
 * @brief Apply a semantic key to a fresh tree snapshot outside the SDK guard.
 * @param node Live TreeView under lifetime guard, not NULL.
 * @param event Borrowed KEY_DOWN, not NULL.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for processed command, otherwise 0; after events the node may be dead.
 */
static int tree_key(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_tree_key_state state = { { -1, -1, -1, 0, 0 }, 0, -1, 1, 0, 0, 0, 0 };
    tkui_tree_key_result action;
    tkui_list_layout metrics;
    const tkui_core_tree_item *item =
        tkui_core_tree_model_item(&node->tree->model, node->state.tree_view.current);
    tkui_status status = tkui_sdl_tree_view_metrics(node->tree->view, &metrics);
    if (status != TKUI_OK)
    {
        window->input_status = status;
        return 1;
    }
    if (item)
    {
        state.node.item = node->state.tree_view.current;
        state.node.parent = item->parent;
        state.node.first_child = item->first_child;
        state.node.expanded = item->expanded;
        state.node.has_children_hint = item->has_children_hint;
    }
    state.count = node->tree->projection.count;
    state.row = tkui_core_tree_projection_index(&node->tree->projection, state.node.item);
    state.page = (metrics.body.bottom - metrics.body.top) / metrics.row_height;
    if (state.page < 1)
    {
        state.page = 1;
    }
    state.control = !!(event->modifiers & TKUI_SDL_MOD_CONTROL);
    state.multiple = node->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION;
    state.checkboxes = node->state.tree_view.checkboxes;
    state.editable = node->state.tree_view.editable;
    status = tkui_core_tree_key(&state, tree_command(event->key), &action);
    if (status != TKUI_OK)
    {
        window->input_status = status;
        return 1;
    }
    if (action.reset_search)
    {
        tkui_core_prefix_search_reset(&node->state.tree_view.search);
    }
    switch (action.action)
    {
        case TKUI_TREE_KEY_ACTION_EDIT:
            status = tkui_tree_view_begin_edit(node, action.item);
            break;
        case TKUI_TREE_KEY_ACTION_SELECT_ALL:
            status = tkui_tree_view_select_all(node);
            break;
        case TKUI_TREE_KEY_ACTION_ACTIVATE:
            tkui_sdl_app_value_event(node, TKUI_ACTIVATE, action.item);
            break;
        case TKUI_TREE_KEY_ACTION_TOGGLE:
            if (!item)
            {
                /* The switch command requires a live current item. */
                status = TKUI_ERROR_ARGUMENT;
                break;
            }
            status =
                state.multiple
                    ? tkui_tree_view_set_item_selected(
                          node, action.item, !tkui_tree_view_is_item_selected(node, action.item))
                    : tkui_tree_view_set_check_state(node,
                                                     action.item,
                                                     item->check_state == TKUI_TREE_CHECKED
                                                         ? TKUI_TREE_UNCHECKED
                                                         : TKUI_TREE_CHECKED);
            break;
        case TKUI_TREE_KEY_ACTION_EXPAND_SUBTREE:
            status = tree_expand_branch(node, action.item);
            break;
        case TKUI_TREE_KEY_ACTION_EXPAND:
        case TKUI_TREE_KEY_ACTION_COLLAPSE:
            status = tkui_tree_view_set_expanded(
                node, action.item, action.action == TKUI_TREE_KEY_ACTION_EXPAND);
            break;
        case TKUI_TREE_KEY_ACTION_CURRENT:
            status = tkui_tree_view_set_current_item(node, action.item);
            break;
        case TKUI_TREE_KEY_ACTION_ROW:
            status =
                tkui_tree_view_set_current_item(node, node->tree->projection.rows[action.row].item);
            break;
        case TKUI_TREE_KEY_ACTION_SCROLL_LEFT:
        case TKUI_TREE_KEY_ACTION_SCROLL_RIGHT:
        case TKUI_TREE_KEY_ACTION_SCROLL_UP:
        case TKUI_TREE_KEY_ACTION_SCROLL_DOWN:
        case TKUI_TREE_KEY_ACTION_SCROLL_PAGE_UP:
        case TKUI_TREE_KEY_ACTION_SCROLL_PAGE_DOWN:
        {
            int64_t top = node->state.tree_view.top, left = node->state.tree_view.left;
            int step = tkui_sdl_app_px(window, 16);
            if (action.action == TKUI_TREE_KEY_ACTION_SCROLL_LEFT)
            {
                left -= step;
            }
            else if (action.action == TKUI_TREE_KEY_ACTION_SCROLL_RIGHT)
            {
                left += step;
            }
            else
            {
                int delta = action.action == TKUI_TREE_KEY_ACTION_SCROLL_UP        ? -1
                            : action.action == TKUI_TREE_KEY_ACTION_SCROLL_DOWN    ? 1
                            : action.action == TKUI_TREE_KEY_ACTION_SCROLL_PAGE_UP ? -state.page
                                                                                   : state.page;
                top += delta;
            }
            status = tkui_sdl_app_tree_position(
                node, tree_position_limit(top), tree_position_limit(left));
            break;
        }
        default:
            break;
    }
    window->input_status = status;
    return action.handled;
}

/**
 * @brief Reads the permanent ID under the cursor for the current snapshot and window zoom.
 * @param node Live TreeView under lifetime guard, not NULL.
 * @param event Borrowed snapshot pointer, not NULL; coordinates in SDL units.
 * @param window Live window scale, not NULL.
 * @param part Required output of semantic part; NONE on failure.
 * @return Live permanent ID or -1; no events or memory allocations.
 */
static int tree_hit(tkui_widget *node,
                    const tkui_sdl_event *event,
                    tkui_window *window,
                    tkui_tree_hit_part *part)
{
    int32_t x, y;
    *part = TKUI_TREE_HIT_NONE;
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
    return tkui_sdl_tree_view_hit(node->tree->view, x, y, part);
}

/**
 * @brief Releases the logical push until the physical capture is released.
 * @param node Live TreeView under lifetime guard outside SDK guard, not NULL.
 * @param window Live window router, not NULL.
 * @return Returns nothing; SDK reentry is fenced, no user events.
 */
static void tree_release(tkui_widget *node, tkui_window *window)
{
    node->state.tree_view.pressed = -1;
    node->state.tree_view.pressed_part = TKUI_TREE_HIT_NONE;
    node->state.tree_view.pressed_double = 0;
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
 * @brief Apply the general plan effects only to the fresh live ID after each event.
 * @param node TreeView under lifetime guard outside SDK guard, not NULL.
 * @param item Live persistent ID, re-verified.
 * @param action Borrowed pointer plan, not NULL.
 * @return OK or error; callbacks can change the model or close the window.
 */
static tkui_status tree_pointer_action(tkui_widget *node,
                                       int item,
                                       const tkui_tree_pointer_result *action)
{
    tkui_status status = TKUI_OK;
    const tkui_core_tree_item *entry = tkui_core_tree_model_item(&node->tree->model, item);
    if (entry && action->toggle_expanded)
    {
        status = tkui_tree_view_set_expanded(node, item, !entry->expanded);
    }
    else if (entry && action->toggle_check)
    {
        status = node->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION
                     ? tkui_tree_view_set_item_selected(
                           node, item, entry->selection_state != TKUI_TREE_CHECKED)
                     : tkui_tree_view_set_check_state(node,
                                                      item,
                                                      entry->check_state == TKUI_TREE_CHECKED
                                                          ? TKUI_TREE_UNCHECKED
                                                          : TKUI_TREE_CHECKED);
    }
    if (status == TKUI_OK && action->activate && !node->state.dead &&
        tkui_core_tree_model_item(&node->tree->model, item))
    {
        tkui_sdl_app_value_event(node, TKUI_ACTIVATE, item);
    }
    return status;
}

/**
 * @brief Apply DOWN/DOUBLE/UP in general, keeping the target without scrolling to DOWN.
 * @param node TreeView under lifetime guard outside SDK guard, not NULL.
 * @param event Borrowed snapshot pointer, not NULL.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for left click/release, otherwise 0; callbacks may remove the tree.
 */
static int tree_pointer(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_tree_pointer_state state = { -1, -1, TKUI_TREE_HIT_NONE, TKUI_TREE_HIT_NONE, 1, 0, 0, 0 };
    tkui_tree_pointer_result action;
    tkui_status status;
    uint64_t serial;
    if ((event->type != TKUI_SDL_EVENT_POINTER_DOWN && event->type != TKUI_SDL_EVENT_POINTER_UP) ||
        event->button != TKUI_SDL_BUTTON_LEFT)
    {
        return 0;
    }
    serial = ++node->tree->input_serial;
    if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
    {
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(node->state.app);
        tkui_sdl_status focus = TKUI_SDL_OK;
        if (node->state.focus_policy & TKUI_FOCUS_CLICK)
        {
            focus = tkui_sdl_input_focus(&window->input, node->state.id);
        }
        tkui_sdl_app_sdk_leave(node->state.app, guard);
        if (focus != TKUI_SDL_OK)
        {
            window->input_status = TKUI_ERROR_PLATFORM;
            return 1;
        }
    }
    if (node->state.dead || !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
    {
        return 1;
    }
    state.item = tree_hit(node, event, window, &state.part);
    state.multiple = node->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION;
    if (event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        state.pressed_item = node->state.tree_view.pressed;
        state.pressed_part = (tkui_tree_hit_part)node->state.tree_view.pressed_part;
        state.double_click = node->state.tree_view.pressed_double;
        if (!tkui_core_tree_model_item(&node->tree->model, state.pressed_item))
        {
            state.pressed_item = -1;
            state.pressed_part = TKUI_TREE_HIT_NONE;
        }
        status = tkui_core_tree_pointer(&state, TKUI_TREE_POINTER_UP, &action);
        /* Action events see a capture that has already been taken; re-entering starts a new gesture. */
        tree_release(node, window);
        if (status == TKUI_OK)
        {
            status = tree_pointer_action(node, state.item, &action);
        }
    }
    else
    {
        tkui_core_prefix_search_reset(&node->state.tree_view.search);
        state.double_click = event->clicks >= 2;
        status = tkui_core_tree_pointer(&state, TKUI_TREE_POINTER_DOWN, &action);
        if (status == TKUI_OK && action.current)
        {
            status = tkui_sdl_app_tree_pointer_current(node, state.item);
        }
        if (status == TKUI_OK && !node->state.dead && action.capture &&
            node->tree->input_serial == serial &&
            (!(node->state.focus_policy & TKUI_FOCUS_CLICK) ||
             window->input.focused == node->state.id) &&
            (!window->input.captured || window->input.captured == node->state.id) &&
            tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
            tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
        {
            tkui_tree_hit_part fresh_part;
            /* CHANGE can rearrange strings; the previous target no longer receives release. */
            if (tree_hit(node, event, window, &fresh_part) == state.item &&
                fresh_part == state.part)
            {
                tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(node->state.app);
                node->state.tree_view.pressed = state.item;
                node->state.tree_view.pressed_part = state.part;
                node->state.tree_view.pressed_double = state.double_click;
                node->state.pressed = 1;
                window->input.captured = node->state.id;
                window->input.native_capture =
                    tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
                tkui_sdl_app_sdk_leave(node->state.app, guard);
                if (state.double_click && node->state.tree_view.current == state.item)
                {
                    const tkui_core_tree_item *entry =
                        tkui_core_tree_model_item(&node->tree->model, state.item);
                    state.has_children =
                        entry && (entry->first_child >= 0 || entry->has_children_hint);
                    status = tkui_core_tree_pointer(&state, TKUI_TREE_POINTER_DOUBLE, &action);
                    if (status == TKUI_OK)
                    {
                        status = tree_pointer_action(node, state.item, &action);
                    }
                }
            }
        }
    }
    window->input_status = status;
    return 1;
}

/**
 * @brief Spins both axes according to system settings and general fractional step calculation.
 * @param node Live TreeView under lifetime guard outside SDK guard, not NULL.
 * @param event Borrowed WHEEL snapshot, not NULL; infinite delta is ignored.
 * @param window Live window router, not NULL; gets atomic preparation status.
 * @return 1 when delta is consumed, otherwise 0 at the edge to pass to the ScrollView parent.
 */
static int tree_wheel(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_list_layout metrics;
    const tkui_system_preferences *preferences = &node->state.app->preferences;
    double dx = event->delta_x, dy = -event->delta_y;
    double rx = node->tree->wheel_x, ry = node->tree->wheel_y;
    int page, width, maximum_top, maximum_left, top, left;
    window->input_status = tkui_sdl_app_tree_edit_cancel(node, 0);
    if (window->input_status != TKUI_OK)
    {
        return 1;
    }
    if (!tkui_core_number_finite(dx) || !tkui_core_number_finite(dy))
    {
        return 0;
    }
    if ((event->modifiers & TKUI_SDL_MOD_SHIFT) && !dx)
    {
        dx = dy;
        dy = 0;
    }
    tkui_sdl_tree_view_metrics(node->tree->view, &metrics);
    page = (metrics.body.bottom - metrics.body.top) / metrics.row_height;
    if (page < 1)
    {
        page = 1;
    }
    width = metrics.body.right - metrics.body.left;
    maximum_top = node->tree->projection.count > page ? node->tree->projection.count - page : 0;
    maximum_left = metrics.total_width > width ? metrics.total_width - width : 0;
    if (!((dy < 0 && node->state.tree_view.top > 0) ||
          (dy > 0 && node->state.tree_view.top < maximum_top) ||
          (dx < 0 && node->state.tree_view.left > 0) ||
          (dx > 0 && node->state.tree_view.left < maximum_left)))
    {
        return 0;
    }
    top = tkui_scroll_wheel_axis(dy,
                                 &ry,
                                 node->state.tree_view.top,
                                 maximum_top,
                                 preferences->wheel_lines == UINT32_MAX ? (double)page
                                                                        : preferences->wheel_lines);
    left =
        tkui_scroll_wheel_axis(dx,
                               &rx,
                               node->state.tree_view.left,
                               maximum_left,
                               preferences->wheel_chars == UINT32_MAX
                                   ? width
                                   : (double)preferences->wheel_chars * tkui_sdl_app_px(window, 8));
    window->input_status = tkui_sdl_app_tree_position(node, top, left);
    if (window->input_status == TKUI_OK)
    {
        node->tree->wheel_x = rx;
        node->tree->wheel_y = ry;
    }
    return 1;
}

/**
 * @brief Performs tree entry through the common plan, keeping the SDK guard of the external router.
 * @param node Live TreeView under router lifetime guard, not NULL.
 * @param notice Notification to the router; EVENT transmits the keyboard and pointer.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for processed input, otherwise 0; a user callback can close the window.
 */
int tkui_sdl_app_tree_notify(tkui_widget *node,
                             tkui_sdl_input_notice notice,
                             const tkui_sdl_event *event,
                             tkui_window *window)
{
    int handled = tkui_sdl_app_tree_text_notify(node, notice, event, window);
    if (!handled && !node->state.dead && notice == TKUI_SDL_INPUT_EVENT && event)
    {
        tkui_app *app = node->state.app;
        tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
        /* Public actions themselves guard the SDK and release the guard only for events. */
        tkui_sdl_app_sdk_leave(app, released);
        handled = event->type == TKUI_SDL_EVENT_KEY_DOWN ? tree_key(node, event, window)
                  : event->type == TKUI_SDL_EVENT_WHEEL  ? tree_wheel(node, event, window)
                                                         : tree_pointer(node, event, window);
        tkui_sdl_app_sdk_leave(app, previous);
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_tree_motion(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    return handled;
}
#endif
