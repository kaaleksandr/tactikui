/** @file tkui_spinner_visual.h @brief Common geometry and palette of the circle indicator. */
#ifndef TACTIK_CORE_SPINNER_VISUAL_H
#define TACTIK_CORE_SPINNER_VISUAL_H
#include "tkui_progress_visual.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Physical dimensions; stroke=0 selects thickness by diameter, phase is set in ms. */
typedef struct tkui_spinner_layout_input
{
    tkui_core_rect bounds;
    int padding, stroke;
    int minimum, maximum, value, indeterminate;
    uint32_t phase;
} tkui_spinner_layout_input;

/** @brief The square of the ring and the angles in tenths of degrees; stroke=0 means invisible small size. */
typedef struct tkui_spinner_placement
{
    tkui_core_rect ring;
    int stroke, start, sweep;
} tkui_spinner_placement;

/** @brief The color of the active arc and the remaining ring. */
typedef struct tkui_spinner_colors
{
    tkui_color active, track;
} tkui_spinner_colors;

/**
 * @brief Approximates direction without CRT with smooth interpolation of ten degrees.
 * @param angle Arbitrary angle int in tenths of a degree, given by modulo 3600.
 * @return Sinus in scale 16384, from -16384 to 16384; state unchanged.
 */
int tkui_core_spinner_sine(int angle);

/**
 * @brief Centers the circle and calculates the arc of progress or continuous waiting.
 * @param input Borrowed image; not NULL, sizes bounds 0..INT_MAX, padding/stroke >=0.
 * Minimum..maximum range is inclusive, value is limited by it, phase is normalized.
 * @param result Atomic output required; alias input allowed, no memory allocated.
 * @return 1 on success, including invisible diameter less than three; 0 saves the result bytes.
 */
int tkui_core_spinner_layout(const tkui_spinner_layout_input *input,
                             tkui_spinner_placement *result);

/**
 * @brief Selects semantic colors with the user TEXT/BORDER saved outside HC.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param background Real background RGB ring to soften the disabled track.
 * @param high_contrast A non-zero value gives priority to the system theme colors.
 * @param enabled A non-zero value includes accent/TEXT, zero selects muted.
 * @return Independent RGB palette without resources and argument changes.
 */
tkui_spinner_colors tkui_core_spinner_colors(const tkui_theme *theme,
                                             const tkui_style *style,
                                             tkui_color background,
                                             int high_contrast,
                                             int enabled);

#ifdef __cplusplus
}
#endif
#endif
