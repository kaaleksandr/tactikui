/** @file test_sdl_app_chart.c @brief Chart snapshots and clipped CPU painting. */
#include "../../src/platform/tkui_sdl_app_chart_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum
{
    WIDTH = 224,
    HEIGHT = 170
};

static uint32_t full_pixels[WIDTH * HEIGHT], split_pixels[WIDTH * HEIGHT];
static uint32_t tall_pixels[WIDTH * HEIGHT];
static int failures;

/**
 * @brief Records an assertion failure in Release and Debug builds.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression text.
 * @param line Source line number.
 * @return Nothing.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Updates the model, then exercises copies, validation and allocation failure.
 * @param chart Borrowed live chart on the UI thread.
 * @return Nothing. Leaves the initial mixed data committed.
 */
static void check_data(tkui_widget *chart)
{
    char first[] = "January";
    const char *categories[] = { first, "February", "March", "April" };
    double bars[] = { -DBL_MAX, -3, 5, DBL_MAX };
    double line[] = { 2, NAN, -1, 3 };
    tkui_chart_series series[] = { { TKUI_CHART_BAR, "Bars", bars, 0x008044, 1 },
                                   { TKUI_CHART_LINE, "Line", line, 0xBA1550, 1 } };
    tkui_chart_data *saved;
    tkui_chart_view *view;
    size_t live;

    CHECK(tkui_chart_set_data(chart, categories, 4, series, 2) == TKUI_OK);
    saved = chart->chart->data;
    view = chart->chart->view;
    if (!saved || !view)
    {
        return;
    }
    first[0] = 'X';
    line[0] = INFINITY;
    CHECK(!strcmp(saved->categories[0], "January") && saved->series[1].values[0] == 2);
    CHECK(isnan(saved->series[1].values[1]));
    CHECK(tkui_chart_set_data(chart, categories, 4, series, 2) == TKUI_ERROR_ARGUMENT);
    line[0] = 2;
    categories[0] = "Invalid\nlabel";
    CHECK(tkui_chart_set_data(chart, categories, 4, series, 2) != TKUI_OK);
    categories[0] = first;
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(10);
    CHECK(tkui_chart_set_data(chart, categories, 4, series, 2) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(chart->chart->data == saved && chart->chart->view == view);
    CHECK(tkui_test_live_allocations() == live);

    bars[0] = -20;
    bars[3] = 20;
    CHECK(tkui_chart_set_data(chart, categories, 4, series, 2) == TKUI_OK);
}

/**
 * @brief Compares a settled chart paint with two independently clipped dirty rectangles.
 * @param window Borrowed window with resolved DPI and theme.
 * @param chart Borrowed chart with committed text and data.
 * @param height Physical chart height, positive and smaller than the test buffer.
 * @param custom_colors Nonzero to verify the configured bar and line pixels.
 * @return Nothing.
 */
static void check_paint(tkui_window *window, tkui_widget *chart, int height, int custom_colors)
{
    tkui_raster_surface full = { full_pixels, WIDTH, HEIGHT, WIDTH, { 0, 0, WIDTH, HEIGHT },
                                 0xff000000 };
    tkui_raster_surface split = full;
    tkui_core_rect previous = chart->state.layout_bounds;
    uint32_t now = (uint32_t)tkui_sdl_ticks() + TKUI_HOVER_DURATION_MS;
    int index, bars = 0, lines = 0;
    chart->state.layout_bounds.left = 4;
    chart->state.layout_bounds.right = WIDTH - 4;
    chart->state.layout_bounds.top = 4;
    chart->state.layout_bounds.bottom = height + 4;
    memset(full_pixels, 0, sizeof(full_pixels));
    memset(split_pixels, 0, sizeof(split_pixels));
    CHECK(tkui_sdl_app_chart_draw(&full, window, chart, now) == TKUI_SDL_OK);
    split.pixels = split_pixels;
    split.clip.right = WIDTH / 2;
    CHECK(tkui_sdl_app_chart_draw(&split, window, chart, now) == TKUI_SDL_OK);
    split.clip.left = WIDTH / 2;
    split.clip.right = WIDTH;
    CHECK(tkui_sdl_app_chart_draw(&split, window, chart, now) == TKUI_SDL_OK);
    CHECK(!memcmp(full_pixels, split_pixels, sizeof(full_pixels)));
    CHECK(full_pixels[0] == 0 && full_pixels[WIDTH * HEIGHT - 1] == 0);
    if (custom_colors)
    {
        for (index = 0; index < WIDTH * HEIGHT; ++index)
        {
            bars += full_pixels[index] == 0xff008044;
            lines += full_pixels[index] == 0xffba1550;
        }
        CHECK(bars > 0 && lines > 0);
    }
    chart->state.layout_bounds = previous;
}

/**
 * @brief Paints the committed data with every light and dark preset.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart with the two custom test colors.
 * @return Nothing. Leaves the final dark preset selected.
 */
static void check_presets(tkui_window *window, tkui_widget *chart)
{
    int preset, mode;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(chart->state.app,
                                      (tkui_theme_preset)preset,
                                      (tkui_theme_mode)mode) == TKUI_OK);
            check_paint(window, chart, HEIGHT - 8, 1);
        }
    }
}

/**
 * @brief Compares a visible window with equivalent sliced data on the same numeric axis.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart. Its data is replaced for the test.
 * @return Nothing.
 */
static void check_visible_categories(tkui_window *window, tkui_widget *chart)
{
    const char *names[] = { "A", "B", "C", "D", "E" };
    const double bars[] = { 4, -8, 3, 7, 5 };
    const double stacked[] = { 1, -2, 6, 3, -1 };
    const double area[] = { -1, -5, 2, 8, 2 };
    const unsigned int stacks[] = { 1, 1, 0 };
    tkui_chart_series series[] = { { TKUI_CHART_BAR, "Bars", bars, 0x008044, 1 },
                                   { TKUI_CHART_BAR, "Stacked", stacked, 0, 0 },
                                   { TKUI_CHART_AREA, "Area", area, 0xBA1550, 1 } };
    tkui_chart_category_range visible;

    CHECK(tkui_chart_set_data_with_stacks(chart, names, 5, series, 3, stacks) == TKUI_OK);
    CHECK(tkui_chart_set_visible_categories(chart, 1, 3) == TKUI_OK);
    CHECK(tkui_chart_set_visible_categories(chart, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_set_visible_categories(chart, 5, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_set_visible_categories(chart, 1, SIZE_MAX) == TKUI_ERROR_ARGUMENT);
    visible = tkui_chart_get_visible_categories(chart);
    CHECK(visible.first == 1 && visible.count == 3);
    CHECK(chart->chart->data->minimum == -10 && chart->chart->data->maximum == 10);
    check_paint(window, chart, 62, 1);
    check_paint(window, chart, HEIGHT - 8, 1);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));

    CHECK(tkui_chart_set_visible_categories(chart, 0, 0) == TKUI_OK);
    visible = tkui_chart_get_visible_categories(chart);
    CHECK(visible.first == 0 && visible.count == 5);
    CHECK(tkui_chart_set_visible_categories(chart, 3, 1) == TKUI_OK);
    check_paint(window, chart, HEIGHT - 8, 1);
    series[0].values = bars + 1;
    series[1].values = stacked + 1;
    series[2].values = area + 1;
    CHECK(tkui_chart_set_data_with_stacks(chart, names + 1, 3, series, 3, stacks) == TKUI_OK);
    visible = tkui_chart_get_visible_categories(chart);
    CHECK(visible.first == 0 && visible.count == 3);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(!memcmp(tall_pixels, full_pixels, sizeof(tall_pixels)));
}

/**
 * @brief Compares visible, out-of-range and cleared reference lines across paints.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart with the two custom test colors and a preset reference.
 * @return Nothing. Clears the reference and leaves the final dark preset selected.
 */
static void check_reference(tkui_window *window, tkui_widget *chart)
{
    char name[] = "Benchmark";
    double minimum = chart->chart->data->minimum;
    double maximum = chart->chart->data->maximum;
    const char *saved;
    CHECK(chart->chart->view->reference.layout != NULL);
    CHECK(tkui_chart_set_reference_line(chart, 6, name) == TKUI_OK);
    name[0] = 'X';
    saved = chart->chart->reference_label;
    CHECK(saved && !strcmp(saved, "Benchmark"));
    CHECK(tkui_chart_set_reference_line(chart, INFINITY, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_set_reference_line(chart, 5, "Invalid\nLabel") != TKUI_OK);
    CHECK(chart->chart->reference_label == saved && chart->chart->reference_value == 6);
    check_presets(window, chart);
    CHECK(chart->chart->view->reference.layout != NULL);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));
    CHECK(tkui_chart_set_reference_line(chart, maximum + 100, "Out of range") == TKUI_OK);
    CHECK(chart->chart->data->minimum == minimum && chart->chart->data->maximum == maximum);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(memcmp(tall_pixels, full_pixels, sizeof(tall_pixels)) != 0);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));
    CHECK(tkui_chart_set_reference_line(chart, NAN, NULL) == TKUI_OK);
    CHECK(!chart->chart->reference_visible && !chart->chart->view->reference.layout);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(!memcmp(tall_pixels, full_pixels, sizeof(tall_pixels)));
}

/**
 * @brief Paints copied, overlapping bands and compares clipped and hidden ranges.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart with previously set data and a reference band.
 * @return Nothing. Clears the bands before returning.
 */
static void check_reference_bands(tkui_window *window, tkui_widget *chart)
{
    tkui_chart_reference_band bands[] = { { -DBL_MAX, -10, 0xC27420, 1 }, { -15, 5, 0, 0 } };
    const tkui_chart_reference_band outside = { 25, DBL_MAX, 0, 0 };
    double minimum = chart->chart->data->minimum;
    double maximum = chart->chart->data->maximum;

    CHECK(chart->chart->reference_band_count == 1);
    CHECK(tkui_chart_set_reference_bands(chart, bands, 2) == TKUI_OK);
    bands[1].lower = NAN;
    CHECK(tkui_chart_set_reference_bands(chart, bands, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_set_reference_bands(chart, NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_set_reference_bands(chart, bands, 9) == TKUI_ERROR_ARGUMENT);
    CHECK(chart->chart->reference_band_count == 2);
    CHECK(chart->chart->reference_bands[1].lower == -15);
    CHECK(chart->chart->data->minimum == minimum && chart->chart->data->maximum == maximum);

    check_presets(window, chart);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));
    check_paint(window, chart, 62, 1);
    tkui_set_enabled(chart, 0);
    check_paint(window, chart, 62, 0);
    tkui_set_enabled(chart, 1);
    chart->state.app->state.high_contrast = 1;
    check_paint(window, chart, 62, 0);
    chart->state.app->state.high_contrast = 0;

    CHECK(tkui_chart_set_reference_bands(chart, &outside, 1) == TKUI_OK);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(memcmp(tall_pixels, full_pixels, sizeof(tall_pixels)) != 0);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));
    CHECK(tkui_chart_set_reference_bands(chart, NULL, 0) == TKUI_OK);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(!memcmp(tall_pixels, full_pixels, sizeof(tall_pixels)));
}

/**
 * @brief Checks the area domain, missing-data gap and clipped fills against the line renderer.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart. Its data is replaced for the test.
 * @return Nothing.
 */
static void check_area(tkui_window *window, tkui_widget *chart)
{
    const double positive[] = { 2, 6, 4, 8, 10 };
    const double negative[] = { -10, -8, -6, -4, -2 };
    const double mixed[] = { -8, -6, NAN, 7, 10 };
    const double reference[] = { 1, 1, 1, 1, 1 };
    tkui_chart_series series[] = { { TKUI_CHART_AREA, NULL, positive, 0x008044, 1 },
                                   { TKUI_CHART_LINE, NULL, reference, 0xBA1550, 1 } };
    int x, y, left = 0, right = 0;

    CHECK(tkui_chart_set_data(chart, NULL, 5, series, 1) == TKUI_OK);
    CHECK(chart->chart->data && chart->chart->data->minimum == 0 &&
          chart->chart->data->maximum == 10);
    check_paint(window, chart, HEIGHT - 8, 0);
    series[0].values = negative;
    CHECK(tkui_chart_set_data(chart, NULL, 5, series, 1) == TKUI_OK);
    CHECK(chart->chart->data && chart->chart->data->minimum == -10 &&
          chart->chart->data->maximum == 0);

    series[0].values = mixed;
    CHECK(tkui_chart_set_data(chart, NULL, 5, series, 2) == TKUI_OK);
    check_presets(window, chart);
    tkui_set_enabled(chart, 0);
    check_paint(window, chart, 62, 0);
    tkui_set_enabled(chart, 1);
    chart->state.app->state.high_contrast = 1;
    check_paint(window, chart, 62, 0);
    chart->state.app->state.high_contrast = 0;
    check_paint(window, chart, HEIGHT - 8, 1);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));

    series[0].type = TKUI_CHART_LINE;
    CHECK(tkui_chart_set_data(chart, NULL, 5, series, 2) == TKUI_OK);
    check_paint(window, chart, HEIGHT - 8, 1);
    for (y = 0; y < HEIGHT; ++y)
    {
        int row = y * WIDTH;
        CHECK(tall_pixels[row + WIDTH / 2] == full_pixels[row + WIDTH / 2]);
        for (x = 0; x < WIDTH / 2; ++x)
        {
            left += tall_pixels[row + x] != full_pixels[row + x];
            right += tall_pixels[row + WIDTH - 1 - x] != full_pixels[row + WIDTH - 1 - x];
        }
    }
    CHECK(left > 0 && right > 0);
}

/**
 * @brief Verifies stack slots, diverging intervals, clipped drawing and atomic rejection.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart. Its data is replaced for the test.
 * @return Nothing.
 */
static void check_stacks(tkui_window *window, tkui_widget *chart)
{
    const double first[] = { 4, -2, NAN, -1 };
    const double separate[] = { 7, -3, 5, 1 };
    double last[] = { 6, -8, -3, 2 };
    tkui_chart_series series[] = { { TKUI_CHART_BAR, "First", first, 0x008044, 1 },
                                   { TKUI_CHART_BAR, "Separate", separate, 0, 0 },
                                   { TKUI_CHART_BAR, "Last", last, 0xBA1550, 1 } };
    const unsigned int stack_ids[] = { 23, 0, 23 };
    tkui_chart_data *saved;
    tkui_chart_view *view;
    const tkui_chart_interval *intervals;
    size_t live;

    CHECK(tkui_chart_set_data_with_stacks(chart, NULL, 4, series, 3, stack_ids) == TKUI_OK);
    saved = chart->chart->data;
    if (!saved || saved->series_count != 3 || !saved->series[2].intervals)
    {
        return;
    }
    intervals = saved->series[2].intervals;
    CHECK(saved->bar_slots == 2 && saved->series[0].bar_slot == 0 &&
          saved->series[1].bar_slot == 1 && saved->series[2].bar_slot == 0);
    CHECK(saved->minimum == -10 && saved->maximum == 10);
    CHECK(intervals[0].start == 4 && intervals[0].end == 10);
    CHECK(intervals[1].start == -2 && intervals[1].end == -10);
    CHECK(intervals[2].start == 0 && intervals[2].end == -3);
    CHECK(intervals[3].start == 0 && intervals[3].end == 2);
    CHECK(saved->series[2].values[0] == 6);
    check_presets(window, chart);
    check_paint(window, chart, 62, 1);
    tkui_set_enabled(chart, 0);
    check_paint(window, chart, 62, 0);
    tkui_set_enabled(chart, 1);
    chart->state.app->state.high_contrast = 1;
    check_paint(window, chart, 62, 0);
    chart->state.app->state.high_contrast = 0;
    view = chart->chart->view;
    live = tkui_test_live_allocations();

    tkui_test_fail_allocations_after(1);
    CHECK(tkui_chart_set_data_with_stacks(chart, NULL, 4, series, 3, stack_ids) ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();

    series[0].type = TKUI_CHART_LINE;
    CHECK(tkui_chart_set_data_with_stacks(chart, NULL, 4, series, 3, stack_ids) ==
          TKUI_ERROR_ARGUMENT);
    series[0].type = TKUI_CHART_BAR;
    series[0].values = last;
    last[0] = DBL_MAX;
    CHECK(tkui_chart_set_data_with_stacks(chart, NULL, 4, series, 3, stack_ids) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(chart->chart->data == saved && chart->chart->view == view);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Compares the complete category-label strip at two different plot heights.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed styled chart with category captions.
 * @return Nothing.
 */
static void check_compact_labels(tkui_window *window, tkui_widget *chart)
{
    int rows = chart->chart->view->category_height + tkui_sdl_app_px(window, 2);
    const int tall = HEIGHT - 8;
    const int compact = 112;
    CHECK(rows > 0 && rows < compact / 2);
    if (rows > 0 && rows < compact / 2)
    {
        check_paint(window, chart, tall, 1);
        memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));
        check_paint(window, chart, compact, 1);
        CHECK(!memcmp(tall_pixels + WIDTH * (4 + tall - rows),
                      full_pixels + WIDTH * (4 + compact - rows),
                      (size_t)WIDTH * rows * sizeof(*full_pixels)));
    }
}

/**
 * @brief Paints an extreme finite range with a segment wider than the framebuffer limit.
 * @param window Borrowed window with resolved scale.
 * @param chart Borrowed live chart. Its data is replaced for the test.
 * @return Nothing.
 */
static void check_wide_line(tkui_window *window, tkui_widget *chart)
{
    const double values[] = { -DBL_MAX, DBL_MAX };
    const tkui_chart_series series = { TKUI_CHART_LINE, NULL, values, 0xBA1550, 1 };
    tkui_raster_surface surface = { full_pixels, WIDTH, HEIGHT, WIDTH, { 0, 0, WIDTH, HEIGHT },
                                    0xff000000 };
    tkui_core_rect previous = chart->state.layout_bounds;
    tkui_core_rect wide = { -70000, 4, 70400, HEIGHT - 4 };
    int index, marks = 0;
    CHECK(tkui_chart_set_data(chart, NULL, 2, &series, 1) == TKUI_OK);
    chart->state.layout_bounds = wide;
    memset(full_pixels, 0, sizeof(full_pixels));
    CHECK(tkui_sdl_app_chart_draw(&surface, window, chart, (uint32_t)tkui_sdl_ticks()) ==
          TKUI_SDL_OK);
    for (index = 0; index < WIDTH * HEIGHT; ++index)
    {
        marks += full_pixels[index] == 0xffba1550;
    }
    CHECK(marks > 0);
    chart->state.layout_bounds = previous;
}

/**
 * @brief Dispatches a chart interaction through the window's normal SDL input router.
 * @param window Borrowed live window with logical visibility.
 * @param event Borrowed pointer or key event, populated with the native window.
 * @return Nothing.
 */
static void chart_event(tkui_window *window, tkui_sdl_event *event)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    event->window = window->native;
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, event) == TKUI_SDL_OK);
    tkui_sdl_app_sdk_leave(app, guard);
    CHECK(tkui_sdl_app_dispatch_end(app, window->input_status) == TKUI_OK);
}

/**
 * @brief Exercises native-routed keyboard and wheel view changes without changing the pin.
 * @param window Borrowed window with the chart as its focused control.
 * @param chart Borrowed chart with four categories and category three pinned.
 * @return Nothing. Leaves the full category range visible.
 */
static void check_zoom_input(tkui_window *window, tkui_widget *chart)
{
    tkui_sdl_event event = { 0 };
    tkui_chart_category_range range;
    CHECK(tkui_chart_set_visible_categories(chart, 0, 0) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    event.key = TKUI_SDL_KEY_UP;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 1 && range.count == 3);

    event.key = TKUI_SDL_KEY_LEFT;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 0 && range.count == 3);
    event.key = TKUI_SDL_KEY_RIGHT;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 1 && range.count == 3);

    event.type = TKUI_SDL_EVENT_WHEEL;
    event.modifiers = 0;
    event.delta_y = 1;
    event.x = window->size.width * 0.4f;
    event.y = window->size.height * 0.60f;
    chart_event(window, &event);
    CHECK(tkui_chart_get_visible_categories(chart).count == 3);
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 0 && range.count == 3 && tkui_chart_get_pinned_category(chart) == 2);
    event.delta_y = -1;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 1 && range.count == 3 && tkui_chart_get_pinned_category(chart) == 2);
    event.delta_y = 1;
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 1 && range.count == 2);
    CHECK(chart->chart->hover == 2 && tkui_chart_get_pinned_category(chart) == 2);

    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    event.key = TKUI_SDL_KEY_DOWN;
    chart_event(window, &event);
    CHECK(tkui_chart_get_visible_categories(chart).count == 3);
    event.key = TKUI_SDL_KEY_HOME;
    chart_event(window, &event);
    range = tkui_chart_get_visible_categories(chart);
    CHECK(range.first == 0 && range.count == 4 && tkui_chart_get_pinned_category(chart) == 2);
}

/**
 * @brief Checks pointer, keyboard and programmatic selection and overlay painting.
 * @param window Borrowed window with the chart as its only through-focus target.
 * @param chart Borrowed chart with the four-category mixed series.
 * @return Nothing.
 */
static void check_interaction(tkui_window *window, tkui_widget *chart)
{
    tkui_layout layout = tkui_layout_default();
    tkui_sdl_event event = { 0 };
    size_t hover;
    layout.width = layout.height = TKUI_FILL;
    CHECK(tkui_set_layout(chart, &layout) == TKUI_OK);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = window->size.width * 0.55f;
    event.y = window->size.height * 0.60f;
    chart_event(window, &event);
    hover = chart->chart->hover;
    CHECK(hover > 0 && !chart->chart->pinned);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(chart->chart->view->detail_count >= 2);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    chart_event(window, &event);
    CHECK(chart->chart->pinned == hover && window->input.focused == chart->state.id);
    CHECK(tkui_chart_get_pinned_category(chart) == (int)hover - 1);
    CHECK(!window->input.captured);
    CHECK(tkui_chart_set_axis_highlight(chart, TKUI_CHART_HIGHLIGHT_NONE) == TKUI_OK);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(chart->chart->view->detail_count >= 2 && chart->chart->pinned == hover);
    memcpy(tall_pixels, full_pixels, sizeof(tall_pixels));
    CHECK(tkui_chart_set_axis_highlight(chart, TKUI_CHART_HIGHLIGHT_BAND) == TKUI_OK);
    CHECK(tkui_chart_set_axis_highlight(chart, (tkui_chart_axis_highlight)42) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(chart->chart->highlight == TKUI_CHART_HIGHLIGHT_BAND);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(memcmp(tall_pixels, full_pixels, sizeof(tall_pixels)) != 0);
    chart->state.app->state.high_contrast = 1;
    check_paint(window, chart, 112, 0);
    chart->state.app->state.high_contrast = 0;
    chart_event(window, &event);
    CHECK(!chart->chart->pinned);
    chart_event(window, &event);
    CHECK(chart->chart->pinned == hover);
    event.type = TKUI_SDL_EVENT_POINTER_LEAVE;
    chart_event(window, &event);
    CHECK(!chart->chart->hover && chart->chart->pinned == hover);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_END;
    chart_event(window, &event);
    CHECK(chart->chart->pinned == 4);
    CHECK(tkui_chart_get_pinned_category(chart) == 3);
    event.key = TKUI_SDL_KEY_LEFT;
    chart_event(window, &event);
    CHECK(chart->chart->pinned == 3);
    event.key = TKUI_SDL_KEY_ESCAPE;
    chart_event(window, &event);
    CHECK(!chart->chart->pinned);
    event.key = TKUI_SDL_KEY_HOME;
    chart_event(window, &event);
    CHECK(chart->chart->pinned == 1);
    tkui_set_enabled(chart, 0);
    CHECK(!chart->chart->pinned && window->input.focused != chart->state.id);
    tkui_set_enabled(chart, 1);
    CHECK(tkui_chart_set_axis_highlight(chart, TKUI_CHART_HIGHLIGHT_LINE) == TKUI_OK);
    CHECK(tkui_chart_set_pinned_category(chart, 2) == TKUI_OK);
    CHECK(tkui_chart_get_pinned_category(chart) == 2 && window->input.focused != chart->state.id);
    CHECK(tkui_chart_set_pinned_category(chart, 4) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_set_pinned_category(chart, -2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_chart_get_pinned_category(chart) == 2);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(chart->chart->view->detail_category == 3);
    CHECK(tkui_chart_set_pinned_category(chart, -1) == TKUI_OK);
    CHECK(tkui_chart_get_pinned_category(chart) == -1);
    CHECK(tkui_chart_set_pinned_category(chart, 0) == TKUI_OK);
    CHECK(tkui_chart_set_visible_categories(chart, 1, 2) == TKUI_OK);
    CHECK(tkui_chart_get_pinned_category(chart) == 0);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = window->size.width * 0.4f;
    chart_event(window, &event);
    CHECK(chart->chart->hover == 2);
    check_paint(window, chart, HEIGHT - 8, 1);
    CHECK(chart->chart->view->detail_category == 2);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    chart_event(window, &event);
    CHECK(tkui_chart_get_pinned_category(chart) == 1);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_END;
    chart_event(window, &event);
    CHECK(tkui_chart_get_pinned_category(chart) == 2);
    check_zoom_input(window, chart);
    event.key = TKUI_SDL_KEY_ENTER;
    chart_event(window, &event);
    CHECK(tkui_chart_get_pinned_category(chart) == -1);
    chart_event(window, &event);
    CHECK(tkui_chart_get_pinned_category(chart) >= 0);
    event.repeat = 1;
    chart_event(window, &event);
    CHECK(tkui_chart_get_pinned_category(chart) >= 0);
}

/**
 * @brief Verifies interrupted chart transitions and the reduced-motion policy at fixed times.
 * @param window Borrowed live window with a visible and enabled chart.
 * @param chart Borrowed chart with a nonempty visible range.
 * @return Nothing. Restores the application animation setting.
 */
static void check_chart_motion(tkui_window *window, tkui_widget *chart)
{
    tkui_app *app = chart->state.app;
    tkui_motion_channel *hover = &chart->state.hover_motion;
    tkui_motion_channel *press = &chart->state.press_motion;
    const uint64_t start = tkui_sdl_ticks();
    const uint64_t halfway = start + TKUI_PRESS_DURATION_MS / 2;
    int animate = app->state.animate_controls;
    int sampled;
    uint64_t deadline = UINT64_MAX;

    chart->chart->hover = chart->chart->pinned = 0;
    tkui_sdl_app_motion_reset(chart);
    app->state.animate_controls = 1;
    chart->chart->pinned = 1;
    CHECK(tkui_sdl_app_motion_frame(window, start, &deadline) == TKUI_OK);
    CHECK(deadline > start && deadline <= start + TKUI_PRESS_DURATION_MS);
    CHECK(hover->duration == TKUI_HOVER_DURATION_MS && press->duration == TKUI_PRESS_DURATION_MS);
    CHECK(chart->chart->guide_category == 1);
    sampled = tkui_motion_sample(hover, (uint32_t)halfway);
    CHECK(sampled > 0 && sampled < 255);

    chart->chart->pinned = 0;
    CHECK(tkui_sdl_app_motion_update(chart, (uint32_t)halfway));
    CHECK(hover->from == sampled && hover->target == 0 && chart->chart->guide_category == 1);
    CHECK(!tkui_sdl_app_motion_update(chart, (uint32_t)(halfway + TKUI_HOVER_DURATION_MS)));
    CHECK(!hover->duration && !press->duration);

    app->state.animate_controls = 0;
    chart->chart->pinned = 1;
    CHECK(!tkui_sdl_app_motion_update(chart, (uint32_t)start));
    CHECK(hover->target == 255 && press->target == 255);
    chart->chart->pinned = 0;
    tkui_sdl_app_motion_reset(chart);
    app->state.animate_controls = animate;
}

/**
 * @brief Exercises the public data API and renderer across palettes and compact sizes.
 * @return Zero for success, one for a failed assertion or setup error.
 */
int main(void)
{
    const tkui_chart_reference_band band = { -4, 4, 0, 0 };
    tkui_style style = { 0 };
    tkui_app *app = tkui_app_create();
    tkui_window *window = app ? tkui_window_create_utf8(app, "Chart test", WIDTH, HEIGHT) : NULL;
    tkui_widget *chart = window ? tkui_chart_utf8(tkui_window_root(window), "Chart test") : NULL;
    CHECK(chart && tkui_get_kind(chart) == TKUI_CHART);
    if (chart)
    {
        check_paint(window, chart, HEIGHT - 8, 0);
        CHECK(tkui_chart_get_pinned_category(chart) == -1);
        CHECK(tkui_chart_set_pinned_category(chart, 0) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_chart_set_pinned_category(chart, -1) == TKUI_OK);
        CHECK(tkui_chart_get_visible_categories(chart).count == 0);
        CHECK(tkui_chart_set_visible_categories(chart, 0, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_chart_set_visible_categories(chart, 0, 0) == TKUI_OK);
        CHECK(tkui_chart_set_reference_line(chart, 4, "Invalid\nLabel") != TKUI_OK);
        CHECK(tkui_chart_set_reference_line(chart, 4, "Initial benchmark") == TKUI_OK);
        CHECK(tkui_chart_set_reference_bands(chart, &band, 1) == TKUI_OK);
        check_data(chart);
        check_reference(window, chart);
        style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS | TKUI_STYLE_FONT_SIZE;
        style.padding = 2;
        style.radius = 3;
        style.font_size = 19;
        CHECK(tkui_set_style(chart, &style) == TKUI_OK);
        check_reference_bands(window, chart);
        check_compact_labels(window, chart);
        check_paint(window, chart, 62, 1);
        tkui_set_enabled(chart, 0);
        CHECK(!tkui_get_enabled(chart));
        check_paint(window, chart, 62, 0);
        tkui_set_enabled(chart, 1);
        CHECK(tkui_get_enabled(chart));
        app->state.high_contrast = 1;
        check_paint(window, chart, 62, 0);
        app->state.high_contrast = 0;
        check_interaction(window, chart);
        check_chart_motion(window, chart);
        check_wide_line(window, chart);
        CHECK(tkui_chart_get_pinned_category(chart) == -1);
        check_stacks(window, chart);
        check_area(window, chart);
        check_visible_categories(window, chart);
        CHECK(tkui_chart_set_data(chart, NULL, 0, NULL, 0) == TKUI_OK);
        check_paint(window, chart, HEIGHT - 8, 0);
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == 0);
    return failures != 0;
}
