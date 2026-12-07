/** @file test_sdl_app_toolbar_menu.c @brief Popup, routes and fails menu SDL Toolbar. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_toolbar_internal.h"
#include "../../src/platform/tkui_sdl_app_menu_panel_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief The tree of the window and the observed source events without ownership of the user data. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *bar, *toggle, *dropdown, *source;
    int changes, clicks, menus, value, index, close;
    void *data;
    wchar_t text[128];
} scene;

/**
 * @brief Logs the violation with the source line number.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "SDL toolbar menu: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression exactly once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Remembers the events of the source buttons and checks the contract of the built-in list.
 * @param event Borrowing an independent UTF-8 payload, not NULL.
 * @param context The borrowed scene before the window is destroyed is not NULL.
 * @return Returns nothing; on close closes the window from the source CLICK.
 */
static void receive_button(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
        CHECK(event->source == value->toggle);
    }
    if (event->type == TKUI_CLICK)
    {
        ++value->clicks;
        CHECK(event->source == value->toggle);
        if (value->close)
        {
            tkui_window_destroy(value->window);
        }
    }
    if (event->type == TKUI_MENU)
    {
        ++value->menus;
        value->value = event->value;
        value->index = event->index;
        CHECK(event->source == value->dropdown && !event->text && !event->data);
    }
}

/**
 * @brief Remembers the classic payload of the attached source MenuFlyout.
 * @param event Borrowed independent classic payload, not NULL.
 * @param context The borrowed scene before the window is destroyed is not NULL.
 * @return Returns nothing; copies the text for verification after return.
 */
static void receive_menu(tkui_event *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_MENU)
    {
        size_t units = event->text ? wcslen(event->text) : 0;
        CHECK(event->source == value->source && units < 128);
        ++value->menus;
        value->value = event->value;
        value->index = event->index;
        value->data = event->data;
        if (units < 128 && event->text)
        {
            memcpy(value->text, event->text, (units + 1) * sizeof(*value->text));
        }
    }
}

/**
 * @brief Counts the basic actions and subcommands of ToggleSplitButton with the source.
 * @param event Borrowing an independent UTF-8 payload, not NULL.
 * @param context The borrowed scene before the window is destroyed is not NULL.
 * @return Returns nothing; subcommands do not change checked or create CLICK.
 */
static void receive_split(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    CHECK(event->source->state.kind == TKUI_TOGGLE_SPLIT_BUTTON);
    if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
    }
    else if (event->type == TKUI_CLICK)
    {
        ++value->clicks;
    }
    else if (event->type == TKUI_MENU)
    {
        ++value->menus;
        CHECK(event->value == 0 && event->index == -1 && !event->text && !event->data);
    }
}

/**
 * @brief Creates two hidden commands, a separator, and a built-in list of subcommands.
 * @param value Required scene storage without live resources; fully cleaned.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; the window owns all created nodes.
 */
static void create_scene(scene *value, tkui_app *app)
{
    memset(value, 0, sizeof(*value));
    value->app = app;
    value->window = tkui_window_create_utf8(app, "Toolbar overflow", 640, 300);
    value->bar = tkui_tool_bar(value->window);
    value->toggle = tkui_toggle_button_utf8(value->bar, "Root & Files");
    CHECK(tkui_tool_bar_add_separator(value->bar));
    value->dropdown = tkui_drop_down_button_utf8(value->bar, "Actions");
    CHECK(value->window && value->bar && value->toggle && value->dropdown);
    CHECK(tkui_button_add_command_utf8(value->dropdown, "Открыть", value) == 0);
    CHECK(tkui_button_add_command_utf8(value->dropdown, "Закрыть", app) == 1);
    CHECK(tkui_tool_bar_set_item_overflow(value->toggle, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_tool_bar_set_item_overflow(value->dropdown, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) ==
          TKUI_OK);
    CHECK(tkui_on_event_utf8(value->toggle, receive_button, value, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->dropdown, receive_button, value, NULL) == TKUI_OK);
    value->window->state.visible = value->window->input.visible =
        value->window->input.keyboard_active = 1;
}

/**
 * @brief Passes the key to the deepest popup actually opened.
 * @param value Live scene with open menu, not NULL.
 * @param key SDL semantic code; ENTER executes the selected command.
 * @return Initiation/SDK error or OK; callback may close the window.
 */
static tkui_status popup_key(scene *value, uint32_t key)
{
    tkui_widget *menu = value->app->state.menu_active;
    tkui_sdl_menu_panel *panel = menu ? menu->menu_popup : NULL;
    tkui_sdl_event event = { 0 };
    int handled = 0;
    CHECK(panel);
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    while (panel->next)
    {
        panel = panel->next;
    }
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.window = panel->native;
    event.key = key;
    return tkui_sdl_app_menu_event(value->app, &event, &handled);
}

/**
 * @brief Passes the key to the service button via the common window router.
 * @param value Live scene without open popup, not NULL.
 * @param key SDL semantic code: DOWN or ENTER.
 * @param up A non-zero value sends KEY_UP, otherwise KEY_DOWN.
 * @return Processor error or OK; dispatch/SDK guards are even.
 */
static tkui_status service_key(scene *value, uint32_t key, int up)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event.type = up ? TKUI_SDL_EVENT_KEY_UP : TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.window = value->window->native;
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    value->window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&value->window->input, &event) == TKUI_SDL_OK);
    status = value->window->input_status;
    tkui_sdl_app_sdk_leave(value->app, guard);
    return tkui_sdl_app_dispatch_end(value->app, status);
}

/**
 * @brief Checks the proxy model, toggle, built-in commands and Down/Enter unfold.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is destroyed, the original handlers are preserved.
 */
static void model_cases(tkui_app *app)
{
    scene value;
    tkui_widget *menu, *button;
    int first, separator, last;
    create_scene(&value, app);
    button = tkui_tool_bar_get_overflow_button(value.bar);
    tkui_focus(button);
    CHECK(service_key(&value, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    menu = app->state.menu_active;
    CHECK(menu && menu->state.parent == value.bar);
    if (!menu)
    {
        tkui_window_destroy(value.window);
        return;
    }
    first = menu->state.menu.first_root;
    separator = tkui_core_menu_node_at(&menu->state.menu, first)->next_sibling;
    last = tkui_core_menu_node_at(&menu->state.menu, separator)->next_sibling;
    CHECK(tkui_core_menu_node_at(&menu->state.menu, first)->item.kind == TKUI_MENU_CHECK);
    CHECK(!wcscmp(tkui_core_menu_node_at(&menu->state.menu, first)->item.text, L"Root && Files"));
    CHECK(tkui_core_menu_node_at(&menu->state.menu, separator)->item.kind == TKUI_MENU_SEPARATOR);
    CHECK(tkui_core_menu_node_at(&menu->state.menu, last)->item.kind == TKUI_MENU_SUBMENU);
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(value.changes == 1 && value.clicks == 1 && tkui_get_checked(value.toggle));
    CHECK(!app->state.menu_active);
    tkui_focus(button);
    CHECK(service_key(&value, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
    CHECK(service_key(&value, TKUI_SDL_KEY_ENTER, 1) == TKUI_OK);
    CHECK(app->state.menu_active);
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(value.menus == 1 && value.value == 1 && value.index == -1);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks for nested attached menu, classic payload and outdated caption delimitation.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the CHECK of the source menu is applied before its own callback.
 */
static void attached_cases(tkui_app *app)
{
    scene value;
    tkui_widget *button;
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    int parent, leaf;
    create_scene(&value, app);
    value.source = tkui_menu(value.window);
    button = tkui_button_utf8(value.bar, "External");
    CHECK(tkui_tool_bar_set_item_overflow(button, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_button_set_menu(button, value.source) == TKUI_OK);
    CHECK(tkui_on_event(value.source, receive_menu, &value, NULL) == TKUI_OK);
    item.kind = TKUI_MENU_SUBMENU;
    item.text = "Nested";
    parent = tkui_menu_add_item_utf8(value.source, -1, &item);
    item.kind = TKUI_MENU_CHECK;
    item.text = "Проверка 😀";
    item.command_id = 42;
    item.data = &value;
    leaf = tkui_menu_add_item_utf8(value.source, parent, &item);
    CHECK(parent >= 0 && leaf >= 0);
    CHECK(tkui_tool_bar_show_overflow(value.bar) == TKUI_OK);
    if (!app->state.menu_active)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(value.menus == 1 && value.value == 42 && value.index == leaf && value.data == &value);
    CHECK(!wcscmp(value.text, L"Проверка \U0001f600"));
    CHECK(tkui_core_menu_node_at(&value.source->state.menu, leaf)->item.checked);
    CHECK(tkui_tool_bar_show_overflow(value.bar) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    item.text = "New command";
    CHECK(tkui_menu_set_item_utf8(value.source, leaf, &item) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(value.menus == 1);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks the separate basic action and ToggleSplitButton command list in the overflow.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the main action switches checked, the subcommand keeps it.
 */
static void split_cases(tkui_app *app)
{
    scene value;
    tkui_widget *split;
    create_scene(&value, app);
    split = tkui_toggle_split_button_utf8(value.bar, "Split");
    CHECK(split);
    CHECK(tkui_button_add_command_utf8(split, "Action", app) == 0);
    CHECK(tkui_on_event_utf8(split, receive_split, &value, NULL) == TKUI_OK);
    CHECK(tkui_tool_bar_set_item_overflow(split, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_tool_bar_show_overflow(value.bar) == TKUI_OK);
    if (!app->state.menu_active)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(tkui_get_checked(split) && value.changes == 1 && value.clicks == 1 && !value.menus);
    CHECK(tkui_tool_bar_show_overflow(value.bar) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_RIGHT) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_END) == TKUI_OK);
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(tkui_get_checked(split) && value.changes == 1 && value.clicks == 1 && value.menus == 1);
    tkui_window_destroy(value.window);
}

/**
 * @brief Retrieves all TUI failures to prepare popup and payload with the old menu.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; own allocations are balanced after each failure.
 */
static void allocation_cases(tkui_app *app)
{
    scene value;
    tkui_widget *split;
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    int attempt, success = 0;
    create_scene(&value, app);
    /* In one reload, all branches of the snapshot are presented, including its own classic payload. */
    split = tkui_split_button_utf8(value.bar, "External split");
    value.source = tkui_menu(value.window);
    CHECK(split && value.source);
    item.kind = TKUI_MENU_CHECK;
    item.text = "Classic payload 😀";
    CHECK(tkui_menu_add_item_utf8(value.source, -1, &item) >= 0);
    CHECK(tkui_button_set_menu(split, value.source) == TKUI_OK);
    CHECK(tkui_tool_bar_set_item_overflow(split, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_tool_bar_show_overflow(value.bar) == TKUI_OK);
    if (!app->state.menu_active)
    {
        tkui_window_destroy(value.window);
        return;
    }
    for (attempt = 0; attempt < 2048; ++attempt)
    {
        tkui_widget *previous = app->state.menu_active;
        tkui_widget_id id = value.bar->state.tool_bar.overflow_menu_id;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_tool_bar_show_overflow(value.bar);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(app->state.menu_active == previous && tkui_menu_is_open(previous));
        CHECK(value.bar->state.tool_bar.overflow_menu_id == id);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(success);
    success = 0;
    for (attempt = 0; attempt < 64; ++attempt)
    {
        tkui_widget *previous = app->state.menu_active;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = popup_key(&value, TKUI_SDL_KEY_ENTER);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !value.changes && !value.clicks);
        CHECK(!tkui_get_checked(value.toggle));
        CHECK(app->state.menu_active == previous && tkui_menu_is_open(previous));
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(success && value.clicks == 1 && value.changes == 1);
    CHECK(tkui_tool_bar_show_overflow(value.bar) == TKUI_OK);
    value.close = 1;
    CHECK(popup_key(&value, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(value.window->state.dead && !value.window->native && value.clicks == 2);
}

/**
 * @brief Runs real popup checks and checks the balance of its own memory.
 * @return Zero on success, one on failure; SDL application is destroyed completely.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        model_cases(app);
        attached_cases(app);
        split_cases(app);
        allocation_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
