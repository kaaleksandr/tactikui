/** @file tkui_tree.c @brief Common operations of a single component tree through an adapter. */
#include "tkui_tree.h"
#include <stddef.h>

/**
 * @brief Checks the local availability of the host without considering the parent.
 * @param tree Borrowed adapter with read or NULL.
 * @param node The active host is either NULL.
 * @return alive from the snapshot or zero if no argument.
 */
int tkui_core_tree_alive(const tkui_core_tree *tree, const void *node)
{
    tkui_core_tree_state state;
    if (!tree || !tree->read || !node)
    {
        return 0;
    }
    tree->read(node, &state, tree->context);
    return state.alive;
}

/**
 * @brief Finds the top element of the parent chain without recursion.
 * @param tree Borrowed adapter with read or NULL.
 * @param node The active node of the acyclic tree or NULL.
 * @return Borrowing root or NULL if no argument.
 */
void *tkui_core_tree_root(const tkui_core_tree *tree, const void *node)
{
    tkui_core_tree_state state;
    if (!tree || !tree->read || !node)
    {
        return NULL;
    }
    for (;;)
    {
        tree->read(node, &state, tree->context);
        if (!state.links.parent)
        {
            return (void *)node;
        }
        node = state.links.parent;
    }
}

/**
 * @brief Continues preorder within the root, keeping hidden and inaccessible nodes bypassed.
 * @param tree Borrowed adapter with read or NULL.
 * @param node The current node within root or NULL.
 * @param root The limiting root or NULL.
 * @return Borrowing next node or NULL at the end/without argument.
 */
void *tkui_core_tree_next(const tkui_core_tree *tree, const void *node, const void *root)
{
    tkui_core_tree_state state;
    if (!tree || !tree->read || !node || !root)
    {
        return NULL;
    }
    tree->read(node, &state, tree->context);
    if (state.links.first_child)
    {
        return state.links.first_child;
    }
    while (node != root)
    {
        if (state.links.next)
        {
            return state.links.next;
        }
        node = state.links.parent;
        if (!node)
        {
            return NULL;
        }
        tree->read(node, &state, tree->context);
    }
    return NULL;
}

/**
 * @brief Searches for a number in the specified subtree, excluding only locally unavailable hosts.
 * @param tree Borrowed adapter with read or NULL.
 * @param root The valid root is either NULL.
 * @param id A non-zero number; zero returns NULL.
 * @return The first live node with id or NULL; the tree memory is not changed.
 */
void *tkui_core_tree_find(const tkui_core_tree *tree, const void *root, uint64_t id)
{
    const void *node;
    tkui_core_tree_state state;
    if (!tree || !tree->read || !root || !id)
    {
        return NULL;
    }
    for (node = root; node; node = tkui_core_tree_next(tree, node, root))
    {
        tree->read(node, &state, tree->context);
        if (state.alive && state.id == id)
        {
            return (void *)node;
        }
    }
    return NULL;
}

/**
 * @brief Checks the local enabled on all nodes in the parent chain.
 * @param tree Borrowed adapter with read or NULL.
 * @param node The active node or NULL for an empty chain.
 * @return 1 if the string is available, otherwise 0; alive does not change enabled.
 */
int tkui_core_tree_enabled(const tkui_core_tree *tree, const void *node)
{
    tkui_core_tree_state state;
    if (!tree || !tree->read)
    {
        return 0;
    }
    while (node)
    {
        tree->read(node, &state, tree->context);
        if (!state.enabled)
        {
            return 0;
        }
        node = state.links.parent;
    }
    return 1;
}

/**
 * @brief Checks the visibility of the entire chain with an optional local filter.
 * @param tree Borrowed adapter with read or NULL.
 * @param node The active node or NULL for an empty chain.
 * @param filter A non-changing local filter or NULL.
 * @param context Borrowing data filter; NULL is allowed by its contract.
 * @return 1 if the string is visible, otherwise 0; alive and enabled do not change visible.
 */
int tkui_core_tree_visible(const tkui_core_tree *tree,
                           const void *node,
                           tkui_core_tree_visible_fn filter,
                           void *context)
{
    tkui_core_tree_state state;
    if (!tree || !tree->read)
    {
        return 0;
    }
    while (node)
    {
        tree->read(node, &state, tree->context);
        if (!state.visible || (filter && !filter(node, context)))
        {
            return 0;
        }
        node = state.links.parent;
    }
    return 1;
}

/**
 * @brief Adds a disconnected node to the end of the children, before deleting the loop.
 * @param tree Borrowed adapter with read/write or NULL.
 * @param parent The active parent or NULL for a refusal.
 * @param node A valid disconnected host or NULL for failure.
 * @return 1 for success; 0 for failure without changing the tree.
 */
int tkui_core_tree_append(const tkui_core_tree *tree, void *parent, void *node)
{
    tkui_core_tree_state parent_state, node_state, tail_state, ancestor_state;
    void *ancestor;
    if (!tree || !tree->read || !tree->write || !parent || !node || parent == node)
    {
        return 0;
    }
    tree->read(parent, &parent_state, tree->context);
    tree->read(node, &node_state, tree->context);
    if (node_state.links.next || (node_state.links.parent && node_state.links.parent != parent) ||
        parent_state.links.first_child == node || parent_state.links.last_child == node ||
        (!parent_state.links.first_child != !parent_state.links.last_child))
    {
        return 0;
    }
    /* Do not bypass all neighboring elements: the repeating middle node has a non-zero next. */
    for (ancestor = parent; ancestor; ancestor = ancestor_state.links.parent)
    {
        if (ancestor == node)
        {
            return 0;
        }
        tree->read(ancestor, &ancestor_state, tree->context);
    }
    if (parent_state.links.last_child)
    {
        tree->read(parent_state.links.last_child, &tail_state, tree->context);
        if (tail_state.links.next || tail_state.links.parent != parent)
        {
            return 0;
        }
    }
    node_state.links.parent = parent;
    node_state.links.next = NULL;
    tree->write(node, &node_state.links, tree->context);
    if (parent_state.links.last_child)
    {
        tail_state.links.next = node;
        tree->write(parent_state.links.last_child, &tail_state.links, tree->context);
    }
    else
    {
        parent_state.links.first_child = node;
    }
    parent_state.links.last_child = node;
    tree->write(parent, &parent_state.links, tree->context);
    return 1;
}

/**
 * @brief Removes a child node from the list without changing its subtree or lifetime.
 * @param tree Borrowed adapter with read/write or NULL.
 * @param node A valid child node or NULL for failover.
 * @param retain_parent Preserves the previous parent with a non-zero value.
 * @return 1 for success; 0 for no node in the list without any changes.
 */
int tkui_core_tree_detach(const tkui_core_tree *tree, void *node, int retain_parent)
{
    tkui_core_tree_state node_state, parent_state, current_state, previous_state;
    void *current, *previous = NULL;
    if (!tree || !tree->read || !tree->write || !node)
    {
        return 0;
    }
    tree->read(node, &node_state, tree->context);
    if (!node_state.links.parent)
    {
        return 0;
    }
    tree->read(node_state.links.parent, &parent_state, tree->context);
    for (current = parent_state.links.first_child; current && current != node;
         current = current_state.links.next)
    {
        tree->read(current, &current_state, tree->context);
        previous = current;
        previous_state = current_state;
    }
    if (!current)
    {
        return 0;
    }
    if (previous)
    {
        previous_state.links.next = node_state.links.next;
        tree->write(previous, &previous_state.links, tree->context);
    }
    else
    {
        parent_state.links.first_child = node_state.links.next;
    }
    if (parent_state.links.last_child == node)
    {
        parent_state.links.last_child = previous;
    }
    tree->write(node_state.links.parent, &parent_state.links, tree->context);
    node_state.links.next = NULL;
    if (!retain_parent)
    {
        node_state.links.parent = NULL;
    }
    tree->write(node, &node_state.links, tree->context);
    return 1;
}
