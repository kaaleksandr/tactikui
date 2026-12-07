/** @file test_combo_model.c @brief Order, ownership, alias and UTF-8 atomicity of ComboBox items. */
#include <tactik/core/tkui_combo_model.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed diagnostic string; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks ownership, Unicode, insert/delete order and borrowing of data.
 * @return Nothing returns; all own resources are released.
 */
static void operations(void)
{
    tkui_combo_model model;
    char original[] = "Alpha";
    int payload = 42;
    uint64_t revision;
    size_t live = tkui_test_live_allocations();
    tkui_core_combo_model_init(&model);
    CHECK(!model.items && !model.count && !model.capacity && model.revision == 1);
    CHECK(tkui_core_combo_model_insert(&model, INT_MAX, original, &payload) == TKUI_OK);
    original[0] = 'Z';
    CHECK(!strcmp(model.items[0].text, "Alpha") && model.items[0].data == &payload);
    CHECK(tkui_core_combo_model_insert(&model, INT_MIN, "\xd0\x96\xf0\x9f\x9a\x80", NULL) ==
          TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&model, 1, NULL, NULL) == TKUI_OK);
    CHECK(model.count == 3 && !model.items[1].text[0]);
    CHECK(!strcmp(model.items[0].text, "\xd0\x96\xf0\x9f\x9a\x80"));
    CHECK(!strcmp(model.items[2].text, "Alpha") && model.items[2].data == &payload);
    CHECK(tkui_core_combo_model_set_text(&model, 2, model.items[2].text + 1) == TKUI_OK);
    CHECK(!strcmp(model.items[2].text, "lpha") && model.items[2].data == &payload);
    revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_combo_model_set_text(&model, 2, model.items[2].text) == TKUI_OK);
    CHECK(tkui_core_combo_model_set_data(&model, 2, &payload) == TKUI_OK);
    CHECK(model.revision == revision);
    CHECK(tkui_core_combo_model_set_data(&model, 1, &payload) == TKUI_OK);
    CHECK(model.revision == revision + 1 && model.items[1].data == &payload);
    CHECK(tkui_core_combo_model_remove(&model, 0) == TKUI_OK);
    CHECK(model.count == 2 && !model.items[0].text[0] && !strcmp(model.items[1].text, "lpha"));
    CHECK(tkui_core_combo_model_remove(&model, 1) == TKUI_OK);
    CHECK(tkui_core_combo_model_remove(&model, 0) == TKUI_OK);
    CHECK(model.count == 0 && !model.items[0].text && payload == 42);
    tkui_test_reset_allocations();
    model.revision = UINT64_MAX;
    CHECK(tkui_core_combo_model_insert(&model, 0, NULL, NULL) == TKUI_OK && model.revision == 1);
    tkui_core_combo_model_dispose(&model);
    tkui_core_combo_model_dispose(&model);
    tkui_core_combo_model_dispose(NULL);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks each insert failure on first selection and array growth, including aliases.
 * @param initial Number of starting points: 0, 1 or 8 for different separation paths.
 * @return Nothing returns; refusal saves resources and generation, no leakage.
 */
static void insertion_failures(int initial)
{
    tkui_combo_model model = { 0 };
    tkui_combo_item *items;
    char *first = NULL;
    uint64_t revision;
    int index, attempt, succeeded = 0, capacity;
    size_t live = tkui_test_live_allocations(), owned;
    for (index = 0; index < initial; ++index)
    {
        CHECK(tkui_core_combo_model_insert(&model, index, "item", NULL) == TKUI_OK);
    }
    items = model.items;
    capacity = model.capacity;
    revision = model.revision;
    if (initial)
    {
        first = items[0].text;
    }
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 4 && !succeeded; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_core_combo_model_insert(&model, 0, first ? first : "item", &model);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && model.items == items);
            CHECK(model.count == initial && model.capacity == capacity &&
                  model.revision == revision);
            CHECK(tkui_test_live_allocations() == owned);
            if (initial)
            {
                CHECK(model.items[0].text == first && !strcmp(first, "item"));
            }
        }
    }
    CHECK(succeeded && model.count == initial + 1 && model.revision == revision + 1);
    CHECK(!strcmp(model.items[0].text, "item") && model.items[0].data == &model);
    for (index = 1; index < model.count; ++index)
    {
        CHECK(!strcmp(model.items[index].text, "item") && !model.items[index].data);
    }
    tkui_core_combo_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks strict UTF-8, indexes, and string retention on replacement failure.
 * @return It returns nothing; errors do not change the model or leave any leaks.
 */
static void invalid_and_replace(void)
{
    tkui_combo_model model = { 0 };
    tkui_combo_item *items;
    char *text;
    uint64_t revision;
    size_t live = tkui_test_live_allocations();
    CHECK(tkui_core_combo_model_insert(&model, 0, "original", NULL) == TKUI_OK);
    items = model.items;
    text = items[0].text;
    revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_combo_model_insert(&model, 0, "\xc0\xaf", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_text(&model, 0, "\xed\xa0\x80") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_text(&model, 0, "\xf4\x90\x80\x80") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_text(&model, 0, "\xe2\x82") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_text(&model, 0, "replacement") == TKUI_ERROR_MEMORY);
    CHECK(tkui_core_combo_model_set_text(&model, -1, "valid") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_text(&model, 1, "valid") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_remove(&model, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_remove(&model, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_data(&model, 1, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_insert(NULL, 0, NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_text(NULL, 0, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_remove(NULL, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_model_set_data(NULL, 0, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_reset_allocations();
    CHECK(model.items == items && model.items[0].text == text && model.revision == revision);
    CHECK(model.count == 1 && !strcmp(text, "original"));
    CHECK(tkui_core_combo_model_set_text(&model, 0, NULL) == TKUI_OK);
    CHECK(!model.items[0].text[0] && model.revision == revision + 1);
    tkui_core_combo_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Performs portable tests of the model without display and fonts.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    operations();
    insertion_failures(0);
    insertion_failures(1);
    insertion_failures(8);
    invalid_and_replace();
    return failures ? 1 : 0;
}
