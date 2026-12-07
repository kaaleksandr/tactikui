/** @file tkui_data_payload.c @brief Full control of classic/UTF-8 package without windows and callbacks. */
#include "tkui_data_payload.h"
#include <stdint.h>
#include <string.h>
#include <wchar.h>

/** @brief A verified description of a single entry record; the strings are borrowed only until the create return. */
typedef struct payload_source
{
    const wchar_t *wide;
    const char *utf8;
    size_t wide_capacity, utf8_capacity;
    int index;
    tkui_list_view_item_id item_id;
} payload_source;

/**
 * @brief Reads metadata and checks Unicode/full sizes without re-allocating.
 * @param items The borrowed array of the required type, containing the position record, is not NULL.
 * @param position Existing index of the input array, non-negative.
 * @param utf8 A non-zero value is chosen by tkui_drag_item_utf8, zero by tkui_drag_item.
 * @param source Required output of the borrowed record with capacities, including terminating NULs.
 * @return One with full text allowed and both forms presenting sizes, otherwise zero.
 */
static int payload_read(const void *items, int position, int utf8, payload_source *source)
{
    size_t length;
    source->wide = NULL;
    source->utf8 = NULL;
    if (utf8)
    {
        const tkui_drag_item_utf8 *item = &((const tkui_drag_item_utf8 *)items)[position];
        if (!item->text)
        {
            return 0;
        }
        source->index = item->index;
        source->item_id = item->item_id;
        source->utf8 = item->text;
        source->wide_capacity = tkui_utf8_to_wide(item->text, NULL, 0);
        if (!source->wide_capacity)
        {
            return 0;
        }
        length = strlen(item->text);
        if (length == SIZE_MAX)
        {
            return 0;
        }
        source->utf8_capacity = length + 1;
    }
    else
    {
        const tkui_drag_item *item = &((const tkui_drag_item *)items)[position];
        if (!item->text)
        {
            return 0;
        }
        source->index = item->index;
        source->item_id = item->item_id;
        source->wide = item->text;
        source->utf8_capacity = tkui_wide_to_utf8(item->text, NULL, 0);
        if (!source->utf8_capacity)
        {
            return 0;
        }
        length = wcslen(item->text);
        if (length == SIZE_MAX)
        {
            return 0;
        }
        source->wide_capacity = length + 1;
    }
    return source->wide_capacity <= SIZE_MAX / sizeof(wchar_t);
}

/**
 * @brief Copy one fully validated record to both custom forms of the package.
 * @param payload Partially created owner package with null arrays, not NULL.
 * @param position The existing index of both output arrays.
 * @param source A borrowed checked record with fixed strings and sizes, not NULL.
 * @return OK or MEMORY/ARGUMENT; any partial strings already belong to release.
 */
static tkui_status payload_copy(tkui_data_payload *payload,
                                int position,
                                const payload_source *source)
{
    wchar_t *wide;
    char *utf8;
    size_t actual;
    wide = (wchar_t *)tkui_alloc(source->wide_capacity * sizeof(*wide));
    payload->items[position].text = wide;
    if (!wide)
    {
        return TKUI_ERROR_MEMORY;
    }
    utf8 = (char *)tkui_alloc(source->utf8_capacity);
    payload->items_utf8[position].text = utf8;
    if (!utf8)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (source->utf8)
    {
        memcpy(utf8, source->utf8, source->utf8_capacity);
        actual = tkui_utf8_to_wide(source->utf8, wide, source->wide_capacity);
        if (actual != source->wide_capacity)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    else
    {
        memcpy(wide, source->wide, source->wide_capacity * sizeof(*wide));
        actual = tkui_wide_to_utf8(source->wide, utf8, source->utf8_capacity);
        if (actual != source->utf8_capacity)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    payload->items[position].index = source->index;
    payload->items_utf8[position].index = source->index;
    payload->items[position].item_id = source->item_id;
    payload->items_utf8[position].item_id = source->item_id;
    return TKUI_OK;
}

/**
 * @brief Creates one unchangeable packet before publishing the caller result.
 * @param items The borrowed count array of records of the selected type or NULL for error.
 * @param count A positive number of existing records; checked before bypassing the array.
 * @param primary Index of the main item 0..count-1.
 * @param utf8 A non-zero value selects the tkui_drag_item_utf8 entry, zero is tkui_drag_item.
 * @param result Mandatory independent exit of possession; unchanged until complete success.
 * @return OK or ARGUMENT/MEMORY; each failure frees all prepared resources.
 */
static tkui_status payload_create(
    const void *items, int count, int primary, int utf8, tkui_data_payload **result)
{
    tkui_data_payload *payload;
    payload_source source;
    tkui_status status = TKUI_OK;
    int position;
    if (!result || !items || count < 1 || primary < 0 || primary >= count ||
        (size_t)count > SIZE_MAX / sizeof(tkui_drag_item) ||
        (size_t)count > SIZE_MAX / sizeof(tkui_drag_item_utf8))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* Late-line error has priority over OOM: no memory is needed until all input is checked. */
    for (position = 0; position < count; ++position)
    {
        if (!payload_read(items, position, utf8, &source))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    payload = (tkui_data_payload *)tkui_alloc(sizeof(*payload));
    if (!payload)
    {
        return TKUI_ERROR_MEMORY;
    }
    payload->references = 1;
    payload->count = count;
    payload->primary = primary;
    payload->items = (tkui_drag_item *)tkui_alloc((size_t)count * sizeof(*payload->items));
    payload->items_utf8 =
        (tkui_drag_item_utf8 *)tkui_alloc((size_t)count * sizeof(*payload->items_utf8));
    if (!payload->items || !payload->items_utf8)
    {
        status = TKUI_ERROR_MEMORY;
    }
    for (position = 0; position < count && status == TKUI_OK; ++position)
    {
        /* The caller does not change the inputs until return; recalculation does not store the temporary size array. */
        if (!payload_read(items, position, utf8, &source))
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        else
        {
            status = payload_copy(payload, position, &source);
        }
    }
    if (status != TKUI_OK)
    {
        tkui_data_payload_release(payload);
        return status;
    }
    *result = payload;
    return TKUI_OK;
}

/**
 * @brief Copy the tested classic package and create both custom text forms.
 * @param items Invariant until returned count array of records, not NULL; text of each item is
 *     not NULL. wchar_t=2 contains UTF-16, wchar_t=4 — Unicode scalars; metadata is copied
 *     without restrictions.
 * @param count A positive number of existing records with the represented array sizes.
 * @param primary The main item index is 0..count-1, independent of the index/item_id metadata.
 * @param result Requires independent exit of the new owner reference; the previous ownership is not removed.
 * @return OK with references=1 or ARGUMENT/MEMORY without changing the result and inputs. An
 *     existing package can be used as input by saving its reference before returning.
 */
tkui_status tkui_data_payload_create(const tkui_drag_item *items,
                                     int count,
                                     int primary,
                                     tkui_data_payload **result)
{
    return payload_create(items, count, primary, 0, result);
}

/**
 * @brief Copy the checked UTF-8 package and create independent classic strings.
 * @param items Invariant until returned count array of records, not NULL; text is strict UTF-8
 *     with zero. Empty strings are allowed, NULL is rejected; index/item_id metadata is copied
 *     without restrictions.
 * @param count A positive number of existing records with the represented array sizes.
 * @param primary Index of the main item 0..count-1 in both arrays being created.
 * @param result Requires independent exit of the new owner reference; the previous ownership is not removed.
 * @return OK with references=1 or ARGUMENT/MEMORY without changing the result and inputs. All
 *     Unicode is checked before allocations; classic uses the platform wchar_t.
 */
tkui_status tkui_data_payload_create_utf8(const tkui_drag_item_utf8 *items,
                                          int count,
                                          int primary,
                                          tkui_data_payload **result)
{
    return payload_create(items, count, primary, 1, result);
}

/**
 * @brief Adds a reference to unchangeable strings without allocations and system calls.
 * @param payload A live packet or NULL; the caller synchronizes access to the link counter.
 * @return Unit after references increase, zero without change at NULL, zero or SIZE_MAX.
 */
int tkui_data_payload_retain(tkui_data_payload *payload)
{
    if (!payload || !payload->references || payload->references == SIZE_MAX)
    {
        return 0;
    }
    ++payload->references;
    return 1;
}

/**
 * @brief Releases one link and after the last link, removes both custom forms of the package.
 * @param payload The live link passed is either NULL; the zero counter is not changed. After
 *     the last link the pointer is invalid; the caller does not call release again.
 * @return Nothing is returned; source strings, widgets, and user data are not released.
 */
void tkui_data_payload_release(tkui_data_payload *payload)
{
    int position;
    if (!payload || !payload->references)
    {
        return;
    }
    --payload->references;
    if (payload->references)
    {
        return;
    }
    for (position = 0; position < payload->count; ++position)
    {
        if (payload->items)
        {
            tkui_free((void *)payload->items[position].text);
        }
        if (payload->items_utf8)
        {
            tkui_free((void *)payload->items_utf8[position].text);
        }
    }
    tkui_free(payload->items);
    tkui_free(payload->items_utf8);
    tkui_free(payload);
}
