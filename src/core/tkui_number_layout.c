/** @file tkui_number_layout.c @brief NumberBox geometry without SDK and arithmetic overflow. */
#include "tkui_number_layout.h"
#include <string.h>

/**
 * @brief Calculates the uniform button areas for drawing and input processing.
 * @param bounds Borrowing physical boundaries; NULL/inverse boundaries are rejected.
 * @param placement Position of field buttons; ignored in popup.
 * @param button_width Non-negative width in pixels; ignored for popup.
 * @param popup A non-zero value selects the vertical panel.
 * @param decrement Independent output of the reduction, not NULL; reset on error.
 * @param increment Independent output of the increase, not NULL; reset on error.
 * @return 1 for allowed geometry, otherwise 0; if NULL/outputs match, no write is performed.
 */
int tkui_core_number_buttons(const tkui_core_rect *bounds,
                             tkui_number_spin_button_placement placement,
                             int button_width,
                             int popup,
                             tkui_core_rect *decrement,
                             tkui_core_rect *increment)
{
    int64_t available, width;
    tkui_core_rect source;
    if (!decrement || !increment || decrement == increment)
    {
        return 0;
    }
    /* Copy allows you to safely pass bounds that match one output. */
    if (bounds)
    {
        source = *bounds;
    }
    memset(decrement, 0, sizeof(*decrement));
    memset(increment, 0, sizeof(*increment));
    if (!bounds || source.right < source.left || source.bottom < source.top)
    {
        return 0;
    }
    if (popup)
    {
        /* The difference is calculated in 64 bits even for the full int32_t range. */
        int32_t middle = (int32_t)((int64_t)source.top + ((int64_t)source.bottom - source.top) / 2);
        *increment = source;
        *decrement = source;
        increment->bottom = middle;
        decrement->top = middle;
        return 1;
    }
    if (button_width < 0 || placement < TKUI_NUMBER_SPIN_HIDDEN ||
        placement > TKUI_NUMBER_SPIN_COMPACT)
    {
        return 0;
    }
    if (placement == TKUI_NUMBER_SPIN_HIDDEN)
    {
        return 1;
    }
    available = (int64_t)source.right - source.left;
    available /= placement == TKUI_NUMBER_SPIN_INLINE ? 2 : 1;
    width = button_width < available ? button_width : available;
    *increment = source;
    increment->left = (int32_t)((int64_t)source.right - width);
    if (placement == TKUI_NUMBER_SPIN_INLINE)
    {
        *decrement = *increment;
        decrement->right = increment->left;
        decrement->left = (int32_t)((int64_t)decrement->right - width);
    }
    return 1;
}

/**
 * @brief Checks the semi-open area without subtracting coordinates.
 * @param rect Borrowing borders are either NULL; empty/inverse area does not contain points.
 * @param x Physical coordinate on the horizontal.
 * @param y Physical coordinate on the vertical.
 * @return 1 within the range, otherwise 0.
 */
static int number_contains(const tkui_core_rect *rect, int x, int y)
{
    return rect && x >= rect->left && x < rect->right && y >= rect->top && y < rect->bottom;
}

/**
 * @brief Returns the index of the button by the general geometry of the field or popup.
 * @param decrement The borrowed reduction area is either NULL.
 * @param increment Borrowing area of increase or NULL.
 * @param x The physical coordinate of the pointer.
 * @param y The physical coordinate of the pointer.
 * @return 0 for decrease, 1 for increase, -1 outside both areas.
 */
int tkui_core_number_hit(const tkui_core_rect *decrement,
                         const tkui_core_rect *increment,
                         int x,
                         int y)
{
    if (number_contains(decrement, x, y))
    {
        return 0;
    }
    return number_contains(increment, x, y) ? 1 : -1;
}
