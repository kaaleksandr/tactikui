/** @file tkui_sdl_app_rating_internal.h @brief Caption, rendering and input SDL RatingControl. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_RATING_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_RATING_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_rating_visual.h>

/**
 * @brief Measures stars and optional single-line caption without external padding.
 * @param node A live RatingControl with a caption resource, not NULL.
 * @param width The available width is either -1; the single-line measure is independent of it.
 * @param vertical Zero for width, one for height.
 * @param extent Required output of physical pixels.
 * @param context Borrowed caption resource, not NULL; ownership is retained.
 * @return OK or shaping/memory error; geometry not published.
 */
tkui_status tkui_sdl_app_rating_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);
/**
 * @brief Prepares a common layout and caption for a single tree transaction.
 * @param window A live window with a valid scale, not NULL.
 * @param node The placed RatingControl, not NULL.
 * @return OK or error; pending geometry is confirmed along with caption/font.
 */
tkui_status tkui_sdl_app_rating_prepare(tkui_window *window, tkui_widget *node);
/**
 * @brief Processes the evaluation by mouse and keyboard under the guards router.
 * @param node A live held RatingControl, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live input window, not NULL.
 * @return 1 for processed command, otherwise 0; CHANGE can close the window.
 */
int tkui_sdl_app_rating_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window);
/**
 * @brief Draws fractional stars, caption and focus by common CPU renderer.
 * @param surface Borrowed framebuffer from dirty/ancestor clip, not NULL.
 * @param window Live frame window, not NULL.
 * @param node A RatingControl placed with a confirmed caption, not NULL.
 * @param background Actual RGB surface with the allowed style.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM on renderer error; callbacks are not available.
 */
tkui_sdl_status tkui_sdl_app_rating_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now);
#endif
