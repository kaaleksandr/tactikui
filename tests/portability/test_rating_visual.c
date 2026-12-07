/** @file test_rating_visual.c @brief Headless geometry checks, commands and smoothing ratings. */
#include <tactik/core/tkui_rating_visual.h>
#include <tactik/core/tkui_raster_star.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression A static expression, not NULL.
 * @param line The line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks the finiteness of evaluations, fractional commands, and reset prohibition.
 * @return Returns nothing; does not require a window system.
 */
static void model(void)
{
    tkui_rating_state state;
    tkui_core_rating_init(&state);
    CHECK(state.maximum == 5 && state.spacing == 4 && state.clear_enabled);
    CHECK(state.value == -1 && state.placeholder == -1 && state.preview == -1);
    CHECK(tkui_core_rating_value_valid(-1, 5));
    CHECK(!tkui_core_rating_value_valid(0, 5));
    CHECK(!tkui_core_rating_value_valid(NAN, 5));
    CHECK(!tkui_core_rating_value_valid(INFINITY, 5));
    CHECK(!tkui_core_rating_value_valid(-INFINITY, 5));
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_PREVIOUS) == 1);
    state.value = 2.5;
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_PREVIOUS) == 2);
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_NEXT) == 3);
    state.value = 1;
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_PREVIOUS) == -1);
    state.clear_enabled = 0;
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_PREVIOUS) == 1);
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_CLEAR) == 1);
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_LAST) == 5);
    state.read_only = 1;
    CHECK(tkui_core_rating_command_value(&state, TKUI_RATING_LAST) == 1);
}

/**
 * @brief Checks dimensions, compact padding, hit test and coordinate overflow.
 * @return Returns nothing; layout error saves output.
 */
static void layout(void)
{
    tkui_rating_layout_input input = { { 10, 20, 310, 80 }, 8, 24, 4, 5, 3, 8 };
    tkui_rating_placement placement, previous;
    CHECK(tkui_core_rating_layout(&input, &placement) == TKUI_OK);
    CHECK(placement.stars.left == 21 && placement.stars.top == 38);
    CHECK(placement.stars.right == 157 && placement.stars.bottom == 62);
    CHECK(placement.focus.left == 18 && placement.focus.right == 160);
    CHECK(placement.caption.left == 168 && placement.caption.right == 302);
    CHECK(tkui_core_rating_hit(&placement, &input.bounds, 5, 21, 38) == 1);
    CHECK(tkui_core_rating_hit(&placement, &input.bounds, 5, 48, 38) == 1);
    CHECK(tkui_core_rating_hit(&placement, &input.bounds, 5, 49, 38) == 2);
    CHECK(tkui_core_rating_hit(&placement, &input.bounds, 5, 157, 38) == -1);
    input.bounds.bottom = 48;
    input.padding = 100;
    CHECK(tkui_core_rating_layout(&input, &placement) == TKUI_OK);
    CHECK(placement.item_size == 22);
    CHECK(placement.caption.top == 20 && placement.caption.bottom == 48);
    previous = placement;
    input.maximum = 101;
    CHECK(tkui_core_rating_layout(&input, &placement) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&placement, &previous, sizeof(placement)));
    input.maximum = 5;
    input.bounds.left = INT_MAX - 50;
    input.bounds.right = INT_MAX;
    CHECK(tkui_core_rating_layout(&input, &placement) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&placement, &previous, sizeof(placement)));
}

/**
 * @brief Checks accurate RGB full/dirty frames, fractional overflow and no record on failure.
 * @return Returns nothing; stack buffers do not require release.
 */
static void raster(void)
{
    uint32_t pixels[64 * 64], reference[64 * 64], empty[64 * 64];
    tkui_raster_surface surface = { 0 };
    tkui_core_rect star = { 7, 9, 39, 41 };
    tkui_star_shape shape, previous;
    int fraction, index;
    surface.pixels = pixels;
    surface.width = surface.height = surface.stride_pixels = 64;
    surface.alpha = 0xff000000;
    for (index = 0; index < 64 * 64; ++index)
    {
        empty[index] = 0xff123456;
    }
    for (fraction = 0; fraction <= 4; ++fraction)
    {
        int tile_x, tile_y;
        memcpy(pixels, empty, sizeof(pixels));
        surface.clip.left = surface.clip.top = 0;
        surface.clip.right = surface.clip.bottom = 64;
        CHECK(tkui_raster_star(&surface, &star, 1, fraction / 4.0, 0xffee00, 0xffffff));
        memcpy(reference, pixels, sizeof(pixels));
        memcpy(pixels, empty, sizeof(pixels));
        for (tile_y = 0; tile_y < 64; tile_y += 8)
        {
            for (tile_x = 0; tile_x < 64; tile_x += 8)
            {
                surface.clip.left = tile_x;
                surface.clip.top = tile_y;
                surface.clip.right = tile_x + 8;
                surface.clip.bottom = tile_y + 8;
                CHECK(tkui_raster_star(&surface, &star, 1, fraction / 4.0, 0xffee00, 0xffffff));
            }
        }
        CHECK(!memcmp(reference, pixels, sizeof(pixels)));
        CHECK(memcmp(reference, empty, sizeof(pixels)));
    }
    CHECK(!tkui_raster_star(&surface, &star, 1, NAN, 0, 0));
    CHECK(!memcmp(reference, pixels, sizeof(pixels)));
    CHECK(tkui_raster_star_prepare(32, 1, 0.5, &shape));
    previous = shape;
    CHECK(!tkui_raster_star_prepare(32, 0, 0.5, &shape));
    CHECK(!memcmp(&previous, &shape, sizeof(shape)));
    CHECK(!tkui_raster_star_prepare(32, 1, INFINITY, &shape));
    surface.alpha = 0;
    surface.clip.left = surface.clip.top = 0;
    surface.clip.right = surface.clip.bottom = 64;
    memset(pixels, 0, sizeof(pixels));
    CHECK(tkui_raster_star(&surface, &star, 1, 0.5, 0xffffff, 0xffffff));
    for (index = 0; index < 64 * 64; ++index)
    {
        CHECK(!(pixels[index] & 0xff000000));
    }
}

/**
 * @brief Performs headless checks of RatingControl and overall star.
 * @return Zero for success, one for failure.
 */
int main(void)
{
    model();
    layout();
    raster();
    return failures ? 1 : 0;
}
