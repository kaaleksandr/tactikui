/** @file test_sdl_app_tree_batch.c @brief Packet events, frozen drawing, and SDL TreeView bypass. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Logs a contract violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The source string with the condition.
 * @return Returns nothing; increases failures and prints diagnostics on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL tree batch: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/** @brief Waiting for the final CHANGE; the window can be closed from the callback. */
typedef struct batch_events
{
    int changes, expected, destroy, checks;
    tkui_window *window;
} batch_events;

/**
 * @brief Verifies the group publication before the selection event and closes the window when prompted.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed batch_events record, not NULL.
 * @return Returns nothing; reuse of a closed tree is prohibited.
 */
static void batch_receive(tkui_event_utf8 *event, void *context)
{
    batch_events *events = (batch_events *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++events->changes;
        CHECK(!event->source->state.tree_view.update_depth);
        CHECK(!event->source->tree->batch_view && !event->source->tree->batch_selection);
        CHECK(tkui_tree_view_get_selected_count(event->source) == events->expected);
        if (events->destroy)
        {
            tkui_window_destroy(events->window);
        }
    }
    else if (event->type == TKUI_ITEM_CHECK)
    {
        ++events->checks;
        CHECK(event->source->state.tree_view.update_depth > 0);
        CHECK(event->source->tree->batch_view);
    }
}

/**
 * @brief Checks all group preparation failures and inline without new allocations.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the original snapshot is saved on each failure.
 */
static void rollback(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Batch rollback", 320, 180);
    tkui_widget *tree = tkui_tree_view(window);
    int attempt, success = 0;
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "root Agy", NULL) >= 0);
    CHECK(tkui_tree_view_end_update(tree) == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 256 && !success; ++attempt)
    {
        tkui_sdl_tree_view *view = tree->tree->view;
        uint64_t revision = tree->tree->model.revision;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_tree_view_begin_update(tree);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(tree->state.tree_view.update_depth == 1 && tree->tree->batch_view == view);
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
            CHECK(tkui_tree_view_end_update(tree) == TKUI_OK);
            CHECK(tree->state.tree_view.update_depth == 1);
            CHECK(tkui_tree_view_end_update(tree) == TKUI_OK);
            tkui_test_reset_allocations();
            CHECK(!tree->tree->batch_view && !tree->tree->batch_selection);
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && !tree->state.tree_view.update_depth);
            CHECK(tree->tree->view == view && tree->tree->model.revision == revision);
            CHECK(!tree->tree->batch_view && !tree->tree->batch_selection);
            CHECK(tkui_test_live_allocations() == live);
        }
    }
    CHECK(success);
    tree->state.tree_view.update_depth = INT_MAX;
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_ERROR_ARGUMENT);
    tree->state.tree_view.update_depth = 0;
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the final states, the absence of false CHANGE and the change of selected IDs.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the final CHANGE closes the window.
 */
static void selection(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Batch selection", 320, 180);
    tkui_widget *tree = tkui_tree_view(window);
    int root = tkui_tree_view_add_item_utf8(tree, -1, "root", NULL);
    int child = tkui_tree_view_add_item_utf8(tree, root, "child", NULL);
    int other = tkui_tree_view_add_item_utf8(tree, -1, "other", NULL);
    int added, before;
    batch_events events = { 0, 3, 0, 0, window };
    CHECK(tkui_tree_view_set_current_item(tree, root) == TKUI_OK);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(tkui_on_event_utf8(tree, batch_receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_check_state(tree, root, TKUI_TREE_MIXED) == TKUI_OK);
    CHECK(events.checks == 1 && !events.changes);
    CHECK(tkui_tree_view_select_all(tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_current_item(tree, other) == TKUI_OK);
    CHECK(!events.changes && tkui_tree_view_get_selected_count(tree) == 3);
    CHECK(tkui_tree_view_end_update(tree) == TKUI_OK && !events.changes);
    CHECK(tkui_tree_view_end_update(tree) == TKUI_OK && events.changes == 1);
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_selected(tree, child, 0) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_selected(tree, child, 1) == TKUI_OK);
    CHECK(tkui_tree_view_end_update(tree) == TKUI_OK && events.changes == 1);
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    CHECK(tkui_tree_view_remove_item(tree, child) == TKUI_OK);
    added = tkui_tree_view_add_item_utf8(tree, root, "replacement", NULL);
    CHECK(added > other);
    CHECK(tkui_tree_view_end_update(tree) == TKUI_OK && events.changes == 2);
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    added = tkui_tree_view_add_item_utf8(tree, root, "temporary", NULL);
    CHECK(tkui_tree_view_remove_item(tree, added) == TKUI_OK);
    CHECK(tkui_tree_view_end_update(tree) == TKUI_OK && events.changes == 2);
    events.expected = 4;
    added = tkui_tree_view_add_item_utf8(tree, root, "inherited", NULL);
    CHECK(events.changes == 3);
    events.expected = 3;
    CHECK(tkui_tree_view_remove_item(tree, added) == TKUI_OK && events.changes == 4);
    CHECK(tkui_tree_view_get_current_item(tree) == other);
    before = events.changes;
    CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_NONE_SELECTION) == TKUI_OK);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(events.changes == before);
    events.expected = 1;
    events.destroy = 1;
    CHECK(tkui_tree_view_end_update(tree) == TKUI_OK && events.changes == before + 1);
}

/**
 * @brief Draws the entire window into an independent CPU buffer without transitions.
 * @param window Live window 320x180 physical px, not NULL.
 * @param pixels Output is at least 320*180 uint32_t, not NULL; does not pass ownership.
 * @return Returns nothing; the renderer error is logged by a condition.
 */
static void draw(tkui_window *window, uint32_t *pixels)
{
    tkui_raster_surface surface = { pixels, 320, 180, 320, { 0, 0, 320, 180 }, 0 };
    memset(pixels, 0, 320 * 180 * sizeof(*pixels));
    CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
}

/**
 * @brief Compares the actual drawing to/within the group and checks the publication on the outer end.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; window and CPU buffers are released.
 */
static void rendering(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Batch rendering", 320, 180);
    tkui_widget *tree = tkui_tree_view(window);
    int root = tkui_tree_view_add_item_utf8(tree, -1, "Root Agy", NULL);
    uint32_t *before = (uint32_t *)malloc(320 * 180 * sizeof(*before));
    uint32_t *after = (uint32_t *)malloc(320 * 180 * sizeof(*after));
    int animate = app->state.animate_controls;
    CHECK(before && after);
    app->state.animate_controls = 0;
    if (before && after)
    {
        draw(window, before);
        CHECK(tkui_tree_view_begin_update(tree) == TKUI_OK);
        CHECK(tkui_tree_view_set_current_item(tree, root) == TKUI_OK);
        CHECK(tkui_tree_view_set_item_text_utf8(tree, root, "Updated Ж Agy") == TKUI_OK);
        draw(window, after);
        CHECK(!memcmp(before, after, 320 * 180 * sizeof(*before)));
        CHECK(tkui_tree_view_end_update(tree) == TKUI_OK);
        draw(window, after);
        CHECK(memcmp(before, after, 320 * 180 * sizeof(*before)) != 0);
    }
    app->state.animate_controls = animate;
    free(after);
    free(before);
    tkui_window_destroy(window);
}

/** @brief Lazy loading, undo, memory, and shutdown contexts for bulk unfolding. */
typedef struct expansion_events
{
    tkui_window *window;
    int root, mode, added, expanding;
} expansion_events;

/**
 * @brief Changes the model to EXPANDING, keeping the right to process only the source IDs.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed expansion_events record, not NULL.
 * @return Returns nothing; mode 1 cancels, mode 2 calls OOM, mode 3 closes the window.
 */
static void expanding(tkui_event_utf8 *event, void *context)
{
    expansion_events *events = (expansion_events *)context;
    if (event->type == TKUI_EXPANDING)
    {
        ++events->expanding;
        if (events->mode == 1)
        {
            event->cancel = 1;
        }
        else if (events->mode == 2)
        {
            tkui_test_fail_allocations_after(0);
        }
        else if (events->mode == 3)
        {
            tkui_window_destroy(events->window);
        }
        else if (event->value == events->root)
        {
            events->added = tkui_tree_view_add_item_utf8(event->source, events->root, "lazy", NULL);
            CHECK(tkui_tree_view_set_children_hint(event->source, events->added, 1) == TKUI_OK);
        }
    }
}

/**
 * @brief Checks lazy ID, cancel and end group after OOM/destruction from unfold.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the group's open resources are also released when the window is closed.
 */
static void expansion(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 4; ++mode)
    {
        expansion_events events = { 0 };
        tkui_widget *tree;
        tkui_status status;
        events.mode = mode;
        events.window = tkui_window_create_utf8(app, "Batch expansion", 320, 180);
        tree = tkui_tree_view(events.window);
        events.root = tkui_tree_view_add_item_utf8(tree, -1, "root", NULL);
        CHECK(tkui_tree_view_set_children_hint(tree, events.root, 1) == TKUI_OK);
        CHECK(tkui_on_event_utf8(tree, expanding, &events, NULL) == TKUI_OK);
        status = tkui_tree_view_expand_all(tree);
        tkui_test_reset_allocations();
        CHECK(status == (mode == 2 ? TKUI_ERROR_MEMORY : TKUI_OK));
        CHECK(events.expanding == 1);
        if (mode == 3)
        {
            continue;
        }
        CHECK(!tree->state.tree_view.update_depth && !tree->tree->batch_view);
        CHECK(tkui_tree_view_is_expanded(tree, events.root) == (mode == 0));
        if (!mode)
        {
            CHECK(events.added >= 0 && !tkui_tree_view_is_expanded(tree, events.added));
            CHECK(tkui_tree_view_collapse_all(tree) == TKUI_OK);
            CHECK(!tkui_tree_view_is_expanded(tree, events.root));
        }
        tkui_window_destroy(events.window);
    }
}

/**
 * @brief Runs batch checks and verifies that resources are fully released.
 * @return 0 on success, otherwise 1; the attachment is destroyed before leak testing.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        rollback(app);
        selection(app);
        rendering(app);
        expansion(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
