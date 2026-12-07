/** @file tree_consumer.h @brief General script of the installed TreeView core for C99/C++14. */
#ifndef TACTIK_TEST_TREE_CONSUMER_H
#define TACTIK_TEST_TREE_CONSUMER_H
#include <tactik/core/tkui_tree_model.h>
#include <tactik/core/tkui_tree_selection.h>
#include <tactik/core/tkui_tree_sort.h>
#include <tactik/core/tkui_tree_navigation.h>
#include <tactik/core/tkui_tree_search.h>
#include <tactik/core/tkui_tree_removal.h>
#include <tactik/core/tkui_tree_input.h>
#include <tactik/core/tkui_list_layout.h>
#include <tactik/core/tkui_raster_marks.h>
#include <string.h>

/**
 * @brief Checks model, projection, navigation, search, input and replacement after removal without SDK.
 * @return 1 if linking and behavior are correct, otherwise 0; resources are always released.
 */
static int check_installed_tree(void)
{
    tkui_tree_model model, copy;
    tkui_tree_projection view;
    tkui_core_rect slot = { 0, 0, 20, 20 }, arrow;
    tkui_raster_point points[3];
    tkui_tree_navigation_result navigation;
    tkui_tree_key_state key = { { -1, -1, -1, 0, 0 }, 3, 0, 2, 0, 0, 0, 0 };
    tkui_tree_key_result action;
    tkui_tree_pointer_state pointer = { 0, 0, TKUI_TREE_HIT_EXPANDER, TKUI_TREE_HIT_EXPANDER, 1, 0,
                                        0, 1 };
    tkui_tree_pointer_result pointer_action;
    tkui_prefix_search search;
    int found = -1;
    int root = -1, first = -1, second = -1, order_changed = -1, valid = 0;
    tkui_core_tree_model_init(&model);
    tkui_core_prefix_search_reset(&search);
    tkui_core_tree_model_init(&copy);
    memset(&view, 0, sizeof(view));
    if (tkui_core_tree_model_insert(&model, -1, -1, "root", NULL, &root) != TKUI_OK ||
        tkui_core_tree_model_insert(&model, root, -1, "z", NULL, &first) != TKUI_OK ||
        tkui_core_tree_model_insert(&model, root, -1, "a", NULL, &second) != TKUI_OK ||
        tkui_core_tree_model_set_expanded(&model, root, 1) != TKUI_OK ||
        tkui_core_tree_model_select(&model, first, 1) != TKUI_OK ||
        tkui_core_tree_model_sort(&model, root, 1, 0) != TKUI_OK ||
        tkui_core_tree_model_clone(&model, &copy) != TKUI_OK ||
        tkui_core_tree_projection_build(&copy, &view) != TKUI_OK)
    {
        goto cleanup;
    }
    if (tkui_core_tree_pointer(&pointer, TKUI_TREE_POINTER_UP, &pointer_action) != TKUI_OK ||
        !pointer_action.toggle_expanded || pointer_action.activate || pointer_action.current ||
        tkui_core_tree_key(&key, TKUI_TREE_KEY_END, &action) != TKUI_OK ||
        action.action != TKUI_TREE_KEY_ACTION_ROW || action.row != 2 || !action.handled ||
        !action.reset_search || view.count != 3 || view.rows[1].item != second ||
        view.rows[2].depth != 1 ||
        tkui_core_row_navigate(view.count, 0, 2, TKUI_ROW_PAGE_DOWN) != 2 ||
        tkui_core_tree_model_navigate(&copy, root, TKUI_TREE_NAVIGATE_RIGHT, &navigation) !=
            TKUI_OK ||
        navigation.action != TKUI_TREE_NAVIGATION_CURRENT || navigation.item != second ||
        tkui_core_tree_model_visible_current(&copy, second, &found) != TKUI_OK || found != second ||
        tkui_core_tree_search_character(&search, &copy, &view, root, 'A', 1, &found) != TKUI_OK ||
        found != second || tkui_core_tree_projection_index(&view, first) != 2 ||
        copy.items[root].selection_state != TKUI_TREE_MIXED ||
        tkui_core_tree_model_set_data(&copy, root, &model) != TKUI_OK ||
        tkui_core_tree_model_set_children_hint(&copy, second, 1) != TKUI_OK ||
        tkui_core_tree_model_set_check(&copy, first, TKUI_TREE_CHECKED) != TKUI_OK ||
        tkui_core_tree_model_removal_current(
            &copy, second, second, TKUI_SELECTION_AFTER_REMOVE_NEXT, &found) != TKUI_OK ||
        found != first || tkui_core_tree_model_remove(&copy, root) != TKUI_OK)
    {
        goto cleanup;
    }
    /* References to kernels also check C exports without private include directories. */
    if (!tkui_raster_chevron_geometry(&slot, 10, 1, &arrow, points) || arrow.left != 5 ||
        points[1].x != 10 || points[1].y != 12 || tkui_core_tree_selection_subtree(NULL, -1, 1) ||
        tkui_core_tree_selection_parents(NULL, -1) ||
        tkui_core_tree_sort_apply(NULL, -1, 1, 0, &order_changed) != TKUI_ERROR_ARGUMENT ||
        order_changed != 0)
    {
        goto cleanup;
    }
    tkui_core_tree_model_dispose(&copy);
    valid = view.count == 3 && view.rows[0].item == root &&
            tkui_core_tree_projection_index(&view, first) == 2 && model.count == 3;
cleanup:
    tkui_core_tree_projection_dispose(&view);
    tkui_core_tree_model_dispose(&copy);
    tkui_core_tree_model_dispose(&model);
    return valid;
}
#endif
