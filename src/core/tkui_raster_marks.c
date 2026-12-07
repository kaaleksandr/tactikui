/**
 * @file tkui_raster_marks.c
 * @brief Portable markings and outlines with the original Windows renderer 4x4.
 */
#include "tkui_raster_marks.h"
#include "tkui_raster_internal.h"
#include "tkui_theme.h"

/**
 * @brief Leaves the rectangular content inside the inner arc of the rounded frame.
 * @param radius The radius in physical pixels; negative values are considered zero.
 * @return Indent not less than 1; supports all positive int without overflow.
 */
int tkui_raster_frame_inset(int radius)
{
    /* 181/256 <= 1/sqrt(2): the entire corner pixel is placed inside the inner arc. */
    return radius > 1 ? radius - (int)(((int64_t)radius - 1) * 181 / 256) : 1;
}

/**
 * @brief Calculates the Calendar/TabView side arrow with the original integer rounding.
 * @param slot Full ordered borders in physical pixels, not NULL.
 * @param requested_size Requested side from 0 to 32767 pixels.
 * @param direction Negative values point to the left, the rest to the right.
 * @param bounds A square arrow output is required; alias slot is allowed.
 * @param points A mandatory independent array of three vertices, not intersecting with slot/bounds.
 * @return 1 if side is not less than 4, otherwise 0 with outputs retained.
 */
int tkui_raster_navigation_geometry(const tkui_core_rect *slot,
                                    int requested_size,
                                    int direction,
                                    tkui_core_rect *bounds,
                                    tkui_raster_point points[3])
{
    tkui_core_rect box;
    tkui_raster_point vertices[3];
    int64_t width, height;
    int size = requested_size;
    if (!slot || !bounds || !points || requested_size < 0 || requested_size > 32767)
    {
        return 0;
    }
    width = (int64_t)slot->right - slot->left;
    height = (int64_t)slot->bottom - slot->top;
    if (width < 0 || height < 0)
    {
        return 0;
    }
    if (width < size)
    {
        size = (int)width;
    }
    if (height < size)
    {
        size = (int)height;
    }
    if (size < 4)
    {
        return 0;
    }
    box.left = (int)((int64_t)slot->left + (width - size) / 2);
    box.top = (int)((int64_t)slot->top + (height - size) / 2);
    box.right = box.left + size;
    box.bottom = box.top + size;
    vertices[0].x = vertices[2].x = box.left + (direction < 0 ? size * 2 / 3 : size / 3);
    vertices[1].x = box.left + (direction < 0 ? size / 3 : size * 2 / 3);
    vertices[0].y = box.top + size / 6;
    vertices[1].y = box.top + size / 2;
    vertices[2].y = box.bottom - size / 6;
    *bounds = box;
    points[0] = vertices[0];
    points[1] = vertices[1];
    points[2] = vertices[2];
    return 1;
}

/**
 * @brief Calculates two lines of plus or minus signs for TabView/Toolbar.
 * @param slot Full ordered borders in physical pixels, not NULL.
 * @param requested_size Requested side from 0 to 32767 physical pixels.
 * @param diagonal A non-zero value is selected by X, zero is selected by a plus sign.
 * @param actual_size The required output of the actual side is not less than 4; saved in case of error.
 * @param points Required independent array of two three-vertices broken; the last vertices
 *     repeats the second, the array does not intersect with slot/actual_size.
 * @return 1 on success, otherwise 0 without changing output; all arithmetic supports int32_t slot.
 */
int tkui_raster_cross_geometry(const tkui_core_rect *slot,
                               int requested_size,
                               int diagonal,
                               int *actual_size,
                               tkui_raster_point points[2][3])
{
    tkui_raster_point vertices[2][3];
    int64_t width, height;
    int size = requested_size, left, top, middle, index, vertex;
    if (!slot || !actual_size || !points || requested_size < 0 || requested_size > 32767)
    {
        return 0;
    }
    width = (int64_t)slot->right - slot->left;
    height = (int64_t)slot->bottom - slot->top;
    if (width < 0 || height < 0)
    {
        return 0;
    }
    if (width < size)
    {
        size = (int)width;
    }
    if (height < size)
    {
        size = (int)height;
    }
    if (size < 4)
    {
        return 0;
    }
    left = (int)((int64_t)slot->left + (width - size) / 2);
    top = (int)((int64_t)slot->top + (height - size) / 2);
    middle = size / 2;
    vertices[0][0].x = left;
    vertices[0][0].y = top + (diagonal ? 0 : middle);
    vertices[0][1].x = left + size;
    vertices[0][1].y = top + (diagonal ? size : middle);
    vertices[1][0].x = left + (diagonal ? size : middle);
    vertices[1][0].y = top;
    vertices[1][1].x = left + (diagonal ? 0 : middle);
    vertices[1][1].y = top + size;
    for (index = 0; index < 2; ++index)
    {
        vertices[index][2] = vertices[index][1];
        for (vertex = 0; vertex < 3; ++vertex)
        {
            points[index][vertex] = vertices[index][vertex];
        }
    }
    *actual_size = size;
    return 1;
}

/**
 * @brief Prepares a centered TreeView/Menu arrow with the native renderer's initial rounding.
 * @param slot Full ordered placement boundaries; not NULL.
 * @param requested_size The requested side is 0..32767 physical pixels.
 * @param expanded A non-zero value draws the direction down, zero is to the right.
 * @param bounds A full square output is required; alias slot is allowed.
 * @param points Mandatory independent array of three vertices; does not intersect with slot/bounds.
 * @return 1 with ready geometry, 0 without output change if error/side less than 4.
 */
int tkui_raster_chevron_geometry(const tkui_core_rect *slot,
                                 int requested_size,
                                 int expanded,
                                 tkui_core_rect *bounds,
                                 tkui_raster_point points[3])
{
    tkui_core_rect box;
    tkui_raster_point vertices[3];
    int64_t width, height;
    int size = requested_size;
    if (!slot || !bounds || !points || requested_size < 0 || requested_size > 32767)
    {
        return 0;
    }
    width = (int64_t)slot->right - slot->left;
    height = (int64_t)slot->bottom - slot->top;
    if (width < 0 || height < 0)
    {
        return 0;
    }
    if (width < size)
    {
        size = (int)width;
    }
    if (height < size)
    {
        size = (int)height;
    }
    if (size < 4)
    {
        return 0;
    }
    /* Differences are extended to subtraction: even slot INT_MIN..INT_MAX does not overflow int. */
    box.left = (int)((int64_t)slot->left + (width - size) / 2);
    box.top = (int)((int64_t)slot->top + (height - size) / 2);
    box.right = box.left + size;
    box.bottom = box.top + size;
    if (expanded)
    {
        vertices[0].x = box.left + size / 6;
        vertices[1].x = box.left + size / 2;
        vertices[2].x = box.right - size / 6;
        vertices[0].y = vertices[2].y = box.top + size / 3;
        vertices[1].y = box.bottom - size / 3;
    }
    else
    {
        vertices[0].x = vertices[2].x = box.left + size / 3;
        vertices[1].x = box.right - size / 3;
        vertices[0].y = box.top + size / 6;
        vertices[1].y = box.top + size / 2;
        vertices[2].y = box.bottom - size / 6;
    }
    *bounds = box;
    points[0] = vertices[0];
    points[1] = vertices[1];
    points[2] = vertices[2];
    return 1;
}

/** @brief A segment in eighths of a pixel; all differences are limited to the verified geometry. */
typedef struct marks_segment
{
    int x, y, dx, dy, length;
    int64_t length_squared;
} marks_segment;

/**
 * @brief Returns the integer part of the root without libm and 64-bit division.
 * @param value Non-negative square of length; root not greater than INT_MAX.
 * @return The whole part of the square root.
 */
static int marks_square_root(uint64_t value)
{
    uint64_t root = 0;
    uint64_t bit = (uint64_t)1 << 62;
    while (bit > value)
    {
        bit >>= 2;
    }
    while (bit)
    {
        if (value >= root + bit)
        {
            value -= root + bit;
            root = (root >> 1) + bit;
        }
        else
        {
            root >>= 1;
        }
        bit >>= 2;
    }
    return (int)root;
}

/**
 * @brief Prepares a limited visible segment for the previous integer sample.
 * @param segment Required output of coordinates in eighth parts of a pixel.
 * @param start Borrowed initial vertex; not NULL, passed span/visibility check.
 * @param end Borrowed endpoint; not NULL, passed span/visibility check.
 * @return Returns nothing; the dots are within 49152 pixels of the framebuffer.
 */
static void marks_prepare_segment(marks_segment *segment,
                                  const tkui_raster_point *start,
                                  const tkui_raster_point *end)
{
    segment->x = (int)((int64_t)start->x * RASTER_AA_COORDINATE_SCALE);
    segment->y = (int)((int64_t)start->y * RASTER_AA_COORDINATE_SCALE);
    segment->dx = (int)(((int64_t)end->x - start->x) * RASTER_AA_COORDINATE_SCALE);
    segment->dy = (int)(((int64_t)end->y - start->y) * RASTER_AA_COORDINATE_SCALE);
    segment->length_squared = tkui_raster_internal_distance_squared(segment->dx, segment->dy);
    segment->length = marks_square_root((uint64_t)segment->length_squared);
}

/**
 * @brief Checks the undercut of a thick section with rounded ends without fractional calculations.
 * @param segment Borrowing prepared slice; not NULL.
 * @param x The horizontal coordinate of the framebuffer subpoint in eighths of a pixel.
 * @param y The vertical coordinate of the framebuffer subpoint in eighths of a pixel.
 * @param radius The non-negative line radius in eighths of a pixel, not more than 131076.
 * @return 1 inside the line or round end; otherwise 0.
 */
static int marks_segment_contains(const marks_segment *segment, int x, int y, int radius)
{
    int dx = x - segment->x;
    int dy = y - segment->y;
    int64_t projection = (int64_t)dx * segment->dx + (int64_t)dy * segment->dy;
    int64_t radius_squared = tkui_raster_internal_distance_squared(radius, 0);
    int64_t cross, limit;
    if (projection <= 0)
    {
        return tkui_raster_internal_distance_squared(dx, dy) <= radius_squared;
    }
    if (projection >= segment->length_squared)
    {
        return tkui_raster_internal_distance_squared(dx - segment->dx, dy - segment->dy) <=
               radius_squared;
    }
    cross = (int64_t)dx * segment->dy - (int64_t)dy * segment->dx;
    limit = (int64_t)radius * segment->length;
    return cross >= -limit && cross <= limit;
}

/**
 * @brief Limits pixels to the full operation borders without subtracting int32_t coordinates.
 * @param bounds Borrowing operation boundaries; not NULL, can be empty.
 * @param clip Changeable safe clip inside framebuffer; not NULL.
 * @return 1 for orderly borders; 0 for inverted rectangle without clip change.
 */
static int marks_clip(const tkui_core_rect *bounds, tkui_core_rect *clip)
{
    if (!bounds || bounds->right < bounds->left || bounds->bottom < bounds->top)
    {
        return 0;
    }
    clip->left = tkui_raster_internal_max(clip->left, bounds->left);
    clip->top = tkui_raster_internal_max(clip->top, bounds->top);
    clip->right = tkui_raster_internal_min(clip->right, bounds->right);
    clip->bottom = tkui_raster_internal_min(clip->bottom, bounds->bottom);
    return 1;
}

/**
 * @brief Checks the size of the indicator without overflow at the outer limits of int32_t.
 * @param box Full indicator boundaries or NULL.
 * @param size Mandatory output of the smaller side in the range 1..32767.
 * @return 1 for success; 0 for NULL, empty borders, or too large small side.
 */
static int marks_size(const tkui_core_rect *box, int *size)
{
    int64_t width, height, minimum;
    if (!box)
    {
        return 0;
    }
    width = (int64_t)box->right - box->left;
    height = (int64_t)box->bottom - box->top;
    minimum = width < height ? width : height;
    if (minimum <= 0 || minimum > RASTER_MAX_DIMENSION)
    {
        return 0;
    }
    *size = (int)minimum;
    return 1;
}

/**
 * @brief Draws the combined cover of two segments after checking all arguments.
 * @param surface Borrowed framebuffer; not NULL.
 * @param bounds Borrowed cut-off area; non-NULL, empty is allowed.
 * @param points Borrowing three vertices with a span of no more than 32767 on each axis.
 * @param thickness Thickness 1..32767 physical pixels.
 * @param color RGB color; the senior byte is specified by surface->alpha.
 * @param opacity Strength of the outline on a scale of 0 to 255.
 * @return 1 for success or empty field; 0 for invalid arguments without writing.
 */
int tkui_raster_stroke(tkui_raster_surface *surface,
                       const tkui_core_rect *bounds,
                       const tkui_raster_point points[3],
                       int thickness,
                       uint32_t color)
{
    tkui_core_rect clip;
    marks_segment first, second;
    int64_t left, right, top, bottom, margin;
    int radius, index, x, y;
    if (!tkui_raster_internal_surface_clip(surface, &clip) || !marks_clip(bounds, &clip) ||
        !points || thickness < 1 || thickness > RASTER_MAX_DIMENSION)
    {
        return 0;
    }
    left = right = points[0].x;
    top = bottom = points[0].y;
    for (index = 1; index < 3; ++index)
    {
        if (points[index].x < left)
        {
            left = points[index].x;
        }
        if (points[index].x > right)
        {
            right = points[index].x;
        }
        if (points[index].y < top)
        {
            top = points[index].y;
        }
        if (points[index].y > bottom)
        {
            bottom = points[index].y;
        }
    }
    if (right - left > RASTER_MAX_DIMENSION || bottom - top > RASTER_MAX_DIMENSION)
    {
        return 0;
    }
    /* Vertex restriction is implemented in int64 before scaling: distant invisible lines do not
     * overflow subpoint coordinates and do not read the framebuffer. */
    margin = ((int64_t)thickness + 1) / 2 + 1;
    left -= margin;
    top -= margin;
    right += margin;
    bottom += margin;
    if (left > clip.left)
    {
        clip.left = left > clip.right ? clip.right : (int32_t)left;
    }
    if (top > clip.top)
    {
        clip.top = top > clip.bottom ? clip.bottom : (int32_t)top;
    }
    if (right < clip.right)
    {
        clip.right = right < clip.left ? clip.left : (int32_t)right;
    }
    if (bottom < clip.bottom)
    {
        clip.bottom = bottom < clip.top ? clip.top : (int32_t)bottom;
    }
    if (clip.left >= clip.right || clip.top >= clip.bottom)
    {
        return 1;
    }
    marks_prepare_segment(&first, &points[0], &points[1]);
    marks_prepare_segment(&second, &points[1], &points[2]);
    radius = thickness * RASTER_AA_COORDINATE_SCALE / 2;
    color = (color & 0xffffffu) | surface->alpha;
    for (y = clip.top; y < clip.bottom; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        for (x = clip.left; x < clip.right; ++x)
        {
            int center_x = x * RASTER_AA_COORDINATE_SCALE + RASTER_AA_COORDINATE_SCALE / 2;
            int center_y = y * RASTER_AA_COORDINATE_SCALE + RASTER_AA_COORDINATE_SCALE / 2;
            int sample_x, sample_y, covered = 0;
            if (!marks_segment_contains(
                    &first, center_x, center_y, radius + RASTER_AA_COORDINATE_SCALE) &&
                !marks_segment_contains(
                    &second, center_x, center_y, radius + RASTER_AA_COORDINATE_SCALE))
            {
                continue;
            }
            if (radius > RASTER_AA_COORDINATE_SCALE &&
                (marks_segment_contains(
                     &first, center_x, center_y, radius - RASTER_AA_COORDINATE_SCALE) ||
                 marks_segment_contains(
                     &second, center_x, center_y, radius - RASTER_AA_COORDINATE_SCALE)))
            {
                row[x] = color;
                continue;
            }
            for (sample_y = 0; sample_y < RASTER_AA_SAMPLES_PER_AXIS; ++sample_y)
            {
                for (sample_x = 0; sample_x < RASTER_AA_SAMPLES_PER_AXIS; ++sample_x)
                {
                    int sub_x = x * RASTER_AA_COORDINATE_SCALE + sample_x * 2 + 1;
                    int sub_y = y * RASTER_AA_COORDINATE_SCALE + sample_y * 2 + 1;
                    if (marks_segment_contains(&first, sub_x, sub_y, radius) ||
                        marks_segment_contains(&second, sub_x, sub_y, radius))
                    {
                        ++covered;
                    }
                }
            }
            if (covered)
            {
                row[x] =
                    tkui_raster_internal_blend(row[x], color, color, covered, 0) | surface->alpha;
            }
        }
    }
    return 1;
}

/**
 * @brief Calculates the standard vertices of the checkbox with the previous Windows MulDiv rounding.
 * @param surface Borrowed framebuffer; not NULL.
 * @param box Full positive geometry of the indicator; not NULL.
 * @param thickness The requested thickness in physical pixels; limited by size.
 * @param color RGB color; the older byte specifies the surface.
 * @return 1 for success, including side less than four; 0 for failure without writing.
 */
int tkui_raster_tick(tkui_raster_surface *surface,
                     const tkui_core_rect *box,
                     int thickness,
                     uint32_t color)
{
    tkui_core_rect clip;
    tkui_raster_point points[3];
    int size;
    if (!tkui_raster_internal_surface_clip(surface, &clip) || !marks_size(box, &size))
    {
        return 0;
    }
    if (size < 4)
    {
        return 1;
    }
    thickness = tkui_raster_internal_clamp(thickness, 1, size / 4);
    points[0].x = box->left + (size * 22 + 50) / 100;
    points[0].y = box->top + (size * 51 + 50) / 100;
    points[1].x = box->left + (size * 43 + 50) / 100;
    points[1].y = box->top + (size * 71 + 50) / 100;
    points[2].x = box->left + (size * 79 + 50) / 100;
    points[2].y = box->top + (size * 29 + 50) / 100;
    return tkui_raster_stroke(surface, box, points, thickness, color);
}

/**
 * @brief Places a partial mark and draws it with a common rounded rectangle.
 * @param surface Borrowed framebuffer; not NULL.
 * @param box Full positive indicator boundaries; not NULL.
 * @param thickness The requested thickness in physical pixels; limited by size.
 * @param color RGB color; the older byte specifies the surface.
 * @return 1 for success or too small geometry; 0 for failure without writing.
 */
int tkui_raster_indeterminate(tkui_raster_surface *surface,
                              const tkui_core_rect *box,
                              int thickness,
                              uint32_t color)
{
    tkui_core_rect clip, marker;
    int size;
    if (!tkui_raster_internal_surface_clip(surface, &clip) || !marks_size(box, &size))
    {
        return 0;
    }
    if (size < 4)
    {
        return 1;
    }
    thickness = tkui_raster_internal_clamp(thickness, 1, size / 2);
    marker = *box;
    marker.left += size / 4;
    marker.right -= size / 4;
    marker.top += (size - thickness) / 2;
    marker.bottom = marker.top + thickness;
    return tkui_raster_box(surface, &marker, color, color, thickness / 2);
}

/**
 * @brief Draws the outer contour without filling the inner surface, keeping the 4x4 sample.
 * @param surface Borrowed framebuffer; not NULL.
 * @param bounds Full positive boundaries of the figure; not NULL.
 * @param thickness The requested thickness in physical pixels.
 * @param radius The requested radius in physical pixels.
 * @param color RGB color; the senior byte is specified by surface->alpha.
 * @return 1 for success or empty clip; 0 for error without pixel change.
 */
static int marks_outline(tkui_raster_surface *surface,
                         const tkui_core_rect *bounds,
                         int thickness,
                         int radius,
                         uint32_t color,
                         unsigned opacity)
{
    tkui_core_rect clip, inner;
    int64_t width, height, size;
    int x, y, inner_radius;
    if (!tkui_raster_internal_surface_clip(surface, &clip) || !bounds)
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    size = width < height ? width : height;
    if (size <= 0)
    {
        return 0;
    }
    marks_clip(bounds, &clip);
    if (clip.left >= clip.right || clip.top >= clip.bottom)
    {
        return 1;
    }
    thickness = tkui_raster_internal_clamp(thickness, 1, RASTER_MAX_DIMENSION);
    if (thickness > (size + 1) / 2)
    {
        thickness = (int)((size + 1) / 2);
    }
    radius = tkui_raster_internal_clamp(radius, 0, RASTER_MAX_DIMENSION);
    if (radius > size / 2)
    {
        radius = (int)(size / 2);
    }
    inner = *bounds;
    if (size <= thickness * 2)
    {
        inner.right = inner.left;
        inner.bottom = inner.top;
    }
    else
    {
        inner.left += thickness;
        inner.top += thickness;
        inner.right -= thickness;
        inner.bottom -= thickness;
    }
    inner_radius = tkui_raster_internal_clamp(radius - thickness, 0, RASTER_MAX_DIMENSION);
    color &= 0xffffffu;
    for (y = clip.top; y < clip.bottom; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        int skip_left = inner.right;
        int skip_right = skip_left;
        if (y >= inner.top && y < inner.bottom)
        {
            skip_left = inner.left;
            skip_right = inner.right;
            if (y < inner.top + inner_radius || y >= inner.bottom - inner_radius)
            {
                skip_left += inner_radius;
                skip_right -= inner_radius;
            }
        }
        for (x = clip.left; x < clip.right; ++x)
        {
            int outer_samples, inner_samples, border_samples;
            /* This strip belongs entirely to both figures: the coverage difference is zero. */
            if (x >= skip_left && x < skip_right)
            {
                x = skip_right - 1;
                continue;
            }
            outer_samples = tkui_raster_internal_coverage(bounds, radius, x, y);
            inner_samples = tkui_raster_internal_coverage(&inner, inner_radius, x, y);
            border_samples = outer_samples - inner_samples;
            if (border_samples > 0)
            {
                row[x] = (opacity == 255
                              ? tkui_raster_internal_blend(row[x], color, color, 0, border_samples)
                              : tkui_core_color_mix(row[x],
                                                    color,
                                                    (opacity * border_samples + 8) /
                                                        RASTER_AA_SAMPLE_COUNT)) |
                         surface->alpha;
            }
        }
    }
    return 1;
}

/**
 * @brief Draws an opaque antialiased outline and keeps the inner pixels.
 * @param surface Borrowed framebuffer; not NULL.
 * @param bounds Full positive shape bounds in physical pixels; not NULL.
 * @param thickness Outline thickness in physical pixels.
 * @param radius Corner radius in physical pixels.
 * @param color RGB outline color.
 * @return 1 for success or an empty clip; 0 for invalid arguments without writing.
 */
int tkui_raster_outline(tkui_raster_surface *surface,
                        const tkui_core_rect *bounds,
                        int thickness,
                        int radius,
                        uint32_t color)
{
    return marks_outline(surface, bounds, thickness, radius, color, 255);
}

/**
 * @brief Keeps the theme focus hue as close as possible while making the glow visible.
 * @param focus RGB theme focus color.
 * @param background RGB surface underneath the glow.
 * @param opacity Peak glow opacity on a scale of 0 to 255.
 * @return RGB that reaches 3:1 after blending or the closest achievable color.
 */
static tkui_color marks_focus_color(tkui_color focus, tkui_color background, unsigned opacity)
{
    tkui_color endpoint;
    unsigned low = 0, high = 255;

    if (tkui_color_contrast(tkui_core_color_mix(background, focus, opacity), background) >= 3.0)
    {
        return focus;
    }

    endpoint =
        tkui_color_contrast(tkui_core_color_mix(background, 0, opacity), background) >
                tkui_color_contrast(tkui_core_color_mix(background, 0xffffffu, opacity), background)
            ? 0
            : 0xffffffu;
    while (low < high)
    {
        unsigned middle = (low + high) / 2;
        tkui_color candidate = tkui_core_color_mix(focus, endpoint, middle);
        if (tkui_color_contrast(tkui_core_color_mix(background, candidate, opacity), background) >=
            3.0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1;
        }
    }
    return tkui_core_color_mix(focus, endpoint, low);
}

/**
 * @brief Blends a softly feathered focus glow into the surface inside the target.
 * @param surface Borrowed framebuffer; not NULL.
 * @param bounds Full positive focus geometry in physical pixels; not NULL.
 * @param radius Corner radius in physical pixels.
 * @param scale Physical pixels per DIP, in (0, 512].
 * @param theme Borrowed resolved theme; not NULL.
 * @param background RGB color of the target under the glow.
 * @param high_contrast Nonzero for a solid indicator in system colors.
 * @return 1 for success or an empty clip; 0 for invalid arguments without writing.
 */
int tkui_raster_focus(tkui_raster_surface *surface,
                      const tkui_core_rect *bounds,
                      int radius,
                      float scale,
                      const tkui_theme *theme,
                      tkui_color background,
                      int high_contrast)
{
    enum
    {
        layers = 5,
        peak = 220
    };

    static const unsigned opacity[layers] = { 132, peak, 149, 75, 24 };
    tkui_core_rect clip;
    int64_t width, height, size;
    int layer, spread;
    tkui_color color;

    if (!bounds || !theme || !(scale > 0 && scale <= 512) ||
        !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    size = width < height ? width : height;
    if (size <= 0)
    {
        return 0;
    }
    marks_clip(bounds, &clip);
    if (clip.left >= clip.right || clip.top >= clip.bottom)
    {
        return 1;
    }
    if (high_contrast)
    {
        return tkui_raster_outline(surface,
                                   bounds,
                                   (int)(2 * scale + 0.5f),
                                   radius,
                                   tkui_core_focus_color(theme, background, 1));
    }

    radius = tkui_raster_internal_clamp(radius, 0, RASTER_MAX_DIMENSION);
    if (radius > size / 2)
    {
        radius = (int)(size / 2);
    }
    spread = tkui_raster_internal_max(1, (int)(layers * scale + 0.5f));
    /* Keep a clear center on compact controls and keep every inset inside the original bounds. */
    if (size < 2 * spread + 1)
    {
        spread = tkui_raster_internal_max(1, (int)((size - 1) / 2));
    }
    color = marks_focus_color(theme->focus, background, peak);
    for (layer = 0; layer < layers; ++layer)
    {
        int inset = layer * spread / layers;
        int thickness = (layer + 1) * spread / layers - inset;
        if (thickness > 0)
        {
            tkui_core_rect band = { bounds->left + inset,
                                    bounds->top + inset,
                                    bounds->right - inset,
                                    bounds->bottom - inset };
            marks_outline(surface,
                          &band,
                          thickness,
                          tkui_raster_internal_max(0, radius - inset),
                          color,
                          inset == 0 && spread < layers ? peak : opacity[layer]);
        }
    }
    return 1;
}
