/** @file example.c @brief Demonstrates chart series, category details and data updates. */
#include "../shared/component_example.h"
#include <math.h>

enum
{
    MONTH_COUNT = 6
};

static const char *const months[MONTH_COUNT] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun" };
static const double orders[] = { 26, 34, 30, 48, 42, 59 };
static const double previous_orders[] = { 18, 24, 28, 33, 37, 45 };
static const double target[] = { 28, 32, 36, 44, 49, 60 };
static const double north_change[] = { -9, -4, NAN, 7, 0, 10 };
static const double south_change[] = { 3, -6, NAN, 2, -3, 5 };

/**
 * @brief Adds a labeled chart that fills the available tab page space.
 * @param page Borrowed tab page that owns the new chart, or NULL if page creation failed.
 * @param description Non-null borrowed UTF-8 caption and accessible chart name, copied.
 * @return Borrowed chart owned by its page, or NULL if setup fails.
 */
static tkui_widget *add_chart(tkui_widget *page, const char *description)
{
    tkui_widget *chart;
    if (!page || tkui_tab_view_item_set_closable(page, 0) != TKUI_OK ||
        !tkui_label_utf8(page, description))
    {
        return NULL;
    }

    chart = tkui_chart_utf8(page, description);
    return example_size(chart, TKUI_FILL, TKUI_FILL) ? chart : NULL;
}

/**
 * @brief Replaces the chart with an unlabeled set of six samples on click.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null chart owned by the window.
 * @return No return value. The chart keeps its previous data if the update fails.
 */
static void replace_data(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        const double samples[] = { 1.5, 2.25, 1.75, 4.5, 3.25, 5.5 };
        const tkui_chart_series series = { TKUI_CHART_LINE, NULL, samples, 0, 0 };

        /* The chart copies the descriptor and samples before the handler returns. */
        tkui_chart_set_data((tkui_widget *)context, NULL, MONTH_COUNT, &series, 1);
    }
}

/**
 * @brief Clears the chart on click.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null chart owned by the window.
 * @return No return value. The chart keeps its previous data if the update fails.
 */
static void clear_data(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_chart_set_data((tkui_widget *)context, NULL, 0, NULL, 0);
    }
}

/**
 * @brief Enables or disables chart interaction when the checkbox changes.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null chart owned by the window.
 * @return No return value.
 */
static void set_chart_disabled(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_enabled((tkui_widget *)context, event->value != TKUI_CHECKED);
    }
}

/**
 * @brief Adds a page for replacing, clearing and disabling an existing chart.
 * @param tabs Non-null tab view that owns the new page and controls.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int build_data_page(tkui_widget *tabs)
{
    const tkui_chart_series series = { TKUI_CHART_LINE, "Orders", orders, 0, 0 };
    tkui_widget *page = tkui_tab_view_add_item_utf8(tabs, "Data");
    tkui_widget *chart = add_chart(page, "Monthly orders or unlabeled samples");
    if (!chart || tkui_chart_set_data(chart, months, MONTH_COUNT, &series, 1) != TKUI_OK)
    {
        return 0;
    }

    tkui_widget *actions = tkui_row_layout(page);
    if (!actions)
    {
        return 0;
    }

    tkui_layout layout = tkui_get_layout(actions);
    layout.width = TKUI_FILL;
    layout.gap = 8;
    tkui_widget *replace = tkui_button_utf8(actions, "Replace data");
    tkui_widget *clear = tkui_button_utf8(actions, "Clear data");
    tkui_widget *disabled = tkui_checkbox_utf8(actions, "Disable chart");
    return replace && clear && disabled && tkui_set_layout(actions, &layout) == TKUI_OK &&
           tkui_on_event_utf8(replace, replace_data, chart, NULL) == TKUI_OK &&
           tkui_on_event_utf8(clear, clear_data, chart, NULL) == TKUI_OK &&
           tkui_on_event_utf8(disabled, set_chart_disabled, chart, NULL) == TKUI_OK;
}

/**
 * @brief Pins the month after the current pin, wrapping from June to January.
 * @param event Borrowed event, non-null. Only button clicks are handled.
 * @param context Borrowed chart with MONTH_COUNT categories, owned by the window.
 * @return Nothing.
 */
static void pin_next_month(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_widget *chart = (tkui_widget *)context;
        int next = (tkui_chart_get_pinned_category(chart) + 1) % MONTH_COUNT;
        tkui_chart_set_pinned_category(chart, next);
    }
}

/**
 * @brief Clears a chart pin on button click.
 * @param event Borrowed event, non-null. Only button clicks are handled.
 * @param context Borrowed chart owned by its page.
 * @return Nothing.
 */
static void unpin_month(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_chart_set_pinned_category((tkui_widget *)context, -1);
    }
}

/**
 * @brief Adds a chart whose pinned month can be controlled by two buttons.
 * @param tabs Borrowed tab view that owns the new page.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int build_selection_page(tkui_widget *tabs)
{
    const tkui_chart_series series = { TKUI_CHART_BAR, "Orders", orders, 0, 0 };
    tkui_widget *page = tkui_tab_view_add_item_utf8(tabs, "Selection");
    tkui_widget *chart = add_chart(page, "Monthly orders");
    if (!chart || tkui_chart_set_data(chart, months, MONTH_COUNT, &series, 1) != TKUI_OK ||
        tkui_chart_set_axis_highlight(chart, TKUI_CHART_HIGHLIGHT_BAND) != TKUI_OK)
    {
        return 0;
    }

    tkui_widget *row = tkui_row_layout(page);
    if (!row)
    {
        return 0;
    }
    tkui_layout layout = tkui_get_layout(row);
    layout.width = TKUI_FILL;
    layout.gap = 8;
    tkui_widget *next = tkui_button_utf8(row, "Pin next month");
    tkui_widget *unpin = tkui_button_utf8(row, "Unpin");
    return next && unpin && tkui_set_layout(row, &layout) == TKUI_OK &&
           tkui_on_event_utf8(next, pin_next_month, chart, NULL) == TKUI_OK &&
           tkui_on_event_utf8(unpin, unpin_month, chart, NULL) == TKUI_OK;
}

/**
 * @brief Moves the chart view by one month, or opens a three-month view from the full chart.
 * @param chart Borrowed chart with MONTH_COUNT categories.
 * @param direction Number of categories to shift, either -1 or 1.
 * @return Nothing.
 */
static void pan_months(tkui_widget *chart, int direction)
{
    const tkui_chart_category_range range = tkui_chart_get_visible_categories(chart);
    int count = (int)range.count;
    int start = (int)range.first + direction;
    if (count == MONTH_COUNT)
    {
        count = 3;
        start = direction < 0 ? 0 : MONTH_COUNT - count;
    }
    if (start >= 0 && start <= MONTH_COUNT - count)
    {
        tkui_chart_set_visible_categories(chart, (size_t)start, (size_t)count);
    }
}

/**
 * @brief Moves the zoomed view towards earlier months on a button click.
 * @param event Non-null borrowed click event.
 * @param context Borrowed chart with MONTH_COUNT categories.
 * @return Nothing.
 */
static void pan_earlier(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        pan_months((tkui_widget *)context, -1);
    }
}

/**
 * @brief Moves the zoomed view towards later months on a button click.
 * @param event Non-null borrowed click event.
 * @param context Borrowed chart with MONTH_COUNT categories.
 * @return Nothing.
 */
static void pan_later(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        pan_months((tkui_widget *)context, 1);
    }
}

/**
 * @brief Restores the full category range on a button click.
 * @param event Non-null borrowed click event.
 * @param context Borrowed chart owned by its page.
 * @return Nothing.
 */
static void show_all_months(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_chart_set_visible_categories((tkui_widget *)context, 0, 0);
    }
}

/**
 * @brief Adds a chart that shows three months at a time with pan and reset buttons.
 * @param tabs Borrowed tab view that owns the new page.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int build_zoom_page(tkui_widget *tabs)
{
    const tkui_chart_series series = { TKUI_CHART_AREA, "Orders", orders, 0, 0 };
    tkui_widget *page = tkui_tab_view_add_item_utf8(tabs, "Zoom");
    tkui_widget *chart =
        add_chart(page, "Orders. Shift + arrows to zoom and pan. Ctrl + wheel to zoom.");
    if (!chart || tkui_chart_set_data(chart, months, MONTH_COUNT, &series, 1) != TKUI_OK ||
        tkui_chart_set_visible_categories(chart, 1, 3) != TKUI_OK)
    {
        return 0;
    }

    tkui_widget *row = tkui_row_layout(page);
    if (!row)
    {
        return 0;
    }
    tkui_layout layout = tkui_get_layout(row);
    layout.width = TKUI_FILL;
    layout.gap = 8;
    tkui_widget *earlier = tkui_button_utf8(row, "Earlier");
    tkui_widget *later = tkui_button_utf8(row, "Later");
    tkui_widget *reset = tkui_button_utf8(row, "Show all");
    return earlier && later && reset && tkui_set_layout(row, &layout) == TKUI_OK &&
           tkui_on_event_utf8(earlier, pan_earlier, chart, NULL) == TKUI_OK &&
           tkui_on_event_utf8(later, pan_later, chart, NULL) == TKUI_OK &&
           tkui_on_event_utf8(reset, show_all_months, chart, NULL) == TKUI_OK;
}

/**
 * @brief Builds the chart series, selection, zoom and data-update tabs.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    const tkui_chart_series order_series[] = {
        { TKUI_CHART_BAR, "This year", orders, 0, 0 },
        { TKUI_CHART_BAR, "Last year", previous_orders, 0, 0 },
        { TKUI_CHART_LINE, "Target", target, 0, 0 }
    };
    const tkui_chart_reference_band order_bands[] = { { 20, 30, 0xC27420, 1 }, { 40, 55, 0, 0 } };
    const tkui_chart_series change_bars[] = { { TKUI_CHART_BAR, "North", north_change, 0, 0 },
                                              { TKUI_CHART_BAR, "South", south_change, 0, 0 } };
    const unsigned int change_stacks[] = { 1, 1 };
    const tkui_chart_series change_lines[] = {
        { TKUI_CHART_LINE, "North", north_change, 0x5C63BD, 1 },
        { TKUI_CHART_LINE, "South", south_change, 0x00826C, 1 }
    };
    const tkui_chart_series changes_with_area[] = {
        { TKUI_CHART_AREA, "North", north_change, 0x5C63BD, 1 },
        { TKUI_CHART_LINE, "South", south_change, 0x00826C, 1 }
    };
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *tabs = tkui_tab_view(root);
    if (!example_size(tabs, TKUI_FILL, TKUI_FILL) ||
        tkui_tab_view_set_add_button_visible(tabs, 0) != TKUI_OK)
    {
        return 0;
    }

    tkui_widget *mixed = add_chart(tkui_tab_view_add_item_utf8(tabs, "Mixed"),
                                   "Monthly orders with bands at 20-30 and 40-55");
    tkui_widget *columns =
        add_chart(tkui_tab_view_add_item_utf8(tabs, "Columns"), "Stacked change by region");
    tkui_widget *lines = add_chart(tkui_tab_view_add_item_utf8(tabs, "Lines"),
                                   "Net change by region, with a gap in March");
    tkui_widget *area = add_chart(tkui_tab_view_add_item_utf8(tabs, "Area"),
                                  "North shaded to zero, with South for comparison");
    return mixed && columns && lines && area &&
           tkui_chart_set_data(mixed, months, MONTH_COUNT, order_series, 3) == TKUI_OK &&
           tkui_chart_set_axis_highlight(mixed, TKUI_CHART_HIGHLIGHT_BAND) == TKUI_OK &&
           tkui_chart_set_reference_line(mixed, 40, "Benchmark") == TKUI_OK &&
           tkui_chart_set_reference_bands(mixed, order_bands, 2) == TKUI_OK &&
           tkui_chart_set_data_with_stacks(
               columns, months, MONTH_COUNT, change_bars, 2, change_stacks) == TKUI_OK &&
           tkui_chart_set_data(lines, months, MONTH_COUNT, change_lines, 2) == TKUI_OK &&
           tkui_chart_set_data(area, months, MONTH_COUNT, changes_with_area, 2) == TKUI_OK &&
           build_selection_page(tabs) && build_zoom_page(tabs) && build_data_page(tabs) &&
           tkui_label_utf8(root, "Hover or click a category. With focus, use arrow keys or Esc.");
}

/**
 * @brief Opens the chart example and runs its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - Charts", example_build, argc, argv);
}
