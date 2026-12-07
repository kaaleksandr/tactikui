/** @file test_sdl_app_queries.c @brief Native handle and logical DIP bounds without text stack. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression A static expression, not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks the zero sentinel of the rectangle.
 * @param bounds DIP rectangle to be tested.
 * @return 1 if all fields are zero, otherwise 0.
 */
static int empty(tkui_rect bounds)
{
    return !bounds.x && !bounds.y && !bounds.width && !bounds.height;
}

/**
 * @brief Tests for failure to read handle/geometry in a foreign thread without SDK access.
 * @param context Borrowed live window before join, not NULL.
 * @return Zero; violations are counted by the total counter.
 */
static int worker(void *context)
{
    tkui_window *window = (tkui_window *)context;
    CHECK(!tkui_native_handle(window));
    CHECK(empty(tkui_get_bounds(window)));
    return 0;
}

/**
 * @brief Checks parent-relative DIP at different scales, including negative offsets.
 * @param window A live window with two levels of containers, not NULL.
 * @param row The borrowed parent of the rectangle, not NULL.
 * @param child Borrowed nested container, not NULL.
 * @return Returns nothing; returns the original display scale and the permitted layout.
 */
static void geometry(tkui_window *window, tkui_widget *row, tkui_widget *child)
{
    tkui_rect bounds;
    tkui_core_rect original;
    float previous_scale = window->size.display_scale;
    int index;
    const float scales[] = { 1, 1.25f, 1.5f, 2 };
    for (index = 0; index < 4; ++index)
    {
        window->size.display_scale = scales[index];
        CHECK(tkui_sdl_app_layout(window) == TKUI_OK);
        bounds = tkui_get_bounds(child);
        CHECK(bounds.x == 5 && bounds.y == 5);
        CHECK(bounds.width == 100 && bounds.height == 50);
    }
    window->size.display_scale = 1.25f;
    CHECK(tkui_sdl_app_layout(window) == TKUI_OK);
    original = child->state.layout_bounds;
    child->state.layout_bounds.left = row->state.layout_bounds.left - 16;
    child->state.layout_bounds.top = row->state.layout_bounds.top - 16;
    child->state.layout_bounds.right = child->state.layout_bounds.left + 125;
    child->state.layout_bounds.bottom = child->state.layout_bounds.top + 125;
    bounds = tkui_get_bounds(child);
    CHECK(bounds.x == -13 && bounds.y == -13 && bounds.width == 100 && bounds.height == 100);
    child->state.layout_bounds = original;
    window->size.display_scale = NAN;
    CHECK(empty(tkui_get_bounds(child)));
    CHECK(tkui_app_last_status(window->state.app) == TKUI_ERROR_PLATFORM);
    window->size.display_scale = previous_scale;
    CHECK(tkui_sdl_app_layout(window) == TKUI_OK);
}

/**
 * @brief Checks for public queries, no allocations, ownership, and lifetime errors.
 * @return Zero on success, one on failure; the SDK only releases objects from the library.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    tkui_widget *row, *child;
    tkui_layout layout = tkui_layout_default();
    SDL_Thread *thread;
    void *handle = NULL;
    tkui_rect bounds;
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    CHECK(empty(tkui_get_bounds(NULL)) && !tkui_native_handle(NULL));
    window = tkui_window_create_utf8(app, "public queries", 300, 200);
    row = tkui_row_layout(window);
    child = tkui_column_layout(row);
    CHECK(window && row && child);
    if (window && row && child)
    {
        layout.height = 80;
        layout.padding = 5;
        CHECK(tkui_set_layout(row, &layout) == TKUI_OK);
        layout.width = 100;
        layout.height = 50;
        layout.padding = 0;
        CHECK(tkui_set_layout(child, &layout) == TKUI_OK);
        CHECK(tkui_sdl_window_native_handle(window->native, NULL) == TKUI_SDL_ARGUMENT);
        CHECK(tkui_sdl_window_native_handle(window->native, &handle) == TKUI_SDL_OK);
        CHECK(handle && SDL_GetWindowID((SDL_Window *)handle));
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_native_handle(window) == handle);
        bounds = tkui_get_bounds(window);
        CHECK(bounds.x == 0 && bounds.y == 0 && bounds.width == 300 && bounds.height == 200);
        CHECK(!tkui_native_handle(child));
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
        bounds = tkui_get_bounds(child);
        CHECK(bounds.x == 5 && bounds.y == 5 && bounds.width == 100 && bounds.height == 50);
        tkui_test_reset_allocations();
        geometry(window, row, child);
        thread = SDL_CreateThread(worker, "public queries", window);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        tkui_window_destroy(window);
        CHECK(!tkui_native_handle(window));
        CHECK(empty(tkui_get_bounds(window)));
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
