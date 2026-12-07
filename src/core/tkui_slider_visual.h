/** @file tkui_slider_visual.h @brief Adjustable dimensions and geometry of the slider. */
#ifndef TACTIK_CORE_SLIDER_VISUAL_H
#define TACTIK_CORE_SLIDER_VISUAL_H
#include "tkui_progress_visual.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Borrowing image; all dimensions are physical, non-negative, without ownership. */
typedef struct tkui_slider_layout_input
{
    tkui_core_rect bounds;
    int minimum, maximum, value;
    int vertical, reversed, tick_placement, ticks_visible;
    int label_width, font_height, label_count;
    int padding, diameter, thickness;
    int tick_gap, tick_length, label_gap;
    /* The natural size is scaled separately from the sum of the drawing intervals. */
    int preferred_axis, preferred_lane, preferred_tick_reserve, label_spacing;
} tkui_slider_layout_input;

/** @brief The track and runner areas, the axis and the available spaces for drawing captions. */
typedef struct tkui_slider_placement
{
    tkui_core_rect content, track, knob;
    int vertical, diameter, axis_start, axis_end, center;
    int label_extent, font_height, tick_gap, tick_length, label_gap;
} tkui_slider_placement;

/** @brief Borrowed theme/style and actual background; flags are treated as booleans. */
typedef struct tkui_slider_appearance
{
    const tkui_theme *theme;
    const tkui_style *style;
    tkui_color background;
    int enabled, high_contrast, invalid;
} tkui_slider_appearance;

/** @brief RGB palette of track, active area and runner. */
typedef struct tkui_slider_colors
{
    tkui_color track, track_border, active, knob, knob_border;
} tkui_slider_colors;

/** @brief RGB palette for the mark-up, caption and highlight of the current value. */
typedef struct tkui_slider_tick_colors
{
    tkui_color tick, text, selection;
} tkui_slider_tick_colors;

/**
 * @brief Selects common track/run colors with distinguishable border and smooth states.
 * @param appearance Not NULL, borrowed valid image; theme/style not NULL. Background sets the
 * actual surface, system theme is already enabled for high contrast.
 * @param hover_amount Guidance ratio 0..255; input status is updated separately.
 * @param pressed_amount Pressure ratio 0..255; mix after guidance.
 * @return Independent RGB palette without allocations; explicit BACKGROUND/BORDER are kept
 * outside HC, enabled invalid has priority over error borders; disabled uses disabled/muted
 * themes.
 */
tkui_slider_colors tkui_core_slider_colors(const tkui_slider_appearance *appearance,
                                           int hover_amount,
                                           int pressed_amount);

/**
 * @brief Selects the readable caption of the interpolation and soft highlight of the pre-value.
 * @param appearance Not NULL, borrowed valid image; theme/style not NULL.
 * @param selected A non-zero value highlights the current or pre-hitting.
 * @return RGB palette without allocations; system colors are prioritized in HC, plain plain
 * TEXT is preserved; native highlight text is adjusted to a contrast of 4.5:1.
 */
tkui_slider_tick_colors tkui_core_slider_tick_colors(const tkui_slider_appearance *appearance,
                                                     int selected);

/**
 * @brief Measures natural size with saturation of the result at INT_MAX.
 * @param input Not NULL; size >=0, minimum<=maximum, placement 0..3; memory borrowed. Bounds
 * and value are not involved in measurement; vertical/reversed/ticks_visible are treated as
 * bool.
 * @param width Not NULL, width in physical pixels; must not be equal to height.
 * @param height Not NULL, height in physical pixels; outputs should not overlap inputs.
 * @return 1 on success; 0 preserves both outputs on false arguments; no allocations.
 */
int tkui_core_slider_measure(const tkui_slider_layout_input *input, int *width, int *height);

/**
 * @brief Calculates the axis and runner, preserving the full height of the captions in the compact element.
 * @param input Not NULL, borrowed snapshot; size >=0, size bounds 0..INT_MAX, minimum<=maximum,
 * placement 0..3. Value is limited by range; flags are treated as bool.
 * @param result Not NULL, atomic output; overlap with input allowed, no ownership.
 * @return 1 on success, including empty bounds; 0 saves output bytes; no allocations.
 */
int tkui_core_slider_layout(const tkui_slider_layout_input *input, tkui_slider_placement *result);

#ifdef __cplusplus
}
#endif
#endif
