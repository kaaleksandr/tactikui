/** @file @brief Isolated OS window retrieval for Windows-timers prototypes. */
#ifndef TACTIK_DEMO_WINDOWS_HOST_H
#define TACTIK_DEMO_WINDOWS_HOST_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "tactik/tui.h"
#include <SDL3/SDL.h>

/**
 * @brief Gets the HWND of the top-level window only, keeping ownership with the library.
 * @param window Borrowed live window of UI thread; NULL returns NULL.
 * @return HWND or NULL; the descriptor is not closed by the calling code and does not refer to children.
 */
static HWND demo_windows_handle(tkui_window *window)
{
    SDL_Window *host = (SDL_Window *)tkui_native_handle((tkui_widget *)window);
    /* The public native handle is SDL_Window*, and the HWND is stored in the SDL properties. */
    return host ? (HWND)SDL_GetPointerProperty(
                      SDL_GetWindowProperties(host), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL)
                : NULL;
}

#endif
