/** @file tkui_sdl_app_menu_view_internal.h @brief Independent snapshot of popup text resources. */
#ifndef TACTIK_SDL_APP_MENU_VIEW_INTERNAL_H
#define TACTIK_SDL_APP_MENU_VIEW_INTERNAL_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_menu_layout.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A custom UTF-8 model and view, borrowing the common font level. */
typedef struct tkui_sdl_menu_caption
{
    tkui_label_model *model;
    tkui_caption_view *view;
    int width, height;
} tkui_sdl_menu_caption;

/**
 * @brief Creates a custom UTF-8 caption from the platform-specific wchar_t menu bar.
 * @param text Valid wchar_t=2/4 up to 65536 UTF-8 bytes or NULL for an empty caption.
 * @param font Borrowed immutable font, lasting longer than caption; not NULL.
 * @param result Requires exit without resources; error preserves it.
 * @return OK or conversion/memory/font error; source string not retained.
 */
tkui_status tkui_sdl_menu_caption_create(const wchar_t *text,
                                         tkui_text_font *font,
                                         tkui_sdl_menu_caption *result);

/**
 * @brief Removes the caption view before the own model, keeping the borrowed font.
 * @param caption Required own or null entry; reset.
 * @return Returns nothing; recall for a null record is allowed.
 */
void tkui_sdl_menu_caption_dispose(tkui_sdl_menu_caption *caption);

/** @brief Snapshot row does not contain the source row/array model menu. */
typedef struct tkui_sdl_menu_row
{
    int id, enabled, checked, offset;
    tkui_menu_item_kind kind;
    tkui_sdl_menu_caption text, icon, shortcut;
    /* Channels belong to the frame line; closing the layer removes all transitions at once. */
    tkui_motion_channel hover_motion, press_motion;
} tkui_sdl_menu_row;

/** @brief Custom font and immutable captions; natural separated from the actual viewport. */
typedef struct tkui_sdl_menu_view
{
    tkui_text_font *font;
    tkui_sdl_menu_row *rows;
    int count, top, prepared, prepared_width;
    /* The semi-open range includes partially visible lines and separators. */
    int first, end;
    tkui_text_alignment alignment;
    tkui_menu_metrics natural, metrics;
} tkui_sdl_menu_view;

/** @brief Non-owning popup scene; selected/opened are set by constant ID or -1. */
typedef struct tkui_sdl_menu_paint
{
    const tkui_theme *theme;
    const tkui_style *style;
    float scale;
    int high_contrast, enabled, selected, opened;
    uint32_t now;
} tkui_sdl_menu_paint;

/**
 * @brief Draws the panel, lines and captions by common CPU primitives without allocating memory.
 * @param view Borrowed prepared snapshot with unchangeable models/font; not NULL.
 * @param paint Borrowed valid scene with non-zero theme/style; not NULL.
 * @param surface A variable framebuffer of the actual size of the view; the clip limits the dirty.
 * @return OK or ARGUMENT/VALIDATION/error captions; ownership and surface fields are retained.
 */
tkui_status tkui_sdl_menu_view_draw(const tkui_sdl_menu_view *view,
                                    const tkui_sdl_menu_paint *paint,
                                    tkui_raster_surface *surface);

/**
 * @brief Creates independent UTF-8 captions and common level metrics without SDL window.
 * @param model Borrowed valid model before return; not NULL, not retained after success.
 * @param parent Live SUBMENU ID or -1 for root; empty level returns OK/NULL without resources.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL for the theme.
 * @param scale Positive final content scale; font is limited to 1..512 physical pixels.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowed strict UTF-8 path or NULL for directory; not needed after return.
 * @param face TTC index 0..65535; without path should be 0.
 * @param result Mandatory possessive output; NULL on failure or empty level.
 * @return OK or ARGUMENT/MEMORY/IO/FORMAT/UNSUPPORTED; source is not changed, no partial resources.
 */
tkui_status tkui_sdl_menu_view_create(const tkui_menu_model *model,
                                      int parent,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast,
                                      const char *path,
                                      int face,
                                      tkui_sdl_menu_view **result);

/**
 * @brief Prepares immutable captions columns for the actual viewport with clipping/ellipsis.
 * @param view Borrowed snapshot; not NULL, its model/font is not changed from outside.
 * @param width The positive actual width of the framebuffer in pixels.
 * @param height The positive actual height of the framebuffer in pixels.
 * @param top Non-negative requested scroll, content-limited.
 * @param alignment LEFT/CENTER/RIGHT for the main caption; icon CENTER, shortcut RIGHT.
 * @return OK or ARGUMENT/MEMORY/FORMAT; error retains previous published geometry.
 * @note Changing only the position with the same width uses the ready caches without allocations.
 */
tkui_status tkui_sdl_menu_view_arrange(
    tkui_sdl_menu_view *view, int width, int height, int top, tkui_text_alignment alignment);

/**
 * @brief Releases view to models and common font without SDL/SDK operations.
 * @param view Ownership transferred or NULL; partially created object allowed.
 * @return Returns nothing; after returning, a non-zero pointer is invalid.
 */
void tkui_sdl_menu_view_destroy(tkui_sdl_menu_view *view);

#ifdef __cplusplus
}
#endif
#endif
