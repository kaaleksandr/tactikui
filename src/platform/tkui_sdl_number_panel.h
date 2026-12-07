/** @file tkui_sdl_number_panel.h @brief The SDL own popup panel of two numerical commands. */
#ifndef TACTIK_SDL_NUMBER_PANEL_H
#define TACTIK_SDL_NUMBER_PANEL_H
#include "tkui_sdl_canvas.h"
#include <tactik/core/tkui_number_visual.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The input result; CANCEL does not change the number, LARGE specifies the direction step. */
enum
{
    TKUI_NUMBER_PANEL_CANCEL = 1,
    TKUI_NUMBER_PANEL_DOWN = 2,
    TKUI_NUMBER_PANEL_UP = 4,
    TKUI_NUMBER_PANEL_LARGE = 8
};

/** @brief The panel owns native/canvas, copies theme and does not hold NumberBox/user data. */
typedef struct tkui_sdl_number_panel
{
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    tkui_sdl_size size;
    tkui_theme theme;
    tkui_style style;
    tkui_motion_channel hover[2], press[2];
    unsigned available;
    int high_contrast, animate, hovered, pressed, captured;
    uint32_t now;
} tkui_sdl_number_panel;

/**
 * @brief Creates a hidden 32x64 DIP popup and first frame before publishing the possession.
 * @param owner Live displayed window of SDL UI thread, not NULL; live until destroy panel.
 * @param x The offset relative to owner in units of the SDL window.
 * @param y The offset relative to owner in units of the SDL window.
 * @param appearance Borrowing theme/style snapshot, not NULL; copied before return.
 * @param available Bits 1=decrease, 2=increase; other bits are rejected.
 * @param animate A non-zero value allows transitions outside high contrast.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return SDL OK or error; failure preserves the original window.
 */
tkui_sdl_status tkui_sdl_number_panel_create(tkui_sdl_window *owner,
                                             int x,
                                             int y,
                                             const tkui_number_appearance *appearance,
                                             unsigned available,
                                             int animate,
                                             tkui_sdl_number_panel **result);
/**
 * @brief Shows the prepared panel and matches the first mapped frame.
 * @param panel Live custom UI thread panel, not NULL.
 * @return SDL OK or error; ownership is retained by the caller in any result.
 */
tkui_sdl_status tkui_sdl_number_panel_show(tkui_sdl_number_panel *panel);
/**
 * @brief Destroys the canvas before the popup window and releases the record.
 * @param panel Ownership transferred or NULL for no-op; owner still alive.
 * @return SDL OK on release; on failure, remaining ownership is retained for replay.
 */
tkui_sdl_status tkui_sdl_number_panel_destroy(tkui_sdl_number_panel *panel);
/**
 * @brief Negotiates button availability after a step without redrawing the panel.
 * @param panel Live UI thread panel, not NULL.
 * @param available Bits 1=decrease, 2=increase; other bits are rejected.
 * @return SDL OK or error; callbacks and numeric operations are not performed.
 */
tkui_sdl_status tkui_sdl_number_panel_available(tkui_sdl_number_panel *panel, unsigned available);
/**
 * @brief Accepts its own popup event and outputs the command without calling user code.
 * @param panel Live UI thread panel, not NULL.
 * @param event Borrowed snapshot; other windows are ignored, not NULL.
 * @param actions Mandatory CANCEL/DOWN/UP/LARGE output bits; reset before processing.
 * @return SDL OK or error; the owner applies the command only after return.
 */
tkui_sdl_status tkui_sdl_number_panel_handle(tkui_sdl_number_panel *panel,
                                             const tkui_sdl_event *event,
                                             unsigned *actions);
/**
 * @brief Draws pending changes and assigns the next frame only during transition.
 * @param panel Live UI thread panel, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum timeout; default UINT64_MAX means waiting.
 * @return SDL OK or canvas/geometry error; NumberBox model not read.
 */
tkui_sdl_status tkui_sdl_number_panel_frame(tkui_sdl_number_panel *panel,
                                            uint64_t now,
                                            uint64_t *deadline);
#ifdef __cplusplus
}
#endif
#endif
