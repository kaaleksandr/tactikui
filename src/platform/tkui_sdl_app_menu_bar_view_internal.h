/** @file tkui_sdl_app_menu_bar_view_internal.h @brief Independent horizontal SDL MenuBar snapshot. */
#ifndef TACTIK_SDL_APP_MENU_BAR_VIEW_INTERNAL_H
#define TACTIK_SDL_APP_MENU_BAR_VIEW_INTERNAL_H
#include "tkui_sdl_app_menu_view_internal.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The root header snapshot owns the text, the ID is preserved after changes to the source model. */
typedef struct tkui_sdl_menu_bar_item
{
    int id, enabled, left, right;
    tkui_menu_item_kind kind;
    tkui_sdl_menu_caption text;
    tkui_motion_channel hover_motion, press_motion;
} tkui_sdl_menu_bar_item;

/** @brief The owner font/items snapshot; bounds is published after all captions are prepared. */
typedef struct tkui_sdl_menu_bar_view
{
    tkui_text_font *font;
    tkui_sdl_menu_bar_item *items;
    int count, prepared;
    tkui_text_alignment alignment;
    tkui_menu_bar_metrics metrics;
    tkui_core_rect bounds;
} tkui_sdl_menu_bar_view;

/**
 * @brief Creates an independent root snapshot of the MenuBar without the SDL window and without retaining the source model.
 * @param model Borrowed valid Menu model before return; not NULL.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowed valid style or NULL for the theme.
 * @param scale Positive end scale up to 512; physical em is limited to 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors and overrides.
 * @param path Borrowed strict UTF-8 path or NULL for directory; not needed after return.
 * @param face TTC index 0..65535; without path equals zero.
 * @param result Required possessive output; NULL on failure, empty model creates empty view.
 * @return OK or error; partial resources and changes to the source model are not left.
 */
tkui_status tkui_sdl_menu_bar_view_create(const tkui_menu_model *model,
                                          const tkui_theme *theme,
                                          const tkui_style *style,
                                          float scale,
                                          int high_contrast,
                                          const char *path,
                                          int face,
                                          tkui_sdl_menu_bar_view **result);

/**
 * @brief Atomically prepares horizontal captions in absolute framebuffer coordinates.
 * @param view Borrowed own snapshot; not NULL, font/models are not changed from outside.
 * @param bounds Borrowing bounds width/height 0..INT_MAX; not NULL, empty ones are allowed.
 * @param alignment LEFT/CENTER/RIGHT captions; same for all roots.
 * @return OK or ARGUMENT/MEMORY/FORMAT; fail preserves previous bounds/view, redo does not allocate memory.
 */
tkui_status tkui_sdl_menu_bar_view_arrange(tkui_sdl_menu_bar_view *view,
                                           const tkui_core_rect *bounds,
                                           tkui_text_alignment alignment);

/**
 * @brief Draws the prepared MenuBar with common AA shapes and contrast palette without allocations.
 * @param view Borrowed immutable snapshot with ready layout; not NULL.
 * @param paint Borrowed valid scene; selected specifies current ID, opened specifies open root ID.
 * @param background The actual RGB background of the string, already resolved by the caller with HC accounting.
 * @param focused A non-zero value shows the keyboard outline of the selected heading.
 * @param surface Framebuffer with ancestor/dirty clip; not NULL, ownership and fields are preserved.
 * @return OK or ARGUMENT/VALIDATION/caption error; no system operations and events.
 */
tkui_status tkui_sdl_menu_bar_view_draw(const tkui_sdl_menu_bar_view *view,
                                        const tkui_sdl_menu_paint *paint,
                                        tkui_color background,
                                        int focused,
                                        tkui_raster_surface *surface);

/**
 * @brief Returns the available root ID under the point with viewport and disabled/separator.
 * @param view Borrowed prepared view or NULL.
 * @param x Absolute physical coordinate x framebuffer, including negatives.
 * @param y The absolute physical coordinate of the framebuffer y, including negatives.
 * @return Persistent ID or -1 outside viewport/available headers; no memory allocated.
 */
int tkui_sdl_menu_bar_view_hit(const tkui_sdl_menu_bar_view *view, int32_t x, int32_t y);

/**
 * @brief Removes caption to models and common font without SDL/SDK operations.
 * @param view Ownership to be transferred is either NULL; partially created object is allowed.
 * @return Returns nothing; after returning, a non-zero pointer is invalid.
 */
void tkui_sdl_menu_bar_view_destroy(tkui_sdl_menu_bar_view *view);

#ifdef __cplusplus
}
#endif
#endif
