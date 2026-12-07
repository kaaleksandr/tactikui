/** @file tkui_list_layout.h @brief The overall geometry of ListView/ListBox rows in physical pixels. */
#ifndef TACTIK_CORE_LIST_LAYOUT_H
#define TACTIK_CORE_LIST_LAYOUT_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Reads the logical index and physical width at the specified visual position.
 * @param context Borrowed backend context, NULL validity set by the adapter.
 * @param position Checked position 0..count-1.
 * @param logical Required output of the logical index 0..count-1.
 * @param width Required output of positive width in pixels after DPI.
 * @return 1 for success, 0 for failure; no allocations, events, or model changes.
 */
typedef int (*tkui_list_column_geometry_fn)(const void *context,
                                            int position,
                                            int *logical,
                                            int *width);

/** @brief Unable to access tested column repositioning; callback is effective until return. */
typedef struct tkui_list_columns_geometry
{
    int count;
    tkui_list_column_geometry_fn read;
    const void *context;
} tkui_list_columns_geometry;

/** @brief Geometry without font and window; body excludes the 1 px frame and the visible part of the header. */
typedef struct tkui_list_layout
{
    tkui_core_rect body;
    int row_height, header_height, total_width;
} tkui_list_layout;

/** @brief A command to navigate through the ordered visible rows of a list or tree. */
typedef enum tkui_row_navigation
{
    TKUI_ROW_UP,
    TKUI_ROW_DOWN,
    TKUI_ROW_HOME,
    TKUI_ROW_END,
    TKUI_ROW_PAGE_UP,
    TKUI_ROW_PAGE_DOWN
} tkui_row_navigation;

/**
 * @brief Selects the keyboard transition index without changing the selection, focus, and events.
 * @param count A non-negative number of visible strings, including INT_MAX.
 * @param current Current index 0..count-1 or -1 without current string.
 * @param page A positive number of rows per page, including INT_MAX.
 * @param command UP/DOWN/HOME/END/PAGE_UP/PAGE_DOWN; other values are not allowed.
 * @return New index 0..count-1; -1 if empty model/invalid arguments. Without current line
 * UP/END selects the last, other commands select the first. Move is limited to edges without
 * rotation and overflow; system keys are translated by backend.
 */
int tkui_core_row_navigate(int count, int current, int page, tkui_row_navigation command);

/**
 * @brief Calculates the height of the lines/header and the data area after measuring the backend font.
 * @param client The ordered client area in pixels, not NULL.
 * @param font_height The non-negative total height of the selected font after DPI.
 * @param padding A non-negative vertical offset in pixels on each side.
 * @param minimum Non-negative minimum control height after DPI.
 * @param row_height The apparent height of the row in pixels; 0 selects automatic.
 * @param details A non-zero value includes the header if columns are present.
 * @param columns_width Non-negative total column width with saturation up to INT_MAX.
 * @param result Required output; saved on error, alias client/result.body allowed.
 * @return OK or ARGUMENT; height not less than 1, arithmetic saturates without overflow.
 */
tkui_status tkui_core_list_layout(const tkui_core_rect *client,
                                  int font_height,
                                  int padding,
                                  int minimum,
                                  int row_height,
                                  int details,
                                  int columns_width,
                                  tkui_list_layout *result);
/**
 * @brief Finds a string in body by the current visual offset, including a partially visible string.
 * @param body The ordered area of data in pixels, not NULL.
 * @param row_height Positive row height in pixels.
 * @param count A non-negative number of rows.
 * @param scroll_y The current visual offset in pixels; negative results in an empty area above.
 * @param x The X coordinate of the pointer in pixels.
 * @param y The Y coordinate of the pointer in pixels.
 * @return Index 0..count-1 or -1 out of line/error; right and bottom edges are excluded.
 */
int tkui_core_list_row_at(
    const tkui_core_rect *body, int row_height, int count, int64_t scroll_y, int x, int y);
/**
 * @brief Finds the boundaries of a logical column in the content coordinates.
 * @param columns A valid switching adapter, not NULL.
 * @param column The logical index is 0..count-1.
 * @param left Mandatory output of offset in pixels, saved in case of error.
 * @param width Required output width in pixels, saved on error.
 * @return 1 on success, 0 on failure; accumulation in int64_t is safe for count and width up to INT_MAX.
 */
int tkui_core_list_column_bounds(const tkui_list_columns_geometry *columns,
                                 int column,
                                 int64_t *left,
                                 int *width);

/**
 * @brief Finds the logical column under the content coordinate.
 * @param columns A valid switching adapter, not NULL.
 * @param x Coordinate with horizontal scrolling already applied, in pixels.
 * @return Boolean index either -1 out of columns/on error; right margin excluded.
 */
int tkui_core_list_column_at(const tkui_list_columns_geometry *columns, int64_t x);

/**
 * @brief Trims the extended coordinates to narrow them to the physical rectangle.
 * @param left The left border of the content in pixels.
 * @param top The upper limit of the content in pixels.
 * @param right The right exclusion border in pixels.
 * @param bottom The lower exclusion limit in pixels.
 * @param clip The ordered physical domain or NULL.
 * @param result Required output; alias clip allowed.
 * @return 1 for non-empty intersection, 0 otherwise; empty/error result is reset.
 */
int tkui_core_list_clip(int64_t left,
                        int64_t top,
                        int64_t right,
                        int64_t bottom,
                        const tkui_core_rect *clip,
                        tkui_core_rect *result);

#ifdef __cplusplus
}
#endif
#endif
