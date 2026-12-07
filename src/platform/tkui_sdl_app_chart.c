/** @file tkui_sdl_app_chart.c @brief Atomic chart data and text preparation. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_chart_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include "tkui_text_internal.h"
#include <tactik/core/tkui_number_text.h>
#include <SDL3/SDL.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Copies a bounded optional chart label.
 * @param text Borrowed UTF-8 string, or NULL to omit the label.
 * @param copy Required output which receives the owned copy or NULL for an empty label.
 * @return OK, FORMAT for an oversized label, or MEMORY. Shaping validates UTF-8 and line breaks.
 */
static tkui_status chart_copy_label(const char *text, char **copy)
{
    size_t bytes;
    if (!text || !*text)
    {
        return TKUI_OK;
    }
    bytes = strlen(text);
    if (bytes > 256)
    {
        return TKUI_ERROR_FORMAT;
    }
    *copy = (char *)tkui_alloc(bytes + 1);
    if (!*copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(*copy, text, bytes + 1);
    return TKUI_OK;
}

/**
 * @brief Releases a data set, including any partially copied entries.
 * @param data Owned data, or NULL.
 * @return Nothing.
 */
static void chart_data_destroy(tkui_chart_data *data)
{
    size_t index;
    if (!data)
    {
        return;
    }
    if (data->categories)
    {
        for (index = 0; index < data->category_count; ++index)
        {
            tkui_free(data->categories[index]);
        }
        tkui_free(data->categories);
    }
    for (index = 0; index < data->series_count; ++index)
    {
        tkui_free(data->series[index].label);
        tkui_free(data->series[index].values);
        tkui_free(data->series[index].intervals);
    }
    tkui_free(data);
}

/**
 * @brief Copies one series and assigns its column slot.
 * @param data Owned candidate with initialized category count.
 * @param index Index of the destination series.
 * @param source Borrowed descriptor and value array.
 * @param stack_id Zero for an independent series, or a shared column ID.
 * @param slot_ids Borrowed, writable stack IDs for the slots assigned so far.
 * @return OK, argument error for invalid types, missing values or infinities, or copy error.
 */
static tkui_status chart_copy_series(tkui_chart_data *data,
                                     size_t index,
                                     const tkui_chart_series *source,
                                     unsigned int stack_id,
                                     unsigned int *slot_ids)
{
    tkui_chart_owned_series *target = &data->series[index];
    size_t category;
    if ((source->type != TKUI_CHART_LINE && source->type != TKUI_CHART_BAR &&
         source->type != TKUI_CHART_AREA) ||
        !source->values || (stack_id && source->type != TKUI_CHART_BAR))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    target->type = source->type;
    target->color = source->color;
    target->use_color = source->use_color;
    if (source->type == TKUI_CHART_BAR)
    {
        size_t slot = 0;
        while (slot < data->bar_slots && (!stack_id || slot_ids[slot] != stack_id))
        {
            ++slot;
        }
        if (slot == data->bar_slots)
        {
            slot_ids[data->bar_slots++] = stack_id;
        }
        target->bar_slot = slot;
    }
    data->has_area |= source->type == TKUI_CHART_AREA;
    if (stack_id)
    {
        target->intervals =
            (tkui_chart_interval *)tkui_alloc(data->category_count * sizeof(*target->intervals));
        if (!target->intervals)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    target->values = (double *)tkui_alloc(data->category_count * sizeof(*target->values));
    if (!target->values)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (category = 0; category < data->category_count; ++category)
    {
        double value = source->values[category];
        if (isinf(value))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        target->values[category] = value;
    }
    return chart_copy_label(source->label, &target->label);
}

/**
 * @brief Resolves stacked intervals and the shared numeric domain from the copied values.
 * @param data Borrowed candidate with fully copied series and assigned bar slots.
 * @return OK, or TKUI_ERROR_ARGUMENT if a stack total exceeds the finite numeric range.
 */
static tkui_status chart_resolve_domain(tkui_chart_data *data)
{
    size_t category, index;
    data->minimum = DBL_MAX;
    data->maximum = -DBL_MAX;
    for (category = 0; category < data->category_count; ++category)
    {
        double positive[TKUI_CHART_MAX_SERIES] = { 0 };
        double negative[TKUI_CHART_MAX_SERIES] = { 0 };
        for (index = 0; index < data->series_count; ++index)
        {
            tkui_chart_owned_series *series = &data->series[index];
            double value = series->values[category];
            if (series->intervals && !isnan(value))
            {
                double *total =
                    value < 0 ? &negative[series->bar_slot] : &positive[series->bar_slot];
                tkui_chart_interval *interval = &series->intervals[category];
                interval->start = *total;
                interval->end = *total + value;
                if (!isfinite(interval->end))
                {
                    return TKUI_ERROR_ARGUMENT;
                }
                *total = interval->end;
                value = interval->end;
            }
            if (value < data->minimum)
            {
                data->minimum = value;
            }
            if (value > data->maximum)
            {
                data->maximum = value;
            }
        }
    }
    if (data->minimum > data->maximum || (data->minimum == 0 && data->maximum == 0))
    {
        data->minimum = 0;
        data->maximum = 1;
    }
    else if (data->bar_slots || data->has_area || data->minimum == data->maximum)
    {
        data->minimum = data->minimum < 0 ? data->minimum : 0;
        data->maximum = data->maximum > 0 ? data->maximum : 0;
    }
    return TKUI_OK;
}

/**
 * @brief Copies an entire chart configuration and resolves its automatic Y range.
 * @param data Owned zero-initialized destination with validated counts.
 * @param categories Optional borrowed category captions.
 * @param series Borrowed series descriptors.
 * @param stack_ids Optional borrowed stack ID per series.
 * @return OK or first validation or allocation error.
 */
static tkui_status chart_copy_data(tkui_chart_data *data,
                                   const char *const *categories,
                                   const tkui_chart_series *series,
                                   const unsigned int *stack_ids)
{
    size_t index;
    tkui_status status = TKUI_OK;
    unsigned int slot_ids[TKUI_CHART_MAX_SERIES];
    if (categories)
    {
        data->categories = (char **)tkui_alloc(data->category_count * sizeof(*data->categories));
        if (!data->categories)
        {
            return TKUI_ERROR_MEMORY;
        }
        for (index = 0; index < data->category_count && status == TKUI_OK; ++index)
        {
            status = chart_copy_label(categories[index], &data->categories[index]);
        }
    }
    for (index = 0; index < data->series_count && status == TKUI_OK; ++index)
    {
        status = chart_copy_series(
            data, index, &series[index], stack_ids ? stack_ids[index] : 0, slot_ids);
    }
    return status == TKUI_OK ? chart_resolve_domain(data) : status;
}

/**
 * @brief Releases the cached category details and clears their dimensions.
 * @param view Borrowed live prepared view.
 * @return Nothing.
 */
static void chart_clear_details(tkui_chart_view *view)
{
    size_t index;
    for (index = 0; index < view->detail_count; ++index)
    {
        tkui_text_layout_destroy(view->details[index].layout);
    }
    view->detail_count = 0;
    view->detail_width = 0;
}

/**
 * @brief Releases the chart font, axes, legend and active category details.
 * @param view Owned view, or NULL.
 * @return Nothing.
 */
static void chart_view_destroy(tkui_chart_view *view)
{
    size_t index;
    if (!view)
    {
        return;
    }
    for (index = 0; index < TKUI_CHART_TICKS; ++index)
    {
        tkui_text_layout_destroy(view->ticks[index].layout);
    }
    for (index = 0; index < TKUI_CHART_MAX_SERIES; ++index)
    {
        tkui_text_layout_destroy(view->legend[index].layout);
    }
    for (index = 0; index < view->category_count; ++index)
    {
        tkui_text_layout_destroy(view->categories[index].layout);
    }
    tkui_free(view->categories);
    tkui_text_layout_destroy(view->reference.layout);
    chart_clear_details(view);
    tkui_text_font_destroy(view->font);
    tkui_free(view);
}

/**
 * @brief Shapes a label and updates shared row metrics.
 * @param font Borrowed current physical font.
 * @param text Borrowed UTF-8 caption, or NULL to omit.
 * @param caption Required zero-initialized output, owns the layout on success.
 * @param max_height Required maximum line height accumulator in pixels.
 * @return OK or a text preparation error.
 */
static tkui_status chart_caption(tkui_text_font *font,
                                 const char *text,
                                 tkui_chart_caption *caption,
                                 int *max_height)
{
    tkui_text_metrics metrics;
    tkui_text_status status;
    if (!text)
    {
        return TKUI_OK;
    }
    status = tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &caption->layout);
    if (status != TKUI_TEXT_OK)
    {
        return tkui_sdl_app_text_status(status);
    }
    tkui_text_layout_metrics(caption->layout, &metrics);
    caption->width = metrics.width;
    caption->height = metrics.height;
    if (caption->height > *max_height)
    {
        *max_height = caption->height;
    }
    return TKUI_OK;
}

/**
 * @brief Shapes axis labels and legend entries using one borrowed physical font.
 * @param view Candidate view, allocated and zero-initialized.
 * @param data Borrowed chart data with a nonempty domain.
 * @param font Borrowed font for the current text settings.
 * @return OK or first allocation or shaping error.
 */
static tkui_status chart_shape(tkui_chart_view *view,
                               const tkui_chart_data *data,
                               tkui_text_font *font)
{
    size_t index;
    tkui_status status = TKUI_OK;
    char previous[64] = "";
    int precision = 6;
    if (data->minimum != 0 && data->maximum != 0 &&
        fabs(data->maximum - data->minimum) < fabs(data->maximum) * 0.0001)
    {
        precision = 17;
    }
    for (index = 0; index < TKUI_CHART_TICKS && status == TKUI_OK; ++index)
    {
        double fraction = (double)index / (TKUI_CHART_TICKS - 1);
        double value = (1.0 - fraction) * data->maximum + fraction * data->minimum;
        char text[64];
        snprintf(text, sizeof(text), "%.*g", precision, value == 0.0 ? 0.0 : value);
        if (strcmp(previous, text))
        {
            status = chart_caption(font, text, &view->ticks[index], &view->tick_height);
            if (view->ticks[index].width > view->tick_width)
            {
                view->tick_width = view->ticks[index].width;
            }
            memcpy(previous, text, strlen(text) + 1);
        }
    }
    for (index = 0; index < data->series_count && status == TKUI_OK; ++index)
    {
        status = chart_caption(
            font, data->series[index].label, &view->legend[index], &view->legend_height);
    }
    if (data->categories && status == TKUI_OK)
    {
        view->categories =
            (tkui_chart_caption *)tkui_alloc(data->category_count * sizeof(*view->categories));
        if (!view->categories)
        {
            return TKUI_ERROR_MEMORY;
        }
        view->category_count = data->category_count;
        for (index = 0; index < view->category_count && status == TKUI_OK; ++index)
        {
            status = chart_caption(
                font, data->categories[index], &view->categories[index], &view->category_height);
        }
    }
    return status;
}

void tkui_sdl_app_chart_destroy(tkui_sdl_app_chart *chart)
{
    if (chart)
    {
        chart_view_destroy(chart->pending);
        chart_view_destroy(chart->view);
        chart_data_destroy(chart->data);
        tkui_free(chart->reference_label);
        tkui_free(chart);
    }
}

/**
 * @brief Adds one single-line entry to the current detail card.
 * @param view Borrowed view with space for another entry.
 * @param text Borrowed UTF-8 entry.
 * @param series One-based series for the swatch, or zero for plain text.
 * @return OK or a text preparation error.
 */
static tkui_status chart_add_detail(tkui_chart_view *view, const char *text, size_t series)
{
    tkui_chart_caption *caption = &view->details[view->detail_count];
    tkui_text_metrics metrics;
    int truncated;
    tkui_text_status status = tkui_text_layout_create_ellipsized(
        view->font, text, TKUI_TEXT_AUTO, view->detail_limit, &caption->layout, &truncated);
    if (status != TKUI_TEXT_OK)
    {
        return tkui_sdl_app_text_status(status);
    }
    tkui_text_layout_metrics(caption->layout, &metrics);
    caption->width = metrics.width;
    caption->height = metrics.height;
    if (caption->width > view->detail_width)
    {
        view->detail_width = caption->width;
    }
    view->detail_series[view->detail_count++] = series;
    return TKUI_OK;
}

tkui_status tkui_sdl_app_chart_details(tkui_sdl_app_chart *chart, size_t category, int width)
{
    tkui_chart_view *view = chart->view;
    const tkui_chart_data *data = chart->data;
    const char *label = data->categories ? data->categories[category - 1] : NULL;
    size_t index;
    char text[320];
    tkui_status status;
    if (view->detail_category == category && view->detail_limit == width)
    {
        return TKUI_OK;
    }
    chart_clear_details(view);
    view->detail_category = category;
    view->detail_limit = width;
    if (!label)
    {
        snprintf(text, sizeof(text), "Category %u", (unsigned)category);
        label = text;
    }
    status = chart_add_detail(view, label, 0);
    for (index = 0; index < data->series_count && status == TKUI_OK; ++index)
    {
        const tkui_chart_owned_series *series = &data->series[index];
        double value = series->values[category - 1];
        char number[40];
        if (isnan(value))
        {
            continue;
        }
        tkui_core_number_format(value, number, sizeof(number));
        if (series->label)
        {
            snprintf(text, sizeof(text), "%s: %s", series->label, number);
        }
        else
        {
            snprintf(text, sizeof(text), "Series %u: %s", (unsigned)(index + 1), number);
        }
        status = chart_add_detail(view, text, index + 1);
    }
    if (status == TKUI_OK && view->detail_count == 1)
    {
        status = chart_add_detail(view, "No data", 0);
    }
    if (status != TKUI_OK)
    {
        chart_clear_details(view);
    }
    return status;
}

tkui_status tkui_sdl_app_chart_stage(tkui_widget *node,
                                     const tkui_theme *theme,
                                     float scale,
                                     int high_contrast)
{
    tkui_sdl_app_chart *chart = node->chart;
    tkui_chart_view *view;
    tkui_status status;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    chart_view_destroy(chart->pending);
    chart->pending = NULL;
    if (!chart->data)
    {
        return TKUI_OK;
    }
    view = (tkui_chart_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = tkui_sdl_app_font_open(node->state.app->font_cache,
                                    theme,
                                    &node->state.style,
                                    scale,
                                    high_contrast,
                                    path && *path ? path : NULL,
                                    0,
                                    &view->font);
    if (status == TKUI_OK)
    {
        status = chart_shape(view, chart->data, view->font);
    }
    if (status == TKUI_OK)
    {
        int height = 0;
        status = chart_caption(view->font, chart->reference_label, &view->reference, &height);
    }
    if (status == TKUI_OK)
    {
        chart->pending = view;
    }
    else
    {
        chart_view_destroy(view);
    }
    return status;
}

void tkui_sdl_app_chart_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_chart *chart = node->chart;
    if (!chart)
    {
        return;
    }
    if (commit)
    {
        chart_view_destroy(chart->view);
        chart->view = chart->pending;
    }
    else
    {
        chart_view_destroy(chart->pending);
    }
    chart->pending = NULL;
}
#endif

tkui_widget *tkui_chart_utf8(tkui_widget *parent, const char *description)
{
    return tkui_create_utf8(parent, TKUI_CHART, description);
}

/**
 * @brief Validates the widget and records a kind error for a live non-chart widget.
 * @param widget Borrowed widget on the UI thread, possibly NULL.
 * @return OK for a live chart, or the widget validation or kind error.
 */
static tkui_status chart_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_CHART)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Requests a repaint of the chart without changing its layout or interaction.
 * @param widget Borrowed live chart attached to a window.
 * @return OK or TKUI_ERROR_PLATFORM if the repaint could not be queued.
 */
static tkui_status chart_invalidate(tkui_widget *widget)
{
    tkui_window *window = tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    return tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds) == TKUI_SDL_OK
               ? TKUI_OK
               : TKUI_ERROR_PLATFORM;
}

tkui_status tkui_sdl_app_chart_apply_visible(tkui_widget *widget, tkui_chart_category_range visible)
{
    tkui_sdl_app_chart *chart = widget->chart;
    tkui_status status = TKUI_OK;
    if (chart->visible.first != visible.first || chart->visible.count != visible.count)
    {
        status = chart_invalidate(widget);
        if (status == TKUI_OK)
        {
            chart->visible = visible;
            chart->hover = 0;
            chart->guide_category = 0;
        }
    }
    return status;
}
#endif

tkui_status tkui_chart_set_data(tkui_widget *widget,
                                const char *const *categories,
                                size_t category_count,
                                const tkui_chart_series *series,
                                size_t series_count)
{
    return tkui_chart_set_data_with_stacks(
        widget, categories, category_count, series, series_count, NULL);
}

tkui_status tkui_chart_set_data_with_stacks(tkui_widget *widget,
                                            const char *const *categories,
                                            size_t category_count,
                                            const tkui_chart_series *series,
                                            size_t series_count,
                                            const unsigned int *stack_ids)
{
    tkui_status status = chart_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (category_count > TKUI_CHART_MAX_CATEGORIES || series_count > TKUI_CHART_MAX_SERIES ||
        (category_count ? !series_count || !series
                        : series_count || series || categories || stack_ids))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_chart_data *previous = widget->chart->data;
        tkui_chart_data *candidate = NULL;
        if (category_count)
        {
            candidate = (tkui_chart_data *)tkui_alloc(sizeof(*candidate));
            if (!candidate)
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
            }
            candidate->category_count = category_count;
            candidate->series_count = series_count;
            status = chart_copy_data(candidate, categories, series, stack_ids);
        }
        if (status == TKUI_OK)
        {
            widget->chart->data = candidate;
            status = tkui_sdl_app_chart_stage(widget,
                                              &app->state.effective_theme,
                                              window->size.display_scale,
                                              app->state.high_contrast);
            if (status == TKUI_OK)
            {
                status = chart_invalidate(widget);
            }
            tkui_sdl_app_chart_finish(widget, status == TKUI_OK);
            if (status == TKUI_OK)
            {
                widget->chart->hover = 0;
                widget->chart->pinned = 0;
                widget->chart->guide_category = 0;
                widget->chart->visible.first = 0;
                widget->chart->visible.count = category_count;
            }
            else
            {
                widget->chart->data = previous;
            }
        }
        chart_data_destroy(status == TKUI_OK ? previous : candidate);
        return tkui_sdl_app_remember(app, status);
    }
#else
    (void)categories;
    (void)category_count;
    (void)series;
    (void)series_count;
    (void)stack_ids;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

tkui_status tkui_chart_set_axis_highlight(tkui_widget *widget, tkui_chart_axis_highlight highlight)
{
    tkui_status status = chart_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (highlight < TKUI_CHART_HIGHLIGHT_LINE || highlight > TKUI_CHART_HIGHLIGHT_NONE)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->chart->highlight != highlight)
    {
        status = chart_invalidate(widget);
        if (status == TKUI_OK)
        {
            widget->chart->highlight = highlight;
        }
    }
    return tkui_sdl_app_remember(widget->state.app, status);
#else
    (void)highlight;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

tkui_status tkui_chart_set_pinned_category(tkui_widget *widget, int index)
{
    tkui_status status = chart_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_chart *chart = widget->chart;
    if (index < -1 ||
        (index >= 0 && (!chart->data || (size_t)index >= chart->data->category_count)))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (chart->pinned != (size_t)(index + 1))
    {
        status = chart_invalidate(widget);
        if (status == TKUI_OK)
        {
            chart->pinned = (size_t)(index + 1);
        }
    }
    return tkui_sdl_app_remember(widget->state.app, status);
#else
    (void)index;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

int tkui_chart_get_pinned_category(const tkui_widget *widget)
{
    if (chart_check(widget) != TKUI_OK)
    {
        return -1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return (int)widget->chart->pinned - 1;
#else
    tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
    return -1;
#endif
}

tkui_status tkui_chart_set_visible_categories(tkui_widget *widget, size_t first, size_t count)
{
    tkui_status status = chart_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    const tkui_chart_data *data = widget->chart->data;
    size_t total = data ? data->category_count : 0;
    tkui_chart_category_range visible = { first, count ? count : total };
    if ((!count && first) || first > total || count > total - first)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    status = tkui_sdl_app_chart_apply_visible(widget, visible);
    return tkui_sdl_app_remember(widget->state.app, status);
#else
    (void)first;
    (void)count;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

tkui_chart_category_range tkui_chart_get_visible_categories(const tkui_widget *widget)
{
    tkui_chart_category_range range = { 0, 0 };
    if (chart_check(widget) == TKUI_OK)
    {
#ifdef TACTIK_SDL_APP_TEXT
        range = widget->chart->visible;
#else
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
    }
    return range;
}

tkui_status tkui_chart_set_reference_bands(tkui_widget *widget,
                                           const tkui_chart_reference_band *bands,
                                           size_t count)
{
    tkui_status status = chart_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    size_t index;
    if (count > TKUI_CHART_MAX_REFERENCE_BANDS || (count != 0) != (bands != NULL))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (index = 0; index < count; ++index)
    {
        if (!isfinite(bands[index].lower) || !isfinite(bands[index].upper) ||
            bands[index].lower >= bands[index].upper)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }

    status = chart_invalidate(widget);
    if (status == TKUI_OK)
    {
        if (count)
        {
            memcpy(widget->chart->reference_bands, bands, count * sizeof(*bands));
        }
        widget->chart->reference_band_count = count;
    }
    return tkui_sdl_app_remember(widget->state.app, status);
#else
    (void)bands;
    (void)count;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

tkui_status tkui_chart_set_reference_line(tkui_widget *widget, double value, const char *label)
{
    tkui_status status = chart_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_chart *chart = widget->chart;
    tkui_chart_caption caption = { 0 };
    char *copy = NULL;
    if (isinf(value) || (isnan(value) && label))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    status = chart_copy_label(label, &copy);
    if (status == TKUI_OK && copy)
    {
        if (chart->view)
        {
            int height = 0;
            status = chart_caption(chart->view->font, copy, &caption, &height);
        }
        else
        {
            tkui_text_paragraph *paragraph = NULL;
            status = tkui_sdl_app_text_status(
                tkui_text_paragraph_create(copy, TKUI_TEXT_AUTO, &paragraph));
            tkui_text_paragraph_destroy(paragraph);
        }
    }
    if (status == TKUI_OK)
    {
        status = chart_invalidate(widget);
    }
    if (status == TKUI_OK)
    {
        tkui_free(chart->reference_label);
        chart->reference_label = copy;
        chart->reference_value = value;
        chart->reference_visible = !isnan(value);
        if (chart->view)
        {
            tkui_text_layout_destroy(chart->view->reference.layout);
            chart->view->reference = caption;
        }
    }
    else
    {
        tkui_text_layout_destroy(caption.layout);
        tkui_free(copy);
    }
    return tkui_sdl_app_remember(widget->state.app, status);
#else
    (void)value;
    (void)label;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}
