/** @file test_tree_input.c @brief Semantic keys, Ctrl and TreeView solutions without OS. */
#include <tactik/core/tkui_tree_input.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs a contract violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree input: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the expected actions for the current string and parent relationship.
 * @return Returns nothing; the snapshot and the result are checked without highlights and events.
 */
static void command_cases(void)
{
    static const struct
    {
        tkui_tree_key_command command;
        int control;
        tkui_tree_key_result expected;
    } cases[] = {
        { TKUI_TREE_KEY_OTHER, 0, { TKUI_TREE_KEY_ACTION_NONE, 0, -1, -1, 0 } },
        { TKUI_TREE_KEY_EDIT, 0, { TKUI_TREE_KEY_ACTION_EDIT, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_SELECT_ALL, 0, { TKUI_TREE_KEY_ACTION_NONE, 0, -1, -1, 0 } },
        { TKUI_TREE_KEY_SELECT_ALL, 1, { TKUI_TREE_KEY_ACTION_SELECT_ALL, 1, -1, -1, 0 } },
        { TKUI_TREE_KEY_ACTIVATE, 1, { TKUI_TREE_KEY_ACTION_ACTIVATE, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_TOGGLE, 0, { TKUI_TREE_KEY_ACTION_TOGGLE, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_EXPAND_SUBTREE, 0, { TKUI_TREE_KEY_ACTION_EXPAND_SUBTREE, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_EXPAND, 0, { TKUI_TREE_KEY_ACTION_EXPAND, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_COLLAPSE, 0, { TKUI_TREE_KEY_ACTION_COLLAPSE, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_LEFT, 0, { TKUI_TREE_KEY_ACTION_CURRENT, 1, 2, -1, 0 } },
        { TKUI_TREE_KEY_RIGHT, 0, { TKUI_TREE_KEY_ACTION_EXPAND, 1, 8, -1, 0 } },
        { TKUI_TREE_KEY_LEFT, 1, { TKUI_TREE_KEY_ACTION_SCROLL_LEFT, 1, -1, -1, 0 } },
        { TKUI_TREE_KEY_RIGHT, 1, { TKUI_TREE_KEY_ACTION_SCROLL_RIGHT, 1, -1, -1, 0 } },
        { TKUI_TREE_KEY_UP, 0, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 2, 1 } },
        { TKUI_TREE_KEY_DOWN, 0, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 4, 1 } },
        { TKUI_TREE_KEY_HOME, 0, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 0, 1 } },
        { TKUI_TREE_KEY_END, 0, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 9, 1 } },
        { TKUI_TREE_KEY_PAGE_UP, 0, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 0, 1 } },
        { TKUI_TREE_KEY_PAGE_DOWN, 0, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 7, 1 } },
        { TKUI_TREE_KEY_UP, 1, { TKUI_TREE_KEY_ACTION_SCROLL_UP, 1, -1, -1, 0 } },
        { TKUI_TREE_KEY_DOWN, 1, { TKUI_TREE_KEY_ACTION_SCROLL_DOWN, 1, -1, -1, 0 } },
        { TKUI_TREE_KEY_HOME, 1, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 0, 1 } },
        { TKUI_TREE_KEY_END, 1, { TKUI_TREE_KEY_ACTION_ROW, 1, -1, 9, 1 } },
        { TKUI_TREE_KEY_PAGE_UP, 1, { TKUI_TREE_KEY_ACTION_SCROLL_PAGE_UP, 1, -1, -1, 0 } },
        { TKUI_TREE_KEY_PAGE_DOWN, 1, { TKUI_TREE_KEY_ACTION_SCROLL_PAGE_DOWN, 1, -1, -1, 0 } }
    };

    tkui_tree_key_state state = { { 8, 2, 9, 0, 0 }, 10, 3, 4, 0, 1, 1, 0 }, before;
    tkui_tree_key_result result;
    size_t index;
    tkui_test_fail_allocations_after(0);
    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
    {
        state.control = cases[index].control;
        before = state;
        CHECK(tkui_core_tree_key(&state, cases[index].command, &result) == TKUI_OK);
        CHECK(result.action == cases[index].expected.action);
        CHECK(result.handled == cases[index].expected.handled);
        CHECK(result.item == cases[index].expected.item);
        CHECK(result.row == cases[index].expected.row);
        CHECK(result.reset_search == cases[index].expected.reset_search);
        CHECK(!memcmp(&before, &state, sizeof(state)));
    }
    tkui_test_reset_allocations();
}

/**
 * @brief Checks for empty model, no current, F2/markers availability and extreme dimensions.
 * @return Returns nothing; distinguishes a processed empty command from passing to external code.
 */
static void boundary_cases(void)
{
    tkui_tree_key_state state = { { -1, -1, -1, 0, 0 }, 0, -1, 1, 0, 0, 0, 0 };
    tkui_tree_key_result result;
    int command;
    for (command = TKUI_TREE_KEY_UP; command <= TKUI_TREE_KEY_PAGE_DOWN; ++command)
    {
        CHECK(tkui_core_tree_key(&state, (tkui_tree_key_command)command, &result) == TKUI_OK);
        CHECK(result.handled && result.action == TKUI_TREE_KEY_ACTION_NONE && !result.reset_search);
    }
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_ACTIVATE, &result) == TKUI_OK &&
          !result.handled);
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_EDIT, &result) == TKUI_OK && !result.handled);
    state.editable = 1;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_EDIT, &result) == TKUI_OK && result.handled &&
          result.action == TKUI_TREE_KEY_ACTION_NONE);
    state.node.item = 42;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_TOGGLE, &result) == TKUI_OK && result.handled &&
          result.action == TKUI_TREE_KEY_ACTION_NONE);
    state.checkboxes = 1;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_TOGGLE, &result) == TKUI_OK &&
          result.action == TKUI_TREE_KEY_ACTION_TOGGLE && result.item == 42);
    state.control = 1;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_SELECT_ALL, &result) == TKUI_OK &&
          !result.handled);
    state.control = 0;
    state.node.item = -1;
    state.count = INT_MAX;
    state.page = INT_MAX;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_UP, &result) == TKUI_OK &&
          result.row == INT_MAX - 1);
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_DOWN, &result) == TKUI_OK && result.row == 0);
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_END, &result) == TKUI_OK &&
          result.row == INT_MAX - 1);
    state.row = INT_MAX - 2;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_PAGE_DOWN, &result) == TKUI_OK &&
          result.row == INT_MAX - 1);
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_PAGE_UP, &result) == TKUI_OK && result.row == 0);
    state.node.item = INT_MAX;
    state.node.first_child = 0;
    state.node.expanded = 1;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_LEFT, &result) == TKUI_OK &&
          result.action == TKUI_TREE_KEY_ACTION_COLLAPSE && result.item == INT_MAX);
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_RIGHT, &result) == TKUI_OK &&
          result.action == TKUI_TREE_KEY_ACTION_CURRENT && result.item == 0);
}

/**
 * @brief Checks the atomicity of failed snapshots and semantic commands.
 * @return Returns nothing; incorrect input does not publish the partial action.
 */
static void invalid_cases(void)
{
    tkui_tree_key_state state = { { -1, -1, -1, 0, 0 }, 0, -1, 1, 0, 0, 0, 0 };
    tkui_tree_key_result result = { TKUI_TREE_KEY_ACTION_ACTIVATE, 1, 123, 456, 1 },
                         before = result;
    CHECK(tkui_core_tree_key(NULL, TKUI_TREE_KEY_UP, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_UP, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_key(&state, (tkui_tree_key_command)-1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_key(&state, (tkui_tree_key_command)INT_MAX, &result) ==
          TKUI_ERROR_ARGUMENT);
    state.node.item = -2;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_OTHER, &result) == TKUI_ERROR_ARGUMENT);
    state.node.item = -1;
    state.node.parent = -2;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_LEFT, &result) == TKUI_ERROR_ARGUMENT);
    state.node.parent = -1;
    state.node.first_child = -2;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_RIGHT, &result) == TKUI_ERROR_ARGUMENT);
    state.node.first_child = -1;
    state.count = -1;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_UP, &result) == TKUI_ERROR_ARGUMENT);
    state.count = 0;
    state.row = 0;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_DOWN, &result) == TKUI_ERROR_ARGUMENT);
    state.row = -2;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_HOME, &result) == TKUI_ERROR_ARGUMENT);
    state.row = -1;
    state.page = 0;
    CHECK(tkui_core_tree_key(&state, TKUI_TREE_KEY_END, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&result, &before, sizeof(result)));
}

/**
 * @brief Tests all combinations of hit, click, flags, and pointer phases.
 * @return Returns nothing; checks for highlights and mutations in the input snapshot.
 */
static void pointer_cases(void)
{
    static const struct
    {
        int item;
        tkui_tree_hit_part part;
    } hits[] = { { -1, TKUI_TREE_HIT_NONE },         { 0, TKUI_TREE_HIT_ROW },
                 { 0, TKUI_TREE_HIT_EXPANDER },      { 0, TKUI_TREE_HIT_CHECKBOX },
                 { INT_MAX, TKUI_TREE_HIT_ROW },     { INT_MAX, TKUI_TREE_HIT_EXPANDER },
                 { INT_MAX, TKUI_TREE_HIT_CHECKBOX } };

    tkui_tree_pointer_state state, before;
    tkui_tree_pointer_result action;
    size_t hit, pressed;
    int flags, phase;
    tkui_test_fail_allocations_after(0);
    for (hit = 0; hit < sizeof(hits) / sizeof(hits[0]); ++hit)
    {
        for (pressed = 0; pressed < sizeof(hits) / sizeof(hits[0]); ++pressed)
        {
            for (flags = 0; flags < 16; ++flags)
            {
                state.item = hits[hit].item;
                state.part = hits[hit].part;
                state.pressed_item = hits[pressed].item;
                state.pressed_part = hits[pressed].part;
                /* Negative non-zero flags have the same semantics as one. */
                state.enabled = flags & 1 ? -2 : 0;
                state.multiple = flags & 2 ? -3 : 0;
                state.double_click = flags & 4 ? -4 : 0;
                state.has_children = flags & 8 ? -5 : 0;
                before = state;
                for (phase = TKUI_TREE_POINTER_DOWN; phase <= TKUI_TREE_POINTER_UP; ++phase)
                {
                    int down = state.enabled && phase == TKUI_TREE_POINTER_DOWN;
                    int double_row = state.enabled && phase == TKUI_TREE_POINTER_DOUBLE &&
                                     state.double_click && state.part == TKUI_TREE_HIT_ROW;
                    int released = state.enabled && phase == TKUI_TREE_POINTER_UP &&
                                   state.item >= 0 && state.item == state.pressed_item &&
                                   state.part == state.pressed_part;
                    CHECK(tkui_core_tree_pointer(&state, (tkui_tree_pointer_phase)phase, &action) ==
                          TKUI_OK);
                    CHECK(action.capture == (down && state.item >= 0));
                    CHECK(action.current ==
                          (down && (state.item < 0 || state.part == TKUI_TREE_HIT_ROW ||
                                    (state.multiple && state.part == TKUI_TREE_HIT_CHECKBOX))));
                    CHECK(action.toggle_expanded ==
                          ((double_row && state.has_children) ||
                           (released && state.part == TKUI_TREE_HIT_EXPANDER)));
                    CHECK(action.toggle_check ==
                          (released && state.part == TKUI_TREE_HIT_CHECKBOX));
                    CHECK(action.activate ==
                          (double_row ||
                           (released && state.part == TKUI_TREE_HIT_ROW && !state.double_click)));
                    CHECK(!memcmp(&state, &before, sizeof(state)));
                }
            }
        }
    }
    tkui_test_reset_allocations();
}

/**
 * @brief Checks for atomic failures of incorrect hit test and unknown pointer phases.
 * @return Returns nothing; the output is saved on each error.
 */
static void pointer_invalid_cases(void)
{
    tkui_tree_pointer_state state = { -1, -1, TKUI_TREE_HIT_NONE, TKUI_TREE_HIT_NONE, 1, 0, 0, 0 };
    tkui_tree_pointer_result action = { 42, 43, 44, 45, 46 }, before = action;
    int item, part, phase;
    CHECK(tkui_core_tree_pointer(NULL, TKUI_TREE_POINTER_DOWN, &action) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_pointer(&state, TKUI_TREE_POINTER_UP, NULL) == TKUI_ERROR_ARGUMENT);
    for (phase = -1; phase <= TKUI_TREE_POINTER_UP + 1; ++phase)
    {
        for (item = -2; item <= 0; ++item)
        {
            for (part = -1; part <= TKUI_TREE_HIT_CHECKBOX + 1; ++part)
            {
                int valid =
                    phase >= TKUI_TREE_POINTER_DOWN && phase <= TKUI_TREE_POINTER_UP &&
                    ((item == -1 && part == TKUI_TREE_HIT_NONE) ||
                     (item >= 0 && part >= TKUI_TREE_HIT_ROW && part <= TKUI_TREE_HIT_CHECKBOX));
                if (valid)
                {
                    continue;
                }
                state.item = item;
                state.part = (tkui_tree_hit_part)part;
                CHECK(tkui_core_tree_pointer(&state, (tkui_tree_pointer_phase)phase, &action) ==
                      TKUI_ERROR_ARGUMENT);
                CHECK(!memcmp(&action, &before, sizeof(action)));
                state.item = -1;
                state.part = TKUI_TREE_HIT_NONE;
                state.pressed_item = item;
                state.pressed_part = (tkui_tree_hit_part)part;
                CHECK(tkui_core_tree_pointer(&state, (tkui_tree_pointer_phase)phase, &action) ==
                      TKUI_ERROR_ARGUMENT);
                CHECK(!memcmp(&action, &before, sizeof(action)));
                state.pressed_item = -1;
                state.pressed_part = TKUI_TREE_HIT_NONE;
            }
        }
    }
}

/**
 * @brief Runs checks on the tree's general input and monitors for leaks.
 * @return Zero on success, otherwise one; does not require SDK, SDL, fonts, or display.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    command_cases();
    boundary_cases();
    invalid_cases();
    pointer_cases();
    pointer_invalid_cases();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
