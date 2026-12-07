/** @file test_combo_completion_core.c @brief Unicode tail, grapheme, limits and atomicity supplements. */
#include <tactik/core/tkui_combo_edit.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The string of the condition to be tested.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "combo completion: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the condition once. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks for case, suffix selection, and undo/redo steps.
 * @return Returns nothing; the list and editor are released.
 */
static void behavior(void)
{
    tkui_combo_model items = { 0 };
    tkui_edit_model *editor = NULL;
    size_t anchor, caret;
    int index;
    CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 0, "Alpha", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 1, "Alpine", NULL) == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "aL") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == 0);
    CHECK(!strcmp(tkui_edit_model_text(editor), "aLpha"));
    CHECK(tkui_edit_model_selection(editor, &anchor, &caret) == TKUI_OK && anchor == 2 &&
          caret == 5);
    CHECK(tkui_edit_model_undo(editor) == TKUI_OK && !strcmp(tkui_edit_model_text(editor), "aL"));
    CHECK(tkui_edit_model_redo(editor) == TKUI_OK &&
          !strcmp(tkui_edit_model_text(editor), "aLpha"));
    CHECK(tkui_edit_model_insert(editor, "pi") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == 1);
    CHECK(!strcmp(tkui_edit_model_text(editor), "aLpine"));
    CHECK(tkui_edit_model_set(editor, "Alpha") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == -1);
    CHECK(tkui_edit_model_set(editor, "Al") == TKUI_OK);
    CHECK(tkui_edit_model_select(editor, 0, 2) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == -1);
    tkui_test_reset_allocations();
    tkui_edit_model_read_only(editor, 1);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_ERROR_VALIDATION);
    CHECK(index == -1);
    CHECK(tkui_core_combo_edit_complete(NULL, editor, &index) == TKUI_ERROR_ARGUMENT);
    tkui_edit_model_destroy(editor);
    tkui_core_combo_model_dispose(&items);
}

/**
 * @brief Checks UTF-8 offsets, simple fold, and the prohibition of highlighting part of a combined grapheme.
 * @return Does not return anything; does not normalize or change the bytes of the dialed prefix.
 */
static void unicode(void)
{
    tkui_combo_model items = { 0 };
    tkui_edit_model *editor = NULL;
    int index, completed;
    size_t anchor, caret;
    CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 0, "Kelvin", NULL) == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "K") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == 0);
    CHECK(!strcmp(tkui_edit_model_text(editor), "Kelvin"));
    CHECK(tkui_edit_model_selection(editor, &anchor, &caret) == TKUI_OK && anchor == 3 &&
          caret == 8);
    CHECK(tkui_core_combo_model_set_text(&items, 0, "Жук") == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "ж") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == 0);
    CHECK(!strcmp(tkui_edit_model_text(editor), "жук"));
    CHECK(tkui_core_combo_model_set_text(&items, 0, "e\xcc\x81") == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 1, "Else", NULL) == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "e") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == 1);
    CHECK(!strcmp(tkui_edit_model_text(editor), "else"));
    CHECK(tkui_edit_model_set(editor, "👩") == TKUI_OK);
    CHECK(tkui_edit_model_complete(editor, "‍👧", &completed) == TKUI_OK && !completed);
    CHECK(!strcmp(tkui_edit_model_text(editor), "👩"));
    CHECK(tkui_edit_model_complete(editor, "\xc0\xaf", &completed) == TKUI_ERROR_ARGUMENT);
    CHECK(!completed);
    CHECK(tkui_edit_model_complete(editor, "\n", &completed) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_complete(editor, NULL, &completed) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_complete(editor, "a", NULL) == TKUI_ERROR_ARGUMENT);
    tkui_edit_model_destroy(editor);
    tkui_core_combo_model_dispose(&items);
}

/**
 * @brief Checks for exact UTF-16 limit and skips inappropriate strings without partial suffix.
 * @return Returns nothing; no matching string saves the typed text.
 */
static void limits(void)
{
    tkui_combo_model items = { 0 };
    tkui_edit_model *editor = NULL;
    int index, completed;
    CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
    CHECK(tkui_edit_model_set_maximum_utf16(editor, 3) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 0, "A🚀x", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 1, "A\n", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 2, "A🚀", NULL) == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "a") == TKUI_OK);
    CHECK(tkui_edit_model_complete(editor, "🚀x", &completed) == TKUI_ERROR_FORMAT && !completed);
    CHECK(!strcmp(tkui_edit_model_text(editor), "a"));
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == 2);
    CHECK(!strcmp(tkui_edit_model_text(editor), "a🚀"));
    CHECK(tkui_edit_model_set(editor, "") == TKUI_OK);
    CHECK(tkui_core_combo_edit_complete(&items, editor, &index) == TKUI_OK && index == -1);
    tkui_edit_model_destroy(editor);
    tkui_core_combo_model_dispose(&items);
}

/**
 * @brief Recalls all selection failures, including a merge rejected by the graph before success.
 * @return Returns nothing; rejects retains pointers, selection, history, and revision.
 */
static void allocation_failures(void)
{
    int allocation, succeeded = 0;
    for (allocation = 0; allocation < 16 && !succeeded; ++allocation)
    {
        size_t baseline = tkui_test_live_allocations(), owned, anchor, caret;
        tkui_combo_model items = { 0 };
        tkui_edit_model *editor = NULL;
        const char *text;
        uint64_t revision;
        tkui_status status;
        int index;
        CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
        CHECK(tkui_core_combo_model_insert(&items, 0, "e\xcc\x81", NULL) == TKUI_OK);
        CHECK(tkui_core_combo_model_insert(&items, 1, "Else", NULL) == TKUI_OK);
        CHECK(tkui_edit_model_insert(editor, "e") == TKUI_OK);
        text = tkui_edit_model_text(editor);
        revision = tkui_edit_model_revision(editor);
        owned = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(allocation);
        status = tkui_core_combo_edit_complete(&items, editor, &index);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(index == 1 && !strcmp(tkui_edit_model_text(editor), "else"));
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && index == -1);
            CHECK(tkui_test_live_allocations() == owned && tkui_edit_model_text(editor) == text);
            CHECK(tkui_edit_model_revision(editor) == revision);
            CHECK(tkui_edit_model_selection(editor, &anchor, &caret) == TKUI_OK && anchor == 1 &&
                  caret == 1);
            CHECK(tkui_edit_model_undo(editor) == TKUI_OK && !*tkui_edit_model_text(editor));
        }
        tkui_edit_model_destroy(editor);
        tkui_core_combo_model_dispose(&items);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
}

/**
 * @brief Performs independent checks of the plugin without windows, fonts and callbacks.
 * @return Zero on success, otherwise one; checks for no leaks.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    behavior();
    unicode();
    limits();
    allocation_failures();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
