/** @file test_sdl_app_combo_search.c @brief Unicode search and possession of text input of public ComboBox. */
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

static int failures, changes, activated;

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
        fprintf(stderr, "public combo search %d: %s\n", line, SDL_GetError());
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
 * @brief Opens the ComboBox by clicking on its center.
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
          (bounds.left + bounds.right) * 0.5f * width / pixels_x,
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
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Reads the selection and confirmation and if context is present closes the owner.
 * @param event Borrowed public event, not NULL.
 * @param context A window to close or NULL to count.
 * @return Returns nothing; checks for a safe callback after returning the panel handle.
 */
static void changed(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_ACTIVATE)
    {
        ++activated;
    }
    if (event->type == TKUI_CHANGE)
    {
        ++changes;
        CHECK(!event->source->state.app->combo_popup);
        CHECK(tkui_combo_box_get_current_index(event->source) == event->value);
        if (context)
        {
            CHECK(tkui_window_close((tkui_window *)context) == TKUI_OK);
        }
    }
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
 * @brief Checks Unicode search, preedit, keyboard popup selection, and editor focus.
 * @return Zero on success, otherwise one; all resources are released, baseline is checked.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window = app ? tkui_window_create_utf8(app, "Combo search", 320, 200) : NULL;
    tkui_widget *combo = window ? tkui_combo_box(window) : NULL;
    tkui_widget *other = window ? tkui_edit_line_utf8(window, "Next") : NULL;
    SDL_Window *owner, *popup;
    int before;
    CHECK(combo && other);
    if (!combo || !other)
    {
        tkui_app_destroy(app);
        return 1;
    }
    CHECK(tkui_combo_box_add_item_utf8(combo, "Alpha", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_add_item_utf8(combo, "Alpine", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_add_item_utf8(combo, "Beta", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_add_item_utf8(combo, "Жук", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_get_text_search_enabled(combo));
    CHECK(tkui_on_event_utf8(combo, changed, NULL, NULL) == TKUI_OK);
    tkui_window_show(window);
    frame(app);
    owner = native_window(NULL);
    CHECK(owner && SDL_SyncWindow(owner));
    frame(app);
    {
        SDL_Event focus = { 0 };
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        focus.window.windowID = SDL_GetWindowID(owner);
        CHECK(SDL_PushEvent(&focus));
    }
    tkui_focus(combo);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    input(app, owner, "a", 0);
    CHECK(tkui_combo_box_get_current_index(combo) == 1 && changes == 1 && activated == 1);
    input(app, owner, "a", 0);
    CHECK(tkui_combo_box_get_current_index(combo) == 0 && changes == 2 && activated == 2);
    input(app, owner, "ж", 0);
    CHECK(tkui_combo_box_get_current_index(combo) == 3 && changes == 3);
    input(app, owner, "be", 0);
    CHECK(tkui_combo_box_get_current_index(combo) == 2 && changes == 4);
    input(app, owner, "candidate", 1);
    key(app, owner, SDLK_HOME);
    CHECK(tkui_combo_box_get_current_index(combo) == 2 && changes == 4);
    input(app, owner, "al", 0);
    CHECK(tkui_combo_box_get_current_index(combo) == 0 && changes == 5);
    /* Keep desktop pointer movement from replacing the row selected by the search text. */
    SDL_SetEventEnabled(SDL_EVENT_MOUSE_MOTION, false);
    popup = open_popup(combo, owner);
    if (popup)
    {
        CHECK(SDL_TextInputActive(popup) && !SDL_TextInputActive(owner));
        input(app, popup, "be", 0);
        CHECK(tkui_combo_box_get_current_index(combo) == 0 && changes == 5);
        CHECK(app->combo_popup && app->combo_popup->view->selected == 2);
        input(app, popup, "candidate", 1);
        key(app, popup, SDLK_RETURN);
        CHECK(app->combo_popup && changes == 5);
        input(app, popup, "", 1);
        key(app, popup, SDLK_RETURN);
        CHECK(!app->combo_popup && tkui_combo_box_get_current_index(combo) == 2);
        CHECK(changes == 6 && activated == 6);
    }
    CHECK(tkui_combo_box_set_text_search_enabled(combo, 0) == TKUI_OK);
    frame(app);
    CHECK(!SDL_TextInputActive(owner));
    CHECK(!tkui_combo_box_get_text_search_enabled(combo));
    input(app, owner, "ж", 0);
    CHECK(changes == 6);
    popup = open_popup(combo, owner);
    if (popup)
    {
        CHECK(!SDL_TextInputActive(popup));
        CHECK(SDL_SyncWindow(popup));
        frame(app);
        before = app->combo_popup->view->selected;
        input(app, popup, "ж", 0);
        CHECK(app->combo_popup->view->selected == before);
        key(app, popup, SDLK_ESCAPE);
    }
    SDL_SetEventEnabled(SDL_EVENT_MOUSE_MOTION, true);
    CHECK(SDL_SyncWindow(owner));
    frame(app);
    tkui_focus(other);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    CHECK(tkui_combo_box_set_text_search_enabled(combo, 1) == TKUI_OK);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    tkui_focus(combo);
    frame(app);
    CHECK(SDL_TextInputActive(owner));
    before = activated;
    CHECK(tkui_on_event_utf8(combo, changed, window, NULL) == TKUI_OK);
    input(app, owner, "ж", 0);
    CHECK(changes == 7 && activated == before);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
