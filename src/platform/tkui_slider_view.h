/** @file tkui_slider_view.h @brief Atomic two-way UTF-8 caption cache Slider without windows. */
#ifndef TACTIK_PLATFORM_SLIDER_VIEW_H
#define TACTIK_PLATFORM_SLIDER_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_slider_model.h>
#include <tactik/core/tkui_slider_visual.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef struct tkui_slider_view tkui_slider_view;

/**
 * @brief Copy visible non-empty captions and measure them with the borrowed physical font.
 * @param model Allow strictly ordered model or NULL for empty list; not retained.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusive limit int, not less than minimum.
 * @param font Borrowed font; not NULL, lives until destroy representation.
 * @param result Mandatory possessive output; NULL on failure, released by destroy.
 * @return OK or ARGUMENT/MEMORY/FORMAT/IO; if failed, temporary resources are released.
 */
tkui_status tkui_slider_view_create(const tkui_slider_model *model,
                                    int minimum,
                                    int maximum,
                                    tkui_text_font *font,
                                    tkui_slider_view **result);

/**
 * @brief Removes all custom models, prepared captions and their geometry.
 * @param view The passed ownership is either NULL; font remains in the caller's ownership.
 * @return Returns nothing; view after call is invalid, callbacks are not available.
 */
void tkui_slider_view_destroy(tkui_slider_view *view);

/**
 * @brief Returns the maximum real string sizes and the number of non-empty captions.
 * @param view Borrowing cache; not NULL.
 * @param width Required output width in physical pixels without additional padding.
 * @param height Required output of the full line height in physical pixels.
 * @param count Mandatory output of the number of visible non-empty captions.
 * @return Returns nothing; all outputs are zero with NULL view, no allocations.
 */
void tkui_slider_view_metrics(const tkui_slider_view *view, int *width, int *height, int *count);

/**
 * @brief Atomarly prepares both sides' captions for common physical geometry.
 * @param view Borrowed owner; not NULL, font is live, geometry changes only on success.
 * @param input The allowed sizes of the general layout; not NULL, range is the same as create.
 * Label width/height/count specifies the caller for metrics; label_count=0 hides labels.
 * @param label_padding Additional physical pixels of horizontal caption width, >=0.
 * @return OK or ARGUMENT/MEMORY/FORMAT; error preserves previous captions and geometry.
 * Repeating identical preparation does not allocate memory; value does not affect caption
 * cache.
 */
tkui_status tkui_slider_view_prepare(tkui_slider_view *view,
                                     const tkui_slider_layout_input *input,
                                     int label_padding);

/**
 * @brief Draws prepared captions with highlighting of the current or pre-set hash.
 * @param view Borrowed prepared cache; not NULL.
 * @param surface Borrowed framebuffer from dirty clip; not NULL, no memory held.
 * @param appearance Borrowing theme/style/background/accessibility; not NULL, theme/style not NULL.
 * @param value The current or previous int value; the caption equal to it is highlighted.
 * @param selection_padding Non-negative extension of the selection horizontally, in pixels.
 * @param selection_radius The non-negative radius of the selection in physical pixels.
 * @return OK or ARGUMENT/VALIDATION/FORMAT; drawing does not allocate memory or change the cache.
 */
tkui_status tkui_slider_view_draw(const tkui_slider_view *view,
                                  tkui_raster_surface *surface,
                                  const tkui_slider_appearance *appearance,
                                  int value,
                                  int selection_padding,
                                  int selection_radius);

#ifdef __cplusplus
}
#endif
#endif
