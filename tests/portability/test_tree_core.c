/**
 * @file test_tree_core.c
 * @brief Checks the common tree without HWND: connections, scope, availability and deferred disconnect.
 */
#include "../../src/core/tkui_tree.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

/** @brief The test backend stores the typed pointers as the active Windows backend. */
typedef struct test_node
{
    struct test_node *parent, *first, *last, *next;
    uint64_t id;
    int alive, enabled, visible, blocked_by_container;
} test_node;

/** @brief The number of errors and adapter records can be used to verify atomic failure. */
static int failures;
static size_t writes;

/**
 * @brief Tests the condition and records a clear diagnostic error.
 * @param condition Nonzero on success.
 * @param description Borrowed check description with zero; not NULL.
 * @return No return value. Increments failures on error.
 */
static void require(int condition, const char *description)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        ++failures;
    }
}

/**
 * @brief Reads the test node without assuming a pointer-to-pointer presentation.
 * @param value Valid test_node; not NULL.
 * @param state Required output of all snapshot fields.
 * @param context Not used; assume NULL.
 * @return Returns nothing; the backend and the record counter are not changed.
 */
static void read_node(const void *value, tkui_core_tree_state *state, void *context)
{
    const test_node *node = (const test_node *)value;
    (void)context;
    state->links.parent = node->parent;
    state->links.first_child = node->first;
    state->links.last_child = node->last;
    state->links.next = node->next;
    state->id = node->id;
    state->alive = node->alive;
    state->enabled = node->enabled;
    state->visible = node->visible;
}

/**
 * @brief Apply only the links to the test backend and take into account the change.
 * @param value Variable test_node; not NULL.
 * @param links Mandatory new borrowing links, active until return.
 * @param context Not used; assume NULL.
 * @return Returns nothing; id and flags are not changed.
 */
static void write_links(void *value, const tkui_core_tree_links *links, void *context)
{
    test_node *node = (test_node *)value;
    (void)context;
    node->parent = (test_node *)links->parent;
    node->first = (test_node *)links->first_child;
    node->last = (test_node *)links->last_child;
    node->next = (test_node *)links->next;
    ++writes;
}

/** @brief One set of operations serves all test trees without a separate repository. */
static const tkui_core_tree tree = { read_node, write_links, NULL };

/**
 * @brief Creates an empty available node of the specified number.
 * @param id A fixed number of the node being created; tests use non-zero values.
 * @return The test_node value without owner and children, with all flags allowed.
 */
static test_node make_node(uint64_t id)
{
    test_node node = { 0 };
    node.id = id;
    node.alive = node.enabled = node.visible = 1;
    return node;
}

/**
 * @brief Checks preorder, search by id and subtree boundary independent of GUI flags.
 * @return Returns nothing; all nodes have an automatic lifetime.
 */
static void test_lookup_and_scope(void)
{
    test_node root = make_node(1), first = make_node(2), second = make_node(3);
    test_node nested = make_node(4), leaf = make_node(5);
    test_node *expected[] = { &root, &first, &nested, &leaf, &second };
    const void *current;
    size_t index = 0;
    require(tkui_core_tree_append(&tree, &root, &first), "append first child");
    require(tkui_core_tree_append(&tree, &root, &second), "append sibling");
    require(tkui_core_tree_append(&tree, &first, &nested), "append nested child");
    require(tkui_core_tree_append(&tree, &nested, &leaf), "append nested leaf");
    for (current = &root; current; current = tkui_core_tree_next(&tree, current, &root))
    {
        require(index < 5 && current == expected[index], "preorder keeps sibling order");
        ++index;
        if (index > 5)
        {
            break;
        }
    }
    require(index == 5, "preorder visits every node once");
    require(tkui_core_tree_root(&tree, &leaf) == &root, "root follows ancestors");
    require(tkui_core_tree_next(&tree, &leaf, &first) == NULL, "subtree traversal stays scoped");
    require(tkui_core_tree_find(&tree, &first, 3) == NULL, "sibling id excluded by scope");
    require(tkui_core_tree_find(&tree, &first, 1) == NULL, "ancestor id excluded by scope");
    require(tkui_core_tree_find(&tree, &first, 5) == &leaf, "nested id found");
    require(tkui_core_tree_find(&tree, &first, 0) == NULL, "zero id never found");
    first.visible = 0;
    leaf.enabled = 0;
    require(tkui_core_tree_find(&tree, &root, 5) == &leaf, "hidden disabled node remains findable");
    first.alive = 0;
    require(tkui_core_tree_find(&tree, &root, 2) == NULL, "dead node excluded from lookup");
    require(tkui_core_tree_alive(&tree, &leaf), "alive checks node without inheriting parent");
    require(tkui_core_tree_find(&tree, &root, 5) == &leaf,
            "dead node does not suppress still-live descendant");
    leaf.alive = 0;
    require(tkui_core_tree_find(&tree, &root, 5) == NULL, "dead descendant excluded from lookup");
}

/**
 * @brief Checks for exclusion of extreme and intermediate children, atomic failures, and parent preservation.
 * @return Returns nothing; does not allocate dynamic memory.
 */
static void test_links_and_detach(void)
{
    test_node root = make_node(1), first = make_node(2), middle = make_node(3);
    test_node last = make_node(4), grandchild = make_node(5), foreign = make_node(6);
    size_t before;
    require(tkui_core_tree_append(&tree, &root, &first), "first attach");
    require(tkui_core_tree_append(&tree, &root, &middle), "middle attach");
    /* The backend can pre-assign a parent before creating its own resource. */
    last.parent = &root;
    require(tkui_core_tree_append(&tree, &root, &last), "attach with preassigned parent");
    require(tkui_core_tree_append(&tree, &middle, &grandchild), "grandchild attach");
    before = writes;
    require(!tkui_core_tree_append(&tree, &root, &middle), "duplicate middle rejected");
    require(!tkui_core_tree_append(&tree, &root, &last), "duplicate tail rejected");
    require(!tkui_core_tree_append(&tree, &grandchild, &root), "ancestor cycle rejected");
    require(!tkui_core_tree_append(&tree, &root, &root), "self parent rejected");
    require(writes == before, "invalid append changes nothing");
    require(tkui_core_tree_detach(&tree, &middle, 1), "detach middle retaining parent");
    require(root.first == &first && root.last == &last && first.next == &last,
            "middle detach reconnects live siblings");
    require(middle.parent == &root && !middle.next && middle.first == &grandchild,
            "detached node preserves ancestry and descendants for cleanup");
    require(tkui_core_tree_find(&tree, &root, 5) == NULL, "detached subtree absent from live tree");
    require(tkui_core_tree_find(&tree, &middle, 5) == &grandchild,
            "detached subtree is still traversable before destruction");
    before = writes;
    require(!tkui_core_tree_detach(&tree, &middle, 1), "repeated detach does not corrupt siblings");
    require(!tkui_core_tree_detach(&tree, &foreign, 0), "standalone node detach rejected");
    require(writes == before, "missing-node detach changes nothing");
    require(tkui_core_tree_append(&tree, &root, &middle),
            "retained-parent node can rejoin same tree");
    require(root.last == &middle && last.next == &middle, "reattach appends at tail");
    require(tkui_core_tree_detach(&tree, &first, 0), "detach first clearing parent");
    require(!first.parent && !first.next && root.first == &last, "first endpoint repaired");
    require(tkui_core_tree_detach(&tree, &middle, 0), "detach last clearing parent");
    require(root.last == &last && !last.next, "tail endpoint repaired");
    require(tkui_core_tree_detach(&tree, &last, 0), "detach only remaining child");
    require(!root.first && !root.last, "empty parent endpoints both null");
    require(tkui_core_tree_append(&tree, &foreign, &middle),
            "detached subtree can move to new parent");
    require(middle.first == &grandchild && tkui_core_tree_root(&tree, &grandchild) == &foreign,
            "moving a subtree preserves descendants");
}

/**
 * @brief Imitates local restriction of visibility by container without reading ancestors.
 * @param value Valid test_node; not NULL.
 * @param context The address of the filter call counter; not NULL, borrowed.
 * @return Zero for the node excluded by the container; one for the rest.
 */
static int visible_in_container(const void *value, void *context)
{
    const test_node *node = (const test_node *)value;
    ++*(int *)context;
    return !node->blocked_by_container;
}

/**
 * @brief Checks the alive/enabled/visible independence and inheritance to all ancestors.
 * @return Returns nothing; the filter is used only in the visibility check.
 */
static void test_effective_flags(void)
{
    test_node root = make_node(1), container = make_node(2), child = make_node(3);
    int calls = 0;
    require(tkui_core_tree_append(&tree, &root, &container), "flag container attach");
    require(tkui_core_tree_append(&tree, &container, &child), "flag child attach");
    require(tkui_core_tree_enabled(&tree, &child), "enabled inherited initially");
    require(tkui_core_tree_visible(&tree, &child, visible_in_container, &calls),
            "visible inherited initially");
    require(calls == 3, "local visibility tested at every ancestor");
    root.enabled = 0;
    require(!tkui_core_tree_enabled(&tree, &child), "disabled ancestor blocks child");
    require(tkui_core_tree_alive(&tree, &child), "disabled ancestor does not destroy child");
    require(tkui_core_tree_visible(&tree, &child, NULL, NULL), "enabled does not change visible");
    root.enabled = 1;
    container.visible = 0;
    calls = 0;
    require(!tkui_core_tree_visible(&tree, &child, visible_in_container, &calls),
            "hidden ancestor blocks child");
    require(calls == 1, "hidden ancestor stops before its local filter");
    require(tkui_core_tree_enabled(&tree, &child), "visible does not change enabled");
    container.visible = 1;
    container.blocked_by_container = 1;
    require(!tkui_core_tree_visible(&tree, &child, visible_in_container, &calls),
            "container exclusion applies to descendants");
    require(container.visible, "local filter does not change public visible flag");
    require(tkui_core_tree_visible(&tree, &child, NULL, NULL),
            "optional local filter can be absent");
    require(tkui_core_tree_enabled(&tree, NULL), "empty enabled chain allowed");
    require(tkui_core_tree_visible(&tree, NULL, NULL, NULL), "empty visible chain allowed");
    require(!tkui_core_tree_alive(&tree, NULL), "null node not alive");
}

/**
 * @brief Tests deep-chain bypass without recursion and allocations in the common kernel.
 * @return Returns nothing; releases the test-owned array of nodes.
 */
static void test_deep_tree(void)
{
    const size_t count = 8192;
    test_node *nodes = (test_node *)calloc(count, sizeof(*nodes));
    size_t index, visited = 0;
    const void *current;
    require(nodes != NULL, "allocate deep-tree fixture");
    if (!nodes)
    {
        return;
    }
    /* Linearly prepare the backend; the depth of bypass is checked, not the time of sequential append. */
    for (index = 0; index < count; ++index)
    {
        nodes[index] = make_node((uint64_t)index + 1);
        if (index)
        {
            nodes[index].parent = &nodes[index - 1];
        }
        if (index + 1 < count)
        {
            nodes[index].first = nodes[index].last = &nodes[index + 1];
        }
    }
    for (current = nodes; current; current = tkui_core_tree_next(&tree, current, nodes))
    {
        ++visited;
        if (visited > count)
        {
            break;
        }
    }
    require(visited == count, "deep preorder visits all nodes");
    require(tkui_core_tree_root(&tree, &nodes[count - 1]) == nodes, "deep root lookup");
    require(tkui_core_tree_find(&tree, nodes, count) == &nodes[count - 1], "deep id lookup");
    require(tkui_core_tree_enabled(&tree, &nodes[count - 1]), "deep enabled chain");
    nodes[1].visible = 0;
    require(!tkui_core_tree_visible(&tree, &nodes[count - 1], NULL, NULL), "deep visibility chain");
    free(nodes);
}

/**
 * @brief Runs common tree checks in a headless C99 program.
 * @return 0 for success; 1 for failure of at least one condition.
 */
int main(void)
{
    test_lookup_and_scope();
    test_links_and_detach();
    test_effective_flags();
    test_deep_tree();
    return failures ? 1 : 0;
}
