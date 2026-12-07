/** @file tkui_tree_model.h @brief A UTF-8-compliant TreeView model without windows and a drawing cache. */
#ifndef TACTIK_CORE_TREE_MODEL_H
#define TACTIK_CORE_TREE_MODEL_H
#include "tactik/tui.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The permanent ID is equal to the index; text=NULL marks a remote node, data is borrowed. */
typedef struct tkui_core_tree_item
{
    char *text;
    void *data;
    int parent, first_child, last_child, previous, next, depth;
    int expanded, has_children_hint;
    tkui_tree_check_state check_state, selection_state;
} tkui_core_tree_item;

/**
 * @brief Model with permanent IDs; requires init before first use.
 * @note The array and fields are read-only to the adapter. -1 means no connection. Errors save
 * resources and revision; clear saves next_id, dispose ends the ID lifetime. All calls are
 * sequential; events, current node, and geometry belong to the controller.
 */
typedef struct tkui_tree_model
{
    tkui_core_tree_item *items;
    int count, capacity, next_id, first, last;
    uint64_t revision;
} tkui_tree_model;

/** @brief Independent geometric record of the visible string; ID and depth removed at build. */
typedef struct tkui_core_tree_row
{
    int item, depth;
} tkui_core_tree_row;

/**
 * @brief A snapshot of the visible strings and reverse indexes; null write is allowed.
 * @note rows owns a single buffer, indices point inside; fields are read-only. The snapshot
 * does not own the model, rows, or data and is effective after the model is changed/deleted.
 */
typedef struct tkui_tree_projection
{
    tkui_core_tree_row *rows;
    int *indices;
    int count, next_id;
    uint64_t revision;
} tkui_tree_projection;

/**
 * @brief Initializes an empty model without any selections.
 * @param model Mandatory entry without own resources.
 * @return Returns nothing; first/last=-1, revision=1.
 */
void tkui_core_tree_model_init(tkui_tree_model *model);

/**
 * @brief Removes all nodes, keeping the backup and ID history.
 * @param model Initialized model is either NULL; data is not released.
 * @return Returns nothing; no allocations, old IDs remain invalid.
 */
void tkui_core_tree_model_clear(tkui_tree_model *model);

/**
 * @brief Releases the rows and the node array.
 * @param model Initialized model or NULL.
 * @return Returns nothing; the record is returned to the init state, data is not released.
 */
void tkui_core_tree_model_dispose(tkui_tree_model *model);

/**
 * @brief Reads the live node by a permanent ID.
 * @param model Initialized model or NULL.
 * @param item Permanent ID; negative and deleted numbers are invalid.
 * @return Borrowed node before mutation or NULL with incorrect ID/model.
 */
const tkui_core_tree_item *tkui_core_tree_model_item(const tkui_tree_model *model, int item);

/**
 * @brief Reserves space for persistent IDs, including remote ones.
 * @param model Initialized model, not NULL.
 * @param capacity Non-negative capacity; less than the existing one does not change anything.
 * @return OK or ARGUMENT/MEMORY; data, ID and revision are preserved even when growing.
 */
tkui_status tkui_core_tree_model_reserve(tkui_tree_model *model, int capacity);

/**
 * @brief Creates an independent copy for preparing the backend atomic transaction.
 * @param source Initialized source, not NULL.
 * @param result Initialized destination, not NULL; alias source allowed.
 * @return OK or ARGUMENT/MEMORY; error saves both models, data remains borrowed.
 */
tkui_status tkui_core_tree_model_clone(const tkui_tree_model *source, tkui_tree_model *result);

/**
 * @brief Inserts a node without re-using the old IDs.
 * @param model Initialized model, not NULL.
 * @param parent The parent's live ID or -1 for the root.
 * @param before A live parent child or -1 to insert last.
 * @param text The copyable is strict UTF-8, not NULL; own string alias allowed.
 * @param data Borrowing data is either NULL; the model does not release it.
 * @param item Required output ID; saved on error, should not point inside the model.
 * @return OK or ARGUMENT/MEMORY; if error occurs, the capacity and revision are also unchanged.
 * The new child inherits the full choice of the parent, keeping the agreed aggregates without
 * bypassing the ancestors.
 */
tkui_status tkui_core_tree_model_insert(
    tkui_tree_model *model, int parent, int before, const char *text, void *data, int *item);

/**
 * @brief Atomically replaces the host's own caption.
 * @param model Initialized model, not NULL.
 * @param item Live Permanent ID.
 * @param text Copyable strict UTF-8, not NULL; alias allowed.
 * @return OK or ARGUMENT/MEMORY; errors save the previous string and revision.
 */
tkui_status tkui_core_tree_model_set_text(tkui_tree_model *model, int item, const char *text);

/**
 * @brief Changes the borrowed user credentials of a single host.
 * @param model Initialized model, not NULL.
 * @param item Live Permanent ID.
 * @param data Borrowing data is either NULL; old and new data are not released.
 * @return OK or ARGUMENT; no allocations, the previous pointer retains the revision.
 */
tkui_status tkui_core_tree_model_set_data(tkui_tree_model *model, int item, void *data);

/**
 * @brief Specifies the existence of children not yet implemented for lazy loading by the controller.
 * @param model Initialized model, not NULL.
 * @param item Live Permanent ID.
 * @param has_children_hint A non-zero value allows the discovery marker even without children.
 * @return OK or ARGUMENT; no events/allotments, the previous flag preserves the revision.
 */
tkui_status tkui_core_tree_model_set_children_hint(tkui_tree_model *model,
                                                   int item,
                                                   int has_children_hint);

/**
 * @brief Changes the independent tag of the application without affecting the branch selection.
 * @param model Initialized model, not NULL.
 * @param item Live Permanent ID.
 * @param state UNCHECKED/CHECKED/MIXED; other values are not allowed.
 * @return OK or ARGUMENT; no events/allotments, the previous check mark preserves the revision.
 */
tkui_status tkui_core_tree_model_set_check(tkui_tree_model *model,
                                           int item,
                                           tkui_tree_check_state state);

/**
 * @brief Changes the discovery of a node without events and selections.
 * @param model Initialized model, not NULL.
 * @param item Live Permanent ID.
 * @param expanded A non-zero value reveals the implemented branch.
 * @return OK or ARGUMENT; the previous state is retained by the revision, lazy loading is performed by the controller.
 */
tkui_status tkui_core_tree_model_set_expanded(tkui_tree_model *model, int item, int expanded);

/**
 * @brief Changes the multiple selection of the implemented branch and aggregates the choice of ancestors.
 * @param model Initialized model, not NULL; single choice serves controller.
 * @param item Live branch root ID, disclosure is not considered.
 * @param selected A non-zero value selects the entire branch; zero deselects.
 * @return OK or ARGUMENT; no allocations, check_state is not changed, previous selection does not change revision.
 */
tkui_status tkui_core_tree_model_select(tkui_tree_model *model, int item, int selected);

/**
 * @brief Checks the parent relationship of a branch node.
 * @param model Initialized model or NULL.
 * @param root The branch root live ID.
 * @param item A live checkable ID, including the root itself.
 * @return 1 if belonging, otherwise 0; no allocations.
 */
int tkui_core_tree_model_contains(const tkui_tree_model *model, int root, int item);

/**
 * @brief Continues a direct bypass of the forest without recursion.
 * @param model Initialized model or NULL.
 * @param item The live ID of the current host; -1 starts bypassing from the first root.
 * @param visible_only A non-zero value omits the descendants of the folded nodes.
 * @return The next ID is either -1 at the end/on failure; the current host must belong to the bypass.
 */
int tkui_core_tree_model_next(const tkui_tree_model *model, int item, int visible_only);

/**
 * @brief Moves a branch with loop and depth checks before link changes.
 * @param model Initialized model, not NULL.
 * @param item The live ID of the portable branch.
 * @param parent A new parent is either alive or -1; the child item is not allowed.
 * @param before A live parent child or -1 for the end; item itself means the previous position.
 * @return OK or ARGUMENT/MEMORY; no allocations, errors and previous position save revision.
 * The selection of the port branch is saved; the aggregates of both parent chains are
 * recalculated.
 */
tkui_status tkui_core_tree_model_move(tkui_tree_model *model, int item, int parent, int before);

/**
 * @brief Removes the entire branch, keeping the remaining nodes with their permanent numbers.
 * @param model Initialized model, not NULL.
 * @param item The live ID of the branch being removed.
 * @return OK or ARGUMENT; no recursion/allocations, no data released. The selection of
 * remaining nodes is retained; partial selection of parent nodes is reconciled with removal of
 * children.
 */
tkui_status tkui_core_tree_model_remove(tkui_tree_model *model, int item);

/**
 * @brief Stable sorts child captions by Unicode simple case fold without changing ID.
 * @param model Initialized model, not NULL.
 * @param parent The parent's live ID or -1 for roots.
 * @param recursive A non-zero value includes all implemented nested branches.
 * @param descending A non-zero value sets decreasing; equal captions preserve order.
 * @return OK or ARGUMENT/MEMORY; error saves model and revision, previous order is revision.
 * Selection, discovery, data and depths are preserved; empty groups and strings do not allocate
 * memory.
 */
tkui_status tkui_core_tree_model_sort(tkui_tree_model *model,
                                      int parent,
                                      int recursive,
                                      int descending);

/**
 * @brief Atomarly constructs an independent projection of the unfolded branches without recursion.
 * @param model Initialized immutable model, not NULL; does not transfer ownership.
 * @param result Null/live projection, not NULL; the old buffer is replaced only on success.
 * @return OK or ARGUMENT/MEMORY; error saves previous projection and model. The reverse map
 * contains -1 for hidden and removed IDs; generation is copied from model.
 */
tkui_status tkui_core_tree_projection_build(const tkui_tree_model *model,
                                            tkui_tree_projection *result);

/**
 * @brief Releases its own snapshot of strings without referring to the source model.
 * @param projection Zero/live projection or NULL.
 * @return Returns nothing; the record is reset, the model and data are unaffected.
 */
void tkui_core_tree_projection_dispose(tkui_tree_projection *projection);

/**
 * @brief Finds the index of the published ID in constant time.
 * @param projection Zero/live projection or NULL.
 * @param item Persistent ID removed at build; negative values are not allowed.
 * @return Index 0..count-1 or -1 for hidden/remote/unknown host.
 */
int tkui_core_tree_projection_index(const tkui_tree_projection *projection, int item);

#ifdef __cplusplus
}
#endif
#endif
