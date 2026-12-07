/** @file tkui_tree_removal.h @brief Selecting the current host after removing a branch without the OS API. */
#ifndef TACTIK_CORE_TREE_REMOVAL_H
#define TACTIK_CORE_TREE_REMOVAL_H
#include "tkui_tree_model.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Live snapshot of the node; -1 means no corresponding connection. */
typedef struct tkui_tree_removal_node
{
    int parent, previous, next, last_child, expanded;
} tkui_tree_removal_node;

/**
 * @brief Reads the links of a valid acyclic forest without changing the tree and user calls.
 * @param context Borrowed context; NULL validity is determined by the adapter.
 * @param item Verified live non-negative permanent ID.
 * @param node Required output of the snapshot; not saved after return.
 * @return It does not return anything; it does not allocate memory or change links.
 */
typedef void (*tkui_tree_removal_read_fn)(const void *context,
                                          int item,
                                          tkui_tree_removal_node *node);

/**
 * @brief Calculates the replacement of the deleted current host before the connections are changed.
 * @param read A valid forest adapter is required; all read IDs must be live.
 * @param context Borrowing the adapter context before returning; ownership is not transferred.
 * @param removed The live ID of the branch being removed; non-negative.
 * @param current Live ID of the current host or -1; the outer host is preserved.
 * @param mode DEFAULT/CLEAR/NEXT; NEXT skips hidden rows and deleted children.
 * @param result Required output is ID or -1; saved if arguments are incorrect.
 * @return OK or ARGUMENT; no selections, events, tree changes or branch selections.
 */
tkui_status tkui_core_tree_removal_current(tkui_tree_removal_read_fn read,
                                           const void *context,
                                           int removed,
                                           int current,
                                           tkui_selection_after_remove mode,
                                           int *result);

/**
 * @brief Calculates the same substitution on the UTF-8 model with checking of the permanent IDs.
 * @param model Initialized model, not NULL; borrowed until returned.
 * @param removed The live persistent ID of the deleted branch.
 * @param current Live permanent ID or -1.
 * @param mode DEFAULT/CLEAR/NEXT; other values are ignored.
 * @param result Required output, saved on error; does not point inside the model.
 * @return OK or ARGUMENT; does not delete nodes, change revisions, or allocate memory.
 */
tkui_status tkui_core_tree_model_removal_current(const tkui_tree_model *model,
                                                 int removed,
                                                 int current,
                                                 tkui_selection_after_remove mode,
                                                 int *result);
#ifdef __cplusplus
}
#endif
#endif
