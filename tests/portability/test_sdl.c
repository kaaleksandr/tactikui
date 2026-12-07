/**
 * @file test_sdl.c
 * @brief Checks for real SDL windows, framebuffer, text ownership, and neutral events.
 * @note SDL_VIDEO_DRIVER selects x11, wayland or Windows; graphical session required.
 */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <limits.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TACTIK_SDL_X11_POINTER_TARGET
#include <X11/Xlib.h>
#endif
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

/** @brief The number of violations returned from the normal CRT entry point. */
static int failures;

/**
 * @brief Logs the diagnostics of a failed request.
 * @param condition The condition to be tested; zero means error.
 * @param expression Borrowed check description with zero; not NULL.
 * @param line The line number of the source test.
 * @return Returns nothing; error increases the total counter.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Saves the expression and the test string without recalculating the argument. */
#define CHECK(condition) check((condition) != 0, #condition, __LINE__)

#ifdef TACTIK_SDL_X11_POINTER_TARGET
/**
 * @brief Checks the XCB hit test against independent Xlib coordinates and foreign overlay.
 * @param source Borrowed live window of X11 service; not NULL.
 * @param native Borrowed native source; not NULL.
 * @return Returns nothing; temporary windows are deleted, the system pointer is not moved.
 */
static void test_x11_pointer_target(tkui_sdl_window *source, SDL_Window *native)
{
    Display *display = (Display *)SDL_GetPointerProperty(
        SDL_GetWindowProperties(native), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
    Window source_id = (Window)SDL_GetNumberProperty(
        SDL_GetWindowProperties(native), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    tkui_sdl_window *receiver = NULL, *target = source;
    void *receiver_native = NULL;
    Window receiver_id, child, overlay;
    XWindowAttributes source_bounds, receiver_bounds;
    int local_x, local_y, width, height;
    float source_x, source_y, x = 17, y = 19, expected_x, expected_y;
    CHECK(display && source_id);
    CHECK(tkui_sdl_window_create("X11 receiver", 180, 120, TKUI_SDL_WINDOW_HIDDEN, &receiver) ==
          TKUI_SDL_OK);
    if (!receiver)
    {
        return;
    }
    CHECK(tkui_sdl_window_native_handle(receiver, &receiver_native) == TKUI_SDL_OK);
    receiver_id =
        (Window)SDL_GetNumberProperty(SDL_GetWindowProperties((SDL_Window *)receiver_native),
                                      SDL_PROP_WINDOW_X11_WINDOW_NUMBER,
                                      0);
    CHECK(tkui_sdl_window_show(receiver, 1) == TKUI_SDL_OK);
    CHECK(SDL_SetWindowPosition((SDL_Window *)receiver_native, 120, 120));
    CHECK(SDL_SetWindowAlwaysOnTop((SDL_Window *)receiver_native, true));
    CHECK(SDL_SyncWindow((SDL_Window *)receiver_native));
    XRaiseWindow(display, receiver_id);
    XSync(display, False);
    CHECK(XGetWindowAttributes(display, source_id, &source_bounds));
    CHECK(XGetWindowAttributes(display, receiver_id, &receiver_bounds));
    CHECK(SDL_GetWindowSize((SDL_Window *)receiver_native, &width, &height));
    expected_x = (float)(24.0 * width / receiver_bounds.width);
    expected_y = (float)(28.0 * height / receiver_bounds.height);
    CHECK(
        XTranslateCoordinates(display, receiver_id, source_id, 24, 28, &local_x, &local_y, &child));
    CHECK(SDL_GetWindowSize(native, &width, &height));
    source_x = (float)(((double)local_x + 0.25) * width / source_bounds.width);
    source_y = (float)(((double)local_y + 0.25) * height / source_bounds.height);
    CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
          TKUI_SDL_OK);
    CHECK(target == receiver && x == expected_x && y == expected_y);
    {
        Window stale = XCreateSimpleWindow(display, receiver_id, 0, 0, 8, 8, 0, 0, 0);
        CHECK(stale != None);
        XDestroyWindow(display, stale);
        XSync(display, False);
        /* The outdated XID error should be returned from the checked reply, saving the output. */
        CHECK(SDL_SetNumberProperty(
            SDL_GetWindowProperties(native), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, (Sint64)stale));
        CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
              TKUI_SDL_PLATFORM);
        CHECK(target == receiver && x == expected_x && y == expected_y);
        CHECK(SDL_SetNumberProperty(
            SDL_GetWindowProperties(native), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, (Sint64)source_id));
    }
    CHECK(tkui_sdl_window_pointer_target(source, FLT_MAX, 0, &target, &x, &y) == TKUI_SDL_ARGUMENT);
    CHECK(target == receiver && x == expected_x && y == expected_y);
    /* A child native overlay excludes the parent recipient, even though its geometry matches. */
    overlay = XCreateSimpleWindow(display, receiver_id, 0, 0, 100, 100, 0, 0, 0);
    CHECK(overlay != None);
    XMapRaised(display, overlay);
    XSync(display, False);
    CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
          TKUI_SDL_OK);
    CHECK(target == NULL && x == 0 && y == 0);
    XDestroyWindow(display, overlay);
    XSync(display, False);
    CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
          TKUI_SDL_OK);
    CHECK(target == receiver && x == expected_x && y == expected_y);
    CHECK(tkui_sdl_window_show(receiver, 0) == TKUI_SDL_OK);
    XSync(display, False);
    CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
          TKUI_SDL_OK);
    CHECK(target != receiver);
    CHECK(tkui_sdl_window_destroy(receiver) == TKUI_SDL_OK);
}
#endif

/**
 * @brief Checks the window search by event point regardless of the current mouse position.
 * @param source Borrowed live window of service; not NULL.
 * @param native Borrowed native window source; not NULL.
 * @return Returns nothing; checks for saved outputs and native hit test Windows/X11.
 */
static void test_pointer_target(tkui_sdl_window *source, SDL_Window *native)
{
    tkui_sdl_window *target = source;
    float x = 17, y = 19;
    CHECK(tkui_sdl_window_pointer_target(NULL, 0, 0, &target, &x, &y) == TKUI_SDL_ARGUMENT);
    CHECK(target == source && x == 17 && y == 19);
    CHECK(tkui_sdl_window_pointer_target(source, 0, 0, NULL, &x, &y) == TKUI_SDL_ARGUMENT);
#ifdef _WIN32
    {
        tkui_sdl_window *receiver = NULL;
        SDL_Window *receiver_native = NULL;
        HWND source_handle, receiver_handle;
        RECT bounds;
        POINT point = { 24, 28 };
        int width, height, receiver_width, receiver_height;
        float source_x, source_y, expected_x, expected_y;
        void *handle = NULL;
        source_handle = (HWND)SDL_GetPointerProperty(
            SDL_GetWindowProperties(native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
        if (!source_handle)
        {
            CHECK(tkui_sdl_window_pointer_target(source, 0, 0, &target, &x, &y) ==
                  TKUI_SDL_UNSUPPORTED);
            CHECK(target == source && x == 17 && y == 19);
            return;
        }
        CHECK(tkui_sdl_window_create(
                  "Pointer receiver", 180, 120, TKUI_SDL_WINDOW_HIDDEN, &receiver) == TKUI_SDL_OK);
        if (!receiver)
        {
            return;
        }
        CHECK(tkui_sdl_window_native_handle(receiver, &handle) == TKUI_SDL_OK);
        receiver_native = (SDL_Window *)handle;
        receiver_handle = (HWND)SDL_GetPointerProperty(
            SDL_GetWindowProperties(receiver_native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
        CHECK(receiver_handle != NULL);
        if (receiver_handle)
        {
            CHECK(tkui_sdl_window_show(receiver, 1) == TKUI_SDL_OK);
            /* Raise only the own window; cursor and keyboard focus are not moved. */
            CHECK(SetWindowPos(
                receiver_handle, HWND_TOPMOST, 120, 120, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE));
            CHECK(GetClientRect(receiver_handle, &bounds));
            CHECK(SDL_GetWindowSize(receiver_native, &receiver_width, &receiver_height));
            expected_x = (float)((double)point.x * receiver_width / bounds.right);
            expected_y = (float)((double)point.y * receiver_height / bounds.bottom);
            CHECK(ClientToScreen(receiver_handle, &point));
            CHECK(ScreenToClient(source_handle, &point));
            CHECK(GetClientRect(source_handle, &bounds));
            CHECK(SDL_GetWindowSize(native, &width, &height));
            /* A quarter pixel eliminates the float error on the floor boundary. */
            source_x = (float)(((double)point.x + 0.25) * width / bounds.right);
            source_y = (float)(((double)point.y + 0.25) * height / bounds.bottom);
            CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
                  TKUI_SDL_OK);
            CHECK(target == receiver && x == expected_x && y == expected_y);
            {
                SDL_Window *foreign = SDL_CreateWindow("Unregistered overlay", 180, 120, 0);
                CHECK(foreign != NULL);
                if (foreign)
                {
                    HWND foreign_handle = (HWND)SDL_GetPointerProperty(
                        SDL_GetWindowProperties(foreign), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
                    CHECK(foreign_handle != NULL);
                    CHECK(SetWindowPos(
                        foreign_handle, HWND_TOPMOST, 120, 120, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE));
                    CHECK(tkui_sdl_window_pointer_target(
                              source, source_x, source_y, &target, &x, &y) == TKUI_SDL_OK);
                    /* Search does not crash to a registered window under a foreign surface. */
                    CHECK(target == NULL && x == 0 && y == 0);
                    SDL_DestroyWindow(foreign);
                }
                CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
                      TKUI_SDL_OK);
                CHECK(target == receiver && x == expected_x && y == expected_y);
            }
            CHECK(tkui_sdl_window_pointer_target(source, FLT_MAX, 0, &target, &x, &y) ==
                  TKUI_SDL_ARGUMENT);
            CHECK(target == receiver && x == expected_x && y == expected_y);
            CHECK(tkui_sdl_window_show(receiver, 0) == TKUI_SDL_OK);
            CHECK(tkui_sdl_window_pointer_target(source, source_x, source_y, &target, &x, &y) ==
                  TKUI_SDL_OK);
            CHECK(target != receiver);
        }
        CHECK(tkui_sdl_window_destroy(receiver) == TKUI_SDL_OK);
    }
#else
#ifdef TACTIK_SDL_X11_POINTER_TARGET
    if (!strcmp(SDL_GetCurrentVideoDriver(), "x11"))
    {
        test_x11_pointer_target(source, native);
        return;
    }
#endif
    (void)native;
    CHECK(tkui_sdl_window_pointer_target(source, 0, 0, &target, &x, &y) == TKUI_SDL_UNSUPPORTED);
    CHECK(target == source && x == 17 && y == 19);
#endif
}

/**
 * @brief Finds the native window created by the test for independent testing of the framebuffer and queue.
 * @return Borrowed single window or NULL if expected configuration is broken.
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
 * @brief Reads the surface in the digital ARGB8888 regardless of the system order of channels.
 * @param native Borrowed active window; not NULL.
 * @param width The expected width in physical pixels.
 * @param height The expected height in physical pixels.
 * @return The owner image, released free, or NULL on error.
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
    pixels = (uint32_t *)malloc((size_t)width * height * 4);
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
 * @brief Checks the line pitch, channels and pixel integrity outside the dirty area.
 * @param window Borrowed service window; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @param padding The number of additional uint32_t in the string; checks for 0 and 7.
 * @return Returns nothing; comparison errors increase failures.
 */
static void test_present(tkui_sdl_window *window, SDL_Window *native, int padding)
{
    tkui_sdl_size size = { 0 };
    tkui_sdl_rect dirty = { -3, -2, 8, 7 };
    uint32_t *pixels, *snapshot;
    size_t stride;
    int x, y;
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    CHECK(size.width > 0 && size.height > 0 && size.pixel_width > 8 && size.pixel_height > 8);
    CHECK(size.display_scale > 0.0f);
    if (size.pixel_width <= 8 || size.pixel_height <= 8)
    {
        return;
    }
    stride = (size_t)size.pixel_width + padding;
    pixels = (uint32_t *)malloc(stride * size.pixel_height * 4);
    CHECK(pixels != NULL);
    if (!pixels)
    {
        return;
    }
    for (y = 0; y < size.pixel_height; ++y)
    {
        for (x = 0; x < (int)stride; ++x)
        {
            pixels[(size_t)y * stride + x] = x < size.pixel_width ? 0xff123456u : 0xfffefdfcu;
        }
    }
    CHECK(tkui_sdl_window_present(
              window, pixels, size.pixel_width, size.pixel_height, stride * 4, NULL) ==
          TKUI_SDL_OK);
    for (y = 0; y < size.pixel_height; ++y)
    {
        for (x = 0; x < size.pixel_width; ++x)
        {
            pixels[(size_t)y * stride + x] = 0xffe4a241u;
        }
    }
    CHECK(tkui_sdl_window_present(
              window, pixels, size.pixel_width, size.pixel_height, stride * 4, &dirty) ==
          TKUI_SDL_OK);
    snapshot = read_pixels(native, size.pixel_width, size.pixel_height);
    if (snapshot)
    {
        for (y = 0; y < size.pixel_height; ++y)
        {
            for (x = 0; x < size.pixel_width; ++x)
            {
                uint32_t expected = x < 5 && y < 5 ? 0x00e4a241u : 0x00123456u;
                if ((snapshot[(size_t)y * size.pixel_width + x] & 0xffffffu) != expected)
                {
                    CHECK(0);
                    free(snapshot);
                    free(pixels);
                    return;
                }
            }
        }
        free(snapshot);
    }
    /* The bottom right clip detects the buffered reading with equal pitch and format. */
    dirty.x = size.pixel_width - 5;
    dirty.y = size.pixel_height - 5;
    dirty.width = 9;
    dirty.height = 9;
    CHECK(tkui_sdl_window_present(
              window, pixels, size.pixel_width, size.pixel_height, stride * 4, &dirty) ==
          TKUI_SDL_OK);
    snapshot = read_pixels(native, size.pixel_width, size.pixel_height);
    if (snapshot)
    {
        for (y = 0; y < size.pixel_height; ++y)
        {
            for (x = 0; x < size.pixel_width; ++x)
            {
                int changed =
                    (x < 5 && y < 5) || (x >= size.pixel_width - 5 && y >= size.pixel_height - 5);
                uint32_t expected = changed ? 0x00e4a241u : 0x00123456u;
                if ((snapshot[(size_t)y * size.pixel_width + x] & 0xffffffu) != expected)
                {
                    CHECK(0);
                    free(snapshot);
                    free(pixels);
                    return;
                }
            }
        }
        free(snapshot);
    }
    dirty.x = INT_MAX;
    dirty.y = INT_MIN;
    dirty.width = INT_MAX;
    dirty.height = INT_MAX;
    CHECK(tkui_sdl_window_present(
              window, pixels, size.pixel_width, size.pixel_height, stride * 4, &dirty) ==
          TKUI_SDL_OK);
    CHECK(tkui_sdl_window_present(window, pixels, size.pixel_width, size.pixel_height, 1, NULL) ==
          TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_present(
              window, pixels, size.pixel_width - 1, size.pixel_height, stride * 4, NULL) ==
          TKUI_SDL_ARGUMENT);
    free(pixels);
}

/**
 * @brief Expects the required semantic event with a final overall deadline.
 * @param event Previously reset or filled snapshot; not NULL.
 * @param type The expected event type.
 * @return 1 for event received per second; 0 for error or timeout.
 */
static int wait_for(tkui_sdl_event *event, tkui_sdl_event_type type)
{
    uint64_t start = tkui_sdl_ticks();
    while (tkui_sdl_ticks() - start < 1000)
    {
        tkui_sdl_status status = tkui_sdl_wait(event, 25);
        if (status == TKUI_SDL_OK && event->type == type)
        {
            return 1;
        }
        if (status != TKUI_SDL_OK && status != TKUI_SDL_TIMEOUT)
        {
            CHECK(0);
            return 0;
        }
    }
    return 0;
}

/**
 * @brief Checks the physical IME area, the retention of activity, and the explicit cancellation of the composition.
 * @param window Borrowed active service window; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @return Returns nothing; stops input after validation.
 * @note Coordinates are compared with SDL, the system IME candidate window is not checked manually.
 */
static void test_text_input_area(tkui_sdl_window *window, SDL_Window *native)
{
    const tkui_sdl_rect areas[] = { { 7, 9, 101, 23 },
                                    { -7, -9, 101, 23 },
                                    { INT_MAX, INT_MAX, INT_MAX, INT_MAX },
                                    { INT_MIN, INT_MIN, INT_MAX, INT_MAX },
                                    { 7, 9, 0, 0 } };
    const int cursors[] = { INT_MIN, 19, INT_MAX };
    tkui_sdl_rect invalid = { 0, 0, -1, 10 };
    tkui_sdl_size size;
    SDL_Rect actual, saved;
    size_t area_index, cursor_index;
    int cursor, saved_cursor, active;
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    CHECK(tkui_sdl_text_input(window, 0, NULL, 0) == TKUI_SDL_OK);
    for (active = 0; active < 2; ++active)
    {
        if (active)
        {
            CHECK(tkui_sdl_text_input(window, 1, NULL, 0) == TKUI_SDL_OK);
        }
        for (area_index = 0; area_index < sizeof(areas) / sizeof(areas[0]); ++area_index)
        {
            const tkui_sdl_rect *area = &areas[area_index];
            int64_t left = area->x, top = area->y;
            int64_t right = left + area->width, bottom = top + area->height;
            left = left < 0 ? 0 : (left > size.pixel_width ? size.pixel_width : left);
            right = right < 0 ? 0 : (right > size.pixel_width ? size.pixel_width : right);
            top = top < 0 ? 0 : (top > size.pixel_height ? size.pixel_height : top);
            bottom = bottom < 0 ? 0 : (bottom > size.pixel_height ? size.pixel_height : bottom);
            for (cursor_index = 0; cursor_index < sizeof(cursors) / sizeof(cursors[0]);
                 ++cursor_index)
            {
                int64_t caret = cursors[cursor_index];
                int expected_x = (int)(left * size.width / size.pixel_width);
                int expected_y = (int)(top * size.height / size.pixel_height);
                int expected_right =
                    (int)((right * size.width + size.pixel_width - 1) / size.pixel_width);
                int expected_bottom =
                    (int)((bottom * size.height + size.pixel_height - 1) / size.pixel_height);
                caret = caret < left ? left : (caret > right ? right : caret);
                CHECK(tkui_sdl_text_input_area_pixels(window, area, cursors[cursor_index]) ==
                      TKUI_SDL_OK);
                CHECK(SDL_GetTextInputArea(native, &actual, &cursor));
                CHECK(actual.x == expected_x && actual.y == expected_y);
                CHECK(actual.w == (left == right ? 0 : expected_right - expected_x));
                CHECK(actual.h == (top == bottom ? 0 : expected_bottom - expected_y));
                CHECK(cursor == (int)(caret * size.width / size.pixel_width) - expected_x);
                CHECK(SDL_TextInputActive(native) == (active != 0));
            }
        }
        CHECK(SDL_GetTextInputArea(native, &saved, &saved_cursor));
        CHECK(tkui_sdl_text_input_area_pixels(window, &invalid, 0) == TKUI_SDL_ARGUMENT);
        CHECK(tkui_sdl_text_input_area_pixels(window, NULL, 0) == TKUI_SDL_ARGUMENT);
        CHECK(SDL_GetTextInputArea(native, &actual, &cursor));
        CHECK(actual.x == saved.x && actual.y == saved.y && actual.w == saved.w &&
              actual.h == saved.h && cursor == saved_cursor);
        CHECK(tkui_sdl_text_input_clear(window) == TKUI_SDL_OK);
        CHECK(SDL_TextInputActive(native) == (active != 0));
    }
    CHECK(tkui_sdl_text_input(window, 0, NULL, 0) == TKUI_SDL_OK);
}

/**
 * @brief Checks for separate delivery of commands, text, composition, and fraction wheel.
 * @param window Borrowed service window; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @return Nothing returns; all images are released before return.
 * @note The inserted events test the adapter; the actual IME input requires a manual script.
 */
static void test_events(tkui_sdl_window *window, SDL_Window *native)
{
    SDL_Event input = { 0 };
    tkui_sdl_event event = { 0 };
    tkui_sdl_rect area = { 4, 4, 100, 20 };
    char committed[] = "\xd0\x96\xf0\x9f\x98\x80";
    char *saved;
    CHECK(tkui_sdl_text_input(window, 1, &area, 12) == TKUI_SDL_OK);
    input.type = SDL_EVENT_KEY_DOWN;
    input.key.windowID = SDL_GetWindowID(native);
    input.key.key = SDLK_LEFT;
    input.key.mod = SDL_KMOD_CTRL | SDL_KMOD_SHIFT;
    input.key.repeat = true;
    CHECK(SDL_PushEvent(&input));
    CHECK(wait_for(&event, TKUI_SDL_EVENT_KEY_DOWN));
    CHECK(event.window == window && event.key == TKUI_SDL_KEY_LEFT && event.repeat);
    CHECK(event.modifiers == (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT) && !event.text);
    memset(&input, 0, sizeof(input));
    input.type = SDL_EVENT_TEXT_INPUT;
    input.text.windowID = SDL_GetWindowID(native);
    input.text.text = committed;
    CHECK(SDL_PushEvent(&input));
    CHECK(wait_for(&event, TKUI_SDL_EVENT_TEXT));
    CHECK(event.window == window && event.text && strcmp(event.text, committed) == 0);
    if (event.text)
    {
        saved = event.text;
        event.text = NULL;
        committed[0] = 'X';
        memset(&input, 0, sizeof(input));
        input.type = SDL_EVENT_TEXT_EDITING;
        input.edit.windowID = SDL_GetWindowID(native);
        input.edit.text = "\xd0\x96\xd1\x8f";
        input.edit.start = 1;
        input.edit.length = 1;
        CHECK(SDL_PushEvent(&input));
        CHECK(wait_for(&event, TKUI_SDL_EVENT_COMPOSITION));
        CHECK(event.text && strcmp(event.text, input.edit.text) == 0);
        CHECK(event.text_start == 1 && event.text_length == 1);
        CHECK(strcmp(saved, "\xd0\x96\xf0\x9f\x98\x80") == 0);
        tkui_sdl_release_text(saved);
    }
    memset(&input, 0, sizeof(input));
    input.type = SDL_EVENT_MOUSE_WHEEL;
    input.wheel.windowID = SDL_GetWindowID(native);
    input.wheel.x = 0.5f;
    input.wheel.y = -1.25f;
    input.wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    CHECK(SDL_PushEvent(&input));
    CHECK(wait_for(&event, TKUI_SDL_EVENT_WHEEL));
    CHECK(event.delta_x == -0.5f && event.delta_y == 1.25f);
    memset(&input, 0, sizeof(input));
    input.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    input.window.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&input));
    CHECK(wait_for(&event, TKUI_SDL_EVENT_CLOSE) && event.window == window);
    CHECK(tkui_sdl_text_input(window, 0, NULL, 0) == TKUI_SDL_OK);
    tkui_sdl_event_clear(&event);
}

/**
 * @brief Tests for dropping of button snapshot when hidden without a necessary loss of focus event.
 * @param window Borrowed service window; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @return Nothing is returned; errors increase failures, the snapshot is cleaned before returning.
 * @note The events are inserted in sequence: HIDDEN and MINIMIZED must complete the previous gesture themselves.
 */
static void test_buttons_after_hide(tkui_sdl_window *window, SDL_Window *native)
{
    const Uint32 hidden_types[] = { SDL_EVENT_WINDOW_HIDDEN, SDL_EVENT_WINDOW_MINIMIZED };
    tkui_sdl_event event = { 0 };
    size_t index;
    for (index = 0; index < sizeof(hidden_types) / sizeof(hidden_types[0]); ++index)
    {
        SDL_Event input = { 0 };
        input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        input.button.windowID = SDL_GetWindowID(native);
        input.button.button = SDL_BUTTON_LEFT;
        CHECK(SDL_PushEvent(&input));

        memset(&input, 0, sizeof(input));
        input.type = hidden_types[index];
        input.window.windowID = SDL_GetWindowID(native);
        CHECK(SDL_PushEvent(&input));

        memset(&input, 0, sizeof(input));
        input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        input.button.windowID = SDL_GetWindowID(native);
        input.button.button = SDL_BUTTON_RIGHT;
        CHECK(SDL_PushEvent(&input));
        input.type = SDL_EVENT_MOUSE_BUTTON_UP;
        CHECK(SDL_PushEvent(&input));

        CHECK(wait_for(&event, TKUI_SDL_EVENT_POINTER_DOWN));
        CHECK(event.window == window && event.button == TKUI_SDL_BUTTON_LEFT &&
              event.buttons == TKUI_SDL_BUTTON_LEFT);
        CHECK(wait_for(&event, TKUI_SDL_EVENT_HIDDEN) && event.window == window);
        CHECK(wait_for(&event, TKUI_SDL_EVENT_POINTER_DOWN));
        CHECK(event.window == window && event.button == TKUI_SDL_BUTTON_RIGHT &&
              event.buttons == TKUI_SDL_BUTTON_RIGHT);
        CHECK(wait_for(&event, TKUI_SDL_EVENT_POINTER_UP));
        CHECK(event.window == window && event.button == TKUI_SDL_BUTTON_RIGHT && !event.buttons);
    }
    tkui_sdl_event_clear(&event);
}

/**
 * @brief Tests the readability of the clipboard without outputting its contents.
 * @return Returns nothing; the possessing images are released.
 * @note TACTIK_TEST_CLIPBOARD=1 allows writing in an isolated graphic session; only text is
 * recovered, other formats are not saved.
 */
static void test_clipboard(void)
{
    char *previous = NULL, *copied = NULL;
    const char *roundtrip = SDL_getenv("TACTIK_TEST_CLIPBOARD");
    CHECK(tkui_sdl_clipboard_set("\xc0\xaf") == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_clipboard_get(&previous) == TKUI_SDL_OK);
    if (!previous)
    {
        return;
    }
    if (!roundtrip || strcmp(roundtrip, "1") != 0)
    {
        tkui_sdl_release_text(previous);
        return;
    }
    CHECK(tkui_sdl_clipboard_set("Tactik \xd0\x96\xf0\x9f\x98\x80") == TKUI_SDL_OK);
    CHECK(tkui_sdl_clipboard_get(&copied) == TKUI_SDL_OK);
    CHECK(copied && strcmp(copied, "Tactik \xd0\x96\xf0\x9f\x98\x80") == 0);
    CHECK(tkui_sdl_clipboard_set(previous) == TKUI_SDL_OK);
    tkui_sdl_release_text(copied);
    tkui_sdl_release_text(previous);
}

/**
 * @brief Checks for failure of window operations and for saving of outputs from the external stream.
 * @param context Borrowed live window; not NULL, retained until the thread is completed.
 * @return 0 if expected THREAD, otherwise 1; the total failures is not changed from another thread.
 */
static int SDLCALL wrong_thread(void *context)
{
    tkui_sdl_size size;
    tkui_sdl_event event = { 0 };
    tkui_sdl_cursor_kind cursor = TKUI_SDL_CURSOR_TEXT;
    int visible = 17, focused = 23, normal = 31;
    tkui_sdl_window *window = (tkui_sdl_window *)context;
    if (tkui_sdl_poll_after(&event, window, 0) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_POINTER) != TKUI_SDL_THREAD ||
        tkui_sdl_window_get_cursor(window, &cursor) != TKUI_SDL_THREAD ||
        cursor != TKUI_SDL_CURSOR_TEXT)
    {
        return 1;
    }
    if (tkui_sdl_window_size(window, &size) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_window_resize(window, 10, 10) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_window_normal(window, &normal) != TKUI_SDL_THREAD || normal != 31)
    {
        return 1;
    }
    if (tkui_sdl_window_set_limits(window, 0, 0, 0, 0) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_window_capture_pointer(window, 1) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_window_capture_pointer(window, 0) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_window_input_state(window, &visible, &focused) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_text_input_area_pixels(window, NULL, 0) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    if (tkui_sdl_text_input_clear(window) != TKUI_SDL_THREAD)
    {
        return 1;
    }
    return visible == 17 && focused == 23 ? 0 : 1;
}

/**
 * @brief Checks the client size request and the size invariance with invalid arguments.
 * @param window Borrowed displayed window; not NULL.
 * @return Returns nothing; waits for confirmation for no more than 2 seconds and keeps the event queue.
 */
static void test_window_resize(tkui_sdl_window *window)
{
    tkui_sdl_size before, after;
    Uint64 deadline;
    CHECK(tkui_sdl_window_size(window, &before) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_resize(NULL, 100, 100) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_resize(window, 0, 100) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_resize(window, 100, -1) == TKUI_SDL_ARGUMENT);
    /* Boundary errors are detected before the first SDK size request. */
    CHECK(tkui_sdl_window_set_limits(NULL, 0, 0, 0, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_limits(window, -1, 0, 0, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_limits(window, 0, -1, 0, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_limits(window, 0, 0, -1, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_limits(window, 0, 0, 0, -1) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_limits(window, 100, 0, 99, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_limits(window, 0, 100, 0, 99) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_size(window, &after) == TKUI_SDL_OK);
    CHECK(after.width == before.width && after.height == before.height);
    CHECK(tkui_sdl_window_resize(window, before.width + 16, before.height + 16) == TKUI_SDL_OK);
    deadline = SDL_GetTicks() + 2000;
    do
    {
        SDL_PumpEvents();
        CHECK(tkui_sdl_window_size(window, &after) == TKUI_SDL_OK);
        if (after.width == before.width + 16 && after.height == before.height + 16)
        {
            break;
        }
        SDL_Delay(1);
    }
    while (SDL_GetTicks() < deadline);
    CHECK(after.width == before.width + 16 && after.height == before.height + 16);
    CHECK(after.pixel_width > 0 && after.pixel_height > 0 && after.display_scale > 0);
}

/**
 * @brief Checks the actual window flags and atomic read failure on incorrect arguments.
 * @param window Borrowed live window of service; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @param expected_visible Expected visibility after creation or confirmed display: 0/1.
 * @return Returns nothing; does not change the visibility or focus of the window.
 */
static void test_window_input_state(tkui_sdl_window *window,
                                    SDL_Window *native,
                                    int expected_visible)
{
    int visible = 17, focused = 23;
    int normal = 31;
    /* The normal mode is defined by SDK flags even for a hidden window. */
    CHECK(tkui_sdl_window_normal(window, &normal) == TKUI_SDL_OK);
    CHECK(normal == !(SDL_GetWindowFlags(native) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED)));
    normal = 31;
    CHECK(tkui_sdl_window_normal(NULL, &normal) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_normal(window, NULL) == TKUI_SDL_ARGUMENT);
    CHECK(normal == 31);
    CHECK(tkui_sdl_window_input_state(window, &visible, &focused) == TKUI_SDL_OK);
    CHECK(visible == expected_visible);
    CHECK(focused == (SDL_GetKeyboardFocus() == native));
    if (!expected_visible)
    {
        CHECK(!focused);
    }
    visible = 17;
    focused = 23;
    CHECK(tkui_sdl_window_input_state(NULL, &visible, &focused) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_input_state(window, NULL, &focused) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_input_state(window, &visible, NULL) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_input_state(window, &visible, &visible) == TKUI_SDL_ARGUMENT);
    CHECK(visible == 17 && focused == 23);
}

/**
 * @brief Checks that the window without focus does not acquire or take a capture from another window.
 * @param window Borrowed test view window; not NULL.
 * @param native Borrowed corresponding SDL window; not NULL.
 * @return Returns nothing; the temporary hidden window is destroyed before returning.
 * @note The user focus is not changed. The actual capture is checked only if the source window
 * already has keyboard/mouse focus and the platform has confirmed the request with its flag.
 */
static void test_window_capture(tkui_sdl_window *window, SDL_Window *native)
{
    tkui_sdl_window *other = NULL;
    tkui_sdl_status status;
    SDL_WindowFlags capture_before;
    int focus_matches;
    int failures_before = failures;
    CHECK(tkui_sdl_window_capture_pointer(NULL, 1) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_capture_pointer(NULL, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_create("Tactik capture peer", 48, 32, TKUI_SDL_WINDOW_HIDDEN, &other) ==
          TKUI_SDL_OK);
    if (!other)
    {
        return;
    }
    CHECK(tkui_sdl_window_capture_pointer(other, 1) == TKUI_SDL_PLATFORM);
    CHECK(tkui_sdl_window_capture_pointer(other, 0) == TKUI_SDL_OK);
    focus_matches = SDL_GetKeyboardFocus() == native && SDL_GetMouseFocus() == native;
    capture_before = SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE;
    status = tkui_sdl_window_capture_pointer(window, 1);
    CHECK(status == TKUI_SDL_OK || status == TKUI_SDL_PLATFORM);
    if (!focus_matches)
    {
        /* Previously one keyboard focus gave a false OK and left capture_desired in SDL. */
        CHECK(status == TKUI_SDL_PLATFORM);
        CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE) == capture_before);
        if (SDL_GetKeyboardFocus() == native && SDL_GetMouseFocus() != native)
        {
            CHECK(tkui_sdl_capture_pointer(1) == TKUI_SDL_PLATFORM);
            if (failures == failures_before)
            {
                puts("Capture without mouse focus correctly refused despite keyboard focus.");
            }
        }
    }
    if (status == TKUI_SDL_OK)
    {
        CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE) != 0);
        CHECK(tkui_sdl_window_capture_pointer(other, 0) == TKUI_SDL_OK);
        CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE) != 0);
        CHECK(tkui_sdl_window_capture_pointer(other, 1) == TKUI_SDL_PLATFORM);
        CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE) != 0);
        if (failures == failures_before)
        {
            puts("Window-scoped native capture ownership checks passed.");
        }
    }
    else
    {
        puts("Native capture ownership check skipped: "
             "no shared keyboard/mouse focus or capture support.");
    }
    CHECK(tkui_sdl_window_capture_pointer(window, 0) == TKUI_SDL_OK);
    if (!SDL_GetMouseState(NULL, NULL))
    {
        /* The explicit request is removed; SDL is allowed to keep the auto capture while the physical button is pressed. */
        CHECK((SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE) == 0);
    }
    CHECK(tkui_sdl_window_capture_pointer(other, 0) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_destroy(other) == TKUI_SDL_OK);
}

/**
 * @brief Deliver the cursor ownership event through the real SDL queue.
 * @param native Borrowed active SDL window; not NULL.
 * @param enter A non-zero value means ENTER, zero means LEAVE.
 * @return Returns nothing; checks the translation of the event and releases its snapshot.
 */
static void cursor_event(SDL_Window *native, int enter)
{
    SDL_Event event = { 0 };
    tkui_sdl_event translated = { 0 };
    event.type = enter ? SDL_EVENT_WINDOW_MOUSE_ENTER : SDL_EVENT_WINDOW_MOUSE_LEAVE;
    event.window.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&event));
    CHECK(
        wait_for(&translated, enter ? TKUI_SDL_EVENT_POINTER_ENTER : TKUI_SDL_EVENT_POINTER_LEAVE));
    tkui_sdl_event_clear(&translated);
}

/**
 * @brief Checks input/drag forms, both resize axes and isolation of common queue windows.
 * @param window Borrowed registered service window; not NULL.
 * @param native Its borrowed SDL window; not NULL.
 * @return Returns nothing; the second window is destroyed, the first returns to default.
 */
static void test_cursors(tkui_sdl_window *window, SDL_Window *native)
{
    tkui_sdl_cursor_kind kind = TKUI_SDL_CURSOR_TEXT;
    tkui_sdl_window *other = NULL;
    SDL_Window **windows, *other_native = NULL;
    SDL_Cursor *pointer, *text;
    SDL_Cursor *probe_pointer = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    SDL_Cursor *probe_text = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
    SDL_Cursor *probe_resize = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
    tkui_sdl_event pending = { 0 };
    int count, index;
    CHECK(tkui_sdl_window_get_cursor(window, &kind) == TKUI_SDL_OK);
    CHECK(kind == TKUI_SDL_CURSOR_DEFAULT);
    CHECK(tkui_sdl_window_set_cursor(NULL, TKUI_SDL_CURSOR_POINTER) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_get_cursor(window, NULL) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_set_cursor(window, (tkui_sdl_cursor_kind)99) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_window_get_cursor(window, &kind) == TKUI_SDL_OK &&
          kind == TKUI_SDL_CURSOR_DEFAULT);
    CHECK(tkui_sdl_window_create("cursor peer", 80, 60, TKUI_SDL_WINDOW_HIDDEN, &other) ==
          TKUI_SDL_OK);
    if (!other)
    {
        SDL_DestroyCursor(probe_pointer);
        SDL_DestroyCursor(probe_text);
        SDL_DestroyCursor(probe_resize);
        return;
    }
    windows = SDL_GetWindows(&count);
    for (index = 0; windows && index < count; ++index)
    {
        if (windows[index] != native)
        {
            other_native = windows[index];
        }
    }
    SDL_free(windows);
    CHECK(other_native);
    /* Initial events are not part of the managed sequence of pointer ownership. */
    while (tkui_sdl_wait(&pending, 0) == TKUI_SDL_OK)
    {
    }
    tkui_sdl_event_clear(&pending);
    CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_POINTER) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_set_cursor(other, TKUI_SDL_CURSOR_TEXT) == TKUI_SDL_OK);
    cursor_event(native, 1);
    pointer = SDL_GetCursor();
    if (probe_pointer)
    {
        CHECK(pointer && pointer != SDL_GetDefaultCursor());
    }
    CHECK(tkui_sdl_window_set_cursor(other, TKUI_SDL_CURSOR_TEXT) == TKUI_SDL_OK);
    CHECK(SDL_GetCursor() == pointer);
    if (other_native)
    {
        cursor_event(other_native, 1);
        text = SDL_GetCursor();
        if (probe_text)
        {
            CHECK(text && text != SDL_GetDefaultCursor());
            if (probe_pointer)
            {
                CHECK(text != pointer);
            }
        }
        CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_DEFAULT) == TKUI_SDL_OK);
        CHECK(SDL_GetCursor() == text);
        /* Late LEAVE of the old window does not drop the already applied cursor of the new one. */
        cursor_event(native, 0);
        CHECK(SDL_GetCursor() == text);
    }
    CHECK(tkui_sdl_window_destroy(other) == TKUI_SDL_OK);
    CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
    CHECK(tkui_sdl_window_get_cursor(other, &kind) == TKUI_SDL_ARGUMENT);
    CHECK(kind == TKUI_SDL_CURSOR_DEFAULT);
    CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_POINTER) == TKUI_SDL_OK);
    cursor_event(native, 1);
    CHECK(SDL_GetCursor() == pointer);
    if (probe_pointer)
    {
        /* The removal of our ownership should not destroy or replace another SDL cursor. */
        CHECK(SDL_SetCursor(probe_pointer));
        cursor_event(native, 0);
        CHECK(SDL_GetCursor() == probe_pointer);
        CHECK(SDL_SetCursor(SDL_GetDefaultCursor()));
        cursor_event(native, 1);
        CHECK(SDL_GetCursor() == pointer);
    }
    CHECK(tkui_sdl_window_show(window, 0) == TKUI_SDL_OK);
    CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
    CHECK(tkui_sdl_window_show(window, 1) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_RESIZE_HORIZONTAL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_get_cursor(window, &kind) == TKUI_SDL_OK &&
          kind == TKUI_SDL_CURSOR_RESIZE_HORIZONTAL);
    cursor_event(native, 1);
    if (probe_resize)
    {
        CHECK(SDL_GetCursor() && SDL_GetCursor() != SDL_GetDefaultCursor());
        CHECK(SDL_GetCursor() != pointer);
    }
    cursor_event(native, 0);
    CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
    CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_DEFAULT) == TKUI_SDL_OK);
    SDL_DestroyCursor(probe_pointer);
    SDL_DestroyCursor(probe_text);
    SDL_DestroyCursor(probe_resize);
    {
        /* MOVE also belongs to the service: exiting the window must restore the default. */
        SDL_Cursor *probe_move = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
        CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_MOVE) == TKUI_SDL_OK);
        CHECK(tkui_sdl_window_get_cursor(window, &kind) == TKUI_SDL_OK &&
              kind == TKUI_SDL_CURSOR_MOVE);
        cursor_event(native, 1);
        if (probe_move)
        {
            CHECK(SDL_GetCursor() && SDL_GetCursor() != SDL_GetDefaultCursor());
        }
        cursor_event(native, 0);
        CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
        CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_DEFAULT) == TKUI_SDL_OK);
        SDL_DestroyCursor(probe_move);
    }
    {
        /* Vertical resize has an independent cache and also releases ownership on leave. */
        SDL_Cursor *probe_vertical = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
        CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_RESIZE_VERTICAL) == TKUI_SDL_OK);
        CHECK(tkui_sdl_window_get_cursor(window, &kind) == TKUI_SDL_OK &&
              kind == TKUI_SDL_CURSOR_RESIZE_VERTICAL);
        cursor_event(native, 1);
        if (probe_vertical)
        {
            CHECK(SDL_GetCursor() && SDL_GetCursor() != SDL_GetDefaultCursor());
        }
        cursor_event(native, 0);
        CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
        CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_DEFAULT) == TKUI_SDL_OK);
        SDL_DestroyCursor(probe_vertical);
    }
    {
        const tkui_sdl_cursor_kind requests[] = { TKUI_SDL_CURSOR_CROSS, TKUI_SDL_CURSOR_NO };
        const SDL_SystemCursor systems[] = { SDL_SYSTEM_CURSOR_CROSSHAIR,
                                             SDL_SYSTEM_CURSOR_NOT_ALLOWED };
        SDL_Cursor *previous_drag = NULL;
        int previous_available = 0;
        size_t position;
        for (position = 0; position < sizeof(requests) / sizeof(requests[0]); ++position)
        {
            /* Both drag forms use their own caches and are shot on a regular LEAVE. */
            SDL_Cursor *probe = SDL_CreateSystemCursor(systems[position]);
            SDL_Cursor *current_drag;
            CHECK(tkui_sdl_window_set_cursor(window, requests[position]) == TKUI_SDL_OK);
            CHECK(tkui_sdl_window_get_cursor(window, &kind) == TKUI_SDL_OK &&
                  kind == requests[position]);
            cursor_event(native, 1);
            current_drag = SDL_GetCursor();
            if (probe)
            {
                CHECK(current_drag && current_drag != SDL_GetDefaultCursor());
                if (previous_available)
                {
                    CHECK(current_drag != previous_drag);
                }
            }
            CHECK(tkui_sdl_window_set_cursor(window, requests[position]) == TKUI_SDL_OK);
            CHECK(SDL_GetCursor() == current_drag);
            cursor_event(native, 0);
            CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
            cursor_event(native, 1);
            CHECK(SDL_GetCursor() == current_drag);
            cursor_event(native, 0);
            CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
            CHECK(tkui_sdl_window_set_cursor(window, TKUI_SDL_CURSOR_DEFAULT) == TKUI_SDL_OK);
            previous_drag = current_drag;
            previous_available = probe != NULL;
            SDL_DestroyCursor(probe);
        }
    }
}

/**
 * @brief Checks the selection of a new part of the queue, the ownership of the text and the order.
 * @param owner Borrowed live window of service; not NULL.
 * @param native Borrowed SDL handle owner; not NULL.
 * @return Returns nothing; closes the temporary window and clears the test queue.
 */
static void test_modal_poll(tkui_sdl_window *owner, SDL_Window *native)
{
    tkui_sdl_window *other = NULL;
    void *other_native = NULL;
    tkui_sdl_event event = { 0 };
    SDL_Event queued = { 0 }, saved[4] = { { 0 } };
    SDL_EventFilter previous_filter = NULL, current_filter = NULL;
    void *previous_context = NULL, *current_context = NULL;
    const uint64_t started = 10;
    CHECK(tkui_sdl_window_create("modal receiver", 100, 80, TKUI_SDL_WINDOW_HIDDEN, &other) ==
          TKUI_SDL_OK);
    if (!other)
    {
        return;
    }
    CHECK(tkui_sdl_window_native_handle(other, &other_native) == TKUI_SDL_OK);
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_GetEventFilter(&previous_filter, &previous_context);

    queued.type = SDL_EVENT_KEY_DOWN;
    queued.key.windowID = SDL_GetWindowID((SDL_Window *)other_native);
    queued.common.timestamp = started - 1;
    CHECK(SDL_PushEvent(&queued));
    queued.common.timestamp = started;
    queued.key.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&queued));
    queued.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    CHECK(SDL_PushEvent(&queued));
    queued.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&queued));
    memset(&queued, 0, sizeof(queued));
    queued.type = SDL_EVENT_TEXT_INPUT;
    queued.common.timestamp = started;
    queued.text.windowID = SDL_GetWindowID((SDL_Window *)other_native);
    queued.text.text = "Ж🚀";
    CHECK(SDL_PushEvent(&queued));
    queued.type = SDL_EVENT_TEXT_EDITING;
    queued.edit.text = "е́";
    queued.edit.start = 1;
    queued.edit.length = 2;
    CHECK(SDL_PushEvent(&queued));

    CHECK(tkui_sdl_poll_after(NULL, owner, started) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_poll_after(&event, owner, started) == TKUI_SDL_OK);
    CHECK(event.type == TKUI_SDL_EVENT_TEXT && event.window == other);
    CHECK(event.text && !strcmp(event.text, "Ж🚀"));
    CHECK(tkui_sdl_poll_after(&event, owner, started) == TKUI_SDL_OK);
    CHECK(event.type == TKUI_SDL_EVENT_COMPOSITION && event.window == other);
    CHECK(event.text && !strcmp(event.text, "е́"));
    CHECK(event.text_start == 1 && event.text_length == 2);
    CHECK(tkui_sdl_poll_after(&event, owner, started) == TKUI_SDL_TIMEOUT);
    CHECK(!event.text && !event.window);
    CHECK(SDL_PeepEvents(saved, 4, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) == 4);
    CHECK(saved[0].type == SDL_EVENT_KEY_DOWN && saved[0].common.timestamp == started - 1);
    CHECK(saved[1].type == SDL_EVENT_KEY_DOWN && saved[1].key.windowID == SDL_GetWindowID(native));
    CHECK(saved[2].type == SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    CHECK(saved[3].type == SDL_EVENT_QUIT);
    /* Without an owner, new window events are available, but the previous input and QUIT are still deferred. */
    CHECK(tkui_sdl_poll_after(&event, NULL, started) == TKUI_SDL_OK);
    CHECK(event.type == TKUI_SDL_EVENT_KEY_DOWN && event.window == owner);
    CHECK(tkui_sdl_poll_after(&event, NULL, started) == TKUI_SDL_OK);
    CHECK(event.type == TKUI_SDL_EVENT_CLOSE && event.window == owner);
    CHECK(tkui_sdl_poll_after(&event, NULL, started) == TKUI_SDL_TIMEOUT);
    SDL_GetEventFilter(&current_filter, &current_context);
    CHECK(current_filter == previous_filter && current_context == previous_context);
    tkui_sdl_event_clear(&event);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    CHECK(tkui_sdl_window_destroy(other) == TKUI_SDL_OK);
}

/**
 * @brief Verify that a host can select its own IME UI and framebuffer before video initialization.
 * @return No return value. Releases the video reference and resets the test hints.
 */
static void test_host_hints(void)
{
    CHECK(SDL_SetHintWithPriority(SDL_HINT_IME_IMPLEMENTED_UI, "candidates", SDL_HINT_OVERRIDE));
    CHECK(SDL_SetHintWithPriority(SDL_HINT_FRAMEBUFFER_ACCELERATION, "1", SDL_HINT_OVERRIDE));
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI) &&
          strcmp(SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI), "candidates") == 0);
    CHECK(SDL_GetHintBoolean(SDL_HINT_FRAMEBUFFER_ACCELERATION, false));
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(SDL_GetHintBoolean(SDL_HINT_FRAMEBUFFER_ACCELERATION, false));
    SDL_ResetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION);
    SDL_ResetHint(SDL_HINT_IME_IMPLEMENTED_UI);
}

/**
 * @brief Check window services, framebuffer and IME defaults, and host hint ownership.
 * @return 0 for success; 1 for error or no working graphical session.
 */
int main(void)
{
    tkui_sdl_window *window = NULL, *invalid = NULL;
    SDL_Window *native;
    SDL_Thread *thread;
    tkui_sdl_event event = { 0 };
    int thread_result = 1;
    int framebuffer_unset;
    uint64_t before;
    SDL_SetMainReady();
    /* The test link itself should not disappear when the video service is finished. */
    CHECK(SDL_InitSubSystem(SDL_INIT_EVENTS));
    framebuffer_unset = SDL_GetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION) == NULL;
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    if (!SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "SDL_IME_IMPLEMENTED_UI"))
    {
        CHECK(SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI) &&
              strcmp(SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI), "composition") == 0);
    }
    if (failures)
    {
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
        return 1;
    }
    if (framebuffer_unset && !strcmp(SDL_GetCurrentVideoDriver(), "x11"))
    {
        CHECK(!SDL_GetHintBoolean(SDL_HINT_FRAMEBUFFER_ACCELERATION, true));
    }
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("\xc0\xaf", 160, 96, 0, &invalid) == TKUI_SDL_ARGUMENT);
    CHECK(!invalid);
    CHECK(tkui_sdl_window_create(
              "Tactik SDL portability", 160, 96, TKUI_SDL_WINDOW_HIDDEN, &window) == TKUI_SDL_OK);
    if (!window)
    {
        CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
        CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
        return 1;
    }
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_BUSY);
    native = native_window();
    if (native)
    {
        test_window_input_state(window, native, 0);
    }
    CHECK(tkui_sdl_window_show(window, 1) == TKUI_SDL_OK);
    CHECK(wait_for(&event, TKUI_SDL_EVENT_SHOWN));
    if (native)
    {
        test_window_input_state(window, native, 1);
        test_pointer_target(window, native);
        test_window_resize(window);
        test_present(window, native, 0);
        test_present(window, native, 7);
        test_window_capture(window, native);
        test_events(window, native);
        test_text_input_area(window, native);
        test_buttons_after_hide(window, native);
        test_cursors(window, native);
        test_clipboard();
        test_modal_poll(window, native);
    }
    thread = SDL_CreateThread(wrong_thread, "tactik-thread-check", window);
    CHECK(thread != NULL);
    if (thread)
    {
        SDL_WaitThread(thread, &thread_result);
        CHECK(thread_result == 0);
    }
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    tkui_sdl_event_clear(&event);
    while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK)
    {
        /* Late window events should not return a destroyed window. */
        CHECK(event.window == NULL);
    }
    before = tkui_sdl_ticks();
    CHECK(tkui_sdl_wait(&event, 15) == TKUI_SDL_TIMEOUT);
    CHECK(tkui_sdl_ticks() - before >= 10);
    CHECK(tkui_sdl_ticks() - before < 1000);
    CHECK(event.type == TKUI_SDL_EVENT_NONE && event.text == NULL);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_NOT_INITIALIZED);
    CHECK(SDL_WasInit(SDL_INIT_EVENTS) == SDL_INIT_EVENTS);
    if (framebuffer_unset)
    {
        CHECK(!SDL_GetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION));
    }
    test_host_hints();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    tkui_sdl_event_clear(&event);
    if (!failures)
    {
        puts("SDL window, surface, event and lifetime checks passed.");
    }
    return failures ? 1 : 0;
}
