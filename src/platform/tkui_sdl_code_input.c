/** @file tkui_sdl_code_input.c @brief Selection, clipboard and keyboard commands of the editor. */
#include "tkui_sdl_code_editor.h"
#include "../core/tkui_code_document_navigation_internal.h"
#include "../core/tkui_word.h"
#include "../core/tkui_unicode_internal.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "../core/tkui_code_token_internal.h"

/** @brief Default commands; Shift duplicates navigation with range expansion. */
static const tkui_code_binding code_keys[] = {
    { TKUI_CODE_KEY_LEFT, 0, TKUI_CODE_LEFT, 0 },
    { TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_SHIFT, TKUI_CODE_LEFT, 1 },
    { TKUI_CODE_KEY_RIGHT, 0, TKUI_CODE_RIGHT, 0 },
    { TKUI_CODE_KEY_RIGHT, TKUI_CODE_KEY_SHIFT, TKUI_CODE_RIGHT, 1 },
    /* Gradual selection uses VS Code combinations for Windows. */
    { TKUI_CODE_KEY_RIGHT, TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT, TKUI_CODE_EXPAND_SELECTION, 0 },
    { TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT, TKUI_CODE_SHRINK_SELECTION, 0 },
    { TKUI_CODE_KEY_UP, 0, TKUI_CODE_UP, 0 },
    { TKUI_CODE_KEY_UP, TKUI_CODE_KEY_SHIFT, TKUI_CODE_UP, 1 },
    { TKUI_CODE_KEY_DOWN, 0, TKUI_CODE_DOWN, 0 },
    { TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_SHIFT, TKUI_CODE_DOWN, 1 },
    { TKUI_CODE_KEY_HOME, 0, TKUI_CODE_HOME, 0 },
    { TKUI_CODE_KEY_HOME, TKUI_CODE_KEY_SHIFT, TKUI_CODE_HOME, 1 },
    { TKUI_CODE_KEY_END, 0, TKUI_CODE_END, 0 },
    { TKUI_CODE_KEY_END, TKUI_CODE_KEY_SHIFT, TKUI_CODE_END, 1 },
    { TKUI_CODE_KEY_PAGE_UP, 0, TKUI_CODE_ACTION_PAGE_UP, 0 },
    { TKUI_CODE_KEY_PAGE_UP, TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_PAGE_UP, 1 },
    { TKUI_CODE_KEY_PAGE_DOWN, 0, TKUI_CODE_ACTION_PAGE_DOWN, 0 },
    { TKUI_CODE_KEY_PAGE_DOWN, TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_PAGE_DOWN, 1 },
    /* These combinations scroll the visible lines while preserving the selections. */
    { TKUI_CODE_KEY_UP, TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_SCROLL_LINE_UP, 0 },
    { TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_SCROLL_LINE_DOWN, 0 },
    { TKUI_CODE_KEY_PAGE_UP, TKUI_CODE_KEY_ALT, TKUI_CODE_ACTION_SCROLL_PAGE_UP, 0 },
    { TKUI_CODE_KEY_PAGE_DOWN, TKUI_CODE_KEY_ALT, TKUI_CODE_ACTION_SCROLL_PAGE_DOWN, 0 },
    { TKUI_CODE_KEY_BACKSPACE, 0, TKUI_CODE_BACKSPACE, 0 },
    { TKUI_CODE_KEY_DELETE, 0, TKUI_CODE_DELETE, 0 },
    { TKUI_CODE_KEY_INSERT, 0, TKUI_CODE_ACTION_TOGGLE_OVERWRITE, 0 },
    { TKUI_CODE_KEY_BACKSPACE, TKUI_CODE_KEY_CTRL, TKUI_CODE_DELETE_WORD_LEFT, 0 },
    { TKUI_CODE_KEY_DELETE, TKUI_CODE_KEY_CTRL, TKUI_CODE_DELETE_WORD_RIGHT, 0 },
    /* Local combinations to delete to the end of a logical string. */
    { TKUI_CODE_KEY_BACKSPACE,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_DELETE_TO_LINE_START,
      0 },
    { TKUI_CODE_KEY_DELETE,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_DELETE_TO_LINE_END,
      0 },
    { 'k', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_DELETE_LINES, 0 },
    { TKUI_CODE_KEY_ENTER, 0, TKUI_CODE_NEWLINE, 0 },
    /* String commands retain content even when the selection is not empty. */
    { TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_CTRL, TKUI_CODE_INSERT_LINE_BELOW, 0 },
    { TKUI_CODE_KEY_ENTER,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_INSERT_LINE_ABOVE,
      0 },
    { 'l', TKUI_CODE_KEY_CTRL, TKUI_CODE_SELECT_LINES, 0 },
    /* Local Code View combination for string merge. */
    { 'j', TKUI_CODE_KEY_CTRL, TKUI_CODE_JOIN_LINES, 0 },
    /* Local combination of correction of rearranged graphs, including Unicode. */
    { 't', TKUI_CODE_KEY_CTRL, TKUI_CODE_TRANSPOSE_CHARACTERS, 0 },
    { 'u', TKUI_CODE_KEY_CTRL, TKUI_CODE_CURSOR_UNDO, 0 },
    /* Local combination for repeating the cart movement. */
    { 'u', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_CURSOR_REDO, 0 },
    /* The logical strings of the selections are converted into carts for simultaneous input. */
    { 'i', TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT, TKUI_CODE_CURSORS_AT_LINE_ENDS, 0 },
    /* The vertical set of carts uses VS Code combinations for Windows. */
    { TKUI_CODE_KEY_UP, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT, TKUI_CODE_ADD_CURSOR_ABOVE, 0 },
    { TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT, TKUI_CODE_ADD_CURSOR_BELOW, 0 },
    /* Escape returns one primary selection, preserving its direction. */
    { TKUI_CODE_KEY_ESCAPE, 0, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 0 },
    /* Line operations are not dependent on visual drag or the current column of the cart. */
    { TKUI_CODE_KEY_UP, TKUI_CODE_KEY_ALT, TKUI_CODE_MOVE_LINES_UP, 0 },
    { TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_ALT, TKUI_CODE_MOVE_LINES_DOWN, 0 },
    { TKUI_CODE_KEY_UP, TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT, TKUI_CODE_COPY_LINES_UP, 0 },
    { TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT, TKUI_CODE_COPY_LINES_DOWN, 0 },
    { TKUI_CODE_KEY_TAB, 0, TKUI_CODE_TAB, 0 },
    { TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_SHIFT, TKUI_CODE_OUTDENT, 0 },
    { 'm', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_TOGGLE_TAB_FOCUS, 0 },
    { 'a', TKUI_CODE_KEY_CTRL, TKUI_CODE_SELECT_ALL, 0 },
    { 'd', TKUI_CODE_KEY_CTRL, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0 },
    { 'd',
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE,
      0 },
    { 'l', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0 },
    /* Ctrl+F2 uses the same selection of all matches as Ctrl+Shift+L. */
    { TKUI_CODE_KEY_F2, TKUI_CODE_KEY_CTRL, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0 },
    /* Single-select search is independent of the presence of a search bar in the application. */
    { TKUI_CODE_KEY_F3, TKUI_CODE_KEY_CTRL, TKUI_CODE_FIND_NEXT_SELECTED, 0 },
    { TKUI_CODE_KEY_F3,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_FIND_PREVIOUS_SELECTED,
      0 },
    { 'c', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_COPY, 0 },
    { 'x', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_CUT, 0 },
    { 'v', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_PASTE, 0 },
    /* Alternative Windows combinations use the same clipboard operations. */
    { TKUI_CODE_KEY_INSERT, TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_COPY, 0 },
    { TKUI_CODE_KEY_DELETE, TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_CUT, 0 },
    { TKUI_CODE_KEY_INSERT, TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_PASTE, 0 },
    { 'z', TKUI_CODE_KEY_CTRL, TKUI_CODE_UNDO, 0 },
    { 'y', TKUI_CODE_KEY_CTRL, TKUI_CODE_REDO, 0 },
    { '/', TKUI_CODE_KEY_CTRL, TKUI_CODE_COMMENT, 0 },
    { '/', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_BLOCK_COMMENT, 0 },
    { 's', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_SAVE, 0 },
    { 'f', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FIND, 0 },
    { 'h', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_REPLACE, 0 },
    { ' ', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_COMPLETE, 0 },
    { TKUI_CODE_KEY_F8, 0, TKUI_CODE_ACTION_NEXT_DIAGNOSTIC, 0 },
    { TKUI_CODE_KEY_F8, TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_PREVIOUS_DIAGNOSTIC, 0 },
    /* The pair bracket transition and the selection expansion use common token validation. */
    { '\\', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_GOTO_BRACKET, 0 },
    { '[', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_FOLD, 0 },
    { ']', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_ACTION_UNFOLD, 0 },
    { TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_CTRL, TKUI_CODE_WORD_LEFT, 0 },
    { TKUI_CODE_KEY_RIGHT, TKUI_CODE_KEY_CTRL, TKUI_CODE_WORD_RIGHT, 0 },
    { TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_WORD_LEFT, 1 },
    { TKUI_CODE_KEY_RIGHT, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_WORD_RIGHT, 1 },
    /* Local combinations for part names; Shift continues directional selection. */
    { TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT, TKUI_CODE_WORD_PART_LEFT, 0 },
    { TKUI_CODE_KEY_RIGHT, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT, TKUI_CODE_WORD_PART_RIGHT, 0 },
    { TKUI_CODE_KEY_LEFT,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_WORD_PART_LEFT,
      1 },
    { TKUI_CODE_KEY_RIGHT,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT | TKUI_CODE_KEY_SHIFT,
      TKUI_CODE_WORD_PART_RIGHT,
      1 },
    { TKUI_CODE_KEY_BACKSPACE,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT,
      TKUI_CODE_DELETE_WORD_PART_LEFT,
      0 },
    { TKUI_CODE_KEY_DELETE,
      TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT,
      TKUI_CODE_DELETE_WORD_PART_RIGHT,
      0 },
    { 'z', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_REDO, 0 },
    { TKUI_CODE_KEY_HOME, TKUI_CODE_KEY_CTRL, TKUI_CODE_DOC_HOME, 0 },
    { TKUI_CODE_KEY_END, TKUI_CODE_KEY_CTRL, TKUI_CODE_DOC_END, 0 },
    { TKUI_CODE_KEY_HOME, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_DOC_HOME, 1 },
    { TKUI_CODE_KEY_END, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, TKUI_CODE_DOC_END, 1 }
};

/** @brief Second press after Ctrl+K, using commands from an existing table. */
static const tkui_code_binding code_chord_keys[] = {
    { 'c', TKUI_CODE_KEY_CTRL, TKUI_CODE_ADD_LINE_COMMENT, 0 },
    { 'u', TKUI_CODE_KEY_CTRL, TKUI_CODE_REMOVE_LINE_COMMENT, 0 },
    { 'd', TKUI_CODE_KEY_CTRL, TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE, 0 },
    { 'x', TKUI_CODE_KEY_CTRL, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0 },
    { 'l', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_TOGGLE_FOLD, 0 },
    { '[', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_RECURSIVELY, 0 },
    { ']', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_UNFOLD_RECURSIVELY, 0 },
    /* The number specifies the depth of the wrapping, starting from the outer layer. */
    { '1', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_1, 0 },
    { '2', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_2, 0 },
    { '3', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_3, 0 },
    { '4', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_4, 0 },
    { '5', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_5, 0 },
    { '6', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_6, 0 },
    { '7', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_LEVEL_7, 0 },
    { '-', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_ALL_EXCEPT, 0 },
    { '=', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_UNFOLD_ALL_EXCEPT, 0 },
    { '0', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_FOLD_ALL, 0 },
    { 'j', TKUI_CODE_KEY_CTRL, TKUI_CODE_ACTION_UNFOLD_ALL, 0 }
};

/**
 * @brief Finds the first exact match of the key and modifiers.
 * @param keys The combination table or NULL for an empty table.
 * @param count Table size.
 * @param event A borrowed key snapshot, not NULL.
 * @param extra Zero for normal keypress or AFTER_CTRL_K for second keypress.
 * @return Borrowing combination or NULL.
 */
static const tkui_code_binding *code_binding(const tkui_code_binding *keys,
                                             size_t count,
                                             const tkui_sdl_event *event,
                                             unsigned extra)
{
    size_t i;
    for (i = 0; i < count; ++i)
    {
        if (keys[i].key == event->key && keys[i].modifiers == ((event->modifiers & 15u) | extra))
        {
            return &keys[i];
        }
    }
    return NULL;
}

/**
 * @brief Recognizes the Ctrl+K sequence and leaves normal input available.
 * @param code Live UI thread controller, not NULL.
 * @param event The borrowed click event, not NULL.
 * @param binding Input/output for a user or found combination, not NULL.
 * @return 1 if the sequence has absorbed the push, otherwise 0 for normal routing.
 */
static int code_chord(tkui_sdl_code_editor *code,
                      const tkui_sdl_event *event,
                      const tkui_code_binding **binding)
{
    const tkui_code_binding *custom = NULL;
    code->chord_text_key = 0;
    if (event->key && event->key == code->chord_repeat_key)
    {
        /* The repeat of the second key remains part of the combination until it is released. */
        if (event->repeat)
        {
            code->chord_text_key = event->key;
            return 1;
        }
        code->chord_repeat_key = 0;
    }
    if (code->chord_deadline && tkui_sdl_ticks() < code->chord_deadline)
    {
        custom =
            code_binding(code->bindings, code->binding_count, event, TKUI_CODE_KEY_AFTER_CTRL_K);
    }
    if (!custom && *binding)
    {
        code->chord_deadline = 0;
        return 0;
    }
    /* Release and repeat Ctrl between parts is allowed. */
    if (event->key == TKUI_SDL_KEY_UNKNOWN)
    {
        return 0;
    }
    if (!custom && event->key == 'k' && (event->modifiers & 15u) == TKUI_CODE_KEY_CTRL)
    {
        if (!event->repeat)
        {
            code->chord_deadline = tkui_sdl_ticks() + 5000;
        }
        return 1;
    }
    if (!code->chord_deadline)
    {
        return 0;
    }
    if (custom || tkui_sdl_ticks() < code->chord_deadline)
    {
        /* The user second key has priority over the built-in and normal key. */
        *binding = custom ? custom
                          : code_binding(code_chord_keys,
                                         sizeof(code_chord_keys) / sizeof(code_chord_keys[0]),
                                         event,
                                         0);
        if (*binding || (event->key == TKUI_CODE_KEY_ESCAPE && !(event->modifiers & 15u)))
        {
            /* The key held from the previous action does not complete the new command. */
            if (event->repeat)
            {
                *binding = NULL;
                code->chord_text_key = event->key;
                return 1;
            }
            code->chord_deadline = 0;
            code->chord_repeat_key = event->key;
            code->chord_text_key = event->key;
            return 1;
        }
    }
    code->chord_deadline = 0;
    return 0;
}

/**
 * @brief Recognizes the single character sent by SDL after the second key is absorbed.
 * @param code Changeable controller, not NULL; expected character is dropped.
 * @param text Borrowed UTF-8 from TEXT_INPUT, not NULL.
 * @return 1 for a matched single character outside IME, otherwise 0.
 */
static int code_chord_text(tkui_sdl_code_editor *code, const char *text)
{
    uint32_t key = code->chord_text_key;
    uint32_t scalar;
    size_t length, decoded;
    code->chord_text_key = 0;
    if (!key || key >= TKUI_CODE_KEY_ENTER || code->preedit)
    {
        return 0;
    }
    length = strlen(text);
    decoded = tkui_utf8_decode_scalar((const unsigned char *)text, length, &scalar);
    if (!decoded || decoded != length)
    {
        return 0;
    }
    /* SDL uses letter bar codes even when CapsLock is enabled. */
    if (scalar >= 'A' && scalar <= 'Z')
    {
        scalar += 'a' - 'A';
    }
    return scalar == key;
}

/**
 * @brief Copy the rows of empty carts without repetitions and cut them if necessary.
 * @param d Borrowed UI thread model with sorted empty selections, not NULL.
 * @param cut A non-zero value only deletes strings after a successful write to the buffer.
 * @return OK or memory, platform, or deletion error; copying saves the carts.
 */
static tkui_status code_copy_lines(tkui_code_document *d, int cut)
{
    size_t i, used = 0, previous = SIZE_MAX;
    size_t count = tkui_code_document_selection_count(d);
    size_t length = tkui_code_document_length(d);
    size_t lines = tkui_code_document_line_count(d);
    char *text;
    tkui_sdl_status status;
    /* Only selected lines are reserved, even when the document is very large. */
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection selection = tkui_code_document_selection(d, i);
        size_t line = tkui_code_document_line_at(d, selection.caret);
        size_t first = tkui_code_document_line_start(d, line);
        size_t last = line + 1 < lines ? tkui_code_document_line_start(d, line + 1) : length;
        if (line != previous)
        {
            used += last - first;
            previous = line;
        }
    }
    /* The lines are not repeated; for the last line we reserve the closing LF and zero. */
    if (used > SIZE_MAX - 2 || !(text = (char *)tkui_alloc(used + 2)))
    {
        return TKUI_ERROR_MEMORY;
    }
    used = 0;
    previous = SIZE_MAX;
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection selection = tkui_code_document_selection(d, i);
        size_t line = tkui_code_document_line_at(d, selection.caret);
        size_t first, last;
        if (line == previous)
        {
            continue;
        }
        previous = line;
        first = tkui_code_document_line_start(d, line);
        last = line + 1 < lines ? tkui_code_document_line_start(d, line + 1) : length;
        used += tkui_code_document_read(d, first, text + used, last - first);
        /* The last line also remains a separate line when inserting externally. */
        if (line + 1 == lines)
        {
            text[used++] = '\n';
        }
    }
    text[used] = 0;
    status = tkui_sdl_clipboard_set(text);
    tkui_free(text);
    if (status != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    return cut ? tkui_code_document_command(d, TKUI_CODE_DELETE_LINES, 0) : TKUI_OK;
}

/**
 * @brief Copy selections or lines of empty carts, while maintaining the document order.
 * @param d Borrowed UI thread model, not NULL.
 * @param cut A non-zero value deletes the selection or the string after a successful write.
 * @return OK or validation, memory, or platform error; deletes after writing to the buffer.
 */
static tkui_status code_copy(tkui_code_document *d, int cut)
{
    size_t i, used = 0, ranges = 0;
    size_t count = tkui_code_document_selection_count(d);
    char *text;
    tkui_sdl_status status;
    /* The selections do not intersect, so the sum of the sizes does not exceed the length of the document. */
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection r = tkui_code_document_selection(d, i);
        if (r.anchor != r.caret)
        {
            used += r.anchor < r.caret ? r.caret - r.anchor : r.anchor - r.caret;
            ++ranges;
        }
    }
    if (!ranges)
    {
        return code_copy_lines(d, cut);
    }
    if (used > SIZE_MAX - ranges || !(text = (char *)tkui_alloc(used + ranges)))
    {
        return TKUI_ERROR_MEMORY;
    }
    used = 0;
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection r = tkui_code_document_selection(d, i);
        size_t first = r.anchor < r.caret ? r.anchor : r.caret;
        size_t last = r.anchor > r.caret ? r.anchor : r.caret;
        if (first != last)
        {
            if (used)
            {
                text[used++] = '\n';
            }
            used += tkui_code_document_read(d, first, text + used, last - first);
        }
    }
    text[used] = 0;
    status = tkui_sdl_clipboard_set(text);
    tkui_free(text);
    if (status != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    return cut ? tkui_code_document_insert(d, "", 0) : TKUI_OK;
}

/** @brief The header and the last hidden row of a single block. */
typedef struct code_fold_range
{
    size_t header, last;
} code_fold_range;

/** @brief Sorted non-intersecting wraps for the time of one command. */
typedef struct code_folds
{
    code_fold_range *ranges;
    size_t count;
} code_folds;

/**
 * @brief Compares the rollover intervals by header line.
 * @param a Borrowed left range, not NULL.
 * @param b Borrowed right range, not NULL.
 * @return Differential sign for qsort.
 */
static int compare_folds(const void *a, const void *b)
{
    size_t x = ((const code_fold_range *)a)->header;
    size_t y = ((const code_fold_range *)b)->header;
    return (x > y) - (x < y);
}

/**
 * @brief Collects blocks and merges nested or intersecting ranges.
 * @param document A non-null, borrowed document on its UI thread.
 * @param annotations Borrowing annotations; NULL is allowed with annotation_count=0.
 * @param annotation_count Number of annotations.
 * @param include_open A non-zero value also includes open blocks.
 * @param map Required output, ranges are passed to the caller for tkui_free.
 * @return OK or MEMORY, if the list is empty, no memory is allocated.
 */
static tkui_status collect_fold_ranges(const tkui_code_document *document,
                                       const tkui_code_annotation *annotations,
                                       size_t annotation_count,
                                       int include_open,
                                       code_folds *map)
{
    size_t i, count = 0;
    map->ranges = NULL;
    map->count = 0;
    for (i = 0; i < annotation_count; ++i)
    {
        const tkui_code_annotation *a = &annotations[i];
        if (a->kind == TKUI_CODE_ANNOTATION_FOLD && (include_open || a->collapsed))
        {
            ++count;
        }
    }
    if (!count)
    {
        return TKUI_OK;
    }
    map->ranges = tkui_alloc(count * sizeof(*map->ranges));
    if (!map->ranges)
    {
        return TKUI_ERROR_MEMORY;
    }
    count = 0;
    for (i = 0; i < annotation_count; ++i)
    {
        const tkui_code_annotation *a = &annotations[i];
        if (a->kind == TKUI_CODE_ANNOTATION_FOLD && (include_open || a->collapsed))
        {
            code_fold_range *r = &map->ranges[count];
            r->header = tkui_code_document_line_at(document, a->first);
            r->last = tkui_code_document_line_at(document, a->last);
            if (r->last > r->header)
            {
                ++count;
            }
        }
    }
    qsort(map->ranges, count, sizeof(*map->ranges), compare_folds);
    for (i = 0; i < count; ++i)
    {
        code_fold_range r = map->ranges[i];
        if (map->count && r.header <= map->ranges[map->count - 1].last)
        {
            code_fold_range *previous = &map->ranges[map->count - 1];
            if (r.last > previous->last)
            {
                previous->last = r.last;
            }
        }
        else
        {
            map->ranges[map->count++] = r;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Collects active scrolls for navigation and scroll calculation.
 * @param code Borrowed UI thread controller, not NULL.
 * @param map Mandatory output, ranges are released by the caller via tkui_free.
 * @return OK or MEMORY; empty list does not allocate memory.
 */
static tkui_status collect_folds(const tkui_sdl_code_editor *code, code_folds *map)
{
    return collect_fold_ranges(code->document, code->annotations, code->annotation_count, 0, map);
}

/**
 * @brief Converts the document line number to the visible row number.
 * @param map Borrowed roll map, not NULL.
 * @param line The logical string number from zero.
 * @return Index of visible row, hidden position rounded to header.
 */
static size_t visible_row(const code_folds *map, size_t line)
{
    size_t i, hidden = 0;
    for (i = 0; i < map->count && map->ranges[i].header < line; ++i)
    {
        code_fold_range r = map->ranges[i];
        if (line <= r.last)
        {
            return r.header - hidden;
        }
        hidden += r.last - r.header;
    }
    return line - hidden;
}

/**
 * @brief Converts the index of the visible row to the source string.
 * @param map Borrowed roll map, not NULL.
 * @param row The index of the visible string from zero within the document boundaries.
 * @return The index of the always visible logical string.
 */
static size_t logical_row(const code_folds *map, size_t row)
{
    size_t i;
    for (i = 0; i < map->count && map->ranges[i].header < row; ++i)
    {
        row += map->ranges[i].last - map->ranges[i].header;
    }
    return row;
}

/**
 * @brief Expand the wrappers that hide the programmatically selected cart.
 * @param code A live controller with annotations for the current revision, not NULL.
 * @param caret The byte position of the cart.
 * @return Returns nothing, removes collapsed only from the blocks containing the cart.
 */
void tkui_sdl_code_reveal_folds(tkui_sdl_code_editor *code, size_t caret)
{
    size_t i, line = tkui_code_document_line_at(code->document, caret);
    for (i = 0; i < code->annotation_count; ++i)
    {
        tkui_code_annotation *a = &code->annotations[i];
        if (a->kind == TKUI_CODE_ANNOTATION_FOLD && a->collapsed &&
            line > tkui_code_document_line_at(code->document, a->first) &&
            line <= tkui_code_document_line_at(code->document, a->last))
        {
            a->collapsed = 0;
        }
    }
}

/**
 * @brief Selects the start of the scroll axis for the inclusion range.
 * @param current The current start of the axis from zero.
 * @param first The first element in the range.
 * @param last The last element, not less than first.
 * @param capacity Axle capacity, at least one element.
 * @param type Display strategy; CENTER_IF_OUTSIDE is already reduced to CENTER or omitted.
 * @return Starting over; for too large a range, the first item has priority.
 */
static size_t code_reveal_axis(
    size_t current, size_t first, size_t last, size_t capacity, tkui_code_reveal_type type)
{
    size_t span = last - first;
    if (type == TKUI_CODE_REVEAL_TOP || span >= capacity)
    {
        return first;
    }
    if (type == TKUI_CODE_REVEAL_CENTER)
    {
        size_t margin = (capacity - 1 - span) / 2;
        return first > margin ? first - margin : 0;
    }
    if (first < current)
    {
        return first;
    }
    if (last - current >= capacity)
    {
        return last - capacity + 1;
    }
    return current;
}

/**
 * @brief Calculates the display of the range by visible rows, revealing intersecting wraps.
 * @param code A live state of the UI thread with a checked range_pending request, not NULL.
 * @return OK or MEMORY; text, selections and history are saved.
 */
tkui_status tkui_sdl_code_reveal_range(tkui_sdl_code_editor *code)
{
    const tkui_code_document *document = code->document;
    size_t first_line = tkui_code_document_line_at(document, code->reveal_first);
    size_t last_line = tkui_code_document_line_at(
        document,
        code->reveal_last > code->reveal_first ? code->reveal_last - 1 : code->reveal_last);
    size_t last_byte = code->reveal_last;
    size_t i, first_row, last_row, row, column, end_column;
    int unfolded = 0;
    code_folds map;
    tkui_core_rect anchor;
    tkui_code_reveal_type type = code->reveal_type;
    tkui_status status;

    /* The beginning of the next row is not in the semi-open range. */
    if (tkui_code_document_line_at(document, last_byte) > last_line)
    {
        last_byte = tkui_code_document_line_end(document, last_line);
    }
    for (i = 0; i < code->annotation_count; ++i)
    {
        tkui_code_annotation *annotation = &code->annotations[i];
        if (annotation->kind == TKUI_CODE_ANNOTATION_FOLD && annotation->collapsed &&
            last_line > tkui_code_document_line_at(document, annotation->first) &&
            first_line <= tkui_code_document_line_at(document, annotation->last))
        {
            annotation->collapsed = 0;
            unfolded = 1;
        }
    }
    if (!unfolded &&
        (type == TKUI_CODE_REVEAL_DEFAULT || type == TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE) &&
        tkui_code_view_anchor(code->view, code->reveal_first, &anchor) &&
        tkui_code_view_anchor(code->view, last_byte, &anchor))
    {
        return TKUI_OK;
    }
    status = collect_folds(code, &map);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (type == TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE)
    {
        type = TKUI_CODE_REVEAL_CENTER;
    }
    first_row = visible_row(&map, first_line);
    last_row = visible_row(&map, last_line);
    row = code_reveal_axis(visible_row(&map, code->first_line),
                           first_row,
                           last_row,
                           tkui_code_view_rows(code->view),
                           type);
    code->first_line = logical_row(&map, row);
    tkui_free(map.ranges);

    column = tkui_code_document_column(document, code->reveal_first);
    end_column = first_line == last_line ? tkui_code_document_column(document, last_byte) : column;
    code->first_column = code_reveal_axis(code->first_column,
                                          column,
                                          end_column,
                                          tkui_code_view_columns(code->view),
                                          TKUI_CODE_REVEAL_DEFAULT);
    return TKUI_OK;
}

/**
 * @brief Moves all carts after calculating the visible rows, keeping the original column.
 * @param code A live controller, not NULL.
 * @param command Model command, including navigation by part of names through collapsed strings.
 * @param extend A non-zero value preserves the anchor.
 * @param steps Number of visible rows for Up/Down and page navigation.
 * @return OK or error; the allocations are published in a single atomic operation.
 */
static tkui_status code_move(tkui_sdl_code_editor *code,
                             tkui_code_command command,
                             int extend,
                             size_t steps)
{
    tkui_code_document *d = code->document;
    size_t i, count = tkui_code_document_selection_count(d);
    size_t last_line = tkui_code_document_line_count(d) - 1, last_row;
    tkui_code_selection *ranges;
    code_folds map;
    int vertical = command == TKUI_CODE_UP || command == TKUI_CODE_DOWN;
    int right = command == TKUI_CODE_RIGHT || command == TKUI_CODE_WORD_RIGHT ||
                command == TKUI_CODE_WORD_PART_RIGHT;
    tkui_status status;
    if (!vertical && !right && command != TKUI_CODE_LEFT && command != TKUI_CODE_WORD_LEFT &&
        command != TKUI_CODE_WORD_PART_LEFT && command != TKUI_CODE_DOC_END)
    {
        return tkui_code_document_command(d, command, extend);
    }
    status = collect_folds(code, &map);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!map.count && steps == 1)
    {
        tkui_free(map.ranges);
        return tkui_code_document_command(d, command, extend);
    }
    ranges = tkui_alloc(count * sizeof(*ranges));
    if (!ranges)
    {
        tkui_free(map.ranges);
        return TKUI_ERROR_MEMORY;
    }
    last_row = visible_row(&map, last_line);
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection sel = tkui_code_document_selection(d, i);
        size_t line = tkui_code_document_line_at(d, sel.caret);
        size_t row = visible_row(&map, line), target;
        if (vertical)
        {
            size_t column = tkui_code_document_visual_column(d, sel.caret);
            if (command == TKUI_CODE_UP)
            {
                row -= steps > row ? row : steps;
            }
            else
            {
                row += steps > last_row - row ? last_row - row : steps;
            }
            target = tkui_code_document_visual_offset(d, logical_row(&map, row), column);
        }
        else
        {
            size_t header;
            status = tkui_code_document_move_target(d, sel, command, extend, &target);
            if (status != TKUI_OK)
            {
                break;
            }
            line = tkui_code_document_line_at(d, target);
            row = visible_row(&map, line);
            header = logical_row(&map, row);
            if (header != line)
            {
                target = right && row < last_row
                             ? tkui_code_document_line_start(d, logical_row(&map, row + 1))
                             : tkui_code_document_line_end(d, header);
            }
        }
        ranges[i].caret = target;
        ranges[i].anchor = extend ? sel.anchor : target;
    }
    if (status == TKUI_OK)
    {
        status = tkui_code_document_set_selections(d, ranges, count);
    }
    tkui_free(ranges);
    tkui_free(map.ranges);
    return status;
}

/**
 * @brief Allows only view commands in read-only user access mode.
 * @param command A model command or UI action from a combination table.
 * @return 1 for navigation, scrolling, selecting, copying, searching and saving.
 */
static int code_read_only_action(int command)
{
    /* The user command can switch between documents; its changes are checked by the application. */
    if (command >= TKUI_CODE_ACTION_CUSTOM_FIRST && command <= TKUI_CODE_ACTION_CUSTOM_LAST)
    {
        return 1;
    }
    switch (command)
    {
        case TKUI_CODE_LEFT:
        case TKUI_CODE_RIGHT:
        case TKUI_CODE_UP:
        case TKUI_CODE_DOWN:
        case TKUI_CODE_HOME:
        case TKUI_CODE_END:
        case TKUI_CODE_DOC_HOME:
        case TKUI_CODE_DOC_END:
        case TKUI_CODE_WORD_LEFT:
        case TKUI_CODE_WORD_RIGHT:
        /* Part navigation is also available in read-only mode. */
        case TKUI_CODE_WORD_PART_LEFT:
        case TKUI_CODE_WORD_PART_RIGHT:
        case TKUI_CODE_SELECT_ALL:
        case TKUI_CODE_SELECT_NEXT_OCCURRENCE:
        case TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE:
        case TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE:
        case TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE:
        case TKUI_CODE_FIND_NEXT_SELECTED:
        case TKUI_CODE_FIND_PREVIOUS_SELECTED:
        case TKUI_CODE_SELECT_ALL_OCCURRENCES:
        case TKUI_CODE_SELECT_LINES:
        case TKUI_CODE_EXPAND_SELECTION:
        case TKUI_CODE_SHRINK_SELECTION:
        case TKUI_CODE_CURSORS_AT_LINE_ENDS:
        case TKUI_CODE_ADD_CURSOR_ABOVE:
        case TKUI_CODE_ADD_CURSOR_BELOW:
        case TKUI_CODE_REMOVE_SECONDARY_CURSORS:
        case TKUI_CODE_CURSOR_UNDO:
        case TKUI_CODE_CURSOR_REDO:
        case TKUI_CODE_ACTION_COPY:
        case TKUI_CODE_ACTION_SAVE:
        case TKUI_CODE_ACTION_FIND:
        case TKUI_CODE_ACTION_PAGE_UP:
        case TKUI_CODE_ACTION_PAGE_DOWN:
        case TKUI_CODE_ACTION_SCROLL_LINE_UP:
        case TKUI_CODE_ACTION_SCROLL_LINE_DOWN:
        case TKUI_CODE_ACTION_SCROLL_PAGE_UP:
        case TKUI_CODE_ACTION_SCROLL_PAGE_DOWN:
        case TKUI_CODE_ACTION_TOGGLE_TAB_FOCUS:
        case TKUI_CODE_ACTION_NEXT_DIAGNOSTIC:
        case TKUI_CODE_ACTION_PREVIOUS_DIAGNOSTIC:
        case TKUI_CODE_ACTION_GOTO_BRACKET:
        case TKUI_CODE_ACTION_FOLD:
        case TKUI_CODE_ACTION_UNFOLD:
        case TKUI_CODE_ACTION_TOGGLE_FOLD:
        case TKUI_CODE_ACTION_FOLD_RECURSIVELY:
        case TKUI_CODE_ACTION_UNFOLD_RECURSIVELY:
        case TKUI_CODE_ACTION_FOLD_LEVEL_1:
        case TKUI_CODE_ACTION_FOLD_LEVEL_2:
        case TKUI_CODE_ACTION_FOLD_LEVEL_3:
        case TKUI_CODE_ACTION_FOLD_LEVEL_4:
        case TKUI_CODE_ACTION_FOLD_LEVEL_5:
        case TKUI_CODE_ACTION_FOLD_LEVEL_6:
        case TKUI_CODE_ACTION_FOLD_LEVEL_7:
        case TKUI_CODE_ACTION_FOLD_ALL:
        case TKUI_CODE_ACTION_UNFOLD_ALL:
        case TKUI_CODE_ACTION_GOTO_PARENT_FOLD:
        case TKUI_CODE_ACTION_GOTO_PREVIOUS_FOLD:
        case TKUI_CODE_ACTION_GOTO_NEXT_FOLD:
        case TKUI_CODE_ACTION_FOLD_ALL_EXCEPT:
        case TKUI_CODE_ACTION_UNFOLD_ALL_EXCEPT:
            return 1;
        default:
            return 0;
    }
}

static tkui_status scroll_view(tkui_widget *node, double horizontal, double vertical);

/**
 * @brief Performs navigation, scroll, or edit; callbacks can delete a node.
 * @param node A non-null, live editor on its UI thread.
 * @param key A copy of the key combination that is saved when replacing the keymap from the callback.
 * @param repeat A non-zero value means that the key is auto-repeated.
 * @return Command or platform status, including ARGUMENT for an unknown command.
 */
static tkui_status code_action(tkui_widget *node, tkui_code_binding key, int repeat)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_code_document *d = code->document;
    tkui_status status = TKUI_OK;
    char *paste = NULL;
    size_t rows;
    if (code->read_only && !code_read_only_action(key.command))
    {
        return TKUI_OK;
    }
    switch (key.command)
    {
        case TKUI_CODE_ACTION_TOGGLE_TAB_FOCUS:
            if (!repeat)
            {
                tkui_sdl_code_set_tab_focus(node, !code->tab_moves_focus);
            }
            return TKUI_OK;
        case TKUI_CODE_ACTION_TOGGLE_OVERWRITE:
            if (!repeat)
            {
                tkui_sdl_code_set_overwrite(node, !code->overwrite);
            }
            return TKUI_OK;
        case TKUI_CODE_ACTION_COPY:
        case TKUI_CODE_ACTION_CUT:
            return code_copy(d, key.command == TKUI_CODE_ACTION_CUT);
        case TKUI_CODE_ACTION_PASTE:
            if (tkui_sdl_clipboard_get(&paste) != TKUI_SDL_OK)
            {
                return TKUI_ERROR_PLATFORM;
            }
            status = tkui_code_document_paste(d, paste, !code->paste_full);
            tkui_sdl_release_text(paste);
            return status;
        case TKUI_CODE_ACTION_SAVE:
            tkui_sdl_app_value_event(node, TKUI_CODE_SAVE, 0);
            return TKUI_OK;
        case TKUI_CODE_ACTION_FIND:
            tkui_sdl_app_value_event(node, TKUI_CODE_FIND, 0);
            return TKUI_OK;
        case TKUI_CODE_ACTION_REPLACE:
            tkui_sdl_app_value_event(node, TKUI_CODE_REPLACE, 0);
            return TKUI_OK;
        case TKUI_CODE_ACTION_COMPLETE:
            tkui_sdl_app_value_event(node, TKUI_CODE_COMPLETE, 0);
            return TKUI_OK;
        case TKUI_CODE_ACTION_NEXT_DIAGNOSTIC:
        case TKUI_CODE_ACTION_PREVIOUS_DIAGNOSTIC:
        {
            int found;
            /* Native input is already in the transaction: public UI checks are not allowed here. */
            return tkui_sdl_code_goto_diagnostic(
                node, key.command == TKUI_CODE_ACTION_PREVIOUS_DIAGNOSTIC, &found);
        }
        case TKUI_CODE_ACTION_GOTO_BRACKET:
        {
            int found;
            return tkui_sdl_code_goto_bracket(node, key.extend, &found);
        }
        case TKUI_CODE_ACTION_FOLD:
        case TKUI_CODE_ACTION_UNFOLD:
        case TKUI_CODE_ACTION_TOGGLE_FOLD:
        case TKUI_CODE_ACTION_FOLD_RECURSIVELY:
        case TKUI_CODE_ACTION_UNFOLD_RECURSIVELY:
            return repeat ? TKUI_OK
                          : tkui_sdl_code_fold_at_caret(node, (tkui_code_action)key.command);
        case TKUI_CODE_ACTION_FOLD_ALL:
        case TKUI_CODE_ACTION_UNFOLD_ALL:
            return repeat ? TKUI_OK
                          : tkui_sdl_code_fold_all(node, key.command == TKUI_CODE_ACTION_FOLD_ALL);
        case TKUI_CODE_ACTION_GOTO_PARENT_FOLD:
        case TKUI_CODE_ACTION_GOTO_PREVIOUS_FOLD:
        case TKUI_CODE_ACTION_GOTO_NEXT_FOLD:
            return tkui_sdl_code_goto_fold(node, (tkui_code_action)key.command);
        case TKUI_CODE_ACTION_FOLD_ALL_EXCEPT:
        case TKUI_CODE_ACTION_UNFOLD_ALL_EXCEPT:
            return repeat ? TKUI_OK
                          : tkui_sdl_code_fold_all_except(
                                node, key.command == TKUI_CODE_ACTION_FOLD_ALL_EXCEPT);
        case TKUI_CODE_ACTION_FOLD_LEVEL_1:
        case TKUI_CODE_ACTION_FOLD_LEVEL_2:
        case TKUI_CODE_ACTION_FOLD_LEVEL_3:
        case TKUI_CODE_ACTION_FOLD_LEVEL_4:
        case TKUI_CODE_ACTION_FOLD_LEVEL_5:
        case TKUI_CODE_ACTION_FOLD_LEVEL_6:
        case TKUI_CODE_ACTION_FOLD_LEVEL_7:
            return repeat ? TKUI_OK
                          : tkui_sdl_code_fold_level(
                                node, key.command - TKUI_CODE_ACTION_FOLD_LEVEL_1 + 1);
        case TKUI_CODE_ACTION_PAGE_UP:
        case TKUI_CODE_ACTION_PAGE_DOWN:
            rows = tkui_code_view_rows(code->view);
            return code_move(code,
                             key.command == TKUI_CODE_ACTION_PAGE_UP ? TKUI_CODE_UP
                                                                     : TKUI_CODE_DOWN,
                             key.extend,
                             rows ? rows : 1);
        case TKUI_CODE_ACTION_SCROLL_LINE_UP:
        case TKUI_CODE_ACTION_SCROLL_LINE_DOWN:
            return scroll_view(node, 0, key.command == TKUI_CODE_ACTION_SCROLL_LINE_UP ? -1 : 1);
        case TKUI_CODE_ACTION_SCROLL_PAGE_UP:
        case TKUI_CODE_ACTION_SCROLL_PAGE_DOWN:
            rows = tkui_code_view_rows(code->view);
            return scroll_view(node,
                               0,
                               (double)(rows ? rows : 1) *
                                   (key.command == TKUI_CODE_ACTION_SCROLL_PAGE_UP ? -1 : 1));
        default:
            if (key.command >= TKUI_CODE_ACTION_CUSTOM_FIRST &&
                key.command <= TKUI_CODE_ACTION_CUSTOM_LAST)
            {
                tkui_sdl_app_value_event(node, TKUI_CODE_COMMAND, key.command);
                return TKUI_OK;
            }
            if (key.command >= TKUI_CODE_LEFT && key.command <= TKUI_CODE_SHRINK_SELECTION)
            {
                return code_move(code, (tkui_code_command)key.command, key.extend, 1);
            }
            return TKUI_ERROR_ARGUMENT;
    }
}

/**
 * @brief Finds the visible header if the string is hidden when collapsed.
 * @param map Borrowed map of non-intersecting wraps, not NULL.
 * @param line A logical string from zero.
 * @return The number of the visible line, the same as line for the open line.
 */
static size_t folded_header(const code_folds *map, size_t line)
{
    size_t first = 0, last = map->count;
    while (first < last)
    {
        size_t middle = first + (last - first) / 2;
        if (map->ranges[middle].last < line)
        {
            first = middle + 1;
        }
        else
        {
            last = middle;
        }
    }
    return first < map->count && map->ranges[first].header < line ? map->ranges[first].header
                                                                  : line;
}

/**
 * @brief Moves the hidden ends of the selections to the end of the visible headers.
 * @param code Live editor controller, not NULL.
 * @param map Borrowed map of future wraps, not NULL.
 * @return OK or MEMORY, if failed the selection and scroll area are saved.
 */
static tkui_status close_rows(tkui_sdl_code_editor *code, const code_folds *map)
{
    tkui_code_document *d = code->document;
    size_t i, j, count = tkui_code_document_selection_count(d);
    tkui_code_selection *ranges = NULL;
    tkui_status status = TKUI_OK;
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection sel = tkui_code_document_selection(d, i);
        size_t anchor = tkui_code_document_line_at(d, sel.anchor);
        size_t caret = tkui_code_document_line_at(d, sel.caret);
        size_t anchor_header = folded_header(map, anchor);
        size_t caret_header = folded_header(map, caret);
        if (anchor_header == anchor && caret_header == caret)
        {
            continue;
        }
        if (!ranges)
        {
            ranges = tkui_alloc(count * sizeof(*ranges));
            if (!ranges)
            {
                return TKUI_ERROR_MEMORY;
            }
            for (j = 0; j < count; ++j)
            {
                ranges[j] = tkui_code_document_selection(d, j);
            }
        }
        if (anchor_header != anchor)
        {
            ranges[i].anchor = tkui_code_document_line_end(d, anchor_header);
        }
        if (caret_header != caret)
        {
            ranges[i].caret = tkui_code_document_line_end(d, caret_header);
        }
    }
    if (ranges)
    {
        status = tkui_code_document_set_selections(d, ranges, count);
        tkui_free(ranges);
    }
    if (status == TKUI_OK)
    {
        code->first_line = folded_header(map, code->first_line);
        /* Explicit collapse cancels the previously ordered display of the hidden range. */
        code->range_pending = 0;
    }
    return status;
}

/**
 * @brief Prepares the selection and scroll for collapse of a single range.
 * @param code Live editor controller, not NULL.
 * @param header The logical string of the open header from zero.
 * @param last The last logical string of the block inclusive.
 * @return OK or MEMORY; if failed, the selection and scroll are saved.
 */
static tkui_status close_block_rows(tkui_sdl_code_editor *code, size_t header, size_t last)
{
    code_fold_range range = { header, last };
    code_folds map = { &range, 1 };
    return close_rows(code, &map);
}

/**
 * @brief Changes the visibility of an existing block after preparation of the selections.
 * @param node A non-null, live editor on its UI thread.
 * @param fold The borrowed wrap annotation is not NULL; callback can remove it.
 * @param collapsed 1 collapses the block, 0 unfolds it.
 * @return OK or MEMORY; on failure, preserves visibility, selections, and scroll.
 */
static tkui_status set_fold(tkui_widget *node, tkui_code_annotation *fold, int collapsed)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_code_document *d = code->document;
    if (fold->collapsed == collapsed)
    {
        return TKUI_OK;
    }
    if (collapsed)
    {
        tkui_status status = close_block_rows(code,
                                              tkui_code_document_line_at(d, fold->first),
                                              tkui_code_document_line_at(d, fold->last));
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    fold->collapsed = collapsed;
    tkui_sdl_code_changed(node, 1);
    return TKUI_OK;
}

/**
 * @brief Finds the closing bracket for a block starting at the specified line.
 * @param code Borrowed UI thread controller, not NULL.
 * @param line A valid logical string from zero.
 * @return The shift of the closing bracket in UTF-8 bytes or SIZE_MAX without a pair.
 */
static size_t find_braces_on_line(const tkui_sdl_code_editor *code, size_t line)
{
    const tkui_code_document *d = code->document;
    size_t i, depth = 0, token = 0;
    size_t first = tkui_code_document_line_start(d, line);
    size_t end = tkui_code_document_line_end(d, line);
    size_t limit = tkui_code_document_length(d);
    char block[1024];
    while (first < limit)
    {
        size_t bytes = tkui_code_document_read(d, first, block, sizeof(block));
        for (i = 0; i < bytes; ++i)
        {
            size_t pos = first + i;
            if (!depth && pos >= end)
            {
                return SIZE_MAX;
            }
            while (token < code->span_count && code->spans[token].end <= pos)
            {
                ++token;
            }
            if (token < code->span_count && code->spans[token].start <= pos)
            {
                tkui_code_token_kind kind = tkui_code_token_base(
                    code->token_styles, code->token_style_count, code->spans[token].kind);
                if (kind == TKUI_CODE_TOKEN_STRING || kind == TKUI_CODE_TOKEN_COMMENT)
                {
                    continue;
                }
            }
            if (block[i] == '{')
            {
                ++depth;
            }
            else if (depth && block[i] == '}')
            {
                --depth;
                if (!depth && pos >= end)
                {
                    return pos;
                }
            }
        }
        first += bytes;
    }
    return SIZE_MAX;
}

/**
 * @brief Inserts a new bracketed block before the automatically found annotations.
 * @param items Borrowed annotation array; NULL allowed at count=0.
 * @param count Number of annotations.
 * @param explicit_count The number of explicit annotations before automatic ones, no more than count.
 * @param first The shift of the beginning of the header line in UTF-8 bytes.
 * @param last The shift of the closing bracket in UTF-8 bytes.
 * @return New array for tkui_free or NULL on memory failure; captions borrowed.
 */
static tkui_code_annotation *insert_brace_fold(const tkui_code_annotation *items,
                                               size_t count,
                                               size_t explicit_count,
                                               size_t first,
                                               size_t last)
{
    tkui_code_annotation *copy;
    if (count >= SIZE_MAX / sizeof(*copy))
    {
        return NULL;
    }
    copy = tkui_alloc((count + 1) * sizeof(*copy));
    if (!copy)
    {
        return NULL;
    }
    if (explicit_count)
    {
        memcpy(copy, items, explicit_count * sizeof(*copy));
    }
    if (explicit_count < count)
    {
        memcpy(copy + explicit_count + 1,
               items + explicit_count,
               (count - explicit_count) * sizeof(*copy));
    }
    copy[explicit_count] =
        (tkui_code_annotation){ TKUI_CODE_ANNOTATION_FOLD, first, last, NULL, 0 };
    return copy;
}

/**
 * @brief Collapses the bracketed block on the specified heading without a ready annotation.
 * @param node A non-null, live editor on its UI thread.
 * @param line A valid logical string from zero.
 * @return OK, including no pair, or MEMORY; on failure the state is retained.
 */
static tkui_status fold_braces_on_line(tkui_widget *node, size_t line)
{
    tkui_sdl_code_editor *code = node->code;
    const tkui_code_document *document = code->document;
    size_t last = find_braces_on_line(code, line);
    if (last == SIZE_MAX)
    {
        return TKUI_OK;
    }
    size_t count = code->annotation_count;
    size_t index = count - code->indentation_fold_count;
    tkui_code_annotation *items = insert_brace_fold(
        code->annotations, count, index, tkui_code_document_line_start(document, line), last);
    if (!items)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_status status = tkui_sdl_code_reserve_annotations(code, count + 1, code->diagnostic_count);
    if (status == TKUI_OK)
    {
        status = close_block_rows(code, line, tkui_code_document_line_at(document, last));
    }
    if (status != TKUI_OK)
    {
        tkui_free(items);
        return status;
    }
    items[index].collapsed = 1;
    tkui_free(code->annotations);
    code->annotations = items;
    code->annotation_count = count + 1;
    code->indentation_fold_tab_width = 0;
    tkui_sdl_code_changed(node, 1);
    return TKUI_OK;
}

/** @brief How to select ranges for a single roll command. */
typedef enum code_fold_scope
{
    CODE_FOLD_DOCUMENT,
    CODE_FOLD_CARET,
    CODE_FOLD_HEADER,
    CODE_FOLD_LEVEL,
    CODE_FOLD_EXCEPT_SELECTED
} code_fold_scope;

static tkui_status fold_batch(tkui_widget *node,
                              int collapsed,
                              code_fold_scope scope,
                              size_t target);

/**
 * @brief Toggles the title bar when clicking on the roll field.
 * @param node A non-null, live editor on its UI thread.
 * @param line A string starting from zero.
 * @param recursive A non-zero value applies the state to nested blocks.
 * @return OK or argument or memory error.
 */
tkui_status tkui_sdl_code_fold(tkui_widget *node, size_t line, int recursive)
{
    tkui_sdl_code_editor *code = node->code;
    size_t i;
    if (line >= tkui_code_document_line_count(code->document))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (i = 0; i < code->annotation_count; ++i)
    {
        tkui_code_annotation *fold = &code->annotations[i];
        if (fold->kind == TKUI_CODE_ANNOTATION_FOLD &&
            tkui_code_document_line_at(code->document, fold->first) == line)
        {
            return recursive ? fold_batch(node, !fold->collapsed, CODE_FOLD_HEADER, line)
                             : set_fold(node, fold, !fold->collapsed);
        }
    }
    return recursive ? fold_batch(node, 1, CODE_FOLD_HEADER, line)
                     : fold_braces_on_line(node, line);
}

/**
 * @brief Finds the nearest block of the main cart and changes its visibility.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param action A single or recursive roll-down command is checked under the cart.
 * @return OK if the command is executed or the block is missing or MEMORY.
 */
tkui_status tkui_sdl_code_fold_at_caret(tkui_widget *node, tkui_code_action action)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_code_document *d = code->document;
    size_t line = tkui_code_document_line_at(d, tkui_code_document_selection(d, 0).caret);
    size_t i;
    tkui_code_annotation *nearest = NULL;
    if (action == TKUI_CODE_ACTION_FOLD_RECURSIVELY ||
        action == TKUI_CODE_ACTION_UNFOLD_RECURSIVELY)
    {
        return fold_batch(node, action == TKUI_CODE_ACTION_FOLD_RECURSIVELY, CODE_FOLD_CARET, line);
    }
    for (i = 0; i < code->annotation_count; ++i)
    {
        tkui_code_annotation *fold = &code->annotations[i];
        if (fold->kind == TKUI_CODE_ANNOTATION_FOLD &&
            (action != TKUI_CODE_ACTION_UNFOLD || fold->collapsed) &&
            tkui_code_document_line_at(d, fold->first) <= line &&
            tkui_code_document_line_at(d, fold->last) >= line &&
            (!nearest || fold->first > nearest->first ||
             (fold->first == nearest->first && fold->last < nearest->last)))
        {
            nearest = fold;
        }
    }
    if (nearest)
    {
        int collapsed = action == TKUI_CODE_ACTION_FOLD ||
                        (action == TKUI_CODE_ACTION_TOGGLE_FOLD && !nearest->collapsed);
        return set_fold(node, nearest, collapsed);
    }
    return action == TKUI_CODE_ACTION_UNFOLD ? TKUI_OK : fold_braces_on_line(node, line);
}

/**
 * @brief Describes a block by indentation and links it to the nearest still open block.
 */
typedef struct code_indentation_fold
{
    size_t first, last;
    size_t indent, parent;
} code_indentation_fold;

/**
 * @brief Measures opening spaces and tabs of a single line.
 * @param document A non-null, borrowed document on its UI thread.
 * @param first The beginning of the string in UTF-8 bytes.
 * @param last End of string in UTF-8 bytes before the string is translated.
 * @param tab_width Tab width in columns, greater than zero.
 * @return The column of the first content byte or SIZE_MAX for an empty string.
 */
static size_t indentation(const tkui_code_document *document,
                          size_t first,
                          size_t last,
                          unsigned tab_width)
{
    size_t column = 0;
    while (first < last)
    {
        char bytes[128];
        size_t available = last - first;
        size_t read = tkui_code_document_read(
            document, first, bytes, available < sizeof(bytes) ? available : sizeof(bytes));
        size_t i;
        for (i = 0; i < read; ++i)
        {
            size_t width = 1;
            if (bytes[i] == '\t')
            {
                width = tab_width - column % tab_width;
            }
            else if (bytes[i] != ' ')
            {
                return column;
            }
            column = width < SIZE_MAX - column ? column + width : SIZE_MAX - 1;
        }
        first += read;
    }
    return SIZE_MAX;
}

/**
 * @brief Finds multiline blocks by increment of indentation, skipping empty lines.
 * @param document A non-null, borrowed document on its UI thread.
 * @param tab_width Tab width in columns, greater than zero.
 * @param result Mandatory array output for tkui_free, NULL if no blocks.
 * @param count Required output of the number of blocks in order of headings.
 * @return OK or MEMORY; if error, the outputs are reset.
 */
static tkui_status find_indentation_folds(const tkui_code_document *document,
                                          unsigned tab_width,
                                          code_indentation_fold **result,
                                          size_t *count)
{
    const size_t maximum = SIZE_MAX / sizeof(**result);
    size_t lines = tkui_code_document_line_count(document);
    size_t line, used = 0, capacity = 0, top = SIZE_MAX;
    size_t previous = 0, previous_indent = SIZE_MAX;
    code_indentation_fold *folds = NULL;
    *result = NULL;
    *count = 0;
    for (line = 0; line < lines; ++line)
    {
        size_t first = tkui_code_document_line_start(document, line);
        size_t indent =
            indentation(document, first, tkui_code_document_line_end(document, line), tab_width);
        if (indent == SIZE_MAX)
        {
            continue;
        }
        /* Return to header indent closes the block on the last content line. */
        while (top != SIZE_MAX && indent <= folds[top].indent)
        {
            folds[top].last = previous;
            top = folds[top].parent;
        }
        if (indent > previous_indent)
        {
            if (used == capacity)
            {
                size_t next = capacity < maximum / 2 ? capacity * 2 : maximum;
                code_indentation_fold *copy;
                if (!capacity)
                {
                    next = 16;
                }
                copy = used < next ? tkui_alloc(next * sizeof(*copy)) : NULL;
                if (!copy)
                {
                    tkui_free(folds);
                    return TKUI_ERROR_MEMORY;
                }
                if (used)
                {
                    memcpy(copy, folds, used * sizeof(*copy));
                }
                tkui_free(folds);
                folds = copy;
                capacity = next;
            }
            folds[used] = (code_indentation_fold){ previous, previous, previous_indent, top };
            top = used++;
        }
        previous = first;
        previous_indent = indent;
    }
    while (top != SIZE_MAX)
    {
        folds[top].last = previous;
        top = folds[top].parent;
    }
    *result = folds;
    *count = used;
    return TKUI_OK;
}

/**
 * @brief Prepares a new array of indented wraps, preserving explicit editor annotations.
 * @param code Borrowed UI thread controller, not NULL.
 * @param tab_width Tab width in columns, greater than zero.
 * @param result Required array output for tkui_free; captions borrowed.
 * @param count Mandatory output of total number of annotations.
 * @return OK or MEMORY, if no substitution, the array is NULL.
 */
static tkui_status prepare_indentation_folds(const tkui_sdl_code_editor *code,
                                             unsigned tab_width,
                                             tkui_code_annotation **result,
                                             size_t *count)
{
    const tkui_code_document *document = code->document;
    size_t explicit_count = code->annotation_count - code->indentation_fold_count;
    size_t i, candidate_count, added, old = explicit_count;
    code_indentation_fold *candidates;
    tkui_code_annotation *copy = NULL;
    tkui_status status = find_indentation_folds(document, tab_width, &candidates, &candidate_count);
    *result = NULL;
    *count = explicit_count;
    if (status != TKUI_OK)
    {
        return status;
    }
    added = candidate_count;
    for (i = 0; i < explicit_count && added; ++i)
    {
        if (code->annotations[i].kind == TKUI_CODE_ANNOTATION_FOLD)
        {
            size_t line = tkui_code_document_line_at(document, code->annotations[i].first);
            size_t first = tkui_code_document_line_start(document, line);
            size_t lo = 0, hi = candidate_count;
            while (lo < hi)
            {
                size_t middle = lo + (hi - lo) / 2;
                if (candidates[middle].first < first)
                {
                    lo = middle + 1;
                }
                else
                {
                    hi = middle;
                }
            }
            /* An explicit range has priority over its header row. */
            if (lo < candidate_count && candidates[lo].first == first &&
                candidates[lo].last != SIZE_MAX)
            {
                candidates[lo].last = SIZE_MAX;
                --added;
            }
        }
    }
    if (added || code->indentation_fold_count)
    {
        if (added > SIZE_MAX / sizeof(*copy) - explicit_count)
        {
            tkui_free(candidates);
            return TKUI_ERROR_MEMORY;
        }
        if (explicit_count + added)
        {
            copy = tkui_alloc((explicit_count + added) * sizeof(*copy));
            if (!copy)
            {
                tkui_free(candidates);
                return TKUI_ERROR_MEMORY;
            }
            if (explicit_count)
            {
                memcpy(copy, code->annotations, explicit_count * sizeof(*copy));
            }
        }
        for (i = 0; i < candidate_count; ++i)
        {
            if (candidates[i].last != SIZE_MAX)
            {
                /* Keep the visibility of the old blocks with the same borders after editing. */
                while (old < code->annotation_count &&
                       code->annotations[old].first < candidates[i].first)
                {
                    ++old;
                }
                copy[(*count)++] =
                    (tkui_code_annotation){ TKUI_CODE_ANNOTATION_FOLD,
                                            candidates[i].first,
                                            candidates[i].last,
                                            NULL,
                                            old < code->annotation_count &&
                                                code->annotations[old].first ==
                                                    candidates[i].first &&
                                                code->annotations[old].last == candidates[i].last &&
                                                code->annotations[old].collapsed };
            }
        }
    }
    tkui_free(candidates);
    *result = copy;
    return TKUI_OK;
}

/**
 * @brief Selects the nearest block for the recursive command.
 * @param document A non-null, borrowed document on its UI thread.
 * @param items Borrowing annotations; NULL is allowed for count=0.
 * @param count Number of annotations.
 * @param line The logical string of the cart from zero.
 * @param collapsed 1 searches for an open block, 0 allows an open block with closed attachments.
 * @param header_only A non-zero value searches for the first block with the header exactly on line.
 * @param root Required output with block boundaries in logical strings.
 * @return 1 if block found, otherwise 0.
 */
static int find_fold_root(const tkui_code_document *document,
                          const tkui_code_annotation *items,
                          size_t count,
                          size_t line,
                          int collapsed,
                          int header_only,
                          code_fold_range *root)
{
    size_t i;
    int found = 0;
    for (i = 0; i < count; ++i)
    {
        if (items[i].kind == TKUI_CODE_ANNOTATION_FOLD &&
            (header_only || !collapsed || !items[i].collapsed))
        {
            size_t header = tkui_code_document_line_at(document, items[i].first);
            size_t last = tkui_code_document_line_at(document, items[i].last);
            if (header_only)
            {
                if (header == line)
                {
                    *root = (code_fold_range){ header, last };
                    return 1;
                }
                continue;
            }
            if (header <= line && line <= last &&
                (!found || header > root->header || (header == root->header && last < root->last)))
            {
                *root = (code_fold_range){ header, last };
                found = 1;
            }
        }
    }
    return found;
}

/**
 * @brief Sets the status of the block and all the inserted envelopes.
 * @param document A non-null, borrowed document on its UI thread.
 * @param items Annotations snapshot, not NULL when count>0.
 * @param count Number of annotations.
 * @param root The boundaries of the selected block in logical rows.
 * @param collapsed The target state of the block and the nested envelopes, 0 or 1.
 * @return 1 if the state of at least one wrapper is different from the target, otherwise 0.
 */
static int set_fold_tree(const tkui_code_document *document,
                         tkui_code_annotation *items,
                         size_t count,
                         code_fold_range root,
                         int collapsed)
{
    size_t i;
    int changed = 0;
    for (i = 0; i < count; ++i)
    {
        if (items[i].kind == TKUI_CODE_ANNOTATION_FOLD && !!items[i].collapsed != collapsed &&
            tkui_code_document_line_at(document, items[i].first) >= root.header &&
            tkui_code_document_line_at(document, items[i].last) <= root.last)
        {
            items[i].collapsed = collapsed;
            changed = 1;
        }
    }
    return changed;
}

/** @brief The range in the logical rows and the position of its annotation in the snapshot. */
typedef struct code_leveled_fold
{
    code_fold_range range;
    size_t index;
} code_leveled_fold;

/**
 * @brief Sorts the headings from the beginning of the document, with the widest ranges going first.
 * @param left Borrowed left range, not NULL.
 * @param right Borrowed right range, not NULL.
 * @return The comparison sign for qsort.
 */
static int compare_leveled_folds(const void *left, const void *right)
{
    const code_leveled_fold *a = left;
    const code_leveled_fold *b = right;
    int headers = compare_folds(&a->range, &b->range);
    return headers ? headers : (a->range.last < b->range.last) - (a->range.last > b->range.last);
}

/**
 * @brief Collects valid block ranges in the order of header rows.
 * @param document A non-null, borrowed document on its UI thread.
 * @param items Borrowing annotations; NULL is allowed for count=0.
 * @param count Number of annotations.
 * @param folds Output array with count capacity, NULL allowed if count=0.
 * @return The number of recorded ranges with source annotation indexes.
 */
static size_t sorted_fold_ranges(const tkui_code_document *document,
                                 const tkui_code_annotation *items,
                                 size_t count,
                                 code_leveled_fold *folds)
{
    size_t i, used = 0;
    for (i = 0; i < count; ++i)
    {
        if (items[i].kind == TKUI_CODE_ANNOTATION_FOLD)
        {
            size_t header = tkui_code_document_line_at(document, items[i].first);
            size_t last = tkui_code_document_line_at(document, items[i].last);
            if (header < last)
            {
                folds[used++] = (code_leveled_fold){ { header, last }, i };
            }
        }
    }
    if (used > 1)
    {
        qsort(folds, used, sizeof(*folds), compare_leveled_folds);
    }
    return used;
}

/**
 * @brief Selects the string to jump to by headers and their parents.
 * @param folds Sorted ranges; the index field is reused for the parent index.
 * @param count Number of ranges; NULL is allowed if count=0.
 * @param line The logical string of the main cart from zero.
 * @param action The TKUI_CODE_ACTION_GOTO_*_FOLD action was verified.
 * @return The index of the target string, or SIZE_MAX if no target.
 */
static size_t fold_navigation_target(code_leveled_fold *folds,
                                     size_t count,
                                     size_t line,
                                     tkui_code_action action)
{
    size_t i, used = 0, containing = SIZE_MAX, at = SIZE_MAX;
    for (i = 0; i < count; ++i)
    {
        code_fold_range range = folds[i].range;
        size_t parent = used ? used - 1 : SIZE_MAX;
        if (used && folds[parent].range.header == range.header)
        {
            /* One heading has one navigation position. Sorting leaves a wide block. */
            continue;
        }
        while (parent != SIZE_MAX && folds[parent].range.last < range.last)
        {
            parent = folds[parent].index;
        }
        folds[used] = (code_leveled_fold){ range, parent };
        if (range.header < line && line <= range.last)
        {
            containing = used;
        }
        if (range.header == line)
        {
            at = used;
        }
        ++used;
    }
    if (action == TKUI_CODE_ACTION_GOTO_PARENT_FOLD)
    {
        size_t parent = at == SIZE_MAX ? containing : folds[at].index;
        return parent == SIZE_MAX ? SIZE_MAX : folds[parent].range.header;
    }
    /* From the header we move only between the blocks of the common parent. */
    int next = action == TKUI_CODE_ACTION_GOTO_NEXT_FOLD;
    for (i = 0; i < used; ++i)
    {
        const code_leveled_fold *fold = &folds[next ? i : used - i - 1];
        if ((next ? fold->range.header > line : fold->range.header < line) &&
            (at == SIZE_MAX || fold->index == folds[at].index))
        {
            return fold->range.header;
        }
    }
    return SIZE_MAX;
}

/**
 * @brief Finds the target by annotations and indents and moves the main cart.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param action The TKUI_CODE_ACTION_GOTO_*_FOLD action was verified.
 * @return OK, including without a target, or MEMORY with the previous state.
 */
tkui_status tkui_sdl_code_goto_fold(tkui_widget *node, tkui_code_action action)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_code_document *document = code->document;
    tkui_code_annotation *copy = NULL;
    const tkui_code_annotation *items = code->annotations;
    size_t count = code->annotation_count;
    unsigned tab_width = tkui_code_document_tab_width(document);
    if (code->indentation_fold_revision != tkui_code_document_revision(document) ||
        code->indentation_fold_tab_width != tab_width)
    {
        /* Use the same priority of explicit annotations as when collapsing. */
        tkui_status status = prepare_indentation_folds(code, tab_width, &copy, &count);
        if (status != TKUI_OK)
        {
            return status;
        }
        items = copy ? copy : items;
    }
    if (!count)
    {
        tkui_free(copy);
        return TKUI_OK;
    }
    code_leveled_fold *folds =
        count <= SIZE_MAX / sizeof(*folds) ? tkui_alloc(count * sizeof(*folds)) : NULL;
    if (!folds)
    {
        tkui_free(copy);
        return TKUI_ERROR_MEMORY;
    }
    size_t used = sorted_fold_ranges(document, items, count, folds);
    tkui_free(copy);
    size_t line =
        tkui_code_document_line_at(document, tkui_code_document_selection(document, 0).caret);
    size_t target = fold_navigation_target(folds, used, line, action);
    tkui_free(folds);
    if (target == SIZE_MAX)
    {
        return TKUI_OK;
    }
    size_t position = tkui_code_document_line_start(document, target);
    tkui_code_selection selection = { position, position };
    tkui_status status = tkui_code_document_set_selections(document, &selection, 1);
    if (status == TKUI_OK)
    {
        tkui_sdl_code_reveal_folds(code, position);
    }
    return status;
}

/**
 * @brief Calculates the depth of the wraps and closes the specified layer in a separate snapshot.
 * @param document A non-null, borrowed document on its UI thread.
 * @param items A modifiable snapshot of annotations; NULL is allowed with count=0.
 * @param count Number of annotations.
 * @param level Requested depth from 1 to count inclusive.
 * @param changed Mandatory output: 1 when the visibility of at least one block changes.
 * @return OK or MEMORY; if failed, the image is not changed.
 */
static tkui_status set_fold_level(const tkui_code_document *document,
                                  tkui_code_annotation *items,
                                  size_t count,
                                  size_t level,
                                  int *changed)
{
    *changed = 0;
    if (count > SIZE_MAX / sizeof(code_leveled_fold))
    {
        return TKUI_ERROR_MEMORY;
    }
    code_leveled_fold *folds = tkui_alloc(count * sizeof(*folds));
    if (!folds)
    {
        return TKUI_ERROR_MEMORY;
    }
    size_t used = sorted_fold_ranges(document, items, count, folds);
    size_t i;
    size_t caret_line =
        tkui_code_document_line_at(document, tkui_code_document_selection(document, 0).caret);
    size_t depth = 0;
    size_t previous_header = SIZE_MAX;
    for (i = 0; i < used; ++i)
    {
        code_leveled_fold fold = folds[i];
        if (fold.range.header != previous_header)
        {
            /* The beginning of the array serves as a stack of containing blocks. Ranges with common header
             * have one level. */
            while (depth && folds[depth - 1].range.last < fold.range.last)
            {
                --depth;
            }
            folds[depth++] = fold;
            previous_header = fold.range.header;
        }
        if (depth == level && (caret_line < fold.range.header || caret_line > fold.range.last) &&
            !items[fold.index].collapsed)
        {
            items[fold.index].collapsed = 1;
            *changed = 1;
        }
    }
    tkui_free(folds);
    return TKUI_OK;
}

/**
 * @brief Changes the blocks that are not related to the areas at the beginning of the selections.
 * @param document A non-null, borrowed document on its UI thread.
 * @param items Annotations snapshot, not NULL when count>0.
 * @param count A positive number of annotations.
 * @param collapsed The target state of the remaining blocks, 0 or 1.
 * @param changed Mandatory output: 1 when the visibility of at least one block changes.
 * @return OK or MEMORY; if failed, the image is not changed.
 */
static tkui_status set_fold_except_selected(const tkui_code_document *document,
                                            tkui_code_annotation *items,
                                            size_t count,
                                            int collapsed,
                                            int *changed)
{
    size_t selections = tkui_code_document_selection_count(document);
    code_fold_range *roots =
        selections <= SIZE_MAX / sizeof(*roots) ? tkui_alloc(selections * sizeof(*roots)) : NULL;
    if (!roots)
    {
        return TKUI_ERROR_MEMORY;
    }
    size_t used = 0, i, previous_line = SIZE_MAX;
    for (i = 0; i < selections; ++i)
    {
        tkui_code_selection selection = tkui_code_document_selection(document, i);
        size_t first = selection.anchor < selection.caret ? selection.anchor : selection.caret;
        size_t line = tkui_code_document_line_at(document, first);
        if (line != previous_line &&
            find_fold_root(document, items, count, line, 0, 0, &roots[used]))
        {
            ++used;
        }
        previous_line = line;
    }
    *changed = 0;
    for (i = 0; i < count; ++i)
    {
        tkui_code_annotation *item = &items[i];
        if (item->kind != TKUI_CODE_ANNOTATION_FOLD || !!item->collapsed == collapsed)
        {
            continue;
        }
        size_t header = tkui_code_document_line_at(document, item->first);
        size_t last = tkui_code_document_line_at(document, item->last);
        size_t j;
        for (j = 0; j < used; ++j)
        {
            /* The block under selection, its ancestors and attachments retain their state. */
            if ((header <= roots[j].header && last >= roots[j].last) ||
                (header >= roots[j].header && last <= roots[j].last))
            {
                break;
            }
        }
        if (j == used)
        {
            item->collapsed = collapsed;
            *changed = 1;
        }
    }
    tkui_free(roots);
    return TKUI_OK;
}

/**
 * @brief Applies a fold command after preparing replacement annotations and selections.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param collapsed A non-zero value collapses the blocks, a zero value unfolds them.
 * @param scope The rule of selecting the modifiable blocks.
 * @param target Logical string starting from zero for CARET and HEADER, depth starting from 1 for LEVEL.
 * @return OK or MEMORY; the callback only sees the final state and can delete the node.
 */
static tkui_status fold_batch(tkui_widget *node,
                              int collapsed,
                              code_fold_scope scope,
                              size_t target)
{
    tkui_sdl_code_editor *code = node->code;
    const tkui_code_document *document = code->document;
    uint64_t revision = tkui_code_document_revision(document);
    unsigned tab_width = tkui_code_document_tab_width(document);
    tkui_code_annotation *items = code->annotations;
    size_t count = code->annotation_count;
    tkui_code_annotation *copy = NULL;
    size_t automatic_count = code->indentation_fold_count;
    int replace = 0;
    int discover = (collapsed || scope == CODE_FOLD_EXCEPT_SELECTED) &&
                   (code->indentation_fold_revision != revision ||
                    code->indentation_fold_tab_width != tab_width);
    size_t i;
    int scoped = scope != CODE_FOLD_DOCUMENT;
    int changed = 0;
    collapsed = !!collapsed;
    if (discover)
    {
        size_t explicit_count = count - automatic_count;
        tkui_status status = prepare_indentation_folds(code, tab_width, &copy, &count);
        if (status != TKUI_OK)
        {
            return status;
        }
        /* A NULL replacement clears the old folds only when the new set is empty. */
        replace = copy != NULL || (!count && automatic_count);
        automatic_count = count - explicit_count;
        if (replace)
        {
            items = copy;
        }
    }
    i = count;
    if ((scope == CODE_FOLD_LEVEL && target <= count) ||
        (scope == CODE_FOLD_EXCEPT_SELECTED && count))
    {
        if (!replace)
        {
            copy = tkui_alloc(count * sizeof(*copy));
            if (!copy)
            {
                return TKUI_ERROR_MEMORY;
            }
            memcpy(copy, items, count * sizeof(*copy));
            items = copy;
        }
        tkui_status status =
            scope == CODE_FOLD_LEVEL
                ? set_fold_level(document, items, count, target, &changed)
                : set_fold_except_selected(document, items, count, collapsed, &changed);
        if (status != TKUI_OK)
        {
            tkui_free(copy);
            return status;
        }
        replace = replace || changed;
    }
    else if (scope == CODE_FOLD_CARET || scope == CODE_FOLD_HEADER)
    {
        code_fold_range root;
        int found = find_fold_root(
            document, items, count, target, collapsed, scope == CODE_FOLD_HEADER, &root);
        size_t last = SIZE_MAX;
        if (!found && collapsed)
        {
            last = find_braces_on_line(code, target);
        }
        if (last != SIZE_MAX)
        {
            /* The bracketed block can contain the indented attachments found. */
            tkui_code_annotation *with_header =
                insert_brace_fold(items,
                                  count,
                                  count - automatic_count,
                                  tkui_code_document_line_start(document, target),
                                  last);
            tkui_free(copy);
            if (!with_header)
            {
                return TKUI_ERROR_MEMORY;
            }
            items = copy = with_header;
            replace = 1;
            ++count;
            root = (code_fold_range){ target, tkui_code_document_line_at(document, last) };
            found = 1;
        }
        else if (!found && scope == CODE_FOLD_HEADER)
        {
            /* Clicking on an empty field does not change the editor annotation. */
            tkui_free(copy);
            return TKUI_OK;
        }
        if (found)
        {
            /* When expanding, the highlights remain visible, so the snapshot is needed for collapse. */
            if (collapsed && !replace)
            {
                copy = tkui_alloc(count * sizeof(*copy));
                if (!copy)
                {
                    return TKUI_ERROR_MEMORY;
                }
                memcpy(copy, items, count * sizeof(*copy));
                items = copy;
                replace = 1;
            }
            changed = set_fold_tree(document, items, count, root, collapsed);
        }
    }
    else if (!scoped)
    {
        for (i = 0; i < count; ++i)
        {
            if (items[i].kind == TKUI_CODE_ANNOTATION_FOLD && items[i].collapsed != collapsed)
            {
                changed = 1;
                break;
            }
        }
    }
    if (replace)
    {
        tkui_status status = tkui_sdl_code_reserve_annotations(code, count, code->diagnostic_count);
        if (status != TKUI_OK)
        {
            tkui_free(copy);
            return status;
        }
    }
    if (collapsed && changed)
    {
        code_folds map;
        tkui_status status = collect_fold_ranges(document, items, count, !scoped, &map);
        if (status == TKUI_OK)
        {
            status = close_rows(code, &map);
        }
        tkui_free(map.ranges);
        if (status != TKUI_OK)
        {
            tkui_free(copy);
            return status;
        }
    }
    if (discover)
    {
        code->indentation_fold_revision = revision;
        code->indentation_fold_tab_width = tab_width;
    }
    if (replace)
    {
        /* The captions of explicit annotations now belong to the new array. */
        tkui_free(code->annotations);
        code->annotations = items;
        code->annotation_count = count;
        code->indentation_fold_count = automatic_count;
    }
    else
    {
        tkui_free(copy);
    }
    if (replace || changed)
    {
        for (; i < count; ++i)
        {
            if (items[i].kind == TKUI_CODE_ANNOTATION_FOLD)
            {
                items[i].collapsed = collapsed;
            }
        }
        tkui_sdl_code_changed(node, 1);
    }
    return TKUI_OK;
}

/**
 * @brief Collapses or expands all the boxes in the document.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param collapsed A non-zero value collapses the blocks, a zero value unfolds them.
 * @return OK or MEMORY; if the selection fails, scroll and roll are saved.
 */
tkui_status tkui_sdl_code_fold_all(tkui_widget *node, int collapsed)
{
    return fold_batch(node, collapsed, CODE_FOLD_DOCUMENT, 0);
}

/**
 * @brief Collapses blocks of one depth outside the main cart.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param level Requested depth, starting at 1.
 * @return OK or MEMORY; on failure saves the rolls and selections.
 */
tkui_status tkui_sdl_code_fold_level(tkui_widget *node, unsigned level)
{
    return fold_batch(node, 1, CODE_FOLD_LEVEL, level);
}

/**
 * @brief Changes the visibility of blocks outside the selection-related ranges.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param collapsed A non-zero value collapses the remaining blocks, a zero one unfolds.
 * @return OK or MEMORY; on failure saves rolls, carts and scroll.
 */
tkui_status tkui_sdl_code_fold_all_except(tkui_widget *node, int collapsed)
{
    return fold_batch(node, collapsed, CODE_FOLD_EXCEPT_SELECTED, 0);
}

/**
 * @brief Ends the capture and releases the original Ctrl-drag selections.
 * @param code A live controller, not NULL.
 * @return Does not return anything, terminates the series of changes with the mouse.
 */
static void end_drag(tkui_sdl_code_editor *code)
{
    tkui_free(code->drag_base);
    code->drag_base = NULL;
    code->drag_count = 0;
    code->dragging = 0;
}

/**
 * @brief Preserves the original selections until the first mouse modification.
 * @param code A live controller, not NULL.
 * @param add A non-zero value preserves the previous Ctrl-drag carts.
 * @return OK or MEMORY.
 */
static tkui_status begin_drag(tkui_sdl_code_editor *code, int add)
{
    size_t i, count = tkui_code_document_selection_count(code->document);
    end_drag(code);
    if (add)
    {
        code->drag_base = tkui_alloc(count * sizeof(*code->drag_base));
        if (!code->drag_base)
        {
            return TKUI_ERROR_MEMORY;
        }
        code->drag_count = count;
        for (i = 0; i < count; ++i)
        {
            code->drag_base[i] = tkui_code_document_selection(code->document, i);
        }
    }
    code->dragging = 1;
    return TKUI_OK;
}

/**
 * @brief Adds the current range or rectangle to the fixed snapshot of the old selections.
 * @param code A live controller with a captured anchor, not NULL.
 * @param range Anchor and pointer position in UTF-8 bytes.
 * @return OK, ARGUMENT or MEMORY, hidden rows of the rectangle are omitted.
 */
static tkui_status drag_select(tkui_sdl_code_editor *code, tkui_code_selection range)
{
    tkui_code_document *d = code->document;
    tkui_code_selection *all;
    code_folds map = { 0 };
    size_t added = 1, first = 0, anchor_col = 0, caret_col = 0, i;
    tkui_status status;
    if (!code->drag_count && !code->rectangle)
    {
        return tkui_code_document_set_selections(d, &range, 1);
    }
    if (code->rectangle)
    {
        size_t last;
        status = collect_folds(code, &map);
        if (status != TKUI_OK)
        {
            return status;
        }
        first = visible_row(&map, tkui_code_document_line_at(d, range.anchor));
        last = visible_row(&map, tkui_code_document_line_at(d, range.caret));
        if (last < first)
        {
            size_t swap = first;
            first = last;
            last = swap;
        }
        added = last - first + 1;
        anchor_col = tkui_code_document_visual_column(d, range.anchor);
        caret_col = tkui_code_document_visual_column(d, range.caret);
    }
    if (added > SIZE_MAX / sizeof(*all) - code->drag_count)
    {
        tkui_free(map.ranges);
        return TKUI_ERROR_MEMORY;
    }
    all = tkui_alloc((code->drag_count + added) * sizeof(*all));
    if (!all)
    {
        tkui_free(map.ranges);
        return TKUI_ERROR_MEMORY;
    }
    if (code->drag_count)
    {
        memcpy(all, code->drag_base, code->drag_count * sizeof(*all));
    }
    for (i = 0; i < added; ++i)
    {
        if (code->rectangle)
        {
            size_t line = logical_row(&map, first + i);
            range.anchor = tkui_code_document_visual_offset(d, line, anchor_col);
            range.caret = tkui_code_document_visual_offset(d, line, caret_col);
        }
        all[code->drag_count + i] = range;
    }
    status = tkui_code_document_set_selections(d, all, code->drag_count + added);
    tkui_free(map.ranges);
    tkui_free(all);
    return status;
}

/**
 * @brief Scrolls the viewport to entire rows or columns without leaving the document.
 * @param first The same beginning.
 * @param delta Number of rows or columns with a sign; fractional offset rounded to at least 1.
 * @param maximum The ultimate beginning.
 * @return Adjusted beginning of range.
 */
static size_t code_scroll_axis(size_t first, double delta, size_t maximum)
{
    if (first > maximum)
    {
        first = maximum;
    }
    if (delta < 0)
    {
        double step = -delta < 1 ? 1 : -delta;
        return step >= (double)first ? 0 : first - (size_t)step;
    }
    if (delta > 0)
    {
        double step = delta < 1 ? 1 : delta;
        return first >= maximum || step >= (double)(maximum - first) ? maximum
                                                                     : first + (size_t)step;
    }
    return first;
}

/**
 * @brief Scrolls only visible rows, bypassing hidden blocks in one step.
 * @param node Live editor, not NULL.
 * @param horizontal Shift to the right in columns.
 * @param vertical Move down in visible rows.
 * @return OK or MEMORY, zero offset does not plan the frame.
 */
static tkui_status scroll_view(tkui_widget *node, double horizontal, double vertical)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_code_document *d = code->document;
    size_t line, column = code->first_column;
    size_t row, last_row;
    code_folds map;
    tkui_status status;
    if (!horizontal && !vertical)
    {
        return TKUI_OK;
    }
    status = collect_folds(code, &map);
    if (status != TKUI_OK)
    {
        return status;
    }
    row = visible_row(&map, code->first_line);
    last_row = visible_row(&map, tkui_code_document_line_count(d) - 1);
    row = code_scroll_axis(row, vertical, last_row);
    line = logical_row(&map, row);
    if (horizontal)
    {
        size_t i, max_column = 0, rows = tkui_code_view_rows(code->view);
        for (i = 0; i < rows && i <= last_row - row; ++i)
        {
            size_t end = tkui_code_document_line_end(d, logical_row(&map, row + i));
            size_t width = tkui_code_document_column(d, end);
            if (width > max_column)
            {
                max_column = width;
            }
        }
        column = code_scroll_axis(column, horizontal, max_column);
    }
    tkui_free(map.ranges);
    /* Even scrolling at the border cancels the deferred display of the range and cart. */
    code->range_pending = 0;
    code->reveal = 0;
    if (code->first_line != line || code->first_column != column)
    {
        code->first_line = line;
        code->first_column = column;
        tkui_sdl_code_invalidate(node);
    }
    return TKUI_OK;
}

/**
 * @brief Publishes events and schedules a frame only when text or carts are changed.
 * @param node Live editor under dispatch protection, not NULL.
 * @return Returns nothing, callback can delete the node.
 */
static void notify_changes(tkui_widget *node)
{
    tkui_sdl_code_editor *code = node->code;
    if (code->revision != tkui_code_document_revision(code->document) ||
        code->selection_revision != tkui_code_document_selection_revision(code->document))
    {
        tkui_sdl_code_changed(node, 1);
    }
}

/**
 * @brief Define an entire segment under the pointer according to the beginning of the gesture.
 * @param doc Borrowed editor document, not NULL.
 * @param clicks Number of clicks: up to two puts a cart, two choose a word, from three a line.
 * @param line The number of the visible string from zero.
 * @param byte The shift of the nearest cart in UTF-8 bytes.
 * @param character The beginning of the grapheme under the mouse in UTF-8 bytes or SIZE_MAX outside the text.
 * @param range Compulsory exit from the border in a direct order.
 * @return OK or read string, segmentation, or memory error; document saved.
 */
static tkui_status pointer_range(const tkui_code_document *doc,
                                 unsigned clicks,
                                 size_t line,
                                 size_t byte,
                                 size_t character,
                                 tkui_code_selection *range)
{
    if (clicks >= 3)
    {
        range->anchor = tkui_code_document_line_start(doc, line);
        range->caret = tkui_code_document_line_start(doc, line + 1);
    }
    else if (clicks == 2 && character != SIZE_MAX)
    {
        size_t start = tkui_code_document_line_start(doc, line);
        size_t length = tkui_code_document_line_end(doc, line) - start;
        size_t first, last;
        char local[512];
        char *text = length <= sizeof(local) ? local : tkui_alloc(length);
        int found;
        if (!text)
        {
            return TKUI_ERROR_MEMORY;
        }
        /* Rope only outputs the required string. The highlighting and borders of its font fragments
         * should not break the identifier into several words. */
        found = tkui_code_document_read(doc, start, text, length) == length &&
                tkui_word_grapheme_range(text, length, character - start, &first, &last);
        if (text != local)
        {
            tkui_free(text);
        }
        if (!found)
        {
            return TKUI_ERROR_FORMAT;
        }
        range->anchor = start + first;
        range->caret = start + last;
    }
    else
    {
        range->anchor = byte;
        range->caret = byte;
    }
    return TKUI_OK;
}

/**
 * @brief Handles pointer gestures, scroll wheel, and focus capture.
 * @param node A non-null, live editor on its UI thread.
 * @param window Router window, not NULL.
 * @param event Borrowing a shot of the pointer.
 * @param status Mandatory output of the change result.
 * @return 1 for absorbed event; editor itself captures mouse before notifications.
 */
static int code_pointer(tkui_widget *node,
                        tkui_window *window,
                        const tkui_sdl_event *event,
                        tkui_status *status)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_code_document *d = code->document;
    tkui_code_selection range;
    int x, y, gutter;
    size_t line, byte, character = SIZE_MAX, previous;
    int down = event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT;
    int up = event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT;
    int extend = (event->modifiers & TKUI_SDL_MOD_SHIFT) != 0;
    int rectangle = (event->modifiers & TKUI_SDL_MOD_ALT) != 0;
    unsigned clicks = code->dragging ? code->drag_clicks : 0;
    if (down)
    {
        clicks = extend || rectangle ? 1u : event->clicks;
    }
    if (up && !code->dragging)
    {
        /* External editing could undo a gesture while the button was pressed. */
        end_drag(code);
    }
    if (code->dragging && event->type == TKUI_SDL_EVENT_POINTER_MOVE &&
        !(event->buttons & TKUI_SDL_BUTTON_LEFT))
    {
        /* The button could be released outside the window when system capture is not available. */
        end_drag(code);
        if (tkui_sdl_input_cancel_press(&window->input, node->state.id) != TKUI_SDL_OK)
        {
            *status = TKUI_ERROR_PLATFORM;
        }
        return 1;
    }
    if (code->dragging && (event->type == TKUI_SDL_EVENT_POINTER_MOVE || up) &&
        code->drag_x == event->x && code->drag_y == event->y)
    {
        /* Scrolling to the end of a selected line may move the text under the stationary mouse. */
        if (up)
        {
            end_drag(code);
        }
        return up;
    }
    if (event->type == TKUI_SDL_EVENT_WHEEL)
    {
        double horizontal = event->delta_x;
        double vertical = -event->delta_y;
        if (event->modifiers & TKUI_SDL_MOD_SHIFT)
        {
            horizontal += vertical;
            vertical = 0;
        }
        /* One wheel division still corresponds to three rows or columns. */
        *status = scroll_view(node, horizontal * 3.0, vertical * 3.0);
        return 1;
    }
    if (!tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y) ||
        !tkui_code_view_hit(
            code->view, x, y, &line, &byte, &gutter, clicks == 2 ? &character : NULL))
    {
        if (up)
        {
            end_drag(code);
        }
        return 0;
    }
    previous = code->hover;
    code->hover = byte;
    code->gutter = (tkui_code_gutter)gutter;
    if (down)
    {
        if (gutter != TKUI_CODE_GUTTER_NONE)
        {
            if (gutter == TKUI_CODE_GUTTER_FOLD)
            {
                /* Shift applies the icon state to the entire block, including the children. */
                *status = tkui_sdl_code_fold(node, line, extend);
            }
            if (!node->state.dead)
            {
                tkui_sdl_app_value_event(
                    node, TKUI_CODE_GUTTER_CLICK, line > INT_MAX ? INT_MAX : (int)line);
            }
            return 0;
        }
        /* Focus and grab must precede CURSOR_MOVED: callback can refresh the UI and finish the current
         * router operation via refresh. */
        if (node->state.focus_policy & TKUI_FOCUS_CLICK)
        {
            /* The public tkui_focus is disabled within the SDK dispatch; guard remains active. */
            tkui_sdl_status focused = tkui_sdl_input_focus(&window->input, node->state.id);
            if (focused != TKUI_SDL_OK)
            {
                *status = TKUI_ERROR_PLATFORM;
            }
            if (focused != TKUI_SDL_OK || *status != TKUI_OK || node->state.dead ||
                window->input.focused != node->state.id)
            {
                return 1;
            }
        }
        *status = pointer_range(d, clicks, line, byte, character, &range);
        if (*status != TKUI_OK)
        {
            return 1;
        }
        code->drag_origin = range;
        if (extend)
        {
            range.anchor = tkui_code_document_selection(d, 0).anchor;
            code->drag_origin.anchor = range.anchor;
            code->drag_origin.caret = range.anchor;
        }
        code->drag_clicks = clicks;
        code->rectangle = rectangle;
        *status = begin_drag(code, !!(event->modifiers & TKUI_SDL_MOD_CONTROL));
        if (*status == TKUI_OK)
        {
            *status = drag_select(code, range);
            if (*status != TKUI_OK)
            {
                end_drag(code);
            }
            else
            {
                tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(node->state.app);
                code->drag_x = event->x;
                code->drag_y = event->y;
                node->state.pressed = 1;
                window->input.captured = node->state.id;
                window->input.native_capture =
                    tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
                tkui_sdl_app_sdk_leave(node->state.app, guard);
            }
        }
        notify_changes(node);
        return 1;
    }
    else if ((event->type == TKUI_SDL_EVENT_POINTER_MOVE || up) && code->dragging &&
             window->input.captured == node->state.id)
    {
        *status = pointer_range(d, clicks, line, byte, character, &range);
        if (*status == TKUI_OK)
        {
            /* In reverse, the anchor becomes the far end of the source word or string. */
            if (range.anchor < code->drag_origin.anchor)
            {
                range.caret = range.anchor;
                range.anchor = code->drag_origin.caret;
            }
            else
            {
                range.anchor = code->drag_origin.anchor;
            }
            *status = drag_select(code, range);
            if (*status == TKUI_OK)
            {
                code->drag_x = event->x;
                code->drag_y = event->y;
            }
        }
        if (up)
        {
            /* CURSOR_MOVED can update the router. By this point the capture should be over. */
            end_drag(code);
            if (tkui_sdl_input_cancel_press(&window->input, node->state.id) != TKUI_SDL_OK)
            {
                *status = TKUI_ERROR_PLATFORM;
            }
        }
        if (!node->state.dead)
        {
            notify_changes(node);
        }
        return up;
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_MOVE && previous != byte)
    {
        tkui_sdl_app_value_event(node, TKUI_CODE_HOVER, line > INT_MAX ? INT_MAX : (int)line);
    }
    return 0;
}

/**
 * @brief Provides input and editor combinations, synchronizes text session.
 * @param node A non-null, live editor on its UI thread.
 * @param notice The type of router notification.
 * @param event Borrowed event or NULL when focus is changed.
 * @param window Window protected by dispatch; not NULL.
 * @return 1 for processed command, 0 for further routing.
 */
int tkui_sdl_code_notify(tkui_widget *node,
                         tkui_sdl_input_notice notice,
                         const tkui_sdl_event *event,
                         tkui_window *window)
{
    tkui_sdl_code_editor *code = node->code;
    tkui_status status = TKUI_OK;
    int handled = 0;
    if (notice == TKUI_SDL_INPUT_REDRAW && code->dragging &&
        window->input.captured != node->state.id)
    {
        /* Hiding, disabling, or uncapture releases the multi-selection snapshot. */
        end_drag(code);
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        int focused = notice == TKUI_SDL_INPUT_FOCUS_GAINED && window->input.keyboard_active;
        /* A quick return of focus between frames also starts the visible phase. */
        code->caret_restart = 1;
        status = tkui_sdl_edit_session_focus(code->session, focused && !code->read_only);
        if (!focused)
        {
            code->chord_deadline = 0;
            code->chord_repeat_key = 0;
            code->chord_text_key = 0;
            end_drag(code);
            tkui_free(code->preedit);
            code->preedit = NULL;
        }
        tkui_sdl_code_invalidate(node);
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        if (event->type == TKUI_SDL_EVENT_KEY_UP && event->key == code->chord_repeat_key)
        {
            code->chord_repeat_key = 0;
            code->chord_text_key = 0;
        }
        if (event->type == TKUI_SDL_EVENT_TEXT || event->type == TKUI_SDL_EVENT_COMPOSITION ||
            event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            code->chord_deadline = 0;
        }
        if (code->read_only &&
            (event->type == TKUI_SDL_EVENT_TEXT || event->type == TKUI_SDL_EVENT_COMPOSITION))
        {
            /* Late commit of a cancelled IME composition should not change the document. */
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_COMPOSITION)
        {
            /* Preedit does not change the history, document, or coordinates of the external parser. */
            char *copy = NULL;
            code->chord_text_key = 0;
            if (event->text && *event->text)
            {
                size_t bytes = strlen(event->text) + 1;
                copy = (char *)tkui_alloc(bytes);
                if (!copy)
                {
                    window->input_status = TKUI_ERROR_MEMORY;
                    return 1;
                }
                memcpy(copy, event->text, bytes);
            }
            tkui_free(code->preedit);
            code->preedit = copy;
            code->caret_restart = 1;
            tkui_sdl_code_invalidate(node);
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN && !code->preedit)
        {
            const tkui_code_binding *key =
                code_binding(code->bindings, code->binding_count, event, 0);
            handled = code_chord(code, event, &key);
            if (key && code->read_only && event->key == TKUI_CODE_KEY_TAB &&
                !code_read_only_action(key->command))
            {
                key = NULL;
            }
            /* The user combination also has priority in the focus transition mode. */
            if (!key && !handled &&
                !((code->tab_moves_focus || code->read_only) && event->key == TKUI_CODE_KEY_TAB))
            {
                key = code_binding(code_keys, sizeof(code_keys) / sizeof(code_keys[0]), event, 0);
                /* Without secondary carts, Escape remains available to the parent interface. */
                if (key && key->command == TKUI_CODE_REMOVE_SECONDARY_CURSORS &&
                    tkui_code_document_selection_count(code->document) == 1)
                {
                    key = NULL;
                }
            }
            if (key)
            {
                status = code_action(node, *key, event->repeat);
                handled = 1;
            }
        }
        else if (event->type == TKUI_SDL_EVENT_TEXT && event->text)
        {
            if (code_chord_text(code, event->text))
            {
                return 1;
            }
            if (*event->text)
            {
                /* The composition confirmation remains a separate IME insert. */
                status =
                    code->overwrite && !code->preedit
                        ? tkui_code_document_overwrite(code->document, event->text)
                        : tkui_code_document_insert(code->document, event->text, !code->preedit);
            }
            if (code->preedit)
            {
                tkui_sdl_code_invalidate(node);
            }
            tkui_free(code->preedit);
            code->preedit = NULL;
            handled = 1;
        }
        else if (event->type >= TKUI_SDL_EVENT_POINTER_MOVE && event->type <= TKUI_SDL_EVENT_WHEEL)
        {
            return code_pointer(node, window, event, &window->input_status);
        }
        if (handled && !node->state.dead)
        {
            /* The command at the document border should also immediately show the cart. */
            code->caret_restart = 1;
            notify_changes(node);
        }
    }
    if (status != TKUI_OK)
    {
        window->input_status = status;
    }
    return handled;
}
