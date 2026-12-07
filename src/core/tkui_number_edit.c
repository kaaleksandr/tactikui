/** @file tkui_number_edit.c @brief Atomic UTF-8 normalization of NumberBox editor without SDK. */
#include "tkui_number_edit.h"
#include "tkui_number_text.h"

/**
 * @brief Checks for numerical invariants before any recording of the linked model.
 * @param state Borrowed state or NULL.
 * @param editor Borrowed editor model or NULL.
 * @return 1 for acceptable state, otherwise 0; nothing changes.
 */
static int number_edit_valid(const tkui_number_state *state, const tkui_edit_model *editor)
{
    return state && editor && tkui_core_number_finite(state->minimum) &&
           tkui_core_number_finite(state->maximum) && state->minimum <= state->maximum &&
           (tkui_core_number_finite(state->value) || tkui_core_number_is_empty(state->value)) &&
           (state->validation_mode == TKUI_NUMBER_VALIDATION_OVERWRITE ||
            state->validation_mode == TKUI_NUMBER_VALIDATION_DISABLED);
}

/**
 * @brief Writes the canonical text before publishing the confirmed numeric value.
 * @param state Checked variable state, not NULL; value already restricted by policy.
 * @param editor Validated modifiable model, not NULL; ownership is not transferred.
 * @param value A finite number or NaN.
 * @return OK or FORMAT/MEMORY; error saves text, selection, undo and numeric state.
 */
static tkui_status number_edit_write(tkui_number_state *state,
                                     tkui_edit_model *editor,
                                     double value)
{
    char text[40];
    size_t required = tkui_core_number_format(value, text, sizeof(text));
    tkui_status status;
    /* ASCII canonical text: the number of bytes is the same as the scalars and units in UTF-16. A
       silent intersection of set() is not allowed, otherwise the text will not match the
       number. */
    if (!required || required - 1 > tkui_edit_model_maximum(editor))
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_edit_model_set(editor, text);
    if (status == TKUI_OK)
    {
        state->value = value;
        state->edit_dirty = 0;
    }
    return status;
}

/**
 * @brief Assigns the value independently of read-only, preserving the atomicity of both models.
 * @param state Borrowed variable state, not NULL.
 * @param editor Borrowed modifiable editor, not NULL.
 * @param value A finite number or NaN; Infinity is rejected.
 * @return OK or ARGUMENT/FORMAT/MEMORY; events and backend resources are not affected.
 */
tkui_status tkui_core_number_edit_set(tkui_number_state *state,
                                      tkui_edit_model *editor,
                                      double value)
{
    if (!number_edit_valid(state, editor) ||
        (!tkui_core_number_finite(value) && !tkui_core_number_is_empty(value)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (state->validation_mode == TKUI_NUMBER_VALIDATION_OVERWRITE)
    {
        value = tkui_core_number_clamp(state, value);
    }
    return number_edit_write(state, editor, value);
}

/**
 * @brief Commits only modified input without recursive events and SDK operations.
 * @param state Borrowed variable state, not NULL.
 * @param editor Borrowed UTF-8 editor, not NULL; preedit is stored outside.
 * @param changed A separate mandatory output; the error retains the previous value.
 * @return OK or ARGUMENT/FORMAT/MEMORY; invalid input is handled according to validation_mode.
 */
tkui_status tkui_core_number_edit_commit(tkui_number_state *state,
                                         tkui_edit_model *editor,
                                         int *changed)
{
    double value, previous;
    tkui_status status;
    if (!changed || !number_edit_valid(state, editor))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (state->submitting || !state->edit_dirty)
    {
        *changed = 0;
        return TKUI_OK;
    }
    previous = state->value;
    if (!tkui_core_number_parse(tkui_edit_model_text(editor), state->accepts_expression, &value))
    {
        if (state->validation_mode == TKUI_NUMBER_VALIDATION_DISABLED)
        {
            *changed = 0;
            return TKUI_OK;
        }
        /* Correction of an incorrect input does not restrict the previously accepted value again. */
        status = number_edit_write(state, editor, previous);
    }
    else
    {
        status = tkui_core_number_edit_set(state, editor, value);
    }
    if (status == TKUI_OK)
    {
        *changed = !tkui_core_number_same(previous, state->value);
    }
    return status;
}

/**
 * @brief Prepares the new range locally and publishes it after the text is successfully written.
 * @param state Borrowed state, not NULL.
 * @param editor Borrowed editor, not NULL.
 * @param minimum The ultimate lower limit.
 * @param maximum The final upper limit, not below the minimum.
 * @return OK or ARGUMENT/FORMAT/MEMORY; DISABLED only changes the range without allocations.
 */
tkui_status tkui_core_number_edit_range(tkui_number_state *state,
                                        tkui_edit_model *editor,
                                        double minimum,
                                        double maximum)
{
    tkui_number_state next;
    tkui_status status = TKUI_OK;
    if (!number_edit_valid(state, editor) || !tkui_core_number_finite(minimum) ||
        !tkui_core_number_finite(maximum) || minimum > maximum)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next = *state;
    next.minimum = minimum;
    next.maximum = maximum;
    if (next.validation_mode == TKUI_NUMBER_VALIDATION_OVERWRITE)
    {
        status = tkui_core_number_edit_set(&next, editor, next.value);
    }
    if (status == TKUI_OK)
    {
        *state = next;
    }
    return status;
}

/**
 * @brief Changes mode after successful normalization if OVERWRITE is required.
 * @param state Borrowed state, not NULL.
 * @param editor Borrowed editor, not NULL.
 * @param mode The allowed mode is OVERWRITE or DISABLED.
 * @return OK or ARGUMENT/FORMAT/MEMORY; DISABLED does not change text/dirty/select/undo.
 */
tkui_status tkui_core_number_edit_validation(tkui_number_state *state,
                                             tkui_edit_model *editor,
                                             tkui_number_validation_mode mode)
{
    tkui_number_state next;
    tkui_status status = TKUI_OK;
    if (!number_edit_valid(state, editor) ||
        (mode != TKUI_NUMBER_VALIDATION_OVERWRITE && mode != TKUI_NUMBER_VALIDATION_DISABLED))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next = *state;
    next.validation_mode = mode;
    if (mode == TKUI_NUMBER_VALIDATION_OVERWRITE)
    {
        status = tkui_core_number_edit_set(&next, editor, next.value);
    }
    if (status == TKUI_OK)
    {
        *state = next;
    }
    return status;
}
