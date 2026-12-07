/** @file tkui_rating_visual.c @brief Geometry and numerical input RatingControl without OS API. */
#include "tkui_rating_visual.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Sets the default evaluation settings without resources.
 * @param state An uninitialized record, not NULL.
 * @return Returns nothing; the record gets five stars and a discard is allowed.
 */
void tkui_core_rating_init(tkui_rating_state *state)
{
    memset(state, 0, sizeof(*state));
    state->value = state->placeholder = -1;
    state->maximum = 5;
    state->spacing = 4;
    state->clear_enabled = 1;
    state->preview = -1;
}

/**
 * @brief Checks the final estimate against the public limit.
 * @param value -1 or the verified estimate.
 * @param maximum Tolerance 1..100.
 * @return 1 for the allowable value and limit, otherwise 0.
 */
int tkui_core_rating_value_valid(double value, int maximum)
{
    return maximum >= 1 && maximum <= 100 && (value == -1 || (value > 0 && value <= maximum));
}

/**
 * @brief Calculates the result of the command with the fractional rules of the previous star.
 * @param state A checked state with a valid value, not NULL.
 * @param command User command; unknown saves value.
 * @return New evaluation; read_only and forbidden dump remain the same.
 */
double tkui_core_rating_command_value(const tkui_rating_state *state, tkui_rating_command command)
{
    int current = state->value > 0 ? (int)state->value : 0;
    int value;
    if (state->read_only)
    {
        return state->value;
    }
    switch (command)
    {
        case TKUI_RATING_PREVIOUS:
            value = current - (state->value == current);
            break;
        case TKUI_RATING_NEXT:
            value = current + 1;
            break;
        case TKUI_RATING_FIRST:
            value = 1;
            break;
        case TKUI_RATING_LAST:
            value = state->maximum;
            break;
        case TKUI_RATING_CLEAR:
            return state->clear_enabled ? -1 : state->value;
        case TKUI_RATING_TOGGLE:
            return state->value < 0 ? 1 : state->clear_enabled ? -1 : state->value;
        default:
            return state->value;
    }
    if (value < 1)
    {
        value = state->value > 0 && state->clear_enabled ? -1 : 1;
    }
    return value > state->maximum ? state->maximum : value;
}

/**
 * @brief Calculates physical areas without cropping text padding at sufficient height.
 * @param input Permitted physical sizes and ordered bounds, not NULL.
 * @param result Output, non-NULL; remains the same on error.
 * @return OK or ARGUMENT when the range is broken or the coordinates are overflown.
 */
tkui_status tkui_core_rating_layout(const tkui_rating_layout_input *input,
                                    tkui_rating_placement *result)
{
    tkui_rating_placement placement;
    int64_t wide, high, right, caption;
    int width, height, padding, vertical_padding, horizontal_margin, vertical_margin,
        content_height;
    int size;
    if (!input || !result || input->padding < 0 || input->padding > 32767 || input->item_size < 0 ||
        input->item_size > 32767 || input->spacing < 0 || input->spacing > 32767 ||
        input->maximum < 1 || input->maximum > 100 || input->focus_margin < 0 ||
        input->focus_margin > 32767 || input->caption_gap < 0 || input->caption_gap > 32767)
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
    size = input->item_size;
    padding = vertical_padding = input->padding;
    if (vertical_padding > (height - size - 2 * input->focus_margin) / 2)
    {
        vertical_padding = height > size + 2 * input->focus_margin
                               ? (height - size - 2 * input->focus_margin) / 2
                               : 0;
    }
    content_height = height - 2 * vertical_padding;
    vertical_margin =
        content_height / 2 < input->focus_margin ? content_height / 2 : input->focus_margin;
    if (size > content_height - 2 * vertical_margin)
    {
        size = content_height - 2 * vertical_margin;
    }
    if (padding > width / 2)
    {
        padding = width / 2;
    }
    horizontal_margin = (width - 2 * padding) / 2;
    if (horizontal_margin > input->focus_margin)
    {
        horizontal_margin = input->focus_margin;
    }
    placement.item_size = size;
    placement.spacing = input->spacing;
    placement.stars.left = input->bounds.left + padding + horizontal_margin;
    placement.stars.top = input->bounds.top + (height - size) / 2;
    right = (int64_t)placement.stars.left + input->maximum * size +
            (input->maximum - 1) * input->spacing;
    if (right + horizontal_margin > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    placement.stars.right = (int)right;
    placement.stars.bottom = placement.stars.top + size;
    placement.focus.left = placement.stars.left - horizontal_margin;
    placement.focus.right = placement.stars.right + horizontal_margin;
    placement.focus.top = placement.stars.top - vertical_margin;
    placement.focus.bottom = placement.stars.bottom + vertical_margin;
    placement.caption.right = input->bounds.right - padding;
    caption = (int64_t)placement.focus.right + input->caption_gap;
    placement.caption.left =
        caption < placement.caption.right ? (int)caption : placement.caption.right;
    placement.caption.top = input->bounds.top + vertical_padding;
    placement.caption.bottom = input->bounds.bottom - vertical_padding;
    *result = placement;
    return TKUI_OK;
}

/**
 * @brief Compares the physical point to the stars with the component intersection.
 * @param placement Verified geometry, not NULL.
 * @param bounds The ordered component boundaries, not NULL.
 * @param maximum Limit 1..100.
 * @param x The physical coordinate of the client.
 * @param y The physical coordinate of the client.
 * @return Number 1..maximum or -1 if empty star/space.
 */
int tkui_core_rating_hit(
    const tkui_rating_placement *placement, const tkui_core_rect *bounds, int maximum, int x, int y)
{
    int index;
    if (placement->item_size <= 0 || x < bounds->left || x >= bounds->right || y < bounds->top ||
        y >= bounds->bottom || x < placement->stars.left || x >= placement->stars.right ||
        y < placement->stars.top || y >= placement->stars.bottom)
    {
        return -1;
    }
    index = (x - placement->stars.left) / (placement->item_size + placement->spacing);
    return index < maximum ? index + 1 : -1;
}
