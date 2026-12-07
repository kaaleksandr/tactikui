/** @file test_sdl_app_splitter.c @brief Geometry, input, rollback and drawing SDL Splitter. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_splitter_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/** @brief Borrowing nodes belong to the app; counters experience callbacks. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *splitter, *first, *second, *peer;
    SDL_Window *native;
    int started, delta, completed, cancelled, changes, action;
    int partial_frames; /**< Number of partial frame checks during movement and release. */
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression A static expression, not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases failures and prints diagnostics.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Processes the current SDL queue until quit, without closing the window.
 * @param value Live UI thread scene, not NULL.
 * @return Returns nothing; checks the event/layout/render loop.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(value->app) == 0);
}

/**
 * @brief Counts events and checks the validity of reentry from the user callback.
 * @param event Borrowed UTF-8 snapshot, not NULL.
 * @param context The borrowed scene before the app is destroyed is not NULL.
 * @return Nothing returned; action=1 changes properties, action=2 closes the window on CHANGE.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    CHECK(value->app->state.dispatch_depth > 0);
    CHECK(event->source == value->splitter && !event->text && event->index == -1);
    if (event->type == TKUI_SPLITTER_DRAG_STARTED)
    {
        ++value->started;
        CHECK(value->splitter->splitter.dragging);
    }
    else if (event->type == TKUI_SPLITTER_DRAG_DELTA)
    {
        ++value->delta;
        CHECK(value->splitter->splitter.dragging);
        CHECK(event->value == tkui_splitter_get_actual_position(value->splitter));
    }
    else if (event->type == TKUI_SPLITTER_DRAG_COMPLETED)
    {
        ++value->completed;
        value->cancelled += event->cancel;
        CHECK(!value->splitter->splitter.dragging);
        CHECK(!value->window->input.captured);
    }
    else if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
        CHECK(event->value == tkui_splitter_get_actual_position(value->splitter));
        if (value->action == 1)
        {
            CHECK(tkui_splitter_set_position(value->splitter, 90) == TKUI_OK);
        }
        else if (value->action == 2)
        {
            tkui_window_destroy(value->window);
        }
    }
    else
    {
        CHECK(event->type != TKUI_CLICK);
    }
}

/**
 * @brief Checks classic for delivery of the same numeric events and output cancel.
 * @param event Borrowed classic snapshot without strings, not NULL.
 * @param context Borrowed scene, not NULL.
 * @return Returns nothing; reuses the handler's UTF-8 checks.
 */
static void receive_classic(tkui_event *event, void *context)
{
    tkui_event_utf8 converted = { 0 };
    converted.type = event->type;
    converted.source = event->source;
    converted.index = event->index;
    converted.value = event->value;
    converted.cancel = event->cancel;
    receive(&converted, context);
}

/**
 * @brief Puts the snapshot pointer in the real queue, translating the physical coordinates.
 * @param value Live scene, not NULL.
 * @param type MOUSE_MOTION or MOUSE_BUTTON_DOWN/UP.
 * @param x The physical coordinate of the client, cross-border is allowed.
 * @param y The physical coordinate of the client.
 * @return Returns nothing; ownership of the event is passed to SDL.
 */
static void pointer(scene *value, Uint32 type, int x, int y)
{
    SDL_Event event = { 0 };
    float lx = (float)x * value->window->size.width / value->window->size.pixel_width;
    float ly = (float)y * value->window->size.height / value->window->size.pixel_height;
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
    {
        event.motion.windowID = SDL_GetWindowID(value->native);
        event.motion.x = lx;
        event.motion.y = ly;
    }
    else
    {
        event.button.windowID = SDL_GetWindowID(value->native);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = 1;
        event.button.x = lx;
        event.button.y = ly;
    }
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Passes down/up pair after processing system focus events.
 * @param value A live scene with a visible window, not NULL.
 * @param code SDL key code.
 * @param shift A non-zero value includes Shift for step 10 DIP.
 * @return Returns nothing; checks the public focus of the Splitter and finishes the frame.
 */
static void key(scene *value, SDL_Keycode code, int shift)
{
    SDL_Event event = { 0 };
    CHECK(SDL_SyncWindow(value->native));
    frame(value);
    tkui_focus(value->splitter);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = code;
    event.key.mod = shift ? SDL_KMOD_SHIFT : 0;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
    frame(value);
}

/**
 * @brief Checks the factory for all memory failures, two panel limit and hidden slots.
 * @param value Live scene, not NULL; temporary window destroyed inside.
 * @return Nothing returned; factory does not use ID and resources when failing.
 */
static void factories(scene *value)
{
    tkui_window *window = tkui_window_create_utf8(value->app, "splitter factory", 300, 180);
    int attempt, success = 0;
    CHECK(!tkui_splitter(window, (tkui_orientation)100));
    for (attempt = 0; attempt < 512 && !success; ++attempt)
    {
        size_t live = tkui_test_live_allocations();
        uint64_t id = value->app->state.last_widget_id;
        tkui_widget *splitter;
        tkui_test_fail_allocations_after(attempt);
        splitter = tkui_splitter(window, TKUI_VERTICAL);
        tkui_test_reset_allocations();
        if (splitter)
        {
            tkui_widget *first = tkui_column_layout(splitter);
            tkui_widget *second = tkui_row_layout(splitter);
            success = 1;
            CHECK(first && second);
            CHECK(tkui_splitter_get_orientation(splitter) == TKUI_VERTICAL);
            CHECK(tkui_splitter_get_position(splitter) == TKUI_AUTO);
            CHECK(tkui_splitter_get_thickness(splitter) == 8);
            tkui_set_visible(first, 0);
            CHECK(!tkui_label_utf8(splitter, "third"));
            CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_ARGUMENT);
        }
        else
        {
            CHECK(tkui_test_live_allocations() == live);
            CHECK(value->app->state.last_widget_id == id);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
    }
    CHECK(success);
    tkui_window_destroy(window);
}

/**
 * @brief Checks geometry, DPI, rebound setters and saving text resources outside panels.
 * @param value A live scene with two panels, not NULL.
 * @return Returns nothing; returns the horizontal axis, scale 1, and AUTO position.
 */
static void geometry(scene *value)
{
    tkui_splitter_layout metrics;
    tkui_core_rect bounds;
    tkui_caption_view *peer_view;
    int orientation, attempt, success = 0;
    CHECK(tkui_splitter_set_thickness(value->splitter, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_FILL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_splitter_set_minimum_sizes(value->splitter, -1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_splitter_set_orientation(value->peer, TKUI_VERTICAL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_focus_policy(value->splitter, TKUI_FOCUS_NONE) == TKUI_OK);
    CHECK(tkui_set_focus_policy(value->splitter, TKUI_FOCUS_STRONG) == TKUI_OK);
    CHECK(tkui_splitter_get_minimum_size(value->splitter, 3) == 0);
    CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_ARGUMENT);
    for (orientation = 0; orientation < 2; ++orientation)
    {
        CHECK(tkui_splitter_set_orientation(
                  value->splitter, orientation ? TKUI_VERTICAL : TKUI_HORIZONTAL) == TKUI_OK);
        CHECK(tkui_splitter_set_minimum_sizes(value->splitter, 30, 40) == TKUI_OK);
        CHECK(tkui_splitter_set_position(value->splitter, 0) == TKUI_OK);
        CHECK(tkui_splitter_get_actual_position(value->splitter) == 30);
        CHECK(tkui_splitter_set_position(value->splitter, 32767) == TKUI_OK);
        CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) ==
              TKUI_OK);
        CHECK(metrics.position == metrics.maximum);
        CHECK(!memcmp(&metrics.panes[0], &value->first->state.layout_bounds, sizeof(bounds)));
        CHECK(!memcmp(&metrics.panes[1], &value->second->state.layout_bounds, sizeof(bounds)));
        tkui_set_visible(value->first, 0);
        CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) ==
              TKUI_OK);
        CHECK(metrics.count == 1);
        CHECK(!memcmp(&metrics.content, &value->second->state.layout_bounds, sizeof(bounds)));
        tkui_set_visible(value->first, 1);
    }
    CHECK(tkui_splitter_set_orientation(value->splitter, TKUI_HORIZONTAL) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, 80) == TKUI_OK);
    bounds = value->first->state.layout_bounds;
    peer_view = value->peer->button->view;
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_status status;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(attempt);
        status = tkui_splitter_set_position(value->splitter, 120);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_splitter_get_position(value->splitter) == 80);
            CHECK(!memcmp(&bounds, &value->first->state.layout_bounds, sizeof(bounds)));
            CHECK(tkui_test_live_allocations() == live);
        }
        CHECK(value->peer->button->view == peer_view);
    }
    CHECK(success && !value->changes);
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    CHECK(tkui_splitter_set_thickness(value->splitter, 12) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_AUTO) == TKUI_OK);
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    value->window->size.display_scale = 1.25f;
    CHECK(tkui_splitter_set_position(value->splitter, 80) == TKUI_OK);
    CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) == TKUI_OK);
    CHECK(metrics.position == 100 && tkui_splitter_get_actual_position(value->splitter) == 80);
    value->window->size.display_scale = 1;
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_AUTO) == TKUI_OK);
}

/**
 * @brief Tests whether the new AUTO height is spread to neighbors when moving text in the panel.
 * @param value A live scene with a horizontal divider and a button under it, not NULL.
 * @return Returns nothing. Restores the previous settings and the automatic position.
 */
static void wrapped_height(scene *value)
{
    tkui_layout original = tkui_get_layout(value->splitter);
    tkui_layout automatic = original;
    tkui_core_rect wide, narrow, neighbor;
    int previous_top;

    automatic.height = TKUI_AUTO;
    CHECK(tkui_set_layout(value->splitter, &automatic) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, 220) == TKUI_OK);
    wide = value->splitter->state.layout_bounds;
    previous_top = value->peer->state.layout_bounds.top;
    CHECK(tkui_splitter_set_position(value->splitter, 40) == TKUI_OK);
    narrow = value->splitter->state.layout_bounds;
    neighbor = value->peer->state.layout_bounds;
    CHECK(narrow.bottom - narrow.top > wide.bottom - wide.top);
    CHECK(neighbor.top > previous_top);

    /* The full layout should give the same height and the same offset of the neighboring button. */
    tkui_window_update_layout(value->window);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    CHECK(!memcmp(&narrow, &value->splitter->state.layout_bounds, sizeof(narrow)));
    CHECK(!memcmp(&neighbor, &value->peer->state.layout_bounds, sizeof(neighbor)));
    CHECK(tkui_set_layout(value->splitter, &original) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_AUTO) == TKUI_OK);
}

/**
 * @brief Checks the disappearance of the scroll bar when its own width prevents moving.
 * @param value Live scene with UI thread application, not NULL. Test owns a separate window.
 * @return Checks both viewport widths and releases the temporary scene.
 */
static void scroll_wrap(scene *value)
{
    tkui_window *window = tkui_window_create_utf8(value->app, "wrapped viewport", 380, 220);
    tkui_widget *scroll = tkui_scroll_view(window);
    tkui_widget *splitter = tkui_splitter(scroll, TKUI_HORIZONTAL);
    tkui_widget *first = tkui_label_utf8(splitter, "");
    tkui_widget *second = tkui_label_utf8(splitter, "l l l l l l");
    tkui_layout viewport = tkui_layout_default();
    tkui_splitter_layout metrics;
    tkui_core_rect final_bounds;
    int single_height, fit;
    CHECK(window && scroll && splitter && first && second);
    if (window && scroll && splitter && first && second)
    {
        viewport.width = 300;
        viewport.height = 120;
        CHECK(tkui_set_layout(scroll, &viewport) == TKUI_OK);
        CHECK(tkui_scroll_view_set_axes(scroll, 0, 1) == TKUI_OK);
        CHECK(tkui_splitter_set_position(splitter, 0) == TKUI_OK);
        CHECK(tkui_sdl_app_splitter_metrics(splitter, window, &metrics, NULL) == TKUI_OK);
        single_height = splitter->state.desired_h;
        viewport.height = (int)(single_height / window->size.display_scale) + 2;
        CHECK(tkui_set_layout(scroll, &viewport) == TKUI_OK);

        /* In full width for one row remains a reserve of 2 DIP, already vertical strip. */
        fit = (int)((metrics.maximum - second->state.desired_w) / window->size.display_scale) - 2;
        CHECK(fit > 0);
        CHECK(tkui_splitter_set_position(splitter, fit + 10) == TKUI_OK);
        CHECK((scroll->scroll.bars & 2) && splitter->state.desired_h > single_height);
        /* Even a 10 DIP increase will not fit text as long as the stripe takes up part of the width. */
        CHECK(second->state.layout_bounds.right - second->state.layout_bounds.left +
                  tkui_sdl_app_px(window, 10) <
              second->state.desired_w);
        CHECK(tkui_splitter_set_position(splitter, fit) == TKUI_OK);
        CHECK(!scroll->scroll.bars && splitter->state.desired_h == single_height);
        final_bounds = second->state.layout_bounds;
        tkui_window_update_layout(window);
        CHECK(!scroll->scroll.bars);
        CHECK(!memcmp(&final_bounds, &second->state.layout_bounds, sizeof(final_bounds)));
    }
    tkui_window_destroy(window);
}

/**
 * @brief Checks the pattern of all presets, dirty clip, custom style and high contrast.
 * @param value A live scene with two panels, not NULL.
 * @return Returns nothing; buffers are released, animation is disabled for accurate comparison.
 */
static void rendering(scene *value)
{
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    size_t bytes = (size_t)width * height * sizeof(uint32_t);
    uint32_t *pixels = (uint32_t *)malloc(bytes), *reference = (uint32_t *)malloc(bytes);
    tkui_raster_surface surface = { 0 };
    tkui_style style = { 0 };
    int preset, mode, disabled, orientation;
    CHECK(pixels && reference);
    if (!pixels || !reference)
    {
        free(pixels);
        free(reference);
        return;
    }
    surface.pixels = pixels;
    surface.width = surface.stride_pixels = width;
    surface.height = height;
    surface.alpha = 0xff000000;
    value->app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value->window);
    for (orientation = 0; orientation < 2; ++orientation)
    {
        CHECK(tkui_splitter_set_orientation(
                  value->splitter, orientation ? TKUI_VERTICAL : TKUI_HORIZONTAL) == TKUI_OK);
        for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
            {
                CHECK(tkui_app_set_preset(
                          value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
                for (disabled = 0; disabled < 2; ++disabled)
                {
                    tkui_splitter_layout metrics;
                    int x, y;
                    tkui_set_enabled(value->splitter, !disabled);
                    surface.clip = value->window->state.layout_bounds;
                    CHECK(tkui_raster_fill(&surface, value->app->state.effective_theme.background));
                    CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
                    memcpy(reference, pixels, bytes);
                    CHECK(tkui_sdl_app_splitter_metrics(
                              value->splitter, value->window, &metrics, NULL) == TKUI_OK);
                    x = (metrics.handle.left + metrics.handle.right) / 2;
                    y = (metrics.handle.top + metrics.handle.bottom) / 2;
                    CHECK((pixels[y * width + x] & 0xffffff) !=
                          value->app->state.effective_theme.background);
                    surface.clip.left = x - 1;
                    surface.clip.right = x + 1;
                    CHECK(tkui_raster_fill(&surface, value->app->state.effective_theme.background));
                    CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
                    CHECK(!memcmp(reference, pixels, bytes));
                }
            }
        }
    }
    CHECK(tkui_splitter_set_orientation(value->splitter, TKUI_HORIZONTAL) == TKUI_OK);
    tkui_set_enabled(value->splitter, 1);
    style.override_mask = TKUI_STYLE_TEXT | TKUI_STYLE_BACKGROUND | TKUI_STYLE_RADIUS;
    style.text = 0xff00ff;
    style.background = 0x123456;
    style.radius = 5;
    CHECK(tkui_set_style(value->splitter, &style) == TKUI_OK);
    {
        tkui_splitter_layout metrics;
        tkui_system_preferences preferences;
        int x, y;
        CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) ==
              TKUI_OK);
        x = (metrics.handle.left + metrics.handle.right) / 2;
        y = (metrics.handle.top + metrics.handle.bottom) / 2;
        surface.clip = value->window->state.layout_bounds;
        value->window->input.focused = 0;
        CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
        CHECK((pixels[y * width + x] & 0xffffff) == style.text);
        tkui_system_preferences_init(&preferences);
        preferences.high_contrast = 1;
        preferences.window = 0;
        preferences.text = 0xffffff;
        CHECK(tkui_system_effective_theme(&value->app->state.theme,
                                          &preferences,
                                          &value->app->state.effective_theme) == TKUI_OK);
        value->app->state.high_contrast = 1;
        CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
        CHECK((pixels[y * width + x] & 0xffffff) != style.text);
        value->app->state.high_contrast = 0;
    }
    free(pixels);
    free(reference);
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->splitter, &style) == TKUI_OK);
    CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
}

/**
 * @brief Checks Splitter transitions from neutral state and removal of channels when hide/disable.
 * @param value Live visible scene, not NULL.
 * @return Returns nothing; returns disabled animation without active channels.
 */
static void motion(scene *value)
{
    tkui_widget *node = value->splitter;
    value->app->state.animate_controls = 1;
    /* Native cursor could already give hover: reset locks the current value, not reset it. */
    node->state.hover = node->state.pressed = 0;
    tkui_sdl_app_motion_reset(value->window);
    node->state.hover = 1;
    tkui_sdl_app_motion_update(node, 1000);
    CHECK(node->state.hover_motion.duration == 120);
    node->state.pressed = 1;
    tkui_sdl_app_motion_update(node, 1060);
    CHECK(node->state.press_motion.duration == 85);
    CHECK(tkui_motion_sample(&node->state.hover_motion, 1060) > 0);
    node->state.hover = 0;
    tkui_sdl_app_motion_update(node, 1060);
    CHECK(node->state.hover_motion.from > 0 && node->state.hover_motion.target == 0);
    tkui_set_enabled(node, 0);
    CHECK(!node->state.hover_motion.duration && !node->state.press_motion.duration);
    tkui_set_enabled(node, 1);
    node->state.hover = 1;
    tkui_sdl_app_motion_update(node, 2000);
    tkui_set_visible(node, 0);
    CHECK(!node->state.hover_motion.duration && !node->state.press_motion.duration);
    tkui_set_visible(node, 1);
    value->app->state.animate_controls = 0;
    node->state.hover = node->state.pressed = 0;
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Compares the buffer after redrawing panels or dropping a handle with the full drawing.
 * @param surface The borrowed framebuffer canvas with the actual dirty clip, not NULL.
 * @param context Borrowed visible scene with stopped transitions, not NULL.
 * @return SDL_OK when rendering is successful or buffer selection or rendering is not successful.
 */
static tkui_sdl_status compare_drag_frame(tkui_raster_surface *surface, void *context)
{
    scene *value = (scene *)context;
    tkui_core_rect dirty = value->splitter->state.layout_bounds;
    tkui_raster_surface reference = *surface;
    size_t bytes = surface->stride_pixels * surface->height * sizeof(*surface->pixels);
    tkui_sdl_status status;

    ++value->partial_frames;
    if (!value->splitter->splitter.dragging)
    {
        tkui_splitter_layout layout;
        if (tkui_sdl_app_splitter_metrics(value->splitter, value->window, &layout, NULL) != TKUI_OK)
        {
            return TKUI_SDL_ARGUMENT;
        }
        dirty = layout.handle;
    }
    CHECK(surface->clip.left >= dirty.left && surface->clip.right <= dirty.right &&
          surface->clip.top >= dirty.top && surface->clip.bottom <= dirty.bottom);
    status = tkui_sdl_app_text_draw(surface, value->window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }

    reference.pixels = (uint32_t *)malloc(bytes);
    if (!reference.pixels)
    {
        return TKUI_SDL_MEMORY;
    }
    reference.clip = value->window->state.layout_bounds;
    CHECK(tkui_raster_fill(&reference, value->app->state.effective_theme.background));
    status = tkui_sdl_app_text_draw(&reference, value->window);
    if (status == TKUI_SDL_OK)
    {
        CHECK(!memcmp(surface->pixels, reference.pixels, bytes));
    }
    free(reference.pixels);
    return status;
}

/**
 * @brief Passes one event to the active gesture and checks the actual redrawn area.
 * @param value Borrowed visible scene with handle captured, not NULL.
 * @param type Move the cursor or release the left button.
 * @param x The horizontal physical coordinate of the pointer in the window.
 * @param y The vertical physical coordinate of the pointer in the window.
 * @return Refreshes the gesture and checks that the canvas has prepared one frame.
 */
static void check_pointer_frame(scene *value, tkui_sdl_event_type type, int x, int y)
{
    tkui_sdl_event event = { 0 };
    int previous_frames = value->partial_frames;
    tkui_color background = value->app->state.effective_theme.background;
    event.window = value->window->native;
    event.type = type;
    event.button = type == TKUI_SDL_EVENT_POINTER_UP ? TKUI_SDL_BUTTON_LEFT : 0;
    event.x = (float)x * value->window->size.width / value->window->size.pixel_width;
    event.y = (float)y * value->window->size.height / value->window->size.pixel_height;

    /* Compare one state moment. The new app_run would overread the system animation settings. */
    value->app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value->window);
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(
              value->window->canvas, background, tkui_sdl_app_text_draw, value->window) ==
          TKUI_SDL_OK);
    CHECK(tkui_sdl_input_handle(&value->window->input, &event) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas, background, compare_drag_frame, value) ==
          TKUI_SDL_OK);
    CHECK(value->partial_frames == previous_frames + 1);
}

/**
 * @brief Tests keystrokes, drag, re-coordinate, redrawing and undo from callback.
 * @param value Live visible scene with real window, not NULL.
 * @return Returns nothing; at the end, the window is logically closed and the SDL resources are released.
 */
static void input(scene *value)
{
    tkui_splitter_layout metrics;
    tkui_caption_view *peer_view;
    int x, y, before, completed, delta;
    CHECK(tkui_on_event_utf8(value->splitter, receive, value, NULL) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, 80) == TKUI_OK);
    key(value, SDLK_RIGHT, 0);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == 81);
    key(value, SDLK_RIGHT, 1);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == 91);
    key(value, SDLK_PAGEUP, 0);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == 81);
    key(value, SDLK_HOME, 0);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == 30);
    key(value, SDLK_END, 0);
    CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) == TKUI_OK);
    CHECK(metrics.position == metrics.maximum);
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_AUTO) == TKUI_OK);
    CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) == TKUI_OK);
    x = (metrics.handle.left + metrics.handle.right) / 2;
    y = (metrics.handle.top + metrics.handle.bottom) / 2;
    before = tkui_splitter_get_actual_position(value->splitter);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    CHECK(value->splitter->splitter.dragging && value->started == 1);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_splitter_set_thickness(value->splitter, 9) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(value->splitter->splitter.dragging && value->window->input.captured);
    CHECK(tkui_splitter_get_thickness(value->splitter) == 12);
    peer_view = value->peer->button->view;
    pointer(value, SDL_EVENT_MOUSE_MOTION, x + 20, y);
    frame(value);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == before + 20);
    CHECK(value->delta == 1);
    CHECK(value->peer->button->view == peer_view);
    {
        int changes = value->changes;
        tkui_sdl_event repeated = { 0 };
        repeated.type = TKUI_SDL_EVENT_POINTER_MOVE;
        repeated.x = (float)(x + 20) * value->window->size.width / value->window->size.pixel_width;
        repeated.y = (float)y * value->window->size.height / value->window->size.pixel_height;

        /* Isolate the MOVE delivery from possible allocations of other SDL events. */
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_splitter_notify(
            value->splitter, TKUI_SDL_INPUT_EVENT, &repeated, value->window));
        tkui_test_reset_allocations();
        CHECK(value->window->input_status == TKUI_OK);
        CHECK(value->changes == changes && value->delta == 1);
    }
    check_pointer_frame(value, TKUI_SDL_EVENT_POINTER_MOVE, x + 32, y);
    CHECK(value->delta == 2);
    CHECK(tkui_on_event(value->splitter, receive_classic, value, NULL) == TKUI_OK);
    key(value, SDLK_ESCAPE, 0);
    CHECK(tkui_splitter_get_position(value->splitter) == TKUI_AUTO);
    CHECK(!value->splitter->splitter.dragging && !value->window->input.captured);
    CHECK(value->cancelled == 1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_MOTION, x + 10, y);
    frame(value);
    delta = value->delta;
    check_pointer_frame(value, TKUI_SDL_EVENT_POINTER_UP, x + 10, y);
    CHECK(value->delta == delta && !value->splitter->state.pressed &&
          !value->splitter->state.press_motion.target);
    CHECK(!value->splitter->splitter.dragging && value->completed == 2);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == before + 10);
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_AUTO) == TKUI_OK);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    completed = value->completed;
    tkui_set_enabled(value->splitter, 0);
    CHECK(!value->splitter->splitter.dragging && value->completed == completed + 1);
    CHECK(value->cancelled == 2 && tkui_splitter_get_position(value->splitter) == TKUI_AUTO);
    tkui_set_enabled(value->splitter, 1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_MOTION, x + 15, y);
    frame(value);
    completed = value->completed;
    tkui_set_visible(value->splitter, 0);
    CHECK(!value->splitter->splitter.dragging && value->completed == completed + 1);
    CHECK(tkui_splitter_get_position(value->splitter) == TKUI_AUTO);
    tkui_set_visible(value->splitter, 1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_MOTION, x + 15, y);
    frame(value);
    completed = value->completed;
    tkui_focus(value->peer);
    CHECK(!value->splitter->splitter.dragging && value->completed == completed + 1);
    CHECK(tkui_splitter_get_position(value->splitter) == TKUI_AUTO);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    completed = value->completed;
    CHECK(tkui_splitter_set_thickness(value->splitter, 8) == TKUI_OK);
    CHECK(!value->splitter->splitter.dragging && value->completed == completed);
    CHECK(!value->window->input.captured);
    CHECK(tkui_splitter_set_orientation(value->splitter, TKUI_VERTICAL) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, 60) == TKUI_OK);
    key(value, SDLK_DOWN, 0);
    CHECK(tkui_splitter_get_actual_position(value->splitter) == 61);
    CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) == TKUI_OK);
    {
        int vx = (metrics.handle.left + metrics.handle.right) / 2;
        int vy = (metrics.handle.top + metrics.handle.bottom) / 2;
        pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, vx, vy);
        pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, vx, vy + 12);
        frame(value);
        CHECK(tkui_splitter_get_actual_position(value->splitter) == 73);
    }
    CHECK(tkui_splitter_set_orientation(value->splitter, TKUI_HORIZONTAL) == TKUI_OK);
    CHECK(tkui_splitter_set_position(value->splitter, TKUI_AUTO) == TKUI_OK);
    CHECK(tkui_sdl_app_splitter_metrics(value->splitter, value->window, &metrics, NULL) == TKUI_OK);
    x = (metrics.handle.left + metrics.handle.right) / 2;
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    delta = value->delta;
    completed = value->completed;
    value->action = 1;
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x + 25, y);
    frame(value);
    CHECK(value->delta == delta && value->completed == completed);
    CHECK(tkui_splitter_get_position(value->splitter) == 90);
    value->action = 2;
    key(value, SDLK_RIGHT, 0);
    CHECK(value->window->state.dead && !value->window->native && !value->window->canvas);
}

/**
 * @brief Performs SDL Splitter checks and monitors the release of all resources.
 * @return Zero on success, one on property, input, drawing or possession violation.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    tkui_layout layout = tkui_layout_default();
    int count;
    size_t live = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public Splitter", 480, 300);
    value.splitter = tkui_splitter(value.window, TKUI_HORIZONTAL);
    value.first = tkui_label(value.splitter, L"Agjp — первая панель");
    value.second = tkui_label(value.splitter, L"Agjp — вторая панель");
    value.peer = tkui_button_utf8(value.window, "Neighbor");
    CHECK(value.window && value.splitter && value.first && value.second && value.peer);
    layout.height = 160;
    CHECK(tkui_set_layout(value.splitter, &layout) == TKUI_OK);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.splitter && value.first && value.second && value.peer && value.native)
    {
        factories(&value);
        geometry(&value);
        wrapped_height(&value);
        scroll_wrap(&value);
        rendering(&value);
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        motion(&value);
        input(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
