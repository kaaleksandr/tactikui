/** @file tkui_number_visual.h @brief Uniform semantic colors of NumberBox. */
#ifndef TACTIK_CORE_TKUI_NUMBER_VISUAL_H
#define TACTIK_CORE_TKUI_NUMBER_VISUAL_H
#include "tkui_theme.h"
#include "tkui_raster.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A non-master snapshot of the already resolved topic and the field availability. */
typedef struct tkui_number_appearance
{
    const tkui_theme *theme;
    const tkui_style *style;
    int enabled, high_contrast, invalid;
} tkui_number_appearance;

/** @brief The field colors either separate step button, RGB without backend resources. */
typedef struct tkui_number_colors
{
    tkui_color fill, text, border;
} tkui_number_colors;

/** @brief Spin button metrics in physical pixels; values 0..32767, thickness from 1. */
typedef struct tkui_number_button_metrics
{
    int inset, radius, arrow_size, thickness;
} tkui_number_button_metrics;

/**
 * @brief Selects the background, text and border of the number field.
 * @param appearance Borrowed valid snapshot; theme/style and pointer itself are not NULL.
 * @return RGB palette; disabled suppresses custom background/text, HC suppresses all style,
 * available error takes precedence over own frame. Memory is not allocated.
 */
tkui_number_colors tkui_core_number_colors(const tkui_number_appearance *appearance);

/**
 * @brief Calculates the state of the step button on the actual surface of the field or popup.
 * @param appearance Borrowed valid image; theme/style not NULL.
 * @param background Actual RGB background under the button.
 * @param available A non-zero value enables the button with read_only/range limits.
 * @param hover The guidance ratio is 0..255, only applies to the available button.
 * @param pressed Pressure ratio 0..255, mixed after hover.
 * @return RGB fill/text, border equals fill; explicit TEXT is kept outside HC.
 */
tkui_number_colors tkui_core_number_button_colors(const tkui_number_appearance *appearance,
                                                  tkui_color background,
                                                  int available,
                                                  int hover,
                                                  int pressed);

/**
 * @brief Draws a rounded spin knob and smoothed arrows by the common CPU renderer.
 * @param surface Borrowed variable framebuffer, not NULL; clip is saved.
 * @param bounds Ordered physical button boundaries, not NULL; sizes up to 32767.
 * @param colors The allowed button palette, not NULL; fill and text are used.
 * @param metrics Allowed physical sizes, not NULL; checked before writing.
 * @param direction Positive value selects up, otherwise down; ignored by compact.
 * @param compact A non-zero value draws two arrows to open the popup.
 * @return 1 for success, including empty/compact area; 0 for failure without writing.
 */
int tkui_core_number_draw_button(tkui_raster_surface *surface,
                                 const tkui_core_rect *bounds,
                                 const tkui_number_colors *colors,
                                 const tkui_number_button_metrics *metrics,
                                 int direction,
                                 int compact);
#ifdef __cplusplus
}
#endif
#endif
