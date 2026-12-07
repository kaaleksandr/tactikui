/**
 * @file test_press_core.c
 * @brief Checks basic input transitions without HWND, SDL, display and real-time.
 */
#include "../../src/core/tkui_press.h"
#include <stdio.h>

/** @brief The number of invariants broken during the current run. */
static int failures;

/**
 * @brief Logs a violation of the condition being tested.
 * @param condition Nonzero on success.
 * @param message Borrowed diagnostic string with zero; not NULL.
 * @return Returns nothing; increases failures and prints a description on error.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Checks the pointing, grab, and release threshold of the pointer.
 * @return Returns nothing; errors are logged by the general counter.
 */
static void test_pointer(void)
{
    tkui_widget_state state;
    unsigned actions;
    tkui_widget_state_init(&state, NULL, NULL, TKUI_CHECKBOX, 1);
    actions = tkui_press_hover(&state, 1);
    require(state.hover &&
                actions == (TKUI_PRESS_HANDLED | TKUI_PRESS_REDRAW | TKUI_PRESS_TRACK_LEAVE),
            "first hover requests tracking and repaint");
    require(tkui_press_hover(&state, 1) == TKUI_PRESS_HANDLED,
            "repeated hover does not restart tracking or repaint");
    require(!tkui_press_pointer_down(&state, 0) && !state.pressed,
            "disabled pointer down cannot acquire a press");
    actions = tkui_press_pointer_down(&state, 1);
    require(state.pressed && (actions & TKUI_PRESS_CAPTURE) && !(actions & TKUI_PRESS_ACTIVATE),
            "pointer down acquires press before any callback");
    require(!tkui_press_pointer_up(&state, 1, 1, 0) && state.pressed,
            "foreign pointer release cannot finish this press");
    actions = tkui_press_pointer_up(&state, 1, 1, 1);
    require(!state.pressed && (actions & TKUI_PRESS_ACTIVATE) && (actions & TKUI_PRESS_RELEASE),
            "successful release clears pressed before activation");
    require(!(tkui_press_pointer_up(&state, 1, 1, 1) & TKUI_PRESS_ACTIVATE),
            "duplicate release cannot activate twice");

    tkui_press_pointer_down(&state, 1);
    actions = tkui_press_pointer_up(&state, 1, 0, 1);
    require(!state.pressed && !(actions & TKUI_PRESS_ACTIVATE) && (actions & TKUI_PRESS_RELEASE),
            "release outside cancels activation and releases capture");
    tkui_press_pointer_down(&state, 1);
    actions = tkui_press_pointer_up(&state, 0, 1, 1);
    require(!state.pressed && !(actions & TKUI_PRESS_ACTIVATE),
            "disabling an ancestor during capture prevents activation");

    tkui_press_pointer_down(&state, 1);
    state.dead = 1;
    actions = tkui_press_pointer_up(&state, 1, 1, 1);
    require(!state.pressed && !(actions & TKUI_PRESS_ACTIVATE),
            "retained dead storage releases capture without action");
    require(!tkui_press_pointer_down(&state, 1) && !tkui_press_hover(&state, 1),
            "deleted nodes reject new pointer activity");
    require((tkui_press_hover(&state, 0) & TKUI_PRESS_REDRAW) && !state.hover,
            "hover can be cleared after deletion before collection");
}

/**
 * @brief Checks keystrokes, individual phase policies, and undo of outdated keystrokes.
 * @return Returns nothing; errors are logged by the general counter.
 */
static void test_keyboard(void)
{
    tkui_widget_state state;
    unsigned actions;
    unsigned both = TKUI_PRESS_KEY_SPACE | TKUI_PRESS_KEY_ENTER;
    tkui_widget_state_init(&state, NULL, NULL, TKUI_RADIO_BUTTON, 2);
    require(!tkui_press_key(&state, TKUI_PRESS_KEY_ENTER, 1, 1, TKUI_PRESS_KEY_SPACE) &&
                !state.pressed,
            "radio rejects Enter keydown");
    actions = tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 1, 1, TKUI_PRESS_KEY_SPACE);
    require(state.pressed && (actions & TKUI_PRESS_HANDLED) && !(actions & TKUI_PRESS_ACTIVATE),
            "Space keydown starts the keyboard press");
    actions = tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 1, 1, TKUI_PRESS_KEY_SPACE);
    require(state.pressed && !(actions & TKUI_PRESS_ACTIVATE),
            "repeated keydown does not activate repeatedly");
    require(!tkui_press_key(&state, TKUI_PRESS_KEY_ENTER, 0, 1, TKUI_PRESS_KEY_SPACE) &&
                state.pressed,
            "unaccepted keyup leaves the current press intact");
    actions = tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 0, 1, TKUI_PRESS_KEY_SPACE);
    require(!state.pressed && (actions & TKUI_PRESS_ACTIVATE),
            "matching radio release requests one activation");
    require(!tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 0, 1, both), "repeated keyup is ignored");

    tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 1, 1, TKUI_PRESS_KEY_SPACE);
    actions = tkui_press_key(&state, TKUI_PRESS_KEY_ENTER, 0, 1, both);
    require(!state.pressed && (actions & TKUI_PRESS_ACTIVATE),
            "backend can preserve historical asymmetric down/up key policies");
    tkui_press_key(&state, TKUI_PRESS_KEY_ENTER, 1, 1, both);
    actions = tkui_press_key(&state, TKUI_PRESS_KEY_ENTER, 0, 0, both);
    require(!state.pressed && (actions & TKUI_PRESS_HANDLED) && !(actions & TKUI_PRESS_ACTIVATE),
            "disabled key release clears pressed without action");

    state.hover = 1;
    tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 1, 1, both);
    actions = tkui_press_cancel(&state, 0);
    require(!state.pressed && state.hover && (actions & TKUI_PRESS_REDRAW) &&
                !(actions & TKUI_PRESS_ACTIVATE),
            "focus or capture loss cancels the press and preserves hover");
    require(!tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 0, 1, both),
            "release after cancellation does not revive activation");
    actions = tkui_press_cancel(&state, 1);
    require(!state.hover && (actions & TKUI_PRESS_REDRAW),
            "hide or disable can clear hover as well");
    require(tkui_press_cancel(&state, 1) == TKUI_PRESS_HANDLED,
            "repeated cancellation does not request repaint");

    require(!tkui_press_key(&state, both, 1, 1, both) && !tkui_press_key(&state, 0, 1, 1, both) &&
                !tkui_press_key(&state, 4u, 1, 1, 4u) && !state.pressed,
            "only individual known semantic keys may start a press");
    state.dead = 1;
    require(!tkui_press_key(&state, TKUI_PRESS_KEY_SPACE, 1, 1, both),
            "dead storage rejects new keyboard input");
}

/**
 * @brief Performs basic input and safe empty argument checks.
 * @return Zero on success; one on failure of the state or action mask.
 */
int main(void)
{
    test_pointer();
    test_keyboard();
    require(!tkui_press_hover(NULL, 1) && !tkui_press_pointer_down(NULL, 1) &&
                !tkui_press_pointer_up(NULL, 1, 1, 1) && !tkui_press_cancel(NULL, 1) &&
                !tkui_press_key(NULL, TKUI_PRESS_KEY_SPACE, 1, 1, TKUI_PRESS_KEY_SPACE),
            "missing state does not produce backend actions");
    return failures ? 1 : 0;
}
