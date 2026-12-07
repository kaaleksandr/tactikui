/** @file event_consumer.h @brief Snapshots of events from the installed kernel in C99/C++14. */
#ifndef TACTIK_TEST_EVENT_CONSUMER_H
#define TACTIK_TEST_EVENT_CONSUMER_H
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

/**
 * @brief Checks public snapshots, Unicode wchar_t and packages without linking to the windowed backend.
 * @return One if headers, C ABI and ownership are correct, otherwise zero; no leaks.
 */
static int check_installed_event_snapshot(void)
{
    const char text[] = "\xd0\x96\xf0\x9f\x9a\x80";
    wchar_t wide[8];
    tkui_drag_item item = { wide, 7, 19 };
    tkui_event event;
    tkui_event_snapshot_utf8 snapshot, clone;
    int valid;
    memset(&event, 0, sizeof(event));
    memset(&snapshot, 0, sizeof(snapshot));
    memset(&clone, 0, sizeof(clone));
    if (!tkui_utf8_to_wide(text, wide, 8))
    {
        return 0;
    }
    event.text = wide;
    event.drag_items = &item;
    event.drag_item_count = 1;
    if (tkui_event_snapshot_copy_utf8(&event, &snapshot) != TKUI_OK)
    {
        return 0;
    }
    valid = tkui_event_snapshot_clone_utf8(&snapshot.event, &clone) == TKUI_OK;
    tkui_event_snapshot_clear_utf8(&snapshot);
    wide[0] = L'?';
    valid = valid && clone.event.text && strcmp(clone.event.text, text) == 0 &&
            clone.event.drag_item_count == 1 && clone.event.drag_items[0].index == 7 &&
            clone.event.drag_items[0].item_id == 19 &&
            strcmp(clone.event.drag_items[0].text, text) == 0;
    tkui_event_snapshot_clear_utf8(&clone);
    return valid;
}
#endif
