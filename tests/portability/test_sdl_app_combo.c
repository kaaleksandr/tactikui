/** @file test_sdl_app_combo.c @brief Public SDL model ComboBox, keys and lifetime callbacks. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures, changes, activated;
static tkui_window *close_on_change;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The source string of the condition.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL combo: %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the tested condition exactly once. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks the published selection in CHANGE and closes the window when requested.
 * @param event Borrowed snapshot, not NULL.
 * @param context Unused. May be NULL.
 * @return Returns nothing; the closure is checked by the external dispatch guard.
 */
static void events(tkui_event_utf8 *event, void *context)
{
    (void)context;
    if (event->type == TKUI_ACTIVATE)
    {
        ++activated;
        CHECK(tkui_combo_box_get_current_index(event->source) == event->value);
    }
    if (event->type == TKUI_CHANGE)
    {
        ++changes;
        CHECK(tkui_combo_box_get_current_index(event->source) == event->value);
        if (close_on_change)
        {
            tkui_window *window = close_on_change;
            close_on_change = NULL;
            CHECK(tkui_window_close(window) == TKUI_OK);
        }
    }
}

/**
 * @brief Performs one run until the current SDL quit, keeping the window.
 * @param app A non-null, live application.
 * @return Returns nothing; checks for successful completion of the loop.
 */
static void frame(tkui_app *app)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Deliver the command key through the actual SDL queue.
 * @param app A non-null, live application.
 * @param id The ID of the live SDL window.
 * @param code SDL key code.
 * @return Returns nothing; runs a public loop.
 */
static void key(tkui_app *app, SDL_WindowID id, SDL_Keycode code)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = id;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = code;
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Deliver a fraction wheel over the real ComboBox area.
 * @param app A non-null, live application.
 * @param id The ID of the live SDL window.
 * @param combo A live field with calculated geometry, not NULL.
 * @param delta Vertical offset in SDL steps.
 * @return Returns nothing; checks the queue and public loop.
 */
static void wheel(tkui_app *app, SDL_WindowID id, tkui_widget *combo, float delta)
{
    SDL_Event event = { 0 };
    SDL_Window *native = SDL_GetWindowFromID(id);
    int width, height, pixels_x, pixels_y;
    CHECK(SDL_GetWindowSize(native, &width, &height));
    CHECK(SDL_GetWindowSizeInPixels(native, &pixels_x, &pixels_y));
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = id;
    event.wheel.y = delta;
    event.wheel.mouse_x = (combo->state.layout_bounds.left + 2.0f) * width / pixels_x;
    event.wheel.mouse_y = (combo->state.layout_bounds.top + 2.0f) * height / pixels_y;
    CHECK(SDL_PushEvent(&event));
    frame(app);
}

/**
 * @brief Checks properties, Unicode, OOM, drawing, keys and fraction wheel.
 * @return Zero on success, one on failure; releases the application and checks for leaks.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    tkui_widget *combo, *other;
    tkui_layout layout = tkui_layout_default();
    SDL_Window **windows;
    SDL_WindowID id;
    int count, previous;
    char text[64] = "sentinel";
    wchar_t wide[64];
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    window = tkui_window_create_utf8(app, "SDL ComboBox", 360, 180);
    combo = window ? tkui_combo_box(window) : NULL;
    CHECK(combo && tkui_get_kind(combo) == TKUI_COMBO_BOX);
    if (!combo)
    {
        tkui_app_destroy(app);
        return 1;
    }
    layout.width = TKUI_FILL;
    layout.height = 28;
    CHECK(tkui_set_layout(combo, &layout) == TKUI_OK);
    CHECK(tkui_combo_box_count(combo) == 0 && tkui_combo_box_get_current_index(combo) == -1);
    CHECK(!tkui_combo_box_get_editable(combo) && tkui_combo_box_get_max_visible_items(combo) == 10);
    CHECK(tkui_on_event_utf8(combo, events, NULL, NULL) == TKUI_OK);
    CHECK(tkui_combo_box_set_placeholder(combo, L"Choice") == TKUI_OK);
    CHECK(tkui_combo_box_get_placeholder_utf8(combo, text, sizeof(text)) == 7 &&
          !strcmp(text, "Choice"));
    CHECK(tkui_combo_box_add_item_utf8(combo, "Alpha", &count) == TKUI_OK && changes == 1);
    CHECK(tkui_combo_box_add_item(combo, L"Beta", NULL) == TKUI_OK && changes == 1);
    CHECK(tkui_combo_box_insert_item_utf8(combo, 0, "\xd0\x96\xf0\x9f\x9a\x80", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_get_current_index(combo) == 1 && changes == 2);
    CHECK(tkui_combo_box_get_item_data(combo, 1) == &count);
    CHECK(tkui_combo_box_set_item_data(combo, 1, app) == TKUI_OK &&
          tkui_combo_box_get_item_data(combo, 1) == app);
    CHECK(tkui_combo_box_find_text(combo, L"Beta") == 2 &&
          tkui_combo_box_find_text_utf8(combo, "beta") == -1);
    CHECK(tkui_combo_box_get_item_text_utf8(combo, 0, text, sizeof(text)) == 7 &&
          !strcmp(text, "\xd0\x96\xf0\x9f\x9a\x80"));
    CHECK(tkui_combo_box_get_item_text(combo, 2, wide, 64) == 5 && !wcscmp(wide, L"Beta"));
    memcpy(text, "sentinel", sizeof("sentinel"));
    CHECK(tkui_combo_box_get_item_text_utf8(combo, 1, text, 1) == 6 && !strcmp(text, "sentinel"));
    CHECK(tkui_set_text_utf8(combo, "missing") == TKUI_ERROR_ARGUMENT &&
          tkui_combo_box_get_current_index(combo) == 1);
    CHECK(tkui_set_text(combo, L"Beta") == TKUI_OK && tkui_combo_box_get_current_index(combo) == 2);
    CHECK(tkui_combo_box_set_item_text(combo, 2, L"Gamma") == TKUI_OK);
    CHECK(tkui_get_text_utf8(combo, text, sizeof(text)) == 6 && !strcmp(text, "Gamma"));
    previous = changes;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_combo_box_insert_item_utf8(combo, 0, "new", NULL) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_combo_box_count(combo) == 3 && tkui_combo_box_get_current_index(combo) == 2 &&
          changes == previous);
    CHECK(tkui_combo_box_set_current_index(combo, 3) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_combo_box_set_item_text_utf8(combo, 0, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    other = tkui_edit_line_utf8(window, "Tab target");
    CHECK(other);
    tkui_window_show(window);
    frame(app);
    windows = SDL_GetWindows(&count);
    CHECK(windows && count == 1);
    id = windows && count == 1 ? SDL_GetWindowID(windows[0]) : 0;
    if (windows && count == 1)
    {
        CHECK(SDL_SyncWindow(windows[0]));
    }
    SDL_free(windows);
    frame(app);
    tkui_focus(combo);
    key(app, id, SDLK_HOME);
    CHECK(tkui_combo_box_get_current_index(combo) == 0);
    key(app, id, SDLK_DOWN);
    CHECK(tkui_combo_box_get_current_index(combo) == 1);
    key(app, id, SDLK_END);
    CHECK(tkui_combo_box_get_current_index(combo) == 2);
    key(app, id, SDLK_UP);
    CHECK(tkui_combo_box_get_current_index(combo) == 1);
    CHECK(activated == 4);
    key(app, id, SDLK_TAB);
    CHECK(tkui_has_focus(other));
    /* The wheel over the list works even when the focus is on the neighboring field, without catching the focus. */
    previous = changes;
    wheel(app, id, combo, 0.5f);
    CHECK(tkui_combo_box_get_current_index(combo) == 1 && changes == previous);
    wheel(app, id, combo, 0.5f);
    CHECK(tkui_combo_box_get_current_index(combo) == 0 && changes == previous + 1);
    CHECK(tkui_has_focus(other));
    wheel(app, id, combo, 10);
    CHECK(changes == previous + 1);
    wheel(app, id, combo, -1);
    CHECK(tkui_combo_box_get_current_index(combo) == 1 && changes == previous + 2);
    tkui_set_enabled(combo, 0);
    wheel(app, id, combo, -1);
    CHECK(tkui_combo_box_get_current_index(combo) == 1 && changes == previous + 2);
    tkui_set_enabled(combo, 1);
    CHECK(tkui_combo_box_remove_item(combo, 1) == TKUI_OK &&
          tkui_combo_box_get_current_index(combo) == 1);
    CHECK(tkui_get_text_utf8(combo, text, sizeof(text)) == 6 && !strcmp(text, "Gamma"));
    CHECK(tkui_combo_box_clear(combo) == TKUI_OK && tkui_combo_box_count(combo) == 0);
    CHECK(tkui_combo_box_get_current_index(combo) == -1);
    CHECK(tkui_get_text_utf8(combo, text, sizeof(text)) == 1 && !*text);
    close_on_change = window;
    CHECK(tkui_combo_box_add_item_utf8(combo, "close", NULL) == TKUI_OK);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
