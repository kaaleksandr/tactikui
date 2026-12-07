/** @file test_list_sort_core.c @brief Unicode sorting, selection, callback guards and atomicity. */
#include <tactik/core/tkui_list_sort.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
static int failures;

/** @brief Testing the master model; mode sets an error or callback interference. */
typedef struct fixture
{
    tkui_widget_state widget;
    tkui_list_model model;
    int values[7];
    int calls, mode;
} fixture;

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
        fprintf(stderr, "list sort core: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Creates strings with equal Unicode keys and independently borrowed data.
 * @param data Mandatory exit without living resources.
 * @return Returns nothing; release of the model performs the test.
 */
static void setup(fixture *data)
{
    const char *texts[] = { "Ж", "a", "A", "ж", "K", "k", "😀" };
    int index;
    memset(data, 0, sizeof(*data));
    tkui_widget_state_init(&data->widget, NULL, NULL, TKUI_LIST_VIEW, 1);
    for (index = 0; index < 7; ++index)
    {
        data->values[index] = index;
        CHECK(tkui_core_list_model_insert(
                  &data->model, index, texts[index], &data->values[index]) == TKUI_OK);
    }
    data->widget.list.current = 0;
    data->widget.list.anchor = 3;
    data->widget.list.selection_mode = TKUI_LIST_VIEW_EXTENDED_SELECTION;
    data->model.rows[0].selected = data->model.rows[3].selected = 1;
}

/**
 * @brief Compares data in reverse order, checking the invariance of the source model.
 * @param model Borrowing source model, not NULL.
 * @param left The first checked index.
 * @param right The second checked index.
 * @param column A logical column, in this test zero.
 * @param context A live fixture, not NULL.
 * @param result The mandatory output of the comparison.
 * @return OK, VALIDATION in failure mode; other modes check the security of the transaction.
 */
static tkui_status compare(
    const tkui_list_model *model, int left, int right, int column, void *context, int *result)
{
    fixture *data = (fixture *)context;
    int index;
    CHECK(column == 0 && data->widget.list.sorting);
    for (index = 0; index < model->count; ++index)
    {
        CHECK(model->rows[index].data == &data->values[index]);
    }
    ++data->calls;
    if (data->mode == 1 && data->calls == 2)
    {
        return TKUI_ERROR_VALIDATION;
    }
    if (data->mode == 2)
    {
        int changed = 9;
        CHECK(tkui_core_list_sort(&data->widget.list,
                                  &data->model,
                                  0,
                                  TKUI_LIST_VIEW_SORT_ASCENDING,
                                  NULL,
                                  NULL,
                                  &changed) == TKUI_ERROR_ARGUMENT);
        CHECK(!changed);
    }
    if (data->mode == 3)
    {
        CHECK(tkui_core_list_model_set_cell(&data->model, 0, 0, "callback") == TKUI_OK);
    }
    if (data->mode == 4)
    {
        data->widget.list.current = 2;
    }
    *result = *(int *)model->rows[right].data - *(int *)model->rows[left].data;
    return TKUI_OK;
}

/**
 * @brief Checks Unicode stability, string addresses, and current/anchor/selected ports.
 * @return Returns nothing; re-sorting does not return a false CHANGE.
 */
static void unicode_order(void)
{
    fixture data;
    const int ascending[] = { 1, 2, 4, 5, 0, 3, 6 };
    const int descending[] = { 6, 0, 3, 4, 5, 1, 2 };
    tkui_core_list_row *rows;
    int index, changed;
    setup(&data);
    rows = data.model.rows;
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              0,
                              TKUI_LIST_VIEW_SORT_ASCENDING,
                              NULL,
                              NULL,
                              &changed) == TKUI_OK &&
          changed);
    CHECK(data.model.rows == rows && data.widget.list.current == 4 && data.widget.list.anchor == 5);
    CHECK(data.model.rows[4].selected && data.model.rows[5].selected);
    for (index = 0; index < 7; ++index)
    {
        CHECK(data.model.rows[index].data == &data.values[ascending[index]]);
    }
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              0,
                              TKUI_LIST_VIEW_SORT_ASCENDING,
                              NULL,
                              NULL,
                              &changed) == TKUI_OK &&
          !changed);
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              0,
                              TKUI_LIST_VIEW_SORT_DESCENDING,
                              NULL,
                              NULL,
                              &changed) == TKUI_OK &&
          changed);
    for (index = 0; index < 7; ++index)
    {
        CHECK(data.model.rows[index].data == &data.values[descending[index]]);
    }
    CHECK(data.widget.list.current == 1 && data.widget.list.anchor == 2);
    CHECK(data.widget.list.sort_column == 0 &&
          data.widget.list.sort_order == TKUI_LIST_VIEW_SORT_DESCENDING);
    tkui_core_list_model_dispose(&data.model);
}

/**
 * @brief Checks memory refusal before callbacks and undoes without publishing partial repositions.
 * @return Returns nothing; custom callback changes are saved on discovery.
 */
static void failures_and_callbacks(void)
{
    int mode;
    for (mode = 0; mode <= 4; ++mode)
    {
        fixture data;
        tkui_list_state before;
        uint64_t revision;
        size_t owned;
        int index, changed;
        tkui_status status;
        setup(&data);
        before = data.widget.list;
        revision = data.model.revision;
        owned = tkui_test_live_allocations();
        data.mode = mode;
        if (!mode)
        {
            tkui_test_fail_allocations_after(0);
        }
        status = tkui_core_list_sort(&data.widget.list,
                                     &data.model,
                                     0,
                                     TKUI_LIST_VIEW_SORT_ASCENDING,
                                     compare,
                                     &data,
                                     &changed);
        tkui_test_reset_allocations();
        CHECK(!data.widget.list.sorting);
        if (mode == 2)
        {
            CHECK(status == TKUI_OK && changed && data.widget.list.current == 6 &&
                  data.widget.list.anchor == 3);
            for (index = 0; index < 7; ++index)
            {
                CHECK(data.model.rows[index].data == &data.values[6 - index]);
            }
        }
        else
        {
            CHECK(status == (mode ? TKUI_ERROR_VALIDATION : TKUI_ERROR_MEMORY) && !changed);
            CHECK(data.calls == (mode == 1 ? 2 : (mode ? 1 : 0)));
            for (index = 0; index < 7; ++index)
            {
                CHECK(data.model.rows[index].data == &data.values[index]);
            }
            if (mode < 3)
            {
                CHECK(data.model.revision == revision &&
                      !memcmp(&before, &data.widget.list, sizeof(before)));
            }
            if (mode == 3)
            {
                CHECK(!strcmp(tkui_core_list_model_cell(&data.model, 0, 0), "callback"));
            }
            if (mode == 4)
            {
                CHECK(data.widget.list.current == 2);
            }
        }
        CHECK(tkui_test_live_allocations() == owned);
        tkui_core_list_model_dispose(&data.model);
    }
}

/**
 * @brief Checks for empty/sparse cells, boundary arguments and no callback for a single row.
 * @return Returns nothing; errors do not change the revision or the sorting state.
 */
static void boundaries(void)
{
    fixture data;
    int changed;
    memset(&data, 0, sizeof(data));
    tkui_widget_state_init(&data.widget, NULL, NULL, TKUI_LIST_VIEW, 1);
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              0,
                              TKUI_LIST_VIEW_SORT_ASCENDING,
                              compare,
                              &data,
                              &changed) == TKUI_OK &&
          !changed && !data.calls);
    CHECK(tkui_core_list_model_insert(&data.model, 0, "one", NULL) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              0,
                              TKUI_LIST_VIEW_SORT_ASCENDING,
                              compare,
                              &data,
                              &changed) == TKUI_OK &&
          !data.calls);
    tkui_test_reset_allocations();
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              1,
                              TKUI_LIST_VIEW_SORT_ASCENDING,
                              NULL,
                              NULL,
                              &changed) == TKUI_ERROR_ARGUMENT &&
          !changed);
    CHECK(tkui_core_list_sort(
              NULL, &data.model, 0, TKUI_LIST_VIEW_SORT_ASCENDING, NULL, NULL, &changed) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_model_add_column(&data.model, "name", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&data.model, "value", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&data.model, 1, "two", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_set_cell(&data.model, 0, 1, "value") == TKUI_OK);
    data.widget.list.current = data.widget.list.anchor = 0;
    CHECK(tkui_core_list_sort(&data.widget.list,
                              &data.model,
                              1,
                              TKUI_LIST_VIEW_SORT_ASCENDING,
                              NULL,
                              NULL,
                              &changed) == TKUI_OK &&
          changed);
    CHECK(!strcmp(tkui_core_list_model_cell(&data.model, 0, 0), "two"));
    CHECK(data.widget.list.current == 1);
    tkui_core_list_model_dispose(&data.model);
}

/**
 * @brief Performs transactional audits and ownership controls.
 * @return Zero if successful, otherwise one.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    unicode_order();
    failures_and_callbacks();
    boundaries();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
