/** @file tkui_combo_edit.h @brief Transactions ComboBox with list and common UTF-8 editor. */
#ifndef TACTIK_CORE_COMBO_EDIT_H
#define TACTIK_CORE_COMBO_EDIT_H
#include "tkui_combo_model.h"
#include "tkui_widget_state.h"
#include "tkui_edit_model.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Finds the first complete Unicode simple fold match.
 * @param items A valid UTF-8 model or NULL.
 * @param text Strict UTF-8 with zero or NULL.
 * @return Index either -1 for absence/error; no allocations and model change.
 */
int tkui_core_combo_edit_match(const tkui_combo_model *items, const char *text);

/**
 * @brief Adds the first possible prefix match without changing the selected item.
 * @param items A valid UTF-8 model, not NULL; strings and data remain unchanged.
 * @param editor Live editor, not NULL; non-empty input and empty selection at the end are required.
 * @param index Required output of the complement index either -1 without match/on error.
 * @return OK or ARGUMENT/MEMORY/VALIDATION; errors are saved by the editor and list. Unicode
 * simple fold compares the prefix, its source bytes are saved. Limit or graphem-incompatible
 * captions are skipped; callbacks, dirty and IME are controlled by the caller.
 */
tkui_status tkui_core_combo_edit_complete(const tkui_combo_model *items,
                                          tkui_edit_model *editor,
                                          int *index);

/**
 * @brief Accumulates a closed list wheel and computes a limited index without callbacks.
 * @param state State with index -1..count-1 and final balance wheel (-1, 1), not NULL.
 * @param count A non-negative number of points; zero clears the balance.
 * @param delta Vertical steps: positive to start; NaN/Inf ignored, limit +/-1024.
 * @return The index to commit or the previous index without a full step; NULL returns -1. The
 * selection, text, and revision are not changed; without a selection the first full step
 * selects a null item.
 */
int tkui_core_combo_wheel(tkui_combo_state *state, int count, double delta);

/**
 * @brief Atomarly selects the item and writes the exact caption in the editor.
 * @param state A live logical state, not NULL; index must match items.
 * @param items Borrowed item model, not NULL.
 * @param editor Live editor, not NULL; program writing is allowed even when read-only.
 * @param index Existing index or -1 to deselect and clear the text.
 * @return OK or ARGUMENT/FORMAT/MEMORY; error saves selection, text, history, and revision.
 */
tkui_status tkui_core_combo_edit_select(tkui_combo_state *state,
                                        const tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        int index);

/**
 * @brief Inserts a paragraph and agrees to a selection/text without an intermediate published state.
 * @param state A live variable state, not NULL; index corresponds to items.
 * @param items Live variable model of items, not NULL; ownership is retained.
 * @param editor Live editor, not NULL; do not change from another thread.
 * @param index Position limited by the range 0..count.
 * @param text Copyable strict UTF-8 or NULL for empty; model/editor alias allowed.
 * @param data Borrowing data is either NULL.
 * @return OK or ARGUMENT/FORMAT/MEMORY; the first item is selected, the previous selection is
 * moved. Error saves all three models; if no selection, free text is saved.
 */
tkui_status tkui_core_combo_edit_insert(tkui_combo_state *state,
                                        tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        int index,
                                        const char *text,
                                        void *data);

/**
 * @brief Removes an item, selecting the next or previous one when the selected one is deleted.
 * @param state A live variable state, not NULL; index corresponds to items.
 * @param items A live, variable model, not NULL.
 * @param editor Live editor, not NULL; the text of the selected item is replaced atomically.
 * @param index Existing index 0..count-1.
 * @return OK or ARGUMENT/FORMAT/MEMORY; the last selected item is replaced with empty text. If
 * no selection is made, free text is retained; error saves all models.
 */
tkui_status tkui_core_combo_edit_remove(tkui_combo_state *state,
                                        tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        int index);

/**
 * @brief Replaces the paragraph caption with the text of the selected value.
 * @param state A live variable state, not NULL; index corresponds to items.
 * @param items A live, variable model, not NULL.
 * @param editor Live editor, not NULL.
 * @param index Existing index 0..count-1.
 * @param text Copyable strict UTF-8 or NULL; model/editor alias allowed.
 * @return OK or ARGUMENT/FORMAT/MEMORY; data and order are saved, error is atomic.
 */
tkui_status tkui_core_combo_edit_set_text(tkui_combo_state *state,
                                          tkui_combo_model *items,
                                          tkui_edit_model *editor,
                                          int index,
                                          const char *text);
/**
 * @brief Atomically validates free text according to the insertion policy.
 * @param state Live state with index -1..items->count-1, not NULL.
 * @param items Live UTF-8 model, not NULL; new items get data=NULL, replacement saves data.
 * @param editor Live editor, not NULL; prepare requires strict compliance with UTF-16 max_length.
 * @param text Strict UTF-8 with zero, not NULL; items/editor string alias is allowed.
 * @param policy NONE..ALPHABETICAL; the matching item has priority over the insert.
 * @return OK or ARGUMENT/FORMAT/MEMORY; error saves all models and undoes. Unicode 17 simple
 * fold determines matching and scalar alphabetical order without locale. NONE saves unknown
 * text without selection; REPLACE without selection adds to the end. Validation, events and
 * editable check are performed by the caller before this transaction.
 */
tkui_status tkui_core_combo_edit_submit(tkui_combo_state *state,
                                        tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        const char *text,
                                        tkui_combo_insert_policy policy);

/**
 * @brief Confirms the input and atomically replaces its own snapshot of the accepted value.
 * @param state Live state of the selection, not NULL.
 * @param items A live UTF-8 model, not NULL.
 * @param editor Live editor, not NULL; draft may differ from snapshot.
 * @param text Strict UTF-8, not NULL; editor alias, items and previous snapshot are allowed.
 * @param policy The allowed policy is NONE..ALPHABETICAL.
 * @param committed The address of the tkui_alloc snapshot, independent of items/editor, or
 * NULL-string; the address itself is mandatory; on success the old string is released, the new
 * one is released by the caller via tkui_free.
 * @return OK or ARGUMENT/FORMAT/MEMORY; error saves the snapshot and all three models. The
 * snapshot contains the canonical caption of the matching item or the accepted free text.
 */
tkui_status tkui_core_combo_edit_submit_saved(tkui_combo_state *state,
                                              tkui_combo_model *items,
                                              tkui_edit_model *editor,
                                              const char *text,
                                              tkui_combo_insert_policy policy,
                                              char **committed);

#ifdef __cplusplus
}
#endif
#endif
