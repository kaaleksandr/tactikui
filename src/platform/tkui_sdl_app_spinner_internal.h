/** @file tkui_sdl_app_spinner_internal.h @brief Measurement and general mapping of the public SDL ring. */
#ifndef TACTIK_SDL_APP_SPINNER_INTERNAL_H
#define TACTIK_SDL_APP_SPINNER_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_spinner_visual.h>

/**
 * @brief Measures standard 40 DIP diameter without fonts and independent caption.
 * @param node Live ProgressSpinner UI thread; not NULL, belongs to the window.
 * @param width Available width or -1; does not affect natural diameter.
 * @param vertical Zero for width, one for height; both sides are equal to 40 DIP.
 * @param extent Required output physical size without external padding.
 * @param context Unused. May be NULL.
 * @return OK; no memory is allocated, no numerical progression is changed.
 */
tkui_status tkui_sdl_app_spinner_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Draws semantic background and ring by common CPU renderer with current phase.
 * @param surface Borrowed framebuffer from component/ancestor/dirty clip; not NULL.
 * @param window Borrowed live window scale; not NULL, under SDK guard.
 * @param node The ProgressSpinner UI thread hosted; not NULL, no font resources.
 * @param background The actual background of the node with HC priority over the user colors.
 * @param now Monotonic milliseconds modulo 2^32 for the preserved phase.
 * @return SDL_OK or PLATFORM with inappropriate sizes; no memory and callbacks.
 */
tkui_sdl_status tkui_sdl_app_spinner_draw(tkui_raster_surface *surface,
                                          tkui_window *window,
                                          tkui_widget *node,
                                          tkui_color background,
                                          uint32_t now);
#endif
