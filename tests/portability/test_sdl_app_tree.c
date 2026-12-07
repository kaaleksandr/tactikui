/** @file test_sdl_app_tree.c @brief Public UTF-8 model, resources and SDL TreeView rollback. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_app_list_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static int failures;

/**
 * @brief Logs a contract violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL tree: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks all factory failures until a permanent ID is successfully published.
 * @param app A non-null, live application on its UI thread.
 * @return Failure returns nothing; it leaves no nodes, resources, or spent IDs.
 */
static void factory(tkui_app *app)
{
    int attempt, success = 0;
    for (attempt = 0; attempt < 256 && !success; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Tree factory", 320, 200);
        tkui_widget *node;
        tkui_widget_id id = app->state.last_widget_id;
        size_t live = tkui_test_live_allocations();
        CHECK(window);
        tkui_test_fail_allocations_after(attempt);
        node = tkui_tree_view(window);
        tkui_test_reset_allocations();
        if (node)
        {
            CHECK(node->tree && node->tree->view && !node->tree->pending);
            CHECK(node->state.focus_policy == TKUI_FOCUS_STRONG);
            success = 1;
        }
        else
        {
            CHECK(app->state.last_widget_id == id && tkui_test_live_allocations() == live);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
        tkui_window_destroy(window);
    }
    CHECK(success);
}

/**
 * @brief Checks Unicode, links, removed IDs, text buffers, and published geometry.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; own resources are released with the window, data remains alive.
 */
static void items(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree items", 400, 280);
    tkui_widget *tree = tkui_tree_view(window);
    char buffer[64] = "keep";
    wchar_t wide[64];
    tkui_list_layout metrics;
    tkui_tree_hit_part part;
    int root, first, second, other, next;
    CHECK(tree);
    if (!tree)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_tree_view_reserve(tree, 16) == TKUI_OK);
    root = tkui_tree_view_add_item_utf8(tree, -1, "Root Ж 🚀", &root);
    first = tkui_tree_view_add_item(tree, root, L"ёжик", &first);
    second = tkui_tree_view_insert_item_utf8(tree, root, first, "Agy", NULL);
    other = tkui_tree_view_add_item_utf8(tree, -1, "Other", NULL);
    CHECK(root == 0 && first == 1 && second == 2 && other == 3);
    CHECK(tkui_tree_view_count(tree) == 4 && tkui_tree_view_get_parent(tree, first) == root);
    CHECK(tkui_tree_view_get_first_child(tree, root) == second);
    CHECK(tkui_tree_view_get_next_sibling(tree, second) == first);
    CHECK(tkui_tree_view_get_previous_sibling(tree, first) == second);
    CHECK(tkui_tree_view_get_item_depth(tree, first) == 1);
    CHECK(tkui_tree_view_get_item_data(tree, root) == &root);
    CHECK(tkui_tree_view_set_item_data(tree, root, &other) == TKUI_OK);
    CHECK(tkui_tree_view_get_item_data(tree, root) == &other);
    CHECK(tkui_tree_view_find_text(tree, root, L"ёжик") == first);
    CHECK(tkui_tree_view_find_text_utf8(tree, -1, "Other") == other);
    CHECK(tkui_tree_view_get_item_text_utf8(tree, root, buffer, 2) == strlen("Root Ж 🚀") + 1);
    CHECK(!strcmp(buffer, "keep"));
    CHECK(tkui_tree_view_get_item_text(tree, first, wide, 64) == 5 && !wcscmp(wide, L"ёжик"));
    CHECK(tkui_tree_view_set_item_text(tree, first, L"Обновлено") == TKUI_OK);
    CHECK(tkui_tree_view_set_item_text_utf8(tree, second, "Bgy") == TKUI_OK);
    CHECK(tkui_tree_view_get_visible_count(tree) == 2);
    CHECK(tkui_tree_view_get_visible_item(tree, 0) == root);
    CHECK(tkui_tree_view_get_visible_index(tree, first) == -1);
    CHECK(tkui_sdl_tree_view_metrics(tree->tree->view, &metrics) == TKUI_OK);
    CHECK(tkui_tree_view_hit_test(tree,
                                  metrics.body.right - tree->state.layout_bounds.left - 1,
                                  metrics.body.top - tree->state.layout_bounds.top +
                                      metrics.row_height / 2,
                                  &part) == root &&
          part == TKUI_TREE_HIT_ROW);
    CHECK(tkui_tree_view_hit_test(tree, INT_MAX, INT_MAX, &part) == -1 &&
          part == TKUI_TREE_HIT_NONE);
    CHECK(tkui_tree_view_sort(tree, root, 1, 0) == TKUI_OK);
    CHECK(tkui_tree_view_move_item(tree, first, other, -1) == TKUI_OK);
    CHECK(tkui_tree_view_get_parent(tree, first) == other);
    CHECK(tkui_tree_view_move_item(tree, other, first, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_remove_item(tree, other) == TKUI_OK);
    CHECK(tkui_tree_view_count(tree) == 2);
    CHECK(tkui_tree_view_get_item_text_utf8(tree, first, NULL, 0) == 0);
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "\xff", NULL) == -1);
    CHECK(tkui_tree_view_get_visible_item(tree, 2) == -1);
    CHECK(tkui_tree_view_set_item_text_utf8(tree, root, "\xff") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_clear(tree) == TKUI_OK && tkui_tree_view_count(tree) == 0);
    next = tkui_tree_view_add_item_utf8(tree, -1, "next", NULL);
    CHECK(next == 4 && tkui_tree_view_get_visible_index(tree, next) == 0);
    CHECK(tkui_tree_view_count(tkui_window_root(window)) == 0 &&
          tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    tkui_window_destroy(window);
}

/**
 * @brief Checks all failure points of each mutation and the late rollback of the neighboring list.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; each operation is successfully published at the end.
 */
static void rollback(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 20; ++operation)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Tree rollback", 400, 300);
        tkui_widget *tree = tkui_tree_view(window), *neighbor = tkui_list_box(window);
        int root = tkui_tree_view_add_item_utf8(tree, -1, "zgy", NULL);
        int other = tkui_tree_view_add_item_utf8(tree, -1, "Agy", NULL);
        int child = tkui_tree_view_add_item_utf8(tree, root, "child", NULL);
        int attempt, success = 0;
        tkui_style style = { 0 };
        style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
        style.font_size = 24;
        style.padding = 14;
        CHECK(tree && neighbor && child >= 0);
        CHECK(tkui_list_view_add_item_utf8(neighbor, "Neighbor Agy", NULL) == TKUI_OK);
        if (operation >= 13)
        {
            CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) ==
                  TKUI_OK);
        }
        if (operation == 15)
        {
            CHECK(tkui_tree_view_select_all(tree) == TKUI_OK);
        }
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_core_tree_item *previous = tree->tree->model.items;
            tkui_core_tree_row *projection = tree->tree->projection.rows;
            tkui_sdl_tree_view *view = tree->tree->view;
            tkui_sdl_list_view *neighbor_view = neighbor->list->view;
            uint64_t revision = tree->tree->model.revision;
            tkui_core_rect bounds = tree->state.layout_bounds;
            tkui_tree_view_state state = tree->state.tree_view;
            size_t live = tkui_test_live_allocations();
            tkui_status status = TKUI_OK;
            tkui_test_fail_allocations_after(attempt);
            switch (operation)
            {
                case 0:
                    status = tkui_tree_view_add_item_utf8(tree, -1, "new", NULL) < 0
                                 ? tkui_app_last_status(app)
                                 : TKUI_OK;
                    break;
                case 1:
                    status = tkui_tree_view_set_item_text_utf8(tree, root, "updated");
                    break;
                case 2:
                    status = tkui_tree_view_move_item(tree, child, other, -1);
                    break;
                case 3:
                    status = tkui_tree_view_remove_item(tree, root);
                    break;
                case 4:
                    status = tkui_tree_view_clear(tree);
                    break;
                case 5:
                    status = tkui_tree_view_sort(tree, -1, 1, 0);
                    break;
                case 6:
                    status = tkui_tree_view_set_item_data(tree, root, &operation);
                    break;
                case 7:
                    status = tkui_set_style(tree, &style);
                    break;
                case 8:
                    status = tkui_set_text_align(tree, TKUI_TEXT_RIGHT);
                    break;
                case 9:
                    status = tkui_tree_view_set_expanded(tree, root, 1);
                    break;
                case 10:
                    status = tkui_tree_view_set_children_hint(tree, other, 1);
                    break;
                case 11:
                    status =
                        tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION);
                    break;
                case 12:
                    status = tkui_tree_view_set_current_item(tree, root);
                    break;
                case 13:
                    status = tkui_tree_view_set_item_selected(tree, root, 1);
                    break;
                case 14:
                    status = tkui_tree_view_select_all(tree);
                    break;
                case 15:
                    status = tkui_tree_view_clear_selection(tree);
                    break;
                case 16:
                    status = tkui_tree_view_set_check_state(tree, root, TKUI_TREE_MIXED);
                    break;
                case 17:
                    status = tkui_tree_view_set_checkboxes(tree, 1);
                    break;
                case 18:
                    status = tkui_tree_view_set_row_height(tree, 12);
                    break;
                case 19:
                    status = tkui_tree_view_set_indentation(tree, 32);
                    break;
            }
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                if (operation == 6)
                {
                    CHECK(attempt == 0 && tree->tree->view == view);
                    CHECK(tree->tree->model.items == previous &&
                          tree->tree->projection.rows == projection);
                }
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(tree->tree->model.items == previous &&
                      tree->tree->model.revision == revision);
                CHECK(tree->tree->projection.rows == projection && tree->tree->model.next_id == 3);
                CHECK(tree->tree->view == view && neighbor->list->view == neighbor_view);
                CHECK(!tree->tree->pending && !neighbor->list->pending);
                CHECK(tree->state.text_align == TKUI_TEXT_LEFT);
                CHECK(!memcmp(&bounds, &tree->state.layout_bounds, sizeof(bounds)));
                CHECK(!memcmp(&state, &tree->state.tree_view, sizeof(state)));
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success);
        tkui_window_destroy(window);
    }
}

/** @brief The status of checking the publication of the choice until CHANGE and removal from the callback. */
typedef struct selection_events
{
    tkui_window *window;
    int changes, expected, destroy, checks;
} selection_events;

/**
 * @brief Reads the already published sample from CHANGE and closes the window on request.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed selection_events record, not NULL.
 * @return Returns nothing; when destroyed the window is marked for deletion.
 */
static void selection_event(tkui_event_utf8 *event, void *context)
{
    selection_events *events = (selection_events *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++events->changes;
        CHECK(tkui_tree_view_get_selected_count(event->source) == events->expected);
        CHECK(event->value == tkui_tree_view_get_current_item(event->source));
        CHECK(!event->source->tree->pending);
        if (events->destroy)
        {
            tkui_window_destroy(events->window);
        }
    }
    else if (event->type == TKUI_ITEM_CHECK)
    {
        ++events->checks;
        CHECK(tkui_tree_view_get_check_state(event->source, event->value) == TKUI_TREE_MIXED);
        CHECK(!event->source->tree->pending);
    }
}

/**
 * @brief Checks modes, aggregates, inheritance, order ID and current independence.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is destroyed from the last CHANGE.
 */
static void selection(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree selection", 320, 180);
    tkui_widget *tree = tkui_tree_view(window);
    int root = tkui_tree_view_add_item_utf8(tree, -1, "root", NULL);
    int first = tkui_tree_view_add_item_utf8(tree, root, "first", NULL);
    int second = tkui_tree_view_add_item_utf8(tree, root, "second", NULL);
    int other = tkui_tree_view_add_item_utf8(tree, -1, "other", NULL);
    int child, before;
    selection_events events = { window, 0, 1, 0, 0 };
    CHECK(tree && root >= 0 && other >= 0);
    CHECK(tkui_tree_view_ensure_visible(NULL, root) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_item_selected(NULL, root, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(tree, selection_event, &events, NULL) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == -1);
    CHECK(tkui_tree_view_get_checkboxes(tree) == 0);
    CHECK(tkui_tree_view_set_checkboxes(tree, 7) == TKUI_OK);
    CHECK(tkui_tree_view_get_checkboxes(tree) == 1);
    CHECK(tkui_tree_view_set_check_state(tree, root, TKUI_TREE_MIXED) == TKUI_OK);
    CHECK(events.checks == 1 && events.changes == 0);
    CHECK(tkui_tree_view_get_check_state(tree, first) == TKUI_TREE_UNCHECKED);
    CHECK(tkui_tree_view_set_check_state(tree, root, (tkui_tree_check_state)3) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_row_height(tree, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_row_height(tree, 257) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_row_height(tree, 12) == TKUI_OK);
    CHECK(tkui_tree_view_get_row_height(tree) == 12);
    CHECK(tkui_tree_view_set_indentation(tree, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_indentation(tree, 257) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_indentation(tree, 32) == TKUI_OK);
    CHECK(tkui_tree_view_get_indentation(tree) == 32);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_tree_view_set_check_state(tree, root, TKUI_TREE_MIXED) == TKUI_OK);
    CHECK(tkui_tree_view_set_checkboxes(tree, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_row_height(tree, 12) == TKUI_OK);
    CHECK(tkui_tree_view_set_indentation(tree, 32) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(events.checks == 1 && events.changes == 0);
    CHECK(tkui_tree_view_select_all(tree) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_current_item(tree, first) == TKUI_OK);
    CHECK(tkui_tree_view_is_expanded(tree, root));
    CHECK(tkui_tree_view_get_selected_item(tree, 0) == first);
    CHECK(tkui_tree_view_set_item_selected(tree, other, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == first);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(tkui_tree_view_get_check_state(tree, root) == TKUI_TREE_MIXED);
    CHECK(tkui_tree_view_is_item_selected(tree, first));
    CHECK(!tkui_tree_view_is_item_selected(tree, root));
    events.expected = 3;
    CHECK(tkui_tree_view_set_item_selected(tree, root, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_item(tree, 0) == root);
    CHECK(tkui_tree_view_get_selected_item(tree, 1) == first);
    CHECK(tkui_tree_view_get_selected_item(tree, 2) == second);
    events.expected = 4;
    child = tkui_tree_view_add_item_utf8(tree, root, "inherited", NULL);
    CHECK(tkui_tree_view_is_item_selected(tree, child));
    events.expected = 2;
    CHECK(tkui_tree_view_set_item_selected(tree, second, 0) == TKUI_OK);
    CHECK(tree->tree->model.items[root].selection_state == TKUI_TREE_MIXED);
    CHECK(tkui_tree_view_set_current_item(tree, other) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_item(tree, 0) == first);
    events.expected = 5;
    CHECK(tkui_tree_view_select_all(tree) == TKUI_OK);
    CHECK(tkui_tree_view_sort(tree, -1, 1, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_item(tree, 0) == root);
    before = events.changes;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_tree_view_select_all(tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_selected(tree, root, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(events.changes == before);
    events.expected = 0;
    CHECK(tkui_tree_view_clear_selection(tree) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == other);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_NONE_SELECTION) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_selected(tree, root, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_get_selected_item(tree, 0) == -1);
    CHECK(tkui_tree_view_set_selection_mode(tree, (tkui_tree_view_selection_mode)99) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_current_item(tree, -2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_current_item(tree, first) == TKUI_OK);
    events.expected = 1;
    events.destroy = 1;
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_SINGLE_SELECTION) == TKUI_OK);
}

/** @brief Borrowed state checks for undo, lazy loading and destruction from events. */
typedef struct expansion_events
{
    tkui_window *window;
    int root, sibling, mode, expanding, expanded, collapsed;
} expansion_events;

/**
 * @brief Checks the published state and changes the tree from the discovery events.
 * @param event The borrowed event at the time of callback, not NULL.
 * @param context Borrowing expansion_events record before window destruction, not NULL.
 * @return Returns nothing; mode 1 undoes, 2 loads, 3 deletes, 4 closes the window.
 */
static void expansion_event(tkui_event_utf8 *event, void *context)
{
    expansion_events *events = (expansion_events *)context;
    if (event->value != events->root)
    {
        return;
    }
    if (event->type == TKUI_EXPANDING)
    {
        ++events->expanding;
        CHECK(!tkui_tree_view_is_expanded(event->source, events->root));
        if (events->mode == 1)
        {
            event->cancel = 1;
        }
        else if (events->mode == 2)
        {
            CHECK(tkui_tree_view_set_expanded(event->source, events->root, 1) ==
                  TKUI_ERROR_ARGUMENT);
            CHECK(tkui_tree_view_set_expanded(event->source, events->root, 0) ==
                  TKUI_ERROR_ARGUMENT);
            CHECK(tkui_tree_view_set_expanded(event->source, events->sibling, 1) == TKUI_OK);
            CHECK(tkui_tree_view_add_item_utf8(event->source, events->root, "Lazy Agy", NULL) >= 0);
            CHECK(tkui_tree_view_set_children_hint(event->source, events->root, 0) == TKUI_OK);
        }
        else if (events->mode == 3)
        {
            CHECK(tkui_tree_view_remove_item(event->source, events->root) == TKUI_OK);
        }
        else if (events->mode == 4)
        {
            tkui_window_destroy(events->window);
        }
    }
    else if (event->type == TKUI_EXPANDED)
    {
        ++events->expanded;
        CHECK(tkui_tree_view_is_expanded(event->source, events->root));
        CHECK(!event->source->tree->pending && event->source->tree->view);
    }
    else if (event->type == TKUI_COLLAPSED)
    {
        ++events->collapsed;
        CHECK(!tkui_tree_view_is_expanded(event->source, events->root));
        CHECK(!event->source->tree->pending && event->source->tree->view);
    }
}

/**
 * @brief Tests undiscovery, child loading, reentry and safe deletion from callbacks.
 * @param app A non-null, live application on its UI thread.
 * @return It returns nothing; notifications only come after the model and the photo are published.
 */
static void expansion(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 5; ++mode)
    {
        expansion_events events = { 0 };
        tkui_widget *tree;
        events.mode = mode;
        events.window = tkui_window_create_utf8(app, "Tree expansion", 400, 240);
        tree = tkui_tree_view(events.window);
        CHECK(tree);
        events.root = tkui_tree_view_add_item_utf8(tree, -1, "Lazy root", NULL);
        events.sibling = tkui_tree_view_add_item_utf8(tree, -1, "Sibling", NULL);
        CHECK(tkui_tree_view_set_children_hint(tree, events.root, 1) == TKUI_OK);
        CHECK(tkui_tree_view_can_expand(tree, events.root));
        CHECK(tkui_on_event_utf8(tree, expansion_event, &events, NULL) == TKUI_OK);
        CHECK(tkui_tree_view_set_expanded(tree, events.root, 1) == TKUI_OK);
        CHECK(events.expanding == 1);
        if (mode == 4)
        {
            CHECK(events.expanded == 0);
            continue;
        }
        CHECK(!tree->tree->expanding);
        if (mode == 1 || mode == 3)
        {
            CHECK(events.expanded == 0 &&
                  tkui_tree_view_get_visible_count(tree) == (mode == 1 ? 2 : 1));
        }
        else
        {
            CHECK(events.expanded == 1);
            CHECK(tkui_tree_view_get_visible_count(tree) == (mode == 2 ? 3 : 2));
            if (mode == 2)
            {
                CHECK(tkui_tree_view_can_expand(tree, events.root));
                CHECK(tkui_tree_view_get_visible_item(tree, 1) ==
                      tkui_tree_view_get_first_child(tree, events.root));
            }
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_tree_view_set_expanded(tree, events.root, -5) == TKUI_OK);
            tkui_test_reset_allocations();
            CHECK(events.expanding == 1 && events.expanded == 1);
            CHECK(tkui_tree_view_set_expanded(tree, events.root, 0) == TKUI_OK);
            CHECK(events.collapsed == 1 && tkui_tree_view_get_visible_count(tree) == 2);
        }
        tkui_window_destroy(events.window);
    }
}

/**
 * @brief Checks for unfolding on selection, un-/delete from callbacks and scroll.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; windows closed by the handler are not reused.
 */
static void reveal(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 5; ++mode)
    {
        expansion_events events = { 0 };
        tkui_widget *tree;
        int child, last, index;
        tkui_status status;
        events.mode = mode;
        events.window = tkui_window_create_utf8(app, "Tree reveal", 320, 140);
        tree = tkui_tree_view(events.window);
        events.root = tkui_tree_view_add_item_utf8(tree, -1, "root", NULL);
        events.sibling = tkui_tree_view_add_item_utf8(tree, -1, "sibling", NULL);
        child = tkui_tree_view_add_item_utf8(tree, events.root, "child", NULL);
        CHECK(tkui_on_event_utf8(tree, expansion_event, &events, NULL) == TKUI_OK);
        status = tkui_tree_view_set_current_item(tree, child);
        if (mode == 4)
        {
            CHECK(status == TKUI_OK);
            continue;
        }
        if (mode == 1 || mode == 3)
        {
            CHECK(status == TKUI_ERROR_ARGUMENT);
            CHECK(tkui_tree_view_get_current_item(tree) == -1);
        }
        else
        {
            CHECK(status == TKUI_OK);
            CHECK(tkui_tree_view_get_current_item(tree) == child);
            CHECK(tkui_tree_view_is_item_selected(tree, child));
            CHECK(tkui_tree_view_set_expanded(tree, events.root, 0) == TKUI_OK);
            CHECK(tkui_tree_view_get_current_item(tree) == events.root);
        }
        CHECK(tkui_on_event_utf8(tree, NULL, NULL, NULL) == TKUI_OK);
        last = -1;
        for (index = 0; index < 20; ++index)
        {
            last = tkui_tree_view_add_item_utf8(tree, -1, "scroll Agy", NULL);
        }
        child = tkui_tree_view_get_current_item(tree);
        CHECK(tkui_tree_view_ensure_visible(tree, last) == TKUI_OK);
        CHECK(tree->state.tree_view.top > 0);
        CHECK(tkui_tree_view_get_current_item(tree) == child);
        CHECK(tkui_tree_view_ensure_visible(tree, events.sibling) == TKUI_OK);
        CHECK(tree->state.tree_view.top == tkui_tree_view_get_visible_index(tree, events.sibling));
        CHECK(tkui_tree_view_set_current_item(tree, last) == TKUI_OK);
        CHECK(tkui_tree_view_get_current_item(tree) == last);
        CHECK(tkui_tree_view_remove_item(tree, last) == TKUI_OK);
        CHECK(tkui_tree_view_get_current_item(tree) != last);
        CHECK(tkui_tree_view_ensure_visible(tree, last) == TKUI_ERROR_ARGUMENT);
        tkui_window_destroy(events.window);
    }
}

/**
 * @brief Checks all themes, high contrast, disabled and partial redrawing of the window.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the renderer uses the finished snapshots without memory allocations.
 */
static void rendering(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree draw", 400, 240);
    tkui_widget *tree = tkui_tree_view(window);
    uint32_t *full = (uint32_t *)calloc(400 * 240, sizeof(*full));
    uint32_t *partial = (uint32_t *)calloc(400 * 240, sizeof(*partial));
    tkui_raster_surface surface = { 0 };
    int preset, dark;
    CHECK(tree && full && partial);
    if (tree && full && partial)
    {
        CHECK(tkui_tree_view_add_item_utf8(tree, -1, "Agy ЁЙ jqp", NULL) >= 0);
        surface.width = surface.stride_pixels = 400;
        surface.height = 240;
        surface.clip.right = 400;
        surface.clip.bottom = 240;
        surface.alpha = 0xff000000u;
        for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
        {
            for (dark = 0; dark < 2; ++dark)
            {
                CHECK(tkui_app_set_preset(app,
                                          (tkui_theme_preset)preset,
                                          dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                      TKUI_OK);
                memset(full, 0, 400 * 240 * sizeof(*full));
                surface.pixels = full;
                tkui_test_fail_allocations_after(0);
                CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
                tkui_test_reset_allocations();
            }
        }
        memset(full, 0, 400 * 240 * sizeof(*full));
        surface.pixels = full;
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        memcpy(partial, full, 400 * 240 * sizeof(*partial));
        surface.pixels = partial;
        surface.clip.left = 20;
        surface.clip.top = 10;
        surface.clip.right = 200;
        surface.clip.bottom = 90;
        /* Canvas restores the background of the dirty area before drawing; repeat this step. */
        {
            int x, y;
            for (y = surface.clip.top; y < surface.clip.bottom; ++y)
            {
                for (x = surface.clip.left; x < surface.clip.right; ++x)
                {
                    partial[y * 400 + x] = 0;
                }
            }
        }
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK(!memcmp(full, partial, 400 * 240 * sizeof(*full)));
        tkui_set_enabled(tree, 0);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        tkui_set_enabled(tree, 1);
        app->state.high_contrast = 1;
        CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        app->state.high_contrast = 0;
    }
    free(partial);
    free(full);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the factory, model, transactions and CPU drawing of the public SDL TreeView.
 * @return Zero on success, otherwise one; the application is released until leak checked.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factory(app);
        items(app);
        rollback(app);
        selection(app);
        expansion(app);
        reveal(app);
        rendering(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
