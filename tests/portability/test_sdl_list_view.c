/** @file test_sdl_list_view.c @brief Ownership of a snapshot of the table and real drawing of the text. */
/* Test capture uses the portable C99 getenv/fopen on all platforms. */
#define _CRT_SECURE_NO_WARNINGS
#include "../../src/platform/tkui_sdl_list_view.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "list view: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Creates repeating parameters with the fixture font.
 * @param theme Mandatory output of light theme.
 * @param style Requires a zero style output.
 * @param path Borrowed font path, not NULL.
 * @return Configuration with all borrowings before create.
 */
static tkui_sdl_list_view_options options(tkui_theme *theme, tkui_style *style, const char *path)
{
    tkui_sdl_list_view_options value = { 0 };
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    value.theme = theme;
    value.style = style;
    value.path = path;
    value.scale = 1;
    value.enabled = value.animate = 1;
    value.width = 360;
    value.height = 120;
    return value;
}

/**
 * @brief Creates a CRT framebuffer and draws a full independent image.
 * @param view Live snapshot, not NULL.
 * @param width The width of the framebuffer in pixels.
 * @param height The framebuffer height in pixels.
 * @return The own CRT memory for free or NULL on allocation error.
 */
static uint32_t *frame(tkui_sdl_list_view *view, int width, int height)
{
    size_t count = (size_t)width * height, index;
    uint32_t *pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    tkui_raster_surface surface = { 0 };
    CHECK(pixels);
    if (!pixels)
    {
        return NULL;
    }
    for (index = 0; index < count; ++index)
    {
        pixels[index] = 0xff123456u;
    }
    surface.pixels = pixels;
    surface.width = width;
    surface.height = height;
    surface.stride_pixels = (size_t)width;
    surface.clip.right = width;
    surface.clip.bottom = height;
    surface.alpha = 0xff000000u;
    CHECK(tkui_sdl_list_view_draw(view, &surface, 300) == TKUI_OK);
    return pixels;
}

/**
 * @brief Compares a full table with a drawing of narrow tiles intersecting rows and headers.
 * @param view A fixed state borrowed snapshot, not NULL.
 * @param width Positive framebuffer width in pixels.
 * @param height Positive framebuffer height in pixels.
 * @return Returns nothing; checks all pixels, including borders and table space.
 */
static void tiled_rendering(tkui_sdl_list_view *view, int width, int height)
{
    uint32_t *expected = frame(view, width, height);
    size_t count = (size_t)width * height, index;
    uint32_t *actual = (uint32_t *)malloc(count * sizeof(*actual));
    tkui_raster_surface surface = { 0 };
    int x, y;
    CHECK(actual);
    if (expected && actual)
    {
        for (index = 0; index < count; ++index)
        {
            actual[index] = 0xff123456u;
        }
        surface.pixels = actual;
        surface.width = width;
        surface.height = height;
        surface.stride_pixels = (size_t)width;
        surface.alpha = 0xff000000u;
        /* The size of the tiles is not multiple of the row height, padding and column width. */
        for (y = 0; y < height; y += 11)
        {
            for (x = 0; x < width; x += 53)
            {
                surface.clip.left = x;
                surface.clip.top = y;
                surface.clip.right = x + 53 < width ? x + 53 : width;
                surface.clip.bottom = y + 11 < height ? y + 11 : height;
                CHECK(tkui_sdl_list_view_draw(view, &surface, 300) == TKUI_OK);
            }
        }
        CHECK(memcmp(expected, actual, count * sizeof(*actual)) == 0);
    }
    free(expected);
    free(actual);
}

/**
 * @brief Saves an optional PPM sample for visual preview of the test scene.
 * @param pixels Borrowed opaque framebuffer or NULL on test failure.
 * @param width The width of the image in pixels.
 * @param height The height of the image in pixels.
 * @return Returns nothing; the path specifies TACTIK_LIST_CAPTURE, without it there is no file.
 */
static void capture(const uint32_t *pixels, int width, int height)
{
    const char *path = getenv("TACTIK_LIST_CAPTURE");
    FILE *file;
    int index;
    if (!path || !pixels)
    {
        return;
    }
    file = fopen(path, "wb");
    CHECK(file);
    if (!file)
    {
        return;
    }
    fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (index = 0; index < width * height; ++index)
    {
        fputc((int)((pixels[index] >> 16) & 255), file);
        fputc((int)((pixels[index] >> 8) & 255), file);
        fputc((int)(pixels[index] & 255), file);
    }
    CHECK(fclose(file) == 0);
}

/**
 * @brief Checks the header/cell snapshot, model release and all create failures until successful.
 * @param path Borrowed UTF-8 fixture, not NULL.
 * @return Returns nothing; each failure preserves the number of model allocations.
 */
static void resources(const char *path)
{
    tkui_list_model model = { 0 };
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_sdl_list_view *view = NULL;
    int order[] = { 1, 0 }, attempt, success = 0;
    size_t baseline = tkui_test_live_allocations(), owned;
    config.details = 1;
    config.scroll_x = 15;
    config.scroll_y = 7;
    CHECK(tkui_core_list_model_add_column(&model, "Название", 140, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, "Value", 160, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(tkui_core_list_model_order(&model, order, 2) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 0, "Agy", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 1, "Жук", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_set_cell(&model, 0, 1, "42") == TKUI_OK);
    model.rows[1].selected = 1;
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_list_view_create(&model, &config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(!view && tkui_test_live_allocations() == owned);
        }
    }
    CHECK(success && view);
    if (view)
    {
        uint32_t *before = frame(view, config.width, config.height), *after;
        capture(before, config.width, config.height);
        tkui_core_list_model_dispose(&model);
        after = frame(view, config.width, config.height);
        CHECK(before && after &&
              !memcmp(before, after, (size_t)config.width * config.height * sizeof(*before)));
        free(before);
        free(after);
        CHECK(tkui_sdl_list_view_tick(view, 0, 0, 0));
        CHECK(tkui_sdl_list_view_tick(view, -1, -1, 40));
        CHECK(!tkui_sdl_list_view_tick(view, -1, -1, 300));
        tkui_sdl_list_view_destroy(view);
    }
    tkui_core_list_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Compares all text of a compact string with independent high caption and dirty redraw.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; covers font size, padding, DPI, and all alignments.
 */
static void rendering(const char *path)
{
    int size, pad, alignment, scale;
    for (size = 12; size <= 24; size += 12)
    {
        for (pad = 0; pad <= 20; pad += 20)
        {
            for (alignment = 0; alignment < 3; ++alignment)
            {
                for (scale = 1; scale <= 2; ++scale)
                {
                    tkui_list_model model = { 0 };
                    tkui_theme theme;
                    tkui_style style;
                    tkui_sdl_list_view_options config = options(&theme, &style, path);
                    tkui_sdl_list_view *view = NULL;
                    tkui_text_font *font = NULL;
                    tkui_label_model *label = NULL;
                    tkui_caption_view *caption = NULL;
                    tkui_raster_surface surface = { 0 };
                    tkui_core_rect bounds = { 1, 0, 359, 0 };
                    tkui_list_layout layout;
                    uint32_t *actual, *expected;
                    int width, height, y, x, glyph_y;
                    size_t index;
                    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER |
                                          TKUI_STYLE_TEXT | TKUI_STYLE_PADDING |
                                          TKUI_STYLE_FONT_SIZE | TKUI_STYLE_RADIUS;
                    style.background = style.border = 0;
                    style.text = 0xffffff;
                    style.padding = pad;
                    style.font_size = size;
                    config.scale = (float)scale;
                    config.alignment = (tkui_text_alignment)alignment;
                    CHECK(tkui_sdl_app_font_open(
                              NULL, &theme, &style, config.scale, 0, path, 0, &font) == TKUI_OK);
                    CHECK(tkui_label_model_create("A A\xcc\x81gy", &label) == TKUI_OK);
                    CHECK(tkui_caption_view_create(label, font, &caption) == TKUI_OK);
                    CHECK(tkui_caption_view_measure(caption, &width, &height) == TKUI_OK);
                    config.row_height = (height + 2 + scale - 1) / scale;
                    CHECK(tkui_core_list_model_insert(&model, 0, "A A\xcc\x81gy", NULL) == TKUI_OK);
                    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK && view);
                    if (!view)
                    {
                        tkui_caption_view_destroy(caption);
                        tkui_label_model_destroy(label);
                        tkui_text_font_destroy(font);
                        tkui_core_list_model_dispose(&model);
                        continue;
                    }
                    CHECK(tkui_sdl_list_view_metrics(view, &layout) == TKUI_OK);
                    actual = frame(view, config.width, config.height);
                    expected = (uint32_t *)malloc((size_t)config.width * config.height *
                                                  sizeof(*expected));
                    CHECK(actual && expected);
                    if (actual && expected)
                    {
                        for (index = 0; index < (size_t)config.width * config.height; ++index)
                        {
                            expected[index] = 0xff000000u;
                        }
                        bounds.bottom = height + 16;
                        CHECK(tkui_caption_view_prepare(
                                  caption, &bounds, pad * scale, 0, config.alignment) == TKUI_OK);
                        surface.pixels = expected;
                        surface.width = config.width;
                        surface.height = config.height;
                        surface.stride_pixels = (size_t)config.width;
                        surface.alpha = 0xff000000u;
                        surface.clip.right = config.width;
                        surface.clip.bottom = config.height;
                        CHECK(tkui_caption_view_draw(caption, &surface, 0xffffff) == TKUI_OK);
                        glyph_y = layout.body.top + (layout.row_height - height) / 2;
                        for (y = 0; y < height; ++y)
                        {
                            CHECK(!memcmp(actual + (size_t)(glyph_y + y) * config.width,
                                          expected + (size_t)(8 + y) * config.width,
                                          (size_t)config.width * sizeof(*actual)));
                        }
                        memcpy(expected,
                               actual,
                               (size_t)config.width * config.height * sizeof(*actual));
                        surface.clip.left = 80;
                        surface.clip.top = 5;
                        surface.clip.right = 220;
                        surface.clip.bottom = 70;
                        for (y = 5; y < 70; ++y)
                        {
                            for (x = 80; x < 220; ++x)
                            {
                                expected[(size_t)y * config.width + x] = 0xff123456u;
                            }
                        }
                        CHECK(tkui_sdl_list_view_draw(view, &surface, 300) == TKUI_OK);
                        CHECK(!memcmp(actual,
                                      expected,
                                      (size_t)config.width * config.height * sizeof(*actual)));
                    }
                    free(actual);
                    free(expected);
                    tkui_sdl_list_view_destroy(view);
                    tkui_caption_view_destroy(caption);
                    tkui_label_model_destroy(label);
                    tkui_text_font_destroy(font);
                    tkui_core_list_model_dispose(&model);
                }
            }
        }
    }
}

/**
 * @brief Draws themes, disabled, HC, header states and narrow viewport.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; there is no next frame in disabled animations.
 */
static void themes(const char *path)
{
    int preset, dark, hc;
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (dark = 0; dark <= 1; ++dark)
        {
            for (hc = 0; hc <= 1; ++hc)
            {
                tkui_list_model model = { 0 };
                tkui_theme theme;
                tkui_style style;
                tkui_sdl_list_view_options config = options(&theme, &style, path);
                tkui_sdl_list_view *view = NULL;
                uint32_t *pixels;
                CHECK(tkui_theme_resolve_preset(&theme,
                                                (tkui_theme_preset)preset,
                                                dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                                0) == TKUI_OK);
                config.high_contrast = hc;
                config.enabled = !dark;
                config.animate = 0;
                config.details = 1;
                CHECK(tkui_core_list_model_add_column(&model, "Header", 180, TKUI_TEXT_CENTER) ==
                      TKUI_OK);
                CHECK(tkui_core_list_model_insert(&model, 0, "Agy", NULL) == TKUI_OK);
                model.rows[0].selected = 1;
                CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
                if (view)
                {
                    tkui_sdl_list_view_headers(view, 0, 0, 0, TKUI_LIST_VIEW_SORT_ASCENDING);
                    CHECK(!tkui_sdl_list_view_tick(view, 0, 0, 0));
                    tkui_sdl_list_view_focus(view, 1, 0);
                    tiled_rendering(view, config.width, config.height);
                    pixels = frame(view, config.width, config.height);
                    free(pixels);
                    tkui_sdl_list_view_state(view, 0, 0);
                    CHECK(!tkui_sdl_list_view_tick(view, 0, 0, 0));
                    pixels = frame(view, config.width, config.height);
                    free(pixels);
                    tkui_sdl_list_view_state(view, 1, 0);
                    CHECK(!tkui_sdl_list_view_tick(view, 0, 0, 0));
                    pixels = frame(view, config.width, config.height);
                    free(pixels);
                    tkui_sdl_list_view_destroy(view);
                }
                config.width = config.height = 1;
                CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
                if (view)
                {
                    tkui_sdl_list_view_headers(view, 0, 0, 0, TKUI_LIST_VIEW_SORT_DESCENDING);
                    tkui_sdl_list_view_focus(view, 1, 0);
                    pixels = frame(view, 1, 1);
                    free(pixels);
                    tkui_sdl_list_view_destroy(view);
                }
                tkui_core_list_model_dispose(&model);
            }
        }
    }
}

/**
 * @brief Compares scrolled cells and headers with the full drawing of the same table.
 * @param path The borrowed path to the font fixture, not NULL.
 * @return Returns nothing; the clipping should not change the position or alignment of the text.
 */
static void scrolling(const char *path)
{
    tkui_list_model model = { 0 };
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_sdl_list_view *full = NULL, *scrolled = NULL;
    tkui_list_layout layout;
    uint32_t *expected, *actual;
    int row, x, y;
    int order[] = { 2, 0, 1 };
    style.override_mask =
        TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT | TKUI_STYLE_RADIUS;
    style.background = style.border = 0;
    style.text = 0xffffff;
    config.details = 1;
    config.row_height = 40;
    for (row = 0; row < 3; ++row)
    {
        CHECK(tkui_core_list_model_add_column(&model, "Agy Header", 110, (tkui_text_align)row) ==
              TKUI_OK);
    }
    CHECK(tkui_core_list_model_order(&model, order, 3) == TKUI_OK);
    for (row = 0; row < 4; ++row)
    {
        CHECK(tkui_core_list_model_insert(&model, row, "A A\xcc\x81gy", NULL) == TKUI_OK);
        CHECK(tkui_core_list_model_set_cell(&model, row, 1, "Right gy") == TKUI_OK);
        CHECK(tkui_core_list_model_set_cell(&model, row, 2, "Center Agy") == TKUI_OK);
    }
    CHECK(tkui_sdl_list_view_create(&model, &config, &full) == TKUI_OK);
    config.scroll_x = 19;
    config.scroll_y = 17;
    CHECK(tkui_sdl_list_view_create(&model, &config, &scrolled) == TKUI_OK);
    if (full && scrolled)
    {
        tiled_rendering(scrolled, config.width, config.height);
        CHECK(tkui_sdl_list_view_metrics(full, &layout) == TKUI_OK);
        expected = frame(full, config.width, config.height);
        actual = frame(scrolled, config.width, config.height);
        if (expected && actual)
        {
            for (y = 1; y < config.height - 18; ++y)
            {
                int source_y = y < layout.body.top ? y : y + 17;
                for (x = 1; x < config.width - 20; ++x)
                {
                    CHECK(actual[(size_t)y * config.width + x] ==
                          expected[(size_t)source_y * config.width + x + 19]);
                }
            }
        }
        free(expected);
        free(actual);
    }
    tkui_sdl_list_view_destroy(full);
    tkui_sdl_list_view_destroy(scrolled);
    tkui_core_list_model_dispose(&model);
}

/**
 * @brief Checks hit testing and separators of repositioned/rewinded columns and rows.
 * @param path The borrowed path to the font fixture, not NULL.
 * @return Returns nothing; the input uses the snapshot after the source model is destroyed.
 */
static void hit_testing(const char *path)
{
    tkui_list_model model = { 0 };
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_sdl_list_view *view = NULL;
    tkui_sdl_list_hit hit;
    tkui_list_layout layout;
    int order[] = { 1, 0 };
    int x, y;
    size_t baseline;
    config.details = 1;
    config.row_height = 20;
    config.scroll_x = 13;
    config.scroll_y = 7;
    CHECK(tkui_core_list_model_add_column(&model, "Left", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, "Right", 100, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(tkui_core_list_model_order(&model, order, 2) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 0, "First", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 1, "Second", NULL) == TKUI_OK);
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    tkui_core_list_model_dispose(&model);
    if (view)
    {
        CHECK(tkui_sdl_list_view_metrics(view, &layout) == TKUI_OK);
        baseline = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_list_view_separator(view, 88, 2) == 1);
        CHECK(tkui_sdl_list_view_separator(view, 84, 2) == 1);
        CHECK(tkui_sdl_list_view_separator(view, 92, 2) == 1);
        CHECK(tkui_sdl_list_view_separator(view, 93, 2) == -1);
        CHECK(tkui_sdl_list_view_separator(view, 168, 2) == 0);
        CHECK(tkui_sdl_list_view_separator(view, 88, layout.body.top) == -1);
        CHECK(tkui_sdl_list_view_separator(view, INT_MIN, INT_MAX) == -1);
        for (y = -1; y <= config.height; ++y)
        {
            for (x = -1; x <= config.width; ++x)
            {
                int inside = x >= 1 && x < config.width - 1 && y >= 1 && y < config.height - 1;
                int column = x + 12 < 100 ? 1 : (x + 12 < 180 ? 0 : -1);
                int header = inside && y < layout.body.top && column >= 0;
                int row = inside && y >= layout.body.top ? (y - layout.body.top + 7) / 20 : -1;
                int found;
                if (row >= 2)
                {
                    row = -1;
                }
                found = tkui_sdl_list_view_hit(view, x, y, &hit);
                CHECK(found == (header || row >= 0));
                CHECK(hit.header == header);
                CHECK(hit.row == row);
                CHECK(hit.column == (found ? column : -1));
            }
        }
        tkui_test_reset_allocations();
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(!tkui_sdl_list_view_hit(view, 1, 1, NULL));
        tkui_sdl_list_view_destroy(view);
    }
    config.details = 0;
    config.scroll_x = config.scroll_y = 0;
    CHECK(tkui_core_list_model_insert(&model, 0, "List", NULL) == TKUI_OK);
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    if (view)
    {
        CHECK(tkui_sdl_list_view_hit(view, 358, 1, &hit));
        CHECK(hit.row == 0 && hit.column == 0 && !hit.header);
        CHECK(!tkui_sdl_list_view_hit(view, 1, 21, &hit));
        tkui_sdl_list_view_destroy(view);
    }
    tkui_core_list_model_dispose(&model);
    CHECK(!tkui_sdl_list_view_hit(NULL, 0, 0, &hit));
    CHECK(hit.row == -1 && hit.column == -1 && !hit.header);
}

/**
 * @brief Compares the placed list with the reference, clipping and client input coordinates.
 * @param path The borrowed path to the font fixture, not NULL.
 * @return Returns nothing; the offset does not change the pattern or affect adjacent pixels.
 */
static void placement(const char *path)
{
    tkui_list_model model = { 0 };
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_sdl_list_view *reference = NULL, *view = NULL;
    uint32_t *expected;
    int offsets[] = { -37, 29, 0 }, offset, x, y;
    CHECK(tkui_core_list_model_add_column(&model, "Header", 170, TKUI_TEXT_CENTER) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 0, "Agy", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 1, "Жук", NULL) == TKUI_OK);
    model.rows[1].selected = 1;
    config.details = 1;
    config.scroll_y = 7;
    CHECK(tkui_sdl_list_view_create(&model, &config, &reference) == TKUI_OK);
    if (!reference)
    {
        tkui_core_list_model_dispose(&model);
        return;
    }
    expected = frame(reference, 360, 120);
    for (offset = 0; offset < 3; ++offset)
    {
        uint32_t *actual;
        int frame_width = offset == 2 ? 160 : 420;
        int frame_height = offset == 2 ? 60 : 180;
        config.x = offsets[offset];
        config.y = offsets[2 - offset];
        CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
        if (!view)
        {
            continue;
        }
        {
            tkui_pixel_rect cell;
            tkui_sdl_list_hit hit;
            CHECK(tkui_sdl_list_view_rect(view, 0, 0, TKUI_LIST_VIEW_HIT_CELL, &cell) == TKUI_OK);
            CHECK(cell.width > 0 && cell.height > 0);
            CHECK(tkui_sdl_list_view_client_hit(view, cell.x, cell.y, &hit));
            CHECK(hit.row == 0 && hit.column == 0 && !hit.header);
            CHECK(!tkui_sdl_list_view_client_hit(view, INT_MAX, INT_MAX, &hit));
            CHECK(hit.row == -1 && hit.column == -1 && !hit.header);
            CHECK(!tkui_sdl_list_view_client_hit(view, INT_MIN, INT_MIN, &hit));
        }
        actual = frame(view, frame_width, frame_height);
        if (actual && expected)
        {
            for (y = 0; y < frame_height; ++y)
            {
                for (x = 0; x < frame_width; ++x)
                {
                    int sx = x - config.x, sy = y - config.y;
                    uint32_t pixel = sx >= 0 && sx < 360 && sy >= 0 && sy < 120
                                         ? expected[(size_t)sy * 360 + sx]
                                         : 0xff123456u;
                    tkui_sdl_list_hit first, second;
                    CHECK(actual[(size_t)y * frame_width + x] == pixel);
                    CHECK(tkui_sdl_list_view_hit(reference, sx, sy, &first) ==
                          tkui_sdl_list_view_hit(view, x, y, &second));
                    CHECK(first.row == second.row && first.column == second.column &&
                          first.header == second.header);
                }
            }
        }
        free(actual);
        tkui_sdl_list_view_destroy(view);
    }
    config.x = INT_MAX;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    config.x = 0;
    config.y = INT_MAX;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    free(expected);
    tkui_sdl_list_view_destroy(reference);
    tkui_core_list_model_dispose(&model);
}

/**
 * @brief Checks the current line outline on all threads and saves the dirty clip.
 * @param path The borrowed path to the font fixture, not NULL.
 * @return Returns nothing; compares the actual pixels, unfocuses, and disables the list.
 */
static void focus_rendering(const char *path)
{
    int preset, dark, hc;
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (dark = 0; dark <= 1; ++dark)
        {
            for (hc = 0; hc <= 1; ++hc)
            {
                tkui_list_model model = { 0 };
                tkui_theme theme;
                tkui_style style;
                tkui_sdl_list_view_options config = options(&theme, &style, path);
                tkui_sdl_list_view *view = NULL;
                tkui_list_layout layout;
                uint32_t *plain, *focused, *restored;
                size_t count = (size_t)config.width * config.height;
                int x, y, changed = 0;
                CHECK(tkui_theme_resolve_preset(&theme,
                                                (tkui_theme_preset)preset,
                                                dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                                0) == TKUI_OK);
                config.high_contrast = hc;
                config.scale = dark ? 1.5f : 1.0f;
                config.row_height = 40;
                config.scroll_y = 7;
                style.override_mask = TKUI_STYLE_BACKGROUND;
                style.background = 0x345678;
                CHECK(tkui_core_list_model_insert(&model, 0, "Agy", NULL) == TKUI_OK);
                CHECK(tkui_core_list_model_insert(&model, 1, "Agy", NULL) == TKUI_OK);
                CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
                if (!view)
                {
                    tkui_core_list_model_dispose(&model);
                    continue;
                }
                CHECK(tkui_sdl_list_view_metrics(view, &layout) == TKUI_OK);
                plain = frame(view, config.width, config.height);
                tkui_test_fail_allocations_after(0);
                tkui_sdl_list_view_focus(view, 1, 0);
                focused = frame(view, config.width, config.height);
                tkui_test_reset_allocations();
                if (plain && focused)
                {
                    tkui_raster_surface surface = { 0 };
                    uint32_t *partial = (uint32_t *)malloc(count * sizeof(*partial));
                    CHECK(partial);
                    for (y = 0; y < config.height; ++y)
                    {
                        for (x = 0; x < config.width; ++x)
                        {
                            size_t offset = (size_t)y * config.width + x;
                            if (plain[offset] != focused[offset])
                            {
                                ++changed;
                                CHECK(y >= layout.body.top &&
                                      y < layout.body.top + layout.row_height - config.scroll_y);
                            }
                        }
                    }
                    CHECK(changed > 0);
                    if (partial)
                    {
                        memcpy(partial, plain, count * sizeof(*partial));
                        surface.pixels = partial;
                        surface.width = config.width;
                        surface.height = config.height;
                        surface.stride_pixels = config.width;
                        surface.alpha = 0xff000000u;
                        surface.clip.left = 13;
                        surface.clip.top = 11;
                        surface.clip.right = 127;
                        surface.clip.bottom = 43;
                        CHECK(tkui_sdl_list_view_draw(view, &surface, 300) == TKUI_OK);
                        for (y = 0; y < config.height; ++y)
                        {
                            for (x = 0; x < config.width; ++x)
                            {
                                size_t offset = (size_t)y * config.width + x;
                                uint32_t expected = x >= 13 && x < 127 && y >= 11 && y < 43
                                                        ? focused[offset]
                                                        : plain[offset];
                                CHECK(partial[offset] == expected);
                            }
                        }
                        free(partial);
                    }
                }
                tkui_sdl_list_view_focus(view, 0, 0);
                restored = frame(view, config.width, config.height);
                CHECK(plain && restored && !memcmp(plain, restored, count * sizeof(*plain)));
                free(restored);
                tkui_sdl_list_view_state(view, 0, 0);
                free(plain);
                plain = frame(view, config.width, config.height);
                tkui_sdl_list_view_focus(view, 1, 0);
                restored = frame(view, config.width, config.height);
                CHECK(plain && restored && !memcmp(plain, restored, count * sizeof(*plain)));
                free(restored);
                free(plain);
                free(focused);
                tkui_sdl_list_view_destroy(view);
                tkui_core_list_model_dispose(&model);
            }
        }
    }
}

/**
 * @brief Compares the pixels of the unfinished transition before/after the frame and target change.
 * @param path Borrowed font path, not NULL.
 * @return Returns nothing; checks continuation from the current share without allocations.
 */
static void motion_copy(const char *path)
{
    tkui_list_model model = { 0 };
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_sdl_list_view *first = NULL, *second = NULL;
    uint32_t *before, *after;
    CHECK(tkui_core_list_model_insert(&model, 0, "Agy", NULL) == TKUI_OK);
    CHECK(tkui_sdl_list_view_create(&model, &config, &first) == TKUI_OK);
    CHECK(tkui_sdl_list_view_create(&model, &config, &second) == TKUI_OK);
    if (first && second)
    {
        CHECK(tkui_sdl_list_view_tick(first, 0, 0, 250));
        before = frame(first, 360, 120);
        tkui_test_fail_allocations_after(0);
        tkui_sdl_list_view_copy_motion(second, first);
        CHECK(tkui_sdl_list_view_tick(second, -1, -1, 300));
        after = frame(second, 360, 120);
        tkui_test_reset_allocations();
        CHECK(before && after && !memcmp(before, after, 360u * 120u * sizeof(*before)));
        CHECK(!tkui_sdl_list_view_tick(second, -1, -1, 500));
        free(before);
        free(after);
    }
    tkui_sdl_list_view_destroy(first);
    tkui_sdl_list_view_destroy(second);
    tkui_core_list_model_dispose(&model);
}

/**
 * @brief Checks the arrow, separator, full text, transition, and partial header drawing.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; compares actual pixels at different DPI/padding/alignment.
 */
static void header_rendering(const char *path)
{
    int alignment, scale;
    for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
    {
        for (scale = 1; scale <= 2; ++scale)
        {
            tkui_list_model model = { 0 };
            tkui_theme theme;
            tkui_style style;
            tkui_sdl_list_view_options config = options(&theme, &style, path);
            tkui_sdl_list_view *view = NULL, *reference = NULL;
            tkui_pixel_rect header;
            uint32_t *plain, *up, *down, *tall, *moving, *copied;
            size_t count = (size_t)config.width * config.height, offset;
            int x, y, changed = 0;
            config.details = 1;
            config.scale = scale == 1 ? 1.0f : 1.5f;
            style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_BACKGROUND;
            style.padding = scale == 1 ? 0 : 8;
            style.background = 0x234567;
            CHECK(tkui_core_list_model_add_column(
                      &model, "AgЙру", 170, (tkui_text_align)alignment) == TKUI_OK);
            CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
            config.height = 240;
            CHECK(tkui_sdl_list_view_create(&model, &config, &reference) == TKUI_OK);
            if (!view || !reference)
            {
                tkui_sdl_list_view_destroy(view);
                tkui_sdl_list_view_destroy(reference);
                tkui_core_list_model_dispose(&model);
                continue;
            }
            CHECK(tkui_sdl_list_view_rect(view, 0, 0, TKUI_LIST_VIEW_HIT_HEADER, &header) ==
                  TKUI_OK);
            {
                int edge = header.x + header.width;
                int tolerance = (int)(4 * config.scale + 0.5f);
                CHECK(tkui_sdl_list_view_separator(view, edge - tolerance, header.y) == 0);
                CHECK(tkui_sdl_list_view_separator(view, edge + tolerance, header.y) == 0);
                CHECK(tkui_sdl_list_view_separator(view, edge + tolerance + 1, header.y) == -1);
            }
            plain = frame(view, 360, 120);
            tall = frame(reference, 360, 240);
            tkui_test_fail_allocations_after(0);
            tkui_sdl_list_view_sort(view, 0, TKUI_LIST_VIEW_SORT_ASCENDING);
            up = frame(view, 360, 120);
            tkui_sdl_list_view_sort(view, 0, TKUI_LIST_VIEW_SORT_DESCENDING);
            down = frame(view, 360, 120);
            tkui_test_reset_allocations();
            if (plain && tall && up && down)
            {
                for (y = 0; y < 120; ++y)
                {
                    for (x = 0; x < 360; ++x)
                    {
                        offset = (size_t)y * 360 + x;
                        if (y < header.y + header.height)
                        {
                            CHECK(plain[offset] == tall[offset]);
                        }
                        if (plain[offset] != up[offset] || up[offset] != down[offset])
                        {
                            ++changed;
                            CHECK(y >= header.y && y < header.y + header.height);
                            CHECK(x >= header.x + header.width - (int)(14 * config.scale));
                            CHECK(x < header.x + header.width);
                        }
                    }
                }
                CHECK(changed > 0 && memcmp(up, down, count * sizeof(*up)) != 0);
                {
                    tkui_raster_surface surface = { 0 };
                    memcpy(plain, up, count * sizeof(*plain));
                    surface.pixels = plain;
                    surface.width = 360;
                    surface.height = 120;
                    surface.stride_pixels = 360;
                    surface.alpha = 0xff000000u;
                    surface.clip.left = header.x + header.width - 9;
                    surface.clip.right = header.x + header.width - 2;
                    surface.clip.top = header.y + 1;
                    surface.clip.bottom = header.y + header.height - 1;
                    CHECK(tkui_sdl_list_view_draw(view, &surface, 300) == TKUI_OK);
                    for (y = 0; y < 120; ++y)
                    {
                        for (x = 0; x < 360; ++x)
                        {
                            int inside = x >= surface.clip.left && x < surface.clip.right &&
                                         y >= surface.clip.top && y < surface.clip.bottom;
                            offset = (size_t)y * 360 + x;
                            CHECK(plain[offset] == (inside ? down[offset] : up[offset]));
                        }
                    }
                }
            }
            tkui_sdl_list_view_headers(view, 0, 0, 0, TKUI_LIST_VIEW_SORT_DESCENDING);
            CHECK(tkui_sdl_list_view_tick(view, -1, -1, 250));
            moving = frame(view, 360, 120);
            tkui_sdl_list_view_copy_motion(reference, view);
            tkui_sdl_list_view_headers(reference, -1, -1, 0, TKUI_LIST_VIEW_SORT_DESCENDING);
            CHECK(tkui_sdl_list_view_tick(reference, -1, -1, 300));
            copied = frame(reference, 360, 240);
            if (moving && copied)
            {
                for (y = header.y; y < header.y + header.height; ++y)
                {
                    CHECK(!memcmp(moving + y * 360, copied + y * 360, 360 * sizeof(*moving)));
                }
                CHECK(down && memcmp(moving, down, count * sizeof(*down)) != 0);
            }
            CHECK(!tkui_sdl_list_view_tick(reference, -1, -1, 500));
            free(plain);
            free(tall);
            free(up);
            free(down);
            free(moving);
            free(copied);
            tkui_sdl_list_view_destroy(view);
            tkui_sdl_list_view_destroy(reference);
            tkui_core_list_model_dispose(&model);
        }
    }
}

/**
 * @brief Checks limited public scroll and explicit offset of independent snapshot.
 * @param path Borrowed font fixture, not NULL.
 * @return Nothing returns; the pictures and the model are released.
 */
static void horizontal_limits(const char *path)
{
    tkui_list_model model = { 0 };
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_sdl_list_view *view = NULL;
    tkui_list_layout layout;
    CHECK(tkui_core_list_model_add_column(&model, "Wide", 500, TKUI_TEXT_LEFT) == TKUI_OK);
    config.details = 1;
    config.scroll_x = (int64_t)INT_MAX * 32767;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(tkui_sdl_list_view_left(view) == INT_MAX);
    tkui_sdl_list_view_destroy(view);
    config.use_top = 1;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(tkui_sdl_list_view_metrics(view, &layout) == TKUI_OK);
    CHECK(tkui_sdl_list_view_left(view) ==
          layout.total_width - (layout.body.right - layout.body.left));
    tkui_sdl_list_view_destroy(view);
    config.width = 700;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(!tkui_sdl_list_view_left(view));
    tkui_sdl_list_view_destroy(view);
    config.width = 100;
    config.details = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(!tkui_sdl_list_view_left(view));
    tkui_sdl_list_view_destroy(view);
    CHECK(!tkui_sdl_list_view_left(NULL));
    tkui_core_list_model_dispose(&model);
}

/**
 * @brief Checks the insertion coordinates and marker pixels during DPI, scroll and dirty clip.
 * @param path The borrowed path of the fixture font, not NULL.
 * @return Returns nothing; the snapshots and framebuffer are released.
 */
static void reorder_rendering(const char *path)
{
    int scale, mode;
    for (scale = 0; scale < 2; ++scale)
    {
        for (mode = 0; mode < TKUI_THEME_PRESET_COUNT * 4; ++mode)
        {
            tkui_list_model model = { 0 };
            tkui_theme theme;
            tkui_style style;
            tkui_sdl_list_view_options config = options(&theme, &style, path);
            tkui_sdl_list_view *view = NULL;
            tkui_list_layout layout;
            tkui_raster_surface surface = { 0 };
            int order[] = { 2, 0, 1 };
            int x, y, changed = 0;
            uint32_t *plain, *marker, *partial;
            CHECK(tkui_theme_resolve_preset(&theme,
                                            mode / 4,
                                            mode % 4 ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                            0) == TKUI_OK);
            config.high_contrast = mode % 4 == 2;
            config.enabled = mode % 4 != 3;
            config.scale = scale ? 1.5f : 1;
            config.details = 1;
            config.width = 240;
            config.scroll_x = 20;
            CHECK(tkui_core_list_model_add_column(&model, "Agy", 80, TKUI_TEXT_LEFT) == TKUI_OK);
            CHECK(tkui_core_list_model_add_column(&model, "Third", 80, TKUI_TEXT_RIGHT) == TKUI_OK);
            CHECK(tkui_core_list_model_add_column(&model, "First", 80, TKUI_TEXT_CENTER) ==
                  TKUI_OK);
            CHECK(tkui_core_list_model_order(&model, order, 3) == TKUI_OK);
            CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
            CHECK(tkui_sdl_list_view_metrics(view, &layout) == TKUI_OK);
            CHECK(tkui_sdl_list_view_reorder_target(view, 2, INT_MIN) == 0);
            CHECK(tkui_sdl_list_view_reorder_target(view, 2, INT_MAX) == 2);
            CHECK(tkui_sdl_list_view_reorder_target(view, -1, 0) == -1);
            CHECK(tkui_sdl_list_view_reorder_target(NULL, 0, 0) == -1);
            x = layout.body.left - 20 + (scale ? 180 : 120);
            CHECK(tkui_sdl_list_view_reorder_target(view, 2, x - 1) == 0);
            CHECK(tkui_sdl_list_view_reorder_target(view, 2, x) == 1);
            plain = frame(view, 240, 120);
            tkui_sdl_list_view_reorder(view, 0, 1);
            marker = frame(view, 240, 120);
            partial = (uint32_t *)malloc(240 * 120 * sizeof(*partial));
            CHECK(plain && marker && partial);
            if (plain && marker && partial)
            {
                memcpy(partial, plain, 240 * 120 * sizeof(*partial));
                surface.pixels = partial;
                surface.width = 240;
                surface.height = 120;
                surface.stride_pixels = 240;
                surface.alpha = 0xff000000u;
                surface.clip.left = 5;
                surface.clip.top = 4;
                surface.clip.right = 235;
                surface.clip.bottom = 12;
                CHECK(tkui_sdl_list_view_draw(view, &surface, 300) == TKUI_OK);
                for (y = 0; y < 120; ++y)
                {
                    for (x = 0; x < 240; ++x)
                    {
                        int index = y * 240 + x;
                        if (plain[index] != marker[index])
                        {
                            ++changed;
                            CHECK(y > 0 && y < layout.body.top);
                        }
                        CHECK(
                            partial[index] ==
                            (x >= 5 && x < 235 && y >= 4 && y < 12 ? marker[index] : plain[index]));
                    }
                }
                CHECK(config.enabled ? changed > 0 : changed == 0);
                if (scale == 1 && mode == 1)
                {
                    capture(marker, 240, 120);
                }
                tkui_sdl_list_view_reorder(view, -1, -1);
                free(marker);
                marker = frame(view, 240, 120);
                CHECK(marker && memcmp(marker, plain, 240 * 120 * sizeof(*plain)) == 0);
            }
            free(plain);
            free(marker);
            free(partial);
            tkui_sdl_list_view_destroy(view);
            tkui_core_list_model_dispose(&model);
        }
    }
}

/** @brief Source without string array; single overwrite string checks for copying text. */
typedef struct virtual_fixture
{
    int calls, first, last, fail_at, invalid;
    char text[32];
} virtual_fixture;

/**
 * @brief Returns a caption only for the visible string or simulates a source failure.
 * @param context Borrowed virtual_fixture, not NULL.
 * @param row The absolute index of the string to check.
 * @param column The logical column is 0 or 1.
 * @param text Mandatory exit of the borrowed string before the next call.
 * @param selected Mandatory output of the line mark.
 * @return OK or VALIDATION on the selected call; invalid returns invalid UTF-8.
 */
static tkui_status virtual_cell(
    void *context, int row, int column, const char **text, int *selected)
{
    virtual_fixture *fixture = (virtual_fixture *)context;
    CHECK(column >= 0 && column <= 1);
    if (!fixture->calls)
    {
        fixture->first = row;
    }
    fixture->last = row;
    if (++fixture->calls == fixture->fail_at)
    {
        return TKUI_ERROR_VALIDATION;
    }
    strcpy(fixture->text, fixture->invalid ? "\xff" : "Ag");
    *text = fixture->text;
    *selected = 1;
    return TKUI_OK;
}

/**
 * @brief Checks the visible INT_MAX range of strings, caption reuse and rollback.
 * @param path The borrowed path of the test font, not NULL.
 * @return Returns nothing; releases the images, model, and CRT framebuffer.
 */
static void virtual_rows(const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_list_view_options config = options(&theme, &style, path);
    tkui_list_model model = { 0 };
    virtual_fixture fixture = { 0 };
    tkui_sdl_list_source source = { &fixture, INT_MAX, virtual_cell, NULL };
    tkui_sdl_list_view *view = NULL, *previous = NULL, *reference = NULL;
    tkui_sdl_list_hit hit;
    tkui_list_layout layout;
    uint32_t *actual, *expected;
    int row, calls, attempt, succeeded = 0;
    size_t baseline;
    config.row_height = 24;
    config.use_top = 1;
    config.top = INT_MAX - 20;
    config.source = &source;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(view && fixture.calls > 0 && fixture.calls <= 6);
    CHECK(fixture.first == config.top && fixture.last == config.top + fixture.calls - 1);
    calls = fixture.calls;
    CHECK(tkui_sdl_list_view_metrics(view, &layout) == TKUI_OK);
    CHECK(tkui_sdl_list_view_hit(view, layout.body.left + 3, layout.body.top + 3, &hit));
    CHECK(hit.row == config.top && !hit.header);
    /* After create, the source is no longer needed for the drawing or transitions. */
    strcpy(fixture.text, "Changed");
    tkui_sdl_list_view_tick(view, -1, -1, 0);
    actual = frame(view, config.width, config.height);
    CHECK(fixture.calls == calls);
    config.source = NULL;
    config.top = 0;
    for (row = 0; row < 20; ++row)
    {
        CHECK(tkui_core_list_model_insert(&model, row, "Ag", NULL) == TKUI_OK);
        model.rows[row].selected = 1;
    }
    CHECK(tkui_sdl_list_view_create(&model, &config, &reference) == TKUI_OK);
    expected = frame(reference, config.width, config.height);
    CHECK(actual && expected &&
          !memcmp(actual, expected, (size_t)config.width * config.height * sizeof(*actual)));
    free(actual);
    free(expected);
    tkui_sdl_list_view_destroy(reference);
    previous = view;
    config.source = &source;
    config.top = INT_MAX - 19;
    fixture.calls = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    /* When moving to the next line, the common captions remain in the cache, when failing, the drawing remains the same. */
    fixture.calls = 0;
    fixture.fail_at = 1;
    baseline = tkui_test_live_allocations();
    expected = frame(previous, config.width, config.height);
    CHECK(tkui_sdl_list_view_scroll(previous, config.top, 0, &source, NULL, NULL) ==
          TKUI_ERROR_VALIDATION);
    CHECK(tkui_sdl_list_view_top(previous) == config.top - 1);
    CHECK(tkui_test_live_allocations() == baseline);
    actual = frame(previous, config.width, config.height);
    CHECK(actual && expected &&
          !memcmp(actual, expected, (size_t)config.width * config.height * sizeof(*actual)));
    free(actual);
    free(expected);
    fixture.calls = fixture.fail_at = 0;
    CHECK(tkui_sdl_list_view_scroll(previous, config.top, 0, &source, NULL, NULL) == TKUI_OK);
    CHECK(fixture.calls == 1 && tkui_sdl_list_view_top(previous) == config.top);
    actual = frame(previous, config.width, config.height);
    expected = frame(view, config.width, config.height);
    CHECK(actual && expected &&
          !memcmp(actual, expected, (size_t)config.width * config.height * sizeof(*actual)));
    free(actual);
    free(expected);
    tkui_sdl_list_view_copy_motion(view, previous);
    tkui_sdl_list_view_destroy(previous);
    previous = view;
    config.top = 0;
    fixture.calls = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    tkui_sdl_list_view_copy_motion(view, previous);
    tkui_sdl_list_view_destroy(previous);
    tkui_sdl_list_view_destroy(view);
    baseline = tkui_test_live_allocations();
    for (attempt = 1; attempt <= calls; ++attempt)
    {
        fixture.calls = 0;
        fixture.fail_at = attempt;
        CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_ERROR_VALIDATION);
        CHECK(!view && tkui_test_live_allocations() == baseline);
    }
    fixture.fail_at = 0;
    fixture.invalid = 1;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_ERROR_ARGUMENT);
    CHECK(!view && tkui_test_live_allocations() == baseline);
    fixture.invalid = 0;
    for (attempt = 0; attempt < 2000; ++attempt)
    {
        tkui_status status;
        fixture.calls = 0;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_list_view_create(&model, &config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            tkui_sdl_list_view_destroy(view);
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded && tkui_test_live_allocations() == baseline);
    config.top = INT_MAX;
    fixture.calls = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(fixture.last == INT_MAX - 1 && fixture.calls <= 6);
    tkui_sdl_list_view_destroy(view);
    /* The table uses the same absolute indexes when rearranging columns and pixel scroll. */
    CHECK(tkui_core_list_model_add_column(&model, "One", 140, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, "Two", 160, TKUI_TEXT_RIGHT) == TKUI_OK);
    model.columns[0].order = 1;
    model.columns[1].order = 0;
    config.details = 1;
    config.use_top = 0;
    config.scroll_y = (int64_t)(INT_MAX - 20) * 24 + 7;
    config.scroll_x = 15;
    fixture.calls = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(fixture.first == INT_MAX - 20 && fixture.calls > 0 && fixture.calls <= 12);
    actual = frame(view, config.width, config.height);
    config.source = NULL;
    config.scroll_y = 7;
    for (row = 0; row < model.count; ++row)
    {
        CHECK(tkui_core_list_model_set_cell(&model, row, 1, "Ag") == TKUI_OK);
    }
    CHECK(tkui_sdl_list_view_create(&model, &config, &reference) == TKUI_OK);
    expected = frame(reference, config.width, config.height);
    CHECK(actual && expected &&
          !memcmp(actual, expected, (size_t)config.width * config.height * sizeof(*actual)));
    free(actual);
    free(expected);
    tkui_sdl_list_view_destroy(view);
    tkui_sdl_list_view_destroy(reference);
    config.source = &source;
    config.height = 1;
    fixture.calls = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(!fixture.calls);
    tkui_sdl_list_view_destroy(view);
    config.height = 120;
    config.use_top = 1;
    source.count = 0;
    fixture.calls = 0;
    CHECK(tkui_sdl_list_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(!fixture.calls && tkui_sdl_list_view_top(view) == 0);
    tkui_sdl_list_view_destroy(view);
    tkui_core_list_model_dispose(&model);
}

/**
 * @brief Performs snapshot, header, scroll, and final ownership checks.
 * @param argc Two arguments: program and font path.
 * @param argv Required command line lines.
 * @return Zero if successful, otherwise one.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 1;
    }
    resources(argv[1]);
    rendering(argv[1]);
    themes(argv[1]);
    scrolling(argv[1]);
    hit_testing(argv[1]);
    placement(argv[1]);
    focus_rendering(argv[1]);
    motion_copy(argv[1]);
    header_rendering(argv[1]);
    horizontal_limits(argv[1]);
    reorder_rendering(argv[1]);
    virtual_rows(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
