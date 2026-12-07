/** @file test_combo_submit.c @brief ComboBox confirmation policies and failover atomicity. */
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
        fprintf(stderr, "combo submit: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the condition once. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Tests a policy with a selected item or free text.
 * @param policy One of seven allowed insertion policies.
 * @param selected A non-zero value sets the current item 1, zero means no choice.
 * @return Returns nothing; resources are released and data is checked for saving.
 */
static void policy_case(tkui_combo_insert_policy policy, int selected)
{
    tkui_combo_state state = { 0 };
    tkui_combo_model items = { 0 };
    tkui_edit_model *editor = NULL;
    int expected = 2, replace = selected && policy == TKUI_COMBO_INSERT_REPLACE_CURRENT;
    state.index = selected ? 1 : -1;
    state.edit_dirty = 1;
    CHECK(tkui_core_combo_model_insert(&items, 0, "Alpha", &state) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&items, 1, "Gamma", &items) == TKUI_OK);
    CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "Beta") == TKUI_OK);
    if (policy == TKUI_COMBO_INSERT_NONE)
    {
        expected = -1;
    }
    else if (policy == TKUI_COMBO_INSERT_TOP)
    {
        expected = 0;
    }
    else if (policy == TKUI_COMBO_INSERT_ALPHABETICAL ||
             (selected && (replace || policy == TKUI_COMBO_INSERT_BEFORE_CURRENT)))
    {
        expected = 1;
    }
    CHECK(tkui_core_combo_edit_submit(
              &state, &items, editor, tkui_edit_model_text(editor), policy) == TKUI_OK);
    CHECK(state.index == expected && !state.edit_dirty && state.edit_revision == 1);
    CHECK(items.count == (policy == TKUI_COMBO_INSERT_NONE || replace ? 2 : 3));
    CHECK(!strcmp(tkui_edit_model_text(editor), "Beta"));
    if (expected >= 0)
    {
        CHECK(!strcmp(items.items[expected].text, "Beta"));
        CHECK(items.items[expected].data == (replace ? (void *)&items : NULL));
    }
    /* The coincidence takes precedence over the policy and restores the canonical register. */
    state.edit_dirty = 1;
    CHECK(tkui_core_combo_edit_submit(&state, &items, editor, "aLPHa", policy) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(editor), "Alpha"));
    CHECK(items.items[state.index].data == &state && !state.edit_dirty);
    CHECK(items.count == (policy == TKUI_COMBO_INSERT_NONE || replace ? 2 : 3));
    tkui_edit_model_destroy(editor);
    tkui_core_combo_model_dispose(&items);
}

/**
 * @brief Recalls each failed commit allocation with the array and editor aliases growing.
 * @param policy A valid policy; REPLACE checks to save data without growing the array.
 * @return Returns nothing; the error saves the state bytes, pointers, undoes, and revisions.
 */
static void failures_at(tkui_combo_insert_policy policy)
{
    int allocation, succeeded = 0;
    for (allocation = 0; allocation < 32 && !succeeded; ++allocation)
    {
        tkui_combo_state state = { 0 }, previous;
        tkui_combo_model items = { 0 }, before;
        tkui_edit_model *editor = NULL;
        tkui_status status;
        char *first, *saved = NULL;
        const char *text;
        uint64_t revision;
        size_t owned, baseline = tkui_test_live_allocations();
        int index;
        for (index = 0; index < 8; ++index)
        {
            CHECK(tkui_core_combo_model_insert(&items, index, "old", &state) == TKUI_OK);
        }
        state.index = 3;
        state.edit_dirty = 1;
        CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
        CHECK(tkui_edit_model_set(editor, "new") == TKUI_OK);
        CHECK(tkui_edit_model_insert(editor, "X") == TKUI_OK);
        previous = state;
        before = items;
        first = items.items[0].text;
        text = tkui_edit_model_text(editor);
        revision = tkui_edit_model_revision(editor);
        owned = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(allocation);
        status = tkui_core_combo_edit_submit_saved(&state, &items, editor, text, policy, &saved);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(saved && !strcmp(saved, "newX"));
            CHECK(!state.edit_dirty && !strcmp(tkui_edit_model_text(editor), "newX"));
        }
        else
        {
            CHECK(!saved);
            CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == owned);
            CHECK(!memcmp(&previous, &state, sizeof(state)));
            CHECK(items.items == before.items && items.count == before.count &&
                  items.capacity == before.capacity && items.revision == before.revision);
            CHECK(items.items[0].text == first && !strcmp(first, "old"));
            CHECK(tkui_edit_model_text(editor) == text &&
                  tkui_edit_model_revision(editor) == revision);
            CHECK(tkui_edit_model_can_history(editor, 0));
            CHECK(tkui_edit_model_undo(editor) == TKUI_OK);
            CHECK(!strcmp(tkui_edit_model_text(editor), "new"));
        }
        tkui_free(saved);
        tkui_edit_model_destroy(editor);
        tkui_core_combo_model_dispose(&items);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
}

/**
 * @brief Checks Unicode canonization, item alias, and exact editor limit.
 * @return Returns nothing; errors do not change the list or the current text.
 */
static void unicode_limits(void)
{
    tkui_combo_state state = { 0 };
    tkui_combo_model items = { 0 };
    tkui_edit_model *editor = NULL;
    uint64_t revision;
    state.index = -1;
    CHECK(tkui_core_combo_model_insert(&items, 0, "Жук", &state) == TKUI_OK);
    CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
    CHECK(tkui_core_combo_edit_match(&items, "жУК") == 0);
    CHECK(tkui_core_combo_edit_match(&items, "ж") == -1);
    CHECK(tkui_core_combo_edit_match(&items, "\xc0\xaf") == -1);
    CHECK(tkui_core_combo_edit_match(NULL, "жУК") == -1);
    CHECK(tkui_core_combo_edit_match(&items, NULL) == -1);
    CHECK(tkui_core_combo_edit_submit(&state, &items, editor, "жУК", TKUI_COMBO_INSERT_BOTTOM) ==
          TKUI_OK);
    CHECK(state.index == 0 && items.count == 1 && !strcmp(tkui_edit_model_text(editor), "Жук"));
    CHECK(tkui_core_combo_edit_submit(
              &state, &items, editor, items.items[0].text + 2, TKUI_COMBO_INSERT_REPLACE_CURRENT) ==
          TKUI_OK);
    CHECK(items.count == 1 && !strcmp(items.items[0].text, "ук") && items.items[0].data == &state);
    revision = items.revision;
    CHECK(tkui_core_combo_edit_submit(&state, &items, editor, "\xc0\xaf", TKUI_COMBO_INSERT_TOP) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_edit_submit(
              &state, &items, editor, "new", (tkui_combo_insert_policy)99) == TKUI_ERROR_ARGUMENT);
    CHECK(items.revision == revision && state.index == 0);
    tkui_edit_model_destroy(editor);
    editor = NULL;
    CHECK(tkui_edit_model_create(1, &editor) == TKUI_OK);
    CHECK(tkui_edit_model_set_maximum_utf16(editor, 1) == TKUI_OK);
    CHECK(tkui_core_combo_edit_submit(&state, &items, editor, "🚀", TKUI_COMBO_INSERT_TOP) ==
          TKUI_ERROR_FORMAT);
    CHECK(items.revision == revision && state.index == 0 && !*tkui_edit_model_text(editor));
    tkui_edit_model_destroy(editor);
    tkui_core_combo_model_dispose(&items);
}

/**
 * @brief Checks saved value, canonical case, alias, and each failure before commit.
 * @return Returns nothing; snapshot belongs to the test and is released after models.
 */
static void saved_value(void)
{
    int allocation, succeeded = 0;
    for (allocation = 0; allocation < 32 && !succeeded; ++allocation)
    {
        tkui_combo_state state = { 0 }, before;
        tkui_combo_model items = { 0 };
        tkui_edit_model *editor = NULL;
        char *committed = NULL, *previous;
        const char *draft;
        size_t owned, baseline = tkui_test_live_allocations();
        uint64_t revision;
        tkui_status status;
        state.index = -1;
        CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
        CHECK(tkui_core_combo_edit_submit_saved(
                  &state, &items, editor, "free", TKUI_COMBO_INSERT_NONE, &committed) == TKUI_OK);
        CHECK(committed && !strcmp(committed, "free") && state.index == -1);
        CHECK(tkui_core_combo_model_insert(&items, 0, "Alpha", NULL) == TKUI_OK);
        CHECK(tkui_edit_model_set(editor, "aLPHa") == TKUI_OK);
        state.edit_dirty = 1;
        before = state;
        previous = committed;
        draft = tkui_edit_model_text(editor);
        revision = tkui_edit_model_revision(editor);
        owned = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(allocation);
        status = tkui_core_combo_edit_submit_saved(
            &state, &items, editor, draft, TKUI_COMBO_INSERT_BOTTOM, &committed);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(state.index == 0 && items.count == 1 && !state.edit_dirty);
            CHECK(!strcmp(committed, "Alpha") && !strcmp(tkui_edit_model_text(editor), "Alpha"));
            CHECK(tkui_core_combo_edit_submit_saved(
                      &state, &items, editor, committed + 1, TKUI_COMBO_INSERT_NONE, &committed) ==
                  TKUI_OK);
            CHECK(state.index == -1 && !strcmp(committed, "lpha"));
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == owned);
            CHECK(committed == previous && !strcmp(committed, "free"));
            CHECK(!memcmp(&before, &state, sizeof(state)));
            CHECK(items.count == 1 && !strcmp(items.items[0].text, "Alpha"));
            CHECK(tkui_edit_model_text(editor) == draft &&
                  tkui_edit_model_revision(editor) == revision);
        }
        tkui_edit_model_destroy(editor);
        tkui_core_combo_model_dispose(&items);
        tkui_free(committed);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
}

/**
 * @brief Runs all policies, Unicode checks, and every memory failure without GUI.
 * @return Zero if successful, otherwise one; the total number of allocations is the same as the initial one.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    int policy;
    for (policy = TKUI_COMBO_INSERT_NONE; policy <= TKUI_COMBO_INSERT_ALPHABETICAL; ++policy)
    {
        policy_case((tkui_combo_insert_policy)policy, 0);
        policy_case((tkui_combo_insert_policy)policy, 1);
        failures_at((tkui_combo_insert_policy)policy);
    }
    unicode_limits();
    saved_value();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
