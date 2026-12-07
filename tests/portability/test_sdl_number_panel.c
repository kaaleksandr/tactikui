/** @file test_sdl_number_panel.c @brief The actual NumberBox popup: input, frames, OOM and ownership. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_number_panel.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the error regardless of the Release mode.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; prints SDK diagnostics.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "number panel %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Finds the only current window with the parent specified.
 * @param parent Borrowed parent or NULL for the top window.
 * @return Borrowed window; NULL if not present or ambiguous.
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
 * @brief Deliver the SDL test event through the common semantic adapter to the panel.
 * @param panel Live displayed panel, not NULL.
 * @param native The actual popup window of this panel is not NULL.
 * @param type MOUSE_BUTTON_DOWN/UP or KEY_DOWN.
 * @param upper For pointer selects the upper half; for key not used.
 * @param key Key code; ignored for pointer.
 * @return The command bits of the last matching event or zero if not.
 */
static unsigned deliver(
    tkui_sdl_number_panel *panel, SDL_Window *native, Uint32 type, int upper, SDL_Keycode key)
{
    SDL_Event source = { 0 };
    tkui_sdl_event event = { 0 };
    unsigned result = 0, actions;
    int width, height, count = 0;
    CHECK(SDL_GetWindowSize(native, &width, &height));
    source.type = type;
    if (type == SDL_EVENT_KEY_DOWN)
    {
        source.key.windowID = SDL_GetWindowID(native);
        source.key.key = key;
    }
    else
    {
        source.button.windowID = SDL_GetWindowID(native);
        source.button.button = SDL_BUTTON_LEFT;
        source.button.x = width * 0.5f;
        source.button.y = height * (upper ? 0.25f : 0.75f);
    }
    CHECK(SDL_PushEvent(&source));
    while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK && count++ < 200)
    {
        if (event.window == panel->native &&
            (event.type == TKUI_SDL_EVENT_POINTER_DOWN || event.type == TKUI_SDL_EVENT_POINTER_UP ||
             event.type == TKUI_SDL_EVENT_KEY_DOWN))
        {
            CHECK(tkui_sdl_number_panel_handle(panel, &event, &actions) == TKUI_SDL_OK);
            result |= actions;
        }
        tkui_sdl_event_clear(&event);
    }
    tkui_sdl_event_clear(&event);
    return result;
}

/**
 * @brief Checks actions, disabled, transitions and ownership of the actual panel.
 * @param root The live owner of the UI thread, not NULL.
 * @param native The corresponding actual owner window, not NULL.
 * @return Returns nothing; the created panel is deleted before returning.
 */
static void interaction(tkui_sdl_window *root, SDL_Window *native)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_number_appearance appearance = { &theme, &style, 1, 0, 0 };
    tkui_sdl_number_panel *panel = NULL;
    SDL_Window *popup;
    uint64_t deadline;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK, 0) == TKUI_OK);
    CHECK(tkui_sdl_number_panel_create(root, 20, 30, &appearance, 3, 1, &panel) == TKUI_SDL_OK);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_BUSY);
    CHECK(tkui_sdl_number_panel_show(panel) == TKUI_SDL_OK);
    popup = native_window(native);
    CHECK(popup && SDL_SyncWindow(popup));
    if (popup)
    {
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 0) == 0);
        CHECK(panel->pressed == 1 && panel->hover[1].target == 255);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, 1, 0) == TKUI_NUMBER_PANEL_UP);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 0) == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, 0, 0) == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, 0, 0) == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, 0, 0) == TKUI_NUMBER_PANEL_DOWN);
        CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, 0, SDLK_PAGEUP) ==
              (TKUI_NUMBER_PANEL_UP | TKUI_NUMBER_PANEL_LARGE));
        CHECK(tkui_sdl_number_panel_available(panel, 1) == TKUI_SDL_OK);
        CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, 0, SDLK_UP) == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 0) == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, 1, 0) == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, 0, SDLK_ESCAPE) ==
              TKUI_NUMBER_PANEL_CANCEL);
        deadline = UINT64_MAX;
        CHECK(tkui_sdl_number_panel_frame(panel, tkui_sdl_ticks() + 250, &deadline) == TKUI_SDL_OK);
        CHECK(deadline == UINT64_MAX);
        CHECK(SDL_GetWindowSurface(popup) != NULL);
        /* HC and reduced motion complete already started transitions without next deadline. */
        CHECK(tkui_sdl_number_panel_available(panel, 3) == TKUI_SDL_OK);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 0) == 0);
        panel->high_contrast = 1;
        deadline = UINT64_MAX;
        CHECK(tkui_sdl_number_panel_frame(panel, tkui_sdl_ticks(), &deadline) == TKUI_SDL_OK);
        CHECK(deadline == UINT64_MAX && panel->press[1].duration == 0 &&
              panel->press[1].target == 255);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, 1, 0) == TKUI_NUMBER_PANEL_UP);
        panel->high_contrast = 0;
        panel->animate = 0;
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, 0, 0) == 0);
        CHECK(panel->press[0].duration == 0 && panel->press[0].target == 255);
        CHECK(tkui_sdl_number_panel_available(panel, 0) == TKUI_SDL_OK);
        CHECK(panel->pressed == -1 && panel->press[0].target == 0);
        CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, 0, 0) == 0);
    }
    CHECK(tkui_sdl_number_panel_destroy(panel) == TKUI_SDL_OK);
}

/**
 * @brief Recalls the memory failures of the hidden popup until the first fully successful creation.
 * @param root Live displayed owner of the UI thread, not NULL.
 * @return Nothing is returned; each failure preserves the baseline allocations.
 */
static void allocation_failures(tkui_sdl_window *root)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_number_appearance appearance = { &theme, &style, 1, 1, 0 };
    size_t baseline = tkui_test_live_allocations();
    int index, succeeded = 0;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    for (index = 0; index < 32 && !succeeded; ++index)
    {
        tkui_sdl_number_panel *panel = NULL;
        tkui_sdl_status status;
        tkui_test_fail_allocations_after(index);
        status = tkui_sdl_number_panel_create(root, 10, 10, &appearance, 3, 1, &panel);
        tkui_test_reset_allocations();
        if (status == TKUI_SDL_OK)
        {
            CHECK(panel);
            succeeded = 1;
            CHECK(tkui_sdl_number_panel_destroy(panel) == TKUI_SDL_OK);
        }
        else
        {
            CHECK(!panel && status == TKUI_SDL_MEMORY);
        }
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded && index > 1);
}

/**
 * @brief Launches a popup on the current driver and checks for release before owner/SDL shutdown.
 * @return 0 if successful, otherwise 1; no own resources remain after completion.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_sdl_window *root = NULL;
    tkui_sdl_canvas *canvas = NULL;
    SDL_Window *native;
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Number popup", 320, 240, TKUI_SDL_WINDOW_HIDDEN, &root) ==
          TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_create(root, &canvas) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_show(root, 1) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(canvas, 0xeeeeee, NULL, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_destroy(canvas) == TKUI_SDL_OK);
    canvas = NULL;
    native = native_window(NULL);
    CHECK(native && SDL_SyncWindow(native));
    if (root && native)
    {
        interaction(root, native);
        allocation_failures(root);
    }
    CHECK(tkui_sdl_canvas_destroy(canvas) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
