/** @file tkui_tree_sort.c @brief Iterative bypass and stable merge of TreeView neighbors. */
#include "tkui_tree_sort.h"
#include <stdint.h>

/**
 * @brief Returns the first child of a living parent or root pseudonode.
 * @param tree A tested adapter is required.
 * @param parent Live ID is either -1.
 * @return First child or -1 without children; no allocations.
 */
static int first_child(const tkui_core_tree_sort *tree, int parent)
{
    tkui_core_tree_sort_node node;
    tree->read(tree->context, parent, &node);
    return node.first_child;
}

/**
 * @brief Continues bypass only within the list of parent children and their descendants.
 * @param tree A tested adapter is required.
 * @param parent The external parent of the workaround, either live ID or -1.
 * @param item The live ID of the current parent child.
 * @return Next ID or -1 at the end of the range; no allocations or recursion.
 */
static int next_item(const tkui_core_tree_sort *tree, int parent, int item)
{
    tkui_core_tree_sort_node node;
    tree->read(tree->context, item, &node);
    if (node.first_child >= 0)
    {
        return node.first_child;
    }
    while (node.next < 0 && node.parent != parent)
    {
        tree->read(tree->context, node.parent, &node);
    }
    return node.next;
}

/**
 * @brief Measures the maximum width of groups before the first change of links.
 * @param tree Adapter required.
 * @param parent Alive parent or -1.
 * @param recursive A non-zero value includes groups of descendants.
 * @return Maximum width; each group is measured only at the first neighbor.
 */
static int maximum_width(const tkui_core_tree_sort *tree, int parent, int recursive)
{
    int item = first_child(tree, parent), maximum = 0;
    while (item >= 0)
    {
        tkui_core_tree_sort_node node;
        tree->read(tree->context, item, &node);
        if (node.previous < 0)
        {
            int sibling = item, count = 0;
            while (sibling >= 0)
            {
                tkui_core_tree_sort_node other;
                tree->read(tree->context, sibling, &other);
                ++count;
                sibling = other.next;
            }
            maximum = count > maximum ? count : maximum;
        }
        if (!recursive)
        {
            break;
        }
        item = next_item(tree, parent, item);
    }
    return maximum;
}

/**
 * @brief Stable sorts one group in the prepared memory and publishes the changed order.
 * @param tree Required tested adapter without callback errors.
 * @param parent Alive parent or -1.
 * @param descending A non-zero value sets decrease.
 * @param scratch Borrowing array is at least 2*capacity int, not NULL.
 * @param capacity The maximum width of all groups; not less than the width of the current one.
 * @return 1 if actual reposition, otherwise 0; does not change the children and parent of each node.
 */
static int sort_children(
    const tkui_core_tree_sort *tree, int parent, int descending, int *scratch, int capacity)
{
    int *items = scratch, *merged = scratch + capacity;
    int item = first_child(tree, parent), count = 0, pass, position, changed = 0;
    if (item < 0)
    {
        return 0;
    }
    while (item >= 0)
    {
        tkui_core_tree_sort_node node;
        tree->read(tree->context, item, &node);
        items[count++] = item;
        item = node.next;
    }
    if (count < 2)
    {
        return 0;
    }
    for (pass = 1; pass<count; pass = pass> count / 2 ? count : pass * 2)
    {
        int start, end, *previous;
        for (start = 0; start < count; start = end)
        {
            int middle = pass < count - start ? start + pass : count;
            int left = start, right = middle;
            end = pass < count - middle ? middle + pass : count;
            for (position = start; position < end; ++position)
            {
                int take_left = left < middle;
                if (take_left && right < end)
                {
                    int comparison = tree->compare(tree->context, items[left], items[right]);
                    /* Do not change the INT_MIN sign; equality preserves the original order of neighbors. */
                    take_left = descending ? comparison >= 0 : comparison <= 0;
                }
                merged[position] = take_left ? items[left++] : items[right++];
            }
        }
        previous = items;
        items = merged;
        merged = previous;
    }
    for (position = 0; position < count; ++position)
    {
        tkui_core_tree_sort_node node;
        int previous = position ? items[position - 1] : -1;
        int next = position + 1 < count ? items[position + 1] : -1;
        tree->read(tree->context, items[position], &node);
        if (node.previous != previous || node.next != next)
        {
            changed = 1;
        }
    }
    if (changed)
    {
        for (position = 0; position < count; ++position)
        {
            tree->write(tree->context,
                        items[position],
                        position ? items[position - 1] : -1,
                        position + 1 < count ? items[position + 1] : -1);
        }
        tree->children(tree->context, parent, items[0], items[count - 1]);
    }
    return changed;
}

/**
 * @brief Prepares the common scratch before mutation and bypasses the sortable forest without recursion.
 * @param tree Borrowed adapter with mandatory callbacks, not NULL.
 * @param parent The verified live ID or -1 for the entire forest.
 * @param recursive A non-zero value includes nested groups.
 * @param descending A non-zero value sets decrease.
 * @param changed Mandatory actual reposition output; zero on error.
 * @return OK or ARGUMENT/MEMORY; on error all connections are saved.
 */
tkui_status tkui_core_tree_sort_apply(
    const tkui_core_tree_sort *tree, int parent, int recursive, int descending, int *changed)
{
    int capacity, item, *scratch;
    if (!changed)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *changed = 0;
    if (!tree || !tree->read || !tree->write || !tree->children || !tree->compare || parent < -1)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    capacity = maximum_width(tree, parent, recursive);
    if (capacity < 2)
    {
        return TKUI_OK;
    }
    if ((size_t)capacity > SIZE_MAX / (2 * sizeof(*scratch)))
    {
        return TKUI_ERROR_MEMORY;
    }
    scratch = (int *)tkui_alloc((size_t)capacity * 2 * sizeof(*scratch));
    if (!scratch)
    {
        return TKUI_ERROR_MEMORY;
    }
    *changed = sort_children(tree, parent, descending, scratch, capacity);
    item = recursive ? first_child(tree, parent) : -1;
    while (item >= 0)
    {
        if (sort_children(tree, item, descending, scratch, capacity))
        {
            *changed = 1;
        }
        item = next_item(tree, parent, item);
    }
    tkui_free(scratch);
    return TKUI_OK;
}
