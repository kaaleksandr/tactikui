/** @file tkui_sdl_app_chart_draw.c @brief Theme-aware chart geometry and shared CPU drawing. */
#include "tkui_sdl_app_chart_internal.h"
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_theme.h>
#include "../core/tkui_raster_internal.h"
#include <SDL3/SDL_rect.h>
#include <math.h>
#include <stdlib.h>

enum
{
    CHART_AREA_COVERAGE = 64
};

/** @brief Endpoint slopes over one category interval, in physical pixels. */
typedef struct chart_curve
{
    double start, end;
} chart_curve;

/** @brief Colors resolved for one chart paint against its actual background. */
typedef struct chart_colors
{
    tkui_color text, background, border, grid, axis, highlight, reference_tint;
    tkui_color series[TKUI_CHART_MAX_SERIES];
    int high_contrast;
    int enabled;
} chart_colors;

/**
 * @brief Resolves the chart colors from the active theme and style.
 * @param node Borrowed live chart, which may be empty.
 * @param colors Required output palette with RGB values.
 * @return Nothing.
 */
static void chart_palette(const tkui_widget *node, chart_colors *colors)
{
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    const tkui_style *style = &node->state.style;
    unsigned mask = node->state.app->state.high_contrast ? 0 : style->override_mask;
    int high_contrast = node->state.app->state.high_contrast;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    tkui_color palette[] = { theme->accent, theme->success, theme->error,
                             theme->focus,  theme->pressed, theme->muted };
    size_t index;
    colors->background = mask & TKUI_STYLE_BACKGROUND ? style->background : theme->surface;
    colors->text = !enabled ? theme->muted : mask & TKUI_STYLE_TEXT ? style->text : theme->text;
    if (enabled && !(mask & TKUI_STYLE_TEXT))
    {
        colors->text =
            tkui_core_contrast_color(theme, high_contrast, colors->text, colors->background, 4.5);
    }
    colors->border = mask & TKUI_STYLE_BORDER ? style->border : theme->border;
    colors->grid = high_contrast ? theme->text : colors->border;
    colors->axis = tkui_core_contrast_color(theme,
                                            high_contrast,
                                            high_contrast ? theme->text : theme->control_border,
                                            colors->background,
                                            3.0);
    colors->highlight = theme->accent;
    colors->high_contrast = high_contrast;
    colors->enabled = enabled;
    colors->reference_tint = !enabled                           ? theme->muted
                             : high_contrast || !theme->success ? theme->text
                                                                : theme->success;
    if (!high_contrast && !theme->success)
    {
        /* Success is optional in the theme, so pick a green that reads on the chart surface. */
        palette[1] = tkui_color_contrast(0x197649, colors->background) >= 3.0 ? 0x197649 : 0x58c891;
    }
    for (index = 0; node->chart->data && index < node->chart->data->series_count; ++index)
    {
        const tkui_chart_owned_series *series = &node->chart->data->series[index];
        tkui_color requested = palette[index % (sizeof(palette) / sizeof(*palette))];
        if (high_contrast)
        {
            requested = series->type == TKUI_CHART_BAR ? theme->text : theme->accent;
        }
        if (!enabled)
        {
            colors->series[index] = theme->muted;
        }
        else if (!high_contrast && series->use_color)
        {
            colors->series[index] = series->color;
        }
        else
        {
            colors->series[index] =
                tkui_core_contrast_color(theme, high_contrast, requested, colors->background, 3.0);
        }
    }
}

/**
 * @brief Draws a nonempty rectangle with the shared raster.
 * @param surface Borrowed destination and clip.
 * @param rect Semi-open physical bounds. Empty rectangles are skipped.
 * @param color RGB fill.
 * @param radius Corner radius in physical pixels.
 * @return Nonzero on success.
 */
static int chart_box(tkui_raster_surface *surface,
                     tkui_core_rect rect,
                     tkui_color color,
                     int radius)
{
    return rect.left >= rect.right || rect.top >= rect.bottom ||
           tkui_raster_box(surface, &rect, color, color, radius);
}

/**
 * @brief Draws one chart line segment with round caps.
 * @param surface Borrowed destination and clip.
 * @param start First vertex in physical pixels.
 * @param end Second vertex in physical pixels.
 * @param stroke Positive thickness in physical pixels.
 * @param color RGB stroke.
 * @return Nonzero on success.
 */
static int chart_segment(tkui_raster_surface *surface,
                         tkui_raster_point start,
                         tkui_raster_point end,
                         int stroke,
                         tkui_color color)
{
    tkui_raster_point points[3];
    int extent = stroke / 2 + 1;
    tkui_core_rect bounds;
    if (llabs((int64_t)end.x - start.x) > RASTER_MAX_DIMENSION ||
        llabs((int64_t)end.y - start.y) > RASTER_MAX_DIMENSION)
    {
        SDL_Rect viewport = {
            -extent, -extent, surface->width + 2 * extent, surface->height + 2 * extent
        };
        /* Clip to the whole framebuffer so dirty rectangles share the same endpoints. */
        if (!SDL_GetRectAndLineIntersection(&viewport, &start.x, &start.y, &end.x, &end.y))
        {
            return 1;
        }
        if (llabs((int64_t)end.x - start.x) > RASTER_MAX_DIMENSION ||
            llabs((int64_t)end.y - start.y) > RASTER_MAX_DIMENSION)
        {
            tkui_raster_point middle = { (start.x + end.x) / 2, (start.y + end.y) / 2 };
            return chart_segment(surface, start, middle, stroke, color) &&
                   chart_segment(surface, middle, end, stroke, color);
        }
    }
    points[0] = start;
    points[1] = points[2] = end;
    bounds.left = tkui_raster_internal_min(start.x, end.x) - extent;
    bounds.top = tkui_raster_internal_min(start.y, end.y) - extent;
    bounds.right = tkui_raster_internal_max(start.x, end.x) + extent + 1;
    bounds.bottom = tkui_raster_internal_max(start.y, end.y) + extent + 1;
    return tkui_raster_stroke(surface, &bounds, points, stroke, color);
}

/**
 * @brief Blends a tint or a high-contrast pattern into already clipped framebuffer pixels.
 * @param surface Borrowed destination with validated dimensions and stride.
 * @param bounds Borrowed semi-open bounds inside the framebuffer, possibly empty.
 * @param color RGB tint or system color.
 * @param coverage Opacity from 0 to 255.
 * @param high_contrast Nonzero for a sparse pattern of opaque system-color pixels.
 * @return Nothing.
 */
static void chart_tint_clipped(tkui_raster_surface *surface,
                               const tkui_core_rect *bounds,
                               tkui_color color,
                               int coverage,
                               int high_contrast)
{
    int y;
    if (!coverage || bounds->left >= bounds->right)
    {
        return;
    }
    for (y = bounds->top; y < bounds->bottom; ++y)
    {
        uint32_t *row = surface->pixels + (size_t)y * surface->stride_pixels;
        int x;
        for (x = bounds->left; x < bounds->right; ++x)
        {
            if (!high_contrast)
            {
                row[x] = surface->alpha | tkui_core_color_mix(row[x], color, (unsigned)coverage);
            }
            else if (((x + y) & 7) == 0)
            {
                row[x] = surface->alpha | (color & 0x00ffffffu);
            }
        }
    }
}

/**
 * @brief Evaluates one monotone Hermite segment in physical pixels.
 * @param start First vertex in physical pixels.
 * @param end Second vertex in physical pixels.
 * @param curve Endpoint slopes over the segment, or NULL for a straight edge.
 * @param progress Fraction from zero to one along the segment.
 * @return Interpolated physical row between the two vertices.
 */
static double chart_curve_y(tkui_raster_point start,
                            tkui_raster_point end,
                            const chart_curve *curve,
                            double progress)
{
    double delta = (double)end.y - start.y;
    double y = start.y + delta * progress;
    if (curve)
    {
        y += progress * (1.0 - progress) *
             ((1.0 - progress) * (curve->start - delta) + progress * (delta - curve->end));
    }
    return y;
}

/**
 * @brief Fills one interpolated segment to zero using stable framebuffer coordinates.
 * @param surface Borrowed destination with validated dimensions and stride.
 * @param clip Borrowed safe physical clip within the framebuffer and dirty rectangle.
 * @param start First sample in physical pixels.
 * @param end Next sample in physical pixels, at or to the right of start.
 * @param curve Endpoint slopes over the segment, or NULL for a straight edge.
 * @param baseline Physical row representing zero.
 * @param color RGB series stroke.
 * @param high_contrast Nonzero to use a sparse pattern of opaque system-color pixels.
 * @return Nothing.
 */
static void chart_area_segment(tkui_raster_surface *surface,
                               const tkui_core_rect *clip,
                               tkui_raster_point start,
                               tkui_raster_point end,
                               const chart_curve *curve,
                               int baseline,
                               tkui_color color,
                               int high_contrast)
{
    int x;
    int right = tkui_raster_internal_min(end.x, clip->right);
    if (end.x <= start.x)
    {
        return;
    }

    for (x = tkui_raster_internal_max(start.x, clip->left); x < right; ++x)
    {
        double progress = (x + 0.5 - start.x) / ((double)end.x - start.x);
        double edge = chart_curve_y(start, end, curve, progress);
        int top = tkui_raster_internal_min((int)ceil(edge), baseline);
        int bottom = tkui_raster_internal_max((int)floor(edge), baseline);
        tkui_core_rect column = { x,
                                  tkui_raster_internal_max(top, clip->top),
                                  x + 1,
                                  tkui_raster_internal_min(bottom, clip->bottom) };
        /* Each segment owns a half-open X range so neighboring fills never blend twice. */
        chart_tint_clipped(surface, &column, color, CHART_AREA_COVERAGE, high_contrast);
        if (!high_contrast)
        {
            int row = (int)floor(edge);
            double fraction = edge - row;
            int coverage =
                (int)((edge < baseline ? 1.0 - fraction : fraction) * CHART_AREA_COVERAGE + 0.5);
            if (fraction > 0.0 && coverage && row >= clip->top && row < clip->bottom)
            {
                tkui_core_rect pixel = { x, row, x + 1, row + 1 };
                chart_tint_clipped(surface, &pixel, color, coverage, 0);
            }
        }
    }
}

/**
 * @brief Draws a complete legend row when it fits, then advances the plot area.
 * @param surface Borrowed destination and clip, or NULL to measure only.
 * @param data Borrowed series descriptors.
 * @param view Borrowed shaped captions.
 * @param colors Borrowed palette.
 * @param area Usable bounds in physical pixels. The top advances by drawn legend height.
 * @param gap Positive physical spacing.
 * @param stroke Positive physical line thickness.
 * @return Nonzero on success.
 */
static int chart_legend(tkui_raster_surface *surface,
                        const tkui_chart_data *data,
                        const tkui_chart_view *view,
                        const chart_colors *colors,
                        tkui_core_rect *area,
                        int gap,
                        int stroke)
{
    size_t index;
    int x = area->left;
    int row_height = view->legend_height + gap;
    int cutoff = area->top + (area->bottom - area->top) / 3;
    int marker_width = view->legend_height;
    int used_row = 0;
    for (index = 0; index < data->series_count; ++index)
    {
        const tkui_chart_caption *caption = &view->legend[index];
        int width = marker_width + gap + caption->width;
        int middle;
        if (!caption->layout || width > area->right - area->left)
        {
            continue;
        }
        if (width > area->right - x)
        {
            area->top += row_height;
            used_row = 0;
            x = area->left;
        }
        if (area->top + row_height > cutoff)
        {
            break;
        }
        used_row = 1;
        if (!surface)
        {
            x += width + 3 * gap;
            continue;
        }
        middle = area->top + view->legend_height / 2;
        if (data->series[index].type == TKUI_CHART_BAR)
        {
            int height = tkui_raster_internal_max(1, marker_width / 3);
            tkui_core_rect mark = { x, middle - height, x + marker_width, middle + height };
            if (!chart_box(surface, mark, colors->series[index], stroke))
            {
                return 0;
            }
        }
        else
        {
            tkui_raster_point start = { x + stroke, middle };
            tkui_raster_point end = { x + marker_width - stroke, middle };
            if (data->series[index].type == TKUI_CHART_AREA)
            {
                tkui_core_rect clip;
                if (!tkui_raster_internal_surface_clip(surface, &clip))
                {
                    return 0;
                }
                chart_area_segment(surface,
                                   &clip,
                                   start,
                                   end,
                                   NULL,
                                   middle + marker_width / 3,
                                   colors->series[index],
                                   colors->high_contrast);
            }
            if (!chart_segment(surface, start, end, stroke, colors->series[index]))
            {
                return 0;
            }
        }
        if (tkui_text_draw_surface(caption->layout,
                                   surface,
                                   x + marker_width + gap,
                                   middle - caption->height / 2,
                                   colors->text) != TKUI_TEXT_OK)
        {
            return 0;
        }
        x += width + 3 * gap;
    }
    if (used_row)
    {
        area->top += row_height;
    }
    return 1;
}

/**
 * @brief Maps a finite value to the chart's physical row.
 * @param data Borrowed model with a strictly increasing domain.
 * @param plot Positive semi-open plot bounds in pixels.
 * @param value Finite value within the domain, in axis units.
 * @return Physical framebuffer row.
 */
static int chart_y(const tkui_chart_data *data, const tkui_core_rect *plot, double value)
{
    double span = data->maximum - data->minimum;
    double fraction;
    if (isinf(span))
    {
        /* Halve the operands only when subtraction could overflow; tiny ranges retain precision. */
        fraction =
            (data->maximum * 0.5 - value * 0.5) / (data->maximum * 0.5 - data->minimum * 0.5);
    }
    else
    {
        fraction = (data->maximum - value) / span;
    }
    return plot->top + (int)(fraction * (plot->bottom - plot->top - 1) + 0.5);
}

/**
 * @brief Centers a sample in its evenly spaced category band.
 * @param plot Positive semi-open plot bounds in pixels.
 * @param category Zero-based index below count.
 * @param count Positive number of categories.
 * @return Physical framebuffer column.
 */
static int chart_x(const tkui_core_rect *plot, size_t category, size_t count)
{
    return plot->left + (int)((category + 0.5) * (plot->right - plot->left) / count);
}

/**
 * @brief Computes a shared monotone tangent at a sample.
 * @param slope Current segment slope in pixels of Y per pixel of X.
 * @param neighbor Adjacent segment slope in the same units.
 * @return Harmonic mean of slopes with matching signs, or zero at a turning point.
 */
static double chart_tangent(double slope, double neighbor)
{
    return slope * neighbor > 0.0 ? 2.0 * slope * neighbor / (slope + neighbor) : 0.0;
}

/**
 * @brief Resolves a curve for consecutive visible samples without connecting across missing values.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param data Borrowed chart model.
 * @param visible Nonempty category range.
 * @param series Borrowed series containing the two endpoints.
 * @param category Zero-based position of the second endpoint within the visible range.
 * @param start First vertex in physical pixels.
 * @param end Second vertex in physical pixels.
 * @return Endpoint slopes in physical pixels. Dense points use a straight segment.
 */
static chart_curve chart_segment_curve(const tkui_core_rect *plot,
                                       const tkui_chart_data *data,
                                       tkui_chart_category_range visible,
                                       const tkui_chart_owned_series *series,
                                       size_t category,
                                       tkui_raster_point start,
                                       tkui_raster_point end)
{
    int width = end.x - start.x;
    double delta = (double)end.y - start.y;
    chart_curve curve = { delta, delta };
    size_t sample = visible.first + category;
    if ((size_t)(plot->right - plot->left) >= 6 * visible.count && delta != 0.0)
    {
        double slope = delta / width;
        if (category >= 2 && !isnan(series->values[sample - 2]))
        {
            int previous = chart_x(plot, category - 2, visible.count);
            double y = chart_y(data, plot, series->values[sample - 2]);
            curve.start = chart_tangent(slope, (start.y - y) / (start.x - previous)) * width;
        }
        if (category + 1 < visible.count && !isnan(series->values[sample + 1]))
        {
            int next = chart_x(plot, category + 1, visible.count);
            double y = chart_y(data, plot, series->values[sample + 1]);
            curve.end = chart_tangent(slope, (y - end.y) / (next - end.x)) * width;
        }
    }
    return curve;
}

/**
 * @brief Strokes a curve with antialiased segments placed according to its curvature.
 * @param surface Borrowed destination and clip.
 * @param start First vertex in physical pixels.
 * @param end Second vertex in physical pixels.
 * @param curve Borrowed endpoint slopes.
 * @param stroke Positive thickness in physical pixels.
 * @param color RGB stroke.
 * @return Nonzero on success.
 */
static int chart_curve_stroke(tkui_raster_surface *surface,
                              tkui_raster_point start,
                              tkui_raster_point end,
                              const chart_curve *curve,
                              int stroke,
                              tkui_color color)
{
    int width = end.x - start.x;
    double delta = (double)end.y - start.y;
    double first = curve->start - delta, last = curve->end - delta;
    double curvature = 2.0 * fmax(fabs(2.0 * first + last), fabs(first + 2.0 * last));
    /* A chord deviates by at most curvature / (8 * steps * steps). Keeping shallow curves
     * in longer pieces also avoids quantizing their slopes repeatedly to the pixel grid. */
    int steps = (int)ceil(sqrt(curvature / 6.0));
    int step;
    tkui_raster_point previous = start;
    steps = tkui_raster_internal_min(steps, tkui_raster_internal_min(32, width / 4));
    if (steps < 2)
    {
        return chart_segment(surface, start, end, stroke, color);
    }
    for (step = 1; step <= steps; ++step)
    {
        int x = start.x + (int)((int64_t)width * step / steps);
        double progress = (double)(x - start.x) / width;
        tkui_raster_point point = { x,
                                    (int)floor(chart_curve_y(start, end, curve, progress) + 0.5) };
        if (!chart_segment(surface, previous, point, stroke, color))
        {
            return 0;
        }
        previous = point;
    }
    return 1;
}

/**
 * @brief Paints area fills in series order before chart outlines, columns and interaction rules.
 * @param surface Borrowed destination and current dirty rectangle.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param data Borrowed series model with zero in its numeric domain.
 * @param visible Nonempty category range in the data set.
 * @param colors Borrowed palette.
 * @param baseline Physical row representing zero.
 * @return Nonzero on success, zero for an invalid raster surface.
 */
static int chart_areas(tkui_raster_surface *surface,
                       const tkui_core_rect *plot,
                       const tkui_chart_data *data,
                       tkui_chart_category_range visible,
                       const chart_colors *colors,
                       int baseline)
{
    tkui_core_rect clip;
    size_t index;
    if (!tkui_raster_internal_surface_clip(surface, &clip))
    {
        return 0;
    }
    clip.left = tkui_raster_internal_max(clip.left, plot->left);
    clip.right = tkui_raster_internal_min(clip.right, plot->right);
    clip.top = tkui_raster_internal_max(clip.top, plot->top);
    clip.bottom = tkui_raster_internal_min(clip.bottom, plot->bottom);
    if (clip.left >= clip.right || clip.top >= clip.bottom)
    {
        return 1;
    }

    for (index = 0; index < data->series_count; ++index)
    {
        const tkui_chart_owned_series *series = &data->series[index];
        size_t category;
        if (series->type != TKUI_CHART_AREA)
        {
            continue;
        }
        for (category = 1; category < visible.count; ++category)
        {
            double first = series->values[visible.first + category - 1];
            double second = series->values[visible.first + category];
            tkui_raster_point start, end;
            chart_curve curve;
            if (isnan(first) || isnan(second))
            {
                continue;
            }
            start.x = chart_x(plot, category - 1, visible.count);
            start.y = chart_y(data, plot, first);
            end.x = chart_x(plot, category, visible.count);
            end.y = chart_y(data, plot, second);
            curve = chart_segment_curve(plot, data, visible, series, category, start, end);
            chart_area_segment(surface,
                               &clip,
                               start,
                               end,
                               &curve,
                               baseline,
                               colors->series[index],
                               colors->high_contrast);
        }
    }
    return 1;
}

/**
 * @brief Draws the grid and as many full scale and category labels as fit.
 * @param surface Borrowed destination and clip.
 * @param plot Positive semi-open plot bounds.
 * @param area Remaining content bounds including axes.
 * @param view Borrowed shaped captions.
 * @param visible Nonempty category range in the data set.
 * @param colors Borrowed palette.
 * @param gap Positive spacing in pixels.
 * @param show_ticks Nonzero to show numeric labels.
 * @param show_categories Nonzero to show category labels.
 * @return Nonzero on success.
 */
static int chart_axes(tkui_raster_surface *surface,
                      const tkui_core_rect *plot,
                      const tkui_core_rect *area,
                      const tkui_chart_view *view,
                      tkui_chart_category_range visible,
                      const chart_colors *colors,
                      int gap,
                      int show_ticks,
                      int show_categories)
{
    size_t index;
    int label_end = area->top;
    for (index = 0; index < TKUI_CHART_TICKS; ++index)
    {
        int y = plot->top +
                (int)((index * (plot->bottom - plot->top - 1) + (TKUI_CHART_TICKS - 1) / 2) /
                      (TKUI_CHART_TICKS - 1));
        tkui_core_rect rule = { plot->left, y, plot->right, y + 1 };
        const tkui_chart_caption *caption = &view->ticks[index];
        int label_top = y - caption->height / 2;
        if (!chart_box(surface, rule, colors->grid, 0))
        {
            return 0;
        }
        if (show_ticks && caption->layout && label_top >= label_end &&
            label_top + caption->height <= area->bottom)
        {
            if (tkui_text_draw_surface(caption->layout,
                                       surface,
                                       plot->left - gap - caption->width,
                                       label_top,
                                       colors->text) != TKUI_TEXT_OK)
            {
                return 0;
            }
            label_end = label_top + caption->height + 1;
        }
    }
    label_end = area->left;
    for (index = 0; show_categories && index < visible.count; ++index)
    {
        const tkui_chart_caption *caption = &view->categories[visible.first + index];
        int x = chart_x(plot, index, visible.count) - caption->width / 2;
        if (caption->layout && x >= label_end && x + caption->width <= area->right)
        {
            if (tkui_text_draw_surface(caption->layout,
                                       surface,
                                       x,
                                       plot->bottom + gap +
                                           (view->category_height - caption->height) / 2,
                                       colors->text) != TKUI_TEXT_OK)
            {
                return 0;
            }
            label_end = x + caption->width + gap;
        }
    }
    return 1;
}

/**
 * @brief Computes one column slot's horizontal bounds.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param data Borrowed model with at least one bar slot.
 * @param visible Nonempty visible category range.
 * @param category Zero-based position within the visible range.
 * @param slot Zero-based bar or stack slot.
 * @return Rectangle with horizontal bounds set and vertical bounds zeroed, in physical pixels.
 */
static tkui_core_rect chart_bar_slot(const tkui_core_rect *plot,
                                     const tkui_chart_data *data,
                                     tkui_chart_category_range visible,
                                     size_t category,
                                     size_t slot)
{
    double band = (double)(plot->right - plot->left) / visible.count;
    double width = band * 0.72 / data->bar_slots;
    double start = plot->left + (category + 0.14) * band + slot * width;
    int left = (int)floor(start);
    int right = (int)floor(start + width * 0.86);
    tkui_core_rect rect = { left, 0, tkui_raster_internal_max(left + 1, right), 0 };
    return rect;
}

/**
 * @brief Draws independent columns and stacked segments within each category.
 * @param surface Borrowed plot destination and clip.
 * @param plot Positive physical bounds.
 * @param data Borrowed model containing at least one bar series.
 * @param visible Nonempty category range in the data set.
 * @param colors Borrowed palette.
 * @param baseline Physical row representing zero.
 * @param radius Maximum corner radius in physical pixels.
 * @param high_contrast Nonzero to separate stacked segments painted in the same system color.
 * @return Nonzero on success.
 */
static int chart_bars(tkui_raster_surface *surface,
                      const tkui_core_rect *plot,
                      const tkui_chart_data *data,
                      tkui_chart_category_range visible,
                      const chart_colors *colors,
                      int baseline,
                      int radius,
                      int high_contrast)
{
    size_t index;
    for (index = 0; index < data->series_count; ++index)
    {
        const tkui_chart_owned_series *series = &data->series[index];
        size_t category;
        if (series->type != TKUI_CHART_BAR)
        {
            continue;
        }
        for (category = 0; category < visible.count; ++category)
        {
            size_t sample = visible.first + category;
            double value = series->values[sample];
            if (!isnan(value) && value != 0.0)
            {
                int start_y = baseline;
                int end_y;
                tkui_core_rect rect =
                    chart_bar_slot(plot, data, visible, category, series->bar_slot);
                if (series->intervals)
                {
                    start_y = chart_y(data, plot, series->intervals[sample].start);
                    end_y = chart_y(data, plot, series->intervals[sample].end);
                }
                else
                {
                    end_y = chart_y(data, plot, value);
                }
                rect.top = tkui_raster_internal_min(start_y, end_y);
                rect.bottom = tkui_raster_internal_max(start_y, end_y);
                if (!series->intervals)
                {
                    ++rect.bottom;
                }
                else if (high_contrast && series->intervals[sample].start != 0 &&
                         rect.bottom - rect.top > 1)
                {
                    int row = value < 0 ? rect.top : rect.bottom - 1;
                    tkui_core_rect separator = { rect.left, row, rect.right, row + 1 };
                    if (value < 0)
                    {
                        ++rect.top;
                    }
                    else
                    {
                        --rect.bottom;
                    }
                    if (!chart_box(surface, separator, colors->background, 0))
                    {
                        return 0;
                    }
                }
                /* Half-open segments share a straight edge without repainting a neighbor's row. */
                if (rect.top < rect.bottom &&
                    !chart_box(
                        surface, rect, colors->series[index], series->intervals ? 0 : radius))
                {
                    return 0;
                }
            }
        }
    }
    return 1;
}

/**
 * @brief Draws the outlines and markers of line and area series, breaking at missing values.
 * @param surface Borrowed plot destination and clip.
 * @param plot Positive physical bounds.
 * @param data Borrowed chart model.
 * @param visible Nonempty category range in the data set.
 * @param colors Borrowed palette.
 * @param stroke Positive thickness in physical pixels.
 * @return Nonzero on success.
 */
static int chart_lines(tkui_raster_surface *surface,
                       const tkui_core_rect *plot,
                       const tkui_chart_data *data,
                       tkui_chart_category_range visible,
                       const chart_colors *colors,
                       int stroke)
{
    size_t index;
    int show_points = (size_t)(plot->right - plot->left) / visible.count >= (size_t)(4 * stroke);
    for (index = 0; index < data->series_count; ++index)
    {
        const tkui_chart_owned_series *series = &data->series[index];
        size_t category;
        tkui_raster_point previous = { 0, 0 };
        int connected = 0;
        if (series->type == TKUI_CHART_BAR)
        {
            continue;
        }
        for (category = 0; category < visible.count; ++category)
        {
            double value = series->values[visible.first + category];
            tkui_raster_point point;
            tkui_core_rect marker;
            if (isnan(value))
            {
                connected = 0;
                continue;
            }
            point.x = chart_x(plot, category, visible.count);
            point.y = chart_y(data, plot, value);
            if (connected)
            {
                chart_curve curve =
                    chart_segment_curve(plot, data, visible, series, category, previous, point);
                if (!chart_curve_stroke(
                        surface, previous, point, &curve, stroke, colors->series[index]))
                {
                    return 0;
                }
            }
            marker.left = point.x - stroke;
            marker.right = point.x + stroke + 1;
            marker.top = point.y - stroke;
            marker.bottom = point.y + stroke + 1;
            if ((show_points ||
                 (!connected && (category + 1 == visible.count ||
                                 isnan(series->values[visible.first + category + 1])))) &&
                !chart_box(surface, marker, colors->series[index], stroke))
            {
                return 0;
            }
            previous = point;
            connected = 1;
        }
    }
    return 1;
}

/**
 * @brief Places a colored marker at each finite value in the inspected category.
 * @param surface Borrowed destination and marks clip.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param data Borrowed chart model.
 * @param visible Nonempty category range.
 * @param category Zero-based position within the visible range.
 * @param colors Borrowed palette.
 * @param radius Positive radius in physical pixels.
 * @return Nonzero on success.
 */
static int chart_inspection_markers(tkui_raster_surface *surface,
                                    const tkui_core_rect *plot,
                                    const tkui_chart_data *data,
                                    tkui_chart_category_range visible,
                                    size_t category,
                                    const chart_colors *colors,
                                    int radius)
{
    size_t index;
    size_t sample = visible.first + category;
    int anchor = chart_x(plot, category, visible.count);
    for (index = 0; index < data->series_count; ++index)
    {
        const tkui_chart_owned_series *series = &data->series[index];
        double value = series->values[sample];
        int x = anchor, y;
        int size = radius;
        tkui_core_rect mark;
        if (isnan(value))
        {
            continue;
        }
        if (series->type == TKUI_CHART_BAR)
        {
            tkui_core_rect bar = chart_bar_slot(plot, data, visible, category, series->bar_slot);
            x = bar.left + (bar.right - bar.left) / 2;
            size = tkui_raster_internal_min(size, (bar.right - bar.left - 1) / 2);
            if (size < 1 || value == 0.0)
            {
                continue;
            }
            if (series->intervals)
            {
                value = series->intervals[sample].end;
            }
        }
        y = chart_y(data, plot, value);
        mark = (tkui_core_rect){ x - size, y - size, x + size + 1, y + size + 1 };
        if (!tkui_raster_circle(surface, &mark, colors->background, colors->series[index]))
        {
            return 0;
        }
    }
    return 1;
}

tkui_status tkui_sdl_app_chart_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    const tkui_window *window = tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int control_height = node->state.app->state.effective_theme.control_height;
    (void)width;
    (void)context;
    *extent = tkui_sdl_app_px(window, vertical ? 6 * control_height : 10 * control_height);
    return TKUI_OK;
}

/** @brief Physical chart content, plot and spacing shared by painting and hit testing. */
typedef struct chart_placement
{
    tkui_core_rect content, area, plot;
    int radius, stroke, gap, show_ticks, show_categories;
} chart_placement;

/**
 * @brief Reserves space for the legend and axes independently of the dirty rectangle.
 * @param node Borrowed live chart.
 * @param window Borrowed DPI owner.
 * @param placement Required zero-initialized output in physical pixels.
 * @return Nonzero if the chart has data and a drawable plot.
 */
static int chart_place(const tkui_widget *node,
                       const tkui_window *window,
                       chart_placement *placement)
{
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    const tkui_style *style = &node->state.style;
    const tkui_chart_view *view = node->chart->view;
    unsigned mask = node->state.app->state.high_contrast ? 0 : style->override_mask;
    int radius = tkui_sdl_app_px(window, mask & TKUI_STYLE_RADIUS ? style->radius : theme->radius);
    int stroke = tkui_raster_internal_max(1, tkui_sdl_app_px(window, 2));
    int gap = tkui_raster_internal_max(2, tkui_sdl_app_px(window, theme->spacing / 2));
    int padding = tkui_sdl_app_px(window,
                                  mask & TKUI_STYLE_PADDING    ? style->padding
                                  : node->state.layout.padding ? node->state.layout.padding
                                                               : theme->spacing);
    tkui_core_rect area = node->state.layout_bounds, plot;
    placement->radius = radius;
    placement->stroke = stroke;
    placement->gap = gap;
    padding = tkui_raster_internal_max(padding, tkui_raster_frame_inset(radius));
    area.left += padding;
    area.right -= padding;
    area.top += padding;
    area.bottom -= padding;
    if (!view || area.right <= area.left || area.bottom <= area.top)
    {
        return 0;
    }
    placement->content = area;
    chart_legend(NULL, node->chart->data, view, NULL, &area, gap, stroke);
    placement->area = area;
    plot = area;
    placement->show_ticks = view->tick_width + gap < (area.right - area.left) / 2 &&
                            view->tick_height + gap < (area.bottom - area.top) / 2;
    placement->show_categories =
        view->category_height && view->category_height + gap < (area.bottom - area.top) / 2;
    if (placement->show_ticks)
    {
        plot.left += view->tick_width + gap;
        plot.top += view->tick_height / 2;
        plot.bottom -= (view->tick_height + 1) / 2;
    }
    if (placement->show_categories)
    {
        plot.bottom =
            tkui_raster_internal_min(plot.bottom, area.bottom - view->category_height - gap);
    }
    plot.top = tkui_raster_internal_max(plot.top, area.top + stroke);
    plot.bottom = tkui_raster_internal_min(plot.bottom, area.bottom - stroke);
    placement->plot = plot;
    return plot.right > plot.left && plot.bottom > plot.top;
}

/**
 * @brief Maps window pointer coordinates to a category band within the plot.
 * @param window Borrowed DPI owner.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param visible Nonempty category range in the data set.
 * @param x Horizontal pointer coordinate in window units.
 * @param y Vertical pointer coordinate in window units.
 * @return One-based category, or zero outside the plot.
 */
static size_t chart_hit(const tkui_window *window,
                        const tkui_core_rect *plot,
                        tkui_chart_category_range visible,
                        float x,
                        float y)
{
    int32_t px, py;
    if (!tkui_core_point_to_pixels(x,
                                   y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &px,
                                   &py) ||
        px < plot->left || px >= plot->right || py < plot->top || py >= plot->bottom)
    {
        return 0;
    }
    return visible.first + 1 +
           (size_t)((uint64_t)(px - plot->left) * visible.count / (plot->right - plot->left));
}

/**
 * @brief Tests whether a full-data category is currently visible.
 * @param visible Visible range in the data set.
 * @param category One-based full-data category, or zero for no category.
 * @return Nonzero if the category is in the range.
 */
static int chart_category_visible(tkui_chart_category_range visible, size_t category)
{
    return category > visible.first && category <= visible.first + visible.count;
}

/**
 * @brief Tints a clipped plot rectangle without erasing any underlying reference band.
 * @param surface Borrowed destination and current dirty rectangle.
 * @param bounds Semi-open rectangle in physical pixels.
 * @param color RGB tint or system color.
 * @param coverage Opacity from 0 to 255.
 * @param high_contrast Nonzero for a sparse pattern of opaque system-color pixels.
 * @return Nonzero on success, including an empty clip.
 */
static int chart_tint(tkui_raster_surface *surface,
                      tkui_core_rect bounds,
                      tkui_color color,
                      int coverage,
                      int high_contrast)
{
    tkui_core_rect clip;
    if (!tkui_raster_internal_surface_clip(surface, &clip))
    {
        return 0;
    }
    bounds.left = tkui_raster_internal_max(bounds.left, clip.left);
    bounds.right = tkui_raster_internal_min(bounds.right, clip.right);
    bounds.top = tkui_raster_internal_max(bounds.top, clip.top);
    bounds.bottom = tkui_raster_internal_min(bounds.bottom, clip.bottom);
    chart_tint_clipped(surface, &bounds, color, coverage, high_contrast);
    return 1;
}

/**
 * @brief Draws only the visible portion of each reference band before axes and marks.
 * @param surface Borrowed destination and dirty rectangle.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param chart Borrowed chart with committed data and reference bands.
 * @param colors Borrowed palette with semantic and system defaults.
 * @return Nonzero on success, including absent or out-of-range bands.
 */
static int chart_reference_bands(tkui_raster_surface *surface,
                                 const tkui_core_rect *plot,
                                 const tkui_sdl_app_chart *chart,
                                 const chart_colors *colors)
{
    const tkui_chart_data *data = chart->data;
    size_t index;
    for (index = 0; index < chart->reference_band_count; ++index)
    {
        const tkui_chart_reference_band *band = &chart->reference_bands[index];
        double lower = band->lower > data->minimum ? band->lower : data->minimum;
        double upper = band->upper < data->maximum ? band->upper : data->maximum;
        tkui_color tint = band->use_color && colors->enabled && !colors->high_contrast
                              ? band->color
                              : colors->reference_tint;
        tkui_core_rect bounds;
        if (lower >= upper)
        {
            continue;
        }
        bounds.left = plot->left;
        bounds.right = plot->right;
        bounds.top = chart_y(data, plot, upper);
        bounds.bottom = chart_y(data, plot, lower) + 1;
        if (!chart_tint(surface, bounds, tint, 48, colors->high_contrast))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Paints the active category band before grid lines and data marks.
 * @param surface Borrowed destination and current dirty rectangle.
 * @param plot Borrowed nonempty physical plot bounds.
 * @param category One-based active category within count.
 * @param count Number of categories, positive.
 * @param colors Borrowed palette with a theme tint and system boundary color.
 * @param coverage Opacity from 0 to 255.
 * @return Nonzero on success.
 */
static int chart_highlight_band(tkui_raster_surface *surface,
                                const tkui_core_rect *plot,
                                size_t category,
                                size_t count,
                                const chart_colors *colors,
                                int coverage)
{
    uint64_t width = plot->right - plot->left;
    /* Match the rounded-up physical edges of the integer category hit test. */
    int start = plot->left + (int)(((category - 1) * width + count - 1) / count);
    int end = plot->left + (int)((category * width + count - 1) / count);
    tkui_core_rect band = {
        tkui_raster_internal_min(start, plot->right - 1), plot->top, end, plot->bottom
    };
    band.right = tkui_raster_internal_max(band.left + 1, band.right);
    if (colors->high_contrast)
    {
        tkui_core_rect leading = { band.left, band.top, band.left + 1, band.bottom };
        tkui_core_rect trailing = { band.right - 1, band.top, band.right, band.bottom };
        return chart_box(surface, leading, colors->axis, 0) &&
               chart_box(surface, trailing, colors->axis, 0);
    }
    return chart_tint(surface, band, colors->highlight, coverage, 0);
}

/**
 * @brief Paints the dashed reference and its optional caption above or below the line.
 * @param surface Borrowed destination and dirty rectangle.
 * @param chart Borrowed chart with committed data and prepared text.
 * @param placement Borrowed physical plot bounds and metrics.
 * @param colors Borrowed contrast-aware palette.
 * @return Nonzero on success, including hidden lines and captions that do not fit.
 */
static int chart_reference_line(tkui_raster_surface *surface,
                                const tkui_sdl_app_chart *chart,
                                const chart_placement *placement,
                                const chart_colors *colors)
{
    const tkui_core_rect *plot = &placement->plot;
    const tkui_chart_caption *caption = &chart->view->reference;
    double value = chart->reference_value;
    int gap = placement->gap, dash = 3 * gap, stride = dash + 2 * gap;
    tkui_core_rect line, label;
    if (!chart->reference_visible || value < chart->data->minimum || value > chart->data->maximum)
    {
        return 1;
    }

    line.left = plot->left;
    line.top = chart_y(chart->data, plot, value);
    line.bottom = line.top + 1;
    /* Anchor the dash phase to the plot rather than the dirty rectangle. */
    if (surface->clip.left > plot->left)
    {
        int first = tkui_raster_internal_min(surface->clip.left, plot->right) - plot->left;
        line.left += first / stride * stride;
    }
    for (; line.left < plot->right && line.left < surface->clip.right; line.left += stride)
    {
        line.right = tkui_raster_internal_min(line.left + dash, plot->right);
        if (!chart_box(surface, line, colors->text, 0))
        {
            return 0;
        }
    }

    if (!caption->layout || caption->width + 4 * gap > plot->right - plot->left)
    {
        return 1;
    }
    label.right = plot->right - gap;
    label.left = label.right - caption->width - 2 * gap;
    label.bottom = line.top - gap;
    label.top = label.bottom - caption->height;
    if (label.top < plot->top)
    {
        label.top = line.bottom + gap;
        label.bottom = label.top + caption->height;
    }
    if (label.bottom > plot->bottom)
    {
        return 1;
    }
    return chart_box(surface, label, colors->background, gap) &&
           tkui_text_draw_surface(
               caption->layout, surface, label.left + gap, label.top, colors->text) == TKUI_TEXT_OK;
}

/**
 * @brief Draws the category detail card inside the chart's visible content.
 * @param surface Borrowed destination and current dirty rectangle.
 * @param window Borrowed owner of the actual viewport.
 * @param node Borrowed chart with committed data.
 * @param placement Borrowed stable physical geometry.
 * @param category One-based active category.
 * @param anchor Horizontal physical position of the active category.
 * @param colors Borrowed contrast-aware chart palette.
 * @return Nonzero on success, including compact geometry that cannot hold a card.
 */
static int chart_draw_details(tkui_raster_surface *surface,
                              const tkui_window *window,
                              const tkui_widget *node,
                              const chart_placement *placement,
                              size_t category,
                              int anchor,
                              const chart_colors *colors)
{
    tkui_sdl_input_target target;
    tkui_core_rect available = placement->area, card;
    const tkui_chart_view *view = node->chart->view;
    const tkui_chart_data *data = node->chart->data;
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    int gap = placement->gap, width, height = 0, y;
    int swatch = tkui_raster_internal_max(3, 2 * placement->stroke + 1);
    int gutter = swatch + gap;
    int left = anchor, right = anchor;
    size_t index, lines = 0;
    tkui_color border = node->state.app->state.high_contrast ? colors->text : theme->control_border;
    tkui_sdl_app_input_read((tkui_widget *)node, &target, (void *)window);
    available.left = tkui_raster_internal_max(available.left, target.hit.clip.left);
    available.right = tkui_raster_internal_min(available.right, target.hit.clip.right);
    available.top = tkui_raster_internal_max(available.top, target.hit.clip.top);
    available.bottom = tkui_raster_internal_min(available.bottom, target.hit.clip.bottom);
    width = available.right - available.left - 2 * gap;
    if (width < 4 * gutter)
    {
        gutter = 0;
    }
    if (width <= 0 || available.bottom - available.top <= 2 * gap ||
        tkui_sdl_app_chart_details(node->chart, category, width - gutter) != TKUI_OK)
    {
        return 1;
    }
    for (index = 0; index < view->detail_count; ++index)
    {
        int next = height + view->details[index].height;
        if (next + 2 * gap > available.bottom - available.top)
        {
            break;
        }
        height = next;
        ++lines;
    }
    if (lines < 2)
    {
        return 1;
    }
    width = view->detail_width + 2 * gap + gutter;
    if (data->bar_slots)
    {
        tkui_chart_category_range visible = node->chart->visible;
        size_t local = category - visible.first - 1;
        tkui_core_rect first = chart_bar_slot(&placement->plot, data, visible, local, 0);
        tkui_core_rect last =
            chart_bar_slot(&placement->plot, data, visible, local, data->bar_slots - 1);
        left = tkui_raster_internal_min(left, first.left);
        right = tkui_raster_internal_max(right, last.right);
    }
    card.left = right + gap;
    if (card.left + width > available.right)
    {
        card.left = left - gap - width;
    }
    card.left = tkui_raster_internal_max(
        available.left, tkui_raster_internal_min(card.left, available.right - width));
    card.right = card.left + width;
    card.top = available.top;
    card.bottom = card.top + height + 2 * gap;
    if (!tkui_raster_theme_box(surface,
                               &card,
                               colors->background,
                               border,
                               tkui_raster_internal_min(placement->radius, gap),
                               node->state.app->state.high_contrast ? NULL : theme,
                               tkui_sdl_app_px(window, 5),
                               TKUI_RELIEF_RAISED))
    {
        return 0;
    }
    y = card.top + gap;
    for (index = 0; index < lines; ++index)
    {
        const tkui_chart_caption *caption = &view->details[index];
        size_t series = view->detail_series[index];
        int x = card.left + gap;
        if (series && gutter)
        {
            int top = y + (caption->height - swatch) / 2;
            tkui_core_rect dot = { x, top, x + swatch, top + swatch };
            tkui_color color = colors->series[series - 1];
            if (!tkui_raster_circle(surface, &dot, color, color))
            {
                return 0;
            }
            x += gutter;
        }
        if (tkui_text_draw_surface(caption->layout, surface, x, y, colors->text) != TKUI_TEXT_OK)
        {
            return 0;
        }
        y += caption->height;
    }
    return 1;
}

/**
 * @brief Draws the chart panel, plot, legend, focus, and category details when visible.
 * @param surface Borrowed framebuffer with ancestor and dirty clip; not NULL.
 * @param window Borrowed live window with the current DPI and keyboard focus; not NULL.
 * @param node Borrowed placed Chart with committed data and layout; not NULL.
 * @param now Current animation time in milliseconds modulo 2^32.
 * @return SDL_OK when drawn or compact geometry leaves the plot empty, or a rendering error.
 */
tkui_sdl_status tkui_sdl_app_chart_draw(tkui_raster_surface *surface,
                                        const tkui_window *window,
                                        const tkui_widget *node,
                                        uint32_t now)
{
    const tkui_chart_data *data = node->chart->data;
    const tkui_chart_view *view = node->chart->view;
    const tkui_chart_category_range visible = node->chart->visible;
    tkui_core_rect bounds = node->state.layout_bounds, area, plot, rule;
    tkui_raster_surface marks = *surface;
    chart_colors colors;
    chart_placement placement = { 0 };
    int baseline, anchor = 0, hover_share = 0, pin_share = 0, marker_radius;
    size_t active = 0, guide = 0;
    int placed = chart_place(node, window, &placement);

    chart_palette(node, &colors);
    if (!tkui_raster_theme_box(surface,
                               &bounds,
                               colors.background,
                               colors.border,
                               placement.radius,
                               colors.enabled && !node->state.app->state.high_contrast
                                   ? &node->state.app->state.effective_theme
                                   : NULL,
                               tkui_sdl_app_px(window, 5),
                               TKUI_RELIEF_RAISED))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (view && window->input.focused == node->state.id && window->input.keyboard_active &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
        !tkui_raster_focus(surface,
                           &bounds,
                           placement.radius,
                           window->size.display_scale,
                           &node->state.app->state.effective_theme,
                           colors.background,
                           node->state.app->state.high_contrast))
    {
        return TKUI_SDL_PLATFORM;
    }
    area = placement.content;
    if (placement.content.right > placement.content.left &&
        !chart_legend(surface, data, view, &colors, &area, placement.gap, placement.stroke))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (!placed)
    {
        return TKUI_SDL_OK;
    }
    plot = placement.plot;
    if (!chart_reference_bands(surface, &plot, node->chart, &colors))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (colors.enabled)
    {
        if (chart_category_visible(visible, node->chart->pinned))
        {
            active = node->chart->pinned;
        }
        if (!active && node->chart->hover && node->state.hover && window->input.pointer_valid)
        {
            active =
                chart_hit(window, &plot, visible, window->input.pointer_x, window->input.pointer_y);
        }
        guide = active;
        if (node->state.app->state.animate_controls && !colors.high_contrast)
        {
            hover_share = tkui_motion_sample(&node->state.hover_motion, now);
            pin_share = tkui_motion_sample(&node->state.press_motion, now);
            if (!guide && chart_category_visible(visible, node->chart->guide_category))
            {
                guide = node->chart->guide_category;
            }
        }
        else
        {
            hover_share = active ? 255 : 0;
            pin_share = active && active == node->chart->pinned ? 255 : 0;
        }
    }
    if (guide && hover_share && node->chart->highlight == TKUI_CHART_HIGHLIGHT_BAND &&
        !chart_highlight_band(surface,
                              &plot,
                              guide - visible.first,
                              visible.count,
                              &colors,
                              (32 * hover_share + 32 * pin_share + 127) / 255))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (!chart_axes(surface,
                    &plot,
                    &area,
                    view,
                    visible,
                    &colors,
                    placement.gap,
                    placement.show_ticks,
                    placement.show_categories))
    {
        return TKUI_SDL_PLATFORM;
    }
    baseline =
        data->minimum <= 0.0 && data->maximum >= 0.0 ? chart_y(data, &plot, 0.0) : plot.bottom - 1;
    if (data->has_area && !chart_areas(surface, &plot, data, visible, &colors, baseline))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (guide && hover_share && node->chart->highlight == TKUI_CHART_HIGHLIGHT_LINE)
    {
        int x = chart_x(&plot, guide - visible.first - 1, visible.count);
        rule = (tkui_core_rect){ x, plot.top, x + 1, plot.bottom };
        if (!chart_tint(surface, rule, colors.axis, hover_share, 0))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    rule.left = plot.left;
    rule.right = plot.right;
    rule.top = baseline;
    rule.bottom = baseline + 1;
    if (!chart_box(surface, rule, colors.axis, 0))
    {
        return TKUI_SDL_PLATFORM;
    }
    marks.clip.left = tkui_raster_internal_max(surface->clip.left, plot.left);
    marks.clip.right = tkui_raster_internal_min(surface->clip.right, plot.right);
    marker_radius = placement.stroke + (placement.stroke * hover_share + 127) / 255;
    marks.clip.top = tkui_raster_internal_max(
        surface->clip.top, tkui_raster_internal_max(area.top, plot.top - marker_radius));
    marks.clip.bottom = tkui_raster_internal_min(
        surface->clip.bottom,
        tkui_raster_internal_min(area.bottom,
                                 plot.bottom +
                                     (placement.show_categories ? placement.gap : marker_radius)));
    if (marks.clip.left < marks.clip.right && marks.clip.top < marks.clip.bottom &&
        ((data->bar_slots && !chart_bars(&marks,
                                         &plot,
                                         data,
                                         visible,
                                         &colors,
                                         baseline,
                                         placement.radius,
                                         node->state.app->state.high_contrast)) ||
         !chart_lines(&marks, &plot, data, visible, &colors, placement.stroke)))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (!chart_reference_line(surface, node->chart, &placement, &colors))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (active)
    {
        anchor = chart_x(&plot, active - visible.first - 1, visible.count);
        if (!chart_inspection_markers(
                &marks, &plot, data, visible, active - visible.first - 1, &colors, marker_radius) ||
            !chart_draw_details(surface, window, node, &placement, active, anchor, &colors))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Applies one navigation key without interfering with window shortcuts.
 * @param chart Borrowed interactive chart containing at least one category.
 * @param event Borrowed key-down event.
 * @return Nonzero for a chart navigation command.
 */
static int chart_key(tkui_sdl_app_chart *chart, const tkui_sdl_event *event)
{
    tkui_chart_category_range visible = chart->visible;
    size_t first = visible.first + 1;
    size_t last = visible.first + visible.count;
    size_t active = chart_category_visible(visible, chart->pinned) ? chart->pinned : chart->hover;
    if (event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER))
    {
        return 0;
    }
    switch (event->key)
    {
        case TKUI_SDL_KEY_LEFT:
            chart->pinned = active > first ? active - 1 : first;
            break;
        case TKUI_SDL_KEY_RIGHT:
            chart->pinned = active < first ? first : active < last ? active + 1 : last;
            break;
        case TKUI_SDL_KEY_HOME:
            chart->pinned = first;
            break;
        case TKUI_SDL_KEY_END:
            chart->pinned = last;
            break;
        case TKUI_SDL_KEY_ENTER:
        case ' ':
            if (!event->repeat)
            {
                chart->pinned = chart->pinned == active && active         ? 0
                                : chart_category_visible(visible, active) ? active
                                                                          : first;
            }
            break;
        case TKUI_SDL_KEY_ESCAPE:
            if (!chart->pinned && !chart->hover)
            {
                return 0;
            }
            chart->hover = chart->pinned = 0;
            break;
        default:
            return 0;
    }
    return 1;
}

/**
 * @brief Resizes the category window while keeping the anchor near its previous plot position.
 * @param chart Borrowed chart with committed data and a nonempty visible range.
 * @param anchor One-based category within the visible range.
 * @param zoom_in Nonzero to narrow the range, zero to expand it.
 * @return Visible range clamped to at least one category and at most the full data set.
 */
static tkui_chart_category_range chart_zoom_range(const tkui_sdl_app_chart *chart,
                                                  size_t anchor,
                                                  int zoom_in)
{
    tkui_chart_category_range range = chart->visible;
    size_t total = chart->data->category_count;
    size_t step = (range.count + 3) / 4;
    size_t next = zoom_in ? range.count > step ? range.count - step : 1 : range.count + step;
    size_t relative = anchor - range.first - 1;
    size_t offset, start;
    next = next < total ? next : total;
    if (next == range.count)
    {
        return range;
    }

    /* Scale the center of the old anchor band into the new window. */
    offset = (2 * relative + 1) * next / (2 * range.count);
    start = anchor - 1 > offset ? anchor - 1 - offset : 0;
    range.first = start < total - next ? start : total - next;
    range.count = next;
    return range;
}

/**
 * @brief Shifts the visible range by one category, stopping at the data boundaries.
 * @param chart Borrowed chart with committed data and a nonempty visible range.
 * @param forward Nonzero to move toward later categories.
 * @return Visible range with its original count.
 */
static tkui_chart_category_range chart_pan_range(const tkui_sdl_app_chart *chart, int forward)
{
    tkui_chart_category_range range = chart->visible;
    if (forward && range.first + range.count < chart->data->category_count)
    {
        ++range.first;
    }
    else if (!forward && range.first)
    {
        --range.first;
    }
    return range;
}

/**
 * @brief Applies a view command and reports repaint failures to the input dispatcher.
 * @param node Borrowed live chart on the UI thread.
 * @param window Borrowed window processing the command.
 * @param range Resolved category range within the data.
 * @return Nonzero on success.
 */
static int chart_apply_view(tkui_widget *node, tkui_window *window, tkui_chart_category_range range)
{
    tkui_status status = tkui_sdl_app_chart_apply_visible(node, range);
    if (status != TKUI_OK && window->input_status == TKUI_OK)
    {
        window->input_status = status;
    }
    return status == TKUI_OK;
}

/**
 * @brief Handles Shift plus an arrow key or Home as a view command.
 * @param node Borrowed focused chart with a nonempty visible range.
 * @param window Borrowed window processing keyboard input.
 * @param event Borrowed key-down event.
 * @return Nonzero if the key is a chart view command.
 */
static int chart_view_key(tkui_widget *node, tkui_window *window, const tkui_sdl_event *event)
{
    const unsigned command_mask =
        TKUI_SDL_MOD_SHIFT | TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER;
    const tkui_sdl_app_chart *chart = node->chart;
    tkui_chart_category_range range = chart->visible;
    size_t anchor;
    if ((event->modifiers & command_mask) != TKUI_SDL_MOD_SHIFT)
    {
        return 0;
    }

    switch (event->key)
    {
        case TKUI_SDL_KEY_LEFT:
        case TKUI_SDL_KEY_RIGHT:
            range = chart_pan_range(chart, event->key == TKUI_SDL_KEY_RIGHT);
            break;
        case TKUI_SDL_KEY_UP:
        case TKUI_SDL_KEY_DOWN:
            anchor = chart->pinned;
            if (!chart_category_visible(range, anchor))
            {
                anchor = range.first + (range.count + 1) / 2;
            }
            range = chart_zoom_range(chart, anchor, event->key == TKUI_SDL_KEY_UP);
            break;
        case TKUI_SDL_KEY_HOME:
            range.first = 0;
            range.count = chart->data->category_count;
            break;
        default:
            return 0;
    }
    chart_apply_view(node, window, range);
    return 1;
}

/**
 * @brief Zooms around the pointer with Ctrl-wheel or pans the visible range with Shift-wheel.
 * @param node Borrowed chart with a nonempty visible range.
 * @param window Borrowed window processing pointer input.
 * @param event Borrowed wheel event in window units.
 * @return Nonzero if the gesture is over the plot and belongs to the chart.
 */
static int chart_view_wheel(tkui_widget *node, tkui_window *window, const tkui_sdl_event *event)
{
    const unsigned command_mask =
        TKUI_SDL_MOD_SHIFT | TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER;
    unsigned command = event->modifiers & command_mask;
    tkui_sdl_app_chart *chart = node->chart;
    chart_placement placement = { 0 };
    tkui_chart_category_range range;
    size_t anchor;
    double delta =
        command == TKUI_SDL_MOD_SHIFT && event->delta_x != 0 ? -event->delta_x : event->delta_y;
    if ((command != TKUI_SDL_MOD_CONTROL && command != TKUI_SDL_MOD_SHIFT) || !isfinite(delta) ||
        delta == 0 || !chart_place(node, window, &placement))
    {
        return 0;
    }
    anchor = chart_hit(window, &placement.plot, chart->visible, event->x, event->y);
    if (!anchor)
    {
        return 0;
    }
    if (command == TKUI_SDL_MOD_SHIFT)
    {
        range = chart_pan_range(chart, delta < 0);
        if (range.first == chart->visible.first)
        {
            return 0;
        }
    }
    else
    {
        range = chart_zoom_range(chart, anchor, delta > 0);
    }
    if (chart_apply_view(node, window, range))
    {
        chart->hover = chart_hit(window, &placement.plot, chart->visible, event->x, event->y);
    }
    return 1;
}

int tkui_sdl_app_chart_notify(tkui_widget *node,
                              tkui_sdl_input_notice notice,
                              const tkui_sdl_event *event,
                              tkui_window *window)
{
    tkui_sdl_app_chart *chart = node->chart;
    size_t hover = chart->hover, pinned = chart->pinned;
    int handled = 0;
    if (!chart->data)
    {
        return 0;
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        chart->hover = chart->pinned = 0;
    }
    else if (notice == TKUI_SDL_INPUT_REDRAW && !node->state.hover)
    {
        chart->hover = 0;
    }
    else if (notice == TKUI_SDL_INPUT_FOCUS_GAINED && !pinned &&
             (!event || event->type != TKUI_SDL_EVENT_POINTER_DOWN))
    {
        chart->pinned = hover ? hover : chart->visible.first + 1;
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event &&
             (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
              (event->type == TKUI_SDL_EVENT_POINTER_DOWN &&
               event->button == TKUI_SDL_BUTTON_LEFT)))
    {
        chart_placement placement = { 0 };
        chart->hover = chart_place(node, window, &placement)
                           ? chart_hit(window, &placement.plot, chart->visible, event->x, event->y)
                           : 0;
        if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            chart->pinned = pinned == chart->hover ? 0 : chart->hover;
        }
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN)
    {
        handled = chart_view_key(node, window, event) || chart_key(chart, event);
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_WHEEL)
    {
        handled = chart_view_wheel(node, window, event);
    }
    if (hover != chart->hover || pinned != chart->pinned || notice == TKUI_SDL_INPUT_FOCUS_GAINED ||
        notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    return handled;
}
