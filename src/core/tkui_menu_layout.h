/** @file tkui_menu_layout.h @brief Common physical metrics popup, scroll and MenuBar. */
#ifndef TACTIK_CORE_MENU_LAYOUT_H
#define TACTIK_CORE_MENU_LAYOUT_H
#include "tkui_menu_model.h"
#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Checked backend measurements/theme after DPI conversion, all dimensions in pixels. */
typedef struct tkui_menu_metrics_input
{
    int font_height, padding, inset, separator_height;
    int icon_gap, shortcut_gap, arrow_width, minimum_width;
} tkui_menu_metrics_input;

/** @brief The only layer geometry repository suitable for native and SDL renderer. */
typedef struct tkui_menu_metrics
{
    int row_height, separator_height, inset, padding;
    int icon_width, shortcut_width, arrow_width, width, height, content_height;
    /* Temporary maximums/settings are needed until finish; repeated finish is rejected. */
    int text_width, icon_gap, shortcut_gap, minimum_width, finished;
} tkui_menu_metrics;

/** @brief Arranged caption, icon, combination and arrow areas within a full line. */
typedef struct tkui_menu_columns
{
    tkui_core_rect text, icon, shortcut, arrow;
} tkui_menu_columns;

/** @brief Horizontal prefix MenuBar; dimensions are physical, total width is saturated. */
typedef struct tkui_menu_bar_metrics
{
    int width, height, padding, extra_width;
} tkui_menu_bar_metrics;

/**
 * @brief Starts measuring the MenuBar by full font metrics and horizontal indentation.
 * @param font_height The non-negative total height of the font in physical pixels.
 * @param padding The non-negative internal indentation of each side in physical pixels.
 * @param extra_width A non-negative addition of the width of one header in physical pixels.
 * @param metrics Required atomic output without resources; initial width is zero.
 * @return 1 on success, 0 on negative sizes/NULL; height saturates to 1..INT_MAX.
 */
int tkui_core_menu_bar_metrics_begin(int font_height,
                                     int padding,
                                     int extra_width,
                                     tkui_menu_bar_metrics *metrics);

/**
 * @brief Adds the root MenuBar header and keeps the semi-open horizontal prefix.
 * @param metrics Borrowing the valid modifiable snapshot after begin; not NULL.
 * @param text_width The non-negative measured width of the UTF-8/UTF-16 caption in pixels.
 * @param left Required atomic output of the header start; does not intersect with metrics/right.
 * @param right Required atomic output of the end of the header; does not intersect with metrics/left.
 * @return 1 on success; 0 no change on false arguments; width saturates to INT_MAX.
 */
int tkui_core_menu_bar_metrics_add(tkui_menu_bar_metrics *metrics,
                                   int text_width,
                                   int *left,
                                   int *right);

/**
 * @brief Projects the horizontal header prefix to the full height of the actual MenuBar.
 * @param bounds Borrowing bounds of component width/height 0..INT_MAX; not NULL.
 * @param left Non-negative header start relative to bounds.left in physical pixels.
 * @param right Ends at least left; allows exit beyond the viewport that cuts renderer/input.
 * @param result Requires atomic output; allows intersection with bounds.
 * @return 1 for success, including empty header; 0 for incorrect input/overflow of INT32 coordinates.
 */
int tkui_core_menu_bar_project_item(const tkui_core_rect *bounds,
                                    int left,
                                    int right,
                                    tkui_core_rect *result);

/**
 * @brief Projects an unchangeable snapshot of the string without referring to the model being changed.
 * @param metrics Borrowing completed metrics; not NULL.
 * @param kind Allowable string type, SEPARATOR selects a separate height.
 * @param row_top Non-negative offset of the line from the beginning of the contents.
 * @param top Non-negative scroll in pixels.
 * @param bounds Required full-string atomic output, including the area beyond the viewport.
 * @return 1 for success, 0 for invalid arguments/INT32 overflow.
 */
int tkui_core_menu_project_row(const tkui_menu_metrics *metrics,
                               tkui_menu_item_kind kind,
                               int row_top,
                               int top,
                               tkui_core_rect *bounds);

/**
 * @brief Places columns with a narrow line limit without negative widths.
 * @param metrics Borrowing completed metrics; not NULL.
 * @param row Borrowed full ordered string, sizes up to INT_MAX; not NULL.
 * @param columns Atomic output required; may contain empty columns.
 * @return 1 for success, 0 for incorrect input; height and vertical position are preserved.
 */
int tkui_core_menu_columns_rect(const tkui_menu_metrics *metrics,
                                const tkui_core_rect *row,
                                tkui_menu_columns *columns);

/**
 * @brief Prepares level metrics without memory allocation and drawing.
 * @param input Required non-negative size in pixels; row/separator gets at least 1.
 * @param metrics Requires exit without resources; error preserves it.
 * @return 1 for success, 0 for NULL/negative size/INT_MAX overflow.
 */
int tkui_core_menu_metrics_begin(const tkui_menu_metrics_input *input, tkui_menu_metrics *metrics);

/**
 * @brief Considers the row and column maximums without referring to its text or window.
 * @param metrics Required metrics after begin, until finish; error preserves them.
 * @param kind COMMAND/SEPARATOR/SUBMENU/CHECK/RADIO; the separator does not expand columns.
 * @param text_width The non-negative measured width of the caption in pixels.
 * @param shortcut_width The non-negative measured width of the combination caption in pixels.
 * @param icon_width The non-negative measured width of the icon text without gap, in pixels.
 * @param row_top Required separate output of line offset from the beginning of the contents; atomar.
 * @return 1 for success, 0 for incorrect entry/finished/overflow; no allocations.
 */
int tkui_core_menu_metrics_add(tkui_menu_metrics *metrics,
                               tkui_menu_item_kind kind,
                               int text_width,
                               int shortcut_width,
                               int icon_width,
                               int *row_top);

/**
 * @brief Completes popup sizes and adds gap only to non-empty column of combinations.
 * @param metrics Required metrics after begin/add; error saves record.
 * @return 1 on success, 0 on overflow/re-finish/NULL; dimensions remain physical.
 */
int tkui_core_menu_metrics_finish(tkui_menu_metrics *metrics);

/**
 * @brief Calculates a scroll-sensitive string without trimming it to its full viewport height.
 * @param model Borrowed valid model; not NULL, popup_top of each item is prepared.
 * @param metrics Borrowed completed metrics; not NULL, width can be limited by WM.
 * @param parent The SUBMENU level ID or -1 for the root.
 * @param item The live item ID of this level.
 * @param top Non-negative scroll offset of the content in pixels.
 * @param bounds Required exit; can go beyond the viewport, saved on error.
 * @return 1 for success, 0 for incorrect input/ID/coordinate overflow.
 */
int tkui_core_menu_row_rect(const tkui_menu_model *model,
                            const tkui_menu_metrics *metrics,
                            int parent,
                            int item,
                            int top,
                            tkui_core_rect *bounds);

/**
 * @brief Selects the minimum scroll for the selected row, keeping the previous one when it is visible.
 * @param model Borrowed valid model with prepared popup_top; not NULL.
 * @param metrics Borrowed completed metrics from actual height viewport; not NULL.
 * @param parent The SUBMENU level ID or -1 for the root.
 * @param item The ID of the selected live level item.
 * @param top The non-negative current scroll in pixels.
 * @param result Required scroll output 0..content_height-viewport; error saves it.
 * @return 1 for success, 0 for incorrect input/zero viewport/overflow.
 */
int tkui_core_menu_ensure_visible(const tkui_menu_model *model,
                                  const tkui_menu_metrics *metrics,
                                  int parent,
                                  int item,
                                  int top,
                                  int *result);

/**
 * @brief Selects the minimum scroll of an immutable string without reading the model items.
 * @param metrics Borrowing completed metrics with actual viewport; not NULL.
 * @param kind The valid type of the selected string.
 * @param row_top Non-negative stored line offset in the contents.
 * @param top Non-negative current scroll in physical pixels.
 * @param result Mandatory atomic scroll output within the contents.
 * @return 1 for success, 0 for incorrect input/zero viewport/coordinate overflow.
 */
int tkui_core_menu_reveal_row(
    const tkui_menu_metrics *metrics, tkui_menu_item_kind kind, int row_top, int top, int *result);

#ifdef __cplusplus
}
#endif
#endif
