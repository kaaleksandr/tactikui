/** @file test_sdl_app_empty.c @brief Empty list/tree captions: UTF-8, glyph pixels and OOM. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_list_internal.h"
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The row number of the condition to be tested.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "empty caption: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the condition once also in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Draws the published independent snapshot into the explicit CPU surface.
 * @param node Live ListView/ListBox/TreeView with ready view; not NULL.
 * @param surface A required borrowed surface; clip sets the caller.
 * @return OK or renderer error; no memory allocated.
 */
static tkui_status draw(tkui_widget *node, tkui_raster_surface *surface)
{
    return node->tree ? tkui_sdl_tree_view_draw(node->tree->view, surface, 300)
                      : tkui_sdl_list_view_draw(node->list->view, surface, 300);
}

/**
 * @brief Creates a full or two-dirty frame without TUI allocations.
 * @param node Live list/tree; not NULL, the source model is not changed.
 * @param partial A non-zero value divides the surface vertically.
 * @return A custom CRT array of 360x240 pixels for free or NULL on memory error.
 */
static uint32_t *frame(tkui_widget *node, int partial)
{
    uint32_t *pixels = (uint32_t *)calloc(360 * 240, sizeof(*pixels));
    tkui_raster_surface surface = { 0 };
    CHECK(pixels);
    if (!pixels)
    {
        return NULL;
    }
    surface.pixels = pixels;
    surface.width = 360;
    surface.height = 240;
    surface.stride_pixels = 360;
    surface.clip.right = partial ? 137 : 360;
    surface.clip.bottom = 240;
    surface.alpha = 0xff000000u;
    tkui_test_fail_allocations_after(0);
    CHECK(draw(node, &surface) == TKUI_OK);
    if (partial)
    {
        surface.clip.left = 137;
        surface.clip.right = 360;
        CHECK(draw(node, &surface) == TKUI_OK);
    }
    tkui_test_reset_allocations();
    return pixels;
}

/**
 * @brief Checks the full mask of the compact caption glyphs against a sufficiently high sample.
 * @param node Live list/tree with fixed width 300 DIP; not NULL.
 * @param layout Borrowed layout; height is temporarily changed and then restored.
 * @return Returns nothing; compares all lines of drawing, alignment and dirty repaint.
 */
static void glyphs(tkui_widget *node, const tkui_layout *layout)
{
    uint32_t *full[2] = { NULL, NULL }, *blank[2] = { NULL, NULL };
    int first[2] = { 240, 240 }, last[2] = { -1, -1 };
    int size, x, y;
    tkui_layout changed = *layout;
    for (size = 0; size < 2; ++size)
    {
        uint32_t *partial;
        changed.height = size ? 120 : layout->height;
        CHECK(tkui_set_layout(node, &changed) == TKUI_OK);
        CHECK(tkui_set_text_utf8(node, "Ag\xD0\x99\xD1\x80\xD1\x83") == TKUI_OK);
        full[size] = frame(node, 0);
        partial = frame(node, 1);
        CHECK(full[size] && partial && !memcmp(full[size], partial, 360 * 240 * sizeof(*partial)));
        free(partial);
        CHECK(tkui_set_text_utf8(node, "") == TKUI_OK);
        blank[size] = frame(node, 0);
        if (!full[size] || !blank[size])
        {
            continue;
        }
        for (y = 0; y < 240; ++y)
        {
            for (x = 0; x < 360; ++x)
            {
                if (full[size][y * 360 + x] != blank[size][y * 360 + x])
                {
                    first[size] = y < first[size] ? y : first[size];
                    last[size] = y;
                }
            }
        }
    }
    CHECK(last[0] >= first[0] && last[1] >= first[1]);
    CHECK(last[0] - first[0] == last[1] - first[1]);
    if (full[0] && full[1] && blank[0] && blank[1] && last[0] - first[0] == last[1] - first[1])
    {
        for (y = 0; y <= last[0] - first[0]; ++y)
        {
            for (x = 0; x < 360; ++x)
            {
                size_t a = (size_t)(first[0] + y) * 360 + x;
                size_t b = (size_t)(first[1] + y) * 360 + x;
                int present_a = full[0][a] != blank[0][a];
                int present_b = full[1][b] != blank[1][b];
                CHECK(present_a == present_b);
                if (present_a && present_b)
                {
                    CHECK(full[0][a] == full[1][b]);
                }
            }
        }
    }
    for (size = 0; size < 2; ++size)
    {
        free(full[size]);
        free(blank[size]);
    }
    CHECK(tkui_set_layout(node, layout) == TKUI_OK);
}

/**
 * @brief Checks classic/UTF-8 records for atomicity, short buffers, and frame saving in OOM.
 * @param node Live empty list/tree of UI thread; not NULL.
 * @return Returns nothing; preserves the model, frame, and geometry at each failure point.
 */
static void strings(tkui_widget *node)
{
    char text[32];
    wchar_t wide[32];
    int attempt, succeeded = 0;
    uint32_t *before;
    CHECK(tkui_set_text(node, L"\u0416\U0001F680") == TKUI_OK);
    CHECK(tkui_get_text_utf8(node, text, sizeof(text)) == 7);
    CHECK(!strcmp(text, "\xD0\x96\xF0\x9F\x9A\x80"));
    CHECK(tkui_get_text(node, wide, 32) > 1 && !wcscmp(wide, L"\u0416\U0001F680"));
    memset(text, 0x5a, sizeof(text));
    CHECK(tkui_get_text_utf8(node, text, 1) == 7 && text[0] == 0x5a);
    CHECK(tkui_set_text_utf8(node, "\xC0\x80") == TKUI_ERROR_ARGUMENT);
    before = frame(node, 0);
    for (attempt = 0; attempt < 1024 && !succeeded; ++attempt)
    {
        tkui_core_rect bounds = node->state.layout_bounds;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_text_utf8(node, "changed caption");
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            uint32_t *after = frame(node, 0);
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_get_text_utf8(node, text, sizeof(text)) == 7);
            CHECK(!strcmp(text, "\xD0\x96\xF0\x9F\x9A\x80"));
            CHECK(!memcmp(&bounds, &node->state.layout_bounds, sizeof(bounds)));
            CHECK(before && after && !memcmp(before, after, 360 * 240 * sizeof(*before)));
            free(after);
        }
    }
    CHECK(succeeded);
    free(before);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(node, "changed caption") == TKUI_OK);
    tkui_test_reset_allocations();
}

/**
 * @brief Checks the caption hidden after strings appear and returned after model cleanup.
 * @param node Live empty list/tree of UI thread; not NULL.
 * @return Returns nothing; the caption is preserved independently of the model data.
 */
static void populated(tkui_widget *node)
{
    uint32_t *before, *after;
    if (node->tree)
    {
        CHECK(tkui_tree_view_add_item_utf8(node, -1, "row", NULL) >= 0);
    }
    else
    {
        CHECK(tkui_list_view_add_item_utf8(node, "row", NULL) == TKUI_OK);
    }
    before = frame(node, 0);
    CHECK(tkui_set_text_utf8(node, "hidden caption") == TKUI_OK);
    after = frame(node, 0);
    CHECK(before && after && !memcmp(before, after, 360 * 240 * sizeof(*before)));
    free(before);
    free(after);
    if (node->tree)
    {
        CHECK(tkui_tree_view_clear(node) == TKUI_OK);
    }
    else
    {
        CHECK(tkui_list_view_clear(node) == TKUI_OK);
    }
    before = frame(node, 0);
    CHECK(tkui_set_text_utf8(node, "") == TKUI_OK);
    after = frame(node, 0);
    CHECK(before && after && memcmp(before, after, 360 * 240 * sizeof(*before)));
    free(before);
    free(after);
}

/** @brief Loans live until the completion of the caption replacement or release of the app. */
typedef struct source_fixture
{
    tkui_window *window;
    int close, count;
} source_fixture;

/**
 * @brief Reads the current number of outer strings without selections.
 * @param context Borrowed source_fixture, not NULL.
 * @return Number of rows 0 or 1.
 */
static int source_count(void *context)
{
    return ((source_fixture *)context)->count;
}

/**
 * @brief Returns the persistent ID of a single row in an external list.
 * @param index The null index of an existing string.
 * @param context Not used, NULL is allowed.
 * @return ID 1; other indexes are not passed.
 */
static tkui_list_view_item_id source_id(int index, void *context)
{
    (void)context;
    return (tkui_list_view_item_id)index + 1;
}

/**
 * @brief Performs a reverse lookup of the unique outer string's persistent ID.
 * @param id ID 1 or missing ID.
 * @param context Not used, NULL is allowed.
 * @return Zero for ID 1, otherwise -1.
 */
static int source_find(tkui_list_view_item_id id, void *context)
{
    (void)context;
    return id == 1 ? 0 : -1;
}

/**
 * @brief Reads the external caption and, on request, removes the window while preparing the neighbor snapshot.
 * @param index The null index of a single string.
 * @param column The zero index of a single column.
 * @param context Borrowed source_fixture, not NULL.
 * @return A static UTF-8 string; also available after the window is deleted.
 */
static const char *source_text(int index, int column, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    (void)index;
    (void)column;
    if (fixture->close)
    {
        tkui_window_destroy(fixture->window);
    }
    return "external row";
}

/**
 * @brief Checks for null external source and removal of neighbor callback window when changing caption.
 * @param app Live UI thread application, not NULL; has a test window.
 * @return Returns nothing; the collector releases the tree after the setter returns.
 */
static void reentry(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "source reentry", 360, 240);
    tkui_widget *node = tkui_create_utf8(window, TKUI_LIST_VIEW, "empty source");
    tkui_widget *neighbor = tkui_create_utf8(window, TKUI_TREE_VIEW, "neighbor");
    source_fixture fixture = { window, 0, 0 };
    tkui_list_view_data_source_utf8 source = { 0 };
    uint32_t *before, *after;
    source.context = &fixture;
    source.get_count = source_count;
    source.get_id = source_id;
    source.find_id = source_find;
    source.get_text = source_text;
    CHECK(node && neighbor);
    CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
    before = frame(node, 0);
    CHECK(tkui_list_view_set_data_source_utf8(node, &source) == TKUI_OK);
    after = frame(node, 0);
    CHECK(before && after && !memcmp(before, after, 360 * 240 * sizeof(*before)));
    free(before);
    free(after);
    fixture.count = 1;
    CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
    fixture.close = 1;
    CHECK(tkui_set_text_utf8(neighbor, "changed neighbor") == TKUI_ERROR_ARGUMENT);
    CHECK(window->state.dead && !window->native && !window->state.first_child);
}

/**
 * @brief Checks all presets, disabled/HC, large indents and fonts through public factories.
 * @return Zero on success, one on failure; the application resources are fully released.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    int kind, preset, dark;
    CHECK(app);
    if (app)
    {
        reentry(app);
    }
    for (kind = 0; app && kind < 3; ++kind)
    {
        tkui_widget_kind type = kind == 2 ? TKUI_TREE_VIEW : kind ? TKUI_LIST_BOX : TKUI_LIST_VIEW;
        tkui_window *window = tkui_window_create_utf8(app, "empty captions", 360, 240);
        tkui_widget *node = tkui_create(window, type, L"caption");
        tkui_layout layout;
        CHECK(window && node);
        if (!node)
        {
            tkui_window_destroy(window);
            continue;
        }
        layout = tkui_get_layout(node);
        layout.width = 300;
        layout.height = 34;
        CHECK(tkui_set_layout(node, &layout) == TKUI_OK);
        strings(node);
        for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
        {
            for (dark = 0; dark < 2; ++dark)
            {
                tkui_style style = { 0 };
                CHECK(tkui_app_set_preset(app,
                                          (tkui_theme_preset)preset,
                                          dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                      TKUI_OK);
                style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
                style.padding = 20;
                style.font_size = 22;
                CHECK(tkui_set_style(node, &style) == TKUI_OK);
                CHECK(tkui_set_text_align(node, (tkui_text_align)((preset + dark) % 3)) == TKUI_OK);
                tkui_set_enabled(node, preset != TKUI_THEME_GOLD);
                glyphs(node, &layout);
            }
        }
        CHECK(tkui_window_begin_update(window) == TKUI_OK);
        CHECK(tkui_set_text_utf8(node, "batch") == TKUI_OK);
        CHECK(tkui_window_end_update(window) == TKUI_OK);
        /* The system HC palette overrides explicitly specified user colors. */
        app->state.high_contrast = 1;
        glyphs(node, &layout);
        app->state.high_contrast = 0;
        /* These values simulate window DPI without changing the user's screen settings. */
        window->size.display_scale = 1.25f;
        layout.width = 240;
        glyphs(node, &layout);
        window->size.display_scale = 2.0f;
        layout.width = 150;
        glyphs(node, &layout);
        populated(node);
        tkui_window_destroy(window);
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
