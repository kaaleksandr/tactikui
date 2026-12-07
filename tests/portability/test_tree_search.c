/** @file test_tree_search.c @brief Visibility, Unicode prefix and relevance of the tree projection. */
#include <tactik/core/tkui_tree_search.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The string of the condition to be tested.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree search: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Tests the result of a single scalar without changing the current node in the model.
 * @param search A required state of the accumulated prefix.
 * @param model A mandatory live model.
 * @param view Required current projection model.
 * @param current The current live ID is either -1.
 * @param scalar Introduced Unicode scalar.
 * @param now The monotonous milliseconds of the script.
 * @param expected Expected ID is either -1.
 * @return Returns nothing; records the status, ID, and invariance of the model revision.
 */
static void character(tkui_prefix_search *search,
                      const tkui_tree_model *model,
                      const tkui_tree_projection *view,
                      int current,
                      uint32_t scalar,
                      uint64_t now,
                      int expected)
{
    uint64_t revision = model->revision;
    int result = -2;
    CHECK(tkui_core_tree_search_character(search, model, view, current, scalar, now, &result) ==
          TKUI_OK);
    CHECK(result == expected && model->revision == revision);
}

/**
 * @brief Checks for cyclic prefix, short strings, Unicode, and hidden branches without allocations.
 * @return Does not return anything; releases its own model and projection.
 */
static void behavior(void)
{
    tkui_tree_model model;
    tkui_tree_projection view = { 0 };
    tkui_prefix_search search = { 0 }, before;
    int empty, a, ab, full, cyrillic, emoji, deseret, sigma, folder, hidden;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "", NULL, &empty) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "A", NULL, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Ab", NULL, &ab) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "aBcd", NULL, &full) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Жук", NULL, &cyrillic) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "😀tail", NULL, &emoji) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "𐐀tail", NULL, &deseret) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Σtail", NULL, &sigma) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Folder", NULL, &folder) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, folder, -1, "Zulu hidden", NULL, &hidden) == TKUI_OK);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    character(&search, &model, &view, empty, 'a', 0, a);
    character(&search, &model, &view, a, 'B', 1, ab);
    character(&search, &model, &view, ab, 'c', 2, full);
    character(&search, &model, &view, full, 'D', 3, full);
    character(&search, &model, &view, full, 'x', 4, -1);
    CHECK(search.length == 1 && search.prefix[0] == 'x');
    character(&search, &model, &view, full, 'a', 5, a);
    character(&search, &model, &view, a, 'a', 6, ab);
    character(&search, &model, &view, ab, 'a', 7, full);
    character(&search, &model, &view, full, 'a', 8, a);
    tkui_core_prefix_search_reset(&search);
    character(&search, &model, &view, -1, 0x436, 10, cyrillic);
    character(&search, &model, &view, cyrillic, 0x423, 11, cyrillic);
    character(&search, &model, &view, cyrillic, 0x41a, 12, cyrillic);
    character(&search, &model, &view, cyrillic, 0x1f600, 13, emoji);
    character(&search, &model, &view, emoji, 'T', 14, emoji);
    character(&search, &model, &view, emoji, 0x10428, 15, deseret);
    character(&search, &model, &view, deseret, 0x3c2, 16, sigma);
    character(&search, &model, &view, sigma, 'z', 17, -1);
    /* A hidden current does not limit the search to its collapsed branch. */
    tkui_core_prefix_search_reset(&search);
    character(&search, &model, &view, hidden, 'a', 18, a);
    before = search;
    character(&search, &model, &view, a, 0xd800, 19, -1);
    character(&search, &model, &view, a, 0x110000, 19, -1);
    character(&search, &model, &view, a, 0x20, 19, -1);
    CHECK(!memcmp(&before, &search, sizeof(search)));
    character(&search, &model, &view, a, 'B', 1018, ab);
    CHECK(search.length == 2);
    character(&search, &model, &view, ab, 'a', 2019, full);
    CHECK(search.length == 1);
    /* Clock backs starts a new sequence after the current node. */
    character(&search, &model, &view, full, 'a', 1, a);
    tkui_test_reset_allocations();
    CHECK(model.items[folder].expanded == 0 &&
          model.items[a].selection_state == TKUI_TREE_UNCHECKED);
    tkui_core_tree_projection_dispose(&view);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Checks for outdated snapshots, deleted IDs, and reset prefix when revision changes.
 * @return Returns nothing; error does not change search, output gets -1.
 */
static void mutation_and_errors(void)
{
    tkui_tree_model model;
    tkui_tree_projection view = { 0 };
    tkui_prefix_search search = { 0 }, before;
    int root, child, another, result;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    character(&search, &model, &view, -1, 'a', 0, -1);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Ab", NULL, &root) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Zulu", NULL, &child) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Beta", NULL, &another) == TKUI_OK);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    character(&search, &model, &view, -1, 'a', 1, root);
    before = search;
    CHECK(tkui_core_tree_model_set_expanded(&model, root, 1) == TKUI_OK);
    result = 123;
    CHECK(tkui_core_tree_search_character(&search, &model, &view, root, 'b', 2, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(result == -1 && !memcmp(&before, &search, sizeof(search)));
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    /* After changing the model 'b' starts a new search, not continuing the old 'a'. */
    character(&search, &model, &view, root, 'b', 2, another);
    character(&search, &model, &view, another, 'z', 3, child);
    CHECK(tkui_core_tree_model_set_text(&model, child, "Amber") == TKUI_OK);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    character(&search, &model, &view, root, 'a', 4, child);
    CHECK(tkui_core_tree_model_remove(&model, child) == TKUI_OK);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    before = search;
    CHECK(tkui_core_tree_search_character(&search, &model, &view, child, 'a', 5, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_search_character(NULL, &model, &view, -1, 'a', 5, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_search_character(&search, NULL, &view, -1, 'a', 5, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_search_character(&search, &model, NULL, -1, 'a', 5, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_search_character(&search, &model, &view, -2, 'a', 5, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_search_character(&search, &model, &view, -1, 'a', 5, NULL) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(result == -1 && !memcmp(&before, &search, sizeof(search)));
    tkui_core_tree_projection_dispose(&view);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Launches a headless tree search contract with resource release control.
 * @return Zero on success, otherwise one; does not require SDL and system fonts.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    behavior();
    mutation_and_errors();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
