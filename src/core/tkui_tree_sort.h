/** @file tkui_tree_sort.h @brief Stable sorting of branches over a single backend tree. */
#ifndef TACTIK_CORE_TREE_SORT_H
#define TACTIK_CORE_TREE_SORT_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Node bindings; -1 means no, read(-1) provides first_child of the forest roots. */
typedef struct tkui_core_tree_sort_node
{
    int parent, first_child, previous, next;
} tkui_core_tree_sort_node;

/**
 * @brief Reads connections without allocations and user events.
 * @param context Borrowed backend context; NULL validity sets backend.
 * @param item Live ID or -1 for the pseudoroot of the forest; the pseudoroot only needs first_child.
 * @param node Required output; all fields of the live node must be filled in.
 * @return Returns nothing; the tree is not changed.
 */
typedef void (*tkui_core_tree_sort_read_fn)(void *context,
                                            int item,
                                            tkui_core_tree_sort_node *node);

/**
 * @brief Publishes neighbors of a single live node without changing the parent and children.
 * @param context Borrowing backend context.
 * @param item The live ID of the resettable host.
 * @param previous Previous living neighbor or -1.
 * @param next The next live neighbor is either -1.
 * @return Does not return anything; does not trigger events, selections, errors, or re-entry.
 */
typedef void (*tkui_core_tree_sort_write_fn)(void *context, int item, int previous, int next);

/**
 * @brief Publishes the boundaries of the child list after repositioning neighbors.
 * @param context Borrowing backend context.
 * @param parent Live parent or -1 for the root list.
 * @param first First living child or -1.
 * @param last Last living child or -1.
 * @return Does not return anything; does not trigger events, selections, errors, or re-entry.
 */
typedef void (*tkui_core_tree_sort_children_fn)(void *context, int parent, int first, int last);

/**
 * @brief Compares captions in ascending order without changing the tree or the user code.
 * @param context Borrowing backend context.
 * @param left The live ID of the first host.
 * @param right The live ID of the second host.
 * @return A negative value, either zero or positive; for example INT_MIN.
 */
typedef int (*tkui_core_tree_sort_compare_fn)(void *context, int left, int right);

/** @brief A non-proprietary acyclic tree adapter; all callbacks are mandatory and cannot fail. */
typedef struct tkui_core_tree_sort
{
    tkui_core_tree_sort_read_fn read;
    tkui_core_tree_sort_write_fn write;
    tkui_core_tree_sort_children_fn children;
    tkui_core_tree_sort_compare_fn compare;
    void *context;
} tkui_core_tree_sort;

/**
 * @brief Orders the children of the parent and, on request, all implemented nested branches.
 * @param tree Adapter required; node lifetime is unchanged until return.
 * @param parent Verified live parent or -1 for root list.
 * @param recursive A non-zero value includes nested groups regardless of the disclosure.
 * @param descending A non-zero value sets the decreasing order; equal captions retain the previous order.
 * @param changed Required output: 1 for actual repositioning, otherwise 0; 0 for error.
 * @return OK or ARGUMENT/MEMORY; memory error saves all links, allocations before mutation.
 * Working memory O(maximum width), bypass without recursion; strings/empty areas without
 * allocations. ID and link validity checked by backend; intermediate entries not observed
 * callbacks events.
 */
tkui_status tkui_core_tree_sort_apply(
    const tkui_core_tree_sort *tree, int parent, int recursive, int descending, int *changed);

#ifdef __cplusplus
}
#endif
#endif
