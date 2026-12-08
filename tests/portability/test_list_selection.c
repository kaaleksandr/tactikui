/** @file test_list_selection.c @brief Modes, modifiers, current/anchor and revision selections. */
#include <tactik/core/tkui_list_selection.h>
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
        fprintf(stderr, "list selection: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Collects the small test model marks to test the whole set.
 * @param model Live model no more than six lines, not NULL.
 * @return Bit mask of selected strings without changing the model.
 */
static unsigned mask(const tkui_list_model *model)
{
    unsigned result = 0;
    int index;
    for (index = 0; index < model->count; ++index)
    {
        if (model->rows[index].selected)
        {
            result |= 1u << index;
        }
    }
    return result;
}

/**
 * @brief Checks all modes, ranges, program selection and no allocations.
 * @return Returns nothing; errors are compared to the expected current index and mask.
 */
static void modes(void)
{
    tkui_widget_state state;
    tkui_list_model model = { 0 };
    tkui_list_selection selection;
    uint64_t revision;
    int index;
    tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_VIEW, 1);
    for (index = 0; index < 6; ++index)
    {
        CHECK(tkui_core_list_model_insert(&model, index, "row", NULL) == TKUI_OK);
    }
    selection = tkui_core_list_selection_model(&state.list, &model);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_choose(&selection, 1, 1, 1, 1) == 1);
    CHECK(mask(&model) == 2 && state.list.current == 1 && state.list.anchor == 1);
    revision = model.revision;
    CHECK(tkui_core_list_choose(&selection, 1, 0, 0, 1) == 0 && model.revision == revision);
    CHECK(tkui_core_list_choose(&selection, 4, 0, 0, 0) == 1 && mask(&model) == 16);
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_EXTENDED_SELECTION) == 0);
    CHECK(tkui_core_list_select_only(&selection, 1) == 1);
    CHECK(tkui_core_list_choose(&selection, 4, 0, 1, 0) == 1);
    CHECK(mask(&model) == 30 && state.list.current == 4 && state.list.anchor == 1);
    CHECK(tkui_core_list_choose(&selection, 0, 1, 1, 0) == 1 && mask(&model) == 31);
    CHECK(tkui_core_list_choose(&selection, 5, 1, 0, 0) == 1);
    CHECK(mask(&model) == 31 && state.list.anchor == 1 && state.list.current == 5);
    CHECK(tkui_core_list_choose(&selection, 5, 1, 0, 1) == 1);
    CHECK(mask(&model) == 63 && state.list.anchor == 5);
    CHECK(tkui_core_list_choose(&selection, 3, 0, 1, 0) == 1 && mask(&model) == 56);
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_MULTIPLE_SELECTION) == 0);
    CHECK(tkui_core_list_choose(&selection, 2, 0, 0, 1) == 1 && mask(&model) == 60);
    CHECK(tkui_core_list_choose(&selection, 0, 0, 1, 0) == 1);
    CHECK(mask(&model) == 60 && state.list.current == 0 && state.list.anchor == 0);
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_SINGLE_SELECTION) == 1);
    CHECK(mask(&model) == 4 && state.list.current == 2 && state.list.anchor == 2);
    CHECK(tkui_core_list_set_selected(&selection, 2, 0) == 1 && !mask(&model));
    CHECK(state.list.current == -1 && state.list.anchor == -1);
    CHECK(tkui_core_list_set_selected(&selection, 3, 7) == 1 && mask(&model) == 8);
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_NO_SELECTION) == 1);
    CHECK(!mask(&model) && state.list.current == 3);
    CHECK(tkui_core_list_choose(&selection, 5, 1, 1, 1) == 1);
    CHECK(!mask(&model) && state.list.current == 5 && state.list.anchor == 5);
    CHECK(tkui_core_list_set_selected(&selection, 5, 1) == -1);
    CHECK(tkui_core_list_set_selected(&selection, 5, 0) == 0 && state.list.current == 5);
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_SINGLE_SELECTION) == 1);
    CHECK(state.list.current == -1 && !mask(&model));
    CHECK(tkui_core_list_select_only(&selection, 4) == 1);
    model.revision = UINT64_MAX;
    CHECK(tkui_core_list_select_only(&selection, -1) == 1 && model.revision == 1);
    CHECK(tkui_core_list_select_only(&selection, -1) == 0);
    /* Shift without anchor starts the range from the current line or from the destination itself. */
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_EXTENDED_SELECTION) == 0);
    CHECK(tkui_core_list_choose(&selection, 3, 0, 1, 0) == 1 && mask(&model) == 8);
    CHECK(state.list.anchor == 3);
    CHECK(tkui_core_list_set_selected(&selection, 1, 1) == 1 && mask(&model) == 10);
    CHECK(tkui_core_list_set_selected(&selection, 1, 0) == 1 && mask(&model) == 8);
    CHECK(state.list.current == 1);
    /* Switching to SINGLE prefers the current selected one, even if there is a previous one. */
    CHECK(tkui_core_list_set_selected(&selection, 0, 1) == 1);
    CHECK(tkui_core_list_set_selected(&selection, 3, 1) == 1);
    CHECK(tkui_core_list_selection_mode(&selection, TKUI_LIST_VIEW_SINGLE_SELECTION) == 1);
    CHECK(state.list.current == 3 && mask(&model) == 8);
    tkui_test_reset_allocations();
    tkui_core_list_model_dispose(&model);
}

/** @brief Eight selection marks and the number of row lookups made by the selection adapter. */
typedef struct counted_marks
{
    int rows[8];
    int lookups;
} counted_marks;

/**
 * @brief Counts a row lookup during a range operation.
 * @param context Borrowed non-null counted_marks fixture.
 * @param index Zero-based row index in the fixture.
 * @return Borrowed address of the mark for this row.
 */
static int *counted_mark(void *context, int index)
{
    counted_marks *marks = (counted_marks *)context;
    ++marks->lookups;
    return &marks->rows[index];
}

/**
 * @brief Checks that adding a range visits only that range and preserves other selected rows.
 * @return No return value. Records failures for incorrect marks, revision or lookup count.
 */
static void additive_range(void)
{
    tkui_widget_state state;
    counted_marks marks = { { 1, 0, 0, 0, 0, 0, 0, 1 }, 0 };
    uint64_t revision = 0;
    tkui_list_selection selection = { &state.list, 8, counted_mark, &marks, &revision };

    tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_BOX, 1);
    state.list.selection_mode = TKUI_LIST_VIEW_EXTENDED_SELECTION;
    state.list.anchor = state.list.current = 5;

    CHECK(tkui_core_list_choose(&selection, 3, 1, 1, 0) == 1);
    CHECK(marks.lookups == 3 && marks.rows[3] && marks.rows[4] && marks.rows[5]);
    CHECK(marks.rows[0] && marks.rows[7] && !marks.rows[2] && !marks.rows[6]);
    CHECK(state.list.current == 3 && state.list.anchor == 5 && revision == 1);
    CHECK(tkui_core_list_choose(&selection, 3, 1, 1, 0) == 0 && revision == 1);
}

/**
 * @brief Checks for empty model, invalid arguments, and optional revision.
 * @return Does not return anything; failures do not change the model or state.
 */
static void arguments(void)
{
    tkui_list_model model = { 0 };
    tkui_widget_state state;
    tkui_list_selection selection;
    tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_BOX, 1);
    selection = tkui_core_list_selection_model(&state.list, &model);
    CHECK(tkui_core_list_select_only(&selection, -1) == 0);
    CHECK(tkui_core_list_choose(&selection, 0, 0, 0, 0) == -1);
    CHECK(tkui_core_list_select_only(&selection, -2) == -1);
    CHECK(tkui_core_list_selection_mode(&selection, (tkui_list_view_selection_mode)99) == -1);
    CHECK(tkui_core_list_set_selected(&selection, 0, 0) == -1);
    CHECK(!model.revision && state.list.current == -1);
    CHECK(tkui_core_list_select_only(NULL, 0) == -1);
    CHECK(tkui_core_list_model_insert(&model, 0, "row", NULL) == TKUI_OK);
    selection = tkui_core_list_selection_model(&state.list, &model);
    selection.revision = NULL;
    CHECK(tkui_core_list_select_only(&selection, 0) == 1 && mask(&model) == 1);
    CHECK(model.revision == 1);
    selection.selected = NULL;
    CHECK(tkui_core_list_choose(&selection, 0, 0, 0, 1) == -1);
    selection = tkui_core_list_selection_model(NULL, &model);
    CHECK(tkui_core_list_select_only(&selection, -1) == -1);
    tkui_core_list_model_dispose(&model);
}

/**
 * @brief Checks for deletion before, on, and after current for all modes and policies.
 * @return Returns nothing; the neighbor is selected only on NEXT, the check mark is inherited separately.
 */
static void removals(void)
{
    int mode, policy, removed, marked;
    for (mode = TKUI_LIST_VIEW_SINGLE_SELECTION; mode <= TKUI_LIST_VIEW_MULTIPLE_SELECTION; ++mode)
    {
        for (policy = TKUI_SELECTION_AFTER_REMOVE_DEFAULT;
             policy <= TKUI_SELECTION_AFTER_REMOVE_NEXT;
             ++policy)
        {
            for (removed = 0; removed < 3; ++removed)
            {
                for (marked = 0; marked <= (mode != TKUI_LIST_VIEW_NO_SELECTION); ++marked)
                {
                    tkui_widget_state state;
                    tkui_list_model model = { 0 };
                    int index, changed, expected;
                    tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_VIEW, 1);
                    for (index = 0; index < 3; ++index)
                    {
                        CHECK(tkui_core_list_model_insert(&model, index, "row", NULL) == TKUI_OK);
                    }
                    state.list.selection_mode = (tkui_list_view_selection_mode)mode;
                    state.list.current = state.list.anchor = 1;
                    state.list.top = 2;
                    model.rows[1].selected = marked;
                    tkui_test_fail_allocations_after(0);
                    CHECK(tkui_core_list_remove(&state.list,
                                                &model,
                                                removed,
                                                (tkui_selection_after_remove)policy,
                                                &changed) == TKUI_OK);
                    tkui_test_reset_allocations();
                    expected = removed == 0 ? 0 : 1;
                    if (removed == 1 && policy != TKUI_SELECTION_AFTER_REMOVE_NEXT)
                    {
                        expected = -1;
                    }
                    CHECK(state.list.current == expected && state.list.anchor == expected);
                    CHECK(changed == (removed <= 1) && model.count == 2);
                    CHECK(state.list.top == (removed < 2 ? 1 : 2));
                    CHECK(mask(&model) == (marked && expected >= 0 ? 1u << expected : 0));
                    tkui_core_list_model_dispose(&model);
                }
            }
        }
    }
    {
        tkui_widget_state state;
        tkui_list_model model = { 0 };
        int changed;
        tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_VIEW, 1);
        CHECK(tkui_core_list_insert(&state.list, &model, 99, "last", NULL, &changed) == TKUI_OK);
        CHECK(!changed && !state.list.top);
        state.list.current = state.list.anchor = 0;
        model.rows[0].selected = 1;
        CHECK(tkui_core_list_remove(
                  &state.list, &model, 0, TKUI_SELECTION_AFTER_REMOVE_NEXT, &changed) == TKUI_OK);
        CHECK(changed && !model.count && state.list.current == -1 && state.list.anchor == -1);
        tkui_core_list_model_dispose(&model);
    }
}

/**
 * @brief Checks the atomicity of insertion when the array, alias and offset of the selected string grow.
 * @return Does not return anything; with OOM it preserves all state, model and revision.
 */
static void insertions(void)
{
    int allocation, succeeded = 0;
    for (allocation = 0; allocation < 8 && !succeeded; ++allocation)
    {
        tkui_widget_state state;
        tkui_list_state before;
        tkui_list_model model = { 0 };
        tkui_core_list_row *rows;
        const char *text;
        uint64_t revision;
        size_t owned;
        int index, changed;
        tkui_status status;
        tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_VIEW, 1);
        for (index = 0; index < 8; ++index)
        {
            CHECK(tkui_core_list_insert(&state.list, &model, index, "row", NULL, &changed) ==
                  TKUI_OK);
        }
        state.list.current = state.list.anchor = state.list.top = 4;
        state.list.sort_column = 0;
        state.list.sort_order = TKUI_LIST_VIEW_SORT_ASCENDING;
        model.rows[4].selected = 1;
        before = state.list;
        rows = model.rows;
        text = rows[4].cells[0];
        revision = model.revision;
        owned = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(allocation);
        status = tkui_core_list_insert(&state.list, &model, -9, text, NULL, &changed);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(changed && model.count == 9 && model.rows[5].selected);
            CHECK(state.list.current == 5 && state.list.anchor == 5 && state.list.top == 5);
            CHECK(state.list.sort_column == -1 &&
                  state.list.sort_order == TKUI_LIST_VIEW_SORT_NONE);
            CHECK(model.revision == revision + 1 && !strcmp(model.rows[0].cells[0], text));
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && !changed && model.rows == rows);
            CHECK(model.count == 8 && model.revision == revision &&
                  tkui_test_live_allocations() == owned);
            CHECK(!memcmp(&before, &state.list, sizeof(before)));
        }
        before = state.list;
        revision = model.revision;
        CHECK(tkui_core_list_remove(
                  &state.list, &model, 0, (tkui_selection_after_remove)99, &changed) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(!changed && model.revision == revision &&
              !memcmp(&before, &state.list, sizeof(before)));
        tkui_core_list_model_dispose(&model);
    }
    CHECK(succeeded);
}

/**
 * @brief Runs the list selection, range access and resource ownership checks.
 * @return Zero if successful, otherwise one.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    modes();
    additive_range();
    arguments();
    removals();
    insertions();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
