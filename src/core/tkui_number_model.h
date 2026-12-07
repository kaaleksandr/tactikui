/** @file tkui_number_model.h @brief State and number operations of NumberBox without editor and SDK. */
#ifndef TACTIK_CORE_TKUI_NUMBER_MODEL_H
#define TACTIK_CORE_TKUI_NUMBER_MODEL_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief The only valid value and settings of the NumberBox; the editor line is separate.
 * @note value accepts a finite double or NaN for empty input; boundaries are finite and
 * ordered. small_change/large_change are positive and finite. hover_part/pressed_part are -1
 * outside the button. wheel accumulates the vertical wheel in 1/120th steps, including
 * fractions; SDK is not available here.
 */
typedef struct tkui_number_state
{
    double value, minimum, maximum, small_change, large_change;
    tkui_number_validation_mode validation_mode;
    tkui_number_spin_button_placement spin_placement;
    int accepts_expression, edit_dirty, submitting;
    double wheel;
    int hover_part, pressed_part;
} tkui_number_state;

/**
 * @brief Sets an empty value, full end range, 1/10 increments and hidden spin buttons.
 * @param state A changeable record without resources or NULL for no-op; ownership does not change.
 * @return Returns nothing; discards edit/interaction flags without allocations and SDK calls.
 */
void tkui_core_number_init(tkui_number_state *state);
/**
 * @brief Creates a canonical silent NaN representing an empty NumberBox input.
 * @return Empty IEEE 754 binary64 value; does not call the math runtime and does not allocate memory.
 */
double tkui_core_number_empty(void);
/**
 * @brief Checks the finiteness of IEEE 754 binary64 without arithmetic over NaN.
 * @param value Any double, including NaN and infinity; value is copied.
 * @return 1 for finite number, including signed zero/subnormal, otherwise 0.
 */
int tkui_core_number_finite(double value);
/**
 * @brief Recognizes any NaN as an empty NumberBox value.
 * @param value Any double, including both NaN/Infinity characters.
 * @return 1 for NaN, otherwise 0; memory and state remain unchanged.
 */
int tkui_core_number_is_empty(double value);
/**
 * @brief Compares values by considering any two empty NaNs to be the same.
 * @param left First double; value is copied, ownership is not.
 * @param right The second double; signed zero are compared equal.
 * @return 1 for equal numbers or two NaN, otherwise 0.
 */
int tkui_core_number_same(double left, double right);
/**
 * @brief Limits the number to a range, keeping an empty NaN.
 * @param state A borrowed record with finite ordered boundaries or NULL.
 * @param value Any double; Infinity is limited by the nearest boundary.
 * @return Limited number; base value if NULL or invalid boundaries.
 */
double tkui_core_number_clamp(const tkui_number_state *state, double value);
/**
 * @brief Checks the numerical possibility of a step without the read_only/accessibility policy of the SDK.
 * @param state A borrowed record with either value/range or NULL.
 * @param direction A positive value selects increase, a negative value selects decrease.
 * @return 1 if step is possible, including empty input; 0 for limit, zero direction or error.
 */
int tkui_core_number_can_step(const tkui_number_state *state, int direction);
/**
 * @brief Calculates the result of the step without changing the commit value until the editor is successfully written.
 * @param state A borrowed record with valid value/range and a positive step selected. NULL
 * returns an empty NaN; resources are not read or passed.
 * @param direction Positive value increases, negative decreases; 0 does not change value.
 * @param large A non-zero value selects large_change, otherwise small_change.
 * @return New number within the range; first step of NaN selects a limited zero without
 * increment. Impossible/invalid step preserves value; double overflow selects the corresponding
 * boundary.
 */
double tkui_core_number_step_value(const tkui_number_state *state, int direction, int large);
/**
 * @brief Accumulates the fraction wheel and extracts the integer steps without changing the number.
 * @param state The model to be changed is either NULL; the wheel remainder is retained between events.
 * @param delta Shift in units of 1/120 step; infinity is ignored.
 * @return The number of steps from -1024 to 1024; a large event saturates for a limited time UI.
 */
int tkui_core_number_wheel(tkui_number_state *state, double delta);

#ifdef __cplusplus
}
#endif
#endif
