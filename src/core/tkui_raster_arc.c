/** @file tkui_raster_arc.c @brief Portable ring, corner sector and round ends cover. */
#include "tkui_raster_arc_internal.h"
#include "tkui_raster_internal.h"
#include "tkui_spinner_visual.h"
#include <string.h>

/**
 * @brief Checks the square and prepares safe directions with a total accuracy of 0.1 degrees.
 * @param ring Borrowing square 3..32767 pixels; not NULL.
 * @param stroke Positive thickness not more than half the diameter.
 * @param start An angle in tenths of a degree with any sign.
 * @param sweep Longitude clockwise 0..3600 tenths of a degree.
 * @param result Independent mandatory output; not changed on error.
 * @return 1 on success, otherwise 0 without memory allocation or pixel change.
 */
int tkui_raster_arc_prepare(
    const tkui_core_rect *ring, int stroke, int start, int sweep, tkui_raster_arc_geometry *result)
{
    tkui_raster_arc_geometry next = { 0 };
    int64_t diameter;
    int middle, cap;
    if (!ring || !result || sweep < 0 || sweep > 3600)
    {
        return 0;
    }
    diameter = (int64_t)ring->right - ring->left;
    if (diameter < 3 || diameter > RASTER_MAX_DIMENSION ||
        diameter != (int64_t)ring->bottom - ring->top || stroke < 1 || stroke > diameter / 2)
    {
        return 0;
    }
    next.bounds = *ring;
    next.center_x = ((int64_t)ring->left + ring->right) * 4;
    next.center_y = ((int64_t)ring->top + ring->bottom) * 4;
    next.outer = (int)diameter * 4;
    next.inner = next.outer - stroke * 8;
    middle = (next.outer + next.inner) / 2;
    cap = stroke * 4;
    start %= 3600;
    if (start < 0)
    {
        start += 3600;
    }
    next.sweep = sweep;
    next.start_x = tkui_core_spinner_sine(start);
    next.start_y = -tkui_core_spinner_sine(start + 900);
    next.end_x = tkui_core_spinner_sine(start + sweep);
    next.end_y = -tkui_core_spinner_sine(start + sweep + 900);
    next.cap_start_x = (int)((int64_t)next.start_x * middle / 16384);
    next.cap_start_y = (int)((int64_t)next.start_y * middle / 16384);
    next.cap_end_x = (int)((int64_t)next.end_x * middle / 16384);
    next.cap_end_y = (int)((int64_t)next.end_y * middle / 16384);
    next.outer_squared = tkui_raster_internal_distance_squared(next.outer, 0);
    next.inner_squared = tkui_raster_internal_distance_squared(next.inner, 0);
    next.cap_squared = tkui_raster_internal_distance_squared(cap, 0);
    memcpy(result, &next, sizeof(next));
    return 1;
}

/**
 * @brief Counts the non-intersecting parts of a ring on a Windows 4x4 base sample.
 * @param geometry Borrowed prepared constants; not NULL.
 * @param x Horizontal coordinate of the physical pixel int32.
 * @param y The vertical coordinate of the physical pixel int32.
 * @return Packed active | track<<5; out of bounds and free center zero.
 */
uint16_t tkui_raster_arc_sample(const tkui_raster_arc_geometry *geometry, int x, int y)
{
    int left, top, nearest_x, nearest_y, farthest_x, farthest_y;
    int sample_x, sample_y, active = 0, track = 0;
    if (x < geometry->bounds.left || x >= geometry->bounds.right || y < geometry->bounds.top ||
        y >= geometry->bounds.bottom)
    {
        return 0;
    }
    /* After checking the bounds, the differences are limited by diameter, even with the center near INT_MAX. */
    left = (int)((int64_t)x * 8 - geometry->center_x);
    top = (int)((int64_t)y * 8 - geometry->center_y);
    nearest_x = tkui_raster_internal_clamp(0, left, left + 8);
    nearest_y = tkui_raster_internal_clamp(0, top, top + 8);
    farthest_x = left < -4 ? -left : left + 8;
    farthest_y = top < -4 ? -top : top + 8;
    if (tkui_raster_internal_distance_squared(nearest_x, nearest_y) >= geometry->outer_squared ||
        tkui_raster_internal_distance_squared(farthest_x, farthest_y) <= geometry->inner_squared)
    {
        return 0;
    }
    for (sample_y = 0; sample_y < 4; ++sample_y)
    {
        for (sample_x = 0; sample_x < 4; ++sample_x)
        {
            int dx = left + sample_x * 2 + 1, dy = top + sample_y * 2 + 1;
            int64_t distance = tkui_raster_internal_distance_squared(dx, dy);
            int after_start, before_end, sector, selected;
            if (distance > geometry->outer_squared || distance <= geometry->inner_squared)
            {
                continue;
            }
            after_start = (int64_t)geometry->start_x * dy - (int64_t)geometry->start_y * dx >= 0;
            before_end = (int64_t)dx * geometry->end_y - (int64_t)dy * geometry->end_x >= 0;
            sector =
                geometry->sweep <= 1800 ? after_start && before_end : after_start || before_end;
            selected = geometry->sweep >= 3600 ||
                       (geometry->sweep > 0 &&
                        (sector ||
                         tkui_raster_internal_distance_squared(dx - geometry->cap_start_x,
                                                               dy - geometry->cap_start_y) <=
                             geometry->cap_squared ||
                         tkui_raster_internal_distance_squared(dx - geometry->cap_end_x,
                                                               dy - geometry->cap_end_y) <=
                             geometry->cap_squared));
            active += selected;
            track += !selected;
        }
    }
    return (uint16_t)(active | (track << 5));
}

/**
 * @brief Draws the prepared general scale only at the intersection of the full ring and the dirty clip.
 * @param surface Borrowed framebuffer; not NULL, memory is left with the caller.
 * @param ring Borrowed square with a diameter of 3..32767 physical pixels; not NULL.
 * @param stroke Thickness 1..diameter/2 physical pixels.
 * @param start Arbitrary angle int in tenths of degrees, zero up.
 * @param sweep Arc length 0..3600 tenths of a degree clockwise.
 * @param active The color of the active arc RGB.
 * @param track The color of the remaining part of the ring is RGB.
 * @return 1 on success, including empty clip; 0 saves pixels on incorrect arguments.
 */
int tkui_raster_arc(tkui_raster_surface *surface,
                    const tkui_core_rect *ring,
                    int stroke,
                    int start,
                    int sweep,
                    uint32_t active,
                    uint32_t track)
{
    tkui_raster_arc_geometry geometry;
    tkui_core_rect clip;
    int x, y;
    if (!tkui_raster_internal_surface_clip(surface, &clip) ||
        !tkui_raster_arc_prepare(ring, stroke, start, sweep, &geometry))
    {
        return 0;
    }
    clip.left = tkui_raster_internal_max(clip.left, ring->left);
    clip.top = tkui_raster_internal_max(clip.top, ring->top);
    clip.right = tkui_raster_internal_min(clip.right, ring->right);
    clip.bottom = tkui_raster_internal_min(clip.bottom, ring->bottom);
    for (y = clip.top; y < clip.bottom; ++y)
    {
        for (x = clip.left; x < clip.right; ++x)
        {
            uint16_t samples = tkui_raster_arc_sample(&geometry, x, y);
            if (samples)
            {
                uint32_t *pixel = surface->pixels + (size_t)y * surface->stride_pixels + x;
                *pixel =
                    tkui_raster_internal_blend(*pixel, active, track, samples & 31, samples >> 5) |
                    surface->alpha;
            }
        }
    }
    return 1;
}
