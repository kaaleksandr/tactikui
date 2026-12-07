/** @file tkui_slider_input.c @brief Numeric input of slider without callback and window capture. */
#include "tkui_slider_input.h"
#include <limits.h>

/**
 * @brief Checks the borrowed snapshot of the numeric input.
 * @param input A snapshot without ownership or NULL.
 * @return 1 for the allowed range, steps and value; otherwise 0.
 */
static int slider_input_valid(const tkui_slider_input *input)
{
    return input && input->minimum <= input->maximum && input->value >= input->minimum &&
           input->value <= input->maximum && input->single_step >= 0 && input->page_step >= 0 &&
           input->interval >= 0;
}

/**
 * @brief Calculates the accepted command independently of the platform and event handlers.
 * @param input A valid borrowed snapshot or NULL for a refusal.
 * @param command Direction/size of step or transition to inclusion limit.
 * @return New valid value; invalid arguments retain value, NULL returns 0.
 */
int tkui_core_slider_command_value(const tkui_slider_input *input, tkui_slider_command command)
{
    int value, direction = 0, page = 0, first, end, snapping;
    int64_t next;
    if (!slider_input_valid(input))
    {
        return input ? input->value : 0;
    }
    value = input->value;
    switch (command)
    {
        case TKUI_SLIDER_PREVIOUS:
        case TKUI_SLIDER_NEXT:
            direction = command == TKUI_SLIDER_PREVIOUS ? -1 : 1;
            break;
        case TKUI_SLIDER_PAGE_PREVIOUS:
        case TKUI_SLIDER_PAGE_NEXT:
            direction = command == TKUI_SLIDER_PAGE_PREVIOUS ? -1 : 1;
            page = 1;
            break;
        case TKUI_SLIDER_FIRST:
            value = input->minimum;
            break;
        case TKUI_SLIDER_LAST:
            value = input->maximum;
            break;
        default:
            return value;
    }
    if (direction)
    {
        if (input->reversed)
        {
            direction = -direction;
        }
        next = (int64_t)value + direction * (int64_t)(page ? input->page_step : input->single_step);
        value = next < input->minimum ? input->minimum
                                      : (next > input->maximum ? input->maximum : (int)next);
    }
    tkui_core_slider_model_bounds(input->ticks, input->minimum, input->maximum, &first, &end);
    snapping = input->snap && (first < end || input->interval > 0);
    if (snapping)
    {
        if (direction && !page)
        {
            value = tkui_core_slider_model_adjacent(input->ticks,
                                                    input->minimum,
                                                    input->maximum,
                                                    input->value,
                                                    input->interval,
                                                    direction);
        }
        else
        {
            value = tkui_core_slider_model_snap(
                input->ticks, input->minimum, input->maximum, value, input->interval, 1);
            if ((direction > 0 && value <= input->value) ||
                (direction < 0 && value >= input->value))
            {
                /* Even a short Page step should not get stuck on the current hitch. */
                value = tkui_core_slider_model_adjacent(input->ticks,
                                                        input->minimum,
                                                        input->maximum,
                                                        input->value,
                                                        input->interval,
                                                        direction);
            }
        }
    }
    return value;
}

/**
 * @brief Converts any screen coordinate without overflowing int differences.
 * @param input A borrowed snapshot without ownership; NULL returns 0.
 * @param placement Borrowing geometry with permitted axis length; not NULL.
 * @param x The horizontal coordinate int in physical pixels.
 * @param y The vertical coordinate int in physical pixels.
 * @return Restricted and bound value; incorrect input saves input->value.
 */
int tkui_core_slider_point_value(const tkui_slider_input *input,
                                 const tkui_slider_placement *placement,
                                 int x,
                                 int y)
{
    int value;
    int64_t span, position;
    if (!slider_input_valid(input) || !placement)
    {
        return input ? input->value : 0;
    }
    span = (int64_t)placement->axis_end - placement->axis_start;
    if (span < 0 || span > INT_MAX)
    {
        return input->value;
    }
    position =
        placement->vertical ? (int64_t)placement->axis_end - y : (int64_t)x - placement->axis_start;
    if (input->reversed && span > 0)
    {
        position = span - position;
    }
    if (span <= 0 || position <= 0 || input->minimum == input->maximum)
    {
        value = input->minimum;
    }
    else if (position >= span)
    {
        value = input->maximum;
    }
    else
    {
        uint64_t range = (uint64_t)((int64_t)input->maximum - input->minimum);
        uint64_t offset = (range * (uint64_t)position + (uint64_t)span / 2) / (uint64_t)span;
        value = (int)((int64_t)input->minimum + (int64_t)offset);
    }
    return tkui_core_slider_model_snap(
        input->ticks, input->minimum, input->maximum, value, input->interval, input->snap);
}
