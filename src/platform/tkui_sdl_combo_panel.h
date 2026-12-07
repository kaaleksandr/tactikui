/** @file tkui_sdl_combo_panel.h @brief Owning SDL child panel ComboBox without callbacks model. */
#ifndef TACTIK_SDL_COMBO_PANEL_H
#define TACTIK_SDL_COMBO_PANEL_H
#include "tkui_sdl_combo_view.h"
#include "tkui_sdl_canvas.h"

/** @brief The panel owns the window, canvas and image; it does not release the owner and the source model. */
typedef struct tkui_sdl_combo_panel
{
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    tkui_sdl_combo_view *view;
    tkui_sdl_size size;
    uint32_t now;
    double wheel;
    int captured, press_origin, dragging, drag_offset;
} tkui_sdl_combo_panel;

/**
 * @brief Creates a hidden child window and prepares the first frame before publishing the result.
 * @param owner Live window of SDL UI thread, not NULL; lives longer than the panel.
 * @param x Horizontal offset relative to owner in SDL window units.
 * @param y Vertical offset relative to owner in SDL window units.
 * @param model Borrowed ComboBox model, not NULL; not retained after return.
 * @param options The parameters of the snapshot, not NULL; scale is replaced by the actual scale owner.
 * @param result Required possessive output; NULL on error or empty list.
 * @return OK or resource/SDL error; partially created resources are released.
 */
tkui_status tkui_sdl_combo_panel_create(tkui_sdl_window *owner,
                                        int x,
                                        int y,
                                        const tkui_combo_model *model,
                                        const tkui_sdl_combo_view_options *options,
                                        tkui_sdl_combo_panel **result);

/**
 * @brief Shows the prepared panel and draws the frame after native mapping.
 * @param panel Live panel, not NULL; owner already displayed.
 * @return OK or SDL/drawing error; caller retains ownership on failure.
 */
tkui_status tkui_sdl_combo_panel_show(tkui_sdl_combo_panel *panel);

/**
 * @brief Closes the popup and releases resources before the owner is destroyed.
 * @param panel The panel to be passed is either NULL; in case of error remains in the caller's possession.
 * @return OK or stream/SDK error; NULL is allowed without effect.
 */
tkui_status tkui_sdl_combo_panel_destroy(tkui_sdl_combo_panel *panel);

/**
 * @brief Accords viewport and draws frame; at rest does not set deadline.
 * @param panel Live UI thread panel, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum time of next frame; NULL is allowed.
 * @return OK or error; FORMAT when changing display scale requires re-drawing the image.
 */
tkui_status tkui_sdl_combo_panel_frame(tkui_sdl_combo_panel *panel,
                                       uint64_t now,
                                       uint64_t *deadline);

/**
 * @brief Changes the preselected and scrolls the panel to the line visibility.
 * @param panel A live non-empty panel, not NULL.
 * @param selected An index limited by a range of items.
 * @return OK or error resources; does not change model or callbacks.
 */
tkui_status tkui_sdl_combo_panel_choose(tkui_sdl_combo_panel *panel, int64_t selected);

/**
 * @brief Accepts custom panel events without callbacks and changes to the source model.
 * @param panel Live UI thread panel, not NULL.
 * @param event Borrowed snapshot, not NULL; ignores foreign window.
 * @param result Required output: -1 no command, -2 cancel, non-negative commit index.
 * @return OK or error; caller closes panel/applies selection only after return.
 */
tkui_status tkui_sdl_combo_panel_handle(tkui_sdl_combo_panel *panel,
                                        const tkui_sdl_event *event,
                                        int *result);
#endif
