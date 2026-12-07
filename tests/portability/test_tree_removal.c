/** @file test_tree_removal.c @brief Branch deletion policies and hidden rows without display. */
#include <tactik/core/tkui_tree_removal.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>

static int failures;

/**
 * @brief Logs a contract violation independently of NDEBUG.
 * @param condition A non-zero value indicates a successful verification.
 * @param line Source line number of the check.
 * @return Returns nothing; increases failures on failure.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree removal: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Compares NEXT to an independent linear bypass of visible strings before deletion.
 * @return Returns nothing; checks all current/removed and forest discovery combinations.
 */
static void visibility_cases(void)
{
    tkui_tree_model model;
    tkui_tree_projection view = { 0 };
    const int parents[] = { -1, 0, 1, 0, -1, 4, 5, -1 };
    int ids[8], mask, removed, current, mode, index, result, expected;
    size_t live;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    for (index = 0; index < 8; ++index)
    {
        CHECK(tkui_core_tree_model_insert(&model, parents[index], -1, "Узел", NULL, &ids[index]) ==
              TKUI_OK);
        CHECK(ids[index] == index);
    }
    for (mask = 0; mask < 256; ++mask)
    {
        for (index = 0; index < 8; ++index)
        {
            CHECK(tkui_core_tree_model_set_expanded(&model, ids[index], mask & (1 << index)) ==
                  TKUI_OK);
        }
        CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
        revision = model.revision;
        live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        for (removed = 0; removed < 8; ++removed)
        {
            for (current = -1; current < 8; ++current)
            {
                for (mode = TKUI_SELECTION_AFTER_REMOVE_DEFAULT;
                     mode <= TKUI_SELECTION_AFTER_REMOVE_NEXT;
                     ++mode)
                {
                    expected = current;
                    if (tkui_core_tree_model_contains(&model, removed, current))
                    {
                        const tkui_core_tree_item *root = &model.items[removed];
                        expected = -1;
                        if (mode == TKUI_SELECTION_AFTER_REMOVE_DEFAULT)
                        {
                            expected = root->parent >= 0
                                           ? root->parent
                                           : (root->next >= 0 ? root->next : root->previous);
                        }
                        else if (mode == TKUI_SELECTION_AFTER_REMOVE_NEXT)
                        {
                            /* The hidden branch takes the position after its visible ancestor. */
                            int position = removed, previous = -1;
                            while (tkui_core_tree_projection_index(&view, position) < 0)
                            {
                                position = model.items[position].parent;
                            }
                            for (index = 0; index < view.count; ++index)
                            {
                                int item = view.rows[index].item;
                                if (!tkui_core_tree_model_contains(&model, removed, item))
                                {
                                    if (index > tkui_core_tree_projection_index(&view, position))
                                    {
                                        expected = item;
                                        break;
                                    }
                                    previous = item;
                                }
                            }
                            if (expected < 0)
                            {
                                expected = previous;
                            }
                        }
                    }
                    result = INT_MAX;
                    CHECK(
                        tkui_core_tree_model_removal_current(
                            &model, removed, current, (tkui_selection_after_remove)mode, &result) ==
                        TKUI_OK);
                    CHECK(result == expected);
                }
            }
        }
        CHECK(model.revision == revision && tkui_test_live_allocations() == live);
        tkui_test_reset_allocations();
    }
    tkui_core_tree_projection_dispose(&view);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Reads an artificial forest with full-size IDs without an array of size INT_MAX.
 * @param context Unused. May be NULL.
 * @param item Live ID 0 or INT_MAX.
 * @param node Obligatory output of the picture.
 * @return Returns nothing; the INT_MAX node follows the single root 0.
 */
static void wide_read(const void *context, int item, tkui_tree_removal_node *node)
{
    (void)context;
    node->parent = -1;
    node->previous = item == INT_MAX ? 0 : -1;
    node->next = item == 0 ? INT_MAX : -1;
    node->last_child = -1;
    node->expanded = 0;
}

/**
 * @brief Checks for invalid arguments, deleted IDs and recalculates before mutation.
 * @return Returns nothing; errors save the output and resources of the model.
 */
static void validation_cases(void)
{
    tkui_tree_model model;
    int root, child, result = 123;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Корень", NULL, &root) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Ребёнок", NULL, &child) == TKUI_OK);
    CHECK(tkui_core_tree_model_remove(&model, child) == TKUI_OK);
    CHECK(tkui_core_tree_model_removal_current(
              NULL, root, -1, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, child, -1, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, root, child, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, root, INT_MAX, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, -1, root, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, root, -2, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, root, root, (tkui_selection_after_remove)-1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, root, root, (tkui_selection_after_remove)3, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_removal_current(
              &model, root, root, TKUI_SELECTION_AFTER_REMOVE_NEXT, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_removal_current(
              NULL, NULL, 0, 0, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(result == 123);
    CHECK(tkui_core_tree_removal_current(
              wide_read, NULL, 0, 0, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) == TKUI_OK);
    CHECK(result == INT_MAX);
    CHECK(tkui_core_tree_removal_current(
              wide_read, NULL, INT_MAX, INT_MAX, TKUI_SELECTION_AFTER_REMOVE_NEXT, &result) ==
          TKUI_OK);
    CHECK(result == 0);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Runs headless checks and monitors for no leaks.
 * @return Zero on success, otherwise one; does not require SDL or Windows SDK.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    visibility_cases();
    validation_cases();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
