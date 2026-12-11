/** @file tkui_sdl_list_view.h @brief Independent SDL snapshot of ListView/ListBox rows and headers. */
#ifndef TACTIK_SDL_LIST_VIEW_H
#define TACTIK_SDL_LIST_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_list_model.h>
#include <tactik/core/tkui_list_layout.h>

/**
 * @brief Reads one visible cell of the virtual source under the backend protection.
 * @param context Borrowing context; the caller specifies the NULL validity.
 * @param row The string index 0..count-1, including the indexes around INT_MAX.
 * @param column Boolean column; 0 for headless list mode.
 * @param text Requires strict UTF-8 output, not NULL on success; copied until next call.
 * @param selected The required output of the row mark, the same for all its columns.
 * @return OK or source/lifetime error; error cancels the entire snapshot.
 */
typedef tkui_status (*tkui_sdl_list_cell_fn)(
    void *context, int row, int column, const char **text, int *selected);

/**
 * @brief Looks up a visible virtual row's identity while preparing its cells.
 * @param context Borrowed source context.
 * @param row Zero-based row within the source.
 * @param id Required output; zero means the row has no accessible identity.
 * @return OK or a source error that cancels snapshot preparation.
 */
typedef tkui_status (*tkui_sdl_list_row_id_fn)(void *context, int row, tkui_list_view_item_id *id);

/** @brief Unchangeable borrowed source for the time of create; no calls after return. */
typedef struct tkui_sdl_list_source
{
    void *context;
    int count; /**< A non-negative number of rows; no string array required. */
    tkui_sdl_list_cell_fn cell;
    tkui_sdl_list_row_id_fn row_id; /**< Optional stable ID for the visible row. */
} tkui_sdl_list_source;

/** @brief Required theme/style, other pointers are borrowed only at create time. */
typedef struct tkui_sdl_list_view_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const char *path;
    float scale;
    tkui_text_alignment alignment;
    int face, high_contrast, enabled, animate, details, row_height;
    int width, height;
    int x, y; /**< Start of viewport in framebuffer coordinates; negative positions are allowed. */
    int64_t scroll_x, scroll_y;
    int use_top,
        top; /**< With use_top both axes are limited by content; the vertical is set by the string index. */
    int reveal_active, reveal_index; /**< When use_top: an optional existing string to display. */
    const tkui_sdl_list_source
        *source;            /**< NULL: model rows; otherwise model only specifies columns. */
    const char *empty_text; /**< Strict UTF-8 empty list; NULL equals "", copied. */
} tkui_sdl_list_view_options;
/** @brief An opaque owner snapshot; does not hold the source model or its data. */
typedef struct tkui_sdl_list_view tkui_sdl_list_view;

/**
 * @brief Completes the owner's actions before atomic publishing a new scroll.
 * @param context Borrowing context; the NULL validity determines the calling code.
 * @return OK allows publishing; error cancels the new geometry. Re-entry is prohibited.
 */
typedef tkui_status (*tkui_sdl_list_commit_fn)(void *context);

/**
 * @brief Returns the range of visible rows, including partially displayed edges.
 * @param view The borrowed snapshot or NULL for an empty range.
 * @param first Required first line output, not NULL.
 * @param end Required excluding boundary output, not NULL.
 * @return Returns nothing; model and source callbacks are not read.
 */
void tkui_sdl_list_view_visible_rows(const tkui_sdl_list_view *view, int *first, int *end);

/**
 * @brief Reads virtual row data from the published viewport without calling the source.
 * @param view Borrowed snapshot or NULL.
 * @param row Zero-based absolute row index.
 * @param id Required output; zero if the row has no accessible identity.
 * @param selected Required output; nonzero when the row is selected.
 * @return Borrowed UTF-8 from the first logical cell until the next view change, or NULL
 *     when the row is outside the virtual snapshot.
 */
const char *tkui_sdl_list_view_virtual_row(const tkui_sdl_list_view *view,
                                           int row,
                                           tkui_list_view_item_id *id,
                                           int *selected);

/**
 * @brief Reads a virtual cell from the published viewport without calling its data source.
 * @param view Borrowed snapshot or NULL.
 * @param row Zero-based absolute row index.
 * @param column Zero-based logical column index.
 * @return Borrowed UTF-8 until the view changes, or NULL if the cell is outside the snapshot.
 */
const char *tkui_sdl_list_view_virtual_cell(const tkui_sdl_list_view *view, int row, int column);

/** @brief Hit testing result: row/column -1 out of data, header distinguishes header. */
typedef struct tkui_sdl_list_hit
{
    int row, column, header;
} tkui_sdl_list_hit;

/**
 * @brief Finds a string or header with the same geometry as the drawing.
 * @param view The finished snapshot is either NULL; the source model is not read.
 * @param x The X coordinate of the framebuffer in physical pixels.
 * @param y The Y coordinate of the framebuffer in physical pixels.
 * @param result Required output; outside the contents row/column is -1, header is 0.
 * @return 1 for row or header, 0 for out of contents/error; no allocations. In the row to the
 * right of the last column column=-1; in list mode column=0.
 */
int tkui_sdl_list_view_hit(const tkui_sdl_list_view *view, int x, int y, tkui_sdl_list_hit *result);
/**
 * @brief Finds header separator with 4 DIP tolerance on full frame geometry.
 * @param view The borrowed snapshot is either NULL.
 * @param x The X coordinate of the framebuffer in physical pixels.
 * @param y The Y coordinate of the framebuffer in physical pixels.
 * @return Logical column to the left of the separator or -1 outside headers; no allocations.
 */
int tkui_sdl_list_view_separator(const tkui_sdl_list_view *view, int x, int y);

/**
 * @brief Identifies the item by the client coordinates of the published snapshot.
 * @param view The borrowed snapshot is either NULL.
 * @param x The X coordinate in physical pixels of the client, including negative values.
 * @param y The Y coordinate in physical pixels of the client, including negative values.
 * @param result Required output; if failed, returns -1 and header=0.
 * @return 1 for hit, 0 for missed or error; coordinate addition is not overflown.
 */
int tkui_sdl_list_view_client_hit(const tkui_sdl_list_view *view,
                                  int x,
                                  int y,
                                  tkui_sdl_list_hit *result);

/**
 * @brief Releases a complete or partially created snapshot.
 * @param view Ownership to be transferred or NULL.
 * @return Returns nothing; the source model and data are not affected.
 */
void tkui_sdl_list_view_destroy(tkui_sdl_list_view *view);

/**
 * @brief Applies accessibility and transition allowance without rearranging the text.
 * @param view Live snapshot or NULL.
 * @param enabled A non-zero value allows the active palette.
 * @param animate A non-zero value allows transitions outside high contrast.
 * @return Returns nothing; disabled/reduced motion immediately ends transitions.
 */
void tkui_sdl_list_view_state(tkui_sdl_list_view *view, int enabled, int animate);

/**
 * @brief Updates the keyboard focus to the current line without rewriting the text.
 * @param view Live snapshot or NULL.
 * @param focused A non-zero value indicates the active keyboard focus of the list.
 * @param current The index of the current row; no outline is drawn outside the model.
 * @return Returns nothing; no allocations, no change in checkboxes.
 */
void tkui_sdl_list_view_focus(tkui_sdl_list_view *view, int focused, int current);

/**
 * @brief Specifies the header states and the sorting direction without allocations.
 * @param view The borrowed snapshot is either NULL.
 * @param hovered A logical column or -1.
 * @param pressed Logical column pushed or -1.
 * @param column Sort column either -1.
 * @param order ASCENDING/DESCENDING; NONE hides the arrow.
 * @return Returns nothing; transitions are updated by tick, drawings are updated by draw.
 */
void tkui_sdl_list_view_headers(tkui_sdl_list_view *view,
                                int hovered,
                                int pressed,
                                int column,
                                tkui_list_view_sort_order order);
/**
 * @brief Updates only the arrow, keeping the current header transition targets.
 * @param view The borrowed snapshot is either NULL.
 * @param column A logical column or -1.
 * @param order ASCENDING/DESCENDING; NONE hides the arrow.
 * @return Returns nothing; no allocations or text restructuring.
 */
void tkui_sdl_list_view_sort(tkui_sdl_list_view *view, int column, tkui_list_view_sort_order order);

/**
 * @brief Finds the insertion point in the middle of the other headings.
 * @param view The borrowed snapshot is either NULL.
 * @param column The logical index of the mobile column.
 * @param x The horizontal coordinate of the framebuffer in physical pixels.
 * @return Visual position 0..count-1 or -1 if image/column is incorrect.
 */
int tkui_sdl_list_view_reorder_target(const tkui_sdl_list_view *view, int column, int x);

/**
 * @brief Sets the insertion marker without changing the model and allocating memory.
 * @param view The snapshot to be changed is either NULL.
 * @param source The initial visual position; -1 hides the marker.
 * @param target The final visual position after the source column is removed.
 * @return Returns nothing; incorrect positions hide the marker.
 */
void tkui_sdl_list_view_reorder(tkui_sdl_list_view *view, int source, int target);

/**
 * @brief Continues transitions of common visible strings and headers when models are equal in size.
 * @param view New live snapshot, not NULL; no markups and no geometry changes.
 * @param previous The previous snapshot is either NULL; ownership is retained.
 * @return Returns nothing; no allocations, different dimensions are skipped independently.
 */
void tkui_sdl_list_view_copy_motion(tkui_sdl_list_view *view, const tkui_sdl_list_view *previous);

/**
 * @brief Creates an independent snapshot of the internal UTF-8 model.
 * @param model Valid model, not NULL; do not change or delete until returned. Only columns are
 * used in options->source; rows are read only in the visible area.
 * @param options Required theme/style; scale (0.512), width/height 1..32767 px, row_height
 * 0..256 DIP. x/y and opposite edges must be int; scroll_x/y are non-negative, no more than
 * INT_MAX*32767; path/face as in SDL font. With use_top, top is non-negative and replaces
 * scroll_y; both axes are limited by content. reveal_active requires use_top and an existing
 * reveal_index string. Virtual strings have either a common font/header height or row_height;
 * the content of the string does not change the scroll geometry.
 * @param result Required possessive output, NULL on error; empty model returns empty drawing.
 * @return OK or ARGUMENT/MEMORY/FORMAT/font error; the source model is not changed.
 */
tkui_status tkui_sdl_list_view_create(const tkui_list_model *model,
                                      const tkui_sdl_list_view_options *options,
                                      tkui_sdl_list_view **result);

/**
 * @brief Redirects short transitions of visible strings and specified headers of headers.
 * @param view Live snapshot, not NULL.
 * @param hovered The index of the referenced string is either -1.
 * @param pressed The index of the string pressed or -1.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return A non-zero value requires the next frame; HC/disabled/reduced motion are not animated.
 */
int tkui_sdl_list_view_tick(tkui_sdl_list_view *view, int hovered, int pressed, uint32_t now);

/**
 * @brief Draws ready lines and headers with dirty clip saving.
 * @param view Independent snapshot, not NULL.
 * @param surface Framebuffer, not NULL; viewport may be outside its boundaries.
 * @param now Monotonic time for sampling transitions.
 * @return OK or renderer/caption error; no source model read.
 */
tkui_status tkui_sdl_list_view_draw(const tkui_sdl_list_view *view,
                                    tkui_raster_surface *surface,
                                    uint32_t now);

/**
 * @brief Returns the overall geometry of the finished snapshot for input and placement verification.
 * @param view Live snapshot or NULL.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT; no borrowing of resources.
 */
tkui_status tkui_sdl_list_view_metrics(const tkui_sdl_list_view *view, tkui_list_layout *result);
/**
 * @brief Reads the actual top row of the finished snapshot.
 * @param view The finished snapshot is either NULL.
 * @return Top row index with saturation INT_MAX, 0 at NULL; no allocations.
 */
int tkui_sdl_list_view_top(const tkui_sdl_list_view *view);
/**
 * @brief Reads the actual horizontal shift of the finished image.
 * @param view The borrowed snapshot is either NULL.
 * @return Physical pixels with saturation INT_MAX, 0 at NULL; no allocations.
 */
int tkui_sdl_list_view_left(const tkui_sdl_list_view *view);

/**
 * @brief Moves the ready list, re-using the measurements and captions of the common part of the screen.
 * @param view Borrowing published image, not NULL; geometry and model are previous.
 * @param top The top row allowed, pre-limited by the view area.
 * @param left The allowed horizontal offset in physical pixels.
 * @param source The source of the previous model borrowed before returning, or NULL for regular strings.
 * @param before_commit Optional call after preparation of the range before publishing the boundaries.
 * @param context Borrowing before returning the context before_commit, NULL is allowed.
 * @return OK either read, memory or placement error; failure saves both axes and drawing.
 */
tkui_status tkui_sdl_list_view_scroll(tkui_sdl_list_view *view,
                                      int top,
                                      int left,
                                      const tkui_sdl_list_source *source,
                                      tkui_sdl_list_commit_fn before_commit,
                                      void *context);
/**
 * @brief Returns the visible boundaries of the item in physical pixels of the list client.
 * @param view Ready borrowed snapshot or NULL.
 * @param index The string index; for HEADER ignored.
 * @param column Boolean column; for ROW ignored.
 * @param part ROW, CELL or HEADER; other values are not allowed.
 * @param bounds Mandatory output; reset on error or invisible element.
 * @return OK or ARGUMENT; does not allocate memory or change scroll.
 */
tkui_status tkui_sdl_list_view_rect(const tkui_sdl_list_view *view,
                                    int index,
                                    int column,
                                    tkui_list_view_hit_part part,
                                    tkui_pixel_rect *bounds);
#endif
