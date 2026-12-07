/** @file test_tree_model.c @brief Persistent IDs, branch links, Unicode and TreeView atomicity. */
#include <tactik/core/tkui_tree_model.h>
#include <tactik/core/tkui_tree_selection.h>
#include <tactik/core/tkui_tree_sort.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The condition string in the source.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree model: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the links, depths, and completeness of the bypass regardless of the ID order.
 * @param model A live model with correctly addressable nodes, not NULL.
 * @return Returns nothing; limits the bypass for random loop diagnostics.
 */
static void invariant(const tkui_tree_model *model)
{
    int item, count = 0, previous_root = -1;
    for (item = tkui_core_tree_model_next(model, -1, 0); item >= 0 && count <= model->count;
         item = tkui_core_tree_model_next(model, item, 0))
    {
        const tkui_core_tree_item *node = tkui_core_tree_model_item(model, item);
        CHECK(node);
        if (!node)
        {
            break;
        }
        ++count;
        if (node->parent >= 0)
        {
            CHECK(node->depth == model->items[node->parent].depth + 1);
            if (node->previous < 0)
            {
                CHECK(model->items[node->parent].first_child == item);
            }
            if (node->next < 0)
            {
                CHECK(model->items[node->parent].last_child == item);
            }
        }
        else
        {
            CHECK(node->depth == 0 && node->previous == previous_root);
            previous_root = item;
        }
        if (node->previous >= 0)
        {
            CHECK(model->items[node->previous].next == item);
            CHECK(model->items[node->previous].parent == node->parent);
        }
        if (node->next >= 0)
        {
            CHECK(model->items[node->next].previous == item);
        }
    }
    CHECK(count == model->count && previous_root == model->last);
}

/**
 * @brief Checks Unicode, string aliases, positions, transfers and saving of deleted IDs.
 * @return Returns nothing; frees up all of the model's own resources.
 */
static void behavior(void)
{
    tkui_tree_model model;
    int a, b, c, d, e, data = 42, next_id;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    CHECK(model.first == -1 && model.last == -1 && model.revision == 1);
    CHECK(tkui_core_tree_model_next(&model, -1, 1) == -1);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Корень 🚀", &data, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "B", NULL, &b) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "é", NULL, &c) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, c, "値", NULL, &d) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, c, -1, "leaf", NULL, &e) == TKUI_OK);
    CHECK(a == 0 && b == 1 && c == 2 && d == 3 && e == 4);
    invariant(&model);
    CHECK(model.items[a].data == &data && model.items[a].first_child == d);
    CHECK(tkui_core_tree_model_contains(&model, a, e));
    CHECK(!tkui_core_tree_model_contains(&model, d, c));
    CHECK(tkui_core_tree_model_next(&model, a, 1) == b);
    CHECK(tkui_core_tree_model_set_expanded(&model, a, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_next(&model, a, 1) == d);
    CHECK(tkui_core_tree_model_next(&model, c, 1) == b);
    CHECK(tkui_core_tree_model_set_expanded(&model, c, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_next(&model, c, 1) == e);
    CHECK(tkui_core_tree_model_set_text(&model, a, model.items[a].text + 2) == TKUI_OK);
    CHECK(!strcmp(model.items[a].text, "орень 🚀"));
    CHECK(tkui_core_tree_model_insert(&model, -1, a, model.items[a].text, NULL, &next_id) ==
          TKUI_OK);
    invariant(&model);
    CHECK(next_id == 5 && model.first == 5 && model.last == b);
    revision = model.revision;
    CHECK(tkui_core_tree_model_move(&model, c, a, c) == TKUI_OK);
    CHECK(tkui_core_tree_model_move(&model, c, a, -1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, c, 2) == TKUI_OK);
    CHECK(model.revision == revision);
    CHECK(tkui_core_tree_model_move(&model, c, b, -1) == TKUI_OK);
    CHECK(model.items[c].depth == 1 && model.items[e].depth == 2);
    CHECK(model.items[a].last_child == d && model.items[d].next == -1);
    invariant(&model);
    CHECK(tkui_core_tree_model_move(&model, c, -1, b) == TKUI_OK);
    CHECK(model.items[c].depth == 0 && model.items[e].depth == 1);
    CHECK(tkui_core_tree_model_move(&model, b, -1, model.first) == TKUI_OK);
    invariant(&model);
    CHECK(model.first == b && model.last == c);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_remove(&model, c) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!tkui_core_tree_model_item(&model, c) && !tkui_core_tree_model_item(&model, e));
    CHECK(model.last == a && model.count == 4 && model.next_id == 6);
    invariant(&model);
    tkui_core_tree_model_clear(&model);
    CHECK(model.count == 0 && model.next_id == 6 && model.first == -1 && model.last == -1);
    CHECK(data == 42 && !tkui_core_tree_model_item(&model, a));
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "new", NULL, &next_id) == TKUI_OK);
    CHECK(next_id == 6);
    model.revision = UINT64_MAX;
    CHECK(tkui_core_tree_model_set_text(&model, next_id, "") == TKUI_OK);
    CHECK(model.revision == 1);
    tkui_core_tree_model_dispose(&model);
    CHECK(!model.items && model.first == -1 && model.last == -1 && !model.next_id);
}

/**
 * @brief Checks for incorrect assignments, loops, Unicode and depth protection before mutation.
 * @return Returns nothing; model and insert output are preserved in case of errors.
 */
static void invalid_arguments(void)
{
    tkui_tree_model model;
    int a, b, c, output = 777;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "A", NULL, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "B", NULL, &b) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "C", NULL, &c) == TKUI_OK);
    revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_insert(NULL, -1, -1, "", NULL, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_insert(&model, -2, -1, "", NULL, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_insert(&model, -1, b, "", NULL, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, NULL, NULL, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "\xc0\xaf", NULL, &output) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "", NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_move(&model, a, b, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_move(&model, a, a, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_move(&model, b, -1, b) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_move(&model, b, -2, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_move(&model, -1, -1, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_text(&model, a, "\xed\xa0\x80") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_text(&model, -1, "") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_set_expanded(&model, -1, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_remove(&model, 100) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_reserve(&model, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_clone(NULL, &model) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_clone(&model, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_clone(&model, &model) == TKUI_OK);
    CHECK(!tkui_core_tree_model_item(NULL, 0));
    CHECK(!tkui_core_tree_model_contains(&model, a, -1));
    CHECK(tkui_core_tree_model_next(&model, 100, 0) == -1);
    CHECK(output == 777 && model.revision == revision && model.count == 3);
    /* Artificial boundary depth allows to check overflow without billions of nodes. */
    model.items[c].depth = INT_MAX;
    CHECK(tkui_core_tree_model_insert(&model, c, -1, "", NULL, &output) == TKUI_ERROR_MEMORY);
    CHECK(tkui_core_tree_model_move(&model, a, c, -1) == TKUI_ERROR_MEMORY);
    model.items[c].depth = INT_MAX - 1;
    CHECK(tkui_core_tree_model_move(&model, a, c, -1) == TKUI_ERROR_MEMORY);
    model.items[c].depth = 0;
    tkui_test_reset_allocations();
    CHECK(model.revision == revision && model.items[a].parent == -1);
    invariant(&model);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Checks every copy and paste failure, clone independence and tombstones.
 * @return Returns nothing; the allocation counter should return to the original.
 */
static void allocation_failures(void)
{
    tkui_tree_model source, result;
    tkui_core_tree_item *old_items;
    int a, b, item, attempt, capacity, next_id;
    uint64_t revision;
    size_t live;
    tkui_core_tree_model_init(&source);
    tkui_core_tree_model_init(&result);
    CHECK(tkui_core_tree_model_insert(&source, -1, -1, "A", NULL, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&source, a, -1, "B", &source, &b) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&source, a, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&source, -1, -1, "hole", NULL, &item) == TKUI_OK);
    CHECK(tkui_core_tree_model_remove(&source, item) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&result, -1, -1, "destination", NULL, &item) == TKUI_OK);
    old_items = result.items;
    revision = result.revision;
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 3; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_core_tree_model_clone(&source, &result) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(result.items == old_items && result.revision == revision);
        CHECK(!strcmp(result.items[0].text, "destination"));
        CHECK(tkui_test_live_allocations() == live);
    }
    CHECK(tkui_core_tree_model_clone(&source, &result) == TKUI_OK);
    CHECK(result.next_id == 3 && result.count == 2 && result.revision == source.revision);
    CHECK(result.items != source.items && result.items[a].text != source.items[a].text);
    CHECK(!result.items[2].text && result.items[b].data == &source && result.items[a].expanded);
    CHECK(tkui_core_tree_model_set_text(&result, a, "independent") == TKUI_OK);
    CHECK(!strcmp(source.items[a].text, "A"));
    while (source.next_id < source.capacity)
    {
        CHECK(tkui_core_tree_model_insert(&source, -1, -1, "", NULL, &item) == TKUI_OK);
    }
    old_items = source.items;
    capacity = source.capacity;
    next_id = source.next_id;
    revision = source.revision;
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 2; ++attempt)
    {
        item = -7;
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_core_tree_model_insert(&source, -1, -1, source.items[a].text, NULL, &item) ==
              TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(item == -7 && source.items == old_items && source.capacity == capacity);
        CHECK(source.next_id == next_id && source.revision == revision);
        CHECK(tkui_test_live_allocations() == live);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_set_text(&source, a, source.items[a].text) == TKUI_ERROR_MEMORY);
    CHECK(tkui_core_tree_model_reserve(&source, capacity + 1) == TKUI_ERROR_MEMORY);
    CHECK(tkui_core_tree_model_move(&source, b, -1, a) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(source.items == old_items && !strcmp(source.items[a].text, "A"));
    invariant(&source);
    invariant(&result);
    tkui_core_tree_model_dispose(&source);
    tkui_core_tree_model_dispose(&result);
}

/**
 * @brief Checks insertion into full/partial selection and aggregation after move/delete.
 * @return Returns nothing; the selection does not change independent markers and works without allocations.
 */
static void branch_selection(void)
{
    tkui_tree_model model, copy;
    tkui_core_tree_selection empty = { 0 };
    int a, b, c, d, e, f;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    tkui_core_tree_model_init(&copy);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "A", NULL, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "B", NULL, &b) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "C", NULL, &c) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, b, -1, "D", NULL, &d) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "E", NULL, &e) == TKUI_OK);
    model.items[d].check_state = TKUI_TREE_MIXED;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_select(&model, b, 1) == TKUI_OK);
    CHECK(model.items[b].selection_state == TKUI_TREE_CHECKED);
    CHECK(model.items[d].selection_state == TKUI_TREE_CHECKED);
    CHECK(model.items[a].selection_state == TKUI_TREE_MIXED);
    CHECK(model.items[c].selection_state == TKUI_TREE_UNCHECKED);
    CHECK(model.items[d].check_state == TKUI_TREE_MIXED);
    revision = model.revision;
    CHECK(tkui_core_tree_model_select(&model, d, 1) == TKUI_OK);
    CHECK(model.revision == revision);
    CHECK(tkui_core_tree_model_select(&model, -1, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(model.revision == revision);
    CHECK(tkui_core_tree_model_select(&model, c, 1) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_CHECKED);
    CHECK(tkui_core_tree_model_select(&model, d, 0) == TKUI_OK);
    CHECK(model.items[b].selection_state == TKUI_TREE_UNCHECKED);
    CHECK(model.items[a].selection_state == TKUI_TREE_MIXED);
    tkui_test_reset_allocations();
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "mixed child", NULL, &f) == TKUI_OK);
    CHECK(model.items[f].selection_state == TKUI_TREE_UNCHECKED);
    CHECK(model.items[a].selection_state == TKUI_TREE_MIXED);
    CHECK(tkui_core_tree_model_remove(&model, f) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_MIXED);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_select(&model, a, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_move(&model, c, e, -1) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_CHECKED);
    CHECK(model.items[e].selection_state == TKUI_TREE_CHECKED);
    CHECK(tkui_core_tree_model_move(&model, e, a, -1) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_CHECKED);
    CHECK(!tkui_core_tree_selection_subtree(NULL, a, 1));
    CHECK(!tkui_core_tree_selection_parents(NULL, a));
    CHECK(!tkui_core_tree_selection_subtree(&empty, a, 1));
    CHECK(!tkui_core_tree_selection_parents(&empty, a));
    tkui_test_reset_allocations();
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "F", NULL, &f) == TKUI_OK);
    CHECK(model.items[f].selection_state == TKUI_TREE_CHECKED);
    CHECK(tkui_core_tree_model_select(&model, f, 0) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_MIXED);
    CHECK(tkui_core_tree_model_clone(&model, &copy) == TKUI_OK);
    CHECK(copy.items[a].selection_state == TKUI_TREE_MIXED);
    CHECK(copy.items[d].check_state == TKUI_TREE_MIXED);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_remove(&model, f) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_CHECKED);
    CHECK(tkui_core_tree_model_remove(&model, b) == TKUI_OK);
    CHECK(model.items[a].selection_state == TKUI_TREE_CHECKED);
    CHECK(tkui_core_tree_model_select(&model, a, 0) == TKUI_OK);
    CHECK(model.items[e].selection_state == TKUI_TREE_UNCHECKED);
    CHECK(model.items[c].selection_state == TKUI_TREE_UNCHECKED);
    tkui_test_reset_allocations();
    CHECK(copy.items[a].selection_state == TKUI_TREE_MIXED);
    invariant(&model);
    invariant(&copy);
    tkui_core_tree_model_dispose(&model);
    tkui_core_tree_model_dispose(&copy);
}

/**
 * @brief Tests the stability of Unicode sorting, range boundaries, and memory failure before mutation.
 * @return Returns nothing; ID, selection, data, and disclosure are preserved.
 */
static void branch_sort(void)
{
    tkui_tree_model model;
    tkui_core_tree_item snapshot[8];
    tkui_core_tree_sort empty = { 0 };
    int a, b, c, d, e, f, g, h, order_changed = -1;
    uint64_t revision;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "б", &model, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "А", NULL, &b) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "а", NULL, &c) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Б", NULL, &d) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "z", NULL, &e) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, a, -1, "a", NULL, &f) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, e, -1, "z", NULL, &g) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, e, -1, "a", NULL, &h) == TKUI_OK);
    CHECK(tkui_core_tree_model_select(&model, f, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, a, 1) == TKUI_OK);
    memcpy(snapshot, model.items, sizeof(snapshot));
    revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_sort(&model, -1, 1, 0) == TKUI_ERROR_MEMORY);
    CHECK(!memcmp(snapshot, model.items, sizeof(snapshot)) && model.revision == revision);
    CHECK(tkui_core_tree_model_sort(&model, -2, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_sort(&model, 100, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_sort(NULL, -1, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_sort_apply(NULL, -1, 1, 0, &order_changed) == TKUI_ERROR_ARGUMENT);
    CHECK(order_changed == 0);
    CHECK(tkui_core_tree_sort_apply(&empty, -1, 1, 0, &order_changed) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_sort_apply(&empty, -1, 1, 0, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_reset_allocations();
    CHECK(tkui_core_tree_model_sort(&model, -1, 0, 0) == TKUI_OK);
    CHECK(model.first == b && model.items[b].next == c && model.items[c].next == a);
    CHECK(model.items[a].next == d && model.last == d);
    CHECK(model.items[a].first_child == e && model.items[e].first_child == g);
    CHECK(model.items[a].data == &model && model.items[a].expanded);
    CHECK(model.items[f].selection_state == TKUI_TREE_CHECKED);
    CHECK(model.items[a].selection_state == TKUI_TREE_MIXED);
    revision = model.revision;
    CHECK(tkui_core_tree_model_sort(&model, -1, 0, 0) == TKUI_OK);
    CHECK(model.revision == revision);
    CHECK(tkui_core_tree_model_move(&model, c, -1, b) == TKUI_OK);
    CHECK(tkui_core_tree_model_sort(&model, -1, 0, 1) == TKUI_OK);
    CHECK(model.first == a && model.items[a].next == d);
    CHECK(model.items[d].next == c && model.items[c].next == b && model.last == b);
    CHECK(tkui_core_tree_model_sort(&model, a, 0, 0) == TKUI_OK);
    CHECK(model.items[a].first_child == f && model.items[a].last_child == e);
    CHECK(model.items[e].first_child == g);
    CHECK(tkui_core_tree_model_sort(&model, a, 1, 0) == TKUI_OK);
    CHECK(model.items[e].first_child == h && model.items[e].last_child == g);
    invariant(&model);
    tkui_core_tree_model_dispose(&model);
    tkui_test_fail_allocations_after(0);
    revision = model.revision;
    CHECK(tkui_core_tree_model_sort(&model, -1, 1, 0) == TKUI_OK);
    CHECK(model.revision == revision);
    tkui_test_reset_allocations();
}

/**
 * @brief Tests broad rearrangement with reverse order ID and invariant node data.
 * @return Returns nothing; all strings and cache are freed.
 */
static void wide_sort(void)
{
    tkui_tree_model model;
    int index, item, count = 1000;
    char text[16];
    tkui_core_tree_model_init(&model);
    for (index = 0; index < count; ++index)
    {
        snprintf(text, sizeof(text), "%05d", count - index - 1);
        CHECK(tkui_core_tree_model_insert(&model, -1, -1, text, &model, &item) == TKUI_OK);
    }
    CHECK(tkui_core_tree_model_sort(&model, -1, 1, 0) == TKUI_OK);
    item = model.first;
    for (index = 0; index < count; ++index)
    {
        CHECK(item == count - index - 1);
        if (item < 0 || item >= model.next_id)
        {
            break;
        }
        CHECK(model.items[item].data == &model);
        item = model.items[item].next;
    }
    CHECK(item == -1);
    invariant(&model);
    CHECK(tkui_core_tree_model_sort(&model, -1, 1, 1) == TKUI_OK);
    CHECK(model.first == 0 && model.last == count - 1);
    invariant(&model);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Checks deep branch and delete without spending stack depth.
 * @return Returns nothing; all resources are freed, deep bypass is not recursive.
 */
static void deep_tree(void)
{
    tkui_tree_model model;
    int index, item = -1, parent = -1, count = 0;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_reserve(&model, 20000) == TKUI_OK);
    for (index = 0; index < 20000; ++index)
    {
        CHECK(tkui_core_tree_model_insert(&model, parent, -1, "", NULL, &item) == TKUI_OK);
        parent = item;
    }
    CHECK(model.items[item].depth == 19999);
    CHECK(tkui_core_tree_model_contains(&model, 0, item));
    invariant(&model);
    for (item = tkui_core_tree_model_next(&model, -1, 0); item >= 0;
         item = tkui_core_tree_model_next(&model, item, 0))
    {
        ++count;
    }
    CHECK(count == 20000);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_tree_model_select(&model, 0, 1) == TKUI_OK);
    CHECK(model.items[19999].selection_state == TKUI_TREE_CHECKED);
    CHECK(tkui_core_tree_model_select(&model, 19999, 0) == TKUI_OK);
    CHECK(model.items[0].selection_state == TKUI_TREE_UNCHECKED);
    CHECK(tkui_core_tree_model_sort(&model, -1, 1, 0) == TKUI_OK);
    CHECK(tkui_core_tree_model_remove(&model, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!model.count && model.next_id == 20000 && model.first == -1 && model.last == -1);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "new", NULL, &item) == TKUI_OK);
    CHECK(item == 20000);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Launches a headless contract model with leak control.
 * @return Zero on success, otherwise one; does not require SDL or text stack.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    behavior();
    invalid_arguments();
    allocation_failures();
    branch_selection();
    branch_sort();
    wide_sort();
    deep_tree();
    tkui_core_tree_model_clear(NULL);
    tkui_core_tree_model_dispose(NULL);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
