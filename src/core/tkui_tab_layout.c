/** @file tkui_tab_layout.c @brief General tab size calculation without fonts and Win32/SDL. */
#include "tkui_tab_layout.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Calculates a limited header scroll without overflowing the long prefix.
 * @param scroll The current non-negative offset in pixels.
 * @param available The non-negative width of the viewport in pixels.
 * @param total Non-negative full width with saturation up to INT_MAX.
 * @param left Non-negative prefix coordinate not greater than INT64_MAX - width.
 * @param width The non-negative width of the header in pixels.
 * @return Limited offset; false arguments retain the original value.
 */
int tkui_core_tab_reveal_scroll(int scroll, int available, int total, int64_t left, int width)
{
    int maximum;
    int64_t next = scroll;
    if (scroll < 0 || available < 0 || total < 0 || left < 0 || width < 0 ||
        left > INT64_MAX - width)
    {
        return scroll;
    }
    maximum = total > available ? total - available : 0;
    if (left < scroll)
    {
        next = left;
    }
    else if (left + width > (int64_t)scroll + available)
    {
        next = left + width - available;
    }
    return next < 0 ? 0 : next > maximum ? maximum : (int)next;
}

/**
 * @brief Looks for an accessible header without events, model changes, and index overflows.
 * @param count A non-negative number of tabs.
 * @param start Source index or -1/count for search from edge.
 * @param direction -1 or 1.
 * @param wrap A non-zero value allows looping.
 * @param available Mandatory local availability callback.
 * @param context Borrowing callback data, NULL allowed to the adapter.
 * @return Found index or base position; NONE for invalid arguments.
 */
int tkui_core_tab_next_enabled(int count,
                               int start,
                               int direction,
                               int wrap,
                               tkui_tab_available_fn available,
                               const void *context)
{
    int attempt;
    int64_t index = start;
    if (count < 0 || start < -1 || start > count || (direction != -1 && direction != 1) ||
        !available)
    {
        return TKUI_CORE_TAB_NONE;
    }
    for (attempt = 0; attempt < count; ++attempt)
    {
        index += direction;
        if (index < 0 || index >= count)
        {
            if (!wrap)
            {
                return start;
            }
            index = index < 0 ? count - 1 : 0;
        }
        if (available(context, (int)index))
        {
            return (int)index;
        }
    }
    return start;
}

/**
 * @brief Calculates the Home/End/Left/Right target according to the general tab bar rules.
 * @param state An invariant state with count >= 0 and a permissible focus, not NULL.
 * @param navigation Semantic direction HOME/END/PREVIOUS/NEXT.
 * @param available Mandatory callback of header availability without changing the tree.
 * @param context Borrowing callback data, NULL allowed to the adapter.
 * @return Index, ADD or NONE; the selection and focus remain unchanged.
 */
int tkui_core_tab_focus_target(const tkui_tab_view_state *state,
                               tkui_tab_navigation navigation,
                               tkui_tab_available_fn available,
                               const void *context)
{
    int current, target;
    if (!state || state->count < 0 || !available || state->focus < TKUI_CORE_TAB_ADD ||
        (state->focus >= 0 && state->focus >= state->count) || navigation < TKUI_TAB_NAV_HOME ||
        navigation > TKUI_TAB_NAV_NEXT)
    {
        return TKUI_CORE_TAB_NONE;
    }
    current = state->focus;
    if (navigation == TKUI_TAB_NAV_HOME)
    {
        target = tkui_core_tab_next_enabled(state->count, -1, 1, 0, available, context);
        return target < 0 && state->add_visible ? TKUI_CORE_TAB_ADD : target;
    }
    if (navigation == TKUI_TAB_NAV_END)
    {
        target = tkui_core_tab_next_enabled(state->count, state->count, -1, 0, available, context);
        return state->add_visible ? TKUI_CORE_TAB_ADD
                                  : (target < state->count ? target : TKUI_CORE_TAB_NONE);
    }
    if (navigation == TKUI_TAB_NAV_PREVIOUS)
    {
        target = tkui_core_tab_next_enabled(state->count,
                                            current == TKUI_CORE_TAB_ADD ? state->count : current,
                                            -1,
                                            0,
                                            available,
                                            context);
        return target < state->count ? target : current;
    }
    if (current == TKUI_CORE_TAB_ADD)
    {
        return current;
    }
    target = tkui_core_tab_next_enabled(state->count, current, 1, 0, available, context);
    return target == current && state->add_visible ? TKUI_CORE_TAB_ADD : target;
}

/**
 * @brief Selects the smaller integer size.
 * @param left First size.
 * @param right Second size.
 * @return Reduces the value without changing the arguments.
 */
static int tab_min(int left, int right)
{
    return left < right ? left : right;
}

/**
 * @brief Limits the expanded size to a specified integer range.
 * @param value A non-negative size in physical pixels.
 * @param minimum Non-negative lower limit.
 * @param maximum The upper limit is not less than the minimum.
 * @return Limited size without overflow when narrowing.
 */
static int tab_clamp(int64_t value, int minimum, int maximum)
{
    return value < minimum ? minimum : value > maximum ? maximum : (int)value;
}

int tkui_core_tab_close_visible(tkui_tab_width_mode mode, int current, int index, int closable)
{
    return mode >= TKUI_TAB_WIDTH_EQUAL && mode <= TKUI_TAB_WIDTH_COMPACT && index >= 0 &&
           closable && (mode != TKUI_TAB_WIDTH_COMPACT || index == current);
}

/**
 * @brief Converts extended coordinates to common rect without overflow.
 * @param rect Required exit; saved if error.
 * @param left Left edge in physical pixels.
 * @param top The upper edge in physical pixels.
 * @param right Right edge in physical pixels; empty area allowed.
 * @param bottom The bottom edge in physical pixels; empty area is allowed.
 * @return 1 for the given coordinates, otherwise 0.
 */
static int tab_rect(tkui_core_rect *rect, int64_t left, int64_t top, int64_t right, int64_t bottom)
{
    if (left < INT_MIN || left > INT_MAX || top < INT_MIN || top > INT_MAX || right < INT_MIN ||
        right > INT_MAX || bottom < INT_MIN || bottom > INT_MAX)
    {
        return 0;
    }
    rect->left = (int)left;
    rect->top = (int)top;
    rect->right = (int)right;
    rect->bottom = (int)bottom;
    return 1;
}

tkui_status tkui_core_tab_header_layout(const tkui_tab_header_placement *placement,
                                        tkui_tab_header_layout *result)
{
    tkui_tab_header_layout next;
    const tkui_core_rect *bounds;
    int width, height, padding, vertical;
    int64_t text_left, text_right;
    if (!placement || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    bounds = &placement->bounds;
    if (bounds->right < bounds->left || bounds->bottom < bounds->top ||
        (int64_t)bounds->right - bounds->left > INT_MAX ||
        (int64_t)bounds->bottom - bounds->top > INT_MAX || placement->font_height < 0 ||
        placement->padding < 0 || placement->icon_width < 0 || placement->close_size < 0 ||
        placement->close_inset < 0 || placement->icon_gap < 0 || placement->text_gap < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    memset(&next, 0, sizeof(next));
    next.tab = *bounds;
    width = bounds->right - bounds->left;
    height = bounds->bottom - bounds->top;
    padding = tab_min(placement->padding, width / 2);
    vertical = tab_min(padding,
                       height > placement->font_height ? (height - placement->font_height) / 2 : 0);
    next.text = *bounds;
    next.text.left += padding;
    next.text.right -= padding;
    next.text.top += vertical;
    next.text.bottom -= vertical;
    text_left = next.text.left;
    text_right = next.text.right;
    if (placement->show_close)
    {
        int size = tab_min(placement->close_size, width);
        int close_height = tab_min(size, height);
        int64_t left = (int64_t)bounds->right - size - tab_min(placement->close_inset, padding);
        int64_t top = (int64_t)bounds->top + (height - close_height) / 2;
        if (!tab_rect(&next.close, left, top, left + size, top + close_height))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if (left - placement->text_gap < text_right)
        {
            text_right = left - placement->text_gap;
        }
    }
    if (placement->has_icon)
    {
        int64_t icon_left = text_left;
        int64_t icon_right = text_left + placement->icon_width;
        if (icon_right > text_right)
        {
            icon_right = text_right;
        }
        text_left = icon_right + placement->icon_gap;
        if (text_left > text_right)
        {
            text_left = text_right;
        }
        if (placement->compact)
        {
            /* The full icon is centered; the outer cut-out area retains its proportions. */
            icon_left = (int64_t)bounds->left + (width - placement->icon_width) / 2;
            icon_right = icon_left + placement->icon_width;
            memset(&next.text, 0, sizeof(next.text));
            text_left = text_right = 0;
        }
        if (!tab_rect(&next.icon,
                      icon_left,
                      bounds->top + vertical,
                      icon_right,
                      bounds->bottom - vertical))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    if (text_right < text_left)
    {
        text_right = text_left;
    }
    if (!tab_rect(&next.text, text_left, next.text.top, text_right, next.text.bottom))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = next;
    return TKUI_OK;
}

int tkui_core_tab_header_width(const tkui_tab_view_state *state,
                               const tkui_tab_header_size *size,
                               const tkui_tab_width_limits *limits,
                               int index,
                               int available)
{
    int64_t width;
    if (!state || !size || !limits || state->count <= 0 || index < 0 || index >= state->count ||
        state->width_mode < TKUI_TAB_WIDTH_EQUAL || state->width_mode > TKUI_TAB_WIDTH_COMPACT ||
        available < 0 || size->text_width < 0 || size->icon_width < 0 || size->font_height < 0 ||
        size->padding < 0 || limits->minimum < 0 || limits->equal_maximum < limits->minimum ||
        limits->maximum < limits->minimum || limits->compact < 0 || limits->icon_gap < 0 ||
        limits->close < 0 || !size->visible)
    {
        return 0;
    }
    if (state->width_mode == TKUI_TAB_WIDTH_EQUAL)
    {
        return tab_clamp(available / state->count, limits->minimum, limits->equal_maximum);
    }
    if (state->width_mode == TKUI_TAB_WIDTH_COMPACT && index != state->current)
    {
        return tab_clamp(
            (int64_t)size->font_height + (int64_t)size->padding * 2, limits->compact, INT_MAX);
    }
    width = (int64_t)size->text_width + (int64_t)size->padding * 2;
    if (size->has_icon)
    {
        width += (int64_t)size->icon_width + limits->icon_gap;
    }
    if (tkui_core_tab_close_visible(state->width_mode, state->current, index, size->closable))
    {
        width += limits->close;
    }
    return tab_clamp(width, limits->minimum, limits->maximum);
}

tkui_status tkui_core_tab_layout(const tkui_core_rect *bounds,
                                 int strip_height,
                                 int button,
                                 int padding,
                                 int add_visible,
                                 tkui_tab_total_width_fn total,
                                 void *context,
                                 tkui_tab_layout *result)
{
    tkui_tab_layout next;
    int width, height, available;
    if (!bounds || !result || !total || strip_height < 0 || button < 0 || padding < 0 ||
        bounds->right < bounds->left || bounds->bottom < bounds->top ||
        (int64_t)bounds->right - bounds->left > INT_MAX ||
        (int64_t)bounds->bottom - bounds->top > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    memset(&next, 0, sizeof(next));
    width = bounds->right - bounds->left;
    height = bounds->bottom - bounds->top;
    button = tab_min(button, width);
    next.strip_height = tab_min(strip_height, height);
    next.strip = *bounds;
    next.strip.bottom = bounds->top + next.strip_height;
    next.viewport = next.strip;
    if (add_visible)
    {
        next.add = next.strip;
        next.add.left = next.add.right - button;
        next.viewport.right = next.add.left;
    }
    available = next.viewport.right - next.viewport.left;
    next.total_width = total(context, available);
    if (next.total_width < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next.overflow = next.total_width > available;
    if (next.overflow)
    {
        int arrow = tab_min(button, available / 2);
        next.previous = next.next = next.viewport;
        next.previous.right = next.previous.left + arrow;
        next.next.left = next.next.right - arrow;
        next.viewport.left += arrow;
        next.viewport.right -= arrow;
        /* EQUAL re-divides the already reduced width; the other modes preserve the measurements. */
        available = next.viewport.right - next.viewport.left;
        next.total_width = total(context, available);
        if (next.total_width < 0)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    next.content = *bounds;
    next.content.top = next.strip.bottom;
    padding = tab_min(padding, width / 2);
    padding = tab_min(padding, (next.content.bottom - next.content.top) / 2);
    next.content.left += padding;
    next.content.top += padding;
    next.content.right -= padding;
    next.content.bottom -= padding;
    *result = next;
    return TKUI_OK;
}
