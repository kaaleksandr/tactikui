/** @file tkui_raster_arc_internal.h @brief Prepared a general sample for the SDK of the layer caches. */
#ifndef TACTIK_CORE_RASTER_ARC_INTERNAL_H
#define TACTIK_CORE_RASTER_ARC_INTERNAL_H
#include "tkui_raster_arc.h"

/** @brief Fixed directions and circles; the int64 center preserves the extreme coordinates. */
typedef struct tkui_raster_arc_geometry
{
    tkui_core_rect bounds;
    int64_t center_x, center_y, outer_squared, inner_squared, cap_squared;
    int outer, inner, sweep, start_x, start_y, end_x, end_y;
    int cap_start_x, cap_start_y, cap_end_x, cap_end_y;
} tkui_raster_arc_geometry;

/**
 * @brief Prepares constant circles and rounded ends before bypassing the framebuffer.
 * @param ring Borrowing square 3..32767 physical pixels; not NULL.
 * @param stroke Thickness 1..diameter/2 pixels.
 * @param start Arbitrary angle int in tenths of degrees, zero up.
 * @param sweep Arc length 0..3600 tenths of a degree clockwise.
 * @param result Requires independent output; bytes are saved if it fails.
 * @return 1 on success, otherwise 0; no memory is allocated, direction is counted once.
 */
int tkui_raster_arc_prepare(
    const tkui_core_rect *ring, int stroke, int start, int sweep, tkui_raster_arc_geometry *result);

/**
 * @brief Reads the overall pixel coverage for the framebuffer or Windows renderer cache.
 * @param geometry Borrowing valid prepared constants; not NULL.
 * @param x The horizontal int32 coordinate of the physical pixel.
 * @param y The vertical int32 coordinate of the physical pixel.
 * @return Active in bits 0..4 and track in bits 5..9; sum 0..16, outside ring zero.
 */
uint16_t tkui_raster_arc_sample(const tkui_raster_arc_geometry *geometry, int x, int y);
#endif
