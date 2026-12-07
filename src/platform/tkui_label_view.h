/** @file tkui_label_view.h @brief A portable CPU representation of the UTF-8 highlighted text. */
#ifndef TACTIK_PLATFORM_TKUI_LABEL_VIEW_H
#define TACTIK_PLATFORM_TKUI_LABEL_VIEW_H
#include "tkui_text_block.h"
#include <tactik/core/tkui_label_model.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Owner representation; model/font borrowed, no own callbacks/timers/windows. */
typedef struct tkui_label_view tkui_label_view;

/** @brief Label policy: explicit strings, graphem fit or preferred UAX #14. */
typedef enum tkui_label_wrap_mode
{
    TKUI_LABEL_WRAP_NONE,
    TKUI_LABEL_WRAP_GRAPHEME,
    TKUI_LABEL_WRAP_UNICODE
} tkui_label_wrap_mode;

/** @brief Semantic RGB colors after enabled/theme/high contrast permission by the owner. */
typedef struct tkui_label_view_colors
{
    uint32_t text, selection_background, selection_text;
} tkui_label_view_colors;

/**
 * @brief Creates a cache of the label, keeping the model and font with the owner.
 * @param model Borrowed model before destroy view; not NULL.
 * @param font Borrowing physical font before set_font/destroy view; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY; model/selection remains unchanged.
 */
tkui_status tkui_label_view_create(tkui_label_model *model,
                                   tkui_text_font *font,
                                   tkui_label_view **result);
/**
 * @brief Frees up independent layout, text snapshot and cache selection areas.
 * @param view The view being passed is either NULL; no active calls.
 * @return Returns nothing; model/font is not released.
 */
void tkui_label_view_destroy(tkui_label_view *view);
/**
 * @brief Disables the cache when changing the physical font/its fallback/color policy.
 * @param view A view that can be modified; not NULL.
 * @param font Borrowed new font; not NULL, lives until next replacement/destroy view.
 * @return OK or ARGUMENT; the next prepare applies the new font.
 */
tkui_status tkui_label_view_set_font(tkui_label_view *view, tkui_text_font *font);
/**
 * @brief Atomically prepares the general drawing, clip, selection and input geometry.
 * @param view A view that can be modified; not NULL.
 * @param bounds Borrowing ordered component borders in physical pixels; not NULL.
 * @param padding_x Non-negative horizontal indentation; limited to half the width.
 * @param padding_y Non-negative vertical indent; decreases if it interferes with the entire text.
 * @param alignment LEFT/CENTER/RIGHT of each row.
 * @param wrap NONE=0, GRAPHEME=1 or UNICODE=2 with a crash grapheme fit width.
 * @return OK or ARGUMENT/MEMORY/FORMAT/IO; error saves the previous ready cache.
 * @note Insufficient height limits the drawing bounds; multiline text is placed from the top
 * indent. Preparation is called after model/selection change. Controls not supported by the
 * text renderer give an error; the model saves their bytes for resolution by the owner.
 * Preparation can call resolver font; view/model/font are saved before return.
 */
tkui_status tkui_label_view_prepare(tkui_label_view *view,
                                    const tkui_core_rect *bounds,
                                    int padding_x,
                                    int padding_y,
                                    tkui_text_alignment alignment,
                                    int wrap);
/**
 * @brief Checks whether the text with the current model selection is ready to be drawn.
 * @param view Borrowed representation or NULL.
 * @return 1 for current text, font, and highlight cache, otherwise 0; no allocations.
 */
int tkui_label_view_ready(const tkui_label_view *view);

/**
 * @brief Draws a caption/highlight in the overall clip without allocations and model changes.
 * @param view Borrowing prepared presentation; not NULL.
 * @param surface Changeable active CPU framebuffer; not NULL.
 * @param colors Borrowing allowed state colors; not NULL.
 * @param show_selection A non-zero value shows the selection; the owner takes into account focus/enabled.
 * @return OK or ARGUMENT; VALIDATION means model/font change after prepare, pixels are saved.
 */
tkui_status tkui_label_view_draw(const tkui_label_view *view,
                                 tkui_raster_surface *surface,
                                 const tkui_label_view_colors *colors,
                                 int show_selection);
/**
 * @brief Calculates the cart by the coordinates of the same block that draws the inscription.
 * @param view Borrowing prepared presentation; not NULL.
 * @param x Horizontal coordinate of the surface in physical pixels, allowed outside bounds.
 * @param y Vertical coordinate of the surface in physical pixels, allowed outside bounds.
 * @param result Mandatory output line number/source UTF-8 offset; saved on error.
 * @return OK or ARGUMENT/VALIDATION; changing only the selection does not disable the hit.
 */
tkui_status tkui_label_view_hit(const tkui_label_view *view,
                                int x,
                                int y,
                                tkui_text_block_caret *result);
/**
 * @brief Finds the source grapheme under the pointer, not the nearest cart.
 * @param view Borrowed prepared view; not NULL.
 * @param x Physical x surfaces, allowed outside bounds.
 * @param y Physical y surface, allowed outside bounds.
 * @param first Required output of the source start, separate from the last.
 * @param last Requires the output of the source end; both are saved on error.
 * @return OK or ARGUMENT/VALIDATION; empty string gives the same boundaries, no allocations.
 */
tkui_status tkui_label_view_hit_range(
    const tkui_label_view *view, int x, int y, size_t *first, size_t *last);
/**
 * @brief Reads origin/clip and current block size without changing the model.
 * @param view Borrowing prepared presentation; not NULL.
 * @param placement Required output origin and clip in the surface coordinates.
 * @param metrics Required output of block size/row count.
 * @return OK or ARGUMENT/VALIDATION; on error both outputs are saved.
 */
tkui_status tkui_label_view_geometry(const tkui_label_view *view,
                                     tkui_text_placement *placement,
                                     tkui_text_block_metrics *metrics);
/**
 * @brief Returns the string of the source graphem boundary in the current drawing.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Global boundary/affinity; not NULL, soft wrap is side-different.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT/VALIDATION; only selection changes are allowed, no allocations.
 */
tkui_status tkui_label_view_locate(const tkui_label_view *view,
                                   const tkui_text_caret *caret,
                                   tkui_text_block_caret *result);
/**
 * @brief Returns the geometry of the cart in surface coordinates.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Borrowing string/global graphem boundary; not NULL.
 * @param result Mandatory output of physical bounds, saved on error.
 * @return OK or ARGUMENT/VALIDATION; no allocations.
 */
tkui_status tkui_label_view_caret_geometry(const tkui_label_view *view,
                                           const tkui_text_block_caret *caret,
                                           tkui_text_rect *result);
/**
 * @brief Performs visual navigation through the same block that the view draws.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Borrowed current cart; not NULL.
 * @param motion Physical arrow or Home/End.
 * @param preferred_x The saved x of the surface in physical pixels for Up/Down.
 * @param result Required exit, allows alias with caret; error saves exit.
 * @return OK or ARGUMENT/VALIDATION; model/selection is not changed, no allocations.
 */
tkui_status tkui_label_view_move(const tkui_label_view *view,
                                 const tkui_text_block_caret *caret,
                                 tkui_text_block_motion motion,
                                 int preferred_x,
                                 tkui_text_block_caret *result);
/**
 * @brief Finds the nearest visual word-boundary of the model through soft/hard strings.
 * @param view Borrowed prepared view; not NULL, word-cache model is being prepared lazily.
 * @param caret The current global graphem cart; not NULL.
 * @param direction -1 left, +1 right physically, including bidi.
 * @param result Required exit, allows alias; saved on error.
 * @return OK or ARGUMENT/VALIDATION/MEMORY; selection is not changed. Spaces/punctuation remain
 * separate segments of UAX #29, soft wrap inside a word does not stop the command.
 */
tkui_status tkui_label_view_move_words(const tkui_label_view *view,
                                       const tkui_text_block_caret *caret,
                                       int direction,
                                       tkui_text_block_caret *result);
#ifdef __cplusplus
}
#endif
#endif
