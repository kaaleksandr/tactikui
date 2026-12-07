/** @file tkui_splitter_layout.c @brief Common Splitter geometry with x86 safe arithmetic. */
#include "tkui_splitter_layout.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Sets the default settings and clears the transitional state of the gesture.
 * @param state A variable state without resources, not NULL.
 * @return Returns nothing; AUTO, horizontal axis and 8 DIP thickness.
 */
void tkui_core_splitter_init(tkui_splitter_state *state)
{
    memset(state, 0, sizeof(*state));
    state->orientation = TKUI_HORIZONTAL;
    state->position = TKUI_AUTO;
    state->thickness = 8;
}

/**
 * @brief Splits the content on the panel without dependence on HWND/SDL and without overflow of works.
 * @param input Borrowing physical parameters, not NULL; permitted limits are specified in the header.
 * @param result Required output, not NULL; does not change on error, does not cross input.
 * @return OK or ARGUMENT; in case of tightness the minimums are reduced proportionally to the remainder of the second panel.
 */
tkui_status tkui_core_splitter_layout(const tkui_splitter_layout_input *input,
                                      tkui_splitter_layout *result)
{
    tkui_splitter_layout layout;
    int width, height, padding_x, padding_y, extent, thickness;
    int first, second, position;
    int64_t total, wide, high;
    if (!input || !result ||
        (input->orientation != TKUI_HORIZONTAL && input->orientation != TKUI_VERTICAL) ||
        input->padding < 0 || input->thickness < 0 || input->position < TKUI_AUTO ||
        input->minimum[0] < 0 || input->minimum[1] < 0 || input->visible_mask > 3)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    wide = (int64_t)input->bounds.right - input->bounds.left;
    high = (int64_t)input->bounds.bottom - input->bounds.top;
    if (wide < 0 || wide > INT_MAX || high < 0 || high > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    width = (int)wide;
    height = (int)high;
    memset(&layout, 0, sizeof(layout));
    layout.vertical = input->orientation == TKUI_VERTICAL;
    layout.content = input->bounds;
    padding_x = input->padding < width / 2 ? input->padding : width / 2;
    padding_y = input->padding < height / 2 ? input->padding : height / 2;
    layout.content.left += padding_x;
    layout.content.right -= padding_x;
    layout.content.top += padding_y;
    layout.content.bottom -= padding_y;
    layout.axis_start = layout.vertical ? layout.content.top : layout.content.left;
    extent = layout.vertical ? layout.content.bottom - layout.content.top
                             : layout.content.right - layout.content.left;
    layout.count = (int)(input->visible_mask & 1) + (int)((input->visible_mask >> 1) & 1);
    if (layout.count < 2)
    {
        layout.available = extent;
        if (input->visible_mask)
        {
            layout.panes[input->visible_mask == 1 ? 0 : 1] = layout.content;
            layout.position = extent;
        }
        *result = layout;
        return TKUI_OK;
    }
    thickness = input->thickness < extent ? input->thickness : extent;
    layout.available = extent - thickness;
    first = input->minimum[0];
    second = input->minimum[1];
    total = (int64_t)first + second;
    if (total > layout.available)
    {
        /* The product of two non-negative ints is placed in int64_t and on Windows x86. */
        first = (int)((int64_t)layout.available * first / total);
        second = layout.available - first;
    }
    layout.minimum = first;
    layout.maximum = layout.available - second;
    position = input->position == TKUI_AUTO ? layout.available / 2 : input->position;
    layout.position = position < layout.minimum   ? layout.minimum
                      : position > layout.maximum ? layout.maximum
                                                  : position;
    layout.panes[0] = layout.panes[1] = layout.handle = layout.content;
    if (layout.vertical)
    {
        layout.panes[0].bottom = layout.content.top + layout.position;
        layout.handle.top = layout.panes[0].bottom;
        layout.handle.bottom = layout.handle.top + thickness;
        layout.panes[1].top = layout.handle.bottom;
    }
    else
    {
        layout.panes[0].right = layout.content.left + layout.position;
        layout.handle.left = layout.panes[0].right;
        layout.handle.right = layout.handle.left + thickness;
        layout.panes[1].left = layout.handle.right;
    }
    *result = layout;
    return TKUI_OK;
}
