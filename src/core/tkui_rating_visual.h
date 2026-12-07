/** @file tkui_rating_visual.h @brief Common physical metrics and star rating commands. */
#ifndef TACTIK_CORE_TKUI_RATING_VISUAL_H
#define TACTIK_CORE_TKUI_RATING_VISUAL_H
#include "tkui_widget_state.h"

/** @brief Evaluation settings without resources and window system API. */
typedef struct tkui_rating_state
{
    double value, placeholder;
    int maximum, spacing, clear_enabled, read_only, preview;
} tkui_rating_state;

/** @brief Allowed physical metrics; star size already takes font into account. */
typedef struct tkui_rating_layout_input
{
    tkui_core_rect bounds;
    int padding, item_size, spacing, maximum, focus_margin, caption_gap;
} tkui_rating_layout_input;

/** @brief Full rectangles before being cut off by the component, including the free space for the focus. */
typedef struct tkui_rating_placement
{
    tkui_core_rect stars, caption, focus;
    int item_size, spacing;
} tkui_rating_placement;

/** @brief User input commands; keybindings are done by the backend. */
typedef enum tkui_rating_command
{
    TKUI_RATING_PREVIOUS,
    TKUI_RATING_NEXT,
    TKUI_RATING_FIRST,
    TKUI_RATING_LAST,
    TKUI_RATING_CLEAR,
    TKUI_RATING_TOGGLE
} tkui_rating_command;

#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Initializes the evaluation without allocating memory.
 * @param state A resourceless, non-NULL, modifiable record.
 * @return Returns nothing; five stars, spacing=4 DIP, value/placeholder/preview=-1.
 */
void tkui_core_rating_init(tkui_rating_state *state);
/**
 * @brief Tests numerical evaluation without dependence on the mathematical library.
 * @param value -1 or a finite number in (0, maximum].
 * @param maximum Limit 1..100.
 * @return 1 for allowed arguments, otherwise 0; NaN and infinities are rejected.
 */
int tkui_core_rating_value_valid(double value, int maximum);
/**
 * @brief Apply the command to the current value without changing the state.
 * @param state Verified settings of 1..100 stars with a valid value, not NULL.
 * @param command Valid command; unknown retains value.
 * @return The new evaluation is -1 or integer 1..maximum; read_only retains the previous fractional evaluation.
 */
double tkui_core_rating_command_value(const tkui_rating_state *state, tkui_rating_command command);
/**
 * @brief Calculates stars, caption and focus, reducing vertical padding when crowded.
 * @param input Physical sizes 0..32767, maximum=1..100; bounds are ordered, not NULL.
 * @param result Required output, saved on error; does not intersect with input.
 * @return OK or ARGUMENT if the size is incorrect or the coordinates are beyond int32_t.
 */
tkui_status tkui_core_rating_layout(const tkui_rating_layout_input *input,
                                    tkui_rating_placement *result);
/**
 * @brief Finds a star by the pointer coordinate, including the space after it.
 * @param placement Verified geometry from layout, not NULL.
 * @param bounds Component boundary to cut off, not NULL.
 * @param maximum Number of stars 1..100.
 * @param x The physical X coordinate of the client.
 * @param y The physical Y coordinate of the client.
 * @return Number 1..maximum or -1 outside the available range.
 */
int tkui_core_rating_hit(const tkui_rating_placement *placement,
                         const tkui_core_rect *bounds,
                         int maximum,
                         int x,
                         int y);
#ifdef __cplusplus
}
#endif
#endif
