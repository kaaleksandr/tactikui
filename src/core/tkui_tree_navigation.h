/** @file tkui_tree_navigation.h @brief Hierarchical TreeView commands without windows and events. */
#ifndef TACTIK_CORE_TREE_NAVIGATION_H
#define TACTIK_CORE_TREE_NAVIGATION_H

#include "tkui_tree_model.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Direction of the hierarchical transition; Ctrl-scroll is handled by the adapter. */
typedef enum tkui_tree_navigation_command
{
    TKUI_TREE_NAVIGATE_LEFT,
    TKUI_TREE_NAVIGATE_RIGHT
} tkui_tree_navigation_command;

/** @brief Action on a permanent ID; NONE does not require a tree or current node change. */
typedef enum tkui_tree_navigation_action
{
    TKUI_TREE_NAVIGATION_NONE,
    TKUI_TREE_NAVIGATION_CURRENT,
    TKUI_TREE_NAVIGATION_EXPAND,
    TKUI_TREE_NAVIGATION_COLLAPSE
} tkui_tree_navigation_action;

/** @brief A borrowed snapshot of the current host; -1 means no host/link. */
typedef struct tkui_tree_navigation_node
{
    int item, parent, first_child;
    int expanded, has_children_hint;
} tkui_tree_navigation_node;

/** @brief Delayed action; events and lazy loading are executed by the adapter after the calculation. */
typedef struct tkui_tree_navigation_result
{
    tkui_tree_navigation_action action;
    int item;
} tkui_tree_navigation_result;

/**
 * @brief Reads a live node of a valid acyclic forest without user calls.
 * @param context Borrowed context; NULL validity is determined by the adapter.
 * @param item Verified live non-negative permanent ID.
 * @param node Required snapshot output; all links not less than -1.
 * @return Does not return anything; does not change the tree or allocate memory.
 */
typedef void (*tkui_tree_navigation_read_fn)(const void *context,
                                             int item,
                                             tkui_tree_navigation_node *node);

/**
 * @brief Reconciliates the current node with visibility after branching or changing the discovery.
 * @param read A valid forest adapter with live links is required.
 * @param context Borrowing context before return; ownership is not transferred.
 * @param current Live permanent ID or -1 for missing current host.
 * @param result Required output: current either its outer collapsed ancestor, or -1.
 * @return OK or ARGUMENT; error saves the result, events and selection changes are performed by
 * the backend. Does not allocate memory, does not unfold branches; hint does not create visible
 * strings.
 */
tkui_status tkui_core_tree_visible_current(tkui_tree_navigation_read_fn read,
                                           const void *context,
                                           int current,
                                           int *result);

/**
 * @brief Calculates the visible current node in the UTF-8 model with a permanent ID check.
 * @param model Initialized model, not NULL; borrowed until returned.
 * @param current Live persistent ID or -1; removed IDs are not allowed.
 * @param result Mandatory output; saved on error, does not point inside the model.
 * @return OK or ARGUMENT; does not change revision, discovery, or selection, and does not allocate memory.
 */
tkui_status tkui_core_tree_model_visible_current(const tkui_tree_model *model,
                                                 int current,
                                                 int *result);

/**
 * @brief Calculates Left/Right on a single frame without changing the model and calling events.
 * @param node Snapshot required; ID/link from -1 to INT_MAX, tree is correct and acyclic.
 * @param command LEFT collapses or selects the parent; RIGHT expands or selects the child.
 * @param result Required output; saved on error, NONE contains item=-1.
 * @return OK or ARGUMENT; no selections, if item=-1 returns NONE. Hint allows an empty branch
 * to be unfolded; on an unfolded branch hint does not replace the actual child.
 */
tkui_status tkui_core_tree_navigate(const tkui_tree_navigation_node *node,
                                    tkui_tree_navigation_command command,
                                    tkui_tree_navigation_result *result);

/**
 * @brief Reads the UTF-8 model and computes the same command as the native TreeView.
 * @param model Initialized model, not NULL; borrowed until returned.
 * @param current Live permanent ID or -1; a hidden live node is also allowed.
 * @param command Hierarchical LEFT/RIGHT command without Ctrl modifier.
 * @param result Required exit; saved if ID/command/arguments are incorrect.
 * @return OK or ARGUMENT; does not change revision, selection, discovery, or strings, and does not allocate memory.
 */
tkui_status tkui_core_tree_model_navigate(const tkui_tree_model *model,
                                          int current,
                                          tkui_tree_navigation_command command,
                                          tkui_tree_navigation_result *result);

#ifdef __cplusplus
}
#endif
#endif
