/** @file tkui_sdl_tree_view.h @brief CPU-independent UTF-8 TreeView snapshot without system tree. */
#ifndef TACTIK_PLATFORM_SDL_TREE_VIEW_H
#define TACTIK_PLATFORM_SDL_TREE_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_tree_model.h>
#include <tactik/core/tkui_list_layout.h>

/** @brief Borrowing settings are effective until create returns; all sizes except DIP fields are in px. */
typedef struct tkui_sdl_tree_view_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const char *path;
    float scale;
    tkui_text_alignment alignment;
    int face, high_contrast, enabled, animate;
    int width, height, x, y;
    int row_height, indentation; /**< DIP; row_height=0 selects the full font metrics. */
    int checkboxes, current;
    tkui_tree_view_selection_mode selection_mode;
    int64_t scroll_x, scroll_y;
    const char *empty_text; /**< Strict UTF-8 empty tree; NULL equals "", copied. */
} tkui_sdl_tree_view_options;

/** @brief Opaque owned snapshot; the model and its borrowed data are not retained. */
typedef struct tkui_sdl_tree_view tkui_sdl_tree_view;

/**
 * @brief Builds an independent snapshot of visible strings, captions, and geometry.
 * @param model Initialized UTF-8 model, not NULL; do not change/destroy until returned.
 * @param options Required theme/style, scale (0,512), viewport 1..32767 px with borders in int.
 * row_height 0..256 DIP, indentation 1..256 DIP; scroll_x/y non-negative up to INT_MAX*32767
 * px. current — live ID or -1; hidden current is not drawn. path/face corresponds to font_open.
 * empty_text is copied when empty model; caption is not scrolled along with lines.
 * @param result Required possessive output; NULL on error, destroy required.
 * @return OK or ARGUMENT/MEMORY/FORMAT/font error; model and data remain unchanged.
 */
tkui_status tkui_sdl_tree_view_create(const tkui_tree_model *model,
                                      const tkui_sdl_tree_view_options *options,
                                      tkui_sdl_tree_view **result);

/**
 * @brief Releases a complete or partial image.
 * @param view The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; model and data are not affected.
 */
void tkui_sdl_tree_view_destroy(tkui_sdl_tree_view *view);

/**
 * @brief Draws independent lines, arrows, markers and focus contour with dirty clip preserved.
 * @param view The finished snapshot is not NULL; the source model is not needed.
 * @param surface Borrowed framebuffer, not NULL; ownership is not passed.
 * @param now The monotonous time in milliseconds modulo 2^32 for transitions.
 * @return OK or renderer/caption error; no highlights and no reading of the source model.
 */
tkui_status tkui_sdl_tree_view_draw(const tkui_sdl_tree_view *view,
                                    tkui_raster_surface *surface,
                                    uint32_t now);

/**
 * @brief Finds the constant ID and part of the string by the framebuffer coordinates.
 * @param view The finished snapshot is either NULL.
 * @param x The horizontal coordinate of the physical pixels.
 * @param y The vertical coordinate of the physical pixels.
 * @param part ROW/EXPANDER/CHECKBOX output required; if missed, NONE.
 * @return Permanent ID or -1 on missed/error; arrow is only available on branch/hint.
 */
int tkui_sdl_tree_view_hit(const tkui_sdl_tree_view *view, int x, int y, tkui_tree_hit_part *part);

/**
 * @brief Reads the prepared data area, row height and full width of the content.
 * @param view A non-null, initialized snapshot.
 * @param result Required output of physical metrics; saved on error.
 * @return OK or ARGUMENT; no highlights and reference to the source model.
 */
tkui_status tkui_sdl_tree_view_metrics(const tkui_sdl_tree_view *view, tkui_list_layout *result);

/**
 * @brief Returns the visible caption area for the overlay, excluding the arrow and checkbox.
 * @param view A non-null, initialized snapshot.
 * @param item The permanent ID of the visible prepared string.
 * @param result Mandatory output of rectangle in px window; error saves it.
 * @return OK or ARGUMENT for hidden/remote host or no visible caption.
 */
tkui_status tkui_sdl_tree_view_text_rect(const tkui_sdl_tree_view *view,
                                         int item,
                                         tkui_core_rect *result);

/**
 * @brief Calculates both axes for the display of the line, including the arrow, flag, and caption width.
 * @param view The finished snapshot, not NULL; not changed.
 * @param item A permanent ID of the visible projection, including strings outside the viewport.
 * @param top Requires the top row output; error saves it.
 * @param left Required output of horizontal position in px; error saves it.
 * @return OK or ARGUMENT; no selections or events, result is limited to the snapshot range.
 */
tkui_status tkui_sdl_tree_view_reveal_position(const tkui_sdl_tree_view *view,
                                               int item,
                                               int *top,
                                               int *left);

/**
 * @brief Reads the actual scroll of the prepared snapshot after the range limitation.
 * @param view A non-null, initialized snapshot.
 * @param top Mandatory top row index output; saved on error.
 * @param left Mandatory horizontal scroll output in px; saved on error.
 * @return OK or ARGUMENT; no highlights and reference to the source model.
 */
tkui_status tkui_sdl_tree_view_position(const tkui_sdl_tree_view *view, int *top, int *left);

/**
 * @brief Prepares the view area shift and places only visible captions.
 * @param view A completed snapshot without unfinished preparation, not NULL; ownership is retained.
 * @param x Non-negative horizontal position in px; limited by content width.
 * @param y Non-negative vertical position in px; allows for incomplete top row.
 * @return OK requires finish_scroll; the previous drawing and scroll are saved until publishing.
 */
tkui_status tkui_sdl_tree_view_prepare_scroll(tkui_sdl_tree_view *view, int64_t x, int64_t y);

/**
 * @brief Publishes or unprepares visible strings.
 * @param view Live snapshot after prepare_scroll, not NULL; ownership is retained.
 * @param commit A non-zero value publishes a new frame; a zero value preserves the old one.
 * @return Returns nothing; completion requires no memory allocations.
 */
void tkui_sdl_tree_view_finish_scroll(tkui_sdl_tree_view *view, int commit);

/**
 * @brief Changes the visibility of the current row outline without changing the selection.
 * @param view The finished snapshot is either NULL.
 * @param focused A non-zero value allows the active keyboard focus contour.
 * @param current Persistent ID or -1; hidden/remote ID is not drawn.
 * @return Returns nothing; no allocations, no row selections.
 */
void tkui_sdl_tree_view_focus(tkui_sdl_tree_view *view, int focused, int current);

/**
 * @brief Refreshes the current single-choice node without measuring the rows.
 * @param view Snapshot complete, not NULL; ownership retained.
 * @param item A permanent host ID or -1 to deselect.
 * @return Returns nothing; multiple selection checks and focus are retained.
 */
void tkui_sdl_tree_view_select(tkui_sdl_tree_view *view, int item);

/**
 * @brief Enforces accessibility and permission of transitions.
 * @param view The finished snapshot is either NULL.
 * @param enabled A non-zero value allows the active palette.
 * @param animate A non-zero value allows animation outside high contrast.
 * @return Returns nothing; disabled/HC terminates transitions immediately.
 */
void tkui_sdl_tree_view_state(tkui_sdl_tree_view *view, int enabled, int animate);

/**
 * @brief Continues hover/pressed 120/85 ms with current share for permanent IDs.
 * @param view The finished snapshot is either NULL.
 * @param hovered The constant ID of the referenced string or -1.
 * @param pressed The permanent ID of the string pressed or -1.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1 when transition is active, otherwise 0; HC/disabled/reduced motion are not animated.
 */
int tkui_sdl_tree_view_tick(tkui_sdl_tree_view *view, int hovered, int pressed, uint32_t now);

/**
 * @brief Preserves the transition channels of common permanent IDs after sorting/unfolding.
 * @param view New finished snapshot, not NULL.
 * @param previous Previous snapshot of the same model or NULL; not released.
 * @return Returns nothing; geometry, selection, and captions remain new.
 */
void tkui_sdl_tree_view_copy_motion(tkui_sdl_tree_view *view, const tkui_sdl_tree_view *previous);
#endif
