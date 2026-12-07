/** @file tkui_combo_edit.c @brief Atomic link of selection, items and editor without window callbacks. */
#include "tkui_combo_edit.h"
#include "tkui_case_fold_internal.h"
#include "tkui_unicode_internal.h"
#include <tactik/tkui_unicode.h>
#include <string.h>
#include <float.h>

/**
 * @brief Checks the consistency of the selection and the model before memory allocations.
 * @param state Borrowed state or NULL.
 * @param items Borrowed model or NULL.
 * @param editor Borrowing editor or NULL.
 * @return 1 if option is allowed, otherwise 0; no change.
 */
static int valid(const tkui_combo_state *state,
                 const tkui_combo_model *items,
                 const tkui_edit_model *editor)
{
    return state && items && editor && state->index >= -1 && state->index < items->count;
}

/**
 * @brief Publishes the prepared text and logical choice without breakpoints.
 * @param state A variable state, not NULL.
 * @param write The prepared record is either NULL if free text is retained; ownership is transferred.
 * @param index The future index is either -1.
 * @return Returns nothing; the revision cancels previous callback continuations.
 */
static void publish(tkui_combo_state *state, tkui_edit_write *write, int index)
{
    if (write)
    {
        tkui_edit_model_commit_set(write);
        state->edit_dirty = 0;
    }
    state->index = index;
    ++state->edit_revision;
}

/**
 * @brief Prepares the text before changing the selected index.
 * @param state Live state, not NULL.
 * @param items Live model items, not NULL.
 * @param editor Live editor, not NULL.
 * @param index An existing index or -1 for empty text.
 * @return OK or ARGUMENT/FORMAT/MEMORY; error does not publish anything.
 */
tkui_status tkui_core_combo_edit_select(tkui_combo_state *state,
                                        const tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        int index)
{
    tkui_edit_write *write = NULL;
    tkui_status status;
    const char *text;
    if (!valid(state, items, editor) || index < -1 || index >= items->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    text = index < 0 ? "" : items->items[index].text;
    if (index == state->index && !state->edit_dirty && !strcmp(tkui_edit_model_text(editor), text))
    {
        return TKUI_OK;
    }
    status = tkui_edit_model_prepare_set(editor, text, &write);
    if (status == TKUI_OK)
    {
        publish(state, write, index);
    }
    return status;
}

/**
 * @brief Prepares the future editor, then atomically inserts the paragraph and publishes the text.
 * @param state Live state, not NULL.
 * @param items A live, variable model, not NULL.
 * @param editor Live editor, not NULL.
 * @param index Position limited by the range 0..count.
 * @param text Strict UTF-8 or NULL; alias allowed.
 * @param data Borrowing data is either NULL.
 * @return OK or ARGUMENT/FORMAT/MEMORY; reject saves list, selection and editor.
 */
tkui_status tkui_core_combo_edit_insert(tkui_combo_state *state,
                                        tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        int index,
                                        const char *text,
                                        void *data)
{
    tkui_edit_write *write = NULL;
    tkui_status status = TKUI_OK;
    int selected;
    if (!valid(state, items, editor))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    text = text ? text : "";
    index = index < 0 ? 0 : index > items->count ? items->count : index;
    selected = !items->count ? 0 : state->index >= index ? state->index + 1 : state->index;
    if (!items->count || state->index >= 0)
    {
        status = tkui_edit_model_prepare_set(
            editor, !items->count ? text : items->items[state->index].text, &write);
    }
    if (status == TKUI_OK)
    {
        status = tkui_core_combo_model_insert(items, index, text, data);
    }
    if (status != TKUI_OK)
    {
        tkui_edit_model_discard_set(write);
        return status;
    }
    publish(state, write, selected);
    return TKUI_OK;
}

/**
 * @brief Prepares a replacement caption before releasing the selected item.
 * @param state Live state, not NULL.
 * @param items A live, variable model, not NULL.
 * @param editor Live editor, not NULL.
 * @param index The existing index of the item to be deleted.
 * @return OK or ARGUMENT/FORMAT/MEMORY; data is not released, order is preserved.
 */
tkui_status tkui_core_combo_edit_remove(tkui_combo_state *state,
                                        tkui_combo_model *items,
                                        tkui_edit_model *editor,
                                        int index)
{
    tkui_edit_write *write = NULL;
    tkui_status status;
    int selected, source;
    if (!valid(state, items, editor) || index < 0 || index >= items->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    source = selected = state->index;
    if (selected >= 0)
    {
        if (selected == index)
        {
            source = index + 1 < items->count ? index + 1 : index - 1;
        }
        selected = source > index ? source - 1 : source;
        status = tkui_edit_model_prepare_set(
            editor, source < 0 ? "" : items->items[source].text, &write);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    /* A checked remove does not allocate memory or callbacks. */
    tkui_core_combo_model_remove(items, index);
    publish(state, write, selected);
    return TKUI_OK;
}

/**
 * @brief Prepares the editor and replaces the caption only after successful selections.
 * @param state Live state, not NULL.
 * @param items A live, variable model, not NULL.
 * @param editor Live editor, not NULL.
 * @param index Existing item index.
 * @param text Strict UTF-8 or NULL; internal aliases allowed.
 * @return OK or ARGUMENT/FORMAT/MEMORY; all three models are saved on error.
 */
tkui_status tkui_core_combo_edit_set_text(tkui_combo_state *state,
                                          tkui_combo_model *items,
                                          tkui_edit_model *editor,
                                          int index,
                                          const char *text)
{
    tkui_edit_write *write = NULL;
    tkui_status status = TKUI_OK;
    if (!valid(state, items, editor) || index < 0 || index >= items->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    text = text ? text : "";
    if (state->index >= 0)
    {
        status = tkui_edit_model_prepare_set(
            editor, state->index == index ? text : items->items[state->index].text, &write);
    }
    if (status == TKUI_OK)
    {
        status = tkui_core_combo_model_set_text(items, index, text);
    }
    if (status != TKUI_OK)
    {
        tkui_edit_model_discard_set(write);
        return status;
    }
    publish(state, write, state->index);
    return TKUI_OK;
}

/**
 * @brief Accumulates a closed list wheel and computes a limited index without callbacks.
 * @param state State with index -1..count-1 and final balance wheel (-1, 1), not NULL.
 * @param count A non-negative number of points; zero clears the balance.
 * @param delta Vertical steps: positive to start; NaN/Inf ignored, limit +/-1024.
 * @return The index to commit or the previous index without a full step; NULL returns -1. The
 * selection, text, and revision are not changed; without a selection the first full step
 * selects a null item.
 */
int tkui_core_combo_wheel(tkui_combo_state *state, int count, double delta)
{
    int steps;
    if (!state)
    {
        return -1;
    }
    if (count <= 0)
    {
        state->wheel = 0;
        return state->index;
    }
    if (delta != delta || delta > DBL_MAX || delta < -DBL_MAX)
    {
        return state->index;
    }
    delta = delta > 1024 ? 1024 : delta < -1024 ? -1024 : delta;
    state->wheel += delta;
    steps = (int)state->wheel;
    state->wheel -= steps;
    if (!steps)
    {
        return state->index;
    }
    if (state->index < 0)
    {
        return 0;
    }
    if (steps > 0)
    {
        return state->index < steps ? 0 : state->index - steps;
    }
    return count - 1 - state->index < -steps ? count - 1 : state->index - steps;
}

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
                                        tkui_combo_insert_policy policy)
{
    tkui_edit_write *write = NULL;
    tkui_status status;
    int position, selected, replace;
    if (!valid(state, items, editor) || !text || !tkui_utf8_validate(text) ||
        policy < TKUI_COMBO_INSERT_NONE || policy > TKUI_COMBO_INSERT_ALPHABETICAL)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (position = 0; position < items->count; ++position)
    {
        if (!tkui_core_utf8_case_compare(text, items->items[position].text))
        {
            /* The existing caption sets the canonical register and saves data. */
            return tkui_core_combo_edit_select(state, items, editor, position);
        }
    }
    selected = items->count;
    replace = policy == TKUI_COMBO_INSERT_REPLACE_CURRENT && state->index >= 0;
    if (policy == TKUI_COMBO_INSERT_NONE)
    {
        selected = -1;
    }
    else if (policy == TKUI_COMBO_INSERT_TOP)
    {
        selected = 0;
    }
    else if (state->index >= 0 && (policy == TKUI_COMBO_INSERT_BEFORE_CURRENT || replace))
    {
        selected = state->index;
    }
    else if (state->index >= 0 && policy == TKUI_COMBO_INSERT_AFTER_CURRENT)
    {
        selected = state->index + 1;
    }
    else if (policy == TKUI_COMBO_INSERT_ALPHABETICAL)
    {
        for (position = 0; position < items->count; ++position)
        {
            if (tkui_core_utf8_case_compare(text, items->items[position].text) < 0)
            {
                selected = position;
                break;
            }
        }
    }
    /* The editor preparation precedes the list mutation; thereafter, commit does not allocate memory. */
    status = tkui_edit_model_prepare_set(editor, text, &write);
    if (status == TKUI_OK && policy != TKUI_COMBO_INSERT_NONE)
    {
        status = replace ? tkui_core_combo_model_set_text(items, selected, text)
                         : tkui_core_combo_model_insert(items, selected, text, NULL);
    }
    if (status != TKUI_OK)
    {
        tkui_edit_model_discard_set(write);
        return status;
    }
    publish(state, write, selected);
    return TKUI_OK;
}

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
                                              char **committed)
{
    const char *canonical = text;
    char *copy;
    size_t bytes;
    tkui_status status;
    int index;
    if (!committed || !valid(state, items, editor) || !text || !tkui_utf8_validate(text) ||
        policy < TKUI_COMBO_INSERT_NONE || policy > TKUI_COMBO_INSERT_ALPHABETICAL)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = 0; index < items->count; ++index)
    {
        if (!tkui_core_utf8_case_compare(text, items->items[index].text))
        {
            canonical = items->items[index].text;
            break;
        }
    }
    bytes = strlen(canonical) + 1;
    copy = (char *)tkui_alloc(bytes);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(copy, canonical, bytes);
    status = tkui_core_combo_edit_submit(state, items, editor, text, policy);
    if (status != TKUI_OK)
    {
        tkui_free(copy);
        return status;
    }
    /* All failure points are passed; the snapshot and the model become visible together without callbacks. */
    tkui_free(*committed);
    *committed = copy;
    return TKUI_OK;
}

/**
 * @brief Finds the first complete Unicode simple fold match.
 * @param items A valid UTF-8 model or NULL.
 * @param text Strict UTF-8 with zero or NULL.
 * @return Index either -1 for absence/error; no allocations and model change.
 */
int tkui_core_combo_edit_match(const tkui_combo_model *items, const char *text)
{
    int index;
    if (!items || !text || !tkui_utf8_validate(text))
    {
        return -1;
    }
    for (index = 0; index < items->count; ++index)
    {
        if (!tkui_core_utf8_case_compare(text, items->items[index].text))
        {
            return index;
        }
    }
    return -1;
}

/**
 * @brief Finds the byte boundary after the Unicode prefix in the caption.
 * @param text A valid UTF-8 caption with a zero, not a NULL.
 * @param prefix A valid non-empty UTF-8 prefix with a zero, not NULL.
 * @return Shift suffix or SIZE_MAX when not matching; no memory allocations.
 */
static size_t suffix_offset(const char *text, const char *prefix)
{
    size_t offset = 0, remaining = strlen(text), prefix_size = strlen(prefix);
    while (prefix_size)
    {
        uint32_t first, second;
        size_t first_bytes =
            tkui_utf8_decode_scalar((const unsigned char *)text + offset, remaining, &first);
        size_t second_bytes =
            tkui_utf8_decode_scalar((const unsigned char *)prefix, prefix_size, &second);
        if (!first_bytes || tkui_core_case_fold(first) != tkui_core_case_fold(second))
        {
            return SIZE_MAX;
        }
        offset += first_bytes;
        remaining -= first_bytes;
        prefix += second_bytes;
        prefix_size -= second_bytes;
    }
    return offset;
}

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
                                          int *index)
{
    size_t anchor, caret, length;
    int candidate;
    const char *prefix;
    if (!index)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *index = -1;
    if (!items || !editor)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (tkui_edit_model_is_read_only(editor))
    {
        return TKUI_ERROR_VALIDATION;
    }
    prefix = tkui_edit_model_text(editor);
    length = strlen(prefix);
    tkui_edit_model_selection(editor, &anchor, &caret);
    if (!length || anchor != length || caret != length)
    {
        return TKUI_OK;
    }
    for (candidate = 0; candidate < items->count; ++candidate)
    {
        const char *text = items->items[candidate].text;
        size_t offset = suffix_offset(text, prefix);
        int completed;
        tkui_status status;
        if (offset == SIZE_MAX || !text[offset])
        {
            continue;
        }
        status = tkui_edit_model_complete(editor, text + offset, &completed);
        if (status == TKUI_ERROR_FORMAT || status == TKUI_ERROR_ARGUMENT)
        {
            /* Signatures that are too long or multi-lined are allowed in the list, but not in the editor. */
            continue;
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        if (completed)
        {
            *index = candidate;
            return TKUI_OK;
        }
    }
    return TKUI_OK;
}
