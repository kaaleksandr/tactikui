/** @file test_sdl_app_progress.c @brief Public SDL ProgressBar: properties, pixels, OOM and phase. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_progress_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/core/tkui_raster_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/** @brief UI thread scene; window owns all borrowed components up to app_destroy. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *bar, *label, *button;
    SDL_Window *native;
    int events;
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed checked expression; not NULL.
 * @param line The source row number.
 * @return Returns nothing; increases failures and writes SDL diagnostics on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Checks the expression once against the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Runs the current public loop until a predefined quit.
 * @param value Live UI thread scene; not NULL.
 * @return Returns nothing; checks for successful completion of run without deleting the window.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(value->app) == 0);
}

/**
 * @brief Draws committed resources without re-layout and reads the actual SDL surface.
 * @param value Live visible scene; not NULL.
 * @param full A non-zero value disables the entire viewport; zero checks the pending dirty.
 * @return A custom ARGB8888 snapshot for free or NULL with an error logged.
 */
static uint32_t *pixels(scene *value, int full)
{
    SDL_Surface *surface;
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    uint32_t *result = (uint32_t *)malloc((size_t)width * height * sizeof(*result));
    if (full)
    {
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    }
    CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                 value->app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 value->window) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface(value->native);
    CHECK(result && surface);
    if (!result || !surface || !SDL_LockSurface(surface))
    {
        free(result);
        return NULL;
    }
    CHECK(SDL_ConvertPixels(width,
                            height,
                            surface->format,
                            surface->pixels,
                            surface->pitch,
                            SDL_PIXELFORMAT_ARGB8888,
                            result,
                            width * 4));
    SDL_UnlockSurface(surface);
    return result;
}

/**
 * @brief Accounts for any erroneously delivered events from the non-interactive lane.
 * @param event Borrowing event before return; not NULL.
 * @param context Borrowed scene before app_destroy; not NULL.
 * @return Returns nothing; each event is considered a violation of the silent setters.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    (void)event;
    ++value->events;
}

/**
 * @brief Checks each TUI OOM factory without spending ID or publishing a partial node.
 * @param value Live UI thread scene; not NULL.
 * @return Returns nothing; time windows and resources are always released.
 */
static void factory(scene *value)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 128 && !succeeded; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "progress factory", 200, 100);
        tkui_widget_id id = value->app->state.last_widget_id;
        size_t live = tkui_test_live_allocations();
        tkui_widget *bar;
        tkui_test_fail_allocations_after(attempt);
        bar = tkui_progress_bar(window, 150);
        tkui_test_reset_allocations();
        if (!bar)
        {
            CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
            CHECK(value->app->state.last_widget_id == id && tkui_test_live_allocations() == live);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
        else
        {
            succeeded = 1;
            CHECK(tkui_get_value(bar) == 100 && tkui_get_kind(bar) == TKUI_PROGRESS_BAR);
        }
        tkui_window_destroy(window);
    }
    CHECK(succeeded);
}

/**
 * @brief Changes one property to check for all memory failures.
 * @param value Live visible scene; not NULL.
 * @param operation 0 VALUE, 1 RANGE, 2 SHOW, 3 MODE, 4 TEXT, 5 STYLE, 6 CLEAR, 7 HIDE.
 * @return OK or error; properties are changed without user events.
 */
static tkui_status change(scene *value, int operation)
{
    tkui_style style = { 0 };
    switch (operation)
    {
        case 0:
            tkui_set_value(value->bar, 45);
            return tkui_app_last_status(value->app);
        case 1:
            return tkui_set_range(value->bar, -100, 100);
        case 2:
            return tkui_progress_bar_set_show_text(value->bar, 1);
        case 3:
            return tkui_progress_bar_set_mode(value->bar, TKUI_PROGRESS_INDETERMINATE);
        case 4:
            return tkui_set_text_utf8(value->bar, "A A\xcc\x81gy");
        case 5:
            style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
            style.font_size = 24;
            style.padding = 9;
            return tkui_set_style(value->bar, &style);
        case 6:
            return tkui_set_text_utf8(value->bar, "");
        default:
            return tkui_progress_bar_set_show_text(value->bar, 0);
    }
}

/**
 * @brief Checks the atomic properties and actual pixels of the mixed scene at each TUI OOM.
 * @param value A live placed scene with frozen animation; not NULL.
 * @param operation 0..7 selects a setter to be applied once after a series of failures.
 * @return Returns nothing; each fail preserves caption/font/source and neighbor geometry.
 */
static void transactions(scene *value, int operation)
{
    tkui_sdl_app_progress *progress = value->bar->progress;
    tkui_core_rect bounds = value->bar->state.layout_bounds;
    tkui_core_rect label = value->label->state.layout_bounds;
    tkui_core_rect button = value->button->state.layout_bounds;
    tkui_progress_state state = value->bar->state.progress;
    int minimum = tkui_get_minimum(value->bar), maximum = tkui_get_maximum(value->bar);
    int numeric = tkui_get_value(value->bar), attempt, succeeded = 0;
    tkui_style style = tkui_get_style(value->bar);
    uint32_t *before = pixels(value, 1);
    size_t bytes = (size_t)value->window->size.pixel_width * value->window->size.pixel_height * 4;
    for (attempt = 0; attempt < 256 && !succeeded; ++attempt)
    {
        tkui_label_model *source = progress->source, *model = progress->caption->model;
        tkui_caption_view *view = progress->caption->view;
        tkui_text_font *font = progress->caption->font;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = change(value, operation);
        tkui_test_reset_allocations();
        if (status != TKUI_OK)
        {
            uint32_t *after;
            CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == live);
            CHECK(progress->source == source && progress->caption->model == model);
            CHECK(progress->caption->view == view && progress->caption->font == font);
            CHECK(!progress->caption->pending_view && !progress->caption->pending_font);
            CHECK(tkui_get_value(value->bar) == numeric &&
                  tkui_get_minimum(value->bar) == minimum &&
                  tkui_get_maximum(value->bar) == maximum);
            CHECK(!memcmp(&state, &value->bar->state.progress, sizeof(state)));
            CHECK(!memcmp(&style, &value->bar->state.style, sizeof(style)));
            CHECK(!memcmp(&bounds, &value->bar->state.layout_bounds, sizeof(bounds)));
            CHECK(!memcmp(&label, &value->label->state.layout_bounds, sizeof(label)));
            CHECK(!memcmp(&button, &value->button->state.layout_bounds, sizeof(button)));
            after = pixels(value, 1);
            CHECK(before && after && !memcmp(before, after, bytes));
            free(after);
        }
        else
        {
            succeeded = 1;
        }
    }
    CHECK(succeeded && !value->events);
    free(before);
}

/**
 * @brief Checks defaults, range, source text and disable interactive focus.
 * @param value Live UI thread scene; not NULL.
 * @return Returns nothing; at the end the accepted progress is 30 in the range 0..100.
 */
static void properties(scene *value)
{
    char text[16];
    CHECK(tkui_get_value(value->bar) == 30 && tkui_get_minimum(value->bar) == 0);
    CHECK(tkui_get_maximum(value->bar) == 100);
    CHECK(tkui_progress_bar_get_mode(value->bar) == TKUI_PROGRESS_DETERMINATE);
    CHECK(!tkui_progress_bar_get_show_text(value->bar));
    CHECK(tkui_get_text_utf8(value->bar, text, sizeof(text)) == 1 && !text[0]);
    CHECK(tkui_get_focus_policy(value->bar) == TKUI_FOCUS_NONE);
    CHECK(tkui_set_focus_policy(value->bar, TKUI_FOCUS_STRONG) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_range(value->bar, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_bar_set_mode(value->bar, (tkui_progress_mode)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_bar_set_mode(value->button, TKUI_PROGRESS_INDETERMINATE) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_range(value->bar, INT_MIN, INT_MAX) == TKUI_OK);
    tkui_set_value(value->bar, INT_MAX);
    CHECK(tkui_get_value(value->bar) == INT_MAX);
    CHECK(tkui_set_range(value->bar, -7, -7) == TKUI_OK && tkui_get_value(value->bar) == -7);
    CHECK(tkui_set_range(value->bar, 0, 100) == TKUI_OK);
    tkui_set_value(value->bar, 30);
    CHECK(!value->events);
}

/**
 * @brief Compares the full glyph drawing with the high-band and partial redrawing.
 * @param value Visible scene with animation disabled; not NULL.
 * @return Returns nothing; snapshots are released, compact size is selected.
 */
static void compact(scene *value)
{
    tkui_layout layout = tkui_layout_default();
    tkui_core_rect large, small, dirty;
    uint32_t *tall, *tight, *partial;
    int width = value->window->size.pixel_width;
    int height = value->bar->progress->font_height;
    int x, y, count_large = 0, count_small = 0, equal = 1;
    size_t bytes = (size_t)width * value->window->size.pixel_height * 4;
    layout.width = TKUI_FILL;
    layout.height = 180;
    CHECK(tkui_set_layout(value->bar, &layout) == TKUI_OK);
    large = value->bar->progress->placement.track;
    tall = pixels(value, 1);
    layout.height = (int)((height + 2) / value->window->size.display_scale) + 1;
    CHECK(tkui_set_layout(value->bar, &layout) == TKUI_OK);
    small = value->bar->progress->placement.track;
    tight = pixels(value, 1);
    CHECK(small.bottom - small.top >= height);
    if (tall && tight)
    {
        int large_top = large.top + (large.bottom - large.top - height) / 2;
        int small_top = small.top + (small.bottom - small.top - height) / 2;
        for (y = large.top; y < large.bottom; ++y)
        {
            for (x = large.left; x < large.right; ++x)
            {
                count_large += (tall[(size_t)y * width + x] & 0xffffff) != 0;
            }
        }
        for (y = small.top; y < small.bottom; ++y)
        {
            for (x = small.left; x < small.right; ++x)
            {
                count_small += (tight[(size_t)y * width + x] & 0xffffff) != 0;
            }
        }
        for (y = 0; y < height; ++y)
        {
            for (x = small.left; x < small.right; ++x)
            {
                equal &= tall[(size_t)(large_top + y) * width + x] ==
                         tight[(size_t)(small_top + y) * width + x];
            }
        }
        if (!count_large || count_large != count_small || !equal)
        {
            fprintf(stderr,
                    "glyphs %d/%d equal %d font %d padding %d scale %.2f align %d\n",
                    count_large,
                    count_small,
                    equal,
                    height,
                    value->bar->state.style.padding,
                    value->window->size.display_scale,
                    value->bar->state.text_align);
        }
        CHECK(count_large > 0 && count_large == count_small && equal);
        dirty = small;
        dirty.right = (dirty.left + dirty.right) / 2;
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &dirty) == TKUI_SDL_OK);
        partial = pixels(value, 0);
        CHECK(partial && !memcmp(partial, tight, bytes));
        free(partial);
    }
    free(tall);
    free(tight);
}

/**
 * @brief Checks letters with outliers at different DPI, fonts and padding.
 * @param value Visible scene; not NULL, animation disabled.
 * @return Returns nothing; the black surface isolates the real glyphs from the frames.
 */
static void typography(scene *value)
{
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    tkui_theme theme = tkui_app_theme(value->app);
    tkui_style style = { 0 };
    float scale = value->window->size.display_scale;
    int dpi, size, padding, alignment;
    theme.background = theme.surface = theme.control_border = theme.accent = 0;
    CHECK(tkui_app_set_theme(value->app, &theme) == TKUI_OK);
    value->app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value->window);
    CHECK(tkui_progress_bar_set_mode(value->bar, TKUI_PROGRESS_DETERMINATE) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->bar, "A A\xcc\x81gy") == TKUI_OK);
    CHECK(tkui_progress_bar_set_show_text(value->bar, 1) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_TEXT;
    style.text = 0xffffff;
    for (dpi = 0; dpi < 2; ++dpi)
    {
        value->window->size.display_scale = scale * (dpi ? 1.5f : 1.0f);
        for (size = 0; size < 3; ++size)
        {
            style.font_size = sizes[size];
            for (padding = 0; padding < 3; ++padding)
            {
                style.padding = paddings[padding];
                CHECK(tkui_set_style(value->bar, &style) == TKUI_OK);
                for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                {
                    CHECK(tkui_set_text_align(value->bar, (tkui_text_align)alignment) == TKUI_OK);
                    compact(value);
                }
            }
        }
    }
    value->window->size.display_scale = scale;
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->bar, &style) == TKUI_OK);
}

/**
 * @brief Matches two-color text against monochrome images at the inset fill's rounded edges.
 * @param value Visible scene; not NULL, animation stopped for accurate frame comparison.
 * @return Returns nothing; checks AA blending and actual intersection of glyphs with arcs.
 */
static void rounded_text(scene *value)
{
    tkui_theme theme = tkui_app_theme(value->app);
    tkui_style style = { 0 };
    tkui_layout layout = tkui_layout_default();
    int phase, corner_ink = 0, equal = 1, width = value->window->size.pixel_width;
    theme.surface = theme.accent_text = 0xffffff;
    theme.accent = theme.text = theme.control_border = 0;
    CHECK(tkui_app_set_theme(value->app, &theme) == TKUI_OK);
    value->app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value->window);
    CHECK(tkui_set_text_utf8(value->bar, "MMMMMMMMMMMMMMMMMMMMMMMMMMMM") == TKUI_OK);
    CHECK(tkui_progress_bar_set_mode(value->bar, TKUI_PROGRESS_INDETERMINATE) == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 54;
    CHECK(tkui_set_layout(value->bar, &layout) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 30;
    style.radius = 64;
    for (phase = 0; phase <= 800; phase += 50)
    {
        tkui_progress_layout_input input = { 0 };
        tkui_progress_placement placement;
        uint32_t *automatic, *black, *white;
        int x, y, radius;
        value->bar->state.progress.phase = phase;
        style.override_mask &= ~TKUI_STYLE_TEXT;
        CHECK(tkui_set_style(value->bar, &style) == TKUI_OK);
        automatic = pixels(value, 1);
        style.override_mask |= TKUI_STYLE_TEXT;
        style.text = 0;
        CHECK(tkui_set_style(value->bar, &style) == TKUI_OK);
        black = pixels(value, 1);
        style.text = 0xffffff;
        CHECK(tkui_set_style(value->bar, &style) == TKUI_OK);
        white = pixels(value, 1);
        input.bounds = value->bar->progress->placement.track;
        input.show_text = input.indeterminate = 1;
        input.radius = value->bar->progress->placement.radius;
        input.maximum = 100;
        input.phase = phase;
        CHECK(tkui_core_progress_layout(&input, &placement));
        ++placement.active.top;
        --placement.active.bottom;
        placement.active.left =
            tkui_raster_internal_max(placement.active.left, placement.track.left + 1);
        placement.active.right =
            tkui_raster_internal_min(placement.active.right, placement.track.right - 1);
        radius = placement.radius - 1;
        if (automatic && black && white)
        {
            for (y = placement.track.top; y < placement.track.bottom; ++y)
            {
                for (x = placement.track.left; x < placement.track.right; ++x)
                {
                    size_t offset = (size_t)y * width + x;
                    int coverage = tkui_raster_internal_coverage(&placement.active, radius, x, y);
                    unsigned alpha = (unsigned)(coverage * 255 + 8) / 16;
                    uint32_t expected = tkui_core_color_mix(black[offset], white[offset], alpha);
                    int channel;
                    for (channel = 0; channel < 24; channel += 8)
                    {
                        int delta = (int)((automatic[offset] >> channel) & 255) -
                                    (int)((expected >> channel) & 255);
                        equal &= delta >= -1 && delta <= 1;
                    }
                    if (black[offset] != white[offset] && coverage < 16 &&
                        x >= placement.active.left && x < placement.active.right &&
                        y >= placement.active.top && y < placement.active.bottom)
                    {
                        ++corner_ink;
                    }
                }
            }
        }
        free(automatic);
        free(black);
        free(white);
    }
    CHECK(equal && corner_ink > 0);
}

/**
 * @brief Checks the visible track, fill and outline in all presets, disabled and high contrast.
 * @param value The visible scene of the UI thread; not NULL.
 * @return Returns nothing; snapshots are deleted, bandwidth is available again.
 */
static void palettes(scene *value)
{
    tkui_style style = { 0 };
    int preset, dark, enabled, contrast;
    CHECK(tkui_progress_bar_set_mode(value->bar, TKUI_PROGRESS_DETERMINATE) == TKUI_OK);
    CHECK(tkui_progress_bar_set_show_text(value->bar, 0) == TKUI_OK);
    CHECK(tkui_set_range(value->bar, 0, 100) == TKUI_OK);
    tkui_set_value(value->bar, 50);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            CHECK(tkui_app_set_preset(value->app,
                                      (tkui_theme_preset)preset,
                                      dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                  TKUI_OK);
            for (enabled = 0; enabled < 2; ++enabled)
            {
                tkui_set_enabled(value->bar, enabled);
                for (contrast = 0; contrast < 2; ++contrast)
                {
                    tkui_progress_colors colors;
                    tkui_core_rect track;
                    uint32_t *snapshot;
                    int y, left, right, width = value->window->size.pixel_width;
                    value->app->state.high_contrast = contrast;
                    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER;
                    style.background = 0x13579b;
                    style.border = 0xabcdef;
                    CHECK(tkui_set_style(value->bar, &style) == TKUI_OK);
                    colors = tkui_core_progress_colors(
                        &value->app->state.effective_theme, &style, contrast, enabled);
                    track = value->bar->progress->placement.track;
                    y = (track.top + track.bottom) / 2;
                    left = track.left + (track.right - track.left) / 4;
                    right = track.left + 3 * (track.right - track.left) / 4;
                    snapshot = pixels(value, 1);
                    if (snapshot)
                    {
                        CHECK((snapshot[(size_t)y * width + left] & 0xffffff) == colors.fill);
                        CHECK((snapshot[(size_t)y * width + right] & 0xffffff) == colors.track);
                        CHECK((snapshot[(size_t)track.top * width + left] & 0xffffff) ==
                              colors.border);
                        CHECK((snapshot[(size_t)(track.bottom - 1) * width + left] & 0xffffff) ==
                              colors.border);
                    }
                    free(snapshot);
                }
                value->app->state.high_contrast = 0;
            }
        }
    }
    tkui_set_enabled(value->bar, 1);
    value->app->state.animate_controls = 0;
}

/**
 * @brief Checks for phase retention and no idle deadlines when traffic stops.
 * @param value The visible normal UI thread window; not NULL.
 * @return Returns nothing; animation is disabled, high contrast is restored.
 */
static void motion(scene *value)
{
    tkui_widget *bar = value->bar;
    uint64_t deadline = UINT64_MAX;
    int reason;
    CHECK(tkui_progress_bar_set_mode(bar, TKUI_PROGRESS_INDETERMINATE) == TKUI_OK);
    tkui_sdl_app_progress_frame(bar, tkui_sdl_ticks(), NULL, 1);
    value->app->state.animate_controls = 1;
    bar->state.progress.phase = 0;
    tkui_sdl_app_progress_frame(bar, 1000, &deadline, 0);
    CHECK(bar->activity_active && deadline == 1016);
    tkui_sdl_app_progress_frame(bar, 1200, NULL, 1);
    CHECK(!bar->activity_active && bar->state.progress.phase == 200);
    for (reason = 0; reason < 6; ++reason)
    {
        tkui_sdl_app_progress_frame(bar, 2000, NULL, 0);
        CHECK(bar->activity_active);
        switch (reason)
        {
            case 0:
                bar->state.visible = 0;
                break;
            case 1:
                bar->state.enabled = 0;
                break;
            case 2:
                value->app->state.high_contrast = 1;
                break;
            case 3:
                value->app->state.animate_controls = 0;
                break;
            case 4:
                bar->state.dead = 1;
                break;
            default:
                bar->state.progress.mode = TKUI_PROGRESS_DETERMINATE;
                break;
        }
        deadline = UINT64_MAX;
        tkui_sdl_app_progress_frame(bar, 2100, &deadline, 0);
        CHECK(!bar->activity_active && deadline == UINT64_MAX);
        CHECK(bar->state.progress.phase == (unsigned)(300 + 100 * reason));
        bar->state.visible = bar->state.enabled = 1;
        bar->state.dead = value->app->state.high_contrast = 0;
        value->app->state.animate_controls = 1;
        bar->state.progress.mode = TKUI_PROGRESS_INDETERMINATE;
    }
    value->app->state.animate_controls = 0;
    tkui_sdl_app_progress_frame(bar, 2200, NULL, 0);
}

/**
 * @brief Checks the early THREAD without changing the model/timing from the worker.
 * @param context Borrowed scene from SDL_WaitThread; not NULL.
 * @return 0; failures are read by the main thread after join.
 */
static int SDLCALL worker(void *context)
{
    scene *value = (scene *)context;
    CHECK(!tkui_progress_bar(value->window, 0));
    CHECK(tkui_set_range(value->bar, 0, 200) == TKUI_ERROR_THREAD);
    CHECK(tkui_progress_bar_set_mode(value->bar, TKUI_PROGRESS_INDETERMINATE) == TKUI_ERROR_THREAD);
    CHECK(tkui_progress_bar_set_show_text(value->bar, 1) == TKUI_ERROR_THREAD);
    return 0;
}

/**
 * @brief Checks for immediate shutdown via public setters and removal of active node.
 * @param value Visible live window with a bar; not NULL, window after return is invalid.
 * @return Returns nothing; the deleted window leaves no waiting in the application loop.
 */
static void lifecycle(scene *value)
{
    tkui_text_font *font = value->bar->progress->caption->font;
    uint64_t deadline = UINT64_MAX;
    tkui_set_value(value->bar, 49);
    CHECK(value->bar->progress->caption->font == font);
    CHECK(tkui_progress_bar_set_mode(value->bar, TKUI_PROGRESS_INDETERMINATE) == TKUI_OK);
    value->app->state.animate_controls = 1;
    tkui_sdl_app_progress_frame(value->bar, tkui_sdl_ticks(), &deadline, 0);
    CHECK(value->bar->activity_active && deadline != UINT64_MAX);
    tkui_set_enabled(value->bar, 0);
    CHECK(!value->bar->activity_active);
    tkui_set_enabled(value->bar, 1);
    tkui_sdl_app_progress_frame(value->bar, tkui_sdl_ticks(), NULL, 0);
    CHECK(value->bar->activity_active);
    tkui_set_visible(value->bar, 0);
    CHECK(!value->bar->activity_active);
    deadline = UINT64_MAX;
    tkui_sdl_app_progress_frame(value->bar, tkui_sdl_ticks(), &deadline, 0);
    CHECK(deadline == UINT64_MAX);
    tkui_set_visible(value->bar, 1);
    tkui_sdl_app_progress_frame(value->bar, tkui_sdl_ticks(), NULL, 0);
    CHECK(value->bar->activity_active);
    tkui_window_destroy(value->window);
    CHECK(tkui_app_run(value->app) == 0);
    value->window = NULL;
    value->bar = NULL;
}

/**
 * @brief Checks the public SDL component and restores all TUI resources to the baseline.
 * @return 0 on success, otherwise 1; windows and SDL are released before return.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    SDL_Thread *thread;
    int count, operation;
    size_t live = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public progress", 600, 400);
    value.label = tkui_label_utf8(value.window, "Agy neighboring label");
    value.bar = tkui_progress_bar(value.window, 30);
    value.button = tkui_button_utf8(value.window, "Agy neighboring button");
    CHECK(value.bar && value.label && value.button);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.bar && value.label && value.button && value.native)
    {
        CHECK(tkui_on_event_utf8(value.bar, receive, &value, NULL) == TKUI_OK);
        factory(&value);
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        value.app->state.animate_controls = 0;
        tkui_sdl_app_motion_reset(value.window);
        properties(&value);
        CHECK(tkui_progress_bar_set_show_text(value.bar, 1) == TKUI_OK);
        tkui_set_value(value.bar, 0);
        free(pixels(&value, 1));
        tkui_set_value(value.bar, 30);
        CHECK(tkui_progress_bar_set_show_text(value.bar, 0) == TKUI_OK);
        for (operation = 0; operation < 8; ++operation)
        {
            transactions(&value, operation);
        }
        typography(&value);
        rounded_text(&value);
        palettes(&value);
        motion(&value);
        thread = SDL_CreateThread(worker, "progress thread", &value);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        lifecycle(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
