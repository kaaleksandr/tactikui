/** @file tkui_toggle_visual.h @brief Common geometry and ToggleSwitch palette without windows. */
#ifndef TACTIK_CORE_TOGGLE_VISUAL_H
#define TACTIK_CORE_TOGGLE_VISUAL_H
#include "tkui_theme.h"
#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Standard DIP sizes; the backend converts them to physical pixels once. */
enum
{
    TKUI_CORE_TOGGLE_TRACK_WIDTH = 40,
    TKUI_CORE_TOGGLE_TRACK_HEIGHT = 20,
    TKUI_CORE_TOGGLE_THUMB_INSET = 4,
    TKUI_CORE_TOGGLE_FOCUS_MARGIN = 3,
    TKUI_CORE_TOGGLE_CONTENT_GAP = 12,
    TKUI_CORE_TOGGLE_HEADER_GAP = 8
};

/** @brief Borrowed layout snapshot; background — the actual background of the parent. */
typedef struct tkui_toggle_appearance
{
    const tkui_theme *theme;
    const tkui_style *style;
    tkui_color background;
    int enabled, high_contrast, invalid;
} tkui_toggle_appearance;

/** @brief RGB palette of track, runner and both captions. */
typedef struct tkui_toggle_colors
{
    tkui_color fill, border, thumb, thumb_border, text;
} tkui_toggle_colors;

/** @brief Physical dimensions are non-negative; on_amount 0..255 specifies the position of the runner. */
typedef struct tkui_toggle_layout_input
{
    tkui_core_rect bounds;
    int padding, font_height;
    int track_width, track_height, thumb_inset, focus_margin, content_gap, header_gap;
    int has_header, has_content, on_amount;
} tkui_toggle_layout_input;

/** @brief Semi-open physical areas; empty areas are allowed if space is limited. */
typedef struct tkui_toggle_placement
{
    tkui_core_rect header, track, thumb, content, focus;
} tkui_toggle_placement;

/**
 * @brief Calculates the track and runner palette, keeping the style out of HC and priority validation.
 * @param appearance The borrowed valid snapshot from theme/style is not NULL.
 * @param on_amount Inclusion ratio 0..255; supports state change during transition.
 * @param hover Guidance ratio 0..255.
 * @param pressed Click rate 0..255, applied after hover.
 * @return RGB palette; available text has 4.5:1, semantic border/thumb_border — 3:1.
 */
tkui_toggle_colors tkui_core_toggle_colors(const tkui_toggle_appearance *appearance,
                                           int on_amount,
                                           int hover,
                                           int pressed);

/**
 * @brief Places the header, track, runner, focus and caption with reduced tight padding.
 * @param input Borrowed snapshot; not NULL, width/height bounds 0..INT_MAX.
 * @param result Atomic output required; allows intersection with input.
 * @return 1 for success, including empty areas; 0 for incorrect size/share without writing.
 */
int tkui_core_toggle_layout(const tkui_toggle_layout_input *input, tkui_toggle_placement *result);

#ifdef __cplusplus
}
#endif
#endif
