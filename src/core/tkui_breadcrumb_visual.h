/** @file tkui_breadcrumb_visual.h @brief Common colors of navigation path points. */
#ifndef TACTIK_CORE_BREADCRUMB_VISUAL_H
#define TACTIK_CORE_BREADCRUMB_VISUAL_H
#include "tkui_theme.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Allowed RGB colors of one item without ownership of resources. */
typedef struct tkui_breadcrumb_colors
{
    tkui_color fill, border, text;
} tkui_breadcrumb_colors;

/**
 * @brief Calculates the soft states of the path using common native and SDL formulas.
 * @param theme Borrowed valid topic, not NULL.
 * @param style Borrowed valid style, not NULL.
 * @param background RGB surfaces, already resolved backend with HC accounting.
 * @param high_contrast A non-zero value gives priority to system colors.
 * @param enabled Total accessibility of the site and ancestors.
 * @param hover Guidance degree from 0 to 255.
 * @param pressed Pressure range from 0 to 255.
 * @return Palette; available semantic text has a contrast of 4.5:1, clear style colors are
 *     preserved outside HC, disabled uses muted.
 */
tkui_breadcrumb_colors tkui_core_breadcrumb_colors(const tkui_theme *theme,
                                                   const tkui_style *style,
                                                   tkui_color background,
                                                   int high_contrast,
                                                   int enabled,
                                                   int hover,
                                                   int pressed);
#ifdef __cplusplus
}
#endif
#endif
