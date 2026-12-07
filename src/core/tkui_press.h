/**
 * @file tkui_press.h
 * @brief Common point, click, and activate transitions without pop-up messages.
 */
#ifndef TACTIK_CORE_PRESS_H
#define TACTIK_CORE_PRESS_H

#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Actions for the backend; the state change has already been performed before the mask return. */
typedef enum tkui_press_action
{
    TKUI_PRESS_HANDLED = 1u,
    TKUI_PRESS_REDRAW = 2u,
    TKUI_PRESS_TRACK_LEAVE = 4u,
    TKUI_PRESS_CAPTURE = 8u,
    TKUI_PRESS_RELEASE = 16u,
    TKUI_PRESS_ACTIVATE = 32u
} tkui_press_action;

/** @brief Neutral activation keys; the backend translates system codes separately. */
enum
{
    TKUI_PRESS_KEY_SPACE = 1u,
    TKUI_PRESS_KEY_ENTER = 2u
};

/**
 * @brief Updates the pointing without changing the click and grab of the pointer.
 * @param state The borrowed state of the component or NULL.
 * @param inside A non-zero value means guidance; the backend has already checked the geometry.
 * @return The mask HANDLED, REDRAW on change and TRACK_LEAVE on login; zero for NULL or
 * attempting to log in to a remote component.
 */
unsigned tkui_press_hover(tkui_widget_state *state, int inside);

/**
 * @brief Starts a basic keystroke without calling user code.
 * @param state Borrowed live state or NULL.
 * @param enabled The final input resolution, taking into account ancestors and modal constraints.
 * @return HANDLED|REDRAW|CAPTURE or zero in the unavailable/remote state. Focus and capture are
 * applied by the backend; before calling it must complete the focus change callbacks.
 */
unsigned tkui_press_pointer_down(tkui_widget_state *state, int enabled);

/**
 * @brief Completes the captured click and decides whether to allow activation within the component.
 * @param state Borrowed state or NULL; the press is cleared before returning.
 * @param enabled The final entry authorization at the time of release.
 * @param inside A non-zero value indicates that the area is being activated.
 * @param captured A non-zero value confirms that the current capture belongs to a component.
 * @return HANDLED|REDRAW|RELEASE and ACTIVATE for live, pressed, available hit; zero for NULL
 * or foreign hit. ACTIVATE does not call the handler itself.
 */
unsigned tkui_press_pointer_up(tkui_widget_state *state, int enabled, int inside, int captured);

/**
 * @brief Cancels the basic click when focus/grip is lost, hidden or disabled.
 * @param state Borrowed state or NULL; a pre-assembled deleted record is allowed.
 * @param clear_hover A non-zero value also clears the pointer; a zero value preserves it.
 * @return HANDLED and REDRAW when changed; zero for NULL. No activation; backend separately
 * removes its own system or logic capture.
 */
unsigned tkui_press_cancel(tkui_widget_state *state, int clear_hover);

/**
 * @brief Processes the basic activation key without dependence on platform key codes.
 * @param state Borrowed state or NULL.
 * @param key One of TKUI_PRESS_KEY_SPACE/ENTER; zero and combinations are not processed.
 * @param down A non-zero value means pressing, zero means releasing the key.
 * @param enabled The final release of the input; the unavailable release removes the pressed without action.
 * @param accepted_keys The key mask that is allowed for this phase; unknown bits are ignored.
 * @return HANDLED|REDRAW for accepted press/release and ACTIVATE for available release; zero
 * for unsupported key/phase. Keydown repeat does not create a reactivation. Keydown and keyup
 * policies are passed separately, retaining the contract of the current component.
 */
unsigned tkui_press_key(
    tkui_widget_state *state, unsigned key, int down, int enabled, unsigned accepted_keys);

#ifdef __cplusplus
}
#endif

#endif
