/** @file tkui_sdl_app_sprite_internal.h @brief Sprite atlas ownership and component painting. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_SPRITE_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_SPRITE_INTERNAL_H

#include "tkui_sdl_app_internal.h"

/** @brief Owned decoded atlas and validated map for one application. */
typedef struct tkui_sdl_sprite_atlas tkui_sdl_sprite_atlas;

/**
 * @brief Reads the files and installs their decoded atlas and parsed map.
 * @param app Borrowed checked application of the current UI thread; not NULL.
 * @param atlas_path Borrowed non-empty UTF-8 path to the encoded image.
 * @param map_path Borrowed non-empty UTF-8 path to the map.
 * @return TKUI_OK or an error code. Failure retains the previous atlas.
 */
tkui_status tkui_sdl_app_sprite_load(tkui_app *app, const char *atlas_path, const char *map_path);

/**
 * @brief Decodes the atlas and copies and validates its configuration.
 * @param theme Borrowed configuration and buffers until return; not NULL.
 * @param result Required ownership output; unchanged on failure.
 * @return TKUI_OK or an argument, image format, unsupported format, or allocation error.
 */
tkui_status tkui_sdl_app_sprite_create(const tkui_sprite_theme *theme,
                                       tkui_sdl_sprite_atlas **result);

/**
 * @brief Releases the decoded pixels and region map.
 * @param atlas Owned atlas or NULL; a non-NULL pointer is invalid after return.
 * @return No return value.
 */
void tkui_sdl_app_sprite_destroy(tkui_sdl_sprite_atlas *atlas);

/**
 * @brief Checks whether the widget is presented over a parent's sprite surface.
 * @param widget Borrowed widget of a live window; not NULL.
 * @return 1 if an ancestor sprite surface is visible, otherwise 0.
 */
int tkui_sdl_app_sprite_parent_body(const tkui_widget *widget);

/**
 * @brief Composes configured sprite frames with the current hover and press transitions.
 * @param surface Borrowed framebuffer with dirty and ancestor clips; not NULL.
 * @param window Borrowed window with active scale and effective theme; not NULL.
 * @param widget Borrowed widget with effective style and validation state; not NULL.
 * @param bounds Full part bounds in physical pixels; not NULL.
 * @param part The component part to draw.
 * @param state Rest state, possibly checked, mixed or disabled.
 * @param hover The current hover transition amount from 0 to 255.
 * @param press The current press transition amount from 0 to 255.
 * @return 1 if drawn, 0 to use the procedural drawing path.
 */
int tkui_sdl_app_sprite_draw(tkui_raster_surface *surface,
                             const tkui_window *window,
                             const tkui_widget *widget,
                             const tkui_core_rect *bounds,
                             tkui_sprite_part part,
                             unsigned state,
                             unsigned hover,
                             unsigned press);

/**
 * @brief Draws a button body sprite and resolves its representative fill for contrast.
 * @param surface Borrowed framebuffer with dirty and ancestor clips; not NULL.
 * @param window Borrowed window with active scale and effective theme; not NULL.
 * @param widget Borrowed button with effective style and validation state; not NULL.
 * @param bounds Full button bounds in physical pixels; not NULL.
 * @param state Rest state, possibly checked or disabled.
 * @param hover The current hover transition amount from 0 to 255.
 * @param press The current press transition amount from 0 to 255.
 * @param background Resolved RGB background behind the button sprite.
 * @param fill Optional RGB output for the composited center, unchanged if no sprite is drawn.
 * @return 1 if a sprite is active and drawing succeeds, including an empty clip, otherwise 0.
 */
int tkui_sdl_app_sprite_draw_button(tkui_raster_surface *surface,
                                    const tkui_window *window,
                                    const tkui_widget *widget,
                                    const tkui_core_rect *bounds,
                                    unsigned state,
                                    unsigned hover,
                                    unsigned press,
                                    tkui_color background,
                                    tkui_color *fill);

#endif
