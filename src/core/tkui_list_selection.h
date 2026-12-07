/** @file tkui_list_selection.h @brief General rules for selecting ListView/ListBox without windows and text. */
#ifndef TACTIK_CORE_LIST_SELECTION_H
#define TACTIK_CORE_LIST_SELECTION_H
#include "tkui_widget_state.h"
#include "tkui_list_model.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Returns a string mark without allocations, events, and re-entry.
 * @param context Borrowed adapter context, NULL validity determines backend.
 * @param index Checked index 0..count-1.
 * @return Mandatory address selected (0/1), valid until the end of the operation.
 */
typedef int *(*tkui_list_selected_fn)(void *context, int index);

/**
 * @brief Borrowing access to status and bookmarks; callbacks do not change the list structure.
 * @note state stores the allowed mode and current/anchor in -1..count-1. selected is required.
 * revision is optional; when changing the selection the generation increases with a zero.
 */
typedef struct tkui_list_selection
{
    tkui_list_state *state;
    int count;
    tkui_list_selected_fn selected;
    void *context;
    uint64_t *revision;
} tkui_list_selection;

/**
 * @brief Moves the current string and the anchor, leaving only the anchor selected.
 * @param selection A valid adapter or NULL.
 * @param index The index -1..count-1; in NO_SELECTION only moves the current string.
 * @return 0/1 for CHANGE, -1 for no change argument error.
 */
int tkui_core_list_select_only(const tkui_list_selection *selection, int index);

/**
 * @brief Applies user choice while preserving native modifier rules.
 * @param selection A valid adapter or NULL.
 * @param index Existing string 0..count-1.
 * @param control A non-zero value corresponds to Ctrl.
 * @param shift A non-zero value corresponds to Shift; range only in EXTENDED.
 * @param toggle Click/Space switches the checkbox to MULTIPLE, EXTENDED requires Ctrl.
 * @return 0/1 for CHANGE, -1 for error; no allocations or events.
 */
int tkui_core_list_choose(
    const tkui_list_selection *selection, int index, int control, int shift, int toggle);

/**
 * @brief Changes the selection mode with the current string saved to NO_SELECTION.
 * @param selection A valid adapter or NULL.
 * @param mode SINGLE/EXTENDED/NO_SELECTION/MULTIPLE.
 * @return 0/1 for CHANGE, -1 for error; SINGLE saves the current selected or first mark.
 */
int tkui_core_list_selection_mode(const tkui_list_selection *selection,
                                  tkui_list_view_selection_mode mode);

/**
 * @brief Programmatically changes the string mark and negotiates current/anchor.
 * @param selection A valid adapter or NULL.
 * @param index Existing string 0..count-1.
 * @param selected Zero unchecks; a non-zero value is forbidden in NO_SELECTION.
 * @return 0/1 for CHANGE, -1 for error; SINGLE clears the remaining checkboxes.
 */
int tkui_core_list_set_selected(const tkui_list_selection *selection, int index, int selected);

/**
 * @brief Bonds the state and the common model for the duration of a single selection operation.
 * @param state Borrowed negotiated state or NULL.
 * @param model Borrowed live model or NULL; do not change strings before operation.
 * @return The non-owning adapter; NULL returns the adapter rejected by operations.
 */
tkui_list_selection tkui_core_list_selection_model(tkui_list_state *state, tkui_list_model *model);

/**
 * @brief Match indexes after successful insertion of an unselected string.
 * @param selection Adapter with new count and old current/anchor/top; not NULL.
 * @param index Actual insertion index 0..count-1.
 * @return 0/1 for CHANGE, -1 for error; does not change revision, no allocations, no events.
 */
int tkui_core_list_after_insert(const tkui_list_selection *selection, int index);

/**
 * @brief Reconciliates indexes and neighbor selection after successful string deletion.
 * @param selection Adapter with new count and old current/anchor/top; not NULL.
 * @param index The old index of the deleted string is 0..count.
 * @param was_selected A mark of a deleted string, zero or non-zero.
 * @param policy DEFAULT/CLEAR clears current; NEXT selects the next or last row.
 * @return 0/1 for CHANGE, -1 for error; the revision is updated by the model operation.
 */
int tkui_core_list_after_remove(const tkui_list_selection *selection,
                                int index,
                                int was_selected,
                                tkui_selection_after_remove policy);

/**
 * @brief Atomically inserts the UTF-8 string and negotiates the selection only after success.
 * @param state The internal model's agreed state, not NULL.
 * @param model Live UTF-8 model, not NULL; virtual source is not used.
 * @param index Position limited by 0..count.
 * @param text Copyable strict UTF-8 or NULL for empty; alias allowed.
 * @param data Borrowed pointer or NULL.
 * @param changed Required output 0/1 for CHANGE; error writes 0.
 * @return OK or ARGUMENT/MEMORY; error saves the model and state entirely.
 */
tkui_status tkui_core_list_insert(tkui_list_state *state,
                                  tkui_list_model *model,
                                  int index,
                                  const char *text,
                                  void *data,
                                  int *changed);

/**
 * @brief Removes the UTF-8 string and negotiates the selection without allocations.
 * @param state The internal model's agreed state, not NULL.
 * @param model Live UTF-8 model, not NULL; data is not released.
 * @param index Existing string 0..count-1.
 * @param policy DEFAULT/CLEAR/NEXT.
 * @param changed Required output 0/1 for CHANGE; error writes 0.
 * @return OK or ARGUMENT; error saves model and state.
 */
tkui_status tkui_core_list_remove(tkui_list_state *state,
                                  tkui_list_model *model,
                                  int index,
                                  tkui_selection_after_remove policy,
                                  int *changed);

#ifdef __cplusplus
}
#endif
#endif
