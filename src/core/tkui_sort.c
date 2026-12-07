/** @file tkui_sort.c @brief General binary stack sorting of indices with stable equality. */
#include "tkui_sort.h"

/** @brief Borrowing comparison and direction of one operation; no model change. */
typedef struct sort_context
{
    tkui_core_sort_compare_fn compare;
    void *context;
    tkui_list_view_sort_order order;
} sort_context;

/**
 * @brief Normalizes the sign without overflow and resolves the equality by the source index.
 * @param context Validated context, not NULL.
 * @param left First reference index.
 * @param right Second reference index.
 * @param result Required output -1/0/1; not used in case of error.
 * @return OK or the original callback error.
 */
static tkui_status compare_entries(const sort_context *context, int left, int right, int *result)
{
    int comparison;
    tkui_status status = context->compare(context->context, left, right, &comparison);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (comparison)
    {
        *result = comparison < 0 ? -1 : 1;
        if (context->order == TKUI_LIST_VIEW_SORT_DESCENDING)
        {
            *result = -*result;
        }
    }
    else
    {
        /* When descending, only the key comparison changes, not the order of the equal strings. */
        *result = left < right ? -1 : (left > right ? 1 : 0);
    }
    return TKUI_OK;
}

/**
 * @brief Restores the heap branch and immediately stops requests after a comparison error.
 * @param entries The array of source indexes, not NULL.
 * @param root Branch root 0..count-1.
 * @param count The number of elements in the array.
 * @param context Validated context, not NULL.
 * @return OK or compare error; child calculation does not overflow int.
 */
static tkui_status sift(int *entries, int root, int count, const sort_context *context)
{
    while (count > 1 && root <= (count - 2) / 2)
    {
        int child = root * 2 + 1;
        int temporary, comparison;
        tkui_status status;
        if (child + 1 < count)
        {
            status = compare_entries(context, entries[child], entries[child + 1], &comparison);
            if (status != TKUI_OK)
            {
                return status;
            }
            if (comparison < 0)
            {
                ++child;
            }
        }
        status = compare_entries(context, entries[root], entries[child], &comparison);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (comparison >= 0)
        {
            break;
        }
        temporary = entries[root];
        entries[root] = entries[child];
        entries[child] = temporary;
        root = child;
    }
    return TKUI_OK;
}

/**
 * @brief Sorts indexes, keeping the original model until successful return.
 * @param entries Replace 0..count-1; NULL is allowed only with count=0.
 * @param count The number of elements, non-negative.
 * @param compare Obligatory comparison in ascending order.
 * @param context Borrowed context or NULL by the compare contract.
 * @param order ASCENDING or DESCENDING.
 * @return OK or ARGUMENT/error compare; if error, partial rearrangement, no allocations.
 */
tkui_status tkui_core_sort_indices(int *entries,
                                   int count,
                                   tkui_core_sort_compare_fn compare,
                                   void *context,
                                   tkui_list_view_sort_order order)
{
    sort_context state;
    int index, end;
    tkui_status status;
    if (count < 0 || (count && !entries) || !compare ||
        (order != TKUI_LIST_VIEW_SORT_ASCENDING && order != TKUI_LIST_VIEW_SORT_DESCENDING))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    state.compare = compare;
    state.context = context;
    state.order = order;
    for (index = count / 2; index > 0;)
    {
        --index;
        status = sift(entries, index, count, &state);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    for (end = count - 1; end > 0; --end)
    {
        int temporary = entries[0];
        entries[0] = entries[end];
        entries[end] = temporary;
        status = sift(entries, 0, end, &state);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}
