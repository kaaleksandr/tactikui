/** @file tkui_tree_selection.h @brief A general selection of TreeView branches over a single state. */
#ifndef TACTIK_CORE_TREE_SELECTION_H
#define TACTIK_CORE_TREE_SELECTION_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A snapshot of connections and access to selection; -1 means no connection, selection is not NULL. */
typedef struct tkui_core_tree_selection_node
{
    int parent, first_child, next;
    tkui_tree_check_state *selection;
} tkui_core_tree_selection_node;

/**
 * @brief Reads the links and provides a single state of choice without user events.
 * @param context Borrowing adapter context; NULL validity determined by the backend.
 * @param item A live non-negative ID; verified by the calling code before the operation begins.
 * @param node Required exit; selection is valid until the entire operation is completed.
 * @return It does not return anything; it does not change links or allocate memory.
 */
typedef void (*tkui_core_tree_selection_read_fn)(void *context,
                                                 int item,
                                                 tkui_core_tree_selection_node *node);

/**
 * @brief A valid acyclic forest adapter; data and selection are valid until the algorithm returns.
 * @note Only selection changes; read does not reenter and does not call user code.
 */
typedef struct tkui_core_tree_selection
{
    tkui_core_tree_selection_read_fn read;
    void *context;
} tkui_core_tree_selection;

/**
 * @brief Selects/unselects the entire implemented branch regardless of the unfold without recursion.
 * @param tree Borrowed adapter with read or NULL.
 * @param root The live root ID; -1 means an empty branch.
 * @param selected A non-zero value sets CHECKED, zero sets UNCHECKED.
 * @return 1 if at least one node is changed, otherwise 0; NULL/read=NULL does not change anything.
 */
int tkui_core_tree_selection_subtree(const tkui_core_tree_selection *tree, int root, int selected);

/**
 * @brief Recalculates partial ancestor selection by immediate child states.
 * @param tree Borrowed adapter with read or NULL.
 * @param parent The first ancestor's live ID; -1 ends the rise.
 * @return 1 if at least one parent is changed, otherwise 0; the sheet loses only MIXED.
 * Unrealized lazy children are not involved; the workaround does not read the independent
 * check_state application.
 */
int tkui_core_tree_selection_parents(const tkui_core_tree_selection *tree, int parent);

#ifdef __cplusplus
}
#endif
#endif
