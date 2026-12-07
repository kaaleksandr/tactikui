/** @file test_sdl_app_tree_input.c @brief Real SDL router and common TreeView commands. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The condition string in the source file.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL tree input: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Passes the command key to the actual router under the application guards.
 * @param window A live window with a tree focus, not NULL; callback can close the window.
 * @param key The TKUI_SDL_KEY command key or Unicode scalar.
 * @param modifiers Ctrl/Shift/Alt or 0 mask.
 * @return Controller status; router is checked separately.
 */
static tkui_status key_event(tkui_window *window, uint32_t key, unsigned modifiers)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.modifiers = modifiers;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Closes the window from ACTIVATE to check the continuation of the input without use-after-free.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed live window before the first ACTIVATE, not NULL.
 * @return Returns nothing; the closed window is not used after returning the router.
 */
static void close_on_activate(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_ACTIVATE)
    {
        tkui_window_destroy((tkui_window *)context);
    }
}

/**
 * @brief Unfolds for Right check without changing current and visible projection.
 * @param event The borrowed event before returning, not NULL.
 * @param context Unused. May be NULL.
 * @return Returns nothing; EXPANDING gets cancel=1.
 */
static void cancel_expansion(tkui_event_utf8 *event, void *context)
{
    (void)context;
    if (event->type == TKUI_EXPANDING)
    {
        event->cancel = 1;
    }
}

/**
 * @brief Tests navigation on the measured projection and return to the already displayed rows.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is closed from ACTIVATE.
 */
static void keyboard(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree keyboard", 320, 140);
    tkui_widget *tree = tkui_tree_view(window);
    int root = tkui_tree_view_add_item_utf8(tree, -1, "root", NULL);
    int child = tkui_tree_view_add_item_utf8(tree, root, "child", NULL);
    int grandchild = tkui_tree_view_add_item_utf8(tree, child, "grandchild", NULL);
    int row, last = -1, top;
    for (row = 0; row < 10; ++row)
    {
        last = tkui_tree_view_add_item_utf8(tree, -1, "row Agy", NULL);
    }
    CHECK(tree && grandchild >= 0 && last >= 0);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&window->input, tree->state.id) == TKUI_SDL_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    CHECK(tkui_on_event_utf8(tree, cancel_expansion, NULL, NULL) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK);
    CHECK(!tkui_tree_view_is_expanded(tree, root));
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    CHECK(tkui_on_event_utf8(tree, NULL, NULL, NULL) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_tree_view_is_expanded(tree, root));
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    CHECK(key_event(window, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == child);
    CHECK(key_event(window, '*', 0) == TKUI_OK);
    CHECK(tkui_tree_view_is_expanded(tree, child));
    CHECK(key_event(window, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == grandchild);
    CHECK(key_event(window, TKUI_SDL_KEY_LEFT, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == child);
    CHECK(key_event(window, '-', 0) == TKUI_OK);
    CHECK(!tkui_tree_view_is_expanded(tree, child));
    CHECK(key_event(window, '+', 0) == TKUI_OK);
    CHECK(tkui_tree_view_is_expanded(tree, child));
    CHECK(tkui_tree_view_set_checkboxes(tree, 1) == TKUI_OK);
    CHECK(key_event(window, ' ', 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_check_state(tree, child) == TKUI_TREE_CHECKED);
    CHECK(tkui_tree_view_get_check_state(tree, root) == TKUI_TREE_UNCHECKED);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(key_event(window, ' ', 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_count(tree) == 0);
    CHECK(tkui_tree_view_get_check_state(tree, child) == TKUI_TREE_CHECKED);
    CHECK(key_event(window, 'a', TKUI_SDL_MOD_CONTROL) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_count(tree) == tkui_tree_view_count(tree));
    /* Going to unvisited lines does not copy the model or tree snapshot. */
    tkui_test_fail_allocations_after(0);
    CHECK(key_event(window, TKUI_SDL_KEY_END, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_tree_view_get_current_item(tree) == last && tree->state.tree_view.top > 0);
    top = tree->state.tree_view.top;
    CHECK(key_event(window, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_CONTROL) == TKUI_OK);
    CHECK(tree->state.tree_view.top == top - 1);
    CHECK(tkui_tree_view_get_current_item(tree) == last);
    tkui_test_fail_allocations_after(0);
    CHECK(key_event(window, TKUI_SDL_KEY_HOME, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    CHECK(key_event(window, TKUI_SDL_KEY_HOME, TKUI_SDL_MOD_CONTROL) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == root && tree->state.tree_view.top == 0);
    CHECK(key_event(window, TKUI_SDL_KEY_PAGE_DOWN, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) != root);
    CHECK(key_event(window, TKUI_SDL_KEY_PAGE_UP, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    CHECK(tkui_on_event_utf8(tree, close_on_activate, window, NULL) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
}

/**
 * @brief Checks the commands of an empty tree without allocations, false current and capture.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is destroyed after the allocator is restored.
 */
static void empty(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Empty tree", 240, 140);
    tkui_widget *tree = tkui_tree_view(window);
    CHECK(tree);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&window->input, tree->state.id) == TKUI_SDL_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(key_event(window, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_LEFT, 0) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_HOME, 0) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_END, 0) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
    CHECK(key_event(window, ' ', 0) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_F2, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_tree_view_get_current_item(tree) == -1);
    CHECK(!window->input.captured);
    tkui_window_destroy(window);
}

/**
 * @brief Passes the pointer to the actual router with the physical px converted to SDL units.
 * @param window A live test window, not NULL; callback can close it.
 * @param type MOVE/DOWN/UP.
 * @param x Horizontal coordinate of the window in physical px, including negative values.
 * @param y The vertical coordinate of the window in physical px, including negative values.
 * @param clicks The number of clicks; 2 is double click.
 * @return Controller status; SDK guard restored before return.
 */
static tkui_status pointer_event(
    tkui_window *window, tkui_sdl_event_type type, int x, int y, unsigned clicks)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = type;
    event.x = (float)((double)x * window->size.width / window->size.pixel_width);
    event.y = (float)((double)y * window->size.height / window->size.pixel_height);
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.clicks = clicks;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Finds the inner point of the semantic part on the real geometry of the renderer.
 * @param tree A live hosted TreeView, not NULL.
 * @param item Live visible ID.
 * @param part ROW/EXPANDER/CHECKBOX.
 * @param x Required X output in physical px window.
 * @param y Required output Y in physical px window.
 * @return Returns nothing; missing a point is logged as an error.
 */
static void hit_point(tkui_widget *tree, int item, tkui_tree_hit_part part, int *x, int *y)
{
    tkui_list_layout metrics;
    tkui_tree_hit_part found;
    int row = tkui_tree_view_get_visible_index(tree, item);
    CHECK(tkui_sdl_tree_view_metrics(tree->tree->view, &metrics) == TKUI_OK);
    *y = metrics.body.top + (row - tree->state.tree_view.top) * metrics.row_height +
         metrics.row_height / 2;
    for (*x = metrics.body.left + 2; *x < metrics.body.right - 2; ++*x)
    {
        if (tkui_sdl_tree_view_hit(tree->tree->view, *x, *y, &found) == item && found == part)
        {
            return;
        }
    }
    CHECK(0);
}

/** @brief Pointer event counters and request to delete a string from CHANGE. */
typedef struct pointer_events
{
    int activated, checks, remove, reenter, x, y;
    tkui_window *window;
} pointer_events;

/**
 * @brief Checks the capture before action and removes the string from CHANGE on request.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed pointer_events record, not NULL.
 * @return Returns nothing; the deleted string should not capture the subsequent release.
 */
static void pointer_receive(tkui_event_utf8 *event, void *context)
{
    pointer_events *events = (pointer_events *)context;
    if (event->type == TKUI_ACTIVATE)
    {
        ++events->activated;
    }
    else if (event->type == TKUI_ITEM_CHECK)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, event->source);
        ++events->checks;
        CHECK(!window->input.captured && !event->source->state.pressed);
    }
    else if (event->type == TKUI_CHANGE && events->remove)
    {
        int item = event->value;
        events->remove = 0;
        CHECK(tkui_tree_view_remove_item(event->source, item) == TKUI_OK);
    }
    else if (event->type == TKUI_CHANGE && events->reenter)
    {
        events->reenter = 0;
        CHECK(pointer_event(events->window, TKUI_SDL_EVENT_POINTER_DOWN, events->x, events->y, 1) ==
              TKUI_OK);
    }
}

/**
 * @brief Checks the selection of the completed string without allocations, gestures, capture loss and transitions.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is released after all gestures are undone.
 */
static void pointer(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree pointer", 320, 180);
    tkui_widget *tree = tkui_tree_view(window);
    int root = tkui_tree_view_add_item_utf8(tree, -1, "root", NULL);
    int child = tkui_tree_view_add_item_utf8(tree, root, "child", NULL);
    int other = tkui_tree_view_add_item_utf8(tree, -1, "other", NULL);
    int x, y, other_x, other_y, saved_animate = app->state.animate_controls;
    uint64_t now, deadline;
    pointer_events events = { 0, 0, 0, 0, 0, 0, window };
    CHECK(tkui_tree_view_set_expanded(tree, root, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_checkboxes(tree, 1) == TKUI_OK);
    CHECK(tkui_on_event_utf8(tree, pointer_receive, &events, NULL) == TKUI_OK);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    hit_point(tree, child, TKUI_TREE_HIT_ROW, &x, &y);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == child);
    CHECK(window->input.captured == tree->state.id && tree->state.pressed);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 1) == TKUI_OK);
    CHECK(events.activated == 1 && !window->input.captured);
    hit_point(tree, root, TKUI_TREE_HIT_EXPANDER, &x, &y);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == child);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 1) == TKUI_OK);
    CHECK(!tkui_tree_view_is_expanded(tree, root));
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    hit_point(tree, root, TKUI_TREE_HIT_ROW, &x, &y);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 2) == TKUI_OK);
    CHECK(tkui_tree_view_is_expanded(tree, root) && events.activated == 2);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 2) == TKUI_OK);
    CHECK(events.activated == 2);
    CHECK(tkui_tree_view_set_current_item(tree, other) == TKUI_OK);
    hit_point(tree, root, TKUI_TREE_HIT_CHECKBOX, &x, &y);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == other);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_check_state(tree, root) == TKUI_TREE_CHECKED && events.checks == 1);
    CHECK(tkui_tree_view_set_selection_mode(tree, TKUI_TREE_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(tkui_tree_view_clear_selection(tree) == TKUI_OK);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == root);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_count(tree) == 2 && events.checks == 1);
    CHECK(tkui_tree_view_get_check_state(tree, root) == TKUI_TREE_CHECKED);
    hit_point(tree, other, TKUI_TREE_HIT_ROW, &other_x, &other_y);
    tkui_test_fail_allocations_after(0);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, other_x, other_y, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_tree_view_get_current_item(tree) == other &&
          window->input.captured == tree->state.id);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 1) == TKUI_OK);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, other_x, other_y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_count(tree) == 2 && events.activated == 2);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    tkui_set_enabled(tree, 0);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(!window->input.captured && tree->state.tree_view.pressed == -1);
    CHECK(!tree->tree->motion_active);
    tkui_set_enabled(tree, 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 1) == TKUI_OK);
    tkui_set_visible(tree, 0);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(!window->input.captured && tree->state.tree_view.pressed == -1);
    CHECK(!tree->tree->motion_active);
    tkui_set_visible(tree, 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, x, y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_selected_count(tree) == 2);
    app->state.animate_controls = 0;
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_MOVE, x, y, 0) == TKUI_OK);
    app->state.animate_controls = 1;
    tkui_test_fail_allocations_after(0);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_MOVE, other_x, other_y, 0) == TKUI_OK);
    now = tkui_sdl_ticks();
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_tree_motion(tree, now, &deadline, 0));
    CHECK(deadline == now + 15);
    deadline = UINT64_MAX;
    CHECK(!tkui_sdl_app_tree_motion(tree, now + 121, &deadline, 0));
    CHECK(deadline == UINT64_MAX);
    tkui_test_reset_allocations();
    app->state.animate_controls = saved_animate;
    hit_point(tree, root, TKUI_TREE_HIT_ROW, &events.x, &events.y);
    events.reenter = 1;
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, other_x, other_y, 1) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == root && tree->state.tree_view.pressed == root);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, events.x, events.y, 1) == TKUI_OK);
    CHECK(events.activated == 3);
    events.remove = 1;
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_DOWN, other_x, other_y, 1) == TKUI_OK);
    CHECK(!tkui_core_tree_model_item(&tree->tree->model, other));
    CHECK(!window->input.captured);
    CHECK(pointer_event(window, TKUI_SDL_EVENT_POINTER_UP, other_x, other_y, 1) == TKUI_OK);
    CHECK(events.activated == 3);
    tkui_window_destroy(window);
}

/**
 * @brief Deliver the wheel to the real router in the center of the accessible tree.
 * @param window Live test window, not NULL.
 * @param tree Its live hosted TreeView is not NULL.
 * @param dx SDL horizontal steps to the right; final value.
 * @param dy SDL vertical steps up; final value.
 * @param modifiers Shift/Ctrl/Alt or 0 mask.
 * @return Controller status, including MEMORY; model and balances are saved on failure.
 */
static tkui_status wheel_event(
    tkui_window *window, tkui_widget *tree, float dx, float dy, unsigned modifiers)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.x = (float)((double)(tree->state.layout_bounds.left + 20) * window->size.width /
                      window->size.pixel_width);
    event.y = (float)((double)(tree->state.layout_bounds.top + 20) * window->size.height /
                      window->size.pixel_height);
    event.delta_x = dx;
    event.delta_y = dy;
    event.modifiers = modifiers;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks the wheel, re-scroll, and position of the tree after hiding and showing.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the application system settings are restored.
 */
static void wheel(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree wheel", 180, 120);
    tkui_widget *tree = tkui_tree_view(window);
    uint32_t saved_lines = app->preferences.wheel_lines, saved_chars = app->preferences.wheel_chars;
    tkui_list_layout metrics;
    tkui_layout compact = tkui_get_layout(tree);
    int row;
    for (row = 0; row < 24; ++row)
    {
        CHECK(tkui_tree_view_add_item_utf8(
                  tree, -1, "A very long Unicode caption Жж Agy with more text", NULL) >= 0);
    }
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_tree_view_set_current_item(tree, 0) == TKUI_OK);
    app->preferences.wheel_lines = 2;
    app->preferences.wheel_chars = 3;
    CHECK(wheel_event(window, tree, -1000000, 0, 0) == TKUI_OK);
    CHECK(wheel_event(window, tree, 0, -0.5f, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top == 0 && tree->tree->wheel_y == 0.5);
    tkui_test_fail_allocations_after(0);
    CHECK(wheel_event(window, tree, 0, -0.5f, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top == 2 && tree->tree->wheel_y == 0);
    CHECK(tkui_tree_view_get_current_item(tree) == 0 &&
          tkui_tree_view_get_selected_count(tree) == 1);
    /* Return to previous page and horizontal scroll use the same snapshot. */
    CHECK(wheel_event(window, tree, 0, 1, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top == 0);
    CHECK(wheel_event(window, tree, 0, -1, 0) == TKUI_OK);
    CHECK(wheel_event(window, tree, 1, 0, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.left == 3 * tkui_sdl_app_px(window, 8));
    CHECK(wheel_event(window, tree, 0, -1, TKUI_SDL_MOD_SHIFT) == TKUI_OK);
    CHECK(tree->state.tree_view.left == 6 * tkui_sdl_app_px(window, 8));
    tkui_test_reset_allocations();
    app->preferences.wheel_lines = app->preferences.wheel_chars = 0;
    CHECK(wheel_event(window, tree, 1, -1, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top == 2 &&
          tree->state.tree_view.left == 6 * tkui_sdl_app_px(window, 8));
    app->preferences.wheel_lines = app->preferences.wheel_chars = UINT32_MAX;
    CHECK(tkui_sdl_tree_view_metrics(tree->tree->view, &metrics) == TKUI_OK);
    CHECK(wheel_event(window, tree, -1000000, 1000000, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top == 0 && tree->state.tree_view.left == 0);
    CHECK(wheel_event(window, tree, 0, -1, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top ==
          (metrics.body.bottom - metrics.body.top) / metrics.row_height);
    CHECK(wheel_event(window, tree, 1000000, -1000000, 0) == TKUI_OK);
    CHECK(tree->state.tree_view.top > 0 && tree->state.tree_view.left > 0);
    CHECK(!tree->tree->wheel_x && !tree->tree->wheel_y);
    /* After hiding, the navigation limits the position to a 120 px high reserve area. */
    compact.height = 48;
    compact.grow = 0;
    CHECK(tkui_set_layout(tree, &compact) == TKUI_OK);
    CHECK(tkui_tree_view_set_row_height(tree, 24) == TKUI_OK);
    CHECK(tkui_tree_view_ensure_visible(tree, 0) == TKUI_OK);
    CHECK(tkui_sdl_tree_view_metrics(tree->tree->view, &metrics) == TKUI_OK);
    CHECK((metrics.body.bottom - metrics.body.top) / metrics.row_height < 118 / metrics.row_height);
    tkui_set_visible(tree, 0);
    CHECK(!tree->state.layout_placed);
    CHECK(tkui_tree_view_ensure_visible(tree, 23) == TKUI_OK);
    tkui_set_visible(tree, 1);
    CHECK(tree->state.layout_placed);
    CHECK(tree->state.tree_view.top == 24 - 118 / metrics.row_height);
    CHECK(tree->state.tree_view.current == 0);
    app->preferences.wheel_lines = saved_lines;
    app->preferences.wheel_chars = saved_chars;
    tkui_window_destroy(window);
}

/**
 * @brief Passes the confirmed UTF-8 or preedit to the actual router under the application guards.
 * @param window A live window with text focus, not NULL; callback can close the window.
 * @param type TEXT or COMPOSITION.
 * @param text Borrowing text before return; may be invalid UTF-8 for error checking.
 * @return Controller status; borrowed text is not released.
 */
static tkui_status text_event(tkui_window *window, tkui_sdl_event_type type, const char *text)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = type;
    event.text = (char *)text;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/** @brief The search counter and the request to continue TEXT or close from CHANGE. */
typedef struct search_events
{
    tkui_window *window;
    int changes, reenter, destroy;
} search_events;

/**
 * @brief Checks the prefix publishing before CHANGE, re-types the text or closes the window.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed search_events record, not NULL.
 * @return Returns nothing; the nested input continues with a new prefix.
 */
static void search_receive(tkui_event_utf8 *event, void *context)
{
    search_events *events = (search_events *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++events->changes;
        CHECK(event->source->state.tree_view.search.length > 0);
        if (events->reenter)
        {
            events->reenter = 0;
            CHECK(event->source->state.tree_view.search.length == 1);
            CHECK(text_event(events->window, TKUI_SDL_EVENT_TEXT, "lpi") == TKUI_OK);
        }
        else if (events->destroy)
        {
            tkui_window_destroy(events->window);
        }
    }
}

/**
 * @brief Checks Unicode TEXT/IME, hidden nodes, OOM, re-entry and session ownership.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the final CHANGE closes the active search session with the window.
 */
static void typed_search(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tree search", 360, 240);
    tkui_widget *tree = tkui_tree_view(window);
    tkui_widget *edit = tkui_edit_line_utf8(window, "unchanged");
    search_events events = { window, 0, 0, 0 };
    int hidden, attempt, success = 0;
    uint64_t deadline = UINT64_MAX;
    CHECK(tree && edit);
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "Alpha", NULL) == 0);
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "Alpine", NULL) == 1);
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "Жук", NULL) == 2);
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "жара", NULL) == 3);
    CHECK(tkui_tree_view_add_item_utf8(tree, -1, "𐐀test", NULL) == 4);
    hidden = tkui_tree_view_add_item_utf8(tree, -1, "Hidden", NULL);
    CHECK(tkui_tree_view_add_item_utf8(tree, hidden, "Zebra", NULL) >= 0);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&window->input, tree->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_active(tree->tree->search_session));
    CHECK(tkui_on_event_utf8(tree, search_receive, &events, NULL) == TKUI_OK);
    CHECK(key_event(window, 'a', 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == -1 && !tree->state.tree_view.search.length);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "Alpi") == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 1 && events.changes == 1);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "ж") == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 2 && events.changes == 2);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "Ж") == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 3 && events.changes == 3);
    CHECK(text_event(window, TKUI_SDL_EVENT_COMPOSITION, "𐐨") == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    CHECK(key_event(window, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 3 && events.changes == 3 &&
          tree->tree->composing);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "\xff") == TKUI_ERROR_FORMAT);
    CHECK(tree->tree->composing && tkui_tree_view_get_current_item(tree) == 3);
    CHECK(key_event(window, TKUI_SDL_KEY_ESCAPE, 0) == TKUI_OK && !tree->tree->composing);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "𐐨") == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 4 && events.changes == 4);
    for (attempt = 0; attempt < 512 && !success; ++attempt)
    {
        tkui_prefix_search before = tree->state.tree_view.search;
        tkui_sdl_tree_view *view = tree->tree->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = text_event(window, TKUI_SDL_EVENT_TEXT, "Alpi");
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&before, &tree->state.tree_view.search, sizeof(before)));
            CHECK(tree->tree->view == view && tkui_tree_view_get_current_item(tree) == 4);
            CHECK(events.changes == 4 && tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && tkui_tree_view_get_current_item(tree) == 1 && events.changes == 5);
    CHECK(tree->state.tree_view.search.length == 4);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "n") == TKUI_OK);
    CHECK(tree->state.tree_view.search.length == 5 && events.changes == 5);
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "z") == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 1 && !tkui_tree_view_is_expanded(tree, hidden));
    CHECK(tkui_sdl_input_focus(&window->input, edit->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(!tkui_sdl_edit_session_active(tree->tree->search_session));
    CHECK(!tree->state.tree_view.search.length);
    CHECK(tkui_sdl_input_focus(&window->input, tree->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    events.reenter = 1;
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "a") == TKUI_OK);
    CHECK(tkui_tree_view_get_current_item(tree) == 1 && events.changes == 7);
    CHECK(tree->state.tree_view.search.length == 4);
    tkui_set_enabled(tree, 0);
    CHECK(!tkui_sdl_edit_session_active(tree->tree->search_session));
    CHECK(!tree->state.tree_view.search.length && !tree->tree->composing);
    tkui_set_enabled(tree, 1);
    CHECK(tkui_sdl_input_focus(&window->input, tree->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    events.destroy = 1;
    CHECK(text_event(window, TKUI_SDL_EVENT_TEXT, "ж") == TKUI_OK);
}

/**
 * @brief Runs real router checks and checks the release of application resources.
 * @return 0 on success, otherwise 1; the attachment is destroyed before leak testing.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        keyboard(app);
        empty(app);
        pointer(app);
        wheel(app);
        typed_search(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
