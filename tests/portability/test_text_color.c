/** @file test_text_color.c @brief Real COLR v0 pixels, alpha, clip, HC and fallback. */
#include "../../src/platform/tkui_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of violations, including Release checks without assert. */
static int failures;

/**
 * @brief Logs a violation of the color glyph contract.
 * @param condition Nonzero on success.
 * @param expression The borrowed test text; not NULL.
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

/** @brief Tests the expression exactly once with the diagnostics saved. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Returns a custom color fixture for the auto chain.
 * @param context Not used, NULL.
 * @param codepoints Borrowing scalars; expected U+1F680.
 * @param count Number of scalars, expected to be 1.
 * @param path A static path exit is required.
 * @param face_index Mandatory exit person 0.
 * @return OK; checks that the query does not split a grapheme.
 */
static tkui_text_status resolve_color(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index)
{
    (void)context;
    CHECK(count == 1 && codepoints[0] == 0x1f680);
    *path = "color-fixture.ttf";
    *face_index = 0;
    return TKUI_TEXT_OK;
}

/**
 * @brief Checks the color, monochrome mask and pattern after the font is destroyed.
 * @param size Size em in physical pixels, no more than 100.
 * @param fallback 0 - primary color font, 1 - plain, 2 - automatic fallback.
 * @return Returns nothing; frees all temporary buffers and layout.
 */
static void test_color(int size, int fallback)
{
    enum
    {
        WIDTH = 160,
        HEIGHT = 160
    };

    tkui_text_font *font = NULL;
    tkui_text_layout *color = NULL, *mono = NULL;
    tkui_text_metrics metrics;
    tkui_text_rect clip = { 35, 25, 27, 50 };
    tkui_raster_surface surface;
    size_t count = WIDTH * HEIGHT, index;
    uint32_t *full = (uint32_t *)malloc(count * sizeof(uint32_t));
    uint32_t *partial = (uint32_t *)malloc(count * sizeof(uint32_t));
    uint32_t *mask = (uint32_t *)malloc(count * sizeof(uint32_t));
    int red = 0, green = 0, overlap = 0, ink = 0;
    CHECK(full && partial && mask);
    if (!full || !partial || !mask)
    {
        free(full);
        free(partial);
        free(mask);
        return;
    }
    CHECK(tkui_text_font_open(fallback ? "caret-fixture.ttf" : "color-fixture.ttf", size, &font) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_color(NULL, 0) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_set_color(font, 0) == TKUI_TEXT_OK);
    if (fallback == 1)
    {
        CHECK(tkui_text_font_add_fallback(font, "color-fixture.ttf") == TKUI_TEXT_OK);
    }
    else if (fallback == 2)
    {
        CHECK(tkui_text_font_set_resolver(font, resolve_color, NULL, NULL) == TKUI_TEXT_OK);
    }
    /* The monochrome policy is inherited by both the loaded and new fallbacks. */
    CHECK(tkui_text_layout_create(font, "\xf0\x9f\x9a\x80", TKUI_TEXT_AUTO, &mono) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_color(font, 1) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_color(font, 2) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_layout_create(font, "\xf0\x9f\x9a\x80", TKUI_TEXT_AUTO, &color) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(color, &metrics) == TKUI_TEXT_OK && !metrics.missing_glyphs);
    tkui_text_font_destroy(font);
    for (index = 0; index < count; ++index)
    {
        full[index] = partial[index] = 0xff102030u;
        mask[index] = 0xff000000u;
    }
    CHECK(tkui_text_draw(color, full, WIDTH, HEIGHT, WIDTH, 20, 20, 0x123456u, NULL) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_draw(color, partial, WIDTH, HEIGHT, WIDTH, 20, 20, 0xfedcbau, NULL) ==
          TKUI_TEXT_OK);
    CHECK(memcmp(full, partial, count * sizeof(uint32_t)) == 0);
    CHECK(tkui_text_draw(mono, mask, WIDTH, HEIGHT, WIDTH, 20, 20, 0xffffffu, NULL) ==
          TKUI_TEXT_OK);
    for (index = 0; index < count; ++index)
    {
        red += full[index] == 0xffff0000u;
        green += full[index] == 0xff089018u;
        overlap += full[index] == 0xff7f8000u;
        ink += mask[index] != 0xff000000u;
        CHECK(((mask[index] >> 16) & 255u) == ((mask[index] >> 8) & 255u));
        CHECK(((mask[index] >> 8) & 255u) == (mask[index] & 255u));
        partial[index] = 0xff102030u;
    }
    CHECK(ink > 0);
    if (size == 100)
    {
        CHECK(red > 0 && green > 0 && overlap > 0);
    }
    CHECK(tkui_text_draw(color, partial, WIDTH, HEIGHT, WIDTH, 20, 20, 0, &clip) == TKUI_TEXT_OK);
    for (index = 0; index < count; ++index)
    {
        int x = (int)(index % WIDTH), y = (int)(index / WIDTH);
        uint32_t expected =
            x >= clip.x && x < clip.x + clip.width && y >= clip.y && y < clip.y + clip.height
                ? full[index]
                : 0xff102030u;
        CHECK(partial[index] == expected);
        partial[index] = 0x00102030u;
    }
    surface.pixels = partial;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    surface.alpha = 0;
    CHECK(tkui_text_draw_surface(color, &surface, 20, 20, 0) == TKUI_TEXT_OK);
    for (index = 0; index < count; ++index)
    {
        CHECK(partial[index] == (full[index] & 0xffffffu));
    }
    tkui_text_layout_destroy(color);
    tkui_text_layout_destroy(mono);
    free(full);
    free(partial);
    free(mask);
}

/**
 * @brief Tests its own COLR v0 on four sizes independently of OS fonts.
 * @return 0 on success, otherwise 1; does not require a window and preserves Release checks.
 */
int main(void)
{
    const int sizes[] = { 12, 21, 37, 100 };
    size_t index;
    int fallback;
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index)
    {
        for (fallback = 0; fallback < 3; ++fallback)
        {
            test_color(sizes[index], fallback);
        }
    }
    return failures ? 1 : 0;
}
