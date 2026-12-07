/**
 * @file tkui_raster.h
 * @brief Common CPU rendering of smoothed shapes without windowing and memory allocation.
 */
#ifndef TACTIK_CORE_RASTER_H
#define TACTIK_CORE_RASTER_H

#include "tkui_widget_state.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Borrowing image from top to bottom with semi-open cut-off area.
 * @note width/height are 1..32767; stride_pixels are not less than width. The owner provides a
 * minimum of (height-1)*stride_pixels+width available uint32_t. alpha is 0 for DIB or
 * 0xFF000000 for an opaque SDL framebuffer. Input colors use the younger 24 bits of RGB; the
 * older byte is set to alpha. Drawing does not read or change pixels outside the intersection
 * of the clip with the image.
 */
typedef struct tkui_raster_surface
{
    uint32_t *pixels;
    int width, height;
    size_t stride_pixels;
    tkui_core_rect clip;
    uint32_t alpha;
} tkui_raster_surface;

/**
 * @brief Fills the allowed area of the surface with one color without smoothing.
 * @param surface Borrowed variable framebuffer; NULL and incorrect sizes are rejected.
 * @param color RGB color; the older byte is ignored and replaced by surface->alpha.
 * @return 1 for success, including empty clip; 0 for incorrect surface without pixel change.
 */
int tkui_raster_fill(tkui_raster_surface *surface, uint32_t color);

/**
 * @brief Draws a rounded rectangle with a one-pixel frame and a 4x4 sample.
 * @param surface Borrowed variable framebuffer; not NULL.
 * @param shape Full geometry before the cut-off; non-NULL, strictly positive dimensions.
 * Boundaries allow all int32_t, including wide scroll columns; completely invisible shape is
 * omitted.
 * @param fill The inner fill color is RGB; the older byte is replaced by surface->alpha.
 * @param border The RGB color of the border; the older byte is replaced by surface->alpha.
 * @param radius The radius in physical pixels; limited from 0 to half the smaller side and a
 * maximum of 32767, preserving an accurate integer sampling.
 * @return 1 for success, including empty intersection; 0 for false arguments without writing.
 * @note For a one-pixel side, the fill of the original Windows renderer is retained.
 */
int tkui_raster_box(tkui_raster_surface *surface,
                    const tkui_core_rect *shape,
                    uint32_t fill,
                    uint32_t border,
                    int radius);

/**
 * @brief Draws a rounded surface with a vertical light gradient in one pass.
 * @param surface Borrowed framebuffer; not NULL, requirements as tkui_raster_box.
 * @param shape Full geometry before the cut-off; not NULL, positive int32_t dimensions.
 * @param top RGB fills the top row; the older byte is replaced by the alpha surface.
 * @param bottom RGB fills the bottom row; for height one pixel top is used.
 * @param border RGB fixed frame thickness one physical pixel.
 * @param radius The radius in physical pixels; limited as in tkui_raster_box.
 * @return 1 for success, including empty clip; 0 for failure without pixel change.
 * @note The color is bound to the full geometry, so partial redrawing does not change the gradient.
 */
int tkui_raster_box_gradient(tkui_raster_surface *surface,
                             const tkui_core_rect *shape,
                             uint32_t top,
                             uint32_t bottom,
                             uint32_t border,
                             int radius);

/**
 * @brief Draws a circle with a one-pixel border, center in the shape and diameter of the smaller side.
 * @param surface Borrowed variable framebuffer; not NULL.
 * @param shape Full geometry before the cut-off; non-NULL, width/height 1..32767, position in
 * the int32_t range. A non-rectangular circle does not stretch into an ellipse.
 * @param fill The inner fill color is RGB; the older byte is replaced by surface->alpha.
 * @param border The RGB color of the border; the older byte is replaced by surface->alpha.
 * @return 1 for success, including empty intersection; 0 for false arguments without writing.
 */
int tkui_raster_circle(tkui_raster_surface *surface,
                       const tkui_core_rect *shape,
                       uint32_t fill,
                       uint32_t border);

#ifdef __cplusplus
}
#endif
#endif
