/** @file tkui_tree_input.h @brief TreeView keyboard and pointer solutions without window messages. */
#ifndef TACTIK_CORE_TREE_INPUT_H
#define TACTIK_CORE_TREE_INPUT_H
#include "tkui_tree_navigation.h"
#include "tkui_list_layout.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Semantic command; OTHER includes Tab/Escape and unknown keys. */
typedef enum tkui_tree_key_command
{
    TKUI_TREE_KEY_OTHER,
    TKUI_TREE_KEY_EDIT,
    TKUI_TREE_KEY_SELECT_ALL,
    TKUI_TREE_KEY_ACTIVATE,
    TKUI_TREE_KEY_TOGGLE,
    TKUI_TREE_KEY_EXPAND_SUBTREE,
    TKUI_TREE_KEY_EXPAND,
    TKUI_TREE_KEY_COLLAPSE,
    TKUI_TREE_KEY_LEFT,
    TKUI_TREE_KEY_RIGHT,
    TKUI_TREE_KEY_UP,
    TKUI_TREE_KEY_DOWN,
    TKUI_TREE_KEY_HOME,
    TKUI_TREE_KEY_END,
    TKUI_TREE_KEY_PAGE_UP,
    TKUI_TREE_KEY_PAGE_DOWN
} tkui_tree_key_command;

/** @brief Deferred action; the backend executes events and mutations after the calculation returns. */
typedef enum tkui_tree_key_action
{
    TKUI_TREE_KEY_ACTION_NONE,
    TKUI_TREE_KEY_ACTION_EDIT,
    TKUI_TREE_KEY_ACTION_SELECT_ALL,
    TKUI_TREE_KEY_ACTION_ACTIVATE,
    TKUI_TREE_KEY_ACTION_TOGGLE,
    TKUI_TREE_KEY_ACTION_EXPAND_SUBTREE,
    TKUI_TREE_KEY_ACTION_EXPAND,
    TKUI_TREE_KEY_ACTION_COLLAPSE,
    TKUI_TREE_KEY_ACTION_CURRENT,
    TKUI_TREE_KEY_ACTION_ROW,
    TKUI_TREE_KEY_ACTION_SCROLL_LEFT,
    TKUI_TREE_KEY_ACTION_SCROLL_RIGHT,
    TKUI_TREE_KEY_ACTION_SCROLL_UP,
    TKUI_TREE_KEY_ACTION_SCROLL_DOWN,
    TKUI_TREE_KEY_ACTION_SCROLL_PAGE_UP,
    TKUI_TREE_KEY_ACTION_SCROLL_PAGE_DOWN
} tkui_tree_key_action;

/**
 * @brief A non-changeable keystroke snapshot; all logical flags allow any non-zero int.
 * @note node describes the current live node or item=-1; links are valid and not less than -1.
 * count/row/page are only needed for UP..PAGE_DOWN: count>=0, row=-1 or 0..count-1, page>0.
 * control sets the modifier Ctrl; Shift preserves normal navigation as in native TreeView.
 */
typedef struct tkui_tree_key_state
{
    tkui_tree_navigation_node node;
    int count, row, page;
    int control, editable, multiple, checkboxes;
} tkui_tree_key_state;

/**
 * @brief Resolution of the command; NONE can be processed by the key without changing the state.
 * @note item is the permanent ID for node actions, row is the index for ROW; otherwise both are
 * -1. reset_search is set only for ROW navigation, as in the old native handler.
 */
typedef struct tkui_tree_key_result
{
    tkui_tree_key_action action;
    int handled, item, row, reset_search;
} tkui_tree_key_result;

/**
 * @brief Calculates the keyboard action on the snapshot without events, allocations, and tree changes.
 * @param state Requires a valid snapshot; does not transfer ownership of resources.
 * @param command The semantic command OTHER..PAGE_DOWN; other values are not allowed.
 * @param result Required exit; saved on error, entry alias not allowed.
 * @return OK or ARGUMENT; handled=0 passes the key to the external handler/focus.
 * Ctrl+Left/Right scrolls horizontally; Ctrl+Up/Down/Page scrolls without changing current.
 */
tkui_status tkui_core_tree_key(const tkui_tree_key_state *state,
                               tkui_tree_key_command command,
                               tkui_tree_key_result *result);

/** @brief Pointer phase; DOUBLE is executed after notification of change of current node. */
typedef enum tkui_tree_pointer_phase
{
    TKUI_TREE_POINTER_DOWN,
    TKUI_TREE_POINTER_DOUBLE,
    TKUI_TREE_POINTER_UP
} tkui_tree_pointer_phase;

/**
 * @brief Hit and click snapshot; item/pressed_item equals live ID or -1.
 * @note For ID=-1 the corresponding part is NONE; otherwise ROW..CHECKBOX. has_children
 * includes the real children and lazy hint of the item node. Flags allow any int. Before DOUBLE
 * the backend rechecks life and current after the user event.
 */
typedef struct tkui_tree_pointer_state
{
    int item, pressed_item;
    tkui_tree_hit_part part, pressed_part;
    int enabled, multiple, double_click, has_children;
} tkui_tree_pointer_state;

/**
 * @brief Independent effects performed by the adapter with life check after each event.
 * @note current sets the current to change to item (including -1); capture is requested only
 * for DOWN. DOUBLE first changes the unfold, then activates; UP performs no more than one
 * action. At UP the adapter clears the press and releases capture before performing the
 * calculated actions.
 */
typedef struct tkui_tree_pointer_result
{
    int current, capture, toggle_expanded, toggle_check, activate;
} tkui_tree_pointer_result;

/**
 * @brief Calculates pointer effects without events, tree mutations, and memory allocations.
 * @param state A correct photo is required; to be borrowed before return.
 * @param phase DOWN/DOUBLE/UP; DOUBLE requires a fresh snapshot after changing current.
 * @param result Required exit; saved on error, entry alias not allowed.
 * @return OK or ARGUMENT; disabled and non-match release do not perform actions.
 */
tkui_status tkui_core_tree_pointer(const tkui_tree_pointer_state *state,
                                   tkui_tree_pointer_phase phase,
                                   tkui_tree_pointer_result *result);
#ifdef __cplusplus
}
#endif
#endif
