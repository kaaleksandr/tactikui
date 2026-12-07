/** @file tkui_picker_visual.h @brief The common palette for date/time drop-downs and ComboBoxes. */
#ifndef TACTIK_CORE_PICKER_VISUAL_H
#define TACTIK_CORE_PICKER_VISUAL_H
#include "tkui_theme.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Palette settings checked; system HC colors are already enabled in theme. */
typedef struct tkui_picker_appearance
{
    const tkui_theme *theme;
    const tkui_style *style;
    int enabled, high_contrast, invalid, has_value, open;
} tkui_picker_appearance;

/** @brief RGB color of the surface, text/fill, arrows and borders of the field. */
typedef struct tkui_picker_colors
{
    tkui_color fill, text, arrow, border;
} tkui_picker_colors;

/**
 * @brief Selects the colors of the drop-down box with common status and style priorities.
 * @param appearance Borrowed valid snapshot from theme/style, all pointers not NULL.
 * @param hover Guidance ratio 0..255.
 * @param pressed Click rate 0..255; mixed after hover.
 * @return RGB palette without resources. Disabled suppresses custom background/text, HC – all
 *     style. Available text without explicit TEXT has a contrast of 4.5:1; border without
 *     explicit BORDER – 3:1. Validation has priority over BORDER. Memory is not allocated,
 *     state is not changed.
 */
tkui_picker_colors tkui_core_picker_colors(const tkui_picker_appearance *appearance,
                                           int hover,
                                           int pressed);
#ifdef __cplusplus
}
#endif
#endif
