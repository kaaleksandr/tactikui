/** @file test_number_model.c @brief Checks NaN, ranges and steps of the general NumberBox model. */
#include <tactik/core/tkui_number_model.h>
#include <float.h>
#include <fenv.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param text Borrowed expression; not NULL, used before return.
 * @param line Source line number.
 * @return Returns nothing; failures increase when failed.
 */
static void check(int condition, const char *text, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, text);
        ++failures;
    }
}

/** @brief Checks the expression once against the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Creates an exact representation of double for binary64 boundary checks.
 * @param bits IEEE 754 bits, including Infinity, quiet/signaling NaN, and subnormal.
 * @return Double with the same representation; no memory is allocated.
 */
static double from_bits(uint64_t bits)
{
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

/**
 * @brief Checks the classification of all binary64 classes and unique defaults.
 * @return Returns nothing; models do not own resources and do not require disposal.
 */
static void classification(void)
{
    const uint64_t bits[] = { UINT64_C(0),
                              UINT64_C(0x8000000000000000),
                              UINT64_C(1),
                              UINT64_C(0x7fefffffffffffff),
                              UINT64_C(0x7ff0000000000000),
                              UINT64_C(0xfff0000000000000),
                              UINT64_C(0x7ff8000000000042),
                              UINT64_C(0xfff8000000000001),
                              UINT64_C(0x7ff0000000000001) };
    tkui_number_state state;
    size_t index;
    tkui_core_number_init(NULL);
    memset(&state, 0x55, sizeof(state));
    tkui_core_number_init(&state);
    CHECK(tkui_core_number_is_empty(state.value) &&
          tkui_core_number_is_empty(tkui_core_number_empty()));
    CHECK(state.minimum == -DBL_MAX && state.maximum == DBL_MAX);
    CHECK(state.small_change == 1.0 && state.large_change == 10.0 &&
          state.validation_mode == TKUI_NUMBER_VALIDATION_OVERWRITE &&
          state.spin_placement == TKUI_NUMBER_SPIN_HIDDEN && !state.accepts_expression &&
          !state.edit_dirty && !state.submitting && !state.wheel && state.hover_part == -1 &&
          state.pressed_part == -1);
    for (index = 0; index < sizeof(bits) / sizeof(bits[0]); ++index)
    {
        double value = from_bits(bits[index]);
        CHECK(tkui_core_number_finite(value) == (index < 4));
        CHECK(tkui_core_number_is_empty(value) == (index >= 6));
    }
    CHECK(tkui_core_number_same(0.0, -0.0));
    CHECK(tkui_core_number_same(from_bits(bits[6]), from_bits(bits[7])));
    CHECK(tkui_core_number_same(from_bits(bits[4]), from_bits(bits[4])));
    CHECK(!tkui_core_number_same(from_bits(bits[4]), from_bits(bits[5])));
    CHECK(!tkui_core_number_same(state.value, 0.0) && !tkui_core_number_same(1.0, 2.0));
}

/**
 * @brief Checks for boundary saturation, empty first step, both steps, and entry integrity.
 * @return It returns nothing; read_only and SDK availability remain the responsibility of the adapter.
 */
static void stepping(void)
{
    tkui_number_state state, previous;
    tkui_core_number_init(&state);
    CHECK(tkui_core_number_is_empty(tkui_core_number_step_value(NULL, 1, 0)));
    CHECK(!tkui_core_number_can_step(NULL, 1) && tkui_core_number_clamp(NULL, 42.0) == 42.0);
    state.minimum = 1.0;
    state.maximum = 10.0;
    CHECK(tkui_core_number_can_step(&state, 1) && tkui_core_number_can_step(&state, -1));
    CHECK(tkui_core_number_step_value(&state, 1, 0) == 1.0 &&
          tkui_core_number_step_value(&state, -1, 1) == 1.0);
    CHECK(tkui_core_number_is_empty(tkui_core_number_clamp(&state, state.value)));
    CHECK(tkui_core_number_clamp(&state, from_bits(UINT64_C(0x7ff0000000000000))) == 10.0);
    CHECK(tkui_core_number_clamp(&state, from_bits(UINT64_C(0xfff0000000000000))) == 1.0);
    state.minimum = -5.0;
    state.value = 1.25;
    state.small_change = 0.25;
    state.large_change = 2.0;
    previous = state;
    CHECK(tkui_core_number_step_value(&state, 1, 0) == 1.5);
    CHECK(tkui_core_number_step_value(&state, -1, 0) == 1.0);
    CHECK(tkui_core_number_step_value(&state, 1, 1) == 3.25);
    CHECK(tkui_core_number_step_value(&state, -1, 1) == -0.75);
    CHECK(!memcmp(&state, &previous, sizeof(state)));
    CHECK(!tkui_core_number_can_step(&state, 0) &&
          tkui_core_number_step_value(&state, 0, 0) == 1.25);
    state.value = state.maximum;
    CHECK(!tkui_core_number_can_step(&state, 1) &&
          tkui_core_number_step_value(&state, 1, 0) == state.maximum);
    state.value = state.minimum;
    CHECK(!tkui_core_number_can_step(&state, -1));
    /* Even validation-disabled out-of-range input returns to the boundary at the allowed step. */
    state.validation_mode = TKUI_NUMBER_VALIDATION_DISABLED;
    state.value = 100.0;
    CHECK(!tkui_core_number_can_step(&state, 1) && tkui_core_number_can_step(&state, -1));
    CHECK(tkui_core_number_step_value(&state, -1, 0) == 10.0);
    state.value = -100.0;
    CHECK(tkui_core_number_step_value(&state, 1, 0) == -5.0);
    state.minimum = state.maximum = 0.0;
    state.value = tkui_core_number_empty();
    CHECK(tkui_core_number_step_value(&state, -1, 1) == 0.0);
    state.value = 0.0;
    CHECK(!tkui_core_number_can_step(&state, -1) && !tkui_core_number_can_step(&state, 1));
}

/**
 * @brief Checks for double overflow, subnormal step and atomic deviation of the wrong model.
 * @return Returns nothing; the accuracy of the addition is not changed by artificial nextafter.
 */
static void limits(void)
{
    tkui_number_state state, previous;
    tkui_core_number_init(&state);
    state.value = DBL_MAX / 2.0;
    state.small_change = DBL_MAX;
    CHECK(tkui_core_number_step_value(&state, 1, 0) == DBL_MAX);
    state.value = -DBL_MAX / 2.0;
    CHECK(tkui_core_number_step_value(&state, -1, 0) == -DBL_MAX);
    state.value = 1.0;
    state.small_change = from_bits(1);
    CHECK(tkui_core_number_step_value(&state, 1, 0) == 1.0);
    state.large_change = 0.0;
    CHECK(tkui_core_number_step_value(&state, 1, 1) == 1.0);
    state.large_change = -1.0;
    CHECK(tkui_core_number_step_value(&state, -1, 1) == 1.0);
    state.large_change = tkui_core_number_empty();
    CHECK(tkui_core_number_step_value(&state, 1, 1) == 1.0);
    state.large_change = from_bits(UINT64_C(0x7ff0000000000000));
    CHECK(tkui_core_number_step_value(&state, -1, 1) == 1.0);
    state.minimum = 5.0;
    state.maximum = 1.0;
    previous = state;
    CHECK(!tkui_core_number_can_step(&state, 1) &&
          tkui_core_number_step_value(&state, 1, 0) == 1.0 &&
          tkui_core_number_clamp(&state, 20.0) == 20.0);
    CHECK(!memcmp(&state, &previous, sizeof(state)));
    state.minimum = tkui_core_number_empty();
    CHECK(!tkui_core_number_can_step(&state, -1) &&
          tkui_core_number_step_value(&state, -1, 0) == 1.0);
    tkui_core_number_init(&state);
    state.value = from_bits(UINT64_C(0x7ff0000000000000));
    CHECK(!tkui_core_number_can_step(&state, -1));
}

/**
 * @brief Checks for inappropriate FPU comparisons when the model is empty.
 * @return Returns nothing; restores the FPU environment after checking FE_INVALID.
 */
static void empty_comparisons(void)
{
    fenv_t environment;
    tkui_number_state state;
    double empty = tkui_core_number_empty();
    int saved = fegetenv(&environment) == 0;
    CHECK(saved);
    if (!saved)
    {
        return;
    }
    tkui_core_number_init(&state);
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(!tkui_core_number_same(empty, 1.0));
    CHECK(!tkui_core_number_same(1.0, empty));
    CHECK(tkui_core_number_same(empty, empty));
    CHECK(tkui_core_number_is_empty(tkui_core_number_clamp(&state, empty)));
    CHECK(!(fetestexcept(FE_INVALID) & FE_INVALID));
    CHECK(fesetenv(&environment) == 0);
}

/**
 * @brief Runs independent NumberBox numeric checks without editor, SDK and locale.
 * @return 0 on success, otherwise 1; resources are not allocated or transferred to ownership.
 */
int main(void)
{
    tkui_number_state state;
    classification();
    stepping();
    limits();
    empty_comparisons();
    /* The small events, the change of direction and the saturation do not lose the balance. */
    tkui_core_number_init(&state);
    CHECK(tkui_core_number_wheel(&state, 30.25) == 0);
    CHECK(tkui_core_number_wheel(&state, 89.75) == 1 && state.wheel == 0);
    CHECK(tkui_core_number_wheel(&state, -150) == -1 && state.wheel == -30);
    CHECK(tkui_core_number_wheel(&state, 60) == 0 && state.wheel == 30);
    CHECK(tkui_core_number_wheel(&state, DBL_MAX) == 1024 && state.wheel == 30);
    CHECK(tkui_core_number_wheel(&state, -DBL_MAX) == -1023 && state.wheel == -90);
    CHECK(tkui_core_number_wheel(&state, tkui_core_number_empty()) == 0 && state.wheel == -90);
    CHECK(tkui_core_number_wheel(NULL, 120) == 0);
    return failures ? 1 : 0;
}
