/** @file tkui_combo_search.c @brief Cyclic search by cumulative Unicode prefix. */
#include "tkui_combo_search.h"
#include "tkui_case_fold_internal.h"
#include "tkui_unicode_internal.h"
#include <string.h>

/**
 * @brief Cleans the state of a sequence without owning the resources.
 * @param search Record is either NULL.
 * @return Returns nothing; the record becomes null.
 */
void tkui_core_prefix_search_reset(tkui_prefix_search *search)
{
    if (search)
    {
        memset(search, 0, sizeof(*search));
    }
}

/**
 * @brief Preserves the previous ComboBox reset interface over the common algorithm.
 * @param search The editable record is either NULL.
 * @return Returns nothing; the record becomes null.
 */
void tkui_core_combo_search_reset(tkui_combo_search *search)
{
    tkui_core_prefix_search_reset(search);
}

/**
 * @brief Compares the beginning of the UTF-8 caption with the prefix scalars already given.
 * @param text A valid UTF-8 caption with a zero, not a NULL.
 * @param search A non-empty prefix with length up to 63, not NULL.
 * @return 1 if match, otherwise 0; does not allocate memory or change inputs.
 */
static int matches(const char *text, const tkui_prefix_search *search)
{
    size_t remaining = strlen(text), offset = 0;
    unsigned index;
    for (index = 0; index < search->length; ++index)
    {
        uint32_t scalar;
        size_t bytes =
            tkui_utf8_decode_scalar((const unsigned char *)text + offset, remaining, &scalar);
        if (!bytes || tkui_core_case_fold(scalar) != search->prefix[index])
        {
            return 0;
        }
        offset += bytes;
        remaining -= bytes;
    }
    return 1;
}

/**
 * @brief Goes through the list once and returns to the first item.
 * @param context Borrowed valid tkui_prefix_source, not NULL.
 * @param search A non-empty prefix, not NULL.
 * @param start Verified initial index.
 * @param result Required output of first match or -1.
 * @return OK; does not change the source or allocate memory.
 */
static tkui_status find(void *context, const tkui_prefix_search *search, int start, int *result)
{
    const tkui_prefix_source *source = (const tkui_prefix_source *)context;
    int index = start;
    int visited;
    *result = -1;
    for (visited = 0; visited < source->count; ++visited)
    {
        const char *text = source->text(source->context, index);
        if (text && matches(text, search))
        {
            *result = index;
            return TKUI_OK;
        }
        index = index == source->count - 1 ? 0 : index + 1;
    }
    return TKUI_OK;
}

/**
 * @brief Normalizes the start of the cyclic search and checks the result of the provider.
 * @param query Verified provider, not NULL.
 * @param search Non-empty borrowed prefix, not NULL.
 * @param start Starting index; -1/count indicates the start of the model.
 * @param result Required output; -1 if empty model or no match.
 * @return OK or callback/index error; search is not changed.
 */
static tkui_status query_find(const tkui_prefix_query *query,
                              const tkui_prefix_search *search,
                              int start,
                              int *result)
{
    tkui_status status;
    *result = -1;
    if (!query->count)
    {
        return TKUI_OK;
    }
    status =
        query->find(query->context, search, start < 0 || start >= query->count ? 0 : start, result);
    if (status == TKUI_OK && (*result < -1 || *result >= query->count))
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    return status;
}

/**
 * @brief Appends a character to the prefix candidate and publishes after successful search.
 * @param search Null/live record, not NULL; lengths from 63 are discarded.
 * @param query Borrowed provider with find and count from zero, not NULL.
 * @param current Index -1..count-1; other values are ignored.
 * @param character Scalar above the gap, except DEL; others are ignored.
 * @param now Monotonic milliseconds; clock backs and pauses longer than 1000ms drop the prefix.
 * @param result Required output; -1 if no match or error.
 * @return OK or error saving search; no allocations and read strings.
 */
tkui_status tkui_core_prefix_search_query(tkui_prefix_search *search,
                                          const tkui_prefix_query *query,
                                          int current,
                                          uint32_t character,
                                          uint64_t now,
                                          int *result)
{
    tkui_prefix_search candidate;
    tkui_status status;
    int start, found;
    if (result)
    {
        *result = -1;
    }
    if (!search || !query || !query->find || query->count < 0 || current < -1 ||
        current >= query->count || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (character <= 0x20 || character == 0x7f || character > 0x10ffff ||
        (character >= 0xd800 && character <= 0xdfff))
    {
        return TKUI_OK;
    }
    candidate = *search;
    if (!query->count || candidate.revision != query->revision || now < candidate.last_input ||
        now - candidate.last_input > 1000 || candidate.length >= 63)
    {
        candidate.length = 0;
    }
    start = candidate.length ? current : current + 1;
    candidate.prefix[candidate.length++] = tkui_core_case_fold(character);
    candidate.last_input = now;
    candidate.revision = query->revision;
    status = query_find(query, &candidate, start, &found);
    if (status == TKUI_OK && found < 0 && candidate.length > 1)
    {
        /* Letter repeat cycles to the next match after the current one. */
        candidate.length = 1;
        candidate.prefix[0] = tkui_core_case_fold(character);
        status = query_find(query, &candidate, current + 1, &found);
    }
    if (status == TKUI_OK)
    {
        *search = candidate;
        *result = found;
    }
    return status;
}

/**
 * @brief Connects sequential caption reading to the common prefix algorithm.
 * @param search Null/live record with length up to 63, not NULL.
 * @param source Source with non-negative count and required text; not NULL.
 * @param current Index -1..count-1; other values do not change the state.
 * @param character Scalar above space except DEL; invalid input is ignored.
 * @param now Monotone milliseconds; timeout strictly greater than 1000ms.
 * @return The found index is either -1; the choice and model remain unchanged.
 */
int tkui_core_prefix_search_character(tkui_prefix_search *search,
                                      const tkui_prefix_source *source,
                                      int current,
                                      uint32_t character,
                                      uint64_t now)
{
    tkui_prefix_query query;
    int result = -1;
    if (!source || !source->text)
    {
        return -1;
    }
    query.context = (void *)source;
    query.find = find;
    query.count = source->count;
    query.revision = source->revision;
    tkui_core_prefix_search_query(search, &query, current, character, now, &result);
    return result;
}

/**
 * @brief Reads the ComboBox caption without transferring ownership.
 * @param context Borrowing valid model, not NULL.
 * @param index Checked index 0..count-1.
 * @return Strict UTF-8, belonging to the model before it is changed.
 */
static const char *combo_text(const void *context, int index)
{
    return ((const tkui_combo_model *)context)->items[index].text;
}

/**
 * @brief Apply the general search to your own ComboBox model without changing the selection.
 * @param search Null/live record, not NULL.
 * @param model Borrowing valid model, not NULL.
 * @param current Index -1..count-1; other values are rejected.
 * @param character Unicode scalar above space except DEL; incorrect input is ignored.
 * @param now Monotone milliseconds with a timeout strictly greater than 1000ms.
 * @return Index either -1; error saves record, model does not change.
 */
int tkui_core_combo_search_character(tkui_combo_search *search,
                                     const tkui_combo_model *model,
                                     int current,
                                     uint32_t character,
                                     uint64_t now)
{
    tkui_prefix_source source;
    if (!model)
    {
        return -1;
    }
    source.context = model;
    source.text = combo_text;
    source.count = model->count;
    source.revision = model->revision;
    return tkui_core_prefix_search_character(search, &source, current, character, now);
}
