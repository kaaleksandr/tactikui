/** @file tkui_calendar_layout.h @brief Physical geometry of Calendar without window resources. */
#ifndef TACTIK_CORE_CALENDAR_LAYOUT_H
#define TACTIK_CORE_CALENDAR_LAYOUT_H
#include "tkui_layout.h"
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Borrowed physical metrics; the backend pre-measures the font and applies DPI. */
typedef struct tkui_calendar_layout_input
{
    tkui_core_rect bounds; /**< Ordered coordinates int; negative start is allowed. */
    tkui_calendar_view view;
    int font_height;    /**< The full height of the 1..TKUI_LAYOUT_MAX_EXTENT row. */
    int control_height; /**< The subject line height is 0..TKUI_LAYOUT_MAX_EXTENT. */
    int text_padding;   /**< The base line indentation is 0..TKUI_LAYOUT_MAX_EXTENT. */
    int padding, edge;  /**< Non-negative desired indentation and frame thickness; allow INT_MAX. */
    int today_visible;  /**< A non-zero value reserves the bottom row. */
} tkui_calendar_layout_input;

/** @brief Derivative geometry without ownership; logical date and first day are stored separately. */
typedef struct tkui_calendar_layout
{
    tkui_core_rect bounds, header, title, previous, next, weekdays, grid, picker, today;
    int font_height;
} tkui_calendar_layout;

/**
 * @brief Distributes Calendar areas, reducing padding to preserve full text height.
 * @param input Borrowing valid physical metrics, not NULL; then not retained.
 * @param result Required output; saved on error, all areas remain within bounds.
 * @return One on success, including empty component; zero on NULL/invalid metrics/view.
 *     Fractional sizes are rounded to positive Win32 MulDiv; no memory is allocated.
 */
int tkui_core_calendar_layout(const tkui_calendar_layout_input *input,
                              tkui_calendar_layout *result);

/**
 * @brief Breaks the area into calendar cells with common borders without gaps.
 * @param bounds Borrowing ordered physical domain, not NULL.
 * @param picker Zero selects a 7x6 day grid, non-zero a 3x4 month/year grid.
 * @param index Cell 0..41 for days or 0..11 for picker.
 * @param result Required output; allows matching with bounds, saved on error.
 * @return One on success, including empty cell; zero on NULL/invalid range/index.
 */
int tkui_core_calendar_cell_rect(const tkui_core_rect *bounds,
                                 int picker,
                                 int index,
                                 tkui_core_rect *result);
#ifdef __cplusplus
}
#endif
#endif
