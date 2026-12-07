/** @file test_sdl_app_font.c @brief The physical fonts of the SDL app: DPI, style, TTC, HC and catalog. */
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations stored in Release. */
static int failures;

/**
 * @brief Considers the result and outputs the expression on failure.
 * @param valid Nonzero on success.
 * @param expression Borrowed ASCII expression; not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, const char *expression, int line)
{
    if (!valid)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression exactly once independent of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares the current font image with an independently opened reference of the same file/face/em.
 * @param font Borrowed checked font; not NULL, remains with the caller.
 * @param path Borrowing local UTF-8 reference file; not NULL.
 * @param face TTC index of the reference from zero.
 * @param pixels Physical em of the standard 1..512.
 * @param color Zero selects a monochrome mask, one preserves the glyph colors.
 * @param decorations Bit 1 includes underline, bit 2 is the strikeout of the standard.
 * @param text Borrowing valid UTF-8 text; not NULL, is placed in the test framebuffer.
 * @return Returns nothing; all temporary layout/fonts are released.
 */
static void compare_font(tkui_text_font *font,
                         const char *path,
                         int face,
                         int pixels,
                         int color,
                         int decorations,
                         const char *text)
{
    tkui_text_font *reference = NULL;
    tkui_text_layout *actual = NULL, *expected = NULL;
    uint32_t actual_pixels[128 * 64], expected_pixels[128 * 64];
    CHECK(tkui_text_font_open_face(path, face, pixels, &reference) == TKUI_TEXT_OK);
    if (!reference)
    {
        return;
    }
    CHECK(tkui_text_font_set_color(reference, color) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_decorations(
              reference, (decorations & 1) != 0, (decorations & 2) != 0) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &actual) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(reference, text, TKUI_TEXT_AUTO, &expected) == TKUI_TEXT_OK);
    if (actual && expected)
    {
        memset(actual_pixels, 0, sizeof(actual_pixels));
        memset(expected_pixels, 0, sizeof(expected_pixels));
        CHECK(tkui_text_draw(actual, actual_pixels, 128, 64, 128, 8, 8, 0xabcdef, NULL) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_draw(expected, expected_pixels, 128, 64, 128, 8, 8, 0xabcdef, NULL) ==
              TKUI_TEXT_OK);
        CHECK(!memcmp(actual_pixels, expected_pixels, sizeof(actual_pixels)));
    }
    tkui_text_layout_destroy(actual);
    tkui_text_layout_destroy(expected);
    tkui_text_font_destroy(reference);
}

/**
 * @brief Checks style/DPI/TTC/HC and inheritance/re-assignation of theme decorations.
 * @return Returns nothing; the master file has priority over the family request.
 */
static void test_explicit(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_text_font *font = NULL;
    int mode;
    tkui_theme_light(&theme);
    style.override_mask = TKUI_STYLE_FONT_SIZE;
    style.font_size = 21;
    CHECK(tkui_sdl_app_font_open(
              NULL, &theme, &style, 1.5f, 0, "collection-fixture.ttc", 1, &font) == TKUI_OK);
    if (font)
    {
        compare_font(font, "collection-fixture.ttc", 1, 32, 1, 0, "A");
    }
    tkui_text_font_destroy(font);
    font = NULL;
    CHECK(tkui_sdl_app_font_open(NULL, &theme, &style, 1, 1, "color-fixture.ttf", 0, &font) ==
          TKUI_OK);
    if (font)
    {
        compare_font(font, "color-fixture.ttf", 0, 21, 0, 0, "\xf0\x9f\x9a\x80");
    }
    tkui_text_font_destroy(font);
    font = NULL;
    CHECK(tkui_sdl_app_font_open(NULL, &theme, &style, 1, 0, "color-fixture.ttf", 0, &font) ==
          TKUI_OK);
    if (font)
    {
        compare_font(font, "color-fixture.ttf", 0, 21, 1, 0, "\xf0\x9f\x9a\x80");
    }
    tkui_text_font_destroy(font);
    theme.font_underline = 1;
    for (mode = 0; mode < 3; ++mode)
    {
        font = NULL;
        if (mode)
        {
            style.override_mask |= TKUI_STYLE_FONT_UNDERLINE | TKUI_STYLE_FONT_STRIKEOUT;
            style.font_underline = mode == 2;
            style.font_strikeout = 1;
        }
        CHECK(tkui_sdl_app_font_open(
                  NULL, &theme, &style, 1, 0, "collection-fixture.ttc", 0, &font) == TKUI_OK);
        if (font)
        {
            compare_font(font, "collection-fixture.ttc", 0, 21, 1, mode + 1, "l l");
        }
        tkui_text_font_destroy(font);
    }
}

/**
 * @brief Checks for arguments, missing file, and explicit no-directory build policy.
 * @return Returns nothing; output is always NULL on failure, the source theme is not changed.
 */
static void test_errors_and_catalog(void)
{
    tkui_theme theme;
    tkui_text_font *font = NULL;
    tkui_status status;
    tkui_theme_light(&theme);
    CHECK(tkui_sdl_app_font_open(NULL, NULL, NULL, 1, 0, NULL, 0, &font) == TKUI_ERROR_ARGUMENT &&
          !font);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, NAN, 0, NULL, 0, &font) ==
              TKUI_ERROR_ARGUMENT &&
          !font);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, INFINITY, 0, NULL, 0, &font) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, 1000, 0, NULL, 0, &font) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, 1, 0, "", 0, &font) == TKUI_ERROR_ARGUMENT &&
          !font);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, 1, 0, "\xc0\xaf", 0, &font) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, 1, 0, NULL, 1, &font) == TKUI_ERROR_ARGUMENT &&
          !font);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, 1, 0, "missing.ttf", 0, &font) ==
              TKUI_ERROR_IO &&
          !font);
    status = tkui_sdl_app_font_open(NULL, &theme, NULL, 1, 0, NULL, 0, &font);
#ifdef TACTIK_TEST_SYSTEM_FONTS
    CHECK(status == TKUI_OK && font);
#else
    CHECK(status == TKUI_ERROR_UNSUPPORTED && !font);
#endif
    tkui_text_font_destroy(font);
}

/**
 * @brief Tests the font factory without a window and without SDL initialization.
 * @return 0 on success, otherwise 1; all prepared fonts are destroyed before return.
 */
int main(void)
{
    test_explicit();
    test_errors_and_catalog();
    return failures ? 1 : 0;
}
