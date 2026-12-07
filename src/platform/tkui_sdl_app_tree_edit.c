/** @file tkui_sdl_app_tree_edit.c @brief Edit UTF-8 captions of SDL TreeView by common EditLine. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_events.h>
#include "../core/tkui_unicode_internal.h"
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_tree_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#endif

/**
 * @brief Tests the flow, tree life, and re-entry prohibition of session operations.
 * @param node Borrowed TreeView UI thread or NULL.
 * @param mutation A non-zero value prohibits modification of the session from its callbacks.
 * @return OK or error; no text backend UNSUPPORTED.
 */
static tkui_status edit_check(const tkui_widget *node, int mutation)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (node->state.kind != TKUI_TREE_VIEW || (mutation && node->state.tree_view.edit_busy))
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
 * @brief Copy the caption for a persistent session/event.
 * @param text Strict UTF-8 with zero, not NULL; is being copied.
 * @return The owner string for tkui_free or NULL at OOM.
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
 * @brief Passes an independent snapshot of the caption to a classic/UTF-8 event with a permanent ID.
 * @param node Live TreeView under lifetime guard, not NULL.
 * @param type TREE_EDIT_STARTING/TREE_VALIDATING/TREE_EDIT_FINISHED.
 * @param text Independent strict UTF-8 before return, not NULL.
 * @param cancelled Initial cancel for FINISHED; zero for other events.
 * @param cancel Mandatory output of the final cancel.
 * @param prepared Ready wchar_t snapshot of the same text or NULL for preparation.
 * @return OK or MEMORY; SDK guard is restored, callback can close the window.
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
        event.value = event.index = node->state.tree_view.edit_item;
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
        event.value = event.index = node->state.tree_view.edit_item;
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
 * @brief Tests the life of the source host, session, and editor after a callback.
 * @param node TreeView under lifetime guard, not NULL.
 * @param generation Generate a protected session.
 * @param revision Revision of EditLine text to callback.
 * @return 1 for a permanently available session, otherwise 0.
 */
static int edit_current(tkui_widget *node, unsigned generation, uint64_t revision)
{
    tkui_widget *editor = node->tree->edit_control;
    return !node->state.dead && editor && !editor->state.dead &&
           node->state.tree_view.edit_active &&
           generation == node->state.tree_view.edit_generation &&
           tkui_core_tree_model_item(&node->tree->model, node->state.tree_view.edit_item) &&
           revision == tkui_edit_model_revision(editor->edit->model) &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, editor) &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, editor, NULL, NULL);
}

/**
 * @brief Stops the input and hides the editor until optional FINISHED.
 * @param node TreeView is under lifetime guard, not NULL; the source caption belongs to tree.
 * @param text Independently validated UTF-8 or NULL for the source caption.
 * @param cancelled A non-zero value indicates cancellation.
 * @param notify A non-zero value allows FINISHED; zero cancels silently.
 * @param prepared A ready wchar_t snapshot text or NULL to prepare the event.
 * @return OK or SDK/snapshot error; failure to stop leaves the session open for retry.
 */
static tkui_status edit_end(
    tkui_widget *node, const char *text, int cancelled, int notify, const wchar_t *prepared)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_widget *editor = node->tree->edit_control;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
    tkui_status status = editor ? tkui_sdl_edit_control_focus(editor->edit->control, 0) : TKUI_OK;
    char *original;
    int cancel;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_sdk_leave(app, guard);
        return status;
    }
    original = node->tree->edit_original;
    node->tree->edit_original = NULL;
    node->state.tree_view.edit_active = node->state.tree_view.edit_starting = 0;
    ++node->state.tree_view.edit_generation;
    if (editor)
    {
        editor->state.visible = editor->state.layout_placed = 0;
        editor->state.edit.pending = 0;
        editor->edit->focused = 0;
        if (window->input.focused == editor->state.id)
        {
            tkui_widget_id focus =
                !node->state.dead && node->state.layout_placed &&
                        tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                        tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)
                    ? node->state.id
                    : 0;
            if (tkui_sdl_input_focus(&window->input, focus) != TKUI_SDL_OK)
            {
                status = TKUI_ERROR_PLATFORM;
            }
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (notify && !node->state.dead)
    {
        tkui_status emitted = edit_emit(
            node, TKUI_TREE_EDIT_FINISHED, text ? text : original, cancelled, &cancel, prepared);
        if (status == TKUI_OK)
        {
            status = emitted;
        }
    }
    tkui_free(original);
    if (!window->state.dead)
    {
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    return status;
}

/**
 * @brief Cancels the pre-mutation preparation/editing without preventing the user from changing the model.
 * @param node TreeView under lifetime guard, not NULL; SDK guard is preserved.
 * @param notify A non-zero value allows FINISHED.cancel=1, zero cancels silently.
 * @return OK or stop/event error; no model change.
 */
tkui_status tkui_sdl_app_tree_edit_cancel(tkui_widget *node, int notify)
{
    tkui_status status = TKUI_OK;
    if (node->state.tree_view.edit_starting)
    {
        node->state.tree_view.edit_starting = 0;
        ++node->state.tree_view.edit_generation;
    }
    if (node->state.tree_view.edit_active)
    {
        ++node->state.tree_view.edit_busy;
        status = edit_end(node, NULL, 1, notify, NULL);
        --node->state.tree_view.edit_busy;
    }
    return status;
}

/**
 * @brief Places EditLine above the prepared visible caption, excluding the arrow and check mark.
 * @param node TreeView under SDK/lifetime guard, not NULL.
 * @return OK; no visible caption removes layout_placed until next sync.
 */
tkui_status tkui_sdl_app_tree_edit_place(tkui_widget *node)
{
    tkui_widget *editor = node->tree->edit_control;
    tkui_core_rect text;
    if (!node->state.tree_view.edit_active || !editor)
    {
        return TKUI_OK;
    }
    if (tkui_sdl_tree_view_text_rect(node->tree->pending ? node->tree->pending : node->tree->view,
                                     node->state.tree_view.edit_item,
                                     &text) != TKUI_OK)
    {
        editor->state.layout_placed = 0;
        return TKUI_OK;
    }
    editor->state.layout_bounds = text;
    editor->state.layout_placed = node->state.layout_placed && editor->state.visible;
    return TKUI_OK;
}
#endif

/**
 * @brief Allows editing captions; prohibiting cancels the active editing with FINISHED.
 * @param node A non-null, live TreeView on its UI thread.
 * @param editable A non-zero value allows editing, a zero value forbids editing.
 * @return OK or error; re-entry into session operation is prohibited.
 */
tkui_status tkui_tree_view_set_editable(tkui_widget *node, int editable)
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
        node->state.tree_view.editable = !!editable;
        if (!editable)
        {
            status = tkui_sdl_app_tree_edit_cancel(node, 1);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)editable;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Reads the edit permission without changing the session.
 * @param node Live TreeView UI thread or NULL.
 * @return 0/1; error returns 0 with reason in last_status.
 */
int tkui_tree_view_is_editable(const tkui_widget *node)
{
    return edit_check(node, 0) == TKUI_OK ? node->state.tree_view.editable : 0;
}

/**
 * @brief Shows the caption in the EditLine after the ancestors are unfolded and STARTING is canceled.
 * @param node Live visible available TreeView UI thread, not NULL; editing must be allowed.
 * @param item_id Live persistent ID; caption no longer than 32767 UTF-16 units.
 * @return OK or error; veto gives VALIDATION, packet and re-entry - ARGUMENT.
 */
tkui_status tkui_tree_view_begin_edit(tkui_widget *node, int item_id)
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
        const tkui_core_tree_item *item;
        char *text = NULL;
        size_t offset, bytes, units = 0;
        unsigned generation = 0;
        int cancel = 0;
        if (!node->state.tree_view.editable || node->state.tree_view.edit_active ||
            node->state.tree_view.update_depth || window->state.update_depth ||
            !tkui_core_tree_model_item(&node->tree->model, item_id) ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        tkui_sdl_app_dispatch_begin(app);
        ++node->state.tree_view.edit_busy;
        /* Reveal can load/replace nodes: the source code is removed after callbacks. */
        status = tkui_tree_view_ensure_visible(node, item_id);
        item = tkui_core_tree_model_item(&node->tree->model, item_id);
        if (status == TKUI_OK && (!item || node->state.dead || node->state.tree_view.update_depth ||
                                  !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
                                  !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            text = edit_copy(item->text);
            status = text ? TKUI_OK : TKUI_ERROR_MEMORY;
        }
        if (status == TKUI_OK)
        {
            bytes = strlen(text);
            for (offset = 0; offset < bytes;)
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
            node->state.tree_view.edit_item = item_id;
            node->state.tree_view.edit_starting = 1;
            generation = ++node->state.tree_view.edit_generation;
            status = edit_emit(node, TKUI_TREE_EDIT_STARTING, text, 0, &cancel, NULL);
            if (status == TKUI_OK && cancel)
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
        if (status == TKUI_OK && (node->state.dead || !node->state.tree_view.edit_starting ||
                                  generation != node->state.tree_view.edit_generation ||
                                  !tkui_core_tree_model_item(&node->tree->model, item_id) ||
                                  !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
                                  !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        editor = node->tree->edit_control;
        if (status == TKUI_OK && editor && units > tkui_edit_model_maximum(editor->edit->model))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            if (!editor)
            {
                editor = tkui_edit_line_utf8(node, text);
                node->tree->edit_control = editor;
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
        if (status == TKUI_OK && !node->state.dead)
        {
            node->tree->edit_original = text;
            text = NULL;
            node->state.tree_view.edit_active = 1;
            node->state.tree_view.edit_starting = 0;
            editor->state.visible = 1;
            status = tkui_set_style(editor, &node->state.style);
            editor->state.text_align = node->state.text_align;
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_layout_window(window);
            }
            if (status == TKUI_OK && !editor->state.layout_placed)
            {
                status = TKUI_ERROR_ARGUMENT;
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
            if (status == TKUI_OK &&
                (node->state.dead || editor->state.dead || !node->state.tree_view.edit_active ||
                 generation != node->state.tree_view.edit_generation))
            {
                status = TKUI_ERROR_ARGUMENT;
            }
            if (status != TKUI_OK && node->state.tree_view.edit_active)
            {
                tkui_sdl_app_tree_edit_cancel(node, 0);
            }
        }
        tkui_free(text);
        node->state.tree_view.edit_starting = 0;
        --node->state.tree_view.edit_busy;
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)item_id;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Undoes the current edit with FINISHED.cancel=1, preserving the model caption.
 * @param node Live TreeView UI thread, not NULL; no session allowed.
 * @return OK or error; re-entry from session callbacks is prohibited.
 */
tkui_status tkui_tree_view_cancel_edit(tkui_widget *node)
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
        status = tkui_sdl_app_tree_edit_cancel(node, 1);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Reads the persistent ID of the active revision.
 * @param node Live TreeView UI thread or NULL.
 * @return ID either -1 without session or if last_status is wrong.
 */
int tkui_tree_view_get_edit_item(const tkui_widget *node)
{
    return edit_check(node, 0) == TKUI_OK && node->state.tree_view.edit_active
               ? node->state.tree_view.edit_item
               : -1;
}

/**
 * @brief Returns a reusable EditLine child for text setting and validation.
 * @param node Live TreeView UI thread or NULL.
 * @return Borrowing EditLine after first opening, including hidden; otherwise NULL.
 */
tkui_widget *tkui_tree_view_get_edit_control(const tkui_widget *node)
{
    if (edit_check(node, 0) != TKUI_OK)
    {
        return NULL;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return node->tree->edit_control;
#else
    return NULL;
#endif
}

/**
 * @brief Checks EditLine and TREE_VALIDATING, then publishes the new caption atomically.
 * @param node Live TreeView UI thread with active editor, not NULL.
 * @return OK or error; veto, preedit and OOM save the model and open the editor.
 */
tkui_status tkui_tree_view_commit_edit(tkui_widget *node)
{
    tkui_status status = edit_check(node, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_widget *editor = node->tree->edit_control;
        unsigned generation = node->state.tree_view.edit_generation;
        uint64_t revision;
        char *text;
        wchar_t *wide = NULL;
        int cancel = 0, start, length;
        const char *preedit;
        if (!node->state.tree_view.edit_active || !editor ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, editor) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, editor, NULL, NULL))
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        preedit = tkui_sdl_edit_preedit(
            tkui_sdl_edit_control_editor(editor->edit->control), &start, &length);
        if (*preedit)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_VALIDATION);
        }
        tkui_sdl_app_dispatch_begin(app);
        ++node->state.tree_view.edit_busy;
        revision = tkui_edit_model_revision(editor->edit->model);
        text = edit_copy(tkui_edit_model_text(editor->edit->model));
        status = text ? TKUI_OK : TKUI_ERROR_MEMORY;
        if (status == TKUI_OK)
        {
            size_t count = tkui_sdl_app_wide_range(text, 0, strlen(text), NULL);
            /* FINISHED after writing should no longer require memory allocation. */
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
            status = tkui_sdl_app_edit_validate(editor);
        }
        if (status == TKUI_OK && !edit_current(node, generation, revision))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            status = edit_emit(node, TKUI_TREE_VALIDATING, text, 0, &cancel, wide);
            if (status == TKUI_OK && cancel)
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
        if (status == TKUI_OK && !edit_current(node, generation, revision))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        if (status == TKUI_OK)
        {
            /* The relayout record should not re-enable an already stopped editor. */
            node->state.tree_view.edit_updating = 1;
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
            status = tkui_sdl_app_tree_edit_write(node, text);
        }
        if (status == TKUI_OK && !node->state.dead)
        {
            status = edit_end(node, text, 0, 1, wide);
        }
        tkui_free(wide);
        tkui_free(text);
        node->state.tree_view.edit_updating = 0;
        if (status != TKUI_OK && !node->state.dead && !editor->state.dead &&
            node->state.tree_view.edit_active &&
            generation == node->state.tree_view.edit_generation &&
            ((tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node))->input.focused ==
                editor->state.id &&
            !editor->edit->focused)
        {
            /* OOM recording does not leave a visible field without TEXT until the next frame. */
            tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
            if (tkui_sdl_edit_control_focus(editor->edit->control, 1) == TKUI_OK)
            {
                editor->edit->focused = 1;
            }
            tkui_sdl_app_sdk_leave(app, guard);
        }
        --node->state.tree_view.edit_busy;
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Completes inline input from the router with the preservation of its SDK guard.
 * @param editor Borrowed EditLine TreeView child under lifetime guard, not NULL.
 * @param cancel 0 confirms, 1 explicitly cancels, 2 silently cancels if access is lost.
 * @return The result is commit/cancel; the external SDK guard is restored.
 */
tkui_status tkui_sdl_app_tree_edit_finish(tkui_widget *editor, int cancel)
{
    tkui_widget *node = editor->state.parent;
    tkui_app *app = editor->state.app;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    tkui_status status;
    tkui_sdl_app_sdk_leave(app, released);
    status = cancel == 2 ? tkui_sdl_app_tree_edit_cancel(node, 0)
             : cancel    ? tkui_tree_view_cancel_edit(node)
                         : tkui_tree_view_commit_edit(node);
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}
#endif
