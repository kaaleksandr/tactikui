/** @file tkui_button_content.c @brief Porting the old Button content geometry without GDI/MulDiv. */
#include "tkui_button_content.h"
#include <limits.h>

/**
 * @brief Divides the button without negative sizes and arithmetic outside of int32_t.
 * @param bounds Borrowed rect with ordered coordinates; not NULL.
 * @param menu_width The non-negative desired physical width of the right part.
 * @param result Requires atomic output; allows intersection with bounds.
 * @return 1 for success, 0 for incorrect arguments/sizes greater than INT_MAX.
 */
int tkui_core_button_parts_layout(const tkui_core_rect *bounds,
                                  int menu_width,
                                  tkui_button_parts *result)
{
    tkui_button_parts parts;
    int64_t width, height;
    if (!bounds || !result || menu_width < 0)
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    if (menu_width > width)
    {
        menu_width = (int)width;
    }
    parts.primary = parts.menu = *bounds;
    parts.menu.left = bounds->right - menu_width;
    parts.primary.right = parts.menu.left;
    *result = parts;
    return 1;
}

/**
 * @brief Converts the calculated rectangle to int32_t only after all coordinates have been checked.
 * @param left The left physical coordinate int64_t.
 * @param top The upper physical coordinate int64_t.
 * @param right Right half-open edge, not less than left.
 * @param bottom Bottom semi-open edge, not less than top.
 * @param result Required local output; saved on error.
 * @return 1 if the coordinates are allowed, otherwise 0 without changing the output.
 */
static int button_rect(
    int64_t left, int64_t top, int64_t right, int64_t bottom, tkui_core_rect *result)
{
    if (left < INT32_MIN || left > INT32_MAX || top < INT32_MIN || top > INT32_MAX ||
        right < left || right > INT32_MAX || bottom < top || bottom > INT32_MAX)
    {
        return 0;
    }
    result->left = (int32_t)left;
    result->top = (int32_t)top;
    result->right = (int32_t)right;
    result->bottom = (int32_t)bottom;
    return 1;
}

/**
 * @brief Preserves rounding of positive MulDiv when decreasing proportionally.
 * @param value A non-negative base size, no greater than INT_MAX.
 * @param scale Non-negative new size, no greater than INT_MAX.
 * @param divisor Positive previous size, no greater than INT_MAX.
 * @return The nearest integer rounded half up; the product is placed in int64_t.
 */
static int64_t button_ratio(int64_t value, int64_t scale, int64_t divisor)
{
    return (value * scale + divisor / 2) / divisor;
}

/**
 * @brief Reads the overall clip and aligned areas of the image/caption without allocating memory.
 * @param input Borrowing bounds, metrics and parameters in physical pixels; not NULL.
 * @param result Mandatory full output, retained in case of incorrect input/overflow.
 * @return 1 for success or empty clip; 0 for error, callbacks and no drawing.
 * @note Proportional calculations are performed only with positive clip sizes.
 */
int tkui_core_button_content_layout(const tkui_button_content_input *input,
                                    tkui_button_content_placement *result)
{
    tkui_button_content_placement output;
    int64_t left, top, right, bottom, width, height, horizontal, vertical;
    int64_t text_width, text_height, image_width, image_height, gap;
    int64_t group_width, group_height, x, y, image_x, image_y, text_x, text_y, text_right;
    int stacked;
    if (!input || !result || input->padding < 0 || input->text_width < 0 ||
        input->text_height < 0 || input->image_width < 0 || input->image_height < 0 ||
        ((input->image_width == 0) != (input->image_height == 0)) || input->gap < 0 ||
        input->placement < TKUI_BUTTON_IMAGE_LEFT || input->placement > TKUI_BUTTON_IMAGE_BOTTOM ||
        input->alignment < TKUI_TEXT_LEFT || input->alignment > TKUI_TEXT_RIGHT)
    {
        return 0;
    }
    width = (int64_t)input->bounds.right - input->bounds.left;
    height = (int64_t)input->bounds.bottom - input->bounds.top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    horizontal = input->padding < width / 2 ? input->padding : width / 2;
    vertical = input->padding < height / 2 ? input->padding : height / 2;
    left = input->bounds.left + horizontal;
    right = input->bounds.right - horizontal;
    top = input->bounds.top + vertical;
    bottom = input->bounds.bottom - vertical;
    /* The missing line does not reserve either width or space of the image. */
    text_width = input->text_height ? input->text_width : 0;
    text_height = input->text_height;
    if (bottom - top < text_height)
    {
        int64_t available = text_height < height ? text_height : height;
        top = input->bounds.top + (height - available) / 2;
        bottom = top + available;
    }
    if (!button_rect(left, top, right, bottom, &output.clip))
    {
        return 0;
    }
    output.image = output.clip;
    output.text = output.clip;
    output.image.right = output.clip.left;
    output.text.right = output.clip.left;
    output.image.bottom = output.clip.top;
    output.text.bottom = output.clip.top;
    width = right - left;
    height = bottom - top;
    /* A positive domain clearly guarantees a non-zero divisor of subsequent scalings. */
    if (width <= 0 || height <= 0)
    {
        *result = output;
        return 1;
    }
    image_width = input->image_width;
    image_height = input->image_height;
    gap = text_height ? input->gap : 0;
    stacked =
        input->placement == TKUI_BUTTON_IMAGE_TOP || input->placement == TKUI_BUTTON_IMAGE_BOTTOM;
    if (stacked)
    {
        int64_t available = height - text_height - gap;
        if (available < 0)
        {
            available = 0;
        }
        if (image_height > available)
        {
            image_width = button_ratio(image_width, available, image_height);
            image_height = available;
        }
    }
    else if (image_height > height)
    {
        image_width = button_ratio(image_width, height, image_height);
        image_height = height;
    }
    if (image_width > width)
    {
        image_height = button_ratio(image_height, width, image_width);
        image_width = width;
    }
    if (!image_width || !image_height)
    {
        image_width = image_height = gap = 0;
    }
    if (stacked)
    {
        text_width = text_width < width ? text_width : width;
        group_width = image_width > text_width ? image_width : text_width;
        group_height = image_height + gap + text_height;
    }
    else
    {
        gap = gap < width - image_width ? gap : width - image_width;
        text_width =
            text_width < width - image_width - gap ? text_width : width - image_width - gap;
        group_width = image_width + gap + text_width;
        group_height = image_height > text_height ? image_height : text_height;
    }
    x = left;
    if (input->alignment == TKUI_TEXT_CENTER)
    {
        x += (width - group_width) / 2;
    }
    else if (input->alignment == TKUI_TEXT_RIGHT)
    {
        x += width - group_width;
    }
    y = top + (height - group_height) / 2;
    text_x = x;
    text_y = y + (group_height - text_height) / 2;
    text_right = x + group_width;
    image_x = x + (group_width - image_width) / 2;
    image_y = y + (group_height - image_height) / 2;
    if (stacked)
    {
        if (input->placement == TKUI_BUTTON_IMAGE_TOP)
        {
            image_y = y;
            text_y = y + image_height + gap;
        }
        else
        {
            text_y = y;
            image_y = y + text_height + gap;
        }
    }
    else if (input->placement == TKUI_BUTTON_IMAGE_LEFT)
    {
        image_x = x;
        text_x = x + image_width + gap;
    }
    else
    {
        text_right = x + text_width;
        image_x = text_right + gap;
    }
    if (!button_rect(
            image_x, image_y, image_x + image_width, image_y + image_height, &output.image) ||
        !button_rect(text_x, text_y, text_right, text_y + text_height, &output.text))
    {
        return 0;
    }
    *result = output;
    return 1;
}
