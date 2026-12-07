/** @file test_raster_arc.c @brief Reference ring sampling, partial redraw and memory boundaries. */
#include <tactik/core/tkui_raster_arc.h>
#include <tactik/core/tkui_spinner_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

enum
{
    WIDTH = 39,
    HEIGHT = 33,
    STRIDE = 45,
    WORDS = STRIDE * HEIGHT + 2
};

static int failures;

/**
 * @brief Considers the violation without a dependency on Release asserts.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The source string for the check.
 * @return Returns nothing; writes diagnostics and increases failures when error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Creates a surface with a heterogeneous background, padding and external guard words.
 * @param pixels Borrowed variable WORDS array of elements; not NULL.
 * @param alpha The permitted senior byte is 0 or FF000000.
 * @return The surface borrows pixels until the end of the script, without allocating memory.
 */
static tkui_raster_surface prepare(uint32_t *pixels, uint32_t alpha)
{
    tkui_raster_surface surface;
    int index;
    for (index = 0; index < WORDS; ++index)
    {
        pixels[index] = ((0x123456u + (unsigned)index * 3581u) & 0xffffffu) | alpha;
    }
    surface.pixels = pixels + 1;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = STRIDE;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    surface.alpha = alpha;
    return surface;
}

/**
 * @brief Calculates the square of the distance of the reference subpoint without functions of the new raster arc.
 * @param x Horizontal offset in eighths of pixels; limited to a small test figure.
 * @param y Vertical offset in eighths of a pixel.
 * @return Non-negative square of length in int64_t.
 */
static int64_t squared(int64_t x, int64_t y)
{
    return x * x + y * y;
}

/**
 * @brief Draws an independent standard of the original Windows sample with a full sub-point regression.
 * @param surface Borrowed valid surface; not NULL.
 * @param ring Borrowed small square; not NULL, allows partial visibility.
 * @param stroke The ring thickness in physical pixels.
 * @param start Normalized initial angle 0..3599 tenths of a degree.
 * @param sweep Arc length 0..3600 tenths of a degree.
 * @return Returns nothing; uses fixed active/track colors and its own blend.
 */
static void reference(
    tkui_raster_surface *surface, const tkui_core_rect *ring, int stroke, int start, int sweep)
{
    int64_t center_x = ((int64_t)ring->left + ring->right) * 4;
    int64_t center_y = ((int64_t)ring->top + ring->bottom) * 4;
    int outer = (ring->right - ring->left) * 4, inner = outer - 8 * stroke;
    int middle = (outer + inner) / 2, cap = 4 * stroke;
    int sx = tkui_core_spinner_sine(start), sy = -tkui_core_spinner_sine(start + 900);
    int ex = tkui_core_spinner_sine(start + sweep),
        ey = -tkui_core_spinner_sine(start + sweep + 900);
    int cx[2] = { (int)((int64_t)sx * middle / 16384), (int)((int64_t)ex * middle / 16384) };
    int cy[2] = { (int)((int64_t)sy * middle / 16384), (int)((int64_t)ey * middle / 16384) };
    int x, y;
    for (y = 0; y < HEIGHT; ++y)
    {
        for (x = 0; x < WIDTH; ++x)
        {
            int sample, active = 0, track = 0, shift;
            uint32_t *pixel, result = 0;
            if (x < ring->left || x >= ring->right || y < ring->top || y >= ring->bottom)
            {
                continue;
            }
            for (sample = 0; sample < 16; ++sample)
            {
                int64_t dx = 8LL * x + 2 * (sample % 4) + 1 - center_x;
                int64_t dy = 8LL * y + 2 * (sample / 4) + 1 - center_y;
                int after = (int64_t)sx * dy - (int64_t)sy * dx >= 0;
                int before = dx * ey - dy * ex >= 0;
                int sector = sweep <= 1800 ? after && before : after || before;
                int selected =
                    sweep == 3600 ||
                    (sweep && (sector || squared(dx - cx[0], dy - cy[0]) <= squared(cap, 0) ||
                               squared(dx - cx[1], dy - cy[1]) <= squared(cap, 0)));
                if (squared(dx, dy) <= squared(outer, 0) && squared(dx, dy) > squared(inner, 0))
                {
                    active += selected;
                    track += !selected;
                }
            }
            if (!active && !track)
            {
                continue;
            }
            pixel = surface->pixels + (size_t)y * STRIDE + x;
            for (shift = 0; shift <= 16; shift += 8)
            {
                unsigned sum = ((*pixel >> shift) & 255) * (16 - active - track) +
                               ((0xe79b23u >> shift) & 255) * active +
                               ((0x357ac1u >> shift) & 255) * track;
                result |= ((sum + 8) / 16) << shift;
            }
            *pixel = result | surface->alpha;
        }
    }
}

/**
 * @brief Compares colors, AA, free center, alpha, padding and partial redraw with full reference.
 * @return Returns nothing; at first pixel mismatch reports a specific geometry.
 */
static void drawing(void)
{
    const int sizes[] = { 3, 4, 5, 16, 23, 32 };
    const int starts[] = { 0, 137, 900, 1799, -451, INT_MAX };
    const int sweeps[] = { 0, 1, 700, 1799, 1800, 1801, 2500, 3599, 3600 };
    uint32_t actual[WORDS], expected[WORDS], partial[WORDS];
    size_t size, angle, sweep;
    int stroke, offset, alpha;
    for (alpha = 0; alpha < 2; ++alpha)
    {
        for (size = 0; size < sizeof(sizes) / sizeof(sizes[0]); ++size)
        {
            for (stroke = 1; stroke <= sizes[size] / 2; stroke += 3)
            {
                for (offset = 0; offset < 2; ++offset)
                {
                    tkui_core_rect ring = { offset ? -9 : 3, offset ? -7 : 1, 0, 0 };
                    ring.right = ring.left + sizes[size];
                    ring.bottom = ring.top + sizes[size];
                    for (angle = 0; angle < sizeof(starts) / sizeof(starts[0]); ++angle)
                    {
                        for (sweep = 0; sweep < sizeof(sweeps) / sizeof(sweeps[0]); ++sweep)
                        {
                            int tile;
                            int normalized = starts[angle] % 3600;
                            uint32_t destination_alpha = alpha ? 0xff000000u : 0;
                            tkui_raster_surface target = prepare(actual, destination_alpha);
                            tkui_raster_surface oracle = prepare(expected, destination_alpha);
                            tkui_raster_surface clipped = prepare(partial, destination_alpha);
                            if (normalized < 0)
                            {
                                normalized += 3600;
                            }
                            reference(&oracle, &ring, stroke, normalized, sweeps[sweep]);
                            CHECK(tkui_raster_arc(&target,
                                                  &ring,
                                                  stroke,
                                                  starts[angle],
                                                  sweeps[sweep],
                                                  0xe79b23,
                                                  0x357ac1));
                            for (tile = 0; tile < 4; ++tile)
                            {
                                clipped.clip.left = tile % 2 ? WIDTH / 2 : 0;
                                clipped.clip.right = tile % 2 ? WIDTH : WIDTH / 2;
                                clipped.clip.top = tile / 2 ? HEIGHT / 2 : 0;
                                clipped.clip.bottom = tile / 2 ? HEIGHT : HEIGHT / 2;
                                CHECK(tkui_raster_arc(&clipped,
                                                      &ring,
                                                      stroke,
                                                      starts[angle],
                                                      sweeps[sweep],
                                                      0xe79b23,
                                                      0x357ac1));
                            }
                            if (memcmp(actual, expected, sizeof(actual)) ||
                                memcmp(actual, partial, sizeof(actual)))
                            {
                                fprintf(stderr,
                                        "arc diameter=%d stroke=%d start=%d sweep=%d\n",
                                        sizes[size],
                                        stroke,
                                        starts[angle],
                                        sweeps[sweep]);
                                CHECK(0);
                                return;
                            }
                        }
                    }
                }
            }
        }
    }
}

/**
 * @brief Checks for atomic failure and completely invisible shapes at extreme coordinates.
 * @return Returns nothing; the surface with the canaries does not change on each failure.
 */
static void limits(void)
{
    uint32_t actual[WORDS], expected[WORDS];
    tkui_raster_surface surface = prepare(actual, 0xff000000u);
    tkui_core_rect ring = { 0, 0, 20, 20 };
    memcpy(expected, actual, sizeof(actual));
    CHECK(!tkui_raster_arc(NULL, &ring, 1, 0, 900, 1, 2));
    CHECK(!tkui_raster_arc(&surface, NULL, 1, 0, 900, 1, 2));
    CHECK(!tkui_raster_arc(&surface, &ring, 0, 0, 900, 1, 2));
    CHECK(!tkui_raster_arc(&surface, &ring, 11, 0, 900, 1, 2));
    CHECK(!tkui_raster_arc(&surface, &ring, 1, 0, -1, 1, 2));
    CHECK(!tkui_raster_arc(&surface, &ring, 1, 0, 3601, 1, 2));
    ring.right = 21;
    CHECK(!tkui_raster_arc(&surface, &ring, 1, 0, 900, 1, 2));
    ring.left = ring.top = INT_MIN;
    ring.right = ring.bottom = INT_MAX;
    CHECK(!tkui_raster_arc(&surface, &ring, 1, 0, 900, 1, 2));
    ring.right = ring.bottom = INT_MIN + 32767;
    CHECK(tkui_raster_arc(&surface, &ring, 1, INT_MIN, 900, 1, 2));
    ring.left = ring.top = INT_MAX - 32767;
    ring.right = ring.bottom = INT_MAX;
    CHECK(tkui_raster_arc(&surface, &ring, 1, INT_MAX, 900, 1, 2));
    CHECK(!memcmp(actual, expected, sizeof(actual)));
}

/**
 * @brief Performs tests of the common raster without display and window system.
 * @return 0 on success, otherwise 1; memory is on the stack and is automatically released.
 */
int main(void)
{
    drawing();
    limits();
    return failures ? 1 : 0;
}
