/**
 * @file test_hit_core.c
 * @brief Checks the recipient selection, cut-off and pointer coordinates without windows and display.
 */
#include "../../src/core/tkui_hit.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/** @brief Minimal backend tree with actual geometry, independent of layout. */
typedef struct hit_node
{
    struct hit_node *parent, *first, *last, *next;
    tkui_core_hit_state hit;
    size_t reads;
} hit_node;

static int failures;

/**
 * @brief Record the invariant violation and continue the remaining checks.
 * @param condition Nonzero on success.
 * @param message Borrowed diagnostic string with zero; not NULL.
 * @return No return value. Increments failures on error.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Reads the logical connections of the test backend.
 * @param value A valid borrowed hit_node; not NULL.
 * @param state Required output of all fields of the image.
 * @param context Not used; assume NULL.
 * @return Does not return anything; does not change the tree or geometry.
 */
static void read_tree(const void *value, tkui_core_tree_state *state, void *context)
{
    const hit_node *node = (const hit_node *)value;
    (void)context;
    state->links.parent = node->parent;
    state->links.first_child = node->first;
    state->links.last_child = node->last;
    state->links.next = node->next;
    state->id = 1;
    state->alive = node->hit.alive;
    state->visible = node->hit.visible;
    state->enabled = node->hit.enabled;
}

/**
 * @brief Applies links when preparing an independent test tree.
 * @param value Modified valid hit_node; not NULL.
 * @param links A snapshot of newly borrowed links is required.
 * @param context Not used; assume NULL.
 * @return Returns nothing; geometry and local flags are not changed.
 */
static void write_tree(void *value, const tkui_core_tree_links *links, void *context)
{
    hit_node *node = (hit_node *)value;
    (void)context;
    node->parent = (hit_node *)links->parent;
    node->first = (hit_node *)links->first_child;
    node->last = (hit_node *)links->last_child;
    node->next = (hit_node *)links->next;
}

/**
 * @brief Reads the actual geometry and counts the adapter calls.
 * @param value A valid borrowed hit_node; not NULL.
 * @param state Required output of all geometry fields and input rules.
 * @param context Not used; assume NULL.
 * @return It returns nothing; only the diagnostic reads counter changes.
 */
static void read_hit(const void *value, tkui_core_hit_state *state, void *context)
{
    hit_node *node = (hit_node *)value;
    (void)context;
    *state = node->hit;
    ++node->reads;
}

/** @brief The adapter uses the actual test node links without a second tree. */
static const tkui_core_tree tree = { read_tree, write_tree, NULL };

/**
 * @brief Prepares an accessible target with the specified geometry and the same effective clip.
 * @param left The left enabled border in physical pixels of the window.
 * @param top The upper enabled border in physical pixels of the window.
 * @param right The right excluded border in physical pixels of the window.
 * @param bottom The lower excluded limit in physical pixels of the window.
 * @return A node without ties that blocks lower targets when hit.
 */
static hit_node make_node(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    hit_node node = { 0 };
    node.hit.bounds.left = left;
    node.hit.bounds.top = top;
    node.hit.bounds.right = right;
    node.hit.bounds.bottom = bottom;
    node.hit.clip = node.hit.bounds;
    node.hit.alive = 1;
    node.hit.visible = 1;
    node.hit.enabled = 1;
    node.hit.target = 1;
    node.hit.blocks_input = 1;
    return node;
}

/**
 * @brief Checks for semi-open edges, empty areas and int32_t edge coordinates.
 * @return Returns nothing; errors are written through require.
 */
static void test_rectangles(void)
{
    tkui_core_rect rect = { -10, -20, 30, 40 };
    tkui_core_rect extreme = { INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX };
    require(tkui_core_rect_contains(&rect, -10, -20), "left and top edges are included");
    require(tkui_core_rect_contains(&rect, 29, 39), "last pixel lies inside");
    require(!tkui_core_rect_contains(&rect, 30, 0) && !tkui_core_rect_contains(&rect, 0, 40),
            "right and bottom edges are excluded");
    require(!tkui_core_rect_contains(&rect, -11, 0) && !tkui_core_rect_contains(&rect, 0, -21),
            "negative points outside are rejected");
    require(tkui_core_rect_contains(&extreme, INT32_MIN, INT32_MIN) &&
                !tkui_core_rect_contains(&extreme, INT32_MAX, 0),
            "extreme bounds require no overflowing subtraction");
    rect.right = rect.left;
    require(!tkui_core_rect_contains(&rect, -10, 0), "zero width is empty");
    rect.right = rect.left - 1;
    require(!tkui_core_rect_contains(&rect, -10, 0), "reversed width is empty");
    rect.right = 30;
    rect.bottom = rect.top;
    require(!tkui_core_rect_contains(&rect, 0, -20), "zero height is empty");
    require(!tkui_core_rect_contains(NULL, 0, 0), "null rectangle is empty");
}

/**
 * @brief Checks the scaling of both axes, floor outside the window and atomicity errors.
 * @return Returns nothing; does not require libm when linking.
 */
static void test_coordinate_mapping(void)
{
    int32_t x = 17, y = 23;
    require(tkui_core_point_to_pixels(4.5f, 3.75f, 10, 10, 20, 40, &x, &y) && x == 9 && y == 15,
            "framebuffer ratio is independent for both axes");
    require(tkui_core_point_to_pixels(-0.25f, -1.25f, 10, 10, 20, 20, &x, &y) && x == -1 && y == -3,
            "negative fractional capture coordinates round down");
    require(tkui_core_point_to_pixels(10.0f, 11.0f, 10, 10, 20, 20, &x, &y) && x == 20 && y == 22,
            "outside coordinates are not clamped to the client area");
    require(tkui_core_point_to_pixels(-0.0f, 0.0f, INT_MAX, INT_MAX, 1, 1, &x, &y) && x == 0 &&
                y == 0,
            "zero is stable at extreme scale ratios");
    require(tkui_core_point_to_pixels(FLT_MAX, -FLT_MAX, 1, 1, INT_MAX, INT_MAX, &x, &y) &&
                x == INT32_MAX && y == INT32_MIN,
            "finite extremes saturate before integer conversion");
    x = 17;
    y = 23;
    require(!tkui_core_point_to_pixels(NAN, 1.0f, 10, 10, 20, 20, &x, &y) &&
                !tkui_core_point_to_pixels(1.0f, INFINITY, 10, 10, 20, 20, &x, &y) &&
                !tkui_core_point_to_pixels(-INFINITY, 1.0f, 10, 10, 20, 20, &x, &y),
            "NaN and infinities are rejected");
    require(!tkui_core_point_to_pixels(1, 1, 0, 10, 20, 20, &x, &y) &&
                !tkui_core_point_to_pixels(1, 1, 10, -1, 20, 20, &x, &y) &&
                !tkui_core_point_to_pixels(1, 1, 10, 10, -1, 20, &x, &y) &&
                !tkui_core_point_to_pixels(1, 1, 10, 10, 20, 0, &x, &y),
            "nonpositive logical and pixel sizes are rejected");
    require(!tkui_core_point_to_pixels(1, 1, 10, 10, 20, 20, &x, NULL) &&
                !tkui_core_point_to_pixels(1, 1, 10, 10, 20, 20, NULL, &y) &&
                !tkui_core_point_to_pixels(1, 1, 10, 10, 20, 20, &x, &x),
            "missing and aliased outputs are rejected");
    require(x == 17 && y == 23, "invalid mapping preserves both outputs");
}

/**
 * @brief Checks branch overlay, transparent containers, and disabled target lock.
 * @return Returns nothing; the tree consists of borrowed stack nodes.
 */
static void test_stacking_and_flags(void)
{
    hit_node root = make_node(0, 0, 100, 100);
    hit_node lower = make_node(0, 0, 100, 100);
    hit_node group = make_node(10, 10, 80, 80);
    hit_node child = make_node(20, 20, 60, 60);
    hit_node upper = make_node(30, 30, 70, 70);
    root.hit.target = root.hit.blocks_input = 0;
    group.hit.target = group.hit.blocks_input = 0;
    require(tkui_core_tree_append(&tree, &root, &lower) &&
                tkui_core_tree_append(&tree, &root, &group) &&
                tkui_core_tree_append(&tree, &group, &child) &&
                tkui_core_tree_append(&tree, &root, &upper),
            "prepare overlapping tree");
    require(tkui_core_hit_find(&tree, &root, 25, 25, read_hit, NULL) == &child,
            "descendant lies over an earlier sibling");
    require(tkui_core_hit_find(&tree, &root, 40, 40, read_hit, NULL) == &upper,
            "later sibling lies over the earlier sibling subtree");
    upper.hit.target = upper.hit.blocks_input = 0;
    require(tkui_core_hit_find(&tree, &root, 40, 40, read_hit, NULL) == &child,
            "explicitly transparent overlay preserves lower target");
    upper.hit.blocks_input = 1;
    require(!tkui_core_hit_find(&tree, &root, 40, 40, read_hit, NULL),
            "non-target overlay can block lower targets");
    upper.hit.target = 1;
    upper.hit.enabled = 0;
    require(!tkui_core_hit_find(&tree, &root, 40, 40, read_hit, NULL),
            "disabled upper control prevents click-through");
    upper.hit.blocks_input = 0;
    require(tkui_core_hit_find(&tree, &root, 40, 40, read_hit, NULL) == &child,
            "disabled overlay passes through only when explicitly configured");
    group.hit.visible = 0;
    child.reads = 0;
    require(tkui_core_hit_find(&tree, &root, 25, 25, read_hit, NULL) == &lower && !child.reads,
            "hidden branch skips descendant geometry");
    group.hit.visible = 1;
    group.hit.alive = 0;
    require(tkui_core_hit_find(&tree, &root, 25, 25, read_hit, NULL) == &lower && !child.reads,
            "dead branch skips descendant geometry");
    group.hit.alive = 1;
    group.hit.enabled = 0;
    group.hit.blocks_input = 1;
    require(!tkui_core_hit_find(&tree, &root, 25, 25, read_hit, NULL) && !child.reads,
            "disabled container blocks but does not expose a locally enabled child");
    group.hit.enabled = 1;
    require(tkui_core_hit_find(&tree, &group, 40, 40, read_hit, NULL) == &child,
            "scope stops before outside siblings");
    require(!tkui_core_hit_find(&tree, &root, 100, 40, read_hit, NULL),
            "right edge lies outside every target");
    require(!tkui_core_hit_find(NULL, &root, 40, 40, read_hit, NULL) &&
                !tkui_core_hit_find(&tree, NULL, 40, 40, read_hit, NULL) &&
                !tkui_core_hit_find(&tree, &root, 40, 40, NULL, NULL),
            "missing hit-test arguments return no target");
}

/**
 * @brief Checks the effective clip separately from the geometry and support for the out-of-order parent child.
 * @return Returns nothing; the geometry after scrolling is set by the test backend.
 */
static void test_clipping_and_actual_bounds(void)
{
    hit_node root = make_node(0, 0, 100, 100);
    hit_node lower = make_node(0, 0, 100, 100);
    hit_node group = make_node(10, 10, 15, 15);
    hit_node child = make_node(-10, -10, 60, 60);
    root.hit.target = root.hit.blocks_input = 0;
    group.hit.target = group.hit.blocks_input = 0;
    child.hit.clip.left = child.hit.clip.top = 20;
    child.hit.clip.right = child.hit.clip.bottom = 40;
    require(tkui_core_tree_append(&tree, &root, &lower) &&
                tkui_core_tree_append(&tree, &root, &group) &&
                tkui_core_tree_append(&tree, &group, &child),
            "prepare clipped and scrolled geometry");
    require(tkui_core_hit_find(&tree, &root, 19, 25, read_hit, NULL) == &lower &&
                tkui_core_hit_find(&tree, &root, 40, 25, read_hit, NULL) == &lower,
            "effective clip excludes hidden content and its right edge");
    require(tkui_core_hit_find(&tree, &root, 20, 20, read_hit, NULL) == &child,
            "supplied child clip allows overflow outside the parent bounds");
    child.hit.clip.right = child.hit.clip.left;
    require(tkui_core_hit_find(&tree, &root, 20, 20, read_hit, NULL) == &lower,
            "fully clipped upper control neither receives nor blocks input");
    child.hit.clip = root.hit.bounds;
    child.hit.bounds.left = 70;
    child.hit.bounds.top = 70;
    child.hit.bounds.right = 90;
    child.hit.bounds.bottom = 90;
    require(tkui_core_hit_find(&tree, &root, 25, 25, read_hit, NULL) == &lower &&
                tkui_core_hit_find(&tree, &root, 80, 80, read_hit, NULL) == &child,
            "each event reads current applied geometry after relocation");
}

/**
 * @brief Tests the deep tree and branch cut without recursion and quadratic bypass.
 * @return Returns nothing; releases the test backend's own array.
 */
static void test_deep_tree(void)
{
    const size_t count = 16384;
    hit_node *nodes = (hit_node *)calloc(count, sizeof(*nodes));
    size_t index, reads = 0;
    require(nodes != NULL, "allocate deep-tree fixture");
    if (!nodes)
    {
        return;
    }
    for (index = 0; index < count; ++index)
    {
        nodes[index] = make_node(0, 0, 10, 10);
        if (index)
        {
            nodes[index].parent = &nodes[index - 1];
        }
        if (index + 1 < count)
        {
            nodes[index].first = nodes[index].last = &nodes[index + 1];
        }
    }
    require(tkui_core_hit_find(&tree, nodes, 2, 2, read_hit, NULL) == &nodes[count - 1],
            "deepest visible descendant wins without recursion");
    for (index = 0; index < count; ++index)
    {
        reads += nodes[index].reads;
        nodes[index].reads = 0;
    }
    require(reads == count, "geometry is read once per visited node");
    nodes[1].hit.enabled = 0;
    require(!tkui_core_hit_find(&tree, nodes, 2, 2, read_hit, NULL),
            "disabled blocking ancestor masks the root and the deep subtree");
    reads = 0;
    for (index = 2; index < count; ++index)
    {
        reads += nodes[index].reads;
    }
    require(reads == 0, "disabled descendants are never read");
    free(nodes);
}

/**
 * @brief Launches headless geometry checks and top target selection.
 * @return Zero for success; one for failure of at least one condition.
 */
int main(void)
{
    test_rectangles();
    test_coordinate_mapping();
    test_stacking_and_flags();
    test_clipping_and_actual_bounds();
    test_deep_tree();
    return failures ? 1 : 0;
}
