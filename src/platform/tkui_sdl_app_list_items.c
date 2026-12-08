/** @file tkui_sdl_app_list_items.c @brief Public SDL strings of the transactional publication list. */
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_list_selection.h>
#include <tactik/core/tkui_list_sort.h>
#include <tactik/core/tkui_scroll_motion.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_number_model.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>
#include "../core/tkui_unicode_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_text_internal.h"
#endif

/**
 * @brief Checks the stream, lifetime, and list type before calling the model.
 * @param widget Borrowed handle or NULL.
 * @return OK or error; without text backend returns UNSUPPORTED.
 */
static tkui_status list_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_LIST_VIEW && widget->state.kind != TKUI_LIST_BOX)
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
 * @brief Determines a row, cell, or header by the published geometry of the list.
 * @param widget Borrowed ListView/ListBox of current thread or NULL.
 * @param x The X coordinate in physical pixels of the client, including negative values.
 * @param y The Y coordinate in physical pixels of the client, including negative values.
 * @param result Required output; error and fail return {-1, -1, NONE}.
 * @return OK, including either a failed or an argument/stream/backend error; no allocations.
 */
tkui_status tkui_list_view_hit_test(const tkui_widget *widget,
                                    int x,
                                    int y,
                                    tkui_list_view_hit_result *result)
{
    tkui_status status;
    if (result)
    {
        result->index = result->column = -1;
        result->part = TKUI_LIST_VIEW_HIT_NONE;
    }
    status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!result)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_sdl_list_hit hit;
        if (tkui_sdl_list_view_client_hit(widget->list->view, x, y, &hit))
        {
            result->index = hit.row;
            result->column = hit.column;
            result->part =
                hit.header ? TKUI_LIST_VIEW_HIT_HEADER
                           : (hit.column >= 0 ? TKUI_LIST_VIEW_HIT_CELL : TKUI_LIST_VIEW_HIT_ROW);
        }
    }
#else
    (void)x;
    (void)y;
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Apply the external source after a general check of the stream and list type.
 * @param widget Borrowed handle ListView or NULL.
 * @param definition Borrowing source or NULL for disconnect.
 * @param wide A non-zero value selects classic callbacks.
 * @param refresh A non-zero value updates the current source.
 * @return OK or error; no text backend UNSUPPORTED.
 */
static tkui_status list_source_apply(tkui_widget *widget,
                                     const void *definition,
                                     int wide,
                                     int refresh)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_LIST_VIEW)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_list_source_attach(widget, definition, wide, refresh);
#else
    (void)definition;
    (void)wide;
    (void)refresh;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Atomically connects UTF-8 source or clears list on disconnect.
 * @param widget Live ListView UI thread, not NULL.
 * @param source Borrowed description with four mandatory callbacks; NULL disables.
 * @return OK or error; callbacks are copied, context remains borrowed.
 */
tkui_status tkui_list_view_set_data_source_utf8(tkui_widget *widget,
                                                const tkui_list_view_data_source_utf8 *source)
{
    return list_source_apply(widget, source, 0, 0);
}

/**
 * @brief Connects a classic source with its text being converted on read-only.
 * @param widget Live ListView UI thread, not NULL.
 * @param source Borrowing description; NULL disables and clears strings.
 * @return OK or error with saving the previous model and image.
 */
tkui_status tkui_list_view_set_data_source(tkui_widget *widget,
                                           const tkui_list_view_data_source *source)
{
    return list_source_apply(widget, source, 1, 0);
}

/**
 * @brief Updates the row count and restores the external model state by ID.
 * @param widget Live ListView with active source, not NULL.
 * @return OK or error; publication only occurs after the image is prepared.
 */
tkui_status tkui_list_view_refresh_data(tkui_widget *widget)
{
    return list_source_apply(widget, NULL, 0, 1);
}

/**
 * @brief Refreshes the snapshot of the visible range of outer strings without refreshing the model.
 * @param widget Live external ListView UI thread, not NULL.
 * @param first The first string is 0..cached count; the end is only allowed for an empty range.
 * @param count Row count 0..cached count-first; zero does not call the source and does not draw.
 * @return OK or range/image error; error retains old drawing and state.
 */
tkui_status tkui_list_view_invalidate_rows(tkui_widget *widget, int first, int count)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window;
        tkui_list_layout metrics;
        tkui_core_rect dirty;
        tkui_list_state previous;
        tkui_sdl_app_sdk_guard guard;
        int64_t top, bottom;
        if (widget->state.kind != TKUI_LIST_VIEW || !widget->state.list.source_active ||
            widget->state.list.source_busy || widget->state.list.sorting ||
            widget->state.list.edit_busy || first < 0 || first > widget->list->source_count ||
            count < 0 || count > widget->list->source_count - first)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        if (!count)
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        status = tkui_sdl_list_view_metrics(widget->list->view, &metrics);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(app, status);
        }
        dirty = metrics.body;
        /* The 64-bit calculation preserves the range at the last row of the INT_MAX model. */
        top = (int64_t)dirty.top + ((int64_t)first - widget->state.list.top) * metrics.row_height;
        bottom = top + (int64_t)count * metrics.row_height;
        if (dirty.right <= dirty.left || bottom <= dirty.top || top >= dirty.bottom ||
            dirty.bottom <= dirty.top)
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        if (top > dirty.top)
        {
            dirty.top = (int)top;
        }
        if (bottom < dirty.bottom)
        {
            dirty.bottom = (int)bottom;
        }
        window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        previous = widget->state.list;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        /* The image reads only the viewport; preparation does not change the count and thinned marks. */
        status = tkui_sdl_app_list_stage(widget,
                                         &app->state.effective_theme,
                                         window->size.display_scale,
                                         app->state.high_contrast);
        tkui_sdl_app_list_finish(widget, status == TKUI_OK);
        widget->state.list = previous;
        if (status == TKUI_OK)
        {
            tkui_sdl_canvas_invalidate(window->canvas, &dirty);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)first;
    (void)count;
    return status;
#endif
}

/**
 * @brief Checks for a connected external source without callbacks.
 * @param widget Borrowed ListView or NULL.
 * @return Non-zero value for active source, zero for absent/error.
 */
int tkui_list_view_has_data_source(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK && widget->state.kind == TKUI_LIST_VIEW &&
           widget->state.list.source_active;
}

/**
 * @brief Reads cached string count without calling an external model.
 * @param widget A checklist, not NULL.
 * @return Number of lines; without text backend zero.
 */
static int list_count(const tkui_widget *widget)
{
#ifdef TACTIK_SDL_APP_TEXT
    return widget->state.list.source_active ? widget->list->source_count
                                            : widget->list->model.count;
#else
    (void)widget;
    return 0;
#endif
}

/**
 * @brief Reads the stable ID of the external string with reverse mapping check.
 * @param widget Borrowed external ListView or NULL.
 * @param index The existing string index.
 * @return Non-zero ID or 0 if no source/error.
 */
tkui_list_view_item_id tkui_list_view_get_item_id(const tkui_widget *widget, int index)
{
    tkui_list_view_item_id id = 0;
    if (list_check(widget) != TKUI_OK)
    {
        return 0;
    }
    if (widget->state.kind != TKUI_LIST_VIEW || !widget->state.list.source_active || index < 0 ||
        index >= list_count(widget))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (tkui_sdl_app_list_source_lookup((tkui_widget *)widget, &index, &id, 0) != TKUI_OK)
    {
        return 0;
    }
#endif
    return id;
}

/**
 * @brief Finds the index of an external stable ID without enumerating the strings.
 * @param widget Borrowed external ListView or NULL.
 * @param id A non-zero search ID.
 * @return Index either -1 for absence/error; absence saves OK.
 */
int tkui_list_view_find_item_id(const tkui_widget *widget, tkui_list_view_item_id id)
{
    int index = -1;
    if (list_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (widget->state.kind != TKUI_LIST_VIEW || !widget->state.list.source_active || !id)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (tkui_sdl_app_list_source_lookup((tkui_widget *)widget, &index, &id, 1) != TKUI_OK)
    {
        return -1;
    }
#endif
    return index;
}

/**
 * @brief Returns the only model after list_check.
 * @param widget Verified live list, not NULL.
 * @return Borrowed model; without text backend NULL, access denied in advance.
 */
static tkui_list_model *list_model(const tkui_widget *widget)
{
#ifdef TACTIK_SDL_APP_TEXT
    return &widget->list->model;
#else
    (void)widget;
    return NULL;
#endif
}

/**
 * @brief Reads the visible geometry of the published snapshot of the list.
 * @param widget The borrowed list of the current thread or NULL.
 * @param index The string index; for HEADER ignored.
 * @param column Boolean column; for ROW ignored.
 * @param part ROW, CELL or HEADER.
 * @param bounds Mandatory output in client pixels; reset on error.
 * @return OK or check failed; hidden element returns zero boundaries.
 */
static tkui_status list_rect(const tkui_widget *widget,
                             int index,
                             int column,
                             tkui_list_view_hit_part part,
                             tkui_pixel_rect *bounds)
{
    tkui_status status;
    if (bounds)
    {
        memset(bounds, 0, sizeof(*bounds));
    }
    status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    status = tkui_sdl_list_view_rect(widget->list->view, index, column, part, bounds);
#else
    (void)index;
    (void)column;
    (void)part;
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Returns the visible geometry of a list row.
 * @param widget The borrowed list of the current thread or NULL.
 * @param index Index an existing string from zero.
 * @param bounds Mandatory output in client pixels; reset on error.
 * @return OK, including a hidden element with zero borders, or error code.
 */
tkui_status tkui_list_view_get_item_rect(const tkui_widget *widget,
                                         int index,
                                         tkui_pixel_rect *bounds)
{
    return list_rect(widget, index, 0, TKUI_LIST_VIEW_HIT_ROW, bounds);
}

/**
 * @brief Returns the visible geometry of a list cell.
 * @param widget The borrowed list of the current thread or NULL.
 * @param index Index an existing string from zero.
 * @param column A logical column; only zero is allowed in LIST.
 * @param bounds Mandatory output in client pixels; reset on error.
 * @return OK, including a hidden element with zero borders, or error code.
 */
tkui_status tkui_list_view_get_cell_rect(const tkui_widget *widget,
                                         int index,
                                         int column,
                                         tkui_pixel_rect *bounds)
{
    return list_rect(widget, index, column, TKUI_LIST_VIEW_HIT_CELL, bounds);
}

/**
 * @brief Returns the visible geometry of the list header.
 * @param widget The borrowed list of the current thread or NULL.
 * @param column A logical column in DETAILS with headers.
 * @param bounds Mandatory output in client pixels; reset on error.
 * @return OK, including a hidden element with zero borders, or error code.
 */
tkui_status tkui_list_view_get_header_rect(const tkui_widget *widget,
                                           int column,
                                           tkui_pixel_rect *bounds)
{
    return list_rect(widget, 0, column, TKUI_LIST_VIEW_HIT_HEADER, bounds);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Schedules the removal of an outdated arrow after changing data or compare.
 * @param widget Live list of current thread, not NULL; the sorting status has already been updated.
 * @return Returns nothing; no allocations and no user events.
 */
static void list_sort_redraw(tkui_widget *widget)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_sdl_list_view_sort(
        widget->list->view, widget->state.list.sort_column, widget->state.list.sort_order);
    tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
}

/**
 * @brief Publishes a new view area without cloning the model and rearranging the window.
 * @param node Live ListBox or ListView under dispatch/SDK guard, not NULL.
 * @param window Borrowed window for local redrawing, not NULL.
 * @param top The desired top row index, non-negative.
 * @param left The desired horizontal offset in physical pixels, non-negative.
 * @param reveal An existing string to display or -1 for an explicit position.
 * @return OK or read or prepare error; the selection and published position on failure are previous.
 */
static tkui_status list_scroll(
    tkui_widget *node, tkui_window *window, int top, int left, int reveal)
{
    tkui_list_layout layout;
    tkui_list_state *state = &node->state.list;
    int page, maximum;
    tkui_status status = tkui_sdl_list_view_metrics(node->list->view, &layout);
    if (status != TKUI_OK)
    {
        return status;
    }
    page = (layout.body.bottom - layout.body.top) / layout.row_height;
    page = page > 0 ? page : 1;
    maximum = list_count(node) > page ? list_count(node) - page : 0;
    if (reveal >= 0)
    {
        if (reveal < top)
        {
            top = reveal;
        }
        else if ((int64_t)reveal >= (int64_t)top + page)
        {
            top = reveal - page + 1;
        }
    }
    top = top > maximum ? maximum : top;
    maximum = layout.total_width - (layout.body.right - layout.body.left);
    maximum = maximum > 0 ? maximum : 0;
    left = left > maximum ? maximum : left;
    if (top == state->top && left == state->left)
    {
        return window->state.update_depth ? TKUI_OK : tkui_sdl_app_menu_cancel_branch(window);
    }
    status = tkui_sdl_app_list_scroll_view(node, window, top, left);
    if (status == TKUI_OK)
    {
        state->top = top;
        state->left = left;
        /* The previous click should not activate the line that entered under the pointer. */
        state->hover = state->pressed = -1;
        state->pressed_header = -1;
        state->hover_visual = state->pressed_visual = state->header_visual = -1;
        state->header_mode = 0;
        state->deferred_selection = 0;
        tkui_sdl_app_list_motion(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    return status;
}

/**
 * @brief Calls a user-defined comparison of the source strings under lifetime guard.
 * @param model Independent candidate, not NULL; used to check the number of rows.
 * @param left The first row source index.
 * @param right The second line index.
 * @param column The logical sort column.
 * @param context Retained sortable widget, not NULL.
 * @param result Ascending comparison output is mandatory.
 * @return OK or ARGUMENT when closing the callback list; the publication is cancelled.
 */
static tkui_status list_compare(
    const tkui_list_model *model, int left, int right, int column, void *context, int *result)
{
    tkui_widget *widget = (tkui_widget *)context;
    tkui_app *app = widget->state.app;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    /* Reading the public API is allowed, but editing the list is prohibited by state.list.sorting. */
    tkui_sdl_app_sdk_leave(app, released);
    *result = widget->list->compare(widget, left, right, column, widget->list->compare_context);
    tkui_sdl_app_sdk_leave(app, previous);
    return widget->state.dead || widget->list->model.count != model->count ? TKUI_ERROR_ARGUMENT
                                                                           : TKUI_OK;
}
#endif

/**
 * @brief Changes the independent model and publishes it with the snapshot under lifetime/SDK guard.
 * @param widget Verified live list, not NULL.
 * @param operation 0=insert, 1=set text, 2=remove, 3=clear, 4=add column, 5=set column,
 * 6=view, 7=order, 8=clear columns, 9=autosize, 10=current, 11=selection mode,
 * 12=selected, 13=ensure visible, 14=select all, 15=clear selection, 16=row height,
 * 17=user choice, 18=horizontal scroll, 19=pointer choice, 20=double click, 21=wheel,
 * 22=sort, 23=resize with capture, 24=move column to index, 25=record active editor, 26=protect
 * editor scroll to row.
 * @param index Row index, view/autosize/selection/sort mode, order number, DIP height or final
 * visual position for 24.
 * @param column Column (including sort), selected for 12, Ctrl/Shift/toggle for 17/19/20 or
 * left for 21; column=1 for 19 keeps the selected row pack until the normal UP.
 * @param text Strict UTF-8 for insert/set text; NULL for remove/clear.
 * @param data The borrowed data of the inserted string or NULL.
 * @param definition Column description for 4/5 or order=focus column for 19/20; otherwise NULL,
 * borrowed before return.
 * @param order Replaces column index for operation 7, otherwise NULL; borrowed before return.
 * @return OK or error with saving the previous model/selection/snapshots; pointer is captured
 * only after success, CHANGE is delivered after publication. After late failure of external
 * sort the owner restores the source order or calls refresh.
 */
static tkui_status list_apply_guarded(tkui_widget *widget,
                                      int operation,
                                      int index,
                                      int column,
                                      const char *text,
                                      void *data,
                                      const tkui_core_list_column *definition,
                                      const int *order)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_list_model candidate = { 0 }, previous;
    tkui_list_state state = widget->state.list, previous_state = state;
    tkui_list_source_change source_change = { 0 };
    tkui_list_source_selection *previous_selected = widget->list->source_selected;
    int previous_selected_count = widget->list->source_selected_count;
    int source_selection =
        state.source_active && ((operation >= 10 && operation <= 15) || operation == 17 ||
                                operation == 19 || operation == 20 || operation == 26);
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    uint64_t published_revision = 0;
    uint64_t *sorted_ids = NULL;
    int changed = 0;
    int layout_ready = window->state.update_depth || !window->state.layout_pending;
    int local_selection = layout_ready && ((operation >= 10 && operation <= 15) ||
                                           operation == 17 || operation == 19 || operation == 20);
    if (state.sorting || state.source_busy ||
        (state.edit_busy && operation != 25 && operation != 26))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    if (operation == 26)
    {
        operation = 13;
    }
    if (state.source_active)
    {
        /* External string modification is prohibited; other operations are connected sparingly. */
        if (operation <= 3)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        if (operation == 22)
        {
            return tkui_sdl_app_list_source_sort(widget, column, (tkui_list_view_sort_order)index);
        }
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    /* A hidden branch can store a snapshot of its previous height; its current bounds will be set by list_snapshot. */
    if (layout_ready && widget->state.layout_placed &&
        (operation == 13 || operation == 18 || operation == 21))
    {
        status = list_scroll(widget,
                             window,
                             operation == 21 ? index : state.top,
                             operation == 18 ? index : (operation == 21 ? column : state.left),
                             operation == 13 ? index : -1);
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
    status = tkui_core_list_model_clone(&widget->list->model, &candidate);
    if (status == TKUI_OK)
    {
        if (source_selection)
        {
            status =
                tkui_sdl_app_list_source_select(widget, operation, index, column, &source_change);
            if (status == TKUI_OK)
            {
                state = source_change.state;
                changed = source_change.changed;
                if ((operation == 19 || operation == 20) && definition->order >= 0)
                {
                    state.focus_column = definition->order;
                }
                /* The selection does not change the string generation: the dialed prefix remains valid. */
            }
        }
        else if (operation == 22)
        {
            widget->state.list.sorting = 1;
            /* The order of available rows remains transactional until publication. */
            if (widget->list->semantic_rows)
            {
                size_t bytes = (size_t)candidate.count * sizeof(*sorted_ids);
                sorted_ids = tkui_alloc(bytes);
                if (sorted_ids)
                {
                    memcpy(sorted_ids, widget->list->semantic_rows, bytes);
                }
                else
                {
                    status = TKUI_ERROR_MEMORY;
                }
            }
            if (status == TKUI_OK)
            {
                status = tkui_core_list_sort_with_ids(&state,
                                                      &candidate,
                                                      column,
                                                      (tkui_list_view_sort_order)index,
                                                      widget->list->compare ? list_compare : NULL,
                                                      widget,
                                                      &changed,
                                                      sorted_ids);
            }
            widget->state.list.sorting = 0;
        }
        else if (operation == 0)
        {
            status = tkui_core_list_insert(&state, &candidate, index, text, data, &changed);
        }
        else if (operation == 1 || operation == 25)
        {
            status = tkui_core_list_model_set_cell(&candidate, index, column, text);
            if (state.sort_column == column || widget->list->compare)
            {
                state.sort_column = -1;
                state.sort_order = TKUI_LIST_VIEW_SORT_NONE;
            }
        }
        else if (operation == 2)
        {
            status = tkui_core_list_remove(
                &state, &candidate, index, widget->state.selection_after_remove, &changed);
        }
        else if (operation == 4)
        {
            status = tkui_core_list_model_add_column(
                &candidate, definition->text, definition->width, definition->alignment);
        }
        else if (operation == 5 || operation == 23)
        {
            status = tkui_core_list_model_set_column(
                &candidate, column, definition->text, definition->width, definition->alignment);
        }
        else if (operation == 6)
        {
            state.view = (tkui_list_view_mode)index;
        }
        else if (operation == 7)
        {
            status = tkui_core_list_model_order(&candidate, order, index);
        }
        else if (operation == 24)
        {
            int source = 0, position;
            while (source < candidate.column_count && candidate.columns[source].order != column)
            {
                ++source;
            }
            if (source == candidate.column_count || index < 0 || index >= candidate.column_count)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
            else
            {
                for (position = source; position < index; ++position)
                {
                    candidate.columns[position].order = candidate.columns[position + 1].order;
                }
                for (position = source; position > index; --position)
                {
                    candidate.columns[position].order = candidate.columns[position - 1].order;
                }
                candidate.columns[index].order = column;
                ++candidate.revision;
                if (!candidate.revision)
                {
                    ++candidate.revision;
                }
            }
        }
        else if (operation == 8)
        {
            tkui_core_list_model_clear_columns(&candidate);
            state.focus_column = 0;
            state.sort_column = -1;
            state.sort_order = TKUI_LIST_VIEW_SORT_NONE;
        }
        else if (operation == 9)
        {
            int width;
            status = tkui_sdl_app_list_autosize(
                widget, column, (tkui_list_view_column_autosize)index, &width);
            if (status == TKUI_OK)
            {
                const tkui_core_list_column *item = &candidate.columns[column];
                status = tkui_core_list_model_set_column(
                    &candidate, column, item->text, width, item->alignment);
            }
        }
        else if (operation == 17 || operation == 19 || operation == 20)
        {
            tkui_list_selection selection = tkui_core_list_selection_model(&state, &candidate);
            if (operation != 17 && definition->order >= 0)
            {
                state.focus_column = definition->order;
            }
            changed = tkui_core_list_choose(&selection, index, column & 1, column & 2, column & 4);
            if (changed < 0)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
        }
        else if (operation == 16)
        {
            state.row_height = index;
        }
        else if (operation == 18 || operation == 21)
        {
            /* After the unfinished layout both axes will limit the new snapshot of the current geometry. */
            state.left = operation == 18 ? index : column;
            if (operation == 21)
            {
                state.top = index;
            }
        }
        else if (operation == 14 || operation == 15)
        {
            int row, selected = operation == 14;
            for (row = 0; row < candidate.count; ++row)
            {
                changed |= candidate.rows[row].selected != selected;
                candidate.rows[row].selected = selected;
            }
            if (selected && state.current < 0 && candidate.count)
            {
                state.current = state.anchor = 0;
                changed = 1;
            }
            if (changed)
            {
                ++candidate.revision;
                if (!candidate.revision)
                {
                    /* The zero revision is reserved for the model that has not yet been modified. */
                    ++candidate.revision;
                }
            }
        }
        else if (operation >= 10 && operation <= 13)
        {
            tkui_list_selection selection = tkui_core_list_selection_model(&state, &candidate);
            if (operation == 10)
            {
                changed = tkui_core_list_select_only(&selection, index);
            }
            else if (operation == 11)
            {
                changed =
                    tkui_core_list_selection_mode(&selection, (tkui_list_view_selection_mode)index);
            }
            else if (operation == 12)
            {
                changed = tkui_core_list_set_selected(&selection, index, column);
            }
            if (changed < 0)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
        }
        else
        {
            int row;
            changed = state.current != -1;
            for (row = 0; row < candidate.count; ++row)
            {
                changed |= candidate.rows[row].selected;
            }
            tkui_core_list_model_clear(&candidate);
            state.current = state.anchor = -1;
            state.top = 0;
            state.sort_column = -1;
            state.sort_order = TKUI_LIST_VIEW_SORT_NONE;
        }
        if (operation >= 2 && operation != 23)
        {
            /* After removing or changing the geometry, the previous pointer should not activate another target. */
            state.hover = state.pressed = -1;
            state.pressed_header = -1;
            state.hover_visual = state.pressed_visual = state.header_visual = -1;
            state.header_mode = 0;
            state.deferred_selection = 0;
        }
    }
    if (status == TKUI_OK)
    {
        previous = widget->list->model;
        widget->list->model = candidate;
        widget->state.list = state;
        if (source_change.replace_selection)
        {
            widget->list->source_selected = source_change.entries;
            widget->list->source_selected_count = source_change.count;
        }
        if (operation == 13 ||
            ((operation == 10 || operation == 14 || operation == 17 || operation == 19 ||
              operation == 20 || (operation == 12 && column)) &&
             state.current >= 0))
        {
            /* The target is applied after measuring the new geometry, not the old row height. */
            widget->list->reveal_active = 1;
            widget->list->reveal_index = operation == 13 ? index : state.current;
        }
        /* Navigating a selection only affects the rows in the current list. */
        if (window->state.update_depth || local_selection)
        {
            status = tkui_sdl_app_list_stage(widget,
                                             &app->state.effective_theme,
                                             window->size.display_scale,
                                             app->state.high_contrast);
            if (status == TKUI_OK && !window->state.update_depth)
            {
                status = tkui_sdl_app_menu_cancel_branch(window);
            }
            tkui_sdl_app_list_finish(widget, status == TKUI_OK);
            if (status == TKUI_OK && window->state.update_depth)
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
            tkui_sdl_app_list_semantic_commit(widget->list, operation, index, sorted_ids);
            sorted_ids = NULL;
            if (source_change.replace_selection)
            {
                tkui_free(previous_selected);
                source_change.entries = NULL;
            }
            published_revision = widget->list->model.revision;
            if (operation == 19 || operation == 20)
            {
                /* The capture belongs to the router and is removed at UP, hide, disable and focus loss. */
                widget->state.list.hover = widget->state.list.pressed = index;
                widget->state.list.deferred_selection =
                    operation == 19 && column == 1 &&
                    app->data_drag.source_id == widget->state.id && app->data_drag.payload &&
                    app->data_drag.payload->count > 1;
                widget->state.pressed = 1;
                window->input.captured = widget->state.id;
                window->input.native_capture =
                    tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
            }
            tkui_sdl_canvas_invalidate(window->canvas,
                                       local_selection ? &widget->state.layout_bounds : NULL);
        }
        else
        {
            widget->list->model = previous;
            widget->state.list = previous_state;
            widget->list->source_selected = previous_selected;
            widget->list->source_selected_count = previous_selected_count;
            /* A pre-stage denial should also cancel the deferred scroll. */
            widget->list->reveal_active = 0;
        }
    }
    tkui_core_list_model_dispose(&candidate);
    tkui_free(sorted_ids);
    tkui_free(source_change.entries);
    tkui_sdl_app_sdk_leave(app, guard);
    if (status == TKUI_OK && changed)
    {
        tkui_sdl_app_value_event(widget, TKUI_CHANGE, widget->state.list.current);
    }
    if (status == TKUI_OK && operation == 20 && !widget->state.dead &&
        widget->list->model.revision == published_revision && widget->state.list.current == index)
    {
        /* CHANGE can delete/replace a string: the obsolete double-click does not activate it. */
        if (widget->state.kind == TKUI_LIST_VIEW && widget->state.list.editable)
        {
            status = tkui_sdl_app_list_edit_begin(widget, index, widget->state.list.focus_column);
        }
        else
        {
            tkui_sdl_app_value_event(widget, TKUI_ACTIVATE, index);
        }
    }
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)operation;
    (void)index;
    (void)column;
    (void)text;
    (void)data;
    (void)definition;
    (void)order;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Reads the first logical cell for general search regardless of the order of columns.
 * @param context Borrowed list model, not NULL.
 * @param index The string index is checked.
 * @return Borrowed UTF-8; model does not change.
 */
static const char *list_search_text(const void *context, int index)
{
    return tkui_core_list_model_cell((const tkui_list_model *)context, index, 0);
}
#endif

/**
 * @brief Keeps the tree when the editor is cancelled before a normal list transaction.
 * @param widget Verified live list of UI thread, not NULL.
 * @param operation Operation code 0..26; 25/26 — write/scroll protected editor.
 * @param index The index or parameter of the operation.
 * @param column A logical column or operation parameter.
 * @param text Borrowing text or NULL according to the operation.
 * @param data Borrowing data is either NULL.
 * @param definition The borrowed column description or NULL.
 * @param order Borrowed substitution or NULL.
 * @return OK or error; closing from FINISHED does not leave a reference to the released node.
 */
static tkui_status list_apply(tkui_widget *widget,
                              int operation,
                              int index,
                              int column,
                              const char *text,
                              void *data,
                              const tkui_core_list_column *definition,
                              const int *order)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    status =
        operation == 25 || operation == 26 ? TKUI_OK : tkui_sdl_app_list_edit_before_change(widget);
    if (status == TKUI_OK && !widget->state.dead)
    {
        status =
            list_apply_guarded(widget, operation, index, column, text, data, definition, order);
    }
    else if (status == TKUI_OK)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    return tkui_sdl_app_dispatch_end(app, status);
#else
    return list_apply_guarded(widget, operation, index, column, text, data, definition, order);
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Publishes the internal editor cell with a common transaction of the model and the images.
 * @param node Live internal ListView under dispatch guard and edit_busy, not NULL.
 * @param text Independent strict UTF-8, not NULL; copied to the candidate model.
 * @return OK or error saving old cell; no CHANGE events.
 */
tkui_status tkui_sdl_app_list_edit_write(tkui_widget *node, const char *text)
{
    return list_apply(node,
                      25,
                      node->state.list.edit_index,
                      node->state.list.edit_column,
                      text,
                      NULL,
                      NULL,
                      NULL);
}

/**
 * @brief Scrolls the protected session to the string without resolving nested mutations.
 * @param node Live ListView under dispatch guard, not NULL.
 * @param index An existing string from zero.
 * @return OK or error of the general selection/geometry transaction.
 */
tkui_status tkui_sdl_app_list_edit_reveal(tkui_widget *node, int index)
{
    return list_apply(node, 26, index, 0, NULL, NULL, NULL, NULL);
}
#endif

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Passes the accumulated Unicode prefix to the external find_text without reading the strings.
 * @param context Live external ListView under dispatch/SDK guard, not NULL.
 * @param search Borrowed prefix from 1..63 scalars, not NULL.
 * @param start Verified initial index of the cyclic search.
 * @param result Required output index either -1.
 * @return OK or callback/conversion error; callback can close the window.
 */
static tkui_status list_search_find(void *context,
                                    const tkui_prefix_search *search,
                                    int start,
                                    int *result)
{
    wchar_t wide[127];
    char text[253];
    unsigned index, units = 0;
    /* 63 scalars take up no more than 126 UTF-16 units or 252 UTF-8 bytes. */
    for (index = 0; index < search->length; ++index)
    {
        uint32_t scalar = search->prefix[index];
        if (sizeof(wchar_t) == 2 && scalar > 0xffff)
        {
            scalar -= 0x10000;
            wide[units++] = (wchar_t)(0xd800 + (scalar >> 10));
            wide[units++] = (wchar_t)(0xdc00 + (scalar & 0x3ff));
        }
        else
        {
            wide[units++] = (wchar_t)scalar;
        }
    }
    wide[units] = 0;
    if (!tkui_wide_to_utf8(wide, text, sizeof(text)))
    {
        *result = -1;
        return TKUI_ERROR_FORMAT;
    }
    return tkui_sdl_app_list_source_find_text((tkui_widget *)context, 0, text, start, 1, result);
}

/**
 * @brief Looks for a valid UTF-8 in its/external model and selects the resulting string atomically.
 * @param node Live list under external dispatch/SDK guard, not NULL.
 * @param text Borrowed UTF-8 or NULL for empty input.
 * @return OK or text/memory/callback error; error saves prefix, selection, and snapshot.
 */
static tkui_status list_search(tkui_widget *node, const char *text)
{
    tkui_sdl_app_list *list = node->list;
    tkui_prefix_search previous = list->search, candidate = previous;
    tkui_prefix_source source = {
        &list->model, list_search_text, list->model.count, list->model.revision
    };
    tkui_prefix_query query = { node, list_search_find, list->source_count, list->model.revision };
    size_t remaining;
    int current = node->state.list.current, found_any = 0;
    uint64_t now = tkui_sdl_ticks();
    tkui_status status;
    if (!text || !*text)
    {
        list->composing = 0;
        return TKUI_OK;
    }
    if (!tkui_utf8_validate(text))
    {
        return TKUI_ERROR_FORMAT;
    }
    remaining = strlen(text);
    while (remaining)
    {
        uint32_t scalar;
        size_t bytes = tkui_utf8_decode_scalar((const unsigned char *)text, remaining, &scalar);
        int found;
        if (node->state.list.source_active)
        {
            status =
                tkui_core_prefix_search_query(&candidate, &query, current, scalar, now, &found);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        else
        {
            found = tkui_core_prefix_search_character(&candidate, &source, current, scalar, now);
        }
        if (found >= 0)
        {
            current = found;
            found_any = 1;
        }
        text += bytes;
        remaining -= bytes;
    }
    /* Publish before CHANGE: re-entry from callback continues with a new prefix. */
    list->search = candidate;
    list->composing = 0;
    if (!found_any)
    {
        return TKUI_OK;
    }
    status = list_apply(node, 17, current, 0, NULL, NULL, NULL, NULL);
    if (status != TKUI_OK)
    {
        list->search = previous;
    }
    return status;
}

/**
 * @brief Separates the confirmed text and IME composition, dropping the search when focus changes.
 * @param node Live list under external dispatch/SDK guard, not NULL.
 * @param notice Notification to the router.
 * @param event The borrowed event is either NULL.
 * @param window Borrowed window, not NULL; accepts error code.
 * @return 1 for text/composition/keys candidate, otherwise 0; callback can close the window.
 */
int tkui_sdl_app_list_text_notify(tkui_widget *node,
                                  tkui_sdl_input_notice notice,
                                  const tkui_sdl_event *event,
                                  tkui_window *window)
{
    tkui_sdl_app_list *list = node->list;
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_core_prefix_search_reset(&list->search);
        list->composing = 0;
        if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
        {
            window->input_status = tkui_sdl_edit_session_focus(list->search_session, 0);
        }
        else
        {
            /* The focus and the next TEXT can be in the same queue before the frame. */
            window->input_status = tkui_sdl_app_list_text_update(node, window);
        }
    }
    if (notice != TKUI_SDL_INPUT_EVENT || !event)
    {
        return 0;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
    {
        tkui_core_prefix_search_reset(&list->search);
    }
    if (event->type == TKUI_SDL_EVENT_TEXT || event->type == TKUI_SDL_EVENT_COMPOSITION)
    {
        if (!tkui_sdl_edit_session_active(list->search_session))
        {
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_TEXT)
        {
            window->input_status = list_search(node, event->text);
        }
        else if (event->text && !tkui_utf8_validate(event->text))
        {
            window->input_status = TKUI_ERROR_FORMAT;
        }
        else
        {
            list->composing = event->text && *event->text;
        }
        return 1;
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && list->composing)
    {
        if (event->key == TKUI_SDL_KEY_ESCAPE)
        {
            tkui_sdl_status status = tkui_sdl_text_input_clear(window->native);
            window->input_status = status == TKUI_SDL_OK ? TKUI_OK : TKUI_ERROR_PLATFORM;
            if (status == TKUI_SDL_OK)
            {
                list->composing = 0;
            }
        }
        return 1;
    }
    return 0;
}

/**
 * @brief Spins both axes in one transaction with preserving the selection and fractional steps.
 * @param node Live list under router lifetime/SDK guard, not NULL.
 * @param event Borrowing WHEEL event, not NULL; infinite delta is ignored.
 * @param window Live window router, not NULL; gets status of snapshot preparation.
 * @return 1 when delta is consumed; 0 on the edge of both axes to pass ScrollView to ancestors.
 * When failed, positions and balances are preserved, CHANGE is not used.
 */
static int list_wheel(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_list_layout layout;
    const tkui_system_preferences *preferences = &node->state.app->preferences;
    double dx = event->delta_x, dy = -event->delta_y;
    double rx = node->list->wheel_x, ry = node->list->wheel_y;
    int page, width, top, left, maximum;
    if (!tkui_core_number_finite(dx) || !tkui_core_number_finite(dy))
    {
        return 0;
    }
    tkui_sdl_list_view_metrics(node->list->view, &layout);
    page = (layout.body.bottom - layout.body.top) / layout.row_height;
    page = page > 0 ? page : 1;
    width = layout.body.right - layout.body.left;
    maximum = list_count(node) > page ? list_count(node) - page : 0;
    {
        int maximum_left = layout.total_width > width ? layout.total_width - width : 0;
        int can_y =
            (dy < 0 && node->state.list.top > 0) || (dy > 0 && node->state.list.top < maximum);
        int can_x = (dx < 0 && node->state.list.left > 0) ||
                    (dx > 0 && node->state.list.left < maximum_left);
        if (!can_x && !can_y)
        {
            return 0;
        }
    }
    top = tkui_scroll_wheel_axis(dy,
                                 &ry,
                                 node->state.list.top,
                                 maximum,
                                 preferences->wheel_lines == UINT32_MAX ? (double)page
                                                                        : preferences->wheel_lines);
    maximum = layout.total_width > width ? layout.total_width - width : 0;
    left =
        tkui_scroll_wheel_axis(dx,
                               &rx,
                               node->state.list.left,
                               maximum,
                               preferences->wheel_chars == UINT32_MAX
                                   ? width
                                   : (double)preferences->wheel_chars * tkui_sdl_app_px(window, 8));
    if (top != node->state.list.top || left != node->state.list.left)
    {
        window->input_status = list_apply(node, 21, top, left, NULL, NULL, NULL, NULL);
        if (window->input_status != TKUI_OK)
        {
            return 1;
        }
    }
    node->list->wheel_x = rx;
    node->list->wheel_y = ry;
    return 1;
}

/**
 * @brief Selects resize-cursor on capture and full geometry headers.
 * @param node Borrowed live list, not NULL.
 * @param window Its borrowed window is not NULL.
 * @return 1 for active resize or separator under the pointer; otherwise 0.
 */
int tkui_sdl_app_list_resize_cursor(const tkui_widget *node, const tkui_window *window)
{
    int32_t x, y;
    if (!node->state.list.columns_resizable)
    {
        return 0;
    }
    if (window->input.captured == node->state.id &&
        node->state.list.header_mode == TKUI_SDL_LIST_HEADER_RESIZING)
    {
        return 1;
    }
    return window->input.pointer_valid &&
           tkui_core_point_to_pixels(window->input.pointer_x,
                                     window->input.pointer_y,
                                     window->size.width,
                                     window->size.height,
                                     window->size.pixel_width,
                                     window->size.pixel_height,
                                     &x,
                                     &y) &&
           tkui_sdl_list_view_separator(node->list->view, x, y) >= 0;
}

/**
 * @brief Selects a row, completes a deferred batch click, and processes the header/wheel.
 * @param node Live list under router lifetime/SDK guard, not NULL.
 * @param event Borrowed snapshot pointer, not NULL.
 * @param window Live window router, not NULL; gets the status of the operation.
 * @return 1 for left click, batch UP, header/wheel, otherwise 0; callbacks may remove the node.
 */
int tkui_sdl_app_list_pointer(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_sdl_list_hit hit;
    tkui_core_list_column column = { 0 };
    int32_t x, y;
    int flags = 4;
    const tkui_core_rect *bounds;
    if (event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT)
    {
        int header = node->state.list.pressed_header;
        int resizing = node->state.list.header_mode == TKUI_SDL_LIST_HEADER_RESIZING;
        int dragging = node->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING;
        int source = node->state.list.header_start_position;
        int target = node->state.list.header_target_position;
        int deferred_row = node->state.list.deferred_selection ? node->state.list.pressed : -1;
        node->state.list.pressed = -1;
        node->state.list.pressed_header = -1;
        node->state.list.header_mode = 0;
        node->state.list.deferred_selection = 0;
        if (deferred_row >= 0)
        {
            /* Pending UP remains a normal click; capture is taken until a possible CHANGE callback. */
            node->state.pressed = 0;
            if (window->input.captured == node->state.id)
            {
                window->input.captured = 0;
                if (window->input.native_capture)
                {
                    tkui_sdl_window_capture_pointer(window->native, 0);
                    window->input.native_capture = 0;
                }
            }
            if (tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) &&
                tkui_core_point_to_pixels(event->x,
                                          event->y,
                                          window->size.width,
                                          window->size.height,
                                          window->size.pixel_width,
                                          window->size.pixel_height,
                                          &x,
                                          &y) &&
                tkui_sdl_list_view_hit(node->list->view, x, y, &hit) && hit.row == deferred_row)
            {
                window->input_status =
                    list_apply(node, 17, deferred_row, 4, NULL, NULL, NULL, NULL);
            }
            return 1;
        }
        if (header >= 0 && node->state.pressed && window->input.captured == node->state.id)
        {
            node->state.pressed = 0;
            window->input.captured = 0;
            if (window->input.native_capture)
            {
                tkui_sdl_window_capture_pointer(window->native, 0);
                window->input.native_capture = 0;
            }
            if (resizing)
            {
                return 1;
            }
            if (dragging)
            {
                if (tkui_core_point_to_pixels(event->x,
                                              event->y,
                                              window->size.width,
                                              window->size.height,
                                              window->size.pixel_width,
                                              window->size.pixel_height,
                                              &x,
                                              &y))
                {
                    target = tkui_sdl_list_view_reorder_target(node->list->view, header, x);
                }
                if (target >= 0 && target != source)
                {
                    window->input_status =
                        list_apply(node, 24, target, header, NULL, NULL, NULL, NULL);
                }
                tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
                return 1;
            }
            if (node->state.hover &&
                tkui_core_point_to_pixels(event->x,
                                          event->y,
                                          window->size.width,
                                          window->size.height,
                                          window->size.pixel_width,
                                          window->size.pixel_height,
                                          &x,
                                          &y) &&
                tkui_sdl_list_view_hit(node->list->view, x, y, &hit) && hit.header &&
                hit.column == header)
            {
                if (node->state.list.sortable)
                {
                    tkui_list_view_sort_order order =
                        node->state.list.sort_column == header &&
                                node->state.list.sort_order == TKUI_LIST_VIEW_SORT_ASCENDING
                            ? TKUI_LIST_VIEW_SORT_DESCENDING
                            : TKUI_LIST_VIEW_SORT_ASCENDING;
                    window->input_status =
                        list_apply(node, 22, (int)order, header, NULL, NULL, NULL, NULL);
                }
                /* As in the previous backend, click is delivered even after sorting fails. */
                if (!node->state.dead)
                {
                    tkui_sdl_app_value_event(node, TKUI_COLUMN_CLICK, header);
                }
            }
            return 1;
        }
        return 0;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_MOVE)
    {
        node->state.list.hover = -1;
        if (tkui_core_point_to_pixels(event->x,
                                      event->y,
                                      window->size.width,
                                      window->size.height,
                                      window->size.pixel_width,
                                      window->size.pixel_height,
                                      &x,
                                      &y))
        {
            if (node->state.list.header_mode == TKUI_SDL_LIST_HEADER_RESIZING &&
                window->input.captured == node->state.id && node->state.list.pressed_header >= 0)
            {
                int logical = node->state.list.pressed_header;
                double wanted =
                    node->state.list.header_start_width +
                    ((double)x - node->state.list.header_start_x) / window->size.display_scale;
                int width = wanted <= 1 ? 1 : (wanted >= 16000 ? 16000 : (int)wanted);
                if (logical < node->list->model.column_count &&
                    width != node->list->model.columns[logical].width)
                {
                    column = node->list->model.columns[logical];
                    column.width = width;
                    window->input_status =
                        list_apply(node, 23, 0, logical, NULL, NULL, &column, NULL);
                }
                return 1;
            }
            if (window->input.captured == node->state.id &&
                (node->state.list.header_mode == TKUI_SDL_LIST_HEADER_PENDING ||
                 node->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING))
            {
                int64_t change = (int64_t)x - node->state.list.header_start_x;
                int64_t threshold = node->state.app->preferences.drag_width;
                if (node->state.list.header_mode == TKUI_SDL_LIST_HEADER_PENDING &&
                    change > -threshold && change < threshold)
                {
                    return 1;
                }
                node->state.list.header_mode = TKUI_SDL_LIST_HEADER_DRAGGING;
                /* pressed holds router capture; visual press releases list_motion. */
                node->state.list.header_target_position = tkui_sdl_list_view_reorder_target(
                    node->list->view, node->state.list.pressed_header, x);
                tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
                return 1;
            }
            tkui_sdl_list_view_hit(node->list->view, x, y, &hit);
            node->state.list.hover = hit.row;
        }
        return 0;
    }
    if (event->type == TKUI_SDL_EVENT_WHEEL)
    {
        return list_wheel(node, event, window);
    }
    if (event->type != TKUI_SDL_EVENT_POINTER_DOWN || event->button != TKUI_SDL_BUTTON_LEFT)
    {
        return 0;
    }
    if (node->state.focus_policy & TKUI_FOCUS_CLICK)
    {
        if (tkui_sdl_input_focus(&window->input, node->state.id) != TKUI_SDL_OK)
        {
            window->input_status = TKUI_ERROR_PLATFORM;
            return 1;
        }
    }
    /* FOCUS callbacks can remove a node, hide it, or rearrange the layout. */
    if (node->state.dead || !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
    {
        return 1;
    }
    if (!tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y))
    {
        return 1;
    }
    bounds = &node->state.layout_bounds;
    if (x < bounds->left || x >= bounds->right || y < bounds->top || y >= bounds->bottom)
    {
        return 1;
    }
    tkui_sdl_list_view_hit(node->list->view, x, y, &hit);
    if (node->state.list.columns_resizable)
    {
        int separator = tkui_sdl_list_view_separator(node->list->view, x, y);
        if (separator >= 0)
        {
            if (event->clicks >= 2)
            {
                window->input_status = list_apply(node,
                                                  9,
                                                  TKUI_LIST_VIEW_AUTOSIZE_HEADER_AND_CONTENT,
                                                  separator,
                                                  NULL,
                                                  NULL,
                                                  NULL,
                                                  NULL);
                return 1;
            }
            node->state.list.header_mode = TKUI_SDL_LIST_HEADER_RESIZING;
            node->state.list.header_start_x = x;
            node->state.list.header_start_width = node->list->model.columns[separator].width;
            hit.header = 1;
            hit.column = separator;
        }
    }
    if (hit.header)
    {
        if (node->state.list.columns_reorderable &&
            node->state.list.header_mode != TKUI_SDL_LIST_HEADER_RESIZING)
        {
            int position;
            node->state.list.header_mode = TKUI_SDL_LIST_HEADER_PENDING;
            node->state.list.header_start_x = x;
            for (position = 0; position < node->list->model.column_count; ++position)
            {
                if (node->list->model.columns[position].order == hit.column)
                {
                    node->state.list.header_start_position = position;
                    node->state.list.header_target_position = position;
                    break;
                }
            }
        }
        node->state.list.pressed_header = hit.column;
        node->state.pressed = 1;
        window->input.captured = node->state.id;
        window->input.native_capture =
            tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
        return 1;
    }
    if (event->modifiers & TKUI_SDL_MOD_CONTROL)
    {
        flags |= 1;
    }
    if (event->modifiers & TKUI_SDL_MOD_SHIFT)
    {
        flags |= 2;
    }
    if (hit.row >= 0)
    {
        if (event->clicks < 2 &&
            !(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT)) &&
            node->state.app->data_drag.source_id == node->state.id &&
            node->state.app->data_drag.payload && node->state.app->data_drag.payload->count > 1)
        {
            /* The ordinary DOWN moves the current, keeping all the portable packets until UP/start. */
            flags = 1;
        }
        column.order = hit.column;
        window->input_status = list_apply(
            node, event->clicks >= 2 ? 20 : 19, hit.row, flags, NULL, NULL, &column, NULL);
    }
    else if (flags == 4)
    {
        /* The empty area removes current and checks only without Ctrl/Shift. */
        window->input_status = list_apply(node, 10, -1, 0, NULL, NULL, NULL, NULL);
    }
    return 1;
}

/**
 * @brief Applies general line navigation, scroll and undo header gesture by Escape.
 * @param node Live list under router lifetime/SDK guard, not NULL.
 * @param event The borrowed event KEY_DOWN, not NULL.
 * @param window Live window router, not NULL; gets the status of the input operation.
 * @return 1 for processed command, 0 for the rest; CHANGE/ACTIVATE can delete the node.
 */
int tkui_sdl_app_list_key(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    int index = node->state.list.current, count = list_count(node);
    int control = !!(event->modifiers & TKUI_SDL_MOD_CONTROL);
    int shift = !!(event->modifiers & TKUI_SDL_MOD_SHIFT);
    int flags = control | (shift << 1), page;
    tkui_list_layout layout;
    uint32_t key = event->key;
    if (key == TKUI_SDL_KEY_F2 && node->state.kind == TKUI_LIST_VIEW && node->state.list.editable &&
        index >= 0)
    {
        window->input_status =
            tkui_sdl_app_list_edit_begin(node, index, node->state.list.focus_column);
        return 1;
    }
    if (key == TKUI_SDL_KEY_ENTER || key == TKUI_SDL_KEY_ESCAPE || key == ' ' ||
        key == TKUI_SDL_KEY_LEFT || key == TKUI_SDL_KEY_RIGHT || key == TKUI_SDL_KEY_UP ||
        key == TKUI_SDL_KEY_DOWN || key == TKUI_SDL_KEY_HOME || key == TKUI_SDL_KEY_END ||
        key == TKUI_SDL_KEY_PAGE_UP || key == TKUI_SDL_KEY_PAGE_DOWN ||
        (control && (key == 'a' || key == 'A')))
    {
        tkui_core_prefix_search_reset(&node->list->search);
    }
    if (key == TKUI_SDL_KEY_ESCAPE && node->state.list.header_mode)
    {
        node->state.list.header_mode = 0;
        node->state.list.pressed_header = node->state.list.pressed = -1;
        node->state.pressed = 0;
        if (window->input.captured == node->state.id)
        {
            window->input.captured = 0;
            if (window->input.native_capture)
            {
                tkui_sdl_window_capture_pointer(window->native, 0);
                window->input.native_capture = 0;
            }
        }
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        return 1;
    }
    if (key == TKUI_SDL_KEY_ENTER)
    {
        if (index < 0)
        {
            return 0;
        }
        tkui_sdl_app_value_event(node, TKUI_ACTIVATE, index);
        return 1;
    }
    if ((key == 'a' || key == 'A') && control)
    {
        if (count && (node->state.list.selection_mode == TKUI_LIST_VIEW_EXTENDED_SELECTION ||
                      node->state.list.selection_mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION))
        {
            window->input_status = list_apply(node, 14, 0, 0, NULL, NULL, NULL, NULL);
        }
        return 1;
    }
    if (key == ' ')
    {
        if (index >= 0)
        {
            if (control || node->state.list.selection_mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION)
            {
                flags |= 4;
            }
            window->input_status = list_apply(node, 17, index, flags, NULL, NULL, NULL, NULL);
        }
        return 1;
    }
    if (key != TKUI_SDL_KEY_LEFT && key != TKUI_SDL_KEY_RIGHT && key != TKUI_SDL_KEY_UP &&
        key != TKUI_SDL_KEY_DOWN && key != TKUI_SDL_KEY_HOME && key != TKUI_SDL_KEY_END &&
        key != TKUI_SDL_KEY_PAGE_UP && key != TKUI_SDL_KEY_PAGE_DOWN)
    {
        return 0;
    }
    tkui_sdl_list_view_metrics(node->list->view, &layout);
    if ((key == TKUI_SDL_KEY_LEFT || key == TKUI_SDL_KEY_RIGHT) && !control)
    {
        int width = layout.body.right - layout.body.left;
        int maximum = layout.total_width > width ? layout.total_width - width : 0;
        int64_t position = node->state.list.left;
        int step = tkui_sdl_app_px(window, 16);
        position += key == TKUI_SDL_KEY_LEFT ? -step : step;
        position = position < 0 ? 0 : (position > maximum ? maximum : position);
        window->input_status = list_apply(node, 18, (int)position, 0, NULL, NULL, NULL, NULL);
        return 1;
    }
    if (!count)
    {
        return 1;
    }
    page = (layout.body.bottom - layout.body.top) / layout.row_height;
    if (page < 1)
    {
        page = 1;
    }
    tkui_row_navigation command;
    switch (key)
    {
        case TKUI_SDL_KEY_LEFT:
            /* Ctrl+Left starts from the first line, keeping the special previous list rule. */
            index = index < 0 ? 0 : index;
            command = TKUI_ROW_UP;
            break;
        case TKUI_SDL_KEY_UP:
            command = TKUI_ROW_UP;
            break;
        case TKUI_SDL_KEY_RIGHT:
        case TKUI_SDL_KEY_DOWN:
            command = TKUI_ROW_DOWN;
            break;
        case TKUI_SDL_KEY_HOME:
            command = TKUI_ROW_HOME;
            break;
        case TKUI_SDL_KEY_END:
            command = TKUI_ROW_END;
            break;
        case TKUI_SDL_KEY_PAGE_UP:
            command = TKUI_ROW_PAGE_UP;
            break;
        case TKUI_SDL_KEY_PAGE_DOWN:
            command = TKUI_ROW_PAGE_DOWN;
            break;
        default:
            return 0;
    }
    index = tkui_core_row_navigate(count, index, page, command);
    window->input_status = list_apply(node, 17, index, flags, NULL, NULL, NULL, NULL);
    return 1;
}
#endif

/**
 * @brief Inserts a string that matches the current index and the selected strings.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index Position limited by 0..count.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; failure preserves the previous frame and model.
 */
tkui_status tkui_list_view_insert_item_utf8(tkui_widget *widget,
                                            int index,
                                            const char *text,
                                            void *data)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text || !tkui_utf8_validate(text))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 0, index, 0, text, data, NULL, NULL);
}

/**
 * @brief Adds a row to the end of the list.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error without changing the previous model.
 */
tkui_status tkui_list_view_add_item_utf8(tkui_widget *widget, const char *text, void *data)
{
    return tkui_list_view_insert_item_utf8(widget, INT_MAX, text, data);
}

/**
 * @brief Changes the text of an existing cell with atomic drawing preparation.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param column Existing column; 0 is available without headers.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @return OK or error; the selection is saved, CHANGE is not delivered.
 */
tkui_status tkui_list_view_set_item_text_utf8(tkui_widget *widget,
                                              int index,
                                              int column,
                                              const char *text)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text || !tkui_utf8_validate(text) ||
        !tkui_core_list_model_cell(list_model(widget), index, column))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 1, index, column, text, NULL, NULL, NULL);
}

/**
 * @brief Reads the number of rows without allocating memory.
 * @param widget Live ListView/ListBox UI thread or NULL.
 * @return Number of rows, 0 in case of error; status available in the app.
 */
int tkui_list_view_count(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? list_count(widget) : 0;
}

/**
 * @brief Reads UTF-8 cell without temporary copy.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param column Existing column; 0 is always available.
 * @param buffer Output either NULL for size request; small buffer is not changed.
 * @param capacity Capacity in bytes with a terminating NUL.
 * @return Required bytes with zero or 0 on error.
 */
size_t tkui_list_view_get_item_text_utf8(
    const tkui_widget *widget, int index, int column, char *buffer, size_t capacity)
{
    const char *text;
    size_t required;
    if (list_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.list.source_active)
    {
        char *copy;
        if (index < 0 || index >= list_count(widget) || column < 0 ||
            (column && column >= list_model(widget)->column_count))
        {
            tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
            return 0;
        }
        if (tkui_sdl_app_list_source_text((tkui_widget *)widget, index, column, &copy) != TKUI_OK)
        {
            return 0;
        }
        required = strlen(copy) + 1;
        if (buffer && capacity >= required)
        {
            memcpy(buffer, copy, required);
        }
        tkui_free(copy);
        return required;
    }
#endif
    text = tkui_core_list_model_cell(list_model(widget), index, column);
    if (!text)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return 0;
    }
    required = strlen(text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, text, required);
    }
    return required;
}

/**
 * @brief Converts the classic string to UTF-8 before the transaction model.
 * @param widget Live list of UI thread, not NULL.
 * @param operation 0=insert, 1=set text.
 * @param index Insert position or existing index.
 * @param column Replacement column; ignored when inserting.
 * @param text Strict wchar_t string, not NULL; not held.
 * @param data Borrowing data is insert or NULL.
 * @return OK or error; no resources of the source model are changed on failure.
 */
static tkui_status list_wide_apply(
    tkui_widget *widget, int operation, int index, int column, const wchar_t *text, void *data)
{
    tkui_status status = list_check(widget);
    size_t required;
    char *copy;
    if (status != TKUI_OK)
    {
        return status;
    }
    required = tkui_wide_to_utf8(text, NULL, 0);
    if (!required)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    copy = (char *)tkui_alloc(required);
    if (!copy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    tkui_wide_to_utf8(text, copy, required);
    status = operation == 0 ? tkui_list_view_insert_item_utf8(widget, index, copy, data)
                            : tkui_list_view_set_item_text_utf8(widget, index, column, copy);
    tkui_free(copy);
    return status;
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index Position limited by 0..count.
 * @param text The strict wchar_t string to be copied, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_view_insert_item(tkui_widget *widget,
                                       int index,
                                       const wchar_t *text,
                                       void *data)
{
    return list_wide_apply(widget, 0, index, 0, text, data);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param text The strict wchar_t string to be copied, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_view_add_item(tkui_widget *widget, const wchar_t *text, void *data)
{
    return list_wide_apply(widget, 0, INT_MAX, 0, text, data);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param column Column; 0 is available without headers.
 * @param text The strict wchar_t string to be copied, not NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_view_set_item_text(tkui_widget *widget,
                                         int index,
                                         int column,
                                         const wchar_t *text)
{
    return list_wide_apply(widget, 1, index, column, text, NULL);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index Position limited by 0..count.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_box_insert_item_utf8(tkui_widget *widget,
                                           int index,
                                           const char *text,
                                           void *data)
{
    return tkui_list_view_insert_item_utf8(widget, index, text, data);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_box_add_item_utf8(tkui_widget *widget, const char *text, void *data)
{
    return tkui_list_view_add_item_utf8(widget, text, data);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_box_set_item_text_utf8(tkui_widget *widget, int index, const char *text)
{
    return tkui_list_view_set_item_text_utf8(widget, index, 0, text);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index Position limited by 0..count.
 * @param text The strict wchar_t string to be copied, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_box_insert_item(tkui_widget *widget,
                                      int index,
                                      const wchar_t *text,
                                      void *data)
{
    return tkui_list_view_insert_item(widget, index, text, data);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param text The strict wchar_t string to be copied, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_box_add_item(tkui_widget *widget, const wchar_t *text, void *data)
{
    return tkui_list_view_add_item(widget, text, data);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param text The strict wchar_t string to be copied, not NULL.
 * @return OK or error; the previous model is retained on failure.
 */
tkui_status tkui_list_box_set_item_text(tkui_widget *widget, int index, const wchar_t *text)
{
    return tkui_list_view_set_item_text(widget, index, 0, text);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @return Number of rows, 0 if error.
 */
int tkui_list_box_count(const tkui_widget *widget)
{
    return tkui_list_view_count(widget);
}

/**
 * @brief Performs a list operation through a single model and SDL transaction.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param buffer Output either NULL; the small buffer is not changed.
 * @param capacity Capacity in bytes with zero.
 * @return Required capacity with zero, 0 if error.
 */
size_t tkui_list_box_get_item_text_utf8(const tkui_widget *widget,
                                        int index,
                                        char *buffer,
                                        size_t capacity)
{
    return tkui_list_view_get_item_text_utf8(widget, index, 0, buffer, capacity);
}

/**
 * @brief Reads the classic cell directly from the single UTF-8 model.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param column Column; 0 is available without headers.
 * @param buffer Output wchar_t or NULL; small buffer is not changed.
 * @param capacity Capacity in wchar_t with zero.
 * @return Required capacity with zero or 0 in case of error.
 */
size_t tkui_list_view_get_item_text(
    const tkui_widget *widget, int index, int column, wchar_t *buffer, size_t capacity)
{
#ifdef TACTIK_SDL_APP_TEXT
    if (list_check(widget) != TKUI_OK)
    {
        return 0;
    }
    if (widget->state.list.source_active)
    {
        char *copy;
        size_t required;
        if (index < 0 || index >= list_count(widget) || column < 0 ||
            (column && column >= list_model(widget)->column_count))
        {
            tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
            return 0;
        }
        if (tkui_sdl_app_list_source_text((tkui_widget *)widget, index, column, &copy) != TKUI_OK)
        {
            return 0;
        }
        required = tkui_utf8_to_wide(copy, buffer, capacity);
        tkui_free(copy);
        return required;
    }
#endif
    if (!tkui_list_view_get_item_text_utf8(widget, index, column, NULL, 0))
    {
        return 0;
    }
    return tkui_utf8_to_wide(
        tkui_core_list_model_cell(list_model(widget), index, column), buffer, capacity);
}

/**
 * @brief Reads the classic ListBox caption through the general model.
 * @param widget Live list of UI thread, not NULL.
 * @param index The existing string index.
 * @param buffer Output wchar_t or NULL; small buffer is not changed.
 * @param capacity Capacity in wchar_t with zero.
 * @return Required capacity with zero or 0 in case of error.
 */
size_t tkui_list_box_get_item_text(const tkui_widget *widget,
                                   int index,
                                   wchar_t *buffer,
                                   size_t capacity)
{
    return tkui_list_view_get_item_text(widget, index, 0, buffer, capacity);
}

/**
 * @brief Returns the borrowed data of an existing row.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @return Borrowed pointer or NULL in case of empty data/error; status stored in app.
 */
void *tkui_list_view_get_item_data(const tkui_widget *widget, int index)
{
    if (list_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    if (index < 0 || index >= list_count(widget))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.list.source_active)
    {
        return tkui_sdl_app_list_source_data((tkui_widget *)widget, index);
    }
#endif
    return list_model(widget)->rows[index].data;
}

/**
 * @brief Changes the borrowed data without CHANGE and rejects the user sort.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @param data Borrowed pointer or NULL; ownership is not passed.
 * @return OK or error; no allocations, no change during sorting.
 */
tkui_status tkui_list_view_set_item_data(tkui_widget *widget, int index, void *data)
{
    tkui_list_model *model;
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    model = list_model(widget);
    if (index < 0 || index >= model->count || widget->state.list.sorting ||
        widget->state.list.source_busy || widget->state.list.edit_busy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    /* The same data can point to a user-modified object. */
    if (widget->list->compare)
    {
        widget->state.list.sort_column = -1;
        widget->state.list.sort_order = TKUI_LIST_VIEW_SORT_NONE;
        list_sort_redraw(widget);
    }
#endif
    if (model->rows[index].data != data)
    {
        model->rows[index].data = data;
        if (!++model->revision)
        {
            model->revision = 1;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Reads ListBox data through the common model.
 * @param widget Live list of UI thread, not NULL.
 * @param index The existing string index.
 * @return Borrowing data or NULL in case of empty data/error.
 */
void *tkui_list_box_get_item_data(const tkui_widget *widget, int index)
{
    return tkui_list_view_get_item_data(widget, index);
}

/**
 * @brief Replaces ListBox data through the common model.
 * @param widget Live list of UI thread, not NULL.
 * @param index The existing string index.
 * @param data Borrowed pointer or NULL.
 * @return OK or error; no allocations and no CHANGE.
 */
tkui_status tkui_list_box_set_item_data(tkui_widget *widget, int index, void *data)
{
    return tkui_list_view_set_item_data(widget, index, data);
}

/**
 * @brief Delete a string with the saved selection policy applied.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index The existing string index.
 * @return OK or error; if the image is not prepared, the model/selection is saved.
 */
tkui_status tkui_list_view_remove_item(tkui_widget *widget, int index)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < 0 || index >= list_count(widget))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 2, index, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Clears rows and selections, preserving headers and list settings.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @return OK or error; the previous drawing and model are saved on failure.
 */
tkui_status tkui_list_view_clear(tkui_widget *widget)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return list_apply(widget, 3, 0, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Removes a ListBox row through a single list transaction.
 * @param widget Live list of UI thread, not NULL.
 * @param index The existing string index.
 * @return OK or error; CHANGE is delivered after successful publication.
 */
tkui_status tkui_list_box_remove_item(tkui_widget *widget, int index)
{
    return tkui_list_view_remove_item(widget, index);
}

/**
 * @brief Clears ListBox rows through a single list transaction.
 * @param widget Live list of UI thread, not NULL.
 * @return OK or error; the borrowed row data is not released.
 */
tkui_status tkui_list_box_clear(tkui_widget *widget)
{
    return tkui_list_view_clear(widget);
}

/**
 * @brief Checks the owner of the general selection property after deletion.
 * @param widget Borrowed handle or NULL.
 * @return OK or thread/lifetime/type error; lists and tree are allowed.
 */
static tkui_status removal_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(widget->state.app,
                                 widget->state.kind == TKUI_LIST_VIEW ||
                                         widget->state.kind == TKUI_LIST_BOX ||
                                         widget->state.kind == TKUI_TREE_VIEW
                                     ? TKUI_OK
                                     : TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Preserves the selection rule after the current row/node is deleted without allocations.
 * @param widget Live ListView/ListBox/TreeView UI thread, not NULL.
 * @param mode DEFAULT, CLEAR or NEXT; applies to the next deletion.
 * @return OK or error; during callbacks the model configuration is not changed.
 */
tkui_status tkui_set_selection_after_remove(tkui_widget *widget, tkui_selection_after_remove mode)
{
    tkui_status status = removal_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode < TKUI_SELECTION_AFTER_REMOVE_DEFAULT || mode > TKUI_SELECTION_AFTER_REMOVE_NEXT ||
        ((widget->state.kind == TKUI_LIST_VIEW || widget->state.kind == TKUI_LIST_BOX) &&
         (widget->state.list.sorting || widget->state.list.source_busy ||
          widget->state.list.edit_busy)))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.selection_after_remove = mode;
    return TKUI_OK;
}

/**
 * @brief Reads the general rule of choice after deletion without allocations.
 * @param widget Live ListView/ListBox/TreeView UI thread, not NULL.
 * @return Saved mode or DEFAULT in case of error; reason available in app.
 */
tkui_selection_after_remove tkui_get_selection_after_remove(const tkui_widget *widget)
{
    return removal_check(widget) == TKUI_OK ? widget->state.selection_after_remove
                                            : TKUI_SELECTION_AFTER_REMOVE_DEFAULT;
}

/**
 * @brief Checks ListView and optional column index.
 * @param widget Borrowed handle or NULL.
 * @param column Column index or -1 for operation on the whole view.
 * @return OK or error without reading invalid resource.
 */
static tkui_status column_check(const tkui_widget *widget, int column)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_LIST_VIEW || column < -1 ||
        column >= list_model(widget)->column_count)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return TKUI_OK;
}

/**
 * @brief Adds independent header and physical geometry through a list transaction.
 * @param widget Live ListView UI thread, not NULL.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param width The width in DIP from 1 to 16000.
 * @param alignment LEFT/CENTER/RIGHT.
 * @return OK or error; rows, selection and sorting are preserved.
 */
tkui_status tkui_list_view_add_column_utf8(tkui_widget *widget,
                                           const char *text,
                                           int width,
                                           tkui_text_align alignment)
{
    tkui_core_list_column definition = { 0 };
    tkui_status status = column_check(widget, -1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text || !tkui_utf8_validate(text) || width < 1 || width > 16000 ||
        alignment < TKUI_TEXT_LEFT || alignment > TKUI_TEXT_RIGHT)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    /* The description borrows the const text; the transaction only reads it and creates a copy of its own. */
    definition.text = (char *)text;
    definition.width = width;
    definition.alignment = alignment;
    return list_apply(widget, 4, 0, 0, NULL, NULL, &definition, NULL);
}

/**
 * @brief Reads the number of headers regardless of the display mode.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @return Number of columns or 0 if error.
 */
int tkui_list_view_column_count(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? list_model(widget)->column_count : 0;
}

/**
 * @brief Reads UTF-8 header without memory allocation.
 * @param widget Live ListView UI thread, not NULL.
 * @param column An existing column from zero.
 * @param buffer Output either NULL; the small buffer is not changed.
 * @param capacity Capacity in bytes with zero.
 * @return Required capacity with zero or 0 in case of error.
 */
size_t tkui_list_view_get_column_text_utf8(const tkui_widget *widget,
                                           int column,
                                           char *buffer,
                                           size_t capacity)
{
    const char *text;
    size_t required;
    if (column < 0 || column_check(widget, column) != TKUI_OK)
    {
        if (column < 0 && list_check(widget) == TKUI_OK)
        {
            tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
        return 0;
    }
    text = list_model(widget)->columns[column].text;
    required = strlen(text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, text, required);
    }
    return required;
}

/**
 * @brief Replaces the heading without changing the width/alignment.
 * @param widget Live ListView UI thread, not NULL.
 * @param column An existing column from zero.
 * @param text The copyable string is strict UTF-8, not NULL; header alias is allowed.
 * @return OK or error with saving the model and images.
 */
tkui_status tkui_list_view_set_column_text_utf8(tkui_widget *widget, int column, const char *text)
{
    tkui_core_list_column definition;
    tkui_status status = column_check(widget, column);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (column < 0 || !text || !tkui_utf8_validate(text))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    definition = list_model(widget)->columns[column];
    definition.text = (char *)text;
    return list_apply(widget, 5, 0, column, NULL, NULL, &definition, NULL);
}

/**
 * @brief Converts the classic header to the common UTF-8 transaction.
 * @param widget Live ListView UI thread, not NULL.
 * @param column -1 adds a column, otherwise overwrites the existing header.
 * @param text A strict wchar_t string, not NULL.
 * @param width New column width 1..16000 DIP; replacement ignores.
 * @param alignment Align new column; replace ignores.
 * @return OK or error without changing the source model.
 */
static tkui_status column_wide(
    tkui_widget *widget, int column, const wchar_t *text, int width, tkui_text_align alignment)
{
    tkui_status status = column_check(widget, column);
    size_t required;
    char *copy;
    if (status != TKUI_OK)
    {
        return status;
    }
    required = tkui_wide_to_utf8(text, NULL, 0);
    if (!required)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    copy = (char *)tkui_alloc(required);
    if (!copy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    tkui_wide_to_utf8(text, copy, required);
    status = column == -1 ? tkui_list_view_add_column_utf8(widget, copy, width, alignment)
                          : tkui_list_view_set_column_text_utf8(widget, column, copy);
    tkui_free(copy);
    return status;
}

/**
 * @brief Adds a classic header through a common UTF-8 path.
 * @param widget Live ListView UI thread, not NULL.
 * @param text A strict wchar_t string, not NULL.
 * @param width Width 1..16000 DIP.
 * @param alignment LEFT/CENTER/RIGHT.
 * @return OK or error without changing the original frame.
 */
tkui_status tkui_list_view_add_column(tkui_widget *widget,
                                      const wchar_t *text,
                                      int width,
                                      tkui_text_align alignment)
{
    return column_wide(widget, -1, text, width, alignment);
}

/**
 * @brief Replaces the classic header with a common UTF-8 path.
 * @param widget Live ListView UI thread, not NULL.
 * @param column An existing column from zero.
 * @param text A strict wchar_t string, not NULL.
 * @return OK or error without changing the lines and selection.
 */
tkui_status tkui_list_view_set_column_text(tkui_widget *widget, int column, const wchar_t *text)
{
    if (column < 0)
    {
        tkui_status status = list_check(widget);
        return status == TKUI_OK ? tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT)
                                 : status;
    }
    return column_wide(widget, column, text, 0, TKUI_TEXT_LEFT);
}

/**
 * @brief Reads the classic header directly from the UTF-8 model.
 * @param widget Live ListView UI thread, not NULL.
 * @param column An existing column from zero.
 * @param buffer Output wchar_t or NULL; small buffer is not changed.
 * @param capacity Capacity in wchar_t with zero.
 * @return Required capacity with zero or 0 in case of error.
 */
size_t tkui_list_view_get_column_text(const tkui_widget *widget,
                                      int column,
                                      wchar_t *buffer,
                                      size_t capacity)
{
    if (!tkui_list_view_get_column_text_utf8(widget, column, NULL, 0))
    {
        return 0;
    }
    return tkui_utf8_to_wide(list_model(widget)->columns[column].text, buffer, capacity);
}

/**
 * @brief Switches plain/tab-like drawing, keeping column data.
 * @param widget Live ListView UI thread, not NULL.
 * @param view LIST or DETAILS.
 * @return OK or error; if failed, mode and frame are saved, sorting prevents change.
 */
tkui_status tkui_list_view_set_view(tkui_widget *widget, tkui_list_view_mode view)
{
    tkui_status status = column_check(widget, -1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.list.sorting || widget->state.list.source_busy ||
        (view != TKUI_LIST_VIEW_LIST && view != TKUI_LIST_VIEW_DETAILS))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.list.view == view)
    {
        return TKUI_OK;
    }
    return list_apply(widget, 6, (int)view, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Reads the current ListView view.
 * @param widget Live ListView UI thread, not NULL.
 * @return LIST/DETAILS or LIST if error.
 */
tkui_list_view_mode tkui_list_view_get_view(const tkui_widget *widget)
{
    return column_check(widget, -1) == TKUI_OK ? widget->state.list.view : TKUI_LIST_VIEW_LIST;
}

/**
 * @brief Reads the width of the created column regardless of the display mode.
 * @param widget Live ListView UI thread, not NULL; ownership is not passed.
 * @param column The index of the created column from zero.
 * @return The width in DIP or 0 for argument, stream or lifetime errors.
 */
int tkui_list_view_get_column_width(const tkui_widget *widget, int column)
{
    tkui_status status = column_check(widget, column);
    if (status != TKUI_OK)
    {
        return 0;
    }
    if (column < 0)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return 0;
    }
    return list_model(widget)->columns[column].width;
}

/**
 * @brief Atomically changes the column width and discards obsolete pointer targets.
 * @param widget Live ListView UI thread, not NULL; ownership is not passed.
 * @param column The index of the created column from zero.
 * @param width DIP width from 1 to 16000 inclusive.
 * @return OK or error; failure saves the model, selection and finished frame.
 */
tkui_status tkui_list_view_set_column_width(tkui_widget *widget, int column, int width)
{
    tkui_core_list_column definition;
    tkui_status status = column_check(widget, column);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (column < 0 || width < 1 || width > 16000)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    definition = list_model(widget)->columns[column];
    definition.width = width;
    /* The text is borrowed from the previous model prior to the publication of the independent candidate. */
    return list_apply(widget, 5, 0, column, NULL, NULL, &definition, NULL);
}

/**
 * @brief Reads the general alignment of the header and column cells.
 * @param widget Live ListView UI thread, not NULL; ownership is not passed.
 * @param column The index of the created column from zero.
 * @return LEFT/CENTER/RIGHT or LEFT on argument, stream, or lifetime error.
 */
tkui_text_align tkui_list_view_get_column_alignment(const tkui_widget *widget, int column)
{
    tkui_status status = column_check(widget, column);
    if (status != TKUI_OK)
    {
        return TKUI_TEXT_LEFT;
    }
    if (column < 0)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return TKUI_TEXT_LEFT;
    }
    return list_model(widget)->columns[column].alignment;
}

/**
 * @brief Atomically changes the alignment of the header and cells without a CHANGE event.
 * @param widget Live ListView UI thread, not NULL; ownership is not passed.
 * @param column The index of the created column from zero.
 * @param alignment LEFT/CENTER/RIGHT; other values are not allowed.
 * @return OK or error; failure saves the model, selection and finished frame.
 */
tkui_status tkui_list_view_set_column_alignment(tkui_widget *widget,
                                                int column,
                                                tkui_text_align alignment)
{
    tkui_core_list_column definition;
    tkui_status status = column_check(widget, column);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (column < 0 || alignment < TKUI_TEXT_LEFT || alignment > TKUI_TEXT_RIGHT)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    definition = list_model(widget)->columns[column];
    definition.alignment = alignment;
    return list_apply(widget, 5, 0, column, NULL, NULL, &definition, NULL);
}

/**
 * @brief Atomically rearranges columns without changing the logical cell indices.
 * @param widget Live ListView UI thread, not NULL.
 * @param order Full reposition of indexes; NULL is allowed only with count=0.
 * @param count The exact number of columns created.
 * @return OK or error; incorrect repositioning/failure of resources keeps the previous frame.
 */
tkui_status tkui_list_view_set_column_order(tkui_widget *widget, const int *order, int count)
{
    tkui_status status = column_check(widget, -1);
    int position, earlier;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (count != list_model(widget)->column_count || (count && !order))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (position = 0; position < count; ++position)
    {
        if (order[position] < 0 || order[position] >= count)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
        for (earlier = 0; earlier < position; ++earlier)
        {
            if (order[position] == order[earlier])
            {
                return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
            }
        }
    }
    return list_apply(widget, 7, count, 0, NULL, NULL, NULL, order);
}

/**
 * @brief Copy the visual order without allocating memory.
 * @param widget Live ListView UI thread, not NULL.
 * @param order Output count indexes; NULL is allowed for count=0, error does not change the array.
 * @param count The exact number of columns created.
 * @return OK or argument/stream/lifetime error.
 */
tkui_status tkui_list_view_get_column_order(const tkui_widget *widget, int *order, int count)
{
    tkui_status status = column_check(widget, -1);
    int position;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (count != list_model(widget)->column_count || (count && !order))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (position = 0; position < count; ++position)
    {
        order[position] = list_model(widget)->columns[position].order;
    }
    return TKUI_OK;
}

/**
 * @brief Reads the column logical index by visual position.
 * @param widget Live ListView UI thread, not NULL.
 * @param position Position left straight from zero.
 * @return Bool index or -1 on error; no allocations.
 */
int tkui_list_view_get_column_at(const tkui_widget *widget, int position)
{
    if (column_check(widget, position) != TKUI_OK)
    {
        return -1;
    }
    if (position < 0)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    return list_model(widget)->columns[position].order;
}

/**
 * @brief Finds the visual position of a logical column.
 * @param widget Live ListView UI thread, not NULL.
 * @param column The logical index of the created column from zero.
 * @return Position left to right or -1 on error; no allocations.
 */
int tkui_list_view_get_column_position(const tkui_widget *widget, int column)
{
    int position;
    if (column_check(widget, column) != TKUI_OK)
    {
        return -1;
    }
    if (column < 0)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    for (position = 0; position < list_model(widget)->column_count; ++position)
    {
        if (list_model(widget)->columns[position].order == column)
        {
            return position;
        }
    }
    return -1;
}

/**
 * @brief Removes headers and extra cells, while preserving the basic captions and selection.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @return OK or error saving model/image; sorting and focus column are reset.
 */
tkui_status tkui_list_view_clear_columns(tkui_widget *widget)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return list_apply(widget, 8, 0, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Atomically adjusts the column width to the full text of the current font.
 * @param widget Live ListView UI thread, not NULL.
 * @param column An existing logical column from zero.
 * @param mode HEADER, CONTENT or HEADER_AND_CONTENT; the header includes a reserve for the arrow.
 * @return OK or error; failure preserves width, model, and frame, CHANGE is not delivered.
 */
tkui_status tkui_list_view_autosize_column(tkui_widget *widget,
                                           int column,
                                           tkui_list_view_column_autosize mode)
{
    tkui_status status = column_check(widget, column);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (column < 0 || mode < TKUI_LIST_VIEW_AUTOSIZE_HEADER ||
        mode > TKUI_LIST_VIEW_AUTOSIZE_HEADER_AND_CONTENT)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 9, (int)mode, column, NULL, NULL, NULL, NULL);
}

/**
 * @brief Assigns the current line and displays it after a successful frame refresh.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index Existing string or -1 to deselect.
 * @return OK or error saving model/scroll; NO_SELECTION only changes current.
 */
tkui_status tkui_list_view_set_current_index(tkui_widget *widget, int index)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < -1 || index >= list_count(widget))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 10, index, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Changes the selection mode by applying general transition rules.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param mode SINGLE/EXTENDED/NO_SELECTION/MULTIPLE.
 * @return OK or error; CHANGE is delivered after publishing the changed selection.
 */
tkui_status tkui_list_view_set_selection_mode(tkui_widget *widget,
                                              tkui_list_view_selection_mode mode)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode < TKUI_LIST_VIEW_SINGLE_SELECTION || mode > TKUI_LIST_VIEW_MULTIPLE_SELECTION)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 11, (int)mode, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Programmatically changes the line marker according to the current selection mode.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index An existing row.
 * @param selected A non-zero value selects; NO_SELECTION forbids selection.
 * @return OK or error with saving model and frame; the selected current becomes visible.
 */
tkui_status tkui_list_view_set_item_selected(tkui_widget *widget, int index, int selected)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < 0 || index >= list_count(widget) ||
        (selected && widget->state.list.selection_mode == TKUI_LIST_VIEW_NO_SELECTION))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 12, index, selected != 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Displays the string without changing the selection and without CHANGE.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index Existing string, non-negative index.
 * @return OK or error; scroll is published only with the prepared snapshot.
 */
tkui_status tkui_list_view_ensure_visible(tkui_widget *widget, int index)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < 0 || index >= list_count(widget))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 13, index, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Reads the current string without allocating memory.
 * @param widget Live ListView/ListBox UI thread or NULL.
 * @return Current index, -1 if absent/error.
 */
int tkui_list_view_get_current_index(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? widget->state.list.current : -1;
}

/**
 * @brief Reads the string selection method.
 * @param widget Live ListView/ListBox UI thread or NULL.
 * @return Saved mode, SINGLE on error.
 */
tkui_list_view_selection_mode tkui_list_view_get_selection_mode(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? widget->state.list.selection_mode
                                         : TKUI_LIST_VIEW_SINGLE_SELECTION;
}

/**
 * @brief Checks the validity of a single row.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @param index An existing row.
 * @return 0/1; if error 0 and status in the app.
 */
int tkui_list_view_is_item_selected(const tkui_widget *widget, int index)
{
    if (list_check(widget) != TKUI_OK)
    {
        return 0;
    }
    if (index < 0 || index >= list_count(widget))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.list.source_active)
    {
        int position = tkui_core_list_source_lower_bound(
            widget->list->source_selected, widget->list->source_selected_count, index);
        return position >= 0 && position < widget->list->source_selected_count &&
               widget->list->source_selected[position].index == index;
    }
#endif
    return list_model(widget)->rows[index].selected != 0;
}

/**
 * @brief Counts selected rows, including marks outside the viewport.
 * @param widget A non-null, live ListView or ListBox on its UI thread.
 * @return Number of selected rows, or zero on error. Performs no allocations.
 */
int tkui_list_view_selected_count(const tkui_widget *widget)
{
    int count = tkui_list_view_get_selected_indices(widget, NULL, 0);
    return count >= 0 ? count : 0;
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @param index The string index or -1 to deselect.
 * @return OK or error with the previous state.
 */
tkui_status tkui_list_box_set_current_index(tkui_widget *widget, int index)
{
    return tkui_list_view_set_current_index(widget, index);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @param mode SINGLE/EXTENDED/NO_SELECTION/MULTIPLE.
 * @return OK or error with the previous state.
 */
tkui_status tkui_list_box_set_selection_mode(tkui_widget *widget,
                                             tkui_list_view_selection_mode mode)
{
    return tkui_list_view_set_selection_mode(widget, mode);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @param index An existing row.
 * @param selected Zero unchecks, non-zero value selects.
 * @return OK or error with the previous state.
 */
tkui_status tkui_list_box_set_item_selected(tkui_widget *widget, int index, int selected)
{
    return tkui_list_view_set_item_selected(widget, index, selected);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @param index An existing row.
 * @return OK or error with the previous state.
 */
tkui_status tkui_list_box_ensure_visible(tkui_widget *widget, int index)
{
    return tkui_list_view_ensure_visible(widget, index);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @return Index either -1 for absence/error.
 */
int tkui_list_box_get_current_index(const tkui_widget *widget)
{
    return tkui_list_view_get_current_index(widget);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @return Selection mode, SINGLE on error.
 */
tkui_list_view_selection_mode tkui_list_box_get_selection_mode(const tkui_widget *widget)
{
    return tkui_list_view_get_selection_mode(widget);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @param index An existing row.
 * @return The value of the property, 0 on error.
 */
int tkui_list_box_is_item_selected(const tkui_widget *widget, int index)
{
    return tkui_list_view_is_item_selected(widget, index);
}

/**
 * @brief Performs a ListBox selection operation through the ListView common path.
 * @param widget Live list of UI thread, not NULL.
 * @return The value of the property, 0 on error.
 */
int tkui_list_box_selected_count(const tkui_widget *widget)
{
    return tkui_list_view_selected_count(widget);
}

/**
 * @brief Selects all strings when multiple selection is allowed.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is retained.
 * @return OK or error; SINGLE/NO_SELECTION does not change anything, sorting forbids the call.
 */
tkui_status tkui_list_view_select_all(tkui_widget *widget)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.list.sorting || widget->state.list.source_busy ||
        widget->state.list.edit_busy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (!list_count(widget) ||
        (widget->state.list.selection_mode != TKUI_LIST_VIEW_EXTENDED_SELECTION &&
         widget->state.list.selection_mode != TKUI_LIST_VIEW_MULTIPLE_SELECTION))
    {
        return TKUI_OK;
    }
    return list_apply(widget, 14, 0, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Unchecks all checkboxes, keeping the current line, anchor, and scrollbar.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is retained.
 * @return OK or error without model/frame change; changed set returns one CHANGE.
 */
tkui_status tkui_list_view_clear_selection(tkui_widget *widget)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return list_apply(widget, 15, 0, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Copies selected row indices in ascending order without allocating.
 * @param widget Borrowed ListView or ListBox on its UI thread. Must be non-NULL.
 * @param indices Caller-owned output array. May be NULL when capacity is zero.
 * @param capacity Number of writable indices, or zero to query the count.
 * @return Total selected rows even when the array is too small, or -1 on error.
 */
int tkui_list_view_get_selected_indices(const tkui_widget *widget, int *indices, int capacity)
{
    int row, count = 0;
    if (list_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (capacity < 0 || (!indices && capacity))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.list.source_active)
    {
        for (row = 0; row < widget->list->source_selected_count && row < capacity; ++row)
        {
            indices[row] = widget->list->source_selected[row].index;
        }
        return widget->list->source_selected_count;
    }
#endif
    if (widget->state.list.selection_mode == TKUI_LIST_VIEW_NO_SELECTION)
    {
        return 0;
    }
    if (widget->state.list.selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION)
    {
        /* Clearing the selection can leave keyboard focus on an unmarked row. */
        int current = widget->state.list.current;
        if (current < 0 || !list_model(widget)->rows[current].selected)
        {
            return 0;
        }
        if (capacity)
        {
            indices[0] = current;
        }
        return 1;
    }
    for (row = 0; row < list_count(widget); ++row)
    {
        if (list_model(widget)->rows[row].selected)
        {
            if (count < capacity)
            {
                indices[count] = row;
            }
            ++count;
        }
    }
    return count;
}

/**
 * @brief Sets the row height and rearranges geometry and text atomically.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is retained.
 * @param height Height 0..256 DIP; zero selects height by font and theme.
 * @return OK or error with preserving the previous height/frame; CHANGE is not created.
 */
tkui_status tkui_list_view_set_row_height(tkui_widget *widget, int height)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (height < 0 || height > 256)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 16, height, 0, NULL, NULL, NULL, NULL);
}

/**
 * @brief Reads the given line height, regardless of the actual DPI.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is retained.
 * @return DIP height, 0 when auto-selection or error.
 */
int tkui_list_view_get_row_height(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? widget->state.list.row_height : 0;
}

/**
 * @brief Specifies the height of ListBox rows through the list's common path.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is retained.
 * @param height Height 0..256 DIP; zero enables automatic selection.
 * @return OK or error without changing the previous frame and height.
 */
tkui_status tkui_list_box_set_row_height(tkui_widget *widget, int height)
{
    return tkui_list_view_set_row_height(widget, height);
}

/**
 * @brief Reads the given height of ListBox rows through the common path of the list.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is retained.
 * @return DIP height, 0 when auto-selection or error.
 */
int tkui_list_box_get_row_height(const tkui_widget *widget)
{
    return tkui_list_view_get_row_height(widget);
}

/**
 * @brief Looks for an exact match in its own model or via an external source callback.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is not passed.
 * @param column Zero for the main caption or index of the additional column created.
 * @param text Strict UTF-8 with zero, not NULL; borrowed only until return.
 * @return First row index or -1; no match keeps OK, error is app status.
 */
int tkui_list_view_find_text_utf8(const tkui_widget *widget, int column, const char *text)
{
    int index;
    if (list_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (!text || !tkui_utf8_validate(text) || column < 0 ||
        (column && column >= list_model(widget)->column_count))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    if (widget->state.list.source_active)
    {
#ifdef TACTIK_SDL_APP_TEXT
        tkui_sdl_app_list_source_find_text((tkui_widget *)widget, column, text, 0, 0, &index);
        return index;
#else
        return -1;
#endif
    }
    for (index = 0; index < list_count(widget); ++index)
    {
        /* Strict UTF-8 allows byte equality without normalization and case change. */
        const char *cell = tkui_core_list_model_cell(list_model(widget), index, column);
        if (!strcmp(cell, text))
        {
            return index;
        }
    }
    return -1;
}

/**
 * @brief Converts the classic string to a general exact UTF-8 search.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is not passed.
 * @param column Zero for the main caption or index of the additional column created.
 * @param text Strict wchar_t string with zero, not NULL; borrowed until return.
 * @return First index is either -1; conversion/memory error is available through app status.
 */
int tkui_list_view_find_text(const tkui_widget *widget, int column, const wchar_t *text)
{
    size_t required;
    char *copy;
    int found;
    if (list_check(widget) != TKUI_OK)
    {
        return -1;
    }
    required = tkui_wide_to_utf8(text, NULL, 0);
    if (!required || column < 0 || (column && column >= list_model(widget)->column_count))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    copy = (char *)tkui_alloc(required);
    if (!copy)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        return -1;
    }
    tkui_wide_to_utf8(text, copy, required);
    found = tkui_list_view_find_text_utf8(widget, column, copy);
    tkui_free(copy);
    return found;
}

/**
 * @brief Looks for the first primary ListBox caption through the common UTF-8 path.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is not passed.
 * @param text A strict UTF-8 string with zero, not NULL; borrowed until return.
 * @return First index either -1; no match saves OK, error is app status.
 */
int tkui_list_box_find_text_utf8(const tkui_widget *widget, const char *text)
{
    return tkui_list_view_find_text_utf8(widget, 0, text);
}

/**
 * @brief Looks for the first classic ListBox caption through the common conversion path.
 * @param widget Live ListView/ListBox UI thread, not NULL; ownership is not passed.
 * @param text Strict wchar_t string with zero, not NULL; borrowed until return.
 * @return First index is either -1; argument/memory error is available through app status.
 */
int tkui_list_box_find_text(const tkui_widget *widget, const wchar_t *text)
{
    return tkui_list_view_find_text(widget, 0, text);
}

/**
 * @brief Sorts its rows or calls an external sort, publishing a finished snapshot.
 * @param widget Borrowing ListView/ListBox from current thread, not NULL.
 * @param column A logical column; zero is available without headers.
 * @param order ASCENDING or DESCENDING.
 * @return OK or error; late failure of external source requires refresh or revert by owner.
 */
tkui_status tkui_list_view_sort(tkui_widget *widget, int column, tkui_list_view_sort_order order)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (column < 0 || (column && column >= list_model(widget)->column_count) ||
        (order != TKUI_LIST_VIEW_SORT_ASCENDING && order != TKUI_LIST_VIEW_SORT_DESCENDING))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return list_apply(widget, 22, (int)order, column, NULL, NULL, NULL, NULL);
}

/**
 * @brief Assigns a callback comparison, replacing the previous sorting information.
 * @param widget Borrowing ListView/ListBox from current thread, not NULL.
 * @param compare Callback or NULL for standard Unicode comparison.
 * @param context Borrowing data before callback replacement; when compare=NULL also NULL.
 * @return OK or error; no allocations, no configuration allowed during sorting.
 */
tkui_status tkui_list_view_set_sort_compare(tkui_widget *widget,
                                            tkui_list_view_compare_fn compare,
                                            void *context)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.list.sorting || widget->state.list.source_busy ||
        widget->state.list.edit_busy || (!compare && context))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    widget->list->compare = compare;
    widget->list->compare_context = context;
#endif
    widget->state.list.sort_column = -1;
    widget->state.list.sort_order = TKUI_LIST_VIEW_SORT_NONE;
#ifdef TACTIK_SDL_APP_TEXT
    list_sort_redraw(widget);
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the last sorted column.
 * @param widget Borrowed ListView/ListBox of current thread or NULL.
 * @return Logical column or -1 without sorting/on error.
 */
int tkui_list_view_get_sort_column(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? widget->state.list.sort_column : -1;
}

/**
 * @brief Reads the direction of the last sorting.
 * @param widget Borrowed ListView/ListBox of current thread or NULL.
 * @return Direction or NONE without sorting/in case of error.
 */
tkui_list_view_sort_order tkui_list_view_get_sort_order(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? widget->state.list.sort_order : TKUI_LIST_VIEW_SORT_NONE;
}

/**
 * @brief Allows sorting by releasing the cursor on the clicked heading.
 * @param widget Borrowing ListView/ListBox from current thread, not NULL.
 * @param enabled A non-zero value allows sorting; zero preserves the current order.
 * @return OK or error; change during callback comparison is forbidden.
 */
tkui_status tkui_list_view_set_sortable(tkui_widget *widget, int enabled)
{
    tkui_status status = list_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.list.sorting || widget->state.list.source_busy ||
        widget->state.list.edit_busy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.list.sortable = !!enabled;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the header sorting permission.
 * @param widget Borrowed ListView/ListBox of current thread or NULL.
 * @return 1 for permission; 0 for denial or error.
 */
int tkui_list_view_is_sortable(const tkui_widget *widget)
{
    return list_check(widget) == TKUI_OK ? widget->state.list.sortable : 0;
}

/**
 * @brief Changes the resolution of the header gesture and undoes the previous grab.
 * @param widget The borrowed ListView of the current thread is not NULL.
 * @param enabled A non-zero value allows the gesture, a zero one forbids it.
 * @param reorder A non-zero value selects reposition, zero selects width change.
 * @return OK or error; the sorting callback cannot change the configuration.
 */
static tkui_status list_header_option(tkui_widget *widget, int enabled, int reorder)
{
    tkui_status status = column_check(widget, -1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.list.sorting || widget->state.list.source_busy ||
        widget->state.list.edit_busy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(widget->state.app);
        if (reorder)
        {
            widget->state.list.columns_reorderable = !!enabled;
        }
        else
        {
            widget->state.list.columns_resizable = !!enabled;
        }
        widget->state.list.header_mode = 0;
        widget->state.list.pressed_header = widget->state.list.pressed = -1;
        widget->state.pressed = 0;
        if (window->input.captured == widget->state.id)
        {
            window->input.captured = 0;
            if (window->input.native_capture)
            {
                tkui_sdl_window_capture_pointer(window->native, 0);
                window->input.native_capture = 0;
            }
        }
        tkui_sdl_app_list_motion(widget, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
        status = tkui_sdl_app_refresh_cursor(window);
        tkui_sdl_app_sdk_leave(widget->state.app, guard);
    }
#else
    (void)enabled;
    (void)reorder;
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Reads the resolution of mouse width change.
 * @param widget Borrowed ListView of current thread or NULL.
 * @return 1 for permission; 0 for denial or error.
 */
int tkui_list_view_is_columns_resizable(const tkui_widget *widget)
{
    return column_check(widget, -1) == TKUI_OK ? widget->state.list.columns_resizable : 0;
}

/**
 * @brief Allows mouse width change and cancels the current header gesture.
 * @param widget The borrowed ListView of the current thread is not NULL.
 * @param enabled A non-zero value allows resize, zero forbids.
 * @return OK or check error; the sort callback cannot change the configuration.
 */
tkui_status tkui_list_view_set_columns_resizable(tkui_widget *widget, int enabled)
{
    return list_header_option(widget, enabled, 0);
}

/**
 * @brief Enables mouse repositioning and cancels the current header gesture.
 * @param widget The borrowed ListView of the current thread is not NULL.
 * @param enabled A non-zero value allows repositioning, a zero one prohibits.
 * @return OK or check error; the sort callback cannot change the configuration.
 */
tkui_status tkui_list_view_set_columns_reorderable(tkui_widget *widget, int enabled)
{
    return list_header_option(widget, enabled, 1);
}

/**
 * @brief Reads the mouse column repositioning permission.
 * @param widget Borrowed ListView of current thread or NULL.
 * @return 1 if resolution, otherwise 0 including error.
 */
int tkui_list_view_is_columns_reorderable(const tkui_widget *widget)
{
    return column_check(widget, -1) == TKUI_OK ? widget->state.list.columns_reorderable : 0;
}
