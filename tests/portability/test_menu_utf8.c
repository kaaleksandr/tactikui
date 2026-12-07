/** @file test_menu_utf8.c @brief Common UTF-8 MenuItem copies, snapshots, Unicode and atomic OOM. */
#include <tactik/core/tkui_menu_utf8.h>
#include <tactik/core/tkui_menu_model.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int failures;
static const char sample[] = "A\xd0\x96\xf0\x9f\x9a\x80";
static const wchar_t wide_sample[] = L"A\u0416\U0001F680";

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed checked expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; increases failures and writes stderr on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once with the source string diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks the copying of three strings in wchar_t=2/4 and the full rollback of each allocation.
 * @return Returns nothing; its own results are released, data remains local.
 */
static void test_wide(void)
{
    tkui_menu_item_utf8 source = tkui_menu_item_default_utf8();
    tkui_menu_item result, marker = tkui_menu_item_default();
    size_t baseline = tkui_test_live_allocations(), attempt;
    int succeeded = 0, data = 71;
    CHECK(source.kind == TKUI_MENU_COMMAND && source.enabled == 1 && !source.text &&
          !source.icon_text && !source.shortcut_text && !source.checked && !source.data);
    source.kind = TKUI_MENU_RADIO;
    source.text = source.icon_text = source.shortcut_text = sample;
    source.enabled = -4;
    source.checked = 7;
    source.command_id = 91;
    source.radio_group = 3;
    source.data = &data;
    for (attempt = 0; attempt < 4; ++attempt)
    {
        tkui_status status;
        memcpy(&result, &marker, sizeof(result));
        tkui_test_fail_allocations_after(attempt);
        status = tkui_core_menu_item_from_utf8(&source, &result);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(!wcscmp(result.text, wide_sample) && !wcscmp(result.icon_text, wide_sample) &&
                  !wcscmp(result.shortcut_text, wide_sample));
            CHECK(result.kind == TKUI_MENU_RADIO && result.command_id == 91 &&
                  result.enabled == -4 && result.checked == 7 && result.radio_group == 3 &&
                  result.data == &data);
            tkui_core_menu_item_dispose(&result);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !memcmp(&result, &marker, sizeof(result)));
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
    memcpy(&result, &marker, sizeof(result));
    source.shortcut_text = "\xed\xa0\x80";
    CHECK(tkui_core_menu_item_from_utf8(&source, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&result, &marker, sizeof(result)) && tkui_test_live_allocations() == baseline);
    CHECK(tkui_core_menu_item_from_utf8(NULL, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_item_from_utf8(&source, NULL) == TKUI_ERROR_ARGUMENT);
    source.text = source.icon_text = source.shortcut_text = NULL;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_item_from_utf8(&source, &result) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!result.text && !result.icon_text && !result.shortcut_text && result.data == &data);
    tkui_core_menu_item_dispose(&result);
    CHECK(data == 71 && tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks ownership of snapshot after model removal and atomic update at OOM/Unicode.
 * @return Returns nothing; the old snapshot is alive until successful replacement or clear, no leaks.
 */
static void test_snapshot(void)
{
    tkui_menu_item source = tkui_menu_item_default(), owned;
    tkui_menu_item_snapshot_utf8 snapshot = { 0 }, previous;
    tkui_menu_model model;
    const wchar_t invalid[] = { 0xd800, 0 };
    size_t attempt, baseline = tkui_test_live_allocations(), live;
    int id = -1, succeeded = 0, data = 71;
    tkui_core_menu_model_init(&model);
    source.text = source.icon_text = source.shortcut_text = wide_sample;
    source.command_id = 91;
    source.data = &data;
    CHECK(tkui_core_menu_item_copy(&source, &owned) == TKUI_OK);
    CHECK(tkui_core_menu_append_owned(&model, -1, &owned, &id) == TKUI_OK);
    CHECK(tkui_core_menu_item_to_utf8(&model.items[0].item, &snapshot) == TKUI_OK);
    tkui_core_menu_model_dispose(&model);
    CHECK(!strcmp(snapshot.item.text, sample) && !strcmp(snapshot.item.icon_text, sample) &&
          !strcmp(snapshot.item.shortcut_text, sample) && snapshot.item.command_id == 91 &&
          snapshot.item.data == &data);
    source.text = L"Changed";
    memcpy(&previous, &snapshot, sizeof(snapshot));
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 5; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_core_menu_item_to_utf8(&source, &snapshot);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(!strcmp(snapshot.item.text, "Changed") && snapshot.item.data == &data);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !memcmp(&snapshot, &previous, sizeof(snapshot)));
        CHECK(!strcmp(snapshot.item.text, sample) && tkui_test_live_allocations() == live);
    }
    CHECK(succeeded);
    live = tkui_test_live_allocations();
    memcpy(&previous, &snapshot, sizeof(snapshot));
    source.shortcut_text = invalid;
    CHECK(tkui_core_menu_item_to_utf8(&source, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&snapshot, &previous, sizeof(snapshot)) && tkui_test_live_allocations() == live);
    CHECK(tkui_core_menu_item_to_utf8(NULL, &snapshot) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_item_to_utf8(&source, NULL) == TKUI_ERROR_ARGUMENT);
    source.text = source.icon_text = source.shortcut_text = NULL;
    CHECK(tkui_core_menu_item_to_utf8(&source, &snapshot) == TKUI_OK);
    CHECK(!snapshot.item.text && !snapshot.item.icon_text && !snapshot.item.shortcut_text);
    tkui_menu_item_snapshot_clear_utf8(&snapshot);
    tkui_menu_item_snapshot_clear_utf8(&snapshot);
    tkui_menu_item_snapshot_clear_utf8(NULL);
    CHECK(data == 71 && tkui_test_live_allocations() == baseline);
}

/**
 * @brief Implements strict UTF-8 MenuItem scripts without display, SDK, SDL and C++.
 * @return 0 on success, otherwise 1; after returning own blocks no remains.
 */
int main(void)
{
    test_wide();
    test_snapshot();
    return failures ? 1 : 0;
}
