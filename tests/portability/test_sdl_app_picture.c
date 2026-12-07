/** @file test_sdl_app_picture.c @brief Public SDL PictureBox: ownership, modes and actual pixels. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_raster_image.h>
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
    tkui_widget *picture, *label, *button;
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
 * @brief Tests factory failure without publishing the node and the consumption of a permanent ID.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; the window is always destroyed.
 */
static void factory(scene *value)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 128 && !succeeded; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "picture factory", 200, 100);
        tkui_widget *root = tkui_window_root(window), *node;
        tkui_widget_id id = value->app->state.last_widget_id;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(attempt);
        node = tkui_picture_box(root);
        tkui_test_reset_allocations();
        if (node)
        {
            CHECK(node->state.id == id + 1 && node->state.picture.size_mode == TKUI_PICTURE_ZOOM);
            CHECK(!node->state.picture.pixels && tkui_get_focus_policy(node) == TKUI_FOCUS_NONE);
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
 * @brief Reads only the incorrect CHANGE from the image software operations.
 * @param event Borrowing snapshot before return; not NULL.
 * @param context The borrowed scene before the application is destroyed; not NULL.
 * @return Returns nothing; takes CHANGE, other lifecycle events are allowed.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++value->events;
    }
}

/**
 * @brief Retrieves each TUI OOM to success by comparing the old frame, possession and neighboring layout.
 * @param value Borrowed visible scene; not NULL.
 * @param data Borrowing PNG bytes; not NULL, remain alive until returned.
 * @param bytes Positive size of data in bytes.
 * @param operation 0 loads the image, 1 changes AUTO_SIZE, 2 clears the loaded image.
 * @return Returns nothing; retains the original state after each failure.
 */
static void transactions(scene *value, const unsigned char *data, size_t bytes, int operation)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 512 && !succeeded; ++attempt)
    {
        tkui_picture_state previous = value->picture->state.picture;
        tkui_core_rect neighbor = value->button->state.layout_bounds;
        uint32_t *before = pixels(value, 1), *after;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = operation == 0 ? tkui_picture_box_load_memory(value->picture, data, bytes)
                 : operation == 1
                     ? tkui_picture_box_set_size_mode(value->picture, TKUI_PICTURE_AUTO_SIZE)
                     : tkui_picture_box_clear(value->picture);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&previous, &value->picture->state.picture, sizeof(previous)));
            CHECK(!memcmp(&neighbor, &value->button->state.layout_bounds, sizeof(neighbor)));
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
 * @brief Checks each mode against the actual SDL frame and the equality of the full picture to the two dirty parts.
 * @param value Borrowed visible scene with image; not NULL.
 * @return Returns nothing; the shared sampler is checked separately, here the integration and clip are checked.
 */
static void rendering(scene *value)
{
    int preset, dark, mode, compact;
    tkui_layout layout = tkui_layout_default();
    tkui_style style = { 0 };
    layout.width = 140;
    layout.height = 80;
    style.override_mask =
        TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS | TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER;
    style.padding = 3;
    style.radius = 12;
    style.background = 0x203040;
    style.border = 0xd0d8e0;
    CHECK(tkui_set_style(value->picture, &style) == TKUI_OK);
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            CHECK(tkui_app_set_preset(value->app,
                                      (tkui_theme_preset)preset,
                                      dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                  TKUI_OK);
            for (mode = TKUI_PICTURE_NORMAL; mode <= TKUI_PICTURE_FILL; ++mode)
            {
                CHECK(tkui_picture_box_set_size_mode(value->picture,
                                                     (tkui_picture_size_mode)mode) == TKUI_OK);
                for (compact = 0; compact < 3; ++compact)
                {
                    tkui_raster_surface target = { 0 };
                    tkui_core_rect bounds;
                    uint32_t *actual, *expected;
                    size_t count;
                    int x, y, changed = 0;
                    layout.width = compact == 0 ? 140 : compact == 1 ? 7 : 1;
                    layout.height = compact == 0 ? 80 : compact == 1 ? 9 : 1;
                    CHECK(tkui_set_layout(value->picture, &layout) == TKUI_OK);
                    tkui_set_enabled(value->picture, compact != 1);
                    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
                    actual = pixels(value, 1);
                    bounds = value->picture->state.layout_bounds;
                    count =
                        (size_t)value->window->size.pixel_width * value->window->size.pixel_height;
                    expected = (uint32_t *)malloc(count * sizeof(*expected));
                    CHECK(actual && expected);
                    if (!actual || !expected)
                    {
                        free(actual);
                        free(expected);
                        continue;
                    }
                    memcpy(expected, actual, count * sizeof(*expected));
                    target.pixels = expected;
                    target.width = value->window->size.pixel_width;
                    target.height = value->window->size.pixel_height;
                    target.stride_pixels = (size_t)target.width;
                    target.alpha = 0xff000000u;
                    target.clip = bounds;
                    for (y = bounds.top; y < bounds.bottom && y < target.height; ++y)
                    {
                        for (x = bounds.left; x < bounds.right && x < target.width; ++x)
                        {
                            expected[(size_t)y * target.stride_pixels + x] =
                                0xff000000u | value->app->state.effective_theme.background;
                            if (actual[(size_t)y * target.stride_pixels + x] != 0xff203040u)
                            {
                                changed = 1;
                            }
                        }
                    }
                    target.clip.right = bounds.left + (bounds.right - bounds.left) / 2;
                    if (target.clip.right > target.clip.left)
                    {
                        CHECK(tkui_sdl_app_picture_draw(&target, value->window, value->picture) ==
                              TKUI_SDL_OK);
                    }
                    target.clip.left = target.clip.right;
                    target.clip.right = bounds.right;
                    CHECK(tkui_sdl_app_picture_draw(&target, value->window, value->picture) ==
                          TKUI_SDL_OK);
                    CHECK(!memcmp(actual, expected, count * sizeof(*actual)));
                    if (!compact)
                    {
                        CHECK(changed);
                    }
                    free(actual);
                    free(expected);
                }
            }
        }
    }
    tkui_set_enabled(value->picture, 1);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    CHECK(tkui_picture_box_set_size_mode(value->picture, TKUI_PICTURE_ZOOM) == TKUI_OK);
    layout.width = 140;
    layout.height = 80;
    CHECK(tkui_set_layout(value->picture, &layout) == TKUI_OK);
    /* The system HC surface has priority over the explicit background/border/radius. */
    value->app->state.high_contrast = 1;
    {
        uint32_t *actual = pixels(value, 1);
        tkui_core_rect bounds = value->picture->state.layout_bounds;
        CHECK(actual &&
              actual[(size_t)bounds.top * value->window->size.pixel_width + bounds.left] ==
                  (0xff000000u | value->app->state.effective_theme.border));
        free(actual);
    }
    value->app->state.high_contrast = 0;
}

/**
 * @brief Checks for image modification and getters from a foreign SDL stream.
 * @param context Borrowed scene before SDL_WaitThread; not NULL.
 * @return 0; violations are recorded by the common counter after join.
 */
static int worker(void *context)
{
    scene *value = (scene *)context;
    int width = -1, height = -1;
    CHECK(tkui_picture_box_clear(value->picture) == TKUI_ERROR_THREAD);
    CHECK(tkui_picture_box_get_image_size(value->picture, &width, &height) == TKUI_ERROR_THREAD);
    CHECK(width == -1 && height == -1);
    CHECK(tkui_picture_box_set_size_mode(value->picture, TKUI_PICTURE_FILL) == TKUI_ERROR_THREAD);
    return 0;
}

/**
 * @brief Compares the inner quarters of the actual frame with the source PBGRA at different DPI.
 * @param value Borrowed scene with opaque quadrants PNG; not NULL.
 * @return Returns nothing; checks pixels away from the frame and interpolation boundaries.
 */
static void image_oracle(scene *value)
{
    tkui_layout layout = tkui_layout_default();
    tkui_style style = { 0 };
    int scale, quadrant;
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    CHECK(tkui_set_style(value->picture, &style) == TKUI_OK);
    layout.width = 66;
    layout.height = 34;
    layout.grow = 0;
    CHECK(tkui_set_layout(value->picture, &layout) == TKUI_OK);
    CHECK(tkui_picture_box_set_size_mode(value->picture, TKUI_PICTURE_STRETCH) == TKUI_OK);
    for (scale = 0; scale < 2; ++scale)
    {
        uint32_t *actual;
        tkui_core_rect bounds;
        value->window->size.display_scale = scale ? 1.5f : 1.0f;
        CHECK(tkui_sdl_app_text_relayout_atomic(value->window) == TKUI_OK);
        actual = pixels(value, 1);
        bounds = value->picture->state.layout_bounds;
        CHECK(actual);
        if (actual)
        {
            for (quadrant = 0; quadrant < 4; ++quadrant)
            {
                int source_x = quadrant % 2 ? 12 : 4;
                int source_y = quadrant / 2 ? 6 : 2;
                int x = bounds.left + (bounds.right - bounds.left) * (quadrant % 2 ? 3 : 1) / 4;
                int y = bounds.top + (bounds.bottom - bounds.top) * (quadrant / 2 ? 3 : 1) / 4;
                CHECK(actual[(size_t)y * value->window->size.pixel_width + x] ==
                      value->picture->state.picture.pixels[(size_t)source_y * 16 + source_x]);
            }
        }
        free(actual);
        /* Large padding prevents the image from writing beyond the narrow component boundaries. */
        style.override_mask |= TKUI_STYLE_BACKGROUND;
        style.background = 0x203040;
        style.padding = 100;
        CHECK(tkui_set_style(value->picture, &style) == TKUI_OK);
        actual = pixels(value, 1);
        CHECK(actual);
        if (actual)
        {
            int x = (bounds.left + bounds.right) / 2;
            int y = (bounds.top + bounds.bottom) / 2;
            CHECK(actual[(size_t)y * value->window->size.pixel_width + x] == 0xff203040u);
        }
        free(actual);
        style.padding = 0;
        CHECK(tkui_set_style(value->picture, &style) == TKUI_OK);
    }
    value->window->size.display_scale = 1;
    CHECK(tkui_sdl_app_text_relayout_atomic(value->window) == TKUI_OK);
}

/**
 * @brief Checks the PE resource path or explicit UNSUPPORTED on Linux.
 * @param value Borrowed live scene; not NULL, previous image may be replaced.
 * @return Returns nothing; resource errors must save their own buffer.
 */
static void resources(scene *value)
{
#ifdef _WIN32
    const int ids[] = { TEST_PICTURE_PNG,  TEST_PICTURE_BMP, TEST_PICTURE_JPG,
                        TEST_PICTURE_JPEG, TEST_PICTURE_GIF, TEST_PICTURE_ANIMATED,
                        TEST_PICTURE_ALPHA };
    size_t index;
    uint32_t *previous;
    for (index = 0; index < sizeof(ids) / sizeof(ids[0]); ++index)
    {
        CHECK(tkui_picture_box_load_resource(
                  value->picture, NULL, MAKEINTRESOURCEW(ids[index]), NULL) == TKUI_OK);
    }
    CHECK(tkui_picture_box_load_resource(value->picture, NULL, L"BUTTON_NAMED", L"TACTIK_IMAGE") ==
          TKUI_OK);
    CHECK(tkui_picture_box_load_resource(
              value->picture, NULL, MAKEINTRESOURCEW(TEST_PICTURE_BITMAP), MAKEINTRESOURCEW(2)) ==
          TKUI_OK);
    previous = value->picture->state.picture.pixels;
    CHECK(tkui_picture_box_load_resource(value->picture, NULL, L"missing", NULL) == TKUI_ERROR_IO);
    CHECK(value->picture->state.picture.pixels == previous);
#else
    CHECK(tkui_picture_box_load_resource(value->picture, NULL, L"image", NULL) ==
          TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Checks the public PictureBox, real frames, OOM and cleans all resources.
 * @return 0 for success; 1 for API, geometry, frame or TUI allocations balance violations.
 */
int main(void)
{
    scene value = { 0 };
    unsigned char *data = NULL;
    size_t bytes = 0, live = tkui_test_live_allocations();
    SDL_Window **windows;
    SDL_Thread *thread;
    int count, width = -1, height = -1;
    tkui_layout layout = tkui_layout_default();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public picture", 400, 300);
    value.label = tkui_label_utf8(value.window, "Agy neighboring label");
    value.picture = tkui_picture_box(value.window);
    value.button = tkui_button_utf8(value.window, "Agy neighboring button");
    CHECK(value.window && value.label && value.picture && value.button);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (!value.picture || !value.label || !value.button || !value.native)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    factory(&value);
    CHECK(tkui_on_event_utf8(value.picture, receive, &value, NULL) == TKUI_OK);
    tkui_window_show(value.window);
    frame(&value);
    CHECK(SDL_SyncWindow(value.native));
    frame(&value);
    /* Compare the transactions of the image without the time-dependent hover of the neighboring button. */
    value.app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value.window);
    CHECK(tkui_picture_box_get_image_size(value.picture, &width, &height) == TKUI_OK);
    CHECK(width == 0 && height == 0);
    CHECK(tkui_picture_box_load_memory(value.picture, NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_picture_box_load_memory(value.picture, "bad", 3) == TKUI_ERROR_FORMAT);
    CHECK(tkui_picture_box_load_file_utf8(value.picture, "missing-image.png") == TKUI_ERROR_IO);
    CHECK(tkui_picture_box_load_file_utf8(value.picture, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_picture_box_set_size_mode(value.picture, (tkui_picture_size_mode)-1) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_picture_box_get_image_size(value.picture, NULL, &height) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_read_file_utf8("button-image.png", INT_MAX, &data, &bytes) == TKUI_OK);
    if (data)
    {
        transactions(&value, data, bytes, 0);
        CHECK(tkui_picture_box_get_image_size(value.picture, &width, &height) == TKUI_OK);
        CHECK(width == 16 && height == 8);
        layout.width = TKUI_FILL;
        layout.height = 77;
        layout.grow = 5;
        layout.padding = 2;
        CHECK(tkui_set_layout(value.picture, &layout) == TKUI_OK);
        transactions(&value, data, bytes, 1);
        CHECK(value.picture->state.desired_w == tkui_sdl_app_px(value.window, 22));
        CHECK(value.picture->state.desired_h == tkui_sdl_app_px(value.window, 14));
        CHECK(value.picture->state.layout_bounds.right - value.picture->state.layout_bounds.left ==
              value.picture->state.desired_w);
        CHECK(value.picture->state.layout_bounds.bottom - value.picture->state.layout_bounds.top ==
              value.picture->state.desired_h);
        CHECK(value.picture->state.layout.width == TKUI_FILL &&
              value.picture->state.layout.grow == 5);
        transactions(&value, data, bytes, 2);
        CHECK(!value.picture->state.picture.pixels);
        CHECK(tkui_picture_box_load_file(value.picture, L"button-image-Ж-🚀.png") == TKUI_OK);
        rendering(&value);
        image_oracle(&value);
        resources(&value);
        CHECK(tkui_picture_box_load_file_utf8(value.picture, "button-alpha.png") == TKUI_OK);
        CHECK(value.picture->state.picture.pixels[0] == 0);
        CHECK(tkui_picture_box_load_file_utf8(value.picture, "button-animated.gif") == TKUI_OK);
        CHECK(tkui_window_begin_update(value.window) == TKUI_OK);
        CHECK(tkui_picture_box_clear(value.picture) == TKUI_OK);
        CHECK(tkui_picture_box_load_memory(value.picture, data, bytes) == TKUI_OK);
        CHECK(tkui_picture_box_set_size_mode(value.picture, TKUI_PICTURE_FILL) == TKUI_OK);
        CHECK(tkui_window_end_update(value.window) == TKUI_OK);
        tkui_free(data);
    }
    thread = SDL_CreateThread(worker, "picture thread", &value);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
    }
#ifndef _WIN32
    CHECK(tkui_picture_box_load_resource(value.picture, NULL, L"image", NULL) ==
          TKUI_ERROR_UNSUPPORTED);
#endif
    CHECK(tkui_picture_box_clear(value.picture) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_picture_box_clear(value.picture) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!value.events);
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
