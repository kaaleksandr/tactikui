/** @file tkui_tree_selection.c @brief Iterative branch selection and ancestor aggregation without OS API. */
#include "tkui_tree_selection.h"

/**
 * @brief Changes the markups of the implemented branch through a faulty adapter.
 * @param tree Adapter with read or NULL; snapshots do not change connections.
 * @param root The live root ID or -1 for an empty branch.
 * @param selected A non-zero value selects, zero deselects.
 * @return 1 if change of choice, otherwise 0; no allocations and events.
 */
int tkui_core_tree_selection_subtree(const tkui_core_tree_selection *tree, int root, int selected)
{
    tkui_tree_check_state state = selected ? TKUI_TREE_CHECKED : TKUI_TREE_UNCHECKED;
    int item = root, changed = 0;
    if (!tree || !tree->read)
    {
        return 0;
    }
    while (item >= 0)
    {
        tkui_core_tree_selection_node node;
        tree->read(tree->context, item, &node);
        if (*node.selection != state)
        {
            *node.selection = state;
            changed = 1;
        }
        if (node.first_child >= 0)
        {
            item = node.first_child;
            continue;
        }
        while (item != root && node.next < 0)
        {
            item = node.parent;
            tree->read(tree->context, item, &node);
        }
        item = item == root ? -1 : node.next;
    }
    return changed;
}

/**
 * @brief Raises the aggregate selection from the nearest parent to the root.
 * @param tree Adapter with read or NULL.
 * @param parent Live first ancestor or -1 for an empty path.
 * @return 1 if ancestors are changed, otherwise 0; standalone attachment marks are not affected.
 */
int tkui_core_tree_selection_parents(const tkui_core_tree_selection *tree, int parent)
{
    int changed = 0;
    if (!tree || !tree->read)
    {
        return 0;
    }
    while (parent >= 0)
    {
        tkui_core_tree_selection_node node, child;
        tkui_tree_check_state state;
        tree->read(tree->context, parent, &node);
        state = *node.selection;
        if (node.first_child >= 0)
        {
            tree->read(tree->context, node.first_child, &child);
            state = *child.selection;
            while (child.next >= 0)
            {
                tree->read(tree->context, child.next, &child);
                if (*child.selection != state)
                {
                    state = TKUI_TREE_MIXED;
                    break;
                }
            }
        }
        else if (state == TKUI_TREE_MIXED)
        {
            /* Removing the last implemented child does not leave a partial sheet. */
            state = TKUI_TREE_UNCHECKED;
        }
        if (*node.selection != state)
        {
            *node.selection = state;
            changed = 1;
        }
        parent = node.parent;
    }
    return changed;
}
