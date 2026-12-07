/** @file tkui_caption_view.h @brief Common single-line caption with graphem multi-dot and cache. */
#ifndef TACTIK_PLATFORM_TKUI_CAPTION_VIEW_H
#define TACTIK_PLATFORM_TKUI_CAPTION_VIEW_H
#include "tkui_text.h"
#include <tactik/core/tkui_label_model.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Only owns snapshots/layout; the model and the unchangeable font belong to the component. */
typedef struct tkui_caption_view tkui_caption_view;

/**
 * @brief Creates an empty caption cache without shaping and system resources.
 * @param model Borrowed UTF-8 model before destroy view; not NULL, lives longer than view.
 * @param font Borrowed invariant font until destroy view; not NULL, lives longer than view.
 * @param result Required possessive output; NULL on error, caption_view_destroy required.
 * @return OK or ARGUMENT/MEMORY; does not change the model and its selection.
 */
tkui_status tkui_caption_view_create(tkui_label_model *model,
                                     tkui_text_font *font,
                                     tkui_caption_view **result);

/**
 * @brief Releases layouts and snapshot captions, keeping borrowed model/font.
 * @param view The transferred ownership is either NULL; the pointer is invalid after the call.
 * @return Returns nothing; NULL is allowed without effect.
 */
void tkui_caption_view_destroy(tkui_caption_view *view);

/**
 * @brief Measures the full single-line caption before applying periods and padding.
 * @param view Borrowed cache with live model/font; not NULL, can allocate memory.
 * @param width Required output of natural width in physical pixels.
 * @param height Required output of full height glyphs and decorations in physical pixels.
 * @return OK or shaping/memory error; outputs are saved on error. CRLF, CR, LF, TAB and
 * U+2028/U+2029 are displayed as spaces without model change.
 */
tkui_status tkui_caption_view_measure(tkui_caption_view *view, int *width, int *height);

/**
 * @brief Atomarly prepares the embedded caption and geometry of the common text renderer.
 * @param view Borrowed cache with live model/font; not NULL.
 * @param bounds Borrowing ordered physical pixel boundaries; not NULL.
 * @param padding_x Non-negative indentation limited to half the width.
 * @param padding_y Non-negative indent decreased to fit a full line.
 * @param alignment LEFT/CENTER/RIGHT; vertical centering without shrinking the font.
 * @return OK or argument/memory/shaping error; previous geometry is retained on failure.
 * Modifying the model from the font resolver gives VALIDATION; repeated prepare uses the new
 * value.
 */
tkui_status tkui_caption_view_prepare(tkui_caption_view *view,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment);

/**
 * @brief Draws a ready caption with the intersection of bounds, padding and dirty clip surfaces.
 * @param view Borrowed prepared cache with unchanged model; not NULL.
 * @param surface Borrowed variable surface; not NULL, no memory retained.
 * @param rgb The text color 0xRRGGBB; alpha specifies the surface, the glyph colors specify the font.
 * @return OK or ARGUMENT/VALIDATION/renderer error; unprepared cache does not change pixels.
 */
tkui_status tkui_caption_view_draw(const tkui_caption_view *view,
                                   tkui_raster_surface *surface,
                                   uint32_t rgb);

/**
 * @brief Checks the new placement of the prepared caption without reshaping.
 * @param view Borrowing ready cache, not NULL; model should remain the same.
 * @param bounds New borders in pixels with the previous width after indentation, not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment Alignment LEFT/CENTER/RIGHT.
 * @param placement Mandatory output of the placement, saved in case of error.
 * @return OK or geometry error or outdated caption; no memory allocated.
 */
tkui_status tkui_caption_view_place(const tkui_caption_view *view,
                                    const tkui_core_rect *bounds,
                                    int padding_x,
                                    int padding_y,
                                    tkui_text_alignment alignment,
                                    tkui_text_placement *placement);

/**
 * @brief Draws the prepared text along the new borders without reshaping.
 * @param view Borrowing ready cache, not NULL; model should remain the same.
 * @param surface Borrowed framebuffer with render area, not NULL.
 * @param rgb Text color 0xRRGGBB.
 * @param bounds New borders in pixels with the previous width after indentation, not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment Alignment LEFT/CENTER/RIGHT.
 * @return OK or caption, geometry, or drawing error; no memory allocated.
 */
tkui_status tkui_caption_view_draw_at(const tkui_caption_view *view,
                                      tkui_raster_surface *surface,
                                      uint32_t rgb,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment);

/**
 * @brief Cancels the first multipoint preparation, keeping the measured full string.
 * @param view Borrowed live caption cache, not NULL.
 * @return Returns nothing; the next prepare will re-select the displayed text.
 */
void tkui_caption_view_discard_display(tkui_caption_view *view);

#ifdef __cplusplus
}
#endif
#endif
