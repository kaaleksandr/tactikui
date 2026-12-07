/**
 * @file test_sdl_canvas.c
 * @brief Checks the common CPU renderer, dirty areas, and canvas ownership on the actual SDL window.
 * @note Expose events are modeled by explicit disability; the test does not change the system focus.
 */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_canvas.h"
#include "../../src/core/tkui_raster_marks.h"
#include "../../src/core/tkui_raster_image.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif
#ifdef TACTIK_CANVAS_TEXT
#include "../../src/platform/tkui_edit_view.h"
#include "../../src/platform/tkui_sdl_edit.h"
#include "../../src/platform/tkui_text_block.h"
#include "../../src/platform/tkui_label_view.h"
/** @brief The model, font and presentation of the test editor live until all frames are completed. */
static tkui_edit_model *edit_model;
static tkui_text_font *edit_font;
static tkui_edit_view *edit_view;
static tkui_edit_model *edit_display_model;
static tkui_sdl_edit *edit_input;
static tkui_edit_preedit_range edit_preedit;
/** @brief The color COLR v0 layout experiences the font and compares it to the real SDL surface. */
static tkui_text_layout *color_layout;
/** @brief A scaled bitmap-only layout participates in the same dirty/resize comparison. */
static tkui_text_layout *bitmap_layout;
/** @brief The multiline block uses the same clip in full frame and dirty/resize. */
static tkui_text_block *text_block;
/** @brief The general Label-model/view with the real font is checked after dirty/resize. */
static tkui_label_model *label_model;
static tkui_label_view *label_view;
static tkui_text_font *label_font;
#endif

/** @brief A single action inside the callback checks the re-entry and the next frame. */
typedef enum draw_action
{
    DRAW_NORMAL,
    DRAW_REENTER,
    DRAW_INVALIDATE,
    DRAW_FAIL
} draw_action;

/** @brief The scene model is saved until all canvas calls are completed. */
typedef struct test_scene
{
    tkui_sdl_canvas *canvas;
    uint32_t background, box_fill, circle_fill;
    tkui_core_rect last_clip, next_dirty;
    int width, height, calls;
    draw_action action;
    SDL_Window *resize_native; /**< Borrowing only for one-time resize inside draw. */
    int resize_changed;
} test_scene;

/** @brief The number of violations that determines the test exit code. */
static int failures;

#ifdef _WIN32
/** @brief The original SDL realloc and one-time failover stream on the observer registration. */
static SDL_realloc_func original_realloc;
static SDL_AtomicInt fail_watch;
static SDL_ThreadID main_thread;

/**
 * @brief Rejects one realloc of the main thread when checking canvas creation rollback.
 * @param block The old block SDL or NULL; on failure retains ownership.
 * @param bytes The size requested in bytes.
 * @return New address or NULL on failure.
 */
static void *SDLCALL canvas_realloc(void *block, size_t bytes)
{
    if (SDL_GetCurrentThreadID() == main_thread && SDL_CompareAndSwapAtomicInt(&fail_watch, 1, 0))
    {
        return NULL;
    }
    return original_realloc(block, bytes);
}
#endif

/**
 * @brief Logs the diagnostics of a failed request.
 * @param condition The condition to be tested; zero means error.
 * @param expression Borrowed description with zero; not NULL.
 * @param line The line number of the source test.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Checks the expression once and saves the violation location. */
#define CHECK(condition) check((condition) != 0, #condition, __LINE__)

/**
 * @brief Compares semi-open rectangles without converting units of measurement.
 * @param first The first rectangle of physical pixels.
 * @param second The second rectangle of physical pixels.
 * @return 1 if all four coordinates are equal, otherwise 0.
 */
static int same_rect(tkui_core_rect first, tkui_core_rect second)
{
    return first.left == second.left && first.top == second.top && first.right == second.right &&
           first.bottom == second.bottom;
}

/**
 * @brief Finds the only native window for independent reading of the surface.
 * @return Borrowed window or NULL if SDL window is not correctly composed.
 */
static SDL_Window *native_window(void)
{
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Window *result = windows && count == 1 ? windows[0] : NULL;
    CHECK(result != NULL);
    SDL_free(windows);
    return result;
}

/**
 * @brief Reads the window surface in the numerical ARGB8888 without guessing about the OS format.
 * @param native Borrowed active window; not NULL.
 * @param width The expected positive width in physical pixels.
 * @param height The expected positive height in physical pixels.
 * @return The owner snapshot for free or NULL on read error.
 */
static uint32_t *read_pixels(SDL_Window *native, int width, int height)
{
    SDL_Surface *surface = SDL_GetWindowSurface(native);
    uint32_t *pixels;
    int converted;
    CHECK(surface != NULL && surface->w == width && surface->h == height);
    if (!surface || surface->w != width || surface->h != height)
    {
        return NULL;
    }
    pixels = (uint32_t *)malloc((size_t)width * (size_t)height * sizeof(*pixels));
    CHECK(pixels != NULL);
    if (!pixels)
    {
        return NULL;
    }
    if (!SDL_LockSurface(surface))
    {
        CHECK(0);
        free(pixels);
        return NULL;
    }
    converted = SDL_ConvertPixels(width,
                                  height,
                                  surface->format,
                                  surface->pixels,
                                  surface->pitch,
                                  SDL_PIXELFORMAT_ARGB8888,
                                  pixels,
                                  width * 4);
    SDL_UnlockSurface(surface);
    CHECK(converted);
    if (!converted)
    {
        free(pixels);
        return NULL;
    }
    return pixels;
}

/**
 * @brief Draws the general scene of figures/PBGRA and, if text is enabled, a line with highlighting.
 * @param surface Borrowed surface with already installed clip; not NULL.
 * @param scene Borrowed color model; not NULL.
 * @return Returns nothing; raster errors are counted in failures.
 */
static void paint_scene(tkui_raster_surface *surface, const test_scene *scene)
{
#ifdef TACTIK_CANVAS_TEXT
    /* The same picture is compared after full frame, dirty-area and resize. */
    if (color_layout)
    {
        CHECK(tkui_text_draw_surface(color_layout, surface, 120, 60, 0x172233u) == TKUI_TEXT_OK);
    }
    if (bitmap_layout)
    {
        CHECK(tkui_text_draw_surface(bitmap_layout, surface, 96, 80, 0x172233u) == TKUI_TEXT_OK);
    }
    if (text_block)
    {
        CHECK(tkui_text_block_draw(text_block, surface, 125, 46, 0x172233u) == TKUI_TEXT_OK);
    }
    if (edit_view)
    {
        const tkui_core_rect text_bounds = { 7, 50, 153, 94 };
        const tkui_edit_view_colors colors = { 0x172233u, 0xaacceeu, 0x0b1220u, 0x203040u };
        tkui_text_caret composition_caret = { edit_preedit.cursor, TKUI_TEXT_DOWNSTREAM };
        CHECK(tkui_edit_view_prepare(edit_view, &text_bounds, 2, 100, TKUI_TEXT_ALIGN_CENTER, 1) ==
              TKUI_OK);
        CHECK(tkui_edit_view_set_caret_override(edit_view, &composition_caret) == TKUI_OK);
        CHECK(tkui_edit_view_draw(
                  edit_view, surface, &colors, TKUI_EDIT_VIEW_FOCUSED | TKUI_EDIT_VIEW_CARET) ==
              TKUI_OK);
        CHECK(tkui_edit_view_draw_preedit(
                  edit_view, surface, edit_preedit.first, edit_preedit.last, 1, colors.text) ==
              TKUI_OK);
    }
    if (label_view)
    {
        const tkui_core_rect bounds = { 92, 48, 153, 94 };
        const tkui_label_view_colors colors = { 0x172233u, 0xaacceeu, 0x0b1220u };
        CHECK(tkui_label_view_prepare(
                  label_view, &bounds, 3, 100, TKUI_TEXT_ALIGN_CENTER, TKUI_LABEL_WRAP_UNICODE) ==
              TKUI_OK);
        CHECK(tkui_label_view_draw(label_view, surface, &colors, 1) == TKUI_OK);
    }
#endif
    const tkui_core_rect box = { 6, 7, 59, 44 };
    const tkui_core_rect circle = { 68, 10, 100, 42 };
    const tkui_core_rect tick = { 12, 13, 32, 33 };
    const tkui_core_rect partial = { 76, 18, 92, 34 };
    const tkui_core_rect focus = { 3, 4, 62, 47 };
    const tkui_core_rect picture = { 108, 12, 145, 43 };
    const uint32_t pixels[] = { 0xffc02040u, 0x80406020u, 0u, 0xff2040c0u };
    const tkui_raster_image image = { pixels, 2, 2, 2 };
    CHECK(tkui_raster_box(surface, &box, scene->box_fill, 0x002b3845u, 9));
    CHECK(tkui_raster_circle(surface, &circle, scene->circle_fill, 0x005b6875u));
    CHECK(tkui_raster_tick(surface, &tick, 2, 0x00f5f8fbu));
    CHECK(tkui_raster_indeterminate(surface, &partial, 2, 0x00f5f8fbu));
    CHECK(tkui_raster_outline(surface, &focus, 1, 11, 0x002b3845u));
    CHECK(tkui_raster_image_draw(surface, &image, &picture, &picture, 7, 1, 1));
}

/**
 * @brief Redraws the scene and checks the buffer state before the user drawing.
 * @param surface Borrowing framebuffer only for the time of call; not NULL.
 * @param context Borrowed test_scene; not NULL, stored until render returns.
 * @return OK or PLATFORM for intentional failure after partial framebuffer modification.
 */
static tkui_sdl_status draw_scene(tkui_raster_surface *surface, void *context)
{
    test_scene *scene = (test_scene *)context;
    draw_action action = scene->action;
    int x, y;
    ++scene->calls;
    scene->width = surface->width;
    scene->height = surface->height;
    scene->last_clip = surface->clip;
    scene->action = DRAW_NORMAL;
    CHECK(surface->alpha == 0xff000000u);
    CHECK(surface->stride_pixels >= (size_t)surface->width);
    for (y = surface->clip.top; y < surface->clip.bottom; ++y)
    {
        for (x = surface->clip.left; x < surface->clip.right; ++x)
        {
            CHECK(surface->pixels[(size_t)y * surface->stride_pixels + (size_t)x] ==
                  (0xff000000u | (scene->background & 0xffffffu)));
        }
    }
    if (action == DRAW_REENTER)
    {
        CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
              TKUI_SDL_BUSY);
        CHECK(tkui_sdl_canvas_destroy(scene->canvas) == TKUI_SDL_BUSY);
    }
    if (action == DRAW_INVALIDATE)
    {
        CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &scene->next_dirty) == TKUI_SDL_OK);
    }
    paint_scene(surface, scene);
    return action == DRAW_FAIL ? TKUI_SDL_PLATFORM : TKUI_SDL_OK;
}

/**
 * @brief Compares the actual window with an independently completely redrawn framebuffer.
 * @param native Borrowed active window; not NULL.
 * @param scene The model and size of the last successful frame; not NULL.
 * @return Does not return anything; temporary snapshots are released before returning.
 */
static void check_full_scene(SDL_Window *native, const test_scene *scene)
{
    tkui_raster_surface reference = { 0 };
    uint32_t *actual = read_pixels(native, scene->width, scene->height);
    size_t count = (size_t)scene->width * (size_t)scene->height;
    size_t index;
    reference.pixels = (uint32_t *)malloc(count * sizeof(*reference.pixels));
    CHECK(reference.pixels != NULL);
    if (!actual || !reference.pixels)
    {
        free(reference.pixels);
        free(actual);
        return;
    }
    reference.width = scene->width;
    reference.height = scene->height;
    reference.stride_pixels = (size_t)scene->width;
    reference.clip.right = scene->width;
    reference.clip.bottom = scene->height;
    reference.alpha = 0xff000000u;
    CHECK(tkui_raster_fill(&reference, scene->background));
    paint_scene(&reference, scene);
    for (index = 0; index < count; ++index)
    {
        /* The OS surface may not store alpha: we compare only the actual displayed RGB. */
        if ((actual[index] & 0xffffffu) != (reference.pixels[index] & 0xffffffu))
        {
            CHECK(0);
            break;
        }
    }
    free(reference.pixels);
    free(actual);
}

/**
 * @brief Checks full/partial frame, field merger, and empty disable.
 * @param native Borrowed active window; not NULL.
 * @param scene Initialized canvas-modifiable model; not NULL.
 * @return Returns nothing; saves the canvas for future checks.
 */
static void test_dirty(SDL_Window *native, test_scene *scene)
{
    const tkui_core_rect box = { 6, 7, 59, 44 };
    const tkui_core_rect first = { 2, 3, 20, 24 };
    const tkui_core_rect second = { 80, 30, 110, 52 };
    const tkui_core_rect combined = { 2, 3, 110, 52 };
    const tkui_core_rect empty = { 10, 10, 10, 40 };
    const tkui_core_rect outside = { INT_MIN, INT_MIN, -1, -1 };
    const tkui_core_rect reversed = { 20, 10, 19, 30 };
    tkui_core_rect full = { 0 };
    int calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    full.right = scene->width;
    full.bottom = scene->height;
    CHECK(same_rect(scene->last_clip, full));
    check_full_scene(native, scene);
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls);

    scene->box_fill = 0x00d27621u;
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &box) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls + 1);
    CHECK(same_rect(scene->last_clip, box));
    check_full_scene(native, scene);

    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &first) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &second) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(same_rect(scene->last_clip, combined));
    check_full_scene(native, scene);
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &empty) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &outside) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &reversed) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls);
}

/**
 * @brief Checks for the prohibition of nested render/destroy and the preservation of the disablement from the callback.
 * @param native Borrowed active window; not NULL.
 * @param scene Initialized variable model; not NULL.
 * @return It returns nothing; one-time actions are removed by the callback itself.
 */
static void test_reentry(SDL_Window *native, test_scene *scene)
{
    const tkui_core_rect first = { 1, 2, 22, 33 };
    const tkui_core_rect second = { 75, 15, 104, 43 };
    int calls;
    scene->action = DRAW_REENTER;
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &first) == TKUI_SDL_OK);
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls + 1);
    check_full_scene(native, scene);

    scene->action = DRAW_INVALIDATE;
    scene->next_dirty = second;
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &first) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(same_rect(scene->last_clip, first));
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls + 1);
    CHECK(same_rect(scene->last_clip, second));
    check_full_scene(native, scene);
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls);
}

/**
 * @brief Checks for absence of presentation on callback failure and restoration of dirty on retry.
 * @param native Borrowed active window; not NULL.
 * @param scene Initialized variable model; not NULL.
 * @return Returns nothing; a successful retry must catch up with the entire model.
 */
static void test_retry(SDL_Window *native, test_scene *scene)
{
    const tkui_core_rect box = { 6, 7, 59, 44 };
    size_t index, count = (size_t)scene->width * (size_t)scene->height;
    uint32_t *before = read_pixels(native, scene->width, scene->height);
    uint32_t *after;
    int calls;
    scene->box_fill = 0x0028a77au;
    scene->action = DRAW_FAIL;
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, &box) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_PLATFORM);
    after = read_pixels(native, scene->width, scene->height);
    if (before && after)
    {
        for (index = 0; index < count; ++index)
        {
            if ((before[index] & 0xffffffu) != (after[index] & 0xffffffu))
            {
                CHECK(0);
                break;
            }
        }
    }
    free(before);
    free(after);
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls + 1);
    CHECK(same_rect(scene->last_clip, box));
    check_full_scene(native, scene);
}

/**
 * @brief Waiting for confirmation of the requested size by the asynchronous window manager.
 * @param native Borrowed resizable window, not NULL.
 * @param width Positive requested width in SDL units.
 * @param height Positive height requested in SDL units.
 * @return 1 if confirmed in two seconds, 0 if SDK error or WM fails to resize.
 */
static int resize_window(SDL_Window *native, int width, int height)
{
    Uint64 deadline = SDL_GetTicks() + 2000;
    if (!SDL_SetWindowSize(native, width, height))
    {
        return 0;
    }
    do
    {
        int current_width, current_height;
        SDL_PumpEvents();
        if (!SDL_GetWindowSize(native, &current_width, &current_height))
        {
            return 0;
        }
        if (current_width == width && current_height == height)
        {
            return 1;
        }
        SDL_Delay(5);
    }
    while (SDL_GetTicks() < deadline);
    return 0;
}

/**
 * @brief Tests the frame request merge and re-request after the event is delivered.
 * @param window A live borrowed UI thread window, not NULL; ownership does not change.
 * @return Returns nothing; violations are written to the total check counter.
 */
static void test_redraw_requests(tkui_sdl_window *window)
{
    tkui_sdl_event event = { 0 };
    int pass;

    /* Remove the creation and resize events through the service, keeping its queue state. */
    while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK)
    {
        tkui_sdl_event_clear(&event);
    }

    for (pass = 0; pass < 2; ++pass)
    {
        int exposed = 0;
        tkui_sdl_status status;
        CHECK(tkui_sdl_window_request_redraw(window) == TKUI_SDL_OK);
        CHECK(tkui_sdl_window_request_redraw(window) == TKUI_SDL_OK);
        while ((status = tkui_sdl_wait(&event, 0)) == TKUI_SDL_OK)
        {
            if (event.type == TKUI_SDL_EVENT_EXPOSED && event.window == window)
            {
                ++exposed;
            }
            tkui_sdl_event_clear(&event);
        }
        CHECK(status == TKUI_SDL_TIMEOUT);
        CHECK(exposed == 1);
    }
}

/**
 * @brief Checks the saved drawing and background for new pixels before the normal Windows redrawing.
 * @param native Borrowing Windows driver window after resizing; not NULL.
 * @param size Borrowed new window sizes; physical sizes are positive, not NULL.
 * @param previous Borrowing the previous frame in ARGB8888 without any offsets; not NULL.
 * @param bounds Borders of the previous image in pixels starting at (0, 0).
 * @param background The expected color of new pixels in the format 0xRRGGBB.
 * @return Returns nothing; sends EXPOSED and checks the surface before retrieving the event.
 */
static void check_resize_preview(SDL_Window *native,
                                 const tkui_sdl_size *size,
                                 const uint32_t *previous,
                                 tkui_core_rect bounds,
                                 uint32_t background)
{
    SDL_Event exposed = { 0 };
    uint32_t *actual;
    int x, y;
    exposed.type = SDL_EVENT_WINDOW_EXPOSED;
    exposed.window.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&exposed));
    actual = read_pixels(native, size->pixel_width, size->pixel_height);
    if (!actual)
    {
        return;
    }
    for (y = 0; y < size->pixel_height; ++y)
    {
        for (x = 0; x < size->pixel_width; ++x)
        {
            uint32_t expected = x < bounds.right && y < bounds.bottom
                                    ? previous[(size_t)y * bounds.right + x]
                                    : background;
            if ((actual[(size_t)y * size->pixel_width + x] & 0xffffffu) != (expected & 0xffffffu))
            {
                CHECK(0);
                free(actual);
                return;
            }
        }
    }
    free(actual);
}

/**
 * @brief Checks the saved Windows frame and complete redrawing after resize on all drivers.
 * @param window Borrowed active service window; not NULL.
 * @param native The corresponding native window; not NULL.
 * @param scene Initialized variable model; not NULL.
 * @return Returns nothing; the window manager's refusal to resize is explicitly noted.
 */
static void test_resize(tkui_sdl_window *window, SDL_Window *native, test_scene *scene)
{
    tkui_sdl_size size = { 0 };
    tkui_sdl_event event = { 0 };
    tkui_core_rect full = { 0, 0, 0, 0 };
    int previous_width, previous_height, calls;
    uint32_t *previous = NULL;
    size_t allocations;
    scene->background = 0x001a2533u;
    calls = scene->calls;
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    full.right = scene->width;
    full.bottom = scene->height;
    CHECK(scene->calls == calls + 1);
    CHECK(same_rect(scene->last_clip, full));
    check_full_scene(native, scene);

    previous_width = scene->width;
    previous_height = scene->height;
    if (!strcmp(SDL_GetCurrentVideoDriver(), "windows"))
    {
        previous = read_pixels(native, previous_width, previous_height);
    }
    calls = scene->calls;
    CHECK(resize_window(native, 192, 128));
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    if (size.pixel_width != previous_width || size.pixel_height != previous_height)
    {
        if (previous)
        {
            check_resize_preview(native, &size, previous, full, scene->background);
            CHECK(scene->calls == calls);
        }

        allocations = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
              TKUI_SDL_MEMORY);
        CHECK(tkui_test_live_allocations() == allocations);
        CHECK(scene->calls == calls);
        CHECK(scene->width == previous_width && scene->height == previous_height);
        tkui_test_reset_allocations();
        CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
              TKUI_SDL_OK);
        CHECK(tkui_test_live_allocations() == allocations);
        CHECK(scene->calls == calls + 1);
        CHECK(scene->width == size.pixel_width && scene->height == size.pixel_height);
        full.right = size.pixel_width;
        full.bottom = size.pixel_height;
        CHECK(same_rect(scene->last_clip, full));
        check_full_scene(native, scene);
    }
    else
    {
        puts("Resize allocation check skipped: the window manager retained the original size.");
    }
    free(previous);
    /* Expose requires full disable even after a successfully displayed clean frame. */
    calls = scene->calls;
    event.type = TKUI_SDL_EVENT_EXPOSED;
    CHECK(tkui_sdl_canvas_handle(scene->canvas, &event) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls);
    event.window = window;
    CHECK(tkui_sdl_canvas_handle(scene->canvas, &event) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
          TKUI_SDL_OK);
    CHECK(scene->calls == calls + 1);
    CHECK(same_rect(scene->last_clip, full));
    check_full_scene(native, scene);
}

/**
 * @brief Draws the old framebuffer, then changes the native size to present once.
 * @param surface Borrowed old framebuffer, not NULL.
 * @param context Resize_native test_scene is not NULL; the window does not pass ownership.
 * @return The draw_scene; resize_changed result indicates the actual change in pixel size.
 */
static tkui_sdl_status draw_and_resize(tkui_raster_surface *surface, void *context)
{
    test_scene *scene = (test_scene *)context;
    tkui_sdl_status status = draw_scene(surface, context);
    if (scene->resize_native)
    {
        SDL_Window *native = scene->resize_native;
        int width, height;
        scene->resize_native = NULL;
        CHECK(resize_window(native, 208, 144));
        CHECK(SDL_GetWindowSizeInPixels(native, &width, &height));
        scene->resize_changed = width != surface->width || height != surface->height;
        /* The next frame should request the canvas itself, regardless of the previous native expose. */
        SDL_FlushEvent(SDL_EVENT_WINDOW_EXPOSED);
    }
    return status;
}

/**
 * @brief Reproduces the SDK size change between reading the geometry and displaying the finished frame.
 * @param window Live window of service, not NULL.
 * @param native The corresponding native window, not NULL.
 * @param scene A finished scene with a canvas, not NULL; the temporary borrowing is cleared by draw.
 * @return Returns nothing; an outdated frame does not stop the cycle, the next one is drawn entirely.
 */
static void test_resize_during_draw(tkui_sdl_window *window, SDL_Window *native, test_scene *scene)
{
    int calls = scene->calls;
    int exposed = 0;
    tkui_sdl_event event = { 0 };
    tkui_sdl_status status;
    CHECK(tkui_sdl_canvas_invalidate(scene->canvas, NULL) == TKUI_SDL_OK);
    scene->resize_native = native;
    scene->resize_changed = 0;
    status = tkui_sdl_canvas_render(scene->canvas, scene->background, draw_and_resize, scene);
    CHECK(status == TKUI_SDL_OK);
    CHECK(scene->calls == calls + 1);
    CHECK(scene->resize_changed);
    if (scene->resize_changed)
    {
        /* The next frame request is needed even if there is no new event from the compositor. */
        while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK)
        {
            if (event.type == TKUI_SDL_EVENT_EXPOSED && event.window == window)
            {
                exposed = 1;
            }
            tkui_sdl_event_clear(&event);
        }
        CHECK(exposed);
        CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
              TKUI_SDL_OK);
        CHECK(scene->calls == calls + 2);
        CHECK(scene->last_clip.left == 0 && scene->last_clip.top == 0);
        CHECK(scene->last_clip.right == scene->width && scene->last_clip.bottom == scene->height);
        check_full_scene(native, scene);
    }
}

/**
 * @brief Tests the atomic failure of the canvas creation and the first framebuffer allocation.
 * @param window Borrowed active window; not NULL.
 * @param scene Model for successful canvas creation and subsequent retry; not NULL.
 * @return Returns nothing; disables failover and saves the created canvas.
 */
static void test_allocation(tkui_sdl_window *window, test_scene *scene)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_canvas_create(window, &scene->canvas) == TKUI_SDL_MEMORY);
    CHECK(scene->canvas == NULL);
    CHECK(tkui_test_live_allocations() == baseline);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_canvas_create(window, &scene->canvas) == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline + 1);
    if (scene->canvas)
    {
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_canvas_render(scene->canvas, scene->background, draw_scene, scene) ==
              TKUI_SDL_MEMORY);
        CHECK(scene->calls == 0);
        CHECK(tkui_test_live_allocations() == baseline + 1);
        tkui_test_reset_allocations();
    }
}

#ifdef TACTIK_CANVAS_TEXT
/**
 * @brief Link the geometry of the drawn IME projection to the candidate area of the current window.
 * @param window Borrowed service window; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @return Returns nothing; input remains disabled, the original model is preserved.
 */
static void test_ime_geometry(tkui_sdl_window *window, SDL_Window *native)
{
    tkui_text_placement placement;
    tkui_core_rect caret;
    tkui_sdl_rect area;
    SDL_Rect actual;
    int cursor;
    if (!edit_view)
    {
        return;
    }
    CHECK(tkui_edit_view_geometry(edit_view, &placement, &caret) == TKUI_OK);
    area.x = placement.clip.left;
    area.y = placement.clip.top;
    area.width = placement.clip.right - placement.clip.left;
    area.height = placement.clip.bottom - placement.clip.top;
    CHECK(tkui_sdl_text_input(window, 1, NULL, 0) == TKUI_SDL_OK);
    CHECK(tkui_sdl_text_input_area_pixels(window, &area, caret.left) == TKUI_SDL_OK);
    CHECK(SDL_GetTextInputArea(native, &actual, &cursor));
    CHECK(cursor >= 0 && cursor <= actual.w);
    CHECK(SDL_TextInputActive(native));
    CHECK(tkui_sdl_text_input_clear(window) == TKUI_SDL_OK);
    CHECK(SDL_TextInputActive(native));
    CHECK(tkui_sdl_text_input(window, 0, NULL, 0) == TKUI_SDL_OK);
    CHECK(!SDL_TextInputActive(native));
}
#endif

#ifdef _WIN32
/** @brief The number of calls to the layout during the delivery of the test message. */
static int resize_calls;

/**
 * @brief Logs the request to the layout after the SDL message is passed.
 * @param window Borrowed window; address is not renamed.
 * @return Returns nothing, increases the call counter.
 */
static void count_resize(tkui_sdl_window *window)
{
    (void)window;
    ++resize_calls;
}

/**
 * @brief Closes a window within an SDL window procedure in a modal resize loop.
 * @param context The address of the owner pointer to the single test window, not NULL.
 * @param message Borrowing SDL message, not NULL.
 * @return false for closed window absorbed message, true for normal delivery.
 */
static bool SDLCALL close_in_dispatch(void *context, MSG *message)
{
    tkui_sdl_window **window = (tkui_sdl_window **)context;
    if (message->message == WM_WINDOWPOSCHANGED && *window)
    {
        /* DestroyWindow delivers messages itself. Remove the hook before the embedded call. */
        SDL_SetWindowsMessageHook(NULL, NULL);
        CHECK(tkui_sdl_window_destroy(*window) == TKUI_SDL_OK);
        *window = NULL;
        return false;
    }
    return true;
}

/**
 * @brief Checks the Win32 subclass removal before returning from DefSubclassProc.
 * @return Returns nothing, frees the window and restores the layout handler.
 */
static void test_close_in_dispatch(void)
{
    tkui_sdl_window *window = NULL;
    tkui_sdl_live_resize_fn previous;
    void *native = NULL;
    HWND handle;
    WINDOWPOS position = { 0 };
    CHECK(tkui_sdl_window_create("nested close", 96, 64, TKUI_SDL_WINDOW_RESIZABLE, &window) ==
          TKUI_SDL_OK);
    if (!window)
    {
        return;
    }
    CHECK(tkui_sdl_window_native_handle(window, &native) == TKUI_SDL_OK);
    handle = (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties((SDL_Window *)native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    CHECK(handle);
    previous = tkui_sdl_set_live_resize(count_resize);
    position.hwnd = handle;
    position.flags = SWP_NOMOVE | SWP_NOZORDER;
    SendMessageW(handle, WM_ENTERSIZEMOVE, 0, 0);
    SendMessageW(handle, WM_WINDOWPOSCHANGED, 0, (LPARAM)&position);
    CHECK(resize_calls > 0);
    resize_calls = 0;
    SDL_SetWindowsMessageHook(close_in_dispatch, &window);
    SendMessageW(handle, WM_WINDOWPOSCHANGED, 0, (LPARAM)&position);
    SDL_SetWindowsMessageHook(NULL, NULL);
    tkui_sdl_set_live_resize(previous);
    CHECK(!window && !IsWindow(handle) && resize_calls == 0);
    if (window)
    {
        CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    }
}
#endif

/**
 * @brief Runs canvas/IME checks and destroys resources in the order canvas, window, service.
 * @return 0 for success; 1 for contract violation or unavailability of SDL video driver.
 */
int main(void)
{
    tkui_sdl_window *window = NULL;
    tkui_sdl_canvas *invalid = NULL;
    tkui_sdl_canvas *second = NULL;
    SDL_Window *native;
    test_scene scene = { 0 };
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
#ifdef _WIN32
    SDL_malloc_func allocate;
    SDL_calloc_func allocate_zero;
    SDL_free_func release;
    SDL_GetMemoryFunctions(&allocate, &allocate_zero, &original_realloc, &release);
    main_thread = SDL_GetCurrentThreadID();
    CHECK(SDL_SetMemoryFunctions(allocate, allocate_zero, canvas_realloc, release));
#endif
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    if (failures)
    {
        return 1;
    }
    CHECK(tkui_sdl_window_create(
              "Tactik SDL canvas", 160, 96, TKUI_SDL_WINDOW_RESIZABLE, &window) == TKUI_SDL_OK);
    if (!window)
    {
        CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
        return 1;
    }
    native = native_window();
    CHECK(tkui_sdl_canvas_create(NULL, &invalid) == TKUI_SDL_ARGUMENT);
    CHECK(invalid == NULL);
    CHECK(tkui_sdl_canvas_create(window, NULL) == TKUI_SDL_ARGUMENT);
    test_allocation(window, &scene);
    CHECK(tkui_sdl_canvas_create(window, &second) == TKUI_SDL_OK);
    /* The window saves the viewer and buffer until the canvas is released. */
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_canvas_destroy(NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_invalidate(NULL, NULL) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_canvas_render(NULL, 0, draw_scene, &scene) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_canvas_handle(scene.canvas, NULL) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_request_redraw(NULL) == TKUI_SDL_ARGUMENT);
    if (scene.canvas && native)
    {
#ifdef TACTIK_CANVAS_TEXT
#ifdef _WIN32
        const char *font_path = "C:/Windows/Fonts/segoeui.ttf";
#else
        const char *font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
        CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &edit_font) == TKUI_TEXT_OK);
        {
            tkui_text_font *color_font = NULL;
            CHECK(tkui_text_font_open("color-fixture.ttf", 21, &color_font) == TKUI_TEXT_OK);
            CHECK(tkui_text_layout_create(
                      color_font, "\xf0\x9f\x9a\x80", TKUI_TEXT_AUTO, &color_layout) ==
                  TKUI_TEXT_OK);
            tkui_text_font_destroy(color_font);
            color_font = NULL;
            CHECK(tkui_text_font_open("bitmap-fixture.bdf", 13, &color_font) == TKUI_TEXT_OK);
            CHECK(tkui_text_layout_create(
                      color_font, "A\xd0\x96", TKUI_TEXT_AUTO, &bitmap_layout) == TKUI_TEXT_OK);
            CHECK(tkui_text_block_create_wrapped(
                      color_font, "AA\xd0\x96", TKUI_TEXT_AUTO, 0, 13, &text_block) ==
                  TKUI_TEXT_OK);
            CHECK(tkui_text_block_set_alignment(text_block, 26, TKUI_TEXT_ALIGN_RIGHT) ==
                  TKUI_TEXT_OK);
            tkui_text_font_destroy(color_font);
        }
        CHECK(tkui_edit_model_create(128, &edit_model) == TKUI_OK);
        CHECK(tkui_text_font_open("bitmap-fixture.bdf", 13, &label_font) == TKUI_TEXT_OK);
        CHECK(tkui_label_model_create("A\xd0\x96\nAA", &label_model) == TKUI_OK);
        CHECK(tkui_label_model_select(label_model, 0, 5) == TKUI_OK);
        CHECK(tkui_label_view_create(label_model, label_font, &label_view) == TKUI_OK);
        if (edit_font && edit_model)
        {
            CHECK(tkui_text_font_add_fallback(edit_font, font_path) == TKUI_TEXT_OK);
            CHECK(tkui_edit_model_set(edit_model, "fij \xd0\x99\xd1\x80 e\xcc\x81") == TKUI_OK);
            CHECK(tkui_edit_model_select(edit_model, 4, 8) == TKUI_OK);
            CHECK(tkui_sdl_edit_create(edit_model, &edit_input) == TKUI_OK);
            if (edit_input)
            {
                tkui_sdl_event composition = { 0 };
                unsigned actions;
                int start, length;
                const char *preedit;
                composition.type = TKUI_SDL_EVENT_COMPOSITION;
                composition.text = "\xd0\x96\xd1\x91";
                composition.text_start = 0;
                composition.text_length = 1;
                CHECK(tkui_sdl_edit_handle(edit_input, &composition, &actions) == TKUI_OK);
                preedit = tkui_sdl_edit_preedit(edit_input, &start, &length);
                CHECK(tkui_edit_model_project_preedit(
                          edit_model, preedit, start, length, &edit_display_model, &edit_preedit) ==
                      TKUI_OK);
                if (edit_display_model)
                {
                    CHECK(tkui_edit_view_create(edit_display_model, edit_font, &edit_view) ==
                          TKUI_OK);
                }
            }
        }
#endif
        scene.background = 0x00e6edf3u;
        scene.box_fill = 0x004d91d9u;
        scene.circle_fill = 0x008b6dceu;
        test_dirty(native, &scene);
#ifdef TACTIK_CANVAS_TEXT
        test_ime_geometry(window, native);
        if (edit_display_model)
        {
            /* The mask must replace the already displayed glyphs, including after resize. */
            tkui_edit_model_password(edit_display_model, 1);
            CHECK(tkui_sdl_canvas_invalidate(scene.canvas, NULL) == TKUI_SDL_OK);
            CHECK(tkui_sdl_canvas_render(scene.canvas, scene.background, draw_scene, &scene) ==
                  TKUI_SDL_OK);
            check_full_scene(native, &scene);
        }
#endif
        test_reentry(native, &scene);
        test_retry(native, &scene);
        test_resize(window, native, &scene);
        test_redraw_requests(window);
        test_resize_during_draw(window, native, &scene);
#ifdef TACTIK_CANVAS_TEXT
        test_ime_geometry(window, native);
#endif
    }
    CHECK(tkui_sdl_canvas_destroy(scene.canvas) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_canvas_destroy(second) == TKUI_SDL_OK);
#ifdef _WIN32
    if (!strcmp(SDL_GetCurrentVideoDriver(), "windows"))
    {
        /* Failure of SDL_AddEventWatch after window capture should return the held reference. */
        SDL_SetAtomicInt(&fail_watch, 1);
        CHECK(tkui_sdl_canvas_create(window, &invalid) == TKUI_SDL_MEMORY);
        CHECK(SDL_GetAtomicInt(&fail_watch) == 0 && invalid == NULL);
        SDL_SetAtomicInt(&fail_watch, 0);
    }
#endif
#ifdef TACTIK_CANVAS_TEXT
    if (edit_model)
    {
        CHECK(strcmp(tkui_edit_model_text(edit_model), "fij \xd0\x99\xd1\x80 e\xcc\x81") == 0);
    }
    tkui_edit_view_destroy(edit_view);
    tkui_edit_model_destroy(edit_display_model);
    tkui_sdl_edit_destroy(edit_input);
    tkui_edit_model_destroy(edit_model);
    tkui_text_font_destroy(edit_font);
    tkui_text_layout_destroy(color_layout);
    color_layout = NULL;
    tkui_text_layout_destroy(bitmap_layout);
    bitmap_layout = NULL;
    tkui_text_block_destroy(text_block);
    text_block = NULL;
    tkui_label_view_destroy(label_view);
    tkui_label_model_destroy(label_model);
    tkui_text_font_destroy(label_font);
    label_view = NULL;
    label_model = NULL;
    label_font = NULL;
    edit_view = NULL;
    edit_model = NULL;
    edit_font = NULL;
    edit_display_model = NULL;
    edit_input = NULL;
#endif
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
#ifdef _WIN32
    if (!strcmp(SDL_GetCurrentVideoDriver(), "windows"))
    {
        test_close_in_dispatch();
    }
#endif
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    if (!failures)
    {
        puts("SDL canvas, shared raster, dirty, resize and callback lifetime checks passed.");
    }
    return failures ? 1 : 0;
}
