/**
 * @file tkui_focus.h
 * @brief Focus policy and Tab bypass cycle without dependence on the window system.
 */
#ifndef TACTIK_CORE_FOCUS_H
#define TACTIK_CORE_FOCUS_H

#include "tactik/tui.h"
#include "tkui_tree.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The reason for focus; explicit call is not limited by automatic policy. */
typedef enum tkui_core_focus_reason
{
    TKUI_CORE_FOCUS_PROGRAMMATIC,
    TKUI_CORE_FOCUS_TAB,
    TKUI_CORE_FOCUS_POINTER
} tkui_core_focus_reason;

/**
 * @brief Availability snapshot of a single component, calculated backend without changing the tree.
 * @note enabled and visible already take into account the parent; tab_stop takes into account
 * the group representative and the availability of an interactive part, such as the Splitter
 * handle.
 */
typedef struct tkui_core_focus_state
{
    tkui_focus_policy policy;
    int alive, enabled, visible, focusable, tab_stop;
} tkui_core_focus_state;

/**
 * @brief Reads the snapshot of the Tab bypass candidate without changing the tree and user calls.
 * @param node The active node from the tree; not NULL, borrowed until returned.
 * @param state Required receiver of all fields of the image.
 * @param context Borrowed backend context; NULL validity is set by the adapter.
 * @return Does not return anything; does not save state or change focus.
 */
typedef void (*tkui_core_focus_read_fn)(const void *node,
                                        tkui_core_focus_state *state,
                                        void *context);

/**
 * @brief Tests the assigned policy against the ability of the component to take focus.
 * @param policy Only TKUI_FOCUS_NONE, TAB, CLICK or STRONG values.
 * @param focusable A non-zero value allows the component to receive focus.
 * @return 1 with the policy allowed; the non-interactive component is allowed only NONE.
 */
int tkui_core_focus_policy_valid(tkui_focus_policy policy, int focusable);

/**
 * @brief Checks whether the focus can be obtained for the specified reason.
 * @param state The borrowed full snapshot or NULL.
 * @param reason Program call, Tab Shift or pointer press.
 * @return 1 for a live, available and visible candidate with the appropriate policy; otherwise
 * 0. Program call is allowed with NONE; tab_stop restricts only Tab passing.
 */
int tkui_core_focus_allowed(const tkui_core_focus_state *state, tkui_core_focus_reason reason);

/**
 * @brief Selects the next Tab stop in the preorder with a looping transition at the edge.
 * @param tree Borrowing adapter of a non-changeable acyclic tree with read; not NULL.
 * @param root The current root of the bypass scope, or NULL for an empty scope.
 * @param focused Normalized node of current focus; NULL or node outside root are allowed.
 * @param reverse A non-zero value selects the previous stop.
 * @param read Required accessibility adapter; does not change the tree or trigger an event.
 * @param context Borrowing data read; NULL validity is determined by the adapter.
 * @return The borrowed node is either NULL if no stops/arguments are given. Without a current
 * node within the root, the first stop is selected or the last one if reverse is used. The
 * unavailable current node retains the bypass position. The focus and memory of the tree are
 * not changed.
 */
void *tkui_core_focus_next(const tkui_core_tree *tree,
                           const void *root,
                           const void *focused,
                           int reverse,
                           tkui_core_focus_read_fn read,
                           void *context);

#ifdef __cplusplus
}
#endif
#endif
