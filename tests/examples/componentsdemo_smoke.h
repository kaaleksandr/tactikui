/** @file componentsdemo_smoke.h @brief Native frame checks for the component gallery. */
#ifndef TACTIK_COMPONENTSDEMO_SMOKE_H
#define TACTIK_COMPONENTSDEMO_SMOKE_H
#include "sdl_smoke_surface.h"

/**
 * @brief Validate the presented gallery and optionally capture its first frame as a BMP.
 * @param demo Non-null running scene, with valid handles before the close request completes.
 * @return Nonzero for a rendered gallery with linked progress and a working compact scroll range.
 */
static int demo_capture(components_demo *demo)
{
    SDL_Window *native = (SDL_Window *)tkui_native_handle((tkui_widget *)demo->window);
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_SMOKE_CAPTURE");
    int width, height, x, y;
    if (!native || !sdl_app_smoke_surface(SDL_GetWindowSurface(native), path) ||
        tkui_get_value(demo->slider) != 75 || tkui_get_value(demo->progress) != 75 ||
        tkui_tab_view_get_current_index(demo->tabs) != 0)
    {
        return 0;
    }
    if (demo->compact &&
        (tkui_scroll_view_get_content_size(demo->scroll, &width, &height) != TKUI_OK ||
         tkui_scroll_view_set_offset(demo->scroll, 0, height) != TKUI_OK ||
         tkui_scroll_view_get_offset(demo->scroll, &x, &y) != TKUI_OK || x != 0 || y <= 0))
    {
        return 0;
    }
    demo_progress_value(demo, 50);
    return tkui_get_value(demo->progress) == 50 && tkui_get_value(demo->ring) == 50;
}

/**
 * @brief Queue window closure so the normal event loop first presents the gallery.
 * @param window Borrowed shown window with an SDL native handle.
 * @return Nonzero if the close request was queued or zero on platform error.
 */
static int demo_queue_close(tkui_window *window)
{
    SDL_Window *native = (SDL_Window *)tkui_native_handle((tkui_widget *)window);
    SDL_Event event = { 0 };
    if (!native)
    {
        return 0;
    }
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID(native);
    return SDL_PushEvent(&event);
}
#endif
