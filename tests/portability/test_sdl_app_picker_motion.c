/** @file test_sdl_app_picker_motion.c @brief Focus, hover and runner of closed SDL fields. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a violation with the source string and SDL diagnostics.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Picker motion: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Passes the pointer movement to the current router with application guards saved.
 * @param window A logically visible live UI thread window, not NULL.
 * @param node A live field inside the window, not NULL.
 * @param inside A non-zero value selects the center of the field; zero selects the point behind the window.
 * @return Returns nothing; checks the processing without user input.
 */
static void pointer(tkui_window *window, tkui_widget *node, int inside)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.window = window->native;
    event.x =
        inside ? ((float)node->state.layout_bounds.left + (float)node->state.layout_bounds.right) *
                     0.5f * window->size.width / window->size.pixel_width
               : -10;
    event.y =
        inside ? ((float)node->state.layout_bounds.top + (float)node->state.layout_bounds.bottom) *
                     0.5f * window->size.height / window->size.pixel_height
               : -10;
    tkui_sdl_app_dispatch_begin(window->state.app);
    guard = tkui_sdl_app_sdk_enter(window->state.app);
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    CHECK(tkui_sdl_app_dispatch_end(window->state.app, window->input_status) == TKUI_OK);
}

/**
 * @brief Checks focus, one-time timeouts, reset on unavailability, and non-animated modes.
 * @param app A non-null, live application on its UI thread.
 * @param factory A factory of one of three types of picker, not NULL; the window owns the result.
 * @return Returns nothing; each script frees its own window.
 */
static void motion_cases(tkui_app *app, tkui_widget *(*factory)(tkui_widget *))
{
    tkui_window *window = tkui_window_create_utf8(app, "Picker motion", 320, 160);
    tkui_widget *node = factory(window);
    uint64_t now, deadline;
    CHECK(window && node);
    if (!window || !node)
    {
        tkui_window_destroy(window);
        return;
    }
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    app->state.animate_controls = 1;
    CHECK(tkui_sdl_input_focus(&window->input, node->state.id) == TKUI_SDL_OK);
    CHECK(tkui_has_focus(node));
    pointer(window, node, 1);
    CHECK(node->state.hover && node->picker->motion_active);
    now = tkui_sdl_ticks();
    deadline = UINT64_MAX;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_app_motion_frame(window, now, &deadline) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(deadline != UINT64_MAX && deadline <= now + 15 && tkui_has_focus(node));
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, now + 500, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !node->picker->motion_active);
    pointer(window, node, 0);
    CHECK(!node->state.hover && node->picker->motion_active);
    pointer(window, node, 1);
    CHECK(node->state.hover);
    tkui_set_enabled(node, 0);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !node->picker->motion_active);
    tkui_set_enabled(node, 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    pointer(window, node, 1);
    tkui_set_visible(node, 0);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !node->picker->motion_active);
    tkui_set_visible(node, 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    app->state.animate_controls = 0;
    pointer(window, node, 0);
    pointer(window, node, 1);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !node->picker->motion_active);
    app->state.animate_controls = 1;
    app->state.high_contrast = 1;
    CHECK(tkui_set_style(node, &node->state.style) == TKUI_OK);
    pointer(window, node, 0);
    pointer(window, node, 1);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !node->picker->motion_active);
    app->state.high_contrast = 0;
    tkui_window_destroy(window);
}

/**
 * @brief Runs runner checks for three public types with self-control resources.
 * @return Zero for success, one for violations; the app is removed before leak testing.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        motion_cases(app, tkui_date_picker);
        motion_cases(app, tkui_calendar_date_picker);
        motion_cases(app, tkui_time_picker);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
