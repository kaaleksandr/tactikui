/**
 * @file test_raster_marks.c
 * @brief Independent sampling of marks and contours, partial redrawing and geometry boundaries.
 */
#include "../../src/core/tkui_raster_marks.h"
#include "../../src/core/tkui_theme.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief The surface intentionally has padding lines and two external guard pixels. */
enum
{
    TEST_WIDTH = 39,
    TEST_HEIGHT = 33,
    TEST_STRIDE = 45,
    TEST_WORDS = TEST_STRIDE * TEST_HEIGHT + 2
};

/** @brief The number of violations found; all checks are performed before returning main. */
static int failures;

/** @brief Independent geometry of the reference segment in eighths of a pixel. */
typedef struct reference_segment
{
    int64_t ax, ay, dx, dy, squared, length;
} reference_segment;

/**
 * @brief Logging a violation without interrupting the remaining comparisons.
 * @param condition A non-zero value indicates a successful verification.
 * @param message Borrowed description with zero; not NULL.
 * @return Returns nothing; on error increases failures.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Fills the buffer with a heterogeneous background, including padding and guard words.
 * @param pixels A modifiable test array of TEST_WORDS elements; not NULL.
 * @param alpha The senior byte is 0 or FF000000.
 * @return Description of the framebuffer borrowing pixels until the end of the test.
 */
static tkui_raster_surface prepare(uint32_t *pixels, uint32_t alpha)
{
    tkui_raster_surface surface;
    int index;
    for (index = 0; index < TEST_WORDS; ++index)
    {
        pixels[index] = ((0x123456u + (uint32_t)index * 3581u) & 0xffffffu) | alpha;
    }
    surface.pixels = pixels + 1;
    surface.width = TEST_WIDTH;
    surface.height = TEST_HEIGHT;
    surface.stride_pixels = TEST_STRIDE;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = TEST_WIDTH;
    surface.clip.bottom = TEST_HEIGHT;
    surface.alpha = alpha;
    return surface;
}

/**
 * @brief Calculates the length of a reference segment by simple integer roots.
 * @param start Borrowing starting point of small test figure; not NULL.
 * @param end Borrowed endpoint; not NULL.
 * @return Prepared segment without using the functions of the common renderer.
 */
static reference_segment reference_prepare(const tkui_raster_point *start,
                                           const tkui_raster_point *end)
{
    reference_segment line;
    line.ax = (int64_t)start->x * 8;
    line.ay = (int64_t)start->y * 8;
    line.dx = ((int64_t)end->x - start->x) * 8;
    line.dy = ((int64_t)end->y - start->y) * 8;
    line.squared = line.dx * line.dx + line.dy * line.dy;
    line.length = 0;
    while ((line.length + 1) * (line.length + 1) <= line.squared)
    {
        ++line.length;
    }
    return line;
}

/**
 * @brief Checks one subthread without quick pass and solid fill optimizations.
 * @param line Borrowing reference segment; not NULL.
 * @param x The horizontal coordinate of the subpoint in eighths of a pixel.
 * @param y The vertical coordinate of the subpoint in eighths of a pixel.
 * @param radius The radius of the line in eighths of a pixel.
 * @return 1 inside the segment or round end, otherwise 0.
 */
static int reference_line(const reference_segment *line, int64_t x, int64_t y, int radius)
{
    int64_t dx = x - line->ax, dy = y - line->ay;
    int64_t projection = dx * line->dx + dy * line->dy;
    int64_t area;
    if (projection <= 0)
    {
        return dx * dx + dy * dy <= (int64_t)radius * radius;
    }
    if (projection >= line->squared)
    {
        dx -= line->dx;
        dy -= line->dy;
        return dx * dx + dy * dy <= (int64_t)radius * radius;
    }
    area = dx * line->dy - dy * line->dx;
    if (area < 0)
    {
        area = -area;
    }
    return area <= radius * line->length;
}

/**
 * @brief Checks the straight geometry of a rounded rectangle.
 * @param box Borrowing full boundaries; not NULL, empty inner shape allowed.
 * @param radius Limited non-negative radius in physical pixels.
 * @param x The horizontal coordinate of the subpoint in eighths of a pixel.
 * @param y The vertical coordinate of the subpoint in eighths of a pixel.
 * @return 1 inside the shape; 0 outside or for empty borders.
 */
static int reference_box(const tkui_core_rect *box, int radius, int64_t x, int64_t y)
{
    int64_t left = (int64_t)box->left * 8, right = (int64_t)box->right * 8;
    int64_t top = (int64_t)box->top * 8, bottom = (int64_t)box->bottom * 8;
    int64_t center_x, center_y, dx, dy;
    if (x < left || x >= right || y < top || y >= bottom)
    {
        return 0;
    }
    left += radius * 8;
    right -= radius * 8;
    top += radius * 8;
    bottom -= radius * 8;
    center_x = x < left ? left : x > right ? right : x;
    center_y = y < top ? top : y > bottom ? bottom : y;
    dx = x - center_x;
    dy = y - center_y;
    return dx * dx + dy * dy <= (int64_t)radius * radius * 64;
}

/**
 * @brief Blends the reference coverage without affecting pixels at zero coverage.
 * @param pixel Borrowed variable pixel; not NULL.
 * @param color RGB color.
 * @param coverage The number of covered subpoints from 0 to 16.
 * @param alpha The senior byte is 0 or FF000000.
 * @return Returns nothing; rounding is the same as the numeric RGB contract.
 */
static void reference_blend(uint32_t *pixel, uint32_t color, int coverage, uint32_t alpha)
{
    uint32_t result = alpha;
    int shift;
    if (!coverage)
    {
        return;
    }
    for (shift = 0; shift < 24; shift += 8)
    {
        unsigned old_channel = (*pixel >> shift) & 255u;
        unsigned new_channel = (color >> shift) & 255u;
        unsigned channel =
            (old_channel * (unsigned)(16 - coverage) + new_channel * (unsigned)coverage + 8) / 16;
        result |= channel << shift;
    }
    *pixel = result;
}

/**
 * @brief Forms a complete reference of two segments on all subpoints without shortcuts.
 * @param surface Prepared surface; not NULL.
 * @param bounds The component area before the clip; not NULL.
 * @param points Borrowing three vertices of a small test figure; not NULL.
 * @param thickness Positive thickness in physical pixels.
 * @return Returns nothing; color corresponds to the operation being checked.
 */
static void reference_stroke(tkui_raster_surface *surface,
                             const tkui_core_rect *bounds,
                             const tkui_raster_point points[3],
                             int thickness)
{
    reference_segment first = reference_prepare(&points[0], &points[1]);
    reference_segment second = reference_prepare(&points[1], &points[2]);
    int x, y, sx, sy;
    for (y = 0; y < surface->height; ++y)
    {
        for (x = 0; x < surface->width; ++x)
        {
            int covered = 0;
            if (x < surface->clip.left || x >= surface->clip.right || y < surface->clip.top ||
                y >= surface->clip.bottom || x < bounds->left || x >= bounds->right ||
                y < bounds->top || y >= bounds->bottom)
            {
                continue;
            }
            for (sy = 1; sy < 8; sy += 2)
            {
                for (sx = 1; sx < 8; sx += 2)
                {
                    int64_t px = (int64_t)x * 8 + sx, py = (int64_t)y * 8 + sy;
                    covered += reference_line(&first, px, py, thickness * 4) ||
                               reference_line(&second, px, py, thickness * 4);
                }
            }
            reference_blend(surface->pixels + (size_t)y * surface->stride_pixels + x,
                            0x91b437u,
                            covered,
                            surface->alpha);
        }
    }
}

/**
 * @brief Forms an independent standard of a ring or a solid rounded mark.
 * @param surface Prepared surface; not NULL.
 * @param bounds Full positive boundaries of the figure; not NULL.
 * @param thickness Outline thickness; 0 selects a solid shape.
 * @param radius Radius limited by dimensions.
 * @return Returns nothing; each pixel is checked by all 16 subpixels.
 */
static void reference_outline(tkui_raster_surface *surface,
                              const tkui_core_rect *bounds,
                              int thickness,
                              int radius)
{
    tkui_core_rect inner = *bounds;
    int64_t width = (int64_t)bounds->right - bounds->left;
    int64_t height = (int64_t)bounds->bottom - bounds->top;
    int64_t size = width < height ? width : height;
    int x, y, sx, sy, inner_radius;
    radius = radius < 0 ? 0 : radius > 32767 ? 32767 : radius;
    if (radius > size / 2)
    {
        radius = (int)(size / 2);
    }
    if (thickness > (size + 1) / 2)
    {
        thickness = (int)((size + 1) / 2);
    }
    if (thickness > 32767)
    {
        thickness = 32767;
    }
    if (!thickness || size <= thickness * 2)
    {
        inner.right = inner.left;
        inner.bottom = inner.top;
    }
    else
    {
        inner.left += thickness;
        inner.right -= thickness;
        inner.top += thickness;
        inner.bottom -= thickness;
    }
    inner_radius = radius > thickness ? radius - thickness : 0;
    for (y = 0; y < surface->height; ++y)
    {
        for (x = 0; x < surface->width; ++x)
        {
            int covered = 0;
            if (x < surface->clip.left || x >= surface->clip.right || y < surface->clip.top ||
                y >= surface->clip.bottom)
            {
                continue;
            }
            for (sy = 1; sy < 8; sy += 2)
            {
                for (sx = 1; sx < 8; sx += 2)
                {
                    int64_t px = (int64_t)x * 8 + sx, py = (int64_t)y * 8 + sy;
                    covered += reference_box(bounds, radius, px, py) -
                               reference_box(&inner, inner_radius, px, py);
                }
            }
            reference_blend(surface->pixels + (size_t)y * surface->stride_pixels + x,
                            0x91b437u,
                            covered,
                            surface->alpha);
        }
    }
}

/**
 * @brief Checks normal, degenerate and partially visible fractals without mixing at the junction.
 * @return Returns nothing; compares all memory and splits the frame into narrow strips.
 */
static void test_stroke(void)
{
    static const tkui_raster_point shapes[][3] = { { { 4, 12 }, { 15, 23 }, { 30, 5 } },
                                                   { { -4, 7 }, { 8, 19 }, { 20, 7 } },
                                                   { { 15, 12 }, { 15, 12 }, { 15, 12 } },
                                                   { { 31, 5 }, { 18, 17 }, { 7, 5 } },
                                                   { { 3, 4 }, { 18, 4 }, { 31, 4 } } };
    const tkui_core_rect bounds = { 1, 2, 37, 31 };
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS], tiled[TEST_WORDS];
    int pass, shape, thickness, tile;
    for (pass = 0; pass < 2; ++pass)
    {
        for (shape = 0; shape < (int)(sizeof(shapes) / sizeof(shapes[0])); ++shape)
        {
            for (thickness = 1; thickness <= 9; ++thickness)
            {
                tkui_raster_surface output = prepare(actual, pass ? 0xff000000u : 0);
                tkui_raster_surface sample = prepare(expected, output.alpha);
                tkui_raster_surface pieces = prepare(tiled, output.alpha);
                reference_stroke(&sample, &bounds, shapes[shape], thickness);
                require(tkui_raster_stroke(&output, &bounds, shapes[shape], thickness, 0x91b437u),
                        "stroke arguments accepted");
                require(!memcmp(actual, expected, sizeof(actual)), "stroke independent samples");
                for (tile = 0; tile < TEST_WIDTH; tile += 5)
                {
                    pieces.clip.left = tile;
                    pieces.clip.right = tile + 5;
                    require(
                        tkui_raster_stroke(&pieces, &bounds, shapes[shape], thickness, 0x91b437u),
                        "stroke tile accepted");
                }
                require(!memcmp(actual, tiled, sizeof(actual)), "stroke partial rendering");
            }
        }
    }
}

/**
 * @brief Checks the standard geometry of marks and outlines at different DPI sizes.
 * @return Returns nothing; checks thin/thick lines, alpha, padding and clip.
 */
static void test_marks(void)
{
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS], tiled[TEST_WORDS];
    int pass, size, kind, tile;
    for (pass = 0; pass < 2; ++pass)
    {
        for (size = 4; size <= 31; ++size)
        {
            for (kind = 0; kind < 3; ++kind)
            {
                tkui_raster_surface output = prepare(actual, pass ? 0xff000000u : 0);
                tkui_raster_surface sample = prepare(expected, output.alpha);
                tkui_raster_surface pieces = prepare(tiled, output.alpha);
                tkui_core_rect box = { -2, 1, size - 2, size + 1 };
                int thickness = size % 5 + 1;
                int radius = size / 3;
                if (kind == 0)
                {
                    tkui_raster_point points[3] = {
                        { box.left + (size * 22 + 50) / 100, box.top + (size * 51 + 50) / 100 },
                        { box.left + (size * 43 + 50) / 100, box.top + (size * 71 + 50) / 100 },
                        { box.left + (size * 79 + 50) / 100, box.top + (size * 29 + 50) / 100 }
                    };
                    int line = thickness > size / 4 ? size / 4 : thickness;
                    reference_stroke(&sample, &box, points, line);
                    require(tkui_raster_tick(&output, &box, thickness, 0x91b437u), "tick accepted");
                }
                else if (kind == 1)
                {
                    tkui_core_rect bar = box;
                    int line = thickness > size / 2 ? size / 2 : thickness;
                    bar.left += size / 4;
                    bar.right -= size / 4;
                    bar.top += (size - line) / 2;
                    bar.bottom = bar.top + line;
                    reference_outline(&sample, &bar, 0, line / 2);
                    require(tkui_raster_indeterminate(&output, &box, thickness, 0x91b437u),
                            "indeterminate accepted");
                }
                else
                {
                    reference_outline(&sample, &box, thickness, radius);
                    require(tkui_raster_outline(&output, &box, thickness, radius, 0x91b437u),
                            "outline accepted");
                }
                require(!memcmp(actual, expected, sizeof(actual)), "mark independent samples");
                for (tile = 0; tile < TEST_HEIGHT; tile += 4)
                {
                    pieces.clip.top = tile;
                    pieces.clip.bottom = tile + 4;
                    if (kind == 0)
                    {
                        tkui_raster_tick(&pieces, &box, thickness, 0x91b437u);
                    }
                    else if (kind == 1)
                    {
                        tkui_raster_indeterminate(&pieces, &box, thickness, 0x91b437u);
                    }
                    else
                    {
                        tkui_raster_outline(&pieces, &box, thickness, radius, 0x91b437u);
                    }
                }
                require(!memcmp(actual, tiled, sizeof(actual)), "mark partial rendering");
            }
        }
    }
}

/**
 * @brief Checks wide outline before clip and fill tight geometry.
 * @return Returns nothing; compares independent subpoints without Windows or SDL.
 */
static void test_outline_limits(void)
{
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS];
    const tkui_core_rect cases[] = {
        { -600, 4, 48000, 25 }, { 2, 3, 3, 30 }, { 4, 10, 32, 12 }, { 2, 2, 31, 29 }
    };
    int index;
    for (index = 0; index < (int)(sizeof(cases) / sizeof(cases[0])); ++index)
    {
        tkui_raster_surface output = prepare(actual, 0xff000000u);
        tkui_raster_surface sample = prepare(expected, output.alpha);
        int thickness = index == 3 ? 100 : 3;
        reference_outline(&sample, &cases[index], thickness, 8);
        require(tkui_raster_outline(&output, &cases[index], thickness, 8, 0x91b437u),
                "wide or tight outline accepted");
        require(!memcmp(actual, expected, sizeof(actual)), "wide or tight outline samples");
    }
}

/**
 * @brief Checks for atomic failure and absence of UB at extreme coordinates and steps.
 * @return Returns nothing; all rejected and invisible operations retain memory.
 */
static void test_invalid(void)
{
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS];
    tkui_raster_surface surface = prepare(actual, 0xff000000u);
    tkui_raster_surface invalid = surface;
    const tkui_core_rect bounds = { 0, 0, TEST_WIDTH, TEST_HEIGHT };
    const tkui_core_rect reversed = { 8, 4, 7, 20 };
    const tkui_core_rect huge = { INT_MIN, INT_MIN, INT_MAX, INT_MAX };
    const tkui_core_rect tiny = { 5, 5, 8, 8 };
    const tkui_core_rect distant = { INT_MAX - 20, INT_MAX - 20, INT_MAX, INT_MAX };
    const tkui_raster_point points[3] = { { 2, 7 }, { 8, 15 }, { 24, 2 } };
    const tkui_raster_point excessive[3] = { { INT_MIN, 0 }, { 0, 0 }, { INT_MAX, 0 } };
    const tkui_raster_point far[3] = { { INT_MAX - 10, INT_MAX - 10 },
                                       { INT_MAX - 8, INT_MAX - 5 },
                                       { INT_MAX, INT_MAX } };
    memcpy(expected, actual, sizeof(actual));
    require(!tkui_raster_stroke(NULL, &bounds, points, 2, 0), "null surface refused");
    require(!tkui_raster_stroke(&surface, NULL, points, 2, 0), "null bounds refused");
    require(!tkui_raster_stroke(&surface, &bounds, NULL, 2, 0), "null points refused");
    require(!tkui_raster_stroke(&surface, &bounds, points, 0, 0), "zero stroke refused");
    require(!tkui_raster_stroke(&surface, &bounds, points, INT_MAX, 0), "huge stroke refused");
    require(!tkui_raster_stroke(&surface, &bounds, excessive, 2, 0), "huge span refused");
    require(!tkui_raster_outline(&surface, &reversed, 2, 2, 0), "reversed outline refused");
    require(!tkui_raster_tick(&surface, &huge, 2, 0), "huge tick refused");
    require(!tkui_raster_indeterminate(&surface, &huge, 2, 0), "huge marker refused");
    invalid.stride_pixels = SIZE_MAX;
    require(!tkui_raster_outline(&invalid, &bounds, 2, 2, 0), "huge stride refused");
    invalid = surface;
    invalid.alpha = 0x80000000u;
    require(!tkui_raster_tick(&invalid, &bounds, 2, 0), "invalid alpha refused");
    require(tkui_raster_stroke(&surface, &bounds, far, 2, 0), "distant stroke skipped safely");
    require(tkui_raster_tick(&surface, &distant, 2, 0), "distant tick skipped safely");
    require(tkui_raster_indeterminate(&surface, &distant, 2, 0), "distant marker skipped safely");
    require(tkui_raster_outline(&surface, &huge, INT_MAX, INT_MAX, 0),
            "huge outline interior preserved");
    require(tkui_raster_tick(&surface, &tiny, INT_MIN, 0), "tiny tick skipped");
    require(tkui_raster_indeterminate(&surface, &tiny, INT_MIN, 0), "tiny marker skipped");
    surface.clip = reversed;
    require(tkui_raster_stroke(&surface, &bounds, points, 2, 0), "empty stroke clip skipped");
    require(tkui_raster_outline(&surface, &bounds, 2, 2, 0), "empty outline clip skipped");
    require(!memcmp(actual, expected, sizeof(actual)), "invalid or invisible operations atomic");
}

/**
 * @brief Checks the common TreeView/Menu arrow, base rounding, and atomic outputs.
 * @return Returns nothing; the geometry is not dependent on the dirty clip or window system.
 */
static void test_chevron_geometry(void)
{
    tkui_core_rect slot = { 10, 20, 31, 45 }, box, saved;
    tkui_core_rect tiny = { 0, 0, 3, 20 }, reversed = { 20, 0, 0, 20 };
    tkui_core_rect extremes = { INT_MIN, INT_MIN, INT_MAX, INT_MAX };
    tkui_raster_point points[3], previous[3];
    require(tkui_raster_chevron_geometry(&slot, 10, 1, &box, points), "expanded chevron geometry");
    require(box.left == 15 && box.top == 27 && box.right == 25 && box.bottom == 37,
            "chevron centers in the full uneven slot");
    require(points[0].x == 16 && points[0].y == 30 && points[1].x == 20 && points[1].y == 34 &&
                points[2].x == 24 && points[2].y == 30,
            "expanded chevron preserves native integer fractions");
    require(tkui_raster_chevron_geometry(&slot, 10, 0, &box, points), "collapsed chevron geometry");
    require(points[0].x == 18 && points[0].y == 28 && points[1].x == 22 && points[1].y == 32 &&
                points[2].x == 18 && points[2].y == 36,
            "collapsed chevron preserves native integer fractions");
    saved = box;
    memcpy(previous, points, sizeof(points));
    require(!tkui_raster_chevron_geometry(NULL, 10, 0, &box, points), "null slot refused");
    require(!tkui_raster_chevron_geometry(&slot, 10, 0, NULL, points), "null output box refused");
    require(!tkui_raster_chevron_geometry(&slot, 10, 0, &box, NULL), "null output points refused");
    require(!tkui_raster_chevron_geometry(&reversed, 10, 0, &box, points), "reversed slot refused");
    require(!tkui_raster_chevron_geometry(&slot, -1, 0, &box, points), "negative size refused");
    require(!tkui_raster_chevron_geometry(&slot, 32768, 0, &box, points), "excessive size refused");
    require(!tkui_raster_chevron_geometry(&slot, 0, 0, &box, points), "zero size skipped");
    require(!tkui_raster_chevron_geometry(&tiny, 10, 0, &box, points), "tiny slot skipped");
    require(!memcmp(&saved, &box, sizeof(box)) && !memcmp(previous, points, sizeof(points)),
            "invalid and tiny geometry preserve both outputs");
    require(tkui_raster_chevron_geometry(&extremes, 10, 1, &box, points),
            "full signed coordinate range centers without overflow");
    require(box.left == -6 && box.top == -6 && box.right == 4 && box.bottom == 4,
            "full range chevron has original left-biased centering");
    slot.left = INT_MAX - 4;
    slot.right = INT_MAX;
    slot.top = INT_MIN;
    slot.bottom = INT_MIN + 4;
    require(tkui_raster_chevron_geometry(&slot, 10, 0, &slot, points),
            "four pixel corner geometry supports aliased bounds");
    require(slot.left == INT_MAX - 4 && slot.right == INT_MAX && slot.top == INT_MIN &&
                slot.bottom == INT_MIN + 4 && points[1].x == INT_MAX - 1,
            "geometry stays inside the limiting slot");
}

/**
 * @brief Checks for the same plus/close vertices and extreme coordinates without overflow.
 * @return Returns nothing; incorrect dimensions save outputs.
 */
static void test_cross_geometry(void)
{
    tkui_core_rect slot = { 2, 4, 30, 24 };
    tkui_core_rect arrow;
    tkui_raster_point navigation[3];
    tkui_raster_point points[2][3], saved[2][3];
    int size = -1;
    require(tkui_raster_frame_inset(-1) == 1 && tkui_raster_frame_inset(0) == 1 &&
                tkui_raster_frame_inset(1) == 1 && tkui_raster_frame_inset(10) == 4 &&
                tkui_raster_frame_inset(INT_MAX) > 1 && tkui_raster_frame_inset(INT_MAX) < INT_MAX,
            "rounded frame inset preserves geometry and supports large radii");
    require(tkui_raster_cross_geometry(&slot, 10, 0, &size, points), "plus geometry succeeds");
    require(size == 10 && points[0][0].x == 11 && points[0][0].y == 14 && points[0][1].x == 21 &&
                points[0][1].y == 14 && points[1][0].x == 16 && points[1][0].y == 9 &&
                points[1][1].x == 16 && points[1][1].y == 19,
            "plus uses the original centered two strokes");
    require(tkui_raster_cross_geometry(&slot, 10, 1, &size, points), "close geometry succeeds");
    require(points[0][0].x == 11 && points[0][0].y == 9 && points[0][1].x == 21 &&
                points[0][1].y == 19 && points[1][0].x == 21 && points[1][0].y == 9 &&
                points[1][1].x == 11 && points[1][1].y == 19,
            "close uses the original crossing diagonals");
    require(!memcmp(&points[0][1], &points[0][2], sizeof(points[0][1])) &&
                !memcmp(&points[1][1], &points[1][2], sizeof(points[1][1])),
            "stroke endings repeat the second vertex");
    memcpy(saved, points, sizeof(saved));
    require(!tkui_raster_cross_geometry(&slot, 3, 1, &size, points) && size == 10 &&
                !memcmp(saved, points, sizeof(saved)),
            "too small symbol preserves all outputs");
    require(tkui_raster_navigation_geometry(&slot, 10, 1, &arrow, navigation) && arrow.left == 11 &&
                arrow.top == 9 && arrow.right == 21 && arrow.bottom == 19 &&
                navigation[0].x == 14 && navigation[1].x == 17 && navigation[0].y == 10 &&
                navigation[1].y == 14 && navigation[2].y == 18,
            "navigation arrow preserves Calendar rounding separately from tree chevrons");
    require(tkui_raster_navigation_geometry(&slot, 10, -1, &arrow, navigation) &&
                navigation[0].x == 17 && navigation[1].x == 14,
            "previous navigation points left with the same rounding");
    slot.left = slot.top = INT_MIN;
    slot.right = slot.bottom = INT_MAX;
    require(tkui_raster_cross_geometry(&slot, 8, 1, &size, points) && size == 8 &&
                points[0][0].x == -5 && points[0][0].y == -5 && points[0][1].x == 3 &&
                points[0][1].y == 3,
            "full int32 slot centers without overflow");
}

/**
 * @brief Checks focus feathering, contrast, and partial repaints on the CPU framebuffer.
 * @return No return value; failures are recorded by require().
 */
static void test_focus_glow(void)
{
    uint32_t full_pixels[32 * 24], split_pixels[32 * 24];
    tkui_raster_surface full = { full_pixels, 32, 24, 32, { 0, 0, 32, 24 }, 0xff000000u };
    tkui_raster_surface split = full;
    tkui_core_rect bounds = { 2, 2, 30, 22 };
    tkui_theme theme;
    int preset, dark;

    split.pixels = split_pixels;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark <= 1; ++dark)
        {
            double outer, peak, inner;
            require(tkui_theme_resolve_preset(&theme,
                                              (tkui_theme_preset)preset,
                                              dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                              0) == TKUI_OK,
                    "focus test resolves each light and dark preset");
            require(tkui_raster_fill(&full, theme.surface) &&
                        tkui_raster_focus(&full, &bounds, 7, 1, &theme, theme.surface, 0),
                    "focus glow draws on the preset surface");
            outer = tkui_color_contrast(full_pixels[2 * 32 + 16], theme.surface);
            peak = tkui_color_contrast(full_pixels[3 * 32 + 16], theme.surface);
            inner = tkui_color_contrast(full_pixels[6 * 32 + 16], theme.surface);
            require(peak >= 3.0 && peak > outer && outer > inner && inner > 1.0,
                    "peak focus is visible and feathers toward both sides");
            require(full_pixels[7 * 32 + 16] == (theme.surface | full.alpha) &&
                        full_pixels[2 * 32 + 2] == (theme.surface | full.alpha),
                    "focus leaves the center and outside of the rounded corner clear");
        }
    }

    theme.focus = 0x777777u;
    for (int half = 0; half < 2; ++half)
    {
        split.clip.left = half * 16;
        split.clip.right = split.clip.left + 16;
        require(tkui_raster_fill(&split, theme.focus) &&
                    tkui_raster_focus(&split, &bounds, 8, 1.5f, &theme, theme.focus, 0),
                "focus glow draws for a custom background at scaled DPI");
    }
    require(tkui_raster_fill(&full, theme.focus) &&
                tkui_raster_focus(&full, &bounds, 8, 1.5f, &theme, theme.focus, 0) &&
                !memcmp(full_pixels, split_pixels, sizeof(full_pixels)),
            "focus glow is independent of the dirty clip");

    theme.focus = 0xffff00u;
    require(tkui_raster_fill(&full, 0) && tkui_raster_focus(&full, &bounds, 7, 1, &theme, 0, 1),
            "high contrast focus draws with the system palette");
    require(full_pixels[2 * 32 + 16] == (theme.focus | full.alpha) &&
                full_pixels[3 * 32 + 16] == (theme.focus | full.alpha) &&
                full_pixels[4 * 32 + 16] == full.alpha,
            "high contrast focus keeps a solid edge with full system color");
}

/**
 * @brief Launches portable checks of marks, focus glows, and cut-off areas.
 * @return 0 on success, otherwise 1.
 */
int main(void)
{
    test_stroke();
    test_marks();
    test_outline_limits();
    test_focus_glow();
    test_invalid();
    test_chevron_geometry();
    test_cross_geometry();
    if (!failures)
    {
        puts("Portable marks, strokes, focus outlines and partial rendering passed.");
    }
    return failures ? 1 : 0;
}
