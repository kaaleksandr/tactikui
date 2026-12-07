/** @file test_text_wrap.c @brief Graphemic soft wrap: pixels, bidi, shared caret boundary and clip. */
#include "../../src/platform/tkui_text_block.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of soft wrap contract violations. */
static int failures;

/**
 * @brief Considers a violation of the requirement being tested.
 * @param condition Indicates successful verification.
 * @param expression Borrowing expression with zero; not NULL.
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

/** @brief Calculates the condition once also in Release. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares pixels and source offsets of soft/hard strings with independent single-line references.
 * @return Returns nothing; checks the shared boundary after the font is destroyed.
 */
static void test_pixels(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_layout *two = NULL, *one = NULL;
    tkui_text_block_metrics metrics;
    tkui_text_block_line line;
    tkui_text_block_caret caret = { 0, { 2, TKUI_TEXT_DOWNSTREAM } };
    tkui_text_rect previous, following;
    uint32_t full[64 * 128], reference[64 * 128];
    tkui_raster_surface surface;
    const size_t first[] = { 0, 2, 5, 7 }, last[] = { 2, 3, 6, 7 };
    size_t index;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create_wrapped(font, "AAA\r\nA\n", TKUI_TEXT_AUTO, 5, 42, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "AA", TKUI_TEXT_AUTO, &two) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_AUTO, &one) == TKUI_TEXT_OK);
    tkui_text_font_destroy(font);
    font = NULL;
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 4 &&
          metrics.width == 42 && metrics.byte_length == 7);
    for (index = 0; index < sizeof(full) / sizeof(full[0]); ++index)
    {
        full[index] = reference[index] = 0xff102030u;
    }
    surface.pixels = full;
    surface.width = 64;
    surface.height = 128;
    surface.stride_pixels = 64;
    surface.alpha = 0xff000000u;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = 64;
    surface.clip.bottom = 128;
    CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
    for (index = 0; index < 4; ++index)
    {
        CHECK(tkui_text_block_get_line(block, index, &line) == TKUI_TEXT_OK);
        CHECK(line.first == first[index] && line.last == last[index]);
        CHECK(line.next == (index + 1 < 4 ? first[index + 1] : 7));
        if (index < 3)
        {
            CHECK(
                tkui_text_draw(
                    index ? one : two, reference, 64, 128, 64, 3, 4 + line.top, 0xffffffu, NULL) ==
                TKUI_TEXT_OK);
        }
    }
    CHECK(memcmp(full, reference, sizeof(full)) == 0);
    CHECK(tkui_text_block_caret_geometry(block, &caret, &previous) == TKUI_TEXT_OK);
    caret.line = 1;
    CHECK(tkui_text_block_caret_geometry(block, &caret, &following) == TKUI_TEXT_OK);
    CHECK(previous.x == 42 && following.x == 0 && previous.y < following.y);
    CHECK(tkui_text_block_hit(block, 0, following.y, &caret) == TKUI_TEXT_OK && caret.line == 1 &&
          caret.caret.byte_offset == 2);
    tkui_text_layout_destroy(two);
    tkui_text_layout_destroy(one);
    tkui_text_block_destroy(block);
}

/**
 * @brief Checks for whole combining/ZWJ grapheme, zero width, and common RTL insertion cart.
 * @return Returns nothing; oversized graphema preserves size and does not draw over clip.
 */
static void test_graphs(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_metrics metrics;
    tkui_text_block_line line;
    tkui_text_block_caret caret = { 1, { 5, TKUI_TEXT_DOWNSTREAM } };
    tkui_text_rect rectangle;
    uint32_t pixels[128 * 128];
    tkui_raster_surface surface;
    size_t index;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create_wrapped(font,
                                         "f\xcc\x81"
                                         "ffi",
                                         TKUI_TEXT_AUTO,
                                         0,
                                         0,
                                         &block) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 4 &&
          metrics.width == 0);
    CHECK(tkui_text_block_get_line(block, 0, &line) == TKUI_TEXT_OK && line.first == 0 &&
          line.last == 3);
    surface.pixels = pixels;
    surface.width = surface.height = 128;
    surface.stride_pixels = 128;
    surface.alpha = 0xff000000u;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = surface.clip.bottom = 128;
    for (index = 0; index < sizeof(pixels) / sizeof(pixels[0]); ++index)
    {
        pixels[index] = 0xff102030u;
    }
    CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
    for (index = 0; index < sizeof(pixels) / sizeof(pixels[0]); ++index)
    {
        CHECK(pixels[index] == 0xff102030u);
    }
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(tkui_text_block_create_wrapped(font, "A", TKUI_TEXT_AUTO, 0, -1, &block) ==
              TKUI_TEXT_ARGUMENT &&
          !block);
    tkui_text_font_destroy(font);
    font = NULL;
    CHECK(tkui_text_font_open("color-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create_wrapped(
              font, "\xf0\x9f\x9a\x80\xe2\x80\x8d\xf0\x9f\x9a\x80", TKUI_TEXT_AUTO, 0, 1, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 1 &&
          metrics.width == 1);
    CHECK(tkui_text_block_get_line(block, 0, &line) == TKUI_TEXT_OK && line.last == 11 &&
          line.metrics.width > 1);
    CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
    for (index = 0; index < sizeof(pixels) / sizeof(pixels[0]); ++index)
    {
        CHECK(index % 128 == 3 || pixels[index] == 0xff102030u);
    }
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(tkui_text_block_create_wrapped(font,
                                         "\xe2\x80\xab"
                                         "AA..\xe2\x80\xac",
                                         TKUI_TEXT_LTR,
                                         0,
                                         42,
                                         &block) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 2);
    CHECK(tkui_text_block_get_line(block, 1, &line) == TKUI_TEXT_OK && line.first == 5);
    CHECK(tkui_text_block_caret_geometry(block, &caret, &rectangle) == TKUI_TEXT_OK &&
          rectangle.x == 42);
    tkui_text_block_destroy(block);
    block = NULL;
    {
        char *many = (char *)malloc(4098);
        CHECK(many != NULL);
        if (many)
        {
            memset(many, 'A', 4097);
            many[4097] = 0;
            CHECK(tkui_text_block_create_wrapped(font, many, TKUI_TEXT_AUTO, 0, 0, &block) ==
                      TKUI_TEXT_LIMIT &&
                  !block);
            free(many);
        }
    }
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks the atomic geometry of a multiline selection across hard/soft boundaries.
 * @return Returns nothing; checks for reverse range, short buffer, and CRLF/combining.
 */
static void test_selection(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_rect rectangles[4], reverse[4], sentinel[4];
    tkui_text_block_line line;
    size_t required = 0, index;
    memset(rectangles, 0x5a, sizeof(rectangles));
    memcpy(sentinel, rectangles, sizeof(rectangles));
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create_wrapped(font, "AAA\r\nA\n", TKUI_TEXT_AUTO, 5, 42, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_selection_rects(block, 0, 7, NULL, 0, &required) == TKUI_TEXT_OK &&
          required == 3);
    CHECK(tkui_text_block_selection_rects(block, 0, 7, rectangles, 2, &required) == TKUI_TEXT_OK &&
          required == 3);
    CHECK(memcmp(rectangles, sentinel, sizeof(rectangles)) == 0);
    CHECK(tkui_text_block_selection_rects(block, 0, 7, rectangles, 4, &required) == TKUI_TEXT_OK &&
          required == 3);
    CHECK(tkui_text_block_selection_rects(block, 7, 0, reverse, 4, &required) == TKUI_TEXT_OK &&
          required == 3);
    CHECK(memcmp(rectangles, reverse, required * sizeof(rectangles[0])) == 0);
    for (index = 0; index < required; ++index)
    {
        CHECK(tkui_text_block_get_line(block, index, &line) == TKUI_TEXT_OK);
        CHECK(rectangles[index].x == 0 && rectangles[index].y == line.top &&
              rectangles[index].height == line.metrics.height &&
              rectangles[index].width == (index ? 21 : 42));
    }
    CHECK(tkui_text_block_selection_rects(block, 3, 5, NULL, 0, &required) == TKUI_TEXT_OK &&
          required == 0);
    CHECK(tkui_text_block_selection_rects(block, 2, 2, NULL, 0, &required) == TKUI_TEXT_OK &&
          required == 0);
    required = 99;
    CHECK(tkui_text_block_selection_rects(block, 0, 4, rectangles, 4, &required) ==
              TKUI_TEXT_ARGUMENT &&
          required == 99);
    CHECK(tkui_text_block_selection_rects(block, 0, 8, NULL, 0, &required) == TKUI_TEXT_ARGUMENT &&
          required == 99);
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
    font = NULL;
    block = NULL;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(font, "f\xcc\x81\nffi", TKUI_TEXT_AUTO, 0, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_selection_rects(block, 0, 1, NULL, 0, &required) == TKUI_TEXT_ARGUMENT &&
          required == 99);
    CHECK(tkui_text_block_selection_rects(block, 0, 3, NULL, 0, &required) == TKUI_TEXT_OK &&
          required > 0);
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
}

/**
 * @brief Compares a broken bidi-selection across lines with independent single-line areas.
 * @return Returns nothing; fixture contains an RTL ligature with its own GDEF cart.
 */
static void test_bidi_selection(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_layout *first = NULL, *second = NULL;
    tkui_text_rect actual[16], expected[16];
    tkui_text_block_line line;
    size_t first_count = 0, second_count = 0, count = 0, index;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(font, "f \xd9\x84\xd8\xa7 l\nffi", TKUI_TEXT_AUTO, 5, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "f \xd9\x84\xd8\xa7 l", TKUI_TEXT_AUTO, &first) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "ffi", TKUI_TEXT_AUTO, &second) == TKUI_TEXT_OK);
    CHECK(tkui_text_selection_rects(first, 4, 8, expected, 16, &first_count) == TKUI_TEXT_OK);
    CHECK(first_count == 2);
    CHECK(tkui_text_selection_rects(
              second, 0, 1, expected + first_count, 16 - first_count, &second_count) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_get_line(block, 1, &line) == TKUI_TEXT_OK);
    for (index = 0; index < second_count; ++index)
    {
        expected[first_count + index].y += line.top;
    }
    tkui_text_font_destroy(font);
    CHECK(tkui_text_block_selection_rects(block, 4, 10, actual, 16, &count) == TKUI_TEXT_OK &&
          count == first_count + second_count);
    CHECK(memcmp(actual, expected, count * sizeof(actual[0])) == 0);
    tkui_text_layout_destroy(first);
    tkui_text_layout_destroy(second);
    tkui_text_block_destroy(block);
}

/**
 * @brief Compares the alignment with individual origins, the overall geometry, and the actual pixels.
 * @return Returns nothing; checks all directions, negative origin, and arguments.
 */
static void test_alignment(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_layout *two = NULL, *one = NULL;
    tkui_text_block_metrics metrics;
    tkui_text_block_line line;
    tkui_text_block_caret caret;
    tkui_text_rect rectangles[4], geometry;
    tkui_raster_surface surface;
    uint32_t actual[128 * 128], expected[128 * 128];
    size_t index, line_index, count;
    int alignment;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(font, "AA\nA", TKUI_TEXT_AUTO, 5, &block) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "AA", TKUI_TEXT_AUTO, &two) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_AUTO, &one) == TKUI_TEXT_OK);
    tkui_text_font_destroy(font);
    surface.pixels = actual;
    surface.width = surface.height = 128;
    surface.stride_pixels = 128;
    surface.alpha = 0xff000000u;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = surface.clip.bottom = 128;
    for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
    {
        CHECK(tkui_text_block_set_alignment(block, 84, (tkui_text_alignment)alignment) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.width == 84);
        CHECK(tkui_text_block_selection_rects(block, 0, 4, rectangles, 4, &count) == TKUI_TEXT_OK &&
              count == 2);
        for (index = 0; index < sizeof(actual) / sizeof(actual[0]); ++index)
        {
            actual[index] = expected[index] = 0xff102030u;
        }
        CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
        for (line_index = 0; line_index < 2; ++line_index)
        {
            int width = line_index ? 21 : 42;
            int left = alignment == TKUI_TEXT_ALIGN_CENTER  ? (84 - width) / 2
                       : alignment == TKUI_TEXT_ALIGN_RIGHT ? 84 - width
                                                            : 0;
            CHECK(tkui_text_block_get_line(block, line_index, &line) == TKUI_TEXT_OK &&
                  line.left == left);
            CHECK(rectangles[line_index].x == left && rectangles[line_index].y == line.top &&
                  rectangles[line_index].width == width);
            caret.line = line_index;
            caret.caret.byte_offset = line.first;
            caret.caret.affinity = TKUI_TEXT_DOWNSTREAM;
            CHECK(tkui_text_block_caret_geometry(block, &caret, &geometry) == TKUI_TEXT_OK &&
                  geometry.x == left);
            CHECK(tkui_text_block_hit(block, left, line.top, &caret) == TKUI_TEXT_OK &&
                  caret.line == line_index && caret.caret.byte_offset == line.first);
            CHECK(tkui_text_draw(line_index ? one : two,
                                 expected,
                                 128,
                                 128,
                                 128,
                                 3 + left,
                                 4 + line.top,
                                 0xffffffu,
                                 NULL) == TKUI_TEXT_OK);
        }
        CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
    }
    CHECK(tkui_text_block_set_alignment(block, 21, TKUI_TEXT_ALIGN_RIGHT) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_get_line(block, 0, &line) == TKUI_TEXT_OK && line.left == -21);
    CHECK(tkui_text_block_set_alignment(block, -1, TKUI_TEXT_ALIGN_LEFT) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_set_alignment(block, 1, (tkui_text_alignment)3) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_get_line(block, 0, &line) == TKUI_TEXT_OK && line.left == -21);
    for (index = 0; index < sizeof(actual) / sizeof(actual[0]); ++index)
    {
        actual[index] = expected[index] = 0xff102030u;
    }
    CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
    surface.pixels = expected;
    surface.clip.left = 3;
    surface.clip.right = 24;
    CHECK(tkui_text_draw_surface(two, &surface, -18, 4, 0xffffffu) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_get_line(block, 1, &line) == TKUI_TEXT_OK);
    CHECK(tkui_text_draw_surface(one, &surface, 3, 4 + line.top, 0xffffffu) == TKUI_TEXT_OK);
    CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
    tkui_text_layout_destroy(two);
    tkui_text_layout_destroy(one);
    tkui_text_block_destroy(block);
}

/**
 * @brief Compares Unicode wrap to independent strings without final SPs for all alignments.
 * @param path Borrowing path of own fixture, BDF or TTF; not NULL.
 * @param word Borrowing ASCII word up to 16 bytes without spaces, width up to 100 px.
 * @param pixel_size Physical size of the fixture 12/21/37 px.
 * @return Returns nothing; checks for full/dirty pixels, source offsets and RTL frame.
 */
static void test_unicode_pixels(const char *path, const char *word, int pixel_size)
{
    enum
    {
        WIDTH = 256,
        HEIGHT = 192,
        PIXELS = WIDTH * HEIGHT
    };

    tkui_text_font *font = NULL;
    tkui_text_layout *reference = NULL;
    tkui_text_block *block = NULL;
    tkui_text_metrics single;
    tkui_text_block_metrics metrics;
    tkui_text_block_line line;
    tkui_raster_surface surface;
    uint32_t actual[PIXELS], expected[PIXELS], partial[PIXELS];
    char source[64];
    size_t word_bytes = strlen(word), index, row;
    int direction, alignment;
    snprintf(source, sizeof(source), "%s %s %s", word, word, word);
    CHECK(tkui_text_font_open(path, pixel_size, &font) == TKUI_TEXT_OK);
    for (direction = TKUI_TEXT_LTR; direction <= TKUI_TEXT_RTL; ++direction)
    {
        CHECK(tkui_text_layout_create(font, word, (tkui_text_direction)direction, &reference) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_layout_metrics(reference, &single) == TKUI_TEXT_OK && single.width <= 100);
        CHECK(tkui_text_block_create_unicode_wrapped(
                  font, source, (tkui_text_direction)direction, 2, single.width, &block) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 3);
        if (metrics.line_count != 3)
        {
            fprintf(stderr,
                    "%s direction=%d width=%d lines=%zu\n",
                    path,
                    direction,
                    single.width,
                    metrics.line_count);
        }
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            int left = alignment == TKUI_TEXT_ALIGN_CENTER
                           ? single.width / 2
                           : (alignment == TKUI_TEXT_ALIGN_RIGHT ? single.width : 0);
            CHECK(tkui_text_block_set_alignment(
                      block, single.width * 2, (tkui_text_alignment)alignment) == TKUI_TEXT_OK);
            for (index = 0; index < PIXELS; ++index)
            {
                actual[index] = expected[index] = partial[index] = 0xff102030u;
            }
            surface.pixels = actual;
            surface.width = WIDTH;
            surface.height = HEIGHT;
            surface.stride_pixels = WIDTH;
            surface.alpha = 0xff000000u;
            surface.clip.left = surface.clip.top = 0;
            surface.clip.right = WIDTH;
            surface.clip.bottom = HEIGHT;
            CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
            for (row = 0; row < 3; ++row)
            {
                CHECK(tkui_text_block_get_line(block, row, &line) == TKUI_TEXT_OK);
                CHECK(line.first == row * (word_bytes + 1));
                CHECK(line.last == (row + 1) * (word_bytes + 1) - (row == 2 ? 1 : 0));
                CHECK(line.next == line.last && line.content_width == single.width);
                CHECK(line.left + line.content_left == left);
                CHECK(tkui_text_draw(reference,
                                     expected,
                                     WIDTH,
                                     HEIGHT,
                                     WIDTH,
                                     3 + left,
                                     4 + line.top,
                                     0xffffffu,
                                     NULL) == TKUI_TEXT_OK);
            }
            if (memcmp(actual, expected, sizeof(actual)) != 0)
            {
                for (index = 0; index < PIXELS; ++index)
                {
                    if (actual[index] != expected[index])
                    {
                        fprintf(stderr,
                                "%s dir=%d align=%d mismatch=%zu,%zu\n",
                                path,
                                direction,
                                alignment,
                                index % WIDTH,
                                index / WIDTH);
                        tkui_text_block_get_line(block, 0, &line);
                        fprintf(stderr,
                                "left=%d frame=%d/%d full=%d ink=%d/%d ref=%d/%d pixel=%08x/%08x\n",
                                line.left,
                                line.content_left,
                                line.content_width,
                                line.metrics.width,
                                line.metrics.ink_x,
                                line.metrics.ink_width,
                                single.ink_x,
                                single.ink_width,
                                actual[index],
                                expected[index]);
                        break;
                    }
                }
            }
            CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
            surface.pixels = partial;
            surface.clip.left = 7;
            surface.clip.top = 20;
            surface.clip.right = 70;
            surface.clip.bottom = 64;
            CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xffffffu) == TKUI_TEXT_OK);
            for (index = 0; index < PIXELS; ++index)
            {
                int x = (int)(index % WIDTH), y = (int)(index / WIDTH);
                CHECK(partial[index] ==
                      (x >= 7 && x < 70 && y >= 20 && y < 64 ? actual[index] : 0xff102030u));
            }
        }
        tkui_text_layout_destroy(reference);
        reference = NULL;
        tkui_text_block_destroy(block);
        block = NULL;
    }
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks for preferred borders, emergency fit, CJK punctuation, and mandatory VT/FF.
 * @param source Borrowed UTF-8 up to 64 bytes; not NULL.
 * @param width The allowed width in physical pixels, is non-negative.
 * @param first Expected count row starts; not NULL.
 * @param last Expected ends of count row contents; not NULL.
 * @param count The expected number of rows, not less than 1.
 * @return Returns nothing; releases font/block, missing glyph does not override Unicode check.
 */
static void test_unicode_lines(
    const char *source, int width, const size_t *first, const size_t *last, size_t count)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_metrics metrics;
    tkui_text_block_line line;
    size_t index;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create_unicode_wrapped(font, source, TKUI_TEXT_AUTO, 0, width, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == count);
    for (index = 0; index < count; ++index)
    {
        CHECK(tkui_text_block_get_line(block, index, &line) == TKUI_TEXT_OK);
        CHECK(line.first == first[index] && line.last == last[index]);
        CHECK(line.next == (index + 1 < count ? first[index + 1] : last[index]));
    }
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(tkui_text_block_create_unicode_wrapped(font, source, TKUI_TEXT_AUTO, 0, -1, &block) ==
              TKUI_TEXT_ARGUMENT &&
          !block);
    CHECK(tkui_text_block_create_unicode_wrapped(NULL, source, TKUI_TEXT_AUTO, 0, width, &block) ==
              TKUI_TEXT_ARGUMENT &&
          !block);
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks graphem and Unicode portability and geometry without OS display/fonts.
 * @return 0 on success, else 1; performs real shaping/raster and bitmap checks.
 */
int main(void)
{
    const size_t word_first[] = { 0, 2 }, word_last[] = { 2, 4 };
    const size_t cjk_first[] = { 0, 3, 12 }, cjk_last[] = { 3, 12, 15 };
    const size_t hard_first[] = { 0, 2, 4 }, hard_last[] = { 1, 3, 4 };
    const size_t graph_first[] = { 0, 3 }, graph_last[] = { 3, 4 };
    const int sizes[] = { 12, 21, 37 };
    size_t size_index;
    test_pixels();
    test_graphs();
    test_selection();
    test_bidi_selection();
    test_alignment();
    for (size_index = 0; size_index < sizeof(sizes) / sizeof(sizes[0]); ++size_index)
    {
        test_unicode_pixels("bitmap-fixture.bdf", "AA", sizes[size_index]);
        test_unicode_pixels("caret-fixture.ttf", "ffi", sizes[size_index]);
    }
    test_unicode_lines("A AA", 63, word_first, word_last, 2);
    test_unicode_lines("AAAA", 42, word_first, word_last, 2);
    test_unicode_lines(
        "\xe4\xb8\xad\xef\xbc\x88\xe6\x96\x87\xef\xbc\x89\xe4\xb8\xad", 63, cjk_first, cjk_last, 3);
    test_unicode_lines("A\vA\f", 63, hard_first, hard_last, 3);
    test_unicode_lines("e\xcc\x81"
                       "A",
                       0,
                       graph_first,
                       graph_last,
                       2);
    return failures ? 1 : 0;
}
