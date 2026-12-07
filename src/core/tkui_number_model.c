/** @file tkui_number_model.c @brief A common binary64 NumberBox model without rows and windows. */
#include "tkui_number_model.h"
#include <float.h>
#include <string.h>

/**
 * @brief Copying the IEEE 754 binary64 representation without aliasing and computing over NaN.
 * @param value Any double; copied to the local record.
 * @return Same 64-bit; supported platforms use binary64.
 */
static uint64_t number_bits(double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

/**
 * @brief Returns a canonical empty NumberBox value.
 * @return Quiet NaN binary64; memory and floating-point environment are not changed by arithmetic.
 */
double tkui_core_number_empty(void)
{
    const uint64_t bits = UINT64_C(0x7ff8000000000000);
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

/**
 * @brief Checks IEEE 754 order without calling the math runtime.
 * @param value Any double, including both Infinity and NaN.
 * @return 1 for finite number, otherwise 0.
 */
int tkui_core_number_finite(double value)
{
    return (number_bits(value) & UINT64_C(0x7ff0000000000000)) != UINT64_C(0x7ff0000000000000);
}

/**
 * @brief Recognizes non-zero mantis under IEEE 754 special order.
 * @param value Any double; the character bit does not affect the empty value.
 * @return 1 for NaN, otherwise 0.
 */
int tkui_core_number_is_empty(double value)
{
    return (number_bits(value) & UINT64_C(0x7fffffffffffffff)) > UINT64_C(0x7ff0000000000000);
}

/**
 * @brief Compares numbers and the same no value without dependence on NaN payload.
 * @param left First double; copying.
 * @param right Second double; copying.
 * @return 1 if equal numbers or two NaN, otherwise 0.
 */
int tkui_core_number_same(double left, double right)
{
    int left_empty = tkui_core_number_is_empty(left);
    int right_empty = tkui_core_number_is_empty(right);
    /* An empty value is not involved in the FPU comparison, even if only one operand is empty. */
    if (left_empty || right_empty)
    {
        return left_empty && right_empty;
    }
    return left == right;
}

/**
 * @brief Checks only the numerical limits common to clamp and step.
 * @param state The borrowed record is either NULL; memory is not changed.
 * @return 1 for finite ordered boundaries, otherwise 0.
 */
static int number_range_valid(const tkui_number_state *state)
{
    return state && tkui_core_number_finite(state->minimum) &&
           tkui_core_number_finite(state->maximum) && state->minimum <= state->maximum;
}

/**
 * @brief Initializes the model before creating the editor and other SDK resources.
 * @param state The editable record is either NULL for no-op; does not contain resources.
 * @return Returns nothing; sets NaN, +/-DBL_MAX, 1/10 steps and idle part -1.
 */
void tkui_core_number_init(tkui_number_state *state)
{
    if (!state)
    {
        return;
    }
    memset(state, 0, sizeof(*state));
    state->value = tkui_core_number_empty();
    state->minimum = -DBL_MAX;
    state->maximum = DBL_MAX;
    state->small_change = 1.0;
    state->large_change = 10.0;
    state->hover_part = state->pressed_part = -1;
}

/**
 * @brief Limits double, preserving NaN and the base value for faulty boundaries.
 * @param state Borrowed model or NULL.
 * @param value Any double, including Infinity/NaN.
 * @return Limited number or base value in the wrong model.
 */
double tkui_core_number_clamp(const tkui_number_state *state, double value)
{
    if (tkui_core_number_is_empty(value) || !number_range_valid(state))
    {
        return value;
    }
    if (value < state->minimum)
    {
        return state->minimum;
    }
    if (value > state->maximum)
    {
        return state->maximum;
    }
    return value;
}

/**
 * @brief Checks the number step availability regardless of read_only and window accessibility.
 * @param state Borrowed model with a finite value or NaN; NULL is rejected.
 * @param direction A positive value selects an increase, a negative one a decrease.
 * @return 1 for empty field or available direction; 0 for border, error or direction=0.
 */
int tkui_core_number_can_step(const tkui_number_state *state, int direction)
{
    if (!direction || !number_range_valid(state))
    {
        return 0;
    }
    if (tkui_core_number_is_empty(state->value))
    {
        return 1;
    }
    if (!tkui_core_number_finite(state->value))
    {
        return 0;
    }
    return direction > 0 ? state->value < state->maximum : state->value > state->minimum;
}

/**
 * @brief Calculates the saturated step without changing the source record.
 * @param state The borrowed model is either NULL, which corresponds to an empty NaN.
 * @param direction A character selects direction; 0 retains value.
 * @param large A non-zero value selects large_change, otherwise small_change.
 * @return Step result; incorrect parameters retain value, overflow saturates the boundary.
 */
double tkui_core_number_step_value(const tkui_number_state *state, int direction, int large)
{
    double change, value;
    if (!state)
    {
        return tkui_core_number_empty();
    }
    change = large ? state->large_change : state->small_change;
    if (!tkui_core_number_can_step(state, direction) || !tkui_core_number_finite(change) ||
        change <= 0.0)
    {
        return state->value;
    }
    if (tkui_core_number_is_empty(state->value))
    {
        /* The first step accepts a permissible zero without adding a step value. */
        return tkui_core_number_clamp(state, 0.0);
    }
    value = state->value + (direction > 0 ? change : -change);
    if (!tkui_core_number_finite(value))
    {
        value = direction > 0 ? state->maximum : state->minimum;
    }
    return tkui_core_number_clamp(state, value);
}

/**
 * @brief Extracts a limited number of steps, keeping a fraction of the wheel event.
 * @param state The model is either changeable or NULL for no-op.
 * @param delta Finite offset in 1/120 step units; NaN/Infinity are ignored.
 * @return Integer character steps within 1024; the value number remains unchanged.
 */
int tkui_core_number_wheel(tkui_number_state *state, double delta)
{
    double total;
    int steps;
    if (!state || !tkui_core_number_finite(delta))
    {
        return 0;
    }
    /* The restriction to int conversion eliminates overflow and long UI loops. */
    if (delta > 122880.0)
    {
        delta = 122880.0;
    }
    if (delta < -122880.0)
    {
        delta = -122880.0;
    }
    total = state->wheel + delta;
    steps = (int)(total / 120.0);
    state->wheel = total - steps * 120.0;
    return steps;
}
