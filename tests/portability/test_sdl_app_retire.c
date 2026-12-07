/** @file test_sdl_app_retire.c @brief Safely remove SDL subtree from callback and collector. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_app_list_internal.h"
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The row number of the baseline condition.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL retire: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/** @brief Borrowing handles are held by dispatch; counters live on the test stack. */
typedef struct fixture
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *branch, *second, *editor;
    int calls, destroyed, close_window, remove_second;
} fixture;

/**
 * @brief Cancels the popup of the linked branch and passes the disconnected tree to the deferred collector.
 * @param branch A live child node of the UI thread, not NULL; the window and its root are excluded.
 * @return OK or SDK error; SDK and dispatch guards are restored before return.
 */
static tkui_status retire(tkui_widget *branch)
{
    tkui_app *app = branch->state.app;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_sdl_app_menu_cancel_branch(branch);
    if (status == TKUI_OK)
    {
        CHECK(tkui_core_tree_detach(&tkui_sdl_app_tree, branch, 1));
        status = tkui_sdl_app_retire_subtree(branch);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks for deferred context release and creates a new collector job.
 * @param context The borrowed fixture on the stack before the assembly is completed is not NULL.
 * @return Returns nothing; may remove the second branch and close the window.
 */
static void dispose(void *context)
{
    fixture *value = (fixture *)context;
    ++value->destroyed;
    CHECK(value->app->state.dispatch_depth > 0 && value->app->state.collecting);
    if (value->remove_second)
    {
        value->remove_second = 0;
        CHECK(retire(value->second) == TKUI_OK);
        CHECK(value->app->pending_branches == value->second);
    }
    if (value->close_window == 1)
    {
        tkui_window_destroy(value->window);
        CHECK(value->window->state.dead && value->window->native);
    }
}

/**
 * @brief Removes its own subtree and checks the life of handles before returning from the event.
 * @param event The borrowed UTF-8 event before returning is not NULL.
 * @param context A borrowed fixture on the test stack, not NULL.
 * @return Returns nothing; deletion does not trigger a recurrence event or destructor.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    fixture *value = (fixture *)context;
    CHECK(event->type == TKUI_CLICK);
    ++value->calls;
    CHECK(retire(value->branch) == TKUI_OK);
    CHECK(value->branch->state.dead && value->editor->state.dead);
    CHECK(value->editor->edit && value->editor->edit->control);
    CHECK(value->app->pending_branches == value->branch && !value->destroyed);
    CHECK(!value->window->input.focused && !value->window->input.key_owner);
    CHECK(!value->window->input.captured);
    CHECK(!strcmp(tkui_edit_model_text(value->editor->edit->model), "Ágy"));
    CHECK(tkui_sdl_app_widget_check(value->editor) == TKUI_ERROR_ARGUMENT);
    if (value->close_window == 2)
    {
        tkui_window_destroy(value->window);
        CHECK(value->window->native && value->window->close_pending);
    }
}

/**
 * @brief Creates nested resources and checks for deletion when active input and memory is low.
 * @param app A non-null, live application on its UI thread.
 * @param close_window 0 leaves the window, 1 closes from the destructor, 2 from the event.
 * @return Returns nothing; the window closes, all contexts are released once.
 */
static void test_callback(tkui_app *app, int close_window)
{
    fixture value = { 0 };
    tkui_widget *button, *second_editor;
    SDL_Window *native;
    uint64_t deadline = UINT64_MAX;
    value.app = app;
    value.close_window = close_window;
    value.remove_second = close_window != 2;
    value.window = tkui_window_create_utf8(app, "Retire", 400, 280);
    CHECK(value.window);
    value.branch = tkui_column_layout(value.window);
    value.editor = tkui_edit_line_utf8(value.branch, "Ágy");
    button = tkui_button_utf8(value.branch, "Delete");
    value.second = tkui_column_layout(value.window);
    second_editor = tkui_edit_line_utf8(value.second, "Remaining");
    CHECK(value.branch && value.editor && button && value.second && second_editor);
    CHECK(tkui_on_event_utf8(button, receive, &value, dispose) == TKUI_OK);
    value.window->state.visible = value.window->input.visible = 1;
    value.window->input.keyboard_active = 1;
    native = (SDL_Window *)tkui_native_handle(value.window);
    CHECK(native);
    tkui_focus(value.editor);
    CHECK(tkui_sdl_app_text_update(value.window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(value.window->input.focused == value.editor->state.id);
    CHECK(SDL_TextInputActive(native));

    /* Even the deletion queue and destructors do not require their own new memory. */
    tkui_sdl_app_dispatch_begin(app);
    tkui_test_fail_allocations_after(0);
    tkui_sdl_app_value_event(button, TKUI_CLICK, 0);
    CHECK(value.calls == 1 && !value.destroyed && value.window->native);
    CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(value.destroyed == 1 && !app->pending_branches && !app->state.garbage);
    CHECK(!app->state.dispatch_depth && !app->state.collecting);
    if (!close_window)
    {
        CHECK(!value.window->state.dead && value.window->native);
        CHECK(!SDL_TextInputActive(native));
        CHECK(!value.window->state.first_child->state.first_child);
        CHECK(tkui_button_utf8(value.window, "Still alive"));
    }
    else
    {
        CHECK(value.window->state.dead && !value.window->native && !value.window->close_pending);
    }
    tkui_window_destroy(value.window);
}

/**
 * @brief Tests the bound node, window, and mandatory root for refusal.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; failed requests save the tree and handlers.
 */
static void test_arguments(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Arguments", 100, 100);
    tkui_widget *child = tkui_column_layout(window);
    tkui_sdl_app_sdk_guard guard;
    CHECK(tkui_sdl_app_retire_subtree(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_retire_subtree(child) == TKUI_ERROR_ARGUMENT);
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    CHECK(tkui_sdl_app_retire_subtree(child) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_retire_subtree(window) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_retire_subtree(window->state.first_child) == TKUI_ERROR_ARGUMENT);
    CHECK(!child->state.dead && !app->pending_branches);
    tkui_sdl_app_sdk_leave(app, guard);
    CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
    tkui_window_destroy(window);
}

/**
 * @brief Removes the search component itself with the active IME session, while keeping the adjacent editor.
 * @param app A non-null, live application on its UI thread.
 * @param tree A non-zero value is checked by TreeView, a zero is checked by ListView.
 * @return Returns nothing; after removal, the input may be taken by a neighboring component.
 */
static void test_search(tkui_app *app, int tree)
{
    tkui_window *window = tkui_window_create_utf8(app, "Search", 300, 220);
    tkui_widget *search = tree ? tkui_tree_view(window) : tkui_list_view(window);
    tkui_widget *editor = tkui_edit_line_utf8(window, "Remaining");
    SDL_Window *native = (SDL_Window *)tkui_native_handle(window);
    tkui_sdl_edit_session *session =
        tree ? search->tree->search_session : search->list->search_session;
    uint64_t deadline = UINT64_MAX;
    window->state.visible = window->input.visible = 1;
    window->input.keyboard_active = 1;
    tkui_focus(search);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_active(session) && SDL_TextInputActive(native));
    CHECK(retire(search) == TKUI_OK);
    CHECK(!SDL_TextInputActive(native) && !window->input.focused && !app->pending_branches);
    tkui_focus(editor);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(SDL_TextInputActive(native) && tkui_has_focus(editor));
    tkui_window_destroy(window);
}

/**
 * @brief Runs real SDL removal checks and checks for TUI leaks.
 * @return 0 on success, otherwise 1; SDL and application exit before memory counter check.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        test_arguments(app);
        test_callback(app, 0);
        test_callback(app, 1);
        test_callback(app, 2);
        test_search(app, 0);
        test_search(app, 1);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
