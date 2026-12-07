/** @file tkui_sdl_app_layout.c @brief Separate measurement of widths and heights of SDL tree without recursion. */
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_app_splitter_internal.h"
#include "tkui_sdl_app_scroll_internal.h"
#include "tkui_sdl_app_toolbar_internal.h"
#include <tactik/core/tkui_layout.h>

/**
 * @brief Converts non-negative DIP to physical pixels with saturation.
 * @param window Borrowed window with display_scale confirmed; not NULL.
 * @param value Non-negative DIP; AUTO/FILL cannot be passed.
 * @return Rounded pixels in 0..MAX_EXTENT; incorrect scale returns 0.
 */
int tkui_sdl_app_px(const tkui_window *window, int value)
{
    double pixels = (double)value * window->size.display_scale;
    if (!(pixels > 0))
    {
        return 0;
    }
    if (pixels >= TKUI_LAYOUT_MAX_EXTENT)
    {
        return TKUI_LAYOUT_MAX_EXTENT;
    }
    return (int)(pixels + 0.5);
}

/**
 * @brief Selects the internal indent from your own style or layout.
 * @param window Borrowed scale window; not NULL.
 * @param node Borrowed live node with tested settings; not NULL.
 * @return Non-negative offset in physical pixels.
 */
static int layout_padding(const tkui_window *window, const tkui_widget *node)
{
    return tkui_sdl_app_px(window,
                           node->state.style.override_mask & TKUI_STYLE_PADDING
                               ? node->state.style.padding
                               : node->state.layout.padding);
}

/**
 * @brief Compile the coordinate and offset without cropping the negative scroll area.
 * @param origin The symbolic physical coordinate of the canvas.
 * @param offset Sign-based physical shift.
 * @return Coordinate with saturation up to +/-MAX_EXTENT, preserving safe differences int.
 */
static int layout_position(int origin, int offset)
{
    int64_t value = (int64_t)origin + offset;
    return value < -TKUI_LAYOUT_MAX_EXTENT  ? -TKUI_LAYOUT_MAX_EXTENT
           : value > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT
                                            : (int)value;
}

/**
 * @brief Checks whether FILL preserves natural measure within the scroll content.
 * @param node Borrowed measured node, not NULL.
 * @param vertical Zero for horizontal axis, one for vertical axis.
 * @return 1 for the height of the content or the allowed horizontal axis of the nearest
 * ScrollView. The nested viewport retains its own size instead of expanding to the size of its
 * children.
 */
static int layout_scroll_natural(const tkui_widget *node, int vertical)
{
    const tkui_widget *parent;
    if (node->state.kind == TKUI_SCROLL_VIEW)
    {
        return 0;
    }
    for (parent = node->state.parent; parent; parent = parent->state.parent)
    {
        if (parent->state.kind == TKUI_SCROLL_VIEW)
        {
            return vertical || (parent->scroll.axes & 1) != 0;
        }
    }
    return 0;
}

/**
 * @brief Places one axis of the vertical content of the ScrollView without compressing the natural size.
 * @param window Borrowed scale window, not NULL.
 * @param node A modifiable ScrollView with measured children, not NULL.
 * @param vertical Zero allocates widths, one - heights.
 * @return Returns nothing; the content coordinates may be outside the viewport.
 */
static void layout_scroll_arrange(const tkui_window *window, tkui_widget *node, int vertical)
{
    tkui_sdl_app_scroll *scroll = &node->scroll;
    tkui_widget *child;
    tkui_layout_axis_state axis;
    int padding = layout_padding(window, node);
    int gap = tkui_sdl_app_px(window, node->state.layout.gap);
    int bar = tkui_sdl_app_px(window, 14);
    int available, natural, extent;
    int64_t origin;
    scroll->page = node->state.layout_bounds;
    if (scroll->bars & 2)
    {
        scroll->page.right -= bar;
    }
    if (scroll->bars & 1)
    {
        scroll->page.bottom -= bar;
    }
    if (scroll->page.right < scroll->page.left)
    {
        scroll->page.right = scroll->page.left;
    }
    if (scroll->page.bottom < scroll->page.top)
    {
        scroll->page.bottom = scroll->page.top;
    }
    available =
        vertical ? scroll->page.bottom - scroll->page.top : scroll->page.right - scroll->page.left;
    tkui_layout_axis_reset(&axis);
    natural = 0;
    for (child = node->state.first_child; child; child = child->state.next)
    {
        if (!child->state.layout_placed)
        {
            continue;
        }
        extent = vertical ? child->state.desired_h : child->state.desired_w;
        tkui_layout_axis_add(
            &axis,
            extent,
            tkui_layout_item_weight(child->state.layout.grow, child->state.layout.height, 0),
            1);
        if (extent > natural)
        {
            natural = extent;
        }
    }
    if (vertical)
    {
        natural = tkui_layout_axis_extent(&axis, gap);
    }
    natural = tkui_layout_extent_add(natural, 2 * padding);
    if ((!vertical && !(scroll->axes & 1)) || natural < available)
    {
        natural = available;
    }
    if (vertical)
    {
        scroll->height = natural;
    }
    else
    {
        scroll->width = natural;
    }
    available = natural > 2 * padding ? natural - 2 * padding : 0;
    origin = vertical ? (int64_t)scroll->page.top - scroll->visual_y
                      : (int64_t)scroll->page.left - scroll->visual_x;
    tkui_layout_axis_begin(&axis, available, gap, padding);
    for (child = node->state.first_child; child; child = child->state.next)
    {
        int offset = padding;
        int specification = vertical ? child->state.layout.height : child->state.layout.width;
        if (!child->state.layout_placed)
        {
            continue;
        }
        if (vertical)
        {
            extent = tkui_layout_axis_next(
                &axis,
                child->state.desired_h,
                tkui_layout_item_weight(child->state.layout.grow, specification, 0),
                1,
                &offset);
        }
        else
        {
            extent = tkui_layout_cross_size(
                specification >= 0 ? tkui_sdl_app_px(window, specification) : specification,
                child->state.desired_w,
                tkui_sdl_app_px(window, child->state.layout.min_width),
                available,
                0);
        }
        if (vertical)
        {
            child->state.layout_bounds.top = layout_position((int)origin, offset);
            child->state.layout_bounds.bottom =
                layout_position(layout_position((int)origin, offset), extent);
        }
        else
        {
            child->state.layout_bounds.left = layout_position((int)origin, offset);
            child->state.layout_bounds.right =
                layout_position(layout_position((int)origin, offset), extent);
        }
    }
}

/**
 * @brief Tests the mode of custom image size without changing the saved layout.
 * @param node Borrowed active host; not NULL.
 * @return 1 for PictureBox/GIF in AUTO_SIZE, otherwise 0; resources and memory are not affected.
 */
static int layout_intrinsic(const tkui_widget *node)
{
    return (node->state.kind == TKUI_PICTURE_BOX || node->state.kind == TKUI_GIF_ANIMATION) &&
           node->state.picture.size_mode == TKUI_PICTURE_AUTO_SIZE;
}

/**
 * @brief Finds the next preorder node without recursion and external adapter call.
 * @param node Borrowing current node within root; not NULL.
 * @param root Borrowed bypass limit; not NULL.
 * @return The borrowed next node is either NULL; hidden nodes are not skipped.
 */
static tkui_widget *layout_next(tkui_widget *node, const tkui_widget *root)
{
    if (node->state.first_child)
    {
        return node->state.first_child;
    }
    while (node != root && !node->state.next)
    {
        node = node->state.parent;
    }
    return node == root ? NULL : node->state.next;
}

/**
 * @brief Measures the grid paths of already measured children, first single, then combined.
 * @param window Borrowed scale window, not NULL.
 * @param node A live grid with resolved cells, not NULL.
 * @param vertical A non-zero value selects rows, a zero value selects columns.
 * @return Natural axis size with spaces without padding in physical pixels.
 */
static int layout_grid_measure(const tkui_window *window, tkui_widget *node, int vertical)
{
    tkui_grid_axis *axis = vertical ? node->grid->row_tracks : node->grid->column_tracks;
    int count = vertical ? node->grid->rows : node->grid->columns;
    int gap = tkui_sdl_app_px(window, node->state.layout.gap);
    int index, pass;
    tkui_widget *child;
    for (index = 0; index < count; ++index)
    {
        int fixed = axis[index].track.size >= 0 ? axis[index].track.size : 0;
        int minimum = axis[index].track.min_size;
        axis[index].natural = tkui_sdl_app_px(window, fixed > minimum ? fixed : minimum);
        axis[index].size = axis[index].natural;
        axis[index].offset = 0;
    }
    for (pass = 0; pass < 2; ++pass)
    {
        for (child = node->state.first_child; child; child = child->state.next)
        {
            int start = vertical ? child->grid_cell.resolved_row : child->grid_cell.resolved_column;
            int span = !child->grid_cell.explicit_cell ? 1
                       : vertical                      ? child->grid_cell.row_span
                                                       : child->grid_cell.column_span;
            if (child->state.layout_placed && start >= 0 && (span == 1) == (pass == 0))
            {
                tkui_grid_axis_require(axis,
                                       start,
                                       span,
                                       vertical ? child->state.desired_h : child->state.desired_w,
                                       gap);
            }
        }
    }
    return tkui_grid_axis_extent(axis, 0, count, gap, 0);
}

/**
 * @brief Measures one axis of the node after the children, applying the general rules fixed/AUTO/FILL.
 * @param window Borrowed scale window; not NULL.
 * @param node Changeable live node of the UI thread; not NULL.
 * @param vertical Zero for width; one for height after width distribution.
 * @return OK or error of the leaf/Toolbar adapter; incorrect output of leaf gives FORMAT.
 */
tkui_status tkui_sdl_app_measure_axis(const tkui_window *window, tkui_widget *node, int vertical)
{
    tkui_layout_axis_state axis;
    tkui_widget *child;
    int along =
        vertical ? node->state.kind != TKUI_ROW_LAYOUT : node->state.kind == TKUI_ROW_LAYOUT;
    int specification = layout_intrinsic(node) ? TKUI_AUTO
                        : vertical             ? node->state.layout.height
                                               : node->state.layout.width;
    int minimum = tkui_sdl_app_px(
        window, vertical ? node->state.layout.min_height : node->state.layout.min_width);
    int padding = layout_padding(window, node);
    int natural = 0;
    int pane = 0;
    int result;
    if (specification == TKUI_FILL && layout_scroll_natural(node, vertical))
    {
        specification = TKUI_AUTO;
    }
    if (specification == TKUI_FILL && node->state.parent && node->state.parent->grid)
    {
        const tkui_widget *parent = node->state.parent;
        const tkui_grid_axis *tracks =
            vertical ? parent->grid->row_tracks : parent->grid->column_tracks;
        int start = vertical ? node->grid_cell.resolved_row : node->grid_cell.resolved_column;
        int span = !node->grid_cell.explicit_cell ? 1
                   : vertical                     ? node->grid_cell.row_span
                                                  : node->grid_cell.column_span;
        /* FILL inside the AUTO track fills the cell, keeping the natural measure of the content. */
        if (start >= 0 && tkui_grid_axis_has_auto(tracks, start, span))
        {
            specification = TKUI_AUTO;
        }
    }
    if (node->state.kind == TKUI_TAB_VIEW)
    {
        along = 0;
    }
    if (node->state.kind == TKUI_TOOL_BAR)
    {
        /* The height of the horizontal panel is equal to the maximum of commands, not the sum. */
        along = !vertical;
    }
    if (node->state.kind == TKUI_SPLITTER)
    {
        along = vertical == (node->splitter.orientation == TKUI_VERTICAL);
    }
    tkui_layout_axis_reset(&axis);
    for (child = node->state.first_child; child; child = child->state.next)
    {
        int extent = vertical ? child->state.desired_h : child->state.desired_w;
        if (child->state.dead || child->state.kind == TKUI_MENU_FLYOUT)
        {
            continue;
        }
        if (node->state.kind == TKUI_SPLITTER && along && child->state.layout_placed)
        {
            int pane_min = tkui_sdl_app_px(window, node->splitter.min_sizes[pane]);
            if (extent < pane_min)
            {
                extent = pane_min;
            }
        }
        tkui_layout_axis_add(&axis, extent, 0, child->state.layout_placed);
        if (child->state.layout_placed && extent > natural)
        {
            natural = extent;
        }
        ++pane;
    }
    if (along)
    {
        natural = tkui_layout_axis_extent(&axis,
                                          tkui_sdl_app_px(window,
                                                          node->state.kind == TKUI_SPLITTER
                                                              ? node->splitter.thickness
                                                              : node->state.layout.gap));
    }
    if (node->grid)
    {
        natural = layout_grid_measure(window, node, vertical);
    }
    if (node->state.kind == TKUI_TOOL_BAR)
    {
        /* AUTO takes all commands into account until overflow, as in the native panel. */
        if (!vertical)
        {
            tkui_status status = tkui_sdl_app_toolbar_width(window, node, &natural);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        else if (natural < tkui_sdl_app_px(window, 32))
        {
            natural = tkui_sdl_app_px(window, 32);
        }
    }
    if (node->measure && node->state.layout_placed && specification == TKUI_AUTO)
    {
        int available =
            node->state.layout_bounds.right - node->state.layout_bounds.left - 2 * padding;
        tkui_status status = node->measure(node,
                                           vertical ? (available > 0 ? available : 0) : -1,
                                           vertical,
                                           &natural,
                                           node->measure_context);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (natural < 0 || natural > TKUI_LAYOUT_MAX_EXTENT)
        {
            return TKUI_ERROR_FORMAT;
        }
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (node->tab)
    {
        tkui_status status = tkui_sdl_app_tab_extent(node, vertical, natural, &natural);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    else
#endif
    {
        natural = tkui_layout_extent_add(natural, 2 * padding);
    }
    result = specification >= 0           ? tkui_sdl_app_px(window, specification)
             : specification == TKUI_AUTO ? natural
                                          : 0;
    if (result < minimum)
    {
        result = minimum;
    }
    if (!node->state.layout_placed)
    {
        result = 0;
    }
    if (vertical)
    {
        node->state.desired_h = result;
    }
    else
    {
        node->state.desired_w = result;
    }
    return TKUI_OK;
}

/**
 * @brief Measures the given axis of the entire tree in postorder with a constant stack volume.
 * @param window Borrowed scale window; not NULL.
 * @param root The modifiable root of the UI thread tree; not NULL.
 * @param vertical Zero for natural latitudes, one for heights on the assigned width.
 * @return OK or first adapter error; no other nodes after the error are measured.
 */
static tkui_status layout_measure_tree(const tkui_window *window, tkui_widget *root, int vertical)
{
    tkui_widget *node = root;
    while (node)
    {
        if (node->state.first_child)
        {
            node = node->state.first_child;
            continue;
        }
        while (node)
        {
            tkui_status status = tkui_sdl_app_measure_axis(window, node, vertical);
            if (status != TKUI_OK)
            {
                return status;
            }
            if (node == root)
            {
                node = NULL;
                break;
            }
            if (node->state.next)
            {
                node = node->state.next;
                break;
            }
            node = node->state.parent;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Places one axis of immediate children of common arithmetic functions.
 * @param window Borrowed scale window; not NULL.
 * @param node A modifiable live node with its own axis already assigned; not NULL.
 * @param vertical Zero distributes widths, one distributes heights after measuring the transfers.
 * @return Nothing returned; Toolbar clip commands, other minimums are not collapsed.
 * @note In Grid/Form, AUTO preserves the natural size of the child; FILL fills the cell.
 */
static void layout_arrange(const tkui_window *window, tkui_widget *node, int vertical)
{
    tkui_layout_axis_state axis;
    tkui_widget *child;
    int along =
        vertical ? node->state.kind != TKUI_ROW_LAYOUT : node->state.kind == TKUI_ROW_LAYOUT;
    int padding = layout_padding(window, node);
    int gap = tkui_sdl_app_px(window, node->state.layout.gap);
    int origin = vertical ? node->state.layout_bounds.top : node->state.layout_bounds.left;
    int end = vertical ? node->state.layout_bounds.bottom : node->state.layout_bounds.right;
    int available = end - origin - 2 * padding;
    if (node->state.kind == TKUI_TOOL_BAR)
    {
        tkui_sdl_app_toolbar_arrange(window, node, vertical);
        return;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (node->tab)
    {
        tkui_core_rect content;
        if (tkui_sdl_app_tab_content(node, &node->state.layout_bounds, &content) == TKUI_OK)
        {
            for (child = node->state.first_child; child; child = child->state.next)
            {
                if (child->state.layout_placed)
                {
                    if (vertical)
                    {
                        child->state.layout_bounds.top = content.top;
                        child->state.layout_bounds.bottom = content.bottom;
                    }
                    else
                    {
                        child->state.layout_bounds.left = content.left;
                        child->state.layout_bounds.right = content.right;
                    }
                }
            }
        }
        return;
    }
#endif
    if (node->state.kind == TKUI_SCROLL_VIEW)
    {
        layout_scroll_arrange(window, node, vertical);
        return;
    }
    if (node->state.kind == TKUI_LIST_VIEW || node->state.kind == TKUI_TREE_VIEW)
    {
        /* The inline field is placed on the prepared list/tree snapshot above the rows. */
        return;
    }
    if (node->state.kind == TKUI_SPLITTER)
    {
        tkui_splitter_layout layout;
        tkui_widget *panes[2];
        int index;
        if (tkui_sdl_app_splitter_metrics(node, window, &layout, panes) == TKUI_OK)
        {
            for (index = 0; index < 2; ++index)
            {
                if (panes[index] && panes[index]->state.layout_placed)
                {
                    if (vertical)
                    {
                        panes[index]->state.layout_bounds.top = layout.panes[index].top;
                        panes[index]->state.layout_bounds.bottom = layout.panes[index].bottom;
                    }
                    else
                    {
                        panes[index]->state.layout_bounds.left = layout.panes[index].left;
                        panes[index]->state.layout_bounds.right = layout.panes[index].right;
                    }
                }
            }
        }
        return;
    }
    if (node->grid)
    {
        tkui_grid_axis *tracks = vertical ? node->grid->row_tracks : node->grid->column_tracks;
        tkui_grid_axis_allocate(tracks,
                                vertical ? node->grid->rows : node->grid->columns,
                                available > 0 ? available : 0,
                                gap);
        for (child = node->state.first_child; child; child = child->state.next)
        {
            int start = vertical ? child->grid_cell.resolved_row : child->grid_cell.resolved_column;
            int span = !child->grid_cell.explicit_cell ? 1
                       : vertical                      ? child->grid_cell.row_span
                                                       : child->grid_cell.column_span;
            int specification = vertical ? child->state.layout.height : child->state.layout.width;
            int natural = vertical ? child->state.desired_h : child->state.desired_w;
            int minimum = tkui_sdl_app_px(
                window, vertical ? child->state.layout.min_height : child->state.layout.min_width);
            int cell, extent, offset;
            if (!child->state.layout_placed || start < 0)
            {
                continue;
            }
            cell = tkui_grid_axis_extent(tracks, start, span, gap, 1);
            extent = tkui_layout_cross_size(
                specification >= 0 ? tkui_sdl_app_px(window, specification) : specification,
                natural,
                minimum,
                cell,
                /* The grid AUTO is different from the Row/Column stretch. */
                specification == TKUI_AUTO || layout_intrinsic(child));
            if (extent > cell)
            {
                extent = cell;
            }
            /* The shape centers the low field vertically without extending it beyond the cell. */
            offset = layout_position(origin, padding);
            offset = layout_position(offset, tracks[start].offset);
            if (vertical)
            {
                offset = layout_position(offset, (cell - extent) / 2);
                child->state.layout_bounds.top = offset;
                child->state.layout_bounds.bottom = layout_position(offset, extent);
            }
            else
            {
                child->state.layout_bounds.left = offset;
                child->state.layout_bounds.right = layout_position(offset, extent);
            }
        }
        return;
    }
    tkui_layout_axis_reset(&axis);
    for (child = node->state.first_child; child; child = child->state.next)
    {
        int specification = vertical ? child->state.layout.height : child->state.layout.width;
        tkui_layout_axis_add(&axis,
                             vertical ? child->state.desired_h : child->state.desired_w,
                             tkui_layout_item_weight(
                                 child->state.layout.grow, specification, layout_intrinsic(child)),
                             child->state.layout_placed);
    }
    tkui_layout_axis_begin(&axis, available, gap, padding);
    for (child = node->state.first_child; child; child = child->state.next)
    {
        int specification = vertical ? child->state.layout.height : child->state.layout.width;
        int natural = vertical ? child->state.desired_h : child->state.desired_w;
        int minimum = tkui_sdl_app_px(
            window, vertical ? child->state.layout.min_height : child->state.layout.min_width);
        int offset = padding;
        int extent;
        if (along)
        {
            extent = tkui_layout_axis_next(&axis,
                                           natural,
                                           tkui_layout_item_weight(child->state.layout.grow,
                                                                   specification,
                                                                   layout_intrinsic(child)),
                                           child->state.layout_placed,
                                           &offset);
        }
        else
        {
            extent = tkui_layout_cross_size(
                specification >= 0 ? tkui_sdl_app_px(window, specification) : specification,
                natural,
                minimum,
                available,
                layout_intrinsic(child));
        }
        if (child->state.layout_placed)
        {
            int start = layout_position(origin, offset);
            if (vertical)
            {
                child->state.layout_bounds.top = start;
                child->state.layout_bounds.bottom = layout_position(start, extent);
            }
            else
            {
                child->state.layout_bounds.left = start;
                child->state.layout_bounds.right = layout_position(start, extent);
            }
        }
    }
}

/**
 * @brief Places the root of the window in the entire client area and recalculates its contents.
 * @param window Borrowed live UI thread window with confirmed size and tree; not NULL.
 * @return OK for empty window and on success either measurement or placement error.
 */
tkui_status tkui_sdl_app_layout(tkui_window *window)
{
    tkui_widget *root = window->state.first_child;
    if (!root)
    {
        return TKUI_OK;
    }
    window->state.layout_bounds.left = 0;
    window->state.layout_bounds.top = 0;
    window->state.layout_bounds.right = window->size.pixel_width;
    window->state.layout_bounds.bottom = window->size.pixel_height;
    window->state.layout_placed = 1;
    root->state.layout_bounds = window->state.layout_bounds;
    return tkui_sdl_app_layout_branch(window, root);
}

/**
 * @brief Measures and places the subtree within the physical boundaries already assigned to the root.
 * @param window Borrowed live UI thread window with confirmed scale, not NULL.
 * @param root The borrowed child node of the window or its child is not NULL. The parent has set the boundaries.
 * @return OK or error of measurement or placement. If it fails, reset or re-layout is required.
 */
tkui_status tkui_sdl_app_layout_branch(tkui_window *window, tkui_widget *root)
{
    tkui_widget *node;
    int vertical, pass, maximum_passes = 1;
    for (node = root; node; node = layout_next(node, root))
    {
        if (node->state.kind == TKUI_SCROLL_VIEW)
        {
            node->scroll.bars = 0;
            maximum_passes += 2;
        }
        if (node->grid && !tkui_sdl_app_grid_resolve(node, 0))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        /* The parent of the root may be outside the branch. Its location is already known. */
        node->state.layout_placed = node->state.kind != TKUI_MENU_FLYOUT && node->state.visible &&
                                    tkui_sdl_app_tab_page_active(node) &&
                                    node->state.parent->state.layout_placed;
    }
    /* Each strip is added once; nested viewports may require new passes. */
    for (pass = 0; pass < maximum_passes; ++pass)
    {
        int changed = 0;
        for (vertical = 0; vertical < 2; ++vertical)
        {
            tkui_status status = layout_measure_tree(window, root, vertical);
            if (status != TKUI_OK)
            {
                return status;
            }
            for (node = root; node; node = layout_next(node, root))
            {
                if (node->state.layout_placed)
                {
                    layout_arrange(window, node, vertical);
                }
            }
        }
        for (node = root; node; node = layout_next(node, root))
        {
            if (node->state.kind == TKUI_SCROLL_VIEW && node->state.layout_placed)
            {
                int bars = node->scroll.bars;
                if (tkui_sdl_app_scroll_limit(node, 0))
                {
                    node->scroll.bars |= 1;
                }
                if (tkui_sdl_app_scroll_limit(node, 1))
                {
                    node->scroll.bars |= 2;
                }
                changed |= bars != node->scroll.bars;
            }
        }
        if (!changed)
        {
            break;
        }
    }
    for (node = root; node; node = layout_next(node, root))
    {
        if (node->state.kind == TKUI_SCROLL_VIEW && node->state.layout_placed)
        {
            int limit_x = tkui_sdl_app_scroll_limit(node, 0);
            int limit_y = tkui_sdl_app_scroll_limit(node, 1);
            if (node->scroll.x > limit_x)
            {
                node->scroll.x = limit_x;
            }
            if (node->scroll.y > limit_y)
            {
                node->scroll.y = limit_y;
            }
            if (node->scroll.visual_x > limit_x)
            {
                node->scroll.visual_x = limit_x;
            }
            if (node->scroll.visual_y > limit_y)
            {
                node->scroll.visual_y = limit_y;
            }
            if (node->scroll.motion_x.target != node->scroll.x)
            {
                node->scroll.motion_x.from = node->scroll.motion_x.target = node->scroll.x;
                node->scroll.motion_x.duration = 0;
                node->scroll.visual_x = node->scroll.x;
            }
            if (node->scroll.motion_y.target != node->scroll.y)
            {
                node->scroll.motion_y.from = node->scroll.motion_y.target = node->scroll.y;
                node->scroll.motion_y.duration = 0;
                node->scroll.visual_y = node->scroll.y;
            }
        }
    }
    /* The final position constraint does not change the measure; update the coordinates without a new measure. */
    for (vertical = 0; vertical < 2; ++vertical)
    {
        for (node = root; node; node = layout_next(node, root))
        {
            if (node->state.layout_placed)
            {
                layout_arrange(window, node, vertical);
            }
        }
    }
    return TKUI_OK;
}
