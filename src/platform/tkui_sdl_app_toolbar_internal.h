/** @file tkui_sdl_app_toolbar_internal.h @brief The SDL Toolbar layout in the window coordinates. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_TOOLBAR_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_TOOLBAR_INTERNAL_H

#include "tkui_sdl_app_internal.h"

/**
 * @brief Prepares the service button before publishing the new panel in the tree.
 * @param node New unconnected panel, not NULL; owns the result.
 * @param window A live window with confirmed theme and DPI, not NULL.
 * @return OK or MEMORY/error text; partial result releases discard.
 */
tkui_status tkui_sdl_app_toolbar_prepare(tkui_widget *node, const tkui_window *window);

/**
 * @brief Releases the service child of an unpublished panel after a factory failure.
 * @param node New node, not NULL; for other types does nothing.
 * @return Returns nothing; clears first_child and button ID, does not call callbacks.
 */
void tkui_sdl_app_toolbar_discard(tkui_widget *node);

/**
 * @brief Selects the only Tab stop from the available commands in the panel.
 * @param node Live UI thread panel, not NULL; ownership does not change.
 * @return The first regular command, then the service command; NULL if not.
 */
tkui_widget *tkui_sdl_app_toolbar_tab_target(const tkui_widget *node);

/**
 * @brief Selects the command by semantic arrows/Home/End without changing the focus.
 * @param node Live immediate child of the panel, not NULL.
 * @param event Borrowed event, NULL is allowed outside of keyboard input.
 * @return Available command or NULL for non-absorbed event; no memory is allocated.
 */
tkui_widget *tkui_sdl_app_toolbar_key_target(tkui_widget *node, const tkui_sdl_event *event);

/**
 * @brief Draws a panel or its separator with common CPU shapes and geometry.
 * @param surface Borrowed framebuffer from clip dirty/ancestors/component, not NULL.
 * @param window Live window DPI scale, not NULL.
 * @param node The placed panel or separator is not NULL; resources are not changed.
 * @param background The actual surface of the RGB component, already resolved with HC.
 * @param parent_background The RGB surface of the parent for the rounded corners of the panel.
 * @return SDL_OK or PLATFORM when the drawing invariant is broken; no memory is allocated.
 */
tkui_sdl_status tkui_sdl_app_toolbar_draw(tkui_raster_surface *surface,
                                          const tkui_window *window,
                                          const tkui_widget *node,
                                          tkui_color background,
                                          tkui_color parent_background);

/**
 * @brief Measures the natural width of the panel against the already measured immediate children.
 * @param window Borrowed window with DPI confirmed, not NULL.
 * @param node A live panel with only one child state, not NULL.
 * @param width Required width output without padding; saved on error.
 * @return OK or general model error; memory and callbacks are not used.
 */
tkui_status tkui_sdl_app_toolbar_width(const tkui_window *window,
                                       const tkui_widget *node,
                                       int *width);

/**
 * @brief Places commands by common overflow algorithm in canvas coordinates.
 * @param window Borrowed window with DPI confirmed, not NULL.
 * @param node A live panel with measured children and own area, not NULL.
 * @param vertical Zero prepares the widths for measuring the heights, one completes both axes.
 * @return Nothing returned; hidden does not change public visible; no memory allocated.
 */
void tkui_sdl_app_toolbar_arrange(const tkui_window *window, tkui_widget *node, int vertical);

#endif
