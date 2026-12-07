/** @file tkui_sdl_app_tooltip_internal.h @brief Ownership and deadlines of SDL tips. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_TOOLTIP_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_TOOLTIP_INTERNAL_H
#include "tkui_sdl_app_internal.h"

#ifdef TACTIK_SDL_APP_TEXT
/** @brief Own popup window; label/font live until destroy, app borrowed. */
typedef struct tkui_sdl_app_tooltip
{
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    struct tkui_sdl_app_label *label;
    tkui_theme theme;
    tkui_sdl_size size;
    int high_contrast;
} tkui_sdl_app_tooltip;
#endif

/**
 * @brief Closes a popup/waiting if its target belongs to the branch being modified.
 * @param root A live or logically closing node of the UI thread, not NULL.
 * @return OK or SDK error with remaining ownership; no external events.
 */
tkui_status tkui_sdl_app_tooltip_cancel_branch(tkui_widget *root);
/**
 * @brief Removes hints on input and allows new waiting after pointer move.
 * @param app App UI thread retained, not NULL; function guards SDK callbacks.
 * @param event Borrowed snapshot, not NULL; not retained.
 * @return OK or popup release error; tooltip does not get input/focus.
 */
tkui_status tkui_sdl_app_tooltip_event(tkui_app *app, const tkui_sdl_event *event);
/**
 * @brief Shows a tooltip after the hover policy and adds only the required deadline.
 * @param window Live held window under SDK guard, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline The required minimum of the next wake, not NULL.
 * @return OK or closing/drawing error; refusal of new popup saves UI and last_status.
 */
tkui_status tkui_sdl_app_tooltip_frame(tkui_window *window, uint64_t now, uint64_t *deadline);
#endif
