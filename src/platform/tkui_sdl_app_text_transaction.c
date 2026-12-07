/** @file tkui_sdl_app_text_transaction.c @brief Atomic layout of a mixed text tree. */
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_text_internal.h"

/** @brief Geometry and scroll channels from the test measure/arrange; node references borrowed. */
typedef struct text_geometry
{
    tkui_widget *node;
    tkui_core_rect bounds;
    int width, height, placed, pending;
    tkui_sdl_app_scroll scroll;
    tkui_tool_bar_state
        tool_bar; /**< The test layout changes the hidden/count/signature panels and children. */
} text_geometry;

/**
 * @brief Atomically places the subtree. If its measure has changed for the parent, places the window.
 * @param window Borrowing UI thread window outside of update-package under lifetime/SDK guard, not NULL.
 * @param root The window or the placed root of the modifiable branch of this window is not NULL.
 * @param dirty Optional physical boundary exit for redrawing after success.
 * @return OK or error with previous resources and boundaries. The properties are reverted by the calling code.
 */
tkui_status tkui_sdl_app_text_relayout_region(tkui_window *window,
                                              tkui_widget *root,
                                              tkui_core_rect *dirty)
{
    tkui_app *app = window->state.app;
    tkui_widget *node;
    text_geometry *geometry;
    size_t count = 0, index = 0;
    tkui_status status;
    int resize_parent = 0;
    if (window->state.update_depth)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* The full layout first tests the width without the scroll bar. In this width the shifts can
       change even if the panels were the same height with the old bar. A fixed height container
       stops the shifts from affecting the external scroll. */
    for (node = root; node != window && node->state.layout.height < 0; node = node->state.parent)
    {
        tkui_widget *parent = node->state.parent;
        if (parent->state.kind == TKUI_SCROLL_VIEW && (parent->scroll.bars & 2))
        {
            root = parent;
        }
    }
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (count >= SIZE_MAX / sizeof(*geometry))
        {
            return TKUI_ERROR_MEMORY;
        }
        ++count;
    }
    geometry = (text_geometry *)tkui_alloc(count * sizeof(*geometry));
    if (!geometry)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        text_geometry *item = &geometry[index++];
        item->node = node;
        item->bounds = node->state.layout_bounds;
        item->width = node->state.desired_w;
        item->height = node->state.desired_h;
        item->placed = node->state.layout_placed;
        item->pending = node->state.layout_pending;
        item->scroll = node->scroll;
        item->tool_bar = node->state.tool_bar;
    }
    status = tkui_sdl_app_text_stage(root, &app->state.effective_theme, app->state.high_contrast);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_text_layout(root);
        /* For example, moving lines in a narrowed panel can increase the height of the AUTO separator. */
        resize_parent = status == TKUI_OK && root != window &&
                        (geometry[0].width != root->state.desired_w ||
                         geometry[0].height != root->state.desired_h);
    }
    if (status == TKUI_OK && !resize_parent)
    {
        status = tkui_sdl_app_menu_cancel_branch(window);
    }
    tkui_sdl_app_text_finish(root, status == TKUI_OK && !resize_parent);
    if (status != TKUI_OK || resize_parent)
    {
        /* Old captions have not been rearranged: resetting does not require memory or re-layout. */
        for (index = 0; index < count; ++index)
        {
            tkui_widget_state *state = &geometry[index].node->state;
            state->layout_bounds = geometry[index].bounds;
            state->desired_w = geometry[index].width;
            state->desired_h = geometry[index].height;
            state->layout_placed = geometry[index].placed;
            state->layout_pending = geometry[index].pending;
            geometry[index].node->scroll = geometry[index].scroll;
            state->tool_bar = geometry[index].tool_bar;
        }
    }
    tkui_free(geometry);
    if (resize_parent)
    {
        /* Test resources removed: the next pass can safely include adjacent branches. */
        return tkui_sdl_app_text_relayout_region(window, window, dirty);
    }
    if (status == TKUI_OK && dirty)
    {
        *dirty = root->state.layout_bounds;
    }
    return status;
}

/**
 * @brief Publish text resources and geometry of the entire window in one change.
 * @param window Borrowing UI thread window outside of update-package under lifetime/SDK guard, not NULL.
 * @return OK or a preparation error with the restore of the previous resources and boundaries.
 */
tkui_status tkui_sdl_app_text_relayout_atomic(tkui_window *window)
{
    return tkui_sdl_app_text_relayout_region(window, window, NULL);
}
