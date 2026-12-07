/** @file tkui_choice.c @brief Bookmarks and group navigation through the overall tree state. */
#include "tkui_choice.h"

/**
 * @brief Checks for mandatory model failure adapters.
 * @param choice Borrowed adapter or NULL.
 * @return 1 if tree/read/state is present; otherwise 0.
 */
static int choice_valid(const tkui_core_choice *choice)
{
    return choice && choice->tree && choice->tree->read && choice->state;
}

/**
 * @brief Determines the scope of the logical links radio group.
 * @param choice Verified borrowed adapter; not NULL.
 * @param origin The borrowed node is either NULL.
 * @return Parent of group 0, root of explicit group or NULL for incorrect type.
 */
static void *choice_scope(const tkui_core_choice *choice, void *origin)
{
    tkui_widget_state *state;
    tkui_core_tree_state snapshot;
    if (!origin)
    {
        return NULL;
    }
    state = choice->state(origin, choice->context);
    if (state->kind != TKUI_RADIO_BUTTON || state->radio_group_id < 0)
    {
        return NULL;
    }
    if (state->radio_group_id)
    {
        return tkui_core_tree_root(choice->tree, origin);
    }
    choice->tree->read(origin, &snapshot, choice->tree->context);
    return snapshot.links.parent;
}

/**
 * @brief Moves to the next member of the scope without recursion.
 * @param choice Verified borrowed adapter; not NULL.
 * @param node Borrowing current host; not NULL.
 * @param scope Borrowed scope root; not NULL.
 * @param explicit_group A non-zero value includes nested layout nodes.
 * @return The next node of the range is either NULL at the end.
 */
static void *choice_next(const tkui_core_choice *choice,
                         void *node,
                         void *scope,
                         int explicit_group)
{
    tkui_core_tree_state snapshot;
    if (explicit_group)
    {
        return tkui_core_tree_next(choice->tree, node, scope);
    }
    choice->tree->read(node, &snapshot, choice->tree->context);
    return snapshot.links.next;
}

/**
 * @brief Checks the availability of the participant for arrows or Tab.
 * @param choice Verified borrowed adapter; not NULL.
 * @param candidate Borrowed candidate; not NULL.
 * @param origin Borrowed radio button of the group; not NULL.
 * @return 1 for a live, visible, accessible participant, enabled by the backend.
 */
static int choice_eligible(const tkui_core_choice *choice, void *candidate, void *origin)
{
    return tkui_core_choice_radio_matches(choice, candidate, origin) &&
           tkui_core_tree_alive(choice->tree, candidate) &&
           tkui_core_tree_enabled(choice->tree, candidate) &&
           tkui_core_tree_visible(choice->tree, candidate, NULL, NULL) &&
           (!choice->eligible || choice->eligible(candidate, origin, choice->context));
}

/**
 * @brief Tests the support of boolean mark without access to the backend.
 * @param kind Component type; unknown values are rejected.
 * @return 1 for noted components; otherwise 0.
 */
int tkui_core_choice_checkable(tkui_widget_kind kind)
{
    return kind == TKUI_CHECKBOX || kind == TKUI_RADIO_BUTTON || kind == TKUI_TOGGLE_BUTTON ||
           kind == TKUI_TOGGLE_SPLIT_BUTTON || kind == TKUI_TOGGLE_SWITCH;
}

/**
 * @brief Sets the third state without events and platform redrawing.
 * @param state Borrowed variable state or NULL.
 * @param enabled A non-zero value allows partial marking.
 * @return 1 for success; 0 no change for NULL or unsupported type.
 */
int tkui_core_choice_set_three_state(tkui_widget_state *state, int enabled)
{
    if (!state || (state->kind != TKUI_CHECKBOX && state->kind != TKUI_TOGGLE_BUTTON))
    {
        return 0;
    }
    state->choice_three_state = enabled != 0;
    if (!enabled && state->checked == TKUI_INDETERMINATE)
    {
        state->checked = TKUI_UNCHECKED;
    }
    return 1;
}

/**
 * @brief Atomically checks and assigns the full state of a checkbox or ToggleButton.
 * @param state Borrowed variable state or NULL.
 * @param checked New check; partial requires choice_three_state.
 * @return 1 for success; 0 no change for incorrect type or mark.
 */
int tkui_core_choice_set_state(tkui_widget_state *state, tkui_check_state checked)
{
    if (!state || (state->kind != TKUI_CHECKBOX && state->kind != TKUI_TOGGLE_BUTTON) ||
        checked < TKUI_UNCHECKED || checked > TKUI_INDETERMINATE ||
        (checked == TKUI_INDETERMINATE && !state->choice_three_state))
    {
        return 0;
    }
    state->checked = (int)checked;
    return 1;
}

/**
 * @brief Performs a common user tag loop without a callback.
 * @param state Borrowed variable state or NULL.
 * @return 1 after changing Checkbox/ToggleButton/ToggleSplit/Switch; otherwise 0.
 */
int tkui_core_choice_advance(tkui_widget_state *state)
{
    if (!state || !tkui_core_choice_checkable(state->kind) || state->kind == TKUI_RADIO_BUTTON)
    {
        return 0;
    }
    if ((state->kind == TKUI_CHECKBOX || state->kind == TKUI_TOGGLE_BUTTON) &&
        state->choice_three_state)
    {
        state->checked = state->checked == TKUI_UNCHECKED ? TKUI_CHECKED
                         : state->checked == TKUI_CHECKED ? TKUI_INDETERMINATE
                                                          : TKUI_UNCHECKED;
    }
    else
    {
        state->checked = state->checked ? TKUI_UNCHECKED : TKUI_CHECKED;
    }
    return 1;
}

/**
 * @brief Compares the group and area of two radio buttons.
 * @param choice Borrowed adapter or NULL.
 * @param candidate Borrowing candidate or NULL.
 * @param origin The borrowed source host is either NULL.
 * @return 1 for one group of one tree; otherwise 0.
 */
int tkui_core_choice_radio_matches(const tkui_core_choice *choice, void *candidate, void *origin)
{
    tkui_widget_state *first, *second;
    if (!choice_valid(choice) || !candidate || !origin)
    {
        return 0;
    }
    first = choice->state(candidate, choice->context);
    second = choice->state(origin, choice->context);
    return first->kind == TKUI_RADIO_BUTTON && second->kind == TKUI_RADIO_BUTTON &&
           first->radio_group_id >= 0 && first->radio_group_id == second->radio_group_id &&
           choice_scope(choice, candidate) == choice_scope(choice, origin);
}

/**
 * @brief Assigns a boolean mark while respecting radio group exclusivity.
 * @param choice Borrowed adapter or NULL.
 * @param node Borrowed live component or NULL.
 * @param checked A non-zero value sets a full mark.
 * @return 1 for acceptable call, 0 unchanged for refusal.
 */
int tkui_core_choice_set_checked(const tkui_core_choice *choice, void *node, int checked)
{
    tkui_widget_state *state;
    if (!choice_valid(choice) || !node || !tkui_core_tree_alive(choice->tree, node))
    {
        return 0;
    }
    state = choice->state(node, choice->context);
    if (!tkui_core_choice_checkable(state->kind))
    {
        return 0;
    }
    if (state->kind == TKUI_RADIO_BUTTON && checked)
    {
        void *scope = choice_scope(choice, node);
        if (scope)
        {
            tkui_core_tree_state snapshot;
            void *candidate;
            choice->tree->read(scope, &snapshot, choice->tree->context);
            for (candidate = snapshot.links.first_child; candidate;
                 candidate = choice_next(choice, candidate, scope, state->radio_group_id != 0))
            {
                if (candidate != node && tkui_core_choice_radio_matches(choice, candidate, node) &&
                    tkui_core_tree_alive(choice->tree, candidate))
                {
                    tkui_widget_state *other = choice->state(candidate, choice->context);
                    if (other->checked)
                    {
                        other->checked = TKUI_UNCHECKED;
                        if (choice->changed)
                        {
                            choice->changed(candidate, choice->context);
                        }
                    }
                }
            }
        }
    }
    if (state->checked != (checked != 0))
    {
        state->checked = checked != 0;
        if (choice->changed)
        {
            choice->changed(node, choice->context);
        }
    }
    return 1;
}

/**
 * @brief Finds the selected or first available Tab stop of the radio group.
 * @param choice Borrowed adapter or NULL.
 * @param origin Borrowed radio button or NULL.
 * @return Borrowed group representative or NULL.
 */
void *tkui_core_choice_radio_tab(const tkui_core_choice *choice, void *origin)
{
    void *scope, *candidate, *first = NULL;
    tkui_widget_state *state;
    tkui_core_tree_state snapshot;
    if (!choice_valid(choice))
    {
        return NULL;
    }
    scope = choice_scope(choice, origin);
    if (!scope)
    {
        return NULL;
    }
    state = choice->state(origin, choice->context);
    choice->tree->read(scope, &snapshot, choice->tree->context);
    for (candidate = snapshot.links.first_child; candidate;
         candidate = choice_next(choice, candidate, scope, state->radio_group_id != 0))
    {
        tkui_widget_state *other = choice->state(candidate, choice->context);
        if ((other->focus_policy & TKUI_FOCUS_TAB) && choice_eligible(choice, candidate, origin))
        {
            if (other->checked)
            {
                return candidate;
            }
            if (!first)
            {
                first = candidate;
            }
        }
    }
    return first;
}

/**
 * @brief Calculates a cyclic transition with the arrow without changing the focus and the mark.
 * @param choice Borrowed adapter or NULL.
 * @param origin Borrowed radio button or NULL.
 * @param reverse A non-zero value selects the previous option.
 * @return Borrowing candidate or NULL if no options are available.
 */
void *tkui_core_choice_radio_next(const tkui_core_choice *choice, void *origin, int reverse)
{
    void *scope, *candidate, *first = NULL, *last = NULL, *previous = NULL, *target = NULL;
    tkui_widget_state *state;
    tkui_core_tree_state snapshot;
    int seen = 0;
    if (!choice_valid(choice))
    {
        return NULL;
    }
    scope = choice_scope(choice, origin);
    if (!scope)
    {
        return NULL;
    }
    state = choice->state(origin, choice->context);
    choice->tree->read(scope, &snapshot, choice->tree->context);
    for (candidate = snapshot.links.first_child; candidate;
         candidate = choice_next(choice, candidate, scope, state->radio_group_id != 0))
    {
        if (choice_eligible(choice, candidate, origin))
        {
            if (!first)
            {
                first = candidate;
            }
            if (candidate == origin)
            {
                seen = 1;
                if (reverse)
                {
                    target = previous;
                }
            }
            else if (seen && !reverse && !target)
            {
                target = candidate;
            }
            previous = candidate;
            last = candidate;
        }
    }
    return target ? target : (reverse ? last : first);
}
