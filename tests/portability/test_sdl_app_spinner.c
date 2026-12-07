/** @file test_sdl_app_spinner.c @brief Public SDL ring: factories, properties, pixels and deadline. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_spinner_internal.h"
#include "../../src/platform/tkui_sdl_app_progress_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_raster_arc.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Also addresses the violation in Release and saves the SDL diagnostics.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The source row number.
 * @return Returns nothing; on error increases failures.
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
 * @brief Ends the current public loop with the predefined SDL quit.
 * @param app Live UI thread application; not NULL.
 * @return Nothing returns; windows and the tree remain alive.
 */
static void frame(tkui_app *app)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Flags any incorrectly generated non-interactive indicator event.
 * @param event Borrowing snapshot before return; not NULL.
 * @param context Required borrowed counter before window removal.
 * @return Returns nothing; properties should leave the counter zero.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    (void)event;
    ++*(int *)context;
}

/**
 * @brief Tests each factory failure without publishing a partial ring or spending ID.
 * @param app Live UI thread application; not NULL.
 * @return Returns nothing; temporary windows are deleted, fonts are not opened.
 */
static void factories(tkui_app *app)
{
    int factory;
    for (factory = 0; factory < 2; ++factory)
    {
        int attempt, succeeded = 0;
        for (attempt = 0; attempt < 32 && !succeeded; ++attempt)
        {
            tkui_window *window = tkui_window_create_utf8(app, "spinner factory", 100, 100);
            tkui_widget_id id = app->state.last_widget_id;
            size_t live = tkui_test_live_allocations();
            tkui_widget *spinner;
            tkui_test_fail_allocations_after(attempt);
            spinner = factory ? tkui_spinner(window) : tkui_progress_spinner(window, 150);
            tkui_test_reset_allocations();
            if (!spinner)
            {
                CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
                CHECK(app->state.last_widget_id == id && tkui_test_live_allocations() == live);
                CHECK(!tkui_window_root(window)->state.first_child);
            }
            else
            {
                succeeded = 1;
                CHECK(tkui_get_kind(spinner) == TKUI_PROGRESS_SPINNER);
                CHECK(tkui_get_value(spinner) == (factory ? 0 : 100));
                CHECK(tkui_progress_spinner_get_mode(spinner) ==
                      (factory ? TKUI_PROGRESS_INDETERMINATE : TKUI_PROGRESS_DETERMINATE));
            }
            tkui_window_destroy(window);
        }
        CHECK(succeeded);
    }
}

/**
 * @brief Checks the number range, thickness, and absence of text/interactive focus.
 * @param spinner Live ProgressSpinner UI thread; not NULL.
 * @return Returns nothing; valid setters pass with prohibited TUI allocations.
 */
static void properties(tkui_widget *spinner)
{
    int value = tkui_get_value(spinner);
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, spinner);
    CHECK(spinner->state.desired_w == tkui_sdl_app_px(window, 40));
    CHECK(spinner->state.desired_h == tkui_sdl_app_px(window, 40));
    CHECK(tkui_get_minimum(spinner) == 0 && tkui_get_maximum(spinner) == 100);
    CHECK(tkui_progress_spinner_get_stroke_width(spinner) == 0);
    CHECK(tkui_get_focus_policy(spinner) == TKUI_FOCUS_NONE);
    CHECK(tkui_set_focus_policy(spinner, TKUI_FOCUS_STRONG) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_spinner_set_stroke_width(spinner, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_spinner_set_stroke_width(spinner, 16001) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_spinner_set_mode(spinner, (tkui_progress_mode)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_bar_set_mode(spinner, TKUI_PROGRESS_INDETERMINATE) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_progress_bar_set_show_text(spinner, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_range(spinner, 1, 0) == TKUI_ERROR_ARGUMENT && tkui_get_value(spinner) == value);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_range(spinner, INT_MIN, INT_MAX) == TKUI_OK);
    tkui_set_value(spinner, INT_MAX);
    CHECK(tkui_get_value(spinner) == INT_MAX);
    CHECK(tkui_progress_spinner_set_mode(spinner, TKUI_PROGRESS_INDETERMINATE) == TKUI_OK);
    CHECK(tkui_progress_spinner_set_stroke_width(spinner, 16000) == TKUI_OK);
    CHECK(tkui_set_range(spinner, -7, -7) == TKUI_OK && tkui_get_value(spinner) == -7);
    tkui_test_reset_allocations();
    CHECK(tkui_set_range(spinner, 0, 100) == TKUI_OK);
}

/**
 * @brief Compares real SDL surfaces with common physical geometry/colors/arc and dirty redraw.
 * @param window The live visible window of the single indicator; not NULL.
 * @param native Borrowed SDK window; not NULL, until owner is removed.
 * @param spinner Placed ProgressSpinner; not NULL, animation stopped.
 * @return Returns nothing; checks the entire framebuffer, own snapshots are released.
 */
static void pixels(tkui_window *window, SDL_Window *native, tkui_widget *spinner)
{
    tkui_spinner_layout_input input = { 0 };
    tkui_spinner_placement placement;
    const tkui_theme *theme = &window->state.app->state.effective_theme;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, spinner);
    int contrast = window->state.app->state.high_contrast;
    tkui_color background =
        !contrast && (spinner->state.style.override_mask & TKUI_STYLE_BACKGROUND)
            ? spinner->state.style.background
            : theme->background;
    tkui_spinner_colors colors =
        tkui_core_spinner_colors(theme, &spinner->state.style, background, contrast, enabled);
    int width = window->size.pixel_width, height = window->size.pixel_height;
    size_t bytes = (size_t)width * height * 4;
    uint32_t *expected = (uint32_t *)malloc(bytes), *actual = (uint32_t *)malloc(bytes);
    tkui_raster_surface reference;
    SDL_Surface *surface;
    int pass;
    CHECK(expected && actual);
    if (!expected || !actual)
    {
        free(expected);
        free(actual);
        return;
    }
    reference.pixels = expected;
    reference.width = width;
    reference.height = height;
    reference.stride_pixels = width;
    reference.clip.left = reference.clip.top = 0;
    reference.clip.right = width;
    reference.clip.bottom = height;
    reference.alpha = 0xff000000u;
    CHECK(tkui_raster_fill(&reference, theme->background));
    CHECK(tkui_raster_box(&reference, &spinner->state.layout_bounds, background, background, 0));
    if (spinner->state.validation.invalid && enabled && !contrast)
    {
        tkui_color error_surface = spinner->state.style.override_mask & TKUI_STYLE_BACKGROUND
                                       ? spinner->state.style.background
                                       : theme->surface;
        colors.track = tkui_core_validation_border_color(theme->error, error_surface, 0);
    }
    input.bounds = spinner->state.layout_bounds;
    input.padding = tkui_sdl_app_px(window,
                                    spinner->state.style.override_mask & TKUI_STYLE_PADDING
                                        ? spinner->state.style.padding
                                        : spinner->state.layout.padding);
    input.stroke = tkui_sdl_app_px(window, spinner->state.progress.stroke_width);
    input.minimum = spinner->state.minimum;
    input.maximum = spinner->state.maximum;
    input.value = spinner->state.value;
    input.indeterminate = spinner->state.progress.mode == TKUI_PROGRESS_INDETERMINATE;
    input.phase = spinner->state.progress.phase;
    CHECK(tkui_core_spinner_layout(&input, &placement));
    if (placement.stroke)
    {
        CHECK(tkui_raster_arc(&reference,
                              &placement.ring,
                              placement.stroke,
                              placement.start,
                              placement.sweep,
                              colors.active,
                              colors.track));
    }
    for (pass = 0; pass < 2; ++pass)
    {
        tkui_core_rect dirty = spinner->state.layout_bounds;
        dirty.right = (dirty.left + dirty.right) / 2;
        CHECK(tkui_sdl_canvas_invalidate(window->canvas, pass ? &dirty : NULL) == TKUI_SDL_OK);
        CHECK(tkui_sdl_canvas_render(
                  window->canvas, theme->background, tkui_sdl_app_text_draw, window) ==
              TKUI_SDL_OK);
        surface = SDL_GetWindowSurface(native);
        if (surface && SDL_LockSurface(surface))
        {
            CHECK(SDL_ConvertPixels(width,
                                    height,
                                    surface->format,
                                    surface->pixels,
                                    surface->pitch,
                                    SDL_PIXELFORMAT_ARGB8888,
                                    actual,
                                    width * 4));
            SDL_UnlockSurface(surface);
            CHECK(!memcmp(actual, expected, bytes));
        }
        else
        {
            CHECK(0);
        }
    }
    free(expected);
    free(actual);
}

/**
 * @brief Checks the actual rendering in all presets and modes, sizes and DPI.
 * @param window Live visible window; not NULL.
 * @param native Borrowed SDK window; not NULL.
 * @param spinner The only component of the window; not NULL.
 * @return Returns nothing; the normal visible component with stopped motion remains.
 */
static void rendering(tkui_window *window, SDL_Window *native, tkui_widget *spinner)
{
    tkui_app *app = window->state.app;
    tkui_style style = { 0 };
    tkui_layout layout = tkui_layout_default();
    float original_scale = window->size.display_scale;
    int preset, dark, enabled, phase, dpi;
    layout.width = 190;
    layout.height = 70;
    style.override_mask =
        TKUI_STYLE_PADDING | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER | TKUI_STYLE_BACKGROUND;
    style.padding = 7;
    style.text = 0x123456;
    style.border = 0xabcdef;
    style.background = 0xeee0cc;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            CHECK(tkui_app_set_preset(app,
                                      (tkui_theme_preset)preset,
                                      dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                  TKUI_OK);
            app->state.animate_controls = 0;
            tkui_sdl_app_motion_reset(window);
            for (enabled = 0; enabled < 2; ++enabled)
            {
                tkui_set_enabled(spinner, enabled);
                CHECK(tkui_set_layout(spinner, &layout) == TKUI_OK);
                CHECK(tkui_set_style(spinner, &style) == TKUI_OK);
                CHECK(tkui_progress_spinner_set_stroke_width(spinner, 3) == TKUI_OK);
                for (phase = 0; phase < 4; ++phase)
                {
                    spinner->state.progress.phase = phase * 400;
                    pixels(window, native, spinner);
                }
                app->state.high_contrast = 1;
                pixels(window, native, spinner);
                app->state.high_contrast = 0;
            }
        }
    }
    tkui_set_enabled(spinner, 1);
    CHECK(tkui_set_validation_error_utf8(spinner, "spinner validation") == TKUI_OK);
    pixels(window, native, spinner);
    CHECK(tkui_set_validation_error_utf8(spinner, NULL) == TKUI_OK);
    CHECK(tkui_progress_spinner_set_mode(spinner, TKUI_PROGRESS_DETERMINATE) == TKUI_OK);
    tkui_set_value(spinner, 50);
    for (dpi = 0; dpi < 2; ++dpi)
    {
        const int sizes[] = { 1, 2, 3, 4, 24, 40, 65 };
        size_t size;
        window->size.display_scale = original_scale * (dpi ? 1.5f : 1.0f);
        style.padding = 0;
        CHECK(tkui_set_style(spinner, &style) == TKUI_OK);
        for (size = 0; size < sizeof(sizes) / sizeof(sizes[0]); ++size)
        {
            layout.height = sizes[size];
            CHECK(tkui_set_layout(spinner, &layout) == TKUI_OK);
            CHECK(tkui_progress_spinner_set_stroke_width(spinner, 16000) == TKUI_OK);
            pixels(window, native, spinner);
            CHECK(tkui_progress_spinner_set_stroke_width(spinner, 0) == TKUI_OK);
            pixels(window, native, spinner);
        }
    }
    window->size.display_scale = original_scale;
}

/**
 * @brief Checks for early THREAD failure for factories and properties from another thread.
 * @param context Borrowed live ProgressSpinner before SDL_WaitThread; not NULL.
 * @return 0; the main thread reads failures after join.
 */
static int SDLCALL worker(void *context)
{
    tkui_widget *spinner = (tkui_widget *)context;
    CHECK(!tkui_spinner(spinner->state.parent));
    CHECK(tkui_set_range(spinner, 0, 200) == TKUI_ERROR_THREAD);
    CHECK(tkui_progress_spinner_set_mode(spinner, TKUI_PROGRESS_INDETERMINATE) ==
          TKUI_ERROR_THREAD);
    CHECK(tkui_progress_spinner_set_stroke_width(spinner, 3) == TKUI_ERROR_THREAD);
    return 0;
}

/**
 * @brief Checks the public component and release of all TUI resources when active waiting.
 * @return 0 on success, otherwise 1; the application and SDL are completely released before return.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    tkui_widget *spinner;
    SDL_Window *native = NULL, **windows;
    SDL_Thread *thread;
    int count, events = 0;
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    factories(app);
    window = tkui_window_create_utf8(app, "public spinner", 360, 200);
    spinner = tkui_progress_spinner(window, 35);
    windows = SDL_GetWindows(&count);
    native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(window && spinner && native);
    if (window && spinner && native)
    {
        CHECK(tkui_on_event_utf8(spinner, receive, &events, NULL) == TKUI_OK);
        tkui_window_show(window);
        frame(app);
        CHECK(SDL_SyncWindow(native));
        frame(app);
        app->state.animate_controls = 0;
        tkui_sdl_app_motion_reset(window);
        properties(spinner);
        rendering(window, native, spinner);
        thread = SDL_CreateThread(worker, "spinner worker", spinner);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        app->state.animate_controls = 1;
        CHECK(tkui_progress_spinner_set_mode(spinner, TKUI_PROGRESS_INDETERMINATE) == TKUI_OK);
        CHECK(spinner->activity_active);
        tkui_set_visible(spinner, 0);
        CHECK(!spinner->activity_active);
        tkui_set_visible(spinner, 1);
        tkui_sdl_app_progress_frame(spinner, tkui_sdl_ticks(), NULL, 0);
        CHECK(spinner->activity_active && !events);
        tkui_window_destroy(window);
        CHECK(tkui_app_run(app) == 0);
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
