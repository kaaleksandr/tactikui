/** @file tkui_sdl_app_tree_items.c @brief Public UTF-8 SDL TreeView model and atomic snapshots. */
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_tree_model.h>
#include <tactik/core/tkui_tree_navigation.h>
#include <tactik/core/tkui_tree_removal.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_tree_internal.h"
#include "tkui_sdl_app_text_internal.h"
#endif

/** @brief Internal operations on the single UTF-8 model; parameters described in tree_apply. */
typedef enum tree_operation
{
    TREE_INSERT,
    TREE_TEXT,
    TREE_MOVE,
    TREE_REMOVE,
    TREE_CLEAR,
    TREE_SORT,
    TREE_EXPAND,
    TREE_HINT,
    TREE_SELECTION_MODE,
    TREE_SELECT,
    TREE_SELECT_ALL,
    TREE_CHECK,
    TREE_CHECKBOXES,
    TREE_ROW_HEIGHT,
    TREE_INDENTATION
} tree_operation;

/** @brief Call discovery stack: forbids reentry of one ID, allowing work with neighbors. */
typedef struct tkui_sdl_tree_expansion
{
    int item;
    struct tkui_sdl_tree_expansion *previous;
} tkui_sdl_tree_expansion;

/**
 * @brief Checks the flow, lifetime, type and availability of the text backend.
 * @param widget Borrowed handle or NULL.
 * @return OK or error; without text returns UNSUPPORTED before accessing resources.
 */
static tkui_status tree_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_TREE_VIEW)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Returns the only model after a successful tree_check.
 * @param widget Verified TreeView, not NULL; borrowed until returned.
 * @return Borrowed model; without text NULL, this path is closed by tree_check.
 */
static tkui_tree_model *tree_model(const tkui_widget *widget)
{
#ifdef TACTIK_SDL_APP_TEXT
    return &widget->tree->model;
#else
    (void)widget;
    return NULL;
#endif
}

/**
 * @brief Checks the persistent ID before reading the host's own data.
 * @param widget Borrowed TreeView or NULL.
 * @param item Permanent live ID; -1 is not allowed.
 * @return Borrowed node until next mutation or NULL with last_status error.
 */
static const tkui_core_tree_item *tree_item(const tkui_widget *widget, int item)
{
    const tkui_core_tree_item *node;
    if (tree_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    node = tkui_core_tree_model_item(tree_model(widget), item);
    if (!node)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return node;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Compares the unique states of selection by constant IDs before and after mutation.
 * @param previous Source model, not NULL; not changed.
 * @param candidate Prepared model, not NULL; removed ID is considered UNCHECKED.
 * @return 1 if full/partial choice is distinguished, otherwise 0; no allocations.
 */
static int tree_selection_changed(const tkui_tree_model *previous, const tkui_tree_model *candidate)
{
    int item,
        limit = previous->next_id > candidate->next_id ? previous->next_id : candidate->next_id;
    for (item = 0; item < limit; ++item)
    {
        const tkui_core_tree_item *before = tkui_core_tree_model_item(previous, item);
        const tkui_core_tree_item *after = tkui_core_tree_model_item(candidate, item);
        tkui_tree_check_state old_state = before ? before->selection_state : TKUI_TREE_UNCHECKED;
        tkui_tree_check_state new_state = after ? after->selection_state : TKUI_TREE_UNCHECKED;
        if (old_state != new_state)
        {
            return 1;
        }
    }
    return 0;
}
#endif

/**
 * @brief Publishes the model change along with the visible projection and resources of the entire window.
 * @param widget Borrowed TreeView or NULL; retained during callbacks.
 * @param operation The operation of either model or selection; listed in tree_operation.
 * @param item The live ID of the host to be changed; for SORT parent or -1; otherwise not used.
 * @param parent Parent INSERT/MOVE, recursive SORT, EXPAND/HINT/SELECT/SELECT_ALL flag, or
 * SELECTION_MODE mode, checked CHECK, setting CHECKBOXES/ROW_HEIGHT/INDENTATION.
 * @param before Neighbor INSERT/MOVE or descending flag for SORT.
 * @param text Strict UTF-8 for INSERT/TEXT; otherwise NULL, copied by the model.
 * @param data Borrowing data for INSERT; otherwise NULL.
 * @param inserted Optional output of new ID; changes only after commit.
 * @return OK or error; model, projection and frame are saved if preparation fails.
 */
static tkui_status tree_apply_guarded(tkui_widget *widget,
                                      tree_operation operation,
                                      int item,
                                      int parent,
                                      int before,
                                      const char *text,
                                      void *data,
                                      int *inserted)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_sdk_guard guard;
        tkui_tree_model candidate, previous;
        tkui_tree_projection projection = { 0 }, previous_projection;
        tkui_tree_view_state state = widget->state.tree_view, previous_state = state;
        int new_item = -1, selection_changed = 0;
        tkui_core_tree_model_init(&candidate);
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        status = tkui_core_tree_model_clone(&widget->tree->model, &candidate);
        if (status == TKUI_OK)
        {
            switch (operation)
            {
                case TREE_INSERT:
                    status = tkui_core_tree_model_insert(
                        &candidate, parent, before, text, data, &new_item);
                    break;
                case TREE_TEXT:
                    status = tkui_core_tree_model_set_text(&candidate, item, text);
                    break;
                case TREE_MOVE:
                    status = tkui_core_tree_model_move(&candidate, item, parent, before);
                    if (status == TKUI_OK)
                    {
                        status = tkui_core_tree_model_visible_current(
                            &candidate, state.current, &state.current);
                    }
                    break;
                case TREE_REMOVE:
                    status =
                        tkui_core_tree_model_removal_current(&candidate,
                                                             item,
                                                             state.current,
                                                             widget->state.selection_after_remove,
                                                             &state.current);
                    if (status == TKUI_OK)
                    {
                        status = tkui_core_tree_model_remove(&candidate, item);
                    }
                    break;
                case TREE_CLEAR:
                    tkui_core_tree_model_clear(&candidate);
                    state.current = -1;
                    state.top = state.left = 0;
                    tkui_core_prefix_search_reset(&state.search);
                    break;
                case TREE_SORT:
                    status = tkui_core_tree_model_sort(&candidate, item, parent, before);
                    break;
                case TREE_EXPAND:
                    status = tkui_core_tree_model_set_expanded(&candidate, item, parent);
                    if (status == TKUI_OK)
                    {
                        status = tkui_core_tree_model_visible_current(
                            &candidate, state.current, &state.current);
                    }
                    break;
                case TREE_HINT:
                    status = tkui_core_tree_model_set_children_hint(&candidate, item, parent);
                    break;
                case TREE_SELECTION_MODE:
                case TREE_SELECT_ALL:
                {
                    int root;
                    for (root = candidate.first; root >= 0; root = candidate.items[root].next)
                    {
                        status = tkui_core_tree_model_select(
                            &candidate, root, operation == TREE_SELECT_ALL && parent);
                    }
                    if (operation == TREE_SELECTION_MODE)
                    {
                        state.selection_mode = (tkui_tree_view_selection_mode)parent;
                        if (state.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION &&
                            state.current >= 0)
                        {
                            status = tkui_core_tree_model_select(&candidate, state.current, 1);
                        }
                    }
                    selection_changed = state.selection_mode != previous_state.selection_mode ||
                                        candidate.revision != widget->tree->model.revision;
                    break;
                }
                case TREE_SELECT:
                    status = tkui_core_tree_model_select(&candidate, item, parent);
                    selection_changed = candidate.revision != widget->tree->model.revision;
                    break;
                case TREE_CHECK:
                    status = tkui_core_tree_model_set_check(
                        &candidate, item, (tkui_tree_check_state)parent);
                    break;
                case TREE_CHECKBOXES:
                    state.checkboxes = parent;
                    break;
                case TREE_ROW_HEIGHT:
                    state.row_height = parent;
                    break;
                case TREE_INDENTATION:
                    state.indentation = parent;
                    break;
            }
        }
        if (status == TKUI_OK)
        {
            if (state.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION &&
                previous_state.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION)
            {
                selection_changed = tree_selection_changed(&widget->tree->model, &candidate);
            }
            status = tkui_core_tree_projection_build(&candidate, &projection);
        }
        if (status == TKUI_OK)
        {
            /* There are no external callbacks when publishing the model; late OOM rolls the entire window. */
            previous = widget->tree->model;
            previous_projection = widget->tree->projection;
            widget->tree->model = candidate;
            widget->tree->projection = projection;
            widget->state.tree_view = state;
            if (window->state.update_depth)
            {
                status = tkui_sdl_app_tree_stage(widget,
                                                 &app->state.effective_theme,
                                                 window->size.display_scale,
                                                 app->state.high_contrast);
                tkui_sdl_app_tree_finish(widget, status == TKUI_OK);
                if (status == TKUI_OK)
                {
                    window->state.layout_pending = 1;
                }
            }
            else
            {
                status = tkui_sdl_app_text_relayout_atomic(window);
            }
            if (status == TKUI_OK)
            {
                candidate = previous;
                projection = previous_projection;
                if (inserted)
                {
                    *inserted = new_item;
                }
                tkui_sdl_canvas_invalidate(window->canvas, NULL);
            }
            else
            {
                widget->tree->model = previous;
                widget->tree->projection = previous_projection;
                widget->state.tree_view = previous_state;
            }
        }
        tkui_core_tree_projection_dispose(&projection);
        tkui_core_tree_model_dispose(&candidate);
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && !widget->state.tree_view.update_depth &&
            (selection_changed || previous_state.current != widget->state.tree_view.current))
        {
            tkui_sdl_app_value_event(widget, TKUI_CHANGE, widget->state.tree_view.current);
        }
        if (status == TKUI_OK && operation == TREE_CHECK && !widget->state.dead &&
            tkui_core_tree_model_item(tree_model(widget), item))
        {
            tkui_sdl_app_value_event(widget, TKUI_ITEM_CHECK, item);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)operation;
    (void)item;
    (void)parent;
    (void)before;
    (void)text;
    (void)data;
    (void)inserted;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Quietly finishes editing before mutation and holds the tree until events are published.
 * @param widget Borrowed TreeView or NULL; checked before reading state.
 * @param operation Model/state operation from tree_operation.
 * @param item Live operation ID or -1 according to tree_apply_guarded rules.
 * @param parent Parent, flag or setting of tree_apply_guarded rules.
 * @param before Neighbor, flag or top row according to tree_apply_guarded rules.
 * @param text Borrowing strict UTF-8 for INSERT/TEXT, otherwise NULL.
 * @param data Borrowing data is INSERT or NULL.
 * @param inserted Optional output of new ID; changes only after commit.
 * @return OK or error; stopping the editor may fail before changing the model.
 */
static tkui_status tree_apply(tkui_widget *widget,
                              tree_operation operation,
                              int item,
                              int parent,
                              int before,
                              const char *text,
                              void *data,
                              int *inserted)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_dispatch_begin(app);
        status = tkui_sdl_app_tree_edit_cancel(widget, 0);
        if (status == TKUI_OK && !widget->state.dead)
        {
            status =
                tree_apply_guarded(widget, operation, item, parent, before, text, data, inserted);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return tree_apply_guarded(widget, operation, item, parent, before, text, data, inserted);
#endif
}

/**
 * @brief Inserts its own UTF-8 caption before the neighbor, while retaining the persistent IDs.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Live parent or -1 for the root list.
 * @param before_item_id Alive child of parent or -1 to add to the end.
 * @param text Strict UTF-8 up to 65536 bytes with zero, not NULL; copied.
 * @param data Borrowing data is either NULL; the tree does not release it.
 * @return New permanent ID or -1 with reason in last_status; failure does not consume ID.
 */
int tkui_tree_view_insert_item_utf8(
    tkui_widget *widget, int parent_item_id, int before_item_id, const char *text, void *data)
{
    int inserted = -1;
    tree_apply(widget, TREE_INSERT, -1, parent_item_id, before_item_id, text, data, &inserted);
    return inserted;
}

/**
 * @brief Adds the last child node of the parent via atomic insertion.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Alive parent or -1 for roots.
 * @param text Strict UTF-8 up to 65536 bytes with zero, not NULL; copied.
 * @param data Borrowing data is either NULL.
 * @return New permanent ID or -1 on error; data is not released.
 */
int tkui_tree_view_add_item_utf8(tkui_widget *widget,
                                 int parent_item_id,
                                 const char *text,
                                 void *data)
{
    return tkui_tree_view_insert_item_utf8(widget, parent_item_id, -1, text, data);
}

/**
 * @brief Returns the caption directly from the single UTF-8 model.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param buffer UTF-8 or NULL output for size request; ownership is not passed.
 * @param capacity Capacity in bytes with zero; the small buffer is not changed.
 * @return Required capacity with zero or 0 in case of error.
 */
size_t tkui_tree_view_get_item_text_utf8(const tkui_widget *widget,
                                         int item_id,
                                         char *buffer,
                                         size_t capacity)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    size_t required;
    if (!item)
    {
        return 0;
    }
    required = strlen(item->text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, item->text, required);
    }
    return required;
}

/**
 * @brief Replaces the caption with the prepared tree drawing.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param text Strict UTF-8 up to 65536 bytes with zero, not NULL; alias models are allowed.
 * @return OK or error; model and frame are saved on failure.
 */
tkui_status tkui_tree_view_set_item_text_utf8(tkui_widget *widget, int item_id, const char *text)
{
    return tree_apply(widget, TREE_TEXT, item_id, -1, -1, text, NULL, NULL);
}

/**
 * @brief Returns the whole number of live nodes regardless of the discovery.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return A non-negative number of nodes or 0 if last_status is in error.
 */
int tkui_tree_view_count(const tkui_widget *widget)
{
    return tree_check(widget) == TKUI_OK ? tree_model(widget)->count : 0;
}

/**
 * @brief Reserved permanent IDs without changing the model and drawing.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param capacity A non-negative number of slots, including removed IDs.
 * @return OK or error; less capacity does not change anything.
 */
tkui_status tkui_tree_view_reserve(tkui_widget *widget, int capacity)
{
    tkui_status status = tree_check(widget);
    if (status == TKUI_OK)
    {
        status = tkui_core_tree_model_reserve(tree_model(widget), capacity);
        tkui_sdl_app_remember(widget->state.app, status);
    }
    return status;
}

/**
 * @brief Moves the entire branch, keeping the IDs, captions, and borrowed data.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id A live, persistent branch root ID.
 * @param parent_item_id A new parent is either live or -1; the child item_id is not allowed.
 * @param before_item_id Alive child of the new parent or -1 for end.
 * @return OK or error; the current node is consistent with the unfolded ancestors.
 */
tkui_status tkui_tree_view_move_item(tkui_widget *widget,
                                     int item_id,
                                     int parent_item_id,
                                     int before_item_id)
{
    return tree_apply(widget, TREE_MOVE, item_id, parent_item_id, before_item_id, NULL, NULL, NULL);
}

/**
 * @brief Removes the implemented branch and publishes the new drawing atomically.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live permanent ID; old IDs are no longer used.
 * @return OK or error; data is not released, current takes into account selection_after_remove.
 */
tkui_status tkui_tree_view_remove_item(tkui_widget *widget, int item_id)
{
    return tree_apply(widget, TREE_REMOVE, item_id, -1, -1, NULL, NULL, NULL);
}

/**
 * @brief Cleans the tree, keeping the history of permanent IDs.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return OK or error; current, scroll, and Unicode search are dropped at commit.
 */
tkui_status tkui_tree_view_clear(tkui_widget *widget)
{
    return tree_apply(widget, TREE_CLEAR, -1, -1, -1, NULL, NULL, NULL);
}

/**
 * @brief Reads borrowed user data from the host.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @return data or NULL; NULL is also possible if last_status is in error.
 */
void *tkui_tree_view_get_item_data(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->data : NULL;
}

/**
 * @brief Overrides borrowed host data without transferring ownership.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param data The new borrowed pointer is either NULL; the old one is not released.
 * @return OK or argument/stream error; no selections, events, or frame rebuilding.
 */
tkui_status tkui_tree_view_set_item_data(tkui_widget *widget, int item_id, void *data)
{
    tkui_status status = tree_check(widget);
    if (status == TKUI_OK)
    {
        status = tkui_core_tree_model_set_data(tree_model(widget), item_id, data);
#ifdef TACTIK_SDL_APP_TEXT
        if (status == TKUI_OK)
        {
            /* Data is not included in the drawing snapshot; projection links and captions remain unchanged. */
            widget->tree->projection.revision = widget->tree->model.revision;
        }
#endif
        tkui_sdl_app_remember(widget->state.app, status);
    }
    return status;
}

/**
 * @brief Reads the immediate parent of the node.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @return Parent ID or -1 for root/error in last_status.
 */
int tkui_tree_view_get_parent(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->parent : -1;
}

/**
 * @brief Reads the first child without unfolding the branch.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Live parent or -1 for the root list.
 * @return First ID or -1 if last_status is missing/error.
 */
int tkui_tree_view_get_first_child(const tkui_widget *widget, int parent_item_id)
{
    const tkui_core_tree_item *item;
    if (tree_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (parent_item_id == -1)
    {
        return tree_model(widget)->first;
    }
    item = tree_item(widget, parent_item_id);
    return item ? item->first_child : -1;
}

/**
 * @brief Reads the next neighbor regardless of the disclosure.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @return The next ID or -1 if last_status is missing/error.
 */
int tkui_tree_view_get_next_sibling(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->next : -1;
}

/**
 * @brief Reads the previous neighbor regardless of the disclosure.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @return Previous ID or -1 if last_status is missing/error.
 */
int tkui_tree_view_get_previous_sibling(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->previous : -1;
}

/**
 * @brief Reads the node depth based on the last branch move.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @return Non-negative depth, root has 0; -1 on error.
 */
int tkui_tree_view_get_item_depth(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->depth : -1;
}

/**
 * @brief Looks for an exact UTF-8 caption among the immediate children in the current order.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Alive parent or -1 for roots.
 * @param text Strict UTF-8 with zero, not NULL; borrowed until return.
 * @return First matching ID or -1 if last_status is missing/error.
 */
int tkui_tree_view_find_text_utf8(const tkui_widget *widget, int parent_item_id, const char *text)
{
    int item;
    if (tree_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (!text || !tkui_utf8_validate(text))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    item = tkui_tree_view_get_first_child(widget, parent_item_id);
    while (item >= 0)
    {
        const tkui_core_tree_item *node = tkui_core_tree_model_item(tree_model(widget), item);
        if (!strcmp(node->text, text))
        {
            return item;
        }
        item = node->next;
    }
    return -1;
}

/**
 * @brief Stable sorts children of parent by common Unicode simple fold.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Live parent or -1 for the root list.
 * @param recursive A non-zero value includes nested branches.
 * @param descending A non-zero value selects decrease.
 * @return OK or error; ID, data and disclosure are saved.
 */
tkui_status tkui_tree_view_sort(tkui_widget *widget,
                                int parent_item_id,
                                int recursive,
                                int descending)
{
    return tree_apply(widget, TREE_SORT, parent_item_id, recursive, descending, NULL, NULL, NULL);
}

/**
 * @brief Returns the number of rows in the expanded hierarchy without changing the tree.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return A non-negative number of rows or 0 if last_status is an error.
 */
int tkui_tree_view_get_visible_count(const tkui_widget *widget)
{
    if (tree_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return widget->tree->projection.count;
#else
    return 0;
#endif
}

/**
 * @brief Returns the constant ID of the visible string on the published projection.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param index Index from zero to the number of visible rows minus one.
 * @return Persistent ID or -1 if last_status is wrong.
 */
int tkui_tree_view_get_visible_item(const tkui_widget *widget, int index)
{
    if (tree_check(widget) != TKUI_OK)
    {
        return -1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (index >= 0 && index < widget->tree->projection.count)
    {
        return widget->tree->projection.rows[index].item;
    }
#else
    (void)index;
#endif
    tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    return -1;
}

/**
 * @brief Finds the visible index of a permanent ID without revealing ancestors.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live persistent ID; hidden node is allowed.
 * @return The string index or -1 for hidden node/error in last_status.
 */
int tkui_tree_view_get_visible_index(const tkui_widget *widget, int item_id)
{
    if (!tree_item(widget, item_id))
    {
        return -1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_core_tree_projection_index(&widget->tree->projection, item_id);
#else
    return -1;
#endif
}

/**
 * @brief Determines the permanent ID and semantic part of the string for the finished snapshot.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param x The client X coordinate of the component in px; negative is allowed.
 * @param y The client Y coordinate of the component in px; negative is allowed.
 * @param part Optional output NONE/ROW/EXPANDER/CHECKBOX; if missed NONE.
 * @return Permanent ID or -1 for missed/error; does not change the selection and scroll.
 */
int tkui_tree_view_hit_test(const tkui_widget *widget, int x, int y, tkui_tree_hit_part *part)
{
    tkui_tree_hit_part found;
    if (part)
    {
        *part = TKUI_TREE_HIT_NONE;
    }
    if (tree_check(widget) != TKUI_OK)
    {
        return -1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        int64_t physical_x = (int64_t)x + widget->state.layout_bounds.left;
        int64_t physical_y = (int64_t)y + widget->state.layout_bounds.top;
        int item;
        if (!widget->state.layout_placed || physical_x < INT_MIN || physical_x > INT_MAX ||
            physical_y < INT_MIN || physical_y > INT_MAX)
        {
            return -1;
        }
        item = tkui_sdl_tree_view_hit(widget->tree->view, (int)physical_x, (int)physical_y, &found);
        if (part)
        {
            *part = found;
        }
        return item;
    }
#else
    (void)x;
    (void)y;
    (void)found;
    return -1;
#endif
}

/**
 * @brief Reads the node unfold without changing the model and geometry.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live persistent ID, including hidden.
 * @return 1 for unfolded branch, otherwise 0; error is stored in last_status.
 */
int tkui_tree_view_is_expanded(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->expanded : 0;
}

/**
 * @brief Changes the unfolding after the undo event, allowing lazy loading from the handler.
 * @param widget Live TreeView UI thread, not NULL; held until all callbacks are returned.
 * @param item_id Live persistent ID, including hidden.
 * @param expanded A non-zero value unfolds, zero collapses the branch.
 * @return OK also when canceling/removing a node from an event; otherwise, a preparation/reentry error.
 */
tkui_status tkui_tree_view_set_expanded(tkui_widget *widget, int item_id, int expanded)
{
    const tkui_core_tree_item *item;
    tkui_status validation = tree_check(widget);
    if (validation != TKUI_OK)
    {
        return validation;
    }
    item = tkui_core_tree_model_item(tree_model(widget), item_id);
    if (!item)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_sdl_tree_expansion guard, *active;
        tkui_app *app = widget->state.app;
        tkui_status status = TKUI_OK;
        int cancel = 0;
        expanded = !!expanded;
        for (active = widget->tree->expanding; active; active = active->previous)
        {
            if (active->item == item_id)
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            }
        }
        if (item->expanded == expanded)
        {
            return TKUI_OK;
        }
        tkui_sdl_app_dispatch_begin(app);
        guard.item = item_id;
        guard.previous = widget->tree->expanding;
        widget->tree->expanding = &guard;
        if (expanded)
        {
            cancel = tkui_sdl_app_value_event(widget, TKUI_EXPANDING, item_id);
        }
        widget->tree->expanding = guard.previous;
        /* The callback could insert children, change hint, or remove the node/window itself. */
        if (!cancel && !widget->state.dead &&
            tkui_core_tree_model_item(tree_model(widget), item_id))
        {
            status = tree_apply(widget, TREE_EXPAND, item_id, expanded, -1, NULL, NULL, NULL);
        }
        if (!cancel && status == TKUI_OK && !widget->state.dead)
        {
            item = tkui_core_tree_model_item(tree_model(widget), item_id);
            if (item && item->expanded == expanded)
            {
                tkui_sdl_app_value_event(
                    widget, expanded ? TKUI_EXPANDED : TKUI_COLLAPSED, item_id);
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)expanded;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Checks for the possibility of uncovering by real children or lazy hint.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @return 1 if there are children/hint, otherwise 0; error is stored in last_status.
 */
int tkui_tree_view_can_expand(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item && (item->first_child >= 0 || item->has_children_hint);
}

/**
 * @brief Atomically changes the lazy hint and arrow drawing, while keeping the real children.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param has_children_hint A non-zero value shows the arrow even without implemented children.
 * @return OK or error; the discovery and existing children remain unchanged.
 */
tkui_status tkui_tree_view_set_children_hint(tkui_widget *widget,
                                             int item_id,
                                             int has_children_hint)
{
    return tree_apply(widget, TREE_HINT, item_id, has_children_hint, -1, NULL, NULL, NULL);
}

/**
 * @brief Reads the current navigation node regardless of the selection mode.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return Live persistent ID either -1 without current host or on error.
 */
int tkui_tree_view_get_current_item(const tkui_widget *widget)
{
    return tree_check(widget) == TKUI_OK ? widget->state.tree_view.current : -1;
}

/**
 * @brief Reads the tree selection mode without changing the model.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return Selection mode; if SINGLE error with last_status cause.
 */
tkui_tree_view_selection_mode tkui_tree_view_get_selection_mode(const tkui_widget *widget)
{
    return tree_check(widget) == TKUI_OK ? widget->state.tree_view.selection_mode
                                         : TKUI_TREE_VIEW_SINGLE_SELECTION;
}

/**
 * @brief Publish the selection mode with the reset of the previous branch aggregates.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param mode SINGLE/NONE/MULTIPLE; other values are rejected.
 * @return OK or error; the current node and independent markers are preserved.
 */
tkui_status tkui_tree_view_set_selection_mode(tkui_widget *widget,
                                              tkui_tree_view_selection_mode mode)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode < TKUI_TREE_VIEW_SINGLE_SELECTION || mode > TKUI_TREE_VIEW_MULTIPLE_SELECTION)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (mode == widget->state.tree_view.selection_mode)
    {
        return TKUI_OK;
    }
    return tree_apply(widget, TREE_SELECTION_MODE, -1, mode, -1, NULL, NULL, NULL);
}

/**
 * @brief Checks the complete selection; MIXED is not sampled.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @param item_id Live persistent ID, including hidden nodes.
 * @return 1 for the selected host, otherwise 0; error is written to last_status.
 */
int tkui_tree_view_is_item_selected(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    if (!item)
    {
        return 0;
    }
    if (widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION)
    {
        return item->selection_state == TKUI_TREE_CHECKED;
    }
    return widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION &&
           widget->state.tree_view.current == item_id;
}

/**
 * @brief Counts all selected live nodes, including hidden branches.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return Non-negative number of nodes; error returns 0 with reason in last_status.
 */
int tkui_tree_view_get_selected_count(const tkui_widget *widget)
{
    const tkui_tree_model *model;
    int item, count = 0;
    if (tree_check(widget) != TKUI_OK)
    {
        return 0;
    }
    if (widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION)
    {
        return widget->state.tree_view.current >= 0;
    }
    if (widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION)
    {
        model = tree_model(widget);
        for (item = 0; item < model->next_id; ++item)
        {
            if (model->items[item].text && model->items[item].selection_state == TKUI_TREE_CHECKED)
            {
                ++count;
            }
        }
    }
    return count;
}

/**
 * @brief Lists selected hosts by permanent ID, regardless of sorting.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @param index Non-negative sample index, less than selected_count.
 * @return A constant ID or -1 with an ARGUMENT error for an out-of-sample index.
 */
int tkui_tree_view_get_selected_item(const tkui_widget *widget, int index)
{
    const tkui_tree_model *model;
    int item;
    if (tree_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (index == 0 && widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION &&
        widget->state.tree_view.current >= 0)
    {
        return widget->state.tree_view.current;
    }
    if (index >= 0 && widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION)
    {
        model = tree_model(widget);
        for (item = 0; item < model->next_id; ++item)
        {
            if (model->items[item].text && model->items[item].selection_state == TKUI_TREE_CHECKED)
            {
                if (!index)
                {
                    return item;
                }
                --index;
            }
        }
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    return -1;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Publishes the position and the current node on the ready projection without repositioning the window.
 * @param node Verified live TreeView UI thread outside SDK guard, not NULL.
 * @param top Non-negative index of the top row, limited by the size of the projection.
 * @param left Non-negative horizontal offset in physical px.
 * @param item The permanent ID of the new current host or -1 to deselect.
 * @param reset_search A non-zero value discards the search prefix after successful navigation.
 * @return OK or scroll/editor error; the selection changes only after the captions are prepared.
 */
static tkui_status tree_navigate(tkui_widget *node, int top, int left, int item, int reset_search)
{
    tkui_app *app = node->state.app;
    tkui_status status;
    int changed = item != node->state.tree_view.current;
    if (!changed && node->state.tree_view.top == top && node->state.tree_view.left == left)
    {
        return TKUI_OK;
    }
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_app_tree_edit_cancel(node, 0);
    if (status == TKUI_OK && !node->state.dead)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
        tkui_sdl_tree_view *view = node->tree->view;
        int placed = node->state.layout_placed;
        int scroll = top != node->state.tree_view.top || left != node->state.tree_view.left;
        if (!placed)
        {
            /* The hidden node still stores the size from the screen. The new snapshot limits the query to the
               backup tree geometry, as in the preparation before the first placement. */
            int previous_top = node->state.tree_view.top;
            int previous_left = node->state.tree_view.left;
            node->state.tree_view.top = top;
            node->state.tree_view.left = left;
            status = tkui_sdl_app_tree_stage(node,
                                             &app->state.effective_theme,
                                             window->size.display_scale,
                                             app->state.high_contrast);
            node->state.tree_view.top = previous_top;
            node->state.tree_view.left = previous_left;
        }
        else if (scroll)
        {
            tkui_list_layout metrics;
            tkui_sdl_tree_view_metrics(view, &metrics);
            status =
                tkui_sdl_tree_view_prepare_scroll(view, left, (int64_t)top * metrics.row_height);
        }
        if (status == TKUI_OK)
        {
            /* In the package popup closes when the window is placed; outside the package - until the new frame. */
            if (window->state.update_depth)
            {
                window->state.layout_pending = 1;
            }
            else
            {
                status = tkui_sdl_app_menu_cancel_branch(window);
            }
            if (!placed)
            {
                tkui_sdl_app_tree_finish(node, status == TKUI_OK);
                view = node->tree->view;
            }
            else if (scroll)
            {
                tkui_sdl_tree_view_finish_scroll(view, status == TKUI_OK);
            }
        }
        if (status == TKUI_OK)
        {
            tkui_sdl_tree_view_position(
                view, &node->state.tree_view.top, &node->state.tree_view.left);
            node->state.tree_view.current = item;
            if (node->state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION)
            {
                tkui_sdl_tree_view_select(view, item);
            }
            if (reset_search)
            {
                tkui_core_prefix_search_reset(&node->state.tree_view.search);
            }
            tkui_sdl_app_tree_motion(node, tkui_sdl_ticks(), NULL, 0);
            tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && changed && !node->state.tree_view.update_depth)
        {
            tkui_sdl_app_value_event(node, TKUI_CHANGE, item);
        }
    }
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Expand ancestors and show node; simple scroll reuses snapshot.
 * @param widget Verified live TreeView UI thread, held until the end of callbacks.
 * @param item Live ID or -1 to reset current.
 * @param current 1 changes current with a search reset; 2 keeps the prefix; 0 only shows the node.
 * @return OK or error; unresolved reveal returns ARGUMENT, previous reveals are preserved.
 */
static tkui_status tree_reveal(tkui_widget *widget, int item, int current)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_status status = TKUI_OK;
    int parent, count = 0, position, *ancestors = NULL;
    tkui_sdl_app_dispatch_begin(app);
    if (item >= 0)
    {
        const tkui_tree_model *model = tree_model(widget);
        for (parent = model->items[item].parent; parent >= 0; parent = model->items[parent].parent)
        {
            if (!model->items[parent].expanded)
            {
                ++count;
            }
        }
        if (count)
        {
            /* On x86, the ID number should not overflow the ancestor buffer size. */
            if ((size_t)count <= SIZE_MAX / sizeof(*ancestors))
            {
                ancestors = (int *)tkui_alloc((size_t)count * sizeof(*ancestors));
            }
            if (!ancestors)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                position = 0;
                for (parent = model->items[item].parent; parent >= 0;
                     parent = model->items[parent].parent)
                {
                    if (!model->items[parent].expanded)
                    {
                        ancestors[position++] = parent;
                    }
                }
            }
        }
        /* Callback can replace the model array; after it we read only fresh IDs. */
        while (status == TKUI_OK && count > 0 && !widget->state.dead)
        {
            parent = ancestors[--count];
            if (!tkui_core_tree_model_item(tree_model(widget), item) ||
                !tkui_core_tree_model_item(tree_model(widget), parent))
            {
                status = TKUI_ERROR_ARGUMENT;
                break;
            }
            status = tkui_tree_view_set_expanded(widget, parent, 1);
            if (status == TKUI_OK && !widget->state.dead)
            {
                const tkui_core_tree_item *fresh =
                    tkui_core_tree_model_item(tree_model(widget), parent);
                if (!fresh || !fresh->expanded)
                {
                    status = TKUI_ERROR_ARGUMENT;
                }
            }
        }
    }
    tkui_free(ancestors);
    if (status == TKUI_OK && !widget->state.dead)
    {
        int top = widget->state.tree_view.top, left = widget->state.tree_view.left;
        if (item >= 0)
        {
            status = tkui_sdl_tree_view_reveal_position(widget->tree->view, item, &top, &left);
        }
        if (status == TKUI_OK)
        {
            status = tree_navigate(
                widget, top, left, current ? item : widget->state.tree_view.current, current == 1);
        }
    }
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)widget;
    (void)item;
    (void)current;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Displays a live node with unfoldable ancestors, preserving the selection.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live persistent ID, including hidden nodes.
 * @return OK or error; callbacks can remove nodes or close the window.
 */
tkui_status tkui_tree_view_ensure_visible(tkui_widget *widget, int item_id)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_tree_model_item(tree_model(widget), item_id))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return tree_reveal(widget, item_id, 0);
}

/**
 * @brief Displays and changes current; the MULTIPLE/NONE branch selection is retained.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live constant ID or -1 to reset current.
 * @return OK or error; the CHANGE event follows the publication of the model and drawing.
 */
tkui_status tkui_tree_view_set_current_item(tkui_widget *widget, int item_id)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (item_id != -1 && !tkui_core_tree_model_item(tree_model(widget), item_id))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return tree_reveal(widget, item_id, 1);
}

/**
 * @brief Selects the MULTIPLE branch or changes current to SINGLE.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live persistent ID, including hidden nodes.
 * @param selected A non-zero value selects; zero deselects.
 * @return OK or error; NONE is rejected, the previous state does not allocate memory.
 */
tkui_status tkui_tree_view_set_item_selected(tkui_widget *widget, int item_id, int selected)
{
    tkui_status status = tree_check(widget);
    const tkui_core_tree_item *item;
    if (status != TKUI_OK)
    {
        return status;
    }
    item = tkui_core_tree_model_item(tree_model(widget), item_id);
    if (!item)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_NONE_SELECTION)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION)
    {
        if (selected || widget->state.tree_view.current == item_id)
        {
            return tkui_tree_view_set_current_item(widget, selected ? item_id : -1);
        }
        return TKUI_OK;
    }
    if (item->selection_state == (selected ? TKUI_TREE_CHECKED : TKUI_TREE_UNCHECKED))
    {
        return TKUI_OK;
    }
    return tree_apply(widget, TREE_SELECT, item_id, !!selected, -1, NULL, NULL, NULL);
}

/**
 * @brief Selects all implemented branches only in MULTIPLE.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return OK or error; repeating the full selection does not allocate memory or create an event.
 */
tkui_status tkui_tree_view_select_all(tkui_widget *widget)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.tree_view.selection_mode != TKUI_TREE_VIEW_MULTIPLE_SELECTION)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (tkui_tree_view_get_selected_count(widget) == tree_model(widget)->count)
    {
        return TKUI_OK;
    }
    return tree_apply(widget, TREE_SELECT_ALL, -1, 1, -1, NULL, NULL, NULL);
}

/**
 * @brief Deselect; MULTIPLE/NONE save the current navigation node.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return OK or error; an empty sample does not create an event and does not allocate memory.
 */
tkui_status tkui_tree_view_clear_selection(tkui_widget *widget)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION)
    {
        return tkui_tree_view_set_current_item(widget, -1);
    }
    if (!tkui_tree_view_get_selected_count(widget))
    {
        return TKUI_OK;
    }
    return tree_apply(widget, TREE_SELECT_ALL, -1, 0, -1, NULL, NULL, NULL);
}

/**
 * @brief Reads the independent application tag, including hidden nodes.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @param item_id Live Permanent ID.
 * @return UNCHECKED/CHECKED/MIXED; if UNCHECKED with last_status cause.
 */
tkui_tree_check_state tkui_tree_view_get_check_state(const tkui_widget *widget, int item_id)
{
    const tkui_core_tree_item *item = tree_item(widget, item_id);
    return item ? item->check_state : TKUI_TREE_UNCHECKED;
}

/**
 * @brief Publish independent check and drawing before ITEM_CHECK without changing branch selection.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param state UNCHECKED/CHECKED/MIXED; other values are rejected.
 * @return OK or error; children keep the bookmarks, repeat does not create event/allocation.
 */
tkui_status tkui_tree_view_set_check_state(tkui_widget *widget,
                                           int item_id,
                                           tkui_tree_check_state state)
{
    tkui_status status = tree_check(widget);
    const tkui_core_tree_item *item;
    if (status != TKUI_OK)
    {
        return status;
    }
    item = tkui_core_tree_model_item(tree_model(widget), item_id);
    if (!item || state < TKUI_TREE_UNCHECKED || state > TKUI_TREE_MIXED)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (item->check_state == state)
    {
        return TKUI_OK;
    }
    return tree_apply(widget, TREE_CHECK, item_id, state, -1, NULL, NULL, NULL);
}

/**
 * @brief Checks and publishes the configuration of the tree geometry atomically.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param operation CHECKBOXES/ROW_HEIGHT/INDENTATION.
 * @param value Flag checkboxes, height 0..256 DIP or indentation 1..256 DIP.
 * @return OK or error; previous image, model and setting are saved at OOM.
 */
static tkui_status tree_configure(tkui_widget *widget, tree_operation operation, int value)
{
    tkui_status status = tree_check(widget);
    int previous;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (operation == TREE_CHECKBOXES)
    {
        value = !!value;
        previous = widget->state.tree_view.checkboxes;
    }
    else
    {
        if (value < (operation == TREE_INDENTATION ? 1 : 0) || value > 256)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
        previous = operation == TREE_INDENTATION ? widget->state.tree_view.indentation
                                                 : widget->state.tree_view.row_height;
    }
    if (previous == value)
    {
        return TKUI_OK;
    }
    return tree_apply(widget, operation, -1, value, -1, NULL, NULL, NULL);
}

/**
 * @brief Reads the explicit configuration of independent flags; MULTIPLE draws its flags always.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return 0/1; error returns 0 with reason in last_status.
 */
int tkui_tree_view_get_checkboxes(const tkui_widget *widget)
{
    return tree_check(widget) == TKUI_OK ? widget->state.tree_view.checkboxes : 0;
}

/**
 * @brief Includes independent checkboxes, preserving checks and multiple choice.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param enabled Non-zero values enable checkboxes, zeros hide them.
 * @return OK or error; does not create user events.
 */
tkui_status tkui_tree_view_set_checkboxes(tkui_widget *widget, int enabled)
{
    return tree_configure(widget, TREE_CHECKBOXES, enabled);
}

/**
 * @brief Reads the given row height in DIP.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return Height 0..256 DIP; 0 means autosize or error in last_status.
 */
int tkui_tree_view_get_row_height(const tkui_widget *widget)
{
    return tree_check(widget) == TKUI_OK ? widget->state.tree_view.row_height : 0;
}

/**
 * @brief Changes the line height with text recalculation to the real font metrics.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param height Height 0..256 DIP; 0 selects autosize.
 * @return OK or error; geometry and frame are published atomically.
 */
tkui_status tkui_tree_view_set_row_height(tkui_widget *widget, int height)
{
    return tree_configure(widget, TREE_ROW_HEIGHT, height);
}

/**
 * @brief Reads the distance between the levels of the tree in the DIP.
 * @param widget Borrowed TreeView UI thread, not NULL.
 * @return 1..256 DIP or 0 with last_status error.
 */
int tkui_tree_view_get_indentation(const tkui_widget *widget)
{
    return tree_check(widget) == TKUI_OK ? widget->state.tree_view.indentation : 0;
}

/**
 * @brief Changes the indentation of the tree levels with atomic geometry and caption preparation.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param indentation Offset between levels 1..256 DIP.
 * @return OK or error; no user events.
 */
tkui_status tkui_tree_view_set_indentation(tkui_widget *widget, int indentation)
{
    return tree_configure(widget, TREE_INDENTATION, indentation);
}

/**
 * @brief Starts a nested group with independent source drawing and selection.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return OK or error; OOM saves depth, original drawing and model.
 */
tkui_status tkui_tree_view_begin_update(tkui_widget *widget)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_tree_resources *tree = widget->tree;
        tkui_tree_check_state *selection = NULL;
        tkui_sdl_app_sdk_guard guard;
        int item;
        if (widget->state.tree_view.update_depth == INT_MAX)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        if (widget->state.tree_view.update_depth)
        {
            ++widget->state.tree_view.update_depth;
            return TKUI_OK;
        }
        status = tkui_sdl_app_tree_edit_cancel(widget, 0);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(app, status);
        }
        if (tree->model.next_id)
        {
            if ((size_t)tree->model.next_id > SIZE_MAX / sizeof(*selection))
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
            }
            selection = (tkui_tree_check_state *)tkui_alloc((size_t)tree->model.next_id *
                                                            sizeof(*selection));
            if (!selection)
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
            }
        }
        for (item = 0; item < tree->model.next_id; ++item)
        {
            const tkui_core_tree_item *entry = tkui_core_tree_model_item(&tree->model, item);
            selection[item] = entry ? entry->selection_state : TKUI_TREE_UNCHECKED;
        }
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        status = tkui_sdl_app_tree_freeze(widget);
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK)
        {
            tree->batch_selection = selection;
            tree->batch_count = tree->model.next_id;
            widget->state.tree_view.update_current = widget->state.tree_view.current;
            widget->state.tree_view.batch_selection_mode = widget->state.tree_view.selection_mode;
            widget->state.tree_view.update_depth = 1;
            /* The package does not keep the permanent deadline of the old visual transitions. */
            tkui_sdl_app_tree_motion(widget, tkui_sdl_ticks(), NULL, 1);
        }
        else
        {
            tkui_free(selection);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Completes the group and compares the resulting selection by the permanent IDs without false CHANGE.
 * @param widget Live TreeView UI thread with open group, not NULL.
 * @return OK or ARGUMENT; the external end does not allocate memory and publishes the drawing before CHANGE.
 */
tkui_status tkui_tree_view_end_update(tkui_widget *widget)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_tree_resources *tree = widget->tree;
        int item, limit, changed;
        if (!widget->state.tree_view.update_depth)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        if (--widget->state.tree_view.update_depth)
        {
            return TKUI_OK;
        }
        changed =
            widget->state.tree_view.current != widget->state.tree_view.update_current ||
            widget->state.tree_view.selection_mode != widget->state.tree_view.batch_selection_mode;
        limit = tree->batch_count > tree->model.next_id ? tree->batch_count : tree->model.next_id;
        for (item = 0; !changed && item < limit; ++item)
        {
            const tkui_core_tree_item *entry = tkui_core_tree_model_item(&tree->model, item);
            tkui_tree_check_state before =
                item < tree->batch_count ? tree->batch_selection[item] : TKUI_TREE_UNCHECKED;
            tkui_tree_check_state after = entry ? entry->selection_state : TKUI_TREE_UNCHECKED;
            changed = before != after;
        }
        tkui_sdl_app_dispatch_begin(app);
        tkui_free(tree->batch_selection);
        tree->batch_selection = NULL;
        tree->batch_count = 0;
        tkui_sdl_tree_view_destroy(tree->batch_view);
        tree->batch_view = NULL;
        tkui_sdl_canvas_invalidate(
            ((tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget))->canvas,
            &widget->state.layout_bounds);
        if (changed)
        {
            tkui_sdl_app_value_event(widget, TKUI_CHANGE, widget->state.tree_view.current);
        }
        return tkui_sdl_app_dispatch_end(app, TKUI_OK);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Expand/collapse existing IDs in the group, allowing lazy loading and undo.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param expanded A non-zero value expands branches, a zero value collapses.
 * @return OK or first error; previous successful changes are saved and the group is closed.
 */
static tkui_status tree_expand_all(tkui_widget *widget, int expanded)
{
    tkui_status status = tree_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        int item, limit = widget->tree->model.next_id;
        tkui_sdl_app_dispatch_begin(app);
        status = tkui_tree_view_begin_update(widget);
        if (status == TKUI_OK)
        {
            for (item = 0; item < limit && !widget->state.dead && status == TKUI_OK; ++item)
            {
                const tkui_core_tree_item *entry =
                    tkui_core_tree_model_item(tree_model(widget), item);
                if (entry && (!expanded || entry->first_child >= 0 || entry->has_children_hint))
                {
                    status = tkui_tree_view_set_expanded(widget, item, expanded);
                }
            }
            if (!widget->state.dead)
            {
                tkui_status finished = tkui_tree_view_end_update(widget);
                if (status == TKUI_OK)
                {
                    status = finished;
                }
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)expanded;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Exhibits the original implemented branches with undo events and lazy loading.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return OK or error; new lazy IDs are not included in the pass, CHANGE merges.
 */
tkui_status tkui_tree_view_expand_all(tkui_widget *widget)
{
    return tree_expand_all(widget, 1);
}

/**
 * @brief Collapses the source branches of the tree with one resulting selection event.
 * @param widget A non-null, live TreeView on its UI thread.
 * @return OK or error; previous successful collapses are saved on late failure.
 */
tkui_status tkui_tree_view_collapse_all(tkui_widget *widget)
{
    return tree_expand_all(widget, 0);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Changes only the selection and current under the pointer without scrolling the target until released.
 * @param node Live TreeView UI thread outside SDK guard, not NULL.
 * @param item Live visible permanent ID or -1 when clicking on an empty space.
 * @return OK or error; OOM saves current, selection and drawing.
 */
tkui_status tkui_sdl_app_tree_pointer_current(tkui_widget *node, int item)
{
    return tree_navigate(node, node->state.tree_view.top, node->state.tree_view.left, item, 1);
}

/**
 * @brief Displays the found visible node without resetting the already published prefix.
 * @param node Live TreeView UI thread outside SDK guard, not NULL.
 * @param item Live visible persistent ID of the found host.
 * @return OK or error; fail saves current and snapshot, CHANGE can delete the tree.
 */
tkui_status tkui_sdl_app_tree_search_current(tkui_widget *node, int item)
{
    return tree_reveal(node, item, 2);
}

/**
 * @brief Publishes the verified caption text, keeping the session active until FINISHED.
 * @param node Live TreeView under lifetime guard outside SDK guard, not NULL.
 * @param text Independent strict UTF-8 before return, not NULL; copied.
 * @return OK or error preparation; OOM saves the model and editor.
 */
tkui_status tkui_sdl_app_tree_edit_write(tkui_widget *node, const char *text)
{
    return tree_apply_guarded(
        node, TREE_TEXT, node->state.tree_view.edit_item, -1, -1, text, NULL, NULL);
}

/**
 * @brief Updates the captions in the view pane and publishes the scroll without rebuilding the model.
 * @param node Live TreeView UI thread outside SDK guard, not NULL.
 * @param top Non-negative top row index; renderer limits by range.
 * @param left Non-negative horizontal position in physical px.
 * @return OK or error; OOM saves the state and snapshot.
 */
tkui_status tkui_sdl_app_tree_position(tkui_widget *node, int top, int left)
{
    return tree_navigate(node, top, left, node->state.tree_view.current, 0);
}
#endif
