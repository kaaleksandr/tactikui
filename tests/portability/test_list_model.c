/** @file test_list_model.c @brief UTF-8 strings, sparse cells, columns, and memory failures. */
#include <tactik/core/tkui_list_model.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The string of the condition to be tested.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "list model: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks Unicode, alias, order, sparse cells and independent string lifetime.
 * @return Returns nothing; releases the model, data remains the property of the test.
 */
static void behavior(void)
{
    tkui_list_model model = { 0 };
    int data = 42;
    const int order[] = { 2, 0, 1 }, invalid[] = { 0, 0, 2 };
    uint64_t revision;
    CHECK(tkui_core_list_model_insert(&model, 99, "Жук 🚀", &data) == TKUI_OK);
    CHECK(model.count == 1 && model.rows[0].data == &data && !model.rows[0].selected);
    CHECK(!strcmp(tkui_core_list_model_cell(&model, 0, 0), "Жук 🚀"));
    CHECK(!tkui_core_list_model_cell(&model, 0, 1));
    CHECK(tkui_core_list_model_add_column(&model, "Имя", 120, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, "値", 16000, TKUI_TEXT_CENTER) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, NULL, 1, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(model.rows[0].cell_count == 1 && !*tkui_core_list_model_cell(&model, 0, 2));
    CHECK(tkui_core_list_model_set_cell(&model, 0, 2, "é") == TKUI_OK);
    CHECK(model.rows[0].cell_count == 3 && !*tkui_core_list_model_cell(&model, 0, 1));
    CHECK(tkui_core_list_model_set_cell(&model, 0, 1, model.rows[0].cells[2]) == TKUI_OK);
    CHECK(model.rows[0].cells[1] != model.rows[0].cells[2]);
    CHECK(!strcmp(model.rows[0].cells[1], model.rows[0].cells[2]));
    CHECK(tkui_core_list_model_order(&model, order, 3) == TKUI_OK);
    CHECK(model.columns[0].order == 2 && model.columns[2].order == 1);
    revision = model.revision;
    CHECK(tkui_core_list_model_order(&model, invalid, 3) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_order(&model, order, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(model.revision == revision && model.columns[0].order == 2);
    CHECK(tkui_core_list_model_set_column(&model, 1, model.columns[0].text, 300, TKUI_TEXT_RIGHT) ==
          TKUI_OK);
    CHECK(model.columns[1].order == 0 && model.columns[1].width == 300);
    CHECK(!strcmp(model.columns[1].text, "Имя") && model.columns[1].text != model.columns[0].text);
    CHECK(tkui_core_list_model_insert(&model, -5, model.rows[0].cells[0], NULL) == TKUI_OK);
    CHECK(model.count == 2 && model.rows[1].data == &data);
    model.rows[1].selected = 1;
    CHECK(tkui_core_list_model_remove(&model, 0) == TKUI_OK);
    CHECK(model.rows[0].selected && model.rows[0].data == &data);
    tkui_test_fail_allocations_after(0);
    tkui_core_list_model_clear_columns(&model);
    tkui_test_reset_allocations();
    CHECK(!model.column_count && model.rows[0].cell_count == 1 && model.rows[0].selected);
    CHECK(!strcmp(tkui_core_list_model_cell(&model, 0, 0), "Жук 🚀"));
    CHECK(tkui_core_list_model_add_column(&model, "new", 10, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, "next", 10, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(!*tkui_core_list_model_cell(&model, 0, 1));
    CHECK(tkui_core_list_model_set_cell(&model, 0, 1, "new cell") == TKUI_OK);
    tkui_core_list_model_clear(&model);
    CHECK(!model.count && !model.rows && model.column_count == 2 && data == 42);
    model.revision = UINT64_MAX;
    tkui_core_list_model_clear(&model);
    CHECK(model.revision == 1);
    tkui_core_list_model_dispose(&model);
    CHECK(!model.rows && !model.columns && !model.revision);
}

/**
 * @brief Checks for invalid indexes, strict UTF-8, and column restrictions without mutation.
 * @return Returns nothing; incorrect operations do not allocate memory.
 */
static void invalid_arguments(void)
{
    tkui_list_model model;
    tkui_core_list_model_init(&model);
    CHECK(model.revision == 1);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_model_insert(NULL, 0, "", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_insert(&model, 0, "\xc0\xaf", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_set_cell(&model, 0, 0, "") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_remove(&model, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_add_column(&model, "", 0, TKUI_TEXT_LEFT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_add_column(&model, "", 16001, TKUI_TEXT_LEFT) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_add_column(&model, "", 10, (tkui_text_align)99) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_set_column(&model, 0, "", 10, TKUI_TEXT_LEFT) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_order(NULL, NULL, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_core_list_model_cell(NULL, 0, 0));
    CHECK(model.revision == 1);
    tkui_test_reset_allocations();
    CHECK(tkui_core_list_model_order(&model, NULL, 0) == TKUI_OK);
    tkui_core_list_model_dispose(&model);
    tkui_core_list_model_dispose(NULL);
}

/**
 * @brief Recalls each failure of insertion, sparse array growth, column addition and replacement.
 * @return Returns nothing; checks for accurate pointer retention and no leaks.
 */
static void allocation_failures(void)
{
    int operation;
    for (operation = 0; operation < 4; ++operation)
    {
        int allocation, succeeded = 0;
        for (allocation = 0; allocation < 8 && !succeeded; ++allocation)
        {
            tkui_list_model model = { 0 };
            tkui_list_model before;
            char **cells;
            char *text, *title;
            int index;
            size_t baseline = tkui_test_live_allocations(), owned;
            tkui_status status;
            for (index = 0; index < 8; ++index)
            {
                CHECK(tkui_core_list_model_insert(&model, index, "row", NULL) == TKUI_OK);
                CHECK(tkui_core_list_model_add_column(&model, "column", 80, TKUI_TEXT_LEFT) ==
                      TKUI_OK);
            }
            model.rows[0].selected = 1;
            before = model;
            cells = model.rows[0].cells;
            text = cells[0];
            title = model.columns[0].text;
            owned = tkui_test_live_allocations();
            tkui_test_fail_allocations_after(allocation);
            if (operation == 0)
            {
                status = tkui_core_list_model_insert(&model, 0, text, NULL);
            }
            else if (operation == 1)
            {
                status = tkui_core_list_model_set_cell(&model, 0, 7, text);
            }
            else if (operation == 2)
            {
                status = tkui_core_list_model_add_column(&model, title, 90, TKUI_TEXT_CENTER);
            }
            else
            {
                status = tkui_core_list_model_set_column(&model, 0, title, 90, TKUI_TEXT_CENTER);
            }
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                succeeded = 1;
                CHECK(model.revision != before.revision);
                CHECK(operation != 0 || (model.count == 9 && model.rows[1].selected));
                CHECK(operation != 1 || !strcmp(tkui_core_list_model_cell(&model, 0, 7), "row"));
                CHECK(operation != 2 || model.column_count == 9);
                CHECK(operation != 3 || model.columns[0].width == 90);
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == owned);
                CHECK(model.rows == before.rows && model.columns == before.columns &&
                      model.capacity == before.capacity &&
                      model.column_capacity == before.column_capacity &&
                      model.count == before.count && model.column_count == before.column_count &&
                      model.revision == before.revision);
                CHECK(model.rows[0].cells == cells && cells[0] == text &&
                      model.rows[0].cell_count == 1 && model.rows[0].selected &&
                      model.columns[0].text == title && model.columns[0].width == 80);
            }
            tkui_core_list_model_dispose(&model);
            CHECK(tkui_test_live_allocations() == baseline);
        }
        CHECK(succeeded);
    }
}

/**
 * @brief Checks sparse cloning, bounded allocations, ownership, and rollback at every failure.
 * @return No value. Releases both models and retains the borrowed user data.
 */
static void cloning(void)
{
    tkui_list_model source = { 0 }, destination = { 0 }, original, before;
    int order[] = { 1, 0 }, data = 42, allocation, success = 0;
    size_t baseline = tkui_test_live_allocations(), owned, source_blocks;
    CHECK(tkui_core_list_model_add_column(&source, "Имя", 100, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&source, "Значение", 60, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(tkui_core_list_model_order(&source, order, 2) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&source, 0, "Жук 🚀", &data) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&source, 1, "Second", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_set_cell(&source, 0, 1, "42") == TKUI_OK);
    source.rows[1].selected = 1;
    /* An empty unselected cell is different from an empty row itself. */
    CHECK(tkui_core_list_model_add_column(&source, "Third", 80, TKUI_TEXT_CENTER) == TKUI_OK);
    CHECK(tkui_core_list_model_set_cell(&source, 1, 2, "") == TKUI_OK);
    source_blocks = tkui_test_live_allocations() - baseline;
    CHECK(tkui_core_list_model_insert(&destination, 0, "Old", &data) == TKUI_OK);
    original = source;
    before = destination;
    owned = tkui_test_live_allocations();
    /* A direct clone needs at most one allocation per live block in the source model. */
    for (allocation = 0; (size_t)allocation <= source_blocks && !success; ++allocation)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(allocation);
        status = tkui_core_list_model_clone(&source, &destination);
        tkui_test_reset_allocations();
        CHECK(!memcmp(&source, &original, sizeof(source)));
        CHECK(!strcmp(source.rows[0].cells[0], "Жук 🚀"));
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&destination, &before, sizeof(destination)));
            CHECK(!strcmp(destination.rows[0].cells[0], "Old"));
            CHECK(tkui_test_live_allocations() == owned);
        }
    }
    CHECK(success);
    if (success)
    {
        CHECK(destination.rows != source.rows && destination.columns != source.columns);
        CHECK(destination.revision == source.revision && destination.count == 2);
        CHECK(destination.columns[0].order == 1 && destination.columns[1].order == 0);
        CHECK(destination.columns[1].alignment == TKUI_TEXT_RIGHT);
        CHECK(destination.columns[1].width == 60 && destination.column_count == 3);
        CHECK(destination.rows[0].cells[0] != source.rows[0].cells[0]);
        CHECK(destination.rows[0].data == &data && destination.rows[1].selected);
        CHECK(destination.rows[1].cell_count == 3 && !destination.rows[1].cells[1]);
        CHECK(destination.rows[1].cells[2] && !*destination.rows[1].cells[2]);
        before = destination;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_core_list_model_clone(&destination, &destination) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(!memcmp(&destination, &before, sizeof(destination)));
        CHECK(tkui_core_list_model_set_cell(&destination, 0, 0, "Changed") == TKUI_OK);
        CHECK(!strcmp(source.rows[0].cells[0], "Жук 🚀"));
    }
    tkui_core_list_model_dispose(&source);
    CHECK(tkui_core_list_model_clone(NULL, &destination) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_clone(&source, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_model_clone(&source, &destination) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!destination.rows && !destination.columns && !destination.revision);
    tkui_core_list_model_dispose(&destination);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Performs checks without windows, fonts and callbacks.
 * @return Zero on success, one on invariant violation or memory leak.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    behavior();
    invalid_arguments();
    allocation_failures();
    cloning();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
