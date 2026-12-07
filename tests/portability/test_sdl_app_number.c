/** @file test_sdl_app_number.c @brief Public properties and validation of SDL NumberBox. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../../src/platform/tkui_sdl_app_number_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures, changes, finished;
static double expected_value = 7;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; outputs a violation.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL number: %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Counts only numeric CHANGE and finish edits.
 * @param event The borrowed event before returning, not NULL.
 * @param context Unused context; NULL is allowed.
 * @return Returns nothing; checks the already published number in CHANGE.
 */
static void events(tkui_event_utf8 *event, void *context)
{
    (void)context;
    if (event->type == TKUI_CHANGE)
    {
        ++changes;
        CHECK(tkui_number_box_get_value(event->source) == expected_value);
    }
    if (event->type == TKUI_EDITING_FINISHED)
    {
        ++finished;
        CHECK(event->text && !strcmp(event->text, "7"));
    }
}

/**
 * @brief Performs one public run, terminating it with the actual SDL quit event.
 * @param app A non-null, live application.
 * @return Returns nothing; the window remains open.
 */
static void frame(tkui_app *app)
{
    SDL_Event quit = { 0 };
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit));
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Deliver the command key to the focused number field.
 * @param app A non-null, live application.
 * @param id The ID of the live SDL window.
 * @param key SDL command key.
 * @return Returns nothing; checks for successful delivery through the public loop.
 */
static void key(tkui_app *app, SDL_WindowID id, SDL_Keycode key)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = id;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = key;
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Returns a fraction wheel over a real area of a number field.
 * @param app A non-null, live application.
 * @param id The ID of the live SDL window.
 * @param number A live field with calculated geometry, not NULL.
 * @param delta Vertical offset in SDL steps.
 * @return Returns nothing; checks the queue and public loop.
 */
static void wheel(tkui_app *app, SDL_WindowID id, tkui_widget *number, float delta)
{
    SDL_Event event = { 0 };
    SDL_Window *native = SDL_GetWindowFromID(id);
    int width, height, pixels_x, pixels_y;
    CHECK(SDL_GetWindowSize(native, &width, &height));
    CHECK(SDL_GetWindowSizeInPixels(native, &pixels_x, &pixels_y));
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = id;
    event.wheel.y = delta;
    event.wheel.mouse_x = (number->state.layout_bounds.left + 2.0f) * width / pixels_x;
    event.wheel.mouse_y = (number->state.layout_bounds.top + 2.0f) * height / pixels_y;
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Sends a pointer event to the center of a single spin button, taking into account the window density.
 * @param app A non-null, live application.
 * @param id The live window ID.
 * @param bounds The physical boundaries of the selected button, not NULL.
 * @param type SDL_EVENT_MOUSE_BUTTON_DOWN/UP or MOTION.
 * @return Returns nothing; runs one cycle and checks delivery.
 */
static void pointer(tkui_app *app, SDL_WindowID id, const tkui_core_rect *bounds, Uint32 type)
{
    SDL_Event event = { 0 };
    SDL_Window *native = SDL_GetWindowFromID(id);
    int width, height, pixels_x, pixels_y;
    float x, y;
    CHECK(SDL_GetWindowSize(native, &width, &height));
    CHECK(SDL_GetWindowSizeInPixels(native, &pixels_x, &pixels_y));
    x = (bounds->left + bounds->right) * 0.5f * width / pixels_x;
    y = (bounds->top + bounds->bottom) * 0.5f * height / pixels_y;
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
    {
        event.motion.windowID = id;
        event.motion.x = x;
        event.motion.y = y;
    }
    else
    {
        event.button.windowID = id;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = x;
        event.button.y = y;
    }
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Closes the owner from the numeric CHANGE to check the lifetime guard.
 * @param event Borrowed event, not NULL.
 * @param context The live window owner until the first CHANGE, not NULL.
 * @return Returns nothing; destruction of resources is postponed until dispatch is finished.
 */
static void close_on_change(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        CHECK(tkui_number_box_get_value(event->source) == 8);
        CHECK(tkui_number_box_commit(event->source) == TKUI_OK);
        tkui_window_close((tkui_window *)context);
    }
}

/**
 * @brief Tests for hitting spin buttons and continuing the selection over the button at density 2.
 * @param window A live window without an active capture, not NULL.
 * @param number A placed NumberBox with two buttons, not NULL.
 * @return Returns nothing, after checking restores the size and state of the gesture.
 */
static void test_spin_hit(tkui_window *window, tkui_widget *number)
{
    tkui_sdl_size size = window->size;
    tkui_core_rect down, up;
    tkui_sdl_event event = { 0 };
    int consumed;
    tkui_sdl_app_number_parts(number, &down, &up);
    window->size.pixel_width = 2 * size.width;
    window->size.pixel_height = 2 * size.height;
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.clicks = 2;
    event.y = (down.top + down.bottom) * 0.25f;
    event.x = up.left * 0.5f;
    CHECK(tkui_sdl_app_number_pointer(number, TKUI_SDL_INPUT_EVENT, &event, &consumed));
    CHECK(number->state.number.pressed_part == 1);
    event.x = down.left * 0.5f;
    CHECK(tkui_sdl_app_number_pointer(number, TKUI_SDL_INPUT_EVENT, &event, &consumed));
    CHECK(number->state.number.pressed_part == 0);
    event.x = (down.left - 1) * 0.5f;
    CHECK(!tkui_sdl_app_number_pointer(number, TKUI_SDL_INPUT_EVENT, &event, &consumed));
    CHECK(number->state.number.pressed_part == -1);
    /* Started in text selection keeps the grip when buttons intersect. */
    window->input.captured = number->state.id;
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = up.left * 0.5f;
    CHECK(!tkui_sdl_app_number_pointer(number, TKUI_SDL_INPUT_EVENT, &event, &consumed));
    window->input.captured = 0;
    number->state.number.hover_part = -1;
    window->size = size;
}

/**
 * @brief Checks the factory, properties, text and actual delivery of the input/Enter.
 * @return 0 on success, otherwise 1; releases the application and checks memory accounting.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    tkui_widget *number, *other;
    SDL_Window **windows;
    SDL_Event event = { 0 };
    SDL_WindowID id;
    int count;
    char text[64];
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    window = tkui_window_create_utf8(app, "SDL NumberBox", 320, 160);
    CHECK(window);
    number = window ? tkui_number_box(window, 2.5) : NULL;
    CHECK(number && tkui_get_kind(number) == TKUI_NUMBER_BOX);
    if (!number)
    {
        tkui_app_destroy(app);
        return 1;
    }
    CHECK(tkui_number_box_get_value(number) == 2.5);
    CHECK(tkui_number_box_set_range(number, 0, 10) == TKUI_OK);
    CHECK(tkui_number_box_set_value(number, 30) == TKUI_OK &&
          tkui_number_box_get_value(number) == 10);
    CHECK(tkui_number_box_set_accepts_expression(number, 1) == TKUI_OK);
    CHECK(tkui_set_text_utf8(number, "2+3") == TKUI_OK && tkui_number_box_get_value(number) == 5);
    CHECK(tkui_get_text_utf8(number, text, sizeof(text)) == 2 && !strcmp(text, "5"));
    CHECK(tkui_number_box_set_validation_mode(number, TKUI_NUMBER_VALIDATION_DISABLED) == TKUI_OK);
    CHECK(tkui_set_text_utf8(number, "wrong") == TKUI_OK && tkui_number_box_get_value(number) == 5);
    CHECK(tkui_get_text_utf8(number, text, sizeof(text)) == 6 && !strcmp(text, "wrong"));
    CHECK(tkui_number_box_set_validation_mode(number, TKUI_NUMBER_VALIDATION_OVERWRITE) == TKUI_OK);
    CHECK(tkui_number_box_set_small_change(number, 0.25) == TKUI_OK);
    CHECK(tkui_number_box_set_large_change(number, 2) == TKUI_OK);
    CHECK(tkui_number_box_get_small_change(number) == 0.25 &&
          tkui_number_box_get_large_change(number) == 2);
    CHECK(tkui_number_box_set_read_only(number, 1) == TKUI_OK &&
          tkui_number_box_get_read_only(number));
    CHECK(tkui_number_box_set_read_only(number, 0) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_number_box_set_spin_button_placement(number, TKUI_NUMBER_SPIN_INLINE) ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_number_box_get_spin_button_placement(number) == TKUI_NUMBER_SPIN_HIDDEN);
    CHECK(tkui_number_box_set_spin_button_placement(number, TKUI_NUMBER_SPIN_INLINE) == TKUI_OK);
    CHECK(tkui_number_box_set_placeholder(number, L"Amount") == TKUI_OK);
    CHECK(tkui_number_box_get_placeholder_utf8(number, text, sizeof(text)) == 7 &&
          !strcmp(text, "Amount"));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_number_box_set_value(number, 9) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_number_box_get_value(number) == 5);
    CHECK(tkui_number_box_clear(number) == TKUI_OK);
    CHECK(tkui_on_event_utf8(number, events, NULL, NULL) == TKUI_OK);
    other = tkui_edit_line_utf8(window, "other");
    CHECK(other);
    tkui_window_show(window);
    frame(app);
    windows = SDL_GetWindows(&count);
    CHECK(windows && count == 1);
    id = windows && count == 1 ? SDL_GetWindowID(windows[0]) : 0;
    if (windows && count == 1)
    {
        /* Wait for Wayland configuration before assigning the logical focus. */
        CHECK(SDL_SyncWindow(windows[0]));
    }
    SDL_free(windows);
    frame(app);
    test_spin_hit(window, number);
    tkui_focus(number);
    CHECK(tkui_has_focus(number));
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = id;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = id;
    event.text.text = "7";
    CHECK(SDL_PushEvent(&event));
    frame(app);
    CHECK(changes == 0 && tkui_core_number_is_empty(tkui_number_box_get_value(number)));
    CHECK(tkui_get_text_utf8(number, text, sizeof(text)) == 2 && !strcmp(text, "7"));
    /* Loss of focus during preedit does not publish an infinite number. */
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_EDITING;
    event.edit.windowID = id;
    event.edit.text = "8";
    event.edit.length = 1;
    CHECK(SDL_PushEvent(&event));
    frame(app);
    tkui_focus(other);
    CHECK(changes == 0 && finished == 0);
    CHECK(tkui_core_number_is_empty(tkui_number_box_get_value(number)));
    tkui_focus(number);
    /* Like other SDL input tests, we confirm the window focus before each key. */
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = id;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&event));
    frame(app);
    if (changes != 1 || finished != 1 || tkui_number_box_get_value(number) != 7)
    {
        fprintf(stderr,
                "changes=%d finished=%d value=%g pending=%d dirty=%d focus=%llu\n",
                changes,
                finished,
                tkui_number_box_get_value(number),
                number->state.edit.pending,
                number->state.number.edit_dirty,
                (unsigned long long)window->input.focused);
    }
    CHECK(changes == 1 && finished == 1 && tkui_number_box_get_value(number) == 7);
    expected_value = 7.25;
    key(app, id, SDLK_UP);
    CHECK(changes == 2 && tkui_number_box_get_value(number) == 7.25);
    expected_value = 7;
    key(app, id, SDLK_DOWN);
    CHECK(changes == 3 && tkui_number_box_get_value(number) == 7);
    expected_value = 9;
    key(app, id, SDLK_PAGEUP);
    CHECK(changes == 4 && tkui_number_box_get_value(number) == 9);
    expected_value = 7;
    key(app, id, SDLK_PAGEDOWN);
    CHECK(changes == 5 && tkui_number_box_get_value(number) == 7);
    CHECK(tkui_number_box_set_read_only(number, 1) == TKUI_OK);
    key(app, id, SDLK_DOWN);
    CHECK(changes == 5 && tkui_number_box_get_value(number) == 7);
    CHECK(tkui_number_box_set_read_only(number, 0) == TKUI_OK);
    CHECK(tkui_number_box_set_value(number, 9.9) == TKUI_OK);
    expected_value = 10;
    key(app, id, SDLK_PAGEUP);
    key(app, id, SDLK_UP);
    CHECK(changes == 6 && tkui_number_box_get_value(number) == 10);
    /* Escape returns the last number without CHANGE/FINISHED and removes pending. */
    CHECK(tkui_edit_model_set(number->edit->model, "bad") == TKUI_OK);
    number->state.number.edit_dirty = number->state.edit.pending = 1;
    key(app, id, SDLK_ESCAPE);
    CHECK(changes == 6 && finished == 1 && !number->state.edit.pending);
    CHECK(tkui_get_text_utf8(number, text, sizeof(text)) == 3 && !strcmp(text, "10"));
    CHECK(tkui_number_box_clear(number) == TKUI_OK);
    expected_value = 0;
    key(app, id, SDLK_DOWN);
    CHECK(changes == 7 && tkui_number_box_get_value(number) == 0);
    expected_value = 0.25;
    wheel(app, id, number, 0.25f);
    wheel(app, id, number, 0.5f);
    CHECK(changes == 7 && tkui_number_box_get_value(number) == 0);
    wheel(app, id, number, 0.25f);
    CHECK(changes == 8 && tkui_number_box_get_value(number) == 0.25);
    expected_value = 0;
    wheel(app, id, number, -1);
    CHECK(changes == 9 && tkui_number_box_get_value(number) == 0);
    wheel(app, id, number, 0.5f);
    tkui_focus(other);
    CHECK(number->state.number.wheel == 0);
    wheel(app, id, number, 1);
    CHECK(changes == 9 && tkui_number_box_get_value(number) == 0);
    tkui_focus(number);
    CHECK(tkui_number_box_set_read_only(number, 1) == TKUI_OK);
    wheel(app, id, number, 1);
    CHECK(changes == 9 && tkui_number_box_get_value(number) == 0);
    CHECK(tkui_number_box_set_read_only(number, 0) == TKUI_OK);
    {
        tkui_core_rect down, up;
        tkui_sdl_app_number_parts(number, &down, &up);
        expected_value = 0.25;
        pointer(app, id, &up, SDL_EVENT_MOUSE_MOTION);
        CHECK(number->state.button_hover_motion[1].target == 255);
        pointer(app, id, &up, SDL_EVENT_MOUSE_BUTTON_DOWN);
        CHECK(window->input.captured == number->state.id);
        pointer(app, id, &up, SDL_EVENT_MOUSE_BUTTON_UP);
        CHECK(changes == 10 && tkui_number_box_get_value(number) == 0.25);
        /* Release on another part cancels the initial press. */
        pointer(app, id, &up, SDL_EVENT_MOUSE_BUTTON_DOWN);
        pointer(app, id, &down, SDL_EVENT_MOUSE_BUTTON_UP);
        CHECK(changes == 10 && tkui_number_box_get_value(number) == 0.25);
        expected_value = 0;
        pointer(app, id, &down, SDL_EVENT_MOUSE_BUTTON_DOWN);
        pointer(app, id, &down, SDL_EVENT_MOUSE_BUTTON_UP);
        CHECK(changes == 11 && tkui_number_box_get_value(number) == 0);
        CHECK(tkui_number_box_set_read_only(number, 1) == TKUI_OK);
        pointer(app, id, &up, SDL_EVENT_MOUSE_BUTTON_DOWN);
        pointer(app, id, &up, SDL_EVENT_MOUSE_BUTTON_UP);
        CHECK(changes == 11 && tkui_number_box_get_value(number) == 0);
        CHECK(tkui_number_box_set_read_only(number, 0) == TKUI_OK);
        /* Hiding removes all four transitions and leaves no button timers. */
        tkui_set_visible(number, 0);
        CHECK(!number->state.button_hover_motion[0].duration &&
              !number->state.button_hover_motion[1].duration &&
              !number->state.button_press_motion[0].duration &&
              !number->state.button_press_motion[1].duration);
        tkui_set_visible(number, 1);
    }
    CHECK(tkui_on_event_utf8(number, close_on_change, window, NULL) == TKUI_OK);
    /* The unfinished commit checks the public commit and the nested commit from CHANGE. */
    CHECK(tkui_edit_model_set(number->edit->model, "8") == TKUI_OK);
    number->state.number.edit_dirty = 1;
    CHECK(tkui_number_box_commit(number) == TKUI_OK);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
