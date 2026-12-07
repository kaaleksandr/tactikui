/** @file tkui_list_layout.c @brief Safe string sizes, ranges and hit testing. */
#include "tkui_list_layout.h"
#include <limits.h>

/**
 * @brief Calculates the visible strings independently of SDL/Win32 key codes.
 * @param count A non-negative number of rows, INT_MAX allowed.
 * @param current Current index or -1 without selection.
 * @param page A positive number of rows on the page.
 * @param command A valid general enumeration command.
 * @return The string index is either -1 for an empty model/error; the selection and events are unchanged.
 */
int tkui_core_row_navigate(int count, int current, int page, tkui_row_navigation command)
{
    if (count <= 0 || current < -1 || current >= count || page < 1 || command < TKUI_ROW_UP ||
        command > TKUI_ROW_PAGE_DOWN)
    {
        return -1;
    }
    if (current < 0)
    {
        return command == TKUI_ROW_UP || command == TKUI_ROW_END ? count - 1 : 0;
    }
    switch (command)
    {
        case TKUI_ROW_UP:
            return current > 0 ? current - 1 : 0;
        case TKUI_ROW_DOWN:
            return current < count - 1 ? current + 1 : current;
        case TKUI_ROW_HOME:
            return 0;
        case TKUI_ROW_END:
            return count - 1;
        case TKUI_ROW_PAGE_UP:
            return current < page ? 0 : current - page;
        case TKUI_ROW_PAGE_DOWN:
            /* Free balance is checked before adding even when count/page is near INT_MAX. */
            return page > count - 1 - current ? count - 1 : current + page;
        default:
            return -1;
    }
}

/**
 * @brief Calculates geometry after platform measurement and DPI conversion.
 * @param client Ordered boundaries, not NULL; alias result.body allowed.
 * @param font_height The non-negative font height in pixels.
 * @param padding Non-negative indentation on each side of the line in pixels.
 * @param minimum The non-negative minimum height in pixels.
 * @param row_height The apparent height in pixels or 0 for automatic.
 * @param details A non-zero value includes the header.
 * @param columns_width The non-negative total column width in pixels.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT; overflow is saturated, invisible area is empty.
 */
tkui_status tkui_core_list_layout(const tkui_core_rect *client,
                                  int font_height,
                                  int padding,
                                  int minimum,
                                  int row_height,
                                  int details,
                                  int columns_width,
                                  tkui_list_layout *result)
{
    tkui_list_layout layout;
    int64_t automatic, width, top;
    if (!client || !result || client->right < client->left || client->bottom < client->top ||
        font_height < 0 || padding < 0 || minimum < 0 || row_height < 0 || columns_width < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    automatic = (int64_t)font_height + 2 * (int64_t)padding;
    automatic = automatic < minimum ? minimum : automatic;
    automatic = automatic < 1 ? 1 : (automatic > INT_MAX ? INT_MAX : automatic);
    layout.row_height = row_height ? row_height : (int)automatic;
    layout.header_height = details ? (int)automatic : 0;
    layout.body = *client;
    if (layout.body.right > layout.body.left)
    {
        ++layout.body.left;
        --layout.body.right;
    }
    if (layout.body.bottom > layout.body.top)
    {
        ++layout.body.top;
        --layout.body.bottom;
    }
    if (layout.body.right < layout.body.left)
    {
        layout.body.right = layout.body.left;
    }
    if (layout.body.bottom < layout.body.top)
    {
        layout.body.bottom = layout.body.top;
    }
    top = (int64_t)layout.body.top + layout.header_height;
    layout.body.top = top > layout.body.bottom ? layout.body.bottom : (int)top;
    width = (int64_t)layout.body.right - layout.body.left;
    layout.total_width = details ? columns_width : (width > INT_MAX ? INT_MAX : (int)width);
    *result = layout;
    return TKUI_OK;
}

/**
 * @brief Finds an existing string without overflow on large virtual models.
 * @param body The orderly boundaries of the data range, not NULL.
 * @param row_height Positive height in pixels.
 * @param count A non-negative number of rows.
 * @param scroll_y Visual offset in pixels, allowing the entire int64_t range.
 * @param x The horizontal coordinate of the pointer in pixels.
 * @param y The vertical coordinate of the pointer in pixels.
 * @return Index either -1 out of data/with incorrect arguments; no allocations.
 */
int tkui_core_list_row_at(
    const tkui_core_rect *body, int row_height, int count, int64_t scroll_y, int x, int y)
{
    int64_t offset, index;
    if (!body || row_height <= 0 || count <= 0 || x < body->left || x >= body->right ||
        y < body->top || y >= body->bottom)
    {
        return -1;
    }
    offset = (int64_t)y - body->top;
    if (scroll_y > INT64_MAX - offset)
    {
        return -1;
    }
    offset += scroll_y;
    if (offset < 0)
    {
        return -1;
    }
    index = offset / row_height;
    return index < count ? (int)index : -1;
}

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
                                 int *width)
{
    int position;
    int64_t offset = 0;
    if (!columns || !columns->read || column < 0 || column >= columns->count || !left || !width)
    {
        return 0;
    }
    for (position = 0; position < columns->count; ++position)
    {
        int logical, current_width;
        if (!columns->read(columns->context, position, &logical, &current_width) || logical < 0 ||
            logical >= columns->count || current_width <= 0)
        {
            return 0;
        }
        if (logical == column)
        {
            *left = offset;
            *width = current_width;
            return 1;
        }
        offset += current_width;
    }
    return 0;
}

/**
 * @brief Finds the logical column under the content coordinate.
 * @param columns A valid switching adapter, not NULL.
 * @param x Coordinate with horizontal scrolling already applied, in pixels.
 * @return Boolean index either -1 out of columns/on error; right margin excluded.
 */
int tkui_core_list_column_at(const tkui_list_columns_geometry *columns, int64_t x)
{
    int position;
    if (!columns || !columns->read || columns->count < 0 || x < 0)
    {
        return -1;
    }
    for (position = 0; position < columns->count; ++position)
    {
        int logical, width;
        if (!columns->read(columns->context, position, &logical, &width) || logical < 0 ||
            logical >= columns->count || width <= 0)
        {
            return -1;
        }
        if (x < width)
        {
            return logical;
        }
        x -= width;
    }
    return -1;
}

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
                        tkui_core_rect *result)
{
    tkui_core_rect clipped = { 0, 0, 0, 0 };
    int visible = 0;
    if (!result)
    {
        return 0;
    }
    if (clip && clip->right >= clip->left && clip->bottom >= clip->top)
    {
        left = left < clip->left ? clip->left : left;
        top = top < clip->top ? clip->top : top;
        right = right > clip->right ? clip->right : right;
        bottom = bottom > clip->bottom ? clip->bottom : bottom;
        if (right > left && bottom > top)
        {
            clipped.left = (int32_t)left;
            clipped.top = (int32_t)top;
            clipped.right = (int32_t)right;
            clipped.bottom = (int32_t)bottom;
            visible = 1;
        }
    }
    *result = clipped;
    return visible;
}
