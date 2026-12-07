/** @file tkui_choice_visual.h @brief Common palette and compact geometry Checkbox/Radio. */
#ifndef TACTIK_CORE_CHOICE_VISUAL_H
#define TACTIK_CORE_CHOICE_VISUAL_H
#include "tkui_theme.h"
#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Enabled backend settings; background — the actual background of the entire line. */
typedef struct tkui_choice_appearance
{
    const tkui_theme *theme;
    const tkui_style *style;
    tkui_color background;
    int enabled, checked, high_contrast, invalid;
} tkui_choice_appearance;

/** @brief Semantic RGB color indicator and caption without renderer resources. */
typedef struct tkui_choice_colors
{
    tkui_color fill, border, mark, text;
} tkui_choice_colors;

/** @brief Common semi-open physical areas of the indicator and full line of text. */
typedef struct tkui_choice_placement
{
    tkui_core_rect indicator, text;
} tkui_choice_placement;

/**
 * @brief Calculates Checkbox/Radio colors with pressed after hover and system HC theme priority.
 * @param appearance The borrowed valid snapshot from theme/style is not NULL.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return RGB palette; semantic text/mark has contrast 4.5:1, enabled border — 3:1.
 * @note In normal mode, explicit TEXT/BORDERs are preserved; disabled has no contrast threshold.
 */
tkui_choice_colors tkui_core_choice_colors(const tkui_choice_appearance *appearance,
                                           int hover,
                                           int pressed);

/**
 * @brief Places the indicator on the left and keeps the full text height in a compact line.
 * @param bounds Borrowed rect with width/height 0..INT_MAX; not NULL.
 * @param padding Non-negative physical indentation; reduced if space is limited.
 * @param indicator_size The non-negative desired side of the indicator in pixels.
 * @param text_height Non-negative full font metric; 0 preserves the previous native layout.
 * @param gap The non-negative space between the indicator and the text in pixels.
 * @param result Requires atomic output; allows intersection with bounds.
 * @return 1 for success, including empty fields; 0 for invalid arguments/overflow.
 */
int tkui_core_choice_layout(const tkui_core_rect *bounds,
                            int padding,
                            int indicator_size,
                            int text_height,
                            int gap,
                            tkui_choice_placement *result);

#ifdef __cplusplus
}
#endif
#endif
