/** @file test_text_decorations.c @brief Independent pixels post/OS2 decorations and dirty clip. */
#include "../../src/platform/tkui_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The standard sizes cover the line at 200 px/em without cropping. */
enum
{
    WIDTH = 800,
    HEIGHT = 500
};

/** @brief Violations are also recorded in Release. */
static int failures;

/**
 * @brief Accounts for error with exact expression and string.
 * @param condition Nonzero on success.
 * @param expression Borrowing expression with zero; not NULL.
 * @param line The test line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Builds an independent solid stripe standard with an explicit dirty rectangle intersection.
 * @param pixels Borrowed variable framebuffer WIDTH*HEIGHT; not NULL.
 * @param metrics Metrics string without decorations; not NULL, baseline is decorated.
 * @param offset The top of the band relative to the baseline in physical pixels.
 * @param thickness Positive bandwidth in physical pixels.
 * @param clip Borrowed dirty rectangle within framebuffer; not NULL.
 * @return Returns nothing; the origin of the drawing is 20,20, the color is 0xffabcdef.
 */
static void reference_band(uint32_t *pixels,
                           const tkui_text_metrics *metrics,
                           int offset,
                           int thickness,
                           const tkui_text_rect *clip)
{
    int row, column;
    int top = 20 + metrics->baseline_y + offset;
    int left = 20 + metrics->baseline_x;
    for (row = top; row < top + thickness; ++row)
    {
        for (column = left; column < left + metrics->advance; ++column)
        {
            if (row >= clip->y && row < clip->y + clip->height && column >= clip->x &&
                column < clip->x + clip->width && row >= 0 && row < HEIGHT && column >= 0 &&
                column < WIDTH)
            {
                pixels[row * WIDTH + column] = 0xffabcdefu;
            }
        }
    }
}

/**
 * @brief Compares the full/partial drawing with known metrics of the TTF itself.
 * @param size Requested em: 50, 100 or 200 physical pixels.
 * @param underline_top The expected top of the underline relative to the baseline in pixels.
 * @param underline_width Expected positive underline thickness.
 * @param strike_top The expected strikeout top relative to the baseline in pixels.
 * @param strike_width The expected positive strikeout thickness.
 * @return Returns nothing; snapshots are drawn after the source font is destroyed.
 */
static void test_size(
    int size, int underline_top, int underline_width, int strike_top, int strike_width)
{
    const size_t bytes = (size_t)WIDTH * HEIGHT * sizeof(uint32_t);
    tkui_text_font *font = NULL;
    tkui_text_layout *plain = NULL, *decorated[4] = { NULL, NULL, NULL, NULL };
    tkui_text_metrics metrics, measured;
    uint32_t *actual = (uint32_t *)malloc(bytes), *expected = (uint32_t *)malloc(bytes);
    int mode, dirty;
    CHECK(actual && expected);
    CHECK(tkui_text_font_open("decoration-fixture.ttf", size, &font) == TKUI_TEXT_OK);
    if (!actual || !expected || !font)
    {
        goto cleanup;
    }
    CHECK(tkui_text_layout_create(font, "l l", TKUI_TEXT_AUTO, &plain) == TKUI_TEXT_OK);
    if (!plain)
    {
        goto cleanup;
    }
    CHECK(tkui_text_layout_metrics(plain, &metrics) == TKUI_TEXT_OK);
    for (mode = 0; mode < 4; ++mode)
    {
        CHECK(tkui_text_font_set_decorations(font, (mode & 1) != 0, (mode & 2) != 0) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_layout_create(font, "l l", TKUI_TEXT_AUTO, &decorated[mode]) ==
              TKUI_TEXT_OK);
    }
    CHECK(tkui_text_font_set_decorations(font, 2, 0) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_set_decorations(font, 0, -1) == TKUI_TEXT_ARGUMENT);
    tkui_text_font_destroy(font);
    font = NULL;
    for (mode = 0; mode < 4; ++mode)
    {
        if (!decorated[mode])
        {
            continue;
        }
        CHECK(tkui_text_layout_metrics(decorated[mode], &measured) == TKUI_TEXT_OK);
        CHECK(measured.baseline_y == metrics.baseline_y && measured.width == metrics.width);
        CHECK(measured.height ==
              ((mode & 1) ? metrics.baseline_y + underline_top + underline_width : metrics.height));
        for (dirty = 0; dirty < 2; ++dirty)
        {
            tkui_text_rect clip = { 0, 0, WIDTH, HEIGHT };
            if (dirty)
            {
                clip.x = 20 + size / 2;
                clip.y = 20 + metrics.baseline_y + strike_top + 1;
                clip.width = size;
                clip.height = underline_top - strike_top + underline_width - 2;
            }
            memset(actual, 0x12, bytes);
            memset(expected, 0x12, bytes);
            CHECK(tkui_text_draw(plain, expected, WIDTH, HEIGHT, WIDTH, 20, 20, 0xabcdef, &clip) ==
                  TKUI_TEXT_OK);
            if (mode & 1)
            {
                reference_band(expected, &metrics, underline_top, underline_width, &clip);
            }
            if (mode & 2)
            {
                reference_band(expected, &metrics, strike_top, strike_width, &clip);
            }
            CHECK(tkui_text_draw(
                      decorated[mode], actual, WIDTH, HEIGHT, WIDTH, 20, 20, 0xabcdef, &clip) ==
                  TKUI_TEXT_OK);
            CHECK(!memcmp(actual, expected, bytes));
        }
    }
cleanup:
    tkui_text_font_destroy(font);
    tkui_text_layout_destroy(plain);
    for (mode = 0; mode < 4; ++mode)
    {
        tkui_text_layout_destroy(decorated[mode]);
    }
    free(actual);
    free(expected);
}

/**
 * @brief Checks real font metrics and snapshot independence without SDL and system fonts.
 * @return 0 if all pixels match, otherwise 1; all font/layout/buffers are released.
 */
int main(void)
{
    CHECK(tkui_text_font_set_decorations(NULL, 0, 0) == TKUI_TEXT_ARGUMENT);
    test_size(50, 11, 4, -17, 3);
    test_size(100, 22, 8, -33, 6);
    test_size(200, 44, 16, -66, 12);
    return failures ? 1 : 0;
}
