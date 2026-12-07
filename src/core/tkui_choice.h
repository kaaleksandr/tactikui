/**
 * @file tkui_choice.h
 * @brief A common model of bookmarks, radio groups, and navigation without window resources.
 * @note The adapters do not change the tree, do not call user events, and do not enter the
 * model again. The backend delivers TKUI_CHANGE/TKUI_CLICK after the changes are completed and
 * applies the system focus itself.
 */
#ifndef TACTIK_CORE_CHOICE_H
#define TACTIK_CORE_CHOICE_H

#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Returns the only changing state of the backend node.
 * @param node Borrowed active tree node; not NULL.
 * @param context Borrowing data from the adapter; NULL validity is set by the backend.
 * @return Borrowed embedded state; not NULL, storage is valid until the end of the operation.
 */
typedef tkui_widget_state *(*tkui_core_choice_state_fn)(void *node, void *context);

/**
 * @brief Adds general visibility and availability restrictions to the backend rules.
 * @param candidate A borrowed live radio button of the same group; not NULL.
 * @param origin The borrowed radio button from which the selection was started; not NULL.
 * @param context Borrowing data from the adapter; NULL validity is set by the backend.
 * @return A non-zero value allows navigation, for example, within a physical window.
 */
typedef int (*tkui_core_choice_eligible_fn)(void *candidate, void *origin, void *context);

/**
 * @brief Marks the modified node drawing without user events.
 * @param node Borrowed node with already changed mark; not NULL.
 * @param context Borrowing data from the adapter; NULL validity is set by the backend.
 * @return Returns nothing; only the redrawing registration is allowed, no model changes.
 */
typedef void (*tkui_core_choice_changed_fn)(void *node, void *context);

/** @brief No access to existing tree and state; callbacks do not change connections. */
typedef struct tkui_core_choice
{
    const tkui_core_tree *tree;
    tkui_core_choice_state_fn state;
    tkui_core_choice_eligible_fn eligible;
    tkui_core_choice_changed_fn changed;
    void *context;
} tkui_core_choice;

/**
 * @brief Tests the Boolean mark support of the component.
 * @param kind Component type; unknown values are rejected.
 * @return 1 for checkbox, radio and switch buttons/switch; otherwise 0.
 */
int tkui_core_choice_checkable(tkui_widget_kind kind);

/**
 * @brief Changes the permission of a partial checkbox or ToggleButton.
 * @param state Borrowed variable state; NULL and other types are rejected.
 * @param enabled A non-zero value allows a third state.
 * @return 1 on success, 0 no change on incorrect view; bans partial mark.
 */
int tkui_core_choice_set_three_state(tkui_widget_state *state, int enabled);

/**
 * @brief Checks and assigns a full checkbox or ToggleButton without events.
 * @param state Borrowed variable state; NULL and other types are rejected.
 * @param checked UNCHECKED, CHECKED or allowed INDETERMINATE.
 * @return 1 for success, 0 for no change for incorrect value or type.
 */
int tkui_core_choice_set_state(tkui_widget_state *state, tkui_check_state checked);

/**
 * @brief Performs a custom checkbox, ToggleButton, ToggleSplit, or Switch loop.
 * @param state Borrowed variable state; NULL and other types are rejected.
 * @return 1 after change, 0 if incorrect; radio is selected via set_checked.
 */
int tkui_core_choice_advance(tkui_widget_state *state);

/**
 * @brief Checks whether two radio buttons belong to the same logical group.
 * @param choice Borrowed adapter from tree/read/state; NULL rejected.
 * @param candidate The borrowed candidate node or NULL.
 * @param origin A borrowed radio button specifying a group, or NULL.
 * @return 1 for identical ID in one root, and 0 for identical ID in one parent; otherwise 0.
 */
int tkui_core_choice_radio_matches(const tkui_core_choice *choice, void *candidate, void *origin);

/**
 * @brief Assigns a boolean mark and unselects other radio group members.
 * @param choice Borrowed adapter from tree/read/state; NULL rejected.
 * @param node Borrowing live marked component or NULL.
 * @param checked A non-zero value means CHECKED, zero means UNCHECKED.
 * @return 1 for valid call, 0 for no change for wrong host/adapter.
 * @note Hidden and disabled participants also lose the selection; changed only gets the changed
 * nodes, first the other participants and then the node itself. Events are not created.
 */
int tkui_core_choice_set_checked(const tkui_core_choice *choice, void *node, int checked);

/**
 * @brief Finds the unique group representative for Tab.
 * @param choice Borrowed adapter from tree/read/state; NULL returns NULL.
 * @param origin Borrowed radio button or NULL.
 * @return The selected available member with TAB, otherwise the first available member with TAB, or NULL.
 */
void *tkui_core_choice_radio_tab(const tkui_core_choice *choice, void *origin);

/**
 * @brief Selects the next available radio button in the loop tree.
 * @param choice Borrowed adapter from tree/read/state; NULL returns NULL.
 * @param origin Borrowed radio button or NULL.
 * @param reverse A non-zero value selects the previous participant.
 * @return The borrowed candidate is either NULL; Tab policy does not restrict arrows. Focus and
 * checks do not change. The backend re-checks the candidate after the callback focus.
 */
void *tkui_core_choice_radio_next(const tkui_core_choice *choice, void *origin, int reverse);

#ifdef __cplusplus
}
#endif
#endif
