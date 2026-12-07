/** @file tkui_number_edit.h @brief NumberBox connection to the general UTF-8 model of the editor. */
#ifndef TACTIK_CORE_TKUI_NUMBER_EDIT_H
#define TACTIK_CORE_TKUI_NUMBER_EDIT_H
#include "tkui_number_model.h"
#include "tkui_edit_model.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Assigns a number and canonical UTF-8 text in one operation without events.
 * @param state A borrowed state with finite ordered boundaries, not NULL.
 * @param editor Borrowed editor model, not NULL; read-only does not prohibit setter.
 * @param value A finite number or NaN; OVERWRITE limits it to a range.
 * @return OK or ARGUMENT/FORMAT/MEMORY; error saves both models, success cleans dirty/undo.
 * View/IME/layout and notifications remain the responsibility of the backend after successful
 * writing.
 */
tkui_status tkui_core_number_edit_set(tkui_number_state *state,
                                      tkui_edit_model *editor,
                                      double value);

/**
 * @brief Validates dirty UTF-8 input according to the NumberBox validation mode.
 * @param state Borrowed numeric state, not NULL; committing guard returns no-op.
 * @param editor Borrowed model, not NULL; the committed IME is already in its text.
 * @param changed Required separate output; 1 only when changing the confirmed number.
 * @return OK, including incorrect input: OVERWRITE restores the previous number, DISABLED saves
 * the input and dirty. Error saves models and changed; callbacks are not called.
 */
tkui_status tkui_core_number_edit_commit(tkui_number_state *state,
                                         tkui_edit_model *editor,
                                         int *changed);

/**
 * @brief Specifies a range and when OVERWRITE is used, normalizes both the number and the text.
 * @param state Borrowed numeric state, not NULL.
 * @param editor Borrowed editor model, not NULL.
 * @param minimum Final lower inclusion limit.
 * @param maximum Final upper inclusive limit, not less than minimum.
 * @return OK or ARGUMENT/FORMAT/MEMORY; fail preserves both models, including borders.
 */
tkui_status tkui_core_number_edit_range(tkui_number_state *state,
                                        tkui_edit_model *editor,
                                        double minimum,
                                        double maximum);

/**
 * @brief Changes the verification mode, normalizing the value when switching to OVERWRITE.
 * @param state Borrowed state, not NULL.
 * @param editor Borrowed UTF-8 editor model, not NULL.
 * @param mode OVERWRITE or DISABLED.
 * @return OK or ARGUMENT/FORMAT/MEMORY; error saves mode, number, and editor.
 */
tkui_status tkui_core_number_edit_validation(tkui_number_state *state,
                                             tkui_edit_model *editor,
                                             tkui_number_validation_mode mode);
#ifdef __cplusplus
}
#endif
#endif
