/** @file test_list_source_state.c @brief Thinned virtual string recovery and callback failure. */
#include <tactik/core/tkui_list_source_state.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; failures increase when broken.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "list source state: %d\n", line);
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/** @brief NULL ids describes the inverse arithmetic model count..1 without a string array. */
typedef struct fixture
{
    const tkui_list_view_item_id *ids;
    int count, calls, fail_call, bad_find, bad_id;
} fixture;

/**
 * @brief Reads ID or simulates callback failure on the given step.
 * @param context Borrowed fixture, not NULL.
 * @param index Index 0..count-1.
 * @param id Required ID output; bad_id mode breaks the contract by zero.
 * @return OK or MEMORY at the selected failure point.
 */
static tkui_status get_id(void *context, int index, tkui_list_view_item_id *id)
{
    fixture *model = (fixture *)context;
    CHECK(index >= 0 && index < model->count);
    if (++model->calls == model->fail_call)
    {
        return TKUI_ERROR_MEMORY;
    }
    *id = model->bad_id ? 0 : (model->ids ? model->ids[index] : (unsigned)(model->count - index));
    return TKUI_OK;
}

/**
 * @brief Finds the ID in a small array or arithmetic model INT_MAX of strings.
 * @param context Borrowed fixture, not NULL.
 * @param id Non-zero ID.
 * @param index Required index output is either -1; bad_find simulates an incorrect index.
 * @return OK or MEMORY at the specified failure point; does not create a large array.
 */
static tkui_status find_id(void *context, tkui_list_view_item_id id, int *index)
{
    fixture *model = (fixture *)context;
    int position;
    CHECK(id != 0);
    if (++model->calls == model->fail_call)
    {
        return TKUI_ERROR_MEMORY;
    }
    *index = -1;
    if (model->bad_find)
    {
        *index = model->bad_find == 1 ? model->count : -2;
    }
    else if (!model->ids)
    {
        *index = id <= (unsigned)model->count ? model->count - (int)id : -1;
    }
    else
    {
        for (position = 0; position < model->count; ++position)
        {
            if (model->ids[position] == id)
            {
                *index = position;
                break;
            }
        }
    }
    return TKUI_OK;
}

/**
 * @brief Checks for current deletion, anchor/top preservation, and neighbor selection policies.
 * @return Returns nothing; all snapshots are placed on the stack.
 */
static void policies(void)
{
    const tkui_list_view_item_id ids[] = { 50, 10, 40, 20 };
    fixture model = { ids, 4, 0, 0, 0, 0 };
    tkui_list_source_index source = { &model, 4, get_id, find_id };
    tkui_list_state previous = { 0 }, result;
    tkui_list_source_selection selected[] = { { 10, 0 }, { 30, 2 }, { 50, 4 } };
    tkui_list_source_selection entries[3];
    int count = -1, changed = -1, policy;
    previous.current = 2;
    previous.anchor = previous.top = 1;
    previous.source_current_id = 30;
    previous.source_anchor_id = previous.source_top_id = 20;
    previous.edit_active = 1;
    for (policy = TKUI_SELECTION_AFTER_REMOVE_DEFAULT; policy <= TKUI_SELECTION_AFTER_REMOVE_NEXT;
         ++policy)
    {
        CHECK(tkui_core_list_source_rebase(&source,
                                           &previous,
                                           selected,
                                           3,
                                           (tkui_selection_after_remove)policy,
                                           entries,
                                           &result,
                                           &count,
                                           &changed) == TKUI_OK);
        CHECK(changed && result.anchor == 3 && result.top == 3 && result.source_top_index == -1);
        CHECK(result.edit_active == 1 && previous.current == 2);
        CHECK(entries[0].id == 50 && entries[0].index == 0);
        CHECK(entries[1].id == 10 && entries[1].index == 1);
        if (policy == TKUI_SELECTION_AFTER_REMOVE_NEXT)
        {
            CHECK(result.current == 2 && result.source_current_id == 40 && count == 3);
            CHECK(entries[2].id == 40 && entries[2].index == 2);
        }
        else
        {
            CHECK(result.current == -1 && !result.source_current_id && count == 2);
        }
    }
    /* NEXT does not add a checkmark if the missing current row was not selected. */
    CHECK(tkui_core_list_source_rebase(&source,
                                       &previous,
                                       NULL,
                                       0,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       NULL,
                                       &result,
                                       &count,
                                       &changed) == TKUI_OK);
    CHECK(result.current == 2 && count == 0);
    source.count = model.count = 0;
    CHECK(tkui_core_list_source_rebase(&source,
                                       &previous,
                                       selected,
                                       3,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       entries,
                                       &result,
                                       &count,
                                       &changed) == TKUI_OK);
    CHECK(!count && changed && result.current == -1 && result.anchor == -1 && !result.top);
}

/**
 * @brief Checks for every callback failure, incorrect displays and output invariance.
 * @return Returns nothing; scratch is intentionally not compared on error.
 */
static void failures_and_identity(void)
{
    const tkui_list_view_item_id ids[] = { 10, 20, 30 };
    fixture model = { ids, 3, 0, 0, 0, 0 };
    tkui_list_source_index source = { &model, 3, get_id, find_id };
    tkui_list_state previous = { 0 }, result, sentinel;
    tkui_list_source_selection selected[] = { { 10, 0 }, { 30, 2 } }, entries[2];
    int count, changed, calls, attempt;
    previous.current = 2;
    previous.anchor = 0;
    previous.top = 1;
    previous.source_current_id = 30;
    previous.source_anchor_id = 10;
    previous.source_top_id = 20;
    CHECK(tkui_core_list_source_rebase(&source,
                                       &previous,
                                       selected,
                                       2,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       entries,
                                       &result,
                                       &count,
                                       &changed) == TKUI_OK);
    CHECK(!changed && count == 2 && result.current == 2 && result.anchor == 0 && result.top == 1);
    calls = model.calls;
    memset(&sentinel, 0x5a, sizeof(sentinel));
    for (attempt = 1; attempt <= calls + 3; ++attempt)
    {
        model.calls = 0;
        model.fail_call = attempt <= calls ? attempt : 0;
        model.bad_find = attempt > calls && attempt <= calls + 2 ? attempt - calls : 0;
        model.bad_id = attempt == calls + 3;
        result = sentinel;
        count = changed = 91;
        CHECK(tkui_core_list_source_rebase(&source,
                                           &previous,
                                           selected,
                                           2,
                                           TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                           entries,
                                           &result,
                                           &count,
                                           &changed) ==
              (attempt <= calls ? TKUI_ERROR_MEMORY : TKUI_ERROR_ARGUMENT));
        CHECK(!memcmp(&result, &sentinel, sizeof(result)) && count == 91 && changed == 91);
        CHECK(selected[0].index == 0 && selected[1].index == 2);
    }
    model.bad_id = model.bad_find = model.fail_call = 0;
    CHECK(tkui_core_list_source_rebase(&source,
                                       &previous,
                                       selected,
                                       2,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       selected,
                                       &result,
                                       &count,
                                       &changed) == TKUI_ERROR_ARGUMENT);
    selected[1].index = 0;
    CHECK(tkui_core_list_source_rebase(&source,
                                       &previous,
                                       selected,
                                       2,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       entries,
                                       &result,
                                       &count,
                                       &changed) == TKUI_ERROR_ARGUMENT);
    selected[1].index = 2;
    selected[1].id = selected[0].id;
    CHECK(tkui_core_list_source_rebase(&source,
                                       &previous,
                                       selected,
                                       2,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       entries,
                                       &result,
                                       &count,
                                       &changed) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&result, &sentinel, sizeof(result)) && count == 91 && changed == 91);
}

/**
 * @brief Checks INT_MAX of virtual strings with three selected IDs without listing the model.
 * @return Returns nothing; allows output state aliases and allocating prohibition.
 */
static void large_source(void)
{
    fixture model = { NULL, INT_MAX, 0, 0, 0, 0 };
    tkui_list_source_index source = { &model, INT_MAX, get_id, find_id };
    tkui_list_state state = { 0 };
    tkui_list_source_selection selected[] = { { 1, 0 }, { 2, 1 }, { INT_MAX, INT_MAX - 1 } };
    tkui_list_source_selection entries[3];
    int count, changed;
    state.current = 0;
    state.anchor = state.top = 1;
    state.source_current_id = 1;
    state.source_anchor_id = state.source_top_id = 2;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_source_rebase(&source,
                                       &state,
                                       selected,
                                       3,
                                       TKUI_SELECTION_AFTER_REMOVE_NEXT,
                                       entries,
                                       &state,
                                       &count,
                                       &changed) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(model.calls == 12 && count == 3 && changed);
    CHECK(state.current == INT_MAX - 1 && state.anchor == INT_MAX - 2 && state.top == INT_MAX - 2);
    CHECK(entries[0].index == 0 && entries[0].id == INT_MAX);
    CHECK(entries[1].index == INT_MAX - 2 && entries[1].id == 2);
    CHECK(entries[2].index == INT_MAX - 1 && entries[2].id == 1);
}

/**
 * @brief Tests thinned merge, removal, and atomicity of failures on a large model.
 * @return Returns nothing; all the arrays are released.
 */
static void ranges(void)
{
    fixture model = { NULL, INT_MAX, 0, 0, 0, 0 };
    tkui_list_source_index source = { &model, INT_MAX, get_id, find_id };
    tkui_list_source_selection selected[] = { { INT_MAX, 0 },
                                              { INT_MAX - 2, 2 },
                                              { 1, INT_MAX - 1 } };
    tkui_list_source_selection *entries = NULL;
    int count, attempt;
    CHECK(tkui_core_list_source_lower_bound(selected, 3, -1) == 0);
    CHECK(tkui_core_list_source_lower_bound(selected, 3, 2) == 1);
    CHECK(tkui_core_list_source_lower_bound(selected, 3, INT_MAX) == 3);
    CHECK(tkui_core_list_source_lower_bound(NULL, 1, 0) == -1);
    CHECK(tkui_core_list_source_range(&source, selected, 3, 1, 3, 1, &entries, &count) == TKUI_OK);
    CHECK(count == 5 && model.calls == 4);
    CHECK(entries[0].index == 0 && entries[1].index == 1 && entries[2].index == 2);
    CHECK(entries[3].index == 3 && entries[4].index == INT_MAX - 1);
    tkui_free(entries);
    /* Each new ID and reverse lookup can fail without losing the previous choice. */
    for (attempt = 1; attempt <= 7; ++attempt)
    {
        model.calls = 0;
        model.fail_call = attempt <= 4 ? attempt : 0;
        model.bad_find = attempt == 5;
        model.bad_id = attempt == 6;
        if (attempt == 7)
        {
            tkui_test_fail_allocations_after(0);
        }
        entries = selected;
        count = 91;
        CHECK(tkui_core_list_source_range(&source, selected, 3, 1, 3, 1, &entries, &count) ==
              (attempt <= 4 || attempt == 7 ? TKUI_ERROR_MEMORY : TKUI_ERROR_ARGUMENT));
        tkui_test_reset_allocations();
        CHECK(entries == NULL && count == 0);
        CHECK(selected[0].id == INT_MAX && selected[1].index == 2 && selected[2].id == 1);
    }
    model.fail_call = model.bad_find = model.bad_id = model.calls = 0;
    CHECK(tkui_core_list_source_range(
              &source, selected, 3, INT_MAX - 2, INT_MAX - 1, 0, &entries, &count) == TKUI_OK);
    CHECK(count == 2 && entries[0].id == 2 && entries[1].id == 1 && model.calls == 4);
    tkui_free(entries);
    model.calls = 0;
    CHECK(tkui_core_list_source_range(&source, selected, 3, -1, -1, 1, &entries, &count) ==
          TKUI_OK);
    CHECK(count == 3 && !model.calls && entries != selected);
    CHECK(!memcmp(entries, selected, sizeof(selected)));
    tkui_free(entries);
    CHECK(tkui_core_list_source_range(&source, selected, 3, -1, -1, 0, &entries, &count) ==
          TKUI_OK);
    CHECK(!entries && !count);
    CHECK(tkui_core_list_source_range(
              &source, selected, 3, INT_MAX - 1, INT_MAX, 0, &entries, &count) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!entries && !count && !model.calls);
    CHECK(tkui_core_list_source_remove(selected, 3, 2, &entries, &count) == TKUI_OK);
    CHECK(count == 2 && entries[0].index == 0 && entries[1].index == INT_MAX - 1);
    tkui_free(entries);
    CHECK(tkui_core_list_source_remove(selected, 3, 1, &entries, &count) == TKUI_OK);
    CHECK(count == 3 && !memcmp(entries, selected, sizeof(selected)));
    tkui_free(entries);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_source_remove(selected, 3, 2, &entries, &count) == TKUI_ERROR_MEMORY);
    CHECK(!entries && !count);
    CHECK(tkui_core_list_source_remove(selected, 1, 0, &entries, &count) == TKUI_OK);
    CHECK(!entries && !count);
    tkui_test_reset_allocations();
    selected[1].index = 0;
    CHECK(tkui_core_list_source_remove(selected, 3, 0, &entries, &count) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_source_range(&source, selected, 3, 0, 1, 1, &entries, &count) ==
          TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Tests selection modes, Ctrl/Shift, anchor and focus retention without allocations.
 * @return Returns nothing; each prepared array is released.
 */
static void choosing(void)
{
    const tkui_list_view_item_id ids[] = { 10, 20, 30, 40, 50, 60 };
    fixture model = { ids, 6, 0, 0, 0, 0 };
    tkui_list_source_index source = { &model, 6, get_id, find_id };
    tkui_list_source_selection selected[] = { { 10, 0 }, { 30, 2 }, { 60, 5 } };
    tkui_list_state state = { 0 };
    tkui_list_source_change result;
    int mode;
    state.current = 2;
    state.anchor = 0;
    state.source_current_id = 30;
    state.source_anchor_id = 10;
    state.top = 1;
    for (mode = TKUI_LIST_VIEW_SINGLE_SELECTION; mode <= TKUI_LIST_VIEW_MULTIPLE_SELECTION; ++mode)
    {
        state.selection_mode = (tkui_list_view_selection_mode)mode;
        CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 4, 0, 0, 0, &result) ==
              TKUI_OK);
        CHECK(result.replace_selection && result.changed && result.state.current == 4);
        CHECK(result.state.anchor == 4 && result.state.source_current_id == 50);
        CHECK(result.state.source_anchor_id == 50 && result.state.top == 1);
        CHECK(result.count == (mode == TKUI_LIST_VIEW_NO_SELECTION ? 0 : 1));
        if (result.count)
        {
            CHECK(result.entries[0].id == 50 && result.entries[0].index == 4);
        }
        tkui_free(result.entries);
    }
    state.selection_mode = TKUI_LIST_VIEW_EXTENDED_SELECTION;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 4, 1, 0, 0, &result) ==
          TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!result.replace_selection && !result.entries && result.count == 3);
    CHECK(result.changed && result.state.current == 4 && result.state.anchor == 0);
    CHECK(result.state.source_anchor_id == 10);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 2, 1, 0, 0, &result) ==
          TKUI_OK);
    CHECK(!result.changed && !result.entries);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 3, 0, 1, 0, &result) ==
          TKUI_OK);
    CHECK(result.count == 4 && result.state.anchor == 0 && result.state.source_anchor_id == 10);
    CHECK(result.entries[0].index == 0 && result.entries[3].index == 3);
    tkui_free(result.entries);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 3, 1, 1, 0, &result) ==
          TKUI_OK);
    CHECK(result.count == 5 && result.entries[4].index == 5);
    tkui_free(result.entries);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 2, 1, 0, 1, &result) ==
          TKUI_OK);
    CHECK(result.count == 2 && result.changed && result.state.current == 2);
    CHECK(result.entries[0].index == 0 && result.entries[1].index == 5);
    tkui_free(result.entries);
    state.anchor = -1;
    state.source_anchor_id = 0;
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 3, 0, 1, 0, &result) ==
          TKUI_OK);
    CHECK(result.count == 2 && result.state.anchor == 2 && result.state.source_anchor_id == 30);
    tkui_free(result.entries);
    state.current = -1;
    state.source_current_id = 0;
    CHECK(tkui_core_list_source_choose(&source, &state, NULL, 0, 3, 0, 1, 0, &result) == TKUI_OK);
    CHECK(result.count == 1 && result.state.anchor == 3);
    tkui_free(result.entries);
    state.current = 2;
    state.anchor = 0;
    state.source_current_id = 30;
    state.source_anchor_id = 10;
    state.selection_mode = TKUI_LIST_VIEW_MULTIPLE_SELECTION;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 4, 1, 1, 0, &result) ==
          TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!result.replace_selection && !result.entries && result.state.anchor == 4);
    CHECK(result.state.source_anchor_id == 50);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, 4, 1, 1, 1, &result) ==
          TKUI_OK);
    CHECK(result.count == 4 && result.entries[2].index == 4 && result.entries[3].index == 5);
    tkui_free(result.entries);
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 3, -1, 1, 1, 1, &result) ==
          TKUI_OK);
    CHECK(result.replace_selection && !result.count && !result.entries);
    CHECK(result.state.current == -1 && result.state.anchor == -1);
    CHECK(!result.state.source_current_id && !result.state.source_anchor_id);
    CHECK(state.current == 2 && state.anchor == 0 && selected[2].id == 60);
}

/**
 * @brief Checks the atomicity of the selection for all callbacks/OOM failures and the large model.
 * @return Returns nothing; the exit sentinel and previous snapshots are preserved in case of errors.
 */
static void choosing_failures(void)
{
    fixture model = { NULL, INT_MAX, 0, 0, 0, 0 };
    tkui_list_source_index source = { &model, INT_MAX, get_id, find_id };
    tkui_list_source_selection selected[] = { { INT_MAX, 0 }, { INT_MAX - 2, 2 } };
    tkui_list_state state = { 0 };
    tkui_list_source_change result, sentinel;
    int calls, attempt;
    state.current = 2;
    state.anchor = 0;
    state.source_current_id = INT_MAX - 2;
    state.source_anchor_id = INT_MAX;
    state.selection_mode = TKUI_LIST_VIEW_EXTENDED_SELECTION;
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 2, 3, 0, 1, 0, &result) ==
          TKUI_OK);
    calls = model.calls;
    tkui_free(result.entries);
    memset(&sentinel, 0x5a, sizeof(sentinel));
    for (attempt = 1; attempt <= calls + 3; ++attempt)
    {
        model.calls = 0;
        model.fail_call = attempt <= calls ? attempt : 0;
        model.bad_find = attempt == calls + 1;
        model.bad_id = attempt == calls + 2;
        result = sentinel;
        if (attempt == calls + 3)
        {
            tkui_test_fail_allocations_after(0);
        }
        CHECK(tkui_core_list_source_choose(&source, &state, selected, 2, 3, 0, 1, 0, &result) ==
              (attempt <= calls || attempt == calls + 3 ? TKUI_ERROR_MEMORY : TKUI_ERROR_ARGUMENT));
        tkui_test_reset_allocations();
        CHECK(!memcmp(&result, &sentinel, sizeof(result)));
        CHECK(state.current == 2 && state.anchor == 0 && selected[0].id == INT_MAX);
    }
    model.fail_call = model.bad_id = model.bad_find = model.calls = 0;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_list_source_choose(
              &source, &state, selected, 2, INT_MAX - 1, 1, 0, 0, &result) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(model.calls == 2 && !result.replace_selection && !result.entries);
    CHECK(result.state.current == INT_MAX - 1 && result.state.source_current_id == 1);
    result = sentinel;
    CHECK(tkui_core_list_source_choose(&source, &state, selected, 2, INT_MAX, 1, 0, 0, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&result, &sentinel, sizeof(result)));
}

/**
 * @brief Performs general virtual health checks without SDL and windows.
 * @return Zero for success, one for breach of any contract.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    policies();
    failures_and_identity();
    large_source();
    ranges();
    choosing();
    choosing_failures();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
