/** @file test_edit_model.c @brief Checks UTF-8 editor, graphem, history and atomic memory failures. */
#include "../../src/core/tkui_edit_model.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief Number of contract violations. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param condition Nonzero on success.
 * @param expression Borrowing description of the expression; not NULL.
 * @param line The test line number.
 * @return Returns nothing; increases the error counter.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once and saves the violation location. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks the directed allocation against the expected byte boundaries.
 * @param model Borrowed model; not NULL.
 * @param expected_anchor Expected byte start.
 * @param expected_caret Byte cart expected.
 * @return Returns nothing; compares both ends.
 */
static void selection(tkui_edit_model *model, size_t expected_anchor, size_t expected_caret)
{
    size_t anchor = SIZE_MAX, caret = SIZE_MAX;
    CHECK(tkui_edit_model_selection(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == expected_anchor && caret == expected_caret);
}

/**
 * @brief Checks entire emoji-graphems, merging combining marks, undo and read-only.
 * @param model Borrowed model with maximum not less than 32; not NULL.
 * @return Returns nothing; leaves the normal input mode.
 */
static void test_commands(tkui_edit_model *model)
{
    const char emoji[] = "A\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80"
                         "B";
    CHECK(tkui_edit_model_set(model, emoji) == TKUI_OK);
    selection(model, 13, 13);
    CHECK(tkui_edit_model_move(model, -1, 0) == TKUI_OK);
    selection(model, 12, 12);
    CHECK(tkui_edit_model_move(model, -1, 1) == TKUI_OK);
    selection(model, 12, 1);
    CHECK(tkui_edit_model_select(model, 3, 3) == TKUI_ERROR_ARGUMENT);
    selection(model, 12, 1);
    CHECK(tkui_edit_model_delete(model, 1) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "AB") == 0);
    selection(model, 1, 1);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), emoji) == 0);
    selection(model, 12, 1);
    CHECK(tkui_edit_model_redo(model) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "AB") == 0);
    CHECK(tkui_edit_model_set(model, "\xf0\x9f\x91\xa9\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 4, 4) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "\xe2\x80\x8d") == TKUI_OK);
    selection(model, 11, 11);
    CHECK(tkui_edit_model_delete(model, -1) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
    CHECK(tkui_edit_model_set(model, "eX") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 1, 1) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "\xcc\x81") == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "e\xcc\x81X") == 0);
    selection(model, 3, 3);
    CHECK(tkui_edit_model_select(model, 0, 0) == TKUI_OK);
    CHECK(tkui_edit_model_delete(model, 1) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "X") == 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "a") == TKUI_OK);
    CHECK(tkui_edit_model_redo(model) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "ae\xcc\x81X") == 0);
    /* The input can borrow the current string: it lives until the snapshot is completed. */
    CHECK(tkui_edit_model_select(model, 5, 5) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, tkui_edit_model_text(model) + 4) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "ae\xcc\x81XX") == 0);
    tkui_edit_model_read_only(model, 1);
    CHECK(tkui_edit_model_insert(model, "q") == TKUI_ERROR_VALIDATION);
    CHECK(tkui_edit_model_delete(model, -1) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_edit_model_undo(model) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_edit_model_redo(model) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_edit_model_set(model, "abc") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 3, 0) == TKUI_OK);
    CHECK(tkui_edit_model_move(model, 1, 0) == TKUI_OK);
    selection(model, 3, 3);
    tkui_edit_model_read_only(model, 0);
    CHECK(tkui_edit_model_set(model, tkui_edit_model_text(model)) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
}

/**
 * @brief Checks for text, selection and undo savings on each allocator failure.
 * @param model Borrowed model with maximum 32; not NULL.
 * @return Returns nothing; restores the normal allocator.
 */
static void test_failures(tkui_edit_model *model)
{
    size_t index;
    for (index = 0; index < 2; ++index)
    {
        size_t baseline;
        CHECK(tkui_edit_model_set(model, "abc") == TKUI_OK);
        CHECK(tkui_edit_model_insert(model, "d") == TKUI_OK);
        CHECK(tkui_edit_model_select(model, 3, 1) == TKUI_OK);
        baseline = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(index);
        CHECK(tkui_edit_model_insert(model, "Z") == TKUI_ERROR_MEMORY);
        CHECK(strcmp(tkui_edit_model_text(model), "abcd") == 0);
        selection(model, 3, 1);
        CHECK(tkui_test_live_allocations() == baseline);
        /* Undo and redo do not allocate memory even if the allocator fails completely. */
        CHECK(tkui_edit_model_undo(model) == TKUI_OK);
        CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
        CHECK(tkui_edit_model_redo(model) == TKUI_OK);
        CHECK(strcmp(tkui_edit_model_text(model), "abcd") == 0);
        tkui_test_reset_allocations();
        baseline = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(index);
        CHECK(tkui_edit_model_set(model, "new") == TKUI_ERROR_MEMORY);
        CHECK(strcmp(tkui_edit_model_text(model), "abcd") == 0);
        selection(model, 3, 1);
        CHECK(tkui_test_live_allocations() == baseline);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_edit_model_insert(model, "\xed\xa0\x80") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_set(model, "a\nb") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_set(model, "\xe2\x80\xa8") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_set(model, "\xe2") == TKUI_ERROR_ARGUMENT);
    CHECK(strcmp(tkui_edit_model_text(model), "abcd") == 0);
}

/**
 * @brief Checks the variable limit, graphem trimming, modified and history management.
 * @param model Borrowing model with base limit 32; not NULL.
 * @return Returns nothing; returns the limit 32 and removes read-only.
 */
static void test_properties(tkui_edit_model *model)
{
    const char *text = "ae\xcc\x81\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80z";
    CHECK(tkui_edit_model_maximum(model) == 32);
    CHECK(!tkui_edit_model_is_modified(NULL) && !tkui_edit_model_can_history(NULL, 0));
    CHECK(tkui_edit_model_set(model, "abc") == TKUI_OK);
    CHECK(!tkui_edit_model_is_modified(model) && !tkui_edit_model_can_history(model, 0));
    CHECK(tkui_edit_model_insert(model, "") == TKUI_OK && !tkui_edit_model_is_modified(model));
    CHECK(tkui_edit_model_insert(model, "d") == TKUI_OK && tkui_edit_model_is_modified(model));
    CHECK(tkui_edit_model_can_history(model, 0) && !tkui_edit_model_can_history(model, 1));
    tkui_edit_model_modified(model, 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK && tkui_edit_model_is_modified(model));
    CHECK(!tkui_edit_model_can_history(model, 0) && tkui_edit_model_can_history(model, 1));
    tkui_edit_model_read_only(model, 1);
    CHECK(tkui_edit_model_can_history(model, 1));
    CHECK(tkui_edit_model_redo(model) == TKUI_ERROR_VALIDATION);
    tkui_edit_model_modified(model, 0);
    CHECK(tkui_edit_model_set_maximum(model, 16) == TKUI_OK);
    CHECK(!tkui_edit_model_can_history(model, 0) && !tkui_edit_model_can_history(model, 1));
    CHECK(!tkui_edit_model_is_modified(model));
    tkui_edit_model_read_only(model, 0);
    CHECK(tkui_edit_model_insert(model, "Z") == TKUI_OK);
    CHECK(tkui_edit_model_set_maximum(model, 32) == TKUI_OK);
    CHECK(tkui_edit_model_can_history(model, 0));
    CHECK(tkui_edit_model_set_maximum(model, 32) == TKUI_OK);
    CHECK(tkui_edit_model_can_history(model, 0));
    tkui_edit_model_clear_history(model);
    CHECK(!tkui_edit_model_can_history(model, 0) && tkui_edit_model_is_modified(model));
    tkui_edit_model_modified(model, 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK && !tkui_edit_model_is_modified(model));
    CHECK(tkui_edit_model_set(model, text) == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 15, 1) == TKUI_OK);
    tkui_edit_model_modified(model, 1);
    tkui_test_fail_allocations_after(0);
    /* The border inside the emoji-ZWJ removes the entire grapheme, not the damaged half. */
    CHECK(tkui_edit_model_set_maximum(model, 5) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "ae\xcc\x81") == 0);
    CHECK(tkui_edit_model_maximum(model) == 5 && !tkui_edit_model_is_modified(model));
    selection(model, 4, 1);
    CHECK(tkui_edit_model_set_maximum(model, 2) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "a") == 0);
    selection(model, 1, 1);
    CHECK(tkui_edit_model_set_maximum(model, 0) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
    selection(model, 0, 0);
    CHECK(tkui_edit_model_set_maximum(model, 65537) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_maximum(model) == 0);
    CHECK(tkui_edit_model_set_maximum(model, 32) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_edit_model_set(model, "abc") == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "d") == TKUI_OK);
    tkui_edit_model_modified(model, 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_model_set(model, "new") == TKUI_ERROR_MEMORY);
    CHECK(!tkui_edit_model_is_modified(model) && tkui_edit_model_can_history(model, 0));
    tkui_test_reset_allocations();
}

/**
 * @brief Checks the generation of actual text only, including same-value undo and OOM.
 * @return Returns nothing; the created model is completely released.
 */
static void test_revision(void)
{
    tkui_edit_model *model = NULL;
    uint64_t revision;
    CHECK(!tkui_edit_model_revision(NULL));
    CHECK(tkui_edit_model_create(128, &model) == TKUI_OK);
    CHECK(tkui_edit_model_revision(model) == 1);
    CHECK(tkui_edit_model_set(model, "ab") == TKUI_OK);
    revision = tkui_edit_model_revision(model);
    CHECK(revision == 2);
    CHECK(tkui_edit_model_select(model, 0, 2) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "ab") == TKUI_OK);
    CHECK(tkui_edit_model_revision(model) == revision);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK && tkui_edit_model_revision(model) == revision);
    CHECK(tkui_edit_model_set(model, "ab") == TKUI_OK &&
          tkui_edit_model_revision(model) == revision);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_model_set(model, "other") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_edit_model_revision(model) == revision);
    CHECK(tkui_edit_model_set_maximum(model, 1) == TKUI_OK);
    CHECK(tkui_edit_model_revision(model) == revision + 1);
    CHECK(tkui_edit_model_set_maximum(model, 128) == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 1, 1) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "b") == TKUI_OK);
    CHECK(tkui_edit_model_revision(model) == revision + 2);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK &&
          tkui_edit_model_revision(model) == revision + 3);
    CHECK(tkui_edit_model_redo(model) == TKUI_OK &&
          tkui_edit_model_revision(model) == revision + 4);
    tkui_edit_model_password(model, 1);
    tkui_edit_model_read_only(model, 1);
    CHECK(tkui_edit_model_revision(model) == revision + 4);
    tkui_edit_model_destroy(model);
}

/**
 * @brief Checks UTF-16 emoji/combining indexes, reverse range and no allocations.
 * @return Does not return anything; the own model is always released.
 */
static void test_utf16_selection(void)
{
    tkui_edit_model *model = NULL;
    size_t anchor = 99, caret = 99;
    uint64_t revision;
    CHECK(tkui_edit_model_create(32, &model) == TKUI_OK);
    if (!model)
    {
        return;
    }
    CHECK(tkui_edit_model_set(model,
                              "A\xcc\x81\xf0\x9f\x9a\x80"
                              "B") == TKUI_OK);
    revision = tkui_edit_model_revision(model);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_model_select_utf16(model, 3, 4) == TKUI_OK);
    CHECK(tkui_edit_model_selection_utf16(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == 2 && caret == 4);
    CHECK(tkui_edit_model_select_utf16(model, 3, 3) == TKUI_OK);
    CHECK(tkui_edit_model_selection_utf16(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == 2 && caret == 2);
    CHECK(tkui_edit_model_select_utf16(model, 4, 1) == TKUI_OK);
    CHECK(tkui_edit_model_selection_utf16(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == 4 && caret == 0);
    CHECK(tkui_edit_model_select_utf16(model, SIZE_MAX, SIZE_MAX) == TKUI_OK);
    CHECK(tkui_edit_model_selection_utf16(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == 5 && caret == 5);
    CHECK(tkui_edit_model_selection_utf16(NULL, &anchor, &caret) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_selection_utf16(model, &anchor, &anchor) == TKUI_ERROR_ARGUMENT);
    CHECK(anchor == 5 && caret == 5 && tkui_edit_model_revision(model) == revision);
    tkui_test_reset_allocations();
    tkui_edit_model_destroy(model);
}

/**
 * @brief Checks the UTF-16 limit on set/insert/undo and switches back to scalars.
 * @return Returns nothing; all checks preserve the whole supplementary scalars.
 */
static void test_utf16_limit(void)
{
    tkui_edit_model *model = NULL;
    CHECK(tkui_edit_model_create(32, &model) == TKUI_OK);
    if (!model)
    {
        return;
    }
    CHECK(tkui_edit_model_set_maximum_utf16(model, 3) == TKUI_OK);
    CHECK(tkui_edit_model_set(model,
                              "A\xf0\x9f\x9a\x80"
                              "B") == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "A\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_insert(model, "B") == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "A\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_select_utf16(model, 1, 3) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model,
                                 "\xf0\x9f\x9a\x80"
                                 "Z") == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "A\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_select_utf16(model, 0, 1) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "BC") == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "B\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "A\xf0\x9f\x9a\x80"));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_model_set(model, "new") == TKUI_ERROR_MEMORY);
    CHECK(!strcmp(tkui_edit_model_text(model), "A\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_set_maximum_utf16(model, 2) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "A") && !tkui_edit_model_can_history(model, 0));
    tkui_test_reset_allocations();
    CHECK(tkui_edit_model_set(model,
                              "\xf0\x9f\x9a\x80"
                              "Z") == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "\xf0\x9f\x9a\x80"));
    tkui_edit_model_read_only(model, 1);
    CHECK(tkui_edit_model_set_maximum_utf16(model, 1) == TKUI_OK);
    CHECK(!*tkui_edit_model_text(model));
    CHECK(tkui_edit_model_set(model, "AB") == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "A"));
    CHECK(tkui_edit_model_set_maximum_utf16(model, 0) == TKUI_OK);
    CHECK(tkui_edit_model_set(model, "AB") == TKUI_OK && !*tkui_edit_model_text(model));
    CHECK(tkui_edit_model_set_maximum_utf16(model, 65537) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_model_set_maximum(model, 1) == TKUI_OK);
    CHECK(tkui_edit_model_set(model, "\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(tkui_edit_model_set(model, "AB") == TKUI_ERROR_FORMAT);
    tkui_edit_model_destroy(model);
}

/**
 * @brief Runs model/generation/UTF-16 checks and monitors for complete memory release.
 * @return 0 for success, 1 for breach of any contract.
 */
int main(void)
{
    tkui_edit_model *model = NULL;
    size_t baseline = tkui_test_live_allocations(), index;
    test_revision();
    test_utf16_selection();
    test_utf16_limit();
    for (index = 0; index < 3; ++index)
    {
        tkui_test_fail_allocations_after(index);
        CHECK(tkui_edit_model_create(32, &model) == TKUI_ERROR_MEMORY);
        CHECK(model == NULL && tkui_test_live_allocations() == baseline);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_edit_model_create(32, &model) == TKUI_OK);
    if (model)
    {
        test_commands(model);
        test_failures(model);
        test_properties(model);
        tkui_edit_model_destroy(model);
    }
    CHECK(tkui_edit_model_create(1, &model) == TKUI_OK);
    if (model)
    {
        CHECK(tkui_edit_model_set(model, "\xf0\x9f\x98\x80") == TKUI_OK);
        CHECK(tkui_edit_model_insert(model, "a") == TKUI_ERROR_FORMAT);
        CHECK(tkui_edit_model_set(model, "e\xcc\x81") == TKUI_ERROR_FORMAT);
        CHECK(strcmp(tkui_edit_model_text(model), "\xf0\x9f\x98\x80") == 0);
        CHECK(tkui_edit_model_delete(model, -1) == TKUI_OK);
        CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
        CHECK(tkui_edit_model_delete(model, 1) == TKUI_OK);
        tkui_edit_model_destroy(model);
    }
    CHECK(tkui_edit_model_create(0, &model) == TKUI_OK);
    if (model)
    {
        CHECK(tkui_edit_model_insert(model, "a") == TKUI_ERROR_FORMAT);
        CHECK(tkui_edit_model_insert(model, "") == TKUI_OK);
        tkui_edit_model_destroy(model);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_edit_model_create(65536, &model) == TKUI_OK);
    if (model)
    {
        char *large = (char *)tkui_alloc(65538);
        CHECK(large != NULL);
        if (large)
        {
            memset(large, 'a', 65536);
            large[65536] = 0;
            CHECK(tkui_edit_model_set(model, large) == TKUI_OK);
            CHECK(tkui_edit_model_insert(model, "a") == TKUI_ERROR_FORMAT);
            large[65536] = 'b';
            large[65537] = 0;
            CHECK(tkui_edit_model_set(model, large) == TKUI_ERROR_FORMAT);
            CHECK(strlen(tkui_edit_model_text(model)) == 65536);
            tkui_free(large);
        }
        tkui_edit_model_destroy(model);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
