/** @file test_text_ellipsis.c @brief Checks the graphem polygon against real glyph pixels. */
#include "../../src/platform/tkui_text.h"
#include <tactik/core/tkui_grapheme.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief Number of violations of the audited contract. */
static int failures;

/**
 * @brief Logs a violation with an expression and a string.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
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

/** @brief Calculates the expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares the real bitmaps of two layouts with the same full geometry.
 * @param first First borrowed layout; not NULL.
 * @param second Second borrowed layout; not NULL.
 * @return 1 if metrics and pixels are equal, otherwise 0; layouts remain unchanged.
 */
static int same_pixels(const tkui_text_layout *first, const tkui_text_layout *second)
{
    uint32_t actual[192 * 80], expected[192 * 80];
    tkui_text_metrics a, b;
    tkui_raster_surface surface = { 0 };
    tkui_text_layout_metrics(first, &a);
    tkui_text_layout_metrics(second, &b);
    if (a.width != b.width || a.height != b.height || a.glyph_count != b.glyph_count)
    {
        return 0;
    }
    memset(actual, 0, sizeof(actual));
    memset(expected, 0, sizeof(expected));
    surface.width = 192;
    surface.height = 80;
    surface.stride_pixels = 192;
    surface.clip.right = 192;
    surface.clip.bottom = 80;
    surface.pixels = actual;
    surface.alpha = 0xff000000u;
    CHECK(tkui_text_draw_surface(first, &surface, 4, 4, 0xffffffu) == TKUI_TEXT_OK);
    surface.pixels = expected;
    CHECK(tkui_text_draw_surface(second, &surface, 4, 4, 0xffffffu) == TKUI_TEXT_OK);
    return memcmp(actual, expected, sizeof(actual)) == 0;
}

/**
 * @brief Looks for the reference only among complete source graphs plus U+2026 with an explicit base bidi.
 * @param font Borrowed font; not NULL.
 * @param text Borrowing source string up to 127 bytes; not NULL.
 * @param direction Expected resolved LTR/RTL, including strong character outside of visible prefix.
 * @param actual Borrowed cropped layout; not NULL.
 * @return 1 if it matches the allowed prefix, otherwise 0; temporary layouts are released.
 */
static int matches_prefix(tkui_text_font *font,
                          const char *text,
                          tkui_text_direction direction,
                          const tkui_text_layout *actual)
{
    size_t boundaries[128], index;
    size_t count = tkui_grapheme_boundaries(text, strlen(text), boundaries, 128);
    char buffer[132];
    for (index = 0; index + 1 < count; ++index)
    {
        tkui_text_layout *candidate = NULL;
        int same;
        memcpy(buffer, text, boundaries[index]);
        memcpy(buffer + boundaries[index], "\xe2\x80\xa6", 4);
        CHECK(tkui_text_layout_create(font, buffer, direction, &candidate) == TKUI_TEXT_OK);
        same = candidate && same_pixels(actual, candidate);
        tkui_text_layout_destroy(candidate);
        if (same)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Checks for integer/truncated/empty strings on the borders of the dot width.
 * @param font Borrowed font; not NULL.
 * @param text Borrowing single-line UTF-8 up to 127 bytes; not NULL.
 * @param expected_direction The expected baseline direction when AUTO.
 * @return Returns nothing; all temporary layouts are released.
 */
static void test_line(tkui_text_font *font,
                      const char *text,
                      tkui_text_direction expected_direction)
{
    tkui_text_layout *full = NULL, *ellipsis = NULL, *digits = NULL;
    tkui_text_metrics full_metrics, ellipsis_metrics, digit_metrics;
    int widths[8], index;
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &full) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "\xe2\x80\xa6", expected_direction, &ellipsis) ==
          TKUI_TEXT_OK);
    if (!full || !ellipsis)
    {
        goto cleanup;
    }
    tkui_text_layout_metrics(full, &full_metrics);
    tkui_text_layout_metrics(ellipsis, &ellipsis_metrics);
    /* This width hides the first strong RTL character, keeping only the digits and U+2026. */
    CHECK(tkui_text_layout_create(font, "12\xe2\x80\xa6", TKUI_TEXT_RTL, &digits) == TKUI_TEXT_OK);
    if (!digits)
    {
        goto cleanup;
    }
    tkui_text_layout_metrics(digits, &digit_metrics);
    widths[0] = 0;
    widths[1] = ellipsis_metrics.width - 1;
    widths[2] = ellipsis_metrics.width;
    widths[3] = ellipsis_metrics.width + 5;
    widths[4] = full_metrics.width / 2;
    widths[5] = full_metrics.width;
    widths[6] = full_metrics.width + 1;
    widths[7] = digit_metrics.width;
    for (index = 0; index < 8; ++index)
    {
        tkui_text_layout *actual = NULL;
        tkui_text_metrics metrics;
        int truncated = -1;
        CHECK(tkui_text_layout_create_ellipsized(
                  font, text, TKUI_TEXT_AUTO, widths[index], &actual, &truncated) == TKUI_TEXT_OK);
        if (!actual)
        {
            continue;
        }
        tkui_text_layout_metrics(actual, &metrics);
        CHECK(metrics.width <= widths[index]);
        CHECK(truncated == (full_metrics.width > widths[index]));
        if (!truncated)
        {
            CHECK(same_pixels(full, actual));
        }
        else if (widths[index] < ellipsis_metrics.width)
        {
            CHECK(metrics.width == 0 && metrics.glyph_count == 0);
        }
        else
        {
            CHECK(matches_prefix(font, text, expected_direction, actual));
        }
        tkui_text_layout_destroy(actual);
    }
cleanup:
    tkui_text_layout_destroy(full);
    tkui_text_layout_destroy(ellipsis);
    tkui_text_layout_destroy(digits);
}

/**
 * @brief Runs checks for different font sizes, graphems and argument errors.
 * @return 0 on success, otherwise 1.
 */
int main(void)
{
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    const int sizes[] = { 12, 21, 37 };
    size_t index;
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index)
    {
        tkui_text_font *font = NULL;
        tkui_text_layout *layout = NULL;
        int truncated = 77;
        CHECK(tkui_text_font_open(path, sizes[index], &font) == TKUI_TEXT_OK);
        if (!font)
        {
            continue;
        }
        test_line(font, "office ffl gj xyz", TKUI_TEXT_LTR);
        test_line(font,
                  "e\xcc\x81 \xd0\x96 \xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80 xyz",
                  TKUI_TEXT_LTR);
        test_line(font, "123 \xd7\x90\xd7\x91\xd7\x92 def", TKUI_TEXT_RTL);
        CHECK(tkui_text_layout_create_ellipsized(
                  font, "", TKUI_TEXT_AUTO, 0, &layout, &truncated) == TKUI_TEXT_OK &&
              !truncated);
        tkui_text_layout_destroy(layout);
        layout = NULL;
        truncated = 77;
        CHECK(tkui_text_layout_create_ellipsized(
                  font, "x", TKUI_TEXT_AUTO, -1, &layout, &truncated) == TKUI_TEXT_ARGUMENT &&
              !layout && truncated == 77);
        CHECK(tkui_text_layout_create_ellipsized(
                  font, "\xed\xa0\x80", TKUI_TEXT_AUTO, INT_MAX, &layout, &truncated) ==
                  TKUI_TEXT_ARGUMENT &&
              !layout && truncated == 77);
        tkui_text_font_destroy(font);
    }
    return failures ? 1 : 0;
}
