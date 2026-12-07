/** @file tkui_sdl_app_chart_internal.h @brief Chart model and prepared text for the SDL backend. */
#ifndef TACTIK_SDL_APP_CHART_INTERNAL_H
#define TACTIK_SDL_APP_CHART_INTERNAL_H

#include "tkui_sdl_app_internal.h"
#include "tkui_text.h"

enum
{
    TKUI_CHART_MAX_SERIES = 16,
    TKUI_CHART_MAX_CATEGORIES = 1024,
    TKUI_CHART_MAX_REFERENCE_BANDS = 8,
    TKUI_CHART_TICKS = 5
};

/** @brief Start and end of a stacked column segment in numeric axis units. */
typedef struct tkui_chart_interval
{
    double start, end;
} tkui_chart_interval;

/** @brief One owned series in display order. */
typedef struct tkui_chart_owned_series
{
    tkui_chart_series_type type;
    char *label;
    double *values;
    tkui_color color;
    int use_color;
    size_t bar_slot;                /**< Zero-based column position within each category. */
    tkui_chart_interval *intervals; /**< One interval per category for a stacked series, or NULL. */
} tkui_chart_owned_series;

/** @brief Copied data and the resolved numeric domain in axis units. */
typedef struct tkui_chart_data
{
    size_t category_count, series_count, bar_slots;
    int has_area; /**< Nonzero when at least one series fills to zero. */
    char **categories;
    tkui_chart_owned_series series[TKUI_CHART_MAX_SERIES];
    double minimum, maximum;
} tkui_chart_data;

/** @brief A shaped single line and its full physical ink and line dimensions. */
typedef struct tkui_chart_caption
{
    tkui_text_layout *layout;
    int width, height;
} tkui_chart_caption;

/** @brief Captions prepared for a particular chart data set, font and display scale. */
typedef struct tkui_chart_view
{
    tkui_text_font *font;
    tkui_chart_caption ticks[TKUI_CHART_TICKS];
    tkui_chart_caption legend[TKUI_CHART_MAX_SERIES];
    tkui_chart_caption reference;
    tkui_chart_caption *categories;
    size_t category_count;
    int tick_width, tick_height, category_height, legend_height;
    tkui_chart_caption details[TKUI_CHART_MAX_SERIES + 1];
    size_t detail_series[TKUI_CHART_MAX_SERIES + 1]; /**< One-based series; zero for plain text. */
    size_t detail_count, detail_category; /**< Category is one-based; zero is unprepared. */
    int detail_limit, detail_width;
} tkui_chart_view;

/** @brief Resources owned by a chart widget. */
typedef struct tkui_sdl_app_chart
{
    tkui_chart_data *data;
    tkui_chart_view *view, *pending;
    tkui_chart_category_range visible;
    size_t hover, pinned;  /**< One-based category positions; zero indicates no category. */
    size_t guide_category; /**< Last active category retained while its guide fades out. */
    tkui_chart_axis_highlight highlight;
    double reference_value; /**< Position in numeric axis units. */
    int reference_visible;  /**< Nonzero when configured, even if outside the current domain. */
    char *reference_label;  /**< Owned UTF-8 annotation, or NULL. */
    tkui_chart_reference_band reference_bands[TKUI_CHART_MAX_REFERENCE_BANDS];
    size_t reference_band_count;
} tkui_sdl_app_chart;

/**
 * @brief Releases the chart model and all prepared text.
 * @param chart Owned chart resource, or NULL.
 * @return Nothing.
 */
void tkui_sdl_app_chart_destroy(tkui_sdl_app_chart *chart);

/**
 * @brief Prepares chart captions for a theme, font or DPI change.
 * @param node Borrowed live chart with an allocated resource.
 * @param theme Borrowed candidate theme.
 * @param scale Physical pixels per DIP.
 * @param high_contrast Nonzero to use system text settings.
 * @return OK or preparation error, preserving the committed view.
 */
tkui_status tkui_sdl_app_chart_stage(tkui_widget *node,
                                     const tkui_theme *theme,
                                     float scale,
                                     int high_contrast);

/**
 * @brief Commits or discards pending chart captions.
 * @param node Borrowed widget, with or without a chart resource.
 * @param commit Nonzero publishes prepared captions, zero discards them.
 * @return Nothing.
 */
void tkui_sdl_app_chart_finish(tkui_widget *node, int commit);

/**
 * @brief Returns the natural physical size for one axis.
 * @param node Borrowed live chart.
 * @param width Available physical width or -1, unused.
 * @param vertical Nonzero for height, zero for width.
 * @param extent Required output in physical pixels excluding layout padding.
 * @param context Unused.
 * @return OK.
 */
tkui_status tkui_sdl_app_chart_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Draws the chart in committed bounds, respecting ancestor and dirty clips.
 * @param surface Borrowed destination and physical pixel clip.
 * @param window Borrowed DPI and theme owner.
 * @param node Borrowed placed chart.
 * @param now Monotonic frame time in milliseconds modulo 2^32.
 * @return SDL_OK or a drawing error.
 */
tkui_sdl_status tkui_sdl_app_chart_draw(tkui_raster_surface *surface,
                                        const tkui_window *window,
                                        const tkui_widget *node,
                                        uint32_t now);

/**
 * @brief Prepares the active category's heading and finite values using the committed chart font.
 * @param chart Borrowed chart with committed data and view.
 * @param category One-based category position within the data.
 * @param width Maximum physical text width after popover padding.
 * @return OK or a text preparation error; failed details can be omitted for this frame.
 */
tkui_status tkui_sdl_app_chart_details(tkui_sdl_app_chart *chart, size_t category, int width);

/**
 * @brief Updates the hovered or pinned category and handles keyboard navigation.
 * @param node Borrowed live chart on the UI thread.
 * @param notice Router notification.
 * @param event Borrowed SDL event, or NULL for a focus or redraw notification.
 * @param window Borrowed window with the current input and scale.
 * @return Nonzero if a chart keyboard command consumed the event.
 */
int tkui_sdl_app_chart_notify(tkui_widget *node,
                              tkui_sdl_input_notice notice,
                              const tkui_sdl_event *event,
                              tkui_window *window);

/**
 * @brief Commits a validated visible range, including during input dispatch.
 * @param widget Borrowed live chart on the UI thread.
 * @param visible Resolved category range within the data, or a zero range for an empty chart.
 * @return OK or a repaint error. The previous range is kept on failure.
 */
tkui_status tkui_sdl_app_chart_apply_visible(tkui_widget *widget,
                                             tkui_chart_category_range visible);

#endif
