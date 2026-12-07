/** @file tkui_list_source_state.c @brief Thinned out resetting of the external ListView model selection. */
#include "tkui_list_source_state.h"
#include <limits.h>

/**
 * @brief Tests the thinned choice's own invariants without callbacks.
 * @param selected Borrowed array or NULL at count=0.
 * @param count The number of images to be checked.
 * @return 1 for increasing non-negative indices and non-zero IDs, otherwise 0.
 */
static int selection_valid(const tkui_list_source_selection *selected, int count)
{
    int index;
    if (count < 0 || (count && !selected))
    {
        return 0;
    }
    for (index = 0; index < count; ++index)
    {
        if (!selected[index].id || selected[index].index < 0 ||
            (index && selected[index - 1].index >= selected[index].index))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Finds a boundary in a sorted thinned selection without a linear bypass.
 * @param selected Borrowing ordered images; NULL at count=0.
 * @param count A non-negative number of images.
 * @param index The desired index, including negative values.
 * @return Position 0..count or -1 if arguments are incorrect; array is not changed.
 */
int tkui_core_list_source_lower_bound(const tkui_list_source_selection *selected,
                                      int count,
                                      int index)
{
    int first = 0;
    if (count < 0 || (count && !selected))
    {
        return -1;
    }
    while (count > 0)
    {
        int step = count / 2;
        int middle = first + step;
        if (selected[middle].index < index)
        {
            first = middle + 1;
            count -= step + 1;
        }
        else
        {
            count = step;
        }
    }
    return first;
}

/**
 * @brief Selects snapshots with protection of array size in x86 and number in int.
 * @param count Positive number of images in the extended view.
 * @return Custom array for tkui_free or NULL if memory limit/out of memory.
 */
static tkui_list_source_selection *allocate_selection(int64_t count)
{
    if (count <= 0 || count > INT_MAX ||
        (uint64_t)count > SIZE_MAX / sizeof(tkui_list_source_selection))
    {
        return NULL;
    }
    return (tkui_list_source_selection *)tkui_alloc((size_t)count *
                                                    sizeof(tkui_list_source_selection));
}

/**
 * @brief Creates an independent range selection, preserving the original snapshots on failure.
 * @param source Borrowed checked source with callbacks, not NULL.
 * @param selected The previously sorted selection; NULL is allowed with selected_count=0.
 * @param selected_count The non-negative number of previous images.
 * @param first First index or -1 for an empty range with last=-1.
 * @param last Last index inclusive; no more than source->count-1.
 * @param add A non-zero value merges the range with the previous selection.
 * @param entries Mandatory possessive output for tkui_free; NULL on error/empty selection.
 * @param count Mandatory output of the number of new snapshots; 0 on error.
 * @return OK or ARGUMENT/MEMORY/callback error; partial resources are released.
 */
tkui_status tkui_core_list_source_range(const tkui_list_source_index *source,
                                        const tkui_list_source_selection *selected,
                                        int selected_count,
                                        int first,
                                        int last,
                                        int add,
                                        tkui_list_source_selection **entries,
                                        int *count)
{
    tkui_list_source_selection *candidate;
    int before = 0, after = selected_count, position, index, target = 0;
    int64_t wanted;
    if (entries)
    {
        *entries = NULL;
    }
    if (count)
    {
        *count = 0;
    }
    if (!entries || !count || !source || source->count < 0 || !source->get_id || !source->find_id ||
        !selection_valid(selected, selected_count) ||
        (selected_count && selected[selected_count - 1].index >= source->count) ||
        !((first == -1 && last == -1) || (first >= 0 && first <= last && last < source->count)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    wanted = first < 0 ? 0 : (int64_t)last - first + 1;
    if (add)
    {
        before = tkui_core_list_source_lower_bound(selected, selected_count, first);
        after = tkui_core_list_source_lower_bound(selected, selected_count, last + 1);
        wanted += (int64_t)before + selected_count - after;
    }
    if (!wanted)
    {
        return TKUI_OK;
    }
    candidate = allocate_selection(wanted);
    if (!candidate)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (position = 0; position < before; ++position)
    {
        candidate[target++] = selected[position];
    }
    position = before;
    for (index = first; first >= 0 && index <= last; ++index)
    {
        tkui_list_source_selection entry;
        entry.index = index;
        if (add && position < after && selected[position].index == index)
        {
            entry.id = selected[position++].id;
        }
        else
        {
            int inverse;
            tkui_status status = source->get_id(source->context, index, &entry.id);
            if (status == TKUI_OK && !entry.id)
            {
                status = TKUI_ERROR_ARGUMENT;
            }
            if (status == TKUI_OK)
            {
                status = source->find_id(source->context, entry.id, &inverse);
                if (status == TKUI_OK && inverse != index)
                {
                    status = TKUI_ERROR_ARGUMENT;
                }
            }
            if (status != TKUI_OK)
            {
                tkui_free(candidate);
                return status;
            }
        }
        candidate[target++] = entry;
    }
    for (position = after; add && position < selected_count; ++position)
    {
        candidate[target++] = selected[position];
    }
    *entries = candidate;
    *count = target;
    return TKUI_OK;
}

/**
 * @brief Copy the thinned selection, excluding the specified mark without calling the source.
 * @param selected Borrowing ordered images; NULL when selected_count=0.
 * @param selected_count A non-negative number of images.
 * @param index Non-negative removable index, may be absent.
 * @param entries Mandatory possessive output for tkui_free; NULL on error/empty selection.
 * @param count Required output of array size; 0 on error.
 * @return OK or ARGUMENT/MEMORY; the input is saved on any output.
 */
tkui_status tkui_core_list_source_remove(const tkui_list_source_selection *selected,
                                         int selected_count,
                                         int index,
                                         tkui_list_source_selection **entries,
                                         int *count)
{
    tkui_list_source_selection *candidate;
    int position, target = 0, wanted;
    if (entries)
    {
        *entries = NULL;
    }
    if (count)
    {
        *count = 0;
    }
    if (!entries || !count || index < 0 || !selection_valid(selected, selected_count))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    position = tkui_core_list_source_lower_bound(selected, selected_count, index);
    wanted = selected_count - (position < selected_count && selected[position].index == index);
    if (!wanted)
    {
        return TKUI_OK;
    }
    candidate = allocate_selection(wanted);
    if (!candidate)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (position = 0; position < selected_count; ++position)
    {
        if (selected[position].index != index)
        {
            candidate[target++] = selected[position];
        }
    }
    *entries = candidate;
    *count = wanted;
    return TKUI_OK;
}

/**
 * @brief Checks the ID of an existing index and its reverse mapping.
 * @param source Verified fixed source, not NULL.
 * @param index Index 0..count-1.
 * @param id Requires non-zero ID output.
 * @return OK or callback error/reverse display violation.
 */
static tkui_status checked_id(const tkui_list_source_index *source,
                              int index,
                              tkui_list_view_item_id *id)
{
    int inverse;
    tkui_status status = source->get_id(source->context, index, id);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!*id)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = source->find_id(source->context, *id, &inverse);
    return status != TKUI_OK ? status : (inverse == index ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Prepares an atomic selection of virtual strings with the semantics of native input.
 * @param source Borrowed fixed source with callbacks, not NULL.
 * @param previous Borrowed state with current/anchor/selection_mode allowed, not NULL.
 * @param selected Borrowing ordered images; NULL when selected_count=0.
 * @param selected_count A non-negative number of images.
 * @param index New current line or -1.
 * @param control Non-zero Ctrl; MULTIPLE input returns 1, program selection returns 0.
 * @param shift Non-zero Shift expands the range; MULTIPLE ignores it when control.
 * @param toggle A non-zero value switches the check mark when Ctrl/MULTIPLE is pressed.
 * @param result Required exit with custom entries for tkui_free; error saves exit.
 * @return OK or ARGUMENT/MEMORY/callback error; previous selection and state remain unchanged.
 */
tkui_status tkui_core_list_source_choose(const tkui_list_source_index *source,
                                         const tkui_list_state *previous,
                                         const tkui_list_source_selection *selected,
                                         int selected_count,
                                         int index,
                                         int control,
                                         int shift,
                                         int toggle,
                                         tkui_list_source_change *result)
{
    tkui_list_source_change candidate = { 0 };
    tkui_status status = TKUI_OK;
    int position, first, last, replace = 1, add = 0, remove = 0;
    if (!source || source->count < 0 || !source->get_id || !source->find_id || !previous ||
        !result || !selection_valid(selected, selected_count) ||
        (selected_count && selected[selected_count - 1].index >= source->count) || index < -1 ||
        index >= source->count || previous->current < -1 || previous->current >= source->count ||
        previous->anchor < -1 || previous->anchor >= source->count ||
        previous->selection_mode < TKUI_LIST_VIEW_SINGLE_SELECTION ||
        previous->selection_mode > TKUI_LIST_VIEW_MULTIPLE_SELECTION)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    candidate.state = *previous;
    candidate.state.current = candidate.state.anchor = index;
    candidate.state.source_current_id = candidate.state.source_anchor_id = 0;
    if (index >= 0)
    {
        status = checked_id(source, index, &candidate.state.source_current_id);
        if (status != TKUI_OK)
        {
            return status;
        }
        candidate.state.source_anchor_id = candidate.state.source_current_id;
    }
    first = last = index;
    if (previous->selection_mode == TKUI_LIST_VIEW_NO_SELECTION)
    {
        first = last = -1;
    }
    else if (index >= 0 && previous->selection_mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION && control)
    {
        /* MULTIPLE navigation also moves the anchor but does not touch the markers. */
        replace = !!toggle;
        add = remove = !!toggle;
    }
    else if (index < 0 || previous->selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION ||
             (!control && !shift))
    {
        /* The program selection without modifiers replaces the checks in MULTIPLE. */
    }
    else if (shift)
    {
        candidate.state.anchor = previous->anchor >= 0
                                     ? previous->anchor
                                     : (previous->current >= 0 ? previous->current : index);
        status = checked_id(source, candidate.state.anchor, &candidate.state.source_anchor_id);
        if (status != TKUI_OK)
        {
            return status;
        }
        first = candidate.state.anchor < index ? candidate.state.anchor : index;
        last = candidate.state.anchor > index ? candidate.state.anchor : index;
        add = !!control;
    }
    else if (toggle)
    {
        add = remove = 1;
    }
    else
    {
        /* Ctrl-navigation EXTENDED keeps the anchor and the previous array without allocation. */
        replace = 0;
        candidate.state.anchor = previous->anchor;
        candidate.state.source_anchor_id = previous->source_anchor_id;
    }
    candidate.replace_selection = replace;
    candidate.count = selected_count;
    if (replace)
    {
        position = tkui_core_list_source_lower_bound(selected, selected_count, index);
        if (remove && position < selected_count && selected[position].index == index)
        {
            status = tkui_core_list_source_remove(
                selected, selected_count, index, &candidate.entries, &candidate.count);
        }
        else
        {
            status = tkui_core_list_source_range(source,
                                                 selected,
                                                 selected_count,
                                                 first,
                                                 last,
                                                 add,
                                                 &candidate.entries,
                                                 &candidate.count);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    candidate.changed = previous->current != index || selected_count != candidate.count;
    for (position = 0; replace && !candidate.changed && position < selected_count; ++position)
    {
        candidate.changed = selected[position].id != candidate.entries[position].id ||
                            selected[position].index != candidate.entries[position].index;
    }
    *result = candidate;
    return TKUI_OK;
}

/**
 * @brief Checks the index and reverse display of the found ID.
 * @param source An unchangeable validated source, not NULL.
 * @param id Record ID; zero indicates no target.
 * @param index Required output, -1 if no write.
 * @return OK or source/reverse error.
 */
static tkui_status resolve(const tkui_list_source_index *source,
                           tkui_list_view_item_id id,
                           int *index)
{
    tkui_list_view_item_id actual;
    tkui_status status;
    *index = -1;
    if (!id)
    {
        return TKUI_OK;
    }
    status = source->find_id(source->context, id, index);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (*index < -1 || *index >= source->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (*index < 0)
    {
        return TKUI_OK;
    }
    status = source->get_id(source->context, *index, &actual);
    return status != TKUI_OK ? status : (actual == id ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Returns the maximum heap property by the indexes of the selected rows.
 * @param entries Changeable snapshots, not NULL when count > 0.
 * @param root The root of the branch being processed, non-negative index.
 * @param count The number of active records, non-negative.
 * @return It returns nothing; no allocations or callbacks.
 */
static void sift(tkui_list_source_selection *entries, int root, int count)
{
    while (count > 1 && root <= (count - 2) / 2)
    {
        int child = root * 2 + 1;
        tkui_list_source_selection temporary;
        if (child + 1 < count && entries[child].index < entries[child + 1].index)
        {
            ++child;
        }
        if (entries[root].index >= entries[child].index)
        {
            break;
        }
        temporary = entries[root];
        entries[root] = entries[child];
        entries[child] = temporary;
        root = child;
    }
}

/**
 * @brief Sorts thinned selection by increasing indices for O(k log k).
 * @param entries Changeable snapshots, NULL allowed at count=0.
 * @param count A non-negative number of records.
 * @return Returns nothing; requires no additional memory.
 */
static void sort_selection(tkui_list_source_selection *entries, int count)
{
    int index;
    for (index = count / 2; index > 0;)
    {
        --index;
        sift(entries, index, count);
    }
    for (index = count - 1; index > 0; --index)
    {
        tkui_list_source_selection temporary = entries[0];
        entries[0] = entries[index];
        entries[index] = temporary;
        sift(entries, 0, index);
    }
}

/**
 * @brief Prepares a new state by ID, keeping the previous selection until the backend succeeds.
 * @param source The borrowed source is not NULL; callbacks do not change it or the input snapshots.
 * @param previous Previous state, not NULL; top row is non-negative.
 * @param selected Previous snapshots in index order; NULL only if selected_count=0.
 * @param selected_count A non-negative number of images.
 * @param policy DEFAULT/CLEAR/NEXT policy for the removed current record.
 * @param entries Separate scratch minimum selected_count records, NULL only if zero.
 * @param result Mandatory exit, may be the same as previous; error saves it.
 * @param count Mandatory output of the number of new snapshots; error saves it.
 * @param changed Mandatory output of change of selection/index; error saves it.
 * @return OK or ARGUMENT/callback error; only scratch can change on failure.
 */
tkui_status tkui_core_list_source_rebase(const tkui_list_source_index *source,
                                         const tkui_list_state *previous,
                                         const tkui_list_source_selection *selected,
                                         int selected_count,
                                         tkui_selection_after_remove policy,
                                         tkui_list_source_selection *entries,
                                         tkui_list_state *result,
                                         int *count,
                                         int *changed)
{
    tkui_list_state next;
    tkui_status status;
    int index, top, used = 0, different = 0, was_selected = 0, select_next = 0, next_selected = 0;
    if (!source || source->count < 0 || !source->get_id || !source->find_id || !previous ||
        previous->current < -1 || previous->anchor < -1 || previous->top < 0 ||
        selected_count < 0 || (selected_count && (!selected || !entries || selected == entries)) ||
        !result || !count || !changed || policy < TKUI_SELECTION_AFTER_REMOVE_DEFAULT ||
        policy > TKUI_SELECTION_AFTER_REMOVE_NEXT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = 0; index < selected_count; ++index)
    {
        if (!selected[index].id || selected[index].index < 0 ||
            (index && selected[index - 1].index >= selected[index].index))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        was_selected |= selected[index].index == previous->current;
    }
    next = *previous;
    status = resolve(source, previous->source_current_id, &next.current);
    if (status == TKUI_OK)
    {
        status = resolve(source, previous->source_anchor_id, &next.anchor);
    }
    if (status == TKUI_OK)
    {
        status = resolve(source, previous->source_top_id, &top);
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    if (next.current < 0 && previous->current >= 0 && source->count > 0 &&
        policy == TKUI_SELECTION_AFTER_REMOVE_NEXT)
    {
        int inverse;
        next.current = previous->current < source->count ? previous->current : source->count - 1;
        status = source->get_id(source->context, next.current, &next.source_current_id);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (!next.source_current_id)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        status = source->find_id(source->context, next.source_current_id, &inverse);
        if (status != TKUI_OK || inverse != next.current)
        {
            return status != TKUI_OK ? status : TKUI_ERROR_ARGUMENT;
        }
        select_next = was_selected;
        if (next.anchor < 0)
        {
            next.anchor = next.current;
            next.source_anchor_id = next.source_current_id;
        }
        different = 1;
    }
    for (index = 0; index < selected_count; ++index)
    {
        int resolved;
        status = resolve(source, selected[index].id, &resolved);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (resolved >= 0)
        {
            entries[used] = selected[index];
            entries[used++].index = resolved;
            next_selected |= resolved == next.current;
        }
        different |= resolved != selected[index].index;
    }
    if (select_next && !next_selected)
    {
        /* The removed selected current has released one slot of the previous scratch. */
        if (used >= selected_count)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        entries[used].index = next.current;
        entries[used++].id = next.source_current_id;
    }
    sort_selection(entries, used);
    for (index = 1; index < used; ++index)
    {
        if (entries[index - 1].index == entries[index].index)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    different |= next.current != previous->current;
    next.source_current_id = next.current >= 0 ? next.source_current_id : 0;
    next.source_anchor_id = next.anchor >= 0 ? next.source_anchor_id : 0;
    next.top = top >= 0 ? top : (previous->top < source->count ? previous->top : 0);
    next.source_top_index = -1;
    *result = next;
    *count = used;
    *changed = !!different;
    return TKUI_OK;
}
