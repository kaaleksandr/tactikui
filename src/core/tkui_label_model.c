/** @file tkui_label_model.c @brief Independent ownership of caption and accurate Unicode highlighting. */
#include "tkui_label_model.h"
#include "tkui_label_model_internal.h"
#include "tkui_grapheme.h"
#include "tkui_word.h"
#include "tkui_unicode_internal.h"
#include <tactik/tkui_unicode.h>
#include <string.h>

/** @brief The model owns the line and the map; the selection always lies on the exact borders of the map. */
struct tkui_label_model
{
    char *text;
    size_t bytes, *boundaries, boundary_count;
    size_t anchor, caret;
    uint64_t revision;
    size_t *words, word_count;
};

/** @brief The limit coincides with the portable text renderer. */
enum
{
    LABEL_MAX_BYTES = 65536
};

/**
 * @brief Releases the model, graphem map, and optional lazy word cache.
 * @param model The model to be passed is either NULL.
 * @return Returns nothing; outer strings are not changed.
 */
void tkui_label_model_destroy(tkui_label_model *model)
{
    if (model)
    {
        tkui_free(model->text);
        tkui_free(model->boundaries);
        tkui_free(model->words);
        tkui_free(model);
    }
}

/**
 * @brief Atomarno publishes a new string and graphem map after checking all selections.
 * @param model Changeable reset/live model; not NULL.
 * @param text Copyable UTF-8 with zero up to 65536 bytes; not NULL, own string allowed.
 * @return OK or ARGUMENT/MEMORY/FORMAT; actual replacement will discard the selection.
 */
tkui_status tkui_label_model_set_text(tkui_label_model *model, const char *text)
{
    size_t bytes, count;
    char *copy;
    size_t *boundaries;
    if (!model || !tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    bytes = strlen(text);
    if (bytes > LABEL_MAX_BYTES)
    {
        return TKUI_ERROR_FORMAT;
    }
    if (model->text && strcmp(model->text, text) == 0)
    {
        return TKUI_OK;
    }
    count = tkui_grapheme_boundaries(text, bytes, NULL, 0);
    copy = (char *)tkui_alloc(bytes + 1);
    boundaries = (size_t *)tkui_alloc(count * sizeof(*boundaries));
    if (!copy || !boundaries)
    {
        tkui_free(copy);
        tkui_free(boundaries);
        return TKUI_ERROR_MEMORY;
    }
    memcpy(copy, text, bytes + 1);
    tkui_grapheme_boundaries(text, bytes, boundaries, count);
    tkui_free(model->text);
    tkui_free(model->boundaries);
    model->text = copy;
    model->bytes = bytes;
    model->boundaries = boundaries;
    model->boundary_count = count;
    /* A successful actual substitution cancels the word cache, but does not add set_text allocations. */
    tkui_free(model->words);
    model->words = NULL;
    model->word_count = 0;
    model->anchor = 0;
    model->caret = 0;
    ++model->revision;
    if (!model->revision)
    {
        model->revision = 1;
    }
    return TKUI_OK;
}

/**
 * @brief Creates a model with its own UTF-8 and graphem map.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/FORMAT; callbacks and system services are not called.
 */
tkui_status tkui_label_model_create(const char *text, tkui_label_model **result)
{
    tkui_label_model *model;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (strlen(text) > LABEL_MAX_BYTES)
    {
        return TKUI_ERROR_FORMAT;
    }
    model = (tkui_label_model *)tkui_alloc(sizeof(*model));
    if (!model)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = tkui_label_model_set_text(model, text);
    if (status != TKUI_OK)
    {
        tkui_label_model_destroy(model);
        return status;
    }
    *result = model;
    return TKUI_OK;
}

/**
 * @brief Borrows a line until the next actual replacement/destruction.
 * @param model Borrowed model or NULL.
 * @return The model's own unchangeable string or NULL if NULL model.
 */
const char *tkui_label_model_text(const tkui_label_model *model)
{
    return model ? model->text : NULL;
}

/**
 * @brief Returns the generation of text independent of selection and system resources.
 * @param model Borrowed model or NULL.
 * @return The non-zero counter of actual text substitutions or 0 if NULL.
 */
uint64_t tkui_label_model_revision(const tkui_label_model *model)
{
    return model ? model->revision : 0;
}

/**
 * @brief Checks the exact boundary in the graphem map by binary search.
 * @param model Borrowed live model; not NULL.
 * @param offset The byte offset to check.
 * @return 1 for exact boundary, otherwise 0; does not change the model.
 */
static int label_boundary(const tkui_label_model *model, size_t offset)
{
    size_t first = 0, end = model->boundary_count;
    if (offset > model->bytes)
    {
        return 0;
    }
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (model->boundaries[middle] < offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return first < model->boundary_count && model->boundaries[first] == offset;
}

/**
 * @brief Changes only the checked graphem ends of the directed selection.
 * @param model A live model that can be modified; not NULL.
 * @param anchor Byte limit of the fixed end.
 * @param caret Byte limit of active end; reverse order is allowed.
 * @return OK or ARGUMENT without changing the previous selection.
 */
tkui_status tkui_label_model_select(tkui_label_model *model, size_t anchor, size_t caret)
{
    if (!model || !label_boundary(model, anchor) || !label_boundary(model, caret))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    model->anchor = anchor;
    model->caret = caret;
    return TKUI_OK;
}

/**
 * @brief Copy the directed source UTF-8 boundaries of the selection.
 * @param model Borrowed live model; not NULL.
 * @param anchor Mandatory fixed end output; saved on error.
 * @param caret Mandatory output of the active end; saved on error.
 * @return OK or ARGUMENT if NULL.
 */
tkui_status tkui_label_model_selection(const tkui_label_model *model, size_t *anchor, size_t *caret)
{
    if (!model || !anchor || !caret)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *anchor = model->anchor;
    *caret = model->caret;
    return TKUI_OK;
}

/**
 * @brief Calculates the UTF-16 length of the checked range of the source UTF-8 string.
 * @param model Borrowed live model; not NULL.
 * @param first The initial scalar limit in bytes, no more than last.
 * @param last The finite scalar limit within model->bytes.
 * @return The number of UTF-16 code units; the inner string is always valid.
 */
static size_t label_utf16_length(const tkui_label_model *model, size_t first, size_t last)
{
    size_t units = 0;
    while (first < last)
    {
        uint32_t scalar;
        size_t bytes = tkui_utf8_decode_scalar(
            (const unsigned char *)model->text + first, last - first, &scalar);
        units += scalar > 0xffffu ? 2 : 1;
        first += bytes;
    }
    return units;
}

/**
 * @brief Map the UTF-16 index to the graphem boundary without creating an additional map.
 * @param model Borrowed live model; not NULL.
 * @param requested UTF-16 index, after the end is limited by length.
 * @param round_up A non-zero value expands the boundary to the right, a zero value to the left.
 * @return Byte graphem boundary; zero for start/empty text.
 */
static size_t label_utf16_boundary(const tkui_label_model *model, size_t requested, int round_up)
{
    size_t index, units = 0;
    if (!requested)
    {
        return 0;
    }
    for (index = 1; index < model->boundary_count; ++index)
    {
        units += label_utf16_length(model, model->boundaries[index - 1], model->boundaries[index]);
        if (requested < units)
        {
            return model->boundaries[round_up ? index : index - 1];
        }
        if (requested == units)
        {
            return model->boundaries[index];
        }
    }
    return model->bytes;
}

/**
 * @brief Converts the directed UTF-16 highlight to the entire source grapheme.
 * @param model A live model that can be modified; not NULL.
 * @param anchor Non-negative anchor index UTF-16, limited by length.
 * @param caret Non-negative active end index UTF-16, is limited by length.
 * @return OK without allocations or ARGUMENT with NULL; empty cart is rounded to the left.
 */
tkui_status tkui_label_model_select_utf16(tkui_label_model *model, size_t anchor, size_t caret)
{
    if (!model)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    model->anchor = label_utf16_boundary(model, anchor, anchor > caret);
    model->caret = label_utf16_boundary(model, caret, caret > anchor);
    return TKUI_OK;
}

/**
 * @brief Converts the current directed byte boundaries to UTF-16 indexes.
 * @param model Borrowed live model; not NULL.
 * @param anchor Required separate UTF-16 anchor output; saved on error.
 * @param caret Required separate output of active end UTF-16; saved on error.
 * @return OK without allocations or ARGUMENT if output is NULL/match.
 */
tkui_status tkui_label_model_selection_utf16(const tkui_label_model *model,
                                             size_t *anchor,
                                             size_t *caret)
{
    if (!model || !anchor || !caret || anchor == caret)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *anchor = label_utf16_length(model, 0, model->anchor);
    *caret = label_utf16_length(model, 0, model->caret);
    return TKUI_OK;
}

/**
 * @brief Copy selected source bytes in logical order without clipboard/allotments.
 * @param model Borrowed live model; not NULL.
 * @param buffer Output without intersection with the model or NULL for size request.
 * @param capacity Output capacity in bytes, including zero; short buffer is retained.
 * @return Required bytes with zero, 1 for empty selection, 0 for NULL model.
 */
size_t tkui_label_model_selected_text(const tkui_label_model *model, char *buffer, size_t capacity)
{
    size_t first, last, required;
    if (!model)
    {
        return 0;
    }
    first = model->anchor < model->caret ? model->anchor : model->caret;
    last = model->anchor > model->caret ? model->anchor : model->caret;
    required = last - first + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, model->text + first, required - 1);
        buffer[required - 1] = 0;
    }
    return required;
}

/**
 * @brief Lazyly creates a cache of common word/grapheme boundaries after successfully checking all allocations.
 * @param model A live model that can be modified; not NULL.
 * @return OK or MEMORY; failure does not change text/selection/generation, no partial caches.
 */
static tkui_status label_words(tkui_label_model *model)
{
    size_t count, index, grapheme = 0, written = 0;
    size_t *words;
    if (model->words)
    {
        return TKUI_OK;
    }
    count = tkui_word_boundaries(model->text, model->bytes, NULL, 0);
    words = (size_t *)tkui_alloc(count * sizeof(*words));
    if (!words)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_word_boundaries(model->text, model->bytes, words, count);
    for (index = 0; index < count; ++index)
    {
        while (grapheme + 1 < model->boundary_count && model->boundaries[grapheme] < words[index])
        {
            ++grapheme;
        }
        if (model->boundaries[grapheme] == words[index])
        {
            /* UI never receives a word whose boundary divides an already accepted grapheme. */
            words[written++] = words[index];
        }
    }
    model->words = words;
    model->word_count = written;
    return TKUI_OK;
}

/**
 * @brief Borrows the prepared map without passing ownership of the model to the backend.
 * @param model A live model that can be modified; not NULL.
 * @param boundaries Mandatory card exit before actual text replacement/destroy.
 * @param count Mandatory output of the number of elements; both outputs are saved in case of error.
 * @return OK or ARGUMENT/MEMORY; selection/generation remains unchanged.
 */
tkui_status tkui_label_model_word_map(tkui_label_model *model,
                                      const size_t **boundaries,
                                      size_t *count)
{
    tkui_status status;
    if (!model || !boundaries || !count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_words(model);
    if (status == TKUI_OK)
    {
        *boundaries = model->words;
        *count = model->word_count;
    }
    return status;
}

/**
 * @brief Returns the unchangeable logical segment of the label with lazy map preparation.
 * @param model A live model that can be modified; not NULL.
 * @param offset The graphem's initial boundary; at the end the previous segment is selected.
 * @param first Mandatory start output, separate from last; saved on error.
 * @param last Mandatory end output, saved on error.
 * @return OK or ARGUMENT/MEMORY; selection and text generation are saved.
 * @note The map must contain at least a boundary of 0, including for an empty row.
 */
tkui_status tkui_label_model_word_range(tkui_label_model *model,
                                        size_t offset,
                                        size_t *first,
                                        size_t *last)
{
    tkui_status status;
    size_t low = 0, end;
    if (!model || !first || !last || first == last || !label_boundary(model, offset))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_words(model);
    if (status != TKUI_OK)
    {
        return status;
    }
    end = model->word_count;
    if (!end)
    {
        /* Even an empty row has a limit of 0; we do not allow low - 1 for an empty map. */
        return TKUI_ERROR_ARGUMENT;
    }
    while (low < end)
    {
        size_t middle = low + (end - low) / 2;
        if (model->words[middle] <= offset)
        {
            low = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    if (low == model->word_count && low > 1)
    {
        --low;
    }
    *first = model->words[low ? low - 1 : 0];
    *last = model->words[low < model->word_count ? low : low - 1];
    return TKUI_OK;
}

/**
 * @brief Finds the adjacent source word boundary on the cached map without changing the selection.
 * @param model A live model that can be modified; not NULL.
 * @param offset The source graphem boundary.
 * @param direction -1 or +1 in logical order.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT/MEMORY; outer edges are preserved, spaces are not omitted.
 */
tkui_status tkui_label_model_word_move(tkui_label_model *model,
                                       size_t offset,
                                       int direction,
                                       size_t *result)
{
    tkui_status status;
    if (!model || !result || (direction != -1 && direction != 1) || !label_boundary(model, offset))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_words(model);
    if (status == TKUI_OK)
    {
        *result = direction < 0 ? tkui_grapheme_previous(model->words, model->word_count, offset)
                                : tkui_grapheme_next(model->words, model->word_count, offset);
    }
    return status;
}
