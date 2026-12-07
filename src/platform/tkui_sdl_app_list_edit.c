/** @file tkui_sdl_app_list_edit.c @brief Inline editor SDL ListView on common EditLine. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_events.h>
#include <string.h>
#include "../core/tkui_unicode_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#endif

/**
 * @brief Checks the flow, appearance, and modifiability of a table session.
 * @param node Borrowed ListView or NULL.
 * @param mutation A non-zero value prohibits access from the callback session/source.
 * @return OK or error; without text backend returns UNSUPPORTED.
 */
static tkui_status edit_check(const tkui_widget *node, int mutation)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (node->state.kind != TKUI_LIST_VIEW ||
        (mutation &&
         (node->state.list.edit_busy || node->state.list.source_busy || node->state.list.sorting)))
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(node->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Creates a custom string for a session or event before the user is called.
 * @param text Borrowing strict UTF-8, not NULL; copied with zero.
 * @return The owner string for tkui_free or NULL if memory is out.
 */
static char *edit_copy(const char *text)
{
    size_t bytes = strlen(text) + 1;
    char *copy = (char *)tkui_alloc(bytes);
    if (copy)
    {
        memcpy(copy, text, bytes);
    }
    return copy;
}

/**
 * @brief Passes a stable snapshot of the cell to a classic or UTF-8 callback.
 * @param node A live held ListView, not NULL.
 * @param type STARTING, VALIDATING or FINISHED.
 * @param text Independent UTF-8 before returning callback, not NULL.
 * @param cancelled The initial cancellation attribute is FINISHED, zero for the remaining events.
 * @param cancel Mandatory output of the final cancel, not NULL.
 * @param prepared Optional ready wchar_t snapshot of the same text before return.
 * @return OK or MEMORY; callback can close the window but not release the holding tree.
 */
static tkui_status edit_emit(tkui_widget *node,
                             tkui_event_type type,
                             const char *text,
                             int cancelled,
                             int *cancel,
                             const wchar_t *prepared)
{
    tkui_app *app = node->state.app;
    tkui_binding *binding = node->state.binding;
    tkui_sdl_app_sdk_guard guard, released = { 0, 0 };
    wchar_t *wide = NULL;
    *cancel = cancelled;
    if (!binding)
    {
        return TKUI_OK;
    }
    if (binding->handler && !prepared)
    {
        size_t count = tkui_sdl_app_wide_range(text, 0, strlen(text), NULL);
        wide = (wchar_t *)tkui_alloc(count * sizeof(*wide));
        if (!wide)
        {
            return TKUI_ERROR_MEMORY;
        }
        tkui_sdl_app_wide_range(text, 0, strlen(text), wide);
    }
    guard = tkui_sdl_app_sdk_enter(app);
    tkui_sdl_app_sdk_leave(app, released);
    if (binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = type;
        event.source = node;
        event.value = event.column = node->state.list.edit_column;
        event.index = node->state.list.edit_index;
        event.item_id = node->list->edit_id;
        event.text = text;
        event.cancel = cancelled;
        tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
        *cancel = event.cancel;
    }
    else if (binding->handler)
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = node;
        event.value = event.column = node->state.list.edit_column;
        event.index = node->state.list.edit_index;
        event.item_id = node->list->edit_id;
        event.text = prepared ? prepared : wide;
        event.cancel = cancelled;
        tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
        *cancel = event.cancel;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    tkui_free(wide);
    return TKUI_OK;
}

/**
 * @brief Checks the existence of the source record and the saved external source ID.
 * @param node A held ListView with session coordinates filled, not NULL.
 * @return OK or ARGUMENT/source error; callbacks cannot nested change the session.
 */
static tkui_status edit_record(tkui_widget *node)
{
    int count = node->state.list.source_active ? node->list->source_count : node->list->model.count;
    int column = node->state.list.edit_column;
    if (node->state.dead || node->state.list.edit_index < 0 ||
        node->state.list.edit_index >= count || column < 0 ||
        (column && (node->state.list.view != TKUI_LIST_VIEW_DETAILS ||
                    column >= node->list->model.column_count)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (node->state.list.source_active)
    {
        tkui_app *app = node->state.app;
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
        tkui_list_view_item_id id;
        int actual;
        ++node->state.list.source_busy;
        tkui_sdl_app_sdk_leave(app, released);
        actual = node->list->source_is_wide
                     ? node->list->source_wide.get_count(node->list->source_wide.context)
                     : node->list->source.get_count(node->list->source.context);
        tkui_sdl_app_sdk_leave(app, guard);
        --node->state.list.source_busy;
        if (node->state.dead || actual != count)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        id = tkui_list_view_get_item_id(node, node->state.list.edit_index);
        if (!id || node->state.dead || (node->list->edit_id && node->list->edit_id != id))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        node->list->edit_id = id;
    }
    return TKUI_OK;
}

/**
 * @brief Hides the editor until FINISHED and releases the source snapshot after callback.
 * @param node A held ListView with edit_busy, not NULL.
 * @param text Borrowing independent text of successful write; NULL selects the source snapshot.
 * @param cancelled A non-zero value indicates cancellation.
 * @param prepared Optional ready wchar_t snapshot text, saved until return.
 * @return OK or snapshot/event/input error; session terminates without model change.
 */
static tkui_status edit_end(tkui_widget *node,
                            const char *text,
                            int cancelled,
                            const wchar_t *prepared)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_widget *editor = node->list->edit_control;
    char *original = node->list->edit_original;
    tkui_status status;
    int cancel;
    node->state.list.edit_active = node->state.list.edit_starting = 0;
    ++node->state.list.edit_generation;
    node->list->edit_original = NULL;
    if (editor)
    {
        editor->state.visible = editor->state.layout_placed = 0;
        editor->state.edit.pending = 0;
        if (window->input.focused == editor->state.id)
        {
            /* An already hidden editor does not re-confirm itself from FOCUS_LOST. */
            tkui_widget_id focus =
                node->state.layout_placed && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                        tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)
                    ? node->state.id
                    : 0;
            tkui_sdl_input_focus(&window->input, focus);
        }
    }
    status = edit_emit(
        node, TKUI_CELL_EDIT_FINISHED, text ? text : original, cancelled, &cancel, prepared);
    tkui_free(original);
    if (!window->state.dead)
    {
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    return status;
}

/**
 * @brief Checks for re-entry and cancels the editor before mutation of the table.
 * @param node Live list under dispatch guard, not NULL; ListBox allowed.
 * @return OK or error; when closed from FINISHED returns ARGUMENT.
 */
tkui_status tkui_sdl_app_list_edit_before_change(tkui_widget *node)
{
    tkui_status status = TKUI_OK;
    if (node->state.list.edit_busy)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (node->state.list.edit_active)
    {
        ++node->state.list.edit_busy;
        status = edit_end(node, NULL, 1, NULL);
        --node->state.list.edit_busy;
    }
    return node->state.dead ? TKUI_ERROR_ARGUMENT : status;
}

/**
 * @brief Places an overlay on the visible cell of the prepared image with the ancestors cut.
 * @param node Live list under SDK/dispatch guard, not NULL.
 * @return OK; the invisible field is excluded from the input and canceled on the next sync.
 */
tkui_status tkui_sdl_app_list_edit_place(tkui_widget *node)
{
    tkui_sdl_app_list *list = node->list;
    tkui_pixel_rect cell;
    tkui_widget *editor = list->edit_control;
    if (!node->state.list.edit_active || !editor)
    {
        return TKUI_OK;
    }
    if (tkui_sdl_list_view_rect(list->pending ? list->pending : list->view,
                                node->state.list.edit_index,
                                node->state.list.edit_column,
                                TKUI_LIST_VIEW_HIT_CELL,
                                &cell) != TKUI_OK ||
        cell.width <= 0 || cell.height <= 0)
    {
        editor->state.layout_placed = 0;
        return TKUI_OK;
    }
    editor->state.layout_bounds.left = node->state.layout_bounds.left + cell.x;
    editor->state.layout_bounds.top = node->state.layout_bounds.top + cell.y;
    editor->state.layout_bounds.right = editor->state.layout_bounds.left + cell.width;
    editor->state.layout_bounds.bottom = editor->state.layout_bounds.top + cell.height;
    editor->state.layout_placed = node->state.layout_placed && editor->state.visible;
    return TKUI_OK;
}
#endif

/**
 * @brief Allows editing of cells, cancelling the active session when prohibited.
 * @param node Live ListView UI thread, not NULL.
 * @param enabled A non-zero value allows input, a zero value forbids input.
 * @return OK or argument/re-entry/backend/callback error.
 */
tkui_status tkui_list_view_set_editable(tkui_widget *node, int enabled)
{
    tkui_status status = edit_check(node, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_sdl_app_dispatch_begin(app);
        if (!enabled)
        {
            status = tkui_sdl_app_list_edit_before_change(node);
        }
        if (status == TKUI_OK)
        {
            node->state.list.editable = !!enabled;
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)enabled;
    return status;
#endif
}

/**
 * @brief Reads permission to edit table cells.
 * @param node Live ListView UI thread or NULL.
 * @return 1 if allowed input, otherwise 0 with application error if wrong handle.
 */
int tkui_list_view_is_editable(const tkui_widget *node)
{
    return edit_check(node, 0) == TKUI_OK && node->state.list.editable;
}

/**
 * @brief Opens the common EditLine on top of the cell after STARTING and length check.
 * @param node Live available visible ListView UI thread, not NULL.
 * @param index Index of existing string from zero.
 * @param column Visible logical column, zero for LIST mode.
 * @return OK or error; STARTING.cancel returns VALIDATION, the source cell is not changed.
 */
tkui_status tkui_list_view_begin_edit(tkui_widget *node, int index, int column)
{
    tkui_status status = edit_check(node, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        tkui_widget *editor;
        char *text = NULL;
        size_t units = 0;
        int cancel = 0;
        unsigned generation;
        if (!node->state.list.editable || node->state.list.edit_active ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) ||
            window->state.update_depth ||
            (node->state.list.source_active && !node->list->edit_writer &&
             !node->list->edit_writer_utf8))
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        tkui_sdl_app_dispatch_begin(app);
        node->state.list.edit_index = index;
        node->state.list.edit_column = column;
        node->list->edit_id = 0;
        ++node->state.list.edit_busy;
        node->state.list.edit_starting = 1;
        generation = ++node->state.list.edit_generation;
        status = edit_record(node);
        if (status == TKUI_OK)
        {
            if (node->state.list.source_active)
            {
                status = tkui_sdl_app_list_source_text(node, index, column, &text);
            }
            else
            {
                text = edit_copy(tkui_core_list_model_cell(&node->list->model, index, column));
                status = text ? TKUI_OK : TKUI_ERROR_MEMORY;
            }
        }
        if (status == TKUI_OK)
        {
            size_t offset = 0, bytes = strlen(text);
            while (offset < bytes)
            {
                uint32_t scalar;
                size_t length = tkui_utf8_decode_scalar(
                    (const unsigned char *)text + offset, bytes - offset, &scalar);
                units += scalar > 0xffff ? 2 : 1;
                offset += length;
            }
            if (units > 32767)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
        }
        if (status == TKUI_OK)
        {
            status = edit_emit(node, TKUI_CELL_EDIT_STARTING, text, 0, &cancel, NULL);
            if (status == TKUI_OK && cancel)
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
        if (status == TKUI_OK &&
            (node->state.dead || generation != node->state.list.edit_generation ||
             !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
             !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        editor = node->list->edit_control;
        if (status == TKUI_OK)
        {
            status = edit_record(node);
        }
        if (status == TKUI_OK && editor && units > tkui_edit_model_maximum(editor->edit->model))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            if (!editor)
            {
                editor = tkui_edit_line_utf8(node, text);
                node->list->edit_control = editor;
                status = editor ? TKUI_OK : app->state.last_status;
                if (!editor && status == TKUI_OK)
                {
                    /* A missing editor is never considered a successful creation. */
                    status = TKUI_ERROR_MEMORY;
                }
            }
            else
            {
                status = tkui_set_text_utf8(editor, text);
            }
        }
        if (status == TKUI_OK)
        {
            /* Reveal preserves the prohibition of mutations from source callbacks. */
            status = tkui_sdl_app_list_edit_reveal(node, index);
        }
        if (status == TKUI_OK && !node->state.dead &&
            tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
            tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
        {
            node->list->edit_original = text;
            text = NULL;
            node->state.list.edit_active = 1;
            editor->state.visible = 1;
            status = tkui_set_style(editor, &node->state.style);
            editor->state.text_align = column < node->list->model.column_count
                                           ? node->list->model.columns[column].alignment
                                           : node->state.text_align;
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_layout_window(window);
            }
            if (status == TKUI_OK)
            {
                tkui_edit_model_clear_history(editor->edit->model);
                tkui_edit_model_modified(editor->edit->model, 0);
                editor->state.edit.pending = 0;
                status = tkui_edit_line_select_all(editor);
            }
            if (status == TKUI_OK)
            {
                tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
                status = tkui_sdl_input_focus(&window->input, editor->state.id) == TKUI_SDL_OK
                             ? TKUI_OK
                             : TKUI_ERROR_PLATFORM;
                tkui_sdl_app_sdk_leave(app, guard);
            }
            if (status == TKUI_OK && node->state.dead)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
            if (status != TKUI_OK)
            {
                node->state.list.edit_active = 0;
                editor->state.visible = editor->state.layout_placed = 0;
                tkui_free(node->list->edit_original);
                node->list->edit_original = NULL;
            }
        }
        else if (status == TKUI_OK)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        tkui_free(text);
        node->state.list.edit_starting = 0;
        --node->state.list.edit_busy;
        if (!window->state.dead)
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)index;
    (void)column;
    return status;
#endif
}

/**
 * @brief Undoes the current revision and reports the source text without writing to the model.
 * @param node Live ListView UI thread, not NULL; no session allowed.
 * @return OK or re-entry/memory/callback error; session closes until FINISHED.
 */
tkui_status tkui_list_view_cancel_edit(tkui_widget *node)
{
    tkui_status status = edit_check(node, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_sdl_app_dispatch_begin(app);
        status = tkui_sdl_app_list_edit_before_change(node);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return status;
#endif
}

/**
 * @brief Returns the current cell or -1 without an active session.
 * @param node Live ListView UI thread or NULL.
 * @param index Optional string output; NULL skips the record.
 * @param column Optional output of the logical column; NULL skips the record.
 * @return 1 when session is active, otherwise 0; ownership does not change.
 */
int tkui_list_view_get_edit_cell(const tkui_widget *node, int *index, int *column)
{
    if (edit_check(node, 0) != TKUI_OK)
    {
        return 0;
    }
    if (index)
    {
        *index = node->state.list.edit_active ? node->state.list.edit_index : -1;
    }
    if (column)
    {
        *column = node->state.list.edit_active ? node->state.list.edit_column : -1;
    }
    return node->state.list.edit_active;
}

/**
 * @brief Returns a reusable EditLine for setting validation/text.
 * @param node Live ListView UI thread or NULL.
 * @return Borrowed EditLine after first creation, including hidden; otherwise NULL.
 */
tkui_widget *tkui_list_view_get_edit_control(const tkui_widget *node)
{
    if (edit_check(node, 0) != TKUI_OK)
    {
        return NULL;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return node->list->edit_control;
#else
    return NULL;
#endif
}

/**
 * @brief Assigns one of the borrowed handlers to the external record, canceling the previous session.
 * @param node Live ListView UI thread, not NULL.
 * @param classic Classic callback or NULL.
 * @param utf8 UTF-8 callback or NULL; not specified with classic.
 * @param context Borrowed callback context, NULL is allowed; without callback, NULL is required.
 * @return OK or error; editor cancels before function is replaced, context is not released.
 */
static tkui_status edit_writer_set(tkui_widget *node,
                                   tkui_list_view_write_text_fn classic,
                                   tkui_list_view_write_text_fn_utf8 utf8,
                                   void *context)
{
    tkui_status status = edit_check(node, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!classic && !utf8 && context)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_sdl_app_dispatch_begin(app);
        status = tkui_sdl_app_list_edit_before_change(node);
        if (status == TKUI_OK)
        {
            node->list->edit_writer = classic;
            node->list->edit_writer_utf8 = utf8;
            node->list->edit_context = context;
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return status;
#endif
}

/**
 * @brief Assigns classic to the external record handler by the stable ID.
 * @param node Live ListView UI thread, not NULL.
 * @param writer Borrowed callback or NULL to disable external editing.
 * @param context Borrowed context, NULL is allowed; without writer, NULL is required.
 * @return OK or error; active entry is cancelled, context does not belong to the library.
 */
tkui_status tkui_list_view_set_edit_writer(tkui_widget *node,
                                           tkui_list_view_write_text_fn writer,
                                           void *context)
{
    return edit_writer_set(node, writer, NULL, context);
}

/**
 * @brief Assigns the UTF-8 external record handler without the intermediate classic adapter.
 * @param node Live ListView UI thread, not NULL.
 * @param writer Borrowed callback or NULL.
 * @param context Borrowed context, NULL is allowed; without writer, NULL is required.
 * @return OK or error; context is not released by the library.
 */
tkui_status tkui_list_view_set_edit_writer_utf8(tkui_widget *node,
                                                tkui_list_view_write_text_fn_utf8 writer,
                                                void *context)
{
    return edit_writer_set(node, NULL, writer, context);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Prepares snapshots of the new value before writing the external model without late allocations.
 * @param node Live external ListView under dispatch/edit_busy guard, not NULL.
 * @param text Independent UTF-8 snapshot of the proposed value, not NULL.
 * @param wide An independent classic snapshot of the same value, not NULL.
 * @return OK or error; writer is called only after all resources have been successfully prepared.
 */
static tkui_status edit_write_source(tkui_widget *node, const char *text, const wchar_t *wide)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    uint64_t revision = tkui_edit_model_revision(node->list->edit_control->edit->model);
    tkui_status status;
    node->list->edit_override = text;
    status = tkui_sdl_app_text_stage(window, &app->state.effective_theme, app->state.high_contrast);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_text_layout(window);
    }
    node->list->edit_override = NULL;
    if (status == TKUI_OK && !node->state.dead)
    {
        tkui_sdl_app_sdk_leave(app, released);
        status = edit_record(node);
        tkui_sdl_app_sdk_enter(app);
        if (status == TKUI_OK &&
            revision != tkui_edit_model_revision(node->list->edit_control->edit->model))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
    }
    if (status == TKUI_OK && !node->state.dead)
    {
        ++node->state.list.source_busy;
        tkui_sdl_app_sdk_leave(app, released);
        status = node->list->edit_writer_utf8
                     ? node->list->edit_writer_utf8(node->list->edit_id,
                                                    node->state.list.edit_column,
                                                    text,
                                                    node->list->edit_context)
                     : node->list->edit_writer(node->list->edit_id,
                                               node->state.list.edit_column,
                                               wide,
                                               node->list->edit_context);
        tkui_sdl_app_sdk_enter(app);
        --node->state.list.source_busy;
        if (status < TKUI_OK || status > TKUI_ERROR_UNSUPPORTED || node->state.dead)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
    }
    if (node->state.dead)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    tkui_sdl_app_text_finish(window, status == TKUI_OK);
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}
#endif

/**
 * @brief Confirms the value after validation of the field and cell, then closes the overlay.
 * @param node Live ListView UI thread with active session, not NULL.
 * @return OK or error; rejected check and OOM save the source cell and input.
 */
tkui_status tkui_list_view_commit_edit(tkui_widget *node)
{
    tkui_status status = edit_check(node, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_widget *editor = node->list->edit_control;
        char *text;
        wchar_t *wide = NULL;
        unsigned generation;
        uint64_t revision;
        int cancel = 0, preedit_start, preedit_length;
        const char *preedit;
        if (!node->state.list.edit_active || !editor ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, editor) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, editor, NULL, NULL))
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        preedit = tkui_sdl_edit_preedit(
            tkui_sdl_edit_control_editor(editor->edit->control), &preedit_start, &preedit_length);
        if (*preedit)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_VALIDATION);
        }
        tkui_sdl_app_dispatch_begin(app);
        ++node->state.list.edit_busy;
        generation = node->state.list.edit_generation;
        revision = tkui_edit_model_revision(editor->edit->model);
        text = edit_copy(tkui_edit_model_text(editor->edit->model));
        status = text ? TKUI_OK : TKUI_ERROR_MEMORY;
        if (status == TKUI_OK)
        {
            size_t count = tkui_sdl_app_wide_range(text, 0, strlen(text), NULL);
            /* FINISHED should not require memory after a written statement. */
            wide = (wchar_t *)tkui_alloc(count * sizeof(*wide));
            if (!wide)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                tkui_sdl_app_wide_range(text, 0, strlen(text), wide);
            }
        }
        if (status == TKUI_OK)
        {
            status = edit_record(node);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_edit_validate(editor);
        }
        if (status == TKUI_OK && !node->state.dead)
        {
            status = edit_emit(node, TKUI_CELL_VALIDATING, text, 0, &cancel, wide);
            if (status == TKUI_OK && cancel)
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
        if (status == TKUI_OK && (node->state.dead || editor->state.dead ||
                                  generation != node->state.list.edit_generation ||
                                  revision != tkui_edit_model_revision(editor->edit->model) ||
                                  !tkui_core_tree_enabled(&tkui_sdl_app_tree, editor) ||
                                  !tkui_core_tree_visible(&tkui_sdl_app_tree, editor, NULL, NULL)))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            status = edit_record(node);
        }
        if (status == TKUI_OK &&
            (editor->state.dead || revision != tkui_edit_model_revision(editor->edit->model)))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
            status = tkui_sdl_edit_control_focus(editor->edit->control, 0);
            if (status == TKUI_OK)
            {
                editor->edit->focused = 0;
            }
            tkui_sdl_app_sdk_leave(app, guard);
        }
        if (status == TKUI_OK)
        {
            status = node->state.list.source_active ? edit_write_source(node, text, wide)
                                                    : tkui_sdl_app_list_edit_write(node, text);
        }
        if (status == TKUI_OK && !node->state.dead)
        {
            status = edit_end(node, text, 0, wide);
        }
        tkui_free(wide);
        tkui_free(text);
        --node->state.list.edit_busy;
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return status;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Opens a session from the input with the external SDK guard saved.
 * @param node A live held ListView, not NULL.
 * @param index The string index from zero.
 * @param column A logical column from zero.
 * @return The result of begin_edit; callback can close the window under the external dispatch guard.
 */
tkui_status tkui_sdl_app_list_edit_begin(tkui_widget *node, int index, int column)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    tkui_status status;
    tkui_sdl_app_sdk_leave(app, released);
    status = tkui_list_view_begin_edit(node, index, column);
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

/**
 * @brief Removes SDK guard for confirm/cancel, keeping the router hold.
 * @param editor The EditLine child of the active ListView, not NULL.
 * @param cancel Non-zero value cancels, zero confirms.
 * @return OK or API error; external SDK guard is always restored.
 */
tkui_status tkui_sdl_app_list_edit_finish(tkui_widget *editor, int cancel)
{
    tkui_widget *node = editor->state.parent;
    tkui_app *app = editor->state.app;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    tkui_status status;
    tkui_sdl_app_sdk_leave(app, released);
    status = cancel ? tkui_list_view_cancel_edit(node) : tkui_list_view_commit_edit(node);
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}
#endif
