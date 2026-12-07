/** @file tkui_toolbar_layout.c @brief General geometry of the command bar overflow. */
#include "tkui_toolbar_layout.h"
#include "tkui_layout.h"

int tkui_core_toolbar_separator(const tkui_core_rect *bounds,
                                int inset,
                                int thickness,
                                tkui_core_rect *result)
{
    tkui_core_rect line;
    int64_t width, height, stroke, padding;
    if (!bounds || !result || inset < 0 || thickness < 0 || bounds->right < bounds->left ||
        bounds->bottom < bounds->top)
    {
        return 0;
    }
    /* The difference of extreme coordinates can be larger than int even with a correct RECT. */
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    stroke = thickness < width ? thickness : width;
    padding = inset < height / 3 ? inset : height / 3;
    line.left = (int)((int64_t)bounds->left + (width - stroke) / 2);
    line.right = (int)((int64_t)line.left + stroke);
    line.top = (int)((int64_t)bounds->top + padding);
    line.bottom = (int)((int64_t)bounds->bottom - padding);
    *result = line;
    return 1;
}

/**
 * @brief Selects the smaller of the two sizes.
 * @param first The first size in physical pixels.
 * @param second The second size in physical pixels.
 * @return The smaller of the given sizes.
 */
static int tkui_tool_bar_min(int first, int second)
{
    return first < second ? first : second;
}

/**
 * @brief Selects the larger of the two sizes.
 * @param first The first size in physical pixels.
 * @param second The second size in physical pixels.
 * @return The greater of the given sizes.
 */
static int tkui_tool_bar_max(int first, int second)
{
    return first > second ? first : second;
}

/**
 * @brief Checks the type of the immediate child involved in the panel overflow.
 * @param child The borrowed state of the child, not NULL.
 * @return 1 for user button, otherwise 0; service nodes are excluded.
 */
static int toolbar_is_item(const tkui_widget_state *child)
{
    return tkui_core_button_is_kind(child->kind) && !child->tool_bar.internal;
}

tkui_status tkui_core_toolbar_measure_width(const tkui_widget_state *widget,
                                            tkui_widget *button,
                                            tkui_toolbar_state_fn state,
                                            tkui_toolbar_measure_fn measure,
                                            void *context,
                                            int gap,
                                            int *width)
{
    tkui_widget *child, *separator = NULL;
    int next_width = 0, count = 0, overflow = 0;
    if (!widget || widget->kind != TKUI_TOOL_BAR || !state || !measure || !width || gap < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (child = widget->first_child; child; child = state(child, context)->next)
    {
        const tkui_widget_state *item = state(child, context);
        int extent;
        tkui_status status;
        if (!item->visible || item->kind == TKUI_MENU_FLYOUT || item->tool_bar.internal)
        {
            continue;
        }
        if (item->tool_bar.separator)
        {
            if (count && !separator)
            {
                separator = child;
            }
            continue;
        }
        if (item->tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_ALWAYS)
        {
            overflow = 1;
            continue;
        }
        if (count)
        {
            next_width = tkui_layout_extent_add(next_width, gap);
        }
        if (separator)
        {
            status = measure(separator, &extent, context);
            if (status != TKUI_OK || extent < 0)
            {
                return status != TKUI_OK ? status : TKUI_ERROR_ARGUMENT;
            }
            next_width = tkui_layout_extent_add(next_width, extent);
            next_width = tkui_layout_extent_add(next_width, gap);
            separator = NULL;
        }
        status = measure(child, &extent, context);
        if (status != TKUI_OK || extent < 0)
        {
            return status != TKUI_OK ? status : TKUI_ERROR_ARGUMENT;
        }
        next_width = tkui_layout_extent_add(next_width, extent);
        ++count;
    }
    if (overflow && button)
    {
        int extent;
        tkui_status status = measure(button, &extent, context);
        if (status != TKUI_OK || extent < 0)
        {
            return status != TKUI_OK ? status : TKUI_ERROR_ARGUMENT;
        }
        if (count)
        {
            next_width = tkui_layout_extent_add(next_width, gap);
        }
        next_width = tkui_layout_extent_add(next_width, extent);
    }
    *width = next_width;
    return TKUI_OK;
}

/**
 * @brief Normalizes the separators and calculates the width of the remaining commands in the panel.
 * @param widget The toolbar with the already assigned tool_bar.hidden commands; not NULL.
 * @param state Mandatory child status adapter without re-entry.
 * @param context Borrowing context state; NULL is resolved by the adapter.
 * @param gap The space between neighbors in physical pixels; non-negative.
 * @return Natural width without padding and service button, in physical pixels.
 */
static int tkui_tool_bar_row_width(tkui_widget_state *widget,
                                   tkui_toolbar_state_fn state,
                                   void *context,
                                   int gap)
{
    tkui_widget_state *child, *separator = NULL;
    int width = 0, count = 0;
    for (child = widget->first_child ? state(widget->first_child, context) : NULL; child;
         child = child->next ? state(child->next, context) : NULL)
    {
        if (child->tool_bar.separator)
        {
            child->tool_bar.hidden = 1;
            if (child->visible && count && !separator)
            {
                separator = child;
            }
        }
        else if (toolbar_is_item(child) && child->visible && !child->tool_bar.hidden)
        {
            if (count)
            {
                width = tkui_layout_extent_add(width, gap);
            }
            if (separator)
            {
                separator->tool_bar.hidden = 0;
                width = tkui_layout_extent_add(width,
                                               tkui_layout_extent_add(separator->desired_w, gap));
            }
            width = tkui_layout_extent_add(width, child->desired_w);
            ++count;
            separator = NULL;
        }
    }
    return width;
}

/**
 * @brief Writes to the limited area of the child without calling the window system.
 * @param child The command or delimiter to place; not NULL.
 * @param x The left coordinate in physical client pixels.
 * @param y The top coordinate in physical client pixels.
 * @param width Area width in physical pixels; non-negative.
 * @param height Area height in physical pixels; non-negative.
 * @return Returns nothing; assigns geometry for general batch application.
 */
static void tkui_tool_bar_place(tkui_widget_state *child, int x, int y, int width, int height)
{
    child->layout_bounds.left = x;
    child->layout_bounds.top = y;
    child->layout_bounds.right = tkui_layout_extent_add(x, width);
    child->layout_bounds.bottom = tkui_layout_extent_add(y, height);
    child->layout_placed = 1;
}

tkui_status tkui_core_toolbar_arrange(tkui_widget_state *widget,
                                      tkui_widget_state *button,
                                      tkui_toolbar_state_fn state,
                                      void *context,
                                      int width,
                                      int height,
                                      int padding,
                                      int gap)
{
    tkui_widget_state *child, *candidate;
    int available, row_width, overflow_width, overflow_gap, cursor, inner_height;
    int count = 0;
    unsigned signature = 2166136261u;
    if (!widget || !button || !state || widget->kind != TKUI_TOOL_BAR || width < 0 || height < 0 ||
        padding < 0 || gap < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* The limit to multiplication/addition leaves room for padding and buttons. */
    width = tkui_tool_bar_min(width, TKUI_LAYOUT_MAX_EXTENT);
    height = tkui_tool_bar_min(height, TKUI_LAYOUT_MAX_EXTENT);
    padding = tkui_tool_bar_min(padding, TKUI_LAYOUT_MAX_EXTENT);
    gap = tkui_tool_bar_min(gap, TKUI_LAYOUT_MAX_EXTENT);
    available = tkui_tool_bar_max(0, width - 2 * padding);
    inner_height = tkui_tool_bar_max(0, height - 2 * padding);
    overflow_width = tkui_tool_bar_min(button->desired_w, available);
    for (child = widget->first_child ? state(widget->first_child, context) : NULL; child;
         child = child->next ? state(child->next, context) : NULL)
    {
        child->layout_placed = 0;
        if (toolbar_is_item(child))
        {
            child->tool_bar.hidden = child->tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
            if (child->visible && child->tool_bar.hidden)
            {
                ++count;
            }
        }
    }
    row_width = tkui_tool_bar_row_width(widget, state, context, gap);
    while (row_width > tkui_tool_bar_max(0, available - (count ? overflow_width + gap : 0)))
    {
        candidate = NULL;
        for (child = widget->first_child ? state(widget->first_child, context) : NULL; child;
             child = child->next ? state(child->next, context) : NULL)
        {
            if (toolbar_is_item(child) && child->visible && !child->tool_bar.hidden &&
                child->tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED)
            {
                candidate = child;
            }
        }
        if (!candidate)
        {
            break;
        }
        candidate->tool_bar.hidden = 1;
        ++count;
        row_width = tkui_tool_bar_row_width(widget, state, context, gap);
    }
    widget->tool_bar.overflow_count = count;
    button->tool_bar.hidden = count == 0;
    overflow_gap = count && row_width ? gap : 0;
    cursor = padding;
    for (child = widget->first_child ? state(widget->first_child, context) : NULL; child;
         child = child->next ? state(child->next, context) : NULL)
    {
        int child_width, child_height, right;
        if (!child->visible || child->tool_bar.hidden || child->tool_bar.internal ||
            child->kind == TKUI_MENU_FLYOUT)
        {
            continue;
        }
        right =
            padding + tkui_tool_bar_max(0, available - (count ? overflow_width + overflow_gap : 0));
        child_width = tkui_tool_bar_min(child->desired_w, tkui_tool_bar_max(0, right - cursor));
        child_height = child->tool_bar.separator
                           ? inner_height
                           : tkui_tool_bar_min(child->desired_h, inner_height);
        if (child_width > 0 && child_height > 0)
        {
            tkui_tool_bar_place(child,
                                cursor,
                                padding + (inner_height - child_height) / 2,
                                child_width,
                                child_height);
        }
        cursor = tkui_layout_extent_add(cursor, tkui_layout_extent_add(child->desired_w, gap));
    }
    if (count && overflow_width && inner_height)
    {
        int button_height = tkui_tool_bar_min(button->desired_h, inner_height);
        tkui_tool_bar_place(button,
                            padding + available - overflow_width,
                            padding + (inner_height - button_height) / 2,
                            overflow_width,
                            button_height);
    }
    /* The backend closes the previous menu after comparing signatures, without calculating geometry. */
    signature = (signature ^ (unsigned)width) * 16777619u;
    signature = (signature ^ (unsigned)height) * 16777619u;
    for (child = widget->first_child ? state(widget->first_child, context) : NULL; child;
         child = child->next ? state(child->next, context) : NULL)
    {
        if (child->kind != TKUI_MENU_FLYOUT)
        {
            signature = (signature ^ (unsigned)child->id) * 16777619u;
            signature = (signature ^ (unsigned)child->visible) * 16777619u;
            signature = (signature ^ (unsigned)child->tool_bar.hidden) * 16777619u;
            signature = (signature ^ (unsigned)child->layout_bounds.left) * 16777619u;
            signature = (signature ^ (unsigned)child->layout_bounds.top) * 16777619u;
            signature = (signature ^ (unsigned)child->layout_bounds.right) * 16777619u;
            signature = (signature ^ (unsigned)child->layout_bounds.bottom) * 16777619u;
        }
    }
    widget->tool_bar.layout_signature = signature;
    return TKUI_OK;
}
