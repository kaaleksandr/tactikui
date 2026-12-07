/** @file tkui_breadcrumb_layout.c @brief General calculations of the navigational path reduction. */
#include "tkui_breadcrumb_layout.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Picks the smaller whole without side effects.
 * @param left First value.
 * @param right The second value.
 * @return Minimum arguments.
 */
static int breadcrumb_min(int left, int right)
{
    return left < right ? left : right;
}

/**
 * @brief Picks up a larger whole without side effects.
 * @param left First value.
 * @param right The second value.
 * @return Maximum arguments.
 */
static int breadcrumb_max(int left, int right)
{
    return left > right ? left : right;
}

/**
 * @brief Checks the description of the metrics before calling the callback.
 * @param geometry Description backend; NULL is acceptable and is considered an error.
 * @return 1 if the scalar fields are correct, otherwise 0.
 */
static int breadcrumb_valid(const tkui_breadcrumb_geometry *geometry)
{
    return geometry && geometry->count >= 0 && geometry->total >= 0 && geometry->separator >= 0 &&
           geometry->overflow_width >= 0 && (!geometry->count || geometry->read);
}

tkui_status tkui_core_breadcrumb_layout(const tkui_breadcrumb_geometry *geometry,
                                        const tkui_core_rect *bounds,
                                        tkui_breadcrumb_layout *result)
{
    tkui_breadcrumb_layout next;
    int width, item_width, reserve, overflow, available, first;
    int64_t prefix, suffix;
    if (!breadcrumb_valid(geometry) || !bounds || !result || bounds->right < bounds->left ||
        bounds->bottom < bounds->top || (int64_t)bounds->right - bounds->left > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    memset(&next, 0, sizeof(next));
    next.bounds = *bounds;
    next.separator = geometry->separator;
    width = bounds->right - bounds->left;
    if (geometry->count > 1 && geometry->total > width)
    {
        first = geometry->count - 1;
        geometry->read(geometry->context, first, &item_width, &prefix);
        reserve = breadcrumb_min(item_width, breadcrumb_max(1, width / 3));
        overflow = breadcrumb_min(geometry->overflow_width,
                                  breadcrumb_max(width / 2, width - geometry->separator - reserve));
        next.separator =
            breadcrumb_min(geometry->separator, breadcrumb_max(0, width - overflow - 1));
        available = breadcrumb_max(0, width - overflow - next.separator);
        suffix = item_width;
        while (first > 1)
        {
            int64_t candidate;
            geometry->read(geometry->context, first - 1, &item_width, &prefix);
            candidate = (int64_t)item_width + next.separator + suffix;
            if (candidate > available)
            {
                break;
            }
            suffix = candidate;
            --first;
        }
        next.first_visible = first;
        next.overflow = *bounds;
        next.overflow.right = bounds->left + overflow;
    }
    *result = next;
    return TKUI_OK;
}

int tkui_core_breadcrumb_item_rect(const tkui_breadcrumb_geometry *geometry,
                                   const tkui_breadcrumb_layout *layout,
                                   int index,
                                   tkui_core_rect *result)
{
    tkui_core_rect rect;
    int width, ignored, left;
    int64_t prefix, first_prefix, offset;
    if (!result)
    {
        return 0;
    }
    memset(result, 0, sizeof(*result));
    if (!breadcrumb_valid(geometry) || !layout)
    {
        return 0;
    }
    if (index == TKUI_CORE_BREADCRUMB_OVERFLOW)
    {
        rect = layout->overflow;
    }
    else
    {
        if (index < 0 || index >= geometry->count || index < layout->first_visible)
        {
            return 0;
        }
        geometry->read(geometry->context, index, &width, &prefix);
        geometry->read(geometry->context, layout->first_visible, &ignored, &first_prefix);
        left = layout->first_visible ? layout->overflow.right + layout->separator
                                     : layout->bounds.left;
        /* The difference in prefixes does not lose accuracy for paths with full width greater than INT_MAX. */
        offset = prefix - first_prefix;
        offset -=
            (int64_t)(index - layout->first_visible) * (geometry->separator - layout->separator);
        offset = offset < 0 ? 0 : offset;
        left += (int)breadcrumb_min(breadcrumb_max(0, layout->bounds.right - left),
                                    offset > INT_MAX ? INT_MAX : (int)offset);
        rect = layout->bounds;
        rect.left = breadcrumb_min(left, rect.right);
        rect.right = rect.left + breadcrumb_min(width, breadcrumb_max(0, rect.right - rect.left));
    }
    *result = rect;
    return rect.right > rect.left && rect.bottom > rect.top;
}

int tkui_core_breadcrumb_navigate(int count,
                                  int first_visible,
                                  int current,
                                  tkui_breadcrumb_navigation command)
{
    if (count <= 0 || first_visible < 0 || first_visible >= count ||
        command < TKUI_BREADCRUMB_NORMALIZE || command > TKUI_BREADCRUMB_END)
    {
        return TKUI_CORE_BREADCRUMB_NONE;
    }
    if (command == TKUI_BREADCRUMB_HOME)
    {
        return first_visible ? TKUI_CORE_BREADCRUMB_OVERFLOW : 0;
    }
    if (command == TKUI_BREADCRUMB_END || current == TKUI_CORE_BREADCRUMB_NONE ||
        current >= count || current < TKUI_CORE_BREADCRUMB_OVERFLOW)
    {
        return count - 1;
    }
    if (current >= 0 && current < first_visible)
    {
        current = TKUI_CORE_BREADCRUMB_OVERFLOW;
    }
    if (command == TKUI_BREADCRUMB_LEFT)
    {
        if (current == TKUI_CORE_BREADCRUMB_OVERFLOW)
        {
            return current;
        }
        return current > first_visible ? current - 1
               : first_visible         ? TKUI_CORE_BREADCRUMB_OVERFLOW
                                       : current;
    }
    if (command == TKUI_BREADCRUMB_RIGHT)
    {
        return current == TKUI_CORE_BREADCRUMB_OVERFLOW ? first_visible
                                                        : breadcrumb_min(current + 1, count - 1);
    }
    return current == TKUI_CORE_BREADCRUMB_OVERFLOW && !first_visible ? 0 : current;
}
