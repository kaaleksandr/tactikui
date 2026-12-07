/** @file tkui_focus.c @brief General rules for getting focus and selecting a stop Tab. */
#include "tkui_focus.h"
#include <stddef.h>

/**
 * @brief Tests the policy without using the system window.
 * @param policy The value to be assigned is TKUI_FOCUS_NONE, TAB, CLICK or STRONG.
 * @param focusable A non-zero value indicates that the component can get focus.
 * @return 1 for valid assignment; unknown values and non-interactive component autofocus return
 * 0.
 */
int tkui_core_focus_policy_valid(tkui_focus_policy policy, int focusable)
{
    return policy >= TKUI_FOCUS_NONE && policy <= TKUI_FOCUS_STRONG &&
           (focusable || policy == TKUI_FOCUS_NONE);
}

/**
 * @brief Applies general restrictions on visibility, availability, and reasons for focus.
 * @param state Full borrowed snapshot or NULL.
 * @param reason Program call, Tab Shift or pointer press.
 * @return 1 if focus is allowed; unknown cause or policy returns 0.
 */
int tkui_core_focus_allowed(const tkui_core_focus_state *state, tkui_core_focus_reason reason)
{
    if (!state || !state->alive || !state->enabled || !state->visible || !state->focusable ||
        !tkui_core_focus_policy_valid(state->policy, state->focusable))
    {
        return 0;
    }
    switch (reason)
    {
        case TKUI_CORE_FOCUS_PROGRAMMATIC:
            return 1;
        case TKUI_CORE_FOCUS_TAB:
            return (state->policy & TKUI_FOCUS_TAB) != 0 && state->tab_stop;
        case TKUI_CORE_FOCUS_POINTER:
            return (state->policy & TKUI_FOCUS_CLICK) != 0;
        default:
            return 0;
    }
}

/**
 * @brief Selects the next or previous permitted stop in the non-changeable tree.
 * @param tree Borrowed tree adapter with read or NULL.
 * @param root The valid root of the scope is either NULL.
 * @param focused Normalized focus node; NULL and out-of-scope node are allowed.
 * @param reverse A non-zero value sets the reverse direction.
 * @param read Borrowed full availability snapshot adapter; not NULL.
 * @param context Borrowing data read; NULL permission is set by the adapter.
 * @return The stop node is either NULL; does not change the tree and does not cause the system focus.
 */
void *tkui_core_focus_next(const tkui_core_tree *tree,
                           const void *root,
                           const void *focused,
                           int reverse,
                           tkui_core_focus_read_fn read,
                           void *context)
{
    const void *node;
    const void *first = NULL, *last = NULL, *previous = NULL, *target = NULL;
    int seen = 0;
    if (!tree || !tree->read || !root || !read)
    {
        return NULL;
    }
    for (node = root; node; node = tkui_core_tree_next(tree, node, root))
    {
        tkui_core_focus_state state;
        /* Even a skipped node retains the current focus position between stops. */
        if (node == focused)
        {
            seen = 1;
            if (reverse)
            {
                target = previous;
            }
        }
        read(node, &state, context);
        if (tkui_core_focus_allowed(&state, TKUI_CORE_FOCUS_TAB))
        {
            if (!first)
            {
                first = node;
            }
            if (node != focused && seen && !reverse && !target)
            {
                target = node;
            }
            previous = node;
            last = node;
        }
    }
    if (!target)
    {
        target = reverse ? last : first;
    }
    return (void *)target;
}
