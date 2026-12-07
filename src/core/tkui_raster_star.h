/** @file tkui_raster_star.h @brief A general sample of the contour and fractional fill of the 4x4 star. */
#ifndef TACTIK_CORE_TKUI_RASTER_STAR_H
#define TACTIK_CORE_TKUI_RASTER_STAR_H
#include "tkui_raster_marks.h"

/** @brief One-star constants in eighths of a pixel, without memory and OS resources. */
typedef struct tkui_star_shape
{
    tkui_raster_point outer[10], inner[10];
    int has_inner;
    double limit;
} tkui_star_shape;

/** @brief Intersections of four substrings with an outer/inner contour. */
typedef struct tkui_star_row
{
    int outer[4][10], inner[4][10], outer_count[4], inner_count[4];
} tkui_star_row;

#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Prepares the previous geometry of the native star with MulDiv rounding.
 * @param size The side of the square is 1..32767 physical pixels.
 * @param stroke Outline thickness 1..32767 physical pixels.
 * @param fraction Final fill percentage 0..1.
 * @param shape Mandatory exit, saved in case of error.
 * @return 1 on success, otherwise 0; no memory is allocated.
 */
int tkui_raster_star_prepare(int size, int stroke, double fraction, tkui_star_shape *shape);
/**
 * @brief Calculates the intersections of a row once for all its pixels.
 * @param shape Geometry after successful prepare, not NULL.
 * @param y The local row number 0..32766 relative to the full square.
 * @param row Required output of intersections, not NULL.
 * @return Returns nothing; the coordinates are not dependent on the dirty clip.
 */
void tkui_raster_star_row(const tkui_star_shape *shape, int y, tkui_star_row *row);
/**
 * @brief Counts non-intersecting fill and outline layers of one pixel.
 * @param shape Geometry after successful prepare, not NULL.
 * @param row Intersections of the current row, not NULL.
 * @param x The local column number 0..32766 relative to the full square.
 * @param fill Required output of the coating 0..16.
 * @param border Output of the contour covering must be 0..16; the sum with fill is not greater than 16.
 * @return Returns nothing; the blank part of the star retains the original background.
 */
void tkui_raster_star_samples(
    const tkui_star_shape *shape, const tkui_star_row *row, int x, int *fill, int *border);
/**
 * @brief Draws a star with a 4x4 general sample without allocations.
 * @param surface Borrowed framebuffer with valid clip, not NULL.
 * @param star A full square in physical pixels with a side of 1..32767, not NULL.
 * @param stroke Outline thickness 1..32767 pixels.
 * @param fraction Final fill percentage 0..1.
 * @param fill Fill color is RGB.
 * @param border Outline color RGB.
 * @return 1 on success, including empty clip, otherwise 0 without recording pixels.
 */
int tkui_raster_star(tkui_raster_surface *surface,
                     const tkui_core_rect *star,
                     int stroke,
                     double fraction,
                     tkui_color fill,
                     tkui_color border);
#ifdef __cplusplus
}
#endif
#endif
