/** @file test_sdl_app_breadcrumb_input.c @brief Router, independent events and SDL path menu. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_breadcrumb_internal.h"
#include "../../src/platform/tkui_sdl_app_menu_panel_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/** @brief Borrowing scene and results of events before closing the window. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *path;
    int calls, index, action;
    void *data;
    char text[128];
} scene;

/**
 * @brief Logs the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "breadcrumb input: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/**
 * @brief Checks the UTF-8 independence of the caption when replacing the path or closing the window from the event.
 * @param event The borrowed event before returning, not NULL.
 * @param context A borrowed scene, not NULL and lives until the end of the dispatch.
 * @return Returns nothing; the current page is not changed automatically.
 */
static void on_path(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_BREADCRUMB_ITEM_CLICKED)
    {
        tkui_breadcrumb_item_utf8 replacement[] = { { "Replaced", value } };
        CHECK(event->source == value->path && event->index == event->value && event->text);
        ++value->calls;
        value->index = event->index;
        value->data = event->data;
        CHECK(strlen(event->text) < sizeof(value->text));
        if (strlen(event->text) >= sizeof(value->text))
        {
            return;
        }
        memcpy(value->text, event->text, strlen(event->text) + 1);
        if (value->action == 1)
        {
            CHECK(tkui_breadcrumb_bar_set_items_utf8(value->path, replacement, 1) == TKUI_OK);
        }
        else if (value->action == 2)
        {
            tkui_window_destroy(value->window);
        }
        CHECK(strcmp(event->text, value->text) == 0);
    }
}

/**
 * @brief Checks classic caption with supplementary Unicode and closes from event.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed scene, not NULL.
 * @return Returns nothing; UTF-16/wchar_t snapshot is alive after source is closed.
 */
static void on_classic(tkui_event *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_BREADCRUMB_ITEM_CLICKED)
    {
        ++value->calls;
        CHECK(event->index == 1 && event->value == 1);
        CHECK(event->data == value);
        CHECK(wcscmp(event->text, L"Папка 🚀") == 0);
        tkui_window_destroy(value->window);
        CHECK(wcscmp(event->text, L"Папка 🚀") == 0);
    }
}

/**
 * @brief Creates a path string with fixed indexes and data that is visible to the router.
 * @param value Mandatory exit of the scene; released via window_destroy.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the hidden SDK window does not require physical keyboard input.
 */
static void create_scene(scene *value, tkui_app *app)
{
    tkui_breadcrumb_item_utf8 items[] = { { "Root & Files", app },
                                          { "Папка 🚀", value },
                                          { "AgЙру current", NULL } };
    tkui_layout layout = tkui_layout_default();
    memset(value, 0, sizeof(*value));
    value->app = app;
    value->window = tkui_window_create_utf8(app, "Path input", 640, 180);
    value->path = tkui_breadcrumb_bar(value->window);
    CHECK(value->window && value->path);
    layout.width = TKUI_FILL;
    layout.height = 30;
    CHECK(tkui_set_layout(value->path, &layout) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_set_items_utf8(value->path, items, 3) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->path, on_path, value, NULL) == TKUI_OK);
    value->window->state.visible = 1;
    value->window->input.visible = value->window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&value->window->input, value->path->state.id) == TKUI_SDL_OK);
}

/**
 * @brief Passes snapshot to the real router with guards of the public application.
 * @param value A live scene before the entry; callback can close its window.
 * @param event Required borrowed snapshot, gets native window.
 * @return Backend status; router is checked separately.
 */
static tkui_status send_event(scene *value, tkui_sdl_event *event)
{
    tkui_app *app = value->app;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    event->window = value->window->native;
    value->window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&value->window->input, event) == TKUI_SDL_OK);
    status = value->window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Passes the command key with explicit release and autorepeat.
 * @param value Live scene before entry, not NULL.
 * @param key A semantic key SDL or Unicode scalar.
 * @param up A non-zero value is KEY_UP, zero is KEY_DOWN.
 * @param repeat A non-zero value simulates a re-click.
 * @return Backend status; callback can close the window.
 */
static tkui_status key(scene *value, uint32_t key, int up, int repeat)
{
    tkui_sdl_event event = { 0 };
    event.type = up ? TKUI_SDL_EVENT_KEY_UP : TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.repeat = repeat;
    return send_event(value, &event);
}

/**
 * @brief Finds the target in the real image and delivers the mouse with pixel translation in SDL.
 * @param value Live scene, not NULL.
 * @param target Source index or OVERFLOW; NONE selects a point outside the component.
 * @param type POINTER_DOWN/POINTER_UP/POINTER_MOVE.
 * @return Backend status; coordinates are taken from the current layout after DPI.
 */
static tkui_status pointer(scene *value, int target, tkui_sdl_event_type type)
{
    tkui_sdl_event event = { 0 };
    const tkui_core_rect *bounds = &value->path->state.layout_bounds;
    int x, y = bounds->top + (bounds->bottom - bounds->top) / 2;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.clicks = 1;
    event.x = -10;
    event.y = -10;
    if (target != TKUI_CORE_BREADCRUMB_NONE)
    {
        for (x = bounds->left; x < bounds->right; ++x)
        {
            if (tkui_sdl_breadcrumb_view_hit(value->path->breadcrumb->view, x, y) == target)
            {
                event.x =
                    (float)(x + 1) * value->window->size.width / value->window->size.pixel_width;
                event.y = (float)y * value->window->size.height / value->window->size.pixel_height;
                break;
            }
        }
        CHECK(event.x >= 0);
    }
    return send_event(value, &event);
}

/**
 * @brief Checks keyboard and pointer input, including hover deadlines under both motion policies.
 * @param app A non-null, live application on its UI thread.
 * @return Nothing is returned; two windows are closed from their own callbacks.
 */
static void input_cases(tkui_app *app)
{
    scene value;
    uint64_t deadline = UINT64_MAX;
    int animate = app->state.animate_controls;
    create_scene(&value, app);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(value.path->breadcrumb->current == 0 && value.calls == 0);
    CHECK(key(&value, ' ', 0, 0) == TKUI_OK);
    CHECK(key(&value, ' ', 0, 1) == TKUI_OK && value.calls == 0);
    CHECK(key(&value, ' ', 1, 0) == TKUI_OK && value.calls == 1);
    CHECK(value.index == 0 && value.data == app && strcmp(value.text, "Root & Files") == 0);
    CHECK(key(&value, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ESCAPE, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 1, 0) == TKUI_OK && value.calls == 1);
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(value.window->input.captured == value.path->state.id && value.path->state.pressed);
    CHECK(pointer(&value, -1, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK && value.calls == 1);
    CHECK(!value.window->input.captured && !value.path->state.pressed);
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK && value.calls == 2);
    CHECK(value.index == 1 && value.data == &value && strcmp(value.text, "Папка 🚀") == 0);
    app->state.animate_controls = 0;
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(!tkui_sdl_app_breadcrumb_motion(value.path, tkui_sdl_ticks(), &deadline, 0));
    CHECK(deadline == UINT64_MAX);
    app->state.animate_controls = 1;
    CHECK(pointer(&value, 0, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(tkui_sdl_app_breadcrumb_motion(value.path, tkui_sdl_ticks(), &deadline, 0));
    CHECK(deadline != UINT64_MAX);
    tkui_set_enabled(value.path, 0);
    CHECK(!value.path->breadcrumb->motion_active && !value.path->state.pressed);
    app->state.animate_controls = animate;
    CHECK(pointer(&value, 0, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK && value.calls == 2);
    tkui_set_enabled(value.path, 1);
    value.window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&value.window->input, value.path->state.id) == TKUI_SDL_OK);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    value.action = 1;
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 1, 0) == TKUI_OK);
    CHECK(value.calls == 3 && tkui_breadcrumb_bar_get_count(value.path) == 1);
    value.action = 2;
    CHECK(key(&value, ' ', 0, 0) == TKUI_OK);
    CHECK(key(&value, ' ', 1, 0) == TKUI_OK && value.calls == 4);
    create_scene(&value, app);
    CHECK(tkui_on_event(value.path, on_classic, &value, NULL) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 1, 0) == TKUI_OK && value.calls == 1);
}

/**
 * @brief Checks the hidden ancestor menu, source indexes, literal & and deprecated path.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the popup closes before the window is destroyed.
 */
static void menu_cases(tkui_app *app)
{
    scene value;
    tkui_layout layout = tkui_layout_default();
    tkui_widget *menu;
    tkui_sdl_event event = { 0 };
    int handled = 0;
    create_scene(&value, app);
    layout.width = 100;
    layout.height = 30;
    CHECK(tkui_set_layout(value.path, &layout) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(value.path->breadcrumb->current == TKUI_CORE_BREADCRUMB_OVERFLOW);
    CHECK(key(&value, TKUI_SDL_KEY_DOWN, 0, 0) == TKUI_OK);
    menu = (tkui_widget *)tkui_core_tree_find(
        &tkui_sdl_app_tree, value.window, value.path->breadcrumb->menu_id);
    CHECK(menu && tkui_menu_is_open(menu));
    if (menu && tkui_menu_is_open(menu))
    {
        int first = menu->state.menu.first_root;
        CHECK(wcscmp(tkui_core_menu_node_at(&menu->state.menu, first)->item.text,
                     L"Root && Files") == 0);
        event.type = TKUI_SDL_EVENT_KEY_DOWN;
        event.window = menu->menu_popup->native;
        event.key = TKUI_SDL_KEY_ENTER;
        CHECK(tkui_sdl_app_menu_event(app, &event, &handled) == TKUI_OK && handled);
        CHECK(value.calls == 1 && value.index == 0 && value.data == app);
        CHECK(strcmp(value.text, "Root & Files") == 0 && !tkui_menu_is_open(menu));
    }
    value.window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&value.window->input, value.path->state.id) == TKUI_SDL_OK);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_DOWN, 0, 0) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_set_items_utf8(value.path, NULL, 0) == TKUI_OK);
    CHECK(!tkui_menu_is_open(menu) && value.calls == 1);
    tkui_window_destroy(value.window);

    /* Closing the owner from the command goes through the real popup router. */
    create_scene(&value, app);
    CHECK(tkui_set_layout(value.path, &layout) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_DOWN, 0, 0) == TKUI_OK);
    menu = (tkui_widget *)tkui_core_tree_find(
        &tkui_sdl_app_tree, value.window, value.path->breadcrumb->menu_id);
    CHECK(menu && tkui_menu_is_open(menu));
    if (menu && tkui_menu_is_open(menu))
    {
        int expected = menu->state.menu.item_count - 1;
        event.window = menu->menu_popup->native;
        event.key = TKUI_SDL_KEY_END;
        CHECK(tkui_sdl_app_menu_event(app, &event, &handled) == TKUI_OK && handled);
        value.action = 2;
        event.key = TKUI_SDL_KEY_ENTER;
        CHECK(tkui_sdl_app_menu_event(app, &event, &handled) == TKUI_OK && handled);
        CHECK(value.calls == 1 && value.index == expected);
    }
    else
    {
        tkui_window_destroy(value.window);
    }
}

/**
 * @brief Checks the failure of the event snapshot and the save/undo of the gesture when the path is replaced.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; a failed edit saves the capture, a successful edit removes it.
 */
static void failure_cases(tkui_app *app)
{
    scene value;
    tkui_breadcrumb_item_utf8 replacement[] = { { "New path", NULL } };
    int attempt;
    create_scene(&value, app);
    tkui_test_fail_allocations_after(0);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_ENTER, 1, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!value.path->state.pressed && value.calls == 0);
    CHECK(tkui_on_event(value.path, on_classic, &value, NULL) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    for (attempt = 0; attempt < 2; ++attempt)
    {
        CHECK(key(&value, TKUI_SDL_KEY_ENTER, 0, 0) == TKUI_OK);
        tkui_test_fail_allocations_after((size_t)attempt);
        CHECK(key(&value, TKUI_SDL_KEY_ENTER, 1, 0) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(value.calls == 0 && !value.path->state.pressed);
    }
    CHECK(tkui_on_event_utf8(value.path, on_path, &value, NULL) == TKUI_OK);
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_breadcrumb_bar_set_items_utf8(value.path, replacement, 1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(value.path->state.pressed && value.window->input.captured == value.path->state.id);
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK && value.calls == 1);
    CHECK(pointer(&value, 1, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    CHECK(tkui_breadcrumb_bar_set_items_utf8(value.path, replacement, 1) == TKUI_OK);
    CHECK(!value.path->state.pressed && !value.window->input.captured);
    CHECK(pointer(&value, 0, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK && value.calls == 1);
    CHECK(pointer(&value, 0, TKUI_SDL_EVENT_POINTER_DOWN) == TKUI_OK);
    tkui_set_enabled(value.path, 0);
    CHECK(!value.path->state.pressed && !value.window->input.captured);
    tkui_set_enabled(value.path, 1);
    value.window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&value.window->input, value.path->state.id) == TKUI_SDL_OK);
    CHECK(key(&value, ' ', 0, 0) == TKUI_OK);
    CHECK(tkui_sdl_input_focus(&value.window->input, 0) == TKUI_SDL_OK);
    CHECK(!value.path->state.pressed && !value.path->breadcrumb->key_pressed);
    tkui_window_destroy(value.window);
}

/**
 * @brief Tests each menu preparation failure without a selection event, leakage, or path change.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; one hidden menu owner is reused between attempts.
 */
static void menu_failure_cases(tkui_app *app)
{
    scene value;
    tkui_layout layout = tkui_layout_default();
    tkui_widget *menu;
    int attempt, success = 0;
    create_scene(&value, app);
    layout.width = 100;
    layout.height = 30;
    CHECK(tkui_set_layout(value.path, &layout) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(key(&value, TKUI_SDL_KEY_DOWN, 0, 0) == TKUI_OK);
    menu = (tkui_widget *)tkui_core_tree_find(
        &tkui_sdl_app_tree, value.window, value.path->breadcrumb->menu_id);
    CHECK(menu && tkui_menu_is_open(menu));
    CHECK(tkui_menu_hide(menu) == TKUI_OK);
    for (attempt = 0; attempt < 4096 && !success; ++attempt)
    {
        tkui_status status;
        size_t live = tkui_test_live_allocations();
        value.window->input.keyboard_active = 1;
        tkui_test_fail_allocations_after((size_t)attempt);
        status = key(&value, TKUI_SDL_KEY_DOWN, 0, 0);
        tkui_test_reset_allocations();
        success = status == TKUI_OK && tkui_menu_is_open(menu);
        if (!success)
        {
            CHECK(status == TKUI_ERROR_MEMORY && !tkui_menu_is_open(menu));
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_breadcrumb_bar_get_count(value.path) == 3 && value.calls == 0);
        }
    }
    CHECK(success);
    tkui_window_destroy(value.window);
}

/**
 * @brief Runs real router/popup checks with control of all resources.
 * @return 0 on success, otherwise 1; the app is released until leak check.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        input_cases(app);
        menu_cases(app);
        failure_cases(app);
        menu_failure_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
