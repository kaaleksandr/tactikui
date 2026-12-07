/** @file tkui_event_snapshot.c @brief Owning snapshots of public events without a window system. */
#include "tactik/tkui_utf8_types.h"
#include "tactik/tkui_unicode.h"
#include <stdint.h>
#include <string.h>

/** @brief The snapshot store is independent of the user-modified event fields. */
typedef struct event_storage
{
    char *text;
    tkui_drag_item_utf8 *items;
    int count;
} event_storage;

/**
 * @brief Releases independent strings of the event snapshot.
 * @param snapshot Null or previously received snapshot; NULL is allowed.
 * @return Returns nothing; source/data does not release.
 */
void tkui_event_snapshot_clear_utf8(tkui_event_snapshot_utf8 *snapshot)
{
    if (snapshot)
    {
        event_storage *storage = (event_storage *)snapshot->storage;
        if (storage)
        {
            int index;
            for (index = 0; index < storage->count; ++index)
            {
                tkui_free((void *)storage->items[index].text);
            }
            tkui_free(storage->items);
            tkui_free(storage->text);
            tkui_free(storage);
        }
        memset(snapshot, 0, sizeof(*snapshot));
    }
}

/**
 * @brief Copy the platform string to independent strict UTF-8, keeping NULL.
 * @param text Borrowed wchar_t with zero or NULL; UTF-16 or scalars by the size of wchar_t.
 * @param output Required custom result address for tkui_free; reset before work.
 * @return OK, ARGUMENT if Unicode or MEMORY is incorrect; ownership is passed on success.
 */
static tkui_status event_copy_wide(const wchar_t *text, char **output)
{
    size_t count;
    *output = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    count = tkui_wide_to_utf8(text, NULL, 0);
    if (!count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *output = (char *)tkui_alloc(count);
    if (!*output)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_wide_to_utf8(text, *output, count);
    return TKUI_OK;
}

/**
 * @brief Copy the wchar_t event strings and the entire migration package to an independent UTF-8 snapshot.
 * @param event Required event; wchar_t strings live until returned, UTF-16 at sizeof(wchar_t)=2
 *     or Unicode scalars at sizeof(wchar_t)=4; NULL text is saved.
 * @param snapshot Requires a zero or previous snapshot; error preserves it.
 * @return TKUI_OK or encoding/memory error; source/data remains borrowed.
 */
tkui_status tkui_event_snapshot_copy_utf8(const tkui_event *event,
                                          tkui_event_snapshot_utf8 *snapshot)
{
    tkui_event_snapshot_utf8 next = { 0 };
    event_storage *storage;
    tkui_status status;
    int index;
    if (!event || !snapshot || event->drag_item_count < 0 ||
        (event->drag_item_count && !event->drag_items) ||
        (size_t)event->drag_item_count > SIZE_MAX / sizeof(tkui_drag_item_utf8))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* Checking all Unicode before allocations: late error is not masked by memory failure. */
    if (event->text && !tkui_wide_to_utf8(event->text, NULL, 0))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = 0; index < event->drag_item_count; ++index)
    {
        const wchar_t *text = event->drag_items[index].text;
        if (text && !tkui_wide_to_utf8(text, NULL, 0))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    storage = (event_storage *)tkui_alloc(sizeof(*storage));
    if (!storage)
    {
        return TKUI_ERROR_MEMORY;
    }
    next.storage = storage;
    status = event_copy_wide(event->text, &storage->text);
    if (status == TKUI_OK && event->drag_item_count)
    {
        storage->items = (tkui_drag_item_utf8 *)tkui_alloc((size_t)event->drag_item_count *
                                                           sizeof(*storage->items));
        if (!storage->items)
        {
            status = TKUI_ERROR_MEMORY;
        }
        else
        {
            storage->count = event->drag_item_count;
        }
    }
    for (index = 0; status == TKUI_OK && index < storage->count; ++index)
    {
        storage->items[index].index = event->drag_items[index].index;
        storage->items[index].item_id = event->drag_items[index].item_id;
        status =
            event_copy_wide(event->drag_items[index].text, (char **)&storage->items[index].text);
    }
    if (status != TKUI_OK)
    {
        tkui_event_snapshot_clear_utf8(&next);
        return status;
    }
    next.event.type = event->type;
    next.event.source = event->source;
    next.event.value = event->value;
    next.event.cancel = event->cancel;
    next.event.date = event->date;
    next.event.handled = event->handled;
    next.event.index = event->index;
    next.event.data = event->data;
    next.event.time = event->time;
    next.event.has_value = event->has_value;
    next.event.column = event->column;
    next.event.item_id = event->item_id;
    next.event.drag_source_id = event->drag_source_id;
    next.event.drag_x = event->drag_x;
    next.event.drag_y = event->drag_y;
    next.event.drag_item_count = event->drag_item_count;
    next.event.text = storage->text;
    next.event.drag_items = storage->items;
    tkui_event_snapshot_clear_utf8(snapshot);
    *snapshot = next;
    return TKUI_OK;
}

/**
 * @brief Copy the validated UTF-8 string, keeping NULL.
 * @param text A borrowed string with zero or NULL.
 * @param output Mandatory address of the owner result for tkui_free.
 * @return TKUI_OK or encoding/memory error; error sets NULL.
 */
static tkui_status event_copy_bytes(const char *text, char **output)
{
    size_t count;
    *output = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    if (!tkui_utf8_to_wide(text, NULL, 0))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    count = strlen(text) + 1;
    *output = (char *)tkui_alloc(count);
    if (!*output)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(*output, text, count);
    return TKUI_OK;
}

/**
 * @brief Saves the UTF-8 event after completion of the callback with an independent copy of all strings.
 * @param event Required borrowed event; strings are checked as strict UTF-8.
 * @param snapshot Zero or previous snapshot; error saves previous data.
 * @return TKUI_OK or argument/memory error; source/data remain borrowed.
 */
tkui_status tkui_event_snapshot_clone_utf8(const tkui_event_utf8 *event,
                                           tkui_event_snapshot_utf8 *snapshot)
{
    tkui_event_snapshot_utf8 next = { 0 };
    event_storage *storage;
    tkui_status status;
    int index;
    if (!event || !snapshot || event->drag_item_count < 0 ||
        (event->drag_item_count && !event->drag_items) ||
        (size_t)event->drag_item_count > SIZE_MAX / sizeof(tkui_drag_item_utf8))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* Until the last row is checked, the previous snapshot and allocation counter remain unchanged. */
    if (event->text && !tkui_utf8_to_wide(event->text, NULL, 0))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = 0; index < event->drag_item_count; ++index)
    {
        const char *text = event->drag_items[index].text;
        if (text && !tkui_utf8_to_wide(text, NULL, 0))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    storage = (event_storage *)tkui_alloc(sizeof(*storage));
    if (!storage)
    {
        return TKUI_ERROR_MEMORY;
    }
    next.storage = storage;
    next.event = *event;
    status = event_copy_bytes(event->text, &storage->text);
    if (status == TKUI_OK && event->drag_item_count)
    {
        storage->items = (tkui_drag_item_utf8 *)tkui_alloc((size_t)event->drag_item_count *
                                                           sizeof(*storage->items));
        if (!storage->items)
        {
            status = TKUI_ERROR_MEMORY;
        }
        else
        {
            storage->count = event->drag_item_count;
        }
    }
    for (index = 0; status == TKUI_OK && index < storage->count; ++index)
    {
        storage->items[index].index = event->drag_items[index].index;
        storage->items[index].item_id = event->drag_items[index].item_id;
        status =
            event_copy_bytes(event->drag_items[index].text, (char **)&storage->items[index].text);
    }
    if (status != TKUI_OK)
    {
        tkui_event_snapshot_clear_utf8(&next);
        return status;
    }
    next.event.text = storage->text;
    next.event.drag_items = storage->items;
    tkui_event_snapshot_clear_utf8(snapshot);
    *snapshot = next;
    return TKUI_OK;
}
