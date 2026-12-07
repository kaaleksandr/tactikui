/** @file tkui_edit_view.h @brief General geometry and CPU representation of a single-line UTF-8 editor. */
#ifndef TACTIK_PLATFORM_TKUI_EDIT_VIEW_H
#define TACTIK_PLATFORM_TKUI_EDIT_VIEW_H
#include "tkui_text.h"
#include <tactik/core/tkui_edit_model.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Owner representation; model and font are borrowed, callbacks are not called. */
typedef struct tkui_edit_view tkui_edit_view;

/** @brief Semantic RGB state colors already enabled by the owner under theme/high contrast. */
typedef struct tkui_edit_view_colors
{
    uint32_t text, selection_background, selection_text, caret;
} tkui_edit_view_colors;

/** @brief The owner controls focus and flash; the presentation does not create timers. */
enum
{
    TKUI_EDIT_VIEW_FOCUSED = 1,
    TKUI_EDIT_VIEW_CARET = 2
};

/**
 * @brief Creates a general model view without a system window.
 * @param model Borrowed model before destroy representation; not NULL.
 * @param font Borrowing font before destroy or set_font; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_edit_view_create(tkui_edit_model *model,
                                  tkui_text_font *font,
                                  tkui_edit_view **result);
/**
 * @brief Frees up layout, cache and view, while preserving model and font.
 * @param view The passed representation is either NULL.
 * @return Returns nothing; further use of view is prohibited.
 */
void tkui_edit_view_destroy(tkui_edit_view *view);
/**
 * @brief Draws the highlight of the composition after draw, using the same scroll and clip.
 * @param view Borrowed prepared presentation with unmodified text; not NULL.
 * @param surface Borrowed modifiable surface from dirty clip; not NULL.
 * @param first The byte limit of the grapheme of the beginning of the composition.
 * @param last Byte limit of the end grapheme of the composition; order arbitrary.
 * @param thickness Thickness from 1 to 32767 physical pixels, depending on the owner's DPI.
 * @param rgb Allowed RGB color of the state/theme, including high contrast.
 * @return OK or ARGUMENT without pixel change; no memory is allocated.
 */
tkui_status tkui_edit_view_draw_preedit(const tkui_edit_view *view,
                                        tkui_raster_surface *surface,
                                        size_t first,
                                        size_t last,
                                        int thickness,
                                        uint32_t rgb);
/**
 * @brief Sets a new font or disables its modified fallback string.
 * @param view A view that can be modified; not NULL.
 * @param font New borrowed font; not NULL, same pointer allowed.
 * @return OK or ARGUMENT; the next prepare/draw will rebuild the layout.
 * @note After adding a fallback to the font in use, the owner calls this method.
 */
tkui_status tkui_edit_view_set_font(tkui_edit_view *view, tkui_text_font *font);
/**
 * @brief Specifies the width of the cart calculated by the owner based on style, DPI and system policy.
 * @param view A view that can be modified; not NULL.
 * @param width Thickness from 1 to 32767 physical pixels; default is 1.
 * @return OK or ARGUMENT; the next prepare/draw updates the cart visibility.
 */
tkui_status tkui_edit_view_set_caret_width(tkui_edit_view *view, int width);
/**
 * @brief Separates the displayed IME cart from the ends of the target selection of the read-only projection.
 * @param view A view that can be modified; not NULL.
 * @param caret A copyable graphem position with either a side or NULL for the model cart. A
 * non-empty override requires prepare and the model text unchanged from it.
 * @return OK or ARGUMENT; error preserves the previous configuration. The next prepare/draw
 * applies the position. While override is active, hit/move returns VALIDATION without changing
 * the model.
 */
tkui_status tkui_edit_view_set_caret_override(tkui_edit_view *view, const tkui_text_caret *caret);
/**
 * @brief Updates the cache of the row, its geometry and scroll without changing the model.
 * @param view A view that can be modified; not NULL.
 * @param bounds Borrowing ordered borders of the element in physical pixels; not NULL.
 * @param padding_x Non-negative symmetric offset in physical pixels.
 * @param padding_y Non-negative vertical indentation; decreases to accommodate glyphs.
 * @param alignment LEFT/CENTER/RIGHT for basic placement.
 * @param ensure_caret A non-zero value scrolls the string so that the cart is visible.
 * @return OK or ARGUMENT, MEMORY, FORMAT; error saves the previously prepared cache.
 */
tkui_status tkui_edit_view_prepare(tkui_edit_view *view,
                                   const tkui_core_rect *bounds,
                                   int padding_x,
                                   int padding_y,
                                   tkui_text_alignment alignment,
                                   int ensure_caret);
/**
 * @brief Draws text, highlight and if necessary a cart in the prepared bounds.
 * @param view The view that is modified after the first prepare; not NULL.
 * @param surface Borrowed modifiable raster surface from dirty clip; not NULL.
 * @param colors Borrowing RGB colors of the enabled state/theme; not NULL.
 * @param flags FOCUSED/CARET bits; the cart is drawn only with both, focus includes scrolling.
 * @return OK or argument/prepare error; prepare error does not change pixels.
 * @note Background/border control and high contrast are enabled by the owner. Timers are not created here.
 */
tkui_status tkui_edit_view_draw(tkui_edit_view *view,
                                tkui_raster_surface *surface,
                                const tkui_edit_view_colors *colors,
                                unsigned flags);
/**
 * @brief Reads origin/clip strings and an element-bound cart to position IME.
 * @param view Borrowed prepared representation; not NULL, model has not changed from prepare.
 * @param placement Required output of the string geometry in physical pixels.
 * @param caret Required output of the cart intersected with the clip element; blank is allowed.
 * @return OK or ARGUMENT; if error, the output is saved.
 * @note The owner limits the area to the window and translates the physical coordinates into
 * the window coordinates before the SDL text input area.
 */
tkui_status tkui_edit_view_geometry(const tkui_edit_view *view,
                                    tkui_text_placement *placement,
                                    tkui_core_rect *caret);
/**
 * @brief Places the cart on the physical x using the same graphem geometry as the drawing.
 * @param view Modifiable prepared view; not NULL.
 * @param x Coordinate relative to framebuffer; outside of the element is allowed for drag.
 * @param extend A non-zero value preserves the anchor, otherwise starts a new selection.
 * @return OK or error in preparation/arguments; failure saves the model selection.
 */
tkui_status tkui_edit_view_hit(tkui_edit_view *view, int x, int extend);

/** @brief The byte boundaries of the source word that the selection is held over when dragged. */
typedef struct tkui_edit_word_span
{
    size_t first, last;
} tkui_edit_word_span;

/**
 * @brief Selects the word under the cursor or the entire line and scrolls the text to the cart.
 * @param view Prepared modifiable view, not NULL.
 * @param x The framebuffer coordinate in physical pixels, allowed outside the field.
 * @param whole_line A non-zero value selects the entire string. The password is always selected in its entirety.
 * @param origin Borrowing word borders when clicked or NULL for new selection.
 * @return OK or error of preparation or arguments with preserving the previous selection.
 */
tkui_status tkui_edit_view_hit_span(tkui_edit_view *view,
                                    int x,
                                    int whole_line,
                                    const tkui_edit_word_span *origin);
/**
 * @brief Moves the cart visually with bidi-side and horizontal scroll.
 * @param view Modifiable prepared view; not NULL.
 * @param direction -1 for left-handed movement, +1 for right-handed movement.
 * @param extend A non-zero value preserves the anchor; otherwise the selection collapses to the
 * visual left/right of its two ends.
 * @return OK or error; failure saves the model selection.
 */
tkui_status tkui_edit_view_move(tkui_edit_view *view, int direction, int extend);
#ifdef __cplusplus
}
#endif
#endif
