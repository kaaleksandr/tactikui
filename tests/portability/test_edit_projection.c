/** @file test_edit_projection.c @brief Checks an unconfirmed IME projection without changing the source. */
#include "../../src/core/tkui_edit_model.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief Number of projection contract violations. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param condition Nonzero on success.
 * @param expression Borrowing description of the expression; not NULL.
 * @param line The test line number.
 * @return Returns nothing; increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once with diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks all failure stages, target range, and undo history invariance.
 * @param source Borrowing source model with maximum of at least 32; not NULL.
 * @return Returns nothing; the temporal projections are released.
 */
static void test_snapshot(tkui_edit_model *source)
{
    tkui_edit_model *projection = NULL;
    tkui_edit_preedit_range range;
    size_t index, baseline, anchor, caret;
    CHECK(tkui_edit_model_set(source, "ab") == TKUI_OK);
    CHECK(tkui_edit_model_insert(source, "c") == TKUI_OK);
    CHECK(tkui_edit_model_select(source, 1, 2) == TKUI_OK);
    baseline = tkui_test_live_allocations();
    for (index = 0; index < 3; ++index)
    {
        range.first = 77;
        range.last = 88;
        range.cursor = 99;
        tkui_test_fail_allocations_after(index);
        CHECK(tkui_edit_model_project_preedit(
                  source, "\xd0\x96\xd1\x91", 1, 1, &projection, &range) == TKUI_ERROR_MEMORY);
        CHECK(projection == NULL && range.first == 77 && range.last == 88 && range.cursor == 99);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(strcmp(tkui_edit_model_text(source), "abc") == 0);
        CHECK(tkui_edit_model_selection(source, &anchor, &caret) == TKUI_OK && anchor == 1 &&
              caret == 2);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_edit_model_project_preedit(source, "\xd0\x96\xd1\x91", 1, 1, &projection, &range) ==
          TKUI_OK);
    if (projection)
    {
        CHECK(strcmp(tkui_edit_model_text(projection), "a\xd0\x96\xd1\x91\x63") == 0);
        CHECK(range.first == 1 && range.last == 5 && range.cursor == 3);
        CHECK(tkui_edit_model_selection(projection, &anchor, &caret) == TKUI_OK && anchor == 3 &&
              caret == 5);
        CHECK(tkui_edit_model_is_read_only(projection));
        CHECK(tkui_edit_model_insert(projection, "q") == TKUI_ERROR_VALIDATION);
        tkui_edit_model_destroy(projection);
        projection = NULL;
    }
    CHECK(tkui_edit_model_undo(source) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(source), "ab") == 0);
    CHECK(tkui_edit_model_redo(source) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(source), "abc") == 0);
    CHECK(tkui_edit_model_project_preedit(source, "x", 2, 0, &projection, &range) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(projection == NULL);
    CHECK(tkui_edit_model_project_preedit(source, "\xc2\x81", 0, 0, &projection, &range) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_project_preedit(source, "", 0, 0, &projection, &range) ==
          TKUI_ERROR_ARGUMENT);
    tkui_edit_model_read_only(source, 1);
    CHECK(tkui_edit_model_project_preedit(source, "x", 0, 0, &projection, &range) ==
          TKUI_ERROR_VALIDATION);
    tkui_edit_model_read_only(source, 0);
}

/**
 * @brief Checks preedit merge with surrounding grapheme and unknown IME cursor.
 * @param source Borrowed model with maximum 32; not NULL.
 * @return Returns nothing; the source is changed only by explicit set/select commands.
 */
static void test_grapheme_merging(tkui_edit_model *source)
{
    tkui_edit_model *projection = NULL;
    tkui_edit_preedit_range range;
    size_t anchor, caret;
    CHECK(tkui_edit_model_set(source, "eX") == TKUI_OK);
    CHECK(tkui_edit_model_select(source, 1, 1) == TKUI_OK);
    CHECK(tkui_edit_model_project_preedit(source, "\xcc\x81", 0, 1, &projection, &range) ==
          TKUI_OK);
    if (projection)
    {
        CHECK(strcmp(tkui_edit_model_text(projection), "e\xcc\x81X") == 0);
        CHECK(range.first == 0 && range.last == 3 && range.cursor == 3);
        CHECK(tkui_edit_model_selection(projection, &anchor, &caret) == TKUI_OK && anchor == 0 &&
              caret == 3);
        CHECK(strcmp(tkui_edit_model_text(source), "eX") == 0);
        tkui_edit_model_destroy(projection);
        projection = NULL;
    }
    CHECK(tkui_edit_model_set(source, "\xf0\x9f\x91\xa9\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(tkui_edit_model_select(source, 4, 4) == TKUI_OK);
    CHECK(tkui_edit_model_project_preedit(source, "\xe2\x80\x8d", -1, 0, &projection, &range) ==
          TKUI_OK);
    if (projection)
    {
        CHECK(range.first == 0 && range.last == 11 && range.cursor == 11);
        CHECK(tkui_edit_model_selection(projection, &anchor, &caret) == TKUI_OK && anchor == 11 &&
              caret == 11);
        CHECK(strlen(tkui_edit_model_text(source)) == 8);
        tkui_edit_model_destroy(projection);
    }
}

/**
 * @brief Checks projection beyond the user maximum and complete memory release.
 * @return 0 for success, 1 for any violation.
 */
int main(void)
{
    tkui_edit_model *source = NULL, *projection = NULL;
    tkui_edit_preedit_range range;
    size_t baseline = tkui_test_live_allocations();
    CHECK(tkui_edit_model_create(32, &source) == TKUI_OK);
    if (source)
    {
        test_snapshot(source);
        test_grapheme_merging(source);
        tkui_edit_model_destroy(source);
    }
    CHECK(tkui_edit_model_create(2, &source) == TKUI_OK);
    if (source)
    {
        CHECK(tkui_edit_model_set(source, "ab") == TKUI_OK);
        CHECK(tkui_edit_model_select(source, 0, 2) == TKUI_OK);
        CHECK(tkui_edit_model_project_preedit(source, "XYZ", 0, 3, &projection, &range) == TKUI_OK);
        if (projection)
        {
            CHECK(strcmp(tkui_edit_model_text(projection), "XYZ") == 0);
            tkui_edit_model_destroy(projection);
        }
        CHECK(tkui_edit_model_insert(source, "XYZ") == TKUI_ERROR_FORMAT);
        CHECK(strcmp(tkui_edit_model_text(source), "ab") == 0);
        tkui_edit_model_destroy(source);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
