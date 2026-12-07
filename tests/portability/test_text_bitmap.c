/** @file test_text_bitmap.c @brief Custom bitmap-only font: DPI, pixels, fallback and carriage. */
#include "../../src/platform/tkui_text_internal.h"
#include <stdio.h>
#include <stdlib.h>

/** @brief The number of contract violations fixed strikes. */
static int failures;

/**
 * @brief Accounts for violation with expression and string.
 * @param condition Nonzero on success.
 * @param expression The borrowed test text; not NULL.
 * @param line Source line number.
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

/** @brief Checks the condition exactly once also in Release. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Returns a custom BDF for unsupported graphs by the main font.
 * @param context Not used, NULL.
 * @param codepoints Borrowing scalar; expected A or U+0416.
 * @param count Number of scalars, expected to be 1.
 * @param path A static path exit is required.
 * @param face_index Mandatory exit person 0.
 * @return OK; the path lifetime is not dependent on the callback.
 */
static tkui_text_status resolve_bitmap(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index)
{
    (void)context;
    CHECK(count == 1 && (codepoints[0] == 'A' || codepoints[0] == 0x416));
    *path = "bitmap-fixture.bdf";
    *face_index = 0;
    return TKUI_TEXT_OK;
}

/**
 * @brief Checks repeated glyphs against the full sample, checks geometry and volume of masks.
 * @param size The requested size of em in pixels from 1 to 512.
 * @param fallback 0 is the primary BDF, 1 is the explicit fallback, 2 is the resolver.
 * @return Returns nothing; releases the font before drawing the independent layout.
 */
static void test_size(int size, int fallback)
{
    const unsigned char rows[2][8] = { { 0xff, 0x81, 0x81, 0xff, 0x81, 0x81, 0x81, 0xff },
                                       { 0x81, 0x42, 0x24, 0xff, 0x24, 0x42, 0x81, 0x81 } };
    tkui_text_font *font = NULL;
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    tkui_text_caret caret = { 1, TKUI_TEXT_DOWNSTREAM };
    tkui_text_rect clip;
    uint32_t *pixels, *partial;
    size_t count, index;
    int width, height, x, y, caret_x = -1;
    CHECK(tkui_text_font_open(fallback ? "caret-fixture.ttf" : "bitmap-fixture.bdf", size, &font) ==
          TKUI_TEXT_OK);
    if (!font)
    {
        return;
    }
    if (fallback == 1)
    {
        CHECK(tkui_text_font_add_fallback(font, "bitmap-fixture.bdf") == TKUI_TEXT_OK);
    }
    else if (fallback == 2)
    {
        CHECK(tkui_text_font_set_resolver(font, resolve_bitmap, NULL, NULL) == TKUI_TEXT_OK);
    }
    CHECK(tkui_text_layout_create(font, "AA\xd0\x96\xd0\x96", TKUI_TEXT_AUTO, &layout) ==
          TKUI_TEXT_OK);
    tkui_text_font_destroy(font);
    if (!layout)
    {
        return;
    }
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    /* The four positions should hold only two scaled single-channel masks. */
    CHECK(metrics.glyph_count == 4 && metrics.missing_glyphs == 0 && metrics.advance == size * 4);
    CHECK(metrics.ink_width == size * 4 && metrics.ink_height == size);
    CHECK(tkui_text_layout_bitmap_bytes(layout) == (size_t)size * (size_t)size * 2);
    CHECK(tkui_text_grapheme_geometry(layout, &caret, &caret_x) == TKUI_TEXT_OK && caret_x == size);
    width = metrics.width + 4;
    height = metrics.height + 4;
    count = (size_t)width * (size_t)height;
    pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    partial = (uint32_t *)malloc(count * sizeof(*partial));
    CHECK(pixels && partial);
    if (pixels && partial)
    {
        for (index = 0; index < count; ++index)
        {
            pixels[index] = partial[index] = 0xff102030u;
        }
        CHECK(tkui_text_draw(layout, pixels, width, height, (size_t)width, 2, 2, 0xffffffu, NULL) ==
              TKUI_TEXT_OK);
        for (y = 0; y < size; ++y)
        {
            unsigned source_y = (unsigned)((y * 2 + 1) * 8 / (size * 2));
            for (x = 0; x < size * 4; ++x)
            {
                unsigned source_x = (unsigned)(((x % size) * 2 + 1) * 8 / (size * 2));
                int set = rows[x / (size * 2)][source_y] & (0x80u >> source_x);
                size_t offset = (size_t)(metrics.ink_y + 2 + y) * (size_t)width +
                                (size_t)(metrics.ink_x + 2 + x);
                CHECK(pixels[offset] == (set ? 0xffffffffu : 0xff102030u));
            }
        }
        clip.x = 2 + size + size / 2;
        clip.y = 2 + size / 3;
        clip.width = size;
        clip.height = size / 2 + 1;
        CHECK(
            tkui_text_draw(layout, partial, width, height, (size_t)width, 2, 2, 0xffffffu, &clip) ==
            TKUI_TEXT_OK);
        for (index = 0; index < count; ++index)
        {
            x = (int)(index % (size_t)width);
            y = (int)(index / (size_t)width);
            CHECK(partial[index] ==
                  (x >= clip.x && x < clip.x + clip.width && y >= clip.y && y < clip.y + clip.height
                       ? pixels[index]
                       : 0xff102030u));
        }
    }
    free(pixels);
    free(partial);
    tkui_text_layout_destroy(layout);
}

/**
 * @brief Checks native strike, decrease, increase and partial DPI without system fonts.
 * @return 0 on success, otherwise 1; runs without display and Python.
 */
int main(void)
{
    const int sizes[] = { 1, 4, 8, 13, 16, 21, 37, 100, 512 };
    size_t index;
    int fallback;
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index)
    {
        for (fallback = 0; fallback < 3; ++fallback)
        {
            test_size(sizes[index], fallback);
        }
    }
    return failures ? 1 : 0;
}
