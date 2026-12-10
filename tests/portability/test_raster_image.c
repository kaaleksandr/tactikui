/** @file test_raster_image.c @brief Checks of the overall geometry, PBGRA filter and composition. */
#include "../../src/core/tkui_raster_image.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief A violation counter that determines the exit code of the normal main. */
static int failures;

/**
 * @brief Record a breach of the audited contract without terminating the remaining cases.
 * @param condition Nonzero on success.
 * @param expression Borrowing description of the expression; not NULL.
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

/** @brief Passes the condition and its string without recalculating the side effects. */
#define CHECK(condition) check((condition) != 0, #condition, __LINE__)

/**
 * @brief Checks PBGRA sampling, channel rounding and cache copying of the original size.
 * @return Returns nothing; entries outside the output strings remain markers.
 */
static void test_samples(void)
{
    const uint32_t source[] = {
        0, 0x80800000u, 0xdeadbeefu, 0xff00ff00u, 0xff0000ffu, 0xdeadbeefu
    };
    tkui_raster_image image = { source, 2, 2, 3 };
    uint32_t scaled[15];
    size_t index;
    CHECK(tkui_raster_image_sample(&image, 128, 128) == 0xa0204040u);
    CHECK(tkui_raster_image_sample(&image, 64, 192) == 0xc7088f30u);
    CHECK(tkui_raster_image_sample(&image, INT64_MIN, INT64_MAX) == 0xff00ff00u);
    CHECK(tkui_raster_image_sample(&image, INT64_MAX, INT64_MIN) == 0x80800000u);
    CHECK(tkui_raster_image_sample(NULL, 0, 0) == 0);
    for (index = 0; index < 15; ++index)
    {
        scaled[index] = 0x13579bdfu;
    }
    CHECK(tkui_raster_image_scale(&image, scaled, 3, 3, 5));
    CHECK(scaled[0] == 0);
    CHECK(scaled[2] == 0x80800000u);
    CHECK(scaled[6] == 0xa0204040u);
    CHECK(scaled[10] == 0xff00ff00u);
    CHECK(scaled[12] == 0xff0000ffu);
    for (index = 0; index < 3; ++index)
    {
        CHECK(scaled[index * 5 + 3] == 0x13579bdfu);
        CHECK(scaled[index * 5 + 4] == 0x13579bdfu);
    }
    /* The original size copies alpha and RGB, keeping the different padding of both surfaces. */
    CHECK(tkui_raster_image_scale(&image, scaled, 2, 2, 5));
    for (index = 0; index < 2; ++index)
    {
        CHECK(scaled[index * 5] == source[index * 3]);
        CHECK(scaled[index * 5 + 1] == source[index * 3 + 1]);
        CHECK(scaled[index * 5 + 3] == 0x13579bdfu);
        CHECK(scaled[index * 5 + 4] == 0x13579bdfu);
    }
    CHECK(tkui_raster_image_composite(0xff0000ffu, 0x80800000u, 16, 1, 0xff000000u) == 0xff80007fu);
    CHECK(tkui_raster_image_composite(0x00010203u, 0, 16, 0, 0) == 0x00010203u);
    CHECK(tkui_raster_image_composite(0x00010203u, 0xffaabbccu, 16, 1, 0) == 0x00aabbccu);
    CHECK(tkui_raster_image_composite(0x00010203u, 0xffaabbccu, 0, 1, 0xff000000u) == 0xff010203u);
    CHECK(tkui_raster_image_composite(0x12345678u, 0xffffffffu, 17, 1, 0) == 0x12345678u);
    CHECK(tkui_raster_image_composite(0x12345678u, 0xffffffffu, 16, 1, 1) == 0x12345678u);
    /* White background and disabled opaque color give the same RGB channels. */
    {
        uint32_t result = tkui_raster_image_composite(0xffffffu, 0xffcc3311u, 13, 0, 0);
        CHECK((result & 255) == ((result >> 8) & 255));
        CHECK((result & 255) == ((result >> 16) & 255));
    }
}

/**
 * @brief Compares the geometry with the pre-calculated results of all modes.
 * @return Returns nothing; errors and output aliases are checked before the pixels are accessed.
 */
static void test_destination(void)
{
    uint32_t pixels[35] = { 0 };
    tkui_raster_image image = { pixels, 7, 5, 7 };
    tkui_core_rect content = { 5, 7, 16, 18 };
    const tkui_core_rect expected[] = { { 5, 7, 19, 17 }, { 5, 7, 16, 18 }, { 5, 7, 19, 17 },
                                        { 4, 7, 18, 17 }, { 5, 8, 16, 16 }, { 5, 7, 16, 18 } };
    tkui_core_rect result;
    int mode;
    for (mode = TKUI_PICTURE_NORMAL; mode <= TKUI_PICTURE_FILL; ++mode)
    {
        result = content;
        CHECK(tkui_raster_image_destination(
            &image, &result, 14, 10, (tkui_picture_size_mode)mode, &result));
        CHECK(memcmp(&result, &expected[mode], sizeof(result)) == 0);
    }
    result = content;
    CHECK(!tkui_raster_image_destination(&image, &content, 0, 10, TKUI_PICTURE_NORMAL, &result));
    CHECK(memcmp(&result, &content, sizeof(result)) == 0);
    CHECK(tkui_raster_image_destination(&image, &content, 0, 0, TKUI_PICTURE_STRETCH, &result));
    CHECK(memcmp(&result, &content, sizeof(result)) == 0);
    content.left = INT32_MAX - 10;
    content.right = INT32_MAX;
    result = content;
    CHECK(!tkui_raster_image_destination(&image, &content, 20, 20, TKUI_PICTURE_NORMAL, &result));
    CHECK(memcmp(&result, &content, sizeof(result)) == 0);
    content.left = INT32_MIN;
    content.right = INT32_MAX;
    CHECK(!tkui_raster_image_destination(&image, &content, 14, 10, TKUI_PICTURE_ZOOM, &result));
}

/**
 * @brief Fills the source with a variety of correctly pre-multiplied colors and padding.
 * @param pixels The array to be changed is exactly 50 uint32_t; not NULL.
 * @return Returns nothing; results in a 7x5 image with a 10-step.
 */
static void make_source(uint32_t *pixels)
{
    int x, y;
    for (y = 0; y < 5; ++y)
    {
        for (x = 0; x < 10; ++x)
        {
            unsigned alpha = (unsigned)((x * 57 + y * 91) % 256);
            unsigned red = (unsigned)(x * 35) * alpha / 255;
            unsigned green = (unsigned)(y * 60) * alpha / 255;
            unsigned blue = (unsigned)((x + y) * 23) * alpha / 255;
            pixels[y * 10 + x] =
                x < 7 ? (alpha << 24) | (red << 16) | (green << 8) | blue : 0xdeadbeefu;
        }
    }
}

/**
 * @brief Checks for matching of full, tiled and cached drawing with rounded mask.
 * @return Returns nothing; checks both alpha-policy and disabled/Fill states.
 */
static void test_partial(void)
{
    enum
    {
        WIDTH = 43,
        HEIGHT = 35,
        STRIDE = 47,
        COUNT = STRIDE * HEIGHT
    };

    uint32_t source[50], full[COUNT], tiled[COUNT], cached_pixels[46 * 32], cached_result[COUNT];
    tkui_raster_image image = { source, 7, 5, 10 };
    tkui_raster_image cached = { cached_pixels, 46, 32, 46 };
    tkui_raster_surface full_surface = { full, WIDTH, HEIGHT, STRIDE, { 0, 0, WIDTH, HEIGHT }, 0 };
    tkui_raster_surface tiled_surface = full_surface;
    tkui_raster_surface cache_surface = full_surface;
    const tkui_core_rect destination = { -3, 1, 43, 33 };
    const tkui_core_rect mask = { 2, 3, 39, 31 };
    int alpha_mode, enabled, fill, x, y, index;
    make_source(source);
    CHECK(tkui_raster_image_scale(&image, cached_pixels, 46, 32, 46));
    tiled_surface.pixels = tiled;
    cache_surface.pixels = cached_result;
    for (alpha_mode = 0; alpha_mode < 2; ++alpha_mode)
    {
        full_surface.alpha = alpha_mode ? 0xff000000u : 0;
        tiled_surface.alpha = full_surface.alpha;
        cache_surface.alpha = full_surface.alpha;
        for (enabled = 0; enabled < 2; ++enabled)
        {
            for (fill = 0; fill < 2; ++fill)
            {
                for (index = 0; index < COUNT; ++index)
                {
                    full[index] = 0x102030u | full_surface.alpha;
                    tiled[index] = full[index];
                    cached_result[index] = full[index];
                }
                CHECK(tkui_raster_image_draw(
                    &full_surface, &image, &destination, &mask, 7, enabled, fill));
                for (y = 0; y < HEIGHT; y += 3)
                {
                    for (x = 0; x < WIDTH; x += 5)
                    {
                        tiled_surface.clip.left = x;
                        tiled_surface.clip.top = y;
                        tiled_surface.clip.right = x + 5;
                        tiled_surface.clip.bottom = y + 3;
                        CHECK(tkui_raster_image_draw(
                            &tiled_surface, &image, &destination, &mask, 7, enabled, fill));
                    }
                }
                CHECK(memcmp(full, tiled, sizeof(full)) == 0);
                if (!fill)
                {
                    CHECK(tkui_raster_image_draw(
                        &cache_surface, &cached, &destination, &mask, 7, enabled, 0));
                    CHECK(memcmp(full, cached_result, sizeof(full)) == 0);
                }
                for (y = 0; y < HEIGHT; ++y)
                {
                    for (x = WIDTH; x < STRIDE; ++x)
                    {
                        CHECK(full[y * STRIDE + x] == (0x102030u | full_surface.alpha));
                    }
                }
                CHECK(full[3 * STRIDE + 2] == (0x102030u | full_surface.alpha));
                CHECK(full[17 * STRIDE + 20] != (0x102030u | full_surface.alpha));
            }
        }
    }
}

/**
 * @brief Checks center Fill, clipping, extreme coordinates and atomic failures.
 * @return Returns nothing; all false arguments retain the old framebuffer.
 */
static void test_limits(void)
{
    uint32_t source[] = { 0xffff0000u, 0xff00ff00u, 0xff0000ffu };
    uint32_t output[25], saved[25];
    tkui_raster_image image = { source, 3, 1, 3 }, invalid;
    tkui_raster_surface surface = { output, 5, 5, 5, { 0, 0, 5, 5 }, 0xff000000u };
    tkui_core_rect destination = { 0, 0, 5, 5 };
    tkui_core_rect mask = { 0, 0, 5, 5 };
    int index;
    for (index = 0; index < 25; ++index)
    {
        output[index] = 0xff102030u;
    }
    CHECK(tkui_raster_image_draw(&surface, &image, &destination, NULL, 0, 1, 1));
    CHECK(output[12] == 0xff00ff00u);
    CHECK(output[2] == 0xff00ff00u && output[22] == 0xff00ff00u);
    memcpy(saved, output, sizeof(saved));
    invalid = image;
    invalid.stride_pixels = 2;
    CHECK(!tkui_raster_image_draw(&surface, &invalid, &destination, NULL, 0, 1, 0));
    invalid = image;
    invalid.width = INT_MAX;
    invalid.height = INT_MAX;
    invalid.stride_pixels = SIZE_MAX;
    CHECK(!tkui_raster_image_scale(&invalid, output, 5, 5, 5));
    invalid = image;
    invalid.height = 2;
    invalid.stride_pixels = SIZE_MAX / 8;
    CHECK(!tkui_raster_image_draw(&surface, &invalid, &destination, NULL, 0, 1, 0));
    CHECK(!tkui_raster_image_scale(&image, output, INT_MAX, INT_MAX, SIZE_MAX));
    CHECK(!tkui_raster_image_scale(&image, source, 3, 1, 3));
    mask.right = -1;
    CHECK(!tkui_raster_image_draw(&surface, &image, &destination, &mask, 0, 1, 0));
    CHECK(memcmp(saved, output, sizeof(saved)) == 0);
    destination.left = INT32_MAX - 10;
    destination.right = INT32_MAX;
    CHECK(tkui_raster_image_draw(&surface, &image, &destination, NULL, INT_MAX, 1, 0));
    CHECK(memcmp(saved, output, sizeof(saved)) == 0);
    destination.left = INT32_MIN;
    destination.top = INT32_MIN;
    destination.right = INT32_MAX;
    destination.bottom = INT32_MAX;
    CHECK(tkui_raster_image_draw(&surface, &image, &destination, NULL, INT_MAX, 1, 1));
    CHECK(output[12] == 0xff00ff00u);
    CHECK(tkui_raster_image_draw(&surface, &image, &destination, &destination, INT_MAX, 1, 0));
    CHECK(output[12] == 0xff00ff00u);
}

/**
 * @brief Checks scaled slice edges, atlas isolation and dirty repaint with different frame insets.
 * @return No value. Records corner, alpha, clipping and atlas sampling failures.
 */
static void test_slices_geometry(void)
{
    enum
    {
        WIDTH = 13,
        HEIGHT = 11,
        STRIDE = 15,
        COUNT = STRIDE * HEIGHT
    };

    const uint32_t outside = 0xffee44ccu, background = 0xff0000ffu;
    const uint32_t atlas[] = { outside, outside,     outside,     outside,     outside,
                               outside, 0xffff0000u, 0xff00ff00u, 0xffaaaaffu, outside,
                               outside, 0xff112233u, 0xff445566u, 0xff778899u, outside,
                               outside, 0,           0xff123456u, 0x80800000u, outside,
                               outside, outside,     outside,     outside,     outside };
    const tkui_raster_slice normal = { { atlas + 6, 3, 3, 5 }, { 1, 1, 1, 1 }, { 2, 2, 2, 2 } };
    const tkui_raster_slice hover = { { atlas + 6, 3, 3, 5 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } };
    const tkui_raster_slice pressed = { { atlas + 11, 3, 2, 5 }, { 2, 1, 0, 0 }, { 4, 3, 0, 0 } };
    tkui_core_rect destination = { 1, 1, 12, 10 };
    uint32_t full[COUNT], tiled[COUNT];
    tkui_raster_surface surface = { full,       WIDTH, HEIGHT, STRIDE, { 0, 0, WIDTH, HEIGHT },
                                    0xff000000u };
    tkui_raster_surface partial = surface;
    int index, x, y;
    partial.pixels = tiled;

    for (index = 0; index < COUNT; ++index)
    {
        full[index] = background;
        tiled[index] = background;
    }
    CHECK(tkui_raster_slices_draw(&surface, &destination, &normal, NULL, NULL, 0, 0));
    CHECK(full[1 * STRIDE + 1] == 0xffff0000u);
    CHECK(full[2 * STRIDE + 2] == 0xffff0000u);
    CHECK(full[2 * STRIDE + 3] == 0xff00ff00u);
    CHECK(full[1 * STRIDE + 11] == 0xffaaaaffu);
    CHECK(full[5 * STRIDE + 5] == 0xff445566u);
    CHECK(full[9 * STRIDE + 1] == background);
    CHECK(full[9 * STRIDE + 11] == 0xff80007fu);

    for (index = 0; index < COUNT; ++index)
    {
        full[index] = background;
    }
    CHECK(tkui_raster_slices_draw(&surface, &destination, &normal, &hover, &pressed, 139, 173));
    for (y = 0; y < HEIGHT; y += 3)
    {
        for (x = 0; x < WIDTH; x += 2)
        {
            partial.clip = (tkui_core_rect){ x, y, x + 2, y + 3 };
            CHECK(tkui_raster_slices_draw(
                &partial, &destination, &normal, &hover, &pressed, 139, 173));
        }
    }
    CHECK(memcmp(full, tiled, sizeof(full)) == 0);
    for (y = 0; y < HEIGHT; ++y)
    {
        for (x = 0; x < STRIDE; ++x)
        {
            CHECK(full[y * STRIDE + x] != outside);
            if (x < destination.left || x >= destination.right || y < destination.top ||
                y >= destination.bottom)
            {
                CHECK(full[y * STRIDE + x] == background);
            }
        }
    }

    /* A three-pixel target allocates two pixels to the left edge and one to the right. */
    const tkui_raster_slice asymmetric = { { atlas + 11, 3, 1, 5 },
                                           { 1, 0, 1, 0 },
                                           { 4, 0, 2, 0 } };
    destination = (tkui_core_rect){ 1, 1, 4, 2 };
    CHECK(tkui_raster_slices_draw(&surface, &destination, &asymmetric, NULL, NULL, 0, 0));
    CHECK(full[STRIDE + 1] == 0xff112233u);
    CHECK(full[STRIDE + 2] == 0xff112233u);
    CHECK(full[STRIDE + 3] == 0xff778899u);
}

/**
 * @brief Checks crossfade alpha, optional state fallback and rejection before writes.
 * @return No value. Records a failure if transparent states leave another layer visible.
 */
static void test_slices_blend(void)
{
    const uint32_t red = 0x80800000u, green = 0x80008000u, transparent = 0;
    const tkui_raster_slice normal = { { &red, 1, 1, 1 }, { 0 }, { 0 } };
    const tkui_raster_slice hover = { { &green, 1, 1, 1 }, { 0 }, { 0 } };
    const tkui_raster_slice pressed = { { &transparent, 1, 1, 1 }, { 0 }, { 0 } };
    const tkui_core_rect destination = { INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX };
    uint32_t output = 0xff0000ffu;
    tkui_raster_surface surface = { &output, 1, 1, 1, { 0, 0, 1, 1 }, 0xff000000u };
    tkui_raster_slice invalid = normal;

    CHECK(tkui_raster_slices_draw(&surface, &destination, &normal, &hover, &pressed, 128, 128));
    CHECK(output == 0xff2020bfu);
    output = 0xff0000ffu;
    CHECK(tkui_raster_slices_draw(&surface, &destination, &normal, &hover, &pressed, 255, 255));
    CHECK(output == 0xff0000ffu);
    CHECK(tkui_raster_slices_draw(&surface, &destination, &normal, &hover, NULL, 0, 255));
    CHECK(output == 0xff00807fu);
    output = 0xff0000ffu;
    CHECK(tkui_raster_slices_draw(&surface, &destination, &normal, NULL, NULL, 128, 128));
    CHECK(output == 0xff80007fu);

    invalid.source_insets[0] = 1;
    CHECK(!tkui_raster_slices_draw(&surface, &destination, &normal, &invalid, NULL, 0, 0));
    invalid = normal;
    invalid.destination_insets[2] = 1;
    CHECK(!tkui_raster_slices_draw(&surface, &destination, &normal, NULL, &invalid, 0, 0));
    CHECK(!tkui_raster_slices_draw(&surface, &destination, &normal, NULL, NULL, 0, 256));
    CHECK(!tkui_raster_slices_draw(&surface, &destination, NULL, NULL, NULL, 0, 0));
    CHECK(output == 0xff80007fu);
}

/**
 * @brief Runs portable checks without windows, files, allocations, and graphical dependencies.
 * @return 0 for success; 1 for any geometry, sampling, or memory preservation violation.
 */
int main(void)
{
    test_samples();
    test_destination();
    test_partial();
    test_limits();
    test_slices_geometry();
    test_slices_blend();
    if (!failures)
    {
        puts("Portable PBGRA placement, sampling, composition, cache and clipping checks passed.");
    }
    return failures ? 1 : 0;
}
