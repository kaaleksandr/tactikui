/** @file tkui_hit.c @brief Selecting the top pointer receiver and safely scaling the point. */
#include "tkui_hit.h"
#include <float.h>
#include <stddef.h>

/**
 * @brief Checks semi-open boundaries without deductions that can overflow int32_t.
 * @param rect Borrowed rectangle or NULL.
 * @param x The X coordinate in physical pixels of the same system.
 * @param y The Y coordinate in physical pixels of the same system.
 * @return 1 on hit; NULL, empty, or inverted rectangle returns 0.
 */
int tkui_core_rect_contains(const tkui_core_rect *rect, int32_t x, int32_t y)
{
    return rect && x >= rect->left && x < rect->right && y >= rect->top && y < rect->bottom;
}

/**
 * @brief Rounds the final value downwards, limiting the range of coordinates.
 * @param value The final double value derived from the tested float and window sizes.
 * @return Rounded down coordinate or nearest limit of int32_t when out of range.
 */
static int32_t tkui_hit_floor_coordinate(double value)
{
    int32_t result;
    if (value <= (double)INT32_MIN)
    {
        return INT32_MIN;
    }
    if (value >= (double)INT32_MAX)
    {
        return INT32_MAX;
    }
    /* After the constraint, the addition is defined; only the negative fraction needs to be corrected. */
    result = (int32_t)value;
    if ((double)result > value)
    {
        --result;
    }
    return result;
}

/**
 * @brief Scales the point to double, excluding the undefined float to int conversion.
 * @param x The end X coordinate in window units; negative values are allowed.
 * @param y The Y end coordinate in units of the window; negative values are allowed.
 * @param width The positive width of the window in input units.
 * @param height The positive height of the window in input units.
 * @param pixel_width Positive framebuffer width in physical pixels.
 * @param pixel_height Positive framebuffer height in physical pixels.
 * @param pixel_x Required output X, different from pixel_y.
 * @param pixel_y Required output Y, different from pixel_x.
 * @return 1 for success; 0 for failure with both outputs saved.
 */
int tkui_core_point_to_pixels(float x,
                              float y,
                              int width,
                              int height,
                              int pixel_width,
                              int pixel_height,
                              int32_t *pixel_x,
                              int32_t *pixel_y)
{
    int32_t mapped_x, mapped_y;
    if (!pixel_x || !pixel_y || pixel_x == pixel_y || width <= 0 || height <= 0 ||
        pixel_width <= 0 || pixel_height <= 0 || !(x >= -FLT_MAX && x <= FLT_MAX) ||
        !(y >= -FLT_MAX && y <= FLT_MAX))
    {
        return 0;
    }
    /* float * positive int is placed in double even with extreme arguments. */
    mapped_x = tkui_hit_floor_coordinate((double)x * (double)pixel_width / (double)width);
    mapped_y = tkui_hit_floor_coordinate((double)y * (double)pixel_height / (double)height);
    *pixel_x = mapped_x;
    *pixel_y = mapped_y;
    return 1;
}

/**
 * @brief Moves to the next branch without reading the children of the excluded node.
 * @param tree A valid borrowed adapter with read; not NULL.
 * @param node The active current node within the root; not NULL.
 * @param root The valid limiting root; not NULL.
 * @return Borrowing the next neighbor of the parent/node or NULL at the end of the range.
 */
static const void *tkui_hit_next_branch(const tkui_core_tree *tree,
                                        const void *node,
                                        const void *root)
{
    while (node != root)
    {
        tkui_core_tree_state state;
        tree->read(node, &state, tree->context);
        if (state.links.next)
        {
            return state.links.next;
        }
        node = state.links.parent;
        if (!node)
        {
            return NULL;
        }
    }
    return NULL;
}

/**
 * @brief Bypass geometry in drawing order and retains the last unclosed target.
 * @param tree Borrowed invariant acyclic adapter with read; not NULL.
 * @param root The root of the range is either NULL.
 * @param x The X coordinate in physical pixels of the window.
 * @param y The Y coordinate in physical pixels of the window.
 * @param read A mandatory geometry adapter; does not trigger events or change the tree.
 * @param context Borrowing data read, NULL permission is set by the adapter.
 * @return The borrowed top target is either NULL; memory and focus remain unchanged.
 */
void *tkui_core_hit_find(const tkui_core_tree *tree,
                         const void *root,
                         int32_t x,
                         int32_t y,
                         tkui_core_hit_read_fn read,
                         void *context)
{
    const void *node = root;
    const void *target = NULL;
    if (!tree || !tree->read || !root || !read)
    {
        return NULL;
    }
    while (node)
    {
        tkui_core_hit_state state;
        read(node, &state, context);
        if (state.alive && state.visible)
        {
            if (tkui_core_rect_contains(&state.bounds, x, y) &&
                tkui_core_rect_contains(&state.clip, x, y))
            {
                if (state.blocks_input)
                {
                    target = NULL;
                }
                if (state.enabled && state.target)
                {
                    target = node;
                }
            }
            if (state.enabled)
            {
                node = tkui_core_tree_next(tree, node, root);
                continue;
            }
        }
        /* A disconnected top node blocks the hit, but does not return its descendants. */
        node = tkui_hit_next_branch(tree, node, root);
    }
    return (void *)target;
}
