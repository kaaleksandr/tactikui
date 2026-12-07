/** @file tkui_calendar_layout.c @brief General layout of Calendar and day/month/year grids. */
#include "tkui_calendar_layout.h"
#include <stdint.h>

/**
 * @brief Rounds non-negative relationships to the nearest integer as Win32 MulDiv.
 * @param first The first non-negative multiplier; the product of second is placed in int64_t.
 * @param second The second non-negative multiplier with the same constraint.
 * @param denominator Positive divisor; adding its half to the product is safe.
 * @return Rounded ratio; half rounded up, no division by zero.
 */
static int64_t calendar_ratio(int64_t first, int64_t second, int64_t denominator)
{
    return (first * second + denominator / 2) / denominator;
}

int tkui_core_calendar_layout(const tkui_calendar_layout_input *input, tkui_calendar_layout *result)
{
    tkui_calendar_layout layout;
    int64_t width, height, padding, edge, row, weekdays, total, minimum;
    int64_t header_height, weekday_height, footer_height, allowed, navigation;
    int text_rows, text_columns, today;
    if (!input || !result || input->bounds.right < input->bounds.left ||
        input->bounds.bottom < input->bounds.top || input->view < TKUI_CALENDAR_DAYS ||
        input->view > TKUI_CALENDAR_YEARS || input->font_height < 1 ||
        input->font_height > TKUI_LAYOUT_MAX_EXTENT || input->control_height < 0 ||
        input->control_height > TKUI_LAYOUT_MAX_EXTENT || input->text_padding < 0 ||
        input->text_padding > TKUI_LAYOUT_MAX_EXTENT || input->padding < 0 || input->edge < 0)
    {
        return 0;
    }
    width = (int64_t)input->bounds.right - input->bounds.left;
    height = (int64_t)input->bounds.bottom - input->bounds.top;
    today = input->today_visible != 0;
    text_rows = input->view == TKUI_CALENDAR_DAYS ? 8 : 5;
    text_columns = input->view == TKUI_CALENDAR_DAYS ? 7 : 3;
    padding = input->padding;
    edge = input->edge;
    if (edge * 2 > width || edge * 2 > height)
    {
        edge = 0;
    }
    /* Full string is more important than decorative padding; font and source bounds are not reduced. */
    allowed = (height - 2 * edge - (int64_t)(text_rows + today) * input->font_height) / 2;
    if (padding > allowed)
    {
        padding = allowed;
    }
    allowed = (width - 2 * edge - (int64_t)text_columns * input->font_height) / 2;
    if (padding > allowed)
    {
        padding = allowed;
    }
    if (padding < 0)
    {
        padding = 0;
    }
    layout.bounds = input->bounds;
    layout.font_height = input->font_height;
    layout.grid.left = (int)((int64_t)input->bounds.left + padding + edge);
    layout.grid.right = (int)((int64_t)input->bounds.right - padding - edge);
    layout.grid.top = (int)((int64_t)input->bounds.top + padding + edge);
    layout.grid.bottom = (int)((int64_t)input->bounds.bottom - padding - edge);
    height = (int64_t)layout.grid.bottom - layout.grid.top;
    row = (int64_t)input->font_height + 2 * (int64_t)input->text_padding;
    if (row < input->control_height)
    {
        row = input->control_height;
    }
    weekdays = (int64_t)input->font_height + input->text_padding;
    total = (7 + today) * row + weekdays;
    minimum = (int64_t)(text_rows + today) * input->font_height;
    if (height >= total)
    {
        header_height = row;
        weekday_height = weekdays;
    }
    else if (height >= minimum)
    {
        int64_t extra = height - minimum;
        int64_t extra_total = total - minimum;
        /* For extra_total=0 height>=total is already processed; the denominator is positive here. */
        header_height =
            input->font_height + calendar_ratio(extra, row - input->font_height, extra_total);
        weekday_height =
            input->font_height + calendar_ratio(extra, weekdays - input->font_height, extra_total);
    }
    else
    {
        header_height = height / (text_rows + today);
        weekday_height = header_height;
    }
    footer_height = today ? header_height : 0;
    layout.header = layout.grid;
    layout.header.bottom = (int)((int64_t)layout.header.top + header_height);
    layout.previous = layout.header;
    layout.next = layout.header;
    width = (int64_t)layout.header.right - layout.header.left;
    navigation = header_height > width / 3 ? width / 3 : header_height;
    layout.previous.right = (int)((int64_t)layout.previous.left + navigation);
    layout.next.left = (int)((int64_t)layout.next.right - navigation);
    layout.title = layout.header;
    layout.title.left = layout.previous.right;
    layout.title.right = layout.next.left;
    layout.weekdays = layout.grid;
    layout.weekdays.top = layout.header.bottom;
    layout.weekdays.bottom = (int)((int64_t)layout.weekdays.top + weekday_height);
    layout.today = layout.grid;
    layout.today.top = (int)((int64_t)layout.today.bottom - footer_height);
    layout.grid.top = layout.weekdays.bottom;
    layout.grid.bottom = layout.today.top;
    layout.picker = layout.grid;
    layout.picker.top = layout.weekdays.top;
    *result = layout;
    return 1;
}

int tkui_core_calendar_cell_rect(const tkui_core_rect *bounds,
                                 int picker,
                                 int index,
                                 tkui_core_rect *result)
{
    tkui_core_rect cell;
    int columns = picker ? 3 : 7;
    int rows = picker ? 4 : 6;
    int column, row;
    int64_t width, height;
    if (!bounds || !result || bounds->right < bounds->left || bounds->bottom < bounds->top ||
        index < 0 || index >= columns * rows)
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    column = index % columns;
    row = index / columns;
    /* The same rounded borders are used by both adjacent cells. */
    cell.left = (int)((int64_t)bounds->left + calendar_ratio(width, column, columns));
    cell.right = (int)((int64_t)bounds->left + calendar_ratio(width, column + 1, columns));
    cell.top = (int)((int64_t)bounds->top + calendar_ratio(height, row, rows));
    cell.bottom = (int)((int64_t)bounds->top + calendar_ratio(height, row + 1, rows));
    *result = cell;
    return 1;
}
