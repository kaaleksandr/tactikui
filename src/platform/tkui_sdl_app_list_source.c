/** @file tkui_sdl_app_list_source.c @brief Protected read of external source for SDL snapshot. */
#include "tkui_sdl_app_list_internal.h"
#include <tactik/tkui_utf8.h>
#include <string.h>

/**
 * @brief Stores the actual top row ID of the finished snapshot.
 * @param node Live external list under source_busy/dispatch guard.
 * @param view Ready borrowed snapshot, not NULL.
 * @return OK or callback error; a plain adapter only text without ID is skipped.
 */
static tkui_status source_remember_top(tkui_widget *node, const tkui_sdl_list_view *view);

/** @brief Borrowing node and own temporary classic text to the next cell. */
typedef struct source_view_context
{
    tkui_widget *node;
    char *text;
} source_view_context;

/**
 * @brief Reads the identity of a visible row under source and lifetime guards.
 * @param context Borrowed source_view_context, not NULL.
 * @param row Zero-based index of an existing row.
 * @param id Required output; zero if an internal text-only source has no identity callback.
 * @return OK or an argument error if the callback closed the widget.
 */
static tkui_status source_view_row_id(void *context, int row, tkui_list_view_item_id *id);

/**
 * @brief Calls a text callback with the user API enabled and the tree retained.
 * @param node The host under the dispatch guard and source_busy, not NULL.
 * @param row Verified absolute index.
 * @param column A valid logical column.
 * @return The borrowed char/wchar_t pointer is either NULL; after the call, dead is checked first.
 */
static const void *source_text_callback(tkui_widget *node, int row, int column)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_list *list = node->list;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    const void *text;
    /* SDK guard is only removed on user call; source_busy protects the model. */
    tkui_sdl_app_sdk_leave(app, released);
    text = list->source_is_wide
               ? (const void *)list->source_wide.get_text(row, column, list->source_wide.context)
               : (const void *)list->source.get_text(row, column, list->source.context);
    tkui_sdl_app_sdk_leave(app, previous);
    return text;
}

/**
 * @brief Reads the visible cell and cached marker without bypassing the source.
 * @param context Borrowed source_view_context, not NULL; node is held by dispatch.
 * @param row Checked index 0..source_count-1.
 * @param column Boolean column, 0 is allowed without headers.
 * @param text Requires UTF-8 output until next call; NULL cell becomes empty.
 * @param selected Required output cached checks, does not invoke callbacks.
 * @return OK or ARGUMENT/FORMAT/MEMORY; closing the owner does not allow reading its text.
 */
static tkui_status source_cell(void *context, int row, int column, const char **text, int *selected)
{
    source_view_context *view = (source_view_context *)context;
    tkui_widget *node = view->node;
    tkui_sdl_app_list *list = node->list;
    const void *value;
    int position;
    tkui_free(view->text);
    view->text = NULL;
    if (node->state.dead)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    position =
        tkui_core_list_source_lower_bound(list->source_selected, list->source_selected_count, row);
    if (position < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *selected =
        position < list->source_selected_count && list->source_selected[position].index == row;
    if (list->edit_override && row == node->state.list.edit_index &&
        column == node->state.list.edit_column)
    {
        /* The new snapshot is being prepared before writer; the source model has not yet been modified. */
        *text = list->edit_override;
        return TKUI_OK;
    }
    value = source_text_callback(node, row, column);
    /* Closing the window invalidates even the text that has just been returned. */
    if (node->state.dead)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (list->source_is_wide)
    {
        size_t bytes;
        const wchar_t *wide = (const wchar_t *)value;
        if (!wide)
        {
            wide = L"";
        }
        bytes = tkui_wide_to_utf8(wide, NULL, 0);
        if (!bytes || bytes > 65536)
        {
            return TKUI_ERROR_FORMAT;
        }
        view->text = (char *)tkui_alloc(bytes);
        if (!view->text)
        {
            return TKUI_ERROR_MEMORY;
        }
        if (tkui_wide_to_utf8(wide, view->text, bytes) != bytes)
        {
            return TKUI_ERROR_FORMAT;
        }
        *text = view->text;
    }
    else
    {
        *text = (const char *)value;
        if (!*text)
        {
            *text = "";
        }
    }
    return TKUI_OK;
}

/**
 * @brief Builds an independent snapshot of external strings under no re-entry to the source.
 * @param node Live node with active source; dispatch/SDK guard holds the calling node.
 * @param options Borrowing parameters, not NULL; source source is ignored.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or argument/source/snapshot error; source_busy and temporary text are always cleared.
 */
tkui_status tkui_sdl_app_list_source_view(tkui_widget *node,
                                          const tkui_sdl_list_view_options *options,
                                          tkui_sdl_list_view **result)
{
    source_view_context context = { node, NULL };
    tkui_sdl_list_source source;
    tkui_sdl_list_view_options configured;
    tkui_status status;
    if (result)
    {
        *result = NULL;
    }
    if (!node || !node->list || node->state.dead || !node->state.list.source_active ||
        node->state.list.source_busy || !options || !result || node->list->source_count < 0 ||
        (node->list->source_is_wide ? !node->list->source_wide.get_text
                                    : !node->list->source.get_text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    source.context = &context;
    source.count = node->list->source_count;
    source.cell = source_cell;
    source.row_id = source_view_row_id;
    configured = *options;
    configured.source = &source;
    ++node->state.list.source_busy;
    status = tkui_sdl_list_view_create(&node->list->model, &configured, result);
    if (status == TKUI_OK)
    {
        status = source_remember_top(node, *result);
        if (status != TKUI_OK)
        {
            tkui_sdl_list_view_destroy(*result);
            *result = NULL;
        }
    }
    --node->state.list.source_busy;
    tkui_free(context.text);
    return status;
}

/**
 * @brief Copy the source cell under lifetime protection before returning to the public getter.
 * @param node Verified live external list, not NULL.
 * @param row Verified index.
 * @param column A logical column.
 * @param result Required possessive output for tkui_free; NULL on error.
 * @return OK or error; no source borrowings are outside the function.
 */
tkui_status tkui_sdl_app_list_source_text(tkui_widget *node, int row, int column, char **result)
{
    tkui_app *app = node->state.app;
    source_view_context context = { node, NULL };
    tkui_sdl_app_sdk_guard guard;
    const char *text = NULL;
    tkui_status status;
    int selected;
    *result = NULL;
    if (node->state.list.source_busy)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    ++node->state.list.source_busy;
    status = source_cell(&context, row, column, &text, &selected);
    if (status == TKUI_OK)
    {
        size_t bytes;
        if (!tkui_utf8_validate(text))
        {
            status = TKUI_ERROR_FORMAT;
        }
        else
        {
            bytes = strlen(text) + 1;
            *result = (char *)tkui_alloc(bytes);
            if (!*result)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                memcpy(*result, text, bytes);
            }
        }
    }
    tkui_free(context.text);
    --node->state.list.source_busy;
    tkui_sdl_app_sdk_leave(app, guard);
    status = tkui_sdl_app_dispatch_end(app, status);
    if (status != TKUI_OK)
    {
        tkui_free(*result);
        *result = NULL;
    }
    return status;
}

/**
 * @brief Reads the external string without leaving access to the destroyed owner.
 * @param node Verified live external list, not NULL.
 * @param row Verified absolute index.
 * @return Borrowing data is either NULL; missing callback means NULL without error.
 */
void *tkui_sdl_app_list_source_data(tkui_widget *node, int row)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_list *list = node->list;
    tkui_sdl_app_sdk_guard guard, released = { 0, 0 };
    tkui_status status = TKUI_OK;
    void *data = NULL;
    if (node->state.list.source_busy)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    ++node->state.list.source_busy;
    tkui_sdl_app_sdk_leave(app, released);
    if (list->source_is_wide && list->source_wide.get_data)
    {
        data = list->source_wide.get_data(row, list->source_wide.context);
    }
    else if (!list->source_is_wide && list->source.get_data)
    {
        data = list->source.get_data(row, list->source.context);
    }
    tkui_sdl_app_sdk_enter(app);
    if (node->state.dead)
    {
        data = NULL;
        status = TKUI_ERROR_ARGUMENT;
    }
    --node->state.list.source_busy;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status) == TKUI_OK ? data : NULL;
}

/**
 * @brief Searches for text via an optional callback without reading cells and changing the selection.
 * @param node Verified live external list, not NULL.
 * @param column A valid logical column.
 * @param text Strict borrowed UTF-8, not NULL.
 * @param start Starting index 0..count-1; zero for empty model.
 * @param prefix A non-zero value includes a prefix search.
 * @param result Required output; -1 for error or no result/callback.
 * @return OK or conversion/memory/callback error; tree is held until result is checked.
 */
tkui_status tkui_sdl_app_list_source_find_text(
    tkui_widget *node, int column, const char *text, int start, int prefix, int *result)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_list *list = node->list;
    tkui_sdl_app_sdk_guard guard, released = { 0, 0 };
    tkui_status status = TKUI_OK;
    wchar_t *wide = NULL;
    int found = -1;
    *result = -1;
    if (node->state.list.source_busy)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    if (!list->source_count ||
        (list->source_is_wide ? !list->source_wide.find_text : !list->source.find_text))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    ++node->state.list.source_busy;
    if (list->source_is_wide)
    {
        size_t units = tkui_utf8_to_wide(text, NULL, 0);
        if (!units || units > SIZE_MAX / sizeof(*wide))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        else
        {
            wide = (wchar_t *)tkui_alloc(units * sizeof(*wide));
            if (!wide)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else if (tkui_utf8_to_wide(text, wide, units) != units)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
        }
    }
    if (status == TKUI_OK)
    {
        tkui_sdl_app_sdk_leave(app, released);
        found = list->source_is_wide
                    ? list->source_wide.find_text(
                          column, wide, start, !!prefix, list->source_wide.context)
                    : list->source.find_text(column, text, start, !!prefix, list->source.context);
        tkui_sdl_app_sdk_enter(app);
        /* We check even negative result: only -1 means no match. */
        if (node->state.dead || found < -1 || found >= list->source_count)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
    }
    tkui_free(wide);
    --node->state.list.source_busy;
    tkui_sdl_app_sdk_leave(app, guard);
    status = tkui_sdl_app_dispatch_end(app, status);
    if (status == TKUI_OK)
    {
        *result = found;
    }
    return status;
}

/** @brief Context reading of the candidate without publishing its callbacks in the widget. */
typedef struct source_index_context
{
    tkui_widget *node;
    const tkui_sdl_app_list *binding;
} source_index_context;

/**
 * @brief Reads the stable ID of the candidate under lifetime guard.
 * @param context Borrowed source_index_context, not NULL.
 * @param index The string index is checked.
 * @param id Required ID output; reverse display checks the caller.
 * @return OK or ARGUMENT when closing the owner.
 */
static tkui_status source_id(void *context, int index, tkui_list_view_item_id *id)
{
    source_index_context *read = (source_index_context *)context;
    tkui_app *app = read->node->state.app;
    const tkui_sdl_app_list *binding = read->binding;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    tkui_sdl_app_sdk_leave(app, released);
    *id = binding->source_is_wide ? binding->source_wide.get_id(index, binding->source_wide.context)
                                  : binding->source.get_id(index, binding->source.context);
    tkui_sdl_app_sdk_leave(app, previous);
    return read->node->state.dead ? TKUI_ERROR_ARGUMENT : TKUI_OK;
}

/**
 * @brief Reads the row ID when preparing the renderer's visible range.
 * @param context Borrowed source_view_context, not NULL.
 * @param row Zero-based index of an existing row.
 * @param id Required output, zero for an internal text-only source.
 * @return OK or an argument error if the callback closed the widget.
 */
static tkui_status source_view_row_id(void *context, int row, tkui_list_view_item_id *id)
{
    source_view_context *view = context;
    const tkui_sdl_app_list *list = view->node->list;
    source_index_context read = { view->node, list };
    if (list->source_is_wide ? list->source_wide.get_id != NULL : list->source.get_id != NULL)
    {
        return source_id(&read, row, id);
    }
    *id = 0;
    return TKUI_OK;
}

/**
 * @brief Looks for the index of the stable candidate ID without publishing it to the widget.
 * @param context Borrowed source_index_context, not NULL.
 * @param id Non-zero ID.
 * @param index Required output index either -1.
 * @return OK or ARGUMENT when closing the owner.
 */
static tkui_status source_find(void *context, tkui_list_view_item_id id, int *index)
{
    source_index_context *read = (source_index_context *)context;
    tkui_app *app = read->node->state.app;
    const tkui_sdl_app_list *binding = read->binding;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    tkui_sdl_app_sdk_leave(app, released);
    *index = binding->source_is_wide
                 ? binding->source_wide.find_id(id, binding->source_wide.context)
                 : binding->source.find_id(id, binding->source.context);
    tkui_sdl_app_sdk_leave(app, previous);
    return read->node->state.dead ? TKUI_ERROR_ARGUMENT : TKUI_OK;
}

/**
 * @brief Checks both sides of the display of an existing row.
 * @param source A valid candidate source, not NULL.
 * @param index Existing index.
 * @param id Requires non-zero ID output.
 * @return OK or callback error.
 */
static tkui_status source_checked_id(const tkui_list_source_index *source,
                                     int index,
                                     tkui_list_view_item_id *id)
{
    int inverse;
    tkui_status status = source->get_id(source->context, index, id);
    if (status == TKUI_OK && !*id)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    if (status == TKUI_OK)
    {
        status = source->find_id(source->context, *id, &inverse);
        if (status == TKUI_OK && inverse != index)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
    }
    return status;
}

/**
 * @brief Closes dependent pop-up panels before publishing the finished scroll.
 * @param context Borrowed list window under SDK guard, not NULL.
 * @return OK or SDK error; in case of error, the list retains its previous location.
 */
static tkui_status scroll_close_popups(void *context)
{
    return tkui_sdl_app_menu_cancel_branch((tkui_window *)context);
}

/**
 * @brief Scrolls the list, negotiating the closing popup and the new top row source ID.
 * @param node Live list under dispatch/SDK guard, not NULL.
 * @param window Borrowed list window to close pop-up panels, not NULL.
 * @param top Checked top row index.
 * @param left Verified horizontal offset in physical pixels.
 * @return OK either source, popup or placement error; previous range is retained on failure.
 */
tkui_status tkui_sdl_app_list_scroll_view(tkui_widget *node, tkui_window *window, int top, int left)
{
    tkui_sdl_app_list *list = node->list;
    source_view_context context = { node, NULL };
    tkui_sdl_list_source rows = { &context, list->source_count, source_cell, source_view_row_id };
    source_index_context ids = { node, list };
    tkui_list_source_index index = { &ids, list->source_count, source_id, source_find };
    tkui_list_view_item_id id = 0;
    tkui_status status = TKUI_OK;
    tkui_sdl_list_commit_fn before_commit = window->state.update_depth ? NULL : scroll_close_popups;
    int remember = list->source_is_wide ? list->source_wide.get_id && list->source_wide.find_id
                                        : list->source.get_id && list->source.find_id;
    if (!node->state.list.source_active)
    {
        return tkui_sdl_list_view_scroll(list->view, top, left, NULL, before_commit, window);
    }
    ++node->state.list.source_busy;
    if (remember && list->source_count && node->state.list.top != top)
    {
        status = source_checked_id(&index, top, &id);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_list_view_scroll(list->view, top, left, &rows, before_commit, window);
    }
    if (status == TKUI_OK && remember && node->state.list.top != top)
    {
        node->state.list.source_top_id = id;
        node->state.list.source_top_index = list->source_count ? top : -1;
    }
    --node->state.list.source_busy;
    tkui_free(context.text);
    return status;
}

/**
 * @brief Stores the stable ID of the actual top row shown after clamp/reveal.
 * @param node Live external list under source_busy and dispatch guard, not NULL.
 * @param view Ready borrowed snapshot, not NULL.
 * @return OK or callback error; no callback ID is acceptable for a plain text adapter.
 */
static tkui_status source_remember_top(tkui_widget *node, const tkui_sdl_list_view *view)
{
    source_index_context context = { node, node->list };
    tkui_list_source_index source = { &context, node->list->source_count, source_id, source_find };
    tkui_list_view_item_id id = 0;
    int top = tkui_sdl_list_view_top(view);
    tkui_status status = TKUI_OK;
    if (node->list->source_is_wide
            ? (!node->list->source_wide.get_id || !node->list->source_wide.find_id)
            : (!node->list->source.get_id || !node->list->source.find_id))
    {
        return TKUI_OK;
    }
    if (source.count)
    {
        status = source_checked_id(&source, top, &id);
    }
    if (status == TKUI_OK)
    {
        node->state.list.source_top_id = id;
        node->state.list.source_top_index = source.count ? top : -1;
    }
    return status;
}

/**
 * @brief Checks forward or reverse lookup ID under lifetime/source guard.
 * @param node Validated external ListView, not NULL.
 * @param index Required index or search output.
 * @param id Required ID or read output.
 * @param by_id A non-zero value selects a reverse lookup.
 * @return OK or error saving the output; no ID gives index=-1.
 */
tkui_status tkui_sdl_app_list_source_lookup(tkui_widget *node,
                                            int *index,
                                            tkui_list_view_item_id *id,
                                            int by_id)
{
    tkui_app *app = node->state.app;
    source_index_context context = { node, node->list };
    tkui_list_source_index source = { &context, node->list->source_count, source_id, source_find };
    tkui_sdl_app_sdk_guard guard;
    tkui_list_view_item_id actual = *id;
    int found = *index;
    tkui_status status = TKUI_OK;
    if (node->state.list.source_busy)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    ++node->state.list.source_busy;
    if (by_id)
    {
        status = source_find(&context, *id, &found);
        if (status == TKUI_OK && (found < -1 || found >= source.count))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
    }
    if (status == TKUI_OK && found >= 0)
    {
        status = source_checked_id(&source, found, &actual);
        if (status == TKUI_OK && by_id && actual != *id)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
    }
    --node->state.list.source_busy;
    if (status == TKUI_OK)
    {
        *index = found;
        *id = actual;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Prepares the external model selection using only cached tags and affected IDs.
 * @param node Live external list under dispatch/SDK guard, not NULL.
 * @param operation 10=current, 11=mode, 12=selected, 13=ensure, 14=all, 15=clear, 17/19/20=input.
 * @param index The string index or selection mode.
 * @param flags The value selected for 12 or Ctrl/Shift/toggle for input.
 * @param result Required exit with custom entries for tkui_free; error saves exit.
 * @return OK or error without publishing state; source holds caller.
 */
tkui_status tkui_sdl_app_list_source_select(
    tkui_widget *node, int operation, int index, int flags, tkui_list_source_change *result)
{
    tkui_sdl_app_list *list = node->list;
    tkui_list_state previous = node->state.list;
    source_index_context context = { node, list };
    tkui_list_source_index source = { &context, list->source_count, source_id, source_find };
    tkui_list_source_change candidate = { 0 };
    tkui_status status = TKUI_OK;
    int position, marked, row;
    if (previous.source_busy || !previous.source_active || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    candidate.state = previous;
    candidate.count = list->source_selected_count;
    position = tkui_core_list_source_lower_bound(list->source_selected, candidate.count, index);
    marked = position >= 0 && position < candidate.count &&
             list->source_selected[position].index == index;
    ++node->state.list.source_busy;
    if (operation == 10 || operation == 17 || operation == 19 || operation == 20)
    {
        int control = operation != 10 &&
                      ((flags & 1) || previous.selection_mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION);
        status = tkui_core_list_source_choose(&source,
                                              &previous,
                                              list->source_selected,
                                              list->source_selected_count,
                                              index,
                                              control,
                                              operation != 10 && (flags & 2),
                                              operation != 10 && (flags & 4),
                                              &candidate);
    }
    else if (operation == 12)
    {
        if (flags && previous.selection_mode == TKUI_LIST_VIEW_NO_SELECTION)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        else if (flags && marked && previous.selection_mode != TKUI_LIST_VIEW_SINGLE_SELECTION)
        {
            candidate.state.current = candidate.state.anchor = index;
            candidate.state.source_current_id = candidate.state.source_anchor_id =
                list->source_selected[position].id;
        }
        else if (flags || (previous.selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION &&
                           previous.current == index))
        {
            status = tkui_core_list_source_choose(&source,
                                                  &previous,
                                                  list->source_selected,
                                                  list->source_selected_count,
                                                  flags ? index : -1,
                                                  previous.selection_mode !=
                                                      TKUI_LIST_VIEW_SINGLE_SELECTION,
                                                  0,
                                                  !!flags,
                                                  &candidate);
            if (status == TKUI_OK && flags)
            {
                candidate.state.anchor = index;
                candidate.state.source_anchor_id = candidate.state.source_current_id;
            }
        }
        else if (marked)
        {
            candidate.replace_selection = 1;
            status = tkui_core_list_source_remove(list->source_selected,
                                                  list->source_selected_count,
                                                  index,
                                                  &candidate.entries,
                                                  &candidate.count);
        }
    }
    else if (operation == 11)
    {
        if (index == TKUI_LIST_VIEW_SINGLE_SELECTION &&
            previous.selection_mode != TKUI_LIST_VIEW_SINGLE_SELECTION)
        {
            int keep = tkui_core_list_source_lower_bound(
                list->source_selected, list->source_selected_count, previous.current);
            if (keep >= list->source_selected_count ||
                list->source_selected[keep].index != previous.current)
            {
                keep = list->source_selected_count ? 0 : -1;
            }
            candidate.replace_selection = 1;
            candidate.count = keep >= 0;
            candidate.state.current = candidate.state.anchor = -1;
            candidate.state.source_current_id = candidate.state.source_anchor_id = 0;
            if (keep >= 0)
            {
                candidate.entries =
                    (tkui_list_source_selection *)tkui_alloc(sizeof(*candidate.entries));
                if (!candidate.entries)
                {
                    status = TKUI_ERROR_MEMORY;
                }
                else
                {
                    candidate.entries[0] = list->source_selected[keep];
                    candidate.state.current = candidate.state.anchor = candidate.entries[0].index;
                    candidate.state.source_current_id = candidate.state.source_anchor_id =
                        candidate.entries[0].id;
                }
            }
        }
        else if (index == TKUI_LIST_VIEW_NO_SELECTION)
        {
            candidate.replace_selection = 1;
            candidate.count = 0;
        }
        candidate.state.selection_mode = (tkui_list_view_selection_mode)index;
    }
    else if (operation == 14 &&
             (previous.selection_mode == TKUI_LIST_VIEW_EXTENDED_SELECTION ||
              previous.selection_mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION) &&
             source.count)
    {
        candidate.replace_selection = 1;
        status = tkui_core_list_source_range(&source,
                                             list->source_selected,
                                             list->source_selected_count,
                                             0,
                                             source.count - 1,
                                             1,
                                             &candidate.entries,
                                             &candidate.count);
        if (status == TKUI_OK)
        {
            if (candidate.state.current < 0)
            {
                candidate.state.current = candidate.state.anchor = 0;
                candidate.state.source_anchor_id = candidate.entries[0].id;
            }
            candidate.state.source_current_id = candidate.entries[candidate.state.current].id;
        }
    }
    else if (operation == 15)
    {
        candidate.replace_selection = 1;
        candidate.count = 0;
    }
    else if (operation != 13 && operation != 14)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    --node->state.list.source_busy;
    if (status != TKUI_OK)
    {
        tkui_free(candidate.entries);
        return status;
    }
    candidate.changed = previous.current != candidate.state.current ||
                        list->source_selected_count != candidate.count;
    for (row = 0; candidate.replace_selection && !candidate.changed && row < candidate.count; ++row)
    {
        candidate.changed = list->source_selected[row].index != candidate.entries[row].index ||
                            list->source_selected[row].id != candidate.entries[row].id;
    }
    *result = candidate;
    return TKUI_OK;
}

/**
 * @brief Transfers only the source fields, without touching the snapshots and text input resources.
 * @param target A changeable resource, not NULL.
 * @param binding Borrowed snapshot of fields; ownership of selected is passed by transaction.
 * @return It returns nothing; no allocations or callbacks.
 */
static void source_binding(tkui_sdl_app_list *target, const tkui_sdl_app_list *binding)
{
    target->source = binding->source;
    target->source_wide = binding->source_wide;
    target->source_is_wide = binding->source_is_wide;
    target->source_count = binding->source_count;
    target->source_selected = binding->source_selected;
    target->source_selected_count = binding->source_selected_count;
}

/**
 * @brief Replaces, updates, or sorts the source with the finished snapshot only.
 * @param node Verified live ListView, not NULL.
 * @param definition Borrowed UTF-8/classic source; NULL disables it.
 * @param wide A non-zero value selects the classic description.
 * @param refresh A non-zero value saves the source and restores the ID.
 * @param sort_column The logical sort column or -1 without the sort call.
 * @param sort_order ASCENDING/DESCENDING if sort_column is zero, otherwise NONE.
 * @return OK or error; late failure saves the snapshot, external order rolls back the owner.
 */
static tkui_status source_apply(tkui_widget *node,
                                const void *definition,
                                int wide,
                                int refresh,
                                int sort_column,
                                tkui_list_view_sort_order sort_order)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_sdl_app_list previous = *node->list, candidate = { 0 };
    tkui_list_state old_state = node->state.list, state = old_state;
    tkui_list_model model = { 0 }, old_model;
    source_index_context context = { node, &candidate };
    tkui_list_source_index source = { &context, 0, source_id, source_find };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    int changed = 0, row, active = refresh || definition != NULL;
    if (node->state.kind != TKUI_LIST_VIEW || old_state.source_busy || old_state.sorting ||
        old_state.edit_busy || (refresh && !old_state.source_active))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    if (refresh)
    {
        source_binding(&candidate, &previous);
        candidate.source_selected = NULL;
        candidate.source_selected_count = 0;
    }
    else if (definition)
    {
        candidate.source_is_wide = !!wide;
        if (wide)
        {
            candidate.source_wide = *(const tkui_list_view_data_source *)definition;
        }
        else
        {
            candidate.source = *(const tkui_list_view_data_source_utf8 *)definition;
        }
    }
    if (active && (candidate.source_is_wide
                       ? (!candidate.source_wide.get_count || !candidate.source_wide.get_id ||
                          !candidate.source_wide.find_id || !candidate.source_wide.get_text)
                       : (!candidate.source.get_count || !candidate.source.get_id ||
                          !candidate.source.find_id || !candidate.source.get_text)))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    if (sort_column >= 0 &&
        (candidate.source_is_wide ? !candidate.source_wide.sort : !candidate.source.sort))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_core_list_model_clone(&previous.model, &model);
    if (status == TKUI_OK && refresh && previous.source_selected_count)
    {
        size_t count = (size_t)previous.source_selected_count;
        if (count > SIZE_MAX / sizeof(*candidate.source_selected))
        {
            status = TKUI_ERROR_MEMORY;
        }
        else
        {
            candidate.source_selected = (tkui_list_source_selection *)tkui_alloc(
                count * sizeof(*candidate.source_selected));
            if (!candidate.source_selected)
            {
                status = TKUI_ERROR_MEMORY;
            }
        }
    }
    if (status == TKUI_OK && active)
    {
        tkui_sdl_app_sdk_guard released = { 0, 0 };
        ++node->state.list.source_busy;
        if (sort_column >= 0)
        {
            /* The column model and the note memory are ready for an irreversible external callback. */
            tkui_sdl_app_sdk_leave(app, released);
            status = candidate.source_is_wide
                         ? candidate.source_wide.sort(
                               sort_column, sort_order, candidate.source_wide.context)
                         : candidate.source.sort(sort_column, sort_order, candidate.source.context);
            tkui_sdl_app_sdk_enter(app);
            if (node->state.dead || status < TKUI_OK || status > TKUI_ERROR_VALIDATION)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
        }
        if (status == TKUI_OK)
        {
            tkui_sdl_app_sdk_leave(app, released);
            candidate.source_count =
                candidate.source_is_wide
                    ? candidate.source_wide.get_count(candidate.source_wide.context)
                    : candidate.source.get_count(candidate.source.context);
            tkui_sdl_app_sdk_enter(app);
        }
        source.count = candidate.source_count;
        if (node->state.dead || source.count < 0)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK && refresh)
        {
            status = tkui_core_list_source_rebase(&source,
                                                  &old_state,
                                                  previous.source_selected,
                                                  previous.source_selected_count,
                                                  node->state.selection_after_remove,
                                                  candidate.source_selected,
                                                  &state,
                                                  &candidate.source_selected_count,
                                                  &changed);
        }
        else if (status == TKUI_OK && source.count)
        {
            tkui_list_view_item_id first_id;
            status = source_checked_id(&source, 0, &first_id);
        }
        --node->state.list.source_busy;
    }
    if (status == TKUI_OK && !refresh)
    {
        changed = old_state.current >= 0 || previous.source_selected_count != 0;
        for (row = 0; !changed && row < previous.model.count; ++row)
        {
            changed = previous.model.rows[row].selected != 0;
        }
        tkui_core_list_model_clear(&model);
        state.current = state.anchor = -1;
        state.source_current_id = state.source_anchor_id = state.source_top_id = 0;
        state.source_top_index = -1;
        state.top = state.left = 0;
        state.sort_column = -1;
        state.sort_order = TKUI_LIST_VIEW_SORT_NONE;
    }
    if (status == TKUI_OK && !candidate.source_selected_count)
    {
        tkui_free(candidate.source_selected);
        candidate.source_selected = NULL;
    }
    if (status == TKUI_OK)
    {
        state.source_active = active;
        state.hover = state.pressed = state.pressed_header = -1;
        state.hover_visual = state.pressed_visual = state.header_visual = -1;
        state.header_mode = state.deferred_selection = 0;
        state.sort_column = sort_column;
        state.sort_order = sort_column >= 0 ? sort_order : TKUI_LIST_VIEW_SORT_NONE;
        /* Attach, refresh and sort change generation even with the same row count. */
        if (!++model.revision)
        {
            model.revision = 1;
        }
        old_model = node->list->model;
        node->list->model = model;
        node->state.list = state;
        source_binding(node->list, &candidate);
        status = tkui_sdl_app_list_stage(node,
                                         &app->state.effective_theme,
                                         window->size.display_scale,
                                         app->state.high_contrast);
        tkui_sdl_app_list_finish(node, status == TKUI_OK);
        if (status == TKUI_OK)
        {
            model = old_model;
            if (!refresh)
            {
                /* Replacing the source destroys the previous virtual strings. */
                tkui_sdl_app_list_semantic_commit(node->list, 3, 0, NULL);
                tkui_free(node->list->semantic_source_rows);
                node->list->semantic_source_rows = NULL;
                node->list->semantic_source_count = 0;
            }
            tkui_free(previous.source_selected);
            candidate.source_selected = NULL;
            tkui_core_prefix_search_reset(&node->list->search);
            tkui_sdl_list_view_sort(node->list->view, state.sort_column, state.sort_order);
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        else
        {
            node->list->model = old_model;
            node->state.list = old_state;
            source_binding(node->list, &previous);
        }
    }
    tkui_core_list_model_dispose(&model);
    tkui_free(candidate.source_selected);
    tkui_sdl_app_sdk_leave(app, guard);
    if (status == TKUI_OK && changed)
    {
        tkui_sdl_app_value_event(node, TKUI_CHANGE, node->state.list.current);
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Turns on/off the source or updates its snapshots by permanent IDs.
 * @param node Verified live ListView, not NULL.
 * @param definition Borrowed UTF-8/classic source; NULL disables at refresh=0.
 * @param wide A non-zero value selects the classic description.
 * @param refresh A non-zero value updates the old source and reset the sorting.
 * @return OK or error; previous snapshot is saved on failure.
 */
tkui_status tkui_sdl_app_list_source_attach(tkui_widget *node,
                                            const void *definition,
                                            int wide,
                                            int refresh)
{
    tkui_app *app = node->state.app;
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_app_list_edit_before_change(node);
    if (status == TKUI_OK)
    {
        status = source_apply(node, definition, wide, refresh, -1, TKUI_LIST_VIEW_SORT_NONE);
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Calls an external sort and recovers the state by ID through a common transaction.
 * @param node Verified live external ListView, not NULL.
 * @param column Verified logical column from zero.
 * @param order ASCENDING or DESCENDING.
 * @return OK or error; after late failure, refresh or restore of the model by the owner is needed.
 */
tkui_status tkui_sdl_app_list_source_sort(tkui_widget *node,
                                          int column,
                                          tkui_list_view_sort_order order)
{
    return source_apply(node, NULL, 0, 1, column, order);
}
