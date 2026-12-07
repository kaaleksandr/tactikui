/** @file test_sdl_app_menu_popup.c @brief Public SDL show/hide, atomic OOM and owner closure. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_menu_panel_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/** @brief The UI thread scene holds handles until the collector; the window remains tombstone after close. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *menu, *anchor;
    int closes, watches;
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; writes a diagnostic with SDL error on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Checks the expression once against the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Processes the current prepare/event cycle until a predefined quit.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; windows are preserved, the queue gets one quit.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(value->app) == 0);
}

/**
 * @brief Opens the menu from the CLOSE callback and destroys the tree before the handler returns.
 * @param event Borrowed classic event at call time; not NULL.
 * @param context Borrowing scene before returning outer close; not NULL.
 * @return Returns nothing; SDK popup is deleted by the collector before the SDK owner.
 */
static void close_window(tkui_event *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CLOSE)
    {
        ++value->closes;
        CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
        CHECK(tkui_menu_is_open(value->menu));
        tkui_window_destroy(value->window);
    }
}

/**
 * @brief Checks the prohibition of the public Menu lifecycle outside the UI thread.
 * @param context Borrowed scene before returning worker; not NULL.
 * @return 0 for expected THREAD, otherwise 1; popup remains with the UI thread.
 */
static int SDLCALL worker(void *context)
{
    scene *value = (scene *)context;
    return tkui_menu_show(value->menu, value->anchor) == TKUI_ERROR_THREAD &&
                   tkui_button_show_menu(value->anchor) == TKUI_ERROR_THREAD &&
                   tkui_menu_hide(value->menu) == TKUI_ERROR_THREAD &&
                   !tkui_menu_is_open(value->menu)
               ? 0
               : 1;
}

/**
 * @brief Checks for public reentry prohibition during synchronous SDL popup display.
 * @param context Borrowed scene before watch removal; not NULL.
 * @param event Borrowing SDK event, not changed and not retained.
 * @return true to save the event; worker events are skipped without calling the TUI.
 */
static bool SDLCALL sdk_watch(void *context, SDL_Event *event)
{
    scene *value = (scene *)context;
    if (event->type == SDL_EVENT_WINDOW_SHOWN && SDL_IsMainThread())
    {
        ++value->watches;
        CHECK(tkui_menu_hide(value->menu) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_ERROR_ARGUMENT);
    }
    return true;
}

/**
 * @brief Checks OOM opening and expanding the model when saving the old panel.
 * @param value Borrowed scene with open menu from one item; not NULL.
 * @return Returns nothing; successful model change closes the menu without a command.
 */
static void test_failures(scene *value)
{
    size_t attempt, live;
    int success = 0, index;
    tkui_sdl_menu_panel *previous = value->menu->menu_popup;
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 512; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_menu_show_at(value->menu, value->anchor, -2, 5);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && tkui_menu_is_open(value->menu));
        CHECK(value->menu->menu_popup == previous && tkui_test_live_allocations() == live);
    }
    CHECK(success && tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_hide(value->menu) == TKUI_OK);
    item.text = "A A\xcc\x81gy";
    for (index = 1; index < 16; ++index)
    {
        CHECK(tkui_menu_add_item_utf8(value->menu, -1, &item) == index);
    }
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    previous = value->menu->menu_popup;
    live = tkui_test_live_allocations();
    success = 0;
    for (attempt = 0; attempt < 32; ++attempt)
    {
        int id;
        tkui_test_fail_allocations_after(attempt);
        id = tkui_menu_add_item_utf8(value->menu, -1, &item);
        tkui_test_reset_allocations();
        if (id >= 0)
        {
            CHECK(id == 16);
            success = 1;
            break;
        }
        CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
        CHECK(tkui_menu_is_open(value->menu) && value->menu->menu_popup == previous);
        CHECK(tkui_menu_get_item_count(value->menu) == 16 && tkui_test_live_allocations() == live);
    }
    CHECK(success && !tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    previous = value->menu->menu_popup;
    live = tkui_test_live_allocations();
    item.text = "replacement";
    success = 0;
    for (attempt = 0; attempt < 32; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_menu_set_item_utf8(value->menu, 0, &item);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && tkui_menu_is_open(value->menu));
        CHECK(value->menu->menu_popup == previous && tkui_test_live_allocations() == live);
    }
    CHECK(success && !tkui_menu_is_open(value->menu));
}

/**
 * @brief Checks ownership change, state/style change, and delivers undoes via the common runner.
 * @param value Borrowed live scene of UI thread; not NULL, menu contains commands.
 * @return Returns nothing; the root is preserved, the temporary second menu remains part of the tree.
 */
static void test_lifecycle(scene *value)
{
    tkui_widget *second = tkui_menu(value->window);
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_style style = { 0 };
    SDL_Event key = { 0 };
    SDL_Thread *thread;
    int result = -1;
    item.text = "second";
    CHECK(second && tkui_menu_add_item_utf8(second, -1, &item) == 0);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(tkui_menu_show(second, value->anchor) == TKUI_OK);
    CHECK(!tkui_menu_is_open(value->menu) && tkui_menu_is_open(second));
    CHECK(tkui_menu_hide(second) == TKUI_OK && tkui_menu_hide(second) == TKUI_OK);
    CHECK(SDL_AddEventWatch(sdk_watch, value));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    SDL_RemoveEventWatch(sdk_watch, value);
    CHECK(value->watches > 0 && tkui_menu_is_open(value->menu));
    thread = SDL_CreateThread(worker, "menu-public-thread", value);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, &result);
        CHECK(result == 0 && tkui_menu_is_open(value->menu));
    }
    tkui_set_enabled(value->anchor, 0);
    CHECK(!tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK && !tkui_menu_is_open(value->menu));
    tkui_set_enabled(value->anchor, 1);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    tkui_set_enabled(value->menu, 0);
    CHECK(!tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK && !tkui_menu_is_open(value->menu));
    tkui_set_enabled(value->menu, 1);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    tkui_set_visible(value->anchor, 0);
    CHECK(!tkui_menu_is_open(value->menu));
    tkui_set_visible(value->anchor, 1);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 3;
    CHECK(tkui_set_style(value->menu, &style) == TKUI_OK && !tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(tkui_set_text_align(value->menu, TKUI_TEXT_RIGHT) == TKUI_OK &&
          !tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
    CHECK(!tkui_menu_is_open(value->menu));
    frame(value);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    /* The root owner key also cancels the popup, without the global cursor being required. */
    {
        int count = 0, index;
        SDL_Window **windows = SDL_GetWindows(&count);
        for (index = 0; windows && index < count; ++index)
        {
            if (!SDL_GetWindowParent(windows[index]))
            {
                key.key.windowID = SDL_GetWindowID(windows[index]);
            }
        }
        SDL_free(windows);
    }
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_ESCAPE;
    CHECK(SDL_PushEvent(&key));
    frame(value);
    CHECK(!tkui_menu_is_open(value->menu));
    {
        SDL_Event outside = { 0 };
        CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
        outside.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        outside.button.windowID = key.key.windowID;
        outside.button.button = SDL_BUTTON_LEFT;
        outside.button.x = outside.button.y = 5;
        CHECK(SDL_PushEvent(&outside));
        frame(value);
        CHECK(!tkui_menu_is_open(value->menu));
    }
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(tkui_menu_remove_item(value->menu, 0) == TKUI_OK && !tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(tkui_menu_clear(value->menu) == TKUI_OK && !tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_add_item_utf8(value->menu, -1, &item) >= 0);
}

/**
 * @brief Checks inherited pointer context, Menu key, Shift+F10 and Alt/F10 undo.
 * @param value Borrowed UI thread scene with closed non-empty menu; not NULL.
 * @return Returns nothing; contextual bindings are removed, the menu remains closed.
 */
static void test_context(scene *value)
{
    int count = 0, mode;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_WindowID id = count == 1 && windows ? SDL_GetWindowID(windows[0]) : 0;
    SDL_free(windows);
    CHECK(id);
    CHECK(tkui_set_context_menu(value->window, value->menu) == TKUI_OK);
    for (mode = 0; mode < 3; ++mode)
    {
        SDL_Event focus = { 0 }, open = { 0 }, cancel = { 0 };
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        focus.window.windowID = id;
        CHECK(SDL_PushEvent(&focus));
        if (!mode)
        {
            open.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            open.button.windowID = id;
            open.button.button = SDL_BUTTON_RIGHT;
            open.button.x = (value->anchor->state.layout_bounds.left + 2) *
                            (float)value->window->size.width / value->window->size.pixel_width;
            open.button.y = (value->anchor->state.layout_bounds.top + 2) *
                            (float)value->window->size.height / value->window->size.pixel_height;
        }
        else
        {
            open.type = SDL_EVENT_KEY_DOWN;
            open.key.windowID = id;
            open.key.key = mode == 1 ? SDLK_APPLICATION : SDLK_F10;
            open.key.mod = mode == 2 ? SDL_KMOD_SHIFT : 0;
        }
        CHECK(SDL_PushEvent(&open));
        frame(value);
        CHECK(tkui_menu_is_open(value->menu));
        CHECK(value->menu->menu_anchor == value->window->state.id);
        cancel.type = SDL_EVENT_KEY_DOWN;
        cancel.key.windowID = id;
        cancel.key.key = mode == 1 ? SDLK_LALT : SDLK_F10;
        CHECK(SDL_PushEvent(&cancel));
        frame(value);
        CHECK(!tkui_menu_is_open(value->menu));
    }
    CHECK(tkui_set_context_menu(value->window, NULL) == TKUI_OK);
}

/** @brief The expectations of the command are kept outside the model that the callback is allowed to delete. */
typedef struct command_probe
{
    scene *value;
    int id, calls, remove;
} command_probe;

/**
 * @brief Checks the CHECK/RADIO status and independent UTF-8 payload after closing the popup.
 * @param event Borrowing MENU payload before returning; not NULL.
 * @param context Borrowed command_probe until the end of the test; not NULL.
 * @return It returns nothing; on remove it removes the strings and its binding inside the callback.
 */
static void command_utf8(tkui_event_utf8 *event, void *context)
{
    command_probe *probe = (command_probe *)context;
    tkui_menu_item item;
    CHECK(event->type == TKUI_MENU && event->source == probe->value->menu);
    CHECK(event->index == probe->id && event->value == 123 && event->data == probe);
    CHECK(!tkui_menu_is_open(event->source));
    CHECK(tkui_menu_get_item(event->source, probe->id, &item) == TKUI_OK && item.checked);
    CHECK(event->text && !strcmp(event->text, "Команда \xf0\x9f\x98\x80"));
    ++probe->calls;
    if (probe->remove)
    {
        CHECK(tkui_menu_clear(event->source) == TKUI_OK);
        CHECK(tkui_on_event(event->source, NULL, NULL, NULL) == TKUI_OK);
        CHECK(!strcmp(event->text, "Команда \xf0\x9f\x98\x80"));
    }
}

/**
 * @brief Checks the classic payload with the same Unicode string and public state.
 * @param event Borrowed classic event before return; not NULL.
 * @param context Borrowed command_probe until the end of the test; not NULL.
 * @return Returns nothing; remove=2 re-opens the menu inside the callback.
 */
static void command_classic(tkui_event *event, void *context)
{
    command_probe *probe = (command_probe *)context;
    char text[64];
    CHECK(event->type == TKUI_MENU && event->source == probe->value->menu);
    CHECK(event->index == probe->id && event->value == 123 && event->data == probe);
    CHECK(!tkui_menu_is_open(event->source));
    CHECK(tkui_wide_to_utf8(event->text, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "Команда \xf0\x9f\x98\x80"));
    ++probe->calls;
    if (probe->remove == 2)
    {
        CHECK(tkui_menu_show(event->source, probe->value->anchor) == TKUI_OK);
        CHECK(tkui_menu_is_open(event->source));
        CHECK(tkui_wide_to_utf8(event->text, text, sizeof(text)) > 0);
        CHECK(!strcmp(text, "Команда \xf0\x9f\x98\x80"));
    }
}

/**
 * @brief Deliver semantic key directly, keeping the exact status for OOM checks.
 * @param value Live scene with active menu; not NULL.
 * @param key The SDL bridge semantic key.
 * @param repeat A non-zero value simulates autorepeat.
 * @return Output Menu router; each event should be absorbed.
 */
static tkui_status menu_key(scene *value, uint32_t key, int repeat)
{
    tkui_sdl_event event = { 0 };
    int handled = 0;
    tkui_status status;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.window = key == TKUI_SDL_KEY_UP ? value->menu->menu_popup->native : value->window->native;
    event.key = key;
    event.repeat = repeat;
    status = tkui_sdl_app_menu_event(value->app, &event, &handled);
    CHECK(handled);
    return status;
}

/**
 * @brief Checks wrap, pass disabled/separator, repeat and atomic CHECK/RADIO dispatch.
 * @param value Live scene with closed menu; not NULL, previous items are replaced.
 * @return Returns nothing; menu closed, handler removed, model contains one command.
 */
static void test_commands(scene *value)
{
    command_probe probe = { value, -1, 0, 0 };
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_menu_item state;
    int first, last, other;
    size_t attempt, live;
    CHECK(tkui_menu_clear(value->menu) == TKUI_OK);
    item.text = "Команда \xf0\x9f\x98\x80";
    item.command_id = 123;
    item.data = &probe;
    item.kind = TKUI_MENU_CHECK;
    first = tkui_menu_add_item_utf8(value->menu, -1, &item);
    item.kind = TKUI_MENU_SEPARATOR;
    CHECK(tkui_menu_add_item_utf8(value->menu, -1, &item) >= 0);
    item.kind = TKUI_MENU_COMMAND;
    item.enabled = 0;
    CHECK(tkui_menu_add_item_utf8(value->menu, -1, &item) >= 0);
    item.enabled = 1;
    item.kind = TKUI_MENU_RADIO;
    item.checked = 1;
    item.radio_group = 7;
    other = tkui_menu_add_item_utf8(value->menu, -1, &item);
    item.checked = 0;
    last = tkui_menu_add_item_utf8(value->menu, -1, &item);
    CHECK(first >= 0 && last >= 0 && other >= 0);
    CHECK(tkui_on_event_utf8(value->menu, command_utf8, &probe, NULL) == TKUI_OK);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(menu_key(value, TKUI_SDL_KEY_DOWN, 1) == TKUI_OK);
    CHECK(value->menu->menu_popup->selected == other);
    CHECK(menu_key(value, TKUI_SDL_KEY_END, 0) == TKUI_OK);
    CHECK(value->menu->menu_popup->selected == last);
    CHECK(menu_key(value, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    CHECK(value->menu->menu_popup->selected == first);
    CHECK(menu_key(value, TKUI_SDL_KEY_UP, 0) == TKUI_OK);
    CHECK(value->menu->menu_popup->selected == last);
    CHECK(menu_key(value, TKUI_SDL_KEY_HOME, 0) == TKUI_OK);
    CHECK(value->menu->menu_popup->selected == first);
    CHECK(menu_key(value, TKUI_SDL_KEY_ENTER, 1) == TKUI_OK && !probe.calls);
    probe.id = first;
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 8; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = menu_key(value, TKUI_SDL_KEY_ENTER, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !probe.calls);
        CHECK(tkui_menu_is_open(value->menu) && tkui_test_live_allocations() == live);
        CHECK(tkui_menu_get_item(value->menu, first, &state) == TKUI_OK && !state.checked);
    }
    CHECK(attempt == 2 && probe.calls == 1 && !tkui_menu_is_open(value->menu));
    probe.id = last;
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(menu_key(value, TKUI_SDL_KEY_END, 0) == TKUI_OK);
    CHECK(menu_key(value, ' ', 0) == TKUI_OK && probe.calls == 2);
    CHECK(tkui_menu_get_item(value->menu, other, &state) == TKUI_OK && !state.checked);
    CHECK(tkui_on_event(value->menu, command_classic, &probe, NULL) == TKUI_OK);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(menu_key(value, TKUI_SDL_KEY_END, 0) == TKUI_OK);
    CHECK(menu_key(value, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK && probe.calls == 3);
    CHECK(tkui_on_event_utf8(value->menu, command_utf8, &probe, NULL) == TKUI_OK);
    probe.remove = 1;
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    CHECK(menu_key(value, TKUI_SDL_KEY_END, 0) == TKUI_OK);
    CHECK(menu_key(value, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK && probe.calls == 4);
    item.kind = TKUI_MENU_COMMAND;
    item.data = NULL;
    CHECK(tkui_menu_add_item_utf8(value->menu, -1, &item) >= 0);
}

/**
 * @brief Tests three levels, an empty submenu, return Escape/Left and OOM opening a child window.
 * @param value Live UI thread scene with closed menu; not NULL, the previous model is replaced.
 * @return Returns nothing; menu is closed, one command remains for the CLOSE test.
 */
static void test_submenus(scene *value)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_sdl_menu_panel *root, *child;
    int first, nested, leaf, empty, success = 0;
    size_t live, attempt;
    CHECK(tkui_menu_clear(value->menu) == TKUI_OK);
    item.kind = TKUI_MENU_SUBMENU;
    item.text = "Вложенное меню";
    first = tkui_menu_add_item_utf8(value->menu, -1, &item);
    empty = tkui_menu_add_item_utf8(value->menu, -1, &item);
    nested = tkui_menu_add_item_utf8(value->menu, first, &item);
    item.kind = TKUI_MENU_COMMAND;
    leaf = tkui_menu_add_item_utf8(value->menu, nested, &item);
    CHECK(first >= 0 && nested >= 0 && leaf >= 0 && empty >= 0);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    root = value->menu->menu_popup;
    CHECK(root && root->selected == first && !root->next);
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 512; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = menu_key(value, TKUI_SDL_KEY_RIGHT, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !root->next && root->paint.opened == -1);
        CHECK(value->menu->menu_popup == root && tkui_test_live_allocations() == live);
    }
    CHECK(success && root->next);
    if (root->next)
    {
        child = root->next;
        CHECK(child->parent_item == first && child->selected == nested);
        CHECK(root->paint.opened == first && !child->next);
        CHECK(menu_key(value, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
        CHECK(child->next && child->next->parent_item == nested && child->next->selected == leaf);
        CHECK(menu_key(value, TKUI_SDL_KEY_ESCAPE, 1) == TKUI_OK && child->next);
        CHECK(menu_key(value, TKUI_SDL_KEY_ESCAPE, 0) == TKUI_OK && !child->next);
        CHECK(tkui_menu_is_open(value->menu) && root->next == child && child->selected == nested);
        CHECK(menu_key(value, TKUI_SDL_KEY_LEFT, 0) == TKUI_OK && !root->next);
        CHECK(root->selected == first && root->paint.opened == -1);
        CHECK(menu_key(value, TKUI_SDL_KEY_LEFT, 0) == TKUI_OK && tkui_menu_is_open(value->menu));
        CHECK(menu_key(value, TKUI_SDL_KEY_END, 0) == TKUI_OK && root->selected == empty);
        CHECK(menu_key(value, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK && !root->next);
        CHECK(menu_key(value, TKUI_SDL_KEY_HOME, 0) == TKUI_OK);
        CHECK(menu_key(value, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK && root->next);
        tkui_set_enabled(value->anchor, 0);
        CHECK(tkui_app_last_status(value->app) == TKUI_OK && !tkui_menu_is_open(value->menu));
        tkui_set_enabled(value->anchor, 1);
        CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    }
    CHECK(tkui_menu_hide(value->menu) == TKUI_OK);
    CHECK(tkui_menu_clear(value->menu) == TKUI_OK);
    CHECK(tkui_menu_add_item_utf8(value->menu, -1, &item) >= 0);
}

/**
 * @brief Sends the snapshot pointer to the center of the string with the inverse density conversion.
 * @param value Live UI thread scene with open chain; not NULL.
 * @param panel Live target panel before sending; the team can remove it.
 * @param type Pointer MOVE/DOWN/UP/LEAVE or WHEEL.
 * @param id The string ID or -1 for a point outside the window.
 * @param button LEFT/RIGHT for button or 0.
 * @param wheel Steps up the wheel; for other types ignored.
 * @return The result router; the event should always be absorbed.
 */
static tkui_status menu_pointer(scene *value,
                                tkui_sdl_menu_panel *panel,
                                tkui_sdl_event_type type,
                                int id,
                                unsigned button,
                                float wheel)
{
    tkui_sdl_event event = { 0 };
    int index, handled = 0;
    tkui_status status;
    event.type = type;
    event.window = panel->native;
    event.x = event.y = -1;
    event.button = button;
    event.delta_y = wheel;
    for (index = 0; index < panel->view->count; ++index)
    {
        const tkui_sdl_menu_row *row = &panel->view->rows[index];
        if (row->id == id)
        {
            tkui_core_rect bounds;
            CHECK(tkui_core_menu_project_row(
                &panel->view->metrics, row->kind, row->offset, panel->view->top, &bounds));
            event.x =
                (bounds.left + bounds.right) * 0.5f * panel->size.width / panel->size.pixel_width;
            event.y =
                (bounds.top + bounds.bottom) * 0.5f * panel->size.height / panel->size.pixel_height;
            break;
        }
    }
    status = tkui_sdl_app_menu_event(value->app, &event, &handled);
    CHECK(handled);
    return status;
}

/**
 * @brief Checks pointer selection/parity, submenus, final motion deadlines and reduced motion.
 * @param value Live UI thread scene with closed menu; not NULL, model is replaced.
 * @return Returns nothing; menu closed, callback removed, animation settings restored.
 */
static void test_pointer(scene *value)
{
    command_probe probe = { value, -1, 0, 0 };
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_sdl_menu_panel *panel;
    tkui_sdl_menu_row *row;
    int command, disabled, separator, submenu, child, index, last = -1;
    int animate = value->app->state.animate_controls;
    uint64_t now, deadline;
    CHECK(tkui_menu_clear(value->menu) == TKUI_OK);
    item.text = "Команда \xf0\x9f\x98\x80";
    item.command_id = 123;
    item.data = &probe;
    command = tkui_menu_add_item_utf8(value->menu, -1, &item);
    probe.id = command;
    item.enabled = 0;
    disabled = tkui_menu_add_item_utf8(value->menu, -1, &item);
    item.enabled = 1;
    item.kind = TKUI_MENU_SEPARATOR;
    separator = tkui_menu_add_item_utf8(value->menu, -1, &item);
    item.kind = TKUI_MENU_SUBMENU;
    submenu = tkui_menu_add_item_utf8(value->menu, -1, &item);
    item.kind = TKUI_MENU_COMMAND;
    child = tkui_menu_add_item_utf8(value->menu, submenu, &item);
    CHECK(tkui_on_event(value->menu, command_classic, &probe, NULL) == TKUI_OK);
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    panel = value->menu->menu_popup;
    row = &panel->view->rows[0];
    value->app->state.animate_controls = 1;
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_MOVE, command, 0, 0) == TKUI_OK);
    CHECK(panel->hovered == command && row->hover_motion.duration == TKUI_HOVER_DURATION_MS);
    now = row->hover_motion.started;
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_menu_frame(value->app, now + 40, &deadline) == TKUI_OK);
    CHECK(deadline > now + 40 && deadline <= now + 55);
    CHECK(tkui_motion_sample(&row->hover_motion, (uint32_t)now + 40) > 0);
    CHECK(tkui_motion_sample(&row->hover_motion, (uint32_t)now + 40) < 255);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_menu_frame(value->app, now + 200, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && row->hover_motion.duration == 0);
    CHECK(
        menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_DOWN, command, TKUI_SDL_BUTTON_LEFT, 0) ==
        TKUI_OK);
    CHECK(row->press_motion.duration == TKUI_PRESS_DURATION_MS);
    CHECK(
        menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_UP, disabled, TKUI_SDL_BUTTON_LEFT, 0) ==
        TKUI_OK);
    CHECK(!probe.calls && panel->selected == -1 && tkui_menu_is_open(value->menu));
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_MOVE, separator, 0, 0) == TKUI_OK);
    CHECK(panel->hovered == -1);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_UP, command, TKUI_SDL_BUTTON_LEFT, 0) ==
              TKUI_OK &&
          !probe.calls);
    CHECK(menu_pointer(
              value, panel, TKUI_SDL_EVENT_POINTER_DOWN, command, TKUI_SDL_BUTTON_RIGHT, 0) ==
          TKUI_OK);
    CHECK(
        menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_UP, command, TKUI_SDL_BUTTON_RIGHT, 0) ==
            TKUI_OK &&
        !probe.calls);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_MOVE, submenu, 0, 0) == TKUI_OK);
    CHECK(panel->next && panel->next->selected == child);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_LEAVE, -1, 0, 0) == TKUI_OK);
    CHECK(panel->next && panel->hovered == -1);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_MOVE, command, 0, 0) == TKUI_OK);
    CHECK(!panel->next && panel->hovered == command);
    value->app->state.animate_controls = 0;
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_menu_frame(value->app, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !row->hover_motion.duration && !row->press_motion.duration);
    CHECK(row->hover_motion.target == 255 && row->press_motion.target == 0);
    probe.remove = 2;
    CHECK(
        menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_DOWN, command, TKUI_SDL_BUTTON_LEFT, 0) ==
        TKUI_OK);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_UP, command, TKUI_SDL_BUTTON_LEFT, 0) ==
              TKUI_OK &&
          probe.calls == 1 && tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_hide(value->menu) == TKUI_OK);
    for (index = 0; index < 24; ++index)
    {
        last = tkui_menu_add_item_utf8(value->menu, -1, &item);
        CHECK(last >= 0);
    }
    CHECK(tkui_menu_show(value->menu, value->anchor) == TKUI_OK);
    panel = value->menu->menu_popup;
    CHECK(tkui_sdl_window_resize(panel->native, panel->size.width, 80) == TKUI_SDL_OK);
    {
        int count = 0;
        SDL_Window **windows = SDL_GetWindows(&count);
        /* Sync confirms a real small framebuffer before scroll and hit testing. */
        for (index = 0; index < count; ++index)
        {
            if (SDL_GetWindowFlags(windows[index]) & SDL_WINDOW_POPUP_MENU)
            {
                CHECK(SDL_SyncWindow(windows[index]));
            }
        }
        SDL_free(windows);
    }
    CHECK(tkui_sdl_menu_panel_render(panel, (uint32_t)tkui_sdl_ticks()) == TKUI_OK);
    CHECK(panel->view->metrics.height < panel->view->metrics.content_height);
    tkui_test_fail_allocations_after(0);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_WHEEL, -1, 0, -1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(panel->view->top > 0 && panel->selected == -1);
    CHECK(menu_key(value, TKUI_SDL_KEY_END, 0) == TKUI_OK && panel->selected == last);
    CHECK(panel->view->top > 0);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_POINTER_MOVE, last, 0, 0) == TKUI_OK);
    CHECK(panel->hovered == last);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_WHEEL, -1, 0, 1.0e30f) == TKUI_OK);
    CHECK(panel->view->top == 0);
    CHECK(menu_pointer(value, panel, TKUI_SDL_EVENT_WHEEL, -1, 0, -1.0e30f) == TKUI_OK);
    CHECK(panel->view->top == panel->view->metrics.content_height -
                                  (panel->view->metrics.height - 2 * panel->view->metrics.inset));
    CHECK(menu_key(value, TKUI_SDL_KEY_HOME, 0) == TKUI_OK && panel->selected == command);
    CHECK(panel->view->top == 0);
    CHECK(tkui_menu_hide(value->menu) == TKUI_OK);
    value->app->state.animate_controls = animate;
    CHECK(tkui_on_event(value->menu, NULL, NULL, NULL) == TKUI_OK);
}

/**
 * @brief Checks the public display of the attached MenuFlyout under the regular SDL button.
 * @param value A live UI thread scene with a closed non-empty menu; not NULL.
 * @return Returns nothing; the button belongs to the window, the binding is removed, and the menu is closed.
 */
static void test_button_menu(scene *value)
{
    tkui_widget *button = tkui_button_utf8(value->window, "Меню / Menu");
    CHECK(button);
    if (!button)
    {
        return;
    }
    CHECK(tkui_button_show_menu(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_show_menu(value->anchor) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_show_menu(button) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_menu(button, value->menu) == TKUI_OK);
    CHECK(tkui_button_show_menu(button) == TKUI_OK);
    CHECK(tkui_menu_is_open(value->menu) && value->menu->menu_anchor == tkui_get_id(button));
    CHECK(tkui_menu_hide(value->menu) == TKUI_OK);
    tkui_set_enabled(button, 0);
    CHECK(tkui_button_show_menu(button) == TKUI_OK && !tkui_menu_is_open(value->menu));
    tkui_set_enabled(button, 1);
    CHECK(tkui_button_show_menu(button) == TKUI_OK && tkui_menu_is_open(value->menu));
    CHECK(tkui_menu_hide(value->menu) == TKUI_OK);
    CHECK(tkui_button_set_menu(button, NULL) == TKUI_OK);
    CHECK(tkui_button_show_menu(button) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks the public lifecycle with a real popup or expected dummy failure.
 * @return 0 on success, otherwise 1; all TUI allocations are released after app_destroy.
 */
int main(void)
{
    scene value = { 0 };
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_layout layout = tkui_layout_default();
    tkui_status status;
    size_t baseline = tkui_test_live_allocations();
    const char *driver;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "Public SDL menu", 480, 360);
    value.menu = tkui_menu(value.window);
    value.anchor = tkui_spacer(value.window);
    CHECK(value.window && value.menu && value.anchor);
    if (!value.window || !value.menu || !value.anchor)
    {
        tkui_app_destroy(value.app);
        CHECK(tkui_test_live_allocations() == baseline);
        return 1;
    }
    layout.width = 100;
    layout.height = 36;
    layout.grow = 0;
    CHECK(tkui_set_layout(value.anchor, &layout) == TKUI_OK);
    CHECK(tkui_menu_show(value.menu, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_menu_show(value.menu, value.menu) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_menu_hide(value.menu) == TKUI_OK && !tkui_menu_is_open(value.menu));
    tkui_window_show(value.window);
    frame(&value);
    CHECK(tkui_menu_show(value.menu, value.anchor) == TKUI_OK && !tkui_menu_is_open(value.menu));
    item.text = "A A\xcc\x81gy";
    CHECK(tkui_menu_add_item_utf8(value.menu, -1, &item) == 0);
    CHECK(tkui_window_begin_update(value.window) == TKUI_OK);
    CHECK(tkui_menu_show(value.menu, value.anchor) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(value.window) == TKUI_OK);
    status = tkui_menu_show(value.menu, value.anchor);
    driver = SDL_GetCurrentVideoDriver();
    if (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen"))
    {
        CHECK(status == TKUI_ERROR_PLATFORM && !tkui_menu_is_open(value.menu));
    }
    else
    {
        CHECK(status == TKUI_OK && tkui_menu_is_open(value.menu));
        if (status == TKUI_OK && value.menu->menu_popup)
        {
            test_failures(&value);
            test_lifecycle(&value);
            test_context(&value);
            test_commands(&value);
            test_submenus(&value);
            test_pointer(&value);
            test_button_menu(&value);
            CHECK(tkui_on_event(value.window, close_window, &value, NULL) == TKUI_OK);
            tkui_window_close(value.window);
            CHECK(value.closes == 1 && value.window->state.dead && !value.window->native);
            CHECK(!value.app->state.menu_active);
        }
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
