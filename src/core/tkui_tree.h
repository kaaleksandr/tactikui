/**
 * @file tkui_tree.h
 * @brief Bypass, links, and inherited tree flags without dependency on window platform.
 * @note The adapter reads the only backend state; no shadow tree is created. All operations are
 * performed sequentially in the UI thread. The tree must be acyclic, pointers must be active;
 * read/write/filter do not change the tree through re-entry.
 */
#ifndef TACTIK_CORE_TREE_H
#define TACTIK_CORE_TREE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Non-owning node links; next refers to neighbors of one parent. */
typedef struct tkui_core_tree_links
{
    void *parent, *first_child, *last_child, *next;
} tkui_core_tree_links;

/** @brief A snapshot of the logical data of the host; alive is set to a backend without a native type in the kernel. */
typedef struct tkui_core_tree_state
{
    tkui_core_tree_links links;
    uint64_t id;
    int alive, enabled, visible;
} tkui_core_tree_state;

/**
 * @brief Reads a logical snapshot of a node without allocating memory or changing the tree.
 * @param node Active backend node; not NULL, borrowed until returned.
 * @param state A mandatory exit, all fields of which must be filled in.
 * @param context Borrowing data from the adapter; NULL validity is determined by the backend.
 * @return It returns nothing; it does not save state or call user code.
 */
typedef void (*tkui_core_tree_read_fn)(const void *node,
                                       tkui_core_tree_state *state,
                                       void *context);

/**
 * @brief Replaces only the host links, keeping the rest of the backend data.
 * @param node The valid variable host; not NULL.
 * @param links Mandatory new non-proprietary links; borrowed until return.
 * @param context Borrowing data from the adapter; NULL validity is determined by the backend.
 * @return Returns nothing; does not invoke events, memory allocations, or re-entry.
 */
typedef void (*tkui_core_tree_write_fn)(void *node,
                                        const tkui_core_tree_links *links,
                                        void *context);

/** @brief Access to an existing tree; read is required, write is only needed for changes. */
typedef struct tkui_core_tree
{
    tkui_core_tree_read_fn read;
    tkui_core_tree_write_fn write;
    void *context;
} tkui_core_tree;

/**
 * @brief Checks the additional local visibility condition without bypassing the parents.
 * @param node A valid borrowed host; not NULL.
 * @param context Borrowing filter data; the NULL validity determines the calling code.
 * @return A non-zero value allows visibility; zero hides the branch.
 */
typedef int (*tkui_core_tree_visible_fn)(const void *node, void *context);

/**
 * @brief Checks the local availability of the host, regardless of visibility or ancestors.
 * @param tree Borrowing adapter from read; NULL returns zero.
 * @param node Read node or NULL.
 * @return Non-zero alive from backend or zero if NULL; no host memory is released.
 */
int tkui_core_tree_alive(const tkui_core_tree *tree, const void *node);

/**
 * @brief Finds the root of the parent chain without recursion.
 * @param tree Borrowing adapter from read; NULL returns NULL.
 * @param node The active node is either NULL; the tree is acyclic.
 * @return Borrowing root or NULL if no host or adapter is present.
 */
void *tkui_core_tree_root(const tkui_core_tree *tree, const void *node);

/**
 * @brief Returns the next preorder node, limited by the given subtree.
 * @param tree Borrowing adapter from read; NULL returns NULL.
 * @param node The active current node within the root; NULL terminates the bypass.
 * @param root The current bypass root; NULL terminates the bypass.
 * @return The borrowed next node is either NULL at the end; hidden and dead nodes are not skipped.
 */
void *tkui_core_tree_next(const tkui_core_tree *tree, const void *node, const void *root);

/**
 * @brief Looks for a live node by a fixed number within the subtree.
 * @param tree Borrowing adapter from read; NULL returns NULL.
 * @param root The valid root or NULL; the preorder order.
 * @param id A non-zero number is sought; zero is never found.
 * @return The first live node with id or NULL; hidden/disabled nodes are available for search.
 */
void *tkui_core_tree_find(const tkui_core_tree *tree, const void *root, uint64_t id);

/**
 * @brief Checks enabled on the host and all ancestors regardless of the window system dependency.
 * @param tree Borrowing adapter from read; NULL returns zero.
 * @param node The active node or NULL for an empty chain.
 * @return 1, if the chain does not contain disabled nodes; an empty chain is allowed.
 */
int tkui_core_tree_enabled(const tkui_core_tree *tree, const void *node);

/**
 * @brief Checks visible at the host and ancestors, applying additional backend rules.
 * @param tree Borrowing adapter from read; NULL returns zero.
 * @param node The active node or NULL for an empty chain.
 * @param filter A non-changing local filter, e.g. active tab; NULL is allowed.
 * @param context Borrowing data filter; ignored by NULL filter.
 * @return 1, if the entire string is visible and allowed filter; empty string is allowed.
 */
int tkui_core_tree_visible(const tkui_core_tree *tree,
                           const void *node,
                           tkui_core_tree_visible_fn filter,
                           void *context);

/**
 * @brief Adds the disconnected host to the end of the child list without allocating memory.
 * @param tree Borrowed adapter with read and write; NULL is rejected.
 * @param parent The active parent; not NULL.
 * @param node The active host is not in the child list; its parent is NULL or parent.
 * @return 1 for success; 0 for invalid arguments, re-enable, or cycle without changes.
 * @note Existing node children are preserved; the pre-set parent allows the creation of a
 * native resource before the node is listed. The node is not passed to the kernel.
 */
int tkui_core_tree_append(const tkui_core_tree *tree, void *parent, void *node);

/**
 * @brief Removes a node from the child list, preserving its subtree and memory.
 * @param tree Borrowed adapter with read and write; NULL is rejected.
 * @param node The active child node; NULL or root returns zero.
 * @param retain_parent A non-zero value retains a reference to the previous parent for cleaning.
 * @return 1 after exclusion, 0 if no host found; communications remain unchanged when failing.
 * @note With retain_parent, the next detach returns 0. This reference is allowed until the
 * parent is released and is needed to undo native gestures before the resource is destroyed.
 */
int tkui_core_tree_detach(const tkui_core_tree *tree, void *node, int retain_parent);

#ifdef __cplusplus
}
#endif
#endif
