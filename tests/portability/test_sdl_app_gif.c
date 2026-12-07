/** @file test_sdl_app_gif.c @brief SDL GifAnimation: frame ownership, playback and real deadlines. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_image_decode.h>
#include <tactik/core/tkui_gif_clock.h>
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/core/tkui_raster_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include "../picture_resources.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static int failures;

/** @brief UI thread scene; window owns all borrowed components up to app_destroy. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *animation, *label, *button;
    SDL_Window *native;
    int events, closing, pushed;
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
 * @brief Tests factory failure without publishing the node and the consumption of a permanent ID.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; the window is always destroyed.
 */
static void factory(scene *value)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 128 && !succeeded; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "GIF factory", 200, 100);
        tkui_widget *root = tkui_window_root(window), *node;
        tkui_widget_id id = value->app->state.last_widget_id;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(attempt);
        node = tkui_gif_animation(root);
        tkui_test_reset_allocations();
        if (node)
        {
            CHECK(node->state.id == id + 1 && node->state.picture.size_mode == TKUI_PICTURE_ZOOM);
            CHECK(!node->state.picture.pixels && !node->state.gif.data &&
                  node->state.gif.speed_percent == 100 && !node->gif_active &&
                  tkui_get_focus_policy(node) == TKUI_FOCUS_NONE);
            succeeded = 1;
        }
        else
        {
            CHECK(value->app->state.last_widget_id == id && !root->state.first_child);
            CHECK(tkui_test_live_allocations() == live);
        }
        tkui_window_destroy(window);
        CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    }
    CHECK(succeeded);
}

/**
 * @brief Checks for frame-shift events and holds the model before returning the CLOSE callback.
 * @param event Borrowed snapshot of the current callback; not NULL.
 * @param context Borrowed scene before app_destroy; not NULL.
 * @return Returns nothing; CLOSE directly destroys the window, keeping the frames until return.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++value->events;
    }
    if (event->type == TKUI_CLOSE)
    {
        tkui_decoded_gif *data = value->animation->state.gif.data;
        ++value->closing;
        CHECK(data && value->animation->state.picture.pixels ==
                          data->frames[value->animation->state.gif.frame_index].pixels);
        tkui_window_destroy(value->window);
        CHECK(value->animation->state.dead && value->animation->state.gif.data == data);
        CHECK(data && data->frames[0].pixels);
    }
}

/**
 * @brief Loads its own synthetic fixture via the public UTF-8 file API.
 * @param value Live UI thread scene; not NULL.
 * @param path Borrowing relative UTF-8 path to GIF; not NULL.
 * @return Returns nothing; logging a loading error.
 */
static void load(scene *value, const char *path)
{
    CHECK(tkui_gif_animation_load_file_utf8(value->animation, path) == TKUI_OK);
}

/**
 * @brief Checks each OOM load/clean/mode with previous model, frame, layout and deadline.
 * @param value Borrowed visible scene with loaded GIF; not NULL.
 * @param data Borrowing encoded composition GIF bytes before returning; not NULL.
 * @param bytes Positive size of data in bytes.
 * @param operation 0 replaces the model, 1 clears, 2 changes AUTO_SIZE.
 * @return Returns nothing; checks the atomicity of each failure until the first success.
 */
static void transactions(scene *value, const unsigned char *data, size_t bytes, int operation)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 512 && !succeeded; ++attempt)
    {
        tkui_gif_state previous = value->animation->state.gif;
        tkui_picture_state picture = value->animation->state.picture;
        tkui_core_rect neighbor = value->button->state.layout_bounds;
        uint64_t started = value->animation->gif_started_at, at = value->animation->gif_deadline;
        int active = value->animation->gif_active;
        uint32_t *before = pixels(value, 1), *after;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = operation == 0 ? tkui_gif_animation_load_memory(value->animation, data, bytes)
                 : operation == 1
                     ? tkui_gif_animation_clear(value->animation)
                     : tkui_gif_animation_set_size_mode(value->animation, TKUI_PICTURE_AUTO_SIZE);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&previous, &value->animation->state.gif, sizeof(previous)));
            CHECK(!memcmp(&picture, &value->animation->state.picture, sizeof(picture)));
            CHECK(!memcmp(&neighbor, &value->button->state.layout_bounds, sizeof(neighbor)));
            CHECK(value->animation->gif_active == active &&
                  value->animation->gif_started_at == started &&
                  value->animation->gif_deadline == at);
            CHECK(tkui_test_live_allocations() == live);
            after = pixels(value, 1);
            CHECK(before && after);
            if (before && after)
            {
                CHECK(!memcmp(before,
                              after,
                              (size_t)value->window->size.pixel_width *
                                  value->window->size.pixel_height * sizeof(*before)));
            }
            free(after);
        }
        free(before);
    }
    CHECK(succeeded);
}

/**
 * @brief Checks the actual frame after dirty redrawing and its equality to the full drawing.
 * @param value A live visible scene with a uniform opaque frame; not NULL.
 * @return Returns nothing; borrowed picture pixels must match the selected frame.
 */
static void image(scene *value)
{
    tkui_core_rect bounds = value->animation->state.layout_bounds;
    tkui_gif_state *gif = &value->animation->state.gif;
    uint32_t *actual = pixels(value, 0), *full = pixels(value, 1);
    int x = (bounds.left + bounds.right) / 2, y = (bounds.top + bounds.bottom) / 2;
    CHECK(gif->data &&
          value->animation->state.picture.pixels == gif->data->frames[gif->frame_index].pixels);
    CHECK(actual);
    if (actual && gif->data)
    {
        CHECK(actual[(size_t)y * value->window->size.pixel_width + x] ==
              gif->data->frames[gif->frame_index].pixels[0]);
    }
    CHECK(actual && full);
    if (actual && full)
    {
        CHECK(!memcmp(actual,
                      full,
                      (size_t)value->window->size.pixel_width * value->window->size.pixel_height *
                          sizeof(*actual)));
    }
    free(actual);
    free(full);
}

/**
 * @brief Checks for exact deadline, constant early frame and fractional balance when speed changes.
 * @param value Borrowed visible scene; not NULL, time parameters are determined.
 * @return Returns nothing; no input/events are created, properties work at OOM=0.
 */
static void playback(scene *value)
{
    tkui_widget *node = value->animation;
    uint64_t now, deadline;
    unsigned step;
    load(value, "gif-infinite.gif");
    CHECK(tkui_gif_animation_get_frame_count(node) == 2 &&
          tkui_gif_animation_get_speed(node) == 100);
    now = tkui_sdl_ticks();
    node->gif_active = 1;
    node->gif_started_at = now > 100 ? now - 100 : 0;
    node->gif_deadline = now;
    CHECK(tkui_gif_animation_set_size_mode(node, TKUI_PICTURE_STRETCH) == TKUI_OK);
    CHECK(tkui_gif_animation_get_frame_index(node) == 0 && node->gif_deadline == now &&
          node->state.gif.remaining_delay_units == 4000);
    CHECK(tkui_gif_animation_play(node) == TKUI_OK &&
          tkui_gif_animation_get_frame_index(node) == 0);

    now = tkui_sdl_ticks();
    tkui_sdl_app_gif_suspend(node, now);
    CHECK(tkui_core_gif_reset_delay(&node->state.gif));
    deadline = UINT64_MAX;
    tkui_sdl_app_gif_frame(node, now, &deadline, 0);
    CHECK(node->gif_active && deadline == now + 40 && tkui_gif_animation_is_playing(node));
    image(value);
    tkui_sdl_app_gif_frame(node, now + 39, NULL, 0);
    CHECK(tkui_gif_animation_get_frame_index(node) == 0);
    tkui_sdl_app_gif_frame(node, now + 40, NULL, 0);
    CHECK(tkui_gif_animation_get_frame_index(node) == 1 && node->gif_deadline == now + 90);
    image(value);
    tkui_sdl_app_gif_suspend(node, now + 60);
    CHECK(node->state.gif.remaining_delay_units == 3000 && !node->gif_active);
    CHECK(tkui_gif_animation_pause(node) == TKUI_OK);
    node->state.gif.remaining_delay_units = 3101;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_gif_animation_set_speed(node, 333) == TKUI_OK &&
          node->state.gif.remaining_delay_ms == 10);
    CHECK(tkui_gif_animation_set_speed(node, 1) == TKUI_OK &&
          node->state.gif.remaining_delay_ms == 3101);
    CHECK(tkui_gif_animation_set_speed(node, 10000) == TKUI_OK &&
          node->state.gif.remaining_delay_ms == 1);
    CHECK(tkui_gif_animation_set_speed(node, 100) == TKUI_OK &&
          node->state.gif.remaining_delay_ms == 32);
    CHECK(node->state.gif.remaining_delay_units == 3101);
    CHECK(tkui_gif_animation_set_frame_index(node, 1) == TKUI_OK &&
          node->state.gif.remaining_delay_units == 5000);
    CHECK(tkui_gif_animation_play(node) == TKUI_OK);
    CHECK(tkui_gif_animation_stop(node) == TKUI_OK &&
          tkui_gif_animation_get_frame_index(node) == 0);
    tkui_test_reset_allocations();
    CHECK(tkui_gif_animation_set_speed(node, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_gif_animation_set_speed(node, 10001) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_gif_animation_set_frame_index(node, 2) == TKUI_ERROR_ARGUMENT);
    load(value, "gif-finite.gif");
    now = tkui_sdl_ticks();
    tkui_sdl_app_gif_suspend(node, now);
    CHECK(tkui_core_gif_reset_delay(&node->state.gif));
    tkui_sdl_app_gif_frame(node, now, NULL, 0);
    for (step = 0; step < 8 && node->gif_active; ++step)
    {
        now = node->gif_deadline;
        tkui_sdl_app_gif_frame(node, now, NULL, 0);
    }
    CHECK(step == 4 && !node->gif_active && node->state.gif.completed_plays == 2 &&
          node->state.gif.playback_finished && tkui_gif_animation_get_frame_index(node) == 1 &&
          tkui_gif_animation_get_requested_playback_state(node) == TKUI_ANIMATION_STOPPED);
    image(value);
    deadline = UINT64_MAX;
    tkui_sdl_app_gif_frame(node, now + 10000, &deadline, 0);
    CHECK(deadline == UINT64_MAX);
    CHECK(tkui_gif_animation_play(node) == TKUI_OK &&
          tkui_gif_animation_get_frame_index(node) == 0 && !node->state.gif.playback_finished);
    load(value, "gif-single.gif");
    CHECK(tkui_gif_animation_get_frame_count(node) == 1 && !tkui_gif_animation_is_playing(node));
    CHECK(tkui_gif_animation_play(node) == TKUI_OK && !node->gif_active);
}

/**
 * @brief Tests the play intent retention during hide, disconnect, HC and reduced motion.
 * @param value Borrowed UI thread scene; not NULL.
 * @return Returns nothing; disabled states do not add a deadline.
 */
static void policy(scene *value)
{
    tkui_widget *node = value->animation;
    uint64_t deadline = UINT64_MAX;
    load(value, "gif-infinite.gif");
    tkui_set_visible(node, 0);
    tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), &deadline, 0);
    CHECK(!node->gif_active && deadline == UINT64_MAX &&
          tkui_gif_animation_get_requested_playback_state(node) == TKUI_ANIMATION_PLAYING);
    tkui_set_visible(node, 1);
    CHECK(tkui_gif_animation_is_playing(node));
    tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), NULL, 0);
    CHECK(tkui_gif_animation_is_playing(node));
    tkui_set_enabled(node, 0);
    tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), &deadline, 0);
    CHECK(!node->gif_active && !tkui_gif_animation_is_playing(node) && deadline == UINT64_MAX);
    tkui_set_enabled(node, 1);
    CHECK(tkui_gif_animation_is_playing(node));
    value->app->state.high_contrast = 1;
    tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), &deadline, 0);
    CHECK(!node->gif_active && deadline == UINT64_MAX);
    value->app->state.high_contrast = 0;
    value->app->state.animate_controls = 0;
    tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), &deadline, 0);
    CHECK(!node->gif_active && deadline == UINT64_MAX);
    value->app->state.animate_controls = 1;
    tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), NULL, 0);
    CHECK(tkui_gif_animation_is_playing(node));
    tkui_set_visible(value->window, 0);
    CHECK(!node->gif_active && !tkui_gif_animation_is_playing(node));
    tkui_window_show(value->window);
    CHECK(tkui_gif_animation_is_playing(node));
    frame(value);
}

/**
 * @brief Checks the stream before decoding and reading playback.
 * @param context Borrowed scene before SDL_WaitThread; not NULL.
 * @return 0; violations increase the total counter, readable only after join.
 */
static int worker(void *context)
{
    scene *value = (scene *)context;
    CHECK(tkui_gif_animation_load_memory(value->animation, NULL, 1) == TKUI_ERROR_THREAD);
    CHECK(tkui_gif_animation_clear(value->animation) == TKUI_ERROR_THREAD);
    CHECK(tkui_gif_animation_set_speed(value->animation, 50) == TKUI_ERROR_THREAD);
    CHECK(tkui_gif_animation_get_frame_index(value->animation) == -1);
    return 0;
}

/**
 * @brief Sets quit after waiting for several GIF frames without accessing the TUI handles.
 * @param context Borrowed scene before join; not NULL, only pushed is written.
 * @return 0 after successful SDL_PushEvent, otherwise 1.
 */
static int quit_later(void *context)
{
    scene *value = (scene *)context;
    SDL_Event event = { 0 };
    SDL_Delay(600);
    event.type = SDL_EVENT_QUIT;
    value->pushed = SDL_PushEvent(&event);
    return value->pushed ? 0 : 1;
}

/**
 * @brief Simulates failure of neighbor measurement even when all text caches are already prepared.
 * @param widget Borrowed live neighbor node; not NULL, state does not change.
 * @param width Available physical width or -1; not used.
 * @param vertical Zero selects width, one selects height; the default is the same for both axes.
 * @param extent Mandatory exit; remains unchanged on failure.
 * @param context Unused. May be NULL.
 * @return MEMORY without allocations and callbacks to deterministic check layout retry.
 */
static tkui_status measure_failure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    (void)widget;
    (void)width;
    (void)vertical;
    (void)extent;
    (void)context;
    return TKUI_ERROR_MEMORY;
}

/**
 * @brief Checks PE GIF resources or explicit UNSUPPORTED on Linux with the previous model.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; the model should remain active after a resource error.
 */
static void resources(scene *value)
{
#ifdef _WIN32
    tkui_decoded_gif *previous;
    CHECK(tkui_gif_animation_load_resource(value->animation, NULL, MAKEINTRESOURCEW(702), NULL) ==
          TKUI_OK);
    CHECK(tkui_gif_animation_get_frame_count(value->animation) == 2);
    CHECK(tkui_gif_animation_load_resource(value->animation, NULL, L"NAMED_ANIMATION", NULL) ==
          TKUI_OK);
    previous = value->animation->state.gif.data;
    CHECK(tkui_gif_animation_load_resource(value->animation, NULL, MAKEINTRESOURCEW(301), NULL) ==
          TKUI_ERROR_FORMAT);
    CHECK(value->animation->state.gif.data == previous);
    CHECK(tkui_gif_animation_load_resource(value->animation, NULL, L"missing", NULL) ==
          TKUI_ERROR_IO);
    CHECK(value->animation->state.gif.data == previous);
#else
    CHECK(tkui_gif_animation_load_resource(value->animation, NULL, L"image", NULL) ==
          TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Checks public GIF playback, system motion policy in the event loop, and frame ownership.
 * @return 0 for success; 1 for API, frame, atomicity or TUI allocations balance violations.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    SDL_Thread *thread;
    unsigned char *data = NULL;
    size_t bytes = 0, live = tkui_test_live_allocations();
    int count, operation, thread_result = 1;
    tkui_layout layout = tkui_layout_default();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public GIF", 400, 240);
    value.label = tkui_label_utf8(value.window, "Agy neighboring label");
    value.animation = tkui_gif_animation(value.window);
    value.button = tkui_button_utf8(value.window, "Agy neighboring button");
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.window && value.animation && value.label && value.button && value.native);
    if (!value.animation || !value.label || !value.button || !value.native)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    factory(&value);
    CHECK(tkui_on_event_utf8(value.animation, receive, &value, NULL) == TKUI_OK);
    tkui_window_show(value.window);
    frame(&value);
    CHECK(SDL_SyncWindow(value.native));
    frame(&value);
    value.app->state.animate_controls = 1;
    value.app->state.high_contrast = 0;
    /* The adjacent button should not add changing hover pixels to the OOM comparison. */
    tkui_set_enabled(value.button, 0);
    tkui_sdl_app_motion_reset(value.window);
    layout.width = 140;
    layout.height = 60;
    CHECK(tkui_set_layout(value.animation, &layout) == TKUI_OK);
    CHECK(tkui_gif_animation_get_frame_index(value.animation) == -1);
    CHECK(tkui_gif_animation_play(value.animation) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_gif_animation_load_memory(value.animation, NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_gif_animation_load_file_utf8(value.animation, "button-image.png") ==
          TKUI_ERROR_FORMAT);
    CHECK(tkui_core_read_file_utf8("gif-composition.gif", INT_MAX, &data, &bytes) == TKUI_OK);
    if (data)
    {
        for (operation = 0; operation < 3; ++operation)
        {
            load(&value, "gif-infinite.gif");
            transactions(&value, data, bytes, operation);
        }
        {
            int width = -1, height = -1;
            CHECK(tkui_gif_animation_get_image_size(value.animation, &width, &height) == TKUI_OK);
            CHECK(width == 4 && height == 3);
            CHECK(value.animation->state.desired_w == tkui_sdl_app_px(value.window, 6) &&
                  value.animation->state.desired_h == tkui_sdl_app_px(value.window, 5));
        }
        CHECK(tkui_window_begin_update(value.window) == TKUI_OK);
        CHECK(tkui_gif_animation_clear(value.animation) == TKUI_OK);
        CHECK(tkui_gif_animation_load_memory(value.animation, data, bytes) == TKUI_OK);
        CHECK(tkui_gif_animation_set_frame_index(value.animation, 3) == TKUI_OK);
        CHECK(tkui_gif_animation_pause(value.animation) == TKUI_OK);
        CHECK(tkui_window_end_update(value.window) == TKUI_OK);
        CHECK(value.animation->state.picture.pixels ==
              value.animation->state.gif.data->frames[3].pixels);
        tkui_free(data);
    }
    {
        /* The new GIF in the visible update package starts the deadline immediately after the retry placement. */
        tkui_widget *batched;
        tkui_sdl_app_measure_fn previous_measure = value.button->measure;
        CHECK(tkui_window_begin_update(value.window) == TKUI_OK);
        batched = tkui_gif_animation(value.window);
        CHECK(batched && tkui_gif_animation_load_file_utf8(batched, "gif-infinite.gif") == TKUI_OK);
        value.button->measure = measure_failure;
        CHECK(tkui_window_end_update(value.window) == TKUI_ERROR_MEMORY);
        CHECK(!batched->gif_active);
        value.button->measure = previous_measure;
        tkui_window_update_layout(value.window);
        CHECK(tkui_app_last_status(value.app) == TKUI_OK && tkui_gif_animation_is_playing(batched));
        CHECK(tkui_gif_animation_stop(batched) == TKUI_OK);
    }
    CHECK(tkui_gif_animation_load_file(value.animation, L"gif-Ж-🚀.gif") == TKUI_OK);
    playback(&value);
    policy(&value);
    resources(&value);
    thread = SDL_CreateThread(worker, "GIF wrong thread", &value);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
    }
    load(&value, "gif-finite.gif");
    CHECK(tkui_gif_animation_set_speed(value.animation, 100) == TKUI_OK);
    thread = SDL_CreateThread(quit_later, "GIF actual deadlines", &value);
    CHECK(thread);
    if (thread)
    {
        CHECK(tkui_app_run(value.app) == 0);
        SDL_WaitThread(thread, &thread_result);
        CHECK(!thread_result && value.pushed);
        CHECK(!tkui_gif_animation_is_playing(value.animation));
        if (value.app->state.animate_controls)
        {
            CHECK(value.animation->state.gif.completed_plays == 2);
            CHECK(tkui_gif_animation_get_frame_index(value.animation) == 1);
            CHECK(tkui_gif_animation_get_requested_playback_state(value.animation) ==
                  TKUI_ANIMATION_STOPPED);
        }
        else
        {
            /* The public loop refreshes system preferences before processing GIF deadlines. */
            CHECK(value.animation->state.gif.completed_plays == 0);
            CHECK(tkui_gif_animation_get_frame_index(value.animation) == 0);
            CHECK(tkui_gif_animation_get_requested_playback_state(value.animation) ==
                  TKUI_ANIMATION_PLAYING);
        }
    }
    CHECK(!value.events);
    load(&value, "gif-infinite.gif");
    CHECK(tkui_on_event_utf8(value.window, receive, &value, NULL) == TKUI_OK);
    CHECK(tkui_window_close(value.window) == TKUI_OK && value.closing == 1);
    CHECK(value.window->state.dead && !value.window->native && !value.window->canvas);
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
