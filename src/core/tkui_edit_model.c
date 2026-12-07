/** @file tkui_edit_model.c @brief Atomic snapshots of text, highlights and graphs of the single-line editor. */
#include "tkui_edit_model.h"
#include "tkui_grapheme.h"
#include "tkui_unicode_internal.h"
#include <string.h>

/** @brief One possessing image; text and map have the same lifetime. */
typedef struct edit_snapshot
{
    char *text;
    size_t *boundaries;
    size_t length, count, anchor, caret;
} edit_snapshot;

/** @brief The model has a current value and no more than two snapshots of the history. */
struct tkui_edit_model
{
    edit_snapshot current, undo, redo;
    size_t maximum;
    int read_only, password, modified, maximum_utf16;
    uint64_t revision;
};

/**
 * @brief Marks the actual change of UTF-8 values regardless of history/selection.
 * @param model A live model to be changed; not NULL, the change has already been checked by the calling code.
 * @return Returns nothing; zero generation is skipped on overflow.
 */
static void edit_touch_text(tkui_edit_model *model)
{
    ++model->revision;
    if (!model->revision)
    {
        model->revision = 1;
    }
}

/**
 * @brief Releases one snapshot and reset the record for reuse.
 * @param snapshot A snapshot that can be changed; not NULL, empty is allowed.
 * @return Returns nothing; releases text and map.
 */
static void edit_clear(edit_snapshot *snapshot)
{
    tkui_free(snapshot->text);
    tkui_free(snapshot->boundaries);
    memset(snapshot, 0, sizeof(*snapshot));
}

/**
 * @brief Checks single-line UTF-8 and constraints without allocating memory.
 * @param text A string with zero; not NULL.
 * @param maximum The maximum number of scalars or UTF-16 units according to utf16.
 * @param utf16 A non-zero value counts the supplementary scalar as two units.
 * @param length Mandatory output length; changes only on success.
 * @return OK, ARGUMENT for format/separators, FORMAT for length limit.
 */
static tkui_status edit_validate(const char *text, size_t maximum, int utf16, size_t *length)
{
    size_t bytes = 0, scalars = 0;
    while (text[bytes])
    {
        unsigned char value = (unsigned char)text[bytes];
        if (bytes == 65536)
        {
            return TKUI_ERROR_FORMAT;
        }
        if (value < 0x20 || value == 0x7f ||
            (value == 0xc2 && (unsigned char)text[bytes + 1] >= 0x80 &&
             (unsigned char)text[bytes + 1] <= 0x9f) ||
            (value == 0xe2 && (unsigned char)text[bytes + 1] == 0x80 &&
             ((unsigned char)text[bytes + 2] == 0xa8 || (unsigned char)text[bytes + 2] == 0xa9)))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if ((value & 0xc0) != 0x80)
        {
            ++scalars;
            if (utf16 && value >= 0xf0)
            {
                ++scalars;
            }
        }
        ++bytes;
    }
    if (!tkui_grapheme_boundaries(text, bytes, NULL, 0))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (scalars > maximum)
    {
        return TKUI_ERROR_FORMAT;
    }
    *length = bytes;
    return TKUI_OK;
}

/**
 * @brief Takes possession of the prepared row and builds its graph map.
 * @param text The tkui_alloc owner string with zero; also released on error.
 * @param maximum The maximum number of scalars or UTF-16 units according to utf16.
 * @param utf16 A non-zero value selects the UTF-16 limit, zero selects the scalar limit.
 * @param result Required blank output; filled only on success.
 * @return OK, ARGUMENT, FORMAT or MEMORY.
 */
static tkui_status edit_prepare(char *text, size_t maximum, int utf16, edit_snapshot *result)
{
    edit_snapshot prepared = { 0 };
    tkui_status status;
    if (!text)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = edit_validate(text, maximum, utf16, &prepared.length);
    if (status != TKUI_OK)
    {
        tkui_free(text);
        return status;
    }
    prepared.count = tkui_grapheme_boundaries(text, prepared.length, NULL, 0);
    prepared.boundaries = (size_t *)tkui_alloc(prepared.count * sizeof(size_t));
    if (!prepared.boundaries)
    {
        tkui_free(text);
        return TKUI_ERROR_MEMORY;
    }
    tkui_grapheme_boundaries(text, prepared.length, prepared.boundaries, prepared.count);
    prepared.text = text;
    prepared.anchor = prepared.caret = prepared.length;
    *result = prepared;
    return TKUI_OK;
}

/**
 * @brief Returns the byte position of the scalar index in the string that has already been checked.
 * @param text Borrowing valid UTF-8 with zero; not NULL.
 * @param scalar A non-negative scalar index, limited by the end of the line.
 * @return Byte offset of the scalar boundary or end when exceeding length.
 */
static size_t edit_scalar_offset(const char *text, size_t scalar)
{
    size_t offset = 0;
    while (scalar && text[offset])
    {
        unsigned first = (unsigned char)text[offset];
        offset += first < 0x80 ? 1 : (first < 0xe0 ? 2 : (first < 0xf0 ? 3 : 4));
        --scalar;
    }
    return offset;
}

/**
 * @brief Finds the maximum scalar prefix of a tested UTF-8 within the UTF-16 limit.
 * @param text Borrowing valid UTF-8 with zero; not NULL.
 * @param maximum A non-negative number of UTF-16 units without zero.
 * @return The byte length of the prefix; supplementary scalar is never split.
 */
static size_t edit_utf16_prefix(const char *text, size_t maximum)
{
    size_t offset = 0;
    while (text[offset])
    {
        unsigned first = (unsigned char)text[offset];
        size_t units = first >= 0xf0 ? 2 : 1;
        if (units > maximum)
        {
            break;
        }
        maximum -= units;
        offset += first < 0x80 ? 1 : (first < 0xe0 ? 2 : (first < 0xf0 ? 3 : 4));
    }
    return offset;
}

/**
 * @brief Counts UTF-16 units in the valid non-zero range.
 * @param text Borrowed valid UTF-8; not NULL.
 * @param first The initial scalar limit in bytes.
 * @param last The finite scalar limit, not less than first.
 * @return The number of UTF-16 units; no memory is allocated.
 */
static size_t edit_utf16_units(const char *text, size_t first, size_t last)
{
    size_t units = 0;
    while (first < last)
    {
        uint32_t scalar;
        size_t bytes =
            tkui_utf8_decode_scalar((const unsigned char *)text + first, last - first, &scalar);
        units += scalar > 0xffffu ? 2 : 1;
        first += bytes;
    }
    return units;
}

/**
 * @brief Builds an independent projection of the composition without events, commits, and history.
 * @param source Borrowing user-modifiable model; not NULL.
 * @param preedit Non-empty borrowed UTF-8; not NULL.
 * @param start Scalar position of IME or -1 for end.
 * @param length The length of the target range in scalars or -1.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @param range Mandatory output of projection boundary; if error, it is preserved.
 * @return OK or argument, read-only, limit, or memory error; source is not changed.
 */
tkui_status tkui_edit_model_project_preedit(const tkui_edit_model *source,
                                            const char *preedit,
                                            int start,
                                            int length,
                                            tkui_edit_model **result,
                                            tkui_edit_preedit_range *range)
{
    tkui_edit_model *projection;
    edit_snapshot prepared = { 0 };
    tkui_edit_preedit_range projected;
    size_t bytes, scalars = 0, index, first, last, total, cursor, target_end;
    char *combined;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!source || !preedit || !*preedit || !range || start < -1 || length < -1)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (source->read_only)
    {
        return TKUI_ERROR_VALIDATION;
    }
    status = edit_validate(preedit, 65536, 0, &bytes);
    if (status != TKUI_OK)
    {
        return status;
    }
    for (index = 0; index < bytes; ++index)
    {
        if (((unsigned char)preedit[index] & 0xc0) != 0x80)
        {
            ++scalars;
        }
    }
    if ((start >= 0 && (size_t)start > scalars) ||
        (length >= 0 && (size_t)length > scalars - (start >= 0 ? (size_t)start : 0)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    first = source->current.anchor;
    last = source->current.caret;
    if (first > last)
    {
        size_t temporary = first;
        first = last;
        last = temporary;
    }
    total = source->current.length - (last - first) + bytes;
    if (total > 65536)
    {
        return TKUI_ERROR_FORMAT;
    }
    combined = (char *)tkui_alloc(total + 1);
    if (!combined)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(combined, source->current.text, first);
    memcpy(combined + first, preedit, bytes);
    memcpy(
        combined + first + bytes, source->current.text + last, source->current.length - last + 1);
    status = edit_prepare(combined, 65536, 0, &prepared);
    if (status != TKUI_OK)
    {
        return status;
    }
    projected.first = tkui_grapheme_previous(prepared.boundaries, prepared.count, first + 1);
    projected.last = tkui_grapheme_next(prepared.boundaries, prepared.count, first + bytes - 1);
    cursor = first + edit_scalar_offset(preedit, start >= 0 ? (size_t)start : scalars);
    projected.cursor =
        cursor ? tkui_grapheme_next(prepared.boundaries, prepared.count, cursor - 1) : 0;
    if (start >= 0 && length > 0)
    {
        target_end = first + edit_scalar_offset(preedit, (size_t)start + (size_t)length);
        prepared.anchor = tkui_grapheme_previous(prepared.boundaries, prepared.count, cursor + 1);
        prepared.caret =
            target_end ? tkui_grapheme_next(prepared.boundaries, prepared.count, target_end - 1)
                       : 0;
    }
    else
    {
        prepared.anchor = prepared.caret = projected.cursor;
    }
    projection = (tkui_edit_model *)tkui_alloc(sizeof(*projection));
    if (!projection)
    {
        edit_clear(&prepared);
        return TKUI_ERROR_MEMORY;
    }
    projection->current = prepared;
    projection->maximum = 65536;
    projection->read_only = 1;
    projection->password = source->password;
    projection->revision = 1;
    *result = projection;
    *range = projected;
    return TKUI_OK;
}

/**
 * @brief Checks the exact boundary of the grapheme in the finished map.
 * @param snapshot Borrowed active snapshot; not NULL.
 * @param offset Byte position.
 * @return 1 for border, otherwise 0.
 */
static int edit_boundary(const edit_snapshot *snapshot, size_t offset)
{
    return offset == 0 ||
           (offset <= snapshot->length &&
            tkui_grapheme_next(snapshot->boundaries, snapshot->count, offset - 1) == offset);
}

/**
 * @brief Atomically overwrites the specified range and preserves the previous undo value.
 * @param model Changeable active model; not NULL.
 * @param first The first boundary to be removed, in bytes.
 * @param last End of the deleted range in bytes, not less than first.
 * @param text Input to be copied; not NULL, may belong to the current snapshot.
 * @return OK or error; if error, the model is saved in full.
 * @note In UTF-16 mode, the valid prefix is inserted; the rest of the source text is preserved.
 */
static tkui_status edit_replace(tkui_edit_model *model, size_t first, size_t last, const char *text)
{
    edit_snapshot prepared = { 0 };
    size_t inserted, length, caret;
    char *combined;
    tkui_status status =
        edit_validate(text, model->maximum_utf16 ? 65536 : model->maximum, 0, &inserted);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (model->maximum_utf16)
    {
        size_t retained = edit_utf16_units(model->current.text, 0, first) +
                          edit_utf16_units(model->current.text, last, model->current.length);
        inserted = edit_utf16_prefix(text, model->maximum - retained);
    }
    length = model->current.length - (last - first) + inserted;
    if (length > 65536)
    {
        return TKUI_ERROR_FORMAT;
    }
    if (first == last && !inserted)
    {
        return TKUI_OK;
    }
    combined = (char *)tkui_alloc(length + 1);
    if (!combined)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(combined, model->current.text, first);
    memcpy(combined + first, text, inserted);
    memcpy(
        combined + first + inserted, model->current.text + last, model->current.length - last + 1);
    status = edit_prepare(combined, model->maximum, model->maximum_utf16, &prepared);
    if (status != TKUI_OK)
    {
        return status;
    }
    /* The combining mark or ZWJ can combine neighbors into one grapheme. */
    caret = first + inserted;
    prepared.anchor = prepared.caret =
        caret ? tkui_grapheme_next(prepared.boundaries, prepared.count, caret - 1) : 0;
    if (strcmp(model->current.text, prepared.text))
    {
        edit_touch_text(model);
    }
    edit_clear(&model->undo);
    edit_clear(&model->redo);
    model->undo = model->current;
    model->current = prepared;
    model->modified = 1;
    return TKUI_OK;
}

/**
 * @brief Creates a model with a single blank snapshot.
 * @param maximum Maximum scalars from 0 to 65536.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_edit_model_create(size_t maximum, tkui_edit_model **result)
{
    tkui_edit_model *model;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (maximum > 65536)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    model = (tkui_edit_model *)tkui_alloc(sizeof(*model));
    if (!model)
    {
        return TKUI_ERROR_MEMORY;
    }
    model->maximum = maximum;
    model->revision = 1;
    status = edit_prepare((char *)tkui_alloc(1), maximum, 0, &model->current);
    if (status != TKUI_OK)
    {
        tkui_free(model);
        return status;
    }
    *result = model;
    return TKUI_OK;
}

/**
 * @brief Releases all the pictures and the model itself.
 * @param model The model to be passed is either NULL.
 * @return Returns nothing; frees the memory of the shared allocator.
 */
void tkui_edit_model_destroy(tkui_edit_model *model)
{
    if (model)
    {
        edit_clear(&model->current);
        edit_clear(&model->undo);
        edit_clear(&model->redo);
        tkui_free(model);
    }
}

/**
 * @brief Returns the borrowed current text.
 * @param model The valid model is either NULL.
 * @return The string before the next text change or NULL for NULL.
 */
const char *tkui_edit_model_text(const tkui_edit_model *model)
{
    return model ? model->current.text : NULL;
}

/**
 * @brief Reads the actual text generation without allocating memory and changing the model.
 * @param model Borrowed model or NULL.
 * @return Non-zero generation of text, or 0 if NULL.
 */
uint64_t tkui_edit_model_revision(const tkui_edit_model *model)
{
    return model ? model->revision : 0;
}

/**
 * @brief Programmatically replaces the value with history cleared and modified, marking the text change.
 * @param model A modifiable model; not NULL.
 * @param text The UTF-8 string to be copied; not NULL.
 * @return OK or error without model change.
 * @note In UTF-16 mode, the valid scalar prefix is copied, the source string is not changed.
 */
tkui_status tkui_edit_model_set(tkui_edit_model *model, const char *text)
{
    edit_snapshot prepared = { 0 };
    size_t length;
    char *copy;
    tkui_status status;
    if (!model || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = edit_validate(text, model->maximum_utf16 ? 65536 : model->maximum, 0, &length);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (model->maximum_utf16)
    {
        length = edit_utf16_prefix(text, model->maximum);
    }
    copy = (char *)tkui_alloc(length + 1);
    if (copy)
    {
        memcpy(copy, text, length);
        copy[length] = 0;
    }
    status = edit_prepare(copy, model->maximum, model->maximum_utf16, &prepared);
    if (status == TKUI_OK)
    {
        if (strcmp(model->current.text, prepared.text))
        {
            edit_touch_text(model);
        }
        edit_clear(&model->current);
        edit_clear(&model->undo);
        edit_clear(&model->redo);
        model->current = prepared;
        model->modified = 0;
    }
    return status;
}

/** @brief Independent future snapshot; owner borrowed before commit/discard. */
struct tkui_edit_write
{
    tkui_edit_model *owner;
    edit_snapshot prepared;
};

/**
 * @brief Prepares an accurate snapshot without changing the history, selection or editor settings.
 * @param model Live editor; not NULL, remains unchanged until transaction is completed.
 * @param text Single-line strict UTF-8; not NULL, copied, internal alias allowed.
 * @param result Required possessive output, NULL on error.
 * @return OK or ARGUMENT/FORMAT/MEMORY; length limit does not result in truncation.
 */
tkui_status tkui_edit_model_prepare_set(tkui_edit_model *model,
                                        const char *text,
                                        tkui_edit_write **result)
{
    size_t length;
    char *copy;
    tkui_edit_write *write;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = edit_validate(text, model->maximum, model->maximum_utf16, &length);
    if (status != TKUI_OK)
    {
        return status;
    }
    write = (tkui_edit_write *)tkui_alloc(sizeof(*write));
    if (!write)
    {
        return TKUI_ERROR_MEMORY;
    }
    memset(write, 0, sizeof(*write));
    copy = (char *)tkui_alloc(length + 1);
    if (copy)
    {
        memcpy(copy, text, length + 1);
    }
    status = edit_prepare(copy, model->maximum, model->maximum_utf16, &write->prepared);
    if (status != TKUI_OK)
    {
        tkui_free(write);
        return status;
    }
    write->owner = model;
    *result = write;
    return TKUI_OK;
}

/**
 * @brief Publishes the finished snapshot without subsequent failure points.
 * @param write The prepared record is either NULL; the editor is alive and has not changed since prepare.
 * @return Returns nothing; releases the entry, clears the history and changes of the editor.
 */
void tkui_edit_model_commit_set(tkui_edit_write *write)
{
    if (write)
    {
        tkui_edit_model *model = write->owner;
        if (strcmp(model->current.text, write->prepared.text))
        {
            edit_touch_text(model);
        }
        edit_clear(&model->current);
        edit_clear(&model->undo);
        edit_clear(&model->redo);
        model->current = write->prepared;
        model->modified = 0;
        tkui_free(write);
    }
}

/**
 * @brief Releases the future snapshot without going to the live editor.
 * @param write The prepared record is either NULL; ownership is transferred.
 * @return Returns nothing; the editor state is preserved in full.
 */
void tkui_edit_model_discard_set(tkui_edit_write *write)
{
    if (write)
    {
        edit_clear(&write->prepared);
        tkui_free(write);
    }
}

/**
 * @brief Reads the byte ends of the selection.
 * @param model Borrowed model; not NULL.
 * @param anchor Required output anchor.
 * @param caret Mandatory caret output.
 * @return OK or ARGUMENT without writing.
 */
tkui_status tkui_edit_model_selection(const tkui_edit_model *model, size_t *anchor, size_t *caret)
{
    if (!model || !anchor || !caret)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *anchor = model->current.anchor;
    *caret = model->current.caret;
    return TKUI_OK;
}

/**
 * @brief Sets the selection only on the boundaries of the graph.
 * @param model A modifiable model; not NULL.
 * @param anchor Fixed byte end.
 * @param caret Floating byte end.
 * @return OK or ARGUMENT with the previous boundaries.
 */
tkui_status tkui_edit_model_select(tkui_edit_model *model, size_t anchor, size_t caret)
{
    if (!model || !edit_boundary(&model->current, anchor) || !edit_boundary(&model->current, caret))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    model->current.anchor = anchor;
    model->current.caret = caret;
    return TKUI_OK;
}

/**
 * @brief Counts UTF-16 units in the valid range of the current text.
 * @param model Borrowed live model; not NULL.
 * @param first The initial UTF-8 scalar limit in bytes.
 * @param last A finite scalar limit, not less than first, within the current text.
 * @return The number of non-zero UTF-16 units; the pattern remains unchanged.
 */
static size_t edit_utf16_length(const tkui_edit_model *model, size_t first, size_t last)
{
    return edit_utf16_units(model->current.text, first, last);
}

/**
 * @brief Converts the UTF-16 index to the source graphem byte boundary.
 * @param model Borrowed live model; not NULL.
 * @param requested Non-negative UTF-16 index; after the end is limited by length.
 * @param round_up A non-zero value rounds to the right within the grapheme, zero to the left.
 * @return Byte offset without allocations; empty string returns zero.
 */
static size_t edit_utf16_boundary(const tkui_edit_model *model, size_t requested, int round_up)
{
    size_t index, units = 0;
    const edit_snapshot *current = &model->current;
    if (!requested)
    {
        return 0;
    }
    for (index = 1; index < current->count; ++index)
    {
        units +=
            edit_utf16_length(model, current->boundaries[index - 1], current->boundaries[index]);
        if (requested < units)
        {
            return current->boundaries[round_up ? index : index - 1];
        }
        if (requested == units)
        {
            return current->boundaries[index];
        }
    }
    return current->length;
}

/**
 * @brief Converts UTF-16 highlights to whole grapheme without changing history/text.
 * @param model A live model that can be modified; not NULL.
 * @param anchor UTF-16 fixed end index, limited by length.
 * @param caret UTF-16 floating-end index, limited by length.
 * @return OK or ARGUMENT if NULL; empty cart is rounded to the left.
 */
tkui_status tkui_edit_model_select_utf16(tkui_edit_model *model, size_t anchor, size_t caret)
{
    if (!model)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    model->current.anchor = edit_utf16_boundary(model, anchor, anchor > caret);
    model->current.caret = edit_utf16_boundary(model, caret, caret > anchor);
    return TKUI_OK;
}

/**
 * @brief Converts directed graphemic byte offsets to UTF-16 indexes.
 * @param model Borrowed live model; not NULL.
 * @param anchor Required separate anchor output; saved in case of error.
 * @param caret A separate carriage output is required; saved in case of error.
 * @return OK or ARGUMENT on NULL/match output; no allocations.
 */
tkui_status tkui_edit_model_selection_utf16(const tkui_edit_model *model,
                                            size_t *anchor,
                                            size_t *caret)
{
    if (!model || !anchor || !caret || anchor == caret)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *anchor = edit_utf16_length(model, 0, model->current.anchor);
    *caret = edit_utf16_length(model, 0, model->current.caret);
    return TKUI_OK;
}

/**
 * @brief Moves the logical cart with the selection being saved or collapsed.
 * @param model A modifiable model; not NULL.
 * @param direction -1 or +1.
 * @param extend A non-zero value stores the anchor.
 * @return OK or ARGUMENT.
 */
tkui_status tkui_edit_model_move(tkui_edit_model *model, int direction, int extend)
{
    edit_snapshot *current;
    size_t position;
    if (!model || (direction != -1 && direction != 1))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    current = &model->current;
    if (!extend && current->anchor != current->caret)
    {
        int choose_anchor =
            direction < 0 ? current->anchor < current->caret : current->anchor > current->caret;
        position = choose_anchor ? current->anchor : current->caret;
    }
    else
    {
        position = direction < 0
                       ? tkui_grapheme_previous(current->boundaries, current->count, current->caret)
                       : tkui_grapheme_next(current->boundaries, current->count, current->caret);
    }
    current->caret = position;
    if (!extend)
    {
        current->anchor = position;
    }
    return TKUI_OK;
}

/**
 * @brief Replaces the selected range with input.
 * @param model A modifiable model; not NULL.
 * @param text Copyable UTF-8 with zero; not NULL.
 * @return OK or error; read-only returns VALIDATION.
 */
tkui_status tkui_edit_model_insert(tkui_edit_model *model, const char *text)
{
    size_t first, last;
    if (!model || !text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->read_only)
    {
        return TKUI_ERROR_VALIDATION;
    }
    first = model->current.anchor;
    last = model->current.caret;
    if (first > last)
    {
        size_t temporary = first;
        first = last;
        last = temporary;
    }
    return edit_replace(model, first, last, text);
}

/**
 * @brief Removes a selection or adjacent graphema without first modifying the selection.
 * @param model A modifiable model; not NULL.
 * @param direction -1 for Backspace, +1 for Delete.
 * @return OK or error with the previous state.
 */
tkui_status tkui_edit_model_delete(tkui_edit_model *model, int direction)
{
    edit_snapshot *current;
    size_t first, last;
    if (!model || (direction != -1 && direction != 1))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->read_only)
    {
        return TKUI_ERROR_VALIDATION;
    }
    current = &model->current;
    if (current->anchor != current->caret)
    {
        return tkui_edit_model_insert(model, "");
    }
    first = last = current->caret;
    if (direction < 0)
    {
        first = tkui_grapheme_previous(current->boundaries, current->count, first);
    }
    else
    {
        last = tkui_grapheme_next(current->boundaries, current->count, last);
    }
    return edit_replace(model, first, last, "");
}

/**
 * @brief Changes the availability of user changes.
 * @param model The model to be changed is either NULL.
 * @param read_only A non-zero value prevents user modification.
 * @return Returns nothing; text and history are preserved.
 */
void tkui_edit_model_read_only(tkui_edit_model *model, int read_only)
{
    if (model)
    {
        model->read_only = read_only != 0;
    }
}

/**
 * @brief Checks for prohibition of editing without changing the state.
 * @param model Borrowed model or NULL.
 * @return 1 for read-only or NULL, otherwise 0.
 */
int tkui_edit_model_is_read_only(const tkui_edit_model *model)
{
    return !model || model->read_only;
}

/**
 * @brief Changes the mask/export policy without changing the text and history.
 * @param model The model to be changed is either NULL.
 * @param password A non-zero value includes password.
 * @return It returns nothing; the text getter remains a programmatic access to the original.
 */
void tkui_edit_model_password(tkui_edit_model *model, int password)
{
    if (model)
    {
        model->password = password != 0;
    }
}

/**
 * @brief Returns the password policy for the view and export adapter.
 * @param model Borrowed model or NULL.
 * @return 1 for password/NULL, otherwise 0.
 */
int tkui_edit_model_is_password(const tkui_edit_model *model)
{
    return !model || model->password;
}

/**
 * @brief Changes units and length limit without allocations, removing the integer suffix of the graph.
 * @param model A modifiable model; not NULL.
 * @param maximum New limit from 0 to 65536.
 * @param utf16 A non-zero value selects UTF-16 units, zero selects Unicode scalars.
 * @return OK or ARGUMENT without changing the state; read-only does not prevent the configuration.
 */
static tkui_status edit_set_maximum(tkui_edit_model *model, size_t maximum, int utf16)
{
    size_t offset, retained;
    if (!model || maximum > 65536)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (maximum == model->maximum && utf16 == model->maximum_utf16)
    {
        return TKUI_OK;
    }
    offset = utf16 ? edit_utf16_prefix(model->current.text, maximum)
                   : edit_scalar_offset(model->current.text, maximum);
    retained = tkui_grapheme_previous(model->current.boundaries, model->current.count, offset + 1);
    if (retained < model->current.length)
    {
        edit_touch_text(model);
        /* The program configuration does not create an Undo that would return a forbidden suffix. */
        model->current.text[retained] = 0;
        model->current.length = retained;
        while (model->current.boundaries[model->current.count - 1] > retained)
        {
            --model->current.count;
        }
        if (model->current.anchor > retained)
        {
            model->current.anchor = retained;
        }
        if (model->current.caret > retained)
        {
            model->current.caret = retained;
        }
        model->modified = 0;
    }
    if (maximum < model->maximum || utf16 != model->maximum_utf16)
    {
        tkui_edit_model_clear_history(model);
    }
    model->maximum = maximum;
    model->maximum_utf16 = utf16;
    return TKUI_OK;
}

/**
 * @brief Selects a limit in Unicode scalars with a cropping of the current value to integers by a graph.
 * @param model Modifiable model; not NULL, read-only does not prevent configuration.
 * @param maximum The number of scalars is 0..65536.
 * @return OK or ARGUMENT; change/decrease units clears history, no allocations.
 */
tkui_status tkui_edit_model_set_maximum(tkui_edit_model *model, size_t maximum)
{
    return edit_set_maximum(model, maximum, 0);
}

/**
 * @brief Selects the UTF-16 limit; the subsequent set/insert preserves the maximum prefix allowed.
 * @param model Modifiable model; not NULL, read-only does not prevent configuration.
 * @param maximum The number of UTF-16 units is 0..65536; the total UTF-8 byte limit remains 65536.
 * @return OK or ARGUMENT; current text is reduced to graphs, changing units clears history.
 */
tkui_status tkui_edit_model_set_maximum_utf16(tkui_edit_model *model, size_t maximum)
{
    return edit_set_maximum(model, maximum, 1);
}

/**
 * @brief Reads the current limit in units of the last setter without changing the model.
 * @param model Borrowed model or NULL.
 * @return The limit of scalars is either UTF-16 according to the selected mode, or 0 if NULL.
 */
size_t tkui_edit_model_maximum(const tkui_edit_model *model)
{
    return model ? model->maximum : 0;
}

/**
 * @brief Programmatically sets modified without changing the history.
 * @param model The model to be changed is either NULL.
 * @param modified A non-zero value sets the flag.
 * @return Returns nothing; text and selection are preserved.
 */
void tkui_edit_model_modified(tkui_edit_model *model, int modified)
{
    if (model)
    {
        model->modified = modified != 0;
    }
}

/**
 * @brief Returns modified, including the user explicitly set flag.
 * @param model Borrowed model or NULL.
 * @return 1 if flag set, otherwise 0.
 */
int tkui_edit_model_is_modified(const tkui_edit_model *model)
{
    return model && model->modified;
}

/**
 * @brief Checks for a snapshot of the selected story.
 * @param model Borrowed model or NULL.
 * @param redo A non-zero value selects redo, zero undo.
 * @return 1 if snapshot is available, otherwise 0; read-only does not hide history.
 */
int tkui_edit_model_can_history(const tkui_edit_model *model, int redo)
{
    return model && (redo ? model->redo.text != NULL : model->undo.text != NULL);
}

/**
 * @brief Releases both history snapshots without changing the current state.
 * @param model The model to be changed is either NULL.
 * @return Returns nothing; modified and selection are preserved.
 */
void tkui_edit_model_clear_history(tkui_edit_model *model)
{
    if (model)
    {
        edit_clear(&model->undo);
        edit_clear(&model->redo);
    }
}

/**
 * @brief Moves the snapshot from the history to the current value without allocating memory.
 * @param model A modifiable model; not NULL.
 * @param redo A non-zero value selects redo, a zero value undo.
 * @return OK, either ARGUMENT or VALIDATION in read-only.
 */
static tkui_status edit_history(tkui_edit_model *model, int redo)
{
    edit_snapshot *source, *destination;
    if (!model)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->read_only)
    {
        return TKUI_ERROR_VALIDATION;
    }
    source = redo ? &model->redo : &model->undo;
    destination = redo ? &model->undo : &model->redo;
    if (source->text)
    {
        if (strcmp(model->current.text, source->text))
        {
            edit_touch_text(model);
        }
        edit_clear(destination);
        *destination = model->current;
        model->current = *source;
        memset(source, 0, sizeof(*source));
        model->modified = 1;
    }
    return TKUI_OK;
}

/**
 * @brief Undoes the last text and selection change.
 * @param model A modifiable model; not NULL.
 * @return OK, ARGUMENT or VALIDATION; no allocations.
 */
tkui_status tkui_edit_model_undo(tkui_edit_model *model)
{
    return edit_history(model, 0);
}

/**
 * @brief Redoes the last undone text and selection change.
 * @param model A modifiable model; not NULL.
 * @return OK, ARGUMENT or VALIDATION; no allocations.
 */
tkui_status tkui_edit_model_redo(tkui_edit_model *model)
{
    return edit_history(model, 1);
}

/**
 * @brief Exactly adds a suffix to a non-empty entry at the end and highlights the added part.
 * @param model Live editor, not NULL; read-only prohibits editing.
 * @param suffix Strict single-line UTF-8 with zero, not NULL; current text alias allowed.
 * @param completed Required output: 1 if supplemented, otherwise 0, including errors.
 * @return OK or ARGUMENT/FORMAT/MEMORY/VALIDATION; error saves text/select/undo. Empty
 * input/suffix, selection, carriage not at the end, and merge by graph give a successful no-op.
 * The UTF-16 limit does not truncate the suffix; success saves one undo step to the typed
 * prefix.
 */
tkui_status tkui_edit_model_complete(tkui_edit_model *model, const char *suffix, int *completed)
{
    size_t bytes, prefix;
    char *combined;
    edit_snapshot prepared = { 0 };
    tkui_status status;
    if (!completed)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *completed = 0;
    if (!model || !suffix)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->read_only)
    {
        return TKUI_ERROR_VALIDATION;
    }
    prefix = model->current.length;
    if (!prefix || !*suffix || model->current.anchor != prefix || model->current.caret != prefix)
    {
        return TKUI_OK;
    }
    status = edit_validate(suffix, 65536, 0, &bytes);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (bytes > 65536 - prefix)
    {
        return TKUI_ERROR_FORMAT;
    }
    combined = (char *)tkui_alloc(prefix + bytes + 1);
    if (!combined)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(combined, model->current.text, prefix);
    memcpy(combined + prefix, suffix, bytes + 1);
    status = edit_prepare(combined, model->maximum, model->maximum_utf16, &prepared);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!edit_boundary(&prepared, prefix))
    {
        /* Combining mark/ZWJ should not turn part of the typed grapheme into a highlighted tail. */
        edit_clear(&prepared);
        return TKUI_OK;
    }
    prepared.anchor = prefix;
    prepared.caret = prepared.length;
    edit_clear(&model->undo);
    edit_clear(&model->redo);
    model->undo = model->current;
    model->current = prepared;
    model->modified = 1;
    edit_touch_text(model);
    *completed = 1;
    return TKUI_OK;
}
