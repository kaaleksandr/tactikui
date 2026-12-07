/** @file test_scroll_motion.c @brief Long ranges, turn and overflow scroll hours. */
#include <tactik/core/tkui_scroll_motion.h>
#include <limits.h>
#include <float.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line Source line number.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "scroll motion: %d\n", line);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), __LINE__)

/**
 * @brief Compares x86-compatible division with C99 arithmetic, including sign boundaries.
 * @return Returns nothing; does not allow rounding or overflow divergences.
 */
static void division(void)
{
    const int64_t values[] = { INT64_MIN, INT64_MIN + 1, -4294967297LL, -1,       0,
                               1,         4294967297LL,  INT64_MAX - 1, INT64_MAX };
    const int divisors[] = { 1, 2, 3, 96, 1000, 65537, INT_MAX };
    size_t row, column;
    for (row = 0; row < sizeof(values) / sizeof(values[0]); ++row)
    {
        for (column = 0; column < sizeof(divisors) / sizeof(divisors[0]); ++column)
        {
            CHECK(tkui_scroll_divide(values[row], divisors[column]) ==
                  values[row] / divisors[column]);
        }
    }
}

/**
 * @brief Checks for monotony in both directions and no change of channel during reading.
 * @return Returns nothing; covers the range 0..INT64_MAX and short scroll.
 */
static void ranges(void)
{
    const int64_t targets[] = { 1, 179, 1000, 4294967297LL, INT64_MAX };
    size_t index;
    for (index = 0; index < sizeof(targets) / sizeof(targets[0]); ++index)
    {
        tkui_scroll_channel up = { 0, targets[index], UINT32_MAX - 50, TKUI_SCROLL_DURATION_MS };
        tkui_scroll_channel down = { targets[index], 0, up.started, up.duration };
        tkui_scroll_channel saved = up;
        int64_t previous_up = 0, previous_down = targets[index];
        uint32_t elapsed;
        for (elapsed = 0; elapsed <= TKUI_SCROLL_DURATION_MS + 1; ++elapsed)
        {
            int64_t current_up = tkui_scroll_channel_sample(&up, up.started + elapsed);
            int64_t current_down = tkui_scroll_channel_sample(&down, down.started + elapsed);
            CHECK(current_up >= previous_up && current_up <= targets[index]);
            CHECK(current_down <= previous_down && current_down >= 0);
            previous_up = current_up;
            previous_down = current_down;
        }
        CHECK(previous_up == up.target && previous_down == down.target);
        CHECK(!memcmp(&up, &saved, sizeof(up)));
    }
    {
        tkui_scroll_channel exact = { 0, 1000, 100, TKUI_SCROLL_DURATION_MS };
        CHECK(tkui_scroll_channel_sample(&exact, 100) == 0);
        CHECK(tkui_scroll_channel_sample(&exact, 190) == 875);
        CHECK(tkui_scroll_channel_sample(&exact, 280) == 1000);
    }
}

/**
 * @brief Checks continuation from current frame, previous target and completion without idle frames.
 * @return Returns nothing; repeated commands do not restart the duration.
 */
static void retargeting(void)
{
    tkui_scroll_channel channel = { 0 };
    int64_t current;
    CHECK(!tkui_scroll_channel_retarget(&channel, 0, 100));
    CHECK(tkui_scroll_channel_retarget(&channel, INT64_MAX, 100));
    current = tkui_scroll_channel_sample(&channel, 190);
    CHECK(tkui_scroll_channel_retarget(&channel, INT64_MAX, 190));
    CHECK(channel.started == 100 && tkui_scroll_channel_sample(&channel, 190) == current);
    CHECK(tkui_scroll_channel_retarget(&channel, 0, 190));
    CHECK(channel.from == current && tkui_scroll_channel_sample(&channel, 190) == current);
    current = tkui_scroll_channel_sample(&channel, 220);
    CHECK(tkui_scroll_channel_retarget(&channel, INT64_MAX, 220));
    CHECK(channel.from == current && tkui_scroll_channel_sample(&channel, 220) == current);
    CHECK(!tkui_scroll_channel_retarget(&channel, INT64_MAX, 400));
    CHECK(channel.duration == 0 && channel.from == INT64_MAX);
    CHECK(!tkui_scroll_channel_retarget(&channel, INT64_MAX, 401));
    CHECK(tkui_scroll_channel_sample(&channel, 401) == INT64_MAX);
}

/**
 * @brief Checks for fraction wheel, rotation, boundaries, large delta, and false arguments.
 * @return Returns nothing; no windows or platform calls.
 */
static void wheel(void)
{
    double remainder = 0, invalid;
    uint64_t bits = UINT64_C(0x7ff8000000000000);
    memcpy(&invalid, &bits, sizeof(invalid));
    CHECK(tkui_scroll_wheel_axis(0.25, &remainder, 5, 100, 3) == 5 && remainder == 0.25);
    CHECK(tkui_scroll_wheel_axis(0.5, &remainder, 5, 100, 3) == 5 && remainder == 0.75);
    CHECK(tkui_scroll_wheel_axis(0.25, &remainder, 5, 100, 3) == 8 && remainder == 0);
    CHECK(tkui_scroll_wheel_axis(-0.5, &remainder, 8, 100, 3) == 8 && remainder == -0.5);
    CHECK(tkui_scroll_wheel_axis(-0.5, &remainder, 8, 100, 3) == 5 && remainder == 0);
    CHECK(tkui_scroll_wheel_axis(DBL_MAX, &remainder, 5, 100, 3) == 100 && remainder == 0);
    CHECK(tkui_scroll_wheel_axis(-DBL_MAX, &remainder, 100, 100, 3) == 0 && remainder == 0);
    CHECK(tkui_scroll_wheel_axis(2, &remainder, 1, INT_MAX, DBL_MAX) == INT_MAX && remainder == 0);
    remainder = 0.75;
    CHECK(tkui_scroll_wheel_axis(1, &remainder, 100, 100, 3) == 100 && remainder == 0);
    remainder = -0.75;
    CHECK(tkui_scroll_wheel_axis(-1, &remainder, 0, 100, 3) == 0 && remainder == 0);
    remainder = 0.5;
    CHECK(tkui_scroll_wheel_axis(1, &remainder, 5, 100, 0) == 5 && remainder == 0);
    remainder = 0.5;
    CHECK(tkui_scroll_wheel_axis(invalid, &remainder, 5, 100, 3) == 5 && remainder == 0.5);
    CHECK(tkui_scroll_wheel_axis(1, &remainder, 5, 100, invalid) == 5 && remainder == 0.5);
    CHECK(tkui_scroll_wheel_axis(1, &remainder, 5, 100, -1) == 5 && remainder == 0.5);
    CHECK(tkui_scroll_wheel_axis(1, &remainder, 101, 100, 3) == 101 && remainder == 0.5);
    CHECK(tkui_scroll_wheel_axis(1, NULL, 5, 100, 3) == 5);
    remainder = 1;
    CHECK(tkui_scroll_wheel_axis(1, &remainder, 5, 100, 3) == 5 && remainder == 1);
}

/**
 * @brief Checks independent scroll arithmetic of SDL and existing native adapters.
 * @return Zero for success, one for arithmetic or continuity violation.
 */
int main(void)
{
    division();
    ranges();
    retargeting();
    wheel();
    return failures ? 1 : 0;
}
