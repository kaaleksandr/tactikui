/** @file test_event_snapshot.c @brief Owning snapshots of events without Windows and display. */
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_unicode.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief The number of violations also checked in Release. */
static int failures;

/** @brief Cyrillic, combining mark and supplementary scalar in strict UTF-8. */
static const char sample[] = "\xd0\x96"
                             "e\xcc\x81\xf0\x9f\x9a\x80";

/**
 * @brief Registers the violation and prints the checkpoint.
 * @param valid Nonzero on success.
 * @param line A positive source row number.
 * @return Returns nothing; on error increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "event snapshot failure at %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the tested expression exactly once. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the metadata independently of the copied strings and the encoding of the source ABI.
 * @param actual The borrowed event of the finished snapshot, not NULL.
 * @param expected Borrowed source classic event, not NULL.
 * @return Returns nothing; logging the loss of any non-text field.
 */
static void check_metadata(const tkui_event_utf8 *actual, const tkui_event *expected)
{
    CHECK(actual->type == expected->type && actual->source == expected->source);
    CHECK(actual->value == expected->value && actual->cancel == expected->cancel);
    CHECK(actual->handled == expected->handled && actual->index == expected->index);
    CHECK(actual->data == expected->data && actual->has_value == expected->has_value);
    CHECK(actual->date.year == expected->date.year);
    CHECK(actual->date.month == expected->date.month && actual->date.day == expected->date.day);
    CHECK(actual->time.hour == expected->time.hour && actual->time.minute == expected->time.minute);
    CHECK(actual->column == expected->column);
    CHECK(actual->item_id == expected->item_id &&
          actual->drag_source_id == expected->drag_source_id);
    CHECK(actual->drag_x == expected->drag_x && actual->drag_y == expected->drag_y);
    CHECK(actual->drag_item_count == expected->drag_item_count);
}

/**
 * @brief Checks string independence, full package, self-clone, and modifiable fields of events.
 * @return Does not return anything; releases images even after changing their public fields.
 */
static void test_ownership(void)
{
    wchar_t text[32];
    int borrowed = 7;
    tkui_drag_item items[3] = { { text, -1, 17 }, { NULL, 42, 0 }, { L"", 9, 23 } };
    tkui_event event = { 0 };
    tkui_event_snapshot_utf8 snapshot = { 0 }, clone = { 0 };
    CHECK(tkui_utf8_to_wide(sample, text, 32) != 0);
    event.type = TKUI_DATA_DROP;
    /* The opaque handle is only copied: the snapshot does not refer to the component's memory. */
    event.source = (tkui_widget *)&borrowed;
    event.value = -8;
    event.cancel = 1;
    event.date.year = 2026;
    event.date.month = 11;
    event.date.day = 23;
    event.time.hour = 13;
    event.time.minute = 42;
    event.text = text;
    event.handled = 1;
    event.index = -1;
    event.data = &borrowed;
    event.has_value = 1;
    event.column = 7;
    event.item_id = UINT64_MAX;
    event.drag_source_id = 91;
    event.drag_x = INT_MIN;
    event.drag_y = INT_MAX;
    event.drag_items = items;
    event.drag_item_count = 3;
    CHECK(tkui_event_snapshot_copy_utf8(&event, &snapshot) == TKUI_OK);
    if (!snapshot.storage)
    {
        return;
    }
    check_metadata(&snapshot.event, &event);
    CHECK(strcmp(snapshot.event.text, sample) == 0);
    CHECK(strcmp(snapshot.event.drag_items[0].text, sample) == 0);
    CHECK(snapshot.event.drag_items[0].index == -1 && snapshot.event.drag_items[0].item_id == 17);
    CHECK(!snapshot.event.drag_items[1].text && snapshot.event.drag_items[1].index == 42);
    CHECK(snapshot.event.drag_items[2].text && !snapshot.event.drag_items[2].text[0]);
    CHECK(tkui_event_snapshot_clone_utf8(&snapshot.event, &clone) == TKUI_OK);
    CHECK(tkui_event_snapshot_clone_utf8(&snapshot.event, &snapshot) == TKUI_OK);
    text[0] = L'?';
    items[0].item_id = 0;
    CHECK(strcmp(snapshot.event.text, sample) == 0 && snapshot.event.drag_items[0].item_id == 17);
    /* Cleanup only reads its own storage, even if the callback has overwritten public pointers. */
    snapshot.event.text = "borrowed";
    snapshot.event.drag_items = NULL;
    snapshot.event.drag_item_count = INT_MAX;
    tkui_event_snapshot_clear_utf8(&snapshot);
    tkui_event_snapshot_clear_utf8(&snapshot);
    tkui_event_snapshot_clear_utf8(NULL);
    CHECK(!snapshot.storage && !snapshot.event.text && !snapshot.event.drag_item_count);
    CHECK(clone.event.text && strcmp(clone.event.text, sample) == 0);
    CHECK(clone.event.drag_items && strcmp(clone.event.drag_items[0].text, sample) == 0);
    tkui_event_snapshot_clear_utf8(&clone);
    CHECK(borrowed == 7);
}

/**
 * @brief Replaces each snapshot failure when replacing a snapshot, including entry from its own storage.
 * @param utf8 A non-zero value is checked by clone UTF-8, zero by classic wchar_t copy.
 * @return Returns nothing; each failover retains the previous snapshot and allocation balance.
 */
static void test_failures(int utf8)
{
    wchar_t text[32];
    tkui_drag_item items[2] = { { text, 3, 11 }, { L"tail", 4, 12 } };
    tkui_event event = { 0 };
    tkui_event_snapshot_utf8 snapshot = { 0 };
    int position, succeeded = 0;
    CHECK(tkui_utf8_to_wide(sample, text, 32) != 0);
    event.text = text;
    event.drag_items = items;
    event.drag_item_count = 2;
    CHECK(tkui_event_snapshot_copy_utf8(&event, &snapshot) == TKUI_OK);
    if (!snapshot.storage)
    {
        return;
    }
    for (position = 0; position < 16; ++position)
    {
        tkui_event_utf8 previous = snapshot.event;
        void *storage = snapshot.storage;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(position);
        status = utf8 ? tkui_event_snapshot_clone_utf8(&snapshot.event, &snapshot)
                      : tkui_event_snapshot_copy_utf8(&event, &snapshot);
        tkui_test_reset_allocations();
        CHECK(tkui_test_live_allocations() == baseline);
        if (status == TKUI_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && snapshot.storage == storage);
        CHECK(memcmp(&previous, &snapshot.event, sizeof(previous)) == 0);
        CHECK(strcmp(snapshot.event.text, sample) == 0);
        CHECK(strcmp(snapshot.event.drag_items[1].text, "tail") == 0);
    }
    CHECK(succeeded && position >= 5);
    tkui_event_snapshot_clear_utf8(&snapshot);
}

/**
 * @brief Checks for late Unicode errors before allocations and empty/incorrect package descriptions.
 * @return Returns nothing; incorrect input saves the previously created snapshot.
 */
static void test_arguments(void)
{
    wchar_t invalid[] = { (wchar_t)0xd800, 0 };
    tkui_drag_item items[2] = { { L"ok", 0, 0 }, { invalid, 1, 0 } };
    tkui_drag_item_utf8 bytes[2] = { { "ok", 0, 0 }, { "\xf4\x90\x80\x80", 1, 0 } };
    tkui_event wide = { 0 };
    tkui_event_utf8 event = { 0 };
    tkui_event_snapshot_utf8 snapshot = { 0 };
    void *storage;
    CHECK(tkui_event_snapshot_clone_utf8(&event, &snapshot) == TKUI_OK);
    CHECK(!snapshot.event.text && !snapshot.event.drag_items);
    storage = snapshot.storage;
    wide.drag_items = items;
    wide.drag_item_count = 2;
    event.drag_items = bytes;
    event.drag_item_count = 2;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_event_snapshot_copy_utf8(&wide, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_clone_utf8(&event, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(snapshot.storage == storage);
    wide.text = invalid;
    event.text = "\xc0\x80";
    wide.drag_item_count = 0;
    event.drag_item_count = 0;
    CHECK(tkui_event_snapshot_copy_utf8(&wide, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_clone_utf8(&event, &snapshot) == TKUI_ERROR_ARGUMENT);
    wide.text = NULL;
    event.text = NULL;
    wide.drag_item_count = -1;
    event.drag_item_count = -1;
    CHECK(tkui_event_snapshot_copy_utf8(&wide, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_clone_utf8(&event, &snapshot) == TKUI_ERROR_ARGUMENT);
    wide.drag_item_count = 1;
    event.drag_item_count = 1;
    wide.drag_items = NULL;
    event.drag_items = NULL;
    CHECK(tkui_event_snapshot_copy_utf8(&wide, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_clone_utf8(&event, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_copy_utf8(NULL, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_clone_utf8(NULL, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_copy_utf8(&wide, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_event_snapshot_clone_utf8(&event, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_reset_allocations();
    CHECK(snapshot.storage == storage);
    tkui_event_snapshot_clear_utf8(&snapshot);
}

/**
 * @brief Runs event snapshot checks without SDL, Windows, and display.
 * @return Zero for success, one for error or leakage of own allocations.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    test_ownership();
    test_failures(0);
    test_failures(1);
    test_arguments();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
