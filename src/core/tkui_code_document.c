/** @file tkui_code_document.c @brief Multi-cursor operations and code editor history. */
#include "tactik/tkui_code_document.h"
#include "tkui_code_document_rope_internal.h"
#include "tkui_code_document_navigation_internal.h"
#include "tkui_word.h"
#include "tkui_unicode_internal.h"
#include "tkui_grapheme.h"
#include <stdlib.h>
#include <string.h>

/** @brief Version of the document; the root is shared with other snapshots. */
typedef struct code_state
{
    code_rope *root;
    tkui_code_selection *selections;
    size_t count;
} code_state;

/** @brief An undo/redo stack node that is reused when switching between stacks. */
typedef struct code_history
{
    code_state state;
    struct code_history *next;
} code_history;

/** @brief A snapshot of highlights within a single version of text. */
typedef struct code_cursor_snapshot
{
    tkui_code_selection *selections; /**< NULL if only the number of allocations has changed. */
    size_t count;
    size_t occurrence_start;
    size_t reveal_target;
    int active_occurrence;
    int smart_expand; /**< This step is done by expanding the selection. */
} code_cursor_snapshot;

enum
{
    CODE_CURSOR_HISTORY_LIMIT = 32
};

/** @brief One substitution in the transaction source coordinates. */
typedef struct code_edit
{
    size_t first, last, length, caret;
    const char *text;
    char *owned;
    size_t anchor; /**< The relative anchor of the result if select is non-zero. */
    int select;    /**< Preserves non-empty selection within the prepared replacement. */
} code_edit;

/** @brief Enough space for one tab position at any allowed width. */
static const char indent_spaces[] = "                                ";

struct tkui_code_document
{
    code_state state;
    code_history *undo, *redo;
    code_cursor_snapshot cursor_history[CODE_CURSOR_HISTORY_LIMIT];
    /* undo takes cells before next, redo starts with next. */
    size_t cursor_history_next, cursor_undo_count, cursor_redo_count;
    uint64_t revision, selection_revision;
    size_t start, old_end, new_end;
    unsigned width;
    int spaces, indent, pairs, grouping, has_change;
    tkui_code_editing_rules editing_rules;
    char *owned_editing_rules;
    size_t cursor_column; /**< The original screen column of the add cart series. */
    uint64_t cursor_selection, cursor_revision; /**< Versions of the saved column. */
    unsigned cursor_width;         /**< The width of the TAB at the time of saving the column. */
    size_t occurrence_target;      /**< Position of the added view scroll cart. */
    uint64_t occurrence_selection; /**< The tooltip applies only to this audit of allocations. */
    size_t occurrence_start;       /**< Start of last match regardless of sorting. */
    uint64_t occurrence_match_selection; /**< The revision in which the last match is active. */
};

/**
 * @brief Fills the initial configuration without allocating memory.
 * @param result Required output; gets borrowed static pointers.
 * @return OK or ARGUMENT for NULL.
 */
tkui_status tkui_code_editing_rules_init(tkui_code_editing_rules *result)
{
    static const tkui_code_auto_pair pairs[] = {
        { '(', ')' }, { '[', ']' }, { '{', '}' }, { '\'', '\'' }, { '"', '"' }
    };
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    result->line_comment = "//";
    result->block_comment_start = "/*";
    result->block_comment_end = "*/";
    result->auto_pairs = pairs;
    result->auto_pair_count = sizeof(pairs) / sizeof(pairs[0]);
    return TKUI_OK;
}

/**
 * @brief Tests the restricted comment separator without allocating memory.
 * @param text Borrowing UTF-8 string or NULL for disabled separator.
 * @param length Required output length in non-zero bytes; saved on error.
 * @return 1 for a valid string, otherwise 0.
 */
static int editing_delimiter(const char *text, size_t *length)
{
    size_t size = 0, pos = 0;
    if (text)
    {
        while (size <= 128 && text[size])
        {
            ++size;
        }
        if (size > 128 || (size && (text[0] == ' ' || text[size - 1] == ' ')))
        {
            return 0;
        }
        while (pos < size)
        {
            uint32_t scalar;
            size_t bytes =
                tkui_utf8_decode_scalar((const unsigned char *)text + pos, size - pos, &scalar);
            if (!bytes || scalar < 32 || scalar == 127)
            {
                return 0;
            }
            pos += bytes;
        }
    }
    *length = size;
    return 1;
}

/**
 * @brief Checks the single character of the autopair independently of the current locale.
 * @param value Byte of character, including false negative char.
 * @return 1 for printable ASCII punctuation, otherwise 0.
 */
static int editing_punctuation(char value)
{
    unsigned c = (unsigned char)value;
    return c >= 33 && c <= 126 && !(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'Z') &&
           !(c >= 'a' && c <= 'z');
}

/**
 * @brief Copies nonempty rule data into one owned buffer before publishing the rules.
 * @param d A non-null, borrowed document on its UI thread.
 * @param rules Borrowing rules; NULL restores static C/C++ rules.
 * @return OK, ARGUMENT or MEMORY; if failed, the document state and settings are saved.
 */
tkui_status tkui_code_document_set_editing_rules(tkui_code_document *d,
                                                 const tkui_code_editing_rules *rules)
{
    tkui_code_editing_rules next = { 0 };
    size_t lengths[3], bytes = 0, i, j;
    const char *strings[3];
    const char **outputs[3];
    char *owned = NULL, *cursor;
    if (!d)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!rules)
    {
        tkui_code_editing_rules_init(&next);
    }
    else
    {
        next.auto_pair_count = rules->auto_pair_count;
        strings[0] = rules->line_comment;
        strings[1] = rules->block_comment_start;
        strings[2] = rules->block_comment_end;
        outputs[0] = &next.line_comment;
        outputs[1] = &next.block_comment_start;
        outputs[2] = &next.block_comment_end;
        if (rules->auto_pair_count > 32 || (rules->auto_pair_count && !rules->auto_pairs))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        for (i = 0; i < 3; ++i)
        {
            if (!editing_delimiter(strings[i], &lengths[i]))
            {
                return TKUI_ERROR_ARGUMENT;
            }
            if (lengths[i])
            {
                bytes += lengths[i] + 1;
            }
        }
        if ((!lengths[1]) != (!lengths[2]))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        for (i = 0; i < rules->auto_pair_count; ++i)
        {
            if (!editing_punctuation(rules->auto_pairs[i].open) ||
                !editing_punctuation(rules->auto_pairs[i].close))
            {
                return TKUI_ERROR_ARGUMENT;
            }
            for (j = 0; j < i; ++j)
            {
                if (rules->auto_pairs[j].open == rules->auto_pairs[i].open)
                {
                    return TKUI_ERROR_ARGUMENT;
                }
            }
        }
        bytes += rules->auto_pair_count * sizeof(*rules->auto_pairs);
        if (bytes)
        {
            owned = tkui_alloc(bytes);
            if (!owned)
            {
                return TKUI_ERROR_MEMORY;
            }
            cursor = owned;
            for (i = 0; i < 3; ++i)
            {
                if (lengths[i])
                {
                    memcpy(cursor, strings[i], lengths[i] + 1);
                    *outputs[i] = cursor;
                    cursor += lengths[i] + 1;
                }
            }
            if (rules->auto_pair_count)
            {
                /* Auto pairs contain only char fields and need no alignment padding. */
                memcpy(
                    cursor, rules->auto_pairs, rules->auto_pair_count * sizeof(*rules->auto_pairs));
                next.auto_pairs = (const tkui_code_auto_pair *)cursor;
            }
        }
    }
    tkui_free(d->owned_editing_rules);
    d->owned_editing_rules = owned;
    d->editing_rules = next;
    d->grouping = 0;
    return TKUI_OK;
}

/**
 * @brief Returns the current borrowed input rules.
 * @param d The readable UI thread document or NULL.
 * @return Configuration before it is replaced or the document is deleted, or NULL for NULL.
 */
const tkui_code_editing_rules *tkui_code_document_editing_rules(const tkui_code_document *d)
{
    return d ? &d->editing_rules : NULL;
}

/**
 * @brief Creates an array with size multiplication check on x86.
 * @param count The number of elements.
 * @param size The size of one item in bytes.
 * @return Owner of a null array or NULL on error.
 */
static void *array(size_t count, size_t size)
{
    if (!count || count > SIZE_MAX / size)
    {
        return NULL;
    }
    return tkui_alloc(count * size);
}

/**
 * @brief Releases text and highlights of a single image.
 * @param s Owner snapshot, not NULL.
 * @return Nothing returns, frees the ownership of resources.
 */
static void state_clear(code_state *s)
{
    tkui_code_rope_release(s->root);
    tkui_free(s->selections);
}

/**
 * @brief Cleans the linked stack in a loop without consuming the call stack.
 * @param history The address of the stack vertex, not NULL.
 * @return Returns nothing, sets the vertex to NULL.
 */
static void history_clear(code_history **history)
{
    while (*history)
    {
        code_history *entry = *history;
        *history = entry->next;
        state_clear(&entry->state);
        tkui_free(entry);
    }
}

/**
 * @brief Increases the generation number, reserving zero for the missing document.
 * @param value Previous generation.
 * @return The next non-zero generation.
 */
static uint64_t generation(uint64_t value)
{
    return value == UINT64_MAX ? 1 : value + 1;
}

/**
 * @brief Discards undone moves before starting a new story branch.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Returns nothing, frees the arrays of future allocations.
 */
static void cursor_redo_clear(tkui_code_document *d)
{
    while (d->cursor_redo_count)
    {
        --d->cursor_redo_count;
        size_t index = (d->cursor_history_next + d->cursor_redo_count) % CODE_CURSOR_HISTORY_LIMIT;
        tkui_free(d->cursor_history[index].selections);
    }
}

/**
 * @brief Releases snapshots of selections after text changes or document destruction.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Does not return anything, cleans the cart history.
 */
static void cursor_history_clear(tkui_code_document *d)
{
    cursor_redo_clear(d);
    while (d->cursor_undo_count)
    {
        d->cursor_history_next =
            (d->cursor_history_next + CODE_CURSOR_HISTORY_LIMIT - 1) % CODE_CURSOR_HISTORY_LIMIT;
        tkui_free(d->cursor_history[d->cursor_history_next].selections);
        --d->cursor_undo_count;
    }
}

/**
 * @brief Writes the current state of the carts to the specified snapshot.
 * @param d A non-null, borrowed document on its UI thread.
 * @param snapshot Output snapshot, not NULL; the previous array is managed by the calling code.
 * @param selections The previous array to pass or NULL if the array remains active.
 * @return Returns nothing, fills the snapshot.
 */
static void cursor_snapshot_save(const tkui_code_document *d,
                                 code_cursor_snapshot *snapshot,
                                 tkui_code_selection *selections)
{
    snapshot->selections = selections;
    snapshot->count = d->state.count;
    snapshot->occurrence_start = d->occurrence_start;
    snapshot->reveal_target = d->occurrence_selection == d->selection_revision
                                  ? d->occurrence_target
                                  : d->state.selections[0].caret;
    snapshot->active_occurrence = d->occurrence_match_selection == d->selection_revision;
    snapshot->smart_expand = 0;
}

/**
 * @brief Saves the current selections before the actual cart movement.
 * @param d A non-null, borrowed document on its UI thread.
 * @param selections The array to pass or NULL if only the number of allocations is changed.
 * @return Returns nothing, clears redo, and replaces the oldest record if necessary.
 */
static void cursor_history_push(tkui_code_document *d, tkui_code_selection *selections)
{
    code_cursor_snapshot *snapshot = &d->cursor_history[d->cursor_history_next];
    cursor_redo_clear(d);
    if (d->cursor_undo_count == CODE_CURSOR_HISTORY_LIMIT)
    {
        tkui_free(snapshot->selections);
    }
    else
    {
        ++d->cursor_undo_count;
    }
    cursor_snapshot_save(d, snapshot, selections);
    d->cursor_history_next = (d->cursor_history_next + 1) % CODE_CURSOR_HISTORY_LIMIT;
}

/**
 * @brief Exchanges active selections with a snapshot without memory allocation.
 * @param d A non-null, borrowed document on its UI thread.
 * @param snapshot The owner snapshot of the current revision of the text, not NULL.
 * @return Returns nothing, updates the selections and the scroll tip.
 */
static void cursor_snapshot_swap(tkui_code_document *d, code_cursor_snapshot *snapshot)
{
    code_cursor_snapshot saved = *snapshot;
    /* After Escape, both records use the same array and differ in the number of selections. */
    cursor_snapshot_save(d, snapshot, saved.selections ? d->state.selections : NULL);
    snapshot->smart_expand = saved.smart_expand;
    if (saved.selections)
    {
        d->state.selections = saved.selections;
    }
    d->state.count = saved.count;
    d->selection_revision = generation(d->selection_revision);
    d->occurrence_start = saved.occurrence_start;
    d->occurrence_target = saved.reveal_target;
    d->occurrence_selection = d->selection_revision;
    d->occurrence_match_selection = saved.active_occurrence ? d->selection_revision : 0;
    d->grouping = 0;
}

/**
 * @brief Moves the border of the undo/redo history of carts.
 * @param d A non-null, borrowed document on its UI thread.
 * @param redo A non-zero value repeats the undone move, a zero value undoes the move.
 * @return Returns nothing, when history is exhausted retains the current state.
 */
static void cursor_history_move(tkui_code_document *d, int redo)
{
    if (redo && d->cursor_redo_count)
    {
        cursor_snapshot_swap(d, &d->cursor_history[d->cursor_history_next]);
        d->cursor_history_next = (d->cursor_history_next + 1) % CODE_CURSOR_HISTORY_LIMIT;
        --d->cursor_redo_count;
        ++d->cursor_undo_count;
    }
    else if (!redo && d->cursor_undo_count)
    {
        d->cursor_history_next =
            (d->cursor_history_next + CODE_CURSOR_HISTORY_LIMIT - 1) % CODE_CURSOR_HISTORY_LIMIT;
        cursor_snapshot_swap(d, &d->cursor_history[d->cursor_history_next]);
        --d->cursor_undo_count;
        ++d->cursor_redo_count;
    }
}

/**
 * @brief Tracks the change in text from the previous version.
 * @param d A non-null, borrowed document on its UI thread.
 * @param start The overall initial position of the change in bytes.
 * @param old_end End of the modified range in the previous version.
 * @param new_end End of the modified range in the new version.
 * @return Returns nothing, updates the version, and clears the cart history.
 */
static void changed(tkui_code_document *d, size_t start, size_t old_end, size_t new_end)
{
    d->start = start;
    d->old_end = old_end;
    d->new_end = new_end;
    d->has_change = 1;
    d->revision = generation(d->revision);
    d->occurrence_match_selection = 0;
    cursor_history_clear(d);
}

/**
 * @brief Prepares a new document with the source entry policies.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @param out Mandatory output of the owner pointer, NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_code_document_create(const char *text, tkui_code_document **out)
{
    tkui_code_document *d;
    tkui_status status;
    if (!out)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *out = NULL;
    if (!text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    d = tkui_alloc(sizeof(*d));
    if (!d)
    {
        return TKUI_ERROR_MEMORY;
    }
    d->width = 4;
    d->spaces = 1;
    d->pairs = 1;
    d->indent = 1;
    tkui_code_editing_rules_init(&d->editing_rules);
    status = tkui_code_document_set_text(d, text);
    if (status != TKUI_OK)
    {
        tkui_code_document_destroy(d);
        return status;
    }
    d->has_change = 0;
    *out = d;
    return TKUI_OK;
}

/**
 * @brief Destroys the text and cart histories along with the active document.
 * @param d A transferable document, NULL is allowed.
 * @return Nothing returns, frees memory.
 */
void tkui_code_document_destroy(tkui_code_document *d)
{
    if (d)
    {
        history_clear(&d->undo);
        history_clear(&d->redo);
        cursor_history_clear(d);
        tkui_free(d->owned_editing_rules);
        state_clear(&d->state);
        tkui_free(d);
    }
}

/**
 * @brief Replaces the entire document after successful model preparation.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_code_document_set_text(tkui_code_document *d, const char *text)
{
    tkui_status status;
    code_state next = { 0 };
    size_t length;
    if (!d || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    length = strlen(text);
    next.root = tkui_code_rope_build(text, length, &status);
    if (status != TKUI_OK)
    {
        return status;
    }
    next.selections = array(1, sizeof(*next.selections));
    if (!next.selections)
    {
        tkui_code_rope_release(next.root);
        return TKUI_ERROR_MEMORY;
    }
    next.count = 1;
    changed(d, 0, tkui_code_rope_weight(d->state.root, CODE_BYTES), length);
    d->selection_revision = generation(d->selection_revision);
    state_clear(&d->state);
    history_clear(&d->undo);
    history_clear(&d->redo);
    d->state = next;
    d->grouping = 0;
    return TKUI_OK;
}

/**
 * @brief Reads generation of text.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Version number, 0 for NULL.
 */
uint64_t tkui_code_document_revision(const tkui_code_document *d)
{
    return d ? d->revision : 0;
}

/**
 * @brief Reads the generation of allocations.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Version number, 0 for NULL.
 */
uint64_t tkui_code_document_selection_revision(const tkui_code_document *d)
{
    return d ? d->selection_revision : 0;
}

/**
 * @brief Reports the scope of the last text change.
 * @param d A non-null, borrowed document on its UI thread.
 * @param start The required start output in bytes.
 * @param old_end The required output of the previous end in bytes.
 * @param new_end Required new end output in bytes.
 * @return 1 on success, otherwise 0 without recording.
 */
int tkui_code_document_change(const tkui_code_document *d,
                              size_t *start,
                              size_t *old_end,
                              size_t *new_end)
{
    if (!d || !d->has_change || !start || !old_end || !new_end)
    {
        return 0;
    }
    *start = d->start;
    *old_end = d->old_end;
    *new_end = d->new_end;
    return 1;
}

/**
 * @brief Returns the UTF-8 size.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Length in bytes, zero for NULL.
 */
size_t tkui_code_document_length(const tkui_code_document *d)
{
    return d ? tkui_code_rope_weight(d->state.root, CODE_BYTES) : 0;
}

/**
 * @brief Returns the number of logical strings.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Number of lines with a ending blank or 0 for NULL.
 */
size_t tkui_code_document_line_count(const tkui_code_document *d)
{
    return d ? 1 + tkui_code_rope_weight(d->state.root, CODE_BREAKS) : 0;
}

/**
 * @brief Finds the offset after the specified number of string translations.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @return The start of the string in bytes or the length of the text.
 */
size_t tkui_code_document_line_start(const tkui_code_document *d, size_t line)
{
    return d ? tkui_code_rope_select(d->state.root, line, CODE_BREAKS) : 0;
}

/**
 * @brief Ends after subtracting the actual length of the LF or CRLF separator.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @return End of content in bytes.
 */
size_t tkui_code_document_line_end(const tkui_code_document *d, size_t line)
{
    size_t end;
    if (!d || line >= tkui_code_rope_weight(d->state.root, CODE_BREAKS))
    {
        return tkui_code_document_length(d);
    }
    end = tkui_code_rope_select(d->state.root, line + 1, CODE_BREAKS) - 1;
    if (end && tkui_code_rope_byte(d->state.root, end - 1) == '\r')
    {
        --end;
    }
    return end;
}

/**
 * @brief Returns the row number for the item.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return A string from zero.
 */
size_t tkui_code_document_line_at(const tkui_code_document *d, size_t offset)
{
    return d ? tkui_code_rope_rank(d->state.root, offset, CODE_BREAKS) : 0;
}

/**
 * @brief Scans only the required string prefix, keeping the strict limits of the scalars.
 * @param d Borrowed document, not NULL.
 * @param first The beginning of the range in UTF-8 bytes at the scalar boundary.
 * @param last Excluded end of range, not less than first.
 * @param target The desired column UTF-16 or SIZE_MAX for counting the entire range.
 * @param offset Mandatory output of byte position; saved on error.
 * @param character Required output of the number of units in UTF-16; saved on error.
 * @return OK or ARGUMENT for incomplete scalar, surrogate middle or range overflow.
 */
static tkui_status utf16_seek(const tkui_code_document *d,
                              size_t first,
                              size_t last,
                              size_t target,
                              size_t *offset,
                              size_t *character)
{
    size_t units = 0;
    while (first < last && units < target)
    {
        unsigned char buffer[256];
        size_t available = last - first;
        size_t used = 0;
        if (available > sizeof(buffer))
        {
            available = sizeof(buffer);
        }
        tkui_code_rope_read(d->state.root, first, (char *)buffer, available);
        while (used < available && units < target)
        {
            uint32_t scalar;
            size_t width = tkui_utf8_decode_scalar(buffer + used, available - used, &scalar);
            if (!width)
            {
                /* The scalar at the intersection of the buffers needs the next block; the end of the range is strict. */
                if (first + available == last || !used)
                {
                    return TKUI_ERROR_ARGUMENT;
                }
                break;
            }
            size_t step = scalar > 0xffff ? 2 : 1;
            if (step > target - units)
            {
                return TKUI_ERROR_ARGUMENT;
            }
            units += step;
            used += width;
        }
        first += used;
    }
    if (target != SIZE_MAX && units != target)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *offset = first;
    *character = units;
    return TKUI_OK;
}

/**
 * @brief Converts the exact byte position to UTF-16 coordinates without copying the entire document.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset UTF-8 position on the scalar border; CRLF middle is forbidden.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT; the boundary of the graph is checked separately when editing.
 */
tkui_status tkui_code_document_to_utf16(const tkui_code_document *d,
                                        size_t offset,
                                        tkui_code_position_utf16 *result)
{
    tkui_code_position_utf16 position;
    size_t end;
    if (!d || !result || offset > tkui_code_document_length(d))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    position.line = tkui_code_document_line_at(d, offset);
    if (offset > tkui_code_document_line_end(d, position.line) ||
        utf16_seek(d,
                   tkui_code_document_line_start(d, position.line),
                   offset,
                   SIZE_MAX,
                   &end,
                   &position.character) != TKUI_OK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = position;
    return TKUI_OK;
}

/**
 * @brief Finds the exact byte position of a UTF-16 column without rounding to the grapheme.
 * @param d A non-null, borrowed document on its UI thread.
 * @param position Coordinates of the string contents, without units of the CRLF/LF separator.
 * @param offset Required UTF-8 output, saved on error.
 * @return OK or ARGUMENT for an invalid row, column or middle of the surrogate pair.
 */
tkui_status tkui_code_document_from_utf16(const tkui_code_document *d,
                                          tkui_code_position_utf16 position,
                                          size_t *offset)
{
    size_t character;
    if (!d || !offset || position.line >= tkui_code_document_line_count(d))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* SIZE_MAX is an internal count mode, not a valid column. */
    if (position.character == SIZE_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return utf16_seek(d,
                      tkui_code_document_line_start(d, position.line),
                      tkui_code_document_line_end(d, position.line),
                      position.character,
                      offset,
                      &character);
}

/**
 * @brief Calculates the column in grapheme for two index searches.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Column from the beginning of the row.
 */
size_t tkui_code_document_column(const tkui_code_document *d, size_t offset)
{
    size_t line = tkui_code_document_line_at(d, offset);
    size_t start = tkui_code_document_line_start(d, line);
    if (!d)
    {
        return 0;
    }
    return tkui_code_rope_rank(d->state.root, offset, CODE_GRAPHEMES) -
           tkui_code_rope_rank(d->state.root, start, CODE_GRAPHEMES);
}

/**
 * @brief Finds a text position without scanning invisible columns.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @param column The number of the grapheme from the beginning of the line.
 * @return Byte offset limited by the end of the line.
 */
size_t tkui_code_document_offset(const tkui_code_document *d, size_t line, size_t column)
{
    size_t start, end, rank;
    if (!d)
    {
        return 0;
    }
    start = tkui_code_document_line_start(d, line);
    end = tkui_code_document_line_end(d, line);
    rank = tkui_code_rope_rank(d->state.root, start, CODE_GRAPHEMES);
    if (column >= tkui_code_rope_rank(d->state.root, end, CODE_GRAPHEMES) - rank)
    {
        return end;
    }
    return tkui_code_rope_select(d->state.root, rank + column, CODE_GRAPHEMES);
}

/**
 * @brief Finds the byte position by the grapheme index without scanning the contents.
 * @param d The borrowed UI thread document or NULL for empty text.
 * @param distance Number of grapheme from selected edge; CRLF is considered as a single grapheme.
 * @param from_end A non-zero value counts from the end, a zero value from the beginning.
 * @return UTF-8 offset in bytes with document margins restriction.
 */
size_t tkui_code_document_grapheme_offset(const tkui_code_document *d,
                                          size_t distance,
                                          int from_end)
{
    const code_rope *root = d ? d->state.root : NULL;
    if (from_end)
    {
        size_t count = tkui_code_rope_weight(root, CODE_GRAPHEMES);
        distance = distance < count ? count - distance : 0;
    }
    return tkui_code_rope_select(root, distance, CODE_GRAPHEMES);
}

/** @brief The visible column and the corresponding grapheme boundary. */
typedef struct code_cell
{
    size_t offset, column;
} code_cell;

/**
 * @brief Finds the first reached boundary from the byte position and visible column.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @param limit The upper byte limit within a string.
 * @param target Target visible column or SIZE_MAX for counting to limit.
 * @return Offset and column, within the tab is selected the left border.
 */
static code_cell visual_cell(const tkui_code_document *d, size_t line, size_t limit, size_t target)
{
    code_cell cell = { 0, 0 };
    size_t tab, limit_tab, rank;
    const code_rope *root;
    if (!d)
    {
        return cell;
    }
    root = d->state.root;
    cell.offset = tkui_code_document_line_start(d, line);
    rank = tkui_code_rope_rank(root, cell.offset, CODE_GRAPHEMES);
    tab = tkui_code_rope_rank(root, cell.offset, CODE_TABS);
    limit_tab = tkui_code_rope_rank(root, limit, CODE_TABS);
    /* We pass entire runs of ordinary graphs with one index search. */
    for (;;)
    {
        int has_tab = tab < limit_tab;
        size_t next = has_tab ? tkui_code_rope_select(root, tab + 1, CODE_TABS) : limit;
        size_t after = tkui_code_rope_rank(root, next, CODE_GRAPHEMES);
        size_t plain = after - rank - (size_t)has_tab;
        size_t step;
        if (target - cell.column <= plain)
        {
            cell.offset =
                tkui_code_rope_select(root, rank + (target - cell.column), CODE_GRAPHEMES);
            cell.column = target;
            return cell;
        }
        cell.column += plain;
        if (!has_tab)
        {
            cell.offset = tkui_code_rope_select(root, after, CODE_GRAPHEMES);
            return cell;
        }
        step = d->width - (cell.column % d->width);
        if (target - cell.column < step)
        {
            cell.offset = next - 1;
            return cell;
        }
        cell.column += step;
        cell.offset = next;
        rank = after;
        ++tab;
    }
}

/**
 * @brief Calculates the screen column by graph indexes and tabs.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Column from zero with tab width.
 */
size_t tkui_code_document_visual_column(const tkui_code_document *d, size_t offset)
{
    size_t line = tkui_code_document_line_at(d, offset);
    size_t end = tkui_code_document_line_end(d, line);
    return visual_cell(d, line, offset < end ? offset : end, SIZE_MAX).column;
}

/**
 * @brief Converts the screen column to a grapheme boundary.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @param column The screen column from zero, within the tab is selected the left edge.
 * @return Byte offset limited by the end of the line.
 */
size_t tkui_code_document_visual_offset(const tkui_code_document *d, size_t line, size_t column)
{
    return visual_cell(d, line, tkui_code_document_line_end(d, line), column).offset;
}

/**
 * @brief Rounds the position to the nearest graphem boundary to the right inclusively.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @return Position in bytes.
 */
static size_t ceiling(const code_rope *root, size_t offset)
{
    size_t rank = tkui_code_rope_rank(root, offset, CODE_GRAPHEMES);
    size_t pos = tkui_code_rope_select(root, rank, CODE_GRAPHEMES);
    if (pos < offset)
    {
        return tkui_code_rope_select(root, rank + 1, CODE_GRAPHEMES);
    }
    return pos;
}

/**
 * @brief Looks for the strictly next graphem boundary.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Border shift or end.
 */
size_t tkui_code_document_next(const tkui_code_document *d, size_t offset)
{
    if (!d)
    {
        return 0;
    }
    return tkui_code_rope_select(d->state.root,
                                 tkui_code_rope_rank(d->state.root, offset, CODE_GRAPHEMES) + 1,
                                 CODE_GRAPHEMES);
}

/**
 * @brief Looks for the strictly previous graphem boundary.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Border shift or start.
 */
size_t tkui_code_document_previous(const tkui_code_document *d, size_t offset)
{
    if (!d || !offset)
    {
        return 0;
    }
    return tkui_code_rope_select(d->state.root,
                                 tkui_code_rope_rank(d->state.root, offset - 1, CODE_GRAPHEMES),
                                 CODE_GRAPHEMES);
}

/**
 * @brief Copy only the requested bytes to the ready memory.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @param out Caller code buffer, allowed NULL at capacity=0.
 * @param capacity The maximum number of bytes.
 * @return The actual number of bytes without a terminating NUL.
 */
size_t tkui_code_document_read(const tkui_code_document *d,
                               size_t offset,
                               char *out,
                               size_t capacity)
{
    return d ? tkui_code_rope_read(d->state.root, offset, out, capacity) : 0;
}

/**
 * @brief Reports the number of carts.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Number of selections, 0 for NULL.
 */
size_t tkui_code_document_selection_count(const tkui_code_document *d)
{
    return d ? d->state.count : 0;
}

/**
 * @brief Returns a range by document order.
 * @param d A non-null, borrowed document on its UI thread.
 * @param index Index from zero.
 * @return Copy range, zeros if index is wrong.
 */
tkui_code_selection tkui_code_document_selection(const tkui_code_document *d, size_t index)
{
    tkui_code_selection empty = { 0, 0 };
    return d && index < d->state.count ? d->state.selections[index] : empty;
}

/**
 * @brief Selects the left of the bounds of the targeted range.
 * @param sel Borrowing selection with byte boundaries.
 * @return The beginning of the range in bytes.
 */
static size_t lower(tkui_code_selection sel)
{
    return sel.caret < sel.anchor ? sel.caret : sel.anchor;
}

/**
 * @brief Selects the right of the bounds of the targeted range.
 * @param sel Borrowing selection with byte boundaries.
 * @return End of range in bytes.
 */
static size_t upper(tkui_code_selection sel)
{
    return sel.caret > sel.anchor ? sel.caret : sel.anchor;
}

/**
 * @brief Sorts selections by beginning and end.
 * @param a Borrowed left element of the array, not NULL.
 * @param b Borrowed right element of the array, not NULL.
 * @return A negative, zero or positive value for qsort.
 */
static int compare_selections(const void *a, const void *b)
{
    tkui_code_selection left = *(const tkui_code_selection *)a;
    tkui_code_selection right = *(const tkui_code_selection *)b;
    size_t x = lower(left), y = lower(right);
    if (x == y)
    {
        x = upper(left);
        y = upper(right);
    }
    return (x > y) - (x < y);
}

/**
 * @brief Merges intersections and duplicate atomic command carts.
 * @param selections A changeable filled array, not NULL.
 * @param count The number of elements.
 * @return The number of remaining ranges at the beginning of the array.
 */
static size_t normalize(tkui_code_selection *selections, size_t count)
{
    size_t i, used = 0;
    qsort(selections, count, sizeof(*selections), compare_selections);
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection item = selections[i];
        if (used)
        {
            tkui_code_selection *previous = &selections[used - 1];
            size_t start = lower(*previous), end = upper(*previous);
            if (lower(item) < end ||
                (lower(item) == end && (start == end || item.anchor == item.caret)))
            {
                if (upper(item) > end)
                {
                    end = upper(item);
                }
                if (previous->anchor > previous->caret)
                {
                    previous->anchor = end;
                    previous->caret = start;
                }
                else
                {
                    previous->anchor = start;
                    previous->caret = end;
                }
                continue;
            }
        }
        selections[used++] = item;
    }
    return used;
}

/**
 * @brief Preserves previous selections when actual changes are made and finishes the selection group.
 * @param d A non-null, borrowed document on its UI thread.
 * @param selections A transferable array ready for normalization.
 * @param count The number of elements.
 * @return Nothing returns, takes away, or releases the array.
 */
static void assign_selections(tkui_code_document *d, tkui_code_selection *selections, size_t count)
{
    count = normalize(selections, count);
    if (count != d->state.count ||
        memcmp(d->state.selections, selections, count * sizeof(*selections)))
    {
        cursor_history_push(d, d->state.selections);
        d->state.selections = selections;
        d->state.count = count;
        d->selection_revision = generation(d->selection_revision);
    }
    else
    {
        tkui_free(selections);
    }
    d->grouping = 0;
}

/**
 * @brief Validates both boundaries of each range and copies the array.
 * @param d A non-null, borrowed document on its UI thread.
 * @param selections Borrowing non-empty allocations, not NULL.
 * @param count The number of elements.
 * @return OK, ARGUMENT or MEMORY, without partial write.
 */
tkui_status tkui_code_document_set_selections(tkui_code_document *d,
                                              const tkui_code_selection *selections,
                                              size_t count)
{
    tkui_code_selection *copy;
    size_t i;
    if (!d || !selections || !count || count > SIZE_MAX / sizeof(*copy))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (i = 0; i < count; ++i)
    {
        if (ceiling(d->state.root, selections[i].anchor) != selections[i].anchor ||
            ceiling(d->state.root, selections[i].caret) != selections[i].caret)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    copy = array(count, sizeof(*copy));
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(copy, selections, count * sizeof(*copy));
    assign_selections(d, copy, count);
    return TKUI_OK;
}

/**
 * @brief Projects a rectangle on the existing grapheme of each row.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line1 Anchor string from zero.
 * @param col1 Anchor column with tab width.
 * @param line2 A row of carts from zero.
 * @param col2 Tab-wide column of the cart.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_code_document_rectangle(
    tkui_code_document *d, size_t line1, size_t col1, size_t line2, size_t col2)
{
    size_t i, first = line1 < line2 ? line1 : line2;
    size_t last = line1 > line2 ? line1 : line2;
    tkui_code_selection *copy;
    if (last >= tkui_code_document_line_count(d))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    copy = array(last - first + 1, sizeof(*copy));
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = first; i <= last; ++i)
    {
        copy[i - first].anchor = tkui_code_document_visual_offset(d, i, col1);
        copy[i - first].caret = tkui_code_document_visual_offset(d, i, col2);
    }
    assign_selections(d, copy, last - first + 1);
    return TKUI_OK;
}

/**
 * @brief Sets keyboard input policies.
 * @param d A non-null, borrowed document on its UI thread.
 * @param width Tab width from 1 to 32.
 * @param spaces The flag for inserting spaces.
 * @param indent The flag for moving the indentation.
 * @param pairs Auto-close flag.
 * @return OK or ARGUMENT.
 */
tkui_status tkui_code_document_configure(
    tkui_code_document *d, unsigned width, int spaces, int indent, int pairs)
{
    if (!d || !width || width > 32)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    d->width = width;
    d->spaces = spaces != 0;
    d->indent = indent != 0;
    d->pairs = pairs != 0;
    d->grouping = 0;
    return TKUI_OK;
}

/**
 * @brief Gives the presentation the current tab size.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Width in columns, 4 for NULL.
 */
unsigned tkui_code_document_tab_width(const tkui_code_document *d)
{
    return d ? d->width : 4;
}

/**
 * @brief Changes the size and way of indenting, while preserving other input settings.
 * @param d A non-null, borrowed document on its UI thread.
 * @param width Tab width in columns, 1 to 32.
 * @param spaces A non-zero value selects spaces, zero selects TAB characters.
 * @return OK or ARGUMENT; text, selections and undo history are preserved.
 */
tkui_status tkui_code_document_set_indentation(tkui_code_document *d, unsigned width, int spaces)
{
    if (!d || !width || width > 32)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (d->width == width && d->spaces == (spaces != 0))
    {
        return TKUI_OK;
    }
    return tkui_code_document_configure(d, width, spaces, d->indent, d->pairs);
}

/**
 * @brief Reads the indentation policy.
 * @param d Borrowing document, let's say NULL.
 * @return 1 for spaces or NULL, 0 for TAB characters.
 */
int tkui_code_document_indents_with_spaces(const tkui_code_document *d)
{
    return !d || d->spaces;
}

/** @brief Unchecked revisions and ends of last-recorded replacements in old and new text. */
typedef struct code_edit_cursor
{
    const code_edit *next;
    size_t remaining;
    size_t old_end;
    size_t new_end;
} code_edit_cursor;

/**
 * @brief Sequentially moves coordinates through ordered line edits.
 * @param cursor Borrowed bypass position, not NULL; only moves forward.
 * @param d Borrowing source document, not NULL.
 * @param offset Byte offset not less than the previous one for this workaround.
 * @param upper_end A non-zero value indicates the excluded boundary of the non-empty selection.
 * @return Offset in the modified document; the excluded line remains outside the selection.
 */
static size_t mapped(code_edit_cursor *cursor,
                     const tkui_code_document *d,
                     size_t offset,
                     int upper_end)
{
    while (cursor->remaining && offset >= cursor->next->first)
    {
        const code_edit *edit = cursor->next;
        /* Another selection can add a prefix exactly at the beginning of the excluded string. */
        if (upper_end && offset == edit->first && offset &&
            tkui_code_rope_byte(d->state.root, offset - 1) == '\n')
        {
            break;
        }
        cursor->new_end += edit->first - cursor->old_end + edit->length;
        cursor->old_end = edit->last;
        ++cursor->next;
        --cursor->remaining;
    }
    /* Several ends of the selections can be within the same remote area. */
    if (offset <= cursor->old_end)
    {
        return cursor->new_end;
    }
    return cursor->new_end + (offset - cursor->old_end);
}

/**
 * @brief Apply the prepared replacements as the only history operation.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edits Borrowing non-intersecting substitutions in the source coordinates, not NULL.
 * @param count Number of edits, which must be positive.
 * @param group A non-zero value continues the previous input group.
 * @param preserve Preserves selections with offset through changes.
 * @param selections Ready-made selections in new coordinates, state.count of elements; NULL for
 *     normal transfer. Array borrowed before return, positions rounded to the right grapheme.
 * @return OK, ARGUMENT or MEMORY; publishing occurs after all memory allocations.
 */
static tkui_status transact_selected(tkui_code_document *d,
                                     const code_edit *edits,
                                     size_t count,
                                     int group,
                                     int preserve,
                                     const tkui_code_selection *selections)
{
    tkui_status status = TKUI_OK;
    code_state next;
    code_history *entry = NULL;
    size_t i, old_length = tkui_code_document_length(d), previous = 0, current = 0;
    /* For non-intersecting separations, the anchor and the cart increase even with reverse separation. */
    code_edit_cursor anchors = { edits, count, 0, 0 };
    code_edit_cursor carets = anchors;
    if (!count || !d->state.selections)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next.root = tkui_code_rope_retain(d->state.root);
    next.count = preserve || selections ? d->state.count : count;
    next.selections = array(next.count, sizeof(*next.selections));
    if (!next.selections)
    {
        tkui_code_rope_release(next.root);
        return TKUI_ERROR_MEMORY;
    }
    /* The reverse order preserves the original offsets of the remaining left substitutes. */
    for (i = count; i; --i)
    {
        const code_edit *edit = &edits[i - 1];
        if (edit->first != edit->last || edit->length)
        {
            code_rope *root = tkui_code_rope_splice(
                next.root, edit->first, edit->last, edit->text, edit->length, &status);
            tkui_code_rope_release(next.root);
            next.root = root;
            if (status != TKUI_OK)
            {
                state_clear(&next);
                return status;
            }
        }
    }
    for (i = 0; i < next.count; ++i)
    {
        tkui_code_selection *sel = &next.selections[i];
        if (selections)
        {
            sel->anchor = ceiling(next.root, selections[i].anchor);
            sel->caret = ceiling(next.root, selections[i].caret);
        }
        else if (preserve)
        {
            tkui_code_selection old = d->state.selections[i];
            sel->anchor =
                ceiling(next.root, mapped(&anchors, d, old.anchor, old.anchor > old.caret));
            sel->caret = ceiling(next.root, mapped(&carets, d, old.caret, old.caret > old.anchor));
        }
        else
        {
            current += edits[i].first - previous;
            sel->caret = ceiling(next.root, current + edits[i].caret);
            /* Block comments return a content selection; other substitutions return a cart. */
            sel->anchor =
                edits[i].select ? ceiling(next.root, current + edits[i].anchor) : sel->caret;
            current += edits[i].length;
            previous = edits[i].last;
        }
    }
    if (next.root == d->state.root)
    {
        tkui_code_rope_release(next.root);
        assign_selections(d, next.selections, next.count);
        return TKUI_OK;
    }
    next.count = normalize(next.selections, next.count);
    if (!group || !d->grouping || !d->undo)
    {
        entry = tkui_alloc(sizeof(*entry));
        if (!entry)
        {
            state_clear(&next);
            return TKUI_ERROR_MEMORY;
        }
        entry->state = d->state;
        entry->next = d->undo;
        d->undo = entry;
    }
    if (next.count != d->state.count ||
        memcmp(next.selections, d->state.selections, next.count * sizeof(*next.selections)))
    {
        d->selection_revision = generation(d->selection_revision);
    }
    if (!entry)
    {
        state_clear(&d->state);
    }
    history_clear(&d->redo);
    d->state = next;
    d->grouping = group;
    changed(d,
            edits[0].first,
            edits[count - 1].last,
            tkui_code_rope_weight(next.root, CODE_BYTES) - (old_length - edits[count - 1].last));
    return TKUI_OK;
}

/**
 * @brief Apply prepared substitutions with standard cart transfer in one transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edits Borrowing sorted non-intersecting substitutions, not NULL.
 * @param count Positive number of substitutions.
 * @param group A non-zero value continues the previous input group.
 * @param preserve A non-zero value transfers the original allocations through replacements.
 * @return OK, ARGUMENT or MEMORY; if failed, the document state is saved.
 */
static tkui_status transact(
    tkui_code_document *d, const code_edit *edits, size_t count, int group, int preserve)
{
    return transact_selected(d, edits, count, group, preserve, NULL);
}

/**
 * @brief Releases temporary texts and a list of substitutions.
 * @param edits The array of count elements to pass.
 * @param count The number of elements.
 * @return Nothing returns, releases possession.
 */
static void edits_clear(code_edit *edits, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i)
    {
        tkui_free(edits[i].owned);
    }
    tkui_free(edits);
}

/**
 * @brief Selects a closing bracket or quotation mark.
 * @param d Borrowing document with active autopair, not NULL.
 * @param opening ASCII byte of the opening character.
 * @return ASCII byte of closing character, zero for other characters.
 */
static unsigned closing(const tkui_code_document *d, unsigned opening)
{
    size_t i;
    for (i = 0; i < d->editing_rules.auto_pair_count; ++i)
    {
        if ((unsigned char)d->editing_rules.auto_pairs[i].open == opening)
        {
            return (unsigned char)d->editing_rules.auto_pairs[i].close;
        }
    }
    return 0;
}

/**
 * @brief Checks the closing character of the current autopair configuration.
 * @param d Borrowed document, not NULL.
 * @param key The ASCII code of the input character.
 * @return 1 for closing character, otherwise 0.
 */
static int is_closing(const tkui_code_document *d, unsigned key)
{
    size_t i;
    for (i = 0; i < d->editing_rules.auto_pair_count; ++i)
    {
        if ((unsigned char)d->editing_rules.auto_pairs[i].close == key)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Prepares a smart insert between the pair and the border of the non-empty selection.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edit Preparing replacement with initialized base range.
 * @param key ASCII character from the keyboard.
 * @return OK or MEMORY, if successful, the text and position of the cart are filled.
 */
static tkui_status smart_pair(tkui_code_document *d, code_edit *edit, unsigned key)
{
    size_t selected = edit->last - edit->first;
    unsigned close = closing(d, key);
    if (!selected && tkui_code_rope_byte(d->state.root, edit->first) == key && is_closing(d, key))
    {
        edit->text = "";
        edit->length = 0;
        edit->caret = 1;
    }
    else if (close)
    {
        if (selected > SIZE_MAX - 2)
        {
            return TKUI_ERROR_MEMORY;
        }
        edit->owned = tkui_alloc(selected + 2);
        if (!edit->owned)
        {
            return TKUI_ERROR_MEMORY;
        }
        edit->owned[0] = (char)key;
        tkui_code_rope_read(d->state.root, edit->first, edit->owned + 1, selected);
        edit->owned[selected + 1] = (char)close;
        edit->text = edit->owned;
        edit->length = selected + 2;
        edit->caret = selected + 1;
    }
    return TKUI_OK;
}

/**
 * @brief Inserts exact text or groups a set with smart pairs.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @param typing The keyboard layout flag for inserting from the clipboard is zero.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_code_document_insert(tkui_code_document *d, const char *text, int typing)
{
    tkui_status status = TKUI_OK;
    code_edit *edits;
    size_t i, count, length;
    int group;
    if (!d || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    length = strlen(text);
    count = d->state.count;
    edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    group = typing && length && !strpbrk(text, "\r\n\t");
    for (i = 0; i < count; ++i)
    {
        code_edit *edit = &edits[i];
        edit->first = lower(d->state.selections[i]);
        edit->last = upper(d->state.selections[i]);
        edit->text = text;
        edit->length = length;
        edit->caret = length;
        if (edit->first != edit->last)
        {
            group = 0;
        }
        if (typing && d->pairs && length == 1 &&
            (closing(d, (unsigned char)text[0]) || is_closing(d, (unsigned char)text[0])))
        {
            status = smart_pair(d, edit, (unsigned char)text[0]);
            group = 0;
            if (status != TKUI_OK)
            {
                break;
            }
        }
    }
    if (status == TKUI_OK)
    {
        status = transact(d, edits, count, group, 0);
    }
    edits_clear(edits, count);
    return status;
}

/**
 * @brief Replaces text to the right of the carts without changing the line borders.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Borrowed UTF-8 with a terminating NUL, not NULL.
 * @return OK, ARGUMENT for invalid arguments or MEMORY without changing the document.
 */
tkui_status tkui_code_document_overwrite(tkui_code_document *d, const char *text)
{
    size_t i, length, graphemes, count;
    code_edit *edits;
    tkui_status status;
    if (!d || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!*text)
    {
        return TKUI_OK;
    }
    if (strpbrk(text, "\r\n"))
    {
        return tkui_code_document_insert(d, text, 0);
    }
    length = strlen(text);
    graphemes = tkui_grapheme_boundaries(text, length, NULL, 0);
    if (!graphemes)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    --graphemes;
    count = d->state.count;
    edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < count; ++i)
    {
        code_edit *edit = &edits[i];
        edit->first = lower(d->state.selections[i]);
        edit->last = upper(d->state.selections[i]);
        edit->text = text;
        edit->length = length;
        edit->caret = length;
        if (edit->first == edit->last)
        {
            size_t line = tkui_code_document_line_at(d, edit->first);
            size_t limit = tkui_code_document_line_end(d, line);
            size_t replaced;
            /* The original neighbor ranges remain independent even if the set is longer. */
            if (i + 1 < count && lower(d->state.selections[i + 1]) < limit)
            {
                limit = lower(d->state.selections[i + 1]);
            }
            for (replaced = 0; replaced < graphemes && edit->last < limit; ++replaced)
            {
                edit->last = tkui_code_document_next(d, edit->last);
            }
        }
    }
    status = transact(d, edits, count, 0, 0);
    edits_clear(edits, count);
    return status;
}

/**
 * @brief Distributes the clipboard lines into selections or inserts the full text into each.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text A borrowed string of strict UTF-8 with a terminating NUL, not NULL.
 * @param spread A non-zero value allows distribution with equal number of rows and selections.
 * @return OK, ARGUMENT or MEMORY; the operation is atomic and undone by one step.
 */
tkui_status tkui_code_document_paste(tkui_code_document *d, const char *text, int spread)
{
    const char *end, *line, *separator;
    size_t i, count, lines = 1;
    code_edit *edits;
    tkui_status status;
    if (!d || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    count = d->state.count;
    if (!spread || count == 1 || !*text)
    {
        return tkui_code_document_insert(d, text, 0);
    }
    end = text + strlen(text);
    if (end[-1] == '\n')
    {
        --end;
        if (end > text && end[-1] == '\r')
        {
            --end;
        }
    }
    for (line = text; line < end; ++line)
    {
        if (*line == '\n' && ++lines > count)
        {
            break;
        }
    }
    if (lines != count)
    {
        return tkui_code_document_insert(d, text, 0);
    }
    edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    line = text;
    for (i = 0; i < count; ++i)
    {
        code_edit *edit = &edits[i];
        const char *last;
        separator = memchr(line, '\n', (size_t)(end - line));
        last = separator ? separator : end;
        /* A single CR is considered to be the content of the line, as in the document itself. */
        if (separator && last > line && last[-1] == '\r')
        {
            --last;
        }
        edit->first = lower(d->state.selections[i]);
        edit->last = upper(d->state.selections[i]);
        edit->text = line;
        edit->length = (size_t)(last - line);
        edit->caret = edit->length;
        line = separator ? separator + 1 : end;
    }
    status = transact(d, edits, count, 0, 0);
    edits_clear(edits, count);
    return status;
}

/**
 * @brief Replaces one specified range without changing the selections in between.
 * @param d A non-null, borrowed document on its UI thread.
 * @param first Including initial byte offset.
 * @param last The finite byte offset is exclusive.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @return OK, ARGUMENT when positions are wrong or UTF-8 or MEMORY.
 */
tkui_status tkui_code_document_replace(tkui_code_document *d,
                                       size_t first,
                                       size_t last,
                                       const char *text)
{
    code_edit edit = { 0 };
    if (!d || !text || first > last || ceiling(d->state.root, first) != first ||
        ceiling(d->state.root, last) != last)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    edit.first = first;
    edit.last = last;
    edit.text = text;
    edit.length = strlen(text);
    edit.caret = edit.length;
    return transact(d, &edit, 1, 0, 0);
}

/**
 * @brief Sorts the copy of external substitutions at the original beginning of the range.
 * @param left Borrowed left substitute of code_edit, not NULL.
 * @param right Borrowed right substitute of code_edit, not NULL.
 * @return A negative, zero, or positive value for qsort.
 */
static int compare_edits(const void *left, const void *right)
{
    size_t a = ((const code_edit *)left)->first;
    size_t b = ((const code_edit *)right)->first;
    return (a > b) - (a < b);
}

/**
 * @brief Checks the packet at its source coordinates and publishes it in a single transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edits Borrowing substitutions for strict UTF-8; NULL only when count=0.
 * @param count The number of non-intersecting ranges with different beginnings on the boundaries of the graph.
 * @param expected_revision The expected revision or 0 to disable the audit.
 * @return OK, ARGUMENT, VALIDATION or MEMORY; errors do not change the state.
 */
tkui_status tkui_code_document_apply_edits(tkui_code_document *d,
                                           const tkui_code_text_edit *edits,
                                           size_t count,
                                           uint64_t expected_revision)
{
    code_edit *copy;
    size_t i, used = 0;
    tkui_status status = TKUI_OK;
    if (!d || (!edits && count) || count > SIZE_MAX / sizeof(*copy))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (expected_revision && expected_revision != d->revision)
    {
        return TKUI_ERROR_VALIDATION;
    }
    if (!count)
    {
        return TKUI_OK;
    }
    copy = array(count, sizeof(*copy));
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < count; ++i)
    {
        if (!edits[i].text || edits[i].first > edits[i].last ||
            ceiling(d->state.root, edits[i].first) != edits[i].first ||
            ceiling(d->state.root, edits[i].last) != edits[i].last)
        {
            status = TKUI_ERROR_ARGUMENT;
            break;
        }
        copy[i].first = edits[i].first;
        copy[i].last = edits[i].last;
        copy[i].text = edits[i].text;
        copy[i].length = strlen(edits[i].text);
    }
    if (status == TKUI_OK)
    {
        qsort(copy, count, sizeof(*copy), compare_edits);
        for (i = 0; i < count; ++i)
        {
            if (i && (copy[i].first == copy[i - 1].first || copy[i].first < copy[i - 1].last))
            {
                status = TKUI_ERROR_ARGUMENT;
                break;
            }
        }
    }
    if (status == TKUI_OK)
    {
        /* An empty packet does not break the set group and does not create an undo entry. */
        for (i = 0; i < count; ++i)
        {
            if (copy[i].first != copy[i].last || copy[i].length)
            {
                copy[used++] = copy[i];
            }
        }
        if (used)
        {
            status = transact(d, copy, used, 0, 1);
        }
    }
    tkui_free(copy);
    return status;
}

/**
 * @brief Switches the active state and the previous/next snapshot.
 * @param d A non-null, borrowed document on its UI thread.
 * @param source The source stack vertex address, not NULL.
 * @param dest The address of the target stack vertex, not NULL.
 * @return Returns nothing, moves the completed record without memory allocations.
 */
static void history_move(tkui_code_document *d, code_history **source, code_history **dest)
{
    code_history *entry = *source;
    d->grouping = 0;
    if (entry)
    {
        code_state previous = d->state;
        *source = entry->next;
        entry->next = *dest;
        *dest = entry;
        d->state = entry->state;
        entry->state = previous;
        if (previous.count != d->state.count ||
            memcmp(previous.selections,
                   d->state.selections,
                   previous.count * sizeof(*previous.selections)))
        {
            d->selection_revision = generation(d->selection_revision);
        }
        changed(
            d, 0, tkui_code_rope_weight(previous.root, CODE_BYTES), tkui_code_document_length(d));
    }
}

/**
 * @brief Recognizes a spaced word segment within an UTF-8 string.
 * @param text Borrowing UTF-8 sequence without a terminating NUL.
 * @param length The number of available bytes.
 * @return 1 for Unicode horizontal spaces or tabs.
 */
static int word_space(const char *text, size_t length)
{
    uint32_t scalar;
    if (!tkui_utf8_decode_scalar((const unsigned char *)text, length, &scalar))
    {
        return 0;
    }
    return scalar == ' ' || scalar == '\t' || scalar == 0xa0 || scalar == 0x1680 ||
           (scalar >= 0x2000 && scalar <= 0x200a) || scalar == 0x202f || scalar == 0x205f ||
           scalar == 0x3000;
}

/**
 * @brief Moves the cart along the Unicode word boundaries within the affected string.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @param right A non-zero value sets the movement to the right.
 * @param out The required output of the new cart in bytes.
 * @return OK or MEMORY, if failed the document is saved.
 */
static tkui_status move_word(tkui_code_document *d, size_t offset, int right, size_t *out)
{
    size_t line = tkui_code_document_line_at(d, offset);
    size_t start = tkui_code_document_line_start(d, line);
    size_t end = tkui_code_document_line_end(d, line);
    size_t length = end - start;
    size_t count, pos = offset - start, *boundaries;
    char *bytes;
    if (right && offset == end)
    {
        *out = tkui_code_document_next(d, offset);
        return TKUI_OK;
    }
    if (!right && offset == start)
    {
        *out = tkui_code_document_previous(d, offset);
        return TKUI_OK;
    }
    bytes = tkui_alloc(length);
    if (!bytes)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_code_rope_read(d->state.root, start, bytes, length);
    count = tkui_word_boundaries(bytes, length, NULL, 0);
    boundaries = array(count, sizeof(*boundaries));
    if (!boundaries)
    {
        tkui_free(bytes);
        return TKUI_ERROR_MEMORY;
    }
    tkui_word_boundaries(bytes, length, boundaries, count);
    if (right)
    {
        pos = tkui_grapheme_next(boundaries, count, pos);
        while (pos < length && word_space(bytes + pos, length - pos))
        {
            pos = tkui_grapheme_next(boundaries, count, pos);
        }
    }
    else
    {
        pos = tkui_grapheme_previous(boundaries, count, pos);
        while (pos && word_space(bytes + pos, length - pos))
        {
            pos = tkui_grapheme_previous(boundaries, count, pos);
        }
    }
    *out = ceiling(d->state.root, start + pos);
    tkui_free(boundaries);
    tkui_free(bytes);
    return TKUI_OK;
}

/**
 * @brief Specifies the word-by-word navigation across the boundaries of ASCII identifier parts.
 * @param d Borrowed UI thread document, not NULL; state does not change.
 * @param offset The initial byte shift at the grapheme boundary.
 * @param right A non-zero value sets the movement to the right, zero - to the left.
 * @param out Mandatory byte offset output; saved on memory failure.
 * @return OK or MEMORY; Unicode and space skipping are inherited from word-by-word.
 */
static tkui_status move_word_part(tkui_code_document *d, size_t offset, int right, size_t *out)
{
    size_t limit, pos;
    tkui_status status = move_word(d, offset, right, &limit);
    if (status != TKUI_OK)
    {
        return status;
    }
    pos = right ? tkui_code_document_next(d, offset) : tkui_code_document_previous(d, offset);
    while (right ? pos < limit : pos > limit)
    {
        size_t previous = tkui_code_document_previous(d, pos);
        size_t next = tkui_code_document_next(d, pos);
        unsigned left = tkui_code_rope_byte(d->state.root, previous);
        unsigned current = tkui_code_rope_byte(d->state.root, pos);
        unsigned after = tkui_code_rope_byte(d->state.root, next);
        int left_upper = left >= 'A' && left <= 'Z';
        int current_upper = current >= 'A' && current <= 'Z';
        int left_lower_digit = (left >= 'a' && left <= 'z') || (left >= '0' && left <= '9');
        int after_lower_digit = (after >= 'a' && after <= 'z') || (after >= '0' && after <= '9');
        int separator = right ? ((current == '_' || current == '-') && left != current)
                              : ((left == '_' || left == '-') && current != left);
        /* Take the first bytes of the integer graphs: combining, emoji and CRLF are not cut. The group of
         * capitals is separated before the last letter in HTTPServer and XML2Parser. */
        if (separator || (left_lower_digit && current_upper) ||
            (left_upper && current_upper && after_lower_digit))
        {
            limit = pos;
            break;
        }
        pos = right ? next : previous;
    }
    *out = limit;
    return TKUI_OK;
}

/**
 * @brief Calculates the position of the cart, including the Home switch between indent and start.
 * @param d A non-null, borrowed document on its UI thread.
 * @param sel Borrowing selection with byte boundaries.
 * @param command Move command.
 * @param extend Save the selection anchor.
 * @return The byte position of the new cart.
 */
static size_t move_caret(tkui_code_document *d,
                         tkui_code_selection sel,
                         tkui_code_command command,
                         int extend)
{
    size_t line = tkui_code_document_line_at(d, sel.caret);
    switch (command)
    {
        case TKUI_CODE_LEFT:
            if (!extend && sel.caret != sel.anchor)
            {
                return lower(sel);
            }
            return tkui_code_document_previous(d, sel.caret);
        case TKUI_CODE_RIGHT:
            if (!extend && sel.caret != sel.anchor)
            {
                return upper(sel);
            }
            return tkui_code_document_next(d, sel.caret);
        case TKUI_CODE_UP:
            return tkui_code_document_visual_offset(
                d, line ? line - 1 : 0, tkui_code_document_visual_column(d, sel.caret));
        case TKUI_CODE_DOWN:
            return tkui_code_document_visual_offset(
                d, line + 1, tkui_code_document_visual_column(d, sel.caret));
        case TKUI_CODE_HOME:
        {
            size_t first = tkui_code_document_line_start(d, line);
            size_t content = first;
            size_t end = tkui_code_document_line_end(d, line);
            while (content < end)
            {
                unsigned c = tkui_code_rope_byte(d->state.root, content);
                size_t next = tkui_code_document_next(d, content);
                /* A space with a combining sign is already a content, not an indent. */
                if ((c != ' ' && c != '\t') || next != content + 1)
                {
                    break;
                }
                content = next;
            }
            return sel.caret == content ? first : content;
        }
        case TKUI_CODE_END:
            return tkui_code_document_line_end(d, line);
        case TKUI_CODE_DOC_HOME:
            return 0;
        default:
            return tkui_code_document_length(d);
    }
}

/**
 * @brief Finds the first byte after leading spaces and tabs.
 * @param d A non-null, borrowed document on its UI thread.
 * @param first Including initial byte offset.
 * @param limit The upper limit of scanning, e.g. the initial editing position.
 * @return Byte position in the document.
 */
static size_t after_indent(const tkui_code_document *d, size_t first, size_t limit)
{
    while (first < limit)
    {
        unsigned c = tkui_code_rope_byte(d->state.root, first);
        if (c != ' ' && c != '\t')
        {
            break;
        }
        ++first;
    }
    return first;
}

/**
 * @brief Specifies the width of the local LF/CRLF for inserting a new line.
 * @param d Borrowed document, not NULL.
 * @param line Number of existing row from zero.
 * @param end The byte end of the string contents before the string separator.
 * @return The width of the separator in bytes; EOF uses the previous line or LF.
 */
static size_t local_eol_length(const tkui_code_document *d, size_t line, size_t end)
{
    if (end == tkui_code_document_length(d) && line)
    {
        end = tkui_code_document_line_end(d, line - 1);
    }
    return tkui_code_rope_byte(d->state.root, end) == '\r' &&
                   tkui_code_rope_byte(d->state.root, end + 1) == '\n'
               ? 2
               : 1;
}

/**
 * @brief Selects the local translation of the line and moves the previous indent.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edit Refillable replacement for one trolley.
 * @return OK or MEMORY.
 */
static tkui_status newline(const tkui_code_document *d, code_edit *edit)
{
    size_t line = tkui_code_document_line_at(d, edit->first);
    size_t start = tkui_code_document_line_start(d, line);
    size_t end = tkui_code_document_line_end(d, line);
    size_t indent = d->indent ? after_indent(d, start, edit->first) - start : 0;
    size_t eol = local_eol_length(d, line, end);
    if (indent > SIZE_MAX - eol)
    {
        return TKUI_ERROR_MEMORY;
    }
    edit->length = eol + indent;
    edit->owned = tkui_alloc(edit->length);
    if (!edit->owned)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(edit->owned, eol == 2 ? "\r\n" : "\n", eol);
    tkui_code_rope_read(d->state.root, start, edit->owned + eol, indent);
    edit->text = edit->owned;
    edit->caret = edit->length;
    return TKUI_OK;
}

/**
 * @brief Selects full logical strings and expands the already complete selection down.
 * @param d A non-null, borrowed document on its UI thread.
 * @return OK or MEMORY; text and history are saved, canceling does not change the selection.
 */
static tkui_status select_lines(tkui_code_document *d)
{
    size_t i;
    tkui_code_selection *selections = array(d->state.count, sizeof(*selections));
    if (!selections)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection old = d->state.selections[i];
        size_t first = tkui_code_document_line_at(d, lower(old));
        size_t last = tkui_code_document_line_at(d, upper(old));
        size_t start = tkui_code_document_line_start(d, first);
        size_t end = tkui_code_document_line_start(d, last);
        /* A partial selection does not capture the string at the excluded right border. */
        if (lower(old) < upper(old) && upper(old) == end && lower(old) != start)
        {
            --last;
        }
        selections[i].anchor = start;
        selections[i].caret = tkui_code_document_line_start(d, last + 1);
    }
    assign_selections(d, selections, d->state.count);
    return TKUI_OK;
}

/**
 * @brief Inserts a separate row for each unique row of the cart in a single transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param above A non-zero value inserts above the cart, a zero value inserts below.
 * @return OK or MEMORY; on failure, text, carts, history, and revisions are saved.
 */
static tkui_status insert_lines(tkui_code_document *d, int above)
{
    size_t i, used = 0, previous_line = SIZE_MAX;
    code_edit *edits = array(d->state.count, sizeof(*edits));
    tkui_status status = TKUI_OK;
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < d->state.count; ++i)
    {
        size_t line = tkui_code_document_line_at(d, d->state.selections[i].caret);
        code_edit *edit;
        if (line == previous_line)
        {
            continue;
        }
        previous_line = line;
        edit = &edits[used++];
        edit->first = edit->last = tkui_code_document_line_end(d, line);
        status = newline(d, edit);
        if (status != TKUI_OK)
        {
            break;
        }
        if (above)
        {
            size_t eol = edit->owned[0] == '\r' ? 2 : 1;
            size_t indent = edit->length - eol;
            /* Above the line is the indent of the new line, then its own EOL. */
            memmove(edit->owned, edit->owned + eol, indent);
            memcpy(edit->owned + indent, eol == 2 ? "\r\n" : "\n", eol);
            edit->first = edit->last = tkui_code_document_line_start(d, line);
            edit->caret = indent;
        }
    }
    if (status == TKUI_OK)
    {
        status = transact(d, edits, used, 0, 0);
    }
    edits_clear(edits, used);
    return status;
}

/**
 * @brief Replaces adjacent grapheme within a logical string with one undo.
 * @param d Borrowing UI thread document with normalized allocations, not NULL.
 * @return OK or MEMORY; on failure, text, selections, revisions, and redo are saved.
 */
static tkui_status transpose_characters(tkui_code_document *d)
{
    size_t i, used = 0;
    code_edit *edits = array(d->state.count, sizeof(*edits));
    tkui_code_selection *selections = array(d->state.count, sizeof(*selections));
    tkui_status status = TKUI_OK;
    if (!edits || !selections)
    {
        tkui_free(edits);
        tkui_free(selections);
        return TKUI_ERROR_MEMORY;
    }
    memcpy(selections, d->state.selections, d->state.count * sizeof(*selections));
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection selection = selections[i];
        size_t line = tkui_code_document_line_at(d, selection.caret);
        size_t start = tkui_code_document_line_start(d, line);
        size_t end = tkui_code_document_line_end(d, line);
        size_t middle, first, last;
        code_edit *edit;
        /* The selected text and the beginning of the line are not involved; the EOL is never reset. */
        if (selection.anchor != selection.caret || selection.caret == start)
        {
            continue;
        }
        middle = selection.caret == end ? tkui_code_document_previous(d, end) : selection.caret;
        if (middle == start)
        {
            continue;
        }
        first = tkui_code_document_previous(d, middle);
        last = tkui_code_document_next(d, middle);
        /* When pairs intersect, the leftmost pair wins: one grapheme changes only once. */
        if (used && first < edits[used - 1].last)
        {
            continue;
        }
        edit = &edits[used++];
        edit->first = first;
        edit->last = last;
        edit->length = last - first;
        edit->owned = tkui_alloc(edit->length);
        if (!edit->owned)
        {
            status = TKUI_ERROR_MEMORY;
            break;
        }
        tkui_code_document_read(d, middle, edit->owned, last - middle);
        tkui_code_document_read(d, first, edit->owned + last - middle, middle - first);
        edit->text = edit->owned;
        selections[i].anchor = selections[i].caret = last;
    }
    if (status == TKUI_OK && used)
    {
        /* The length in bytes is preserved; unaffected allocations remain in the same coordinates. */
        status = transact_selected(d, edits, used, 0, 0, selections);
    }
    edits_clear(edits, used);
    tkui_free(selections);
    return status;
}

/**
 * @brief Combines the unique junctions of selected strings into one atomic transaction.
 * @param d Borrowing UI thread document with normalized allocations, not NULL.
 * @return OK or MEMORY; on failure, text, selections, history, and revisions are saved.
 */
static tkui_status join_lines(tkui_code_document *d)
{
    size_t i, line, ranges_used = 0, capacity = 0, used = 0;
    size_t lines = tkui_code_document_line_count(d);
    size_t length = tkui_code_document_length(d);
    tkui_code_selection *ranges = array(d->state.count, sizeof(*ranges));
    code_edit *edits;
    tkui_status status;
    if (!ranges)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection selection = d->state.selections[i];
        size_t first = tkui_code_document_line_at(d, lower(selection));
        size_t last = tkui_code_document_line_at(d, upper(selection));
        if (lower(selection) < upper(selection) &&
            upper(selection) == tkui_code_document_line_start(d, last))
        {
            --last;
        }
        if (first == last && last + 1 < lines)
        {
            ++last;
        }
        if (first == last)
        {
            continue;
        }
        /* A common string of two ranges should not give a re-deletion of its EOL. */
        if (ranges_used && first <= ranges[ranges_used - 1].caret)
        {
            if (last > ranges[ranges_used - 1].caret)
            {
                ranges[ranges_used - 1].caret = last;
            }
        }
        else
        {
            ranges[ranges_used].anchor = first;
            ranges[ranges_used++].caret = last;
        }
    }
    for (i = 0; i < ranges_used; ++i)
    {
        capacity += ranges[i].caret - ranges[i].anchor;
    }
    if (!capacity)
    {
        tkui_free(ranges);
        return TKUI_OK;
    }
    edits = array(capacity, sizeof(*edits));
    if (!edits)
    {
        tkui_free(ranges);
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < ranges_used; ++i)
    {
        for (line = ranges[i].anchor; line < ranges[i].caret; ++line)
        {
            size_t start = tkui_code_document_line_start(d, line);
            size_t end = tkui_code_document_line_end(d, line + 1);
            size_t first = tkui_code_document_line_end(d, line);
            size_t last = tkui_code_document_line_start(d, line + 1);
            while (first > start)
            {
                unsigned char byte = tkui_code_rope_byte(d->state.root, first - 1);
                if (byte != ' ' && byte != '\t')
                {
                    break;
                }
                --first;
            }
            while (last < end)
            {
                unsigned char byte = tkui_code_rope_byte(d->state.root, last);
                if (byte != ' ' && byte != '\t')
                {
                    break;
                }
                ++last;
            }
            /* An empty intermediate string unites adjacent joins into one substitution. */
            if (used && first <= edits[used - 1].last)
            {
                edits[used - 1].last = last;
            }
            else
            {
                edits[used].first = first;
                edits[used++].last = last;
            }
        }
    }
    for (i = 0; i < used; ++i)
    {
        code_edit *edit = &edits[i];
        unsigned char left =
            edit->first ? tkui_code_rope_byte(d->state.root, edit->first - 1) : '\n';
        unsigned char right =
            edit->last < length ? tkui_code_rope_byte(d->state.root, edit->last) : '\n';
        edit->text = " ";
        edit->length = left != '\r' && left != '\n' && right != '\r' && right != '\n';
    }
    status = transact(d, edits, used, 0, 1);
    tkui_free(edits);
    tkui_free(ranges);
    return status;
}

/**
 * @brief Replaces the selections with unique carts at the end of the affected logical rows.
 * @param d Borrowing UI thread document with normalized allocations, not NULL.
 * @return OK or MEMORY; text and history are saved, canceling does not change the selection.
 */
static tkui_status cursors_at_line_ends(tkui_code_document *d)
{
    size_t i, line, count = 0, used = 0, previous = SIZE_MAX;
    tkui_code_selection *selections;
    /* Two passes allow memory to be allocated only to unique range rows. */
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection selection = d->state.selections[i];
        size_t first = tkui_code_document_line_at(d, lower(selection));
        size_t last = tkui_code_document_line_at(d, upper(selection));
        if (lower(selection) < upper(selection) &&
            upper(selection) == tkui_code_document_line_start(d, last))
        {
            --last;
        }
        if (previous != SIZE_MAX && first <= previous)
        {
            first = previous + 1;
        }
        if (first <= last)
        {
            count += last - first + 1;
            previous = last;
        }
    }
    selections = array(count, sizeof(*selections));
    if (!selections)
    {
        return TKUI_ERROR_MEMORY;
    }
    previous = SIZE_MAX;
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection selection = d->state.selections[i];
        size_t first = tkui_code_document_line_at(d, lower(selection));
        size_t last = tkui_code_document_line_at(d, upper(selection));
        if (lower(selection) < upper(selection) &&
            upper(selection) == tkui_code_document_line_start(d, last))
        {
            --last;
        }
        if (previous != SIZE_MAX && first <= previous)
        {
            first = previous + 1;
        }
        for (line = first; line <= last; ++line)
        {
            size_t end = tkui_code_document_line_end(d, line);
            selections[used].anchor = end;
            selections[used++].caret = end;
            previous = line;
        }
    }
    assign_selections(d, selections, used);
    return TKUI_OK;
}

/**
 * @brief Adds a cart after the last cart, keeping the column when repeating the command.
 * @param d A borrowed UI thread document with a non-empty, non-NULL allocation array.
 * @param below A non-zero value selects a row below, a zero one row above.
 * @return OK or MEMORY; if failed, text, selections, column and history are saved.
 */
static tkui_status add_vertical_cursor(tkui_code_document *d, int below)
{
    size_t i, seed = d->state.selections[0].caret, line, column, target;
    tkui_code_selection *selections;
    for (i = 1; i < d->state.count; ++i)
    {
        size_t caret = d->state.selections[i].caret;
        if ((below && caret > seed) || (!below && caret < seed))
        {
            seed = caret;
        }
    }
    line = tkui_code_document_line_at(d, seed);
    if ((!below && !line) || (below && line + 1 == tkui_code_document_line_count(d)))
    {
        return TKUI_OK;
    }
    column = d->cursor_selection == d->selection_revision && d->cursor_revision == d->revision &&
                     d->cursor_width == d->width
                 ? d->cursor_column
                 : tkui_code_document_visual_column(d, seed);
    target = tkui_code_document_visual_offset(d, below ? line + 1 : line - 1, column);
    /* An already covered item does not require memory and does not change the revision of allocations. */
    for (i = 0; i < d->state.count; ++i)
    {
        if (target >= lower(d->state.selections[i]) && target <= upper(d->state.selections[i]))
        {
            return TKUI_OK;
        }
    }
    if (d->state.count == SIZE_MAX)
    {
        return TKUI_ERROR_MEMORY;
    }
    selections = array(d->state.count + 1, sizeof(*selections));
    if (!selections)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(selections, d->state.selections, d->state.count * sizeof(*selections));
    selections[d->state.count].anchor = target;
    selections[d->state.count].caret = target;
    assign_selections(d, selections, d->state.count + 1);
    d->cursor_column = column;
    d->cursor_selection = d->selection_revision;
    d->cursor_revision = d->revision;
    d->cursor_width = d->width;
    /* The general tooltip displays and scrolls the specific added cart. */
    d->occurrence_target = target;
    d->occurrence_selection = d->selection_revision;
    return TKUI_OK;
}

/** @brief A continuous block of logical strings and its associated source allocations. */
typedef struct code_line_block
{
    size_t first, last;
    size_t selection_first, selection_count;
} code_line_block;

/**
 * @brief Collects continuous blocks of selected rows without repetitions and common neighbors when shifted.
 * @param d Borrowing document with normalized highlights, not NULL.
 * @param blocks Required output capacity state.count elements, without transfer of ownership.
 * @return Number of blocks; the row at the excluded right border is not included.
 */
static size_t collect_line_blocks(const tkui_code_document *d, code_line_block *blocks)
{
    size_t i, used = 0;
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection selection = d->state.selections[i];
        size_t first = tkui_code_document_line_at(d, lower(selection));
        size_t last = tkui_code_document_line_at(d, upper(selection));
        if (lower(selection) < upper(selection) &&
            upper(selection) == tkui_code_document_line_start(d, last))
        {
            --last;
        }
        if (used && first <= blocks[used - 1].last + 1)
        {
            if (last > blocks[used - 1].last)
            {
                blocks[used - 1].last = last;
            }
            ++blocks[used - 1].selection_count;
        }
        else
        {
            code_line_block *block = &blocks[used++];
            block->first = first;
            block->last = last;
            block->selection_first = i;
            block->selection_count = 1;
        }
    }
    return used;
}

/**
 * @brief Prepares the copy or exchange of the block with the neighboring row in the source coordinates.
 * @param d A non-null, borrowed document on its UI thread.
 * @param block A borrowed non-empty block of logical strings, not NULL.
 * @param copy A non-zero value duplicates rows, a zero value moves rows.
 * @param down A non-zero value acts downward, a zero value acts upward.
 * @param edit Required reset output; owned is released via edits_clear.
 * @param destination The mandatory output of the beginning of the selected copy/block within the replacement in bytes.
 * @param limit Required output of the maximum selection offset within the selected block.
 * @return OK or MEMORY; at the edge of the document, moving returns an empty substitution.
 */
static tkui_status prepare_line_reorder(const tkui_code_document *d,
                                        const code_line_block *block,
                                        int copy,
                                        int down,
                                        code_edit *edit,
                                        size_t *destination,
                                        size_t *limit)
{
    size_t lines = tkui_code_document_line_count(d);
    size_t start = tkui_code_document_line_start(d, block->first);
    size_t end = tkui_code_document_line_start(d, block->last + 1);
    size_t length = end - start;
    size_t last_end = tkui_code_document_line_end(d, block->last);
    size_t eol;
    *destination = 0;
    *limit = length;
    edit->first = edit->last = start;
    edit->text = "";
    if (copy)
    {
        size_t extra = 0;
        if (block->last + 1 == lines)
        {
            size_t previous = block->last ? block->last - 1 : 0;
            size_t previous_end = tkui_code_document_line_end(d, previous);
            extra = tkui_code_rope_byte(d->state.root, previous_end) == '\r' ? 2 : 1;
        }
        if (length > SIZE_MAX - extra)
        {
            return TKUI_ERROR_MEMORY;
        }
        edit->length = length + extra;
        edit->first = edit->last = down ? end : start;
        edit->owned = tkui_alloc(edit->length);
        if (!edit->owned)
        {
            return TKUI_ERROR_MEMORY;
        }
        *destination = down ? extra : 0;
        tkui_code_document_read(d, start, edit->owned + *destination, length);
        if (extra)
        {
            memcpy(edit->owned + (down ? 0 : length), extra == 2 ? "\r\n" : "\n", extra);
        }
    }
    else
    {
        size_t neighbor_start, neighbor_end, neighbor_length;
        if ((!down && !block->first) || (down && block->last + 1 == lines))
        {
            return TKUI_OK;
        }
        neighbor_start = down ? end : tkui_code_document_line_start(d, block->first - 1);
        neighbor_end = down ? tkui_code_document_line_start(d, block->last + 2) : start;
        neighbor_length = neighbor_end - neighbor_start;
        edit->first = down ? start : neighbor_start;
        edit->last = down ? neighbor_end : end;
        edit->length = edit->last - edit->first;
        edit->owned = tkui_alloc(edit->length);
        if (!edit->owned)
        {
            return TKUI_ERROR_MEMORY;
        }
        if (!down)
        {
            tkui_code_document_read(d, start, edit->owned, length);
            if (block->last + 1 == lines)
            {
                /* The last line gets the former neighbor separator; EOF remains without EOL. */
                eol = start - tkui_code_document_line_end(d, block->first - 1);
                tkui_code_document_read(d, start - eol, edit->owned + length, eol);
                tkui_code_document_read(
                    d, neighbor_start, edit->owned + length + eol, neighbor_length - eol);
            }
            else
            {
                tkui_code_document_read(d, neighbor_start, edit->owned + length, neighbor_length);
            }
        }
        else
        {
            tkui_code_document_read(d, neighbor_start, edit->owned, neighbor_length);
            *destination = neighbor_length;
            if (block->last + 2 == lines)
            {
                /* When exchanged with EOF, the block separator is placed after the former last line. */
                eol = end - last_end;
                tkui_code_document_read(d, last_end, edit->owned + neighbor_length, eol);
                *destination += eol;
                *limit -= eol;
            }
            tkui_code_document_read(d, start, edit->owned + *destination, *limit);
        }
    }
    edit->text = edit->owned;
    return TKUI_OK;
}

/**
 * @brief Copy or move non-intersecting blocks and transfer all their selections atomically.
 * @param d A non-null, borrowed document on its UI thread.
 * @param copy A non-zero value copies strings instead of moving them.
 * @param down A non-zero value acts downward, a zero value acts upward.
 * @return OK or MEMORY; reject saves text, selections, history, and both revisions.
 */
static tkui_status reorder_lines(tkui_code_document *d, int copy, int down)
{
    size_t i, j, count, old_end = 0, new_end = 0;
    int changed_text = 0;
    code_line_block *blocks = array(d->state.count, sizeof(*blocks));
    code_edit *edits = array(d->state.count, sizeof(*edits));
    tkui_code_selection *selections = array(d->state.count, sizeof(*selections));
    tkui_status status = TKUI_ERROR_MEMORY;
    if (!blocks || !edits || !selections)
    {
        tkui_free(blocks);
        tkui_free(edits);
        tkui_free(selections);
        return status;
    }
    count = collect_line_blocks(d, blocks);
    for (i = 0; i < count; ++i)
    {
        const code_line_block *block = &blocks[i];
        code_edit *edit = &edits[i];
        size_t destination, limit, output_start;
        size_t source_start = tkui_code_document_line_start(d, block->first);
        status = prepare_line_reorder(d, block, copy, down, edit, &destination, &limit);
        if (status != TKUI_OK)
        {
            break;
        }
        output_start = new_end + (edit->first - old_end);
        for (j = block->selection_first; j < block->selection_first + block->selection_count; ++j)
        {
            tkui_code_selection selection = d->state.selections[j];
            size_t anchor = selection.anchor - source_start;
            size_t caret = selection.caret - source_start;
            selections[j].anchor = output_start + destination + (anchor < limit ? anchor : limit);
            selections[j].caret = output_start + destination + (caret < limit ? caret : limit);
        }
        old_end = edit->last;
        new_end = output_start + edit->length;
        changed_text = changed_text || edit->first != edit->last || edit->length;
    }
    if (status == TKUI_OK && changed_text)
    {
        status = transact_selected(d, edits, count, 0, 0, selections);
    }
    edits_clear(edits, count);
    tkui_free(blocks);
    tkui_free(selections);
    return status;
}

/**
 * @brief Prepares to paste a copy of the specified range immediately after it.
 * @param d Borrowing source document, not NULL.
 * @param edit Required reset output; owned is released via edits_clear.
 * @param first The beginning of the copying text in bytes, no more than last.
 * @param last End of the text to be copied and insertion point in bytes.
 * @param eol The width of the LF/CRLF prefix in bytes; zero when copying the selection.
 * @param available The number of bytes to the upper limit of the document size.
 * @return OK or MEMORY when overloaded or unable to allocate memory.
 */
static tkui_status prepare_duplicate(const tkui_code_document *d,
                                     code_edit *edit,
                                     size_t first,
                                     size_t last,
                                     size_t eol,
                                     size_t available)
{
    size_t length = last - first;
    if (length >= available || eol >= available - length)
    {
        return TKUI_ERROR_MEMORY;
    }
    edit->first = edit->last = last;
    edit->length = length + eol;
    edit->owned = tkui_alloc(edit->length);
    if (!edit->owned)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (eol)
    {
        memcpy(edit->owned, eol == 2 ? "\r\n" : "\n", eol);
    }
    tkui_code_document_read(d, first, edit->owned + eol, length);
    edit->text = edit->owned;
    return TKUI_OK;
}

/**
 * @brief Duplicates selections and empty cart rows in a single transaction.
 * @param d Borrowing UI thread document with normalized allocations, not NULL.
 * @return OK or MEMORY; on failure, text, selections, history, and revisions are saved.
 */
static tkui_status duplicate_selection(tkui_code_document *d)
{
    size_t count = d->state.count, total = tkui_code_document_length(d);
    size_t i, used = 0, added = 0, pending = count, line = 0, line_end = 0;
    code_edit *edits = array(count, sizeof(*edits));
    tkui_code_selection *selections = array(count, sizeof(*selections));
    tkui_status status = TKUI_ERROR_MEMORY;
    if (!edits || !selections)
    {
        tkui_free(edits);
        tkui_free(selections);
        return status;
    }
    for (i = 0; i <= count; ++i)
    {
        tkui_code_selection source =
            i < count ? d->state.selections[i] : (tkui_code_selection){ 0 };
        size_t first = lower(source), last = upper(source);
        /* The copies of the selections up to the end of the line are inserted before the common copy of the line for the carts. */
        if (pending < count && (i == count || last > line_end))
        {
            size_t j, start = tkui_code_document_line_start(d, line);
            size_t eol = local_eol_length(d, line, line_end);
            status =
                prepare_duplicate(d, &edits[used], start, line_end, eol, SIZE_MAX - total - added);
            if (status != TKUI_OK)
            {
                break;
            }
            for (j = pending; j < i; ++j)
            {
                tkui_code_selection old = d->state.selections[j];
                if (old.anchor == old.caret)
                {
                    size_t position = line_end + added + eol + (old.caret - start);
                    selections[j].anchor = selections[j].caret = position;
                }
            }
            added += edits[used].length;
            ++used;
            pending = count;
        }
        if (i == count)
        {
            status = transact_selected(d, edits, used, 0, 0, selections);
            break;
        }
        if (first == last)
        {
            if (pending == count)
            {
                pending = i;
                line = tkui_code_document_line_at(d, first);
                line_end = tkui_code_document_line_end(d, line);
            }
            continue;
        }
        status = prepare_duplicate(d, &edits[used], first, last, 0, SIZE_MAX - total - added);
        if (status != TKUI_OK)
        {
            break;
        }
        /* Transfer both borders to the copy, keeping the original direction. */
        added += edits[used].length;
        ++used;
        selections[i].anchor = source.anchor + added;
        selections[i].caret = source.caret + added;
    }
    edits_clear(edits, used);
    tkui_free(selections);
    return status;
}

/**
 * @brief Finds the beginning of tail ASCII spaces and TAB without taking the line separator.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The number of the existing string from zero.
 * @param end Required output of the end of the content in UTF-8 bytes, before LF/CRLF or EOF.
 * @return Shift of the first tail space/TAB; equals end if no tail.
 */
static size_t trailing_whitespace_start(const tkui_code_document *d, size_t line, size_t *end)
{
    size_t start = tkui_code_document_line_start(d, line);
    size_t first;
    *end = tkui_code_document_line_end(d, line);
    first = *end;
    while (first > start)
    {
        unsigned char byte = tkui_code_rope_byte(d->state.root, first - 1);
        if (byte != ' ' && byte != '\t')
        {
            break;
        }
        --first;
    }
    return first;
}

/**
 * @brief Describes the canonical line indentation without memory allocation.
 * @param d Borrowing UI thread document, not NULL; Tab width from 1 to 32.
 * @param line Number of existing row from zero.
 * @param tabs A non-zero value selects TAB with the remaining spaces instead of just spaces.
 * @param edit Mandatory zeroed out borders and lengths; caret gets a TAB number, select marks
 *     text difference. Memory is not passed.
 * @return OK or MEMORY when the size is exceeded; the document is not changed.
 */
static tkui_status indentation_edit(const tkui_code_document *d,
                                    size_t line,
                                    int tabs,
                                    code_edit *edit)
{
    size_t pos, column = 0, tab_count;
    size_t end = tkui_code_document_line_end(d, line);
    edit->first = tkui_code_document_line_start(d, line);
    edit->last = edit->first;
    while (edit->last < end)
    {
        unsigned char byte = tkui_code_rope_byte(d->state.root, edit->last);
        if (byte != ' ' && byte != '\t')
        {
            break;
        }
        ++edit->last;
    }
    /* The space with the combining mark belongs to the content: the graphem cannot be cut. */
    edit->last =
        tkui_code_rope_select(d->state.root,
                              tkui_code_rope_rank(d->state.root, edit->last, CODE_GRAPHEMES),
                              CODE_GRAPHEMES);
    for (pos = edit->first; pos < edit->last; ++pos)
    {
        size_t step =
            tkui_code_rope_byte(d->state.root, pos) == '\t' ? d->width - column % d->width : 1;
        if (column > SIZE_MAX - step)
        {
            return TKUI_ERROR_MEMORY;
        }
        column += step;
    }
    tab_count = tabs ? column / d->width : 0;
    edit->length = tabs ? tab_count + column % d->width : column;
    edit->caret = tab_count;
    edit->select = edit->length != edit->last - edit->first;
    for (pos = 0; !edit->select && pos < edit->length; ++pos)
    {
        unsigned char expected = pos < tab_count ? '\t' : ' ';
        edit->select = tkui_code_rope_byte(d->state.root, edit->first + pos) != expected;
    }
    return TKUI_OK;
}

/**
 * @brief Moves increasing positions through indents while preserving the screen column.
 * @param cursor Borrowing bypass of sorted substitutions, not NULL; changing.
 * @param d Borrowing source document, not NULL.
 * @param offset The initial offset in bytes; not less than the previous one for this workaround.
 * @return New offset; position inside the new TAB is rounded to its left edge.
 */
static size_t indentation_position(code_edit_cursor *cursor,
                                   const tkui_code_document *d,
                                   size_t offset)
{
    while (cursor->remaining && offset > cursor->next->last)
    {
        const code_edit *edit = cursor->next;
        cursor->new_end += edit->first - cursor->old_end + edit->length;
        cursor->old_end = edit->last;
        ++cursor->next;
        --cursor->remaining;
    }
    if (cursor->remaining && offset >= cursor->next->first)
    {
        const code_edit *edit = cursor->next;
        size_t column = tkui_code_document_visual_column(d, offset);
        size_t tab_columns = edit->caret * d->width;
        size_t relative =
            column < tab_columns ? column / d->width : edit->caret + column - tab_columns;
        return cursor->new_end + edit->first - cursor->old_end + relative;
    }
    return cursor->new_end + offset - cursor->old_end;
}

/**
 * @brief Converts the indentation of the entire document in one atomic transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param tabs A non-zero value selects TAB; zero selects spaces.
 * @return OK or MEMORY without changing state on failure; input policies are retained.
 */
static tkui_status convert_indentation(tkui_code_document *d, int tabs)
{
    size_t line, i, count = 0, used = 0, lines = tkui_code_document_line_count(d);
    code_edit *edits;
    tkui_code_selection *selections;
    tkui_status status;
    code_edit_cursor anchors, carets;
    for (line = 0; line < lines; ++line)
    {
        code_edit edit = { 0 };
        status = indentation_edit(d, line, tabs, &edit);
        if (status != TKUI_OK)
        {
            return status;
        }
        count += edit.select != 0;
    }
    /* Redoing the command does not allocate memory, does not change revisions, and saves the redo. */
    if (!count)
    {
        return TKUI_OK;
    }
    edits = array(count, sizeof(*edits));
    selections = array(d->state.count, sizeof(*selections));
    if (!edits || !selections)
    {
        tkui_free(edits);
        tkui_free(selections);
        return TKUI_ERROR_MEMORY;
    }
    for (line = 0; line < lines; ++line)
    {
        code_edit edit = { 0 };
        status = indentation_edit(d, line, tabs, &edit);
        if (status != TKUI_OK)
        {
            break;
        }
        if (!edit.select)
        {
            continue;
        }
        if (edit.length == SIZE_MAX)
        {
            status = TKUI_ERROR_MEMORY;
            break;
        }
        edit.owned = tkui_alloc(edit.length + 1);
        if (!edit.owned)
        {
            status = TKUI_ERROR_MEMORY;
            break;
        }
        memset(edit.owned, '\t', edit.caret);
        memset(edit.owned + edit.caret, ' ', edit.length - edit.caret);
        edit.owned[edit.length] = 0;
        edit.text = edit.owned;
        edits[used++] = edit;
    }
    if (status == TKUI_OK)
    {
        anchors.next = edits;
        anchors.remaining = used;
        anchors.old_end = 0;
        anchors.new_end = 0;
        carets = anchors;
        for (i = 0; i < d->state.count; ++i)
        {
            selections[i].anchor = indentation_position(&anchors, d, d->state.selections[i].anchor);
            selections[i].caret = indentation_position(&carets, d, d->state.selections[i].caret);
        }
        status = transact_selected(d, edits, used, 0, 0, selections);
    }
    edits_clear(edits, used);
    tkui_free(selections);
    return status;
}

/**
 * @brief Removes the tail spaces of all lines with the selections moved in one atomic edit.
 * @param d A non-null, borrowed document on its UI thread.
 * @return OK or MEMORY; if failed, save text, selections, history, and both revisions.
 */
static tkui_status trim_trailing_whitespace(tkui_code_document *d)
{
    size_t line, count = 0, used = 0, lines = tkui_code_document_line_count(d);
    code_edit *edits;
    tkui_status status;
    /* A clean document does not require memory and does not destroy an existing redo branch. */
    for (line = 0; line < lines; ++line)
    {
        size_t end;
        size_t first = trailing_whitespace_start(d, line, &end);
        if (first < end)
        {
            ++count;
        }
    }
    if (!count)
    {
        return TKUI_OK;
    }
    edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (line = 0; line < lines; ++line)
    {
        size_t end;
        size_t first = trailing_whitespace_start(d, line, &end);
        if (first < end)
        {
            edits[used].first = first;
            edits[used].last = end;
            edits[used++].text = "";
        }
    }
    status = transact(d, edits, used, 0, 1);
    tkui_free(edits);
    return status;
}

/**
 * @brief Ends a non-empty document by wrapping a line, preserving the highlight positions.
 * @param d Borrowed UI thread modifiable document, not NULL.
 * @return OK or MEMORY; a completed or empty document is not changed.
 */
static tkui_status insert_final_newline(tkui_code_document *d)
{
    const size_t length = tkui_code_document_length(d);
    const size_t line = tkui_code_document_line_count(d) - 1;
    code_edit edit = { 0 };
    unsigned last;
    int crlf;
    if (!length)
    {
        return TKUI_OK;
    }
    last = tkui_code_rope_byte(d->state.root, length - 1);
    if (last == '\n')
    {
        return TKUI_OK;
    }
    /* After the single CR, add the full CRLF, keeping the byte of text. */
    crlf = last == '\r' ||
           (line &&
            tkui_code_document_line_start(d, line) - tkui_code_document_line_end(d, line - 1) == 2);
    edit.first = length;
    edit.last = length;
    edit.length = crlf ? 2 : 1;
    edit.text = crlf ? "\r\n" : "\n";
    return transact_selected(d, &edit, 1, 0, 0, d->state.selections);
}

/**
 * @brief Removes empty rows after an EOL that ends in a single transaction.
 * @param d Borrowed UI thread modifiable document, not NULL.
 * @return OK or MEMORY; the document from the single line translations becomes empty.
 */
static tkui_status trim_final_newlines(tkui_code_document *d)
{
    size_t line = tkui_code_document_line_count(d) - 1;
    size_t start = tkui_code_document_line_start(d, line);
    code_edit edit = { 0 };
    edit.last = tkui_code_document_length(d);
    edit.first = edit.last;
    edit.text = "";
    /* The beginning of the first empty line preserves the separator before it and all its contents. */
    while (start == tkui_code_document_line_end(d, line))
    {
        edit.first = start;
        if (!line)
        {
            break;
        }
        --line;
        start = tkui_code_document_line_start(d, line);
    }
    if (edit.first == edit.last)
    {
        return TKUI_OK;
    }
    return transact(d, &edit, 1, 0, 1);
}

/**
 * @brief Moves the grapheme boundary through string translation substitutions, preserving the end of the line.
 * @param cursor Borrowed substitution bypass, not NULL; items are listed in ascending order.
 * @param offset The initial byte offset at the grapheme boundary, outside the middle of the CRLF.
 * @return Shift of the same logical position after LF/CRLF conversion.
 */
static size_t eol_position(code_edit_cursor *cursor, size_t offset)
{
    while (cursor->remaining && offset >= cursor->next->last)
    {
        const code_edit *edit = cursor->next;
        cursor->new_end += edit->first - cursor->old_end + edit->length;
        cursor->old_end = edit->last;
        ++cursor->next;
        --cursor->remaining;
    }
    /* The beginning of the EOL remains the end of the contents of the line, and does not move to the next line. */
    return cursor->new_end + offset - cursor->old_end;
}

/**
 * @brief Converts existing LF/CRLF to one format atomically, preserving selections.
 * @param d Borrowed UI thread document, not NULL; ownership is retained.
 * @param crlf A non-zero value selects CRLF, zero selects LF.
 * @return OK or MEMORY; on failure, text, selections, history, and revisions are saved.
 */
static tkui_status convert_eol(tkui_code_document *d, int crlf)
{
    size_t line, i, count = 0, used = 0;
    size_t lines = tkui_code_document_line_count(d);
    size_t length = crlf ? 2 : 1;
    code_edit *edits;
    tkui_code_selection *selections;
    code_edit_cursor anchors, carets;
    tkui_status status;
    for (line = 0; line + 1 < lines; ++line)
    {
        size_t first = tkui_code_document_line_end(d, line);
        size_t last = tkui_code_document_line_start(d, line + 1);
        count += last - first != length;
    }
    if (!count)
    {
        return TKUI_OK;
    }
    edits = array(count, sizeof(*edits));
    selections = array(d->state.count, sizeof(*selections));
    if (!edits || !selections)
    {
        tkui_free(edits);
        tkui_free(selections);
        return TKUI_ERROR_MEMORY;
    }
    for (line = 0; line + 1 < lines; ++line)
    {
        size_t first = tkui_code_document_line_end(d, line);
        size_t last = tkui_code_document_line_start(d, line + 1);
        if (last - first != length)
        {
            edits[used].first = first;
            edits[used].last = last;
            edits[used].length = length;
            edits[used++].text = crlf ? "\r\n" : "\n";
        }
    }
    anchors.next = edits;
    anchors.remaining = used;
    anchors.old_end = 0;
    anchors.new_end = 0;
    carets = anchors;
    for (i = 0; i < d->state.count; ++i)
    {
        selections[i].anchor = eol_position(&anchors, d->state.selections[i].anchor);
        selections[i].caret = eol_position(&carets, d->state.selections[i].caret);
    }
    status = transact_selected(d, edits, used, 0, 0, selections);
    tkui_free(edits);
    tkui_free(selections);
    return status;
}

/** @brief The borrowed contents of the string without translation and the terminating NUL. */
typedef struct code_sort_line
{
    const char *text;
    size_t length;
    size_t index;
    int duplicate;
} code_sort_line;

/**
 * @brief Compares valid UTF-8 strings by code points with case sensitivity.
 * @param left Borrowed code_sort_line, not NULL.
 * @param right Borrowed code_sort_line, not NULL.
 * @return A negative number, zero, or positive number for the row order.
 */
static int compare_sort_lines(const void *left, const void *right)
{
    const code_sort_line *a = left;
    const code_sort_line *b = right;
    size_t length = a->length < b->length ? a->length : b->length;
    int result = memcmp(a->text, b->text, length);
    return result ? result : (a->length > b->length) - (a->length < b->length);
}

/**
 * @brief Compares the initial positions of the rows to preserve the order of the first entries.
 * @param left Borrowed code_sort_line, not NULL.
 * @param right Borrowed code_sort_line, not NULL.
 * @return A negative, zero, or positive number for the order of positions.
 */
static int compare_line_positions(const void *left, const void *right)
{
    const code_sort_line *a = left;
    const code_sort_line *b = right;
    return (a->index > b->index) - (a->index < b->index);
}

/**
 * @brief Marks the repetitions for O(n log n), leaving the first original occurrence of each row.
 * @param lines Borrowed string array, not NULL; reset at search time.
 * @param count A positive number of rows.
 * @return Returns nothing; restores the original order and marks the repetitions.
 */
static void mark_duplicate_lines(code_sort_line *lines, size_t count)
{
    size_t i, first = 0;
    qsort(lines, count, sizeof(*lines), compare_sort_lines);
    for (i = 1; i < count; ++i)
    {
        if (compare_sort_lines(&lines[first], &lines[i]))
        {
            first = i;
        }
        else if (lines[i].index < lines[first].index)
        {
            lines[first].duplicate = 1;
            first = i;
        }
        else
        {
            lines[i].duplicate = 1;
        }
    }
    qsort(lines, count, sizeof(*lines), compare_line_positions);
}

/**
 * @brief Prepares the repositioning or removal of duplicates, preserving the separators of the remaining lines.
 * @param d A non-null, borrowed document on its UI thread.
 * @param block The borrowed block is at least two rows long, not NULL.
 * @param command Sort, Flip or DELETE_DUPLICATE_LINES.
 * @param edit Mandatory null substitution; owned is passed to the calling code.
 * @return OK or MEMORY; block unchanged leaves an empty substitution.
 */
static tkui_status prepare_line_transform(const tkui_code_document *d,
                                          const code_line_block *block,
                                          tkui_code_command command,
                                          code_edit *edit)
{
    size_t first = tkui_code_document_line_start(d, block->first);
    size_t last = tkui_code_document_line_end(d, block->last);
    size_t count = block->last - block->first + 1;
    size_t i, output = 0, previous = 0, kept = 0;
    code_sort_line *lines = array(count, sizeof(*lines));
    char *source = tkui_alloc(last - first);
    char *result = tkui_alloc(last - first);
    if (!lines || !source || !result)
    {
        tkui_free(lines);
        tkui_free(source);
        tkui_free(result);
        return TKUI_ERROR_MEMORY;
    }
    tkui_code_document_read(d, first, source, last - first);
    for (i = 0; i < count; ++i)
    {
        size_t start = tkui_code_document_line_start(d, block->first + i);
        lines[i].text = source + start - first;
        lines[i].length = tkui_code_document_line_end(d, block->first + i) - start;
        lines[i].index = i;
    }
    if (command == TKUI_CODE_DELETE_DUPLICATE_LINES)
    {
        mark_duplicate_lines(lines, count);
    }
    else if (command != TKUI_CODE_REVERSE_LINES)
    {
        qsort(lines, count, sizeof(*lines), compare_sort_lines);
    }
    for (i = 0; i < count; ++i)
    {
        const code_sort_line *line =
            &lines[command == TKUI_CODE_SORT_LINES_DESCENDING || command == TKUI_CODE_REVERSE_LINES
                       ? count - i - 1
                       : i];
        if (line->duplicate)
        {
            continue;
        }
        if (kept)
        {
            size_t end = tkui_code_document_line_end(d, block->first + previous);
            size_t next = tkui_code_document_line_start(d, block->first + previous + 1);
            /* When removing repetitions, the separator is taken from the previous saved line. */
            memcpy(result + output, source + end - first, next - end);
            output += next - end;
        }
        memcpy(result + output, line->text, line->length);
        output += line->length;
        previous = i;
        ++kept;
    }
    if (output != last - first || memcmp(source, result, output))
    {
        edit->first = first;
        edit->last = last;
        edit->length = output;
        edit->text = edit->owned = result;
        result = NULL;
    }
    tkui_free(result);
    tkui_free(source);
    tkui_free(lines);
    return TKUI_OK;
}

/**
 * @brief Transforms the selection strings atomically and extracts the modified blocks entirely.
 * @param d A non-null, borrowed document on its UI thread.
 * @param command Sort, Flip or DELETE_DUPLICATE_LINES.
 * @return OK or MEMORY; reject saves text, selections, history, and both revisions.
 */
static tkui_status transform_selected_lines(tkui_code_document *d, tkui_code_command command)
{
    size_t i, count = 0, used = 0, capacity = d->state.count, selection_cursor = 0;
    size_t removed = 0;
    code_line_block *blocks = array(d->state.count, sizeof(*blocks));
    code_edit *edits = array(d->state.count, sizeof(*edits));
    tkui_code_selection *selections = array(d->state.count, sizeof(*selections));
    tkui_status status = TKUI_ERROR_MEMORY;
    if (!blocks || !edits || !selections)
    {
        goto finished;
    }
    memcpy(selections, d->state.selections, d->state.count * sizeof(*selections));
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection selection = selections[i];
        size_t first = tkui_code_document_line_at(d, lower(selection));
        size_t last = tkui_code_document_line_at(d, upper(selection));
        if (first < last && upper(selection) == tkui_code_document_line_start(d, last))
        {
            --last;
        }
        if (first >= last)
        {
            continue;
        }
        /* Common rows are sorted once; adjacent independent blocks are not merged. */
        if (count && first <= blocks[count - 1].last)
        {
            if (last > blocks[count - 1].last)
            {
                blocks[count - 1].last = last;
            }
        }
        else
        {
            blocks[count].first = first;
            blocks[count++].last = last;
        }
    }
    status = TKUI_OK;
    for (i = 0; i < count; ++i)
    {
        code_edit *edit = &edits[used];
        status = prepare_line_transform(d, &blocks[i], command, edit);
        if (status != TKUI_OK)
        {
            goto finished;
        }
        if (!edit->owned)
        {
            continue;
        }
        ++used;
        /* One-pass transfer does not give quadratic work with multiple blocks. */
        while (selection_cursor < capacity &&
               upper(d->state.selections[selection_cursor]) <= edit->first)
        {
            selections[selection_cursor].anchor -= removed;
            selections[selection_cursor].caret -= removed;
            ++selection_cursor;
        }
        while (selection_cursor < capacity &&
               lower(d->state.selections[selection_cursor]) < edit->last)
        {
            tkui_code_selection original = d->state.selections[selection_cursor];
            size_t first = edit->first - removed;
            size_t last = first + edit->length;
            selections[selection_cursor].anchor = original.anchor > original.caret ? last : first;
            selections[selection_cursor].caret = original.anchor > original.caret ? first : last;
            ++selection_cursor;
        }
        removed += edit->last - edit->first - edit->length;
    }
    if (used)
    {
        /* The carts to the right of the last block also move to the new coordinates. */
        while (selection_cursor < capacity)
        {
            selections[selection_cursor].anchor -= removed;
            selections[selection_cursor].caret -= removed;
            ++selection_cursor;
        }
        status = transact_selected(d, edits, used, 0, 0, selections);
    }
finished:
    tkui_free(blocks);
    tkui_free(selections);
    if (edits)
    {
        edits_clear(edits, capacity);
    }
    return status;
}

/**
 * @brief Finds the position of the next tab stop, taking into account the tabs already entered.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Number of spaces in the 1..width range.
 */
static size_t tab_spaces(const tkui_code_document *d, size_t offset)
{
    size_t start = tkui_code_document_line_start(d, tkui_code_document_line_at(d, offset));
    size_t tab = tkui_code_rope_rank(d->state.root, offset, CODE_TABS);
    size_t after = tkui_code_rope_select(d->state.root, tab, CODE_TABS);
    size_t count;
    /* The last tab drop the remaining visible column by the width module. */
    if (after > start)
    {
        start = after;
    }
    count = tkui_code_rope_rank(d->state.root, offset, CODE_GRAPHEMES) -
            tkui_code_rope_rank(d->state.root, start, CODE_GRAPHEMES);
    return d->width - count % d->width;
}

/**
 * @brief Prepares the deletion of a word, part of a line or entire lines of a selection.
 * @param d Borrowed UI thread document, not NULL; state does not change.
 * @param selection Allowed directional separation on the boundaries of the graph.
 * @param command DELETE_WORD_*, DELETE_WORD_PART_*, DELETE_TO_LINE_* or DELETE_LINES.
 * @param edit Required null replacement output; text borrowed from static string.
 * @return OK or MEMORY when calculating word boundaries; the source document is saved.
 */
static tkui_status prepare_delete(tkui_code_document *d,
                                  tkui_code_selection selection,
                                  tkui_code_command command,
                                  code_edit *edit)
{
    edit->first = lower(selection);
    edit->last = upper(selection);
    edit->text = "";
    if (command == TKUI_CODE_DELETE_LINES)
    {
        size_t first_line = tkui_code_document_line_at(d, edit->first);
        size_t last_line = tkui_code_document_line_at(d, edit->last);
        if (edit->first < edit->last && edit->last == tkui_code_document_line_start(d, last_line))
        {
            --last_line;
        }
        edit->first = tkui_code_document_line_start(d, first_line);
        if (last_line + 1 < tkui_code_document_line_count(d))
        {
            edit->last = tkui_code_document_line_start(d, last_line + 1);
        }
        else
        {
            edit->last = tkui_code_document_length(d);
            /* The last line without its EOL removes the previous translation entirely. */
            edit->first = tkui_code_document_previous(d, edit->first);
        }
    }
    else if (edit->first == edit->last &&
             (command == TKUI_CODE_DELETE_TO_LINE_START || command == TKUI_CODE_DELETE_TO_LINE_END))
    {
        size_t line = tkui_code_document_line_at(d, selection.caret);
        /* At the border, remove the EOL entirely: CRLF remains a single grapheme. */
        if (command == TKUI_CODE_DELETE_TO_LINE_START)
        {
            edit->first = tkui_code_document_line_start(d, line);
            if (edit->first == edit->last)
            {
                edit->first = tkui_code_document_previous(d, edit->first);
            }
        }
        else
        {
            edit->last = tkui_code_document_line_end(d, line);
            if (edit->first == edit->last)
            {
                edit->last = tkui_code_document_next(d, edit->last);
            }
        }
    }
    else if (edit->first == edit->last)
    {
        int right =
            command == TKUI_CODE_DELETE_WORD_RIGHT || command == TKUI_CODE_DELETE_WORD_PART_RIGHT;
        int parts = command == TKUI_CODE_DELETE_WORD_PART_LEFT ||
                    command == TKUI_CODE_DELETE_WORD_PART_RIGHT;
        size_t target;
        tkui_status status = parts ? move_word_part(d, selection.caret, right, &target)
                                   : move_word(d, selection.caret, right, &target);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (right)
        {
            edit->last = target;
        }
        else
        {
            edit->first = target;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Consolidates the deletions of all carts and publishes one atomic history record.
 * @param d Borrowing UI thread document with normalized allocations, not NULL.
 * @param command DELETE_WORD_*, DELETE_WORD_PART_*, DELETE_TO_LINE_* or DELETE_LINES. The
 *     extend flag is not used when deleting.
 * @return OK or MEMORY; on failure, text, selections, undo/redo, and revisions are saved.
 */
static tkui_status delete_ranges(tkui_code_document *d, tkui_code_command command)
{
    size_t i, used = 0, count = d->state.count;
    int changed_text = 0;
    tkui_status status = TKUI_OK;
    code_edit *edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < count; ++i)
    {
        status = prepare_delete(d, d->state.selections[i], command, &edits[i]);
        if (status != TKUI_OK)
        {
            tkui_free(edits);
            return status;
        }
        changed_text = changed_text || edits[i].first != edits[i].last;
    }
    if (changed_text)
    {
        /* Expanding to the left may put a late cart before an early pick. */
        qsort(edits, count, sizeof(*edits), compare_edits);
        for (i = 0; i < count; ++i)
        {
            code_edit edit = edits[i];
            if (used && edit.first <= edits[used - 1].last)
            {
                if (edit.last > edits[used - 1].last)
                {
                    edits[used - 1].last = edit.last;
                }
            }
            else
            {
                edits[used++] = edit;
            }
        }
        /* Zero deletions keep the carts at the edge of the document next to the active ones. */
        status = transact(d, edits, used, 0, 0);
    }
    tkui_free(edits);
    return status;
}

/**
 * @brief Prepares deletion, line break, or tab operations.
 * @param d A non-null, borrowed document on its UI thread.
 * @param command BACKSPACE, DELETE, NEWLINE or TAB when empty selections.
 * @return OK or MEMORY; in case of error all carts and text are saved.
 */
static tkui_status edit_command(tkui_code_document *d, tkui_code_command command)
{
    size_t i, used = 0, count = d->state.count;
    code_edit *edits = array(count, sizeof(*edits));
    tkui_status status = TKUI_OK;
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < count; ++i)
    {
        code_edit *edit = &edits[used++];
        edit->first = lower(d->state.selections[i]);
        edit->last = upper(d->state.selections[i]);
        edit->text = "";
        if (command == TKUI_CODE_NEWLINE)
        {
            status = newline(d, edit);
        }
        else if (command == TKUI_CODE_TAB)
        {
            edit->text = d->spaces ? indent_spaces : "\t";
            edit->length = d->spaces ? tab_spaces(d, edit->first) : 1;
            edit->caret = edit->length;
        }
        else if (edit->first == edit->last)
        {
            if (command == TKUI_CODE_BACKSPACE)
            {
                edit->first = tkui_code_document_previous(d, edit->first);
                if (d->pairs && edit->last == edit->first + 1)
                {
                    unsigned close = closing(d, tkui_code_rope_byte(d->state.root, edit->first));
                    if (close && tkui_code_rope_byte(d->state.root, edit->last) == close)
                    {
                        edit->last = tkui_code_document_next(d, edit->last);
                    }
                }
            }
            else
            {
                edit->last = tkui_code_document_next(d, edit->last);
            }
        }
        if (status != TKUI_OK)
        {
            break;
        }
        if (!edit->length && used > 1 && edit->first < edits[used - 2].last)
        {
            code_edit *previous = &edits[used - 2];
            if (edit->last > previous->last)
            {
                previous->last = edit->last;
            }
            --used;
        }
    }
    if (status == TKUI_OK)
    {
        status = transact(d, edits, used, 0, 0);
    }
    edits_clear(edits, count);
    return status;
}

/**
 * @brief Counts or enumerates unique lines of carts and selections in document order.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edits Borrowing output of desired length or NULL for counting; gets string boundaries.
 * @return Number of affected rows.
 */
static size_t selected_lines(const tkui_code_document *d, code_edit *edits)
{
    size_t i, count = 0, next_line = 0;
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection sel = d->state.selections[i];
        size_t start = tkui_code_document_line_at(d, lower(sel));
        size_t last = tkui_code_document_line_at(d, upper(sel));
        if (start < last && upper(sel) == tkui_code_document_line_start(d, last))
        {
            --last;
        }
        if (start < next_line)
        {
            start = next_line;
        }
        if (start > last)
        {
            continue;
        }
        next_line = last + 1;
        if (!edits)
        {
            count += next_line - start;
            continue;
        }
        for (; start <= last; ++start)
        {
            code_edit *edit = &edits[count++];
            edit->first = tkui_code_document_line_start(d, start);
            edit->last = tkui_code_document_line_end(d, start);
        }
    }
    return count;
}

/**
 * @brief Compares the constrained separator with the bytes of the document.
 * @param d Borrowed document, not NULL.
 * @param offset The initial position in UTF-8 bytes.
 * @param literal Borrowed length separator, not NULL if length>0.
 * @param length The length of the separator in bytes, not more than 128.
 * @return 1 if exact match, otherwise 0, including after the end of the document.
 */
static int literal_at(const tkui_code_document *d,
                      size_t offset,
                      const char *literal,
                      size_t length)
{
    char buffer[128];
    size_t total = tkui_code_document_length(d);
    if (offset > total || length > total - offset || length > sizeof(buffer))
    {
        return 0;
    }
    if (!length)
    {
        return 1;
    }
    return tkui_code_document_read(d, offset, buffer, length) == length &&
           memcmp(buffer, literal, length) == 0;
}

/**
 * @brief Adds, removes, or switches comment prefixes in a single transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param command COMMENT switch or explicit ADD/REMOVE_LINE_COMMENT command.
 * @return OK, MEMORY or UNSUPPORTED without prefix; on failure the state is retained.
 */
static tkui_status comment(tkui_code_document *d, tkui_code_command command)
{
    size_t i, count = selected_lines(d, NULL);
    code_edit *edits;
    const char *marker = d->editing_rules.line_comment;
    char prefix[130];
    size_t length;
    tkui_status status;
    int remove = command != TKUI_CODE_ADD_LINE_COMMENT;
    if (!marker)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    length = strlen(marker);
    memcpy(prefix, marker, length);
    prefix[length] = ' ';
    prefix[length + 1] = 0;
    edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    selected_lines(d, edits);
    for (i = 0; i < count; ++i)
    {
        code_edit *edit = &edits[i];
        size_t pos = after_indent(d, edit->first, edit->last);
        edit->first = pos;
        edit->last = pos;
        if (literal_at(d, pos, marker, length))
        {
            edit->last += length;
            if (tkui_code_rope_byte(d->state.root, edit->last) == ' ')
            {
                ++edit->last;
            }
        }
        else if (command == TKUI_CODE_COMMENT)
        {
            remove = 0;
        }
    }
    for (i = 0; i < count; ++i)
    {
        edits[i].text = remove ? "" : prefix;
        if (!remove)
        {
            edits[i].last = edits[i].first;
            edits[i].length = length + 1;
        }
    }
    status = transact(d, edits, count, 0, 1);
    edits_clear(edits, count);
    return status;
}

/**
 * @brief Switches the block separators for each allocation in a single transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @return OK, ARGUMENT when crossing extended ranges, MEMORY or UNSUPPORTED without separators;
 *     fail saves text, selections and history.
 */
static tkui_status block_comment(tkui_code_document *d)
{
    const char *open = d->editing_rules.block_comment_start;
    const char *close = d->editing_rules.block_comment_end;
    size_t i, count = d->state.count, open_length, close_length;
    code_edit *edits;
    tkui_status status = TKUI_OK;
    if (!open || !close)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    open_length = strlen(open);
    close_length = strlen(close);
    edits = array(count, sizeof(*edits));
    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection selection = d->state.selections[i];
        code_edit *edit = &edits[i];
        size_t source = lower(selection), size = upper(selection) - source;
        size_t content_start = 0, content_end;
        int wrap = 0;
        edit->first = source;
        edit->last = source + size;
        if (size >= open_length + close_length && literal_at(d, source, open, open_length) &&
            literal_at(d, edit->last - close_length, close, close_length))
        {
            source += open_length;
            size -= open_length + close_length;
        }
        else if (source >= open_length && literal_at(d, source - open_length, open, open_length) &&
                 literal_at(d, edit->last, close, close_length))
        {
            edit->first -= open_length;
            edit->last += close_length;
        }
        else
        {
            wrap = 1;
            content_start = open_length;
        }
        if (wrap && size > SIZE_MAX - open_length - close_length)
        {
            status = TKUI_ERROR_MEMORY;
            break;
        }
        edit->length = wrap ? size + open_length + close_length : size;
        edit->text = "";
        if (edit->length)
        {
            edit->owned = tkui_alloc(edit->length);
            if (!edit->owned)
            {
                status = TKUI_ERROR_MEMORY;
                break;
            }
            if (wrap)
            {
                memcpy(edit->owned, open, open_length);
                memcpy(edit->owned + open_length + size, close, close_length);
            }
            tkui_code_document_read(d, source, edit->owned + content_start, size);
            edit->text = edit->owned;
        }
        content_end = content_start + size;
        edit->select = 1;
        edit->anchor = selection.anchor > selection.caret ? content_end : content_start;
        edit->caret = selection.anchor > selection.caret ? content_start : content_end;
    }
    if (status == TKUI_OK)
    {
        /* Removing outer separators may expand the original non-intersecting selections. */
        qsort(edits, count, sizeof(*edits), compare_edits);
        for (i = 1; i < count; ++i)
        {
            if (edits[i].first < edits[i - 1].last || edits[i].first == edits[i - 1].first)
            {
                status = TKUI_ERROR_ARGUMENT;
                break;
            }
        }
        if (status == TKUI_OK)
        {
            status = transact(d, edits, count, 0, 0);
        }
    }
    edits_clear(edits, count);
    return status;
}

/**
 * @brief Prepares the shift of the first line indenter to the adjacent tab position.
 * @param d Borrowing document with tab width 1..32, not NULL.
 * @param edit The boundaries of the string content in bytes, not NULL; replaced by the revision description.
 * @param outdent A non-zero value removes indentation, zero adds spaces or TAB by default.
 * @return Returns nothing, fills in the substitution only for the modifiable indent tail.
 */
static void prepare_indent(const tkui_code_document *d, code_edit *edit, int outdent)
{
    size_t offset = edit->first;
    size_t stop = offset;
    unsigned remainder = 0;

    while (offset < edit->last)
    {
        unsigned byte = tkui_code_rope_byte(d->state.root, offset);
        if (byte != ' ' && byte != '\t')
        {
            break;
        }
        /* Remember the beginning of the last step, including the spaces before the final TAB. */
        if (!remainder)
        {
            stop = offset;
        }
        remainder = byte == '\t' ? 0 : (remainder + 1) % d->width;
        ++offset;
    }

    edit->last = offset;
    if (outdent)
    {
        edit->first = stop;
        edit->text = "";
    }
    else
    {
        edit->first = offset;
        edit->text = d->spaces ? indent_spaces : "\t";
        edit->length = d->spaces ? d->width - remainder : 1;
    }
}

/**
 * @brief Moves each affected row once, preserving the direction of the selection.
 * @param d A non-null, borrowed document on its UI thread.
 * @param outdent A non-zero value decreases the indentation, zero increases it.
 * @return OK or MEMORY; lines without a removable indent retain history and revision.
 */
static tkui_status indent_lines(tkui_code_document *d, int outdent)
{
    size_t count = selected_lines(d, NULL);
    code_edit *edits = array(count, sizeof(*edits));
    size_t i, used = 0;
    tkui_status status = TKUI_OK;

    if (!edits)
    {
        return TKUI_ERROR_MEMORY;
    }
    selected_lines(d, edits);
    for (i = 0; i < count; ++i)
    {
        code_edit edit = edits[i];
        prepare_indent(d, &edit, outdent);
        if (edit.first != edit.last || edit.length)
        {
            edits[used++] = edit;
        }
    }
    if (used)
    {
        status = transact(d, edits, used, 0, 1);
    }
    tkui_free(edits);
    return status;
}

/**
 * @brief Calculates one move without changing the model and history.
 * @param d A non-null, borrowed document on its UI thread.
 * @param sel Borrowing selection with byte boundaries.
 * @param command One of the navigation commands, including navigation by word or part of name.
 * @param extend A continuation flag for the selection to be folded with arrows.
 * @param out The required output of the new cart in bytes.
 * @return OK or MEMORY when calculating word boundaries.
 */
tkui_status tkui_code_document_move_target(tkui_code_document *d,
                                           tkui_code_selection sel,
                                           tkui_code_command command,
                                           int extend,
                                           size_t *out)
{
    if (command == TKUI_CODE_WORD_LEFT || command == TKUI_CODE_WORD_RIGHT ||
        command == TKUI_CODE_WORD_PART_LEFT || command == TKUI_CODE_WORD_PART_RIGHT)
    {
        int right = command == TKUI_CODE_WORD_RIGHT || command == TKUI_CODE_WORD_PART_RIGHT;
        if (extend || sel.anchor == sel.caret)
        {
            if (command == TKUI_CODE_WORD_PART_LEFT || command == TKUI_CODE_WORD_PART_RIGHT)
            {
                return move_word_part(d, sel.caret, right, out);
            }
            return move_word(d, sel.caret, right, out);
        }
        *out = right ? upper(sel) : lower(sel);
    }
    else
    {
        *out = move_caret(d, sel, command, extend);
    }
    return TKUI_OK;
}

/** @brief The literal pattern and the table of CMP prefixes, live until the completion of one command. */
typedef struct code_occurrence_pattern
{
    char *text;
    size_t *prefix;
    size_t length;
} code_occurrence_pattern;

/** @brief Stream search keeps an unread block tail between matches. */
typedef struct code_occurrence_scan
{
    const tkui_code_document *document;
    const code_occurrence_pattern *pattern;
    size_t position, limit, matched, index, used;
    char buffer[4096];
} code_occurrence_scan;

/**
 * @brief Reads the Unicode segment boundaries within a logical string.
 * @param d Borrowed UI thread document, not NULL; state does not change.
 * @param offset The byte limit of the grapheme is checked.
 * @param include_spaces If the value is non-zero, space segments are also returned.
 * @param range Mandatory direct range output; saved on failure.
 * @return OK, MEMORY or FORMAT for incomplete read or incorrect UTF-8. Empty string returns an
 * empty range, EOL selects the last segment.
 */
static tkui_status document_word_range(const tkui_code_document *d,
                                       size_t offset,
                                       int include_spaces,
                                       tkui_code_selection *range)
{
    size_t line = tkui_code_document_line_at(d, offset);
    size_t start = tkui_code_document_line_start(d, line);
    size_t length = tkui_code_document_line_end(d, line) - start;
    size_t first, last;
    char local[512], *text;
    if (!length)
    {
        range->anchor = start;
        range->caret = start;
        return TKUI_OK;
    }
    text = length <= sizeof(local) ? local : tkui_alloc(length);
    if (!text)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (tkui_code_document_read(d, start, text, length) != length ||
        !tkui_word_grapheme_range(text, length, offset - start, &first, &last))
    {
        if (text != local)
        {
            tkui_free(text);
        }
        return TKUI_ERROR_FORMAT;
    }
    if (!include_spaces && word_space(text + first, last - first))
    {
        first = last = offset - start;
    }
    if (text != local)
    {
        tkui_free(text);
    }
    range->anchor = start + first;
    range->caret = start + last;
    return TKUI_OK;
}

/**
 * @brief Finds the nearest wider range of text.
 * @param d A non-null, borrowed document on its UI thread.
 * @param selection The initial highlighting on the graphics borders, bytes UTF-8.
 * @param range Output range from left to right, not NULL.
 * @return OK or MEMORY when building word boundaries.
 */
static tkui_status expand_range(const tkui_code_document *d,
                                tkui_code_selection selection,
                                tkui_code_selection *range)
{
    size_t first = lower(selection), last = upper(selection);
    size_t line = tkui_code_document_line_at(d, first);
    size_t last_line = tkui_code_document_line_at(d, last);
    size_t line_start = tkui_code_document_line_start(d, line);
    size_t line_end = tkui_code_document_line_end(d, last_line);
    size_t next_line = tkui_code_document_line_start(d, last_line + 1);
    if (line == last_line)
    {
        tkui_status status = document_word_range(d, first, 0, range);
        if (status != TKUI_OK || (range->anchor <= first && range->caret >= last &&
                                  (range->anchor < first || range->caret > last)))
        {
            return status;
        }
        size_t trim_end = trailing_whitespace_start(d, line, &line_end);
        /* Spaces can be part of a grapheme at any edge of the line. */
        range->anchor = ceiling(d->state.root, after_indent(d, line_start, trim_end));
        range->caret = ceiling(d->state.root, trim_end);
        if (range->anchor <= first && range->caret >= last &&
            (range->anchor < first || range->caret > last))
        {
            return TKUI_OK;
        }
    }
    /* Lines are highlighted first without the final translation, then with it. */
    range->anchor = line_start;
    range->caret = line_end;
    if (line_start == first && line_end == last)
    {
        range->caret = next_line;
    }
    if (range->anchor == first && range->caret == last)
    {
        range->anchor = 0;
        range->caret = tkui_code_document_length(d);
    }
    return TKUI_OK;
}

/**
 * @brief Expand all selections by one step or undo the last expansion.
 * @param d A non-null, borrowed document on its UI thread.
 * @param shrink A non-zero value restores the previous selection of the series.
 * @return OK or MEMORY; the text and its history are saved.
 */
static tkui_status smart_selection(tkui_code_document *d, int shrink)
{
    size_t previous =
        (d->cursor_history_next + CODE_CURSOR_HISTORY_LIMIT - 1) % CODE_CURSOR_HISTORY_LIMIT;
    size_t count = d->state.count;
    tkui_code_selection *ranges;
    uint64_t revision = d->selection_revision;
    size_t i;
    if (shrink)
    {
        if (d->cursor_undo_count && d->cursor_history[previous].smart_expand)
        {
            cursor_history_move(d, 0);
        }
        return TKUI_OK;
    }
    ranges = array(count, sizeof(*ranges));
    if (!ranges)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < count; ++i)
    {
        tkui_code_selection selection = d->state.selections[i];
        tkui_status status = expand_range(d, selection, &ranges[i]);
        if (status != TKUI_OK)
        {
            tkui_free(ranges);
            return status;
        }
        if (selection.anchor > selection.caret)
        {
            size_t start = ranges[i].anchor;
            ranges[i].anchor = ranges[i].caret;
            ranges[i].caret = start;
        }
    }
    assign_selections(d, ranges, count);
    if (d->selection_revision != revision)
    {
        /* The previous selection is stored in the general cart history. */
        size_t latest =
            (d->cursor_history_next + CODE_CURSOR_HISTORY_LIMIT - 1) % CODE_CURSOR_HISTORY_LIMIT;
        d->cursor_history[latest].smart_expand = 1;
    }
    return TKUI_OK;
}

/* The range contract and error codes are described in tkui_code_document.h. */
tkui_status tkui_code_document_word_range(const tkui_code_document *d,
                                          size_t offset,
                                          tkui_code_selection *range)
{
    if (!d || !range || offset > tkui_code_document_length(d) ||
        (offset && tkui_code_document_next(d, tkui_code_document_previous(d, offset)) != offset))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return document_word_range(d, offset, 0, range);
}

/**
 * @brief Extends an empty cart to a Unicode segment for entry commands.
 * @param d A non-null, borrowed document on its UI thread.
 * @param selection Required I/O; non-empty selection is preserved.
 * @return OK or MEMORY; if failed, the selection is saved.
 */
static tkui_status occurrence_word(const tkui_code_document *d, tkui_code_selection *selection)
{
    if (selection->anchor != selection->caret)
    {
        return TKUI_OK;
    }
    return document_word_range(d, selection->caret, 1, selection);
}

/**
 * @brief Finds the next literal occurrence with grapheme boundaries using a streaming byte scan.
 * @param scan The variable state of the CMP with a checked non-empty sample, not NULL.
 * @param match Mandatory straight selection output; preserved if no match.
 * @return 1 if the boundaries of the graphs match, otherwise 0; no memory is allocated.
 */
static int occurrence_find(code_occurrence_scan *scan, tkui_code_selection *match)
{
    const code_occurrence_pattern *pattern = scan->pattern;
    while (scan->position < scan->limit)
    {
        char byte;
        if (scan->index == scan->used)
        {
            size_t remaining = scan->limit - scan->position;
            scan->used = remaining < sizeof(scan->buffer) ? remaining : sizeof(scan->buffer);
            tkui_code_document_read(scan->document, scan->position, scan->buffer, scan->used);
            scan->index = 0;
        }
        byte = scan->buffer[scan->index++];
        ++scan->position;
        while (scan->matched && byte != pattern->text[scan->matched])
        {
            scan->matched = pattern->prefix[scan->matched - 1];
        }
        if (byte != pattern->text[scan->matched])
        {
            continue;
        }
        ++scan->matched;
        if (scan->matched == pattern->length)
        {
            size_t first = scan->position - pattern->length;
            scan->matched = pattern->prefix[scan->matched - 1];
            /* Byte matching does not allow for the selection of part of the combined grapheme or CRLF. */
            if (ceiling(scan->document->state.root, first) == first &&
                ceiling(scan->document->state.root, scan->position) == scan->position)
            {
                match->anchor = first;
                match->caret = scan->position;
                return 1;
            }
        }
    }
    return 0;
}

/**
 * @brief Checks the intersection of the candidate with existing selections and carts.
 * @param d A borrowed document with sorted selections, not NULL.
 * @param match A direct non-empty candidate selection.
 * @return 1 on intersection; adjacent non-empty separations are not considered intersecting.
 */
static int occurrence_selected(const tkui_code_document *d, tkui_code_selection match)
{
    size_t lo = 0, hi = d->state.count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (upper(d->state.selections[mid]) < match.anchor)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }
    for (; lo < d->state.count && lower(d->state.selections[lo]) <= match.caret; ++lo)
    {
        tkui_code_selection item = d->state.selections[lo];
        if (item.anchor == item.caret || (lower(item) < match.caret && upper(item) > match.anchor))
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Expands empty carets to words and searches for a nonempty occurrence in either direction.
 * @param d The UI thread document is editable, not NULL.
 * @param command The search command; FIND_*_SELECTED replaces the entire set with a single
 *     match of the main selection or Unicode segment at the empty cart.
 * @return OK on success, ARGUMENT for an empty selection set, or MEMORY on allocation failure.
 */
static tkui_status select_occurrences(tkui_code_document *d, tkui_code_command command)
{
    int all = command == TKUI_CODE_SELECT_ALL_OCCURRENCES;
    int move = command == TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE ||
               command == TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE;
    int single =
        command == TKUI_CODE_FIND_NEXT_SELECTED || command == TKUI_CODE_FIND_PREVIOUS_SELECTED;
    int previous = command == TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE ||
                   command == TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE ||
                   command == TKUI_CODE_FIND_PREVIOUS_SELECTED;
    code_occurrence_pattern pattern = { NULL, NULL, 0 };
    code_occurrence_scan scan = { 0 };
    if (!d->state.count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_code_selection seed = d->state.selections[0], match, *selections = NULL;
    size_t i, j, count = 0, target = seed.caret;
    size_t active = previous ? 0 : d->state.count - 1;
    tkui_status status = TKUI_OK;
    if (!all && !single)
    {
        for (i = 0; i < d->state.count; ++i)
        {
            if (d->occurrence_match_selection == d->selection_revision &&
                lower(d->state.selections[i]) == d->occurrence_start)
            {
                active = i;
            }
            if (d->state.selections[i].anchor == d->state.selections[i].caret)
            {
                selections = array(d->state.count, sizeof(*selections));
                if (!selections)
                {
                    return TKUI_ERROR_MEMORY;
                }
                memcpy(selections, d->state.selections, d->state.count * sizeof(*selections));
                for (j = 0; j < d->state.count; ++j)
                {
                    status = occurrence_word(d, &selections[j]);
                    if (status != TKUI_OK)
                    {
                        tkui_free(selections);
                        return status;
                    }
                }
                target = selections[0].caret;
                assign_selections(d, selections, d->state.count);
                d->occurrence_target = target;
                d->occurrence_selection = d->selection_revision;
                d->occurrence_match_selection = 0;
                return TKUI_OK;
            }
        }
    }
    if (move)
    {
        seed = d->state.selections[active];
    }
    status = occurrence_word(d, &seed);
    if (status != TKUI_OK || seed.anchor == seed.caret)
    {
        return status;
    }
    pattern.length = upper(seed) - lower(seed);
    pattern.text = tkui_alloc(pattern.length);
    pattern.prefix = array(pattern.length, sizeof(*pattern.prefix));
    if (!pattern.text || !pattern.prefix)
    {
        status = TKUI_ERROR_MEMORY;
        goto finished;
    }
    tkui_code_document_read(d, lower(seed), pattern.text, pattern.length);
    for (i = 1, j = 0; i < pattern.length; ++i)
    {
        while (j && pattern.text[i] != pattern.text[j])
        {
            j = pattern.prefix[j - 1];
        }
        if (pattern.text[i] == pattern.text[j])
        {
            ++j;
        }
        pattern.prefix[i] = j;
    }
    scan.document = d;
    scan.pattern = &pattern;
    scan.limit = tkui_code_document_length(d);
    if (all)
    {
        while (occurrence_find(&scan, &match))
        {
            if (++count > SIZE_MAX / sizeof(*selections))
            {
                status = TKUI_ERROR_MEMORY;
                goto finished;
            }
            scan.matched = 0;
        }
        selections = array(count, sizeof(*selections));
        if (!selections)
        {
            status = TKUI_ERROR_MEMORY;
            goto finished;
        }
        scan.position = scan.index = scan.used = scan.matched = 0;
        for (i = 0; i < count; ++i)
        {
            occurrence_find(&scan, &match);
            selections[i].anchor = seed.anchor > seed.caret ? match.caret : match.anchor;
            selections[i].caret = seed.anchor > seed.caret ? match.anchor : match.caret;
            scan.matched = 0;
        }
        target = selections[0].caret;
    }
    else
    {
        tkui_code_selection origin = single ? seed : d->state.selections[active];
        size_t from = previous ? lower(origin) : upper(origin);
        size_t length = scan.limit;
        tkui_code_selection neighbor;
        int found = 0;
        scan.position = previous ? 0 : from;
        scan.limit = previous ? from : length;
        for (i = 0; i < 2 && !found; ++i)
        {
            while (occurrence_find(&scan, &match))
            {
                /* Single search can select the previous occurrence after bypassing the document. */
                if (single || !occurrence_selected(d, match))
                {
                    neighbor = match;
                    found = 1;
                    /* CMP moves forward: when looking back, we take the last free range. */
                    if (!previous)
                    {
                        break;
                    }
                }
            }
            scan.index = scan.used = scan.matched = 0;
            scan.position = previous ? from : 0;
            scan.limit = previous ? length : from;
        }
        if (found)
        {
            size_t destination = single ? 0 : (move ? active : d->state.count);
            count = single ? 1 : d->state.count + !move;
            selections = array(count, sizeof(*selections));
            if (!selections)
            {
                status = TKUI_ERROR_MEMORY;
                goto finished;
            }
            if (!single)
            {
                memcpy(selections, d->state.selections, d->state.count * sizeof(*selections));
            }
            match = neighbor;
            selections[destination].anchor = seed.anchor > seed.caret ? match.caret : match.anchor;
            selections[destination].caret = seed.anchor > seed.caret ? match.anchor : match.caret;
            target = selections[destination].caret;
        }
    }
    if (selections)
    {
        assign_selections(d, selections, count);
        selections = NULL;
        d->occurrence_target = target;
        d->occurrence_selection = d->selection_revision;
        /* An active match remains regardless of its position in the sorted set. */
        d->occurrence_match_selection = all || single ? 0 : d->selection_revision;
        if (!all && !single)
        {
            d->occurrence_start = match.anchor;
        }
    }
finished:
    tkui_free(selections);
    tkui_free(pattern.text);
    tkui_free(pattern.prefix);
    return status;
}

/**
 * @brief Returns the goal of showing the last match command while its selections are active.
 * @param d Borrowed live UI thread document, not NULL.
 * @return Byte position for scrolling, default is the main cart.
 */
size_t tkui_code_document_reveal_target(const tkui_code_document *d)
{
    return d->occurrence_selection == d->selection_revision ? d->occurrence_target
                                                            : d->state.selections[0].caret;
}

/**
 * @brief Executes a command of a user-defined key combination.
 * @param d A non-null, borrowed document on its UI thread.
 * @param command tkui_code_command; TAB with selection, OUTDENT and DELETE_LINES are applied to
 *     logical strings; DELETE_WORD_* expands only empty lines. DELETE_TO_LINE_* deletes to the
 *     edge of the line, and the adjacent translation of the entire line at the edge.
 *     WORD_PART_* refines word-by-word transitions by ASCII name parts; DELETE_WORD_PART_*
 *     expands only empty lines, preserving grapheme and atomicity of general editing.
 *     SELECT_LINES expands the entire selection downward; INSERT_LINE_* preserves the source
 *     text. JOIN_LINES removes line junctions, preserving the direction of selection.
 *     CURSORS_AT_LINE_ENDS replaces selections with unique grapheme
 * @param extend The flag of the extension for moving; the cart set control commands ignore it.
 * @return OK, ARGUMENT, MEMORY or UNSUPPORTED for disabled comment command.
 */
tkui_status tkui_code_document_command(tkui_code_document *d, tkui_code_command command, int extend)
{
    tkui_code_selection *selections;
    size_t i;
    if (!d || command < TKUI_CODE_LEFT || command > TKUI_CODE_SHRINK_SELECTION)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (command == TKUI_CODE_UNDO || command == TKUI_CODE_REDO)
    {
        if (command == TKUI_CODE_UNDO)
        {
            history_move(d, &d->undo, &d->redo);
        }
        else
        {
            history_move(d, &d->redo, &d->undo);
        }
        return TKUI_OK;
    }
    if (command == TKUI_CODE_SELECT_ALL)
    {
        tkui_code_selection all = { 0, 0 };
        all.caret = tkui_code_document_length(d);
        return tkui_code_document_set_selections(d, &all, 1);
    }
    if (command == TKUI_CODE_CURSOR_UNDO || command == TKUI_CODE_CURSOR_REDO)
    {
        cursor_history_move(d, command == TKUI_CODE_CURSOR_REDO);
        return TKUI_OK;
    }
    if (command == TKUI_CODE_EXPAND_SELECTION || command == TKUI_CODE_SHRINK_SELECTION)
    {
        return smart_selection(d, command == TKUI_CODE_SHRINK_SELECTION);
    }
    if (command == TKUI_CODE_REMOVE_SECONDARY_CURSORS)
    {
        if (d->state.count > 1)
        {
            /* Save the number of selections without copying the array. */
            cursor_history_push(d, NULL);
            d->state.count = 1;
            d->selection_revision = generation(d->selection_revision);
            d->grouping = 0;
        }
        return TKUI_OK;
    }
    if (command == TKUI_CODE_SELECT_LINES)
    {
        return select_lines(d);
    }
    if (command == TKUI_CODE_JOIN_LINES)
    {
        return join_lines(d);
    }
    if (command == TKUI_CODE_TRANSPOSE_CHARACTERS)
    {
        return transpose_characters(d);
    }
    if (command == TKUI_CODE_DUPLICATE_SELECTION)
    {
        return duplicate_selection(d);
    }
    if (command == TKUI_CODE_ADD_CURSOR_ABOVE || command == TKUI_CODE_ADD_CURSOR_BELOW)
    {
        return add_vertical_cursor(d, command == TKUI_CODE_ADD_CURSOR_BELOW);
    }
    if (command == TKUI_CODE_CURSORS_AT_LINE_ENDS)
    {
        return cursors_at_line_ends(d);
    }
    if (command >= TKUI_CODE_MOVE_LINES_UP && command <= TKUI_CODE_COPY_LINES_DOWN)
    {
        return reorder_lines(d,
                             command >= TKUI_CODE_COPY_LINES_UP,
                             command == TKUI_CODE_MOVE_LINES_DOWN ||
                                 command == TKUI_CODE_COPY_LINES_DOWN);
    }
    if (command == TKUI_CODE_TRIM_TRAILING_WHITESPACE)
    {
        return trim_trailing_whitespace(d);
    }
    if (command == TKUI_CODE_INSERT_FINAL_NEWLINE)
    {
        return insert_final_newline(d);
    }
    if (command == TKUI_CODE_TRIM_FINAL_NEWLINES)
    {
        return trim_final_newlines(d);
    }
    if (command == TKUI_CODE_EOL_TO_LF || command == TKUI_CODE_EOL_TO_CRLF)
    {
        return convert_eol(d, command == TKUI_CODE_EOL_TO_CRLF);
    }
    if (command == TKUI_CODE_INDENTATION_TO_SPACES || command == TKUI_CODE_INDENTATION_TO_TABS)
    {
        return convert_indentation(d, command == TKUI_CODE_INDENTATION_TO_TABS);
    }
    if (command == TKUI_CODE_SORT_LINES_ASCENDING || command == TKUI_CODE_SORT_LINES_DESCENDING ||
        command == TKUI_CODE_REVERSE_LINES || command == TKUI_CODE_DELETE_DUPLICATE_LINES)
    {
        return transform_selected_lines(d, command);
    }
    if (command == TKUI_CODE_INSERT_LINE_BELOW || command == TKUI_CODE_INSERT_LINE_ABOVE)
    {
        return insert_lines(d, command == TKUI_CODE_INSERT_LINE_ABOVE);
    }
    if (command == TKUI_CODE_SELECT_NEXT_OCCURRENCE ||
        command == TKUI_CODE_SELECT_ALL_OCCURRENCES ||
        command == TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE ||
        command == TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE ||
        command == TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE ||
        command == TKUI_CODE_FIND_NEXT_SELECTED || command == TKUI_CODE_FIND_PREVIOUS_SELECTED)
    {
        return select_occurrences(d, command);
    }
    if (command == TKUI_CODE_COMMENT || command == TKUI_CODE_ADD_LINE_COMMENT ||
        command == TKUI_CODE_REMOVE_LINE_COMMENT)
    {
        return comment(d, command);
    }
    if (command == TKUI_CODE_BLOCK_COMMENT)
    {
        return block_comment(d);
    }
    if (command == TKUI_CODE_OUTDENT)
    {
        return indent_lines(d, 1);
    }
    if (command == TKUI_CODE_DELETE_WORD_LEFT || command == TKUI_CODE_DELETE_WORD_RIGHT ||
        command == TKUI_CODE_DELETE_LINES || command == TKUI_CODE_DELETE_TO_LINE_START ||
        command == TKUI_CODE_DELETE_TO_LINE_END || command == TKUI_CODE_DELETE_WORD_PART_LEFT ||
        command == TKUI_CODE_DELETE_WORD_PART_RIGHT)
    {
        return delete_ranges(d, command);
    }
    if (command == TKUI_CODE_TAB)
    {
        /* Any non-empty selection activates the burst mode for all carts at once. */
        for (i = 0; i < d->state.count; ++i)
        {
            if (d->state.selections[i].anchor != d->state.selections[i].caret)
            {
                return indent_lines(d, 0);
            }
        }
    }
    if (command >= TKUI_CODE_BACKSPACE && command <= TKUI_CODE_TAB)
    {
        return edit_command(d, command);
    }
    selections = array(d->state.count, sizeof(*selections));
    if (!selections)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (i = 0; i < d->state.count; ++i)
    {
        tkui_code_selection sel = d->state.selections[i];
        tkui_status status =
            tkui_code_document_move_target(d, sel, command, extend, &selections[i].caret);
        if (status != TKUI_OK)
        {
            tkui_free(selections);
            return status;
        }
        selections[i].anchor = extend ? sel.anchor : selections[i].caret;
    }
    assign_selections(d, selections, d->state.count);
    return TKUI_OK;
}
