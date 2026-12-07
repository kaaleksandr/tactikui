/** @file tkui_sdl_picker_view.h @brief Independent CPU snapshot of the closed field SDL pickers. */
#ifndef TACTIK_SDL_PICKER_VIEW_H
#define TACTIK_SDL_PICKER_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_picker_visual.h>
#include <tactik/core/tkui_motion.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A snapshot without references to the app, widget, locale, and source caption. */
typedef struct tkui_sdl_picker_view tkui_sdl_picker_view;

/** @brief Parameters are borrowed only until create returns; the caption is already formatted by caller. */
typedef struct tkui_sdl_picker_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const char *text, *path;
    tkui_core_rect bounds;
    float scale;
    int face, enabled, high_contrast, invalid, has_value, open;
    tkui_text_alignment alignment;
} tkui_sdl_picker_options;

/**
 * @brief Copy the caption and layout, opens the custom font and prepares the full frame of the field.
 * @param options Required theme/style with valid values, text UTF-8 up to 65536 bytes; scale
 *     (0.512), bounds are arranged, sizes 0..32767 physical pixels; alignment
 *     LEFT/CENTER/RIGHT. path — the path to be copied or NULL for the system directory; face
 *     0..65535, without path face=0. All pointers are borrowed only until return.
 * @param result Required possessive output; NULL on failure, destroy required.
 * @return OK or argument/memory/font/text error; the source data is not changed. Caption uses
 *     real metrics and reduces vertical padding without reducing font.
 */
tkui_status tkui_sdl_picker_view_create(const tkui_sdl_picker_options *options,
                                        tkui_sdl_picker_view **result);

/**
 * @brief Removes the caption before its model and custom font.
 * @param view The transferred ownership is either NULL; the pointer is invalid after the call.
 * @return Returns nothing; system windows and locale are not used.
 */
void tkui_sdl_picker_view_destroy(tkui_sdl_picker_view *view);

/**
 * @brief Reads the natural size of the field until it is limited by the external layout.
 * @param view Borrowed ready snapshot, not NULL.
 * @param width Required output width 0..32767 physical pixels with reserve arrow.
 * @param height Required independent output height of 0..32767 pixels with actual font string.
 * @return OK or ARGUMENT without writing outputs; no memory is allocated.
 */
tkui_status tkui_sdl_picker_view_metrics(const tkui_sdl_picker_view *view, int *width, int *height);

/**
 * @brief Checks the exact match of the prepared geometry without re-opening the font.
 * @param view The borrowed ready snapshot is either NULL.
 * @param bounds Borrowing area of physical pixels or NULL; not changed.
 * @return One if all borders match, otherwise zero; no memory is allocated. The model, font,
 *     and layout are maintained by a separate caller transaction.
 */
int tkui_sdl_picker_view_matches_bounds(const tkui_sdl_picker_view *view,
                                        const tkui_core_rect *bounds);

/**
 * @brief Updates accessibility without reopening the font and removes inaccessible transitions.
 * @param view The ready-to-edit snapshot is either NULL.
 * @param enabled A non-zero value allows the field.
 * @return Returns nothing; no memory is allocated, NULL has no effect.
 */
void tkui_sdl_picker_view_enabled(tkui_sdl_picker_view *view, int enabled);

/**
 * @brief Updates the validation priority without resetting the text and memory allocation.
 * @param view The snapshot that can be changed or NULL.
 * @param invalid A non-zero value includes field error; HC is resolved by the common palette.
 * @return Returns nothing; NULL has no effect, caption and geometry are preserved.
 */
void tkui_sdl_picker_view_invalid(tkui_sdl_picker_view *view, int invalid);

/**
 * @brief Instantly updates the exposure, color and direction of the arrow without preparing the text.
 * @param view The snapshot that can be changed or NULL.
 * @param open A non-zero value indicates the field's own open pane.
 * @return Returns nothing; NULL has no effect, memory and timers are not created.
 */
void tkui_sdl_picker_view_open(tkui_sdl_picker_view *view, int open);

/**
 * @brief Continues hover/pressed with current share of common channels 120/85ms.
 * @param view The ready-to-edit snapshot is either NULL.
 * @param hovered A non-zero value sets the target hover=255.
 * @param pressed A non-zero value sets the target pressed=255.
 * @param animate Zero immediately sets the shares; HC/disabled also suppresses the transition.
 * @param now The monotonous time in milliseconds modulo uint32_t.
 * @return One if the next frame is needed; otherwise zero. Memory and timers are not created.
 */
int tkui_sdl_picker_view_motion(
    tkui_sdl_picker_view *view, int hovered, int pressed, int animate, uint32_t now);

/**
 * @brief Moves the current channels when replacing a frame of the same field.
 * @param target Changeable snapshot or NULL; disabled/HC do not accept channels.
 * @param source The borrowed previous snapshot is either NULL; does not change.
 * @return Returns nothing; no memory is allocated, the original snapshot can be deleted after the call.
 */
void tkui_sdl_picker_view_copy_motion(tkui_sdl_picker_view *target,
                                      const tkui_sdl_picker_view *source);

/**
 * @brief Draws the finished field, arrow and focus with common raster/caption renderer without allocations.
 * @param view Borrowing ready snapshot, not NULL; caption model is unchangeable.
 * @param surface Borrowed framebuffer from dirty/ancestor clip, not NULL; fields are preserved.
 * @param now The monotonous time in milliseconds modulo uint32_t.
 * @param focused A non-zero value draws the focus of the available field.
 * @return OK or ARGUMENT/error renderer. Drawing is limited by bounds and source clip; empty
 *     sizes/clip are allowed, background under rounded corners is prepared by caller.
 */
tkui_status tkui_sdl_picker_view_draw(const tkui_sdl_picker_view *view,
                                      tkui_raster_surface *surface,
                                      uint32_t now,
                                      int focused);
#ifdef __cplusplus
}
#endif
#endif
