/**
 * @file tkui_raster.c
 * @brief A general sample of 4x4 shapes, selected from the Windows renderer without changing the RGB.
 */
#include "tkui_raster_internal.h"
#include "tkui_theme.h"
#include <stdint.h>

/**
 * @brief Blends one rounded edge outward from the solid part of a row.
 * @param row The address at the beginning of the 32-bit image string.
 * @param shape Outer boundaries of the rounded contour without cut-off.
 * @param inner Inner fill borders without outer contour.
 * @param first The first pixel nearest the solid span.
 * @param end Exclusive end coordinate, equal to first for an empty span.
 * @param step Horizontal direction, -1 for left and 1 for right.
 * @param y The vertical coordinate in the geometry's coordinate system.
 * @param fill The fill color of the shape in the uint32_t format.
 * @param border Outline color in uint32_t format.
 * @param radius The radius of the rounding in physical pixels.
 * @return No return value.
 */
static void raster_smooth_box_edge(uint32_t *row,
                                   const tkui_core_rect *shape,
                                   const tkui_core_rect *inner,
                                   int first,
                                   int end,
                                   int step,
                                   int y,
                                   uint32_t fill,
                                   uint32_t border,
                                   int radius)
{
    int x, inner_radius = radius > 0 ? radius - 1 : 0;
    for (x = first; x != end; x += step)
    {
        int outer_samples = tkui_raster_internal_coverage(shape, radius, x, y);
        int fill_samples, border_samples;
        if (outer_samples == 0)
        {
            /* Every sample farther from the middle is also outside the rounded corner. */
            break;
        }
        /* If the colors are the same, the separation of the coating into a frame and a fill does not affect the RGB. */
        fill_samples = fill == border ? outer_samples
                                      : tkui_raster_internal_coverage(inner, inner_radius, x, y);
        /* The fill and the frame divide the outer shape coating without overlapping. */
        border_samples = outer_samples - fill_samples;
        if (fill_samples == RASTER_AA_SAMPLE_COUNT)
        {
            row[x] = fill;
        }
        else if (border_samples == RASTER_AA_SAMPLE_COUNT)
        {
            row[x] = border;
        }
        else
        {
            row[x] =
                tkui_raster_internal_blend(row[x], fill, border, fill_samples, border_samples) |
                (fill & 0xff000000u);
        }
    }
}

/** @brief Constant circles in eighths of a pixel. */
typedef struct raster_circle_geometry
{
    int center_x, center_y, radius;
    int64_t radius_squared;
} raster_circle_geometry;

/**
 * @brief Calculates the invariant coordinates of the circle once before passing its pixels.
 * @param geometry Output constant circles; not NULL, ownership is not transferred.
 * @param rect The full rectangle of the circle in pixels; not NULL.
 * @param inset The non-negative offset from the outer circle in pixels.
 * @return Returns nothing; a negative inner radius indicates an empty shape.
 */
static void raster_circle_prepare(raster_circle_geometry *geometry,
                                  const tkui_core_rect *rect,
                                  int inset)
{
    geometry->center_x = (int)(rect->left + rect->right) * RASTER_AA_COORDINATE_SCALE / 2;
    geometry->center_y = (int)(rect->top + rect->bottom) * RASTER_AA_COORDINATE_SCALE / 2;
    geometry->radius =
        tkui_raster_internal_min((int)(rect->right - rect->left), (int)(rect->bottom - rect->top)) *
            RASTER_AA_COORDINATE_SCALE / 2 -
        inset * RASTER_AA_COORDINATE_SCALE;
    geometry->radius_squared = tkui_raster_internal_distance_squared(geometry->radius, 0);
}

/**
 * @brief Counts the base 4x4 surface on pre-prepared constant circles.
 * @param geometry Invariant circle coordinates; not NULL, borrowed.
 * @param x The horizontal coordinate of the physical pixel.
 * @param y The vertical coordinate of the physical pixel.
 * @return The number of coated subpoints from 0 to RASTER_AA_SAMPLE_COUNT; 0 for an empty circle.
 */
static int raster_circle_samples(const raster_circle_geometry *geometry, int x, int y)
{
    int left = x * RASTER_AA_COORDINATE_SCALE - geometry->center_x;
    int top = y * RASTER_AA_COORDINATE_SCALE - geometry->center_y;
    int nearest_x = tkui_raster_internal_clamp(0, left, left + RASTER_AA_COORDINATE_SCALE);
    int nearest_y = tkui_raster_internal_clamp(0, top, top + RASTER_AA_COORDINATE_SCALE);
    int farthest_x =
        left < -RASTER_AA_COORDINATE_SCALE / 2 ? -left : left + RASTER_AA_COORDINATE_SCALE;
    int farthest_y =
        top < -RASTER_AA_COORDINATE_SCALE / 2 ? -top : top + RASTER_AA_COORDINATE_SCALE;

    if (geometry->radius <= 0)
    {
        return 0;
    }
    if (tkui_raster_internal_distance_squared(nearest_x, nearest_y) >= geometry->radius_squared)
    {
        return 0;
    }
    if (tkui_raster_internal_distance_squared(farthest_x, farthest_y) <= geometry->radius_squared)
    {
        return RASTER_AA_SAMPLE_COUNT;
    }
    return tkui_raster_internal_circle_coverage(left, top, geometry->radius_squared);
}

/**
 * @brief Checks the horizontal contribution of the farthest border of an integer pixel to the distance.
 * @param geometry Prepared circle; non-NULL, borrowed.
 * @param x The horizontal coordinate of the pixel to be checked.
 * @return The square of the maximum horizontal distance to the center in subpoints.
 */
static int64_t raster_circle_farthest_x(const raster_circle_geometry *geometry, int x)
{
    int left = x * RASTER_AA_COORDINATE_SCALE - geometry->center_x;
    int farthest =
        left < -RASTER_AA_COORDINATE_SCALE / 2 ? -left : left + RASTER_AA_COORDINATE_SCALE;

    return tkui_raster_internal_distance_squared(farthest, 0);
}

/**
 * @brief Finds a symmetrical continuous portion of a string, continuing from the previous string.
 * @param geometry Prepared inner circle; not NULL, borrowed.
 * @param rect Complete source geometry before the cut-off; not NULL.
 * @param y The vertical coordinate of the current row in pixels.
 * @param left Input the left border of the previous row, output the current row; not NULL.
 * @return The right exclusion boundary of a solid area; equal to *left for an empty area.
 */
static int raster_circle_solid_span(const raster_circle_geometry *geometry,
                                    const tkui_core_rect *rect,
                                    int y,
                                    int *left)
{
    int middle = (int)(rect->left + (rect->right - rect->left) / 2);
    int top = y * RASTER_AA_COORDINATE_SCALE - geometry->center_y;
    int farthest_y =
        top < -RASTER_AA_COORDINATE_SCALE / 2 ? -top : top + RASTER_AA_COORDINATE_SCALE;
    int64_t remaining =
        geometry->radius_squared - tkui_raster_internal_distance_squared(farthest_y, 0);

    if (geometry->radius <= 0 || remaining < 0)
    {
        /* Divide the empty row in the center: on each half the coating decreases to the edge. */
        *left = middle;
        return *left;
    }
    /* On the left, the distance is monotonous: when the lines are broken, the border only moves
       closer to or away from the center; the total number of shifts is limited by the diameter. */
    while (*left < middle && raster_circle_farthest_x(geometry, *left) > remaining)
    {
        ++*left;
    }
    if (raster_circle_farthest_x(geometry, *left) > remaining)
    {
        return *left;
    }
    while (*left > rect->left && raster_circle_farthest_x(geometry, *left - 1) <= remaining)
    {
        --*left;
    }
    return (int)(rect->right - (*left - rect->left));
}

/**
 * @brief Draws one side of the line from the middle to the edge to the first uncovered pixel.
 * @param row Start of target framebuffer string; not NULL, memory is borrowed.
 * @param first The initial coordinate in pixels closest to the solid fill.
 * @param end Exclusive boundary of bypass; equal to first specifies an empty area.
 * @param step Outward direction: -1 for left side and 1 for right side.
 * @param y The vertical coordinate of the row in pixels.
 * @param outer Outer circle prepared; not NULL.
 * @param inner The prepared inner circle; not NULL.
 * @param fill Fill color in RGB format.
 * @param border The frame color in RGB format.
 * @return Returns nothing; only changes the pixels within the passed area.
 */
static void raster_circle_edge(uint32_t *row,
                               int first,
                               int end,
                               int step,
                               int y,
                               const raster_circle_geometry *outer,
                               const raster_circle_geometry *inner,
                               uint32_t fill,
                               uint32_t border)
{
    int x;

    for (x = first; x != end; x += step)
    {
        int inner_samples = raster_circle_samples(inner, x, y);

        if (inner_samples == RASTER_AA_SAMPLE_COUNT)
        {
            /* The inner ring is embedded in the outer ring: full filling does not require its inspection. */
            row[x] = fill;
        }
        else
        {
            int outer_samples = raster_circle_samples(outer, x, y);
            int border_samples = outer_samples - inner_samples;

            if (border_samples == RASTER_AA_SAMPLE_COUNT)
            {
                /* The senior byte is prepared by the calling surface format. */
                row[x] = border;
            }
            else if (outer_samples == 0)
            {
                /* Further from the center the distances of all subpoints only increase. */
                break;
            }
            else
            {
                row[x] = tkui_raster_internal_blend(
                             row[x], fill, border, inner_samples, border_samples) |
                         (fill & 0xff000000u);
            }
        }
    }
}

/**
 * @brief Checks the complete geometry and intersects it with the already limited area.
 * @param shape Full figure before cut-off or NULL; strictly positive dimensions.
 * @param limited A non-zero value limits both sides of 32767 for the circle.
 * @param clip Mandatory changeable area inside the surface.
 * @return 1 for valid geometry, including empty intersection; 0 for invalid borders.
 */
static int raster_shape_clip(const tkui_core_rect *shape, int limited, tkui_core_rect *clip)
{
    int64_t width, height;

    if (!shape)
    {
        return 0;
    }
    width = (int64_t)shape->right - shape->left;
    height = (int64_t)shape->bottom - shape->top;
    if (width <= 0 || height <= 0 ||
        (limited && (width > RASTER_MAX_DIMENSION || height > RASTER_MAX_DIMENSION)))
    {
        return 0;
    }
    clip->left = tkui_raster_internal_max(clip->left, shape->left);
    clip->top = tkui_raster_internal_max(clip->top, shape->top);
    clip->right = tkui_raster_internal_min(clip->right, shape->right);
    clip->bottom = tkui_raster_internal_min(clip->bottom, shape->bottom);
    return 1;
}

/**
 * @brief Fills the clip with opaque RGB, keeping the real line spacing.
 * @param surface Borrowed framebuffer; NULL and invalid fields are rejected before writing.
 * @param color RGB; the older byte is replaced by the given alpha of the surface.
 * @return 1 for success or empty clip; 0 for failure without framebuffer change.
 */
int tkui_raster_fill(tkui_raster_surface *surface, uint32_t color)
{
    tkui_core_rect clip;
    int x, y;

    if (!tkui_raster_internal_surface_clip(surface, &clip))
    {
        return 0;
    }
    color = (color & 0xffffffu) | surface->alpha;
    for (y = clip.top; y < clip.bottom && clip.left < clip.right; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        for (x = clip.left; x < clip.right; ++x)
        {
            row[x] = color;
        }
    }
    return 1;
}

/**
 * @brief Finds the inset of the fully covered span on a rounded corner row.
 * @param shape Borrowed valid rectangle, never NULL.
 * @param radius Corner radius in physical pixels, limited to half the smaller side.
 * @param y Row in physical pixels, inside the rectangle.
 * @return Physical pixels to omit on each side before the first fully covered pixel.
 */
static int raster_box_row_inset(const tkui_core_rect *shape, int radius, int y)
{
    int top_center = shape->top + radius;
    int bottom_center = shape->bottom - radius;
    int farthest_y;
    int64_t remaining;
    int low = 0, high = radius;

    if (y >= top_center && y < bottom_center)
    {
        return 0;
    }
    farthest_y = y < top_center ? top_center - y : y - bottom_center + 1;
    farthest_y = farthest_y * RASTER_AA_COORDINATE_SCALE - 1;
    remaining = tkui_raster_internal_distance_squared(radius * RASTER_AA_COORDINATE_SCALE, 0) -
                tkui_raster_internal_distance_squared(farthest_y, 0);

    /* Each corner mirrors the same 4x4 grid. If its farthest subpixel is covered, the entire
       pixel belongs to the solid span. A binary search also bounds work for narrow dirty clips. */
    while (low < high)
    {
        int middle = low + (high - low + 1) / 2;
        int farthest_x = middle * RASTER_AA_COORDINATE_SCALE - 1;
        if (tkui_raster_internal_distance_squared(farthest_x, 0) <= remaining)
        {
            low = middle;
        }
        else
        {
            high = middle - 1;
        }
    }
    return radius - low;
}

/**
 * @brief Computes the opaque gradient color of a row using the full shape's coordinates.
 * @param top First row color with the framebuffer alpha.
 * @param bottom Last row color with the same framebuffer alpha.
 * @param position Row offset in pixels, from zero to span.
 * @param span Positive distance between the first and last rows in pixels, up to UINT32_MAX.
 * @return Interpolated color with the framebuffer alpha.
 */
static inline uint32_t raster_gradient_row(uint32_t top,
                                           uint32_t bottom,
                                           uint32_t position,
                                           uint32_t span)
{
    uint32_t fill = top & 0xff000000u;
    uint32_t remaining = span - position;
    for (int shift = 0; shift <= 16; shift += 8)
    {
        uint32_t first = (top >> shift) & 255u;
        uint32_t last = (bottom >> shift) & 255u;
        uint32_t channel;
        /* Native-width division is enough for ordinary controls, including partial repaints. */
        if (span <= UINT32_MAX / 255)
        {
            channel = (first * remaining + last * position) / span;
        }
        else
        {
            channel = (uint32_t)(((uint64_t)first * remaining + (uint64_t)last * position) / span);
        }
        fill |= channel << shift;
    }
    return fill;
}

/**
 * @brief Draws a rounded gradient fill and border in one pass over visible rows.
 * @param surface Borrowed framebuffer, never NULL. The surface supplies the output alpha.
 * @param shape Full rectangle before clipping, never NULL, with positive dimensions in pixels.
 * @param top Top fill RGB, also used for a one-pixel-high rectangle.
 * @param bottom Bottom fill RGB.
 * @param border Outline RGB.
 * @param radius Radius in physical pixels, limited to half the smaller side and 32767.
 * @return 1 on success, including an empty clip, or 0 on invalid arguments without writing.
 */
int tkui_raster_box_gradient(tkui_raster_surface *surface,
                             const tkui_core_rect *shape,
                             uint32_t top,
                             uint32_t bottom,
                             uint32_t border,
                             int radius)
{
    tkui_core_rect clipped, inner;
    int64_t width, height, maximum;
    int inner_radius, horizontal, vertical, x, y;

    if (!tkui_raster_internal_surface_clip(surface, &clipped) ||
        !raster_shape_clip(shape, 0, &clipped))
    {
        return 0;
    }
    if (clipped.left >= clipped.right || clipped.top >= clipped.bottom)
    {
        return 1;
    }
    /* The wide scroll column preserves the full geometry. Only the angular sample uses subpoints, the
       distance to the center there is limited by radius. */
    width = (int64_t)shape->right - shape->left;
    height = (int64_t)shape->bottom - shape->top;
    maximum = (width < height ? width : height) / 2;
    radius = tkui_raster_internal_clamp(
        radius, 0, maximum < RASTER_MAX_DIMENSION ? (int)maximum : RASTER_MAX_DIMENSION);
    inner_radius = radius > 0 ? radius - 1 : 0;
    horizontal = width > 1;
    vertical = height > 1;
    inner = *shape;
    inner.left += horizontal;
    inner.right -= horizontal;
    inner.top += vertical;
    inner.bottom -= vertical;
    top = (top & 0xffffffu) | surface->alpha;
    bottom = (bottom & 0xffffffu) | surface->alpha;
    border = (border & 0xffffffu) | surface->alpha;

    for (y = clipped.top; y < clipped.bottom; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        uint32_t fill = top;
        int solid_left, solid_right;
        uint32_t solid_color;

        if (top != bottom && height > 1)
        {
            fill = raster_gradient_row(
                top, bottom, (uint32_t)((int64_t)y - shape->top), (uint32_t)(height - 1));
        }
        solid_color = fill;

        if (y >= (int64_t)shape->top + radius && y < (int64_t)shape->bottom - radius &&
            y >= inner.top && y < inner.bottom)
        {
            /* Between the corners, the frame and the fill completely cover the pixels: a 4x4 sampling is not
               needed here even with a narrow clip and different colors. */
            int left = tkui_raster_internal_clamp(inner.left, clipped.left, clipped.right);
            int right = tkui_raster_internal_clamp(inner.right, left, clipped.right);
            for (x = clipped.left; x < left; ++x)
            {
                row[x] = border;
            }
            for (x = left; x < right; ++x)
            {
                row[x] = fill;
            }
            for (x = right; x < clipped.right; ++x)
            {
                row[x] = border;
            }
            continue;
        }

        if (fill == border || y < inner.top || y >= inner.bottom)
        {
            int inset = raster_box_row_inset(shape, radius, y);
            solid_left = shape->left + inset;
            solid_right = shape->right - inset;
            solid_color = border;
        }
        else
        {
            int inset = raster_box_row_inset(&inner, inner_radius, y);
            solid_left = inner.left + inset;
            solid_right = inner.right - inset;
        }
        solid_left = tkui_raster_internal_clamp(solid_left, clipped.left, clipped.right);
        solid_right = tkui_raster_internal_clamp(solid_right, solid_left, clipped.right);
        raster_smooth_box_edge(
            row, shape, &inner, solid_left - 1, clipped.left - 1, -1, y, fill, border, radius);
        for (x = solid_left; x < solid_right; ++x)
        {
            row[x] = solid_color;
        }
        raster_smooth_box_edge(
            row, shape, &inner, solid_right, clipped.right, 1, y, fill, border, radius);
    }
    return 1;
}

/**
 * @brief Draws a single-colored outline in the same pass, skipping the gradient calculation.
 * @param surface Borrowed framebuffer; not NULL.
 * @param shape Full geometry up to clip; not NULL, strictly positive dimensions.
 * @param fill RGB fills; the older byte is replaced by the alpha surface.
 * @param border RGB frame thickness one physical pixel.
 * @param radius The radius in pixels, limited by half of the smaller side and 32767.
 * @return 1 for success or empty intersection; 0 for invalid arguments without writing.
 */
int tkui_raster_box(tkui_raster_surface *surface,
                    const tkui_core_rect *shape,
                    uint32_t fill,
                    uint32_t border,
                    int radius)
{
    return tkui_raster_box_gradient(surface, shape, fill, fill, border, radius);
}

/** @brief Constant geometry and light sources for both passes of a themed surface. */
typedef struct raster_relief
{
    tkui_core_rect shape;
    int radius;
    int depth;
    int strength;
    uint32_t light;
    uint32_t shade;
    int dark;
} raster_relief;

/**
 * @brief Measures the signed distance from a sample to the nearer side of an axis.
 * @param start First corner center coordinate in eighths of a pixel.
 * @param end Last corner center coordinate in eighths of a pixel.
 * @param sample Sample coordinate in eighths of a pixel.
 * @return Signed distance in eighths of a pixel, positive outside the corner centers.
 */
static inline int64_t raster_relief_axis_distance(int64_t start, int64_t end, int sample)
{
    int64_t near_start = start - sample;
    int64_t near_end = sample - end;
    return near_start > near_end ? near_start : near_end;
}

/**
 * @brief Estimates the signed distance from a shifted sample to a rounded edge.
 * @param dx Signed horizontal distance from the nearer corner center in eighths of a pixel.
 * @param dy Signed vertical distance from the nearer corner center in eighths of a pixel.
 * @param radius Corner radius in eighths of a pixel.
 * @return Signed distance in eighths of a pixel, positive outside.
 */
static inline int64_t raster_relief_distance(int64_t dx, int64_t dy, int radius)
{
    int64_t major = dx > dy ? dx : dy;
    int64_t minor = dx > dy ? dy : dx;
    if (minor > 0)
    {
        /* Approximate the corner distance with bounded integer arithmetic. The shape's separate
           4x4 coverage pass still defines the exact rounded outline. */
        int64_t diagonal = (246 * major + 102 * minor) / 256;
        if (diagonal > major)
        {
            major = diagonal;
        }
    }
    return major - radius;
}

/**
 * @brief Computes a quadratic falloff at one distance from a shifted edge.
 * @param distance Signed distance in eighths of a pixel; negative values are fully opaque.
 * @param width Positive falloff distance in eighths of a pixel, at most 512.
 * @param amount Maximum blend strength in the inclusive range 0..255.
 * @return Overlay share in the inclusive range 0..amount.
 */
static unsigned raster_relief_falloff(int64_t distance, int width, unsigned amount)
{
    if (distance <= 0)
    {
        return amount;
    }
    if (distance >= width)
    {
        return 0;
    }
    unsigned remaining = (unsigned)(width - distance);
    return amount * remaining * remaining / ((unsigned)width * (unsigned)width);
}

/**
 * @brief Applies the two directional overlays in their painting order.
 * @param pixel Background or fill pixel; its alpha is ignored.
 * @param effect Borrowed effect with RGB overlay colors; not NULL.
 * @param light Light opacity in the inclusive range 0..255.
 * @param shade Shadow opacity in the inclusive range 0..255.
 * @return Blended RGB color without alpha.
 */
static inline uint32_t raster_relief_blend(uint32_t pixel,
                                           const raster_relief *effect,
                                           unsigned light,
                                           unsigned shade)
{
    uint32_t color = tkui_core_color_mix(pixel, effect->shade, shade);
    return tkui_core_color_mix(color, effect->light, light);
}

/**
 * @brief Composites the directional falloff into the exterior gutter or interior edge band.
 * @param surface Borrowed validated framebuffer; not NULL.
 * @param clip Borrowed clip already inside the framebuffer; not NULL.
 * @param effect Borrowed scaled effect data; not NULL.
 * @param outside Non-zero paints an outer shadow before the body, zero paints inside the fill.
 * @return No return value; writes only within the clipped edge band.
 */
static void raster_relief_paint(tkui_raster_surface *surface,
                                const tkui_core_rect *clip,
                                const raster_relief *effect,
                                int outside)
{
    const tkui_core_rect *shape = &effect->shape;
    const int depth = effect->depth;
    const int shift = 4 * depth;
    const int band = effect->radius + 2 * depth;
    const int radius = effect->radius * 8;
    const int64_t left_center = (int64_t)shape->left * 8 + radius;
    const int64_t right_center = (int64_t)shape->right * 8 - radius;
    const int64_t top_center = (int64_t)shape->top * 8 + radius;
    const int64_t bottom_center = (int64_t)shape->bottom * 8 - radius;
    const int64_t band_left = (int64_t)shape->left + band;
    const int64_t band_right = (int64_t)shape->right - band;
    const tkui_core_rect inner = {
        shape->left + 1, shape->top + 1, shape->right - 1, shape->bottom - 1
    };
    const tkui_core_rect *coverage_shape = outside ? shape : &inner;
    const int coverage_radius =
        outside ? effect->radius : tkui_raster_internal_max(0, effect->radius - 1);
    const int raised = effect->strength > 0;
    const int strength = raised ? effect->strength : -effect->strength;
    const unsigned max_light = outside ? (effect->dark ? 64 : 195) : (effect->dark ? 24 : 38);
    const unsigned max_shade = outside ? (effect->dark ? 205 : 145) : (effect->dark ? 85 : 46);
    int straight_left = clip->right;
    int straight_right = clip->right;
    int x, y;

    if (clip->left >= clip->right || clip->top >= clip->bottom)
    {
        return;
    }
    if (band_left < band_right && band_left < clip->right && band_right > clip->left)
    {
        straight_left = band_left > clip->left ? (int)band_left : clip->left;
        straight_right = band_right < clip->right ? (int)band_right : clip->right;
    }
    for (y = clip->top; y < clip->bottom; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        int middle_row = y >= (int64_t)shape->top + band && y < (int64_t)shape->bottom - band;
        int y_sample = y * 8 + 4;
        int64_t northwest_y =
            raster_relief_axis_distance(top_center, bottom_center, y_sample + shift);
        int64_t southeast_y =
            raster_relief_axis_distance(top_center, bottom_center, y_sample - shift);
        int end;
        for (x = clip->left; x < clip->right; x = end)
        {
            int coverage;
            int64_t northwest, southeast;
            unsigned light, shade;
            end = x + 1;
            if (x == straight_left)
            {
                end = straight_right;
                if (middle_row)
                {
                    /* The unlit center was already drawn by the base box pass. */
                    continue;
                }
                /* Both shifted samples stay beyond the falloff range of either vertical
                   side. Only the horizontal edge can affect coverage or opacity here. */
            }
            coverage = tkui_raster_internal_coverage(coverage_shape, coverage_radius, x, y);
            if (outside)
            {
                coverage = RASTER_AA_SAMPLE_COUNT - coverage;
            }
            if (coverage == 0)
            {
                continue;
            }
            int x_sample = x * 8 + 4;
            northwest = raster_relief_distance(
                raster_relief_axis_distance(left_center, right_center, x_sample + shift),
                northwest_y,
                radius);
            southeast = raster_relief_distance(
                raster_relief_axis_distance(left_center, right_center, x_sample - shift),
                southeast_y,
                radius);
            if (!outside)
            {
                /* Reverse the incidence inside a raised rim. A cavity instead faces the light
                   on the lower-right wall. */
                int64_t light_edge = raised ? southeast : northwest;
                int64_t shade_edge = raised ? northwest : southeast;
                northwest = -light_edge;
                southeast = -shade_edge;
            }
            light = raster_relief_falloff(northwest, depth * 8, max_light);
            shade = raster_relief_falloff(southeast, depth * 8, max_shade);
            light = light * (unsigned)(coverage * strength) / (RASTER_AA_SAMPLE_COUNT * 255);
            shade = shade * (unsigned)(coverage * strength) / (RASTER_AA_SAMPLE_COUNT * 255);
            if (!light && !shade)
            {
                continue;
            }
            if (outside)
            {
                for (int pixel = x; pixel < end; ++pixel)
                {
                    row[pixel] =
                        raster_relief_blend(row[pixel], effect, light, shade) | surface->alpha;
                }
            }
            else
            {
                /* The base gradient has one fill color across the solid span of this row. */
                uint32_t color = raster_relief_blend(row[x], effect, light, shade) | surface->alpha;
                for (int pixel = x; pixel < end; ++pixel)
                {
                    row[pixel] = color;
                }
            }
        }
    }
}

/**
 * @brief Composes a themed gradient between an optional outer shadow and an inner bevel.
 * @param surface Borrowed framebuffer; requirements are the same as for tkui_raster_box.
 * @param shape Full geometry in physical pixels; not NULL, strictly positive dimensions.
 * @param top RGB top fill.
 * @param bottom RGB bottom fill.
 * @param border RGB outline.
 * @param radius Corner radius in physical pixels.
 * @param theme Borrowed effective theme or NULL for flat rendering.
 * @param depth Blur width in physical pixels; non-positive values use flat rendering.
 * @param relief Signed strength, clamped to TKUI_RELIEF_INSET..TKUI_RELIEF_RAISED.
 * @param gutter Exterior space on each side in physical pixels, independent of dirty clip;
 * non-positive values confine relief inside the body.
 * @return 1 for success or empty clip; 0 for invalid arguments without writing.
 */
int tkui_raster_theme_box_gradient(tkui_raster_surface *surface,
                                   const tkui_core_rect *shape,
                                   uint32_t top,
                                   uint32_t bottom,
                                   uint32_t border,
                                   int radius,
                                   const tkui_theme *theme,
                                   int depth,
                                   int relief,
                                   int gutter)
{
    tkui_core_rect clip, interior;
    raster_relief effect;
    int64_t width, height, smaller;
    int spread;

    if (!theme || theme->surface_effect != TKUI_SURFACE_EFFECT_NEUMORPHIC || depth <= 0 || !relief)
    {
        return tkui_raster_box_gradient(surface, shape, top, bottom, border, radius);
    }
    if (!tkui_raster_internal_surface_clip(surface, &clip))
    {
        return 0;
    }
    interior = clip;
    if (!raster_shape_clip(shape, 0, &interior))
    {
        return 0;
    }
    width = (int64_t)shape->right - shape->left;
    height = (int64_t)shape->bottom - shape->top;
    smaller = width < height ? width : height;
    if (smaller < 3)
    {
        return tkui_raster_box_gradient(surface, shape, top, bottom, border, radius);
    }
    effect.shape = *shape;
    effect.radius = tkui_raster_internal_clamp(radius, 0, (int)(smaller / 2));
    effect.radius = tkui_raster_internal_min(effect.radius, RASTER_MAX_DIMENSION);
    effect.depth = tkui_raster_internal_clamp(depth, 1, 64);
    effect.depth = tkui_raster_internal_min(effect.depth, (int)(smaller / 3));
    effect.strength = tkui_raster_internal_clamp(relief, TKUI_RELIEF_INSET, TKUI_RELIEF_RAISED);
    effect.dark = tkui_color_contrast(theme->background, 0) < 4.5;
    effect.light = effect.dark ? 0xf3e7d4u : 0xffffffu;
    effect.shade = effect.dark ? 0x100c0au : 0x776044u;
    if (effect.strength > 0 && gutter >= 2)
    {
        raster_relief shadow = effect;
        /* Fade to zero before the fixed allocation edge, regardless of partial repaint bounds. */
        shadow.depth = tkui_raster_internal_min(effect.depth, (int)((int64_t)gutter * 2 / 3));
        spread = shadow.depth + (shadow.depth + 1) / 2;
        /* Clip before narrowing all expanded bounds to int32_t, including scrolled geometry. */
        if ((int64_t)shape->left - spread > clip.left)
        {
            int64_t left = (int64_t)shape->left - spread;
            clip.left = left < clip.right ? (int)left : clip.right;
        }
        if ((int64_t)shape->top - spread > clip.top)
        {
            int64_t upper = (int64_t)shape->top - spread;
            clip.top = upper < clip.bottom ? (int)upper : clip.bottom;
        }
        if ((int64_t)shape->right + spread < clip.right)
        {
            int64_t right = (int64_t)shape->right + spread;
            clip.right = right > clip.left ? (int)right : clip.left;
        }
        if ((int64_t)shape->bottom + spread < clip.bottom)
        {
            int64_t lower = (int64_t)shape->bottom + spread;
            clip.bottom = lower > clip.top ? (int)lower : clip.top;
        }
        raster_relief_paint(surface, &clip, &shadow, 1);
    }
    if (!tkui_raster_box_gradient(surface, shape, top, bottom, border, radius))
    {
        return 0;
    }
    raster_relief_paint(surface, &interior, &effect, 0);
    return 1;
}

/**
 * @brief Fills the middle of the circle and draws smooth edges to the end of the line cover.
 * @param surface Borrowed framebuffer; not NULL.
 * @param shape Full geometry up to clip; not NULL, sizes from 1 to 32767.
 * @param fill RGB inner fill; the older byte is replaced by the alpha surface.
 * @param border RGB frame; the older byte is replaced by the alpha surface.
 * @return 1 for success or empty intersection; 0 for invalid arguments without writing.
 */
int tkui_raster_circle(tkui_raster_surface *surface,
                       const tkui_core_rect *shape,
                       uint32_t fill,
                       uint32_t border)
{
    tkui_core_rect clipped;
    raster_circle_geometry outer, inner;
    int solid_left, x, y;

    if (!tkui_raster_internal_surface_clip(surface, &clipped) ||
        !raster_shape_clip(shape, 1, &clipped))
    {
        return 0;
    }
    if (clipped.left >= clipped.right || clipped.top >= clipped.bottom)
    {
        return 1;
    }
    /* Preparation is done after the clip: the huge position of the invisible figure is not scaled. */
    raster_circle_prepare(&outer, shape, 0);
    raster_circle_prepare(&inner, shape, 1);
    solid_left = shape->left + (shape->right - shape->left) / 2;
    fill = (fill & 0xffffffu) | surface->alpha;
    border = (border & 0xffffffu) | surface->alpha;
    for (y = clipped.top; y < clipped.bottom; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        int right = raster_circle_solid_span(&inner, shape, y, &solid_left);
        int left = tkui_raster_internal_clamp(solid_left, clipped.left, clipped.right);
        right = tkui_raster_internal_clamp(right, left, clipped.right);
        raster_circle_edge(row, left - 1, clipped.left - 1, -1, y, &outer, &inner, fill, border);
        for (x = left; x < right; ++x)
        {
            row[x] = fill;
        }
        raster_circle_edge(row, right, clipped.right, 1, y, &outer, &inner, fill, border);
    }
    return 1;
}
