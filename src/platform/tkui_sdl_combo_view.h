/** @file tkui_sdl_combo_view.h @brief An independent UTF-8 snapshot of the expanded ComboBox. */
#ifndef TACTIK_SDL_COMBO_VIEW_H
#define TACTIK_SDL_COMBO_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_combo_model.h>
#include <tactik/core/tkui_motion.h>

/** @brief The string has a model and caption, the font is borrowed from the general image. */
typedef struct tkui_sdl_combo_row
{
    tkui_label_model *model;
    tkui_caption_view *caption;
    tkui_motion_channel hover, press;
    /* Under-the-mouse lines and fading transitions are joined without allocating memory per frame. */
    int tracked, motion_next;
} tkui_sdl_combo_row;

/** @brief Create parameters: Pointers are borrowed only before creat returns. */
typedef struct tkui_sdl_combo_view_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const char *path;
    float scale;
    int face, high_contrast, animate, max_rows, minimum_width, selected;
    tkui_text_alignment alignment;
} tkui_sdl_combo_view_options;

/**
 * @brief The snapshot owns the font and strings, does not hold the ComboBox model or user data.
 * @note Geometry in physical pixels. count is fixed; selected/hovered/pressed — indexes or -1.
 * Failed preparation preserves the previous geometry and the finished drawing.
 */
typedef struct tkui_sdl_combo_view
{
    tkui_text_font *font;
    tkui_sdl_combo_row *rows;
    tkui_theme theme;
    tkui_style style;
    float scale;
    tkui_text_alignment alignment;
    int count, row_height, inset, padding, radius, scrollbar;
    int natural_width, natural_height, width, height, top, visible, prepared;
    int selected, hovered, pressed, high_contrast, animate;
    int motion_head, motion_active;
} tkui_sdl_combo_view;

/**
 * @brief Creates an independent snapshot and prepares its natural viewport.
 * @param model Borrowing valid model, not NULL; not retained after return.
 * @param options Required parameters: scale 0..512 without zero, max_rows 1..1000,
 * minimum_width 1..32767 px, selected -1..count-1; theme/style is allowed and not NULL. path —
 * UTF-8 file or NULL for directory, face 0..65535, without path face=0.
 * @param result Required possessive output; NULL on error or empty model.
 * @return OK or ARGUMENT/MEMORY/FORMAT/font error; the source model is not changed.
 */
tkui_status tkui_sdl_combo_view_create(const tkui_combo_model *model,
                                       const tkui_sdl_combo_view_options *options,
                                       tkui_sdl_combo_view **result);

/**
 * @brief Releases captions before models and common font.
 * @param view Ownership to be transferred or NULL.
 * @return Returns nothing; the base ComboBox model is not affected.
 */
void tkui_sdl_combo_view_destroy(tkui_sdl_combo_view *view);

/**
 * @brief Prepares visible rows, limiting the top row to a valid range.
 * @param view Live snapshot, not NULL.
 * @param width The width of the viewport is 1..32767 physical pixels.
 * @param height The height of the viewport is 1..32767 physical pixels.
 * @param top Requested top row index; limited to 0..count-visible.
 * @return OK or ARGUMENT/caption error; error saves previously finished frame, same viewport does not allocate memory.
 */
tkui_status tkui_sdl_combo_view_prepare(tkui_sdl_combo_view *view, int width, int height, int top);

/**
 * @brief Finds a string by physical coordinates without reading the source list.
 * @param view The prepared snapshot is either NULL.
 * @param x Horizontal coordinate of the physical pixel relative to the viewport.
 * @param y The vertical coordinate of the physical pixel relative to the viewport.
 * @return The row index is either -1 outside the rows, on the frame/scrollbar, or before preparation.
 */
int tkui_sdl_combo_view_hit(const tkui_sdl_combo_view *view, int x, int y);

/**
 * @brief Returns the general scroll geometry for drawing and pointer hit testing.
 * @param view The prepared snapshot is either NULL.
 * @param track Required output of the full-band capture area in physical pixels.
 * @param thumb Mandatory output of full slider inside track, not coinciding with track.
 * @return 1 if lane is present; 0 reset both outputs for missing/narrow viewport.
 */
int tkui_sdl_combo_view_scrollbar(const tkui_sdl_combo_view *view,
                                  tkui_core_rect *track,
                                  tkui_core_rect *thumb);

/**
 * @brief Advances string breaks from current values; the logical choice is applied immediately.
 * @param view Live snapshot, not NULL; selected/hovered/pressed already assigned by controller.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1, while still need frames; 0 after completion, in high contrast/reduced motion transitions are instant.
 */
int tkui_sdl_combo_view_tick(tkui_sdl_combo_view *view, uint32_t now);

/**
 * @brief Draws lines, frame, and scroll bar without allocating memory.
 * @param view Prepared snapshot, not NULL; font and model are unchanged.
 * @param surface Framebuffer not less than viewport, not NULL; dirty clip is saved.
 * @param now Monotone milliseconds for sample transitions.
 * @return OK or ARGUMENT/VALIDATION/renderer error; source model not read.
 */
tkui_status tkui_sdl_combo_view_draw(const tkui_sdl_combo_view *view,
                                     tkui_raster_surface *surface,
                                     uint32_t now);
#endif
