/** @file test_sdl_app_combo_edit.c @brief Unicode search and possession of text input of public ComboBox. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_combo_internal.h"
#include "../../src/platform/tkui_sdl_combo_panel.h"
#include "../../src/platform/tkui_sdl_app_number_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <tactik/tkui_utf8.h>
#include <stdio.h>
#include <string.h>

static int failures, changes, activated, submitted, finished, mode;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The test line number.
 * @return Returns nothing; outputs an SDK error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "public combo edit %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Performs one public loop, keeping the window and popup between calls.
 * @param app A non-null, live application.
 * @return Returns nothing; SDL QUIT terminates run without destroying the window.
 */
static void frame(tkui_app *app)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Checks the border of text and arrows at two pixels per SDL coordinate unit.
 * @param window The owner window without active capture, not NULL.
 * @param combo A placed editable ComboBox, not NULL.
 * @return Returns nothing, after checking restores the size and state of the gesture.
 */
static void test_arrow_hit(tkui_window *window, tkui_widget *combo)
{
    tkui_sdl_size size = window->size;
    tkui_core_rect bounds = combo->state.layout_bounds;
    int edge = bounds.right - tkui_sdl_app_px(window, 28);
    tkui_sdl_event event = { 0 };
    window->size.pixel_width = 2 * size.width;
    window->size.pixel_height = 2 * size.height;
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.clicks = 2;
    event.y = (bounds.top + bounds.bottom) * 0.25f;
    event.x = edge * 0.5f;
    CHECK(tkui_sdl_app_combo_notify(combo, TKUI_SDL_INPUT_EVENT, &event, window) == 0);
    CHECK(combo->edit->combo_arrow_pressed);
    event.x = (edge - 1) * 0.5f;
    CHECK(tkui_sdl_app_combo_notify(combo, TKUI_SDL_INPUT_EVENT, &event, window) == -1);
    CHECK(!combo->edit->combo_arrow_pressed);
    /* A captured text gesture continues to receive movements above the arrow itself. */
    window->input.captured = combo->state.id;
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = edge * 0.5f;
    CHECK(tkui_sdl_app_combo_notify(combo, TKUI_SDL_INPUT_EVENT, &event, window) == -1);
    window->input.captured = 0;
    combo->state.pressed = 0;
    window->size = size;
}

/**
 * @brief Finds the only SDL window with the given parent.
 * @param parent Borrowed owner or NULL for the top window.
 * @return Borrowed window or NULL if not/ambiguous.
 */
static SDL_Window *native_window(SDL_Window *parent)
{
    int count, index, found = 0;
    SDL_Window **windows = SDL_GetWindows(&count), *result = NULL;
    for (index = 0; windows && index < count; ++index)
    {
        if (SDL_GetWindowParent(windows[index]) == parent)
        {
            result = windows[index];
            ++found;
        }
    }
    SDL_free(windows);
    return found == 1 ? result : NULL;
}

/**
 * @brief Returns a completed click in the coordinates of the selected SDL window.
 * @param app A non-null, live application.
 * @param native Live owner/popup window, not NULL.
 * @param x Horizontal coordinate in SDL units.
 * @param y Vertical coordinate in SDL units.
 * @return Returns nothing; callbacks may close the window after returning an event.
 */
static void click(tkui_app *app, SDL_Window *native, float x, float y)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = SDL_GetWindowID(native);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = x;
    event.button.y = y;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Opens the editable ComboBox with a real click on the arrow.
 * @param combo A live placed field, not NULL.
 * @param owner Borrowed SDL window, not NULL.
 * @return Borrowed panel or NULL; absence is counted as an error.
 */
static SDL_Window *open_popup(tkui_widget *combo, SDL_Window *owner)
{
    tkui_core_rect bounds = combo->state.layout_bounds;
    int width, height, pixels_x, pixels_y;
    SDL_Window *popup;
    tkui_focus(combo);
    CHECK(SDL_GetWindowSize(owner, &width, &height));
    CHECK(SDL_GetWindowSizeInPixels(owner, &pixels_x, &pixels_y));
    click(combo->state.app,
          owner,
          (bounds.right - 8.0f) * width / pixels_x,
          (bounds.top + bounds.bottom) * 0.5f * height / pixels_y);
    CHECK(combo->state.app->combo_active == combo);
    popup = native_window(owner);
    CHECK(popup);
    return popup;
}

/**
 * @brief Passes the popup command key through the real queue.
 * @param app A non-null, live application.
 * @param native Live popup window, not NULL.
 * @param key SDL command key.
 * @return Returns nothing; after Escape native is no longer used.
 */
static void key(tkui_app *app, SDL_Window *native, SDL_Keycode key)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(native);
    event.key.key = key;
    event.key.mod = (key == SDLK_A || key == SDLK_Z) ? SDL_KMOD_CTRL : SDL_KMOD_NONE;
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Deliver TEXT or COMPOSITION through the current SDL queue.
 * @param app A non-null, live application.
 * @param native Live owner/popup window, not NULL.
 * @param text Borrowing UTF-8, live before the event is processed, is not NULL.
 * @param composition A non-zero value sends preedit, zero commit text.
 * @return Returns nothing; callbacks may close the window.
 */
static void input(tkui_app *app, SDL_Window *native, const char *text, int composition)
{
    SDL_Event event = { 0 };
    if (composition)
    {
        event.type = SDL_EVENT_TEXT_EDITING;
        event.edit.windowID = SDL_GetWindowID(native);
        event.edit.text = text;
        event.edit.length = 0;
    }
    else
    {
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = SDL_GetWindowID(native);
        event.text.text = text;
    }
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Manages the commit and checks the published value from callbacks.
 * @param event Borrowed snapshot, not NULL.
 * @param context Live window owner, not NULL.
 * @return Returns nothing; the mode can undo, overwrite, or close the window.
 */
static void events(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        ++changes;
    }
    if (event->type == TKUI_ACTIVATE)
    {
        ++activated;
    }
    if (event->type == TKUI_EDITING_FINISHED)
    {
        ++finished;
    }
    if (event->type == TKUI_VALIDATING && mode == 5)
    {
        event->cancel = 1;
    }
    if (event->type == TKUI_TEXT_SUBMITTED)
    {
        ++submitted;
        if (mode == 1)
        {
            event->cancel = 1;
        }
        if (mode == 2 || mode == 3)
        {
            CHECK(tkui_set_text_utf8(event->source, mode == 2 ? "accepted" : "superseded") ==
                  TKUI_OK);
            event->handled = mode == 2;
        }
        if (mode == 4)
        {
            CHECK(tkui_window_close((tkui_window *)context) == TKUI_OK);
        }
    }
}

/**
 * @brief Replaces the entire string with real Ctrl+A and TEXT without a software setter.
 * @param app A non-null, live application.
 * @param owner A live window, not NULL.
 * @param text Borrowed UTF-8 until the end of the queue, not NULL.
 * @return Returns nothing; checks the accessibility of text input.
 */
static void type(tkui_app *app, SDL_Window *owner, const char *text)
{
    key(app, owner, SDLK_A);
    input(app, owner, text, 0);
}

/**
 * @brief Checks the public UTF-8 getter and reports both strings on a mismatch.
 * @param widget A live ComboBox, not NULL.
 * @param expected Expected short UTF-8 string, not NULL.
 * @return Returns nothing; error is treated without NDEBUG.
 */
static void text_is(tkui_widget *widget, const char *expected)
{
    char text[128] = { 0 };
    size_t bytes = tkui_get_text_utf8(widget, text, sizeof(text));
    if (bytes != strlen(expected) + 1 || strcmp(text, expected))
    {
        fprintf(stderr, "Expected \"%s\", got \"%s\" (%zu bytes)\n", expected, text, bytes);
        ++failures;
    }
}

/**
 * @brief Toggles the list mode when checking for an empty value.
 * @param event A borrowed list event, not NULL, lives until returned.
 * @param context Not used, NULL is allowed.
 * @return Returns nothing; the next validation call will start in the new mode.
 */
static void toggle_editing_on_validation(tkui_event_utf8 *event, void *context)
{
    (void)context;
    if (event->type == TKUI_VALIDATING)
    {
        int editable = tkui_combo_box_get_editable(event->source);
        CHECK(tkui_combo_box_set_editable(event->source, !editable) == TKUI_OK);
    }
}

/**
 * @brief Checks the rules of an empty ComboBox when changing mode, memory failure, and cancel.
 * @param window The visible window of the test form, not NULL, ownership remains with the application.
 * @param combo Borrowed empty window list in selection mode, not NULL.
 * @return Returns nothing; removes the rules and restores the list handler.
 */
static void test_validation_modes(tkui_window *window, tkui_widget *combo)
{
    tkui_text_validation_rules rules;
    tkui_widget *invalid = combo;
    char message[32] = { 0 };

    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    CHECK(tkui_set_text_validation_rules(combo, &rules) == TKUI_OK);
    CHECK(tkui_on_event_utf8(combo, NULL, NULL, NULL) == TKUI_OK);
    CHECK(tkui_validate(combo) == TKUI_OK);
    CHECK(tkui_validate_form(window, &invalid) == TKUI_OK);
    CHECK(!invalid && !tkui_has_validation_error(combo));

    /* The current call started in selection mode, the next one is already checking blank text. */
    CHECK(tkui_on_event_utf8(combo, toggle_editing_on_validation, NULL, NULL) == TKUI_OK);
    CHECK(tkui_validate(combo) == TKUI_OK);
    CHECK(tkui_combo_box_get_editable(combo));
    CHECK(tkui_validate(combo) == TKUI_ERROR_VALIDATION);
    CHECK(!tkui_combo_box_get_editable(combo));
    CHECK(tkui_get_text_validation_error(combo) == TKUI_TEXT_VALIDATION_ERROR_NONE);
    CHECK(!tkui_has_validation_error(combo));

    CHECK(tkui_on_event_utf8(combo, events, window, NULL) == TKUI_OK);
    CHECK(tkui_combo_box_set_editable(combo, 1) == TKUI_OK);
    CHECK(tkui_validate_form(window, &invalid) == TKUI_ERROR_VALIDATION);
    CHECK(invalid == combo);
    CHECK(tkui_get_text_validation_error(combo) == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);

    /* Until the new regime is published, the preparation error leaves the previous result. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_combo_box_set_editable(combo, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_combo_box_get_editable(combo));
    CHECK(tkui_get_text_validation_error(combo) == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);

    /* In the selection mode, only the built-in error is hidden, the manual message remains. */
    CHECK(tkui_set_validation_error_utf8(combo, "manual") == TKUI_OK);
    CHECK(tkui_combo_box_set_editable(combo, 0) == TKUI_OK);
    CHECK(tkui_get_text_validation_error(combo) == TKUI_TEXT_VALIDATION_ERROR_NONE);
    CHECK(tkui_has_validation_error(combo));
    CHECK(tkui_get_validation_error_utf8(combo, message, sizeof(message)) == sizeof("manual"));
    CHECK(strcmp(message, "manual") == 0);
    CHECK(tkui_validate_form(window, &invalid) == TKUI_ERROR_VALIDATION);
    CHECK(invalid == combo);
    CHECK(tkui_set_validation_error_utf8(combo, NULL) == TKUI_OK);
    CHECK(!tkui_has_validation_error(combo));

    /* The handler can reject the selection even without active built-in rules. */
    mode = 5;
    CHECK(tkui_validate(combo) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_has_validation_error(combo));
    CHECK(tkui_get_text_validation_error(combo) == TKUI_TEXT_VALIDATION_ERROR_NONE);
    CHECK(tkui_combo_box_set_editable(combo, 1) == TKUI_OK);
    CHECK(tkui_combo_box_set_editable(combo, 0) == TKUI_OK);
    CHECK(tkui_has_validation_error(combo));
    mode = 0;
    CHECK(tkui_validate(combo) == TKUI_OK);
    CHECK(!tkui_has_validation_error(combo));
    CHECK(tkui_get_text_validation_rules(combo, &rules) == TKUI_OK);
    CHECK(rules.required);
    CHECK(tkui_set_text_validation_rules(combo, NULL) == TKUI_OK);
}

/**
 * @brief Checks editing, IME, keyboard popup selection, insertion policies, and ComboBox rules.
 * @return Zero on success, otherwise one; releases the application and checks for leaks.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window = app ? tkui_window_create_utf8(app, "Editable combo", 320, 200) : NULL;
    tkui_widget *combo = window ? tkui_combo_box(window) : NULL;
    tkui_widget *other = window ? tkui_edit_line_utf8(window, "Next") : NULL;
    SDL_Window *owner, *popup;
    int before, before_finished;
    tkui_layout layout = tkui_layout_default();
    CHECK(combo && other);
    if (!combo || !other)
    {
        tkui_app_destroy(app);
        return 1;
    }
    layout.width = TKUI_FILL;
    layout.height = 28;
    CHECK(tkui_set_layout(combo, &layout) == TKUI_OK);
    CHECK(tkui_combo_box_add_item_utf8(combo, "Alpha", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_add_item_utf8(combo, "Beta", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_set_editable(combo, 1) == TKUI_OK);
    CHECK(tkui_combo_box_get_editable(combo));
    CHECK(tkui_on_event_utf8(combo, events, window, NULL) == TKUI_OK);
    tkui_window_show(window);
    frame(app);
    owner = native_window(NULL);
    CHECK(owner && SDL_SyncWindow(owner));
    frame(app);
    test_arrow_hit(window, combo);
    {
        SDL_Event focus = { 0 };
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        focus.window.windowID = SDL_GetWindowID(owner);
        CHECK(SDL_PushEvent(&focus));
    }
    tkui_focus(combo);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    CHECK(tkui_combo_box_show_popup(combo) == TKUI_OK);
    CHECK(tkui_combo_box_hide_popup(combo) == TKUI_OK);
    CHECK(!combo->edit->focused);
    CHECK(SDL_SyncWindow(owner));
    frame(app);
    {
        /* Mapping/closing popups may delay the return of keyboard focus in Wayland. */
        SDL_Event focus = { 0 };
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        focus.window.windowID = SDL_GetWindowID(owner);
        CHECK(SDL_PushEvent(&focus));
    }
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    {
        size_t anchor, caret;
        CHECK(tkui_combo_box_get_completion(combo) == TKUI_COMBO_COMPLETION_NONE);
        CHECK(tkui_combo_box_set_completion(combo, TKUI_COMBO_COMPLETION_INLINE) == TKUI_OK);
        CHECK(tkui_combo_box_set_completion(combo, (tkui_combo_completion)99) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(tkui_combo_box_get_completion(combo) == TKUI_COMBO_COMPLETION_INLINE);
        before = changes;
        type(app, owner, "aL");
        text_is(combo, "aLpha");
        CHECK(changes == before + 1);
        CHECK(tkui_edit_model_selection(combo->edit->model, &anchor, &caret) == TKUI_OK &&
              anchor == 2 && caret == 5);
        key(app, owner, SDLK_ESCAPE);
        text_is(combo, "aL");
        key(app, owner, SDLK_Z);
        text_is(combo, "aLpha");
        type(app, owner, "aL");
        input(app, owner, "x", 0);
        text_is(combo, "aLx");
        type(app, owner, "a");
        key(app, owner, SDLK_Z);
        text_is(combo, "a");
        /* The track confirmation text should not automatically get the selected tail. */
        key(app, owner, SDLK_A);
        input(app, owner, "a", 1);
        input(app, owner, "", 1);
        input(app, owner, "a", 0);
        text_is(combo, "a");
        key(app, owner, SDLK_A);
        input(app, owner, "a", 1);
        input(app, owner, "a", 0);
        text_is(combo, "a");
        type(app, owner, "aL");
        key(app, owner, SDLK_RETURN);
        text_is(combo, "Alpha");
        CHECK(tkui_combo_box_get_current_index(combo) == 0);
        CHECK(activated == 1 && finished == 1 && submitted == 0);
        activated = finished = 0;
        type(app, owner, "aL");
        CHECK(tkui_combo_box_set_completion(combo, TKUI_COMBO_COMPLETION_NONE) == TKUI_OK);
        text_is(combo, "aLpha");
        type(app, owner, "aL");
        text_is(combo, "aL");
    }
    CHECK(tkui_set_text_utf8(combo, "free") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(combo, "allocation failure") == TKUI_ERROR_MEMORY);
    CHECK(tkui_combo_box_set_editable(combo, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    text_is(combo, "free");
    CHECK(tkui_combo_box_get_editable(combo));
    CHECK(tkui_combo_box_set_text_search_enabled(combo, 0) == TKUI_OK);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    type(app, owner, "new");
    text_is(combo, "new");
    CHECK(combo->state.combo.edit_dirty);
    key(app, owner, SDLK_RETURN);
    CHECK(submitted == 1 && activated == 1 && finished == 1);
    CHECK(!combo->state.combo.edit_dirty && tkui_combo_box_get_current_index(combo) == -1);
    CHECK(tkui_combo_box_set_insert_policy(combo, TKUI_COMBO_INSERT_BOTTOM) == TKUI_OK);
    CHECK(tkui_combo_box_get_insert_policy(combo) == TKUI_COMBO_INSERT_BOTTOM);
    type(app, owner, "item");
    key(app, owner, SDLK_RETURN);
    CHECK(tkui_combo_box_count(combo) == 3 && tkui_combo_box_get_current_index(combo) == 2);
    CHECK(submitted == 2 && activated == 2 && finished == 2);
    type(app, owner, "alpha");
    key(app, owner, SDLK_RETURN);
    text_is(combo, "Alpha");
    CHECK(submitted == 2 && activated == 3 && finished == 3);
    type(app, owner, "discard");
    key(app, owner, SDLK_ESCAPE);
    text_is(combo, "Alpha");
    mode = 1;
    type(app, owner, "cancel");
    key(app, owner, SDLK_RETURN);
    text_is(combo, "Alpha");
    CHECK(activated == 3 && finished == 3 && !combo->state.combo.edit_dirty);
    mode = 2;
    type(app, owner, "handled");
    key(app, owner, SDLK_RETURN);
    text_is(combo, "accepted");
    CHECK(activated == 3 && finished == 4 && tkui_combo_box_count(combo) == 3);
    mode = 3;
    type(app, owner, "stale");
    key(app, owner, SDLK_RETURN);
    text_is(combo, "superseded");
    CHECK(activated == 3 && finished == 4);
    mode = 5;
    type(app, owner, "invalid");
    key(app, owner, SDLK_RETURN);
    text_is(combo, "invalid");
    CHECK(combo->state.combo.edit_dirty && activated == 3);
    mode = 0;
    key(app, owner, SDLK_ESCAPE);
    text_is(combo, "superseded");
    {
        tkui_text_validation_rules rules;
        tkui_text_validation_rules_init(&rules);
        rules.required = 1;
        CHECK(tkui_set_text_validation_rules(combo, &rules) == TKUI_OK);
        before = activated;
        key(app, owner, SDLK_A);
        key(app, owner, SDLK_BACKSPACE);
        key(app, owner, SDLK_RETURN);
        CHECK(combo->state.combo.edit_dirty && activated == before);
        CHECK(tkui_set_text_validation_rules(combo, NULL) == TKUI_OK);
        key(app, owner, SDLK_ESCAPE);
        text_is(combo, "superseded");
    }
    /* A native mouse move over the popup would select the row under the desktop cursor. */
    SDL_SetEventEnabled(SDL_EVENT_MOUSE_MOTION, false);
    popup = open_popup(combo, owner);
    if (popup)
    {
        key(app, popup, SDLK_HOME);
        key(app, popup, SDLK_RETURN);
        text_is(combo, "Alpha");
    }
    SDL_SetEventEnabled(SDL_EVENT_MOUSE_MOTION, true);
    CHECK(SDL_SyncWindow(owner));
    frame(app);
    tkui_focus(combo);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    type(app, owner, "tab submit");
    before = activated;
    before_finished = finished;
    key(app, owner, SDLK_TAB);
    CHECK(tkui_has_focus(other) && activated == before + 1 && finished == before_finished + 1);
    CHECK(tkui_set_text_utf8(combo, "discard free value") == TKUI_OK);
    CHECK(tkui_combo_box_set_editable(combo, 0) == TKUI_OK);
    CHECK(!tkui_combo_box_get_editable(combo));
    text_is(combo, "");
    test_validation_modes(window, combo);
    CHECK(tkui_combo_box_set_editable(combo, 1) == TKUI_OK);
    tkui_focus(combo);
    frame(app);
    mode = 4;
    type(app, owner, "close");
    before = activated;
    key(app, owner, SDLK_RETURN);
    CHECK(activated == before);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
