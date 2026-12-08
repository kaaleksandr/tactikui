/** @file tkui_list_selection.c @brief Single, multiple and range string selection. */
#include "tkui_list_selection.h"

/**
 * @brief Checks the required adapter fields.
 * @param selection Borrowed adapter or NULL.
 * @return Non-zero value with valid fields; strings are not read.
 */
static int valid(const tkui_list_selection *selection)
{
    return selection && selection->state && selection->selected && selection->count >= 0 &&
           selection->state->selection_mode >= TKUI_LIST_VIEW_SINGLE_SELECTION &&
           selection->state->selection_mode <= TKUI_LIST_VIEW_MULTIPLE_SELECTION;
}

/**
 * @brief Updates optional generation after a change in choice.
 * @param selection Verified adapter, not NULL.
 * @param changed A non-zero sign of a change in the current row or markers.
 * @return 0/1 for subsequent CHANGE delivery; does not trigger events.
 */
static int finish(const tkui_list_selection *selection, int changed)
{
    if (changed && selection->revision && !++*selection->revision)
    {
        *selection->revision = 1;
    }
    return !!changed;
}

/**
 * @brief Leaves one check mark, keeping O(1) for single mode.
 * @param selection Verified adapter without re-entry, not NULL.
 * @param index The index -1..count-1; -1 deselects the current string.
 * @return A sign of change; the generation renews the external challenge.
 */
static int select_only(const tkui_list_selection *selection, int index)
{
    int position, changed = selection->state->current != index;
    /* In single mode, only the current row is selected. */
    if (selection->state->selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION)
    {
        if (selection->state->current >= 0 && selection->state->current != index)
        {
            (*selection->selected(selection->context, selection->state->current)) = 0;
        }
        if (index >= 0)
        {
            changed |= !(*selection->selected(selection->context, index));
            (*selection->selected(selection->context, index)) = 1;
        }
    }
    else
    {
        /* When switching to single mode, the former plural is still active. */
        for (position = 0; position < selection->count; ++position)
        {
            int selected = position == index &&
                           selection->state->selection_mode != TKUI_LIST_VIEW_NO_SELECTION;
            changed |= (*selection->selected(selection->context, position)) != selected;
            (*selection->selected(selection->context, position)) = selected;
        }
    }
    selection->state->current = index;
    selection->state->anchor = index;
    return changed;
}

/**
 * @brief Moves the current string and the anchor, leaving only the anchor selected.
 * @param selection A valid adapter or NULL.
 * @param index The index -1..count-1; in NO_SELECTION only moves the current string.
 * @return 0/1 for CHANGE, -1 for no change argument error.
 */
int tkui_core_list_select_only(const tkui_list_selection *selection, int index)
{
    if (!valid(selection) || index < -1 || index >= selection->count)
    {
        return -1;
    }
    return finish(selection, select_only(selection, index));
}

/**
 * @brief Applies a user selection to the current row and selection marks.
 * @param selection Borrowed selection adapter. A null or invalid adapter is rejected.
 * @param index Zero-based index of an existing row.
 * @param control Nonzero for Ctrl. With Shift in extended mode, adds the range to the selection.
 * @param shift Nonzero for Shift. In extended mode the range starts at the anchor.
 * @param toggle Nonzero for a click or Space that toggles a row in multiple or Ctrl+extended mode.
 * @return 1 if the current row or selection changed, 0 if unchanged, or -1 on invalid input.
 */
int tkui_core_list_choose(
    const tkui_list_selection *selection, int index, int control, int shift, int toggle)
{
    int changed;
    if (!valid(selection) || index < 0 || index >= selection->count)
    {
        return -1;
    }
    changed = selection->state->current != index;
    if (selection->state->selection_mode == TKUI_LIST_VIEW_NO_SELECTION)
    {
        selection->state->current = index;
        selection->state->anchor = index;
    }
    else if (selection->state->selection_mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION)
    {
        /* Arrows and search move the focus; only explicit action switches the checkmark. */
        if (toggle)
        {
            int *mark = selection->selected(selection->context, index);
            *mark = !*mark;
            changed = 1;
        }
        selection->state->current = index;
        selection->state->anchor = index;
    }
    else if (selection->state->selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION)
    {
        changed = select_only(selection, index);
    }
    else if (shift)
    {
        int first, last, begin, end, position;
        if (selection->state->anchor < 0 || selection->state->anchor >= selection->count)
        {
            selection->state->anchor =
                selection->state->current >= 0 ? selection->state->current : index;
        }
        first = selection->state->anchor < index ? selection->state->anchor : index;
        last = selection->state->anchor > index ? selection->state->anchor : index;
        /* Ctrl+Shift preserves marks outside the range, so only visit the rows being added. */
        begin = control ? first : 0;
        end = control ? last + 1 : selection->count;
        for (position = begin; position < end; ++position)
        {
            int *mark = selection->selected(selection->context, position);
            int selected = position >= first && position <= last;
            changed |= *mark != selected;
            *mark = selected;
        }
        selection->state->current = index;
    }
    else if (control)
    {
        if (toggle)
        {
            int *mark = selection->selected(selection->context, index);
            *mark = !*mark;
            selection->state->anchor = index;
            changed = 1;
        }
        selection->state->current = index;
    }
    else
    {
        changed = select_only(selection, index);
    }
    return finish(selection, changed);
}

/**
 * @brief Changes the selection mode with the current string saved to NO_SELECTION.
 * @param selection A valid adapter or NULL.
 * @param mode SINGLE/EXTENDED/NO_SELECTION/MULTIPLE.
 * @return 0/1 for CHANGE, -1 for error; SINGLE saves the current selected or first mark.
 */
int tkui_core_list_selection_mode(const tkui_list_selection *selection,
                                  tkui_list_view_selection_mode mode)
{
    int index, keep = -1, changed = 0;
    if (!valid(selection) || mode < TKUI_LIST_VIEW_SINGLE_SELECTION ||
        mode > TKUI_LIST_VIEW_MULTIPLE_SELECTION)
    {
        return -1;
    }
    if (mode == TKUI_LIST_VIEW_SINGLE_SELECTION && selection->state->selection_mode != mode)
    {
        if (selection->state->current >= 0 &&
            (*selection->selected(selection->context, selection->state->current)))
        {
            keep = selection->state->current;
        }
        else
        {
            for (index = 0; index < selection->count; ++index)
            {
                if ((*selection->selected(selection->context, index)))
                {
                    keep = index;
                    break;
                }
            }
        }
        changed = select_only(selection, keep);
    }
    if (mode == TKUI_LIST_VIEW_NO_SELECTION)
    {
        /* Changing the mode does not move the focus or trigger any intermediate events. */
        for (index = 0; index < selection->count; ++index)
        {
            changed |= (*selection->selected(selection->context, index));
            (*selection->selected(selection->context, index)) = 0;
        }
    }
    selection->state->selection_mode = mode;
    return finish(selection, changed);
}

/**
 * @brief Programmatically changes the string mark and negotiates current/anchor.
 * @param selection A valid adapter or NULL.
 * @param index Existing string 0..count-1.
 * @param selected Zero unchecks; a non-zero value is forbidden in NO_SELECTION.
 * @return 0/1 for CHANGE, -1 for error; SINGLE clears the remaining checkboxes.
 */
int tkui_core_list_set_selected(const tkui_list_selection *selection, int index, int selected)
{
    int changed;
    if (!valid(selection) || index < 0 || index >= selection->count ||
        (selected && selection->state->selection_mode == TKUI_LIST_VIEW_NO_SELECTION))
    {
        return -1;
    }
    selected = !!selected;
    if (selected && selection->state->selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION)
    {
        changed = select_only(selection, index);
    }
    else
    {
        changed = (*selection->selected(selection->context, index)) != selected;
        (*selection->selected(selection->context, index)) = selected;
        if (selected)
        {
            changed |= selection->state->current != index;
            selection->state->current = index;
            selection->state->anchor = index;
        }
        else if (selection->state->selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION &&
                 selection->state->current == index)
        {
            selection->state->current = -1;
            selection->state->anchor = -1;
            changed = 1;
        }
    }
    return finish(selection, changed);
}

/**
 * @brief Returns the string mark of the general UTF-8 model.
 * @param context Borrowed live tkui_list_model, not NULL.
 * @param index The verified index of an existing string.
 * @return Mandatory address of the mark without changing text/data.
 */
static int *model_selected(void *context, int index)
{
    return &((tkui_list_model *)context)->rows[index].selected;
}

/**
 * @brief Bonds the state and the common model for the duration of a single selection operation.
 * @param state Borrowed negotiated state or NULL.
 * @param model Borrowed live model or NULL; do not change strings before operation.
 * @return The non-owning adapter; NULL returns the adapter rejected by operations.
 */
tkui_list_selection tkui_core_list_selection_model(tkui_list_state *state, tkui_list_model *model)
{
    tkui_list_selection selection = { 0 };
    if (state && model)
    {
        selection.state = state;
        selection.count = model->count;
        selection.selected = model_selected;
        selection.context = model;
        selection.revision = &model->revision;
    }
    return selection;
}

/**
 * @brief Match indexes after successful insertion of an unselected string.
 * @param selection Adapter with new count and old current/anchor/top; not NULL.
 * @param index Actual insertion index 0..count-1.
 * @return 0/1 for CHANGE, -1 for error; does not change revision, no allocations, no events.
 */
int tkui_core_list_after_insert(const tkui_list_selection *selection, int index)
{
    int position, changed = 0;
    tkui_list_state *state;
    if (!valid(selection) || index < 0 || index >= selection->count)
    {
        return -1;
    }
    state = selection->state;
    for (position = index + 1; position < selection->count; ++position)
    {
        changed |= *selection->selected(selection->context, position);
    }
    if (state->current >= index)
    {
        ++state->current;
        changed = 1;
    }
    if (state->anchor >= index)
    {
        ++state->anchor;
    }
    if (selection->count > 1 && state->top >= index)
    {
        ++state->top;
    }
    state->sort_column = -1;
    state->sort_order = TKUI_LIST_VIEW_SORT_NONE;
    return !!changed;
}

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
                                tkui_selection_after_remove policy)
{
    int position, changed = !!was_selected;
    tkui_list_state *state;
    if (!valid(selection) || index < 0 || index > selection->count ||
        policy < TKUI_SELECTION_AFTER_REMOVE_DEFAULT || policy > TKUI_SELECTION_AFTER_REMOVE_NEXT)
    {
        return -1;
    }
    state = selection->state;
    for (position = index; position < selection->count; ++position)
    {
        changed |= *selection->selected(selection->context, position);
    }
    if (state->current == index)
    {
        state->current = -1;
        if (policy == TKUI_SELECTION_AFTER_REMOVE_NEXT && selection->count)
        {
            state->current = index < selection->count ? index : selection->count - 1;
        }
        if (state->current >= 0 && was_selected)
        {
            *selection->selected(selection->context, state->current) = 1;
        }
        /* Replacing the current string object requires CHANGE even with the previous numeric index. */
        changed = 1;
    }
    else if (state->current > index)
    {
        --state->current;
        changed = 1;
    }
    if (state->anchor == index)
    {
        state->anchor = state->current;
    }
    else if (state->anchor > index)
    {
        --state->anchor;
    }
    if (state->top > index)
    {
        --state->top;
    }
    return !!changed;
}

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
                                  int *changed)
{
    tkui_list_selection selection = tkui_core_list_selection_model(state, model);
    tkui_status status;
    if (!changed)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *changed = 0;
    if (!valid(&selection) || state->source_active)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    index = index < 0 ? 0 : (index > model->count ? model->count : index);
    status = tkui_core_list_model_insert(model, index, text, data);
    if (status == TKUI_OK)
    {
        selection.count = model->count;
        *changed = tkui_core_list_after_insert(&selection, index);
    }
    return status;
}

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
                                  int *changed)
{
    tkui_list_selection selection = tkui_core_list_selection_model(state, model);
    int selected;
    if (!changed)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *changed = 0;
    if (!valid(&selection) || state->source_active || index < 0 || index >= selection.count ||
        policy < TKUI_SELECTION_AFTER_REMOVE_DEFAULT || policy > TKUI_SELECTION_AFTER_REMOVE_NEXT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    selected = model->rows[index].selected;
    tkui_core_list_model_remove(model, index);
    selection.count = model->count;
    *changed = tkui_core_list_after_remove(&selection, index, selected, policy);
    return TKUI_OK;
}
