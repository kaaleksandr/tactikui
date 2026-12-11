/** @file tkui_sdl_code_editor.c @brief Document lifecycle and visible area cache. */
#include "tkui_sdl_code_editor.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_code_document_navigation_internal.h"
#include <SDL3/SDL.h>
#include <string.h>

/**
 * @brief Releases the rows of the owner diagnostic record.
 * @param item A modifiable record, not NULL; strings can be NULL.
 * @return Returns nothing, releases message, source, and code.
 */
void tkui_sdl_code_clear_diagnostic(tkui_code_diagnostic *item)
{
    tkui_free((void *)item->message);
    tkui_free((void *)item->source);
    tkui_free((void *)item->code);
}

/**
 * @brief Releases the owner diagnostics collection.
 * @param items An array or NULL if count=0.
 * @param count The number of initialized records.
 * @return Returns nothing, frees strings and array.
 */
void tkui_sdl_code_clear_diagnostics(tkui_code_diagnostic *items, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i)
    {
        tkui_sdl_code_clear_diagnostic(&items[i]);
    }
    tkui_free(items);
}

/**
 * @brief Reserves the memory of the general projection until the collections are published.
 * @param code The live state of the editor, not NULL.
 * @param annotations Planned number of regular annotations.
 * @param diagnostics The number of diagnostic records to be planned.
 * @return OK or MEMORY; current memory is saved on failure.
 */
tkui_status tkui_sdl_code_reserve_annotations(tkui_sdl_code_editor *code,
                                              size_t annotations,
                                              size_t diagnostics)
{
    size_t maximum = SIZE_MAX / sizeof(*code->draw_annotations);
    tkui_code_annotation *copy;
    if (!diagnostics)
    {
        return TKUI_OK;
    }
    if (diagnostics > maximum || annotations > maximum - diagnostics)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (annotations + diagnostics <= code->draw_annotation_capacity)
    {
        return TKUI_OK;
    }
    copy = tkui_alloc((annotations + diagnostics) * sizeof(*copy));
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_free(code->draw_annotations);
    code->draw_annotations = copy;
    code->draw_annotation_capacity = annotations + diagnostics;
    return TKUI_OK;
}

/**
 * @brief Consolidates collections before frame training without memory allocation.
 * @param code Live state with reserved projection, not NULL.
 * @return Borrowing annotations until the next frame, replacing collections or removing the editor.
 */
static const tkui_code_annotation *code_draw_annotations(tkui_sdl_code_editor *code)
{
    size_t i;
    if (!code->diagnostic_count)
    {
        return code->annotations;
    }
    if (code->annotation_count)
    {
        memcpy(code->draw_annotations,
               code->annotations,
               code->annotation_count * sizeof(*code->annotations));
    }
    for (i = 0; i < code->diagnostic_count; ++i)
    {
        const tkui_code_diagnostic *diagnostic = &code->diagnostics[i];
        tkui_code_annotation annotation = { TKUI_CODE_ANNOTATION_WARNING, 0, 0, NULL, 0 };
        annotation.first = diagnostic->first;
        annotation.last = diagnostic->last;
        if (diagnostic->severity == TKUI_CODE_DIAGNOSTIC_ERROR)
        {
            annotation.kind = TKUI_CODE_ANNOTATION_ERROR;
        }
        code->draw_annotations[code->annotation_count + i] = annotation;
    }
    return code->draw_annotations;
}

/**
 * @brief Passes the diagnostics through the neighboring revision, removing the affected records.
 * @param code The variable state of the editor, not NULL.
 * @param adjacent A non-zero value allows ranges to be moved.
 * @param start Start editing at the previous UTF-8 coordinates.
 * @param old_end Excluded end of old range.
 * @param new_end Excluded end of new range.
 * @return Returns nothing, retains ownership of the remaining rows without allocations.
 */
static void code_shift_diagnostics(
    tkui_sdl_code_editor *code, int adjacent, size_t start, size_t old_end, size_t new_end)
{
    size_t i, kept = 0;
    for (i = 0; i < code->diagnostic_count; ++i)
    {
        tkui_code_diagnostic item = code->diagnostics[i];
        if (adjacent && item.first >= old_end)
        {
            item.first = new_end + (item.first - old_end);
            item.last = new_end + (item.last - old_end);
        }
        else if (!adjacent || item.last > start || (item.first == start && item.first == item.last))
        {
            tkui_sdl_code_clear_diagnostic(&item);
            continue;
        }
        /* The combining/ZWJ insert can merge grapheme even at the border of the previous range. */
        if (!tkui_sdl_code_boundary(code->document, item.first) ||
            !tkui_sdl_code_boundary(code->document, item.last))
        {
            tkui_sdl_code_clear_diagnostic(&item);
            continue;
        }
        code->diagnostics[kept++] = item;
    }
    code->diagnostic_count = kept;
}

/**
 * @brief Releases individual captions and their array.
 * @param items The owner array is either NULL.
 * @param count The number of initialized records.
 * @return Returns nothing; memory is returned to the library.
 */
void tkui_sdl_code_clear_annotations(tkui_code_annotation *items, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i)
    {
        tkui_free((void *)items[i].text);
    }
    tkui_free(items);
}

/**
 * @brief Ends the workflow and releases the document and snapshot.
 * @param code The owner resource is either NULL.
 * @return Returns nothing; all resources are released.
 */
void tkui_sdl_code_destroy(tkui_sdl_code_editor *code)
{
    size_t i;
    if (!code)
    {
        return;
    }
    tkui_sdl_code_finish(code, 0);
    tkui_free(code->drag_base);
    tkui_sdl_edit_session_destroy(code->session);
    tkui_free(code->preedit);
    tkui_free(code->semantic_text);
    tkui_free(code->semantic_children);
    tkui_free(code->empty_find);
    tkui_free(code->cached_spans);
    tkui_free(code->token_styles);
    tkui_code_syntax_destroy(code->syntax);
    tkui_code_view_destroy(code->view);
    tkui_code_document_destroy(code->document);
    for (i = 0; i < 4; ++i)
    {
        tkui_text_font_destroy(code->fonts[i]);
    }
    tkui_sdl_code_clear_annotations(code->annotations, code->annotation_count);
    tkui_sdl_code_clear_diagnostics(code->diagnostics, code->diagnostic_count);
    tkui_free(code->draw_annotations);
    tkui_free(code->bindings);
    tkui_free(code);
}

/**
 * @brief Creates a document, background parser, and snapshot for CPU rendering.
 * @param node New unpublished node, not NULL.
 * @param window Owner's borrowed window, lives longer than the editor session.
 * @param text Borrowing UTF-8 with zero, copied.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_create(tkui_widget *node, tkui_window *window, const char *text)
{
    tkui_sdl_code_editor *code = (tkui_sdl_code_editor *)tkui_alloc(sizeof(*code));
    tkui_status status;
    if (!code)
    {
        return TKUI_ERROR_MEMORY;
    }
    node->code = code;
    status = tkui_sdl_edit_session_create_search(window->native, &code->session);
    if (status == TKUI_OK)
    {
        status = tkui_code_document_create(text, &code->document);
    }
    if (status == TKUI_OK)
    {
        status = tkui_code_view_create(&code->view);
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    code->syntax = tkui_code_syntax_create(NULL, NULL);
    if (!code->syntax)
    {
        return TKUI_ERROR_MEMORY;
    }
    code->revision = tkui_code_document_revision(code->document);
    code->selection_revision = tkui_code_document_selection_revision(code->document);
    code->hover = SIZE_MAX;
    code->guides = 1;
    code->submit = 1;
    code->dirty = 1;
    return TKUI_OK;
}

/**
 * @brief Returns the natural size of the workspace in pixels.
 * @param node A non-null, live editor on its UI thread.
 * @param width The available width in pixels or -1 for natural width.
 * @param vertical A non-zero value requests height.
 * @param extent Required output in pixels.
 * @param context Not used; NULL is allowed.
 * @return OK, the document content is not measured.
 */
tkui_status tkui_sdl_code_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    (void)width;
    (void)context;
    *extent = tkui_sdl_app_px(window, vertical ? 240 : 480);
    return TKUI_OK;
}

/**
 * @brief Schedules the preparation of visible lines and the redrawing of the component area.
 * @param node A non-null, live editor on its UI thread.
 * @return Returns nothing; the document is saved.
 */
void tkui_sdl_code_invalidate(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    node->code->dirty = 1;
    tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
}

/**
 * @brief Moves the temporary highlight to the coordinates of the neighboring revision of the document.
 * @param code UI thread editor with its own copy of ranges, not NULL.
 * @param start Start of replacement in UTF-8 bytes.
 * @param old_end End of the replaced range in the previous revision.
 * @param new_end End of inserted bytes in the new revision.
 * @return Returns nothing; crossed token boundaries are removed before parsing.
 */
static void code_shift_spans(tkui_sdl_code_editor *code,
                             size_t start,
                             size_t old_end,
                             size_t new_end)
{
    size_t read, kept = 0;
    for (read = 0; read < code->span_count; ++read)
    {
        tkui_code_span span = code->cached_spans[read];
        if (span.start >= old_end)
        {
            span.start = new_end + (span.start - old_end);
            span.end = new_end + (span.end - old_end);
        }
        else if (span.start < start && span.end >= old_end)
        {
            /* Input inside a comment preserves its color until accurate background analysis. */
            span.end = new_end + (span.end - old_end);
        }
        else if (span.end > start)
        {
            continue;
        }
        if (span.start < span.end)
        {
            code->cached_spans[kept++] = span;
        }
    }
    code->span_count = kept;
}

/**
 * @brief It agrees revisions, time highlighting, scroll, and events after a command.
 * @param node Live editor protected by dispatch; not NULL.
 * @param events A non-zero value allows CHANGE and CURSOR_MOVED.
 * @return Returns nothing; the event handler can remove the editor.
 */
void tkui_sdl_code_changed(tkui_widget *node, int events)
{
    tkui_sdl_code_editor *code = node->code;
    uint64_t revision = tkui_code_document_revision(code->document);
    uint64_t selection = tkui_code_document_selection_revision(code->document);
    int text_changed = revision != code->revision;
    int moved = selection != code->selection_revision;
    if (text_changed || moved)
    {
        /* Input and movement immediately start the visible phase of the cart. */
        code->caret_restart = 1;
    }
    if ((text_changed || moved) && code->preedit)
    {
        /* External editing or changing the cart undoes the composition at the previous coordinates. */
        if (tkui_sdl_edit_session_active(code->session))
        {
            tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
            tkui_sdl_text_input_clear(window->native);
        }
        tkui_free(code->preedit);
        code->preedit = NULL;
    }
    if (text_changed)
    {
        /* Highlighting follows editing, and cross-section diagnostics require a new image. */
        code->dragging = 0;
        code->submit = 1;
        code->hover = SIZE_MAX;
        code->gutter = TKUI_CODE_GUTTER_NONE;
        size_t start = 0, old_end = 0, new_end = 0, read, kept = 0;
        size_t indentation_start = code->annotation_count - code->indentation_fold_count;
        size_t indentation_kept = 0;
        int adjacent = code->revision + 1 == revision &&
                       tkui_code_document_change(code->document, &start, &old_end, &new_end);
        if (adjacent)
        {
            code_shift_spans(code, start, old_end, new_end);
        }
        else
        {
            code->span_count = 0;
        }
        for (read = 0; read < code->annotation_count; ++read)
        {
            tkui_code_annotation a = code->annotations[read];
            if (adjacent && a.first >= old_end)
            {
                a.first = new_end + (a.first - old_end);
                a.last = new_end + (a.last - old_end);
            }
            else if (!adjacent || a.last > start || (a.first == start && a.first == a.last))
            {
                tkui_free((void *)a.text);
                continue;
            }
            code->annotations[kept++] = a;
            if (read >= indentation_start)
            {
                ++indentation_kept;
            }
        }
        code->annotation_count = kept;
        code->indentation_fold_count = indentation_kept;
        code_shift_diagnostics(code, adjacent, start, old_end, new_end);
    }
    code->revision = revision;
    code->selection_revision = selection;
    if (moved || text_changed)
    {
        /* The deferred range refers to the previous text and navigation intent. */
        code->range_pending = 0;
    }
    code->reveal = code->reveal || moved || text_changed;
    tkui_sdl_code_invalidate(node);
    if (events && text_changed)
    {
        tkui_sdl_app_value_event(node, TKUI_CHANGE, 0);
    }
    if (events && moved && !node->state.dead && code->selection_revision == selection)
    {
        tkui_sdl_app_value_event(node, TKUI_CODE_CURSOR_MOVED, 0);
    }
}

/**
 * @brief Overwrites the entire document and discards the history as a common setter.
 * @param node A non-null, live editor on its UI thread.
 * @param text Borrowed UTF-8 with zero, not NULL.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_set_text(tkui_widget *node, const char *text)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_status status = tkui_code_document_set_text(code->document, text);
    if (status == TKUI_OK)
    {
        /* Loading the entire file removes the tags and wraps of the previous document, including the EOF. */
        tkui_sdl_code_clear_annotations(code->annotations, code->annotation_count);
        code->annotations = NULL;
        code->annotation_count = 0;
        code->indentation_fold_count = 0;
        code->indentation_fold_tab_width = 0;
        tkui_sdl_code_clear_diagnostics(code->diagnostics, code->diagnostic_count);
        code->diagnostics = NULL;
        code->diagnostic_count = 0;
        code->first_line = 0;
        code->first_column = 0;
        /* A full load does not inherit the token color of the previous file. */
        code->span_count = 0;
        tkui_sdl_code_changed(node, 0);
    }
    return tkui_sdl_app_remember(node->state.app, status);
}

/**
 * @brief Copy the bytes of the document and the terminating NUL.
 * @param node A non-null, live editor on its UI thread.
 * @param buffer Output either NULL for size request.
 * @param capacity The buffer capacity in bytes.
 * @return Required capacity with zero. Small buffer is kept.
 */
size_t tkui_sdl_code_get_text(const tkui_widget *node, char *buffer, size_t capacity)
{
    size_t bytes = tkui_code_document_length(node->code->document);
    if (buffer && capacity > bytes)
    {
        tkui_code_document_read(node->code->document, 0, buffer, bytes);
        buffer[bytes] = 0;
    }
    tkui_sdl_app_remember(node->state.app, TKUI_OK);
    return bytes + 1;
}

/**
 * @brief Prepares four editor sketches with family, theme and DPI.
 * @param node Live or creating editor, not NULL.
 * @param theme Borrowed verified theme, not NULL.
 * @param scale DPI scale, greater than zero.
 * @param high_contrast A non-zero value selects the system layout.
 * @return OK or font opening error; previous resources are available.
 */
tkui_status tkui_sdl_code_stage(tkui_widget *node,
                                const tkui_theme *theme,
                                float scale,
                                int high_contrast)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_text_font *fonts[4] = { NULL };
    tkui_app *app = node->state.app;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_style base_style = node->state.style;
    size_t i;
    tkui_sdl_code_finish(code, 0);
    if (code->fonts[0] && code->scale == scale && code->high_contrast == high_contrast &&
        !memcmp(&code->theme, theme, sizeof(*theme)) &&
        !memcmp(&code->style, &node->state.style, sizeof(code->style)))
    {
        return TKUI_OK;
    }
    if (high_contrast)
    {
        base_style.override_mask = 0;
    }
    else if (!(base_style.override_mask & TKUI_STYLE_FONT_FAMILY) && (!path || !*path))
    {
        /* The system directory selects a fixed-width font for the source text columns. The explicit empty
           style family requests the theme font, as with other widgets. */
        base_style.override_mask |= TKUI_STYLE_FONT_FAMILY;
        memcpy(base_style.font_family, L"monospace", sizeof(L"monospace"));
    }
    for (i = 0; i < 4; ++i)
    {
        tkui_style style = base_style;
        tkui_status status;
        if (i & 1)
        {
            style.override_mask |= TKUI_STYLE_FONT_WEIGHT;
            style.font_weight = 700;
        }
        if (i & 2)
        {
            style.override_mask |= TKUI_STYLE_FONT_ITALIC;
            style.font_italic = 1;
        }
        status = tkui_sdl_app_font_open(app->font_cache,
                                        theme,
                                        &style,
                                        scale,
                                        high_contrast,
                                        path && *path ? path : NULL,
                                        0,
                                        &fonts[i]);
        if (status != TKUI_OK)
        {
            while (i > 0)
            {
                tkui_text_font_destroy(fonts[--i]);
            }
            return status;
        }
    }
    memcpy(code->pending_fonts, fonts, sizeof(fonts));
    code->pending_scale = scale;
    code->pending_contrast = high_contrast;
    code->pending_theme = *theme;
    code->pending_style = node->state.style;
    return TKUI_OK;
}

/**
 * @brief Accepts the prepared fonts or rollbacks the change.
 * @param code Widget resources are either NULL.
 * @param commit A non-zero value publishes the prepared set.
 * @return Returns nothing; intermediate resources are released.
 */
void tkui_sdl_code_finish(tkui_sdl_code_editor *code, int commit)
{
    size_t i;
    if (!code || !code->pending_fonts[0])
    {
        return;
    }
    for (i = 0; i < 4; ++i)
    {
        if (commit)
        {
            tkui_text_font_destroy(code->fonts[i]);
            code->fonts[i] = code->pending_fonts[i];
        }
        else
        {
            tkui_text_font_destroy(code->pending_fonts[i]);
        }
        code->pending_fonts[i] = NULL;
    }
    if (commit)
    {
        code->theme = code->pending_theme;
        code->style = code->pending_style;
        code->scale = code->pending_scale;
        code->high_contrast = code->pending_contrast;
        code->dirty = 1;
    }
}

/**
 * @brief Moves the beginning of the range to show the target row or column.
 * @param first Starting from scratch.
 * @param target The target row or column from scratch.
 * @param visible Capacity of the visible area, at least one element.
 * @return New start of range.
 */
static size_t code_reveal(size_t first, size_t target, size_t visible)
{
    if (target < first)
    {
        return target;
    }
    if (target - first >= visible)
    {
        return target - visible + 1;
    }
    return first;
}

/**
 * @brief Updates the visible lines and the system phase of the cart without a constant timer.
 * @param node A non-null, live editor on its UI thread.
 * @param window Owner window; not NULL.
 * @param now Time in monotonous milliseconds.
 * @param deadline Minimum next frame time in milliseconds, not NULL.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_update(tkui_widget *node,
                                 tkui_window *window,
                                 uint64_t now,
                                 uint64_t *deadline)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_app *app = node->state.app;
    tkui_code_view_options options = { 0 };
    tkui_status status;
    int visible =
        node->state.layout_placed && tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    int focused = visible && enabled && window->input.keyboard_active &&
                  window->input.focused == node->state.id;
    uint32_t delay;
    int caret = tkui_caret_sample(&code->caret_clock,
                                  (uint32_t)now,
                                  focused,
                                  tkui_system_caret_interval(&app->preferences),
                                  code->caret_restart,
                                  &delay);
    code->caret_restart = 0;
    if (caret != code->caret_visible)
    {
        code->caret_visible = caret;
        tkui_code_view_set_caret_visible(code->view, caret);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    if (delay && now <= UINT64_MAX - delay && now + delay < *deadline)
    {
        *deadline = now + delay;
    }
    if (tkui_sdl_edit_session_active(code->session) != (focused && !code->read_only))
    {
        status = tkui_sdl_edit_session_focus(code->session, focused && !code->read_only);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    if ((!focused || code->read_only) && code->preedit)
    {
        tkui_free(code->preedit);
        code->preedit = NULL;
        code->dirty = 1;
    }
    if (!visible)
    {
        return TKUI_OK;
    }
    if (code->scale != window->size.display_scale ||
        code->high_contrast != app->state.high_contrast ||
        memcmp(&code->style, &node->state.style, sizeof(code->style)) ||
        memcmp(&code->theme, &app->state.effective_theme, sizeof(code->theme)))
    {
        status = tkui_sdl_code_stage(node,
                                     &app->state.effective_theme,
                                     window->size.display_scale,
                                     app->state.high_contrast);
        if (status != TKUI_OK)
        {
            return status;
        }
        tkui_sdl_code_finish(code, 1);
        code->style = node->state.style;
        code->dirty = 1;
    }
    if (code->submit)
    {
        if (!tkui_code_syntax_submit(code->syntax, code->document))
        {
            return TKUI_ERROR_MEMORY;
        }
        code->submit = 0;
        code->pending = 1;
    }
    if (code->pending)
    {
        const tkui_code_span *spans = NULL;
        size_t count = 0;
        int ready = tkui_code_syntax_poll(code->syntax, code->revision, &spans, &count);
        if (ready > 0)
        {
            /* Background result is unchangeable: UI stores a separately modifiable copy. */
            if (count > code->span_capacity)
            {
                tkui_code_span *copy = (tkui_code_span *)tkui_alloc(count * sizeof(*copy));
                if (!copy)
                {
                    return TKUI_ERROR_MEMORY;
                }
                tkui_free(code->cached_spans);
                code->cached_spans = copy;
                code->span_capacity = count;
            }
            if (count)
            {
                memcpy(code->cached_spans, spans, count * sizeof(*spans));
            }
            code->spans = code->cached_spans;
            code->span_count = count;
        }
        else if (ready < 0)
        {
            code->span_count = 0;
        }
        if (ready)
        {
            code->pending = 0;
            code->dirty = 1;
        }
        else if (now < UINT64_MAX - 16 && now + 16 < *deadline)
        {
            *deadline = now + 16;
        }
    }
    if (!code->dirty && code->enabled == enabled && code->focused == focused &&
        !memcmp(&code->bounds, &node->state.layout_bounds, sizeof(code->bounds)))
    {
        return TKUI_OK;
    }
    if (code->reveal)
    {
        /* The multiple selection shows the added range, although the index 0 remains first in the text. */
        size_t caret = tkui_code_document_reveal_target(code->document);
        tkui_sdl_code_reveal_folds(code, caret);
        code->first_line = code_reveal(code->first_line,
                                       tkui_code_document_line_at(code->document, caret),
                                       tkui_code_view_rows(code->view));
        code->first_column = code_reveal(code->first_column,
                                         tkui_code_document_column(code->document, caret),
                                         tkui_code_view_columns(code->view));
    }
    options.document = code->document;
    options.preedit = code->preedit;
    options.overwrite = code->overwrite && !code->read_only && !code->preedit;
    memcpy(options.fonts, code->fonts, sizeof(options.fonts));
    options.theme = &code->theme;
    options.style = &code->style;
    options.palette = code->has_palette ? &code->palette : NULL;
    options.bounds = node->state.layout_bounds;
    options.scale = code->scale;
    options.enabled = enabled;
    options.focused = focused;
    options.high_contrast = code->high_contrast;
    options.show_guides = code->guides;
    options.show_whitespace = code->whitespace;
    options.tab_width = (int)tkui_code_document_tab_width(code->document);
    options.first_line = code->first_line;
    options.first_column = code->first_column;
    options.spans = code->spans;
    options.span_count = code->span_count;
    options.token_styles = code->token_styles;
    options.token_style_count = code->token_style_count;
    options.annotations = code_draw_annotations(code);
    options.annotation_count = code->annotation_count + code->diagnostic_count;
    status = tkui_code_view_prepare(code->view, &options);
    if (status == TKUI_OK && code->range_pending)
    {
        /* The capacity is taken after preparation with the current DPI, font and size. */
        status = tkui_sdl_code_reveal_range(code);
        if (status == TKUI_OK)
        {
            options.first_line = code->first_line;
            options.first_column = code->first_column;
            options.annotations = code_draw_annotations(code);
            status = tkui_code_view_prepare(code->view, &options);
        }
        if (status == TKUI_OK)
        {
            tkui_core_rect anchor;
            if (!tkui_code_view_anchor(code->view, code->reveal_first, &anchor))
            {
                /* Tabulation, proportional faces and CodeLens may reduce capacity. */
                code->first_line = tkui_code_document_line_at(code->document, code->reveal_first);
                code->first_column = tkui_code_document_column(code->document, code->reveal_first);
                options.first_line = code->first_line;
                options.first_column = code->first_column;
                status = tkui_code_view_prepare(code->view, &options);
            }
        }
    }
    if (status == TKUI_OK && code->reveal)
    {
        /* Proportional font, tabs, and CodeLens can change the computational capacity. */
        tkui_core_rect anchor;
        size_t caret = tkui_code_document_reveal_target(code->document);
        if (!tkui_code_view_anchor(code->view, caret, &anchor))
        {
            code->first_line = tkui_code_document_line_at(code->document, caret);
            code->first_column = tkui_code_document_column(code->document, caret);
            options.first_line = code->first_line;
            options.first_column = code->first_column;
            status = tkui_code_view_prepare(code->view, &options);
        }
    }
    if (status == TKUI_OK)
    {
        tkui_core_rect area;
        /* The new image inherits the current phase, including after backlighting. */
        tkui_code_view_set_caret_visible(code->view, code->caret_visible);
        code->dirty = 0;
        code->reveal = 0;
        code->range_pending = 0;
        code->enabled = enabled;
        code->focused = focused;
        code->bounds = options.bounds;
        tkui_sdl_canvas_invalidate(window->canvas, &code->bounds);
        if (focused && tkui_code_view_anchor(code->view,
                                             tkui_code_document_selection(code->document, 0).caret,
                                             &area))
        {
            tkui_sdl_rect candidate = {
                area.left, area.top, area.right - area.left, area.bottom - area.top
            };
            status = tkui_sdl_edit_session_area(code->session, &candidate, area.left);
        }
    }
    return status;
}

/**
 * @brief Plays the finished image without allocations.
 * @param node A non-null, live editor on its UI thread.
 * @param surface Borrowed surface from dirty clip.
 * @return OK or rendering error.
 */
tkui_status tkui_sdl_code_draw(tkui_widget *node, tkui_raster_surface *surface)
{
    return tkui_code_view_draw(node->code->view, surface);
}
