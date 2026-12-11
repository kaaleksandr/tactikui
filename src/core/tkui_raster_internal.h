/**
 * @file tkui_raster_internal.h
 * @brief Internal single surface checks, 4x4 coating and RGB mixing.
 * @note The header is used only by CPU renderer modules and is not a public API.
 */
#ifndef TACTIK_CORE_RASTER_INTERNAL_H
#define TACTIK_CORE_RASTER_INTERNAL_H

#include "tkui_raster.h"
#include <stdint.h>

/** @brief Sample sizes and limits that keep the integer geometry safe. */
enum
{
    RASTER_AA_SAMPLES_PER_AXIS = 4,
    RASTER_AA_SAMPLE_COUNT = 16,
    RASTER_AA_COORDINATE_SCALE = 8,
    RASTER_MAX_DIMENSION = 32767
};

/**
 * @brief Chooses the smaller of two integers.
 * @param first First number.
 * @param second The second number.
 * @return A smaller number.
 */
static inline int tkui_raster_internal_min(int first, int second)
{
    return first < second ? first : second;
}

/**
 * @brief Choose a larger value when restricting the overall rasterization geometry.
 * @param first The first value in physical pixels.
 * @param second The second value in physical pixels.
 * @return Increase the value without changing the arguments.
 */
static inline int tkui_raster_internal_max(int first, int second)
{
    return first > second ? first : second;
}

/**
 * @brief Limits the number by the specified lower and upper limits.
 * @param value Base number.
 * @param low Lower limit.
 * @param high Upper limit.
 * @return The number after the constraint.
 */
static inline int tkui_raster_internal_clamp(int value, int low, int high)
{
    if (value < low)
    {
        return low;
    }
    if (value > high)
    {
        return high;
    }
    return value;
}

/**
 * @brief Fits an active capsule inside a track's one-pixel outline.
 * @param active Borrowed active rectangle in physical pixels, updated in place, never NULL.
 * @param track Borrowed full track in physical pixels with positive dimensions, never NULL.
 * @param radius Track radius in physical pixels, clamped to half its smaller side.
 * @param vertical Nonzero for a track whose active length is vertical.
 * @return Active radius in pixels. The active rectangle may be empty on a very thin track.
 */
static inline int tkui_raster_internal_track_interior(tkui_core_rect *active,
                                                      const tkui_core_rect *track,
                                                      int radius,
                                                      int vertical)
{
    active->left = tkui_raster_internal_max(active->left, track->left + 1);
    active->top = tkui_raster_internal_max(active->top, track->top + 1);
    active->right = tkui_raster_internal_min(active->right, track->right - 1);
    active->bottom = tkui_raster_internal_min(active->bottom, track->bottom - 1);
    active->right = tkui_raster_internal_max(active->left, active->right);
    active->bottom = tkui_raster_internal_max(active->top, active->bottom);
    int width = active->right - active->left, height = active->bottom - active->top;
    int length = vertical ? height : width;
    int thickness = vertical ? width : height;
    int inner_radius = tkui_raster_internal_max(0, radius - 1);
    int active_radius = tkui_raster_internal_min(inner_radius, length / 2);

    /* A short cap stays centered in the rounded track as its radius contracts. */
    int inset = thickness > 0
                    ? tkui_raster_internal_min(inner_radius - active_radius, (thickness - 1) / 2)
                    : 0;
    if (vertical)
    {
        active->left += inset;
        active->right -= inset;
    }
    else
    {
        active->top += inset;
        active->bottom -= inset;
    }
    return tkui_raster_internal_min(active_radius, (thickness - inset * 2) / 2);
}

/**
 * @brief Calculates the square of the distance of the bounded coordinates without overflow.
 * @param x Horizontal offset in subpoints; modulus not greater than 1048576.
 * @param y Vertical offset in subpoints; module not greater than 1048576.
 * @return The sum of the squares of coordinates in a 64-bit integer.
 */
static inline int64_t tkui_raster_internal_distance_squared(int x, int y)
{
    return (int64_t)x * x + (int64_t)y * y;
}

/**
 * @brief Counts the 4x4 sample of a pixel that intersects a circular edge.
 * @param left Offset of the pixel's left edge from the center, in eighths of a pixel.
 * @param top Offset of the pixel's top edge from the center, in eighths of a pixel.
 * @param radius_squared Squared circle radius in the same coordinate system.
 * @return Number of samples inside the circle, including samples on its boundary.
 */
static inline int tkui_raster_internal_circle_coverage(int left, int top, int64_t radius_squared)
{
    int64_t x1 = tkui_raster_internal_distance_squared(left + 1, 0);
    int64_t x3 = tkui_raster_internal_distance_squared(left + 3, 0);
    int64_t x5 = tkui_raster_internal_distance_squared(left + 5, 0);
    int64_t x7 = tkui_raster_internal_distance_squared(left + 7, 0);
    int sample_y, covered = 0;

    for (sample_y = 1; sample_y < RASTER_AA_COORDINATE_SCALE; sample_y += 2)
    {
        int64_t remaining =
            radius_squared - tkui_raster_internal_distance_squared(top + sample_y, 0);
        covered += (x1 <= remaining) + (x3 <= remaining) + (x5 <= remaining) + (x7 <= remaining);
    }
    return covered;
}

/**
 * @brief Counts the covered subpoints of the image points inside the rounded rectangle.
 * @note Only arc image points require 4x4 sampling; fully covered ones are returned immediately.
 * @param rect Borrowing borders int32_t; not NULL, empty figure allowed.
 * @param radius The radius in physical pixels from 0 to 32767, pre-limited by half the smaller
 * side of a non-empty shape. For empty shapes, the value is ignored.
 * @param x Horizontal coordinate of the physical framebuffer pixel from 0 to 32766.
 * @param y The vertical coordinate of the physical framebuffer pixel from 0 to 32766.
 * @return The number of coverage subpoints from 0 to RASTER_AA_SAMPLE_COUNT.
 */
static inline int tkui_raster_internal_coverage(const tkui_core_rect *rect,
                                                int radius,
                                                int x,
                                                int y)
{
    int center_x, center_y, left, top, nearest_x, nearest_y, farthest_x, farthest_y;
    int64_t radius_squared;
    if (x < rect->left || x >= rect->right || y < rect->top || y >= rect->bottom)
    {
        return 0;
    }
    if (radius <= 0 || (x >= rect->left + radius && x < rect->right - radius) ||
        (y >= rect->top + radius && y < rect->bottom - radius))
    {
        return RASTER_AA_SAMPLE_COUNT;
    }
    center_x = (int)(x < rect->left + radius ? rect->left + radius : rect->right - radius);
    center_y = (int)(y < rect->top + radius ? rect->top + radius : rect->bottom - radius);
    left = (x - center_x) * RASTER_AA_COORDINATE_SCALE;
    top = (y - center_y) * RASTER_AA_COORDINATE_SCALE;
    nearest_x = tkui_raster_internal_clamp(0, left, left + RASTER_AA_COORDINATE_SCALE);
    nearest_y = tkui_raster_internal_clamp(0, top, top + RASTER_AA_COORDINATE_SCALE);
    farthest_x = left < 0 ? -left : left + RASTER_AA_COORDINATE_SCALE;
    farthest_y = top < 0 ? -top : top + RASTER_AA_COORDINATE_SCALE;
    radius_squared = tkui_raster_internal_distance_squared(radius * RASTER_AA_COORDINATE_SCALE, 0);
    if (tkui_raster_internal_distance_squared(nearest_x, nearest_y) >= radius_squared)
    {
        return 0;
    }
    if (tkui_raster_internal_distance_squared(farthest_x, farthest_y) <= radius_squared)
    {
        return RASTER_AA_SAMPLE_COUNT;
    }
    return tkui_raster_internal_circle_coverage(left, top, radius_squared);
}

/**
 * @brief Blends the fill and frame with the existing background by dot coverage.
 * @param background The background color in the uint32_t format.
 * @param fill The fill color of the shape in the uint32_t format.
 * @param border Outline color in uint32_t format.
 * @param fill_samples The number of fill subsamplings from 0 to 16.
 * @param border_samples The number of subsamples of the contour from 0 to 16; the sum of fill_samples is no greater than 16.
 * @return The RGB color after blending the background, fill and border with the specified coating.
 */
static inline uint32_t tkui_raster_internal_blend(
    uint32_t background, uint32_t fill, uint32_t border, int fill_samples, int border_samples)
{
    const uint32_t red_blue_mask = 0x00ff00ffu;
    int background_samples = RASTER_AA_SAMPLE_COUNT - fill_samples - border_samples;
    /* With at most 16 samples, the weighted channels and rounding fit in separate 16-bit lanes. */
    uint32_t red_blue = (background & red_blue_mask) * background_samples +
                        (fill & red_blue_mask) * fill_samples +
                        (border & red_blue_mask) * border_samples + 0x00080008u;
    uint32_t green = ((background >> 8) & 255u) * background_samples +
                     ((fill >> 8) & 255u) * fill_samples + ((border >> 8) & 255u) * border_samples +
                     8u;
    return ((red_blue >> 4) & red_blue_mask) | ((green >> 4) << 8);
}

/**
 * @brief Checks the surface and limits the clip to available pixels without writing.
 * @param surface Borrowed framebuffer description or NULL.
 * @param clip Mandatory exit of safe area; changes only on success.
 * @return 1 for acceptable surface including empty clip; 0 for incorrect size/step/alpha.
 */
static inline int tkui_raster_internal_surface_clip(const tkui_raster_surface *surface,
                                                    tkui_core_rect *clip)
{
    size_t available = (size_t)PTRDIFF_MAX / sizeof(uint32_t);

    if (!surface || !surface->pixels || surface->width <= 0 || surface->height <= 0 ||
        surface->width > RASTER_MAX_DIMENSION || surface->height > RASTER_MAX_DIMENSION ||
        surface->stride_pixels < (size_t)surface->width || surface->stride_pixels > available ||
        (surface->alpha != 0 && surface->alpha != 0xff000000u))
    {
        return 0;
    }
    /* Check the last available element without computing the potentially overcrowded product. */
    if (surface->height > 1 && surface->stride_pixels > (available - (size_t)surface->width) /
                                                            (size_t)(surface->height - 1))
    {
        return 0;
    }
    clip->left = tkui_raster_internal_max(surface->clip.left, 0);
    clip->top = tkui_raster_internal_max(surface->clip.top, 0);
    clip->right = tkui_raster_internal_min(surface->clip.right, surface->width);
    clip->bottom = tkui_raster_internal_min(surface->clip.bottom, surface->height);
    return 1;
}

#endif
