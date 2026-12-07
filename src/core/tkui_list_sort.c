/** @file tkui_list_sort.c @brief Preparation of indexes and atomic rearrangement of UTF-8 strings. */
#include "tkui_list_sort.h"
#include "tkui_sort.h"
#include "tkui_case_fold_internal.h"
#include <string.h>

/** @brief Unchangeable snapshots protect continuation after user comparison. */
typedef struct list_sort_context
{
    tkui_list_state *state;
    tkui_list_state snapshot;
    tkui_list_model *model;
    uint64_t revision;
    tkui_core_list_row *rows;
    tkui_core_list_column *columns;
    int count, column_count, column;
    tkui_core_list_compare_fn compare;
    void *context;
} list_sort_context;

/**
 * @brief Compares the source strings and rejects continuation after callback mutation.
 * @param context Borrowed list_sort_context under guard, not NULL.
 * @param left The first tested source index.
 * @param right The second verified reference index.
 * @param result Required comparison output; not used if error.
 * @return OK or VALIDATION/callback error; after mutation, the strings are no longer read.
 */
static tkui_status compare_rows(void *context, int left, int right, int *result)
{
    list_sort_context *sort = (list_sort_context *)context;
    if (sort->compare)
    {
        tkui_status status =
            sort->compare(sort->model, left, right, sort->column, sort->context, result);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (sort->model->revision != sort->revision || sort->model->rows != sort->rows ||
            sort->model->columns != sort->columns || sort->model->count != sort->count ||
            sort->model->column_count != sort->column_count ||
            memcmp(sort->state, &sort->snapshot, sizeof(sort->snapshot)))
        {
            return TKUI_ERROR_VALIDATION;
        }
    }
    else
    {
        *result = tkui_core_utf8_case_compare(
            tkui_core_list_model_cell(sort->model, left, sort->column),
            tkui_core_list_model_cell(sort->model, right, sort->column));
    }
    return TKUI_OK;
}

/**
 * @brief Prepares the rearrangement, then publishes the strings and selection without callbacks/allotments.
 * @param state The live negotiated state of the internal list, not NULL.
 * @param model A live UTF-8 model, not NULL, guarantees the lifetime of the caller.
 * @param column A logical column; zero is allowed without headers.
 * @param order ASCENDING/DESCENDING.
 * @param compare Optional comparison; NULL uses Unicode simple fold.
 * @param context The borrowed context is compare or NULL.
 * @param changed Required output of changing current or indexes of selected strings.
 * @return OK or ARGUMENT/MEMORY/VALIDATION/compare error; failure does not publish the substitution.
 */
tkui_status tkui_core_list_sort(tkui_list_state *state,
                                tkui_list_model *model,
                                int column,
                                tkui_list_view_sort_order order,
                                tkui_core_list_compare_fn compare,
                                void *context,
                                int *changed)
{
    return tkui_core_list_sort_with_ids(
        state, model, column, order, compare, context, changed, NULL);
}

/**
 * @brief Replaces strings and optional external IDs in one set of loops.
 * @param state Borrowing state of the internal list, not NULL.
 * @param model The model, not NULL, is changed until returned.
 * @param column A logical column or 0 for a simple list.
 * @param order Sorting direction.
 * @param compare Optional callback comparison.
 * @param context Borrowing data callback or NULL.
 * @param changed Mandatory change of choice output.
 * @param ids A modifiable array of model->count identifiers or NULL.
 * @return OK or error of the original sorting, if fails the IDs are saved.
 */
tkui_status tkui_core_list_sort_with_ids(tkui_list_state *state,
                                         tkui_list_model *model,
                                         int column,
                                         tkui_list_view_sort_order order,
                                         tkui_core_list_compare_fn compare,
                                         void *context,
                                         int *changed,
                                         uint64_t *ids)
{
    list_sort_context sort;
    int *entries = NULL;
    int index, current, anchor;
    tkui_status status = TKUI_OK;
    if (!changed)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *changed = 0;
    if (!state || !model || state->sorting || state->source_active || column < 0 ||
        (column && column >= model->column_count) ||
        (order != TKUI_LIST_VIEW_SORT_ASCENDING && order != TKUI_LIST_VIEW_SORT_DESCENDING) ||
        state->current < -1 || state->current >= model->count || state->anchor < -1 ||
        state->anchor >= model->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->count > 1)
    {
        if ((size_t)model->count > SIZE_MAX / sizeof(*entries))
        {
            return TKUI_ERROR_MEMORY;
        }
        entries = (int *)tkui_alloc((size_t)model->count * sizeof(*entries));
        if (!entries)
        {
            return TKUI_ERROR_MEMORY;
        }
        for (index = 0; index < model->count; ++index)
        {
            entries[index] = index;
        }
    }
    state->sorting = 1;
    sort.state = state;
    memcpy(&sort.snapshot, state, sizeof(sort.snapshot));
    sort.model = model;
    sort.revision = model->revision;
    sort.rows = model->rows;
    sort.columns = model->columns;
    sort.count = model->count;
    sort.column_count = model->column_count;
    sort.column = column;
    sort.compare = compare;
    sort.context = context;
    if (entries)
    {
        status = tkui_core_sort_indices(entries, model->count, compare_rows, &sort, order);
    }
    if (status != TKUI_OK)
    {
        state->sorting = 0;
        tkui_free(entries);
        return status;
    }
    current = state->current;
    anchor = state->anchor;
    if (entries)
    {
        for (index = 0; index < model->count; ++index)
        {
            int original = entries[index];
            if (original == current)
            {
                state->current = index;
            }
            if (original == anchor)
            {
                state->anchor = index;
            }
            if (original != index && model->rows[original].selected)
            {
                *changed = 1;
            }
        }
        *changed |= current != state->current;
        /* Replacement loops require only one time string and do not change its ownership. */
        for (index = 0; index < model->count; ++index)
        {
            int destination = index, source = entries[index];
            tkui_core_list_row temporary;
            uint64_t temporary_id = ids ? ids[index] : 0;
            if (source == destination)
            {
                continue;
            }
            temporary = model->rows[destination];
            while (source != index)
            {
                model->rows[destination] = model->rows[source];
                if (ids)
                {
                    ids[destination] = ids[source];
                }
                entries[destination] = destination;
                destination = source;
                source = entries[destination];
            }
            model->rows[destination] = temporary;
            if (ids)
            {
                ids[destination] = temporary_id;
            }
            entries[destination] = destination;
        }
    }
    tkui_free(entries);
    state->sorting = 0;
    state->sort_column = column;
    state->sort_order = order;
    if (!++model->revision)
    {
        model->revision = 1;
    }
    return TKUI_OK;
}
