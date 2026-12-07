/** @file tkui_progress_visual.h @brief Common geometry and palette of the runway. */
#ifndef TACTIK_CORE_PROGRESS_VISUAL_H
#define TACTIK_CORE_PROGRESS_VISUAL_H
#include "tkui_theme.h"
#include "tkui_widget_state.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Physical dimensions; bounds have width/height 0..INT_MAX. */
typedef struct tkui_progress_layout_input
{
    tkui_core_rect bounds;
    int padding, font_height, track_thickness, radius;
    int minimum, maximum, value;
    int show_text, indeterminate;
    uint32_t phase;
} tkui_progress_layout_input;

/** @brief Semi-open areas of the lane; empty fill is allowed at zero progress. */
typedef struct tkui_progress_placement
{
    tkui_core_rect track, active;
    int radius, percentage;
} tkui_progress_placement;

/** @brief Path/fill colors and separate text above each surface. */
typedef struct tkui_progress_colors
{
    tkui_color track, border, fill, on_track, on_fill;
} tkui_progress_colors;

/**
 * @brief Rounds the fraction of a value to a positive range without overflowing int.
 * @param minimum The lower inclusion limit, including INT_MIN.
 * @param maximum Upper inclusion limit, including INT_MAX; not less than minimum.
 * @param value A value; out of range is limited to the nearest limit.
 * @param extent Non-negative physical length up to INT_MAX.
 * @return Length 0..extent with half rounding up; 0 for empty/invalid range.
 */
int tkui_core_progress_value_pixels(int minimum, int maximum, int value, int extent);

/**
 * @brief Calculates the saved phase of the waiting cycle without dependence on the SDK timer.
 * @param phase The retained phase in milliseconds, given by modulo 1600.
 * @param started Monotonic start time by module 2^32 milliseconds.
 * @param active A non-zero value takes into account the elapsed time, zero preserves the phase.
 * @param now Monotonic time; active interval from started must be shorter than 2^32ms.
 * @return Phase 0..1599 ms; transition through overflow now correct for short interval.
 */
uint32_t tkui_core_progress_phase(uint32_t phase, uint32_t started, int active, uint32_t now);

/**
 * @brief Places a compact text bar with a symmetrical 1600 ms wait cycle.
 * @param input Borrowed physical settings; not NULL, sizes are not negative. phase is set in
 * milliseconds and is given by modulo 1600; value may be out of range.
 * @param result Atomic output required; intersection with input allowed.
 * @return 1 for success, including empty fields; 0 for incorrect input without changing the result.
 */
int tkui_core_progress_layout(const tkui_progress_layout_input *input,
                              tkui_progress_placement *result);

/**
 * @brief Selects semantic colors and keeps a distinct style outside high contrast.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param high_contrast A non-zero value gives priority to the system theme colors.
 * @param enabled A non-zero value allows accent, zero uses muted fill.
 * @return RGB palette; text on both surfaces has 4.5:1 without explicit TEXT override.
 */
tkui_progress_colors tkui_core_progress_colors(const tkui_theme *theme,
                                               const tkui_style *style,
                                               int high_contrast,
                                               int enabled);

#ifdef __cplusplus
}
#endif
#endif
