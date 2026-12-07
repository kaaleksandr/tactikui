/** @file tkui_sdl_app_splitter_internal.h @brief Internal SDL Splitter adapters. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_SPLITTER_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_SPLITTER_INTERNAL_H
#include "tkui_sdl_app_internal.h"

/**
 * @brief Collects the physical parameters of two panels and calls the common geometry.
 * @param node Live Splitter UI thread, not NULL; does not change state.
 * @param window Borrowed scale window, not NULL.
 * @param result Required geometry output, not NULL; saved on error.
 * @param children Optional array of two borrowed outputs, NULL is allowed.
 * @return OK or ARGUMENT; the menu does not occupy the panel, hidden children keep their slots.
 */
tkui_status tkui_sdl_app_splitter_metrics(const tkui_widget *node,
                                          const tkui_window *window,
                                          tkui_splitter_layout *result,
                                          tkui_widget **children);

/**
 * @brief Requests a local redraw of the handle state without refreshing the panels.
 * @param node Borrowed live Splitter with actual borders, not NULL.
 * @param window Borrowing canvas and scale owner, not NULL.
 * @return SDL_OK either geometry or canvas error, no handle allowed.
 */
tkui_sdl_status tkui_sdl_app_splitter_invalidate_handle(tkui_widget *node, tkui_window *window);

/**
 * @brief Handles pointer, keys and undo gesture under guards router.
 * @param node Live held Splitter, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window router, not NULL; gets input error.
 * @return 1 for absorbed event, otherwise 0; callbacks may close the window.
 */
int tkui_sdl_app_splitter_notify(tkui_widget *node,
                                 tkui_sdl_input_notice notice,
                                 const tkui_sdl_event *event,
                                 tkui_window *window);

/**
 * @brief Draws the local marker and focus Splitter with common AA shapes.
 * @param surface Borrowing framebuffer from component/ancestor/dirty clip, not NULL.
 * @param window Live frame window under SDK guard, not NULL.
 * @param node The placed Splitter, not NULL.
 * @param background The allowed actual surface of the parent in RGB.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM when geometry is broken; callbacks are not called.
 */
tkui_sdl_status tkui_sdl_app_splitter_draw(tkui_raster_surface *surface,
                                           tkui_window *window,
                                           tkui_widget *node,
                                           tkui_color background,
                                           uint32_t now);
#endif
