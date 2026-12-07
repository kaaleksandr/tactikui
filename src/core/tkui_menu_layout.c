/** @file tkui_menu_layout.c @brief Popup geometry without GDI, SDL, font and memory allocation. */
#include "tkui_menu_layout.h"
#include <limits.h>

/**
 * @brief Prepares horizontal metrics with saturation of preferred height.
 * @param font_height The non-negative full font metric in physical pixels.
 * @param padding Non-negative physical padding of each side.
 * @param extra_width A non-negative addition of the width of one heading in pixels.
 * @param metrics Required atomic exit without resources.
 * @return 1 on success, 0 on negative sizes or NULL without writing.
 */
int tkui_core_menu_bar_metrics_begin(int font_height,
                                     int padding,
                                     int extra_width,
                                     tkui_menu_bar_metrics *metrics)
{
    tkui_menu_bar_metrics next;
    int64_t height;
    if (!metrics || font_height < 0 || padding < 0 || extra_width < 0)
    {
        return 0;
    }
    height = (int64_t)font_height + 2 * (int64_t)padding;
    next.width = 0;
    next.height = height > INT_MAX ? INT_MAX : height > 0 ? (int)height : 1;
    next.padding = padding;
    next.extra_width = extra_width;
    *metrics = next;
    return 1;
}

/**
 * @brief Continues horizontal prefix without overflow at long captions/high DPI.
 * @param metrics Borrowing variable metrics after begin; not NULL.
 * @param text_width The non-negative width of the caption in physical pixels.
 * @param left A separate start output is required, without intersection with metrics/right.
 * @param right A separate end output is required, without intersection with metrics/left.
 * @return 1 for success, 0 for false arguments without changing the outputs and prefix.
 */
int tkui_core_menu_bar_metrics_add(tkui_menu_bar_metrics *metrics,
                                   int text_width,
                                   int *left,
                                   int *right)
{
    int64_t end;
    if (!metrics || !left || !right || left == right || text_width < 0 || metrics->width < 0 ||
        metrics->height < 1 || metrics->padding < 0 || metrics->extra_width < 0)
    {
        return 0;
    }
    end =
        (int64_t)metrics->width + text_width + 2 * (int64_t)metrics->padding + metrics->extra_width;
    *left = metrics->width;
    *right = end > INT_MAX ? INT_MAX : (int)end;
    metrics->width = *right;
    return 1;
}

/**
 * @brief Converts the saved horizontal prefix to the full window coordinates.
 * @param bounds Borrowed component with width/height 0..INT_MAX; not NULL.
 * @param left Non-negative header start in physical pixels relative to bounds.left.
 * @param right The end is not less than left, can extend beyond the right border of the viewport.
 * @param result A mandatory atomic output with a valid alias bounds.
 * @return 1 for success, including empty areas; 0 for incorrect input/overflow.
 */
int tkui_core_menu_bar_project_item(const tkui_core_rect *bounds,
                                    int left,
                                    int right,
                                    tkui_core_rect *result)
{
    tkui_core_rect next;
    int64_t width, height, start, end;
    if (!bounds || !result || left < 0 || right < left)
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    start = (int64_t)bounds->left + left;
    end = (int64_t)bounds->left + right;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX || start < INT32_MIN ||
        start > INT32_MAX || end < INT32_MIN || end > INT32_MAX)
    {
        return 0;
    }
    next = *bounds;
    next.left = (int32_t)start;
    next.right = (int32_t)end;
    *result = next;
    return 1;
}

/**
 * @brief Checks the original sizes before creating a global record.
 * @param input Required non-negative dimensions in physical pixels.
 * @param metrics Atomic output required; the previous record does not contain resources.
 * @return 1 for success, 0 for incorrect input or sum outside INT_MAX.
 */
int tkui_core_menu_metrics_begin(const tkui_menu_metrics_input *input, tkui_menu_metrics *metrics)
{
    tkui_menu_metrics next = { 0 };
    int64_t row, icon;
    if (!input || !metrics || input->font_height < 0 || input->padding < 0 || input->inset < 0 ||
        input->separator_height < 0 || input->icon_gap < 0 || input->shortcut_gap < 0 ||
        input->arrow_width < 0 || input->minimum_width < 0)
    {
        return 0;
    }
    row = (int64_t)input->font_height + 2 * (int64_t)input->padding;
    icon = (int64_t)input->font_height + input->icon_gap;
    if (row > INT_MAX || icon > INT_MAX)
    {
        return 0;
    }
    next.row_height = row ? (int)row : 1;
    next.separator_height = input->separator_height ? input->separator_height : 1;
    next.inset = input->inset;
    next.padding = input->padding;
    next.icon_width = (int)icon;
    next.arrow_width = input->arrow_width;
    next.icon_gap = input->icon_gap;
    next.shortcut_gap = input->shortcut_gap;
    next.minimum_width = input->minimum_width;
    *metrics = next;
    return 1;
}

/**
 * @brief Adds the row height and column width through tested int64 sums.
 * @param metrics Required entry after begin, before finish; error saves it.
 * @param kind Permitted type of item; SEPARATOR does not use caption sizes.
 * @param text_width The non-negative measured width of the caption.
 * @param shortcut_width The non-negative measured width of the combination without gap.
 * @param icon_width The non-negative measured width of the icon without gap.
 * @param row_top Mandatory separate output of the old content height; atomaren.
 * @return 1 for success, 0 for incorrect size/finished/overflow; no allocations.
 */
int tkui_core_menu_metrics_add(tkui_menu_metrics *metrics,
                               tkui_menu_item_kind kind,
                               int text_width,
                               int shortcut_width,
                               int icon_width,
                               int *row_top)
{
    tkui_menu_metrics next;
    int64_t content, icon;
    if (!metrics || !row_top || metrics->finished || metrics->row_height < 1 ||
        metrics->separator_height < 1 || kind < TKUI_MENU_COMMAND || kind > TKUI_MENU_RADIO ||
        text_width < 0 || shortcut_width < 0 || icon_width < 0)
    {
        return 0;
    }
    next = *metrics;
    content = (int64_t)metrics->content_height +
              (kind == TKUI_MENU_SEPARATOR ? metrics->separator_height : metrics->row_height);
    icon = (int64_t)icon_width + metrics->icon_gap;
    if (content > INT_MAX || (kind != TKUI_MENU_SEPARATOR && icon > INT_MAX))
    {
        return 0;
    }
    next.content_height = (int)content;
    if (kind != TKUI_MENU_SEPARATOR)
    {
        if (text_width > next.text_width)
        {
            next.text_width = text_width;
        }
        if (shortcut_width > next.shortcut_width)
        {
            next.shortcut_width = shortcut_width;
        }
        if (icon > next.icon_width)
        {
            next.icon_width = (int)icon;
        }
    }
    *row_top = metrics->content_height;
    *metrics = next;
    return 1;
}

/**
 * @brief Completes column widths and external dimensions without adding a space again.
 * @param metrics Required entry after begin/add; error does not change the entry.
 * @return 1 on success, 0 on overflow/NULL/re-finish.
 */
int tkui_core_menu_metrics_finish(tkui_menu_metrics *metrics)
{
    int64_t shortcut, width, height;
    tkui_menu_metrics next;
    if (!metrics || metrics->finished)
    {
        return 0;
    }
    shortcut = metrics->shortcut_width;
    if (shortcut)
    {
        shortcut += metrics->shortcut_gap;
    }
    width = (int64_t)metrics->text_width + metrics->icon_width + shortcut + metrics->arrow_width +
            2 * (int64_t)metrics->padding + 2 * (int64_t)metrics->inset;
    height = (int64_t)metrics->content_height + 2 * (int64_t)metrics->inset;
    if (shortcut > INT_MAX || width > INT_MAX || height > INT_MAX)
    {
        return 0;
    }
    next = *metrics;
    next.shortcut_width = (int)shortcut;
    next.width = width < metrics->minimum_width ? metrics->minimum_width : (int)width;
    next.height = (int)height;
    next.finished = 1;
    *metrics = next;
    return 1;
}

/**
 * @brief Addresses the entire string regardless of its visibility in the current viewport.
 * @param model Borrowed valid model; not NULL.
 * @param metrics Completed physical metrics or NULL to check the argument.
 * @param parent The SUBMENU level ID or -1 for the root.
 * @param item The live item ID with a non-negative popup_top set.
 * @param top The non-negative current scroll in pixels.
 * @param bounds Required atomic output of rectangle, including strings outside viewport.
 * @return 1 for success, 0 for INT32 incorrect input/overflow.
 */
int tkui_core_menu_row_rect(const tkui_menu_model *model,
                            const tkui_menu_metrics *metrics,
                            int parent,
                            int item,
                            int top,
                            tkui_core_rect *bounds)
{
    const tkui_menu_node *node;
    if (!tkui_core_menu_has_item(model, item))
    {
        return 0;
    }
    node = tkui_core_menu_node_at(model, item);
    if (node->parent != parent)
    {
        return 0;
    }
    return tkui_core_menu_project_row(metrics, node->item.kind, node->popup_top, top, bounds);
}

/**
 * @brief Limits scrolling after aligning the invisible top/bottom of the row.
 * @param model Borrowed valid model with prepared popup_top; not NULL.
 * @param metrics Completed metrics with the current viewport height; not NULL.
 * @param parent The SUBMENU level ID or -1 for the root.
 * @param item The ID of the selected live level item.
 * @param top The non-negative current scroll in pixels.
 * @param result Required atomic output of the new scroll.
 * @return 1 for success, 0 for incorrect input/zero viewport/geometry error.
 */
int tkui_core_menu_ensure_visible(const tkui_menu_model *model,
                                  const tkui_menu_metrics *metrics,
                                  int parent,
                                  int item,
                                  int top,
                                  int *result)
{
    const tkui_menu_node *node;
    if (!tkui_core_menu_has_item(model, item))
    {
        return 0;
    }
    node = tkui_core_menu_node_at(model, item);
    if (node->parent != parent)
    {
        return 0;
    }
    return tkui_core_menu_reveal_row(metrics, node->item.kind, node->popup_top, top, result);
}

/**
 * @brief Calculates scroll immutable strings using the same algorithm as native and SDL popup.
 * @param metrics Completed metrics with actual viewport height; not NULL.
 * @param kind The valid type of the selected string.
 * @param row_top Non-negative offset of the line from the beginning of the contents.
 * @param top Non-negative current scroll.
 * @param result Required atomic output of limited scroll.
 * @return 1 on success, 0 on incorrect input/zero viewport/coordinate overflow.
 */
int tkui_core_menu_reveal_row(
    const tkui_menu_metrics *metrics, tkui_menu_item_kind kind, int row_top, int top, int *result)
{
    tkui_core_rect row;
    int64_t available, maximum, next = top;
    if (!result || !tkui_core_menu_project_row(metrics, kind, row_top, top, &row))
    {
        return 0;
    }
    available = (int64_t)metrics->height - 2 * (int64_t)metrics->inset;
    if (available <= 0 || metrics->content_height < 0)
    {
        return 0;
    }
    if (row.top < metrics->inset)
    {
        next += (int64_t)row.top - metrics->inset;
    }
    else if (row.bottom > (int64_t)metrics->height - metrics->inset)
    {
        next += (int64_t)row.bottom - metrics->height + metrics->inset;
    }
    maximum = metrics->content_height > available ? metrics->content_height - available : 0;
    next = next < 0 ? 0 : next > maximum ? maximum : next;
    *result = (int)next;
    return 1;
}

/**
 * @brief Projects the saved snapshot offset of the string without reading the model.
 * @param metrics Completed physical metrics; not NULL.
 * @param kind Allow string type, separator uses separate height.
 * @param row_top Non-negative offset of the line from the beginning of the contents.
 * @param top Non-negative scroll offset.
 * @param bounds Requires full-string atomic output.
 * @return 1 for success, 0 for INT32 incorrect input/overflow.
 */
int tkui_core_menu_project_row(const tkui_menu_metrics *metrics,
                               tkui_menu_item_kind kind,
                               int row_top,
                               int top,
                               tkui_core_rect *bounds)
{
    tkui_core_rect next;
    int64_t y, bottom;
    if (!bounds || !metrics || !metrics->finished || metrics->inset < 0 ||
        metrics->row_height < 1 || metrics->separator_height < 1 || top < 0 || row_top < 0 ||
        kind < TKUI_MENU_COMMAND || kind > TKUI_MENU_RADIO ||
        metrics->width < 2 * (int64_t)metrics->inset)
    {
        return 0;
    }
    y = (int64_t)metrics->inset - top + row_top;
    bottom = y + (kind == TKUI_MENU_SEPARATOR ? metrics->separator_height : metrics->row_height);
    if (y < INT32_MIN || y > INT32_MAX || bottom < INT32_MIN || bottom > INT32_MAX)
    {
        return 0;
    }
    next.left = metrics->inset;
    next.right = metrics->width - metrics->inset;
    next.top = (int32_t)y;
    next.bottom = (int32_t)bottom;
    *bounds = next;
    return 1;
}

/**
 * @brief Places icon/text/shortcut/arrow with priority to available string geometry.
 * @param metrics Completed non-negative column metrics; not NULL.
 * @param row Borrowed ordered string with sizes up to INT_MAX; not NULL.
 * @param columns Atomic output required; narrow columns become empty.
 * @return 1 for success, 0 for invalid input/unsupported size range.
 */
int tkui_core_menu_columns_rect(const tkui_menu_metrics *metrics,
                                const tkui_core_rect *row,
                                tkui_menu_columns *columns)
{
    tkui_menu_columns next;
    int64_t width, height, padding, left, right, arrow, icon, shortcut;
    if (!metrics || !metrics->finished || !row || !columns || metrics->padding < 0 ||
        metrics->icon_width < 0 || metrics->shortcut_width < 0 || metrics->arrow_width < 0)
    {
        return 0;
    }
    width = (int64_t)row->right - row->left;
    height = (int64_t)row->bottom - row->top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    padding = metrics->padding < width / 2 ? metrics->padding : width / 2;
    left = row->left + padding;
    right = row->right - padding;
    arrow = right - metrics->arrow_width;
    if (arrow < left)
    {
        arrow = left;
    }
    icon = left + metrics->icon_width;
    if (icon > arrow)
    {
        icon = arrow;
    }
    shortcut = arrow - metrics->shortcut_width;
    if (shortcut < icon)
    {
        shortcut = icon;
    }
    next.text = next.icon = next.shortcut = next.arrow = *row;
    next.icon.left = (int32_t)left;
    next.icon.right = (int32_t)icon;
    next.text.left = (int32_t)icon;
    next.text.right = (int32_t)shortcut;
    next.shortcut.left = (int32_t)shortcut;
    next.shortcut.right = (int32_t)arrow;
    next.arrow.left = (int32_t)arrow;
    next.arrow.right = (int32_t)right;
    *columns = next;
    return 1;
}
