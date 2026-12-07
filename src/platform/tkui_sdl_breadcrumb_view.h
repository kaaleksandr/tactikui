/** @file tkui_sdl_breadcrumb_view.h @brief CPU-independent snapshot of the navigation path string. */
#ifndef TACTIK_PLATFORM_SDL_BREADCRUMB_VIEW_H
#define TACTIK_PLATFORM_SDL_BREADCRUMB_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_breadcrumb_layout.h>
#include <tactik/core/tkui_combo_model.h>

/** @brief The snapshot; path and layout parameters are borrowed only until create returns. */
typedef struct tkui_sdl_breadcrumb_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const char *path;
    tkui_core_rect bounds;
    tkui_text_alignment alignment;
    float scale;
    int face, high_contrast, enabled;
} tkui_sdl_breadcrumb_options;

/** @brief Owner snapshot of text, metrics, and state channels; does not retain the source model. */
typedef struct tkui_sdl_breadcrumb_view tkui_sdl_breadcrumb_view;

/**
 * @brief Copy the path and prepare an independent snapshot with a common ancestor collapse.
 * @param model Unchangeable until returning UTF-8 model text/data, not NULL; data is not retained.
 * @param options Not NULL; theme/style allowed, scale (0.512), sides bounds 0..32767 px;
 *     path/face match font_open, alignment LEFT/CENTER/RIGHT.
 * @param result Required possessive output; NULL on error, destroy required.
 * @return OK or ARGUMENT/MEMORY/font or text error; the original model is retained.
 */
tkui_status tkui_sdl_breadcrumb_view_create(const tkui_combo_model *model,
                                            const tkui_sdl_breadcrumb_options *options,
                                            tkui_sdl_breadcrumb_view **result);

/**
 * @brief Releases a completed or partial snapshot in the order of ownership.
 * @param view The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; borrowed model data is not released.
 */
void tkui_sdl_breadcrumb_view_destroy(tkui_sdl_breadcrumb_view *view);

/**
 * @brief Draws path, multipoint, separators, and focus with common CPU shapes.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed framebuffer from ancestor/dirty clip, not NULL; fields are preserved.
 * @param now Monotonic milliseconds modulo 2^32.
 * @param background RGB surface, already resolved caller with high contrast.
 * @param focused A non-zero value draws the focus of the current accessible target.
 * @param current The base index is either NONE/OVERFLOW; normalized by the general calculation.
 * @return OK or renderer/caption error; no memory, events, or source model read.
 */
tkui_status tkui_sdl_breadcrumb_view_draw(const tkui_sdl_breadcrumb_view *view,
                                          tkui_raster_surface *surface,
                                          uint32_t now,
                                          tkui_color background,
                                          int focused,
                                          int current);

/**
 * @brief Finds a visible point or polygon by the framebuffer coordinates.
 * @param view The finished snapshot is either NULL.
 * @param x Horizontal coordinate in physical pixels.
 * @param y Vertical coordinate in physical pixels.
 * @return Source index, OVERFLOW or NONE; separators and right/bottom edges are omitted.
 */
int tkui_sdl_breadcrumb_view_hit(const tkui_sdl_breadcrumb_view *view, int x, int y);

/**
 * @brief Reads the collapse and natural size, independent of the viewport.
 * @param view A non-null, initialized snapshot.
 * @param layout Required output of the overall geometry in pixels.
 * @param width Full width output with saturation up to INT_MAX is required.
 * @param height Mandatory output height by font and theme in pixels.
 * @return OK or ARGUMENT; outputs are saved on error.
 */
tkui_status tkui_sdl_breadcrumb_view_metrics(const tkui_sdl_breadcrumb_view *view,
                                             tkui_breadcrumb_layout *layout,
                                             int *width,
                                             int *height);

/**
 * @brief Changes the destinations of short smooth transitions from the current portion.
 * @param view A non-null, initialized snapshot.
 * @param hover The visible source index, OVERFLOW or NONE.
 * @param pressed The visible source index, OVERFLOW or NONE.
 * @param enabled The total availability of ancestors and component.
 * @param animate A non-zero value enables animations; HC always disables them.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1, if the next frame is needed, otherwise 0; no timers are created.
 */
int tkui_sdl_breadcrumb_view_motion(
    tkui_sdl_breadcrumb_view *view, int hover, int pressed, int enabled, int animate, uint32_t now);

/**
 * @brief Moves channels between agreed snapshots of the same path.
 * @param view New snapshot, not NULL; number of points must match.
 * @param previous Old snapshot or NULL; does not change if the number of points is different.
 * @return Returns nothing; the ownership and geometry are unchanged.
 */
void tkui_sdl_breadcrumb_view_copy_motion(tkui_sdl_breadcrumb_view *view,
                                          const tkui_sdl_breadcrumb_view *previous);
#endif
