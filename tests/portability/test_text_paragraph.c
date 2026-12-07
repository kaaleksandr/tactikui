/** @file test_text_paragraph.c @brief Bidi-levels of paragraphs are preserved when selecting soft wrap lines. */
#include "../../src/platform/tkui_text_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of violations that determines the test exit code. */
static int failures;

/**
 * @brief Accounts for an unmet requirement.
 * @param condition Indicates successful verification.
 * @param expression Borrowing text of the condition; not NULL.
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

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares all pixels of an independent fragment with the reference layout.
 * @param actual Borrowing layout after closing paragraph/font; not NULL.
 * @param expected Borrowed independent reference; not NULL.
 * @return Returns nothing; frees the temporary framebuffer.
 */
static void compare(const tkui_text_layout *actual, const tkui_text_layout *expected)
{
    tkui_text_metrics a, b;
    uint32_t *first, *second;
    size_t count, index;
    CHECK(tkui_text_layout_metrics(actual, &a) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(expected, &b) == TKUI_TEXT_OK);
    CHECK(a.width == b.width && a.height == b.height && a.advance == b.advance);
    count = (size_t)a.width * (size_t)a.height;
    if (!count || a.width != b.width || a.height != b.height)
    {
        return;
    }
    first = (uint32_t *)malloc(count * sizeof(*first));
    second = (uint32_t *)malloc(count * sizeof(*second));
    CHECK(first && second);
    if (first && second)
    {
        for (index = 0; index < count; ++index)
        {
            first[index] = second[index] = 0xff102030u;
        }
        CHECK(tkui_text_draw(
                  actual, first, a.width, a.height, (size_t)a.width, 0, 0, 0xffffffu, NULL) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_draw(
                  expected, second, b.width, b.height, (size_t)b.width, 0, 0, 0xffffffu, NULL) ==
              TKUI_TEXT_OK);
        CHECK(memcmp(first, second, count * sizeof(*first)) == 0);
    }
    free(first);
    free(second);
}

/**
 * @brief Compares the entire paragraph to the previous single-line path with the same base direction.
 * @param text Borrowed single-line UTF-8; not NULL.
 * @param direction AUTO/LTR/RTL for the entire paragraph.
 * @return Returns nothing; draws after closing font/paragraph.
 */
static void test_full(const char *text, tkui_text_direction direction)
{
    tkui_text_font *font = NULL;
    tkui_text_paragraph *paragraph = NULL;
    tkui_text_layout *actual = NULL, *expected = NULL;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_paragraph_create(text, direction, &paragraph) == TKUI_TEXT_OK);
    CHECK(tkui_text_paragraph_layout(font, paragraph, 0, strlen(text), &actual) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, text, direction, &expected) == TKUI_TEXT_OK);
    tkui_text_paragraph_destroy(paragraph);
    tkui_text_font_destroy(font);
    if (actual && expected)
    {
        compare(actual, expected);
    }
    tkui_text_layout_destroy(actual);
    tkui_text_layout_destroy(expected);
}

/**
 * @brief Checks embedding across the string boundary, order of calls, and prohibition of grapheme break.
 * @param embedding Borrowed UTF-8 from RLE/PDF or RLI/PDI around AA..; non-NULL, 10 bytes.
 * @return Returns nothing; the source paragraph is not changed after line reordering.
 */
static void test_fragments(const char *embedding)
{
    char source[32];
    tkui_text_font *font = NULL;
    tkui_text_paragraph *paragraph = NULL, *graph = NULL;
    tkui_text_layout *fragment = NULL, *again = NULL, *rtl = NULL, *ltr = NULL;
    tkui_text_layout *invalid = NULL;
    tkui_text_caret caret = { 0, TKUI_TEXT_DOWNSTREAM };
    int actual_x = -1, rtl_x = -1, ltr_x = -1;
    memcpy(source, embedding, strlen(embedding) + 1);
    CHECK(tkui_text_font_open("color-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_paragraph_create(source, TKUI_TEXT_LTR, &paragraph) == TKUI_TEXT_OK);
    memset(source, 'X', sizeof(source));
    CHECK(tkui_text_paragraph_layout(font, paragraph, 5, 7, &fragment) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "..", TKUI_TEXT_RTL, &rtl) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "..", TKUI_TEXT_LTR, &ltr) == TKUI_TEXT_OK);
    CHECK(tkui_text_grapheme_geometry(fragment, &caret, &actual_x) == TKUI_TEXT_OK);
    CHECK(tkui_text_grapheme_geometry(rtl, &caret, &rtl_x) == TKUI_TEXT_OK);
    CHECK(tkui_text_grapheme_geometry(ltr, &caret, &ltr_x) == TKUI_TEXT_OK);
    CHECK(actual_x == rtl_x && actual_x != ltr_x);
    CHECK(tkui_text_paragraph_layout(font, paragraph, 0, 5, &again) == TKUI_TEXT_OK);
    tkui_text_layout_destroy(again);
    again = NULL;
    CHECK(tkui_text_paragraph_layout(font, paragraph, 5, 7, &again) == TKUI_TEXT_OK);
    CHECK(tkui_text_paragraph_layout(font, paragraph, 1, 7, &invalid) == TKUI_TEXT_ARGUMENT &&
          !invalid);
    CHECK(tkui_text_paragraph_layout(font, paragraph, 0, 11, &invalid) == TKUI_TEXT_ARGUMENT &&
          !invalid);
    CHECK(tkui_text_paragraph_create("f\xcc\x81", TKUI_TEXT_AUTO, &graph) == TKUI_TEXT_OK);
    CHECK(tkui_text_paragraph_layout(font, graph, 0, 1, &invalid) == TKUI_TEXT_ARGUMENT &&
          !invalid);
    tkui_text_paragraph_destroy(graph);
    tkui_text_paragraph_destroy(paragraph);
    tkui_text_font_destroy(font);
    if (fragment && rtl && again)
    {
        compare(fragment, rtl);
        compare(fragment, again);
    }
    tkui_text_layout_destroy(fragment);
    tkui_text_layout_destroy(again);
    tkui_text_layout_destroy(rtl);
    tkui_text_layout_destroy(ltr);
}

/**
 * @brief Checks the overall bidi baseline and fragments with embeddings/isolates before width transfer.
 * @return 0 on success, otherwise 1; custom fixtures do not require OS/display fonts.
 */
int main(void)
{
    const char *texts[] = { "ffi",
                            "\xd9\x84\xd8\xa7 ffi",
                            ("\xe2\x80\xab"
                             "AA..\xe2\x80\xac"),
                            "f\xe2\x81\xa7..\xe2\x81\xa9 l",
                            "",
                            "   " };
    size_t index;
    int direction;
    for (index = 0; index < sizeof(texts) / sizeof(texts[0]); ++index)
    {
        for (direction = TKUI_TEXT_AUTO; direction <= TKUI_TEXT_RTL; ++direction)
        {
            test_full(texts[index], (tkui_text_direction)direction);
        }
    }
    test_fragments("\xe2\x80\xab"
                   "AA..\xe2\x80\xac");
    test_fragments("\xe2\x81\xa7"
                   "AA..\xe2\x81\xa9");
    return failures ? 1 : 0;
}
