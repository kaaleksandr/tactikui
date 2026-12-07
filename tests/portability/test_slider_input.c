/** @file test_slider_input.c @brief Commands, snapping and coordinate input of the slider without window. */
#include <tactik/core/tkui_slider_input.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the error regardless of the Release configuration.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; prints an error and increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression once, including the Release build. */
#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Creates a borrowed snapshot of the normal Slider without intersections.
 * @return A snapshot with a range of 0..100, value 50, 1/10 steps and no binding.
 */
static tkui_slider_input sample(void)
{
    tkui_slider_input input;
    memset(&input, 0, sizeof(input));
    input.maximum = 100;
    input.value = 50;
    input.single_step = 1;
    input.page_step = 10;
    return input;
}

/**
 * @brief Checks commands, saturation, step through full int range, and Home/End rules.
 * @return Returns nothing; common commands do not change the source snapshot.
 */
static void commands(void)
{
    tkui_slider_input input = sample(), saved;
    static const int expected[] = { 49, 51, 40, 60, 0, 100 };
    int command;
    saved = input;
    for (command = TKUI_SLIDER_PREVIOUS; command <= TKUI_SLIDER_LAST; ++command)
    {
        CHECK(tkui_core_slider_command_value(&input, (tkui_slider_command)command) ==
              expected[command]);
    }
    CHECK(!memcmp(&input, &saved, sizeof(input)));
    input.reversed = 1;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PREVIOUS) == 51);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_NEXT) == 40);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_FIRST) == 0);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_LAST) == 100);
    input = sample();
    input.minimum = INT_MIN;
    input.maximum = INT_MAX;
    input.single_step = INT_MAX;
    input.page_step = INT_MAX;
    input.value = INT_MIN;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PREVIOUS) == INT_MIN);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == -1);
    input.value = INT_MAX;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == INT_MAX);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PREVIOUS) == 0);
    input.value = 0;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_PREVIOUS) == -INT_MAX);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_NEXT) == INT_MAX);
}

/**
 * @brief Checks the movement of custom/regular tags and the mandatory promotion of Page.
 * @return Returns nothing; the model temporarily holds copies of the captions and is released.
 */
static void snapping(void)
{
    const tkui_slider_tick_utf8 ticks[] = { { 20, "a" }, { 50, "b" }, { 80, "c" } };
    tkui_slider_model model = { 0 };
    tkui_slider_input input = sample();
    CHECK(tkui_core_slider_model_set_ticks(&model, ticks, 3) == TKUI_OK);
    input.ticks = &model;
    input.snap = 1;
    input.page_step = 1;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_FIRST) == 20);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_LAST) == 80);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PREVIOUS) == 20);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == 80);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_PREVIOUS) == 20);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_NEXT) == 80);
    input.value = 80;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == 80);
    input.value = 10;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PREVIOUS) == 10);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == 20);
    input.ticks = NULL;
    input.interval = 30;
    input.value = 90;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == 100);
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_NEXT) == 100);
    input.reversed = 1;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_NEXT) == 60);
    input.minimum = 91;
    input.value = 95;
    input.ticks = &model;
    /* Invisible custom marks do not prevent regular step from the new lower limit. */
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == 91);
    input.interval = 0;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_NEXT) == 94);
    tkui_core_slider_model_dispose(&model);
}

/**
 * @brief Finds the nearest integer value by a full regression of a small range.
 * @param minimum Lower inclusion limit -20..20.
 * @param maximum Upper inclusive limit, not less than minimum and not more than 20.
 * @param position Coordinate on the axis; may be beyond 0..span.
 * @param span Axis length 0..20.
 * @return The nearest value; a tie selects the greater, an empty axis selects the minimum.
 */
static int point_reference(int minimum, int maximum, int position, int span)
{
    int value, best = minimum, distance = INT_MAX;
    if (!span)
    {
        return minimum;
    }
    for (value = minimum; value <= maximum; ++value)
    {
        int error = (value - minimum) * span - position * (maximum - minimum);
        error = error < 0 ? -error : error;
        if (error <= distance)
        {
            best = value;
            distance = error;
        }
    }
    return best;
}

/**
 * @brief Compares the coordinate input with the selectable oracle for both orientations and reversed.
 * @return Returns nothing; covers degenerate scales and coordinates outside bounds.
 */
static void points(void)
{
    tkui_slider_input input = sample();
    tkui_slider_placement placement;
    int range, span, point, flags;
    memset(&placement, 0, sizeof(placement));
    input.minimum = -10;
    for (range = 0; range <= 20; ++range)
    {
        input.maximum = input.minimum + range;
        input.value = input.minimum;
        for (span = 0; span <= 20; ++span)
        {
            placement.axis_start = -15;
            placement.axis_end = placement.axis_start + span;
            for (point = -3; point <= span + 3; ++point)
            {
                for (flags = 0; flags < 4; ++flags)
                {
                    int x = placement.axis_start + point;
                    int y = placement.axis_end - point;
                    placement.vertical = flags & 1;
                    input.reversed = flags & 2;
                    CHECK(tkui_core_slider_point_value(&input, &placement, x, y) ==
                          point_reference(input.minimum,
                                          input.maximum,
                                          input.reversed && span ? span - point : point,
                                          span));
                }
            }
        }
    }
    input = sample();
    input.minimum = INT_MIN;
    input.maximum = INT_MAX;
    placement.axis_start = -1;
    placement.axis_end = 1;
    placement.vertical = 0;
    CHECK(tkui_core_slider_point_value(&input, &placement, 0, 0) == 0);
    CHECK(tkui_core_slider_point_value(&input, &placement, INT_MIN, 0) == INT_MIN);
    CHECK(tkui_core_slider_point_value(&input, &placement, INT_MAX, 0) == INT_MAX);
    input.reversed = 1;
    CHECK(tkui_core_slider_point_value(&input, &placement, INT_MIN, 0) == INT_MAX);
    CHECK(tkui_core_slider_point_value(&input, &placement, INT_MAX, 0) == INT_MIN);
    placement.axis_start = INT_MIN;
    placement.axis_end = -1;
    input.reversed = 0;
    CHECK(tkui_core_slider_point_value(&input, &placement, INT_MAX, 0) == INT_MAX);
    input.snap = 1;
    input.minimum = 0;
    input.maximum = 100;
    input.value = 50;
    input.interval = 30;
    placement.axis_start = 0;
    placement.axis_end = 100;
    CHECK(tkui_core_slider_point_value(&input, &placement, 45, 0) == 30);
}

/**
 * @brief Checks for rejection of invalid arguments without accessing the model or changing the snapshots.
 * @return Returns nothing; checks for NULL, invalid axis, steps, range, and command.
 */
static void invalid(void)
{
    tkui_slider_input input = sample();
    tkui_slider_placement placement;
    memset(&placement, 0, sizeof(placement));
    CHECK(!tkui_core_slider_command_value(NULL, TKUI_SLIDER_FIRST));
    CHECK(!tkui_core_slider_point_value(NULL, &placement, 0, 0));
    CHECK(tkui_core_slider_point_value(&input, NULL, 0, 0) == 50);
    CHECK(tkui_core_slider_command_value(&input, (tkui_slider_command)100) == 50);
    placement.axis_start = INT_MIN;
    placement.axis_end = INT_MAX;
    CHECK(tkui_core_slider_point_value(&input, &placement, 0, 0) == 50);
    placement.axis_start = 1;
    placement.axis_end = 0;
    CHECK(tkui_core_slider_point_value(&input, &placement, 0, 0) == 50);
    input.single_step = -1;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_LAST) == 50);
    input = sample();
    input.minimum = 1000;
    CHECK(tkui_core_slider_command_value(&input, TKUI_SLIDER_LAST) == 50);
}

/**
 * @brief Runs the Slider pure numeric input checks.
 * @return 0 for success; 1 for saturation, rounding, binding or failure violations.
 */
int main(void)
{
    commands();
    snapping();
    points();
    invalid();
    return failures ? 1 : 0;
}
