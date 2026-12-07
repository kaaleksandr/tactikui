/** @file tkui_toolbar_input.h @brief Toolbar keyboard group without platform key codes. */
#ifndef TACTIK_CORE_TOOLBAR_INPUT_H
#define TACTIK_CORE_TOOLBAR_INPUT_H

#include "tkui_toolbar_layout.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Semantic commands to move the focus within the panel. */
typedef enum tkui_toolbar_navigation
{
    TKUI_TOOLBAR_NAV_HOME,
    TKUI_TOOLBAR_NAV_END,
    TKUI_TOOLBAR_NAV_PREVIOUS,
    TKUI_TOOLBAR_NAV_NEXT
} tkui_toolbar_navigation;

/**
 * @brief Checks the availability of the placed button against ancestors and backend rules.
 * @param node Borrowed live child of the panel, not NULL.
 * @param context Borrowing adapter data; NULL allowed backend.
 * @return A non-zero value for the available focus stop, otherwise 0; no events and allocations.
 */
typedef int (*tkui_toolbar_available_fn)(tkui_widget *node, void *context);

/**
 * @brief Finds the saved or first available command of the single Tab stop.
 * @param toolbar Borrowed state of the panel, not NULL; tree is acyclic.
 * @param state Mandatory child status adapter without re-entry.
 * @param available A mandatory accessibility check that does not change the tree.
 * @param context Borrowing data from both adapters before returning; NULL is allowed by adapters.
 * @return Borrowed button or NULL for empty/unavailable panel and invalid arguments. User
 *     command has priority over service button; state remains unchanged.
 */
tkui_widget *tkui_core_toolbar_tab_target(const tkui_widget_state *toolbar,
                                          tkui_toolbar_state_fn state,
                                          tkui_toolbar_available_fn available,
                                          void *context);

/**
 * @brief Selects the first, last, or next available command in the visual order.
 * @param toolbar Borrowed state of the panel, not NULL; tree is acyclic.
 * @param current The current borrowed button or NULL; missing target allowed.
 * @param navigation The permitted semantic command is HOME/END/PREVIOUS/NEXT.
 * @param state Mandatory child status adapter without re-entry.
 * @param available Required accessibility check without changing the tree.
 * @param context Borrowing data from adapters before returning; NULL is allowed by adapters.
 * @return Borrowed button or NULL for empty/unavailable panel and invalid arguments. Overflow
 *     goes last regardless of tree order; arrows are cyclical. If current is missing PREVIOUS
 *     selects the last, NEXT the first; no model change.
 */
tkui_widget *tkui_core_toolbar_focus_target(const tkui_widget_state *toolbar,
                                            tkui_widget *current,
                                            tkui_toolbar_navigation navigation,
                                            tkui_toolbar_state_fn state,
                                            tkui_toolbar_available_fn available,
                                            void *context);

#ifdef __cplusplus
}
#endif
#endif
