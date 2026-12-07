/** @file tkui_menu_utf8.c @brief Strict UTF-8/wchar_t MenuItem without Windows SDK and locale. */
#include "tkui_menu_utf8.h"
#include "tkui_menu_model.h"
#include <string.h>

/**
 * @brief Creates an accessible UTF-8 command with empty NULL captions without allocations.
 * @return Initial borrowed properties: kind COMMAND, enabled 1, other fields are null.
 */
tkui_menu_item_utf8 tkui_menu_item_default_utf8(void)
{
    tkui_menu_item_utf8 item = { 0 };
    item.enabled = 1;
    return item;
}

/**
 * @brief Strictly converts a single UTF-8 string to a platform-specific wchar_t.
 * @param text Borrowed string or NULL for missing caption.
 * @param output Requires the output of a custom buffer for tkui_free; on failure NULL.
 * @return OK or ARGUMENT/MEMORY; size checked before allocation, locale not used.
 */
static tkui_status menu_wide(const char *text, wchar_t **output)
{
    size_t units;
    *output = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    units = tkui_utf8_to_wide(text, NULL, 0);
    if (!units)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (units > SIZE_MAX / sizeof(**output))
    {
        return TKUI_ERROR_MEMORY;
    }
    *output = (wchar_t *)tkui_alloc(units * sizeof(**output));
    if (!*output)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_utf8_to_wide(text, *output, units);
    return TKUI_OK;
}

/**
 * @brief Creates an UTF-8 copy of the strict wchar_t string, including the correct Windows surrogate pairs.
 * @param text Borrowed string or NULL for missing caption.
 * @param output Requires the output of a custom buffer for tkui_free; on failure NULL.
 * @return OK or ARGUMENT/MEMORY; small/partial strings are not published.
 */
static tkui_status menu_bytes(const wchar_t *text, char **output)
{
    size_t bytes;
    *output = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    bytes = tkui_wide_to_utf8(text, NULL, 0);
    if (!bytes)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *output = (char *)tkui_alloc(bytes);
    if (!*output)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_wide_to_utf8(text, *output, bytes);
    return TKUI_OK;
}

/**
 * @brief Prepares all strings and scalar arrays before publishing the wchar_t copy.
 * @param source Required UTF-8 properties; strings are borrowed before return, NULL is allowed.
 * @param result Mandatory exit without own ownership; does not change in case of error.
 * @return OK or ARGUMENT/MEMORY; data remains borrowed, flags are not normalized.
 */
tkui_status tkui_core_menu_item_from_utf8(const tkui_menu_item_utf8 *source, tkui_menu_item *result)
{
    tkui_menu_item next = { 0 };
    wchar_t *strings[3] = { NULL, NULL, NULL };
    tkui_status status;
    if (!source || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = menu_wide(source->text, &strings[0]);
    if (status == TKUI_OK)
    {
        status = menu_wide(source->icon_text, &strings[1]);
    }
    if (status == TKUI_OK)
    {
        status = menu_wide(source->shortcut_text, &strings[2]);
    }
    next.text = strings[0];
    next.icon_text = strings[1];
    next.shortcut_text = strings[2];
    if (status != TKUI_OK)
    {
        tkui_core_menu_item_dispose(&next);
        return status;
    }
    next.kind = source->kind;
    next.command_id = source->command_id;
    next.enabled = source->enabled;
    next.checked = source->checked;
    next.radio_group = source->radio_group;
    next.data = source->data;
    *result = next;
    return TKUI_OK;
}

/**
 * @brief Frees up independent rows and storage snapshot while preserving user data.
 * @param snapshot Null/previous snapshot or NULL; re-cleaning is allowed.
 * @return Returns nothing; its own record is reset, data is not released.
 */
void tkui_menu_item_snapshot_clear_utf8(tkui_menu_item_snapshot_utf8 *snapshot)
{
    if (snapshot)
    {
        char **strings = (char **)snapshot->storage;
        if (strings)
        {
            tkui_free(strings[0]);
            tkui_free(strings[1]);
            tkui_free(strings[2]);
            tkui_free(strings);
        }
        memset(snapshot, 0, sizeof(*snapshot));
    }
}

/**
 * @brief Prepares a full UTF-8 snapshot before releasing the previous successful result.
 * @param source Required wchar_t borrowed properties; NULL strings are preserved.
 * @param snapshot Requires a null/own previous snapshot; error preserves it.
 * @return OK or ARGUMENT/MEMORY; strings are model independent, data is borrowed.
 */
tkui_status tkui_core_menu_item_to_utf8(const tkui_menu_item *source,
                                        tkui_menu_item_snapshot_utf8 *snapshot)
{
    tkui_menu_item_snapshot_utf8 next = { 0 };
    char **strings;
    tkui_status status;
    if (!source || !snapshot)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    strings = (char **)tkui_alloc(3 * sizeof(*strings));
    if (!strings)
    {
        return TKUI_ERROR_MEMORY;
    }
    /* TUI allocator reset the array: cleaning a partially converted image is always allowed. */
    next.storage = strings;
    status = menu_bytes(source->text, &strings[0]);
    if (status == TKUI_OK)
    {
        status = menu_bytes(source->icon_text, &strings[1]);
    }
    if (status == TKUI_OK)
    {
        status = menu_bytes(source->shortcut_text, &strings[2]);
    }
    if (status != TKUI_OK)
    {
        tkui_menu_item_snapshot_clear_utf8(&next);
        return status;
    }
    next.item.kind = source->kind;
    next.item.text = strings[0];
    next.item.icon_text = strings[1];
    next.item.shortcut_text = strings[2];
    next.item.command_id = source->command_id;
    next.item.enabled = source->enabled;
    next.item.checked = source->checked;
    next.item.radio_group = source->radio_group;
    next.item.data = source->data;
    tkui_menu_item_snapshot_clear_utf8(snapshot);
    *snapshot = next;
    return TKUI_OK;
}
