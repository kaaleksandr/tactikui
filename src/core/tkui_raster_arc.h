/** @file tkui_raster_arc.h @brief The overall CPU drawing of the ring and the arc with rounded ends. */
#ifndef TACTIK_CORE_RASTER_ARC_H
#define TACTIK_CORE_RASTER_ARC_H
#include "tkui_raster.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Draws a circular scale with a 4x4 sample without overlaying the active arc on the track.
 * @param surface Borrowed variable framebuffer; not NULL, clip is active.
 * @param ring Borrowed square with a diameter of 3..32767 physical pixels; not NULL. Position
 * allows all int32_t, the drawing retains full geometry when cropped.
 * @param stroke Thickness 1..diameter/2 physical pixels.
 * @param start The beginning of the arc in tenths of a degree, arbitrary int; zero pointing up.
 * @param sweep Length clockwise 0..3600 tenths of a degree; 0 leaves only track.
 * @param active The color of the active arc RGB; the older byte is replaced by surface->alpha.
 * @param track The color of the remaining ring is RGB; the older byte is replaced by surface->alpha.
 * @return 1 for success, including empty intersection; 0 for false arguments without writing.
 */
int tkui_raster_arc(tkui_raster_surface *surface,
                    const tkui_core_rect *ring,
                    int stroke,
                    int start,
                    int sweep,
                    uint32_t active,
                    uint32_t track);

#ifdef __cplusplus
}
#endif
#endif
