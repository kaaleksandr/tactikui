/**
 * @file tkui_hit.h
 * @brief Pointer geometry and input recipient selection without window system.
 */
#ifndef TACTIK_CORE_HIT_H
#define TACTIK_CORE_HIT_H

#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief A snapshot of the actual node geometry in the top-level window physical coordinates.
 * @note clip already takes into account ancestor cutoffs and scroll. The layout_bounds
 * boundaries of the unfinished path do not become actual geometry automatically. Flags can be
 * local: inaccessible branches within the root are skipped entirely. The limitations of
 * ancestors above root must be taken into account by the backend.
 */
typedef struct tkui_core_hit_state
{
    tkui_core_rect bounds, clip;
    int alive, visible, enabled;
    int target;       /**< The node can receive input when enabled; the container can have zero. */
    int blocks_input; /**< Hits close earlier targets, even if disabled. */
} tkui_core_hit_state;

/**
 * @brief Reads geometry and hit rules without user events and tree changes.
 * @param node The active node from the tree; not NULL, borrowed until returned.
 * @param state Required output of all fields of the snapshot; the index is not saved.
 * @param context Borrowing backend data; NULL validity is determined by the adapter.
 * @return It does not return anything; it does not allocate memory, or change the focus or order of nodes.
 */
typedef void (*tkui_core_hit_read_fn)(const void *node, tkui_core_hit_state *state, void *context);

/**
 * @brief Checks for hits with left/top edges on and right/bottom edges off.
 * @param rect The borrowed rectangle in physical pixels or NULL.
 * @param x Horizontal coordinate of a point in the same system, negative values are allowed.
 * @param y Vertical coordinate of a point in the same system, negative values are allowed.
 * @return 1 inside a non-empty rectangle, otherwise 0; inverted borders are considered empty.
 */
int tkui_core_rect_contains(const tkui_core_rect *rect, int32_t x, int32_t y);

/**
 * @brief Converts the SDL window coordinates to framebuffer pixels without dependence on SDL and libm.
 * @param x The final horizontal coordinate of the window; may be outside its boundaries when captured.
 * @param y The vertical end coordinate of the window; may be outside its borders when captured.
 * @param width Positive width of the window in the input coordinates.
 * @param height Positive height of the window in the input coordinates.
 * @param pixel_width Positive framebuffer width in physical pixels.
 * @param pixel_height Positive framebuffer height in physical pixels.
 * @param pixel_x Required horizontal coordinate output; different from pixel_y.
 * @param pixel_y Required vertical coordinate output; different from pixel_x.
 * @return 1 on success; rounds down, saturates with int32_t, and saves the sign outside the
 * window. Zero on NaN/Infinity, size, or pointer error; both outputs are saved on failure.
 */
int tkui_core_point_to_pixels(float x,
                              float y,
                              int width,
                              int height,
                              int pixel_width,
                              int pixel_height,
                              int32_t *pixel_x,
                              int32_t *pixel_y);

/**
 * @brief Selects the top pointer target in a non-changeable tree without recursion and allocations.
 * @param tree Borrowed acyclic tree adapter with read; not NULL.
 * @param root The valid root of the range or NULL for an empty range.
 * @param x Horizontal coordinate in physical pixels of the window.
 * @param y The vertical coordinate in physical pixels of the window.
 * @param read Required adapter of actual geometry and impact rules.
 * @param context Borrowing data read; NULL validity is determined by the backend.
 * @return Borrowed target or NULL if target is missing/blocked or arguments are invalid.
 * @note The order of overlapping is preorder: children over parent, late neighbors and their
 * subtrees over early ones. The last allowed target wins. Hitting blocks_input drops the lower
 * target even with disabled; enabled+target assigns a new one. Dead/hidden branches are not
 * involved; a disabled node can block, but its children are skipped. target == 0 does not
 * prohibit bypassing of available children. clip applies to the target of the node itself;
 * effective clipping of each child is provided by the backend.
 */
void *tkui_core_hit_find(const tkui_core_tree *tree,
                         const void *root,
                         int32_t x,
                         int32_t y,
                         tkui_core_hit_read_fn read,
                         void *context);

#ifdef __cplusplus
}
#endif

#endif
