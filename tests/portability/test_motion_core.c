/**
 * @file test_motion_core.c
 * @brief Deterministic checks of common transitions without real time and windows.
 */
#include "../../src/core/tkui_motion.h"
#include <stdio.h>
#include <string.h>

/** @brief Number of conditions breached. */
static int failures;

/**
 * @brief Accepts the failed condition and prints the description.
 * @param condition Nonzero on success.
 * @param message A required borrowed string with zero.
 * @return No return value. Increments failures if the assertion fails.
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
 * @brief Checks for supporting parts and monotony of up and down transitions for total durations.
 * @return Returns nothing; the sample must be clean and within the channel range.
 */
static void test_sampling(void)
{
    static const uint32_t durations[] = { TKUI_HOVER_DURATION_MS,
                                          TKUI_PRESS_DURATION_MS,
                                          TKUI_TOGGLE_DURATION_MS };
    tkui_motion_channel reference = { 0, 255, 1000, TKUI_HOVER_DURATION_MS };
    size_t index;
    require(tkui_motion_sample(&reference, 1000) == 0, "start value");
    require(tkui_motion_sample(&reference, 1030) == 147, "quarter ease-out reference");
    require(tkui_motion_sample(&reference, 1060) == 223, "half ease-out reference");
    require(tkui_motion_sample(&reference, 1090) == 251, "three-quarter ease-out reference");
    require(tkui_motion_sample(&reference, 1120) == 255, "exact end value");
    require(tkui_motion_sample(&reference, 1300) == 255, "late sample settles at target");
    for (index = 0; index < sizeof(durations) / sizeof(durations[0]); ++index)
    {
        tkui_motion_channel up = { 37, 211, 1000, durations[index] };
        tkui_motion_channel down = { 211, 37, 1000, durations[index] };
        tkui_motion_channel original = up;
        uint32_t elapsed;
        int last_up = up.from, last_down = down.from;
        for (elapsed = 0; elapsed <= durations[index]; ++elapsed)
        {
            int next_up = tkui_motion_sample(&up, up.started + elapsed);
            int next_down = tkui_motion_sample(&down, down.started + elapsed);
            require(next_up >= last_up && next_up <= up.target, "rising sample is bounded");
            require(next_down <= last_down && next_down >= down.target,
                    "falling sample is bounded");
            last_up = next_up;
            last_down = next_down;
        }
        require(last_up == up.target && last_down == down.target, "both directions reach target");
        require(memcmp(&up, &original, sizeof(up)) == 0, "sampling does not mutate channel");
    }
}

/**
 * @brief Checks the repeat target and turn from the current visible portion without jumping.
 * @return Returns nothing; the completed channel no longer requests frames.
 */
static void test_retargeting(void)
{
    tkui_motion_channel channel = { 0 };
    int before;
    require(tkui_motion_retarget(&channel, 255, TKUI_HOVER_DURATION_MS, 1000), "new hover starts");
    require(channel.from == 0 && channel.started == 1000, "hover starts from settled value");
    before = tkui_motion_sample(&channel, 1060);
    require(tkui_motion_retarget(&channel, 255, TKUI_PRESS_DURATION_MS, 1060),
            "same target remains active");
    require(channel.started == 1000 && channel.duration == TKUI_HOVER_DURATION_MS &&
                tkui_motion_sample(&channel, 1060) == before,
            "same target does not restart or change duration");
    require(tkui_motion_retarget(&channel, 0, TKUI_PRESS_DURATION_MS, 1060), "reverse starts");
    require(channel.from == before && channel.started == 1060 &&
                tkui_motion_sample(&channel, 1060) == before,
            "reverse is continuous");
    before = tkui_motion_sample(&channel, 1090);
    require(tkui_motion_retarget(&channel, 255, TKUI_HOVER_DURATION_MS, 1090),
            "second reverse starts");
    require(channel.from == before && tkui_motion_sample(&channel, 1090) == before,
            "rapid retargeting keeps displayed value");
    require(!tkui_motion_retarget(&channel, 255, TKUI_HOVER_DURATION_MS, 1210),
            "finished channel does not request frames");
    require(channel.duration == 0 && channel.from == 255 && channel.target == 255,
            "completion records settled state");
}

/**
 * @brief Checks for 32-bit clock overflow and no overflow on long transition.
 * @return The platform does not provide a clock and does not do sleep.
 */
static void test_wrapping_and_large_duration(void)
{
    tkui_motion_channel regular = { 0, 255, 0, TKUI_PRESS_DURATION_MS };
    tkui_motion_channel wrapped = { 0, 255, UINT32_MAX - 30, TKUI_PRESS_DURATION_MS };
    tkui_motion_channel long_transition = { 0, 255, 0, UINT32_MAX - 1 };
    uint32_t elapsed;
    for (elapsed = 0; elapsed <= TKUI_PRESS_DURATION_MS + 1; ++elapsed)
    {
        require(tkui_motion_sample(&regular, elapsed) ==
                    tkui_motion_sample(&wrapped, wrapped.started + elapsed),
                "clock wrap does not change the visible transition");
    }
    require(!tkui_motion_retarget(&wrapped, 255, TKUI_PRESS_DURATION_MS, wrapped.started + 85),
            "wrapped transition completes at its deadline");
    require(tkui_motion_sample(&long_transition, (UINT32_MAX - 1) / 2) == 223,
            "large elapsed multiplication remains exact");
    require(tkui_motion_sample(&long_transition, UINT32_MAX - 1) == 255,
            "large duration reaches its target");
}

/**
 * @brief Checks for instant changes and channels with equal baseline and target values.
 * @return Returns nothing; zero duration never requires a timer.
 */
static void test_instant_changes(void)
{
    tkui_motion_channel channel = { 19, 71, UINT32_MAX, 0 };
    require(tkui_motion_sample(&channel, 0) == 71, "zero duration ignores previous value and time");
    require(!tkui_motion_retarget(&channel, 200, 0, 17), "instant change requests no frames");
    require(channel.from == 200 && channel.target == 200 && channel.duration == 0,
            "instant change settles new value");
    require(!tkui_motion_retarget(&channel, 200, TKUI_HOVER_DURATION_MS, 18),
            "equal settled target stays idle");
    require(tkui_motion_retarget(&channel, 0, TKUI_PRESS_DURATION_MS, 19),
            "settled channel can start again");
    require(!tkui_motion_retarget(&channel, 255, 0, 29),
            "instant update interrupts a running channel");
    require(tkui_motion_sample(&channel, 30) == 255,
            "interrupted channel reports immediate target");
}

/**
 * @brief Runs independent checks of transition arithmetic.
 * @return 0 for success or 1 for breach of contract.
 */
int main(void)
{
    test_sampling();
    test_retargeting();
    test_wrapping_and_large_duration();
    test_instant_changes();
    return failures ? 1 : 0;
}
