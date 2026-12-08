/** @file tkui_sdl_code_api.c @brief Public editor operations on the document and presentation. */
#include "tkui_sdl_code_editor.h"
#include <tactik/tkui_utf8.h>
#include <string.h>
#include <stdlib.h>
#include "../core/tkui_code_token_internal.h"

/**
 * @brief Checks the component's appearance and access from the current UI thread.
 * @param widget A non-null, live editor on its UI thread.
 * @return OK or error recorded in the application.
 */
static tkui_status code_check(tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status == TKUI_OK && !widget->code)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Gives access to read lines, selections, and revisions.
 * @param widget A non-null, live editor on its UI thread.
 * @return Borrowing document before component removal or NULL for incorrect type.
 */
const tkui_code_document *tkui_code_editor_document(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK ? widget->code->document : NULL;
}

/**
 * @brief Toggles the availability of text input without disabling preview and selection.
 * @param widget A non-null, live editor on its UI thread.
 * @param read_only A non-zero value disables user edits.
 * @return OK or stream/platform error; the flag changes after the input session is negotiated.
 */
tkui_status tkui_code_editor_set_read_only(tkui_widget *widget, int read_only)
{
    tkui_status status = code_check(widget);
    tkui_sdl_code_editor *code;
    tkui_window *window;
    int text_input;
    if (status != TKUI_OK)
    {
        return status;
    }
    code = widget->code;
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    read_only = read_only != 0;
    text_input = !read_only && widget->state.layout_placed &&
                 tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL) &&
                 tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) &&
                 window->input.keyboard_active && window->input.focused == widget->state.id;
    /* A common session only stops its own input, without affecting the other window editor. */
    status = tkui_sdl_edit_session_focus(code->session, text_input);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    if (read_only)
    {
        tkui_free(code->preedit);
        code->preedit = NULL;
    }
    code->read_only = read_only;
    code->caret_restart = 1;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Returns the current mode of user access to the text.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 if editing is prohibited, otherwise 0; incorrect access saves the application error.
 */
int tkui_code_editor_get_read_only(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK ? widget->code->read_only : 0;
}

/**
 * @brief Updates the mode, cart and notifies the application when the actual change.
 * @param widget Live editor UI thread in transaction, not NULL.
 * @param overwrite A non-zero value includes substitution.
 * @return Returns nothing; the event handler can remove the editor.
 */
void tkui_sdl_code_set_overwrite(tkui_widget *widget, int overwrite)
{
    tkui_sdl_code_editor *code = widget->code;
    overwrite = overwrite != 0;
    if (code->overwrite != overwrite)
    {
        code->overwrite = overwrite;
        code->caret_restart = 1;
        tkui_sdl_code_invalidate(widget);
        tkui_sdl_app_value_event(widget, TKUI_CODE_OVERWRITE_CHANGED, overwrite);
    }
}

/**
 * @brief Sets the substitution mode in the UI thread transaction.
 * @param widget Live editor, not NULL; ownership is not transferred.
 * @param overwrite A non-zero value includes substitution.
 * @return OK or an error in checking or handling the application event.
 */
tkui_status tkui_code_editor_set_overwrite(tkui_widget *widget, int overwrite)
{
    tkui_status status = code_check(widget);
    tkui_app *app;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    tkui_sdl_code_set_overwrite(widget, overwrite);
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}

/**
 * @brief Reads the editor replacement configuration.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 if substitution is enabled, otherwise 0; the error is stored in the application.
 */
int tkui_code_editor_get_overwrite(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK ? widget->code->overwrite : 0;
}

/**
 * @brief Apply the setting to the transaction that holds the editor.
 * @param widget Live editor under the protection of the calling code, not NULL.
 * @param moves_focus A non-zero value selects focus navigation.
 * @return Returns nothing; the event handler can remove the editor.
 */
void tkui_sdl_code_set_tab_focus(tkui_widget *widget, int moves_focus)
{
    moves_focus = moves_focus != 0;
    if (widget->code->tab_moves_focus != moves_focus)
    {
        widget->code->tab_moves_focus = moves_focus;
        tkui_sdl_app_value_event(widget, TKUI_CODE_TAB_FOCUS_CHANGED, moves_focus);
    }
}

/**
 * @brief Switches Tab and Shift+Tab between editing indents and focus navigation.
 * @param widget Live UI thread editor, not NULL; ownership is not passed.
 * @param moves_focus A non-zero value selects focus navigation.
 * @return OK or check or handler error TKUI_CODE_TAB_FOCUS_CHANGED.
 */
tkui_status tkui_code_editor_set_tab_focus(tkui_widget *widget, int moves_focus)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    tkui_sdl_code_set_tab_focus(widget, moves_focus);
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}

/**
 * @brief Reads the specified Tab and Shift+Tab behavior.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 in focus navigation mode, 0 in normal mode or error. Read-only mode passes focus
 *     regardless of this setting.
 */
int tkui_code_editor_get_tab_focus(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK && widget->code->tab_moves_focus;
}

/**
 * @brief Specifies the clipboard paste mode for multiple selections.
 * @param widget Live UI thread editor, not NULL; ownership is not passed.
 * @param spread A non-zero value includes the distribution of rows by highlights.
 * @return OK or access check failed.
 */
tkui_status tkui_code_editor_set_paste_spread(tkui_widget *widget, int spread)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    widget->code->paste_full = !spread;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the row distribution mode of multiple selections.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 if the rows are allocated, otherwise 0; the error is stored in the application.
 */
int tkui_code_editor_get_paste_spread(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK && !widget->code->paste_full;
}

/**
 * @brief Executes model commands and synchronizes events, highlights, and carts.
 * @param widget A non-null, live editor on its UI thread.
 * @param operation A mandatory UI thread function. It only addresses the submitted document.
 * @param context The borrowed argument of the operation before returning; assume NULL.
 * @return The status of the transaction. Already accepted changes are also visible in the case of partial rejection.
 */
tkui_status tkui_code_editor_apply(tkui_widget *widget,
                                   tkui_code_operation_fn operation,
                                   void *context)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    if (!operation)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    status = operation(widget->code->document, context);
    if (!widget->state.dead)
    {
        tkui_sdl_code_changed(widget, 1);
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/** @brief The parameters of one model command live on the stack until apply returns. */
typedef struct code_command_context
{
    tkui_code_command command;
    int extend;
} code_command_context;

/**
 * @brief Executes one model command within a protected change commit.
 * @param document A non-null, borrowed document on its UI thread.
 * @param context Borrowing code_command_context before returning, not NULL.
 * @return The status of the model command, including an ARGUMENT for an unknown value.
 */
static tkui_status code_apply_command(tkui_code_document *document, void *context)
{
    const code_command_context *request = context;
    return tkui_code_document_command(document, request->command, request->extend);
}

/**
 * @brief Executes a program command with highlight, annotation, and event synchronization.
 * @param widget Live UI thread editor, not NULL; enabled read-only.
 * @param command The value of tkui_code_command, without UI actions.
 * @param extend A non-zero value expands the selection when navigating.
 * @return Model status or access error; callback event may remove component.
 */
tkui_status tkui_code_editor_command(tkui_widget *widget, tkui_code_command command, int extend)
{
    code_command_context request = { command, extend };
    return tkui_code_editor_apply(widget, code_apply_command, &request);
}

/** @brief Borrowing substitution package for the synchronous call apply. */
typedef struct code_edits_context
{
    const tkui_code_text_edit *edits;
    size_t count;
    uint64_t revision;
} code_edits_context;

/**
 * @brief Passes the model package within the general change publishing mechanism.
 * @param document A non-null, borrowed document on its UI thread.
 * @param context Borrowing code_edits_context before returning, not NULL.
 * @return The atomic application status of the package.
 */
static tkui_status code_apply_edits(tkui_code_document *document, void *context)
{
    const code_edits_context *batch = context;
    return tkui_code_document_apply_edits(document, batch->edits, batch->count, batch->revision);
}

/**
 * @brief Applies external substitutions through the common path of events and backlighting.
 * @param widget A non-null, live editor on its UI thread.
 * @param edits Borrowing non-intersecting ranges of UTF-8 text before returning; NULL only if
 *     count=0. The document_apply_edits contract is valid.
 * @param count Number of substitutions in the baseline coordinates.
 * @param expected_revision Expected revision of text; 0 disables verification.
 * @return Model status or component access error; failure saves the document.
 */
tkui_status tkui_code_editor_apply_edits(tkui_widget *widget,
                                         const tkui_code_text_edit *edits,
                                         size_t count,
                                         uint64_t expected_revision)
{
    code_edits_context batch = { edits, count, expected_revision };
    return tkui_code_editor_apply(widget, code_apply_edits, &batch);
}

/**
 * @brief Assigns the editor colors and token layout.
 * @param widget A non-null, live editor on its UI thread.
 * @param theme The palette to be copied or NULL for the auto theme.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_theme(tkui_widget *widget, const tkui_code_theme *theme)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    widget->code->has_palette = theme != NULL;
    if (theme)
    {
        widget->code->palette = *theme;
    }
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Compares custom categories for binary search in a view.
 * @param left Borrowed tkui_code_token_style_entry, not NULL.
 * @param right Borrowed tkui_code_token_style_entry, not NULL.
 * @return A negative, zero or positive value for qsort.
 */
static int code_compare_token_styles(const void *left, const void *right)
{
    tkui_code_token_kind a = ((const tkui_code_token_style_entry *)left)->kind;
    tkui_code_token_kind b = ((const tkui_code_token_style_entry *)right)->kind;
    return (a > b) - (a < b);
}

/**
 * @brief Copy and rearrange the layout of custom categories before publishing.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Borrowing unique entries under the contract tkui_code_token_style_entry; NULL
 *     only if count=0. Term and external resources are not contained in the entries.
 * @param count The number of categories; zero returns all user tokens to PLAIN.
 * @return OK, ARGUMENT, MEMORY or thread error; failure saves the previous table.
 */
tkui_status tkui_code_editor_set_token_styles(tkui_widget *widget,
                                              const tkui_code_token_style_entry *items,
                                              size_t count)
{
    tkui_status status = code_check(widget);
    tkui_code_token_style_entry *copy = NULL;
    size_t i;
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((count && !items) || count > SIZE_MAX / sizeof(*copy))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (i = 0; i < count; ++i)
    {
        if (!tkui_code_token_style_entry_valid(&items[i]))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    if (count)
    {
        copy = tkui_alloc(count * sizeof(*copy));
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, items, count * sizeof(*copy));
        qsort(copy, count, sizeof(*copy), code_compare_token_styles);
        for (i = 1; i < count; ++i)
        {
            if (copy[i - 1].kind == copy[i].kind)
            {
                tkui_free(copy);
                return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
            }
        }
    }
    tkui_free(widget->code->token_styles);
    widget->code->token_styles = copy;
    widget->code->token_style_count = count;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Displays indentation guides and invisible symbols.
 * @param widget A non-null, live editor on its UI thread.
 * @param guides A non-zero value includes guides.
 * @param whitespace A non-zero value displays spaces and tabs.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_guides(tkui_widget *widget, int guides, int whitespace)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    widget->code->guides = !!guides;
    widget->code->whitespace = !!whitespace;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Checks whether the offset belongs to the grapheme border within the document.
 * @param document Borrowed model, not NULL.
 * @param byte The offset from the beginning of the text in UTF-8 bytes.
 * @return 1 for border, including start and end, otherwise 0.
 */
int tkui_sdl_code_boundary(const tkui_code_document *document, size_t byte)
{
    return !byte ||
           (byte <= tkui_code_document_length(document) &&
            tkui_code_document_next(document, tkui_code_document_previous(document, byte)) == byte);
}

/**
 * @brief Atomically replaces the diagnostics, wrappers, tags, and virtual text of the current revision.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copyable UTF-8 ranges and caption strings; NULL only if count is zero.
 * @param count Number of records. Edits move adjacent tags and remove affected ones.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_annotations(tkui_widget *widget,
                                             const tkui_code_annotation *items,
                                             size_t count)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_code_editor *code = widget->code;
    tkui_code_annotation *copy = NULL;
    size_t i;
    if ((count && !items) || count > SIZE_MAX / sizeof(*copy))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (count)
    {
        copy = (tkui_code_annotation *)tkui_alloc(count * sizeof(*copy));
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
    }
    for (i = 0; i < count; ++i)
    {
        const tkui_code_annotation *item = &items[i];
        if (item->kind < TKUI_CODE_ANNOTATION_FOLD || item->kind > TKUI_CODE_ANNOTATION_MARKER ||
            item->first > item->last || !tkui_sdl_code_boundary(code->document, item->first) ||
            !tkui_sdl_code_boundary(code->document, item->last) ||
            (item->kind >= TKUI_CODE_ANNOTATION_INLAY && !item->text) ||
            (item->text && (!tkui_utf8_validate(item->text) || strpbrk(item->text, "\r\n"))))
        {
            status = TKUI_ERROR_ARGUMENT;
            break;
        }
        copy[i] = *item;
        if (item->text)
        {
            size_t bytes = strlen(item->text) + 1;
            char *label = (char *)tkui_alloc(bytes);
            if (!label)
            {
                status = TKUI_ERROR_MEMORY;
                break;
            }
            memcpy(label, item->text, bytes);
            copy[i].text = label;
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_code_reserve_annotations(code, count, code->diagnostic_count);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_code_clear_annotations(copy, i);
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    tkui_sdl_code_clear_annotations(code->annotations, code->annotation_count);
    code->annotations = copy;
    code->annotation_count = count;
    /* The external collection also replaces the automatically found ranges. */
    code->indentation_fold_count = 0;
    code->indentation_fold_tab_width = 0;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Copy the optional diagnostic string after the general UTF-8 check.
 * @param text A borrowed string with zero or NULL.
 * @param output Mandatory output of the owner copy; reset on NULL and error.
 * @return OK or MEMORY; encoding check is performed by the calling code.
 */
static tkui_status code_diagnostic_string(const char *text, const char **output)
{
    size_t length;
    char *copy;
    *output = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    length = strlen(text) + 1;
    copy = tkui_alloc(length);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(copy, text, length);
    *output = copy;
    return TKUI_OK;
}

/**
 * @brief Sets an independent diagnostics collection after all copies are prepared.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Borrowing array of strict UTF-8; NULL only if count=0.
 * @param count The number of ranges on the boundaries of the graph; order arbitrary.
 * @param expected_revision Expected revision of text; 0 disables verification.
 * @return OK, ARGUMENT, VALIDATION, MEMORY or thread error; failure saves collections.
 */
tkui_status tkui_code_editor_set_diagnostics(tkui_widget *widget,
                                             const tkui_code_diagnostic *items,
                                             size_t count,
                                             uint64_t expected_revision)
{
    tkui_status status = code_check(widget);
    tkui_sdl_code_editor *code;
    tkui_code_diagnostic *copy = NULL;
    size_t i;
    if (status != TKUI_OK)
    {
        return status;
    }
    code = widget->code;
    if ((count && !items) || count > SIZE_MAX / sizeof(*copy))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (expected_revision && expected_revision != tkui_code_document_revision(code->document))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_VALIDATION);
    }
    for (i = 0; i < count; ++i)
    {
        const tkui_code_diagnostic *item = &items[i];
        if (item->first > item->last || !tkui_sdl_code_boundary(code->document, item->first) ||
            !tkui_sdl_code_boundary(code->document, item->last) ||
            item->severity < TKUI_CODE_DIAGNOSTIC_ERROR ||
            item->severity > TKUI_CODE_DIAGNOSTIC_WARNING || !item->message || !*item->message ||
            !tkui_utf8_validate(item->message) ||
            (item->source && !tkui_utf8_validate(item->source)) ||
            (item->code && !tkui_utf8_validate(item->code)))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    if (count)
    {
        copy = tkui_alloc(count * sizeof(*copy));
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
    }
    for (i = 0; i < count; ++i)
    {
        copy[i].first = items[i].first;
        copy[i].last = items[i].last;
        copy[i].severity = items[i].severity;
        status = code_diagnostic_string(items[i].message, &copy[i].message);
        if (status == TKUI_OK)
        {
            status = code_diagnostic_string(items[i].source, &copy[i].source);
        }
        if (status == TKUI_OK)
        {
            status = code_diagnostic_string(items[i].code, &copy[i].code);
        }
        if (status != TKUI_OK)
        {
            break;
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_code_reserve_annotations(code, code->annotation_count, count);
    }
    if (status != TKUI_OK)
    {
        /* Array reset allocator: unstarted strings are also safe to release. */
        tkui_sdl_code_clear_diagnostics(copy, count);
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    tkui_sdl_code_clear_diagnostics(code->diagnostics, code->diagnostic_count);
    code->diagnostics = copy;
    code->diagnostic_count = count;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Returns the current collection for a problem pane or external tooltip.
 * @param widget A non-null, live editor on its UI thread.
 * @param count Required output of the number of records; returns zero on error.
 * @return Borrowing array before replacing, editing, or deleting; NULL for empty.
 */
const tkui_code_diagnostic *tkui_code_editor_diagnostics(tkui_widget *widget, size_t *count)
{
    if (!count)
    {
        return NULL;
    }
    *count = 0;
    if (code_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    *count = widget->code->diagnostic_count;
    return *count ? widget->code->diagnostics : NULL;
}

/**
 * @brief Compares records by importance and range length, maintaining the order of equals.
 * @param item Borrowed candidate, not NULL.
 * @param best The borrowed current record is either NULL.
 * @return Non-zero if the candidate is preferred.
 */
static int code_prefer_diagnostic(const tkui_code_diagnostic *item,
                                  const tkui_code_diagnostic *best)
{
    return !best || item->severity < best->severity ||
           (item->severity == best->severity &&
            item->last - item->first < best->last - best->first);
}

/**
 * @brief Finds the most important and narrow diagnostics of the given position.
 * @param widget A non-null, live editor on its UI thread.
 * @param byte UTF-8 offset; end of non-empty range omitted.
 * @return The record borrowed before collection/text modification or deletion, otherwise NULL.
 */
const tkui_code_diagnostic *tkui_code_editor_diagnostic_at(tkui_widget *widget, size_t byte)
{
    size_t i, count;
    const tkui_code_diagnostic *items = tkui_code_editor_diagnostics(widget, &count);
    const tkui_code_diagnostic *best = NULL;
    for (i = 0; i < count; ++i)
    {
        const tkui_code_diagnostic *item = &items[i];
        if (byte < item->first || byte > item->last ||
            (byte == item->last && item->first != item->last))
        {
            continue;
        }
        if (code_prefer_diagnostic(item, best))
        {
            best = item;
        }
    }
    return best;
}

/**
 * @brief Highlights the nearest diagnostics without public checks and call event handlers.
 * @param widget Live UI thread editor under caller code protection, not NULL.
 * @param previous A non-zero value searches to the left, a zero value searches to the right of the main cart.
 * @param found Mandatory output of the transition attribute; reset on error or empty collection.
 * @return OK or model error; frame preparation unfolds the rolls and scrolls to the cart.
 */
tkui_status tkui_sdl_code_goto_diagnostic(tkui_widget *widget, int previous, int *found)
{
    size_t i, count, from, target = SIZE_MAX, wrap = SIZE_MAX;
    const tkui_code_diagnostic *items;
    tkui_code_selection selection;
    tkui_status status;
    *found = 0;
    items = widget->code->diagnostics;
    count = widget->code->diagnostic_count;
    if (!count)
    {
        return TKUI_OK;
    }
    from = tkui_code_document_selection(widget->code->document, 0).caret;
    for (i = 0; i < count; ++i)
    {
        size_t first = items[i].first;
        if (wrap == SIZE_MAX || (previous ? first > wrap : first < wrap))
        {
            wrap = first;
        }
        if ((previous ? first < from : first > from) &&
            (target == SIZE_MAX || (previous ? first > target : first < target)))
        {
            target = first;
        }
    }
    if (target == SIZE_MAX)
    {
        target = wrap;
    }
    const tkui_code_diagnostic *item = NULL;
    for (i = 0; i < count; ++i)
    {
        /* An overlapping error with a different start should not cause the transition to go backwards. */
        if (items[i].first == target && code_prefer_diagnostic(&items[i], item))
        {
            item = &items[i];
        }
    }
    selection.anchor = item->last;
    selection.caret = item->first;
    status = tkui_code_document_set_selections(widget->code->document, &selection, 1);
    if (status == TKUI_OK)
    {
        widget->code->reveal = 1;
        tkui_sdl_code_invalidate(widget);
        *found = 1;
    }
    return status;
}

/**
 * @brief Highlights the nearest diagnostic item and publishes a move event.
 * @param widget A non-null, live editor on its UI thread.
 * @param previous A non-zero value searches to the left, a zero value searches to the right of the main cart.
 * @return 1 on transition, 0 without diagnostics, -1 on error; callback can delete the widget.
 */
int tkui_code_editor_goto_diagnostic(tkui_widget *widget, int previous)
{
    tkui_app *app;
    tkui_status status;
    int found;
    if (code_check(widget) != TKUI_OK)
    {
        return -1;
    }
    app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_goto_diagnostic(widget, previous, &found);
    if (status == TKUI_OK && found)
    {
        tkui_sdl_code_changed(widget, 1);
    }
    status = tkui_sdl_app_dispatch_end(app, status);
    return status == TKUI_OK ? found : -1;
}

/**
 * @brief Moves the carts to the brackets by the current highlight in one selection shift.
 * @param widget Live UI thread editor under caller code protection, not NULL.
 * @param extend A non-zero value preserves the anchor, zero collapses the found selections.
 * @param found Mandatory output of the transition sign; reset on no pair and error.
 * @return OK or MEMORY; text and history remain unchanged, cancel saves all selections.
 */
tkui_status tkui_sdl_code_goto_bracket(tkui_widget *widget, int extend, int *found)
{
    tkui_sdl_code_editor *code = widget->code;
    tkui_code_document *document = code->document;
    tkui_code_view_options options;
    tkui_code_selection *selections = NULL;
    size_t i, j, count = tkui_code_document_selection_count(document);
    tkui_status status = TKUI_OK;
    *found = 0;
    /* Old or deprecated tokens do not allow you to reliably delete lines and comments. */
    if (code->submit || code->revision != tkui_code_document_revision(document))
    {
        return TKUI_OK;
    }
    memset(&options, 0, sizeof(options));
    options.document = document;
    options.token_styles = code->token_styles;
    options.token_style_count = code->token_style_count;
    /* Even after a parser error, an empty cache is not considered a completed parse. */
    if (tkui_code_syntax_poll(code->syntax, code->revision, &options.spans, &options.span_count) <=
        0)
    {
        return TKUI_OK;
    }
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection selection = tkui_code_document_selection(document, i);
        size_t pair[2];
        if (!tkui_code_view_match_bracket(
                &options, selection.caret, 0, tkui_code_document_length(document), SIZE_MAX, pair))
        {
            continue;
        }
        /* The Unicode prefix can include an ASCII bracket in a foreign grapheme. */
        if (!tkui_sdl_code_boundary(document, pair[1]))
        {
            continue;
        }
        if (!selections)
        {
            selections = tkui_alloc(count * sizeof(*selections));
            if (!selections)
            {
                return TKUI_ERROR_MEMORY;
            }
            for (j = 0; j < count; ++j)
            {
                selections[j] = tkui_code_document_selection(document, j);
            }
        }
        /* The same side of the bracket allows the repeat command to return back. */
        selections[i].caret =
            selection.caret == pair[0] ? pair[1] : tkui_code_document_next(document, pair[1]);
        if (!extend)
        {
            selections[i].anchor = selections[i].caret;
        }
    }
    if (selections)
    {
        status = tkui_code_document_set_selections(document, selections, count);
        if (status == TKUI_OK)
        {
            code->reveal = 1;
            tkui_sdl_code_invalidate(widget);
            *found = 1;
        }
        tkui_free(selections);
    }
    return status;
}

/**
 * @brief Moves the carts to the pair brackets and publishes the move event.
 * @param widget Live UI thread editor, not NULL; read-only allowed.
 * @param extend A non-zero value preserves the anchor of the selections.
 * @return 1 for transition, 0 without pair or ready to be illuminated, -1 for error.
 */
int tkui_code_editor_goto_bracket(tkui_widget *widget, int extend)
{
    tkui_app *app;
    tkui_status status;
    int found;
    if (code_check(widget) != TKUI_OK)
    {
        return -1;
    }
    app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_goto_bracket(widget, extend, &found);
    if (status == TKUI_OK && found)
    {
        tkui_sdl_code_changed(widget, 1);
    }
    status = tkui_sdl_app_dispatch_end(app, status);
    return status == TKUI_OK ? found : -1;
}

/**
 * @brief Executes a rollback command in the general editor transaction.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param action FOLD, UNFOLD, TOGGLE_FOLD, FOLD_RECURSIVELY or UNFOLD_RECURSIVELY.
 * @return OK either check or memory error; callback can delete the widget.
 */
tkui_status tkui_code_editor_fold_at_caret(tkui_widget *widget, tkui_code_action action)
{
    tkui_status status = code_check(widget);
    tkui_app *app;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
    if ((action < TKUI_CODE_ACTION_FOLD || action > TKUI_CODE_ACTION_TOGGLE_FOLD) &&
        action != TKUI_CODE_ACTION_FOLD_RECURSIVELY &&
        action != TKUI_CODE_ACTION_UNFOLD_RECURSIVELY)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_fold_at_caret(widget, action);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Collapses blocks by annotations and indents or expands all the folds.
 * @param widget Live UI thread editor, not NULL; read-only mode allowed.
 * @param collapsed A non-zero value collapses the blocks, a zero value unfolds them.
 * @return OK or access or memory error; callback can delete the widget.
 */
tkui_status tkui_code_editor_fold_all(tkui_widget *widget, int collapsed)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_fold_all(widget, collapsed);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Collapses blocks of specified depth in the editor transaction.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param level The level of nesting, starting from 1.
 * @return OK or access, argument, or memory error; callback can delete the widget.
 */
tkui_status tkui_code_editor_fold_level(tkui_widget *widget, unsigned level)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    if (!level)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_fold_level(widget, level);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Goes to the block header and publishes the cart event.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param action One of the actions of TKUI_CODE_ACTION_GOTO_*_FOLD.
 * @return OK, including no target, or access, argument, or memory error.
 */
tkui_status tkui_code_editor_goto_fold(tkui_widget *widget, tkui_code_action action)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    if (action < TKUI_CODE_ACTION_GOTO_PARENT_FOLD || action > TKUI_CODE_ACTION_GOTO_NEXT_FOLD)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    uint64_t selection = tkui_code_document_selection_revision(widget->code->document);
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_goto_fold(widget, action);
    if (status == TKUI_OK &&
        selection != tkui_code_document_selection_revision(widget->code->document))
    {
        tkui_sdl_code_changed(widget, 1);
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Collapses or expands the blocks outside the selected branches.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param collapsed A non-zero value collapses the remaining blocks, a zero one unfolds.
 * @return OK or access or memory error; callback can delete the widget.
 */
tkui_status tkui_code_editor_fold_all_except(tkui_widget *widget, int collapsed)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_code_fold_all_except(widget, collapsed);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Replaces the highlighting service and removes the old language ranges from the display.
 * @param widget A valid UI thread editor, not NULL.
 * @param syntax New service; ownership is passed to editor, not NULL.
 * @return OK after refresh; text, highlights and history are saved.
 */
static tkui_status code_replace_syntax(tkui_widget *widget, tkui_code_syntax *syntax)
{
    tkui_sdl_code_editor *code = widget->code;
    tkui_code_syntax_destroy(code->syntax);
    code->syntax = syntax;
    code->spans = NULL;
    code->span_count = 0;
    code->submit = 1;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Connects the background parser of the specific language.
 * @param widget A non-null, live editor on its UI thread.
 * @param parser A workflow function or NULL for C/C++ lexicals.
 * @param context The context lives until the parser is replaced or the component is removed; NULL is allowed.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_parser(tkui_widget *widget,
                                        tkui_code_parse_fn parser,
                                        void *context)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_code_syntax *syntax = tkui_code_syntax_create(parser, context);
    if (!syntax)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    return code_replace_syntax(widget, syntax);
}

/**
 * @brief Changes the ready-made highlighting and input rules only after full preparation.
 * @param widget A non-null, live editor on its UI thread.
 * @param language Available ready language.
 * @return OK, ARGUMENT, MEMORY or thread error; failure saves both settings.
 */
tkui_status tkui_code_editor_set_language(tkui_widget *widget, tkui_code_language language)
{
    tkui_status status = code_check(widget);
    tkui_code_editing_rules rules;
    tkui_code_syntax *syntax;
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_code_editing_rules_preset(language, &rules);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    syntax = tkui_code_syntax_create(tkui_code_syntax_preset(language), NULL);
    if (!syntax)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    status = tkui_code_document_set_editing_rules(widget->code->document, &rules);
    if (status != TKUI_OK)
    {
        tkui_code_syntax_destroy(syntax);
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    return code_replace_syntax(widget, syntax);
}

/**
 * @brief Passes to the model independent configuration of comments and autopair.
 * @param widget A non-null, live editor on its UI thread.
 * @param rules Borrowing rules before returning; NULL returns standard C/C++.
 * @return OK, ARGUMENT, MEMORY or thread error; failure saves settings.
 */
tkui_status tkui_code_editor_set_editing_rules(tkui_widget *widget,
                                               const tkui_code_editing_rules *rules)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_code_document_set_editing_rules(widget->code->document, rules);
    return tkui_sdl_app_remember(widget->state.app, status);
}

/* The atomic replacement and copy contract is described in tkui_code_editor.h. */
tkui_status tkui_code_editor_set_syntax_rules(tkui_widget *widget,
                                              const tkui_code_syntax_rule *rules,
                                              size_t count)
{
    tkui_code_syntax *syntax;
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_code_syntax_create_rules(rules, count, &syntax);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    return code_replace_syntax(widget, syntax);
}

/**
 * @brief Scrolls through the visible area, preserving the selections.
 * @param widget A non-null, live editor on its UI thread.
 * @param line The first logical string from zero, limited to the end of the document.
 * @param column First grapheme from zero.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_scroll(tkui_widget *widget, size_t line, size_t column)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    size_t lines = tkui_code_document_line_count(widget->code->document);
    widget->code->first_line = line >= lines ? lines - 1 : line;
    widget->code->first_column = column;
    widget->code->reveal = 0;
    widget->code->range_pending = 0;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Saves the verified scroll request to the next frame without changing the selections.
 * @param widget A non-null, live editor on its UI thread.
 * @param first The beginning of the range in UTF-8 bytes at the grapheme boundary.
 * @param last Excluded end at the grapheme boundary, not less than first; EOF is allowed.
 * @param type The allowed display strategy is TKUI_CODE_REVEAL_*.
 * @return OK, ARGUMENT or access error; a wrong request does not change the state.
 */
tkui_status tkui_code_editor_reveal_range(tkui_widget *widget,
                                          size_t first,
                                          size_t last,
                                          tkui_code_reveal_type type)
{
    tkui_status status = code_check(widget);
    tkui_sdl_code_editor *code;
    if (status != TKUI_OK)
    {
        return status;
    }
    code = widget->code;
    if (first > last || type < TKUI_CODE_REVEAL_DEFAULT || type > TKUI_CODE_REVEAL_TOP ||
        !tkui_sdl_code_boundary(code->document, first) ||
        !tkui_sdl_code_boundary(code->document, last))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    code->reveal_first = first;
    code->reveal_last = last;
    code->reveal_type = type;
    code->range_pending = 1;
    code->reveal = 0;
    tkui_sdl_code_invalidate(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Finds a tooltip, autocomplete, or CodeLens on-screen binding.
 * @param widget A non-null, live editor on its UI thread.
 * @param byte Shift UTF-8 in the current document.
 * @param rect Required output in physical pixels of the client area of the window.
 * @return 1 for visible position, 0 for out of range or error.
 */
int tkui_code_editor_anchor(tkui_widget *widget, size_t byte, tkui_pixel_rect *rect)
{
    tkui_core_rect hit;
    if (code_check(widget) != TKUI_OK || !rect)
    {
        return 0;
    }
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    uint64_t deadline = UINT64_MAX;
    if (!widget->state.layout_placed ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL) ||
        tkui_sdl_code_update(widget, window, tkui_sdl_ticks(), &deadline) != TKUI_OK ||
        !tkui_code_view_anchor(widget->code->view, byte, &hit))
    {
        return 0;
    }
    rect->x = hit.left;
    rect->y = hit.top;
    rect->width = hit.right - hit.left;
    rect->height = hit.bottom - hit.top;
    return 1;
}

/**
 * @brief Reads the position of the last pointing or clicking on the field.
 * @param widget A non-null, live editor on its UI thread.
 * @return UTF-8 or SIZE_MAX offset when no position.
 */
size_t tkui_code_editor_hover(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK ? widget->code->hover : SIZE_MAX;
}

/**
 * @brief Returns the area of the last pointer hit.
 * @param widget A non-null, live editor on its UI thread.
 * @return The field number or TKUI_CODE_GUTTER_NONE for text or invalid widget.
 */
tkui_code_gutter tkui_code_editor_gutter(tkui_widget *widget)
{
    return code_check(widget) == TKUI_OK ? widget->code->gutter : TKUI_CODE_GUTTER_NONE;
}

/**
 * @brief Reads active annotations, including the state of the packages.
 * @param widget A non-null, live editor on its UI thread.
 * @param count Mandatory output of the number of records.
 * @return The borrowed array until the next edit of the document or annotations; NULL for an empty array.
 */
const tkui_code_annotation *tkui_code_editor_annotations(tkui_widget *widget, size_t *count)
{
    if (!count)
    {
        return NULL;
    }
    *count = 0;
    if (code_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    *count = widget->code->annotation_count;
    return widget->code->annotations;
}

/**
 * @brief Replaces the custom combination table for model commands and UI actions.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copyable combinations; NULL with zero count returns the default layout.
 * @param count Number of settings. The first match overrides the default action.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_keymap(tkui_widget *widget,
                                        const tkui_code_binding *items,
                                        size_t count)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_code_binding *copy = NULL;
    size_t i;
    if ((count && !items) || count > SIZE_MAX / sizeof(*copy))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (i = 0; i < count; ++i)
    {
        if (!items[i].key || items[i].modifiers >= 2u * TKUI_CODE_KEY_AFTER_CTRL_K ||
            /* We accept all model commands, including the control of the set of carts. */
            !((items[i].command >= TKUI_CODE_LEFT &&
               items[i].command <= TKUI_CODE_SHRINK_SELECTION) ||
              (items[i].command >= TKUI_CODE_ACTION_COPY &&
               items[i].command <= TKUI_CODE_ACTION_UNFOLD_ALL_EXCEPT) ||
              (items[i].command >= TKUI_CODE_ACTION_CUSTOM_FIRST &&
               items[i].command <= TKUI_CODE_ACTION_CUSTOM_LAST)))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    if (count)
    {
        copy = (tkui_code_binding *)tkui_alloc(count * sizeof(*copy));
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, items, count * sizeof(*copy));
    }
    tkui_free(widget->code->bindings);
    widget->code->chord_deadline = 0;
    widget->code->bindings = copy;
    widget->code->binding_count = count;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Selects the next match, wrapping once within the requested range.
 * @param widget Borrowed live editor on its UI thread.
 * @param pattern Borrowed NUL-terminated UTF-8 search pattern. NULL is invalid.
 * @param flags Search options from TKUI_CODE_SEARCH_*.
 * @param range Borrowed byte range or NULL to search the entire document.
 * @param reverse Nonzero to search backward.
 * @return 1 for a match, 0 for no match, or -1 on error.
 */
int tkui_code_editor_find_in_range(tkui_widget *widget,
                                   const char *pattern,
                                   unsigned flags,
                                   const tkui_code_selection *range,
                                   int reverse)
{
    tkui_code_document *d;
    tkui_sdl_code_editor *code;
    tkui_code_selection match;
    size_t from, wrap, left, right;
    int found;
    tkui_app *app;
    if (code_check(widget) != TKUI_OK)
    {
        return -1;
    }
    code = widget->code;
    d = code->document;
    app = widget->state.app;
    left = range ? range->anchor : 0;
    right = range ? range->caret : tkui_code_document_length(d);
    match = tkui_code_document_selection(d, 0);
    if (reverse)
    {
        from = match.anchor < match.caret ? match.anchor : match.caret;
        wrap = right;
    }
    else
    {
        from = match.anchor > match.caret ? match.anchor : match.caret;
        wrap = left;
    }
    if (from < left || from > right)
    {
        from = wrap;
    }
    if (pattern && code->empty_find && code->find_flags == flags && code->empty_find_left == left &&
        code->empty_find_right == right && code->find_revision == tkui_code_document_revision(d) &&
        code->find_selection == tkui_code_document_selection_revision(d) &&
        strcmp(code->empty_find, pattern) == 0)
    {
        /* Re-search passes an empty match even when changing direction. */
        size_t offset = code->empty_find_offset;
        if (reverse)
        {
            from = offset > left ? tkui_code_document_previous(d, offset) : wrap;
        }
        else
        {
            from = offset < right ? tkui_code_document_next(d, offset) : wrap;
        }
    }
    found = pattern ? tkui_code_search_in_range(
                          d, pattern, flags, range, from, reverse, &match.anchor, &match.caret)
                    : -1;
    if (found == 0 && from != wrap)
    {
        found = tkui_code_search_in_range(
            d, pattern, flags, range, wrap, reverse, &match.anchor, &match.caret);
    }
    if (found == 1)
    {
        int empty = match.anchor == match.caret;
        size_t offset = match.caret;
        char *saved = NULL;
        tkui_status status;
        if (empty)
        {
            size_t length = strlen(pattern) + 1;
            saved = (char *)tkui_alloc(length);
            if (!saved)
            {
                tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
                return -1;
            }
            memcpy(saved, pattern, length);
        }
        /* RegEx works with scalars, the user selection always covers whole grapheme. */
        if (match.anchor)
        {
            size_t before = tkui_code_document_previous(d, match.anchor);
            if (tkui_code_document_next(d, before) > match.anchor)
            {
                match.anchor = before;
            }
        }
        if (empty)
        {
            match.caret = match.anchor;
        }
        else if (match.caret)
        {
            match.caret = tkui_code_document_next(d, tkui_code_document_previous(d, match.caret));
        }
        status = tkui_code_document_set_selections(d, &match, 1);
        if (status != TKUI_OK)
        {
            tkui_free(saved);
            tkui_sdl_app_remember(app, status);
            return -1;
        }
        tkui_free(code->empty_find);
        code->empty_find = saved;
        code->empty_find_offset = offset;
        code->empty_find_left = left;
        code->empty_find_right = right;
        code->find_revision = tkui_code_document_revision(d);
        code->find_selection = tkui_code_document_selection_revision(d);
        code->find_flags = flags;
        tkui_sdl_app_dispatch_begin(app);
        tkui_sdl_code_changed(widget, 1);
        tkui_sdl_app_dispatch_end(app, TKUI_OK);
    }
    else
    {
        tkui_free(code->empty_find);
        code->empty_find = NULL;
        tkui_sdl_app_remember(app, found < 0 ? TKUI_ERROR_ARGUMENT : TKUI_OK);
    }
    return found;
}

/* The contract and result codes are described in tkui_code_editor.h. */
int tkui_code_editor_find(tkui_widget *widget, const char *pattern, unsigned flags)
{
    return tkui_code_editor_find_in_range(widget, pattern, flags, NULL, 0);
}

/* The contract and result codes are described in tkui_code_editor.h. */
int tkui_code_editor_find_previous(tkui_widget *widget, const char *pattern, unsigned flags)
{
    return tkui_code_editor_find_in_range(widget, pattern, flags, NULL, 1);
}

/* The contract of setting the allocations and the result codes are described in tkui_code_editor.h. */
tkui_status tkui_code_editor_select_matches_in_range(tkui_widget *widget,
                                                     const char *pattern,
                                                     unsigned flags,
                                                     const tkui_code_selection *range,
                                                     size_t *count)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    status =
        tkui_code_select_matches_in_range(widget->code->document, pattern, flags, range, count);
    if (status != TKUI_OK || !*count)
    {
        return tkui_sdl_app_remember(app, status);
    }
    tkui_sdl_app_dispatch_begin(app);
    tkui_sdl_code_changed(widget, 1);
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}

/* The contract and result codes are described in tkui_code_editor.h. */
tkui_status tkui_code_editor_select_matches(tkui_widget *widget,
                                            const char *pattern,
                                            unsigned flags,
                                            size_t *count)
{
    return tkui_code_editor_select_matches_in_range(widget, pattern, flags, NULL, count);
}

/* The contract of the scope and one undo operation is described in tkui_code_editor.h. */
tkui_status tkui_code_editor_replace_all_in_range(tkui_widget *widget,
                                                  const char *pattern,
                                                  const char *replacement,
                                                  unsigned flags,
                                                  const tkui_code_selection *range,
                                                  size_t *count)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_app *app = widget->state.app;
    if (!tkui_code_replace_all_in_range(
            widget->code->document, pattern, replacement, flags, range, count))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    tkui_sdl_code_changed(widget, 1);
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}

/* The contract and result codes are described in tkui_code_editor.h. */
tkui_status tkui_code_editor_replace_all(tkui_widget *widget,
                                         const char *pattern,
                                         const char *replacement,
                                         unsigned flags,
                                         size_t *count)
{
    return tkui_code_editor_replace_all_in_range(widget, pattern, replacement, flags, NULL, count);
}

/**
 * @brief Performs one software replacement and notifies the editor of the change.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 substitution string with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range Borrowing boundaries by the graph in bytes; NULL means the entire document.
 * @param count Mandatory output of number of processed matches on success.
 * @return OK or error accessing the widget or handling the replacement.
 */
tkui_status tkui_code_editor_replace_next_in_range(tkui_widget *widget,
                                                   const char *pattern,
                                                   const char *replacement,
                                                   unsigned flags,
                                                   const tkui_code_selection *range,
                                                   size_t *count)
{
    tkui_status status = code_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }

    tkui_app *app = widget->state.app;
    if (!tkui_code_replace_next_in_range(
            widget->code->document, pattern, replacement, flags, range, count))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    if (!*count)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    tkui_sdl_code_changed(widget, 1);
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}
