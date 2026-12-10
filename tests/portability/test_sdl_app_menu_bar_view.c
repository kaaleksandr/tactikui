/** @file test_sdl_app_menu_bar_view.c @brief SDL MenuBar snapshot: Unicode, pixels, OOM and hit. */
#include "../../src/platform/tkui_sdl_app_menu_bar_view_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_menu_visual.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    FRAME_WIDTH = 1200,
    FRAME_HEIGHT = 320
};

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The number of the source check line.
 * @return Returns nothing; increases failures and outputs diagnostics on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once with the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Adds a custom caption with combining mark and upper/lower bounds.
 * @param model A modified borrowed valid model; not NULL.
 * @param parent Submenu ID or -1 for root.
 * @param kind Permitted item type.
 * @param enabled A non-zero value allows the selection of an item.
 * @return Permanent ID or -1; if failed, the unpassable string is released.
 */
static int append(tkui_menu_model *model, int parent, tkui_menu_item_kind kind, int enabled)
{
    tkui_menu_item source = tkui_menu_item_default(), copy;
    int id = -1;
    source.kind = kind;
    source.enabled = enabled;
    source.text = L"A A\u0301gy";
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    if (tkui_core_menu_append_owned(model, parent, &copy, &id) != TKUI_OK)
    {
        tkui_core_menu_item_dispose(&copy);
        CHECK(0);
    }
    return id;
}

/**
 * @brief Creates three roots and one child point that is not part of the horizontal snapshot.
 * @param model A mandatory record without resources; takes ownership of the array and strings.
 * @return Returns nothing; errors are logged by CHECK.
 */
static void model_create(tkui_menu_model *model)
{
    tkui_core_menu_model_init(model);
    CHECK(append(model, -1, TKUI_MENU_SUBMENU, 1) == 0);
    CHECK(append(model, 0, TKUI_MENU_COMMAND, 1) == 1);
    CHECK(append(model, -1, TKUI_MENU_COMMAND, 0) == 2);
    CHECK(append(model, -1, TKUI_MENU_COMMAND, 1) == 3);
}

/**
 * @brief Draws the actual CPU framebuffer with its own ancestor/dirty clip.
 * @param view Borrowed prepared snapshot; not NULL.
 * @param paint Borrowed color/focus scene; not NULL.
 * @param pixels Output FRAME_WIDTH*FRAME_HEIGHT ARGB8888; not NULL, remains with the caller.
 * @param dirty Limit dirty or NULL for the entire framebuffer.
 * @return Returns nothing; checks for surface invariance and successful draw without TUI alloc.
 */
static void draw(tkui_sdl_menu_bar_view *view,
                 const tkui_sdl_menu_paint *paint,
                 uint32_t *pixels,
                 const tkui_core_rect *dirty)
{
    tkui_raster_surface surface = { 0 }, previous = { 0 };
    tkui_color background =
        !paint->high_contrast && (paint->style->override_mask & TKUI_STYLE_BACKGROUND)
            ? paint->style->background
            : paint->theme->background;
    surface.pixels = pixels;
    surface.width = FRAME_WIDTH;
    surface.height = FRAME_HEIGHT;
    surface.stride_pixels = FRAME_WIDTH;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = FRAME_WIDTH;
    surface.clip.bottom = FRAME_HEIGHT;
    if (dirty)
    {
        surface.clip = *dirty;
    }
    surface.alpha = 0xff000000u;
    previous = surface;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_menu_bar_view_draw(view, paint, background, 0, &surface) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&previous, &surface, sizeof(surface)));
}

/**
 * @brief Compares the full height of high-resolution text at two DPIs and different styles.
 * @param path Borrowed UTF-8 font fixture; not NULL, exists until the end of the test.
 * @return Returns nothing; all snapshots/fonts/models are released.
 */
static void compact_pixels(const char *path)
{
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    uint32_t *tall = (uint32_t *)malloc(FRAME_WIDTH * FRAME_HEIGHT * sizeof(*tall));
    uint32_t *small = (uint32_t *)malloc(FRAME_WIDTH * FRAME_HEIGHT * sizeof(*small));
    uint32_t *partial = (uint32_t *)malloc(FRAME_WIDTH * FRAME_HEIGHT * sizeof(*partial));
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_menu_paint paint = { 0 };
    int scale, alignment;
    size_t size, padding;
    CHECK(tall && small && partial);
    if (!tall || !small || !partial)
    {
        free(tall);
        free(small);
        free(partial);
        return;
    }
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    paint.theme = &theme;
    paint.style = &style;
    paint.enabled = 1;
    paint.selected = paint.opened = -1;
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    for (scale = 0; scale < 2; ++scale)
    {
        paint.scale = scale ? 1.5f : 1.0f;
        for (size = 0; size < sizeof(sizes) / sizeof(sizes[0]); ++size)
        {
            style.font_size = sizes[size];
            for (padding = 0; padding < sizeof(paddings) / sizeof(paddings[0]); ++padding)
            {
                style.padding = paddings[padding];
                for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT;
                     ++alignment)
                {
                    tkui_menu_model model;
                    tkui_sdl_menu_bar_view *view = NULL;
                    tkui_core_rect bounds = { 8, 10, 1100, 230 }, row;
                    int height, tall_top, small_top, x, y, equal = 1;
                    model_create(&model);
                    CHECK(tkui_sdl_menu_bar_view_create(
                              &model, &theme, &style, paint.scale, 0, path, 0, &view) == TKUI_OK);
                    tkui_core_menu_model_dispose(&model);
                    CHECK(view && view->count == 3);
                    if (!view)
                    {
                        continue;
                    }
                    CHECK(view->items[0].id == 0 && view->items[1].id == 2 &&
                          view->items[2].id == 3);
                    CHECK(
                        !strcmp(tkui_label_model_text(view->items[0].text.model), "A A\xcc\x81gy"));
                    height = view->items[0].text.height;
                    CHECK(tkui_sdl_menu_bar_view_arrange(
                              view, &bounds, (tkui_text_alignment)alignment) == TKUI_OK);
                    memset(tall, 0x12, FRAME_WIDTH * FRAME_HEIGHT * sizeof(*tall));
                    draw(view, &paint, tall, NULL);
                    tall_top = bounds.top + (bounds.bottom - bounds.top - height) / 2;
                    bounds.bottom = bounds.top + height + 2;
                    CHECK(tkui_sdl_menu_bar_view_arrange(
                              view, &bounds, (tkui_text_alignment)alignment) == TKUI_OK);
                    small_top = bounds.top + (bounds.bottom - bounds.top - height) / 2;
                    memset(small, 0x12, FRAME_WIDTH * FRAME_HEIGHT * sizeof(*small));
                    draw(view, &paint, small, NULL);
                    CHECK(tkui_core_menu_bar_project_item(
                        &bounds, view->items[0].left, view->items[0].right, &row));
                    for (y = 0; y < height; ++y)
                    {
                        for (x = row.left; x < row.right && x < bounds.right; ++x)
                        {
                            equal &= tall[(size_t)(tall_top + y) * FRAME_WIDTH + x] ==
                                     small[(size_t)(small_top + y) * FRAME_WIDTH + x];
                        }
                    }
                    CHECK(equal && small[0] == 0x12121212u);
                    memcpy(partial, small, FRAME_WIDTH * FRAME_HEIGHT * sizeof(*small));
                    row.left = (row.left + row.right) / 2;
                    draw(view, &paint, partial, &row);
                    CHECK(!memcmp(partial, small, FRAME_WIDTH * FRAME_HEIGHT * sizeof(*small)));
                    CHECK(tkui_sdl_menu_bar_view_hit(view, bounds.left + 1, bounds.top) == 0);
                    CHECK(tkui_sdl_menu_bar_view_hit(view, bounds.right, bounds.top) == -1);
                    CHECK(tkui_sdl_menu_bar_view_hit(view, bounds.left, bounds.bottom) == -1);
                    tkui_sdl_menu_bar_view_destroy(view);
                }
            }
        }
    }
    free(tall);
    free(small);
    free(partial);
}

/**
 * @brief Checks the fill, relief, disabled states, and solid high-contrast focus.
 * @param path Borrowed existing UTF-8 font fixture; not NULL.
 * @return Returns nothing; the source model and framebuffer are released.
 */
static void palettes(const char *path)
{
    tkui_menu_model model;
    tkui_sdl_menu_bar_view *view = NULL;
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_menu_paint paint = { 0 };
    tkui_core_rect bounds = { 8, 10, 1100, 50 };
    uint32_t *pixels = (uint32_t *)malloc(FRAME_WIDTH * FRAME_HEIGHT * sizeof(*pixels));
    int preset, dark, mode, amount, enabled;
    model_create(&model);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    CHECK(tkui_sdl_menu_bar_view_create(&model, &theme, &style, 1, 0, path, 0, &view) == TKUI_OK);
    CHECK(view && pixels);
    if (view && pixels)
    {
        CHECK(tkui_sdl_menu_bar_view_arrange(view, &bounds, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
        paint.theme = &theme;
        paint.style = &style;
        paint.scale = 1;
        paint.selected = -1;
        for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            for (dark = 0; dark < 2; ++dark)
            {
                CHECK(tkui_theme_resolve_preset(&theme,
                                                (tkui_theme_preset)preset,
                                                dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                                0) == TKUI_OK);
                for (mode = 0; mode < 3; ++mode)
                {
                    tkui_color background;
                    style.override_mask = mode ? TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT : 0;
                    style.background = 0x203040;
                    style.text = 0xabcdef;
                    paint.high_contrast = mode == 2;
                    background = mode == 1 ? style.background : theme.background;
                    for (enabled = 0; enabled < 2; ++enabled)
                    {
                        paint.enabled = enabled;
                        for (amount = 0; amount <= 255; amount += 85)
                        {
                            tkui_menu_colors colors;
                            view->items[0].hover_motion.target = amount;
                            view->items[0].press_motion.target = amount;
                            paint.opened = amount == 170 ? 0 : -1;
                            colors = tkui_core_menu_bar_colors(&theme,
                                                               &style,
                                                               background,
                                                               paint.high_contrast,
                                                               enabled,
                                                               paint.opened == 0,
                                                               amount,
                                                               amount);
                            draw(view, &paint, pixels, NULL);
                            /* Sample the solid part of the title between its bevel and caption. */
                            CHECK((pixels[(size_t)30 * FRAME_WIDTH + bounds.left + 4] &
                                   0xffffffu) == colors.fill);
                            if (theme.surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC && enabled &&
                                !paint.high_contrast && amount == 255)
                            {
                                CHECK((pixels[(size_t)30 * FRAME_WIDTH + bounds.left + 2] &
                                       0xffffffu) != colors.fill);
                            }
                        }
                    }
                }
            }
        }
        CHECK(tkui_sdl_menu_bar_view_hit(
                  view, bounds.left + view->items[1].left + 1, bounds.top + 1) == -1);
        CHECK(tkui_sdl_menu_bar_view_hit(
                  view, bounds.left + view->items[2].left + 1, bounds.top + 1) == 3);
        {
            tkui_raster_surface surface = { 0 };
            int x = bounds.left + (view->items[0].left + view->items[0].right) / 2;
            surface.pixels = pixels;
            surface.width = FRAME_WIDTH;
            surface.height = FRAME_HEIGHT;
            surface.stride_pixels = FRAME_WIDTH;
            surface.alpha = 0xff000000u;
            surface.clip.right = FRAME_WIDTH;
            surface.clip.bottom = FRAME_HEIGHT;
            theme.background = 0;
            theme.focus = theme.text = 0xffffffu;
            view->items[0].hover_motion.target = 0;
            view->items[0].press_motion.target = 0;
            paint.enabled = 1;
            paint.selected = 0;
            CHECK(tkui_sdl_menu_bar_view_draw(view, &paint, theme.background, 1, &surface) ==
                  TKUI_OK);
            CHECK((pixels[(size_t)bounds.top * FRAME_WIDTH + x] & 0xffffffu) == theme.focus);
            CHECK((pixels[(size_t)(bounds.top + 1) * FRAME_WIDTH + x] & 0xffffffu) == theme.focus);
        }
    }
    tkui_sdl_menu_bar_view_destroy(view);
    tkui_core_menu_model_dispose(&model);
    free(pixels);
}

/**
 * @brief Checks every TUI OOM factory and arrange, saving the old layout and blank model.
 * @param path Borrowed existing UTF-8 font fixture; not NULL.
 * @return Returns nothing; hooks are reset, all TUI allocations are returned to baseline.
 */
static void transactions(const char *path)
{
    tkui_menu_model model;
    tkui_sdl_menu_bar_view *view = NULL;
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_core_rect bounds = { 8, 10, 1100, 50 }, previous;
    int attempt, succeeded = 0;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    model_create(&model);
    for (attempt = 0; attempt < 96 && !succeeded; ++attempt)
    {
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_menu_bar_view_create(&model, &theme, &style, 1, 0, path, 0, &view);
        tkui_test_reset_allocations();
        if (status != TKUI_OK)
        {
            CHECK(status == TKUI_ERROR_MEMORY && !view);
            CHECK(tkui_test_live_allocations() == baseline);
        }
        else
        {
            succeeded = 1;
        }
    }
    CHECK(succeeded && view);
    if (view)
    {
        CHECK(tkui_sdl_menu_bar_view_arrange(view, &bounds, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
        previous = view->bounds;
        bounds.bottom += 7;
        succeeded = 0;
        for (attempt = 0; attempt < 96 && !succeeded; ++attempt)
        {
            tkui_caption_view *caption = view->items[0].text.view;
            size_t baseline = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_sdl_menu_bar_view_arrange(view, &bounds, TKUI_TEXT_ALIGN_RIGHT);
            tkui_test_reset_allocations();
            if (status != TKUI_OK)
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(tkui_test_live_allocations() == baseline);
                CHECK(!memcmp(&view->bounds, &previous, sizeof(previous)));
                CHECK(view->items[0].text.view == caption &&
                      view->alignment == TKUI_TEXT_ALIGN_LEFT);
            }
            else
            {
                succeeded = 1;
            }
        }
        CHECK(succeeded);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_menu_bar_view_arrange(view, &bounds, TKUI_TEXT_ALIGN_RIGHT) == TKUI_OK);
        tkui_test_reset_allocations();
        bounds.right = bounds.left - 1;
        CHECK(tkui_sdl_menu_bar_view_arrange(view, &bounds, TKUI_TEXT_ALIGN_LEFT) ==
              TKUI_ERROR_ARGUMENT);
        tkui_sdl_menu_bar_view_destroy(view);
    }
    tkui_core_menu_model_dispose(&model);
    tkui_core_menu_model_init(&model);
    view = NULL;
    CHECK(tkui_sdl_menu_bar_view_create(&model, &theme, &style, 1, 0, path, 0, &view) == TKUI_OK);
    CHECK(view && !view->count && view->metrics.height > 0 && !view->metrics.width);
    if (view)
    {
        bounds.left = bounds.right = 0;
        bounds.top = bounds.bottom = 0;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_menu_bar_view_arrange(view, &bounds, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(tkui_sdl_menu_bar_view_hit(view, 0, 0) == -1);
        tkui_sdl_menu_bar_view_destroy(view);
    }
}

/**
 * @brief Runs resource and real CPU pixel checks without SDL window and display.
 * @param argc The number of CRT arguments; 2 expected.
 * @param argv Borrowing array, argv[1] — normal/COLR/bitmap UTF-8 font fixture.
 * @return 0 on success, otherwise 1; TUI allocations return to baseline.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 1;
    }
    compact_pixels(argv[1]);
    palettes(argv[1]);
    transactions(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
