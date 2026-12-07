/** @file tkui_tree_input.c @brief General TreeView keyboard action plan for the backend windows. */
#include "tkui_tree_input.h"

/**
 * @brief Calculates a single action, keeping the immediate application and undo events in the backend.
 * @param state A snapshot of the current node, modifier, and tree settings is required.
 * @param command The semantic command OTHER..PAGE_DOWN.
 * @param result Required exit; if arguments are incorrect, it is preserved.
 * @return OK or ARGUMENT; no OS calls, allocations, events, or state changes.
 */
tkui_status tkui_core_tree_key(const tkui_tree_key_state *state,
                               tkui_tree_key_command command,
                               tkui_tree_key_result *result)
{
    tkui_tree_key_result next = { TKUI_TREE_KEY_ACTION_NONE, 0, -1, -1, 0 };
    tkui_tree_navigation_result navigation;
    tkui_row_navigation row_command;
    if (!state || !result || command < TKUI_TREE_KEY_OTHER || command > TKUI_TREE_KEY_PAGE_DOWN ||
        state->node.item < -1 || state->node.parent < -1 || state->node.first_child < -1)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (command >= TKUI_TREE_KEY_UP &&
        (state->count < 0 || state->row < -1 || state->row >= state->count || state->page <= 0))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    switch (command)
    {
        case TKUI_TREE_KEY_OTHER:
            break;
        case TKUI_TREE_KEY_EDIT:
            next.handled = !!state->editable;
            if (state->editable && state->node.item >= 0)
            {
                next.action = TKUI_TREE_KEY_ACTION_EDIT;
            }
            break;
        case TKUI_TREE_KEY_SELECT_ALL:
            next.handled = state->control && state->multiple;
            if (next.handled)
            {
                next.action = TKUI_TREE_KEY_ACTION_SELECT_ALL;
            }
            break;
        case TKUI_TREE_KEY_ACTIVATE:
            next.handled = state->node.item >= 0;
            if (next.handled)
            {
                next.action = TKUI_TREE_KEY_ACTION_ACTIVATE;
            }
            break;
        case TKUI_TREE_KEY_TOGGLE:
            next.handled = 1;
            if (state->node.item >= 0 && (state->checkboxes || state->multiple))
            {
                next.action = TKUI_TREE_KEY_ACTION_TOGGLE;
            }
            break;
        case TKUI_TREE_KEY_EXPAND_SUBTREE:
            next.handled = 1;
            if (state->node.item >= 0)
            {
                next.action = TKUI_TREE_KEY_ACTION_EXPAND_SUBTREE;
            }
            break;
        case TKUI_TREE_KEY_EXPAND:
        case TKUI_TREE_KEY_COLLAPSE:
            next.handled = 1;
            if (state->node.item >= 0)
            {
                next.action = command == TKUI_TREE_KEY_EXPAND ? TKUI_TREE_KEY_ACTION_EXPAND
                                                              : TKUI_TREE_KEY_ACTION_COLLAPSE;
            }
            break;
        case TKUI_TREE_KEY_LEFT:
        case TKUI_TREE_KEY_RIGHT:
            next.handled = 1;
            if (state->control)
            {
                next.action = command == TKUI_TREE_KEY_LEFT ? TKUI_TREE_KEY_ACTION_SCROLL_LEFT
                                                            : TKUI_TREE_KEY_ACTION_SCROLL_RIGHT;
            }
            else
            {
                tkui_core_tree_navigate(&state->node,
                                        command == TKUI_TREE_KEY_LEFT ? TKUI_TREE_NAVIGATE_LEFT
                                                                      : TKUI_TREE_NAVIGATE_RIGHT,
                                        &navigation);
                next.item = navigation.item;
                if (navigation.action == TKUI_TREE_NAVIGATION_CURRENT)
                {
                    next.action = TKUI_TREE_KEY_ACTION_CURRENT;
                }
                else if (navigation.action == TKUI_TREE_NAVIGATION_EXPAND)
                {
                    next.action = TKUI_TREE_KEY_ACTION_EXPAND;
                }
                else if (navigation.action == TKUI_TREE_NAVIGATION_COLLAPSE)
                {
                    next.action = TKUI_TREE_KEY_ACTION_COLLAPSE;
                }
            }
            break;
        default:
            next.handled = 1;
            if (!state->count)
            {
                break;
            }
            if (state->control && command != TKUI_TREE_KEY_HOME && command != TKUI_TREE_KEY_END)
            {
                next.action = command == TKUI_TREE_KEY_UP     ? TKUI_TREE_KEY_ACTION_SCROLL_UP
                              : command == TKUI_TREE_KEY_DOWN ? TKUI_TREE_KEY_ACTION_SCROLL_DOWN
                              : command == TKUI_TREE_KEY_PAGE_UP
                                  ? TKUI_TREE_KEY_ACTION_SCROLL_PAGE_UP
                                  : TKUI_TREE_KEY_ACTION_SCROLL_PAGE_DOWN;
                break;
            }
            row_command = command == TKUI_TREE_KEY_UP        ? TKUI_ROW_UP
                          : command == TKUI_TREE_KEY_DOWN    ? TKUI_ROW_DOWN
                          : command == TKUI_TREE_KEY_HOME    ? TKUI_ROW_HOME
                          : command == TKUI_TREE_KEY_END     ? TKUI_ROW_END
                          : command == TKUI_TREE_KEY_PAGE_UP ? TKUI_ROW_PAGE_UP
                                                             : TKUI_ROW_PAGE_DOWN;
            next.row = tkui_core_row_navigate(state->count, state->row, state->page, row_command);
            next.action = TKUI_TREE_KEY_ACTION_ROW;
            next.reset_search = 1;
            break;
    }
    if (next.action >= TKUI_TREE_KEY_ACTION_EDIT && next.action <= TKUI_TREE_KEY_ACTION_COLLAPSE &&
        next.action != TKUI_TREE_KEY_ACTION_SELECT_ALL && next.item < 0)
    {
        next.item = state->node.item;
    }
    *result = next;
    return TKUI_OK;
}

/**
 * @brief Checks consistency of the persistent ID and the semantic part of the hit.
 * @param item Live ID or -1 for missed; values less than -1 are not allowed.
 * @param part NONE for missed, ROW..CHECKBOX for live ID.
 * @return Non-zero value for valid pair; tree is not read.
 */
static int tkui_tree_pointer_hit_valid(int item, tkui_tree_hit_part part)
{
    return item == -1 ? part == TKUI_TREE_HIT_NONE
                      : item >= 0 && part >= TKUI_TREE_HIT_ROW && part <= TKUI_TREE_HIT_CHECKBOX;
}

/**
 * @brief Plans the pointer, maintaining the order of the undo events in the adapter.
 * @param state A snapshot of hit, click and logic flags is required.
 * @param phase DOWN/DOUBLE/UP; DOUBLE is called after checking life and current ID.
 * @param result A mandatory exit, retained in case of failure; ownership is not transferred.
 * @return OK or ARGUMENT; does not call OS/events, does not change snapshot, and does not allocate memory.
 */
tkui_status tkui_core_tree_pointer(const tkui_tree_pointer_state *state,
                                   tkui_tree_pointer_phase phase,
                                   tkui_tree_pointer_result *result)
{
    tkui_tree_pointer_result next = { 0, 0, 0, 0, 0 };
    if (!state || !result || phase < TKUI_TREE_POINTER_DOWN || phase > TKUI_TREE_POINTER_UP ||
        !tkui_tree_pointer_hit_valid(state->item, state->part) ||
        !tkui_tree_pointer_hit_valid(state->pressed_item, state->pressed_part))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (state->enabled)
    {
        if (phase == TKUI_TREE_POINTER_DOWN)
        {
            next.capture = state->item >= 0;
            next.current = state->item < 0 || state->part == TKUI_TREE_HIT_ROW ||
                           (state->part == TKUI_TREE_HIT_CHECKBOX && state->multiple);
        }
        else if (phase == TKUI_TREE_POINTER_DOUBLE)
        {
            if (state->item >= 0 && state->part == TKUI_TREE_HIT_ROW && state->double_click)
            {
                next.toggle_expanded = !!state->has_children;
                next.activate = 1;
            }
        }
        else if (state->item >= 0 && state->item == state->pressed_item &&
                 state->part == state->pressed_part)
        {
            next.toggle_expanded = state->part == TKUI_TREE_HIT_EXPANDER;
            next.toggle_check = state->part == TKUI_TREE_HIT_CHECKBOX;
            next.activate = state->part == TKUI_TREE_HIT_ROW && !state->double_click;
        }
    }
    *result = next;
    return TKUI_OK;
}
