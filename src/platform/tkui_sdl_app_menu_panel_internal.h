/** @file tkui_sdl_app_menu_panel_internal.h @brief The SDL owned panel of one-level menu. */
#ifndef TACTIK_SDL_APP_MENU_PANEL_INTERNAL_H
#define TACTIK_SDL_APP_MENU_PANEL_INTERNAL_H
#include "tkui_sdl_app_menu_view_internal.h"
#include "tkui_sdl_canvas.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The panel has a child chain, canvas, SDL window and independent layer snapshot. */
typedef struct tkui_sdl_menu_panel
{
    struct tkui_sdl_menu_panel *next;
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    tkui_sdl_menu_view *view;
    tkui_sdl_size size;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_menu_paint paint;
    tkui_text_alignment alignment;
    int parent_item, selected, hovered, pressed;
} tkui_sdl_menu_panel;

/**
 * @brief Prepares the hidden panel and its first frame before transferring ownership to the controller.
 * @param model Borrowed Menu model until return; not NULL, then not retained.
 * @param parent_item The SUBMENU level ID or -1 for the root.
 * @param owner Borrowed active SDL UI thread window; saved until destroy panel.
 * @param x Horizontal offset relative to owner in SDL units; can be negative.
 * @param y Vertical offset relative to owner in SDL units; can be negative.
 * @param theme Borrowed valid resolved theme; not NULL, is being copied.
 * @param style Borrowed valid style or NULL for the theme; copied.
 * @param high_contrast A non-zero value disables custom glyph colors/fonts.
 * @param path Borrowed strict UTF-8 path of font or NULL for directory; then not needed.
 * @param face TTC index 0..65535; without path should be 0.
 * @param result Required possessive output; NULL on error or empty level.
 * @return OK or resource/SDL error; owner is not changed, if fails the panel is not published.
 */
tkui_status tkui_sdl_menu_panel_create(const tkui_menu_model *model,
                                       int parent_item,
                                       tkui_sdl_window *owner,
                                       int x,
                                       int y,
                                       const tkui_theme *theme,
                                       const tkui_style *style,
                                       int high_contrast,
                                       const char *path,
                                       int face,
                                       tkui_sdl_menu_panel **result);

/**
 * @brief Displays the prepared panel and confirms the frame after mapping by the window system.
 * @param panel Borrowed custom UI thread panel; not NULL, owner already displayed.
 * @return OK or SDL/drawing error; if failed, ownership remains with the caller.
 */
tkui_status tkui_sdl_menu_panel_show(tkui_sdl_menu_panel *panel);

/**
 * @brief Displays the new panel and reconciles metrics with scale after native mapping.
 * @param panel Independent new UI thread panel; not NULL, caller deletes on failure.
 * @param model Borrowing source model before return; not NULL, not retained.
 * @param path Borrowed UTF-8 font path or NULL for the system directory.
 * @param face TTC index 0..65535; without path should be 0.
 * @return OK or SDK/memory/drawing error; previous active chain is not affected.
 */
tkui_status tkui_sdl_menu_panel_present(tkui_sdl_menu_panel *panel,
                                        const tkui_menu_model *model,
                                        const char *path,
                                        int face);

/**
 * @brief Reconciliates the viewport and draws the pending frame from the image without reading the source model.
 * @param panel Borrowed live custom UI thread panel; not NULL.
 * @param now SDL monotonous time by module 2^32 for sample transitions.
 * @return OK or SDL/geometry/memory/drawing error; scale change gives FORMAT to reopen.
 */
tkui_status tkui_sdl_menu_panel_render(tkui_sdl_menu_panel *panel, uint32_t now);

/**
 * @brief Closes the chain from the last child window to the parent window, then releases the snapshots.
 * @param panel The passed ownership of the UI thread is either NULL; the parent window must still be alive.
 * @return OK when fully released; error saves the panel and unreleased resources for replay.
 */
tkui_status tkui_sdl_menu_panel_destroy(tkui_sdl_menu_panel *panel);

#ifdef __cplusplus
}
#endif
#endif
