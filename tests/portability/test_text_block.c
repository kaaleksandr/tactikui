/** @file test_text_block.c @brief Multiline UTF-8, cart geometry and actual pixels/clip. */
#include "../../src/platform/tkui_text_block.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of violations of all checks, including Release. */
static int failures;

/**
 * @brief Writes a non-satisfied condition.
 * @param condition Nonzero on success.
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

/** @brief Calculates the expression exactly once, preserving the diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares the full/partial block drawing with an independent set of single-line layouts.
 * @param font_path Borrowed path of own fixture; not NULL.
 * @param source Borrowing text with explicit string translations; up to 255 bytes.
 * @param expected_first The array of expected starting points, count of elements; not NULL.
 * @param expected_last The array of expected content ends, count of elements; not NULL.
 * @param count The expected number of lines is 1 to 8.
 * @return Returns nothing; all pixels are drawn after the font/source text is destroyed.
 */
static void test_lines(const char *font_path,
                       const char *source,
                       const size_t *expected_first,
                       const size_t *expected_last,
                       size_t count)
{
    enum
    {
        WIDTH = 320,
        HEIGHT = 256
    };

    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_layout *references[8] = { NULL };
    tkui_text_block_metrics metrics;
    tkui_raster_surface surface;
    tkui_core_rect original_clip;
    uint32_t *full = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    uint32_t *reference = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    uint32_t *partial = (uint32_t *)malloc(WIDTH * HEIGHT * sizeof(uint32_t));
    size_t index, line_index;
    char copy[256];
    CHECK(full && reference && partial);
    if (!full || !reference || !partial)
    {
        free(full);
        free(reference);
        free(partial);
        return;
    }
    memcpy(copy, source, strlen(source) + 1);
    CHECK(tkui_text_font_open(font_path, 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(font, copy, TKUI_TEXT_AUTO, 5, &block) == TKUI_TEXT_OK);
    if (!block)
    {
        tkui_text_font_destroy(font);
        free(full);
        free(reference);
        free(partial);
        return;
    }
    for (line_index = 0; line_index < count; ++line_index)
    {
        char saved = copy[expected_last[line_index]];
        copy[expected_last[line_index]] = 0;
        CHECK(tkui_text_layout_create(font,
                                      copy + expected_first[line_index],
                                      TKUI_TEXT_AUTO,
                                      &references[line_index]) == TKUI_TEXT_OK);
        copy[expected_last[line_index]] = saved;
    }
    tkui_text_font_destroy(font);
    memset(copy, 'X', sizeof(copy));
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK);
    CHECK(metrics.line_count == count && metrics.byte_length == strlen(source));
    for (index = 0; index < WIDTH * HEIGHT; ++index)
    {
        full[index] = reference[index] = partial[index] = 0xff102030u;
    }
    surface.pixels = full;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xeeeeeeu) == TKUI_TEXT_OK);
    for (line_index = 0; line_index < count; ++line_index)
    {
        tkui_text_block_line line;
        tkui_text_block_caret caret;
        tkui_text_rect rectangle;
        tkui_text_metrics single;
        CHECK(tkui_text_block_get_line(block, line_index, &line) == TKUI_TEXT_OK);
        CHECK(line.first == expected_first[line_index] && line.last == expected_last[line_index]);
        CHECK(line.next ==
              (line_index + 1 < count ? expected_first[line_index + 1] : strlen(source)));
        CHECK(tkui_text_layout_metrics(references[line_index], &single) == TKUI_TEXT_OK);
        CHECK(line.metrics.width == single.width && line.metrics.height == single.height);
        CHECK(tkui_text_draw(references[line_index],
                             reference,
                             WIDTH,
                             HEIGHT,
                             WIDTH,
                             3,
                             4 + line.top,
                             0xeeeeeeu,
                             NULL) == TKUI_TEXT_OK);
        caret.line = line_index;
        caret.caret.byte_offset = line.first;
        caret.caret.affinity = TKUI_TEXT_DOWNSTREAM;
        CHECK(tkui_text_block_caret_geometry(block, &caret, &rectangle) == TKUI_TEXT_OK);
        CHECK(rectangle.y == line.top && rectangle.height == line.metrics.height);
        CHECK(tkui_text_block_hit(block, rectangle.x, rectangle.y + rectangle.height / 2, &caret) ==
              TKUI_TEXT_OK);
        CHECK(caret.line == line_index && caret.caret.byte_offset == line.first);
        tkui_text_layout_destroy(references[line_index]);
    }
    CHECK(memcmp(full, reference, WIDTH * HEIGHT * sizeof(uint32_t)) == 0);
    surface.pixels = partial;
    surface.clip.left = 7;
    surface.clip.top = 25;
    surface.clip.right = 28;
    surface.clip.bottom = 75;
    original_clip = surface.clip;
    CHECK(tkui_text_block_draw(block, &surface, 3, 4, 0xeeeeeeu) == TKUI_TEXT_OK);
    CHECK(memcmp(&original_clip, &surface.clip, sizeof(original_clip)) == 0);
    for (index = 0; index < WIDTH * HEIGHT; ++index)
    {
        int x = (int)(index % WIDTH), y = (int)(index / WIDTH);
        CHECK(partial[index] ==
              (x >= 7 && x < 28 && y >= 25 && y < 75 ? full[index] : 0xff102030u));
    }
    CHECK(tkui_text_block_draw(block, &surface, INT_MAX, INT_MAX, 0) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_draw(block, &surface, INT_MIN, INT_MIN, 0) == TKUI_TEXT_OK);
    tkui_text_block_destroy(block);
    free(full);
    free(reference);
    free(partial);
}

/**
 * @brief Checks transitions on soft/hard borders, RTL, grapheme and saved column.
 * @return Returns nothing; frees up its own font/block, no display required.
 */
static void test_navigation(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_caret caret, moved, unchanged = { 99, { 999, TKUI_TEXT_UPSTREAM } };
    tkui_text_caret source = { 1, TKUI_TEXT_UPSTREAM };
    tkui_text_rect geometry;
    tkui_text_block_line line;
    int preferred;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 13, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create_wrapped(font, "A\xd0\x96", TKUI_TEXT_AUTO, 4, 0, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_locate(block, &source, &caret) == TKUI_TEXT_OK && caret.line == 0);
    source.affinity = TKUI_TEXT_DOWNSTREAM;
    CHECK(tkui_text_block_locate(block, &source, &moved) == TKUI_TEXT_OK && moved.line == 1);
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_RIGHT, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 1 && moved.caret.byte_offset == 1);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_LEFT, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 0 && moved.caret.byte_offset == 1);
    source.byte_offset = 2;
    CHECK(tkui_text_block_locate(block, &source, &unchanged) == TKUI_TEXT_ARGUMENT);
    CHECK(unchanged.line == 99 && unchanged.caret.byte_offset == 999);
    CHECK(tkui_text_block_move(block, NULL, TKUI_TEXT_BLOCK_LEFT, 0, &unchanged) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_move(block, &caret, (tkui_text_block_motion)99, 0, &unchanged) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(unchanged.line == 99 && unchanged.caret.byte_offset == 999);
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(tkui_text_block_create(font, "AAA\r\nA\nAAA", TKUI_TEXT_AUTO, 3, &block) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_set_alignment(block, 100, TKUI_TEXT_ALIGN_CENTER) == TKUI_TEXT_OK);
    source.byte_offset = 2;
    CHECK(tkui_text_block_locate(block, &source, &caret) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_caret_geometry(block, &caret, &geometry) == TKUI_TEXT_OK);
    preferred = geometry.x;
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_DOWN, preferred, &moved) ==
              TKUI_TEXT_OK &&
          moved.line == 1);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_DOWN, preferred, &moved) ==
              TKUI_TEXT_OK &&
          moved.line == 2 && moved.caret.byte_offset == 9);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_UP, preferred, &moved) ==
              TKUI_TEXT_OK &&
          moved.line == 1);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_UP, preferred, &moved) ==
              TKUI_TEXT_OK &&
          moved.line == 0 && moved.caret.byte_offset == 2);
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_HOME, 0, &moved) == TKUI_TEXT_OK &&
          moved.caret.byte_offset == 0);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_UP, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 0 && moved.caret.byte_offset == 0);
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_END, 0, &moved) == TKUI_TEXT_OK &&
          moved.caret.byte_offset == 3);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_RIGHT, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 1 && moved.caret.byte_offset == 5);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_LEFT, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 0 && moved.caret.byte_offset == 3);
    source.byte_offset = 4;
    CHECK(tkui_text_block_locate(block, &source, &unchanged) == TKUI_TEXT_ARGUMENT);
    CHECK(unchanged.line == 99 && unchanged.caret.byte_offset == 999);
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
    block = NULL;
    font = NULL;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 32, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(
              font, "\xd9\x84\xd8\xa7\n\xd9\x84\xd8\xa7", TKUI_TEXT_RTL, 0, &block) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_block_get_line(block, 0, &line) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_hit(block, INT_MAX, 0, &caret) == TKUI_TEXT_OK &&
          caret.caret.byte_offset == 0);
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_LEFT, 0, &moved) == TKUI_TEXT_OK &&
          moved.caret.byte_offset == 2);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_LEFT, 0, &moved) == TKUI_TEXT_OK &&
          moved.caret.byte_offset == 4);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_LEFT, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 1 && moved.caret.byte_offset == 5);
    CHECK(tkui_text_block_move(block, &moved, TKUI_TEXT_BLOCK_RIGHT, 0, &moved) == TKUI_TEXT_OK &&
          moved.line == 0 && moved.caret.byte_offset == 4);
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(tkui_text_block_create(font,
                                 "e\xcc\x81"
                                 "A\n",
                                 TKUI_TEXT_AUTO,
                                 0,
                                 &block) == TKUI_TEXT_OK);
    source.byte_offset = 0;
    CHECK(tkui_text_block_locate(block, &source, &caret) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_RIGHT, 0, &moved) == TKUI_TEXT_OK &&
          moved.caret.byte_offset == 3);
    source.byte_offset = 1;
    CHECK(tkui_text_block_locate(block, &source, &unchanged) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_hit(block, INT_MAX, INT_MAX, &caret) == TKUI_TEXT_OK && caret.line == 1);
    CHECK(tkui_text_block_move(block, &caret, TKUI_TEXT_BLOCK_DOWN, INT_MAX, &moved) ==
              TKUI_TEXT_OK &&
          moved.line == 1 && moved.caret.byte_offset == 5);
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
}

/**
 * @brief Compares a hit graph with independent selection domains, including GDEF and mixed bidi.
 * @param source Borrowed UTF-8 up to 250 bytes without string translations; not NULL.
 * @param boundaries Expected graph origin boundaries, count of elements; not NULL.
 * @param count The number of borders is not less than 2.
 * @return Returns nothing; all layout/font/block are released, display is not required.
 */
static void test_range_hit(const char *source, const size_t *boundaries, size_t count)
{
    tkui_text_font *font = NULL;
    tkui_text_layout *layout = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_line line;
    tkui_text_rect rectangles[8];
    char text[256];
    size_t index, alignment, required, first = 99, last = 88;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 64, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, source, TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    snprintf(text, sizeof(text), "A\n%s", source);
    CHECK(tkui_text_block_create(font, text, TKUI_TEXT_AUTO, 4, &block) == TKUI_TEXT_OK);
    tkui_text_font_destroy(font);
    for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
    {
        CHECK(tkui_text_block_set_alignment(block, 160, (tkui_text_alignment)alignment) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_block_get_line(block, 1, &line) == TKUI_TEXT_OK);
        for (index = 0; index + 1 < count; ++index)
        {
            size_t rectangle;
            CHECK(tkui_text_selection_rects(
                      layout, boundaries[index], boundaries[index + 1], rectangles, 8, &required) ==
                      TKUI_TEXT_OK &&
                  required > 0);
            for (rectangle = 0; rectangle < required; ++rectangle)
            {
                int x = rectangles[rectangle].x + rectangles[rectangle].width / 2;
                CHECK(tkui_text_hit_grapheme_range(layout, x, &first, &last) == TKUI_TEXT_OK &&
                      first == boundaries[index] && last == boundaries[index + 1]);
                CHECK(tkui_text_block_hit_range(
                          block, x + line.left, line.top + 1, &first, &last) == TKUI_TEXT_OK &&
                      first == boundaries[index] + 2 && last == boundaries[index + 1] + 2);
            }
        }
    }
    first = 99;
    last = 88;
    CHECK(tkui_text_hit_grapheme_range(NULL, 0, &first, &last) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_hit_range(block, 0, 0, &first, &first) == TKUI_TEXT_ARGUMENT);
    CHECK(first == 99 && last == 88);
    tkui_text_layout_destroy(layout);
    tkui_text_block_destroy(block);
}

/**
 * @brief Checks the word map for mixed bidi, errors and the 65536 byte limit.
 * @return Returns nothing; releases your own blocks/cards/font without display.
 */
static void test_word_navigation(void)
{
    const size_t words[] = { 0, 1, 2, 6, 7, 8, 9, 11 }, invalid[] = { 0, 3, 11 };
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_caret caret, actual, expected, unchanged = { 99, { 999, TKUI_TEXT_UPSTREAM } };
    char *large = (char *)malloc(65537);
    size_t *dense = (size_t *)malloc(65537 * sizeof(size_t));
    size_t index;
    int direction;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 32, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(font, "A \xd9\x84\xd8\xa7 B\nAA", TKUI_TEXT_AUTO, 0, &block) ==
          TKUI_TEXT_OK);
    for (direction = -1; direction <= 1; direction += 2)
    {
        size_t command;
        CHECK(tkui_text_block_hit(block,
                                  direction < 0 ? INT_MAX : INT_MIN,
                                  direction < 0 ? INT_MAX : INT_MIN,
                                  &caret) == TKUI_TEXT_OK);
        for (command = 0; command < 16; ++command)
        {
            size_t step;
            expected = caret;
            for (step = 0; step < 32; ++step)
            {
                int boundary = 0;
                tkui_text_block_caret next;
                CHECK(tkui_text_block_move(block,
                                           &expected,
                                           direction < 0 ? TKUI_TEXT_BLOCK_LEFT
                                                         : TKUI_TEXT_BLOCK_RIGHT,
                                           0,
                                           &next) == TKUI_TEXT_OK);
                if (next.line == expected.line &&
                    next.caret.byte_offset == expected.caret.byte_offset &&
                    next.caret.affinity == expected.caret.affinity)
                {
                    break;
                }
                expected = next;
                for (index = 0; index < sizeof(words) / sizeof(words[0]); ++index)
                {
                    if (words[index] == expected.caret.byte_offset)
                    {
                        boundary = 1;
                    }
                }
                if (boundary)
                {
                    break;
                }
            }
            CHECK(tkui_text_block_move_words(block, &caret, words, 8, direction, &actual) ==
                  TKUI_TEXT_OK);
            CHECK(actual.line == expected.line &&
                  actual.caret.byte_offset == expected.caret.byte_offset &&
                  actual.caret.affinity == expected.caret.affinity);
            caret = actual;
        }
    }
    CHECK(tkui_text_block_move_words(block, &caret, invalid, 3, 1, &unchanged) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_move_words(block, &caret, words, 8, 0, &unchanged) == TKUI_TEXT_ARGUMENT);
    CHECK(unchanged.line == 99 && unchanged.caret.byte_offset == 999);
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
    font = NULL;
    block = NULL;
    CHECK(large != NULL && dense != NULL);
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 8, &font) == TKUI_TEXT_OK);
    if (large && dense)
    {
        const size_t whole_word[] = { 0, 65536 };
        memset(large, 'A', 65536);
        large[65536] = 0;
        CHECK(tkui_text_block_create(font, large, TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_OK);
        CHECK(tkui_text_block_hit(block, INT_MIN, 0, &caret) == TKUI_TEXT_OK);
        CHECK(tkui_text_block_move_words(block, &caret, whole_word, 2, 1, &actual) ==
                  TKUI_TEXT_OK &&
              actual.caret.byte_offset == 65536);
        tkui_text_block_destroy(block);
        block = NULL;
        for (index = 0; index < 65536; ++index)
        {
            large[index] = index % 2 ? ' ' : 'A';
            dense[index] = index;
        }
        dense[65536] = 65536;
        CHECK(tkui_text_block_create(font, large, TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_OK);
        CHECK(tkui_text_block_hit(block, INT_MIN, 0, &caret) == TKUI_TEXT_OK);
        CHECK(tkui_text_block_move_words(block, &caret, dense, 65537, 1, &actual) == TKUI_TEXT_OK &&
              actual.caret.byte_offset == 1);
    }
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
    free(large);
    free(dense);
}

/**
 * @brief Checks for empty strings, invalid arguments, boundaries, and row limits.
 * @return Returns nothing; releases all resources and checks for output preservation.
 */
static void test_contract(void)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_caret caret = { 0, { 0, TKUI_TEXT_DOWNSTREAM } };
    tkui_text_rect rectangle = { 11, 22, 33, 44 };
    tkui_text_block_metrics metrics;
    tkui_text_block_line line;
    char *many = (char *)malloc(65538);
    size_t range_first = 99, range_last = 88;
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 13, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_create(NULL, "", TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_ARGUMENT &&
          !block);
    CHECK(tkui_text_block_create(font, "\xc0\xaf", TKUI_TEXT_AUTO, 0, &block) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_create(font, "", TKUI_TEXT_AUTO, -1, &block) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_create(font, "", TKUI_TEXT_AUTO, 0, NULL) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_block_create(font, "A\r\n", TKUI_TEXT_AUTO, 6, &block) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 2);
    CHECK(tkui_text_block_get_line(block, 0, &line) == TKUI_TEXT_OK);
    caret.caret.byte_offset = 2;
    CHECK(tkui_text_block_caret_geometry(block, &caret, &rectangle) == TKUI_TEXT_ARGUMENT);
    CHECK(rectangle.x == 11 && rectangle.y == 22 && rectangle.width == 33 &&
          rectangle.height == 44);
    CHECK(tkui_text_block_hit(block, INT_MIN, INT_MIN, &caret) == TKUI_TEXT_OK && caret.line == 0 &&
          caret.caret.byte_offset == 0);
    CHECK(tkui_text_block_hit(block, INT_MAX, INT_MAX, &caret) == TKUI_TEXT_OK && caret.line == 1 &&
          caret.caret.byte_offset == 3);
    CHECK(tkui_text_block_hit_range(block, INT_MAX, INT_MAX, &range_first, &range_last) ==
              TKUI_TEXT_OK &&
          range_first == 3 && range_last == 3);
    CHECK(tkui_text_block_hit(block, 0, line.metrics.height + 3, &caret) == TKUI_TEXT_OK &&
          caret.line == 0);
    CHECK(tkui_text_block_hit(block, 0, line.metrics.height + 4, &caret) == TKUI_TEXT_OK &&
          caret.line == 1);
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(tkui_text_block_create(font, "", TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_OK);
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK && metrics.line_count == 1 &&
          metrics.width == 0 && metrics.height > 0);
    CHECK(tkui_text_block_hit_range(block, INT_MIN, INT_MAX, &range_first, &range_last) ==
              TKUI_TEXT_OK &&
          range_first == 0 && range_last == 0);
    tkui_text_block_destroy(block);
    block = NULL;
    CHECK(many != NULL);
    if (many)
    {
        memset(many, '\n', 4096);
        many[4096] = 0;
        CHECK(tkui_text_block_create(font, many, TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_LIMIT &&
              !block);
        memset(many, 'A', 65537);
        many[65537] = 0;
        CHECK(tkui_text_block_create(font, many, TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_LIMIT &&
              !block);
    }
    free(many);
    tkui_text_font_destroy(font);
    tkui_text_block_destroy(NULL);
}

/**
 * @brief Checks hard breaks, bidi, ligatures, colored glyphs and independent possession.
 * @return 0 on success, otherwise 1; does not require OS/display/Python fonts.
 */
int main(void)
{
    const size_t first[] = { 0, 3, 4, 6, 9, 13, 17 };
    const size_t last[] = { 1, 3, 5, 7, 10, 14, 17 };
    const size_t bidi_first[] = { 0, 5 }, bidi_last[] = { 4, 8 };
    const size_t color_first[] = { 0, 5 }, color_last[] = { 4, 6 };
    const size_t ffi_boundaries[] = { 0, 1, 2, 3 };
    const size_t mixed_boundaries[] = { 0, 1, 3, 5, 6 };
    const size_t combining_boundaries[] = { 0, 3, 4 };
    test_lines("bitmap-fixture.bdf",
               "A\r\n\nA\rA\xc2\x85"
               "A\xe2\x80\xa8"
               "A\xe2\x80\xa9",
               first,
               last,
               7);
    test_lines("caret-fixture.ttf", "\xd9\x84\xd8\xa7\nffi", bidi_first, bidi_last, 2);
    test_lines("color-fixture.ttf", "\xf0\x9f\x9a\x80\nA", color_first, color_last, 2);
    test_contract();
    test_navigation();
    test_word_navigation();
    test_range_hit("ffi", ffi_boundaries, 4);
    test_range_hit("A\xd9\x84\xd8\xa7"
                   "B",
                   mixed_boundaries,
                   5);
    test_range_hit("e\xcc\x81"
                   "A",
                   combining_boundaries,
                   3);
    return failures ? 1 : 0;
}
