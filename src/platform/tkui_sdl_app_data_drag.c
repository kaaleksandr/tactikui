/** @file tkui_sdl_app_data_drag.c @brief Independent payload and window routing SDL port. */
#include "tkui_sdl_app_data_drag_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_tree_internal.h"
#include <tactik/core/tkui_events.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <string.h>

/**
 * @brief Looks for the owner of the session without public API and last_status change.
 * @param app The retained UI thread application, not NULL.
 * @param id A permanent window ID or zero for missing owner.
 * @return Borrowed window, including dead owner not yet released, or NULL.
 */
static tkui_window *data_window(tkui_app *app, tkui_widget_id id)
{
    tkui_window *window;
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (window->state.id == id)
        {
            return window;
        }
    }
    return NULL;
}

/**
 * @brief Finds a live window of the same application by the source of the local SDL event.
 * @param app The retained UI thread application, not NULL.
 * @param native Borrowed SDL handle or NULL; no external application is viewed.
 * @return Borrowed live window or NULL without allocations and reference to native handle.
 */
static tkui_window *data_event_window(tkui_app *app, tkui_sdl_window *native)
{
    tkui_window *window;
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (native && !window->state.dead && window->native == native)
        {
            return window;
        }
    }
    return NULL;
}

/**
 * @brief Finds a live participant in a known source window without callbacks and allocations.
 * @param window The window is held or NULL; the dead owner does not handle events.
 * @param id A permanent participant ID or zero.
 * @return Borrowed live node or NULL; after callback a re-search is required.
 */
static tkui_widget *data_find(tkui_window *window, tkui_widget_id id)
{
    return window && !window->state.dead && id
               ? (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, id)
               : NULL;
}

/**
 * @brief Checks the availability of the member against all ancestors and the original owner.
 * @param node The borrowed node is either NULL.
 * @param window The retained source owner is either NULL.
 * @return One for the live displayed available member of this top-level, otherwise zero.
 */
static int data_available(tkui_widget *node, tkui_window *window)
{
    return node && window && !node->state.dead && !window->state.dead && window->state.visible &&
           !window->state.app->state.destroying &&
           tkui_core_tree_root(&tkui_sdl_app_tree, node) == window &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
}

/**
 * @brief Converts the snapshot pointer to the physical coordinates of the source top-level.
 * @param window The held window with the actual physical size, not NULL.
 * @param event The borrowed pointer event is not NULL.
 * @param point Required output of physical int32 coordinates; saved on error.
 * @return One on success, otherwise zero for NaN/Infinity/non-valid geometry.
 */
static int data_point(tkui_window *window, const tkui_sdl_event *event, tkui_data_drag_point *point)
{
    return tkui_core_point_to_pixels(event->x,
                                     event->y,
                                     window->size.width,
                                     window->size.height,
                                     window->size.pixel_width,
                                     window->size.pixel_height,
                                     &point->x,
                                     &point->y);
}

/**
 * @brief Confirms physical capture by actual SDK flag instead of the outdated router cache.
 * @param window A held live UI thread window, not NULL.
 * @return Unit of SDL_WINDOW_MOUSE_CAPTURE; native_capture cache is consistent with the result.
 *     Capture re-request, global coordinates, callbacks and allocations are not needed.
 */
static int data_capture_confirmed(tkui_window *window)
{
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(window->state.app);
    void *native = NULL;
    int captured = tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK &&
                   (SDL_GetWindowFlags((SDL_Window *)native) & SDL_WINDOW_MOUSE_CAPTURE) != 0;
    window->input.native_capture = captured;
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    return captured;
}

/**
 * @brief Finds a string/node in the current snapshot, excluding source commands on DOWN.
 * @param node The held live node of the source window, not NULL.
 * @param point The physical point in the owner coordinates.
 * @param source A non-zero value excludes list header/resize and tree expander/checkbox.
 * @return The node's source row/ID is either -1 outside the allowed row and in other components.
 */
static int data_index(tkui_widget *node, tkui_data_drag_point point, int source)
{
    if (node->list)
    {
        tkui_sdl_list_hit hit;
        if (!tkui_sdl_list_view_hit(node->list->view, point.x, point.y, &hit) || hit.header ||
            hit.row < 0)
        {
            return -1;
        }
        if (source && node->state.list.columns_resizable &&
            tkui_sdl_list_view_separator(node->list->view, point.x, point.y) >= 0)
        {
            return -1;
        }
        return hit.row;
    }
    if (node->tree)
    {
        tkui_tree_hit_part part;
        int item = tkui_sdl_tree_view_hit(node->tree->view, point.x, point.y, &part);
        return source && part != TKUI_TREE_HIT_ROW ? -1 : item;
    }
    return -1;
}

/**
 * @brief Checks the current string/node selection without public API and user callbacks.
 * @param source A held ListBox/ListView/TreeView, not NULL.
 * @param index The existing row/ID of the clicked item.
 * @return The unit for the selected item, otherwise zero.
 */
static int data_selected(tkui_widget *source, int index)
{
    if (source->tree)
    {
        const tkui_core_tree_item *item = tkui_core_tree_model_item(&source->tree->model, index);
        return item && (source->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION
                            ? item->selection_state == TKUI_TREE_CHECKED
                            : source->state.tree_view.current == index);
    }
    if (source->state.list.source_active)
    {
        int position = tkui_core_list_source_lower_bound(
            source->list->source_selected, source->list->source_selected_count, index);
        return position >= 0 && position < source->list->source_selected_count &&
               source->list->source_selected[position].index == index;
    }
    return index >= 0 && index < source->list->model.count &&
           source->list->model.rows[index].selected;
}

/**
 * @brief Counts the selected items, including fully selected hidden tree nodes.
 * @param source A retained UI thread source with a valid model, not NULL.
 * @return Number of selected records; callbacks and allocations are not available.
 */
static int data_selected_count(tkui_widget *source)
{
    int index, count = 0;
    if (source->tree)
    {
        const tkui_tree_model *model = &source->tree->model;
        if (source->state.tree_view.selection_mode != TKUI_TREE_VIEW_MULTIPLE_SELECTION)
        {
            return tkui_core_tree_model_item(model, source->state.tree_view.current) ? 1 : 0;
        }
        for (index = 0; index < model->next_id; ++index)
        {
            const tkui_core_tree_item *item = tkui_core_tree_model_item(model, index);
            count += item && item->selection_state == TKUI_TREE_CHECKED;
        }
        return count;
    }
    if (source->state.list.source_active)
    {
        return source->list->source_selected_count;
    }
    for (index = 0; index < source->list->model.count; ++index)
    {
        count += source->list->model.rows[index].selected != 0;
    }
    return count;
}

/**
 * @brief Copy all indexes/IDs to the first external callback, keeping the native order.
 * @param source Source held, not NULL; the state of the selection is unchanged.
 * @param index The source clicked string/host ID.
 * @param batch A non-zero value enumerates the entire selection, otherwise one element.
 * @param items The own null array of count records, not NULL.
 * @param count Expected positive number of entries.
 * @return One for full sampling, zero without suitable payload for non-coherent model.
 */
static int data_indices(
    tkui_widget *source, int index, int batch, tkui_drag_item_utf8 *items, int count)
{
    int position = 0;
    if (!batch || count == 1)
    {
        items[0].index = index;
        if (source->list && source->state.list.source_active)
        {
            int selected = tkui_core_list_source_lower_bound(
                source->list->source_selected, source->list->source_selected_count, index);
            if (selected >= 0 && selected < source->list->source_selected_count &&
                source->list->source_selected[selected].index == index)
            {
                items[0].item_id = source->list->source_selected[selected].id;
            }
        }
        return 1;
    }
    if (source->tree)
    {
        const tkui_tree_model *model = &source->tree->model;
        int item = model->first;
        while (item >= 0)
        {
            const tkui_core_tree_item *entry = &model->items[item];
            if (entry->selection_state == TKUI_TREE_CHECKED)
            {
                if (position >= count)
                {
                    return 0;
                }
                items[position++].index = item;
            }
            if (entry->first_child >= 0)
            {
                item = entry->first_child;
                continue;
            }
            while (item >= 0 && model->items[item].next < 0)
            {
                item = model->items[item].parent;
            }
            item = item >= 0 ? model->items[item].next : -1;
        }
    }
    else if (source->state.list.source_active)
    {
        for (; position < count; ++position)
        {
            items[position].index = source->list->source_selected[position].index;
            items[position].item_id = source->list->source_selected[position].id;
        }
    }
    else
    {
        int row;
        for (row = 0; row < source->list->model.count; ++row)
        {
            if (source->list->model.rows[row].selected)
            {
                if (position >= count)
                {
                    return 0;
                }
                items[position++].index = row;
            }
        }
    }
    return position == count;
}

/**
 * @brief Releases temporary UTF-8 strings before/after creating an immutable dual-format payload.
 * @param items A partially filled null array or NULL.
 * @param count The number of its records; a non-negative value.
 * @return Returns nothing; the already created payload is not affected.
 */
static void data_items_destroy(tkui_drag_item_utf8 *items, int count)
{
    if (items)
    {
        int index;
        for (index = 0; index < count; ++index)
        {
            tkui_free((void *)items[index].text);
        }
        tkui_free(items);
    }
}

/**
 * @brief Reads its own caption or copies an external cell with stable ID verification.
 * @param source Retained live source, not NULL; pending protected by notifying.
 * @param token Generates the original DOWN; a callback can override it.
 * @param item Mandatory temporary entry with index/item_id removed; accepts text on success.
 * @return Unit for full independent text, zero for OOM/error/cancel callback.
 */
static int data_item_text(tkui_widget *source, uint64_t token, tkui_drag_item_utf8 *item)
{
    const char *text;
    char *copy;
    size_t bytes;
    if (source->list && source->state.list.source_active)
    {
        tkui_list_view_item_id id = 0, after = 0;
        int row = item->index;
        if (tkui_sdl_app_list_source_lookup(source, &row, &id, 0) != TKUI_OK || !id ||
            (item->item_id && item->item_id != id) || source->state.dead ||
            source->state.app->data_drag.serial != token)
        {
            return 0;
        }
        if (tkui_sdl_app_list_source_text(source, item->index, 0, &copy) != TKUI_OK)
        {
            return 0;
        }
        row = item->index;
        if (source->state.dead || source->state.app->data_drag.serial != token ||
            tkui_sdl_app_list_source_lookup(source, &row, &after, 0) != TKUI_OK || after != id ||
            source->state.dead || source->state.app->data_drag.serial != token)
        {
            tkui_free(copy);
            return 0;
        }
        item->item_id = id;
        item->text = copy;
        return 1;
    }
    if (source->tree)
    {
        const tkui_core_tree_item *entry =
            tkui_core_tree_model_item(&source->tree->model, item->index);
        text = entry ? entry->text : NULL;
    }
    else
    {
        text = tkui_core_list_model_cell(&source->list->model, item->index, 0);
    }
    if (!text)
    {
        return 0;
    }
    bytes = strlen(text) + 1;
    copy = (char *)tkui_alloc(bytes);
    if (!copy)
    {
        return 0;
    }
    memcpy(copy, text, bytes);
    item->text = copy;
    return 1;
}

/**
 * @brief Creates a pre-click selection package in the original order, without holding the model strings.
 * @param source The ListBox/ListView/TreeView held under the outer guard, not NULL.
 * @param index The source clicked string/host ID.
 * @param modifiers Ctrl/Shift SDL on DOWN.
 * @param token Generation of an already reserved pending session.
 * @return New custom payload reference or NULL on any error without partial package.
 */
static tkui_data_payload *data_snapshot(tkui_widget *source,
                                        int index,
                                        unsigned modifiers,
                                        uint64_t token)
{
    int batch = source->state.drag_selection_enabled &&
                !(modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT)) &&
                data_selected(source, index);
    int count = batch ? data_selected_count(source) : 1;
    int position, primary = -1;
    tkui_drag_item_utf8 *items;
    tkui_data_payload *payload = NULL;
    if (count < 1 || (size_t)count > SIZE_MAX / sizeof(*items))
    {
        return NULL;
    }
    items = (tkui_drag_item_utf8 *)tkui_alloc((size_t)count * sizeof(*items));
    if (!items)
    {
        return NULL;
    }
    if (!data_indices(source, index, batch, items, count))
    {
        data_items_destroy(items, count);
        return NULL;
    }
    for (position = 0; position < count; ++position)
    {
        if (!data_item_text(source, token, &items[position]))
        {
            data_items_destroy(items, count);
            return NULL;
        }
        if (items[position].index == index)
        {
            primary = position;
        }
    }
    if (primary >= 0)
    {
        tkui_data_payload_create_utf8(items, count, primary, &payload);
    }
    data_items_destroy(items, count);
    return payload;
}

/**
 * @brief Converts the physical point owner to the local event coordinate with saturation int.
 * @param point The int32 physical coordinate relative to owner.
 * @param origin Start of the component on the same axis as owner.
 * @return Difference in the int range; overflow saturates without sign loss.
 */
static int data_local(int32_t point, int origin)
{
    int64_t value = (int64_t)point - origin;
    return value < INT_MIN ? INT_MIN : value > INT_MAX ? INT_MAX : (int)value;
}

/**
 * @brief Deliveres an unchangeable packet directly to the classic/UTF-8 processor without conversions/allotments.
 * @param app The retained UI thread application, not NULL.
 * @param state A snapshot with a live payload reference, not NULL; point refers to the passed
 *     window. A live alias is allowed for the source; the receiver snapshot uses its local
 *     point.
 * @param window Recipient owner to re-search ID or NULL for missing recipient.
 * @param id Persistent recipient ID; missing/remote recipient is skipped.
 * @param type One of the TKUI_DATA_* events.
 * @param cancelled Cancel sign for COMPLETED; zero for other events.
 * @return STARTING accepts !cancel; other events handled&&!cancel, otherwise zero. Payload and
 *     notifying are held until returned; callback can cancel the live session.
 */
static int data_notify(tkui_app *app,
                       const tkui_data_drag_state *state,
                       tkui_window *window,
                       tkui_widget_id id,
                       tkui_event_type type,
                       int cancelled)
{
    tkui_widget *node = data_find(window, id);
    tkui_binding *binding = node ? node->state.binding : NULL;
    tkui_data_payload *payload = state->payload;
    tkui_sdl_app_sdk_guard previous, released = { 0, 0 };
    int accepted, dispatched, index, x, y;
    if (!binding || (!binding->handler && !binding->handler_utf8) || !payload)
    {
        return type == TKUI_DATA_DRAG_STARTING;
    }
    if (app->data_drag.notifying == INT_MAX || !tkui_data_payload_retain(payload))
    {
        return 0;
    }
    index = type == TKUI_DATA_DRAG_STARTING || type == TKUI_DATA_DRAG_COMPLETED
                ? state->index
                : data_index(node, state->point, 0);
    x = data_local(state->point.x, node->state.layout_bounds.left);
    y = data_local(state->point.y, node->state.layout_bounds.top);
    ++app->data_drag.notifying;
    previous = tkui_sdl_app_sdk_enter(app);
    tkui_sdl_app_sdk_leave(app, released);
    if (binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = type;
        event.source = node;
        event.index = index;
        event.item_id = state->item_id;
        event.drag_source_id = state->source_id;
        event.drag_x = x;
        event.drag_y = y;
        event.drag_items = payload->items_utf8;
        event.drag_item_count = payload->count;
        event.text = payload->items_utf8[payload->primary].text;
        event.cancel = cancelled;
        dispatched = tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
        accepted = dispatched && (type == TKUI_DATA_DRAG_STARTING ? !event.cancel
                                                                  : event.handled && !event.cancel);
    }
    else
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = node;
        event.index = index;
        event.item_id = state->item_id;
        event.drag_source_id = state->source_id;
        event.drag_x = x;
        event.drag_y = y;
        event.drag_items = payload->items;
        event.drag_item_count = payload->count;
        event.text = payload->items[payload->primary].text;
        event.cancel = cancelled;
        dispatched = tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
        accepted = dispatched && (type == TKUI_DATA_DRAG_STARTING ? !event.cancel
                                                                  : event.handled && !event.cancel);
    }
    tkui_sdl_app_sdk_leave(app, previous);
    --app->data_drag.notifying;
    tkui_data_payload_release(payload);
    return accepted;
}

/**
 * @brief Saves the live session, captures and updates the hover to LEAVE/COMPLETED with the old payload.
 * @param app The retained UI thread application, not NULL.
 * @param source Borrowed source or NULL for searching by ID; detached source is allowed.
 * @param success A non-zero value indicates the DROP accepting whole.
 * @return Nothing is returned; callbacks can remove the owner or start a new gesture.
 *     Synchronization to DATA callbacks does not clear the capture of another owner or new
 *     session.
 */
static void data_finish(tkui_app *app, tkui_widget *source, int success)
{
    tkui_data_drag_state state, target_state;
    tkui_window *window = data_window(app, app->data_drag_window);
    tkui_window *target_window = data_window(app, app->data_drag_target_window);
    tkui_data_drag_point target_point = app->data_drag_target_point;
    if (!source)
    {
        source = data_find(window, app->data_drag.source_id);
    }
    tkui_data_drag_detach(&app->data_drag, &state);
    app->data_drag_window = TKUI_WIDGET_ID_NONE;
    app->data_drag_target_window = TKUI_WIDGET_ID_NONE;
    memset(&app->data_drag_target_point, 0, sizeof(app->data_drag_target_point));
    if (window)
    {
        tkui_sdl_app_data_drag_capture(window, source, 0);
        tkui_sdl_app_data_drag_sync_pointer(window, NULL);
    }
    if (state.active)
    {
        /* COMPLETED preserves the last point of the source; LEAVE uses the recipient's owner. */
        target_state = state;
        target_state.point = target_point;
        data_notify(app, &target_state, target_window, state.target_id, TKUI_DATA_DRAG_LEAVE, 0);
        data_notify(app, &state, window, state.source_id, TKUI_DATA_DRAG_COMPLETED, !success);
    }
    tkui_data_payload_release(state.payload);
    if (window)
    {
        tkui_sdl_app_refresh_cursor(window);
    }
    if (target_window && target_window != window)
    {
        tkui_sdl_app_refresh_cursor(target_window);
    }
}

/**
 * @brief Selects the nearest resolved ancestor under the actual top surface.
 * @param window A live owner of the recipient with a ready geometry, not NULL.
 * @param point The physical point owner; outside the window does not give the recipient.
 * @return Borrowed available drop receiver or NULL; no memory is allocated.
 */
static tkui_widget *data_target(tkui_window *window, tkui_data_drag_point point)
{
    tkui_widget *node = (tkui_widget *)tkui_core_hit_find(
        &tkui_sdl_app_tree, window, point.x, point.y, tkui_sdl_app_data_drag_hit_read, window);
    for (; node; node = node->state.parent)
    {
        if (node->state.drop_enabled && data_available(node, window))
        {
            return node;
        }
    }
    return NULL;
}

/**
 * @brief Updates ENTER/OVER/LEAVE, re-checking generation and availability after callback.
 * @param app The retained UI thread application, not NULL.
 * @param window The recipient's live owner or NULL outside of windows; callback can be removed.
 * @param point The physical point owner.
 * @return Returns nothing; accepted applies only to the last live target.
 */
static void data_pointer(tkui_app *app, tkui_window *window, tkui_data_drag_point point)
{
    tkui_data_drag_state *state = &app->data_drag;
    tkui_widget *target = window ? data_target(window, point) : NULL;
    tkui_widget_id id = target ? target->state.id : TKUI_WIDGET_ID_NONE;
    tkui_window *previous_window = data_window(app, app->data_drag_target_window);
    tkui_data_drag_state notification = *state;
    uint64_t serial = state->serial;
    int accepted;
    state->accepted = 0;
    notification.point = app->data_drag_target_point;
    if (state->target_id != id || previous_window != window)
    {
        tkui_widget_id previous = state->target_id;
        state->target_id = TKUI_WIDGET_ID_NONE;
        app->data_drag_target_window = TKUI_WIDGET_ID_NONE;
        data_notify(app, &notification, previous_window, previous, TKUI_DATA_DRAG_LEAVE, 0);
        if (state->serial != serial || !state->active)
        {
            return;
        }
        app->data_drag_target_window = window ? window->state.id : TKUI_WIDGET_ID_NONE;
        app->data_drag_target_point = point;
        if (previous_window && previous_window != window)
        {
            /* When capture OS is not obliged to send the previous window LEAVE; its hover we take ourselves. */
            previous_window->input.pointer_valid = 0;
            tkui_sdl_app_data_drag_sync_pointer(previous_window, NULL);
            tkui_sdl_app_refresh_cursor(previous_window);
            if (state->serial != serial || !state->active)
            {
                return;
            }
        }
        target = data_find(window, id);
        if (!data_available(target, window) || !target->state.drop_enabled)
        {
            return;
        }
        state->target_id = id;
        notification = *state;
        notification.point = point;
        accepted = data_notify(app, &notification, window, id, TKUI_DATA_DRAG_ENTER, 0);
    }
    else
    {
        app->data_drag_target_point = point;
        notification = *state;
        notification.point = point;
        accepted = data_notify(app, &notification, window, id, TKUI_DATA_DRAG_OVER, 0);
    }
    if (state->serial == serial && state->active)
    {
        target = data_find(window, id);
        state->accepted = accepted && data_available(target, window) && target->state.drop_enabled;
    }
}
#endif

/**
 * @brief Sets the general pass flag and cancels the affected session before returning from the setter.
 * @param node A live UI thread handle or NULL for error.
 * @param enabled A non-zero value includes the transmission direction.
 * @param operation Zero — drop, one — drag, two — batch selection.
 * @return OK or check/collector error; minimal backend saves flags without input.
 */
static tkui_status data_configure(tkui_widget *node, int enabled, int operation)
{
    tkui_status status = tkui_sdl_app_widget_check(node);
    tkui_app *app;
    int cancel = !enabled;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = node->state.app;
    if (node->state.kind == TKUI_MENU_FLYOUT ||
        (operation && node->state.kind != TKUI_LIST_BOX && node->state.kind != TKUI_LIST_VIEW &&
         node->state.kind != TKUI_TREE_VIEW))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    if (operation == 2)
    {
        cancel = node->state.drag_selection_enabled != (enabled != 0);
        node->state.drag_selection_enabled = enabled != 0;
    }
    else if (operation)
    {
        node->state.drag_enabled = enabled != 0;
    }
    else
    {
        node->state.drop_enabled = enabled != 0;
    }
    if (cancel)
    {
        tkui_sdl_app_data_drag_cancel_branch(node);
    }
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}

/**
 * @brief Allows mouse drag of independent text in a list or tree.
 * @param widget Live ListBox/ListView/TreeView UI thread, not NULL.
 * @param enabled A non-zero value allows drag; disconnecting cancels your session.
 * @return OK or component/stream/collector error; model does not change.
 */
tkui_status tkui_set_drag_enabled(tkui_widget *widget, int enabled)
{
    return data_configure(widget, enabled, 1);
}

/**
 * @brief Allows pre-click snapshot of the entire selection for plain click of the selected string.
 * @param widget Live ListBox/ListView/TreeView UI thread, not NULL.
 * @param enabled A non-zero value allows batch; changing the mode cancels the current port.
 * @return OK or component/stream/collector error; drag permission is set separately.
 */
tkui_status tkui_set_drag_selection_enabled(tkui_widget *widget, int enabled)
{
    return data_configure(widget, enabled, 2);
}

/**
 * @brief Allows the component to accept an independent packet from the SDL router of this application.
 * @param widget A live UI thread component, not NULL, except MenuFlyout.
 * @param enabled A non-zero value allows drop; disconnecting cancels the commit to the branch.
 * @return OK or component/stream/collector error; write to model performs DROP callback.
 */
tkui_status tkui_set_drop_enabled(tkui_widget *widget, int enabled)
{
    return data_configure(widget, enabled, 0);
}

/**
 * @brief Prepares the immutable packet before the normal string selection and passes the logical capture owner.
 * @param node The retained UI thread source under the external SDK/lifetime guard, not NULL.
 * @param event Borrowed LEFT DOWN snapshot, not NULL.
 * @param window The retained source window of the router, not NULL.
 * @return Returns nothing; OOM/read errors save the normal click without DATA events.
 */
void tkui_sdl_app_data_drag_down(tkui_widget *node,
                                 const tkui_sdl_event *event,
                                 tkui_window *window)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = node->state.app;
    tkui_data_drag_state *state = &app->data_drag;
    tkui_data_drag_point point;
    tkui_sdl_input_target target;
    tkui_data_payload *payload;
    uint64_t token;
    int index;
    if (event->type != TKUI_SDL_EVENT_POINTER_DOWN || event->button != TKUI_SDL_BUTTON_LEFT ||
        !node->state.drag_enabled || state->source_id || state->notifying ||
        (!node->list && !node->tree) || !data_available(node, window) ||
        !data_point(window, event, &point))
    {
        return;
    }
    tkui_sdl_app_input_read(node, &target, window);
    if (!tkui_core_rect_contains(&target.hit.clip, point.x, point.y))
    {
        return;
    }
    index = data_index(node, point, 1);
    if (index < 0)
    {
        return;
    }
    token = tkui_data_drag_arm(state, node->state.id, index, point);
    if (!token)
    {
        return;
    }
    app->data_drag_window = window->state.id;
    ++state->notifying;
    payload = data_snapshot(node, index, event->modifiers, token);
    --state->notifying;
    if (!payload || state->serial != token || !data_available(node, window) ||
        !node->state.drag_enabled || !tkui_data_drag_attach(state, token, payload))
    {
        tkui_data_payload_release(payload);
        if (state->serial == token)
        {
            data_finish(app, node, 0);
        }
        return;
    }
    if (!tkui_sdl_app_data_drag_capture(window, node, 1))
    {
        data_finish(app, node, 0);
    }
#else
    (void)node;
    (void)event;
    (void)window;
#endif
}

/**
 * @brief Cancels the session if the source/target matches a live or disconnect branch.
 * @param root The retained root of the UI thread branch, not NULL; called until memory is released.
 * @return Nothing is returned; finish cleans the session before events and does not create new allocations.
 */
void tkui_sdl_app_data_drag_cancel_branch(tkui_widget *root)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = root->state.app;
    tkui_widget *node = root, *source = NULL;
    int affected = root->state.id == app->data_drag_target_window;
    if (!app->data_drag.source_id)
    {
        return;
    }
    while (node)
    {
        if (node->state.id == app->data_drag.source_id)
        {
            source = node;
            affected = 1;
        }
        if (node->state.id == app->data_drag.target_id)
        {
            affected = 1;
        }
        if (node->state.first_child)
        {
            node = node->state.first_child;
            continue;
        }
        while (node != root && !node->state.next)
        {
            node = node->state.parent;
        }
        node = node == root ? NULL : node->state.next;
    }
    if (affected)
    {
        data_finish(app, source, 0);
    }
#else
    (void)root;
#endif
}

/**
 * @brief Intercepts MOVE/UP/Escape and loses source owner to normal routing.
 * @param app Live application UI thread, not NULL; callbacks are held by the dispatch guard.
 * @param event Borrowed SDL snapshot, not NULL.
 * @param handled Required event absorption output, not NULL.
 * @return OK or error of argument/coordinate; active move accepts local MOVE/UP of another live
 *     window of this application. Pending and foreign app do not change coordinate system.
 *     Ordinary pending UP does not clear the list/tree gesture to its default handler. Active
 *     MOVE/UP negotiates pointer/hover to DATA callbacks and checks generation again. On
 *     confirmed capture the native-adapter releases the source point to the actual recipient;
 *     outside client windows MOVE removes target and UP cancels the move without releasing the
 *     foreign capture. The first MOVE after STARTING re-passes the active branch exactly once
 *     so that ENTER does not wait for the next move when crossing the window border at the same
 *     time as the drag threshold.
 */
tkui_status tkui_sdl_app_data_drag_event(tkui_app *app, const tkui_sdl_event *event, int *handled)
{
    if (!app || !event || !handled)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *handled = 0;
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_data_drag_state *state = &app->data_drag;
        tkui_window *window, *receiver;
        tkui_widget *source;
        tkui_data_drag_point point;
        tkui_sdl_event redirected;
        uint64_t token;
        tkui_status status = TKUI_OK;
        int native_outside = 0;
        int pointer = event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
                      event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                      event->type == TKUI_SDL_EVENT_POINTER_UP;
        if (state->notifying && event->type != TKUI_SDL_EVENT_QUIT)
        {
            *handled = state->source_id && pointer;
            return TKUI_OK;
        }
        if (!state->source_id)
        {
            return TKUI_OK;
        }
        window = data_window(app, app->data_drag_window);
        receiver = data_event_window(app, event->window);
        source = data_find(window, state->source_id);
        tkui_sdl_app_dispatch_begin(app);
        if (event->type == TKUI_SDL_EVENT_QUIT)
        {
            /* A loop can end without destroy: the capture and payload are not left until a new run. */
            data_finish(app, source, 0);
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        if (!data_available(source, window) || !source->state.drag_enabled ||
            window->input.captured != state->source_id)
        {
            *handled = state->active && pointer;
            data_finish(app, source, 0);
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            *handled = state->active || event->key == TKUI_SDL_KEY_ESCAPE;
            if (event->key == TKUI_SDL_KEY_ESCAPE)
            {
                data_finish(app, source, 0);
            }
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        if (state->active && receiver == window &&
            (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
             (event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT)) &&
            data_capture_confirmed(window))
        {
            tkui_sdl_window *native_target = NULL;
            float target_x = 0, target_y = 0;
            tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
            tkui_sdl_status resolved = tkui_sdl_window_pointer_target(
                window->native, event->x, event->y, &native_target, &target_x, &target_y);
            tkui_sdl_app_sdk_leave(app, guard);
            if (resolved != TKUI_SDL_OK && resolved != TKUI_SDL_UNSUPPORTED)
            {
                /* The native hit test error does not allow DROP on the surface under the other window. */
                *handled = 1;
                data_finish(app, source, 0);
                return tkui_sdl_app_dispatch_end(
                    app, resolved == TKUI_SDL_ARGUMENT ? TKUI_ERROR_ARGUMENT : TKUI_ERROR_PLATFORM);
            }
            if (resolved == TKUI_SDL_OK)
            {
                if (!data_point(window, event, &point))
                {
                    return tkui_sdl_app_dispatch_end(app, TKUI_ERROR_ARGUMENT);
                }
                /* COMPLETED remains in the source system even when DROP gets another window. */
                state->point = point;
                window->input.pointer_x = event->x;
                window->input.pointer_y = event->y;
                window->input.pointer_valid = native_target == window->native;
                if (native_target != window->native)
                {
                    uint64_t serial = state->serial;
                    status = tkui_sdl_app_data_drag_sync_pointer(window, NULL);
                    if (status != TKUI_OK || state->serial != serial || !state->active ||
                        !data_available(source, window))
                    {
                        *handled = 1;
                        if (state->serial == serial)
                        {
                            data_finish(app, source, 0);
                        }
                        return tkui_sdl_app_dispatch_end(app, status);
                    }
                }
                redirected = *event;
                redirected.window = native_target;
                redirected.x = target_x;
                redirected.y = target_y;
                event = &redirected;
                receiver = data_event_window(app, native_target);
                native_outside = native_target == NULL;
            }
            /* Only UNSUPPORTED preserves the local backend route without the native adapter. */
        }
        if (receiver && event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
        {
            if (receiver == window && !data_capture_confirmed(window))
            {
                data_finish(app, source, 0);
            }
            else if (state->active && app->data_drag_target_window == receiver->state.id)
            {
                tkui_data_drag_state notification = *state;
                tkui_widget_id previous = state->target_id;
                uint64_t serial = state->serial;
                notification.point = app->data_drag_target_point;
                state->target_id = TKUI_WIDGET_ID_NONE;
                state->accepted = 0;
                app->data_drag_target_window = TKUI_WIDGET_ID_NONE;
                data_notify(app, &notification, receiver, previous, TKUI_DATA_DRAG_LEAVE, 0);
                if (state->serial == serial && state->active)
                {
                    status = tkui_sdl_app_refresh_cursor(receiver);
                }
            }
            /* A normal router will remove the hover, saving the confirmed custom capture until MOVE/UP. */
            return tkui_sdl_app_dispatch_end(app, status);
        }
        if ((pointer && ((!receiver && !native_outside) || (!state->active && receiver != window) ||
                         (receiver != window && event->type == TKUI_SDL_EVENT_POINTER_DOWN))) ||
            ((event->window == window->native ||
              (receiver && app->data_drag_target_window == receiver->state.id)) &&
             (event->type == TKUI_SDL_EVENT_FOCUS_LOST || event->type == TKUI_SDL_EVENT_HIDDEN ||
              event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_RESIZED ||
              event->type == TKUI_SDL_EVENT_SCALE_CHANGED)))
        {
            *handled = state->active && pointer;
            data_finish(app, source, 0);
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        if (native_outside)
        {
            uint64_t serial = state->serial;
            tkui_data_drag_point nowhere = { 0, 0 };
            *handled = 1;
            data_pointer(app, NULL, nowhere);
            if (state->serial == serial && state->active)
            {
                if (event->type == TKUI_SDL_EVENT_POINTER_UP ||
                    !(event->buttons & TKUI_SDL_BUTTON_LEFT))
                {
                    data_finish(app, source, 0);
                }
                else
                {
                    status = tkui_sdl_app_refresh_cursor(window);
                }
            }
            return tkui_sdl_app_dispatch_end(app, status);
        }
        if (!receiver ||
            (event->type != TKUI_SDL_EVENT_POINTER_MOVE &&
             !(event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT)))
        {
            *handled = state->active && pointer;
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        if (!data_point(receiver, event, &point))
        {
            return tkui_sdl_app_dispatch_end(app, TKUI_ERROR_ARGUMENT);
        }
        token = state->serial;
        if (!state->active && event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            tkui_data_drag_state snapshot;
            tkui_data_drag_detach(state, &snapshot);
            app->data_drag_window = TKUI_WIDGET_ID_NONE;
            tkui_data_payload_release(snapshot.payload);
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        *handled = state->active;
        if (receiver == window)
        {
            state->point = point;
        }
        status = tkui_sdl_app_data_drag_sync_pointer(receiver, event);
        if (status != TKUI_OK || state->serial != token || !data_available(source, window) ||
            !source->state.drag_enabled || window->input.captured != state->source_id ||
            !data_available(receiver, receiver))
        {
            /* Hover can cause deletion/cancel: the new session and its capture remain intact. */
            if (state->serial == token)
            {
                data_finish(app, source, 0);
            }
            return tkui_sdl_app_dispatch_end(app, status);
        }
        if (event->type == TKUI_SDL_EVENT_POINTER_MOVE && !(event->buttons & TKUI_SDL_BUTTON_LEFT))
        {
            *handled = state->active;
            data_finish(app, source, 0);
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        if (!state->active)
        {
            /* Pending hover callbacks do not get COMPLETED before STARTING: start goes after them. */
            if (!tkui_data_drag_start(
                    state, token, point, app->preferences.drag_width, app->preferences.drag_height))
            {
                return tkui_sdl_app_dispatch_end(app, TKUI_OK);
            }
            tkui_sdl_app_data_drag_clear_press(source);
            if (!data_notify(app, state, window, state->source_id, TKUI_DATA_DRAG_STARTING, 0) ||
                state->serial != token || !data_available(source, window) ||
                window->input.captured != state->source_id)
            {
                if (state->serial == token)
                {
                    data_finish(app, source, 0);
                }
                *handled = 1;
                return tkui_sdl_app_dispatch_end(app, TKUI_OK);
            }
            if (data_capture_confirmed(window))
            {
                /* The session is already active, so the nested processing does not repeat STARTING. The external
                 * dispatch holds the windows and payload until the second pass returns. */
                status = tkui_sdl_app_data_drag_event(app, event, handled);
                return tkui_sdl_app_dispatch_end(app, status);
            }
        }
        *handled = 1;
        data_pointer(app, receiver, point);
        if (event->type == TKUI_SDL_EVENT_POINTER_UP && state->serial == token && state->active)
        {
            tkui_data_drag_state notification = *state;
            notification.point = point;
            int success =
                state->accepted &&
                data_notify(app, &notification, receiver, state->target_id, TKUI_DATA_DROP, 0);
            if (state->serial == token)
            {
                data_finish(app, source, success);
            }
        }
        else if (state->serial == token && state->active)
        {
            status = tkui_sdl_app_refresh_cursor(receiver);
            if (status == TKUI_OK && receiver != window)
            {
                /* The SDK still delivers the pointer to the source; its cursor reflects the drop target. */
                status = tkui_sdl_app_refresh_cursor(window);
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_OK;
#endif
}
