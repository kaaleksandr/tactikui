/** @file test_tree_navigation.c @brief Hierarchical commands, lazy branches, and permanent tree IDs. */
#include <tactik/core/tkui_tree_navigation.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers contract breach independent of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The number of the source line to check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree navigation: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the snapshot resolution, including full-size IDs and the absence of the current host.
 * @return Returns nothing; does not require a model, window, or memory allocation.
 */
static void snapshots(void)
{
    static const struct
    {
        tkui_tree_navigation_node node;
        tkui_tree_navigation_command command;
        tkui_tree_navigation_action action;
        int item;
    } cases[] = {
        { { -1, -1, -1, 0, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_NONE, -1 },
        { { -1, -1, -1, 0, 0 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_NONE, -1 },
        { { 0, -1, -1, 0, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_NONE, -1 },
        { { 0, -1, -1, 0, 0 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_NONE, -1 },
        { { 8, 2, -1, 0, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_CURRENT, 2 },
        { { 8, 2, -1, 0, 0 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_NONE, -1 },
        { { 8, 2, 9, 0, 0 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_EXPAND, 8 },
        { { 8, 2, 9, 1, 0 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_CURRENT, 9 },
        { { 8, 2, 9, 1, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_COLLAPSE, 8 },
        { { 8, 2, -1, 0, 1 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_EXPAND, 8 },
        { { 8, 2, -1, 1, 1 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_NONE, -1 },
        { { 8, 2, -1, 1, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_COLLAPSE, 8 },
        { { 8, 0, -1, 0, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_CURRENT, 0 },
        { { INT_MAX, -1, 0, 0, 0 },
          TKUI_TREE_NAVIGATE_RIGHT,
          TKUI_TREE_NAVIGATION_EXPAND,
          INT_MAX },
        { { INT_MAX, -1, 0, 1, 0 }, TKUI_TREE_NAVIGATE_RIGHT, TKUI_TREE_NAVIGATION_CURRENT, 0 },
        { { 0, INT_MAX, -1, 0, 0 }, TKUI_TREE_NAVIGATE_LEFT, TKUI_TREE_NAVIGATION_CURRENT, INT_MAX }
    };

    size_t index;
    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
    {
        tkui_tree_navigation_node before = cases[index].node;
        tkui_tree_navigation_result result = { TKUI_TREE_NAVIGATION_CURRENT, 123 };
        CHECK(tkui_core_tree_navigate(&before, cases[index].command, &result) == TKUI_OK);
        CHECK(result.action == cases[index].action && result.item == cases[index].item);
        CHECK(!memcmp(&before, &cases[index].node, sizeof(before)));
    }
}

/**
 * @brief Checks for atomic snapshot and command failures without partial result writing.
 * @return Returns nothing; saves output on each error.
 */
static void invalid_arguments(void)
{
    tkui_tree_navigation_node node = { 0, -1, -1, 0, 0 };
    tkui_tree_navigation_result result = { TKUI_TREE_NAVIGATION_CURRENT, 123 };
    CHECK(tkui_core_tree_navigate(NULL, TKUI_TREE_NAVIGATE_LEFT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_navigate(&node, TKUI_TREE_NAVIGATE_LEFT, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_navigate(&node, (tkui_tree_navigation_command)-1, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_navigate(&node, (tkui_tree_navigation_command)INT_MAX, &result) ==
          TKUI_ERROR_ARGUMENT);
    node.item = -2;
    CHECK(tkui_core_tree_navigate(&node, TKUI_TREE_NAVIGATE_LEFT, &result) == TKUI_ERROR_ARGUMENT);
    node.item = 0;
    node.parent = -2;
    CHECK(tkui_core_tree_navigate(&node, TKUI_TREE_NAVIGATE_LEFT, &result) == TKUI_ERROR_ARGUMENT);
    node.parent = -1;
    node.first_child = -2;
    CHECK(tkui_core_tree_navigate(&node, TKUI_TREE_NAVIGATE_RIGHT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == 123);
}

/**
 * @brief Tests commands on a modifiable UTF-8 model, maintaining separation of the solution and events.
 * @return Does not return anything; releases the model, does not leave any memory failure simulation.
 */
static void model_navigation(void)
{
    tkui_tree_model model;
    tkui_tree_navigation_result result = { TKUI_TREE_NAVIGATION_NONE, -1 };
    int root, child, lazy, loaded;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_navigate(&model, -1, TKUI_TREE_NAVIGATE_RIGHT, &result) == TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_NONE && result.item == -1);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Корень", NULL, &root) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Ребёнок", NULL, &child) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Ленивая ветвь", NULL, &lazy) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_children_hint(&model, lazy, 1) == TKUI_OK);
    revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_navigate(&model, root, TKUI_TREE_NAVIGATE_RIGHT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_EXPAND && result.item == root);
    /* Undoing the uncover leaves the model as it is; repeating the command outputs the same action. */
    CHECK(tkui_core_tree_model_navigate(&model, root, TKUI_TREE_NAVIGATE_RIGHT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_EXPAND && model.revision == revision);
    CHECK(!model.items[root].expanded && model.items[root].selection_state == TKUI_TREE_UNCHECKED);
    CHECK(tkui_core_tree_model_set_expanded(&model, result.item, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_navigate(&model, root, TKUI_TREE_NAVIGATE_RIGHT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == child);
    CHECK(tkui_core_tree_model_navigate(&model, child, TKUI_TREE_NAVIGATE_LEFT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == root);
    CHECK(tkui_core_tree_model_navigate(&model, root, TKUI_TREE_NAVIGATE_LEFT, &result) == TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_COLLAPSE && result.item == root);
    CHECK(tkui_core_tree_model_navigate(&model, lazy, TKUI_TREE_NAVIGATE_RIGHT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_EXPAND && result.item == lazy);
    tkui_test_reset_allocations();
    /* A lazy callback can add a child after a decision; the next calculation reads fresh connections. */
    CHECK(tkui_core_tree_model_insert(&model, lazy, -1, "Загружен", NULL, &loaded) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, lazy, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_navigate(&model, lazy, TKUI_TREE_NAVIGATE_RIGHT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == loaded);
    CHECK(tkui_core_tree_model_move(&model, child, lazy, loaded) == TKUI_OK);
    CHECK(tkui_core_tree_model_navigate(&model, lazy, TKUI_TREE_NAVIGATE_RIGHT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == child);
    CHECK(tkui_core_tree_model_navigate(&model, child, TKUI_TREE_NAVIGATE_LEFT, &result) ==
          TKUI_OK);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == lazy);
    CHECK(tkui_core_tree_model_remove(&model, child) == TKUI_OK);
    revision = model.revision;
    result.action = TKUI_TREE_NAVIGATION_CURRENT;
    result.item = 123;
    CHECK(tkui_core_tree_model_navigate(&model, child, TKUI_TREE_NAVIGATE_LEFT, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_navigate(NULL, -1, TKUI_TREE_NAVIGATE_LEFT, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_navigate(&model, -2, TKUI_TREE_NAVIGATE_LEFT, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_navigate(&model, INT_MAX, TKUI_TREE_NAVIGATE_LEFT, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_navigate(&model, root, (tkui_tree_navigation_command)2, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_navigate(&model, root, TKUI_TREE_NAVIGATE_LEFT, NULL) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(result.action == TKUI_TREE_NAVIGATION_CURRENT && result.item == 123);
    CHECK(model.revision == revision);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Compares the visible current with the projection for all combinations of forest exposure.
 * @return It does not return anything; it also checks move, deleted IDs, and model invariance.
 */
static void visible_current(void)
{
    tkui_tree_model model;
    tkui_tree_projection view = { 0 };
    const int parents[] = { -1, 0, 1, 0, -1, 4, 5, -1 };
    int index, mask, current, expected, result, item;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    for (index = 0; index < 8; ++index)
    {
        CHECK(tkui_core_tree_model_insert(&model, parents[index], -1, "Узел", NULL, &item) ==
              TKUI_OK);
        CHECK(item == index);
    }
    for (mask = 0; mask < 256; ++mask)
    {
        for (index = 0; index < 8; ++index)
        {
            CHECK(tkui_core_tree_model_set_expanded(&model, index, mask & (1 << index)) == TKUI_OK);
        }
        CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
        revision = model.revision;
        tkui_test_fail_allocations_after(0);
        for (current = -1; current < 8; ++current)
        {
            expected = current;
            /* The independent benchmark looks for the first published ID in the parent chain. */
            while (expected >= 0 && tkui_core_tree_projection_index(&view, expected) < 0)
            {
                expected = model.items[expected].parent;
            }
            result = INT_MAX;
            CHECK(tkui_core_tree_model_visible_current(&model, current, &result) == TKUI_OK);
            CHECK(result == expected);
        }
        CHECK(model.revision == revision);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_core_tree_model_set_expanded(&model, 0, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, 1, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, 4, 0) == TKUI_OK);
    CHECK(tkui_core_tree_model_move(&model, 1, 4, -1) == TKUI_OK);
    CHECK(tkui_core_tree_model_visible_current(&model, 2, &result) == TKUI_OK && result == 4);
    CHECK(tkui_core_tree_model_move(&model, 1, 0, -1) == TKUI_OK);
    CHECK(tkui_core_tree_model_visible_current(&model, 2, &result) == TKUI_OK && result == 2);
    CHECK(tkui_core_tree_model_remove(&model, 2) == TKUI_OK);
    result = 123;
    CHECK(tkui_core_tree_model_visible_current(&model, 2, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_visible_current(&model, INT_MAX, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_visible_current(&model, -2, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_visible_current(NULL, -1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_visible_current(&model, 0, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_visible_current(NULL, NULL, -1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(result == 123);
    tkui_core_tree_projection_dispose(&view);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Tests iterative deep-chain climb without recursion and allocations.
 * @return Returns nothing; creates and releases a model of 20000 nodes.
 */
static void deep_visibility(void)
{
    tkui_tree_model model;
    int index, item = -1, result;
    tkui_core_tree_model_init(&model);
    for (index = 0; index < 20000; ++index)
    {
        CHECK(tkui_core_tree_model_insert(&model, item, -1, "x", NULL, &item) == TKUI_OK);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_visible_current(&model, item, &result) == TKUI_OK && result == 0);
    for (index = 0; index < 20000; ++index)
    {
        CHECK(tkui_core_tree_model_set_expanded(&model, index, 1) == TKUI_OK);
    }
    CHECK(tkui_core_tree_model_visible_current(&model, item, &result) == TKUI_OK && result == item);
    CHECK(tkui_core_tree_model_set_expanded(&model, 10000, 0) == TKUI_OK);
    CHECK(tkui_core_tree_model_visible_current(&model, item, &result) == TKUI_OK &&
          result == 10000);
    tkui_test_reset_allocations();
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Runs independent navigation checks and monitors resource release.
 * @return Zero on success, otherwise one; does not require SDL, fonts, or display.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    snapshots();
    invalid_arguments();
    model_navigation();
    visible_current();
    deep_visibility();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
