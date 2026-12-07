/** @file test_label_view.c @brief Real Label pixels, compact metrics, selection and OOM cache. */
#include "../../src/platform/tkui_label_view.h"
#include "../../src/platform/tkui_edit_view.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_system.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of check violations, including Release. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param condition Indicates the success of the test.
 * @param expression Borrowed expression; not NULL.
 * @param line The test line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the condition once also in Release. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares a full compact text with an unlimited height reference of the same font.
 * @param path Borrowed font path from Latin/Cyrillic/accent/descenders; not NULL.
 * @param size Size em in physical pixels, no more than 37.
 * @return Returns nothing; checks all alignments and normal/excessive padding.
 */
static void test_compact(const char *path, int size)
{
    enum
    {
        WIDTH = 800,
        HEIGHT = 128
    };

    const char *text = "\xc3\x81gj \xd0\x99\xd1\x80\xd1\x83 e\xcc\x81";
    const int paddings[] = { 0, 4, 100 };
    const tkui_label_view_colors colors = { 0xeeeeccu, 0x336699u, 0xffffffu };
    tkui_text_font *font = NULL;
    tkui_label_model *model = NULL;
    tkui_label_view *view = NULL;
    tkui_text_layout *reference = NULL;
    tkui_text_metrics metrics;
    tkui_raster_surface surface;
    tkui_core_rect bounds;
    uint32_t *actual = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    uint32_t *expected = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    size_t padding, index;
    int alignment;
    CHECK(actual && expected);
    if (!actual || !expected)
    {
        free(actual);
        free(expected);
        return;
    }
    CHECK(tkui_text_font_open(path, size, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create(text, &model) == TKUI_OK);
    CHECK(tkui_label_view_create(model, font, &view) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(reference, &metrics) == TKUI_TEXT_OK);
    bounds.left = 12;
    bounds.right = 540;
    bounds.top = 20;
    bounds.bottom = bounds.top + metrics.height + 2;
    surface.pixels = actual;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
    {
        for (padding = 0; padding < sizeof(paddings) / sizeof(paddings[0]); ++padding)
        {
            tkui_text_placement placement;
            for (index = 0; index < WIDTH * HEIGHT; ++index)
            {
                actual[index] = expected[index] = 0xff102030u;
            }
            CHECK(tkui_label_view_prepare(
                      view, &bounds, 3, paddings[padding], (tkui_text_alignment)alignment, 0) ==
                  TKUI_OK);
            CHECK(tkui_label_view_draw(view, &surface, &colors, 0) == TKUI_OK);
            CHECK(tkui_text_place_line(reference,
                                       &bounds,
                                       3,
                                       paddings[padding],
                                       (tkui_text_alignment)alignment,
                                       &placement) == TKUI_TEXT_OK);
            /* The reference is not limited by the component height: the comparison detects the cutting of the projecting parts. */
            CHECK(tkui_text_draw(reference,
                                 expected,
                                 WIDTH,
                                 HEIGHT,
                                 WIDTH,
                                 placement.x,
                                 placement.y,
                                 colors.text,
                                 NULL) == TKUI_TEXT_OK);
            CHECK(memcmp(actual, expected, WIDTH * HEIGHT * sizeof(uint32_t)) == 0);
        }
    }
    tkui_text_layout_destroy(reference);
    tkui_label_view_destroy(view);
    tkui_label_model_destroy(model);
    tkui_text_font_destroy(font);
    free(actual);
    free(expected);
}

/**
 * @brief Checks selection/hit and cache atomicity in OOM, including Unicode wrap workspace.
 * @return Returns nothing; all custom selections are returned to baseline.
 */
static void test_selection(void)
{
    const tkui_core_rect bounds = { 7, 9, 140, 100 };
    const tkui_label_view_colors colors = { 0xeeeeeeu, 0x336699u, 0xffffffu };
    tkui_text_font *font = NULL;
    tkui_label_model *model = NULL;
    tkui_label_view *view = NULL;
    tkui_text_placement placement;
    tkui_text_block_metrics metrics;
    tkui_text_block_caret caret;
    tkui_text_block_caret moved = { 99, { 999, TKUI_TEXT_DOWNSTREAM } };
    tkui_text_caret source = { 0, TKUI_TEXT_DOWNSTREAM };
    tkui_text_rect caret_geometry = { 11, 22, 33, 44 };
    size_t range_first = 99, range_last = 88;
    tkui_raster_surface surface;
    uint32_t pixels[160 * 128], saved[160 * 128];
    size_t baseline = tkui_test_live_allocations(), index;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create("A\xd0\x96\nAA", &model) == TKUI_OK);
    CHECK(tkui_label_view_create(model, font, &view) == TKUI_OK);
    surface.pixels = pixels;
    surface.width = 160;
    surface.height = 128;
    surface.stride_pixels = 160;
    surface.alpha = 0xff000000u;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = 160;
    surface.clip.bottom = 128;
    for (index = 0; index < sizeof(pixels) / sizeof(pixels[0]); ++index)
    {
        pixels[index] = 0xff102030u;
    }
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_label_view_locate(view, &source, &moved) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_label_view_hit_range(view, 0, 0, &range_first, &range_last) ==
          TKUI_ERROR_VALIDATION);
    CHECK(range_first == 99 && range_last == 88);
    CHECK(moved.line == 99 && moved.caret.byte_offset == 999);
    CHECK(tkui_label_view_prepare(view, &bounds, 4, 8, TKUI_TEXT_ALIGN_CENTER, 1) == TKUI_OK);
    CHECK(tkui_label_view_geometry(view, &placement, &metrics) == TKUI_OK &&
          metrics.line_count == 2);
    CHECK(tkui_label_view_locate(view, &source, &caret) == TKUI_OK);
    CHECK(tkui_label_view_caret_geometry(view, &caret, &caret_geometry) == TKUI_OK);
    CHECK(caret_geometry.x >= bounds.left && caret_geometry.y == placement.y);
    CHECK(tkui_label_view_hit_range(
              view, caret_geometry.x + 1, caret_geometry.y + 1, &range_first, &range_last) ==
              TKUI_OK &&
          range_first == 0 && range_last == 1);
    CHECK(tkui_label_view_move(view, &caret, TKUI_TEXT_BLOCK_DOWN, caret_geometry.x, &moved) ==
              TKUI_OK &&
          moved.line == 1);
    CHECK(tkui_label_view_move(NULL, &caret, TKUI_TEXT_BLOCK_LEFT, 0, &moved) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_view_locate(view, NULL, &moved) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_view_caret_geometry(view, NULL, &caret_geometry) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_select(model, 0, 5) == TKUI_OK);
    memcpy(saved, pixels, sizeof(pixels));
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_ERROR_VALIDATION);
    CHECK(memcmp(saved, pixels, sizeof(pixels)) == 0);
    CHECK(tkui_label_view_hit(view, placement.x + 41, placement.y, &caret) == TKUI_OK &&
          caret.caret.byte_offset == 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_view_prepare(view, &bounds, 4, 8, TKUI_TEXT_ALIGN_CENTER, 1) ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_label_model_select(model, 0, 0) == TKUI_OK);
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 5) == TKUI_OK);
    CHECK(tkui_label_view_prepare(view, &bounds, 4, 8, TKUI_TEXT_ALIGN_CENTER, 1) == TKUI_OK);
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_OK);
    {
        size_t highlight = 0;
        for (index = 0; index < sizeof(pixels) / sizeof(pixels[0]); ++index)
        {
            highlight += pixels[index] == 0xff336699u;
        }
        CHECK(highlight > 0);
    }
    memcpy(saved, pixels, sizeof(pixels));
    CHECK(tkui_label_model_set_text(model, "new caption") == TKUI_OK);
    {
        size_t attempt, owned = tkui_test_live_allocations();
        for (attempt = 0; attempt < 3; ++attempt)
        {
            tkui_test_fail_allocations_after(attempt);
            CHECK(tkui_label_view_prepare(
                      view, &bounds, 4, 8, TKUI_TEXT_ALIGN_CENTER, TKUI_LABEL_WRAP_UNICODE) ==
                  TKUI_ERROR_MEMORY);
            tkui_test_reset_allocations();
            CHECK(tkui_test_live_allocations() == owned);
        }
    }
    CHECK(tkui_label_model_set_text(model, "A\xd0\x96\nAA") == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 5) == TKUI_OK);
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_OK);
    CHECK(memcmp(saved, pixels, sizeof(pixels)) == 0);
    CHECK(tkui_label_view_set_font(view, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_view_prepare(view, &bounds, -1, 8, TKUI_TEXT_ALIGN_CENTER, 1) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_OK);
    CHECK(tkui_label_view_set_font(view, font) == TKUI_OK);
    CHECK(tkui_label_view_draw(view, &surface, &colors, 1) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_label_view_prepare(view, &bounds, 4, 8, TKUI_TEXT_ALIGN_CENTER, 1) == TKUI_OK);
    tkui_label_view_destroy(view);
    tkui_label_model_destroy(model);
    tkui_text_font_destroy(font);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks for unique blending of antialias with selection background in Label and Edit.
 * @param path The borrowed path of the system font with actual smoothing; not NULL.
 * @return Returns nothing; compares the pixel to the independent alpha-over formula.
 */
static void test_selection_alpha(const char *path)
{
    enum
    {
        WIDTH = 400,
        HEIGHT = 96
    };

    const tkui_core_rect bounds = { 8, 8, 392, 88 };
    const tkui_label_view_colors label_colors = { 0x112233u, 0x285070u, 0xf1d4b2u };
    const tkui_edit_view_colors edit_colors = { 0x112233u, 0x285070u, 0xf1d4b2u, 0 };
    tkui_text_font *font = NULL;
    tkui_label_model *label_model = NULL;
    tkui_label_view *label = NULL;
    tkui_edit_model *edit_model = NULL;
    tkui_edit_view *edit = NULL;
    tkui_text_layout *reference = NULL;
    tkui_text_placement placement;
    tkui_text_block_metrics metrics;
    tkui_text_rect rectangles[8];
    tkui_raster_surface surface;
    uint32_t *label_pixels = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    uint32_t *edit_pixels = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    uint32_t *coverage = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    size_t index, count = 0;
    int tested = 0;
    CHECK(label_pixels && edit_pixels && coverage);
    if (!label_pixels || !edit_pixels || !coverage)
    {
        free(label_pixels);
        free(edit_pixels);
        free(coverage);
        return;
    }
    CHECK(tkui_text_font_open(path, 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create("Agj", &label_model) == TKUI_OK);
    CHECK(tkui_label_model_select(label_model, 0, 3) == TKUI_OK);
    CHECK(tkui_label_view_create(label_model, font, &label) == TKUI_OK);
    CHECK(tkui_label_view_prepare(label, &bounds, 3, 4, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    CHECK(tkui_label_view_geometry(label, &placement, &metrics) == TKUI_OK);
    CHECK(tkui_edit_model_create(32, &edit_model) == TKUI_OK);
    CHECK(tkui_edit_model_set(edit_model, "Agj") == TKUI_OK);
    CHECK(tkui_edit_model_select(edit_model, 0, 3) == TKUI_OK);
    CHECK(tkui_edit_view_create(edit_model, font, &edit) == TKUI_OK);
    CHECK(tkui_edit_view_prepare(edit, &bounds, 3, 4, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, "Agj", TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
    CHECK(tkui_text_selection_rects(reference, 0, 3, rectangles, 8, &count) == TKUI_TEXT_OK &&
          count > 0);
    for (index = 0; index < WIDTH * HEIGHT; ++index)
    {
        label_pixels[index] = edit_pixels[index] = 0xff102030u;
        coverage[index] = 0xff000000u;
    }
    surface.pixels = label_pixels;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    CHECK(tkui_label_view_draw(label, &surface, &label_colors, 1) == TKUI_OK);
    surface.pixels = edit_pixels;
    CHECK(tkui_edit_view_draw(edit, &surface, &edit_colors, TKUI_EDIT_VIEW_FOCUSED) == TKUI_OK);
    CHECK(
        tkui_text_draw(
            reference, coverage, WIDTH, HEIGHT, WIDTH, placement.x, placement.y, 0xffffffu, NULL) ==
        TKUI_TEXT_OK);
    for (index = 0; index < WIDTH * HEIGHT && !tested; ++index)
    {
        unsigned alpha = coverage[index] & 255u;
        int x = (int)(index % WIDTH) - placement.x;
        int y = (int)(index / WIDTH) - placement.y;
        size_t rectangle;
        if (!alpha || alpha == 255)
        {
            continue;
        }
        for (rectangle = 0; rectangle < count; ++rectangle)
        {
            const tkui_text_rect *area = &rectangles[rectangle];
            if (x >= area->x && x < area->x + area->width && y >= area->y &&
                y < area->y + area->height)
            {
                uint32_t expected = 0xff000000u;
                int shift;
                for (shift = 0; shift <= 16; shift += 8)
                {
                    unsigned background = (label_colors.selection_background >> shift) & 255u;
                    unsigned foreground = (label_colors.selection_text >> shift) & 255u;
                    unsigned channel =
                        (background * (255 - alpha) + foreground * alpha + 127) / 255;
                    expected |= channel << shift;
                }
                CHECK(label_pixels[index] == expected);
                CHECK(edit_pixels[index] == expected);
                tested = 1;
                break;
            }
        }
    }
    CHECK(tested);
    tkui_text_layout_destroy(reference);
    tkui_label_view_destroy(label);
    tkui_edit_view_destroy(edit);
    tkui_label_model_destroy(label_model);
    tkui_edit_model_destroy(edit_model);
    tkui_text_font_destroy(font);
    free(label_pixels);
    free(edit_pixels);
    free(coverage);
}

/**
 * @brief Checks the real pixels of all presets, custom text, disabled and HC after the theme is resolved.
 * @return Returns nothing; view retains the owner-passed semantic RGB.
 */
static void test_themes(void)
{
    tkui_text_font *font = NULL;
    tkui_label_model *model = NULL;
    tkui_label_view *view = NULL;
    const tkui_core_rect bounds = { 4, 4, 124, 60 };
    tkui_raster_surface surface;
    tkui_text_placement placement;
    tkui_text_block_metrics metrics;
    uint32_t pixels[128 * 64];
    int preset, mode, disabled, contrast, custom;
    size_t index;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create("A\xd0\x96", &model) == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 3) == TKUI_OK);
    CHECK(tkui_label_view_create(model, font, &view) == TKUI_OK);
    CHECK(tkui_label_view_prepare(
              view, &bounds, 0, 100, TKUI_TEXT_ALIGN_LEFT, TKUI_LABEL_WRAP_UNICODE) == TKUI_OK);
    CHECK(tkui_label_view_geometry(view, &placement, &metrics) == TKUI_OK);
    surface.pixels = pixels;
    surface.width = 128;
    surface.height = 64;
    surface.stride_pixels = 128;
    surface.alpha = 0xff000000u;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = 128;
    surface.clip.bottom = 64;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            for (contrast = 0; contrast < 2; ++contrast)
            {
                tkui_theme requested, effective;
                tkui_system_preferences preferences;
                CHECK(tkui_theme_resolve_preset(
                          &requested, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) ==
                      TKUI_OK);
                tkui_system_preferences_init(&preferences);
                preferences.high_contrast = contrast;
                preferences.window = 0;
                preferences.text = 0xffffffu;
                preferences.disabled_text = 0xffffffu;
                preferences.highlight = 0xffffffu;
                preferences.highlight_text = 0;
                CHECK(tkui_system_effective_theme(&requested, &preferences, &effective) == TKUI_OK);
                for (disabled = 0; disabled < 2; ++disabled)
                {
                    for (custom = 0; custom < 2; ++custom)
                    {
                        tkui_label_view_colors colors;
                        uint32_t expected;
                        colors.text = disabled ? effective.muted : effective.text;
                        if (custom && !contrast && !disabled)
                        {
                            colors.text = 0xa02010u;
                        }
                        colors.selection_background = effective.accent;
                        colors.selection_text =
                            custom && !contrast ? 0x102030u : effective.accent_text;
                        for (index = 0; index < sizeof(pixels) / sizeof(pixels[0]); ++index)
                        {
                            pixels[index] = 0xff000000u | effective.background;
                        }
                        CHECK(tkui_label_view_draw(view, &surface, &colors, !disabled) == TKUI_OK);
                        expected = disabled ? colors.text : colors.selection_text;
                        index = (size_t)placement.y * 128 + (size_t)placement.x + 1;
                        CHECK(pixels[index] == (0xff000000u | expected));
                    }
                }
            }
        }
    }
    tkui_label_view_destroy(view);
    tkui_label_model_destroy(model);
    tkui_text_font_destroy(font);
}

/**
 * @brief Tests three physical sizes and a selection view with real fonts/bitmaps.
 * @param argc The number of CRT arguments, 1 or 2.
 * @param argv argv[1] if available sets the UTF-8 system font with Latin/Cyrillic.
 * @return 0 on success, otherwise 1; the renderer does not require SDL/display.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    const int sizes[] = { 12, 21, 37 };
    size_t baseline = tkui_test_live_allocations(), index;
    if (argc > 1)
    {
        path = argv[1];
    }
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index)
    {
        test_compact(path, sizes[index]);
    }
    test_selection();
    test_selection_alpha(path);
    test_themes();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
