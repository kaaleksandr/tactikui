/** @file test_tree_projection.c @brief Snapshots of visible strings, reverse IDs and model properties. */
#include <tactik/core/tkui_tree_model.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The row number of the condition to be tested.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree projection: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks independent snapshots of uncovered branches, tombstones and failure preparations.
 * @return Returns nothing; the snapshot undergoes the removal of the source model.
 */
static void projection(void)
{
    tkui_tree_model model;
    tkui_tree_projection view = { 0 }, snapshot;
    tkui_core_tree_row rows[4];
    int a, b, c, d, e;
    size_t live;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "A", NULL, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "B", NULL, &b) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, b, -1, "C", NULL, &c) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "D", NULL, &d) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "hole", NULL, &e) == TKUI_OK);
    CHECK(tkui_core_tree_model_remove(&model, e) == TKUI_OK);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(view.count == 2 && view.next_id == 5 && view.revision == model.revision);
    CHECK(view.rows[0].item == a && view.rows[0].depth == 0);
    CHECK(view.rows[1].item == d && view.rows[1].depth == 0);
    CHECK(tkui_core_tree_projection_index(&view, b) == -1);
    CHECK(tkui_core_tree_projection_index(&view, c) == -1);
    CHECK(tkui_core_tree_projection_index(&view, e) == -1);
    CHECK(tkui_core_tree_projection_index(&view, -1) == -1);
    CHECK(tkui_core_tree_projection_index(&view, 100) == -1);
    CHECK(tkui_core_tree_projection_index(NULL, a) == -1);
    CHECK(tkui_core_tree_model_set_expanded(&model, a, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, b, 1) == TKUI_OK);
    CHECK(view.count == 2 && view.revision != model.revision);
    snapshot = view;
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_ERROR_MEMORY);
    CHECK(view.rows == snapshot.rows && view.indices == snapshot.indices);
    CHECK(view.count == snapshot.count && view.revision == snapshot.revision);
    CHECK(tkui_test_live_allocations() == live);
    CHECK(tkui_core_tree_projection_build(NULL, &view) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_projection_build(&model, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_reset_allocations();
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(view.count == 4 && view.rows[2].item == c && view.rows[2].depth == 2);
    CHECK(tkui_core_tree_projection_index(&view, c) == 2);
    memcpy(rows, view.rows, sizeof(rows));
    CHECK(tkui_core_tree_model_move(&model, b, -1, a) == TKUI_OK);
    CHECK(!memcmp(rows, view.rows, sizeof(rows)));
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(view.rows[0].item == b && view.rows[0].depth == 0);
    CHECK(view.rows[1].item == c && view.rows[1].depth == 1);
    CHECK(view.rows[2].item == a && view.rows[2].depth == 0);
    CHECK(tkui_core_tree_projection_index(&view, a) == 2);
    CHECK(tkui_core_tree_model_remove(&model, b) == TKUI_OK);
    CHECK(tkui_core_tree_projection_index(&view, c) == 1);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(view.count == 2 && tkui_core_tree_projection_index(&view, c) == -1);
    tkui_core_tree_model_clear(&model);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(!view.count && view.next_id == 5);
    CHECK(tkui_core_tree_projection_index(&view, a) == -1);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "new", NULL, &e) == TKUI_OK);
    CHECK(e == 5);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    tkui_core_tree_model_dispose(&model);
    CHECK(view.count == 1 && view.rows[0].item == 5 && view.rows[0].depth == 0);
    CHECK(tkui_core_tree_projection_index(&view, 5) == 0);
    tkui_core_tree_projection_dispose(&view);
    CHECK(!view.rows && !view.indices && !view.revision);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(!view.rows && !view.indices && !view.count && view.revision == model.revision);
    tkui_core_tree_projection_dispose(&view);
    tkui_test_reset_allocations();
}

/**
 * @brief Checks property constraints, no-selections, no-op, and choice independence.
 * @return Returns nothing; old/new data remains the property of the test.
 */
static void metadata(void)
{
    tkui_tree_model model, copy;
    int item, data = 42;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    tkui_core_tree_model_init(&copy);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "leaf", NULL, &item) == TKUI_OK);
    CHECK(tkui_core_tree_model_select(&model, item, 1) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_set_data(&model, item, &data) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_children_hint(&model, item, -5) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_check(&model, item, TKUI_TREE_MIXED) == TKUI_OK);
    CHECK(model.items[item].data == &data && model.items[item].has_children_hint == 1);
    CHECK(model.items[item].selection_state == TKUI_TREE_CHECKED && data == 42);
    revision = model.revision;
    CHECK(tkui_core_tree_model_set_data(&model, item, &data) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_children_hint(&model, item, 2) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_check(&model, item, TKUI_TREE_MIXED) == TKUI_OK);
    CHECK(model.revision == revision);
    CHECK(tkui_core_tree_model_set_data(&model, -1, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_data(NULL, item, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_children_hint(&model, 99, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_check(&model, item, (tkui_tree_check_state)-1) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_check(&model, item, (tkui_tree_check_state)3) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(model.revision == revision);
    tkui_test_reset_allocations();
    CHECK(tkui_core_tree_model_clone(&model, &copy) == TKUI_OK);
    CHECK(copy.items[item].data == &data && copy.items[item].has_children_hint);
    CHECK(copy.items[item].check_state == TKUI_TREE_MIXED);
    CHECK(tkui_core_tree_model_set_data(&model, item, NULL) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_children_hint(&model, item, 0) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_check(&model, item, TKUI_TREE_UNCHECKED) == TKUI_OK);
    CHECK(copy.items[item].data == &data && copy.items[item].has_children_hint);
    tkui_core_tree_model_dispose(&model);
    tkui_core_tree_model_dispose(&copy);
}

/**
 * @brief Tests deep visible projection and recursively-free collapsing.
 * @return Nothing is returned; the model and projection own resources are released.
 */
static void deep_projection(void)
{
    tkui_tree_model model;
    tkui_tree_projection view = { 0 };
    int index, item = -1, parent = -1;
    tkui_core_tree_model_init(&model);
    for (index = 0; index < 20000; ++index)
    {
        CHECK(tkui_core_tree_model_insert(&model, parent, -1, "", NULL, &item) == TKUI_OK);
        CHECK(tkui_core_tree_model_set_expanded(&model, item, 1) == TKUI_OK);
        parent = item;
    }
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(view.count == 20000 && view.rows[19999].depth == 19999);
    for (index = 0; index < view.count; ++index)
    {
        CHECK(view.rows[index].item == index && view.indices[index] == index);
    }
    CHECK(tkui_core_tree_model_set_expanded(&model, 0, 0) == TKUI_OK);
    CHECK(tkui_core_tree_projection_build(&model, &view) == TKUI_OK);
    CHECK(view.count == 1 && view.rows[0].item == 0 && view.indices[19999] == -1);
    tkui_core_tree_model_dispose(&model);
    tkui_core_tree_projection_dispose(&view);
}

/**
 * @brief Runs headless visibility/property checks and monitors its own leaks.
 * @return Zero on success, otherwise one; window and font resources are not needed.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    projection();
    metadata();
    deep_projection();
    tkui_core_tree_projection_dispose(NULL);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
