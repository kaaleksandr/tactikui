/** @file test_sdl_app_combo_popup.c @brief Public ComboBox and its popup lifecycle. */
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
        fprintf(stderr, "public combo popup %d: %s\n", line, SDL_GetError());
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
 * @brief Checks the selection, deselect, public properties, and closure of the owner from CHANGE.
 * @return Zero on success, otherwise one; releases the application and checks for leaks. If the
 *     last commit fails, outputs event counters and owner status.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window = app ? tkui_window_create_utf8(app, "Combo popup", 320, 200) : NULL;
    tkui_widget *combo = window ? tkui_combo_box(window) : NULL;
    tkui_widget *other = window ? tkui_edit_line_utf8(window, "Next") : NULL;
    SDL_Window *owner, *popup;
    int index;
    CHECK(combo && other);
    if (!combo || !other)
    {
        tkui_app_destroy(app);
        return 1;
    }
    for (index = 0; index < 12; ++index)
    {
        CHECK(tkui_combo_box_add_item_utf8(combo, "Choice", NULL) == TKUI_OK);
    }
    CHECK(tkui_combo_box_set_max_visible_items(combo, 3) == TKUI_OK);
    CHECK(tkui_combo_box_set_max_visible_items(combo, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(combo, changed, NULL, NULL) == TKUI_OK);
    tkui_window_show(window);
    frame(app);
    owner = native_window(NULL);
    CHECK(owner && SDL_SyncWindow(owner));
    frame(app);
    tkui_focus(combo);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_combo_box_show_popup(combo) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!app->combo_popup && tkui_combo_box_get_current_index(combo) == 0);
    popup = open_popup(combo, owner);
    if (popup)
    {
        const char *capture =
            SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_COMBO_POPUP_CAPTURE");
        if (capture && *capture)
        {
            /* The snapshot contains the actual pixels of the child window. */
            SDL_Surface *surface = SDL_GetWindowSurface(popup);
            CHECK(surface && SDL_SaveBMP(surface, capture));
        }
        CHECK(tkui_combo_box_show_popup(combo) == TKUI_OK);
        CHECK(native_window(owner) == popup);
        key(app, popup, SDLK_DOWN);
        CHECK(changes == 0 && tkui_combo_box_get_current_index(combo) == 0);
        key(app, popup, SDLK_RETURN);
        CHECK(!app->combo_popup && changes == 1 && activated == 1);
        CHECK(tkui_combo_box_get_current_index(combo) == 1);
    }
    popup = open_popup(combo, owner);
    if (popup)
    {
        key(app, popup, SDLK_END);
        key(app, popup, SDLK_ESCAPE);
        CHECK(!app->combo_popup && changes == 1);
        CHECK(tkui_combo_box_get_current_index(combo) == 1);
    }
    popup = open_popup(combo, owner);
    if (popup)
    {
        key(app, popup, SDLK_TAB);
        CHECK(!app->combo_popup && tkui_has_focus(other));
    }
    popup = open_popup(combo, owner);
    click(app, owner, 4, 180);
    CHECK(!app->combo_popup);
    popup = open_popup(combo, owner);
    CHECK(tkui_combo_box_set_max_visible_items(combo, 4) == TKUI_OK);
    CHECK(!app->combo_popup);
    popup = open_popup(combo, owner);
    CHECK(tkui_combo_box_add_item_utf8(combo, "Added", NULL) == TKUI_OK);
    CHECK(!app->combo_popup);
    popup = open_popup(combo, owner);
    tkui_set_visible(combo, 0);
    CHECK(!app->combo_popup);
    tkui_set_visible(combo, 1);
    popup = open_popup(combo, owner);
    CHECK(tkui_combo_box_hide_popup(combo) == TKUI_OK && !app->combo_popup);
    CHECK(SDL_SyncWindow(owner));
    frame(app);
    tkui_focus(combo);
    key(app, owner, SDLK_F4);
    CHECK(app->combo_popup);
    if (app->combo_popup)
    {
        key(app, native_window(owner), SDLK_F4);
        CHECK(!app->combo_popup);
    }
    /* Different popup owners use the same queue, but only one active panel. */
    {
        tkui_widget *menu = tkui_menu(window);
        tkui_widget *number = tkui_number_box(window, 5);
        tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
        item.text = "Command";
        CHECK(menu && number);
        CHECK(tkui_menu_add_item_utf8(menu, -1, &item) == 0);
        CHECK(tkui_number_box_set_spin_button_placement(number, TKUI_NUMBER_SPIN_COMPACT) ==
              TKUI_OK);
        frame(app);
        CHECK(tkui_combo_box_show_popup(combo) == TKUI_OK && app->combo_popup);
        CHECK(tkui_menu_show(menu, combo) == TKUI_OK);
        CHECK(!app->combo_popup && tkui_menu_is_open(menu));
        CHECK(tkui_combo_box_show_popup(combo) == TKUI_OK);
        CHECK(app->combo_popup && !tkui_menu_is_open(menu));
        tkui_focus(number);
        tkui_sdl_app_dispatch_begin(app);
        CHECK(tkui_sdl_app_number_popup_open(number) == TKUI_OK);
        CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
        CHECK(app->number_popup && !app->combo_popup);
        CHECK(tkui_combo_box_show_popup(combo) == TKUI_OK);
        CHECK(app->combo_popup && !app->number_popup);
        tkui_set_enabled(combo, 0);
        CHECK(!app->combo_popup);
        tkui_set_enabled(combo, 1);
    }
    popup = open_popup(combo, owner);
    CHECK(tkui_on_event_utf8(combo, changed, window, NULL) == TKUI_OK);
    if (popup)
    {
        /* End selects another item regardless of the hover received when the panel is expanded. */
        key(app, popup, SDLK_END);
        key(app, popup, SDLK_RETURN);
        if (changes != 2 || activated != 1 || app->combo_popup)
        {
            /* We distinguish the loss of popup command and the delivery of ACTIVATE after removal of owner. */
            fprintf(stderr,
                    "final combo: changes=%d activated=%d popup=%d owner_dead=%d\n",
                    changes,
                    activated,
                    app->combo_popup != NULL,
                    window->state.dead);
        }
        CHECK(changes == 2 && activated == 1 && !app->combo_popup);
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
