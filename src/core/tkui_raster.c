/**
 * @file tkui_raster.c
 * @brief A general sample of 4x4 shapes, selected from the Windows renderer without changing the RGB.
 */
#include "tkui_raster_internal.h"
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
 * @brief Draws a rounded fill with a gradient and a border in one loop of the visible lines.
 * @param surface Borrowed framebuffer; not NULL.
 * @param shape Full figure before clip; not NULL, strictly positive dimensions.
 * @param top RGB top fill; the older byte is replaced by the alpha surface.
 * @param bottom RGB bottom fill; at height one is used top.
 * @param border RGB frame; the older byte is replaced by the alpha surface.
 * @param radius The radius in pixels, limited by half of the smaller side and 32767.
 * @return 1 for success or empty intersection; 0 for invalid arguments without writing.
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
        int solid_left = clipped.right;
        int solid_right = clipped.right;
        uint32_t solid_color;

        if (top != bottom && height > 1)
        {
            int shift;
            int64_t position = (int64_t)y - shape->top;
            int64_t span = height - 1;
            fill = surface->alpha;
            /* Interpolation is performed per string, not per pixel; int64_t protects scrollable geometry with
               the full int32_t coordinate range. */
            for (shift = 0; shift <= 16; shift += 8)
            {
                int64_t first = (top >> shift) & 255u;
                int64_t last = (bottom >> shift) & 255u;
                fill |= (uint32_t)((first * (span - position) + last * position) / span) << shift;
            }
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

        if (y >= inner.top && y < inner.bottom)
        {
            solid_left = inner.left;
            solid_right = inner.right;
            if (y < inner.top + inner_radius || y >= inner.bottom - inner_radius)
            {
                solid_left += inner_radius;
                solid_right -= inner_radius;
            }
        }
        else if (y >= shape->top && y < shape->bottom)
        {
            solid_left = shape->left + radius;
            solid_right = shape->right - radius;
            solid_color = border;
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
