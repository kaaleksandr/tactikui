/** @file tkui_tab_layout.h @brief Header widths and geometry of TabView bar without window system. */
#ifndef TACTIK_CORE_TAB_LAYOUT_H
#define TACTIK_CORE_TAB_LAYOUT_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The service objectives of the bar are the same in the native and SDL backend. */
enum
{
    TKUI_CORE_TAB_NONE = -1,
    TKUI_CORE_TAB_ADD = -2,
    TKUI_CORE_TAB_PREVIOUS = -3,
    TKUI_CORE_TAB_NEXT = -4
};

/** @brief Semantic navigation without dependence on the key codes of the window system. */
typedef enum tkui_tab_navigation
{
    TKUI_TAB_NAV_HOME,
    TKUI_TAB_NAV_END,
    TKUI_TAB_NAV_PREVIOUS,
    TKUI_TAB_NAV_NEXT
} tkui_tab_navigation;

/**
 * @brief Reads the local availability of the header, regardless of the page selection.
 * @param context Borrowed backend context, NULL validity set by the adapter.
 * @param index Checked source index 0..count-1.
 * @return 1 for an existing visible enabled tab, otherwise 0; no memory and callbacks.
 */
typedef int (*tkui_tab_available_fn)(const void *context, int index);

/**
 * @brief Looks for the next available tab with the previous failover rule.
 * @param count A non-negative number of tabs.
 * @param start Source index or -1/count to search from the corresponding edge.
 * @param direction -1 for previous tab, 1 for next.
 * @param wrap A non-zero value allows looping.
 * @param available A mandatory local availability callback that does not change the tree.
 * @param context Borrowing data callback before returning, NULL is allowed by the adapter.
 * @return Found index or start on failure; NONE for invalid arguments.
 */
int tkui_core_tab_next_enabled(int count,
                               int start,
                               int direction,
                               int wrap,
                               tkui_tab_available_fn available,
                               const void *context);

/**
 * @brief Selects the target of the keyboard focus of the bar, including the add button.
 * @param state Borrowed state, not NULL; count >= 0, focus — index/NONE/ADD.
 * @param navigation Permitted semantic direction.
 * @param available Mandatory callback of local availability header.
 * @param context Borrowing data callback before returning, NULL is allowed by the adapter.
 * @return Index, ADD or NONE; document selection and status remain unchanged.
 */
int tkui_core_tab_focus_target(const tkui_tab_view_state *state,
                               tkui_tab_navigation navigation,
                               tkui_tab_available_fn available,
                               const void *context);

/**
 * @brief Selects the scroll bar to display the full heading while retaining the position of the visible tab.
 * @param scroll The current non-negative band offset in physical pixels.
 * @param available The non-negative width of the viewport in physical pixels.
 * @param total Non-negative full bandwidth with saturation up to INT_MAX.
 * @param left Non-negative header prefix without scroll, no more than INT64_MAX - width.
 * @param width The non-negative full header width in physical pixels.
 * @return Shift to 0..max(0,total-available); false arguments return the original scroll. The
 *     title wider than the viewport follows the old rule: first the left edge, then the right
 *     edge.
 */
int tkui_core_tab_reveal_scroll(int scroll, int available, int total, int64_t left, int width);

/** @brief Measured backend metrics of a single header in physical pixels. */
typedef struct tkui_tab_header_size
{
    int text_width, icon_width, font_height, padding;
    int visible, closable, has_icon;
} tkui_tab_header_size;

/** @brief Non-negative limits and slots after DPI; maximum >= minimum. */
typedef struct tkui_tab_width_limits
{
    int minimum, equal_maximum, maximum, compact, icon_gap, close;
} tkui_tab_width_limits;

/** @brief The geometry of the bar, its buttons and the inner area of the pages in physical pixels. */
typedef struct tkui_tab_layout
{
    tkui_core_rect strip, viewport, content, add, previous, next;
    int strip_height, total_width, overflow;
} tkui_tab_layout;

/** @brief Full header area and measured physical slots before clipping viewport. */
typedef struct tkui_tab_header_placement
{
    tkui_core_rect bounds;
    int font_height, padding, icon_width;
    int close_size, close_inset, icon_gap, text_gap;
    int show_close, has_icon, compact;
} tkui_tab_header_placement;

/** @brief Full rectangles; empty icon/close/text are not drawn, tab preserves bounds. */
typedef struct tkui_tab_header_layout
{
    tkui_core_rect tab, close, icon, text;
} tkui_tab_header_layout;

/**
 * @brief Places the caption, icon and closure with the actual font height.
 * @param placement Not NULL; bounds are ordered, sides up to INT_MAX, dimensions are
 *     non-negative. compact centers the icon and hides text only when has_icon; viewport does
 *     not trim bounds.
 * @param result Required exit; saved on error, alias placement.bounds allowed.
 * @return OK or ARGUMENT, including if the centered icon is outside the int32_t range; large
 *     vertical padding is reduced to preserve the full string without changing the font.
 */
tkui_status tkui_core_tab_header_layout(const tkui_tab_header_placement *placement,
                                        tkui_tab_header_layout *result);

/**
 * @brief Measures the full bandwidth for the specified available width.
 * @param context Borrowed backend context, NULL validity set by the adapter.
 * @param available The non-negative width of the viewport in physical pixels.
 * @return Sum widths with saturation to INT_MAX; no events, model mutations, and allocations.
 *     Measurement cache refresh is allowed; function is not called more than twice.
 */
typedef int (*tkui_tab_total_width_fn)(void *context, int available);

/**
 * @brief Selects the width of the header according to the general EQUAL/SIZE_TO_CONTENT/COMPACT rules.
 * @param state Borrowed state with count > 0 and allowed width_mode, not NULL.
 * @param size Non-negative backend metrics and item flags, not NULL.
 * @param limits Non-negative physical constraints, not NULL; equal_maximum/maximum is not less
 *     than minimum.
 * @param index Existing source index 0..count-1.
 * @param available A non-negative width to distribute between all count tabs.
 * @return Width in pixels, 0 for hidden tab/invalid arguments; arithmetic is not overflown.
 */
int tkui_core_tab_header_width(const tkui_tab_view_state *state,
                               const tkui_tab_header_size *size,
                               const tkui_tab_width_limits *limits,
                               int index,
                               int available);

/**
 * @brief Specifies whether a close button is available for the specified lane mode.
 * @param mode EQUAL/SIZE_TO_CONTENT/COMPACT, other values are not allowed.
 * @param current Selected index or -1 without selection.
 * @param index Checked baseline index of the item from zero.
 * @param closable A non-zero value allows the item to be closed.
 * @return 1 for visible button; COMPACT hides the button of unselected tabs.
 */
int tkui_core_tab_close_visible(tkui_tab_width_mode mode, int current, int index, int closable);

/**
 * @brief Calculates the lane in two passes, reserving add and overflow arrows.
 * @param bounds Not NULL; ordered physical boundaries, sides no greater than INT_MAX.
 * @param strip_height The non-negative desired width of the strip in pixels.
 * @param button The non-negative desired button width in pixels.
 * @param padding Non-negative page indentation in pixels, already considering the frame/rounding.
 * @param add_visible A non-zero value reserves the add button.
 * @param total Mandatory sum width callback; returns a non-negative size.
 * @param context Borrowed callback context; NULL validity is set by the adapter.
 * @param result Mandatory output; saved on error, alias bounds allowed.
 * @return OK or ARGUMENT; no allocations or window operations.
 */
tkui_status tkui_core_tab_layout(const tkui_core_rect *bounds,
                                 int strip_height,
                                 int button,
                                 int padding,
                                 int add_visible,
                                 tkui_tab_total_width_fn total,
                                 void *context,
                                 tkui_tab_layout *result);
#ifdef __cplusplus
}
#endif
#endif
