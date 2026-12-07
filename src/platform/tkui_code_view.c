/** @file tkui_code_view.c @brief Virtualized drawing list of multiline editor. */
#include "tkui_code_view.h"
#include "tkui_text_internal.h"
#include "../core/tkui_theme.h"
#include "../core/tkui_unicode_internal.h"
#include "../core/tkui_raster_internal.h"
#include "../core/tkui_code_token_internal.h"
#include "../core/tkui_raster_marks.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Fragment with uniform colors; graphem borders and ink belong to the layout. */
typedef struct code_run
{
    tkui_text_layout *layout;
    tkui_text_metrics metrics;
    /* The bold pair does not change the layout, line width, or carriage position. */
    tkui_text_layout *emphasis;
    tkui_text_metrics emphasis_metrics;
    size_t first, last;
    int x, width, selected, paired, diagnostic, guide, invisible, hint, replacement, composition;
    tkui_color color;
} code_run;

/** @brief A real string strip or CodeLens with a continuous range of fragments. */
typedef struct code_row
{
    tkui_text_layout *number, *marker;
    tkui_text_metrics number_metrics, marker_metrics;
    size_t line, first, last, begin_run, end_run;
    int y, height, baseline, end_x, current, breakpoint, diff, lens, newline_selected, hidden_left;
    int fold; /**< 0 - no button, 1 - expanded, 2 - collapsed. */
} code_row;

/** @brief An independent snapshot containing only the visible part of the document. */
struct tkui_code_view
{
    tkui_core_rect bounds, inside;
    tkui_code_theme colors;
    tkui_theme focus_theme;
    float focus_scale; /**< Physical pixels per DIP, or zero when no normal-mode glow is needed. */
    tkui_color space_dot; /**< The color of the dot space without the highlight. */
    code_row *rows;
    code_run *runs;
    tkui_core_rect *carets;
    size_t row_count, row_capacity, run_count, run_capacity, caret_count;
    size_t page_rows, page_columns;
    int caret_visible; /**< The flashing phase does not affect the layouts and geometry of the IME. */
    int origin, marker_edge, fold_edge, cell, ascent, descent, padding, radius;
    int fold_size,
        fold_stroke; /**< The geometry of the rollover mark in physical pixels, with DPI included. */
    int space_size, tab_head, tab_stroke; /**< The size of the markers with DPI. */
};

/** @brief Annotation index with the maximum end of the range among previous records. */
typedef struct code_annotation_entry
{
    const tkui_code_annotation *annotation;
    size_t reach;
} code_annotation_entry;

/** @brief The current row preparation status; does not save pointers in the finished frame. */
typedef struct code_builder
{
    tkui_code_view *view;
    const tkui_code_view_options *options;
    code_row *row;
    size_t pair[2], column;
    const tkui_code_annotation **marks;
    code_annotation_entry *annotation_index;
    size_t mark_count, mark_capacity;
    int x, leading;
} code_builder;

/**
 * @brief Compares index records by start, maintaining the order of equal starts.
 * @param left A borrowed record of the same index array, not NULL.
 * @param right A borrowed record of the same index array, not NULL.
 * @return A negative number, zero or positive number in the order of entry.
 */
static int code_compare_annotation(const void *left, const void *right)
{
    const tkui_code_annotation *a = ((const code_annotation_entry *)left)->annotation;
    const tkui_code_annotation *b = ((const code_annotation_entry *)right)->annotation;
    if (a->first != b->first)
    {
        return a->first < b->first ? -1 : 1;
    }
    return (a > b) - (a < b);
}

/**
 * @brief Restores the original order of intersecting annotations.
 * @param left A borrowed pointer to an element of the source array, not NULL.
 * @param right A borrowed pointer to an element of the same array, not NULL.
 * @return Negative number, zero or positive number in the order of origin.
 */
static int code_compare_mark(const void *left, const void *right)
{
    const tkui_code_annotation *a = *(const tkui_code_annotation *const *)left;
    const tkui_code_annotation *b = *(const tkui_code_annotation *const *)right;
    return (a > b) - (a < b);
}

/**
 * @brief Indexes large annotation sets to find intersections of visible lines.
 * @param b Changing preparation context; parameters checked, index not yet created.
 * @return OK or MEMORY; short sets use direct override without new memory.
 */
static tkui_status code_index_annotations(code_builder *b)
{
    const tkui_code_view_options *o = b->options;
    size_t i, reach = 0;
    int sorted = 1;
    if (o->annotation_count < 32)
    {
        return TKUI_OK;
    }
    if (o->annotation_count > SIZE_MAX / sizeof(*b->annotation_index))
    {
        return TKUI_ERROR_MEMORY;
    }
    b->annotation_index =
        (code_annotation_entry *)tkui_alloc(o->annotation_count * sizeof(*b->annotation_index));
    if (!b->annotation_index)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < o->annotation_count; ++i)
    {
        b->annotation_index[i].annotation = &o->annotations[i];
        if (i && o->annotations[i - 1].first > o->annotations[i].first)
        {
            sorted = 0;
        }
    }
    if (!sorted)
    {
        /* Diagnostics services often already return ranges in document order. */
        qsort(b->annotation_index,
              o->annotation_count,
              sizeof(*b->annotation_index),
              code_compare_annotation);
    }
    for (i = 0; i < o->annotation_count; ++i)
    {
        const tkui_code_annotation *a = b->annotation_index[i].annotation;
        size_t end = a->first;
        if ((a->kind == TKUI_CODE_ANNOTATION_ERROR || a->kind == TKUI_CODE_ANNOTATION_WARNING) &&
            a->last > end)
        {
            end = a->last;
        }
        reach = reach > end ? reach : end;
        b->annotation_index[i].reach = reach;
    }
    return TKUI_OK;
}

/**
 * @brief Selects a maximum of two physical dimensions.
 * @param a First size.
 * @param b Second size.
 * @return Big size.
 */
static int code_max(int a, int b)
{
    return a > b ? a : b;
}

/**
 * @brief Selects at least two physical dimensions.
 * @param a First size.
 * @param b Second size.
 * @return Smaller size.
 */
static int code_min(int a, int b)
{
    return a < b ? a : b;
}

/**
 * @brief Bounds the rectangle with the semi-closed borders of the second rectangle.
 * @param a The source geometry in physical pixels.
 * @param b Cut-off limit in the same system.
 * @return Intersect; the gap is of zero size.
 */
static tkui_core_rect code_clip(tkui_core_rect a, tkui_core_rect b)
{
    a.left = code_max(a.left, b.left);
    a.top = code_max(a.top, b.top);
    a.right = code_max(a.left, code_min(a.right, b.right));
    a.bottom = code_max(a.top, code_min(a.bottom, b.bottom));
    return a;
}

/**
 * @brief Releases the nested list commands, saving the owner's own memory.
 * @param view A modifiable snapshot with all partially created fragments; not NULL.
 * @return Returns nothing; frame references become invalid.
 */
static void code_clear(tkui_code_view *view)
{
    size_t index;
    for (index = 0; index < view->run_count; ++index)
    {
        tkui_text_layout_destroy(view->runs[index].layout);
        tkui_text_layout_destroy(view->runs[index].emphasis);
    }
    for (index = 0; index < view->row_count; ++index)
    {
        tkui_text_layout_destroy(view->rows[index].marker);
        tkui_text_layout_destroy(view->rows[index].number);
    }
    tkui_free(view->rows);
    tkui_free(view->runs);
    tkui_free(view->carets);
}

/**
 * @brief Creates an empty drawing list for the visible area of the editor.
 * @param result Exit of ownership; not NULL, reset on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_code_view_create(tkui_code_view **result)
{
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = (tkui_code_view *)tkui_alloc(sizeof(**result));
    return *result ? TKUI_OK : TKUI_ERROR_MEMORY;
}

/**
 * @brief Releases the frame and its layouts.
 * @param view The transmitted frame is either NULL.
 * @return Returns nothing; the fonts and the document are owned by the owner.
 */
void tkui_code_view_destroy(tkui_code_view *view)
{
    if (view)
    {
        code_clear(view);
        tkui_free(view);
    }
}

/**
 * @brief Increases the command array geometrically with overflow check.
 * @param items The previous common allocator array or NULL.
 * @param count The number of items already written.
 * @param capacity Input and output capacity in elements, not NULL.
 * @param stride The size of one item in bytes.
 * @return Area for the next command, or NULL with previous memory retained.
 */
static void *code_grow(void *items, size_t count, size_t *capacity, size_t stride)
{
    size_t next;
    void *fresh;
    if (count < *capacity)
    {
        return items;
    }
    next = *capacity ? *capacity * 2 : 16;
    if (next <= *capacity || next > SIZE_MAX / stride)
    {
        return NULL;
    }
    fresh = tkui_alloc(next * stride);
    if (fresh)
    {
        if (count)
        {
            memcpy(fresh, items, count * stride);
        }
        tkui_free(items);
        *capacity = next;
    }
    return fresh;
}

/**
 * @brief Prepares a non-changeable text pattern and measures the source baseline.
 * @param font Borrowed font; not NULL.
 * @param text Borrowed single-line UTF-8 string; not NULL.
 * @param layout Output of the possessing layout; not NULL.
 * @param metrics Output physical size; not NULL.
 * @return OK, MEMORY or FORMAT.
 */
static tkui_status code_shape(tkui_text_font *font,
                              const char *text,
                              tkui_text_layout **layout,
                              tkui_text_metrics *metrics)
{
    tkui_text_status status = tkui_text_layout_create(font, text, TKUI_TEXT_LTR, layout);
    if (status != TKUI_TEXT_OK)
    {
        return status == TKUI_TEXT_MEMORY ? TKUI_ERROR_MEMORY : TKUI_ERROR_FORMAT;
    }
    tkui_text_layout_metrics(*layout, metrics);
    return TKUI_OK;
}

/**
 * @brief Finds the token containing the byte, and for a space, the beginning of the next token.
 * @param o Borrowing unchangeable sorted tokens, not NULL.
 * @param offset Absolute UTF-8 position.
 * @param limit The entry boundary of the fragment; reduced at the next token change.
 * @return Built-in or custom category or PLAIN for invalid identifier.
 */
static tkui_code_token_kind code_token(const tkui_code_view_options *o,
                                       size_t offset,
                                       size_t *limit)
{
    size_t lo = 0, hi = o->span_count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (o->spans[mid].end <= offset)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }
    if (lo < o->span_count)
    {
        const tkui_code_span *span = &o->spans[lo];
        size_t edge = offset < span->start ? span->start : span->end;
        if (edge < *limit)
        {
            *limit = edge;
        }
        if (offset >= span->start && tkui_code_token_kind_valid(span->kind))
        {
            return span->kind;
        }
    }
    return TKUI_CODE_TOKEN_PLAIN;
}

/**
 * @brief Allows the user category through the theme style and selected overrides.
 * @param b Borrowing context of preparation, not NULL; table checked and sorted.
 * @param kind A built-in or custom category.
 * @return Fragment style; unregistered category uses PLAIN.
 */
static tkui_code_token_style code_token_style(const code_builder *b, tkui_code_token_kind kind)
{
    const tkui_code_view_options *o = b->options;
    tkui_code_token_style style;
    if (kind >= TKUI_CODE_TOKEN_PLAIN && kind < TKUI_CODE_TOKEN_COUNT)
    {
        return b->view->colors.tokens[kind];
    }
    const tkui_code_token_style_entry *entry =
        tkui_code_token_style_find(o->token_styles, o->token_style_count, kind);
    if (!entry)
    {
        return b->view->colors.tokens[TKUI_CODE_TOKEN_PLAIN];
    }
    style = b->view->colors.tokens[entry->fallback];
    if ((entry->override_mask & TKUI_CODE_TOKEN_STYLE_COLOR) && o->enabled && !o->high_contrast)
    {
        style.color = entry->style.color;
    }
    if (entry->override_mask & TKUI_CODE_TOKEN_STYLE_BOLD)
    {
        style.bold = entry->style.bold;
    }
    if (entry->override_mask & TKUI_CODE_TOKEN_STYLE_ITALIC)
    {
        style.italic = entry->style.italic;
    }
    return style;
}

/**
 * @brief Truncates the single-line fragment to the nearest border of the annotation or highlight.
 * @param limit A variable upper limit, not NULL.
 * @param at Start of the current fragment.
 * @param edge The boundary of the semantic range.
 * @return Does not return anything; maintains strictly positive promotion.
 */
static void code_edge(size_t *limit, size_t at, size_t edge)
{
    if (edge > at && edge < *limit)
    {
        *limit = edge;
    }
}

/**
 * @brief Finds the first selection that ends not earlier than the specified byte.
 * @param doc A borrowed document with ordered non-intersecting selections, not NULL.
 * @param at The visible area boundary in UTF-8 bytes.
 * @return First candidate index or number of allocations.
 */
static size_t code_first_selection(const tkui_code_document *doc, size_t at)
{
    size_t lo = 0, hi = tkui_code_document_selection_count(doc);
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        tkui_code_selection s = tkui_code_document_selection(doc, mid);
        if (s.anchor < at && s.caret < at)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }
    return lo;
}

/**
 * @brief Collects color, highlight, bold pair, diagnostics, and fragment boundary.
 * @param b Preparation context; not NULL.
 * @param run A modifiable command with a known first; not NULL.
 * @param limit Input and output of the final byte of the fragment; not NULL.
 * @return Drawing index from 0 to 3.
 */
static unsigned code_attributes(const code_builder *b, code_run *run, size_t *limit)
{
    const tkui_code_view_options *o = b->options;
    size_t at = run->first, index;
    tkui_code_token_kind kind = code_token(o, at, limit);
    tkui_code_token_style style = code_token_style(b, kind);
    for (index = code_first_selection(o->document, at);
         index < tkui_code_document_selection_count(o->document);
         ++index)
    {
        tkui_code_selection s = tkui_code_document_selection(o->document, index);
        size_t lo = s.anchor < s.caret ? s.anchor : s.caret;
        size_t hi = s.anchor < s.caret ? s.caret : s.anchor;
        code_edge(limit, at, lo);
        code_edge(limit, at, hi);
        if (at >= lo && at < hi)
        {
            run->selected = 1;
        }
        if (hi > at)
        {
            break;
        }
    }
    for (index = 0; index < b->mark_count; ++index)
    {
        const tkui_code_annotation *mark = b->marks[index];
        code_edge(limit, at, mark->first);
        if (mark->kind == TKUI_CODE_ANNOTATION_ERROR || mark->kind == TKUI_CODE_ANNOTATION_WARNING)
        {
            code_edge(limit, at, mark->last);
            if (at >= mark->first && at < mark->last)
            {
                run->diagnostic = mark->kind;
            }
        }
    }
    for (index = 0; index < 2; ++index)
    {
        code_edge(limit, at, b->pair[index]);
        if (at == b->pair[index])
        {
            run->paired = 1;
            code_edge(limit, at, at + 1);
        }
    }
    run->color = run->selected ? b->view->colors.selection_text : style.color;
    /* A pair of brackets preserves the syntax or highlight color on the original background. */
    return (unsigned)(!!style.bold + 2 * !!style.italic);
}

/**
 * @brief Reserves the next command in the edit list.
 * @param b The context of the current visible string, not NULL.
 * @param at The byte that owns the start of the command.
 * @return The command to fill or NULL on memory failure.
 */
static code_run *code_add_run(code_builder *b, size_t at)
{
    tkui_code_view *v = b->view;
    code_run *items =
        (code_run *)code_grow(v->runs, v->run_count, &v->run_capacity, sizeof(*items));
    code_run *run;
    if (!items)
    {
        return NULL;
    }
    v->runs = items;
    run = &items[v->run_count++];
    run->first = at;
    run->last = at;
    run->x = b->x;
    return run;
}

/**
 * @brief Considers the protrusions of the fragment above and below the overall baseline.
 * @param row A modifiable string, not NULL; height as long as it stores the distance below the baseline.
 * @param metrics Metrics of the next fragment, not NULL.
 * @return Returns nothing; accumulates the string size.
 */
static void code_extent(code_row *row, const tkui_text_metrics *metrics)
{
    row->baseline = code_max(row->baseline, metrics->baseline_y);
    row->height = code_max(row->height, metrics->height - metrics->baseline_y);
}

/**
 * @brief Prepares a single-line caption in the specified width, displaying indents with one space.
 * @param font Borrower; not NULL.
 * @param text Borrowing UTF-8 annotation or composition, not NULL.
 * @param width The maximum visible width in physical pixels.
 * @param layout The owner output of the layout; not NULL.
 * @param metrics Output metric; not NULL.
 * @return OK or format/memory error; invisible tail of long annotation is skipped.
 */
static tkui_status code_label(tkui_text_font *font,
                              const char *text,
                              int width,
                              tkui_text_layout **layout,
                              tkui_text_metrics *metrics)
{
    char local[256], *copy = local;
    size_t limit = (size_t)code_min(65532, code_max(0, width) * 8 + 128), length = 0, i = 0,
           used = 0;
    tkui_text_status status;
    int truncated;
    while (length < limit && text[length])
    {
        ++length;
    }
    if (length + 4 > sizeof(local))
    {
        copy = (char *)tkui_alloc(length + 4);
        if (!copy)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    while (i < length)
    {
        uint32_t scalar;
        size_t bytes =
            tkui_utf8_decode_scalar((const unsigned char *)text + i, length - i, &scalar);
        if (!bytes)
        {
            break;
        }
        if (scalar < 32 || (scalar >= 127 && scalar <= 159) || scalar == 0x2028 || scalar == 0x2029)
        {
            copy[used++] = ' ';
        }
        else
        {
            memcpy(copy + used, text + i, bytes);
            used += bytes;
        }
        i += bytes;
    }
    if (text[i])
    {
        memcpy(copy + used, "…", 3);
        used += 3;
    }
    copy[used] = 0;
    status = tkui_text_layout_create_ellipsized(
        font, copy, TKUI_TEXT_LTR, code_max(0, width), layout, &truncated);
    if (copy != local)
    {
        tkui_free(copy);
    }
    if (status != TKUI_TEXT_OK)
    {
        return status == TKUI_TEXT_MEMORY ? TKUI_ERROR_MEMORY : TKUI_ERROR_FORMAT;
    }
    tkui_text_layout_metrics(*layout, metrics);
    return TKUI_OK;
}

/**
 * @brief Outputs virtual text to the appropriate byte without changing the document offset.
 * @param b Borrowed state of the layout, not NULL.
 * @param at The source byte for the hit test on the virtual label.
 * @param text Single-line UTF-8 with zero, not NULL.
 * @return OK or memory or format error.
 */
static tkui_status code_hint(code_builder *b, size_t at, const char *text)
{
    code_run *run = code_add_run(b, at);
    tkui_status status;
    if (!run)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = code_label(b->options->fonts[0],
                        text,
                        b->view->inside.right - b->x - b->view->cell,
                        &run->layout,
                        &run->metrics);
    if (status == TKUI_OK)
    {
        run->hint = 1;
        run->color = b->view->colors.hint;
        run->x += b->view->cell / 2;
        run->width = run->metrics.advance;
        b->x += run->width + b->view->cell;
        code_extent(b->row, &run->metrics);
    }
    return status;
}

/**
 * @brief Detects control characters that the text engine does not place in the string.
 * @param doc Borrowed document, not NULL.
 * @param at The limit of the UTF-8 scalar in the document.
 * @param first The first byte of the scalar.
 * @return 1 for the control character or Unicode separator, otherwise 0.
 */
static int code_control(const tkui_code_document *doc, size_t at, unsigned char first)
{
    unsigned char data[3] = { 0 };
    if (first < 32 || first == 127)
    {
        return 1;
    }
    if (first == 0xc2 || first == 0xe2)
    {
        tkui_code_document_read(doc, at, (char *)data, sizeof(data));
        return (first == 0xc2 && data[1] <= 0x9f) ||
               (first == 0xe2 && data[1] == 0x80 && (data[2] == 0xa8 || data[2] == 0xa9));
    }
    return 0;
}

/**
 * @brief Collects the fragment and fat pair, preserving the original geometry of the graph.
 * @param b The context of the visible array, not NULL.
 * @param run A fillable command with set colors, not NULL.
 * @param limit Maximum limit of semantic range.
 * @param face The selected drawing index is 0..3.
 * @return OK or memory/format error; on success advances byte and screen column.
 */
static tkui_status code_source_run(code_builder *b, code_run *run, size_t limit, unsigned face)
{
    const tkui_code_view_options *o = b->options;
    const tkui_code_document *doc = o->document;
    size_t at = run->first, next = tkui_code_document_next(doc, at), end = next, count = 1;
    char local[513], *scratch = local, current;
    tkui_status status = TKUI_OK;
    int control;
    int quota = code_min(64, 1 + (b->view->inside.right - b->x) / b->view->cell);
    tkui_code_document_read(doc, at, &current, 1);
    control = code_control(doc, at, (unsigned char)current);
    if (next == at)
    {
        return TKUI_ERROR_FORMAT;
    }
    if ((current == ' ' || current == '\t') && next == at + 1)
    {
        size_t cells =
            current == '\t' ? (size_t)o->tab_width - b->column % (size_t)o->tab_width : 1;
        run->guide =
            b->leading && o->show_guides && b->column && b->column % (size_t)o->tab_width == 0;
        run->invisible = o->show_whitespace ? current : 0;
        run->width = (int)cells * b->view->cell;
        b->column += cells;
    }
    else
    {
        b->leading = 0;
        while (!control && end < limit && count < (size_t)quota && end - at < sizeof(local) - 8)
        {
            char first;
            size_t candidate;
            tkui_code_document_read(doc, end, &first, 1);
            /* Brackets are always separate: the inclusion of a pair does not change the kerning of neighboring graphs. */
            if (first == ' ' || strchr("()[]{}", current) || strchr("()[]{}", first) ||
                code_control(doc, end, (unsigned char)first))
            {
                break;
            }
            candidate = tkui_code_document_next(doc, end);
            if (candidate <= end || candidate > limit || candidate - at > sizeof(local) - 1)
            {
                break;
            }
            end = candidate;
            ++count;
        }
        if (end - at >= 65536 || control)
        {
            /* The visible substituent preserves the input/output of the source grapheme for cart and deletion. */
            memcpy(local, "\xef\xbf\xbd", 4);
            run->replacement = 1;
        }
        else
        {
            if (end - at >= sizeof(local))
            {
                scratch = (char *)tkui_alloc(end - at + 1);
                if (!scratch)
                {
                    return TKUI_ERROR_MEMORY;
                }
            }
            tkui_code_document_read(doc, at, scratch, end - at);
            scratch[end - at] = 0;
        }
        status = code_shape(
            o->fonts[face] ? o->fonts[face] : o->fonts[0], scratch, &run->layout, &run->metrics);
        if (status == TKUI_OK && run->paired && tkui_text_font_is_bold(o->fonts[face | 1u]))
        {
            /* A separate drawing only changes the ink, not the position of the adjacent text. */
            status =
                code_shape(o->fonts[face | 1u], scratch, &run->emphasis, &run->emphasis_metrics);
        }
        if (scratch != local)
        {
            tkui_free(scratch);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        code_extent(b->row, &run->metrics);
        if (run->emphasis)
        {
            code_extent(b->row, &run->emphasis_metrics);
        }
        run->width = code_max(1, run->metrics.advance);
        b->column += count;
    }
    run->last = end;
    b->x += run->width;
    return status;
}

/**
 * @brief Moves from the top row inside the envelope to the envelope header.
 * @param o A snapshot of the document and nested ranges, not NULL.
 * @param line The requested first line of the document.
 * @return The visible header number of the outermost envelope or source string.
 */
static size_t code_fold_header(const tkui_code_view_options *o, size_t line)
{
    size_t index, result = line;
    for (index = 0; index < o->annotation_count; ++index)
    {
        const tkui_code_annotation *a = &o->annotations[index];
        if (a->kind == TKUI_CODE_ANNOTATION_FOLD && a->collapsed)
        {
            size_t start = tkui_code_document_line_at(o->document, a->first);
            size_t last = tkui_code_document_line_at(o->document, a->last);
            if (start < result && line <= last)
            {
                result = start;
            }
        }
    }
    return result;
}

/**
 * @brief Adds a new visible string bar or CodeLens.
 * @param b The frame context is changeable, not NULL.
 * @param line The line number, starting from zero.
 * @param y The top edge in pixels.
 * @return A string to store fragments or NULL on memory failure.
 */
static code_row *code_add_row(code_builder *b, size_t line, int y)
{
    tkui_code_view *v = b->view;
    code_row *items =
        (code_row *)code_grow(v->rows, v->row_count, &v->row_capacity, sizeof(*items));
    if (!items)
    {
        return NULL;
    }
    v->rows = items;
    b->row = &items[v->row_count++];
    b->row->line = line;
    b->row->begin_run = v->run_count;
    b->row->y = y;
    b->row->baseline = v->ascent;
    b->row->height = v->descent;
    b->x = v->origin;
    b->column = b->options->first_column;
    b->leading = !b->column;
    return b->row;
}

/**
 * @brief Completes the calculation of the baseline and total vertical row size.
 * @param b Layout context with non-zero current row.
 * @return The coordinate of the next row in physical pixels.
 */
static int code_finish_row(code_builder *b)
{
    code_row *r = b->row;
    r->end_run = b->view->run_count;
    r->end_x = b->x;
    r->height += r->baseline + 2;
    ++r->baseline;
    return r->y + r->height;
}

/**
 * @brief Forms a visible string, selecting annotations through the range index if available.
 * @param b The drawing list context, not NULL.
 * @param line The source row number.
 * @param y Input and output of the next screen coordinate, not NULL.
 * @param next The output of the next visible row number, including the rollbacks, is not NULL.
 * @return OK or layout/memory error.
 */
static tkui_status code_line(code_builder *b, size_t line, int *y, size_t *next)
{
    const tkui_code_view_options *o = b->options;
    const tkui_code_document *doc = o->document;
    size_t row_start = tkui_code_document_line_start(doc, line);
    size_t end = tkui_code_document_line_end(doc, line);
    size_t at = tkui_code_document_offset(doc, line, o->first_column), index;
    tkui_status status;
    char number[32];
    int fold = 0;
    code_row *row;
    size_t primary = tkui_code_document_selection(doc, 0).caret;
    *next = line + 1;
    b->mark_count = 0;
    index = 0;
    if (b->annotation_index)
    {
        size_t hi = o->annotation_count;
        /* The prefix maximum preserves the diagnostics that started above the current line. */
        while (index < hi)
        {
            size_t mid = index + (hi - index) / 2;
            if (b->annotation_index[mid].reach < row_start)
            {
                index = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
    }
    for (; index < o->annotation_count; ++index)
    {
        const tkui_code_annotation *a =
            b->annotation_index ? b->annotation_index[index].annotation : &o->annotations[index];
        int ranged =
            a->kind == TKUI_CODE_ANNOTATION_ERROR || a->kind == TKUI_CODE_ANNOTATION_WARNING;
        if (b->annotation_index && a->first > end)
        {
            break;
        }
        if (a->first <= end && (a->first >= row_start || (ranged && a->last > row_start)))
        {
            const tkui_code_annotation **items = (const tkui_code_annotation **)code_grow(
                b->marks, b->mark_count, &b->mark_capacity, sizeof(*items));
            if (!items)
            {
                return TKUI_ERROR_MEMORY;
            }
            b->marks = items;
            b->marks[b->mark_count++] = a;
        }
    }
    if (b->annotation_index && b->mark_count > 1)
    {
        /* The priority and order of the diagnostics CodeLens sets the source array, not the index. */
        qsort(b->marks, b->mark_count, sizeof(*b->marks), code_compare_mark);
    }
    for (index = 0; index < b->mark_count && *y < b->view->inside.bottom; ++index)
    {
        const tkui_code_annotation *a = b->marks[index];
        if (a->kind == TKUI_CODE_ANNOTATION_LENS && a->first >= row_start && a->first <= end &&
            a->text)
        {
            row = code_add_row(b, line, *y);
            if (!row)
            {
                return TKUI_ERROR_MEMORY;
            }
            row->lens = 1;
            row->first = row->last = a->first;
            status = code_hint(b, a->first, a->text);
            if (status != TKUI_OK)
            {
                return status;
            }
            *y = code_finish_row(b);
        }
    }
    if (*y >= b->view->inside.bottom)
    {
        return TKUI_OK;
    }
    row = code_add_row(b, line, *y);
    if (!row)
    {
        return TKUI_ERROR_MEMORY;
    }
    row->first = at;
    if (o->first_column)
    {
        b->column = tkui_code_document_visual_column(doc, at);
    }
    row->hidden_left = at == end && tkui_code_document_column(doc, at) < o->first_column;
    snprintf(number, sizeof(number), "%llu", (unsigned long long)line + 1);
    status = code_shape(o->fonts[0], number, &row->number, &row->number_metrics);
    if (status != TKUI_OK)
    {
        return status;
    }
    for (index = 0; index < b->mark_count; ++index)
    {
        const tkui_code_annotation *a = b->marks[index];
        if (a->kind == TKUI_CODE_ANNOTATION_FOLD)
        {
            size_t after = tkui_code_document_line_at(doc, a->last) + 1;
            fold = 1;
            if (a->collapsed && after > *next)
            {
                *next = after;
                fold = 2;
            }
        }
        if (a->kind == TKUI_CODE_ANNOTATION_BREAKPOINT)
        {
            row->breakpoint = 1;
        }
        if (a->kind == TKUI_CODE_ANNOTATION_DIFF)
        {
            row->diff = 1;
        }
        if (a->kind == TKUI_CODE_ANNOTATION_MARKER && a->text && !row->marker)
        {
            status = code_label(o->fonts[0],
                                a->text,
                                b->view->marker_edge - b->view->inside.left,
                                &row->marker,
                                &row->marker_metrics);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    for (index = code_first_selection(doc, row_start);
         index < tkui_code_document_selection_count(doc);
         ++index)
    {
        tkui_code_selection s = tkui_code_document_selection(doc, index);
        if (s.anchor > end && s.caret > end)
        {
            break;
        }
        if (s.caret >= row_start && s.caret <= end)
        {
            row->current = 1;
        }
        if ((s.anchor <= end && s.caret > end) || (s.caret <= end && s.anchor > end))
        {
            row->newline_selected = 1;
        }
    }
    while (!row->hidden_left && b->x < b->view->inside.right)
    {
        code_run *run;
        size_t limit = end;
        unsigned face;
        char first;
        for (index = 0; index < b->mark_count && b->x < b->view->inside.right; ++index)
        {
            const tkui_code_annotation *a = b->marks[index];
            if (a->kind == TKUI_CODE_ANNOTATION_INLAY && a->first == at && a->text)
            {
                status = code_hint(b, at, a->text);
                if (status != TKUI_OK)
                {
                    return status;
                }
            }
        }
        if (o->preedit && *o->preedit && at == primary && b->x < b->view->inside.right)
        {
            status = code_hint(b, at, o->preedit);
            if (status != TKUI_OK)
            {
                return status;
            }
            run = &b->view->runs[b->view->run_count - 1];
            /* The composition occupies the actual width of the text and ends at the main carriage. */
            run->composition = 1;
            run->x -= b->view->cell / 2;
            run->color = b->view->colors.tokens[TKUI_CODE_TOKEN_PLAIN].color;
            b->x -= b->view->cell;
        }
        if (at >= end || b->x >= b->view->inside.right)
        {
            break;
        }
        run = code_add_run(b, at);
        if (!run)
        {
            return TKUI_ERROR_MEMORY;
        }
        face = code_attributes(b, run, &limit);
        tkui_code_document_read(doc, at, &first, 1);
        if (!fold && first == '{')
        {
            tkui_code_token_kind kind = tkui_code_token_base(
                o->token_styles, o->token_style_count, code_token(o, at, &limit));
            if (kind != TKUI_CODE_TOKEN_STRING && kind != TKUI_CODE_TOKEN_COMMENT)
            {
                fold = 1;
            }
        }
        status = code_source_run(b, run, limit, face);
        if (status != TKUI_OK)
        {
            return status;
        }
        at = run->last;
    }
    row->last = at;
    row->newline_selected = row->newline_selected && !row->hidden_left && at == end;
    if (fold)
    {
        /* The character is constructed by geometry: the selected font should not change the appearance of the button. */
        row->fold = fold;
        if (fold == 2 && b->x < b->view->inside.right)
        {
            status = code_hint(b, at, "…");
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    *y = code_finish_row(b);
    return TKUI_OK;
}

/**
 * @brief Finds a pair of brackets in the specified range, excluding string tokens and comments.
 * @param o Borrowing document, tokens and table of their base categories, not NULL.
 * @param at The position of the cart in UTF-8 bytes, including EOF.
 * @param start The lower limit of the search in bytes, no more than finish.
 * @param finish Excluded upper limit, no longer than the document length.
 * @param budget The maximum search distance in bytes; SIZE_MAX removes the limitation.
 * @param pair Required output of two offsets; if no pair is found, gets SIZE_MAX.
 * @return 1 if match found, otherwise 0; no memory is allocated.
 */
int tkui_code_view_match_bracket(const tkui_code_view_options *o,
                                 size_t at,
                                 size_t start,
                                 size_t finish,
                                 size_t budget,
                                 size_t pair[2])
{
    const tkui_code_document *doc = o->document;
    size_t n = tkui_code_document_length(doc);
    const char *brackets = "()[]{}", *which;
    char value = 0, partner;
    size_t cursor, depth = 1, limit = n;
    int forward;
    pair[0] = SIZE_MAX;
    pair[1] = SIZE_MAX;
    if (at < start || at > finish)
    {
        return 0;
    }
    tkui_code_document_read(doc, at, &value, 1);
    which = value ? strchr(brackets, value) : NULL;
    if (!which && at > start)
    {
        --at;
        tkui_code_document_read(doc, at, &value, 1);
        which = value ? strchr(brackets, value) : NULL;
    }
    if (which)
    {
        tkui_code_token_kind kind =
            tkui_code_token_base(o->token_styles, o->token_style_count, code_token(o, at, &limit));
        if (kind == TKUI_CODE_TOKEN_STRING || kind == TKUI_CODE_TOKEN_COMMENT)
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
    forward = ((which - brackets) % 2) == 0;
    partner = which[forward ? 1 : -1];
    cursor = forward ? at + 1 : at;
    /* Invisible tail of very long string is not included in search when preparing viewport. */
    if (finish > cursor && finish - cursor > budget)
    {
        finish = cursor + budget;
    }
    if (cursor > start && cursor - start > budget)
    {
        start = cursor - budget;
    }
    while (forward ? cursor < finish : cursor > start)
    {
        char data[256];
        size_t available = forward ? finish - cursor : cursor - start;
        size_t count = available < sizeof(data) ? available : sizeof(data), index;
        size_t base = forward ? cursor : cursor - count;
        if (tkui_code_document_read(doc, base, data, count) != count)
        {
            return 0;
        }
        for (index = 0; index < count; ++index)
        {
            size_t pos = forward ? index : count - 1 - index;
            char candidate = data[pos];
            if (candidate == value || candidate == partner)
            {
                tkui_code_token_kind kind = tkui_code_token_base(
                    o->token_styles, o->token_style_count, code_token(o, base + pos, &limit));
                if (kind == TKUI_CODE_TOKEN_STRING || kind == TKUI_CODE_TOKEN_COMMENT)
                {
                    continue;
                }
                if (candidate == value)
                {
                    ++depth;
                }
                else if (--depth == 0)
                {
                    pair[0] = at;
                    pair[1] = base + pos;
                    return 1;
                }
            }
        }
        cursor = forward ? base + count : base;
    }
    return 0;
}

/**
 * @brief Looks for a highlighted pair within the visible frame with a working limit.
 * @param b Frame training context, not NULL; gets offset pairs or SIZE_MAX.
 * @param top The top visible logical string.
 * @return Returns nothing; search uses the same algorithm as navigation.
 */
static void code_brackets(code_builder *b, size_t top)
{
    const tkui_code_document *doc = b->options->document;
    size_t bottom = top + b->view->page_rows + 2;
    tkui_code_view_match_bracket(b->options,
                                 tkui_code_document_selection(doc, 0).caret,
                                 tkui_code_document_line_start(doc, top),
                                 tkui_code_document_line_start(doc, bottom),
                                 65536,
                                 b->pair);
}

/**
 * @brief Calculates the geometry of the field, the default string, and the space markers.
 * @param v An empty frame with checked borders, not NULL.
 * @param o Verified parameters, not NULL.
 * @return OK or font preparation error.
 */
static tkui_status code_dimensions(tkui_code_view *v, const tkui_code_view_options *o)
{
    tkui_text_layout *sample = NULL;
    tkui_text_metrics m;
    int width, height, digits = 1, marker, gutter, padding, metric, inset;
    size_t lines = tkui_code_document_line_count(o->document);
    unsigned face;
    tkui_status status = code_shape(o->fonts[0], "0", &sample, &m);
    if (status != TKUI_OK)
    {
        return status;
    }
    v->cell = code_max(1, m.advance);
    tkui_text_layout_destroy(sample);
    for (face = 0; face < 4; ++face)
    {
        if (o->fonts[face])
        {
            status = code_shape(o->fonts[face], "Ágj", &sample, &m);
            if (status != TKUI_OK)
            {
                return status;
            }
            v->ascent = code_max(v->ascent, m.baseline_y);
            v->descent = code_max(v->descent, m.height - m.baseline_y);
            tkui_text_layout_destroy(sample);
        }
    }
    while (lines >= 10)
    {
        ++digits;
        lines /= 10;
    }
    width = v->bounds.right - v->bounds.left;
    height = v->bounds.bottom - v->bounds.top;
    padding = o->style && !o->high_contrast && (o->style->override_mask & TKUI_STYLE_PADDING)
                  ? o->style->padding
                  : 4;
    v->padding = code_min(32767, (int)(padding * o->scale + 0.5));
    v->radius =
        (int)((o->style && !o->high_contrast && (o->style->override_mask & TKUI_STYLE_RADIUS)
                   ? o->style->radius
                   : o->theme->radius) *
                  o->scale +
              0.5);
    v->radius = code_min(v->radius, code_min(width, height) / 2);
    v->fold_size = code_max(7, (int)(9 * o->scale + 0.5));
    v->fold_stroke = code_max(1, (int)(o->scale + 0.5));
    v->space_size = code_max(1, (int)(2 * o->scale + 0.5));
    v->tab_head = code_max(2, (int)(3 * o->scale + 0.5));
    v->tab_stroke = v->space_size;
    metric = code_max(1, v->ascent + v->descent + 2);
    inset = code_min(1, code_min(width, height) / 2);
    v->inside = v->bounds;
    v->inside.left += inset;
    v->inside.right -= inset;
    v->inside.top += inset;
    v->inside.bottom -= inset;
    /* The upper padding is reduced before the component begins to trim the available font. */
    v->inside.top += code_min(v->padding, code_max(0, (height - 2 * inset - metric) / 2));
    /* We split the markers and the wrappers; the three digit reserve saves space for short files. */
    marker = code_max(v->cell + 2, (int)(16 * o->scale + 0.5));
    gutter = marker * 2 + code_max(3, digits) * v->cell + 2 + code_min(v->padding, v->cell);
    /* In ultra-thin control, grapheme is given a place even when the field is completely hidden. */
    if (width < gutter + 2 * v->cell + 2)
    {
        gutter = 0;
        marker = 0;
    }
    v->marker_edge = v->inside.left + marker;
    v->fold_edge = v->marker_edge + marker;
    v->origin = v->inside.left + gutter +
                code_min(v->padding, code_max(0, width - gutter - v->cell - 2 * inset));
    v->page_rows = (size_t)code_max(1, (v->inside.bottom - v->inside.top) / metric);
    v->page_columns = (size_t)code_max(1, (v->inside.right - v->origin) / v->cell);
    return TKUI_OK;
}

/**
 * @brief Resolves normal, disabled, custom and system frame palettes and focus feedback.
 * @param v Target frame, not NULL.
 * @param o Validated parameters with non-null subject.
 * @return Returns nothing; writes the fragment colors, borders and space points.
 */
static void code_palette(tkui_code_view *v, const tkui_code_view_options *o)
{
    const tkui_style *style = o->style;
    unsigned mask = !o->high_contrast && style ? style->override_mask : 0, i;
    tkui_code_theme *p = &v->colors;
    tkui_theme theme = *o->theme;
    if (mask & TKUI_STYLE_BACKGROUND)
    {
        theme.surface = style->background;
    }
    if (o->palette && !o->high_contrast)
    {
        *p = *o->palette;
    }
    else
    {
        tkui_code_theme_init(p, &theme, o->high_contrast);
    }
    if (mask & TKUI_STYLE_BACKGROUND)
    {
        p->background = style->background;
    }
    if (mask & TKUI_STYLE_TEXT)
    {
        p->tokens[TKUI_CODE_TOKEN_PLAIN].color = style->text;
        p->caret = style->text;
    }
    if (o->focused && o->enabled && o->high_contrast)
    {
        p->border = tkui_core_focus_color(&theme, p->background, 1);
    }
    if (o->focused && o->enabled && !o->high_contrast)
    {
        v->focus_theme = theme;
        v->focus_scale = o->scale;
    }
    if (mask & TKUI_STYLE_BORDER)
    {
        p->border = style->border;
    }
    if (!o->enabled)
    {
        for (i = 0; i < TKUI_CODE_TOKEN_COUNT; ++i)
        {
            p->tokens[i].color = theme.disabled;
        }
        p->gutter_text = theme.disabled;
        p->hint = theme.disabled;
        p->current_line = p->background;
    }
    v->space_dot = p->hint;
    if (o->enabled && !o->high_contrast && !o->palette)
    {
        /* Spaces are less noticeable as long as the dot is visible on the active line. */
        tkui_color softened = tkui_core_color_mix(p->hint, p->background, 64);
        if (tkui_color_contrast(softened, p->background) >= 3.0 &&
            tkui_color_contrast(softened, p->current_line) >= 3.0)
        {
            v->space_dot = softened;
        }
    }
}

/**
 * @brief Creates a new frame with a temporary annotation index, keeping the old one in case of error.
 * @param view Changeable owner of snapshot; not NULL.
 * @param options Borrowed set of parameters; document, theme, and main font are required.
 * @return OK or format, argument, or memory error; if error, the previous frame is available.
 */
tkui_status tkui_code_view_prepare(tkui_code_view *view, const tkui_code_view_options *options)
{
    tkui_code_view v = { 0 };
    code_builder b = { 0 };
    size_t line, lines, i, caret_capacity = 0;
    int y;
    tkui_status status;
    if (!view || !options || !options->document || !options->fonts[0] ||
        !tkui_core_theme_valid(options->theme) ||
        (options->style && !tkui_core_style_valid(options->style)) ||
        !(options->scale > 0 && options->scale <= 512) || options->tab_width < 1 ||
        options->tab_width > 32 || (options->span_count && !options->spans) ||
        (options->annotation_count && !options->annotations) ||
        (options->token_style_count && !options->token_styles) ||
        options->token_style_count > SIZE_MAX / sizeof(*options->token_styles))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (i = 0; i < options->token_style_count; ++i)
    {
        if (!tkui_code_token_style_entry_valid(&options->token_styles[i]) ||
            (i && options->token_styles[i - 1].kind >= options->token_styles[i].kind))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    v.bounds = options->bounds;
    if (v.bounds.left < -1000000000 || v.bounds.right > 1000000000 || v.bounds.top < -1000000000 ||
        v.bounds.bottom > 1000000000 || v.bounds.right < v.bounds.left ||
        v.bounds.bottom < v.bounds.top || (int64_t)v.bounds.right - v.bounds.left > 32767 ||
        (int64_t)v.bounds.bottom - v.bounds.top > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    code_palette(&v, options);
    status = code_dimensions(&v, options);
    b.view = &v;
    b.options = options;
    lines = tkui_code_document_line_count(options->document);
    line = code_fold_header(options, options->first_line < lines ? options->first_line : lines - 1);
    y = v.inside.top;
    if (status == TKUI_OK)
    {
        status = code_index_annotations(&b);
    }
    if (status == TKUI_OK)
    {
        code_brackets(&b, line);
    }
    while (status == TKUI_OK && line < lines && y < v.inside.bottom)
    {
        size_t next;
        status = code_line(&b, line, &y, &next);
        line = next;
    }

    v.caret_visible = 1;
    if (options->enabled && options->focused)
    {
        size_t count = tkui_code_document_selection_count(options->document);
        for (i = 0; status == TKUI_OK && i < v.row_count; ++i)
        {
            const code_row *r = &v.rows[i];
            size_t j;
            if (r->lens || r->hidden_left)
            {
                continue;
            }
            for (j = code_first_selection(options->document, r->first); j < count; ++j)
            {
                tkui_code_selection s = tkui_code_document_selection(options->document, j);
                tkui_core_rect rect;
                if (s.caret > r->last && s.anchor > r->last)
                {
                    break;
                }
                if (s.caret >= r->first && s.caret <= r->last &&
                    tkui_code_view_anchor(&v, s.caret, &rect))
                {
                    tkui_core_rect *items = (tkui_core_rect *)code_grow(
                        v.carets, v.caret_count, &caret_capacity, sizeof(*items));
                    if (!items)
                    {
                        status = TKUI_ERROR_MEMORY;
                        break;
                    }
                    v.carets = items;
                    if (options->overwrite && s.anchor == s.caret)
                    {
                        tkui_core_rect next;
                        size_t byte = tkui_code_document_next(options->document, s.caret);
                        /* At the edge of the row draw an empty cell, without capturing the adjacent row. */
                        if (byte > s.caret && byte <= r->last &&
                            tkui_code_view_anchor(&v, byte, &next) && next.left != rect.left)
                        {
                            rect.right = code_max(rect.left, next.left);
                            rect.left = code_min(rect.left, next.left);
                        }
                        else
                        {
                            rect.right = rect.left + code_min(v.cell, v.inside.right - rect.left);
                        }
                        rect.top = code_max(rect.top,
                                            rect.bottom - code_max(1, (int)(options->scale + 0.5)));
                    }
                    v.carets[v.caret_count++] = rect;
                }
            }
        }
    }
    tkui_free(b.marks);
    tkui_free(b.annotation_index);
    if (status == TKUI_OK)
    {
        code_clear(view);
        *view = v;
    }
    else
    {
        code_clear(&v);
    }
    return status;
}

/**
 * @brief Gets the coordinate of the byte boundary within the prepared fragment.
 * @param run Borrowed non-virtual fragment, not NULL.
 * @param byte The boundary of the UTF-8 grapheme within run.
 * @param result Required output of absolute coordinate in pixels.
 * @return 1 on success, 0 inside the grapheme.
 */
static int code_position(const code_run *run, size_t byte, int *result)
{
    int x;
    if (run->layout && !run->replacement)
    {
        tkui_text_caret caret = { byte - run->first, TKUI_TEXT_DOWNSTREAM };
        if (tkui_text_grapheme_geometry(run->layout, &caret, &x) != TKUI_TEXT_OK)
        {
            return 0;
        }
        *result = run->x - run->metrics.baseline_x + x;
        return 1;
    }
    if (byte == run->first || byte == run->last)
    {
        *result = run->x + (byte == run->last ? run->width : 0);
        return 1;
    }
    return 0;
}

/**
 * @brief Changes the phase of the cart without re-processing text and selections.
 * @param view Prepared frame, not NULL; belongs to UI thread.
 * @param visible A non-zero value shows the carts at the available frame focus.
 * @return Returns nothing; the input geometry and IME are preserved.
 */
void tkui_code_view_set_caret_visible(tkui_code_view *view, int visible)
{
    view->caret_visible = !!visible;
}

/**
 * @brief Finds the IME or tooltip position by binary searching the string fragment.
 * @param view Borrowed frame; not NULL.
 * @param byte The grapheme boundary in UTF-8 bytes of the current frame.
 * @param result Required carriage output in physical framebuffer pixels.
 * @return 1 if visible position, otherwise 0 without change in result.
 */
int tkui_code_view_anchor(const tkui_code_view *view, size_t byte, tkui_core_rect *result)
{
    size_t i, j;
    if (!view || !result)
    {
        return 0;
    }
    for (i = 0; i < view->row_count; ++i)
    {
        const code_row *r = &view->rows[i];
        int x = r->end_x;
        if (r->lens || r->hidden_left || byte < r->first || byte > r->last)
        {
            continue;
        }
        size_t hi = r->end_run;
        /* Null hint ranges do not contain bytes; fragment ends are not deleted. */
        j = r->begin_run;
        while (j < hi)
        {
            size_t mid = j + (hi - j) / 2;
            if (view->runs[mid].last <= byte)
            {
                j = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        if (j < r->end_run)
        {
            if (!code_position(&view->runs[j], byte, &x))
            {
                return 0;
            }
        }
        else if (r->begin_run < r->end_run)
        {
            const code_run *run = &view->runs[r->end_run - 1];
            /* The end hint preserves end_x; RTL uses the logical end of the layout. */
            if (!run->hint && byte == run->last && !code_position(run, byte, &x))
            {
                return 0;
            }
        }
        if (x < view->origin || x >= view->inside.right)
        {
            return 0;
        }
        result->left = x;
        result->right = x + 1;
        result->top = r->y;
        result->bottom = code_min(view->inside.bottom, r->y + r->height);
        return 1;
    }
    return 0;
}

/**
 * @brief Finds the grapheme and the left field by binary search of the string and the fragment.
 * @param view Borrowed frame; not NULL.
 * @param x The horizontal coordinate of the framebuffer in pixels.
 * @param y The vertical coordinate of the framebuffer in pixels.
 * @param line Mandatory output of the document line number from zero.
 * @param byte Required output of UTF-8 byte position in the document.
 * @param gutter Required output tkui_code_gutter.
 * @param character Optional output of the beginning of the grapheme under the pointer, SIZE_MAX outside the text.
 * @return 1 for success, 0 for empty frame or argument error.
 */
int tkui_code_view_hit(const tkui_code_view *view,
                       int x,
                       int y,
                       size_t *line,
                       size_t *byte,
                       int *gutter,
                       size_t *character)
{
    size_t i = 0, hi, j;
    const code_row *r;
    if (!view || !view->row_count || !line || !byte || !gutter)
    {
        return 0;
    }
    hi = view->row_count;
    while (i + 1 < hi)
    {
        size_t mid = i + (hi - i) / 2;
        if (y >= view->rows[mid].y)
        {
            i = mid;
        }
        else
        {
            hi = mid;
        }
    }
    r = &view->rows[i];
    *line = r->line;
    *byte = r->first;
    *gutter = TKUI_CODE_GUTTER_NONE;
    if (character)
    {
        *character = SIZE_MAX;
    }
    if (x < view->origin)
    {
        *gutter = x < view->marker_edge ? TKUI_CODE_GUTTER_MARKER
                  : x < view->fold_edge ? TKUI_CODE_GUTTER_FOLD
                                        : TKUI_CODE_GUTTER_NUMBER;
        return 1;
    }
    j = r->begin_run;
    hi = r->end_run;
    /* Right edges are also aligned for hints and compositions with internal indents. */
    while (j < hi)
    {
        size_t mid = j + (hi - j) / 2;
        const code_run *run = &view->runs[mid];
        if (x >= run->x + run->width)
        {
            j = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }
    if (j < r->end_run)
    {
        const code_run *run = &view->runs[j];
        tkui_text_caret caret = { 0, TKUI_TEXT_DOWNSTREAM };
        if (run->layout && !run->hint && !run->replacement)
        {
            int local_x = x - run->x + run->metrics.baseline_x;
            tkui_text_hit_grapheme(run->layout, local_x, &caret);
            *byte = run->first + caret.byte_offset;
            if (character && x >= run->x)
            {
                size_t first, last;
                /* The right half of a grapheme is the same, even if the carriage is closer to the end. */
                if (tkui_text_hit_grapheme_range(run->layout, local_x, &first, &last) ==
                        TKUI_TEXT_OK &&
                    first < last)
                {
                    *character = run->first + first;
                }
            }
        }
        else
        {
            *byte = x < run->x + run->width / 2 ? run->first : run->last;
            if (character && run->first < run->last && x >= run->x)
            {
                /* Tab, space and visible substitute have one source grapheme each. */
                *character = run->first;
            }
        }
        return 1;
    }
    *byte = r->last;
    return 1;
}

/**
 * @brief Estimates the number of full lines for page scrolling.
 * @param view The prepared frame is either NULL.
 * @return Frame capacity in standard lines, not less than one.
 */
size_t tkui_code_view_rows(const tkui_code_view *view)
{
    return view && view->page_rows ? view->page_rows : 1;
}

/**
 * @brief Estimates the available width in the columns of the main font.
 * @param view The prepared frame is either NULL.
 * @return Frame capacity in medium-width characters, not less than one.
 */
size_t tkui_code_view_columns(const tkui_code_view *view)
{
    return view && view->page_columns ? view->page_columns : 1;
}

/** @brief Playlist status of a single user backend. */
typedef struct code_painter
{
    tkui_core_rect clip;
    tkui_code_render_fn render;
    void *context;
} code_painter;

/**
 * @brief Passes a non-empty geometry command to the backend with an explicit clip.
 * @param painter The context of the current playback, not NULL.
 * @param kind A kind of figure.
 * @param shape Full geometry up to the cut-off.
 * @param fill Fill color.
 * @param border Color of frame.
 * @param radius Radius in physical pixels.
 * @return Returns nothing; skips callback if intersection is empty.
 */
static void code_shape_command(const code_painter *painter,
                               tkui_code_draw_kind kind,
                               tkui_core_rect shape,
                               tkui_color fill,
                               tkui_color border,
                               int radius)
{
    tkui_code_draw_command cmd = { 0 };
    cmd.clip = code_clip(painter->clip, shape);
    if (cmd.clip.left < cmd.clip.right && cmd.clip.top < cmd.clip.bottom)
    {
        cmd.kind = kind;
        cmd.bounds = shape;
        cmd.fill = fill;
        cmd.border = border;
        cmd.radius = radius;
        painter->render(painter->context, &cmd);
    }
}

/**
 * @brief Fills the visible part of the rectangle, keeping the original dirty clip.
 * @param surface Borrowed surface with current clip, not NULL.
 * @param rect Full fill borders in pixels.
 * @param color RGB fills.
 * @return Returns nothing; only changes the intersection of the surfaces.
 */
static void code_fill(const code_painter *surface, tkui_core_rect rect, tkui_color color)
{
    code_shape_command(surface, TKUI_CODE_DRAW_FILL, rect, color, color, 0);
}

/**
 * @brief Draws glyphs on the general baseline of the string.
 * @param dst Borrowed variable surface, not NULL.
 * @param layout Borrowed layout or NULL for invisible fragment.
 * @param metrics Metrics layout, not NULL.
 * @param x The horizontal coordinate of the pen, in pixels.
 * @param baseline The vertical coordinate of the pen, in pixels.
 * @param color RGB ink.
 * @return Returns nothing; the layout is not changed.
 */
static void code_text(code_painter *dst,
                      const tkui_text_layout *layout,
                      const tkui_text_metrics *metrics,
                      int x,
                      int baseline,
                      tkui_color color)
{
    if (layout)
    {
        tkui_code_draw_command cmd = { 0 };
        cmd.kind = TKUI_CODE_DRAW_TEXT;
        cmd.layout = layout;
        cmd.fill = color;
        cmd.bounds.left = x - metrics->baseline_x;
        cmd.bounds.top = baseline - metrics->baseline_y;
        cmd.bounds.right = cmd.bounds.left + metrics->width;
        cmd.bounds.bottom = cmd.bounds.top + metrics->height;
        cmd.clip = code_clip(dst->clip, cmd.bounds);
        if (cmd.clip.left < cmd.clip.right && cmd.clip.top < cmd.clip.bottom)
        {
            dst->render(dst->context, &cmd);
        }
    }
}

/**
 * @brief Draws a space point or tab arrow inside the selected cell.
 * @param dst Borrowing rendering context from a text clip, not NULL.
 * @param view Prepared borrowed frame with marker sizes not NULL.
 * @param area Full borders of the positive-sized fragment in physical pixels.
 * @param tab A non-zero value selects a tab arrow.
 * @param color The semantic color of the highlighted marker.
 * @return Returns nothing; passes drawing commands within the cell.
 */
static void code_draw_whitespace(const code_painter *dst,
                                 const tkui_code_view *view,
                                 tkui_core_rect area,
                                 int tab,
                                 tkui_color color)
{
    int width = area.right - area.left;
    int height = area.bottom - area.top;
    tkui_core_rect mark;
    if (tab)
    {
        int stroke = code_min(view->tab_stroke, code_min(width, height));
        int inset = code_min(stroke, (width - stroke) / 4);
        int head = code_min(view->tab_head,
                            code_min((width - 2 * inset - stroke) / 2, (height - stroke) / 2));
        int step;
        mark.left = area.left + inset;
        mark.right = area.right - inset;
        mark.top = area.top + (height - stroke) / 2;
        mark.bottom = mark.top + stroke;
        code_fill(dst, mark, color);

        /* Both slashes are placed in the cell even with TAB before the nearest tab border. */
        for (step = 1; step <= head; ++step)
        {
            int right = mark.right - step;
            tkui_core_rect upper = { right - stroke, mark.top - step, right, mark.top - step + 1 };
            tkui_core_rect lower = {
                right - stroke, mark.bottom + step - 1, right, mark.bottom + step
            };
            code_fill(dst, upper, color);
            code_fill(dst, lower, color);
        }
    }
    else
    {
        int size = code_min(view->space_size, code_min(width, height));
        mark.left = area.left + (width - size) / 2;
        mark.top = area.top + (height - size) / 2;
        mark.right = mark.left + size;
        mark.bottom = mark.top + size;
        code_shape_command(dst, TKUI_CODE_DRAW_BOX, mark, color, color, size / 2);
    }
}

/**
 * @brief Draws the fragment, the bold pair without fill, the gaps and the diagnostic line.
 * @param v Validated frame, not NULL.
 * @param row A string with a common baseline, not NULL.
 * @param run Prepared visible fragment command, not NULL.
 * @param dst Borrowing rendering context from a text clip, not NULL.
 * @return Returns nothing; passes the commands to draw the visible fragment.
 */
static void code_draw_run(const tkui_code_view *v,
                          const code_row *row,
                          const code_run *run,
                          code_painter *dst)
{
    tkui_core_rect part = { run->x, row->y, run->x + run->width, row->y + row->height };
    tkui_core_rect mark = part;
    const tkui_code_theme *p = &v->colors;
    if (run->guide)
    {
        mark.right = mark.left + 1;
        code_fill(dst, mark, p->guide);
    }
    if (run->invisible)
    {
        int tab = run->invisible == '\t';
        tkui_color color = run->selected ? p->selection_text : (tab ? p->hint : v->space_dot);
        code_draw_whitespace(dst, v, part, tab, color);
    }
    code_text(dst,
              run->emphasis ? run->emphasis : run->layout,
              run->emphasis ? &run->emphasis_metrics : &run->metrics,
              run->x,
              row->y + row->baseline,
              run->color);
    if (run->paired && !run->emphasis)
    {
        /* In the absence of a fat face, strengthen the stroke without changing the geometry of the input. */
        code_text(dst, run->layout, &run->metrics, run->x + 1, row->y + row->baseline, run->color);
    }
    if (run->composition)
    {
        mark = part;
        mark.top = mark.bottom - 2;
        mark.bottom = mark.top + 1;
        code_fill(dst, mark, run->color);
    }
    if (run->diagnostic)
    {
        int x, left = code_max(part.left, dst->clip.left);
        int right = code_min(part.right, dst->clip.right);
        for (x = left; x < right; ++x)
        {
            int phase = (x - v->origin) & 3;
            mark.left = x;
            mark.right = x + 1;
            mark.top = part.bottom - 2 - (phase == 1 || phase == 2);
            mark.bottom = mark.top + 1;
            code_fill(
                dst, mark, run->diagnostic == TKUI_CODE_ANNOTATION_ERROR ? p->error : p->warning);
        }
    }
}

/**
 * @brief Draws a rectangular selection underlay without rounding on all rows.
 * @param view A prepared frame with a highlight color, not NULL.
 * @param row The visible string with the fragment range, not NULL.
 * @param dst Output context with string cutoff, not NULL; ownership is retained.
 * @return Returns nothing; preserves the text and cart geometry.
 */
static void code_draw_selection(const tkui_code_view *view, const code_row *row, code_painter *dst)
{
    size_t j = row->begin_run;
    int newline = row->newline_selected;
    while (j < row->end_run)
    {
        const code_run *run = &view->runs[j++];
        tkui_core_rect area = { run->x, row->y, run->x + run->width, row->y + row->height };
        if (!run->selected)
        {
            continue;
        }
        /* The boundaries of syntax tokens should not create seams in the selection. */
        while (j < row->end_run && view->runs[j].selected && view->runs[j].x == area.right)
        {
            area.right += view->runs[j++].width;
        }
        if (newline && j == row->end_run && area.right == row->end_x)
        {
            area.right += view->cell;
            newline = 0;
        }
        code_fill(dst, area, view->colors.selection);
    }
    if (newline)
    {
        tkui_core_rect area = { row->end_x, row->y, row->end_x + view->cell, row->y + row->height };
        code_fill(dst, area, view->colors.selection);
    }
}

/**
 * @brief Draws a square roll-down button with a minus or plus sign without any font characters.
 * @param view Borrowed ready frame with theme colors and DPI metrics, not NULL.
 * @param row A borrowed string with a fold state, not NULL.
 * @param area Full area of the button in physical pixels; the click area remains unchanged.
 * @param dst Output context with a wrap-around stripe, not NULL.
 * @return Returns nothing; in a too narrow/low area, no mark is drawn.
 */
static void code_draw_fold(const tkui_code_view *view,
                           const code_row *row,
                           tkui_core_rect area,
                           code_painter *dst)
{
    int size =
        code_min(view->fold_size, code_min(area.right - area.left - 4, area.bottom - area.top - 2));
    int stroke = code_min(view->fold_stroke, size / 5);
    tkui_core_rect box, bar;
    if (!row->fold || size < 7)
    {
        return;
    }
    box.left = area.left + (area.right - area.left - size) / 2;
    box.top = area.top + (area.bottom - area.top - size) / 2;
    box.right = box.left + size;
    box.bottom = box.top + size;
    code_shape_command(
        dst, TKUI_CODE_DRAW_BOX, box, view->colors.gutter, view->colors.gutter_text, 0);
    /* The indent separates the strokes from the frame even with small line size. */
    bar.left = box.left + 2 * stroke;
    bar.right = box.right - 2 * stroke;
    bar.top = box.top + (size - stroke) / 2;
    bar.bottom = bar.top + stroke;
    code_fill(dst, bar, view->colors.gutter_text);
    if (row->fold == 2)
    {
        bar.left = box.left + (size - stroke) / 2;
        bar.right = bar.left + stroke;
        bar.top = box.top + 2 * stroke;
        bar.bottom = box.bottom - 2 * stroke;
        code_fill(dst, bar, view->colors.gutter_text);
    }
}

/**
 * @brief Prints independent strips of markers, square wraps and numbers.
 * @param v Prepared frame, not NULL.
 * @param row Source string, not NULL.
 * @param dst Surface limited by current row; not NULL.
 * @return Returns nothing; the document contents and the finished geometry are preserved.
 */
static void code_draw_gutter(const tkui_code_view *v, const code_row *row, code_painter *dst)
{
    const tkui_code_theme *p = &v->colors;
    code_painter lane = *dst;
    tkui_core_rect area = { v->inside.left, row->y, v->marker_edge, row->y + row->height };
    int baseline = row->y + row->baseline;
    lane.clip = code_clip(dst->clip, area);
    if (row->diff)
    {
        tkui_core_rect bar = area;
        bar.right = bar.left + 2;
        code_fill(&lane, bar, p->diff);
    }
    if (row->breakpoint)
    {
        int size = code_max(2, code_min(area.right - area.left - 2, row->height / 2));
        int left = area.left + (area.right - area.left - size) / 2;
        int top = area.top + (row->height - size) / 2;
        tkui_core_rect circle = { left, top, left + size, top + size };
        code_shape_command(&lane, TKUI_CODE_DRAW_CIRCLE, circle, p->error, p->error, 0);
    }
    code_text(&lane, row->marker, &row->marker_metrics, area.left + 1, baseline, p->gutter_text);
    area.left = v->marker_edge;
    area.right = v->fold_edge;
    lane.clip = code_clip(dst->clip, area);
    code_draw_fold(v, row, area, &lane);
    area.left = area.right;
    area.right = v->origin;
    lane.clip = code_clip(dst->clip, area);
    code_text(&lane,
              row->number,
              &row->number_metrics,
              v->origin - code_min(v->padding, v->cell) - 2 - row->number_metrics.advance,
              baseline,
              p->gutter_text);
}

/**
 * @brief Renders the visible frame, including focus feedback, through a custom renderer.
 * @param view Prepared non-changeable frame, not NULL; retained until return.
 * @param clip Borrowed ordered dirty clip in physical pixels, not NULL.
 * @param render Callback to the graphical backend, not NULL; does not change the source frame.
 * @param context Borrowing argument render or NULL.
 * @return OK or ARGUMENT. No command allocates memory.
 */
tkui_status tkui_code_view_render(const tkui_code_view *view,
                                  const tkui_core_rect *clip,
                                  tkui_code_render_fn render,
                                  void *context)
{
    tkui_core_rect content, gutter;
    code_painter dst, line;
    size_t i, j;
    if (!view || !clip || !render)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (view->bounds.left >= view->bounds.right || view->bounds.top >= view->bounds.bottom)
    {
        return TKUI_OK;
    }
    dst.render = render;
    dst.context = context;
    dst.clip = code_clip(*clip, view->bounds);
    code_shape_command(&dst,
                       TKUI_CODE_DRAW_BOX,
                       view->bounds,
                       view->colors.background,
                       view->colors.border,
                       view->radius);
    gutter = view->inside;
    gutter.top = view->bounds.top + 1;
    gutter.right = view->origin - code_min(view->padding, view->cell);
    if (gutter.right > gutter.left && gutter.bottom > gutter.top)
    {
        tkui_core_rect flat = gutter;
        code_shape_command(&dst,
                           TKUI_CODE_DRAW_BOX,
                           gutter,
                           view->colors.gutter,
                           view->colors.gutter,
                           view->radius);
        flat.left += view->radius;
        code_fill(&dst, flat, view->colors.gutter);
        flat.left = gutter.right - 1;
        code_fill(&dst, flat, view->colors.guide);
    }
    if (view->focus_scale > 0 && dst.clip.left < dst.clip.right && dst.clip.top < dst.clip.bottom)
    {
        tkui_code_draw_command cmd = { 0 };
        cmd.kind = TKUI_CODE_DRAW_FOCUS;
        cmd.bounds = view->bounds;
        cmd.clip = dst.clip;
        cmd.fill = view->colors.background;
        cmd.radius = view->radius;
        cmd.focus_theme = &view->focus_theme;
        cmd.focus_scale = view->focus_scale;
        render(context, &cmd);
    }
    content = view->inside;
    content.left = view->origin;
    for (i = 0; i < view->row_count; ++i)
    {
        const code_row *r = &view->rows[i];
        tkui_core_rect band = view->inside;
        band.top = r->y;
        band.bottom = code_min(view->inside.bottom, r->y + r->height);
        if (band.bottom <= dst.clip.top || band.top >= dst.clip.bottom)
        {
            continue;
        }
        line = dst;
        line.clip = code_clip(dst.clip, band);
        if (!r->lens)
        {
            code_draw_gutter(view, r, &line);
        }
        line.clip = code_clip(line.clip, content);
        if (r->current)
        {
            tkui_core_rect current = band;
            current.left = content.left;
            current.right -= view->radius;
            code_fill(&line, current, view->colors.current_line);
        }
        code_draw_selection(view, r, &line);
        for (j = r->begin_run; j < r->end_run; ++j)
        {
            code_draw_run(view, r, &view->runs[j], &line);
        }
    }
    for (i = 0; view->caret_visible && i < view->caret_count; ++i)
    {
        code_fill(&dst, view->carets[i], view->colors.caret);
    }
    return TKUI_OK;
}

/**
 * @brief Executes one ready-made command with common text and raster engines.
 * @param context Borrowed CPU renderer surface, not NULL.
 * @param cmd An invariant command with checked boundaries, not NULL.
 * @return Returns nothing; only changes the pixels in cmd->clip.
 */
static void code_raster(void *context, const tkui_code_draw_command *cmd)
{
    tkui_raster_surface dst = *(tkui_raster_surface *)context;
    dst.clip = cmd->clip;
    switch (cmd->kind)
    {
        case TKUI_CODE_DRAW_FILL:
            tkui_raster_fill(&dst, cmd->fill);
            break;
        case TKUI_CODE_DRAW_BOX:
            tkui_raster_box(&dst, &cmd->bounds, cmd->fill, cmd->border, cmd->radius);
            break;
        case TKUI_CODE_DRAW_CIRCLE:
            tkui_raster_circle(&dst, &cmd->bounds, cmd->fill, cmd->border);
            break;
        case TKUI_CODE_DRAW_TEXT:
            tkui_text_draw_surface(cmd->layout, &dst, cmd->bounds.left, cmd->bounds.top, cmd->fill);
            break;
        case TKUI_CODE_DRAW_FOCUS:
            tkui_raster_focus(
                &dst, &cmd->bounds, cmd->radius, cmd->focus_scale, cmd->focus_theme, cmd->fill, 0);
            break;
    }
}

/**
 * @brief Reproduces the prepared geometry in the dirty clip without memory allocations.
 * @param view Prepared borrowed snapshot; not NULL.
 * @param surface A common framebuffer that can be changed; not NULL.
 * @return OK or ARGUMENT for incorrect surface.
 */
tkui_status tkui_code_view_draw(const tkui_code_view *view, tkui_raster_surface *surface)
{
    tkui_core_rect clip;
    if (!tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return tkui_code_view_render(view, &clip, code_raster, surface);
}
