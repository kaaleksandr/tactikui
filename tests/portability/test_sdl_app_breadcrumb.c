/** @file test_sdl_app_breadcrumb.c @brief Public SDL path, Unicode, transactions and CPU frame. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_breadcrumb_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL breadcrumb: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/**
 * @brief Checks each factory failure before publishing the node and permanent ID.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the temporary windows are released.
 */
static void factory_cases(tkui_app *app)
{
    int attempt, success = 0;
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Path factory", 320, 180);
        tkui_widget *node;
        tkui_widget_id id = app->state.last_widget_id;
        size_t live = tkui_test_live_allocations();
        CHECK(window);
        tkui_test_fail_allocations_after((size_t)attempt);
        node = tkui_breadcrumb_bar(window);
        tkui_test_reset_allocations();
        if (node)
        {
            CHECK(node->breadcrumb && node->breadcrumb->view && !node->breadcrumb->pending);
            CHECK(tkui_breadcrumb_bar_get_count(node) == 0);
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
 * @brief Checks UTF-8/classic borders, buffers, user data, and substitution in the package.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the data remains in the caller's possession.
 */
static void model_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Path items", 320, 180);
    tkui_widget *node = tkui_breadcrumb_bar(window);
    tkui_breadcrumb_item_utf8 items[] = { { "Root & files", app }, { "Папка 🚀", window } };
    tkui_breadcrumb_item classic[] = { { L"ёжик", node } };
    char text[64] = "keep";
    wchar_t wide[64] = L"keep";
    tkui_style style = { 0 };
    CHECK(node);
    if (!node)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_breadcrumb_bar_set_items_utf8(node, items, 2) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_get_count(node) == 2);
    CHECK(tkui_breadcrumb_bar_get_item_data(node, 1) == window);
    CHECK(tkui_breadcrumb_bar_get_item_text_utf8(node, 1, NULL, 0) == strlen(items[1].text) + 1);
    CHECK(tkui_breadcrumb_bar_get_item_text_utf8(node, 1, text, 2) > 2);
    CHECK(strcmp(text, "keep") == 0);
    CHECK(tkui_breadcrumb_bar_get_item_text_utf8(node, 1, text, sizeof(text)) > 0);
    CHECK(strcmp(text, items[1].text) == 0);
    CHECK(tkui_breadcrumb_bar_get_item_text(node, 1, wide, 1) > 1);
    CHECK(wcscmp(wide, L"keep") == 0);
    CHECK(tkui_breadcrumb_bar_get_item_text(node, 1, wide, 64) > 0);
    CHECK(wcscmp(wide, L"Папка 🚀") == 0);
    items[0].text = "\xc0\xaf";
    CHECK(tkui_breadcrumb_bar_set_items_utf8(node, items, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_breadcrumb_bar_get_count(node) == 2);
    CHECK(tkui_breadcrumb_bar_set_items(node, classic, 1) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_get_item_data(node, 0) == node);
    CHECK(tkui_breadcrumb_bar_get_item_text_utf8(node, 0, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "ёжик") == 0);
    CHECK(tkui_breadcrumb_bar_get_item_text_utf8(node, 1, text, sizeof(text)) == 0);
    CHECK(tkui_breadcrumb_bar_set_items(node, NULL, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_set_items(node, classic, 1) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 18;
    style.padding = 20;
    CHECK(tkui_set_style(node, &style) == TKUI_OK);
    CHECK(tkui_set_text_align(node, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_set_items_utf8(node, NULL, 0) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_get_count(node) == 0);
    tkui_window_destroy(window);
}

/**
 * @brief Checks for failure of every UTF-8/classic replacement, style, and alignment.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the previous model, geometry, and frame are preserved on failure.
 */
static void rollback_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Path rollback", 320, 180);
    tkui_widget *node = tkui_breadcrumb_bar(window);
    tkui_breadcrumb_item_utf8 original[] = { { "Original", app } };
    tkui_breadcrumb_item_utf8 replacement[] = { { "Replacement", window }, { "AgЙру", node } };
    tkui_breadcrumb_item classic[] = { { L"Replacement", window }, { L"AgЙру", node } };
    int operation;
    CHECK(node);
    CHECK(tkui_label_utf8(window, "Neighbour with its own caption"));
    if (!node)
    {
        tkui_window_destroy(window);
        return;
    }
    for (operation = 0; operation < 4; ++operation)
    {
        int attempt, success = 0;
        tkui_style style = { 0 }, previous_style = { 0 };
        CHECK(tkui_breadcrumb_bar_set_items_utf8(node, original, 1) == TKUI_OK);
        CHECK(tkui_set_style(node, &previous_style) == TKUI_OK);
        CHECK(tkui_set_text_align(node, TKUI_TEXT_LEFT) == TKUI_OK);
        style.override_mask = TKUI_STYLE_FONT_SIZE;
        style.font_size = 18;
        for (attempt = 0; attempt < 4096 && !success; ++attempt)
        {
            tkui_status status;
            tkui_sdl_breadcrumb_view *view = node->breadcrumb->view;
            tkui_combo_item *items = node->breadcrumb->model.items;
            tkui_core_rect bounds = node->state.layout_bounds;
            size_t live = tkui_test_live_allocations();
            tkui_test_fail_allocations_after((size_t)attempt);
            if (operation == 0)
            {
                status = tkui_breadcrumb_bar_set_items_utf8(node, replacement, 2);
            }
            else if (operation == 1)
            {
                status = tkui_breadcrumb_bar_set_items(node, classic, 2);
            }
            else if (operation == 2)
            {
                status = tkui_set_style(node, &style);
            }
            else
            {
                status = tkui_set_text_align(node, TKUI_TEXT_CENTER);
            }
            tkui_test_reset_allocations();
            success = status == TKUI_OK;
            if (!success)
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(node->breadcrumb->view == view && node->breadcrumb->model.items == items);
                CHECK(memcmp(&bounds, &node->state.layout_bounds, sizeof(bounds)) == 0);
                CHECK(tkui_test_live_allocations() == live);
                CHECK(node->state.style.override_mask == 0 &&
                      node->state.text_align == TKUI_TEXT_LEFT);
            }
        }
        CHECK(success);
    }
    tkui_window_destroy(window);
}

/**
 * @brief Checks the public path from the layout to the CPU frame and partial redrawing.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the actual captions and the overall clip are drawn without allocations.
 */
static void rendering_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Path rendering", 320, 180);
    tkui_widget *node = tkui_breadcrumb_bar(window);
    tkui_breadcrumb_item_utf8 items[] = { { "Root & files", NULL }, { "AgЙру 🚀", NULL } };
    tkui_raster_surface surface = { 0 };
    tkui_layout layout = tkui_layout_default();
    uint32_t *pixels = (uint32_t *)malloc(2 * 320 * 180 * sizeof(*pixels));
    int index;
    CHECK(node && pixels);
    if (node && pixels)
    {
        layout.width = TKUI_FILL;
        layout.height = 26;
        CHECK(tkui_set_layout(node, &layout) == TKUI_OK);
        CHECK(tkui_breadcrumb_bar_set_items_utf8(node, items, 2) == TKUI_OK);
        CHECK(node->state.layout_placed);
        for (index = 0; index < 2 * 320 * 180; ++index)
        {
            pixels[index] = 0xff123456u;
        }
        surface.pixels = pixels;
        surface.width = 320;
        surface.height = 180;
        surface.stride_pixels = 320;
        surface.alpha = 0xff000000u;
        surface.clip.right = 320;
        surface.clip.bottom = 180;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        surface.pixels = pixels + 320 * 180;
        surface.clip.left = 13;
        surface.clip.top = 7;
        surface.clip.right = 190;
        surface.clip.bottom = 21;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        for (index = 0; index < 320 * 180; ++index)
        {
            int x = index % 320, y = index / 320;
            int inside = x >= 13 && x < 190 && y >= 7 && y < 21;
            CHECK(pixels[320 * 180 + index] == (inside ? pixels[index] : 0xff123456u));
        }
        tkui_set_enabled(node, 0);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_set_visible(node, 0);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
    }
    free(pixels);
    tkui_window_destroy(window);
}

/**
 * @brief Runs public path string checks with all of its own resources checked.
 * @return 0 on success, otherwise 1; the app is released until leak check.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factory_cases(app);
        model_cases(app);
        rollback_cases(app);
        rendering_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
