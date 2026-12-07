/** @file test_field_edit.c @brief Checks guard completion, retry and new commit from callbacks. */
#include <tactik/core/tkui_field_edit.h>
#include <stdio.h>

/** @brief Number of violations of the verified protocol. */
static int failures;

/**
 * @brief Logs a violation with an expression and a string.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks for completed modified/unmodified input, reentry and check/snap errors.
 * @return 0 if all tests are successful, otherwise 1.
 */
int main(void)
{
    tkui_field_edit_state state = { 0 };
    int started = 99, flags;
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_FOCUS_LOST, 0, 1, 1, &started) ==
              TKUI_OK &&
          !started && !state.finishing);
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_ENTER, 0, 1, 1, &started) == TKUI_OK &&
          started && state.finishing && !state.pending);
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_ENTER, 0, 1, 1, &started) ==
              TKUI_ERROR_ARGUMENT &&
          !started && state.finishing);
    /* A VALIDATING error requires a new attempt even without new user input. */
    tkui_field_edit_end(&state, TKUI_ERROR_VALIDATION);
    CHECK(state.pending && !state.finishing);
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_FOCUS_LOST, 0, 1, 1, &started) ==
              TKUI_OK &&
          started && !state.pending);
    state.pending = 1;
    state.composing = 1;
    tkui_field_edit_end(&state, TKUI_OK);
    CHECK(state.pending && state.composing && !state.finishing);
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_FOCUS_LOST, 0, 1, 1, &started) ==
              TKUI_OK &&
          !started && state.pending);
    state.composing = 0;
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_FOCUS_LOST, 0, 1, 1, &started) ==
              TKUI_OK &&
          started);
    tkui_field_edit_end(&state, TKUI_ERROR_MEMORY);
    CHECK(state.pending && !state.finishing);
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_ENTER, 0, 1, 1, &started) == TKUI_OK &&
          started);
    tkui_field_edit_end(&state, TKUI_OK);
    CHECK(!state.pending && !state.finishing);
    tkui_field_edit_end(&state, TKUI_ERROR_MEMORY);
    CHECK(!state.pending);
    for (flags = 0; flags < 8; ++flags)
    {
        state.pending = 1;
        CHECK(tkui_field_edit_begin(
                  &state, TKUI_EDIT_FINISH_ENTER, flags & 1, flags & 2, flags & 4, &started) ==
              TKUI_OK);
        CHECK(started == (flags == 6));
        if (started)
        {
            tkui_field_edit_end(&state, TKUI_OK);
        }
        else
        {
            CHECK(state.pending && !state.finishing);
        }
    }
    state.pending = 1;
    CHECK(tkui_field_edit_begin(&state, (tkui_edit_finish_reason)99, 0, 1, 1, &started) ==
              TKUI_ERROR_ARGUMENT &&
          !started && state.pending);
    CHECK(tkui_field_edit_begin(NULL, TKUI_EDIT_FINISH_ENTER, 0, 1, 1, &started) ==
              TKUI_ERROR_ARGUMENT &&
          !started);
    CHECK(tkui_field_edit_begin(&state, TKUI_EDIT_FINISH_ENTER, 0, 1, 1, NULL) ==
          TKUI_ERROR_ARGUMENT);
    tkui_field_edit_end(NULL, TKUI_OK);
    return failures ? 1 : 0;
}
