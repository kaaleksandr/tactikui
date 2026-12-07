/** @file test_combo_edit.c @brief ComboBox and UTF-8 editor consistency, including each memory failure. */
#include <tactik/core/tkui_combo_edit.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <math.h>
#include <limits.h>
#include <float.h>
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
        fprintf(stderr, "combo edit: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the condition once. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks first selection, shifts, substitution of selected, free text, and UTF-16 accuracy.
 * @return Returns nothing; releases all models.
 */
static void behavior(void)
{
    tkui_widget_state widget;
    tkui_combo_model items = { 0 };
    tkui_edit_model *editor = NULL;
    tkui_edit_write *write = NULL;
    tkui_combo_state *state = &widget.combo;
    size_t live = tkui_test_live_allocations();
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_COMBO_BOX, 0);
    CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
    if (!editor)
    {
        return;
    }
    CHECK(tkui_core_combo_edit_insert(state, &items, editor, 9, "Alpha", &widget) == TKUI_OK);
    CHECK(state->index == 0 && !strcmp(tkui_edit_model_text(editor), "Alpha"));
    CHECK(tkui_core_combo_edit_insert(state, &items, editor, -1, "Beta", NULL) == TKUI_OK);
    CHECK(state->index == 1 && !strcmp(tkui_edit_model_text(editor), "Alpha"));
    CHECK(tkui_core_combo_edit_set_text(state, &items, editor, 1, items.items[1].text + 1) ==
          TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(editor), "lpha") && items.items[1].data == &widget);
    CHECK(tkui_core_combo_edit_remove(state, &items, editor, 0) == TKUI_OK && state->index == 0);
    CHECK(tkui_core_combo_edit_insert(state, &items, editor, 1, "Gamma", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_edit_remove(state, &items, editor, 0) == TKUI_OK);
    CHECK(state->index == 0 && !strcmp(tkui_edit_model_text(editor), "Gamma"));
    CHECK(tkui_core_combo_edit_remove(state, &items, editor, 0) == TKUI_OK);
    CHECK(state->index == -1 && !*tkui_edit_model_text(editor));
    CHECK(tkui_core_combo_edit_insert(state, &items, editor, 0, "one", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_edit_select(state, &items, editor, -1) == TKUI_OK);
    CHECK(tkui_edit_model_set(editor, "free") == TKUI_OK);
    state->edit_dirty = 1;
    CHECK(tkui_core_combo_edit_insert(state, &items, editor, 1, "two", NULL) == TKUI_OK);
    CHECK(state->index == -1 && state->edit_dirty && !strcmp(tkui_edit_model_text(editor), "free"));
    CHECK(tkui_core_combo_edit_remove(state, &items, editor, 1) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(editor), "free"));
    tkui_edit_model_read_only(editor, 1);
    CHECK(tkui_core_combo_edit_select(state, &items, editor, 0) == TKUI_OK);
    CHECK(!state->edit_dirty && !strcmp(tkui_edit_model_text(editor), "one"));
    CHECK(tkui_core_combo_edit_insert(state, &items, editor, 1, "\xf0\x9f\x9a\x80", NULL) ==
          TKUI_OK);
    CHECK(tkui_edit_model_set_maximum_utf16(editor, 1) == TKUI_OK);
    CHECK(tkui_core_combo_edit_select(state, &items, editor, 1) == TKUI_ERROR_FORMAT);
    CHECK(state->index == 0 && !strcmp(tkui_edit_model_text(editor), "o"));
    CHECK(tkui_edit_model_set_maximum_utf16(editor, 2) == TKUI_OK);
    CHECK(tkui_core_combo_edit_select(state, &items, editor, 1) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(editor), "\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_prepare_set(editor, "ab", &write) == TKUI_OK);
    tkui_edit_model_discard_set(write);
    CHECK(!strcmp(tkui_edit_model_text(editor), "\xf0\x9f\x9a\x80"));
    CHECK(tkui_edit_model_prepare_set(editor, "a\nb", &write) == TKUI_ERROR_ARGUMENT && !write);
    CHECK(tkui_core_combo_edit_select(state, &items, editor, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_edit_remove(state, &items, editor, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_edit_set_text(state, &items, editor, 2, "x") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_combo_edit_insert(NULL, &items, editor, 0, "x", NULL) == TKUI_ERROR_ARGUMENT);
    tkui_edit_model_commit_set(NULL);
    tkui_edit_model_discard_set(NULL);
    tkui_core_combo_model_dispose(&items);
    tkui_edit_model_destroy(editor);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Retrieves transaction failures and compares text, selection, history, and all pointers.
 * @param operation 0=select, 1=insert with height, 2=remove, 3=set_item_text.
 * @return Nothing returned; no leakage after each pass.
 */
static void failures_at(int operation)
{
    size_t baseline = tkui_test_live_allocations();
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 16 && !succeeded; ++attempt)
    {
        tkui_widget_state widget;
        tkui_combo_state previous;
        tkui_combo_model items = { 0 }, before;
        tkui_edit_model *editor = NULL;
        char *first;
        tkui_status status;
        uint64_t revision;
        size_t anchor, caret, owned;
        int index;
        tkui_widget_state_init(&widget, NULL, NULL, TKUI_COMBO_BOX, 0);
        CHECK(tkui_edit_model_create(64, &editor) == TKUI_OK);
        if (!editor)
        {
            return;
        }
        for (index = 0; index < 8; ++index)
        {
            CHECK(tkui_core_combo_edit_insert(
                      &widget.combo, &items, editor, index, index ? "other" : "original", NULL) ==
                  TKUI_OK);
        }
        CHECK(tkui_edit_model_set(editor, "base") == TKUI_OK);
        CHECK(tkui_edit_model_insert(editor, "X") == TKUI_OK);
        CHECK(tkui_edit_model_select(editor, 1, 3) == TKUI_OK);
        widget.combo.edit_dirty = 1;
        previous = widget.combo;
        before = items;
        first = items.items[0].text;
        revision = tkui_edit_model_revision(editor);
        owned = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(attempt);
        if (operation == 0)
        {
            status = tkui_core_combo_edit_select(&widget.combo, &items, editor, 1);
        }
        else if (operation == 1)
        {
            status = tkui_core_combo_edit_insert(&widget.combo, &items, editor, 0, first, &widget);
        }
        else if (operation == 2)
        {
            status = tkui_core_combo_edit_remove(&widget.combo, &items, editor, 0);
        }
        else
        {
            status = tkui_core_combo_edit_set_text(
                &widget.combo, &items, editor, 0, tkui_edit_model_text(editor));
        }
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(!widget.combo.edit_dirty &&
                  widget.combo.edit_revision == previous.edit_revision + 1);
            CHECK(!strcmp(tkui_edit_model_text(editor), items.items[widget.combo.index].text));
            CHECK(!tkui_edit_model_can_history(editor, 0));
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == owned);
            CHECK(!memcmp(&previous, &widget.combo, sizeof(previous)));
            CHECK(items.items == before.items && items.count == before.count &&
                  items.capacity == before.capacity && items.revision == before.revision);
            CHECK(items.items[0].text == first && !strcmp(first, "original"));
            CHECK(tkui_edit_model_revision(editor) == revision &&
                  !strcmp(tkui_edit_model_text(editor), "baseX"));
            CHECK(tkui_edit_model_selection(editor, &anchor, &caret) == TKUI_OK && anchor == 1 &&
                  caret == 3);
            CHECK(tkui_edit_model_can_history(editor, 0));
            CHECK(tkui_edit_model_undo(editor) == TKUI_OK &&
                  !strcmp(tkui_edit_model_text(editor), "base"));
        }
        tkui_core_combo_model_dispose(&items);
        tkui_edit_model_destroy(editor);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
}

/**
 * @brief Checks fractional wheel, boundaries, no choice, and false delta without allocations.
 * @return Returns nothing; the model does not publish the calculated index itself.
 */
static void wheel(void)
{
    tkui_combo_state state = { 0 };
    state.index = 2;
    CHECK(tkui_core_combo_wheel(&state, 5, 0.5) == 2 && state.wheel == 0.5);
    CHECK(tkui_core_combo_wheel(&state, 5, -0.25) == 2 && state.wheel == 0.25);
    CHECK(tkui_core_combo_wheel(&state, 5, 0.75) == 1 && state.index == 2);
    CHECK(state.wheel == 0);
    CHECK(tkui_core_combo_wheel(&state, 5, -2) == 4);
    CHECK(tkui_core_combo_wheel(&state, 5, DBL_MAX) == 0);
    CHECK(tkui_core_combo_wheel(&state, 5, -DBL_MAX) == 4);
    CHECK(tkui_core_combo_wheel(&state, 5, NAN) == 2 && state.wheel == 0);
    CHECK(tkui_core_combo_wheel(&state, 5, INFINITY) == 2 && state.wheel == 0);
    state.index = INT_MAX - 2;
    CHECK(tkui_core_combo_wheel(&state, INT_MAX, -1024) == INT_MAX - 1);
    state.index = -1;
    CHECK(tkui_core_combo_wheel(&state, 5, -1) == 0);
    CHECK(tkui_core_combo_wheel(&state, 5, 0.5) == -1);
    CHECK(tkui_core_combo_wheel(&state, 0, 1) == -1 && state.wheel == 0);
    CHECK(tkui_core_combo_wheel(NULL, 1, 1) == -1);
}

/**
 * @brief Runs tests without SDK, fonts, and display.
 * @return Zero on success, one on failure of the invariant.
 */
int main(void)
{
    int operation;
    behavior();
    wheel();
    for (operation = 0; operation < 4; ++operation)
    {
        failures_at(operation);
    }
    return failures ? 1 : 0;
}
