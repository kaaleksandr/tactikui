/** @file test_sdl_popup.c @brief Actual SDL popup: parent, framebuffer, events and ownership. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; increases failures and outputs SDL error on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the condition once with the row number for diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Finds the only SDK window with the given parent independent of the internal wrapper.
 * @param parent Borrowed SDK parent or NULL for a standalone window.
 * @return Borrowed SDK window or NULL if absent/ambiguous; SDL array released.
 */
static SDL_Window *find_native(SDL_Window *parent)
{
    int count = 0, index, found = 0;
    SDL_Window **windows = SDL_GetWindows(&count), *result = NULL;
    for (index = 0; windows && index < count; ++index)
    {
        if (SDL_GetWindowParent(windows[index]) == parent)
        {
            ++found;
            result = windows[index];
        }
    }
    SDL_free(windows);
    return found == 1 ? result : NULL;
}

/**
 * @brief Draws CPU frame through service and independently reads pixel SDK surface.
 * @param window Borrowed live visible window/wrapper; not NULL.
 * @param native Its borrowed SDK window; not NULL, belongs to the wrapper.
 * @return Returns nothing; the temporary framebuffer is released before returning.
 */
static void present(tkui_sdl_window *window, SDL_Window *native)
{
    tkui_sdl_size size = { 0 };
    uint32_t *pixels;
    size_t count, index;
    Uint8 red = 0, green = 0, blue = 0, alpha = 0;
    SDL_Surface *surface;
    CHECK(SDL_SyncWindow(native));
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    CHECK(size.pixel_width > 0 && size.pixel_height > 0);
    if (size.pixel_width <= 0 || size.pixel_height <= 0)
    {
        return;
    }
    count = (size_t)size.pixel_width * size.pixel_height;
    pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    CHECK(pixels);
    if (!pixels)
    {
        return;
    }
    for (index = 0; index < count; ++index)
    {
        pixels[index] = 0xff124578u;
    }
    CHECK(tkui_sdl_window_present(window,
                                  pixels,
                                  size.pixel_width,
                                  size.pixel_height,
                                  (size_t)size.pixel_width * sizeof(*pixels),
                                  NULL) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface(native);
    CHECK(surface);
    if (surface)
    {
        CHECK(SDL_ReadSurfacePixel(
            surface, surface->w / 2, surface->h / 2, &red, &green, &blue, &alpha));
        CHECK(red == 0x12 && green == 0x45 && blue == 0x78 && alpha == 255);
    }
    free(pixels);
}

/**
 * @brief Retrieves the specified neutral event from the real queue after SDL_PushEvent.
 * @param window Borrowed expected wrapper window; not NULL.
 * @param type The expected neutral event type.
 * @return 1 if the event of the required window is received, otherwise 0; all missed payloads are released.
 */
static int receive(tkui_sdl_window *window, tkui_sdl_event_type type)
{
    tkui_sdl_event event = { 0 };
    uint64_t started = tkui_sdl_ticks();
    while (tkui_sdl_ticks() - started < 1000)
    {
        tkui_sdl_status status = tkui_sdl_wait(&event, 25);
        int found = status == TKUI_SDL_OK && event.window == window && event.type == type;
        tkui_sdl_event_clear(&event);
        if (found)
        {
            return 1;
        }
        if (status != TKUI_SDL_OK && status != TKUI_SDL_TIMEOUT)
        {
            return 0;
        }
    }
    return 0;
}

/**
 * @brief Checks the stream before creating a popup or attempting to destroy the parent.
 * @param context Borrowed root wrapper; main thread waits for SDL_WaitThread.
 * @return 0 for THREAD and zero output, otherwise 1; SDK window is not changed.
 */
static int foreign_thread(void *context)
{
    tkui_sdl_window *popup = (tkui_sdl_window *)(uintptr_t)1;
    if (tkui_sdl_window_create_popup((tkui_sdl_window *)context, 0, 0, 32, 24, 0, &popup) !=
            TKUI_SDL_THREAD ||
        popup)
    {
        return 1;
    }
    return tkui_sdl_window_destroy((tkui_sdl_window *)context) != TKUI_SDL_THREAD;
}

/**
 * @brief Checks the nested popup, its surface/events and parent destroy failure when the child is alive.
 * @param root Borrowed standalone visible window; not NULL.
 * @param native Borrowed SDK root; not NULL.
 * @return Returns nothing; all popups are destroyed up to root in main.
 */
static void test_popups(tkui_sdl_window *root, SDL_Window *native)
{
    tkui_sdl_window *popup = NULL, *child = NULL;
    SDL_Window *sdk_popup, *sdk_child, *probe;
    SDL_Event input = { 0 };
    tkui_sdl_event event = { 0 };
    SDL_WindowID removed_id;
    SDL_Cursor *cursor;
    const char *driver = SDL_GetCurrentVideoDriver();
    probe =
        SDL_CreatePopupWindow(native, 12, 24, 96, 64, SDL_WINDOW_POPUP_MENU | SDL_WINDOW_HIDDEN);
    if (!probe)
    {
        /* Dummy/offscreen may not support popup: check for honest failure without wrapper leakage. */
        CHECK(driver && SDL_strcmp(driver, "windows") && SDL_strcmp(driver, "x11") &&
              SDL_strcmp(driver, "wayland"));
        CHECK(tkui_sdl_window_create_popup(root, 12, 24, 96, 64, 0, &popup) == TKUI_SDL_PLATFORM);
        CHECK(!popup);
        return;
    }
    SDL_DestroyWindow(probe);
    CHECK(tkui_sdl_window_create_popup(root, 12, 24, 96, 64, TKUI_SDL_WINDOW_HIDDEN, &popup) ==
          TKUI_SDL_OK);
    if (!popup)
    {
        return;
    }
    sdk_popup = find_native(native);
    CHECK(sdk_popup && (SDL_GetWindowFlags(sdk_popup) & SDL_WINDOW_POPUP_MENU));
    if (!sdk_popup)
    {
        CHECK(tkui_sdl_window_destroy(popup) == TKUI_SDL_OK);
        return;
    }
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_BUSY && tkui_sdl_shutdown() == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_window_show(popup, 1) == TKUI_SDL_OK);
    if (sdk_popup)
    {
        present(popup, sdk_popup);
    }
    CHECK(tkui_sdl_window_create_popup(popup, 24, 12, 64, 48, TKUI_SDL_WINDOW_HIDDEN, &child) ==
          TKUI_SDL_OK);
    if (!child)
    {
        CHECK(tkui_sdl_window_destroy(popup) == TKUI_SDL_OK);
        return;
    }
    sdk_child = find_native(sdk_popup);
    CHECK(sdk_child && SDL_GetWindowParent(sdk_child) == sdk_popup);
    CHECK(tkui_sdl_window_destroy(popup) == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_window_show(child, 1) == TKUI_SDL_OK);
    if (!sdk_child)
    {
        CHECK(tkui_sdl_window_destroy(child) == TKUI_SDL_OK);
        CHECK(tkui_sdl_window_destroy(popup) == TKUI_SDL_OK);
        return;
    }
    present(child, sdk_child);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    input.type = SDL_EVENT_KEY_DOWN;
    input.key.windowID = SDL_GetWindowID(sdk_child);
    input.key.key = SDLK_F8;
    CHECK(SDL_PushEvent(&input));
    CHECK(receive(child, TKUI_SDL_EVENT_KEY_DOWN));
    CHECK(tkui_sdl_window_set_cursor(child, TKUI_SDL_CURSOR_POINTER) == TKUI_SDL_OK);
    SDL_zero(input);
    input.type = SDL_EVENT_WINDOW_MOUSE_ENTER;
    input.window.windowID = SDL_GetWindowID(sdk_child);
    CHECK(SDL_PushEvent(&input));
    CHECK(receive(child, TKUI_SDL_EVENT_POINTER_ENTER));
    cursor = SDL_GetCursor();
    SDL_zero(input);
    input.type = SDL_EVENT_WINDOW_MOUSE_LEAVE;
    input.window.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&input));
    CHECK(receive(root, TKUI_SDL_EVENT_POINTER_LEAVE) && SDL_GetCursor() == cursor);
    CHECK(tkui_sdl_window_show(root, 0) == TKUI_SDL_OK);
    CHECK(!SDL_GetDefaultCursor() || SDL_GetCursor() == SDL_GetDefaultCursor());
    removed_id = SDL_GetWindowID(sdk_child);
    CHECK(tkui_sdl_window_destroy(child) == TKUI_SDL_OK);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_zero(input);
    input.type = SDL_EVENT_KEY_DOWN;
    input.key.windowID = removed_id;
    input.key.key = SDLK_F8;
    CHECK(SDL_PushEvent(&input));
    SDL_zero(input);
    input.type = SDL_EVENT_KEY_DOWN;
    input.key.windowID = SDL_GetWindowID(native);
    input.key.key = SDLK_F9;
    CHECK(SDL_PushEvent(&input));
    {
        uint64_t started = tkui_sdl_ticks();
        int barrier = 0;
        /* Root F9 completes the queue after the late child F8, including the SDL sentinel poll. */
        while (tkui_sdl_ticks() - started < 1000 && !barrier)
        {
            tkui_sdl_status status = tkui_sdl_wait(&event, 25);
            if (status == TKUI_SDL_OK && event.type == TKUI_SDL_EVENT_KEY_DOWN)
            {
                CHECK(event.key != TKUI_SDL_KEY_F8);
                barrier = event.window == root && event.key == TKUI_SDL_KEY_F9;
            }
            tkui_sdl_event_clear(&event);
            if (status != TKUI_SDL_OK && status != TKUI_SDL_TIMEOUT)
            {
                break;
            }
        }
        CHECK(barrier);
    }
    tkui_sdl_event_clear(&event);
    CHECK(tkui_sdl_window_destroy(popup) == TKUI_SDL_OK);
}

/**
 * @brief Checks the popup service, including unknown flags, without app/text and exits SDL.
 * @return 0 on success, otherwise 1; all wrappers and SDK windows are destroyed before shutdown.
 */
int main(void)
{
    tkui_sdl_window *root = NULL, *invalid = (tkui_sdl_window *)(uintptr_t)1;
    SDL_Window *native;
    SDL_Thread *worker;
    int result = -1;
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Popup service", 320, 240, TKUI_SDL_WINDOW_HIDDEN, &root) ==
          TKUI_SDL_OK);
    if (!root)
    {
        CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
        return 1;
    }
    CHECK(tkui_sdl_window_create_popup(NULL, 0, 0, 32, 24, 0, &invalid) == TKUI_SDL_ARGUMENT &&
          !invalid);
    CHECK(tkui_sdl_window_create_popup(root, 0, 0, 0, 24, 0, &invalid) == TKUI_SDL_ARGUMENT &&
          !invalid);
    CHECK(tkui_sdl_window_create_popup(root, 0, 0, 32, -1, 0, &invalid) == TKUI_SDL_ARGUMENT &&
          !invalid);
    CHECK(tkui_sdl_window_create_popup(root, 0, 0, 32, 24, TKUI_SDL_WINDOW_RESIZABLE, &invalid) ==
              TKUI_SDL_ARGUMENT &&
          !invalid);
    /* Bit 4 is occupied TOOLTIP; unsupported bit 8 should not create a live child window. */
    CHECK(tkui_sdl_window_create_popup(root, 0, 0, 32, 24, 8, &invalid) == TKUI_SDL_ARGUMENT &&
          !invalid);
    CHECK(tkui_sdl_window_create_popup(root, 0, 0, 32, 24, 0, NULL) == TKUI_SDL_ARGUMENT);
    worker = SDL_CreateThread(foreign_thread, "popup-thread", root);
    CHECK(worker);
    if (worker)
    {
        SDL_WaitThread(worker, &result);
        CHECK(result == 0);
    }
    native = find_native(NULL);
    CHECK(native);
    CHECK(tkui_sdl_window_show(root, 1) == TKUI_SDL_OK);
    if (native)
    {
        present(root, native);
        test_popups(root, native);
    }
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    return failures ? 1 : 0;
}
