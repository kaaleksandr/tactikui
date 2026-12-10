/**
 * @file test_raster_core.c
 * @brief Tests the overall rasterization with independent sampling, clipping, and guard pixels.
 */
#include "../../src/core/tkui_raster.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

enum
{
    TEST_WIDTH = 37,
    TEST_HEIGHT = 31,
    TEST_STRIDE = 43,
    TEST_WORDS = TEST_STRIDE * TEST_HEIGHT + 2
};

static int failures;

/**
 * @brief Logs the error while maintaining the remaining independent checks.
 * @param condition Nonzero on success.
 * @param message Borrowed check description with zero; not NULL.
 * @return Returns nothing; failures increases when an error occurs.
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
 * @brief Prepares the surface with line padding and guard pixels around the edges.
 * @param pixels The TEST_WORDS array of elements belonging to the test; not NULL.
 * @param alpha The senior byte is 0 or 0xff000000.
 * @return Borrowing array description; all pixels get a heterogeneous background.
 */
static tkui_raster_surface prepare(uint32_t *pixels, uint32_t alpha)
{
    tkui_raster_surface surface;
    int i;

    for (i = 0; i < TEST_WORDS; ++i)
    {
        pixels[i] = (0x123456u + (uint32_t)i * 3571u) | alpha;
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
 * @brief Checks one sub-thread of straight-distance rounding without renderer optimizations.
 * @param shape Complete figure until cutoff; not NULL.
 * @param radius A limited non-negative radius in pixels.
 * @param x The horizontal underscore in eighths of a pixel.
 * @param y Vertical dot in eighths of a pixel.
 * @return 1 inside the figure, otherwise 0.
 */
static int box_sample(const tkui_core_rect *shape, int radius, int64_t x, int64_t y)
{
    int64_t left = (int64_t)shape->left * 8;
    int64_t right = (int64_t)shape->right * 8;
    int64_t top = (int64_t)shape->top * 8;
    int64_t bottom = (int64_t)shape->bottom * 8;
    int64_t r = (int64_t)radius * 8;
    int64_t dx = 0, dy = 0;

    if (x < left || x >= right || y < top || y >= bottom)
    {
        return 0;
    }
    if (x < left + r)
    {
        dx = x - left - r;
    }
    else if (x > right - r)
    {
        dx = x - right + r;
    }
    if (y < top + r)
    {
        dy = y - top - r;
    }
    else if (y > bottom - r)
    {
        dy = y - bottom + r;
    }
    return dx * dx + dy * dy <= r * r;
}

/**
 * @brief Checks one subthread of the circle without searching for continuous strings.
 * @param shape A complete rectangle with a circle center; not NULL.
 * @param inset Offset 0 or 1 physical pixel for outer/inner circle.
 * @param x The horizontal underscore in eighths of a pixel.
 * @param y Vertical dot in eighths of a pixel.
 * @return 1 inside a non-empty circle, otherwise 0.
 */
static int circle_sample(const tkui_core_rect *shape, int inset, int64_t x, int64_t y)
{
    int width = shape->right - shape->left;
    int height = shape->bottom - shape->top;
    int64_t radius = (width < height ? width : height) * 4 - inset * 8;
    int64_t dx = x - ((int64_t)shape->left + shape->right) * 4;
    int64_t dy = y - ((int64_t)shape->top + shape->bottom) * 4;
    return radius > 0 && dx * dx + dy * dy <= radius * radius;
}

/**
 * @brief Draws an independent reference on all 16 sub-points of each resolution pixel.
 * @param surface Borrowed prepared surface; not NULL.
 * @param shape Full figure before cut-off; not NULL, small test size.
 * @param circle A non-zero value selects a circle, zero a rounded rectangle.
 * @param radius The requested radius of the rectangle; ignored for a circle.
 * @param monochrome A non-zero value sets the same color for the border and fill.
 * @return Returns nothing; compares the entire array, including alpha and padding.
 */
static void reference(tkui_raster_surface *surface,
                      const tkui_core_rect *shape,
                      int circle,
                      int radius,
                      int monochrome)
{
    const uint32_t fill = 0x91b437u, border = monochrome ? fill : 0x794ae2u;
    tkui_core_rect inner = *shape;
    int width = shape->right - shape->left, height = shape->bottom - shape->top;
    int maximum = (width < height ? width : height) / 2;
    int x, y;

    radius = radius < 0 ? 0 : radius > maximum ? maximum : radius;
    inner.left += width > 1;
    inner.right -= width > 1;
    inner.top += height > 1;
    inner.bottom -= height > 1;
    for (y = 0; y < surface->height; ++y)
    {
        for (x = 0; x < surface->width; ++x)
        {
            int sx, sy, outer = 0, inside = 0, shift;
            uint32_t *pixel = surface->pixels + (size_t)y * surface->stride_pixels + x;
            uint32_t result = surface->alpha;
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
                    outer += circle ? circle_sample(shape, 0, px, py)
                                    : box_sample(shape, radius, px, py);
                    inside += circle ? circle_sample(shape, 1, px, py)
                                     : box_sample(&inner, radius > 0 ? radius - 1 : 0, px, py);
                }
            }
            if (!outer)
            {
                continue;
            }
            for (shift = 0; shift <= 16; shift += 8)
            {
                unsigned sum = ((*pixel >> shift) & 255u) * (unsigned)(16 - outer) +
                               ((fill >> shift) & 255u) * (unsigned)inside +
                               ((border >> shift) & 255u) * (unsigned)(outer - inside);
                result |= ((sum + 8u) / 16u) << shift;
            }
            *pixel = result;
        }
    }
}

/**
 * @brief Compares monochrome and bicolor figures with reference and partial redrawing.
 * @return Returns nothing; checks even/odd sizes, cutoffs, and alpha format.
 */
static void test_samples(void)
{
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS], tiled[TEST_WORDS];
    int circle, width, height, pass;

    for (pass = 0; pass < 4; ++pass)
    {
        for (circle = 0; circle < 2; ++circle)
        {
            for (width = 1; width <= 27; width += 2)
            {
                for (height = 1; height <= 28; height += 3)
                {
                    tkui_raster_surface output = prepare(actual, (pass & 1) ? 0xff000000u : 0);
                    tkui_raster_surface sample = prepare(expected, output.alpha);
                    tkui_raster_surface pieces = prepare(tiled, output.alpha);
                    tkui_core_rect shape = { -3, 2, width - 3, height + 2 };
                    int radius = width / 3;
                    /* The same colour shall be verified by the same independent 4x4 standard. */
                    uint32_t border = (pass & 2) ? 0x91b437u : 0x794ae2u;
                    int tile;
                    reference(&sample, &shape, circle, radius, pass & 2);
                    require(circle ? tkui_raster_circle(&output, &shape, 0x91b437u, border)
                                   : tkui_raster_box(&output, &shape, 0x91b437u, border, radius),
                            "valid figure accepted");
                    require(memcmp(actual, expected, sizeof(actual)) == 0,
                            "independent coverage, alpha and guards");
                    for (tile = 0; tile < TEST_WIDTH; tile += 5)
                    {
                        pieces.clip.left = tile;
                        pieces.clip.right = tile + 5;
                        if (circle)
                        {
                            tkui_raster_circle(&pieces, &shape, 0x91b437u, border);
                        }
                        else
                        {
                            tkui_raster_box(&pieces, &shape, 0x91b437u, border, radius);
                        }
                    }
                    require(memcmp(actual, tiled, sizeof(actual)) == 0,
                            "partial redraw preserves original shape");
                }
            }
        }
    }
}

/**
 * @brief Checks for atomic failure and safe cut-off of input limit values.
 * @return Returns nothing; outsize, stride, and alpha do not change memory.
 */
static void test_validation(void)
{
    uint32_t pixels[TEST_WORDS], before[TEST_WORDS];
    tkui_raster_surface surface = prepare(pixels, 0xff000000u), bad;
    tkui_core_rect shape = { 0, 0, 20, 20 };
    tkui_core_rect huge = { INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX };
    tkui_core_rect inverted = { 20, 0, 0, 20 };
    tkui_core_rect distant = { INT32_MAX - 20, INT32_MAX - 20, INT32_MAX, INT32_MAX };
    tkui_core_rect large = { -16000, -16000, 16767, 16767 };
    int i;

    memcpy(before, pixels, sizeof(before));
    require(!tkui_raster_fill(NULL, 0) && !tkui_raster_box(&surface, NULL, 0, 0, 0),
            "null arguments rejected");
    require(!tkui_raster_box(&surface, &inverted, 0, 0, INT_MAX) &&
                !tkui_raster_circle(&surface, &huge, 0, 0),
            "inverted box and overflowing circle rejected");
    bad = surface;
    bad.stride_pixels = SIZE_MAX;
    require(!tkui_raster_fill(&bad, 0), "overflowing stride rejected");
    bad.stride_pixels = TEST_WIDTH - 1;
    require(!tkui_raster_circle(&bad, &shape, 0, 0), "short stride rejected");
    bad = surface;
    bad.width = 32768;
    require(!tkui_raster_box(&bad, &shape, 0, 0, 0), "large surface rejected");
    bad = surface;
    bad.alpha = 0x80000000u;
    require(!tkui_raster_fill(&bad, 0), "unsupported alpha rejected");
    bad = surface;
    bad.clip = huge;
    require(tkui_raster_circle(&bad, &distant, 0, 0) &&
                tkui_raster_box(&bad, &distant, 0, 0, INT_MAX),
            "extreme position outside framebuffer is safe noop");
    bad.clip.left = 20;
    bad.clip.right = 2;
    require(tkui_raster_fill(&bad, 0) && tkui_raster_box(&bad, &shape, 0, 0, 1),
            "inverted clip is safe noop");
    require(memcmp(pixels, before, sizeof(pixels)) == 0, "invalid operations are atomic");

    require(tkui_raster_box(&surface, &huge, 0x91b437u, 0x794ae2u, INT_MAX),
            "full int32 box extents accepted without overflow");
    require(tkui_raster_box(&surface, &large, 0x91b437u, 0x794ae2u, INT_MAX) &&
                tkui_raster_circle(&surface, &large, 0x91b437u, 0x794ae2u),
            "maximum partially visible shape accepted");
    surface.clip = huge;
    require(tkui_raster_fill(&surface, 0x80123456u), "fill clamps extreme clip");
    for (i = 0; i < TEST_WORDS; ++i)
    {
        int offset = i - 1;
        int inside =
            offset >= 0 && offset < TEST_STRIDE * TEST_HEIGHT && offset % TEST_STRIDE < TEST_WIDTH;
        require(pixels[i] == (inside ? 0xff123456u : before[i]), "fill preserves all guards");
    }
}

/**
 * @brief Preserves the original 16000 DIP column angles at 288 DPI and narrow partial redrawing.
 * @return Returns nothing; the full width of 48000 is not converted to clip width.
 */
static void test_wide_box(void)
{
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS];
    tkui_raster_surface surface = prepare(actual, 0);
    tkui_raster_surface sample = prepare(expected, 0);
    tkui_core_rect shape = { -7, 2, 47993, 27 };

    surface.clip.left = 2;
    surface.clip.right = 19;
    sample.clip = surface.clip;
    reference(&sample, &shape, 0, 9, 0);
    require(tkui_raster_box(&surface, &shape, 0x91b437u, 0x794ae2u, 9),
            "wide scrolled column accepted");
    require(memcmp(actual, expected, sizeof(actual)) == 0,
            "wide scrolled column preserves original rounded geometry");
}

/**
 * @brief Compares the light gradient with single solid lines and dirty tiles.
 * @return Returns nothing; checks angles, alpha, padding and full gradient geometry.
 */
static void test_gradient(void)
{
    const tkui_core_rect shapes[] = { { 2, 1, 34, 29 }, { -7, -3, 25, 27 },
                                      { 3, 2, 4, 25 },  { 3, 2, 26, 3 },
                                      { 1, 1, 3, 3 },   { -7, INT32_MIN, 47993, INT32_MAX } };
    uint32_t actual[TEST_WORDS], expected[TEST_WORDS], tiled[TEST_WORDS];
    size_t index;
    int alpha, radius, x, y;
    for (alpha = 0; alpha < 2; ++alpha)
    {
        for (index = 0; index < sizeof(shapes) / sizeof(shapes[0]); ++index)
        {
            for (radius = 0; radius <= 14; radius += 7)
            {
                const tkui_core_rect *shape = &shapes[index];
                tkui_raster_surface output = prepare(actual, alpha ? 0xff000000u : 0);
                tkui_raster_surface sample = prepare(expected, output.alpha);
                tkui_raster_surface pieces = prepare(tiled, output.alpha);
                int64_t span = (int64_t)shape->bottom - shape->top - 1;
                require(tkui_raster_box_gradient(
                            &output, shape, 0xeeeeeeu, 0x222222u, 0x794ae2u, radius),
                        "gradient accepts compact and extreme geometry");
                for (y = 0; y < TEST_HEIGHT; ++y)
                {
                    int64_t offset = (int64_t)y - shape->top;
                    unsigned channel =
                        span > 0 && offset >= 0 && offset <= span
                            ? (unsigned)((238 * (span - offset) + 34 * offset) / span)
                            : 238;
                    sample.clip.top = y;
                    sample.clip.bottom = y + 1;
                    tkui_raster_box(&sample, shape, channel * 0x010101u, 0x794ae2u, radius);
                    for (x = 0; x < TEST_WIDTH; x += 5)
                    {
                        pieces.clip.left = x;
                        pieces.clip.right = x + 5;
                        pieces.clip.top = y;
                        pieces.clip.bottom = y + 1;
                        tkui_raster_box_gradient(
                            &pieces, shape, 0xeeeeeeu, 0x222222u, 0x794ae2u, radius);
                    }
                }
                require(memcmp(actual, expected, sizeof(actual)) == 0,
                        "gradient matches independent row interpolation with alpha and guards");
                require(memcmp(actual, tiled, sizeof(actual)) == 0,
                        "gradient dirty tiles match the full frame");
            }
        }
    }
}

/**
 * @brief Checks the independent directions of the color gradient channels.
 * @return Returns nothing; fixes an RGB or alpha interpolation error.
 */
static void test_gradient_channels(void)
{
    uint32_t actual[TEST_WORDS];
    tkui_raster_surface output = prepare(actual, 0xff000000u);
    tkui_core_rect shape = { 2, 2, 34, 7 };
    tkui_raster_box_gradient(&output, &shape, 0xff0080u, 0x00ff40u, 0x555555u, 0);
    /* Multidirectional channels should not change the RGB or alpha order. */
    require(output.pixels[3 * TEST_STRIDE + 10] == 0xffbf3f70u &&
                output.pixels[5 * TEST_STRIDE + 10] == 0xff3fbf50u,
            "gradient independently interpolates colored channels");
}

/**
 * @brief Checks themed relief against tiled redraws and the flat raster, including exterior clips.
 * @return No return value; records lighting, border, clipping or geometry errors.
 */
static void test_theme_relief(void)
{
    const tkui_core_rect shape = { 7, 6, 30, 25 };
    const tkui_core_rect extreme = { INT32_MIN, 6, INT32_MAX, 25 };
    const uint32_t background = 0xffebe5d8u, fill = 0xffefe9ddu, border = 0xff83745du;
    uint32_t full[TEST_WORDS], dirty[TEST_WORDS];
    tkui_theme theme = { 0 };
    int relief;

    theme.background = background;
    theme.surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;
    for (relief = TKUI_RELIEF_INSET; relief <= TKUI_RELIEF_RAISED; relief += 255)
    {
        tkui_raster_surface output = prepare(full, 0xff000000u);
        tkui_raster_surface tiles = prepare(dirty, output.alpha);
        int x, y;
        tkui_raster_fill(&output, background);
        tkui_raster_fill(&tiles, background);
        require(tkui_raster_theme_box_gradient(
                    &output, &shape, fill, fill, border, 7, &theme, 5, relief, 5),
                "themed relief renders successfully");
        for (y = 0; y < TEST_HEIGHT; y += 3)
        {
            for (x = 0; x < TEST_WIDTH; x += 4)
            {
                tiles.clip = (tkui_core_rect){ x, y, x + 4, y + 3 };
                require(tkui_raster_theme_box_gradient(
                            &tiles, &shape, fill, fill, border, 7, &theme, 5, relief, 5),
                        "themed relief redraws a clipped tile");
            }
        }
        require(memcmp(full, dirty, sizeof(full)) == 0, "relief preserves partial redraws");
        require(output.pixels[6 * TEST_STRIDE + 17] == border, "relief preserves the outline");
        require(output.pixels[15 * TEST_STRIDE + 17] == fill, "relief preserves the center fill");
        if (relief == TKUI_RELIEF_RAISED)
        {
            require(output.pixels[5 * TEST_STRIDE + 17] > background &&
                        output.pixels[25 * TEST_STRIDE + 17] < background,
                    "raised relief lights the upper edge and shades the lower edge");
        }
        else
        {
            require(output.pixels[5 * TEST_STRIDE + 17] == background &&
                        output.pixels[25 * TEST_STRIDE + 17] == background,
                    "flat and inset boxes leave the exterior clear");
        }
    }
    {
        tkui_raster_surface output = prepare(full, 0);
        tkui_raster_surface flat = prepare(dirty, output.alpha);
        require(tkui_raster_theme_box(
                    &output, &extreme, fill, border, INT_MAX, &theme, INT_MAX, TKUI_RELIEF_RAISED),
                "raised relief accepts full-width scrolled geometry");
        output = prepare(full, 0);
        theme.surface_effect = TKUI_SURFACE_EFFECT_NONE;
        require(tkui_raster_theme_box(
                    &output, &shape, fill, border, 7, &theme, 5, TKUI_RELIEF_RAISED) &&
                    tkui_raster_box(&flat, &shape, fill, border, 7) &&
                    memcmp(full, dirty, sizeof(full)) == 0,
                "themes without a surface effect retain the regular raster");
    }
}

/**
 * @brief Compares shared relief weights along straight edges with isolated pixel columns.
 * @return No return value; records differences in the gradient, shadow, or untouched pixels.
 */
static void test_theme_relief_spans(void)
{
    const tkui_core_rect shape = { 3, 6, 34, 25 };
    const uint32_t top = 0xdec7a9u, bottom = 0xb9a687u, border = 0x816f55u;
    const int strengths[] = { TKUI_RELIEF_INSET, TKUI_RELIEF_RAISED };
    uint32_t full[TEST_WORDS], dirty[TEST_WORDS];
    tkui_theme theme = { 0 };
    int dark, x;
    size_t index;

    theme.surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;
    for (dark = 0; dark < 2; ++dark)
    {
        theme.background = dark ? 0x191713u : 0xebe5d8u;
        for (index = 0; index < sizeof(strengths) / sizeof(strengths[0]); ++index)
        {
            tkui_raster_surface output = prepare(full, dark ? 0 : 0xff000000u);
            tkui_raster_surface columns = prepare(dirty, output.alpha);
            require(tkui_raster_theme_box_gradient(
                        &output, &shape, top, bottom, border, 4, &theme, 2, strengths[index], 4),
                    "straight relief spans render over a varying background");
            for (x = 0; x < TEST_WIDTH; ++x)
            {
                columns.clip.left = x;
                columns.clip.right = x + 1;
                require(
                    tkui_raster_theme_box_gradient(
                        &columns, &shape, top, bottom, border, 4, &theme, 2, strengths[index], 4),
                    "straight relief spans redraw one column at a time");
            }
            require(memcmp(full, dirty, sizeof(full)) == 0,
                    "shared relief weights match isolated columns");
        }
    }
}

/**
 * @brief Runs independent rasterization checks for shapes, gradients and themed relief.
 * @return 0 for success; 1 for coverage, cut-off or atomicity failure mismatch.
 */
int main(void)
{
    test_samples();
    test_validation();
    test_wide_box();
    test_gradient();
    test_gradient_channels();
    test_theme_relief();
    test_theme_relief_spans();
    if (!failures)
    {
        puts("Portable raster coverage, clipping and bounds checks passed.");
    }
    return failures ? 1 : 0;
}
