/** @file tkui_slider_input.h @brief Portable keyboard commands and coordinate input slider. */
#ifndef TACTIK_CORE_SLIDER_INPUT_H
#define TACTIK_CORE_SLIDER_INPUT_H
#include "tkui_slider_model.h"
#include "tkui_slider_visual.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Logic commands; arrows and Page are not dependent on window virtual codes. */
typedef enum tkui_slider_command
{
    TKUI_SLIDER_PREVIOUS,
    TKUI_SLIDER_NEXT,
    TKUI_SLIDER_PAGE_PREVIOUS,
    TKUI_SLIDER_PAGE_NEXT,
    TKUI_SLIDER_FIRST,
    TKUI_SLIDER_LAST
} tkui_slider_command;

/** @brief Borrowed snapshot; ticks can be NULL, steps and interval are non-negative. */
typedef struct tkui_slider_input
{
    const tkui_slider_model *ticks;
    int minimum, maximum, value;
    int single_step, page_step, interval, snap, reversed;
} tkui_slider_input;

/**
 * @brief Calculates the keyboard value with saturation, reversed and binding to the cutoffs.
 * @param input Not NULL; borrowed snapshot, minimum<=maximum, value within range,
 * steps/interval >=0; snap/reversed are treated as a bool. Model does not change.
 * @param command A logical command; FIRST/LAST are not flagged reversed.
 * @return A value in the range; wrong snapshot/command saves input->value, NULL returns 0. Page
 * guarantees to move to the next marker if the nearest binding cancels the step.
 */
int tkui_core_slider_command_value(const tkui_slider_input *input, tkui_slider_command command);

/**
 * @brief Converts the pointer coordinate to a value with half rounding up and snapping.
 * @param input Not NULL; borrowed valid snapshot of range and intercepts without ownership.
 * @param placement Not NULL, geometry of general layout; axis_end>=axis_start, length <=INT_MAX.
 * @param x An arbitrary physical coordinate int on the horizontal may be outside bounds.
 * @param y An arbitrary int physical coordinate vertically, may be outside bounds.
 * @return A value in the range; an empty axis returns a minimum before snapping. Invalid
 * snapshot/geometry saves input->value; NULL input returns 0. No allocations, events, or state
 * changes.
 */
int tkui_core_slider_point_value(const tkui_slider_input *input,
                                 const tkui_slider_placement *placement,
                                 int x,
                                 int y);

#ifdef __cplusplus
}
#endif
#endif
