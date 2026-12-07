/** @file tkui_raster_star.c @brief General geometry of stars with the previous rounding of the Windows renderer. */
#include "tkui_raster_star.h"
#include "tkui_raster_internal.h"

/**
 * @brief Repeats MulDiv rounding on limited local coordinates without OS API.
 * @param first Local coordinate/difference within 2^20 per module.
 * @param second Size/difference within 2^20 per module.
 * @param divisor Nonzero divisor within 2^20 by module.
 * @return The product divided with rounding to the nearest; halves are rounded from zero.
 * @note Contract: https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-muldiv
 */
static int star_muldiv(int first, int second, int divisor)
{
    int64_t product = (int64_t)first * second;
    if (divisor < 0)
    {
        product = -product;
        divisor = -divisor;
    }
    return product < 0 ? -(int)((-product + divisor / 2) / divisor)
                       : (int)((product + divisor / 2) / divisor);
}

/**
 * @brief Builds ten outer and inner vertices without dependence on the framebuffer.
 * @param size Side 1..32767 physical pixels.
 * @param stroke Thickness 1..32767 pixels.
 * @param fraction Final fraction 0..1.
 * @param shape Mandatory exit, saved on failure.
 * @return 1 if parameters are allowed, otherwise 0.
 */
int tkui_raster_star_prepare(int size, int stroke, double fraction, tkui_star_shape *shape)
{
    static const tkui_raster_point vertices[10] = { { 500, 0 },    { 612, 382 },  { 976, 382 },
                                                    { 682, 618 },  { 794, 1000 }, { 500, 764 },
                                                    { 206, 1000 }, { 318, 618 },  { 24, 382 },
                                                    { 388, 382 } };
    static const tkui_raster_point inward[10] = {
        { 0, 3554 },  { -749, 1000 },  { -2843, 1000 }, { -1148, -361 }, { -1855, -2771 },
        { 0, -1282 }, { 1855, -2771 }, { 1148, -361 },  { 2843, 1000 },  { 749, 1000 }
    };
    int index, inset;
    if (!shape || size < 1 || size > 32767 || stroke < 1 || stroke > 32767 ||
        !(fraction >= 0 && fraction <= 1))
    {
        return 0;
    }
    size *= 8;
    inset = stroke * 8;
    shape->has_inner = size > 8 * inset;
    shape->limit = fraction * size;
    for (index = 0; index < 10; ++index)
    {
        shape->outer[index].x = star_muldiv(vertices[index].x, size, 1000);
        shape->outer[index].y = star_muldiv(vertices[index].y, size, 1000);
        shape->inner[index].x = shape->outer[index].x + star_muldiv(inward[index].x, inset, 1000);
        shape->inner[index].y = shape->outer[index].y + star_muldiv(inward[index].y, inset, 1000);
    }
    return 1;
}

/**
 * @brief Sorts the intersections of a single substring with ten sides.
 * @param points Borrowing ten vertices in eighth parts of a pixel, not NULL.
 * @param y Local sub-coordinate Y.
 * @param intersections A mandatory array with 10 X coordinates.
 * @return Number of recorded crossings 0..10.
 */
static int star_intersections(const tkui_raster_point *points, int y, int *intersections)
{
    int index, count = 0;
    for (index = 0; index < 10; ++index)
    {
        const tkui_raster_point *first = &points[index];
        const tkui_raster_point *second = &points[(index + 1) % 10];
        if ((first->y <= y && second->y > y) || (second->y <= y && first->y > y))
        {
            int position = count;
            int x =
                first->x + star_muldiv(y - first->y, second->x - first->x, second->y - first->y);
            while (position > 0 && intersections[position - 1] > x)
            {
                intersections[position] = intersections[position - 1];
                --position;
            }
            intersections[position] = x;
            ++count;
        }
    }
    return count;
}

/**
 * @brief Prepares four substrings relative to the full star.
 * @param shape Verified geometry, not NULL.
 * @param y Local string 0..32766.
 * @param row Required output, not NULL.
 * @return Returns nothing; no memory is allocated.
 */
void tkui_raster_star_row(const tkui_star_shape *shape, int y, tkui_star_row *row)
{
    int sample;
    for (sample = 0; sample < 4; ++sample)
    {
        int coordinate = y * 8 + sample * 2 + 1;
        row->outer_count[sample] = star_intersections(shape->outer, coordinate, row->outer[sample]);
        row->inner_count[sample] =
            shape->has_inner ? star_intersections(shape->inner, coordinate, row->inner[sample]) : 0;
    }
}

/**
 * @brief Checks the local sub-thread between intersection pairs.
 * @param points Sorted intersections, not NULL.
 * @param count Number of elements 0..10.
 * @param x Local subcoordinate X.
 * @return 1 inside the loop, otherwise 0.
 */
static int star_contains(const int *points, int count, int x)
{
    int index;
    for (index = 0; index + 1 < count; index += 2)
    {
        if (x >= points[index] && x < points[index + 1])
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Calculates the fill and contour overlays with the previous native renderer sample.
 * @param shape Verified geometry, not NULL.
 * @param row Substrings of current Y, not NULL.
 * @param x Local column 0..32766.
 * @param fill Mandatory output of the number of fill subpoints.
 * @param border Mandatory output of the number of subpoints of the contour.
 * @return Returns nothing; the sum of the coverage does not exceed 16.
 */
void tkui_raster_star_samples(
    const tkui_star_shape *shape, const tkui_star_row *row, int x, int *fill, int *border)
{
    int sx, sy;
    *fill = *border = 0;
    for (sy = 0; sy < 4; ++sy)
    {
        for (sx = 0; sx < 4; ++sx)
        {
            int coordinate = x * 8 + sx * 2 + 1;
            if (!star_contains(row->outer[sy], row->outer_count[sy], coordinate))
            {
                continue;
            }
            if (!star_contains(row->inner[sy], row->inner_count[sy], coordinate))
            {
                ++*border;
            }
            else if (coordinate < shape->limit)
            {
                ++*fill;
            }
        }
    }
}

/**
 * @brief Draws a fractional star, keeping the alpha and pixels outside the intersection of the clip.
 * @param surface A valid framebuffer, not NULL.
 * @param star A full square with side 1..32767, not NULL.
 * @param stroke Contour thickness 1..32767.
 * @param fraction Final fraction 0..1.
 * @param fill The RGB fill color.
 * @param border The RGB outline color.
 * @return 1 on success, otherwise 0 without changing the framebuffer.
 */
int tkui_raster_star(tkui_raster_surface *surface,
                     const tkui_core_rect *star,
                     int stroke,
                     double fraction,
                     tkui_color fill,
                     tkui_color border)
{
    tkui_star_shape shape;
    tkui_core_rect clipped;
    int x, y;
    int64_t size;
    if (!tkui_raster_internal_surface_clip(surface, &clipped) || !star)
    {
        return 0;
    }
    size = (int64_t)star->right - star->left;
    if ((int64_t)star->bottom - star->top != size || size < 1 || size > 32767 ||
        !tkui_raster_star_prepare((int)size, stroke, fraction, &shape))
    {
        return 0;
    }
    clipped.left = tkui_raster_internal_max(clipped.left, star->left);
    clipped.top = tkui_raster_internal_max(clipped.top, star->top);
    clipped.right = tkui_raster_internal_min(clipped.right, star->right);
    clipped.bottom = tkui_raster_internal_min(clipped.bottom, star->bottom);
    for (y = clipped.top; y < clipped.bottom; ++y)
    {
        tkui_star_row row;
        tkui_raster_star_row(&shape, y - star->top, &row);
        for (x = clipped.left; x < clipped.right; ++x)
        {
            int fill_samples, border_samples;
            uint32_t *pixel = surface->pixels + (size_t)y * surface->stride_pixels + x;
            tkui_raster_star_samples(&shape, &row, x - star->left, &fill_samples, &border_samples);
            if (fill_samples || border_samples)
            {
                *pixel =
                    tkui_raster_internal_blend(*pixel, fill, border, fill_samples, border_samples) |
                    surface->alpha;
            }
        }
    }
    return 1;
}
