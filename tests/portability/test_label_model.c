/** @file test_label_model.c @brief UTF-8 inscription: directional highlighting, exact grapheme and OOM. */
#include <tactik/core/tkui_label_model.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of violations, including Release checks without assert. */
static int failures;

/**
 * @brief Considers a breach of model contract.
 * @param condition Nonzero on success.
 * @param expression The borrowed test text; not NULL.
 * @param line The test line number.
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

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks for exact grapheme, CRLF, byte order, and independent text ownership.
 * @return Does not return anything; releases the model and checks the atomicity of all outputs.
 */
static void test_unicode(void)
{
    char source[] = "A\r\nf\xcc\x81\xf0\x9f\x9a\x80\xe2\x80\x8d\xf0\x9f\x9a\x80";
    tkui_label_model *model = NULL;
    size_t anchor = 99, caret = 88;
    uint64_t revision;
    char buffer[32], short_buffer[2] = { 'X', 'Y' };
    CHECK(tkui_label_model_create(source, &model) == TKUI_OK);
    revision = tkui_label_model_revision(model);
    CHECK(revision != 0);
    memset(source, 'Z', sizeof(source));
    CHECK(strcmp(tkui_label_model_text(model),
                 "A\r\nf\xcc\x81\xf0\x9f\x9a\x80\xe2\x80\x8d\xf0\x9f\x9a\x80") == 0);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 0);
    CHECK(tkui_label_model_select(model, 17, 1) == TKUI_OK);
    CHECK(tkui_label_model_revision(model) == revision);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 17 &&
          caret == 1);
    CHECK(tkui_label_model_selected_text(model, NULL, 0) == 17);
    CHECK(tkui_label_model_selected_text(model, short_buffer, sizeof(short_buffer)) == 17);
    CHECK(short_buffer[0] == 'X' && short_buffer[1] == 'Y');
    CHECK(tkui_label_model_selected_text(model, buffer, sizeof(buffer)) == 17);
    CHECK(strcmp(buffer, "\r\nf\xcc\x81\xf0\x9f\x9a\x80\xe2\x80\x8d\xf0\x9f\x9a\x80") == 0);
    CHECK(tkui_label_model_select(model, 0, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_select(model, 0, 4) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_select(model, 0, 7) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_select(model, 0, 10) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_select(model, 0, 18) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 17 &&
          caret == 1);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_model_set_text(model, tkui_label_model_text(model)) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_label_model_revision(model) == revision);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 17 &&
          caret == 1);
    CHECK(tkui_label_model_select(model, 1, 3) == TKUI_OK);
    CHECK(tkui_label_model_selected_text(model, buffer, sizeof(buffer)) == 3 &&
          strcmp(buffer, "\r\n") == 0);
    CHECK(tkui_label_model_select(model, 3, 3) == TKUI_OK);
    CHECK(tkui_label_model_selected_text(model, buffer, sizeof(buffer)) == 1 && buffer[0] == 0);
    CHECK(tkui_label_model_set_text(model, tkui_label_model_text(model) + 3) == TKUI_OK);
    CHECK(tkui_label_model_revision(model) != revision);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 0);
    CHECK(strcmp(tkui_label_model_text(model),
                 "f\xcc\x81\xf0\x9f\x9a\x80\xe2\x80\x8d\xf0\x9f\x9a\x80") == 0);
    anchor = 99;
    CHECK(tkui_label_model_selection(model, &anchor, NULL) == TKUI_ERROR_ARGUMENT && anchor == 99);
    CHECK(tkui_label_model_set_text(model, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_select(model, 0, 3) == TKUI_OK);
    tkui_label_model_destroy(model);
}

/**
 * @brief Checks each own stage of create/set_text selections and model saving at OOM.
 * @return Returns nothing; the number of live allocations is returned to the baseline.
 */
static void test_failures(void)
{
    tkui_label_model *model = NULL;
    size_t baseline = tkui_test_live_allocations(), attempt, owned, anchor, caret;
    char *large = (char *)malloc(65538);
    for (attempt = 0; attempt < 3; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_label_model_create("old", &model) == TKUI_ERROR_MEMORY && !model);
        tkui_test_reset_allocations();
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(tkui_label_model_create("old", &model) == TKUI_OK);
    CHECK(tkui_label_model_select(model, 3, 1) == TKUI_OK);
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 2; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_label_model_set_text(model, "new\ntext") == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(strcmp(tkui_label_model_text(model), "old") == 0);
        CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 3 &&
              caret == 1);
        CHECK(tkui_test_live_allocations() == owned);
    }
    CHECK(large != NULL);
    if (large)
    {
        memset(large, 'A', 65537);
        large[65537] = 0;
        CHECK(tkui_label_model_set_text(model, large) == TKUI_ERROR_FORMAT);
        CHECK(strcmp(tkui_label_model_text(model), "old") == 0);
        large[65536] = 0;
        CHECK(tkui_label_model_set_text(model, large) == TKUI_OK);
        CHECK(tkui_label_model_select(model, 0, 65536) == TKUI_OK);
        CHECK(tkui_label_model_selected_text(model, NULL, 0) == 65537);
        free(large);
    }
    CHECK(tkui_label_model_set_text(model, "") == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 0) == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 1) == TKUI_ERROR_ARGUMENT);
    tkui_label_model_destroy(model);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks word segments, cache, graphem security and OOM atomicity.
 * @return Returns nothing; text/selection/generation is not changed from requests, no leaks.
 */
static void test_words(void)
{
    const char *text = "can't e\xcc\x81 \xd0\x96\r\n\xf0\x9f\x9a\x80";
    const size_t offsets[] = { 0, 2, 5, 6, 9, 10, 12, 14, 18 };
    const size_t starts[] = { 0, 0, 5, 6, 9, 10, 12, 14, 14 };
    const size_t ends[] = { 5, 5, 6, 9, 10, 12, 14, 18, 18 };
    tkui_label_model *model = NULL;
    size_t baseline = tkui_test_live_allocations(), owned, index, first = 99, last = 88;
    size_t moved = 77, anchor, caret;
    uint64_t revision;
    CHECK(tkui_label_model_create(text, &model) == TKUI_OK);
    CHECK(tkui_label_model_select(model, 18, 6) == TKUI_OK);
    revision = tkui_label_model_revision(model);
    owned = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_model_word_range(model, 2, &first, &last) == TKUI_ERROR_MEMORY);
    CHECK(tkui_label_model_word_move(model, 2, 1, &moved) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(first == 99 && last == 88 && moved == 77);
    CHECK(tkui_test_live_allocations() == owned);
    for (index = 0; index < sizeof(offsets) / sizeof(offsets[0]); ++index)
    {
        CHECK(tkui_label_model_word_range(model, offsets[index], &first, &last) == TKUI_OK);
        CHECK(first == starts[index] && last == ends[index]);
    }
    CHECK(tkui_label_model_word_move(model, 2, 1, &moved) == TKUI_OK && moved == 5);
    CHECK(tkui_label_model_word_move(model, 2, -1, &moved) == TKUI_OK && moved == 0);
    CHECK(tkui_label_model_word_move(model, 12, 1, &moved) == TKUI_OK && moved == 14);
    CHECK(tkui_label_model_word_move(model, 12, -1, &moved) == TKUI_OK && moved == 10);
    CHECK(tkui_label_model_word_move(model, 18, 1, &moved) == TKUI_OK && moved == 18);
    CHECK(tkui_label_model_word_move(model, 0, -1, &moved) == TKUI_OK && moved == 0);
    first = 99;
    last = 88;
    moved = 77;
    CHECK(tkui_label_model_word_range(model, 7, &first, &last) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_word_range(model, 13, &first, &last) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_word_range(model, 0, &first, &first) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_word_range(NULL, 0, &first, &last) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_word_move(model, 2, 0, &moved) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_word_move(model, 19, 1, &moved) == TKUI_ERROR_ARGUMENT);
    CHECK(first == 99 && last == 88 && moved == 77);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_model_set_text(model, text) == TKUI_OK);
    CHECK(tkui_label_model_word_move(model, 2, 1, &moved) == TKUI_OK && moved == 5);
    CHECK(tkui_label_model_set_text(model, "replacement") == TKUI_ERROR_MEMORY);
    CHECK(tkui_label_model_word_range(model, 6, &first, &last) == TKUI_OK && first == 6 &&
          last == 9);
    tkui_test_reset_allocations();
    CHECK(tkui_label_model_revision(model) == revision);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 18 &&
          caret == 6);
    CHECK(tkui_label_model_set_text(model, "") == TKUI_OK);
    CHECK(tkui_test_live_allocations() == owned);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_model_word_range(model, 0, &first, &last) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_label_model_word_range(model, 0, &first, &last) == TKUI_OK && first == 0 &&
          last == 0);
    CHECK(tkui_label_model_word_move(model, 0, 1, &moved) == TKUI_OK && moved == 0);
    tkui_label_model_destroy(model);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks UTF-16 indexes without splitting combining/pair/CRLF and without allocations.
 * @return Returns nothing; NULL/alias output is saved on error.
 */
static void test_utf16_selection(void)
{
    const size_t inputs[][2] = {
        { 1, 1 },       { 1, 2 }, { 3, 3 }, { 3, 4 }, { 4, 3 }, { 5, 6 }, { SIZE_MAX, SIZE_MAX },
        { SIZE_MAX, 0 }
    };
    const size_t expected[][2] = { { 0, 0 }, { 0, 2 }, { 2, 2 }, { 2, 4 },
                                   { 4, 2 }, { 4, 6 }, { 7, 7 }, { 7, 0 } };
    tkui_label_model *model = NULL;
    size_t index, anchor = 99, caret = 88;
    CHECK(tkui_label_model_create("A\xcc\x81\xf0\x9f\x9a\x80\r\nZ", &model) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    for (index = 0; index < sizeof(inputs) / sizeof(inputs[0]); ++index)
    {
        CHECK(tkui_label_model_select_utf16(model, inputs[index][0], inputs[index][1]) == TKUI_OK);
        CHECK(tkui_label_model_selection_utf16(model, &anchor, &caret) == TKUI_OK);
        CHECK(anchor == expected[index][0] && caret == expected[index][1]);
    }
    tkui_test_reset_allocations();
    anchor = 99;
    caret = 88;
    CHECK(tkui_label_model_select_utf16(NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_selection_utf16(NULL, &anchor, &caret) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_selection_utf16(model, NULL, &caret) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_selection_utf16(model, &anchor, &anchor) == TKUI_ERROR_ARGUMENT);
    CHECK(anchor == 99 && caret == 88);
    tkui_label_model_destroy(model);
}

/**
 * @brief Checks model and UTF-16 indexes without SDL, text renderer and system fonts.
 * @return 0 on success, otherwise 1; all allocations are released.
 */
int main(void)
{
    tkui_label_model *model = NULL;
    size_t baseline = tkui_test_live_allocations();
    CHECK(tkui_label_model_create(NULL, &model) == TKUI_ERROR_ARGUMENT && !model);
    CHECK(tkui_label_model_create("", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_text(NULL) == NULL);
    CHECK(tkui_label_model_revision(NULL) == 0);
    CHECK(tkui_label_model_select(NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_model_selected_text(NULL, NULL, 0) == 0);
    tkui_label_model_destroy(NULL);
    test_unicode();
    test_failures();
    test_words();
    test_utf16_selection();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
