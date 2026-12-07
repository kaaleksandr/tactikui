/** @file tkui_sort.h @brief Stable ordering of the base indexes without mutation of the model. */
#ifndef TACTIK_CORE_SORT_H
#define TACTIK_CORE_SORT_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Compares two source strings in ascending order.
 * @param context Borrowing context, NULL permission is determined by the adapter.
 * @param left The first source index is 0..count-1.
 * @param right The second reference index is 0..count-1.
 * @param result Required output: negative/zero/positive result, including INT_MIN.
 * @return OK or error, immediately interrupting sorting; model and index array not changed. The
 * backend holds the model lifetime and checks it after a user callback.
 */
typedef tkui_status (*tkui_core_sort_compare_fn)(void *context, int left, int right, int *result);
/**
 * @brief Stable sorts source indexes, maintaining the order of equal rows in both directions.
 * @param entries Variable permutation 0..count-1, usually identical; NULL is allowed at count=0.
 * @param count A non-negative number of indexes; the entries memory contains a minimum of count elements.
 * @param compare Obligation to compare the source strings, without changing entries.
 * @param context Borrowing context of the comparison or NULL by the contract compare.
 * @param order ASCENDING or DESCENDING; other values are ignored before referring to entries.
 * @return OK or ARGUMENT/error compare. In case of error entries can be partially reset; the
 * original model remains untouched. No allocations, O(n log n), additional memory O(1).
 */
tkui_status tkui_core_sort_indices(int *entries,
                                   int count,
                                   tkui_core_sort_compare_fn compare,
                                   void *context,
                                   tkui_list_view_sort_order order);
#ifdef __cplusplus
}
#endif
#endif
