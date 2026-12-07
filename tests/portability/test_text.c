/**
 * @file test_text.c
 * @brief Real glyph, metric, UTF-8 and bidi checks without windowing.
 */
#include "../../src/platform/tkui_text.h"
#include <tactik/core/tkui_grapheme.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief A violation counter; the test returns non-zero code on any error. */
static int failures;

/**
 * @brief Logs a violation of the tested requirement.
 * @param condition The condition to be tested; zero means error.
 * @param expression Borrowed description with zero; not NULL.
 * @param line The line number of the source file.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once, preserving its original description. */
#define CHECK(condition) check((condition) != 0, #condition, __LINE__)

/**
 * @brief Creates a framebuffer of the specified color with selection check.
 * @param width Positive string step in uint32_t.
 * @param height A positive number of rows.
 * @param color The numeric color is 0xFFRRGGBB.
 * @return Owning pixels for free or NULL on memory failure.
 */
static uint32_t *make_pixels(int width, int height, uint32_t color)
{
    size_t count = (size_t)width * height;
    uint32_t *pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    size_t index;
    CHECK(pixels != NULL);
    if (pixels)
    {
        for (index = 0; index < count; ++index)
        {
            pixels[index] = color;
        }
    }
    return pixels;
}

/**
 * @brief Compares the whole compact drawing with the high reference and checks the partial clip.
 * @param layout Borrowed non-empty layout; not NULL, font can already be destroyed.
 * @return Returns nothing; releases the prepared framebuffer at any output.
 */
static void test_pixels(const tkui_text_layout *layout)
{
    tkui_text_metrics metrics;
    uint32_t *full = NULL, *compact = NULL, *partial = NULL;
    const uint32_t background = 0xff102030u;
    tkui_text_rect clip;
    int margin = 20, full_width, full_height, stride, x, y, ink = 0;
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    CHECK(metrics.width > 0 && metrics.height > 0 && metrics.ink_height > 0);
    if (metrics.width <= 0 || metrics.height <= 0)
    {
        return;
    }
    full_width = metrics.width + margin * 2;
    full_height = metrics.height + margin * 2;
    stride = metrics.width + 5;
    full = make_pixels(full_width, full_height, background);
    compact = make_pixels(stride, metrics.height, background);
    partial = make_pixels(stride, metrics.height, background);
    if (!full || !compact || !partial)
    {
        goto cleanup;
    }
    CHECK(tkui_text_draw(layout,
                         full,
                         full_width,
                         full_height,
                         (size_t)full_width,
                         margin,
                         margin,
                         0xd45212u,
                         NULL) == TKUI_TEXT_OK);
    CHECK(tkui_text_draw(layout,
                         compact,
                         metrics.width,
                         metrics.height,
                         (size_t)stride,
                         0,
                         0,
                         0xd45212u,
                         NULL) == TKUI_TEXT_OK);
    for (y = 0; y < full_height; ++y)
    {
        for (x = 0; x < full_width; ++x)
        {
            uint32_t pixel = full[(size_t)y * full_width + x];
            if (x >= margin && x < margin + metrics.width && y >= margin &&
                y < margin + metrics.height)
            {
                CHECK(pixel == compact[(size_t)(y - margin) * stride + x - margin]);
                ink += pixel != background;
            }
            else
            {
                /* The high benchmark is not limited by metrics: this check detects truncated yields. */
                CHECK(pixel == background);
            }
        }
    }
    CHECK(ink > 0);
    clip.x = metrics.width / 3;
    clip.y = 1;
    clip.width = metrics.width / 2;
    clip.height = metrics.height - 2;
    CHECK(tkui_text_draw(layout,
                         partial,
                         metrics.width,
                         metrics.height,
                         (size_t)stride,
                         0,
                         0,
                         0xd45212u,
                         &clip) == TKUI_TEXT_OK);
    for (y = 0; y < metrics.height; ++y)
    {
        for (x = 0; x < stride; ++x)
        {
            uint32_t expected =
                x >= clip.x && x < clip.x + clip.width && y >= clip.y && y < clip.y + clip.height
                    ? compact[(size_t)y * stride + x]
                    : background;
            CHECK(partial[(size_t)y * stride + x] == expected);
        }
    }
    clip.x = INT_MAX;
    clip.y = INT_MIN;
    clip.width = INT_MAX;
    clip.height = INT_MAX;
    CHECK(tkui_text_draw(layout,
                         partial,
                         metrics.width,
                         metrics.height,
                         (size_t)stride,
                         INT_MIN,
                         INT_MAX,
                         0xffffffu,
                         &clip) == TKUI_TEXT_OK);
    CHECK(
        tkui_text_draw(layout, partial, metrics.width, metrics.height, 1, 0, 0, 0xffffffu, NULL) ==
        TKUI_TEXT_ARGUMENT);
cleanup:
    free(full);
    free(compact);
    free(partial);
}

/**
 * @brief Checks the combination of the main symbol and the combining mark as an indivisible shaped cluster.
 * @param font Borrowed font; not NULL.
 * @return Returns nothing; all layouts are released.
 */
static void test_combining(tkui_text_font *font)
{
    tkui_text_layout *layout = NULL;
    size_t offset = 99;
    int start = 0, end = 0, unchanged = 123;
    CHECK(tkui_text_layout_create(font, "e\xcc\x81x", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (!layout)
    {
        return;
    }
    CHECK(tkui_text_caret_x(layout, 0, &start) == TKUI_TEXT_OK);
    CHECK(tkui_text_caret_x(layout, 3, &end) == TKUI_TEXT_OK && end > start);
    CHECK(tkui_text_caret_x(layout, 1, &unchanged) == TKUI_TEXT_ARGUMENT && unchanged == 123);
    CHECK(tkui_text_caret_x(layout, 2, &unchanged) == TKUI_TEXT_ARGUMENT && unchanged == 123);
    CHECK(tkui_text_hit_test(layout, start, &offset) == TKUI_TEXT_OK && offset == 0);
    CHECK(tkui_text_hit_test(layout, end, &offset) == TKUI_TEXT_OK && offset == 3);
    test_pixels(layout);
    tkui_text_layout_destroy(layout);
}

/**
 * @brief Checks the direction of pure RTL and the allowed byte limits of mixed text.
 * @param font Borrowed font from Hebrew and Arabic; not NULL.
 * @return Returns nothing; checks real shaped strings without snapshots of the specific font.
 */
static void test_bidi(tkui_text_font *font)
{
    const char *samples[] = {
        "\xd7\x90\xd7\x91\xd7\x92",
        "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85",
        "abc (\xd7\x90\xd7\x91\xd7\x92) 123 \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 xyz"
    };
    size_t sample;
    for (sample = 0; sample < sizeof(samples) / sizeof(samples[0]); ++sample)
    {
        tkui_text_layout *layout = NULL;
        tkui_text_metrics metrics;
        size_t length = strlen(samples[sample]), offset;
        int first, last, x;
        CHECK(tkui_text_layout_create(font, samples[sample], TKUI_TEXT_AUTO, &layout) ==
              TKUI_TEXT_OK);
        if (!layout)
        {
            continue;
        }
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
        CHECK(metrics.missing_glyphs == 0);
        if (sample < 2)
        {
            CHECK(tkui_text_caret_x(layout, 0, &first) == TKUI_TEXT_OK);
            CHECK(tkui_text_caret_x(layout, length, &last) == TKUI_TEXT_OK);
            CHECK(first > last);
            CHECK(tkui_text_hit_test(layout, -100, &offset) == TKUI_TEXT_OK && offset == length);
            CHECK(tkui_text_hit_test(layout, metrics.width + 100, &offset) == TKUI_TEXT_OK &&
                  offset == 0);
        }
        for (x = -1; x <= metrics.width + 1; ++x)
        {
            CHECK(tkui_text_hit_test(layout, x, &offset) == TKUI_TEXT_OK);
            CHECK(offset <= length);
            CHECK(offset == length || ((unsigned char)samples[sample][offset] & 0xc0u) != 0x80u);
        }
        test_pixels(layout);
        tkui_text_layout_destroy(layout);
    }
}

/**
 * @brief Checks for invalid UTF-8, unsupported separators, blankness, and lack of fallback.
 * @param font Borrowed current font; not NULL.
 * @return Returns nothing; extra rows and layouts are released.
 */
static void test_contract(tkui_text_font *font)
{
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    char *large = (char *)malloc(65538);
    size_t offset = 99;
    CHECK(tkui_text_layout_create(font, "\xc0\xaf", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_ARGUMENT);
    CHECK(!layout);
    CHECK(tkui_text_layout_create(font, "\xed\xa0\x80", TKUI_TEXT_AUTO, &layout) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(!layout);
    CHECK(tkui_text_layout_create(font, "a\nb", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_layout_create(font, "a\tb", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_layout_create(font, "", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (layout)
    {
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
        CHECK(metrics.width == 0 && metrics.height > 0 && metrics.glyph_count == 0);
        CHECK(tkui_text_hit_test(layout, 100, &offset) == TKUI_TEXT_OK && offset == 0);
        tkui_text_layout_destroy(layout);
    }
    /* U+10FFFF has no glyph in the test font: the absence of a fallback is explicitly stated. */
    CHECK(tkui_text_layout_create(font,
                                  "A\xf4\x8f\xbf\xbf"
                                  "B",
                                  TKUI_TEXT_AUTO,
                                  &layout) == TKUI_TEXT_OK);
    if (layout)
    {
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
        CHECK(metrics.missing_glyphs == 1);
        tkui_text_layout_destroy(layout);
    }
    CHECK(large != NULL);
    if (large)
    {
        memset(large, 'a', 65537);
        large[65537] = 0;
        CHECK(tkui_text_layout_create(font, large, TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_LIMIT);
        CHECK(!layout);
        free(large);
    }
}

/**
 * @brief Compares the overall surface with the reference, checking alpha, clip and row pitch.
 * @param layout Borrowed layout with valid bitmaps; not NULL.
 * @return Returns nothing; failures are added to failures.
 */
static void test_surface(const tkui_text_layout *layout)
{
    uint32_t reference[128 * 64], actual[128 * 64];
    tkui_raster_surface surface = { actual, 120, 64, 128, { 3, 2, 117, 62 }, 0 };
    const tkui_text_rect clip = { 3, 2, 114, 60 };
    size_t index;
    int mode;
    for (mode = 0; mode < 2; ++mode)
    {
        surface.alpha = mode ? 0xff000000u : 0;
        for (index = 0; index < 128 * 64; ++index)
        {
            reference[index] = 0xff102030u;
            actual[index] = surface.alpha | 0x00102030u;
        }
        CHECK(tkui_text_draw(layout, reference, 120, 64, 128, -2, 1, 0xd45212u, &clip) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_draw_surface(layout, &surface, -2, 1, 0xd45212u) == TKUI_TEXT_OK);
        for (index = 0; index < 128 * 64; ++index)
        {
            CHECK((actual[index] & 0x00ffffffu) == (reference[index] & 0x00ffffffu));
            CHECK((actual[index] & 0xff000000u) == surface.alpha);
        }
    }
    surface.alpha = 1;
    CHECK(tkui_text_draw_surface(layout, &surface, 0, 0, 0) == TKUI_TEXT_ARGUMENT);
    surface.alpha = 0xff000000u;
    surface.clip.left = INT_MAX;
    CHECK(tkui_text_draw_surface(layout, &surface, INT_MIN, INT_MAX, 0) == TKUI_TEXT_OK);
    for (index = 0; index < 128 * 64; ++index)
    {
        CHECK(actual[index] == reference[index]);
    }
}

/**
 * @brief Compares compact placement with high benchmark for three alignments.
 * @param layout Borrowing string with top and bottom output; not NULL.
 * @return Returns nothing; the temporary buffers are cleared on any exit.
 */
static void test_placement(const tkui_text_layout *layout)
{
    tkui_text_metrics metrics;
    uint32_t *reference, *compact;
    tkui_text_placement placement;
    tkui_raster_surface surface;
    tkui_core_rect bounds;
    int width, height, full_width, full_height, alignment, x, y;
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    width = metrics.width + 12;
    height = metrics.height + 2;
    full_width = metrics.width + 40;
    full_height = metrics.height + 40;
    reference = make_pixels(full_width, full_height, 0xff102030u);
    compact = make_pixels(width, height, 0xff102030u);
    if (!reference || !compact)
    {
        free(reference);
        free(compact);
        return;
    }
    CHECK(tkui_text_draw(layout,
                         reference,
                         full_width,
                         full_height,
                         (size_t)full_width,
                         20,
                         20,
                         0xd45212u,
                         NULL) == TKUI_TEXT_OK);
    surface.pixels = compact;
    surface.width = width;
    surface.height = height;
    surface.stride_pixels = (size_t)width;
    surface.alpha = 0xff000000u;
    bounds.left = bounds.top = 0;
    bounds.right = width;
    bounds.bottom = height;
    surface.clip = bounds;
    for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
    {
        CHECK(tkui_raster_fill(&surface, 0x102030u));
        CHECK(tkui_text_place_line(
                  layout, &bounds, 3, 100, (tkui_text_alignment)alignment, &placement) ==
              TKUI_TEXT_OK);
        CHECK(placement.y == 1 && placement.clip.top == 1);
        CHECK(placement.x == (alignment == TKUI_TEXT_ALIGN_LEFT
                                  ? 3
                                  : (alignment == TKUI_TEXT_ALIGN_CENTER ? 6 : 9)));
        CHECK(tkui_text_draw_placed(layout, &surface, &placement, 0xd45212u) == TKUI_TEXT_OK);
        for (y = 0; y < height; ++y)
        {
            for (x = 0; x < width; ++x)
            {
                /* High drawing is not limited by bounds: detects cropped yields. */
                int reference_x = x - placement.x + 20;
                int reference_y = y - placement.y + 20;
                CHECK(compact[(size_t)y * width + x] ==
                      reference[(size_t)reference_y * full_width + reference_x]);
            }
        }
    }
    placement.x = 123;
    CHECK(tkui_text_place_line(layout, &bounds, -1, 0, TKUI_TEXT_ALIGN_LEFT, &placement) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(placement.x == 123);
    bounds.left = bounds.right = INT_MIN;
    bounds.top = bounds.bottom = INT_MIN;
    CHECK(tkui_text_place_line(layout, &bounds, 0, 0, TKUI_TEXT_ALIGN_RIGHT, &placement) ==
          TKUI_TEXT_LIMIT);
    CHECK(placement.x == 123);
    free(reference);
    free(compact);
}

/**
 * @brief Checks the two sides of the bidi-boundary and visual movement against real metrics.
 * @param font Borrowed active font with Hebrew support; not NULL.
 * @return Returns nothing; the additional layout is released.
 */
static void test_affinity(tkui_text_font *font)
{
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    tkui_text_caret upstream = { 4, TKUI_TEXT_UPSTREAM };
    tkui_text_caret downstream = { 4, TKUI_TEXT_DOWNSTREAM };
    tkui_text_caret position, next;
    int first, second, x, previous, direction, steps;
    CHECK(tkui_text_layout_create(
              font, "abc \xd7\x90\xd7\x91\xd7\x92 def", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (!layout)
    {
        return;
    }
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    CHECK(tkui_text_caret_geometry(layout, &upstream, &first) == TKUI_TEXT_OK);
    CHECK(tkui_text_caret_geometry(layout, &downstream, &second) == TKUI_TEXT_OK);
    CHECK(first < second);
    for (x = -1; x <= metrics.width + 1; ++x)
    {
        size_t legacy;
        CHECK(tkui_text_hit_caret(layout, x, &position) == TKUI_TEXT_OK);
        CHECK(tkui_text_hit_test(layout, x, &legacy) == TKUI_TEXT_OK);
        CHECK(position.byte_offset == legacy);
        CHECK(tkui_text_caret_geometry(layout, &position, &first) == TKUI_TEXT_OK);
    }
    for (direction = -1; direction <= 1; direction += 2)
    {
        CHECK(tkui_text_hit_caret(layout, direction > 0 ? INT_MIN : INT_MAX, &position) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_caret_geometry(layout, &position, &previous) == TKUI_TEXT_OK);
        for (steps = 0; steps < 100; ++steps)
        {
            CHECK(tkui_text_move_caret(layout, &position, direction, &next) == TKUI_TEXT_OK);
            CHECK(tkui_text_caret_geometry(layout, &next, &first) == TKUI_TEXT_OK);
            if (first == previous)
            {
                CHECK(next.byte_offset == position.byte_offset &&
                      next.affinity == position.affinity);
                break;
            }
            CHECK((first - previous) * direction > 0);
            previous = first;
            position = next;
        }
        CHECK(steps < 100);
    }
    position.byte_offset = 5; /* The internal Hebrew byte is not a boundary. */
    position.affinity = TKUI_TEXT_UPSTREAM;
    first = 123;
    CHECK(tkui_text_caret_geometry(layout, &position, &first) == TKUI_TEXT_ARGUMENT);
    CHECK(first == 123);
    CHECK(tkui_text_move_caret(layout, &upstream, 0, &position) == TKUI_TEXT_ARGUMENT);
    tkui_text_layout_destroy(layout);
}

/**
 * @brief Compares the available geometry with the full Unicode graph map, including ligatures.
 * @param font Borrowed current font; not NULL, no fallback required.
 * @return Returns nothing; all temporary layouts are released.
 */
static void test_grapheme_geometry(tkui_text_font *font)
{
    const char *samples[] = { "office",
                              "e\xcc\x81",
                              "",
                              "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80",
                              "\xf0\x9f\x87\xba\xf0\x9f\x87\xb8",
                              "abc \xd7\x90\xd7\x91\xd7\x92 def",
                              "\xe0\xa4\x95\xe0\xa5\x8d\xe0\xa4\x95",
                              "\xd8\x80\x41",
                              "\xe2\x80\x8d",
                              "\xe2\x80\xab" };
    size_t sample;
    for (sample = 0; sample < sizeof(samples) / sizeof(samples[0]); ++sample)
    {
        tkui_text_layout *layout = NULL;
        tkui_text_metrics metrics;
        size_t map[128], length = strlen(samples[sample]);
        size_t count = tkui_grapheme_boundaries(samples[sample], length, map, 128), offset;
        int x, previous = INT_MIN;
        CHECK(count && count <= 128);
        CHECK(tkui_text_layout_create(font, samples[sample], TKUI_TEXT_AUTO, &layout) ==
              TKUI_TEXT_OK);
        if (!layout)
        {
            continue;
        }
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
        for (offset = 0; offset <= length; ++offset)
        {
            tkui_text_caret caret = { offset, TKUI_TEXT_DOWNSTREAM };
            size_t index;
            int found = 0, position = 123;
            for (index = 0; index < count; ++index)
            {
                found |= map[index] == offset;
            }
            CHECK(tkui_text_grapheme_geometry(layout, &caret, &position) ==
                  (found ? TKUI_TEXT_OK : TKUI_TEXT_ARGUMENT));
            if (!found)
            {
                CHECK(position == 123);
            }
            if (found && sample == 0)
            {
                CHECK(position > previous);
                previous = position;
            }
            caret.affinity = TKUI_TEXT_UPSTREAM;
            CHECK(tkui_text_grapheme_geometry(layout, &caret, &position) ==
                  (found ? TKUI_TEXT_OK : TKUI_TEXT_ARGUMENT));
        }
        for (x = -1; x <= metrics.width + 1; ++x)
        {
            tkui_text_caret caret, moved;
            size_t index;
            int found = 0;
            CHECK(tkui_text_hit_grapheme(layout, x, &caret) == TKUI_TEXT_OK);
            for (index = 0; index < count; ++index)
            {
                found |= map[index] == caret.byte_offset;
            }
            CHECK(found);
            CHECK(tkui_text_move_grapheme(layout, &caret, 1, &moved) == TKUI_TEXT_OK);
            CHECK(tkui_text_grapheme_geometry(layout, &moved, &previous) == TKUI_TEXT_OK);
        }
        tkui_text_layout_destroy(layout);
    }
}

/**
 * @brief Checks for separate bidi-regions, ligature, and atomicity of the short buffer.
 * @param font Borrowed font from Latin/Hebrew; not NULL.
 * @return Returns nothing; all additional layouts are released.
 */
static void test_selection_rectangles(tkui_text_font *font)
{
    tkui_text_layout *layout = NULL;
    tkui_text_rect rectangles[4], reversed[4], sentinel = { 123, 456, 789, 321 };
    tkui_text_metrics metrics;
    size_t count = 99, reverse_count;
    CHECK(tkui_text_layout_create(
              font, "abc \xd7\x90\xd7\x91\xd7\x92 def", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (!layout)
    {
        return;
    }
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    CHECK(tkui_text_selection_rects(layout, 2, 8, NULL, 0, &count) == TKUI_TEXT_OK);
    CHECK(count == 2);
    rectangles[0] = sentinel;
    CHECK(tkui_text_selection_rects(layout, 2, 8, rectangles, 1, &count) == TKUI_TEXT_OK);
    CHECK(count == 2 && memcmp(&rectangles[0], &sentinel, sizeof(sentinel)) == 0);
    CHECK(tkui_text_selection_rects(layout, 2, 8, rectangles, 4, &count) == TKUI_TEXT_OK);
    CHECK(tkui_text_selection_rects(layout, 8, 2, reversed, 4, &reverse_count) == TKUI_TEXT_OK);
    CHECK(count == reverse_count &&
          memcmp(rectangles, reversed, count * sizeof(rectangles[0])) == 0);
    CHECK(rectangles[0].x + rectangles[0].width < rectangles[1].x);
    CHECK(rectangles[0].y == 0 && rectangles[0].height == metrics.height);
    CHECK(rectangles[1].y == 0 && rectangles[1].height == metrics.height);
    count = 99;
    rectangles[0] = sentinel;
    CHECK(tkui_text_selection_rects(layout, 5, 8, rectangles, 4, &count) == TKUI_TEXT_ARGUMENT);
    CHECK(count == 99 && memcmp(&rectangles[0], &sentinel, sizeof(sentinel)) == 0);
    CHECK(tkui_text_selection_rects(layout, 4, 4, rectangles, 4, &count) == TKUI_TEXT_OK &&
          count == 0);
    CHECK(tkui_text_selection_rects(layout, 0, 14, rectangles, 4, &count) == TKUI_TEXT_OK &&
          count == 1);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    CHECK(tkui_text_layout_create(font, "office", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (layout)
    {
        tkui_text_caret first = { 2, TKUI_TEXT_DOWNSTREAM }, last = { 3, TKUI_TEXT_UPSTREAM };
        int left, right;
        CHECK(tkui_text_grapheme_geometry(layout, &first, &left) == TKUI_TEXT_OK);
        CHECK(tkui_text_grapheme_geometry(layout, &last, &right) == TKUI_TEXT_OK);
        CHECK(tkui_text_selection_rects(layout, 2, 3, rectangles, 4, &count) == TKUI_TEXT_OK);
        CHECK(count == 1 && rectangles[0].width > 0);
        CHECK(rectangles[0].x <= left && rectangles[0].x + rectangles[0].width >= right);
        CHECK(rectangles[0].width <= right - left + 2);
        tkui_text_layout_destroy(layout);
    }
}

/**
 * @brief Runs metric, independent lifetime, and total surface checks.
 * @param argc The number of CRT arguments; 1 or 2.
 * @param argv Arguments; argv[1] if available specifies the borrowed UTF-8 path to the font.
 * @return 0 for success, 1 for failure of any requirement.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    const int sizes[] = { 12, 21, 37 };
    size_t index;
    if (argc > 1)
    {
        path = argv[1];
    }
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index)
    {
        tkui_text_font *font = NULL;
        tkui_text_layout *snapshot = NULL;
        CHECK(tkui_text_font_open(path, sizes[index], &font) == TKUI_TEXT_OK);
        if (!font)
        {
            continue;
        }
        CHECK(tkui_text_layout_create(font,
                                      "\xc3\x81gj \xd0\x99\xd1\x80\xd1\x83 e\xcc\x81",
                                      TKUI_TEXT_AUTO,
                                      &snapshot) == TKUI_TEXT_OK);
        test_combining(font);
        test_bidi(font);
        test_affinity(font);
        test_grapheme_geometry(font);
        test_selection_rectangles(font);
        test_contract(font);
        tkui_text_font_destroy(font);
        if (snapshot)
        {
            test_pixels(snapshot);
            test_surface(snapshot);
            test_placement(snapshot);
            tkui_text_layout_destroy(snapshot);
        }
    }
    if (!failures)
    {
        puts("Portable text shaping, bounds, clipping and hit testing checks passed.");
    }
    return failures ? 1 : 0;
}
