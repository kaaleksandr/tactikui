/** @file test_sdl_combo_view.c @brief ComboBox popup image: resources, viewport, transitions and real pixels. */
#include "../../src/platform/tkui_sdl_combo_view.h"
#include <tactik/core/tkui_menu_visual.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The string of the condition to be tested.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "combo view: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the condition exactly once. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Creates repeatable parameters with an explicit test font.
 * @param theme Output of light theme, not NULL.
 * @param style Output is a null style, not NULL.
 * @param path Borrowed UTF-8 path of fixture, not NULL.
 * @return Configuration with borrowed theme/style/path and two visible lines.
 */
static tkui_sdl_combo_view_options options(tkui_theme *theme, tkui_style *style, const char *path)
{
    tkui_sdl_combo_view_options result = { 0 };
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    result.theme = theme;
    result.style = style;
    result.path = path;
    result.scale = 1;
    result.animate = 1;
    result.max_rows = 2;
    result.minimum_width = 120;
    result.selected = -1;
    return result;
}

/**
 * @brief Creates a framebuffer and draws the current viewport entirely.
 * @param view Prepared snapshot, not NULL.
 * @return The own CRT memory for free or NULL on malloc error.
 */
static uint32_t *frame(tkui_sdl_combo_view *view)
{
    size_t count = (size_t)view->width * view->height, index;
    uint32_t *pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    tkui_raster_surface surface;
    if (!pixels)
    {
        CHECK(0);
        return NULL;
    }
    for (index = 0; index < count; ++index)
    {
        pixels[index] = 0xff000000u;
    }
    surface.pixels = pixels;
    surface.width = view->width;
    surface.height = view->height;
    surface.stride_pixels = (size_t)view->width;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = surface.width;
    surface.clip.bottom = surface.height;
    surface.alpha = 0xff000000u;
    CHECK(tkui_sdl_combo_view_draw(view, &surface, 300) == TKUI_OK);
    return pixels;
}

/**
 * @brief Checks string ownership, rollover of ready captions, and memory failures.
 * @param path Borrowed UTF-8 font fixture, not NULL.
 * @return Returns nothing; all resources are returned to baseline.
 */
static void resources(const char *path)
{
    tkui_combo_model model = { 0 };
    tkui_sdl_combo_view *view = NULL;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_combo_view_options config = options(&theme, &style, path);
    size_t baseline = tkui_test_live_allocations(), owned;
    int index, attempt, succeeded = 0;
    CHECK(tkui_sdl_combo_view_create(&model, &config, &view) == TKUI_OK && !view);
    for (index = 0; index < 4; ++index)
    {
        CHECK(tkui_core_combo_model_insert(&model, index, index ? "Beta" : "A A\xcc\x81gy", NULL) ==
              TKUI_OK);
    }
    config.selected = 3;
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 1024 && !succeeded; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_combo_view_create(&model, &config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && !view);
            CHECK(tkui_test_live_allocations() == owned);
        }
    }
    CHECK(succeeded);
    tkui_core_combo_model_dispose(&model);
    if (view)
    {
        CHECK(view->count == 4 && view->visible == 2 && view->top == 2);
        CHECK(!strcmp(tkui_label_model_text(view->rows[0].model), "A A\xcc\x81gy"));
        CHECK(tkui_sdl_combo_view_hit(view, view->inset, view->inset) == 2);
        CHECK(tkui_sdl_combo_view_hit(view, 0, 0) == -1);
        CHECK(tkui_sdl_combo_view_hit(view, view->width - view->inset - 1, view->inset) == -1);
        CHECK(tkui_sdl_combo_view_prepare(view, view->width, view->height, 99) == TKUI_OK &&
              view->top == 2);
        CHECK(tkui_sdl_combo_view_prepare(view, view->width, view->height, -99) == TKUI_OK &&
              !view->top);
        CHECK(tkui_sdl_combo_view_hit(view, view->inset, view->inset + view->row_height) == 1);
        {
            uint32_t *before = frame(view), *scrolled;
            int y;
            /* Both pages have already been visited. Step by line moves the existing caption to the new
               location and returns the next one from the cache without allocations. */
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_sdl_combo_view_prepare(view, view->width, view->height, 1) == TKUI_OK);
            tkui_test_reset_allocations();
            scrolled = frame(view);
            CHECK(before && scrolled && view->top == 1);
            if (before && scrolled)
            {
                /* The rounded corners of the top and bottom lines have different backgrounds. Compare the entire
                   caption area together with its vertical borders. */
                int left = view->inset + view->padding;
                size_t bytes = (size_t)(view->width - 2 * left - view->scrollbar) * sizeof(*before);
                for (y = view->inset; y < view->inset + view->row_height; ++y)
                {
                    CHECK(!memcmp(before + (size_t)(y + view->row_height) * view->width + left,
                                  scrolled + (size_t)y * view->width + left,
                                  bytes));
                }
            }
            free(before);
            free(scrolled);
            CHECK(tkui_sdl_combo_view_prepare(view, view->width, view->height, 0) == TKUI_OK);
        }
        {
            uint32_t *before = frame(view);
            int old_width = view->width, old_height = view->height;
            int resized = 0;
            for (attempt = 0; attempt < 256 && !resized; ++attempt)
            {
                tkui_status status;
                size_t live = tkui_test_live_allocations();
                tkui_test_fail_allocations_after(attempt);
                status = tkui_sdl_combo_view_prepare(view, old_width + 17, old_height, 1);
                tkui_test_reset_allocations();
                if (status == TKUI_OK)
                {
                    resized = 1;
                }
                else
                {
                    uint32_t *after = frame(view);
                    CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == live);
                    CHECK(view->width == old_width && view->height == old_height && view->top == 0);
                    CHECK(before && after &&
                          !memcmp(before, after, (size_t)old_width * old_height * sizeof(*before)));
                    free(after);
                }
            }
            CHECK(resized);
            free(before);
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_sdl_combo_view_prepare(view, view->width, view->height, view->top) ==
                  TKUI_OK);
            tkui_test_reset_allocations();
        }
        view->hovered = view->pressed = 1;
        CHECK(tkui_sdl_combo_view_tick(view, 0));
        CHECK(view->rows[1].hover.duration == 120 && view->rows[1].press.duration == 85);
        CHECK(tkui_sdl_combo_view_tick(view, 40));
        index = tkui_motion_sample(&view->rows[1].hover, 40);
        view->hovered = -1;
        CHECK(tkui_sdl_combo_view_tick(view, 40) && view->rows[1].hover.from == index);
        CHECK(!tkui_sdl_combo_view_tick(view, 300));
        view->high_contrast = 1;
        view->hovered = 0;
        CHECK(!tkui_sdl_combo_view_tick(view, 301) && view->rows[0].hover.target == 255);
        view->high_contrast = 0;
        view->animate = 0;
        view->hovered = -1;
        CHECK(!tkui_sdl_combo_view_tick(view, 302));
        CHECK(tkui_sdl_combo_view_prepare(view, 1, 1, 0) == TKUI_OK);
        {
            uint32_t *tiny = frame(view);
            free(tiny);
        }
        tkui_sdl_combo_view_destroy(view);
    }
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Compares compact text to high benchmark and dirty redraw to full frame.
 * @param path Borrowed UTF-8 font fixture, not NULL.
 * @return Nothing is returned; CRT pixels and all TUI resources are released.
 */
static void pixels(const char *path)
{
    int font, padding, alignment, scale;
    const int sizes[] = { 12, 24 };
    for (font = 0; font < 2; ++font)
    {
        for (padding = 0; padding < 2; ++padding)
        {
            for (alignment = 0; alignment < 3; ++alignment)
            {
                for (scale = 1; scale <= 2; ++scale)
                {
                    tkui_combo_model model = { 0 };
                    tkui_sdl_combo_view *view = NULL;
                    tkui_caption_view *reference = NULL;
                    tkui_theme theme;
                    tkui_style style;
                    tkui_sdl_combo_view_options config = options(&theme, &style, path);
                    tkui_raster_surface surface;
                    tkui_core_rect bounds;
                    uint32_t *actual, *expected;
                    int width, height, y, x, glyph_y;
                    size_t count, i;
                    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER |
                                          TKUI_STYLE_TEXT | TKUI_STYLE_PADDING |
                                          TKUI_STYLE_FONT_SIZE | TKUI_STYLE_RADIUS;
                    style.background = style.border = 0;
                    style.text = 0xffffff;
                    style.padding = padding ? 20 : 0;
                    style.font_size = sizes[font];
                    config.scale = (float)scale;
                    config.minimum_width = 360;
                    config.alignment = (tkui_text_alignment)alignment;
                    CHECK(tkui_core_combo_model_insert(&model, 0, "A A\xcc\x81gy", NULL) ==
                          TKUI_OK);
                    CHECK(tkui_sdl_combo_view_create(&model, &config, &view) == TKUI_OK);
                    tkui_core_combo_model_dispose(&model);
                    if (!view)
                    {
                        continue;
                    }
                    CHECK(tkui_caption_view_measure(view->rows[0].caption, &width, &height) ==
                          TKUI_OK);
                    /* Imitating a narrow string: full height of glyphs is present, padding should not trim it. */
                    view->row_height = height + 2;
                    CHECK(tkui_sdl_combo_view_prepare(
                              view, view->natural_width, view->row_height + 2 * view->inset, 0) ==
                          TKUI_OK);
                    actual = frame(view);
                    width = view->width;
                    count = (size_t)width * (height + 16);
                    expected = (uint32_t *)malloc(count * sizeof(*expected));
                    CHECK(actual && expected);
                    if (!actual || !expected)
                    {
                        free(actual);
                        free(expected);
                        tkui_sdl_combo_view_destroy(view);
                        continue;
                    }
                    for (i = 0; i < count; ++i)
                    {
                        expected[i] = 0xff000000u;
                    }
                    CHECK(tkui_caption_view_create(view->rows[0].model, view->font, &reference) ==
                          TKUI_OK);
                    bounds.left = view->inset;
                    bounds.right = width - view->inset;
                    bounds.top = 0;
                    bounds.bottom = height + 16;
                    CHECK(tkui_caption_view_prepare(
                              reference, &bounds, view->padding, 0, config.alignment) == TKUI_OK);
                    surface.pixels = expected;
                    surface.width = width;
                    surface.height = height + 16;
                    surface.stride_pixels = (size_t)width;
                    surface.alpha = 0xff000000u;
                    surface.clip.left = surface.clip.top = 0;
                    surface.clip.right = width;
                    surface.clip.bottom = surface.height;
                    CHECK(tkui_caption_view_draw(reference, &surface, 0xffffff) == TKUI_OK);
                    glyph_y = view->inset + (view->row_height - height) / 2;
                    for (y = 0; y < height; ++y)
                    {
                        CHECK(!memcmp(actual + (size_t)(glyph_y + y) * width,
                                      expected + (size_t)(8 + y) * width,
                                      (size_t)width * sizeof(*actual)));
                    }
                    free(expected);
                    count = (size_t)view->width * view->height;
                    expected = (uint32_t *)malloc(count * sizeof(*expected));
                    CHECK(expected);
                    if (expected)
                    {
                        memcpy(expected, actual, count * sizeof(*expected));
                        surface.pixels = expected;
                        surface.height = view->height;
                        surface.clip.left = width / 2;
                        surface.clip.bottom = view->height;
                        for (y = 0; y < view->height; ++y)
                        {
                            for (x = width / 2; x < width; ++x)
                            {
                                expected[(size_t)y * width + x] = 0xff000000u;
                            }
                        }
                        tkui_test_fail_allocations_after(0);
                        CHECK(tkui_sdl_combo_view_draw(view, &surface, 300) == TKUI_OK);
                        tkui_test_reset_allocations();
                        CHECK(!memcmp(actual, expected, count * sizeof(*actual)));
                        free(expected);
                    }
                    free(actual);
                    tkui_caption_view_destroy(reference);
                    tkui_sdl_combo_view_destroy(view);
                }
            }
        }
    }
}

/**
 * @brief Tests the connection of the common palette with the pixels of all presets and the priority of HC.
 * @param path Borrowed UTF-8 font fixture, not NULL.
 * @return Returns nothing; the source model and snapshots are released.
 */
static void palettes(const char *path)
{
    tkui_combo_model model = { 0 };
    int preset, dark, contrast;
    CHECK(tkui_core_combo_model_insert(&model, 0, "Agy", NULL) == TKUI_OK);
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            for (contrast = 0; contrast < 2; ++contrast)
            {
                tkui_theme theme;
                tkui_style style;
                tkui_sdl_combo_view_options config = options(&theme, &style, path);
                tkui_sdl_combo_view *view = NULL;
                tkui_menu_colors colors;
                uint32_t *image;
                CHECK(tkui_theme_resolve_preset(&theme,
                                                (tkui_theme_preset)preset,
                                                dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                                contrast) == TKUI_OK);
                style.override_mask = TKUI_STYLE_RADIUS | TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT;
                style.background = 0x123456;
                style.text = 0xfedcba;
                config.high_contrast = contrast;
                config.selected = 0;
                CHECK(tkui_sdl_combo_view_create(&model, &config, &view) == TKUI_OK);
                if (!view)
                {
                    continue;
                }
                colors = tkui_core_menu_colors(&theme, &style, contrast, 1, 1, 1, 0, 0);
                image = frame(view);
                CHECK(image && image[(size_t)view->inset * view->width + view->inset] ==
                                   (0xff000000u | colors.fill));
                free(image);
                tkui_sdl_combo_view_destroy(view);
            }
        }
    }
    tkui_core_combo_model_dispose(&model);
}

/**
 * @brief Checks the snapshot without SDL, display, and system fonts.
 * @param argc The number of CRT arguments, expected to be 2.
 * @param argv CRT arguments, argv[1] — UTF-8 path of the fixture.
 * @return Zero on success; all allocations are returned to the original number.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 1;
    }
    resources(argv[1]);
    pixels(argv[1]);
    palettes(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
