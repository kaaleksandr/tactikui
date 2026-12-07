/** @file test_sdl_combo_panel.c @brief The actual popup ComboBox: lines, scroll, OOM and possession. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_combo_panel.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the violation regardless of Release.
 * @param condition Nonzero on success.
 * @param line The source string of the condition.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "combo panel %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the condition exactly once. */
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
 * @brief Deliver the real SDL key/pointer/wheel via the common event adapter.
 * @param panel Live displayed panel, not NULL.
 * @param native The corresponding current window, not NULL.
 * @param type The SDL event type of KEY_DOWN, MOUSE_BUTTON_DOWN/UP, MOUSE_MOTION or MOUSE_WHEEL.
 * @param first For a key its code, for a pointer a physical x, for a wheel a vertical delta.
 * @param second Physical y for pointer; otherwise ignored.
 * @return -1 no command, -2 undo or confirm index.
 */
static int deliver(
    tkui_sdl_combo_panel *panel, SDL_Window *native, Uint32 type, double first, int second)
{
    SDL_Event source = { 0 };
    tkui_sdl_event event = { 0 };
    int result = -1, command, count = 0, width, height;
    CHECK(SDL_GetWindowSize(native, &width, &height));
    source.type = type;
    if (type == SDL_EVENT_KEY_DOWN)
    {
        source.key.windowID = SDL_GetWindowID(native);
        source.key.key = (SDL_Keycode)first;
    }
    else if (type == SDL_EVENT_MOUSE_WHEEL)
    {
        source.wheel.windowID = SDL_GetWindowID(native);
        source.wheel.y = (float)first;
        source.wheel.mouse_x = width * 0.5f;
        source.wheel.mouse_y = height * 0.5f;
    }
    else if (type == SDL_EVENT_MOUSE_MOTION)
    {
        source.motion.windowID = SDL_GetWindowID(native);
        source.motion.x = (float)(first * width / panel->size.pixel_width);
        source.motion.y = (float)((double)second * height / panel->size.pixel_height);
    }
    else
    {
        source.button.windowID = SDL_GetWindowID(native);
        source.button.button = SDL_BUTTON_LEFT;
        source.button.x = (float)(first * width / panel->size.pixel_width);
        source.button.y = (float)((double)second * height / panel->size.pixel_height);
    }
    CHECK(SDL_PushEvent(&source));
    while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK && count++ < 300)
    {
        if (event.window == panel->native &&
            (event.type == TKUI_SDL_EVENT_KEY_DOWN || event.type == TKUI_SDL_EVENT_WHEEL ||
             event.type == TKUI_SDL_EVENT_POINTER_DOWN || event.type == TKUI_SDL_EVENT_POINTER_UP ||
             event.type == TKUI_SDL_EVENT_POINTER_MOVE))
        {
            CHECK(tkui_sdl_combo_panel_handle(panel, &event, &command) == TKUI_OK);
            if (command != -1)
            {
                result = command;
            }
        }
        tkui_sdl_event_clear(&event);
    }
    tkui_sdl_event_clear(&event);
    return result;
}

/**
 * @brief Tests real keys, wheel, slider, cross-row undo and frame timing.
 * @param root Live SDL owner, not NULL.
 * @param native Its actual window, not NULL.
 * @param path Borrowed UTF-8 font fixture, not NULL.
 * @return Returns nothing; the panel closes until returned.
 */
static void interaction(tkui_sdl_window *root, SDL_Window *native, const char *path)
{
    tkui_combo_model model = { 0 };
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_combo_view_options options = { 0 };
    tkui_sdl_combo_panel *panel = NULL;
    tkui_core_rect track, thumb;
    SDL_Window *popup;
    int index, x, first_y, second_y;
    uint64_t deadline;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK, 0) == TKUI_OK);
    options.theme = &theme;
    options.style = &style;
    options.path = path;
    options.max_rows = 3;
    options.minimum_width = 180;
    options.selected = 0;
    options.animate = 1;
    for (index = 0; index < 12; ++index)
    {
        CHECK(tkui_core_combo_model_insert(&model, index, "A A\xcc\x81gy", NULL) == TKUI_OK);
    }
    CHECK(tkui_sdl_combo_panel_create(root, 10, 20, &model, &options, &panel) == TKUI_OK);
    tkui_core_combo_model_dispose(&model);
    CHECK(panel);
    if (!panel)
    {
        return;
    }
    CHECK(tkui_sdl_combo_panel_show(panel) == TKUI_OK);
    popup = native_window(native);
    CHECK(popup && SDL_SyncWindow(popup));
    CHECK(tkui_sdl_combo_panel_frame(panel, tkui_sdl_ticks(), NULL) == TKUI_OK);
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_BUSY);
    if (!popup)
    {
        tkui_sdl_combo_panel_destroy(panel);
        return;
    }
    CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, SDLK_PAGEDOWN, 0) == -1);
    CHECK(panel->view->selected == 3 && panel->view->top == 1);
    CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, SDLK_END, 0) == -1);
    CHECK(panel->view->selected == 11 && panel->view->top == 9);
    CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, SDLK_RETURN, 0) == 11);
    CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, SDLK_HOME, 0) == -1);
    CHECK(panel->view->selected == 0 && !panel->view->top);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_WHEEL, -0.125, 0) == -1);
    CHECK(!panel->view->top);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_WHEEL, -0.25, 0) == -1);
    CHECK(panel->view->top == 1);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_WHEEL, -10000, 0) == -1);
    CHECK(panel->view->top == 9);
    CHECK(tkui_sdl_combo_view_scrollbar(panel->view, &track, &thumb));
    CHECK(thumb.bottom == track.bottom);
    x = (track.left + track.right) / 2;
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, x, thumb.top + 1) == -1);
    CHECK(panel->dragging);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_MOTION, x, track.top + 1) == -1);
    CHECK(panel->view->top == 0);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, x, track.top + 1) == -1);
    CHECK(!panel->dragging && !panel->captured);
    x = panel->view->width / 2;
    first_y = panel->view->inset + panel->view->row_height / 2;
    second_y = first_y + panel->view->row_height;
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, x, first_y) == -1);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, x, second_y) == -1);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_DOWN, x, second_y) == -1);
    CHECK(deliver(panel, popup, SDL_EVENT_MOUSE_BUTTON_UP, x, second_y) == 1);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_combo_panel_frame(panel, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline != UINT64_MAX);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_combo_panel_frame(panel, tkui_sdl_ticks() + 300, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, SDLK_ESCAPE, 0) == -2);
    CHECK(deliver(panel, popup, SDL_EVENT_KEY_DOWN, SDLK_TAB, 0) == -2);
    {
        tkui_sdl_event lost = { 0 };
        int result;
        lost.window = panel->native;
        lost.type = TKUI_SDL_EVENT_FOCUS_LOST;
        CHECK(tkui_sdl_combo_panel_handle(panel, &lost, &result) == TKUI_OK && result == -2);
    }
    CHECK(tkui_sdl_combo_panel_destroy(panel) == TKUI_OK);
    CHECK(!native_window(native));
}

/**
 * @brief Picks each failure of the snapshot preparation, native window, canvas and first frame.
 * @param root Live SDL owner, not NULL.
 * @param path Borrowed UTF-8 font fixture, not NULL.
 * @return Nothing returned; no leakage after each pass.
 */
static void allocation_failures(tkui_sdl_window *root, const char *path)
{
    tkui_combo_model model = { 0 };
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_combo_view_options options = { 0 };
    int attempt, succeeded = 0;
    size_t baseline;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    options.theme = &theme;
    options.style = &style;
    options.path = path;
    options.max_rows = 2;
    options.minimum_width = 120;
    options.selected = -1;
    CHECK(tkui_core_combo_model_insert(&model, 0, "Alpha", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(&model, 1, "Beta", NULL) == TKUI_OK);
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 1024 && !succeeded; ++attempt)
    {
        tkui_sdl_combo_panel *panel = NULL;
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_combo_panel_create(root, 5, 5, &model, &options, &panel);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(panel);
            succeeded = 1;
            CHECK(tkui_sdl_combo_panel_destroy(panel) == TKUI_OK);
        }
        else
        {
            CHECK(!panel && status == TKUI_ERROR_MEMORY);
        }
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
    tkui_core_combo_model_dispose(&model);
}

/**
 * @brief Checks popup on the current SDL driver and releases to owner/shutdown.
 * @param argc The number of CRT arguments, expected to be 2.
 * @param argv CRT arguments, argv[1] — UTF-8 font fixture.
 * @return Zero for success, one for contract breach/leakage.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_sdl_window *root = NULL;
    tkui_sdl_canvas *canvas = NULL;
    SDL_Window *native;
    if (argc != 2)
    {
        return 1;
    }
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Combo popup", 360, 240, TKUI_SDL_WINDOW_HIDDEN, &root) ==
          TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_create(root, &canvas) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_show(root, 1) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(canvas, 0xeeeeee, NULL, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_destroy(canvas) == TKUI_SDL_OK);
    native = native_window(NULL);
    CHECK(native && SDL_SyncWindow(native));
    if (root && native)
    {
        interaction(root, native, argv[1]);
        allocation_failures(root, argv[1]);
    }
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
