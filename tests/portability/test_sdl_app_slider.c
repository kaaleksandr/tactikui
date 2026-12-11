/** @file test_sdl_app_slider.c @brief Public SDL Slider: properties, input, rollback and pixels. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_slider_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static const tkui_slider_tick_utf8 ticks[] = { { 0, "Ag" }, { 50, "Agjp" }, { 100, "END" } };

/** @brief Borrowing scene nodes live until the window is destroyed; counters live callbacks. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *slider, *peer;
    SDL_Window *native;
    int started, delta, completed, changes, clicks, cancelled, close_on_change;
} scene;

/**
 * @brief Logs the violation in Debug and Release.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Runs the current public loop until a predefined quit.
 * @param value Live UI thread scene; not NULL.
 * @return Returns nothing; checks for a successful event/layout/render loop.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    int result;
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    result = tkui_app_run(value->app);
    if (result)
    {
        tkui_status status = tkui_app_last_status(value->app);
        fprintf(stderr, "run=%d status=%d\n", result, status);
    }
    CHECK(result == 0);
}

/**
 * @brief Follows the order of public numeric events and destroys the tree on request.
 * @param event Borrowed UTF-8 snapshot under lifetime guard; not NULL.
 * @param context Borrowed scene before the app is destroyed; not NULL.
 * @return Returns nothing; callback is allowed to close the window on CHANGE.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    CHECK(event->source == value->slider && !event->text && !event->data);
    CHECK(value->app->state.dispatch_depth > 0);
    switch (event->type)
    {
        case TKUI_SLIDER_DRAG_STARTED:
            ++value->started;
            CHECK(tkui_slider_get_dragging(value->slider));
            break;
        case TKUI_SLIDER_DRAG_DELTA:
            ++value->delta;
            CHECK(event->value == tkui_slider_get_position(value->slider));
            break;
        case TKUI_SLIDER_DRAG_COMPLETED:
            ++value->completed;
            CHECK(!tkui_slider_get_dragging(value->slider));
            CHECK(event->cancel == value->slider->state.slider.drag_cancelled);
            value->cancelled += event->cancel;
            /* The exit flag does not control an already completed action. */
            event->cancel = 0;
            break;
        case TKUI_CHANGE:
            ++value->changes;
            CHECK(event->value == tkui_get_value(value->slider));
            if (value->close_on_change)
            {
                tkui_window_destroy(value->window);
            }
            break;
        case TKUI_CLICK:
            ++value->clicks;
            break;
        default:
            break;
    }
}

/**
 * @brief Checks the classic branch of numeric events and the same output cancel attribute.
 * @param event Borrowed classic snapshot without string payload; not NULL.
 * @param context Borrowed scene before the app is destroyed; not NULL.
 * @return Returns nothing; common counters get the original classic event fields.
 */
static void receive_classic(tkui_event *event, void *context)
{
    tkui_event_utf8 snapshot = { 0 };
    CHECK(!event->text && !event->data && event->index == -1);
    snapshot.type = event->type;
    snapshot.source = event->source;
    snapshot.value = event->value;
    snapshot.cancel = event->cancel;
    receive(&snapshot, context);
    event->cancel = snapshot.cancel;
}

/**
 * @brief Places the pointer in the real SDL queue with physical coordinate translation.
 * @param value Borrowed live scene; not NULL.
 * @param type MOUSE_BUTTON_DOWN/UP or MOUSE_MOTION.
 * @param x The physical coordinate int, may be outside the bounds.
 * @param y Physical coordinate int.
 * @return Returns nothing; checks delivery of snapshot to queue.
 */
static void pointer(scene *value, Uint32 type, int x, int y)
{
    SDL_Event event = { 0 };
    float logical_x = (float)x * value->window->size.width / value->window->size.pixel_width;
    float logical_y = (float)y * value->window->size.height / value->window->size.pixel_height;
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
    {
        event.motion.windowID = SDL_GetWindowID(value->native);
        event.motion.x = logical_x;
        event.motion.y = logical_y;
    }
    else
    {
        event.button.windowID = SDL_GetWindowID(value->native);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = 1;
        event.button.x = logical_x;
        event.button.y = logical_y;
    }
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Places the key after processing the deferred system focus and selecting Slider.
 * @param value Borrowed live scene; not NULL.
 * @param key SDL code arrow key, Page, Home/End or Escape.
 * @return Does not return anything; sets down/up and does not hold the key between frames.
 */
static void key(scene *value, SDL_Keycode key)
{
    SDL_Event event = { 0 };
    CHECK(SDL_SyncWindow(value->native));
    frame(value);
    tkui_focus(value->slider);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = key;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
    frame(value);
}

/**
 * @brief Gets the general current geometry for the target current input.
 * @param value Borrowed live scene; not NULL.
 * @return Common physical geometry; checks for matching with the component's SDL resources.
 */
static tkui_slider_placement geometry(scene *value)
{
    tkui_slider_layout_input input;
    tkui_slider_placement result;
    tkui_sdl_app_slider_layout_input(value->window, value->slider, 0, &input);
    CHECK(tkui_core_slider_layout(&input, &result));
    return result;
}

/**
 * @brief Draws committed resources and reads the actual SDL framebuffer without re-layout.
 * @param value Borrowed live visible scene; not NULL.
 * @return A custom ARGB8888 snapshot for free or NULL if an error is logged.
 */
static uint32_t *pixels(scene *value)
{
    SDL_Surface *surface;
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    uint32_t *result = (uint32_t *)malloc((size_t)width * height * sizeof(*result));
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                 value->app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 value->window) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface(value->native);
    if (!result || !surface || !SDL_LockSurface(surface))
    {
        CHECK(0);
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
 * @brief Checks classic/UTF-8 properties, range and absence of setters/getters events.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; returns a normal horizontal slider without snapping.
 */
static void properties(scene *value)
{
    const tkui_slider_tick classic[] = { { 0, L"left" }, { 50, L"Agjp" }, { 100, L"right" } };
    const wchar_t invalid[] = { (wchar_t)0xd800, 0 };
    const tkui_slider_tick invalid_tick = { 50, invalid };
    char text[16] = "unchanged";
    wchar_t wide[16];
    CHECK(tkui_slider_get_single_step(value->slider) == 1);
    CHECK(tkui_slider_get_page_step(value->slider) == 10);
    CHECK(tkui_slider_get_tracking(value->slider));
    CHECK(tkui_slider_set_steps(value->slider, 0, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_slider_set_steps(value->peer, 1, 10) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_slider_set_orientation(value->slider, (tkui_orientation)100) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_slider_set_tick_interval(value->slider, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_slider_set_ticks(value->slider, classic, 3) == TKUI_OK);
    CHECK(tkui_slider_set_ticks(value->slider, &invalid_tick, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_slider_get_tick_count(value->slider) == 3);
    CHECK(tkui_slider_get_tick_value(value->slider, 1) == 50);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_slider_get_tick_label_utf8(value->slider, 1, text, 2) == 5);
    CHECK(!strcmp(text, "unchanged"));
    CHECK(tkui_slider_get_tick_label_utf8(value->slider, 1, text, sizeof(text)) == 5);
    CHECK(tkui_slider_get_tick_label(value->slider, 1, wide, 16) == 5);
    tkui_set_value(value->slider, 80);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK && tkui_get_value(value->slider) == 80);
    tkui_test_reset_allocations();
    CHECK(!strcmp(text, "Agjp") && !wcscmp(wide, L"Agjp"));
    CHECK(tkui_set_range(value->slider, INT_MIN, INT_MAX) == TKUI_OK);
    tkui_set_value(value->slider, INT_MAX);
    CHECK(tkui_slider_get_position(value->slider) == INT_MAX);
    CHECK(tkui_set_range(value->slider, 0, 100) == TKUI_OK);
    CHECK(tkui_get_value(value->slider) == 100);
    CHECK(tkui_slider_set_ticks_utf8(value->slider, ticks, 3) == TKUI_OK);
    CHECK(tkui_slider_set_tick_placement(value->slider, TKUI_SLIDER_TICKS_BOTH) == TKUI_OK);
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    CHECK(tkui_slider_set_reversed(value->slider, 1) == TKUI_OK);
    CHECK(tkui_slider_set_ticks_utf8(value->slider, ticks, 3) == TKUI_OK);
    CHECK(tkui_slider_set_reversed(value->slider, 0) == TKUI_OK);
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    tkui_set_value(value->slider, 25);
    CHECK(!value->changes && !value->started && !value->completed);
}

/**
 * @brief Removes the saved pointer and transitions before comparing the fixed palette.
 * @param value A live visible scene with input connected; not NULL, ownership does not change.
 * @return Returns nothing; undoes gestures, refreshes hover, and rejects motion.
 */
static void render_idle(scene *value)
{
    CHECK(tkui_sdl_input_cancel_gestures(&value->window->input) == TKUI_SDL_OK);
    value->window->input.pointer_valid = 0;
    CHECK(tkui_sdl_input_refresh(&value->window->input) == TKUI_SDL_OK);
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks the knob and the active track outline in light and dark presets and custom styles.
 * @param value Borrowed live visible scene; not NULL.
 * @return Returns nothing; restores the empty style, enabled, and normal theme.
 * @note Normalizes the hover after real mouse movement before checking normal colors.
 */
static void rendering(scene *value)
{
    tkui_style style = { 0 };
    int preset, dark, enabled, custom;
    {
        tkui_slider_placement metrics = geometry(value);
        /* The real WM pointer position should not choose HC instead of idle. */
        pointer(value,
                SDL_EVENT_MOUSE_MOTION,
                (metrics.knob.left + metrics.knob.right) / 2,
                (metrics.knob.top + metrics.knob.bottom) / 2);
        frame(value);
        CHECK(value->slider->state.hover);
    }
    render_idle(value);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            CHECK(tkui_app_set_preset(value->app,
                                      (tkui_theme_preset)preset,
                                      dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                  TKUI_OK);
            for (custom = 0; custom < 2; ++custom)
            {
                style.override_mask = custom ? TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER : 0;
                style.background = 0x123456;
                style.border = 0xabcdef;
                CHECK(tkui_set_style(value->slider, &style) == TKUI_OK);
                for (enabled = 0; enabled < 2; ++enabled)
                {
                    tkui_slider_placement metrics;
                    uint32_t *actual;
                    tkui_color expected;
                    int x, y, stride = value->window->size.pixel_width;
                    tkui_set_enabled(value->slider, enabled);
                    metrics = geometry(value);
                    actual = pixels(value);
                    expected = !enabled ? value->app->state.effective_theme.disabled
                               : custom ? style.background
                               : dark   ? value->app->state.effective_theme.text
                                        : value->app->state.effective_theme.surface_raised;
                    x = (metrics.knob.left + metrics.knob.right) / 2;
                    y = (metrics.knob.top + metrics.knob.bottom) / 2;
                    CHECK(actual && (actual[(size_t)y * stride + x] & 0xffffff) == expected);
                    if (actual && metrics.center - metrics.track.left > metrics.diameter)
                    {
                        /* Sample the straight outline before the knob and away from the cap. */
                        x = metrics.track.left + (metrics.center - metrics.track.left) / 2;
                        y = metrics.track.top;
                        expected = custom ? style.border
                                          : value->app->state.effective_theme.control_border;
                        CHECK((actual[(size_t)y * stride + x] & 0xffffff) == expected);
                    }
                    free(actual);
                }
            }
        }
    }
    tkui_set_enabled(value->slider, 1);
    value->app->state.high_contrast = 1;
    CHECK(tkui_sdl_app_text_stage(value->window, &value->app->state.effective_theme, 1) == TKUI_OK);
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    tkui_sdl_app_text_finish(value->window, 1);
    {
        tkui_slider_placement metrics = geometry(value);
        uint32_t *actual = pixels(value);
        int x = (metrics.knob.left + metrics.knob.right) / 2;
        int y = (metrics.knob.top + metrics.knob.bottom) / 2;
        CHECK(actual && (actual[(size_t)y * value->window->size.pixel_width + x] & 0xffffff) ==
                            value->app->state.effective_theme.accent);
        free(actual);
    }
    value->app->state.high_contrast = 0;
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->slider, &style) == TKUI_OK);
    CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
}

/**
 * @brief Checks DPI, fonts, padding and compact areas with two partial redrawings.
 * @param value Borrowed live visible scene; not NULL.
 * @return Returns nothing; restores scale, layout, style, and orientation.
 */
static void scales(scene *value)
{
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    float original_scale = value->window->size.display_scale;
    tkui_layout original_layout = value->slider->state.layout, layout = original_layout;
    tkui_style style = { 0 };
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    size_t bytes = (size_t)width * height * sizeof(uint32_t);
    uint32_t *full = (uint32_t *)calloc((size_t)width * height, sizeof(uint32_t));
    uint32_t *partial = (uint32_t *)calloc((size_t)width * height, sizeof(uint32_t));
    int dpi, vertical;
    size_t size, padding;
    CHECK(full && partial);
    if (!full || !partial)
    {
        free(full);
        free(partial);
        return;
    }
    layout.height = 80;
    CHECK(tkui_set_layout(value->slider, &layout) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    for (dpi = 0; dpi < 2; ++dpi)
    {
        value->window->size.display_scale = original_scale * (dpi ? 1.5f : 1.0f);
        for (size = 0; size < sizeof(sizes) / sizeof(*sizes); ++size)
        {
            style.font_size = sizes[size];
            for (padding = 0; padding < sizeof(paddings) / sizeof(*paddings); ++padding)
            {
                style.padding = paddings[padding];
                CHECK(tkui_set_style(value->slider, &style) == TKUI_OK);
                for (vertical = 0; vertical < 2; ++vertical)
                {
                    tkui_raster_surface surface = { 0 };
                    CHECK(tkui_slider_set_orientation(value->slider,
                                                      vertical ? TKUI_VERTICAL : TKUI_HORIZONTAL) ==
                          TKUI_OK);
                    memset(full, 0, bytes);
                    memset(partial, 0, bytes);
                    surface.width = width;
                    surface.height = height;
                    surface.stride_pixels = width;
                    surface.alpha = 0xff000000;
                    surface.clip.right = width;
                    surface.clip.bottom = height;
                    surface.pixels = full;
                    CHECK(tkui_sdl_app_slider_draw(&surface,
                                                   value->window,
                                                   value->slider,
                                                   value->app->state.effective_theme.background,
                                                   0) == TKUI_SDL_OK);
                    surface.pixels = partial;
                    surface.clip.right = width / 2;
                    CHECK(tkui_sdl_app_slider_draw(&surface,
                                                   value->window,
                                                   value->slider,
                                                   value->app->state.effective_theme.background,
                                                   0) == TKUI_SDL_OK);
                    surface.clip.left = width / 2;
                    surface.clip.right = width;
                    CHECK(tkui_sdl_app_slider_draw(&surface,
                                                   value->window,
                                                   value->slider,
                                                   value->app->state.effective_theme.background,
                                                   0) == TKUI_SDL_OK);
                    CHECK(!memcmp(full, partial, bytes));
                }
            }
        }
    }
    value->window->size.display_scale = original_scale;
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->slider, &style) == TKUI_OK);
    CHECK(tkui_set_layout(value->slider, &original_layout) == TKUI_OK);
    CHECK(tkui_slider_set_orientation(value->slider, TKUI_HORIZONTAL) == TKUI_OK);
    free(full);
    free(partial);
}

/**
 * @brief Checks the overall hover/pressed deadlines and the absence of deadline after hide/disable.
 * @param value Borrowed live visible scene; not NULL.
 * @return Returns nothing; returns disabled animation and reset states.
 */
static void motion(scene *value)
{
    uint64_t now = tkui_sdl_ticks(), deadline = UINT64_MAX;
    value->app->state.animate_controls = 1;
    value->slider->state.hover = 0;
    value->slider->state.pressed = 0;
    tkui_sdl_app_motion_reset(value->window);
    value->slider->state.hover = 1;
    CHECK(tkui_sdl_app_motion_update(value->slider, (uint32_t)now));
    CHECK(value->slider->state.hover_motion.duration == 120);
    CHECK(tkui_sdl_app_motion_frame(value->window, now, &deadline) == TKUI_OK);
    CHECK(deadline > now && deadline != UINT64_MAX);
    value->slider->state.pressed = 1;
    CHECK(tkui_sdl_app_motion_update(value->slider, (uint32_t)(now + 20)));
    CHECK(value->slider->state.press_motion.duration == 85);
    tkui_set_visible(value->slider, 0);
    CHECK(!value->slider->state.hover_motion.duration &&
          !value->slider->state.press_motion.duration);
    tkui_set_visible(value->slider, 1);
    value->slider->state.hover = 1;
    tkui_sdl_app_motion_update(value->slider, (uint32_t)now);
    tkui_set_enabled(value->slider, 0);
    CHECK(!value->slider->state.hover_motion.duration &&
          !value->slider->state.press_motion.duration);
    tkui_set_enabled(value->slider, 1);
    value->slider->state.hover = 0;
    value->slider->state.pressed = 0;
    value->app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks every OOM factory without spending ID and publishing partial Slider.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; the temporary window always closes, no partial resources.
 */
static void factory(scene *value)
{
    int attempt, success = 0;
    for (attempt = 0; attempt < 128 && !success; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "slider factory", 200, 100);
        tkui_widget_id id = value->app->state.last_widget_id;
        size_t live = tkui_test_live_allocations();
        tkui_widget *slider;
        tkui_test_fail_allocations_after(attempt);
        slider = tkui_slider(window, 150);
        tkui_test_reset_allocations();
        if (!slider)
        {
            CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
            CHECK(value->app->state.last_widget_id == id && tkui_test_live_allocations() == live);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
        else
        {
            success = 1;
            CHECK(tkui_get_value(slider) == 100 && tkui_slider_get_position(slider) == 100);
            CHECK(tkui_get_focus_policy(slider) == TKUI_FOCUS_STRONG);
        }
        tkui_window_destroy(window);
    }
    CHECK(success);
}

/**
 * @brief Checks for failures of public Slider operations from a foreign SDL stream.
 * @param context The borrowed scene before the end of SDL_WaitThread; not NULL.
 * @return Zero; all attempts should return THREAD without access to the UI model/resources.
 */
static int SDLCALL worker(void *context)
{
    scene *value = (scene *)context;
    CHECK(tkui_slider_set_steps(value->slider, 2, 20) == TKUI_ERROR_THREAD);
    CHECK(tkui_slider_set_orientation(value->slider, TKUI_VERTICAL) == TKUI_ERROR_THREAD);
    CHECK(tkui_slider_set_ticks_utf8(value->slider, ticks, 3) == TKUI_ERROR_THREAD);
    CHECK(tkui_set_range(value->slider, 0, 200) == TKUI_ERROR_THREAD);
    CHECK(tkui_slider_get_tick_count(value->slider) == 0);
    CHECK(tkui_slider_get_tick_label_utf8(value->slider, 0, NULL, 0) == 0);
    return 0;
}

/**
 * @brief Performs one geometric transaction for a deterministic OOM sweep.
 * @param value Borrowed live scene; not NULL.
 * @param operation 0 ticks, 1 range, 2 orientation, 3 placement, 4 style.
 * @return The status of the operation; no user events are being created.
 */
static tkui_status change(scene *value, int operation)
{
    const tkui_slider_tick_utf8 replacement[] = { { 0, "Agy replacement" },
                                                  { 100, "END replacement" } };
    tkui_style style = { 0 };
    switch (operation)
    {
        case 0:
            return tkui_slider_set_ticks_utf8(value->slider, replacement, 2);
        case 1:
            return tkui_set_range(value->slider, -50, 200);
        case 2:
            return tkui_slider_set_orientation(value->slider, TKUI_VERTICAL);
        case 3:
            return tkui_slider_set_tick_placement(value->slider, TKUI_SLIDER_TICKS_BEFORE);
        default:
            style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
            style.font_size = 21;
            style.padding = 7;
            return tkui_set_style(value->slider, &style);
    }
}

/**
 * @brief Tests each memory failure with model/view/font, neighbors and actual frame saved.
 * @param value Borrowed live visible scene; not NULL.
 * @return Returns nothing; restores the initial settings after each type of operation.
 */
static void transactions(scene *value)
{
    int operation;
    for (operation = 0; operation < 5; ++operation)
    {
        tkui_style empty = { 0 };
        tkui_slider_state previous = value->slider->state.slider;
        tkui_core_rect peer = value->peer->state.layout_bounds;
        tkui_slider_view *view = value->slider->slider->view;
        tkui_text_font *font = value->slider->slider->font;
        uint32_t *before = pixels(value);
        size_t bytes = (size_t)value->window->size.pixel_width * value->window->size.pixel_height *
                       sizeof(uint32_t);
        size_t live = tkui_test_live_allocations();
        int attempt, success = 0;
        for (attempt = 0; attempt < 512; ++attempt)
        {
            tkui_status status;
            uint32_t *after;
            tkui_test_fail_allocations_after(attempt);
            status = change(value, operation);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(!memcmp(&previous, &value->slider->state.slider, sizeof(previous)));
            CHECK(tkui_get_minimum(value->slider) == 0 && tkui_get_maximum(value->slider) == 100);
            CHECK(value->slider->slider->view == view && value->slider->slider->font == font);
            CHECK(!memcmp(&peer, &value->peer->state.layout_bounds, sizeof(peer)));
            after = pixels(value);
            CHECK(before && after && !memcmp(before, after, bytes));
            free(after);
        }
        CHECK(success);
        free(before);
        CHECK(tkui_slider_set_ticks_utf8(value->slider, ticks, 3) == TKUI_OK);
        CHECK(tkui_set_range(value->slider, 0, 100) == TKUI_OK);
        CHECK(tkui_slider_set_orientation(value->slider, TKUI_HORIZONTAL) == TKUI_OK);
        CHECK(tkui_slider_set_tick_placement(value->slider, TKUI_SLIDER_TICKS_BOTH) == TKUI_OK);
        CHECK(tkui_set_style(value->slider, &empty) == TKUI_OK);
    }
    CHECK(!value->changes && !value->started && !value->completed);
}

/**
 * @brief Checks arrows/Page, immediate/deferred drag, Escape and undo when disable.
 * @param value Borrowed live visible scene; not NULL.
 * @return Returns nothing; the last CHANGE closes the window for checking the lifetime guard.
 */
static void input(scene *value)
{
    tkui_slider_placement metrics;
    int y, started, completed, changes;
    CHECK(tkui_slider_set_ticks_utf8(value->slider, NULL, 0) == TKUI_OK);
    CHECK(tkui_slider_set_tick_placement(value->slider, TKUI_SLIDER_TICKS_NONE) == TKUI_OK);
    tkui_focus(value->slider);
    tkui_set_value(value->slider, 50);
    key(value, SDLK_RIGHT);
    CHECK(tkui_get_value(value->slider) == 51);
    key(value, SDLK_PAGEUP);
    CHECK(tkui_get_value(value->slider) == 61);
    CHECK(tkui_slider_set_reversed(value->slider, 1) == TKUI_OK);
    key(value, SDLK_RIGHT);
    CHECK(tkui_get_value(value->slider) == 60);
    key(value, SDLK_HOME);
    CHECK(tkui_get_value(value->slider) == 0);
    key(value, SDLK_END);
    CHECK(tkui_get_value(value->slider) == 100);
    CHECK(tkui_slider_set_reversed(value->slider, 0) == TKUI_OK);
    CHECK(tkui_slider_set_tracking(value->slider, 0) == TKUI_OK);
    tkui_set_value(value->slider, 25);
    metrics = geometry(value);
    y = (metrics.knob.top + metrics.knob.bottom) / 2;
    changes = value->changes;
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, metrics.center, y);
    frame(value);
    CHECK(tkui_slider_get_dragging(value->slider));
    pointer(value, SDL_EVENT_MOUSE_MOTION, metrics.axis_end, y);
    frame(value);
    CHECK(tkui_get_value(value->slider) == 25 && tkui_slider_get_position(value->slider) == 100);
    CHECK(value->changes == changes && value->delta > 0);
    CHECK(tkui_set_range(value->slider, 0, 100) == TKUI_OK);
    CHECK(tkui_slider_get_position(value->slider) == 100);
    CHECK(tkui_set_range(value->slider, 0, 80) == TKUI_OK);
    CHECK(tkui_get_value(value->slider) == 25 && tkui_slider_get_position(value->slider) == 80);
    CHECK(tkui_set_range(value->slider, 0, 100) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    tkui_set_value(value->slider, 25);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_slider_get_position(value->slider) == 25 && value->changes == changes);
    pointer(value, SDL_EVENT_MOUSE_MOTION, metrics.axis_end, y);
    frame(value);
    CHECK(tkui_slider_get_position(value->slider) == 100);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, metrics.axis_end, y);
    frame(value);
    CHECK(!tkui_slider_get_dragging(value->slider) && !value->window->input.captured);
    CHECK(tkui_get_value(value->slider) == 100 && value->changes == changes + 1);
    CHECK(value->started == 1 && value->completed == 1 && !value->clicks);
    CHECK(tkui_on_event(value->slider, receive_classic, value, NULL) == TKUI_OK);
    tkui_set_value(value->slider, 25);
    metrics = geometry(value);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, metrics.center, y);
    pointer(value, SDL_EVENT_MOUSE_MOTION, metrics.axis_end, y);
    frame(value);
    key(value, SDLK_ESCAPE);
    CHECK(!tkui_slider_get_dragging(value->slider) && !value->window->input.captured);
    CHECK(tkui_get_value(value->slider) == 25 && tkui_slider_get_position(value->slider) == 25);
    CHECK(value->cancelled == 1);
    CHECK(tkui_on_event_utf8(value->slider, receive, value, NULL) == TKUI_OK);
    started = value->started;
    completed = value->completed;
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, metrics.center, y);
    frame(value);
    CHECK(value->started == started + 1);
    tkui_set_enabled(value->slider, 0);
    CHECK(!tkui_slider_get_dragging(value->slider) && value->completed == completed + 1);
    CHECK(value->cancelled == 2);
    tkui_set_enabled(value->slider, 1);
    CHECK(tkui_slider_set_tracking(value->slider, 1) == TKUI_OK);
    value->close_on_change = 1;
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, metrics.axis_end, y);
    frame(value);
    CHECK(value->window->state.dead && !value->window->native && !value->window->canvas);
}

/**
 * @brief Checks the public SDL Slider and releases all its own resources.
 * @return 0 for success; 1 for property, input, rollback, renderer or lifetime error.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    int count;
    size_t live = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public Slider", 600, 400);
    value.slider = tkui_slider(value.window, 25);
    value.peer = tkui_button_utf8(value.window, "Neighbor Agy");
    CHECK(value.window && value.slider && value.peer);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.slider && value.peer && value.native)
    {
        CHECK(tkui_on_event_utf8(value.slider, receive, &value, NULL) == TKUI_OK);
        factory(&value);
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        value.app->state.animate_controls = 0;
        tkui_sdl_app_motion_reset(value.window);
        properties(&value);
        {
            SDL_Thread *thread = SDL_CreateThread(worker, "slider thread", &value);
            CHECK(thread);
            if (thread)
            {
                SDL_WaitThread(thread, NULL);
            }
        }
        transactions(&value);
        rendering(&value);
        scales(&value);
        motion(&value);
        input(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
