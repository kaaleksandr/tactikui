/** @file test_number_edit.c @brief NumberBox connection with UTF-8 editor and OOM atomicity. */
#include <tactik/core/tkui_number_edit.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; outputs the line number on failure.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "number edit: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks the confirmation modes, blank field, read-only setter, and length limit.
 * @return Returns nothing; releases its own model before exiting.
 */
static void behavior(void)
{
    tkui_number_state state;
    tkui_edit_model *editor = NULL;
    int changed = -1;
    tkui_core_number_init(&state);
    CHECK(tkui_edit_model_create(4096, &editor) == TKUI_OK);
    if (!editor)
    {
        return;
    }
    CHECK(tkui_core_number_edit_range(&state, editor, -10, 10) == TKUI_OK);
    CHECK(tkui_core_number_edit_set(&state, editor, 25) == TKUI_OK);
    CHECK(state.value == 10 && !strcmp(tkui_edit_model_text(editor), "10"));
    CHECK(tkui_edit_model_set(editor, "2+3") == TKUI_OK);
    state.edit_dirty = state.accepts_expression = 1;
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK);
    CHECK(changed == 1 && state.value == 5 && !state.edit_dirty);
    CHECK(!strcmp(tkui_edit_model_text(editor), "5"));
    CHECK(tkui_edit_model_set(editor, "wrong") == TKUI_OK);
    state.edit_dirty = 1;
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK);
    CHECK(changed == 0 && state.value == 5 && !state.edit_dirty);
    CHECK(!strcmp(tkui_edit_model_text(editor), "5"));
    CHECK(tkui_core_number_edit_validation(&state, editor, TKUI_NUMBER_VALIDATION_DISABLED) ==
          TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "wrong") == TKUI_OK);
    state.edit_dirty = 1;
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK);
    CHECK(changed == 0 && state.value == 5 && state.edit_dirty);
    CHECK(!strcmp(tkui_edit_model_text(editor), "wrong"));
    CHECK(tkui_edit_model_set(editor, "50") == TKUI_OK);
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK);
    CHECK(changed == 1 && state.value == 50);
    CHECK(tkui_core_number_edit_validation(&state, editor, TKUI_NUMBER_VALIDATION_OVERWRITE) ==
          TKUI_OK);
    CHECK(state.value == 10 && !strcmp(tkui_edit_model_text(editor), "10"));
    CHECK(tkui_edit_model_set(editor, "") == TKUI_OK);
    state.edit_dirty = 1;
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK);
    CHECK(changed == 1 && tkui_core_number_is_empty(state.value));
    state.edit_dirty = 1;
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK && changed == 0);
    tkui_edit_model_read_only(editor, 1);
    CHECK(tkui_core_number_edit_set(&state, editor, 7) == TKUI_OK && state.value == 7);
    CHECK(tkui_edit_model_set_maximum_utf16(editor, 1) == TKUI_OK);
    CHECK(tkui_core_number_edit_set(&state, editor, 10) == TKUI_ERROR_FORMAT);
    CHECK(state.value == 7 && !strcmp(tkui_edit_model_text(editor), "7"));
    changed = 99;
    CHECK(tkui_core_number_edit_commit(NULL, editor, &changed) == TKUI_ERROR_ARGUMENT &&
          changed == 99);
    CHECK(tkui_core_number_edit_range(&state, editor, 3, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_number_edit_validation(&state, editor, (tkui_number_validation_mode)42) ==
          TKUI_ERROR_ARGUMENT);
    state.submitting = state.edit_dirty = 1;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_number_edit_commit(&state, editor, &changed) == TKUI_OK && changed == 0);
    CHECK(state.edit_dirty && state.value == 7);
    tkui_test_reset_allocations();
    tkui_edit_model_destroy(editor);
}

/**
 * @brief Picks each setter/commit/range/validation failure and checks both models.
 * @param operation 0=set, 1=commit, 2=range, 3=validation.
 * @return Returns nothing; each pass frees the editor and checks for leaks.
 */
static void allocation_failures(int operation)
{
    size_t fail_at, baseline = tkui_test_live_allocations();
    int succeeded = 0;
    for (fail_at = 0; fail_at < 32 && !succeeded; ++fail_at)
    {
        tkui_number_state state, previous;
        tkui_edit_model *editor = NULL;
        tkui_status status;
        uint64_t revision;
        size_t anchor = 99, caret = 99;
        int changed = 99;
        tkui_core_number_init(&state);
        state.value = 8;
        state.minimum = 0;
        state.maximum = 10;
        state.accepts_expression = state.edit_dirty = 1;
        if (operation == 3)
        {
            state.validation_mode = TKUI_NUMBER_VALIDATION_DISABLED;
            state.maximum = 5;
        }
        CHECK(tkui_edit_model_create(4096, &editor) == TKUI_OK);
        if (!editor)
        {
            return;
        }
        CHECK(tkui_edit_model_set(editor, "1+") == TKUI_OK);
        CHECK(tkui_edit_model_insert(editor, "2") == TKUI_OK);
        CHECK(tkui_edit_model_select(editor, 2, 0) == TKUI_OK);
        previous = state;
        revision = tkui_edit_model_revision(editor);
        tkui_test_fail_allocations_after(fail_at);
        if (operation == 0)
        {
            status = tkui_core_number_edit_set(&state, editor, 4);
        }
        else if (operation == 1)
        {
            status = tkui_core_number_edit_commit(&state, editor, &changed);
        }
        else if (operation == 2)
        {
            status = tkui_core_number_edit_range(&state, editor, 0, 1);
        }
        else
        {
            status =
                tkui_core_number_edit_validation(&state, editor, TKUI_NUMBER_VALIDATION_OVERWRITE);
        }
        tkui_test_reset_allocations();
        if (status == TKUI_ERROR_MEMORY)
        {
            CHECK(!memcmp(&state, &previous, sizeof(state)));
            CHECK(!strcmp(tkui_edit_model_text(editor), "1+2"));
            CHECK(tkui_edit_model_revision(editor) == revision);
            CHECK(tkui_edit_model_selection(editor, &anchor, &caret) == TKUI_OK);
            CHECK(anchor == 2 && caret == 0 && changed == 99);
            CHECK(tkui_edit_model_can_history(editor, 0) && tkui_edit_model_is_modified(editor));
            CHECK(tkui_edit_model_undo(editor) == TKUI_OK);
            CHECK(!strcmp(tkui_edit_model_text(editor), "1+"));
        }
        else
        {
            CHECK(status == TKUI_OK);
            succeeded = status == TKUI_OK;
            CHECK(state.value == (operation == 0   ? 4
                                  : operation == 1 ? 3
                                  : operation == 2 ? 1
                                                   : 5));
            CHECK(!state.edit_dirty && !tkui_edit_model_can_history(editor, 0));
        }
        tkui_edit_model_destroy(editor);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded && fail_at > 1);
}

/**
 * @brief Runs tests of the general NumberBox editor without windows, fonts and callbacks.
 * @return 0 on success, otherwise 1.
 */
int main(void)
{
    int operation;
    size_t baseline = tkui_test_live_allocations();
    behavior();
    for (operation = 0; operation < 4; ++operation)
    {
        allocation_failures(operation);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
