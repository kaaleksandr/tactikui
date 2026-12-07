/** @file test_sdl_app_number_popup.c @brief Public COMPACT NumberBox and its popup lifecycle. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_number_internal.h"
#include "../../src/platform/tkui_sdl_number_panel.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <tactik/tkui_utf8.h>
#include <stdio.h>
#include <string.h>

static int failures, changes, finished;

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
        fprintf(stderr, "public number popup %d: %s\n", line, SDL_GetError());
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
 * @brief Opens a popup with a real click on the compact part of the number field.
 * @param number A live placed field COMPACT, not NULL.
 * @param owner Live real owner window, not NULL.
 * @return Borrowed popup window or NULL on error; error is taken into account by the test.
 */
static SDL_Window *open_popup(tkui_widget *number, SDL_Window *owner)
{
    tkui_core_rect down, up;
    int width, height, pixels_x, pixels_y;
    SDL_Window *popup;
    tkui_focus(number);
    CHECK(SDL_GetWindowSize(owner, &width, &height));
    CHECK(SDL_GetWindowSizeInPixels(owner, &pixels_x, &pixels_y));
    tkui_sdl_app_number_parts(number, &down, &up);
    click(number->state.app,
          owner,
          (up.left + up.right) * 0.5f * width / pixels_x,
          (up.top + up.bottom) * 0.5f * height / pixels_y);
    CHECK(number->state.app->number_active == number);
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
 * @brief Counts the numerical changes and if context is present closes the owner.
 * @param event Borrowed public event, not NULL.
 * @param context A window to close or NULL to count.
 * @return Returns nothing; checks for a safe callback after returning the panel handle.
 */
static void changed(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_EDITING_FINISHED)
    {
        ++finished;
    }
    if (event->type == TKUI_CHANGE)
    {
        ++changes;
        if (context)
        {
            CHECK(tkui_window_close((tkui_window *)context) == TKUI_OK);
        }
    }
}

/**
 * @brief Checks the COMPACT API, directs, cancels and closes the owner from a numeric event.
 * @return 0 on success, otherwise 1; releases the entire application and checks the memory baseline.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window = app ? tkui_window_create_utf8(app, "Number compact", 320, 200) : NULL;
    tkui_widget *number = window ? tkui_number_box(window, 5) : NULL;
    tkui_widget *other = window ? tkui_edit_line_utf8(window, "Next field") : NULL;
    SDL_Window *owner, *popup;
    int width, height;
    CHECK(number && other);
    if (!number || !other)
    {
        tkui_app_destroy(app);
        return 1;
    }
    CHECK(tkui_number_box_set_range(number, 0, 6) == TKUI_OK);
    CHECK(tkui_number_box_set_spin_button_placement(number, TKUI_NUMBER_SPIN_COMPACT) == TKUI_OK);
    CHECK(tkui_on_event_utf8(number, changed, NULL, NULL) == TKUI_OK);
    tkui_window_show(window);
    frame(app);
    owner = native_window(NULL);
    CHECK(owner && SDL_SyncWindow(owner));
    frame(app);
    {
        SDL_Event composition = { 0 };
        tkui_focus(number);
        composition.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        composition.window.windowID = SDL_GetWindowID(owner);
        CHECK(SDL_PushEvent(&composition));
        memset(&composition, 0, sizeof(composition));
        composition.type = SDL_EVENT_TEXT_EDITING;
        composition.edit.windowID = SDL_GetWindowID(owner);
        composition.edit.text = "8";
        composition.edit.length = 1;
        CHECK(SDL_PushEvent(&composition));
        frame(app);
        tkui_sdl_app_dispatch_begin(app);
        CHECK(tkui_sdl_app_number_step(number, 1, 0) == TKUI_OK);
        CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
        CHECK(tkui_number_box_get_value(number) == 5 && changes == 0);
        CHECK(tkui_number_box_set_value(number, 5) == TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_app_number_popup_open(number) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
    CHECK(!app->number_popup);
    popup = open_popup(number, owner);
    if (popup)
    {
        const char *capture =
            SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_NUMBER_POPUP_CAPTURE");
        if (capture && *capture)
        {
            /* The explicitly requested snapshot shows the actual pixels of the child window. */
            SDL_Surface *surface = SDL_GetWindowSurface(popup);
            CHECK(surface && SDL_SaveBMP(surface, capture));
        }
        CHECK(SDL_GetWindowSize(popup, &width, &height));
        click(app, popup, width * 0.5f, height * 0.25f);
        CHECK(changes == 1 && tkui_number_box_get_value(number) == 6 && app->number_popup);
        if (app->number_popup)
        {
            key(app, popup, SDLK_UP);
            CHECK(changes == 1 && tkui_number_box_get_value(number) == 6);
            key(app, popup, SDLK_PAGEDOWN);
            CHECK(changes == 2 && tkui_number_box_get_value(number) == 0);
            key(app, popup, SDLK_ESCAPE);
            CHECK(!app->number_popup && !app->number_active);
        }
    }
    /* Enter from the popup confirms the editor, and Tab continues normal navigation. */
    CHECK(tkui_edit_model_set(number->edit->model, "0") == TKUI_OK);
    number->state.number.edit_dirty = number->state.edit.pending = 1;
    popup = open_popup(number, owner);
    if (popup)
    {
        key(app, popup, SDLK_RETURN);
        CHECK(!app->number_popup && finished == 1 && changes == 2);
    }
    popup = open_popup(number, owner);
    if (popup)
    {
        key(app, popup, SDLK_TAB);
        CHECK(!app->number_popup && tkui_has_focus(other));
    }
    popup = open_popup(number, owner);
    click(app, owner, 4, 180);
    CHECK(!app->number_popup);
    popup = open_popup(number, owner);
    CHECK(tkui_number_box_set_read_only(number, 1) == TKUI_OK);
    CHECK(!app->number_popup);
    CHECK(tkui_number_box_set_read_only(number, 0) == TKUI_OK);
    popup = open_popup(number, owner);
    tkui_set_visible(number, 0);
    CHECK(!app->number_popup);
    tkui_set_visible(number, 1);
    popup = open_popup(number, owner);
    CHECK(tkui_on_event_utf8(number, changed, window, NULL) == TKUI_OK);
    if (popup)
    {
        key(app, popup, SDLK_UP);
        CHECK(changes == 3 && !app->number_popup);
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
