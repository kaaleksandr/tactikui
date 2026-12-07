/** @file tkui_press.c @brief Transitions of common hover/pressed and decision on activation. */
#include "tkui_press.h"

/**
 * @brief Changes the direction only when the actual border is crossed.
 * @param state Borrowed state or NULL.
 * @param inside A non-zero value includes pointing; geometry is checked backend.
 * @return Action mask; repeating the same state does not require a new drawing.
 */
unsigned tkui_press_hover(tkui_widget_state *state, int inside)
{
    unsigned actions = TKUI_PRESS_HANDLED;
    if (!state || (inside && state->dead))
    {
        return 0;
    }
    inside = !!inside;
    if (state->hover != inside)
    {
        state->hover = inside;
        actions |= TKUI_PRESS_REDRAW;
        if (inside)
        {
            actions |= TKUI_PRESS_TRACK_LEAVE;
        }
    }
    return actions;
}

/**
 * @brief Remembers the click after the platform focus transfer is completed.
 * @param state Borrowed state or NULL.
 * @param enabled Total availability with ancestors and blocks.
 * @return HANDLED|REDRAW|CAPTURE if input is accepted, otherwise zero.
 */
unsigned tkui_press_pointer_down(tkui_widget_state *state, int enabled)
{
    if (!state || state->dead || !enabled)
    {
        return 0;
    }
    state->pressed = 1;
    return TKUI_PRESS_HANDLED | TKUI_PRESS_REDRAW | TKUI_PRESS_CAPTURE;
}

/**
 * @brief Releases the captured click before a possible call to the backend action.
 * @param state Borrowed state or NULL.
 * @param enabled Total availability at release.
 * @param inside A non-zero value indicates that the area is being activated.
 * @param captured A non-zero value confirms ownership of the capture.
 * @return HANDLED|REDRAW|RELEASE and when allowed ACTIVATE; foreign capture returns zero.
 */
unsigned tkui_press_pointer_up(tkui_widget_state *state, int enabled, int inside, int captured)
{
    unsigned actions;
    if (!state || !captured)
    {
        return 0;
    }
    actions = TKUI_PRESS_HANDLED | TKUI_PRESS_REDRAW | TKUI_PRESS_RELEASE;
    if (state->pressed && !state->dead && enabled && inside)
    {
        actions |= TKUI_PRESS_ACTIVATE;
    }
    state->pressed = 0;
    return actions;
}

/**
 * @brief Cancels the state without activation, regardless of the component's vitality.
 * @param state A borrowed record that has not yet been released or NULL.
 * @param clear_hover A non-zero value additionally unleashes the guidance.
 * @return HANDLED and when changing REDRAW; zero for NULL.
 */
unsigned tkui_press_cancel(tkui_widget_state *state, int clear_hover)
{
    unsigned actions = TKUI_PRESS_HANDLED;
    if (!state)
    {
        return 0;
    }
    if (state->pressed || (clear_hover && state->hover))
    {
        actions |= TKUI_PRESS_REDRAW;
    }
    state->pressed = 0;
    if (clear_hover)
    {
        state->hover = 0;
    }
    return actions;
}

/**
 * @brief Changes the base keystroke by the custom policy of the current keyboard phase.
 * @param state Borrowed state or NULL.
 * @param key Exactly one known bit of the SPACE or ENTER key.
 * @param down A non-zero value handles pressing, a zero value handles releasing.
 * @param enabled Total availability; disabled release does not activate the component.
 * @param accepted_keys The key bits allowed for this phase.
 * @return The mask is HANDLED/REDRAW/ACTIVATE or zero if the input is not accepted.
 */
unsigned tkui_press_key(
    tkui_widget_state *state, unsigned key, int down, int enabled, unsigned accepted_keys)
{
    unsigned actions;
    if (!state || (key != TKUI_PRESS_KEY_SPACE && key != TKUI_PRESS_KEY_ENTER) ||
        !(accepted_keys & key))
    {
        return 0;
    }
    if (down)
    {
        if (!enabled || state->dead)
        {
            return 0;
        }
        state->pressed = 1;
        return TKUI_PRESS_HANDLED | TKUI_PRESS_REDRAW;
    }
    if (!state->pressed)
    {
        return 0;
    }
    state->pressed = 0;
    actions = TKUI_PRESS_HANDLED | TKUI_PRESS_REDRAW;
    if (enabled && !state->dead)
    {
        actions |= TKUI_PRESS_ACTIVATE;
    }
    return actions;
}
