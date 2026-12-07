/** @file tkui_sdl_app_scroll_internal.h @brief Geometry and input of the virtual SDL ScrollView. */
#ifndef TACTIK_SDL_APP_SCROLL_INTERNAL_H
#define TACTIK_SDL_APP_SCROLL_INTERNAL_H
#include "tkui_sdl_app_internal.h"

/**
 * @brief Reads the maximum physical position of the allowed axis.
 * @param node Live ScrollView with placed geometry, not NULL.
 * @param vertical Zero selects the horizontal axis, one the vertical axis.
 * @return Non-negative position; disabled axis returns zero.
 */
int tkui_sdl_app_scroll_limit(const tkui_widget *node, int vertical);

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Updates the internal hover axis against the published geometry and pointer snapshot window.
 * @param node The held ScrollView of the UI thread is not NULL; ownership does not change.
 * @return It does not return anything; it does not change the hover/capture router and does not call callbacks.
 */
void tkui_sdl_app_scroll_update_hover(tkui_widget *node);
/**
 * @brief Draws both bands of the common CPU rendering, keeping the dirty clip.
 * @param surface Borrowed framebuffer, not NULL.
 * @param window Borrowed scale window, not NULL.
 * @param node Borrowed ScrollView, not NULL.
 * @param background The allowed background of the parent RGB.
 * @param now Milliseconds of visual transition by module 2^32.
 * @return SDL_OK or PLATFORM when the general rendering is not working.
 */
tkui_sdl_status tkui_sdl_app_scroll_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now);

/**
 * @brief Handles keys and pointer gesture bars under router guards.
 * @param node Live ScrollView, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window A live held window, not NULL.
 * @return 1 for the absorbed command; properties and scroll do not create CHANGE.
 */
int tkui_sdl_app_scroll_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window);

/**
 * @brief Passes the unabsorbed wheel to the nearest ScrollView with available range.
 * @param node Borrowing source node, not NULL.
 * @param event Borrowed WHEEL snapshot, not NULL.
 * @param window A live held window, not NULL.
 * @return 1 when delta is consumed, otherwise 0 on the edge of all ancestors.
 */
int tkui_sdl_app_scroll_wheel(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window);

/**
 * @brief Updates active channels and overall deadline without creating idle timers.
 * @param window The held UI thread window, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline The mandatory minimum of the next awakening.
 * @return OK or placement/SDK error; failure to prepare preserves previous resources.
 */
tkui_status tkui_sdl_app_scroll_frame(tkui_window *window, uint64_t now, uint64_t *deadline);

/**
 * @brief Immediately opens the focused node in all nested viewports.
 * @param node Live component or NULL; no user callbacks are called.
 * @return Returns nothing; the error is stored in the application.
 */
void tkui_sdl_app_scroll_reveal_focus(tkui_widget *node);
#endif
#endif
