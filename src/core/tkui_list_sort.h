/** @file tkui_list_sort.h @brief A stable sort transaction of the ListView UTF-8 model. */
#ifndef TACTIK_CORE_LIST_SORT_H
#define TACTIK_CORE_LIST_SORT_H
#include "tkui_list_selection.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Compares two source strings before rearranging the model.
 * @param model Borrowed invariant model, not NULL; lives until sort returns.
 * @param left The first row source index.
 * @param right The second line index.
 * @param column A logical column; 0 is available without headers.
 * @param context Borrowing data or NULL by callback contract.
 * @param result The mandatory output of the comparison in ascending order.
 * @return OK or undo error. Change model/state is prohibited; detected mutation cancels sorting
 * without callback change. Lifetime provided by caller.
 */
typedef tkui_status (*tkui_core_list_compare_fn)(
    const tkui_list_model *model, int left, int right, int column, void *context, int *result);
/**
 * @brief Stable sorts UTF-8 strings, keeping them in data/selected and porting current/anchor.
 * @param state A non-NULL, agreed state lives until returned; source_active is forbidden.
 * @param model Live internal model, not NULL; resources not released from callback.
 * @param column Zero or index of an existing column.
 * @param order ASCENDING/DESCENDING.
 * @param compare Optional comparison; NULL uses Unicode simple fold and scalar order.
 * @param context The borrowed context is compare or NULL.
 * @param changed Required output 0/1 for CHANGE; 0 for error.
 * @return OK or ARGUMENT/MEMORY/VALIDATION/error compare. Until success, strings/selection are
 * not changed; sorting prevents re-entry. Unicode order is not dependent on Windows version or
 * locale.
 */
tkui_status tkui_core_list_sort(tkui_list_state *state,
                                tkui_list_model *model,
                                int column,
                                tkui_list_view_sort_order order,
                                tkui_core_list_compare_fn compare,
                                void *context,
                                int *changed);
/**
 * @brief Sorts the parallel ID array along with the model rows.
 * @param state Borrowing state of the internal list, not NULL.
 * @param model A changeable model, not NULL.
 * @param column The logical number of the column.
 * @param order Sorting direction.
 * @param compare Optional callback comparison.
 * @param context Borrowing data callback or NULL.
 * @param changed Mandatory change of choice output.
 * @param ids Changeable IDs in the order of the model strings or NULL.
 * @return Sort result, if error order ID is saved.
 */
tkui_status tkui_core_list_sort_with_ids(tkui_list_state *state,
                                         tkui_list_model *model,
                                         int column,
                                         tkui_list_view_sort_order order,
                                         tkui_core_list_compare_fn compare,
                                         void *context,
                                         int *changed,
                                         uint64_t *ids);
#ifdef __cplusplus
}
#endif
#endif
