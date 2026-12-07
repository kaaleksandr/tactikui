/** @file test_sdl_app_menu.c @brief Public SDL Menu model without text/catalog and popup resources. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int failures;
static const char sample[] = "A\xd0\x96\xf0\x9f\x9a\x80";

/** @brief Borrowing handles and the own snapshot live until app_destroy/clear in main. */
typedef struct menu_scene
{
    tkui_window *window;
    tkui_widget *menu;
    tkui_menu_item_snapshot_utf8 snapshot;
    int command, closes;
} menu_scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed checked expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; increases failures and writes stderr on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once with the row number for diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Forbids measuring the neighbor when creating a hidden menu model that is not part of the layout.
 * @param widget Borrowed live Spacer; not NULL.
 * @param available Available width in physical pixels or -1; not used.
 * @param vertical Zero for width, one for height; not used.
 * @param extent Required exit; error preserves it.
 * @param context Not used; NULL allowed.
 * @return MEMORY without changing the tree and allocating resources; the menu factory should not call it.
 */
static tkui_status measure_failure(
    const tkui_widget *widget, int available, int vertical, int *extent, void *context)
{
    (void)widget;
    (void)available;
    (void)vertical;
    (void)extent;
    (void)context;
    return TKUI_ERROR_MEMORY;
}

/**
 * @brief Checks the THREAD before reading the item and snapshot arguments.
 * @param context Borrowed from menu_scene; main thread waits for SDL_WaitThread.
 * @return 0 if THREAD is correct for all commands, otherwise 1; UI state remains unchanged.
 */
static int foreign_thread(void *context)
{
    menu_scene *scene = (menu_scene *)context;
    if (tkui_menu_set_item_utf8(scene->menu, scene->command, NULL) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_menu_get_item_utf8(scene->menu, scene->command, NULL) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_set_context_menu(scene->menu, NULL) != TKUI_ERROR_THREAD ||
        tkui_button_set_menu(scene->menu, NULL) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    return tkui_menu_clear(scene->menu) != TKUI_ERROR_THREAD;
}

/**
 * @brief Fills the menu during CLOSE and checks its deferred release on destroy.
 * @param event Borrowed UTF-8 CLOSE snapshot of current UI thread; not NULL.
 * @param context Borrowed menu_scene before main ends; not NULL.
 * @return Returns nothing; the window closes, the independent snapshot remains on the scene.
 */
static void close_window(tkui_event_utf8 *event, void *context)
{
    menu_scene *scene = (menu_scene *)context;
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    CHECK(event->type == TKUI_CLOSE);
    ++scene->closes;
    item.text = sample;
    scene->command = tkui_menu_add_item_utf8(scene->menu, -1, &item);
    CHECK(scene->command >= 0);
    CHECK(tkui_menu_get_item_utf8(scene->menu, scene->command, &scene->snapshot) == TKUI_OK);
    tkui_window_destroy(scene->window);
    CHECK(scene->window->state.dead && scene->window->native && scene->menu->state.dead);
    CHECK(scene->menu->state.menu.items);
    CHECK(tkui_menu_clear(scene->menu) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks rollback of each UTF-8 add/set allocation without changing the previous item/ID.
 * @param scene Borrowed live scene from menu/command; not NULL.
 * @return Returns nothing; successful addition is deleted, original caption is preserved.
 */
static void test_failures(menu_scene *scene)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    int attempt, succeeded = 0;
    item.text = item.icon_text = item.shortcut_text = sample;
    for (attempt = 0; attempt < 16; ++attempt)
    {
        int id, next = scene->menu->state.menu.next_item_id;
        int count = tkui_menu_get_item_count(scene->menu);
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after((size_t)attempt);
        id = tkui_menu_add_item_utf8(scene->menu, -1, &item);
        tkui_test_reset_allocations();
        if (id >= 0)
        {
            succeeded = 1;
            CHECK(id == next && tkui_menu_remove_item(scene->menu, id) == TKUI_OK);
            break;
        }
        CHECK(tkui_app_last_status(scene->menu->state.app) == TKUI_ERROR_MEMORY);
        CHECK(scene->menu->state.menu.next_item_id == next &&
              tkui_menu_get_item_count(scene->menu) == count &&
              tkui_test_live_allocations() == live);
    }
    CHECK(succeeded);
    succeeded = 0;
    for (attempt = 0; attempt < 16; ++attempt)
    {
        tkui_status status;
        tkui_menu_item previous, current;
        size_t live = tkui_test_live_allocations();
        CHECK(tkui_menu_get_item(scene->menu, scene->command, &previous) == TKUI_OK);
        tkui_test_fail_allocations_after((size_t)attempt);
        status = tkui_menu_set_item_utf8(scene->menu, scene->command, &item);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == live);
        CHECK(tkui_menu_get_item(scene->menu, scene->command, &current) == TKUI_OK &&
              current.text == previous.text && current.icon_text == previous.icon_text &&
              current.shortcut_text == previous.shortcut_text);
    }
    CHECK(succeeded);
}

/**
 * @brief Checks for missing ID, window/application area and no context menu inheritance.
 * @param scene Borrowed live scene of UI thread with menu; not NULL.
 * @param owner Borrowed Spacer of the source window; not NULL, only allowed for context API.
 * @return Returns nothing; temporary applications/windows are released, the source model is alive.
 */
static void test_bindings(menu_scene *scene, tkui_widget *owner)
{
    tkui_app *app = scene->menu->state.app, *other_app;
    tkui_window *other_window, *foreign_window;
    tkui_widget *root = tkui_window_root(scene->window), *other_menu, *foreign_menu;
    CHECK(!tkui_get_context_menu(owner) && !tkui_get_context_menu(root));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_context_menu(root, scene->menu) == TKUI_OK);
    CHECK(tkui_get_context_menu(root) == scene->menu && !tkui_get_context_menu(owner));
    CHECK(tkui_set_context_menu(owner, scene->menu) == TKUI_OK);
    CHECK(tkui_get_context_menu(owner) == scene->menu);
    tkui_test_reset_allocations();
    CHECK(tkui_button_set_menu(owner, scene->menu) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_button_get_menu(owner) && tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_context_menu(owner, owner) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_get_context_menu(owner) == scene->menu);
    CHECK(tkui_set_context_menu(NULL, scene->menu) == TKUI_ERROR_ARGUMENT);
    /* Simultaneously removed logically until collector: get does not hold the dead model. */
    scene->menu->state.dead = 1;
    CHECK(!tkui_get_context_menu(owner) && tkui_app_last_status(app) == TKUI_OK);
    scene->menu->state.dead = 0;
    owner->state.context_menu_id = owner->state.id;
    CHECK(!tkui_get_context_menu(owner) && tkui_app_last_status(app) == TKUI_OK);
    CHECK(tkui_set_context_menu(owner, scene->menu) == TKUI_OK);
    other_window = tkui_window_create_utf8(app, "same app, different window", 160, 96);
    CHECK(other_window);
    if (other_window)
    {
        other_menu = tkui_menu(other_window);
        CHECK(other_menu);
        CHECK(tkui_set_context_menu(owner, other_menu) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_get_context_menu(owner) == scene->menu);
        tkui_window_destroy(other_window);
    }
    other_app = tkui_app_create();
    CHECK(other_app);
    if (other_app)
    {
        foreign_window = tkui_window_create_utf8(other_app, "different app", 160, 96);
        CHECK(foreign_window);
        if (foreign_window)
        {
            CHECK(tkui_spacer(foreign_window));
            foreign_menu = tkui_menu(foreign_window);
            CHECK(foreign_menu && foreign_menu->state.id == scene->menu->state.id);
            CHECK(tkui_set_context_menu(owner, foreign_menu) == TKUI_ERROR_ARGUMENT);
            CHECK(tkui_get_context_menu(owner) == scene->menu);
        }
        tkui_app_destroy(other_app);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_widget *button = tkui_button_utf8(scene->window, "Menu owner");
        CHECK(button);
        if (button)
        {
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_button_set_menu(button, scene->menu) == TKUI_OK);
            CHECK(tkui_button_get_menu(button) == scene->menu && !tkui_get_context_menu(button));
            CHECK(tkui_set_context_menu(button, scene->menu) == TKUI_OK);
            CHECK(tkui_button_set_menu(button, NULL) == TKUI_OK && !tkui_button_get_menu(button));
            CHECK(tkui_get_context_menu(button) == scene->menu);
            tkui_test_reset_allocations();
        }
    }
#endif
    CHECK(tkui_set_context_menu(owner, NULL) == TKUI_OK && !tkui_get_context_menu(owner));
    CHECK(tkui_get_context_menu(root) == scene->menu);
}

/**
 * @brief Tests classic/UTF-8 model without measuring neighbors, OOM, stream and callback lifetime.
 * @return 0 on success, otherwise 1; all TUI resources are returned to the original baseline.
 */
int main(void)
{
    tkui_app *app;
    menu_scene scene = { 0 };
    tkui_widget *first, *second;
    tkui_menu_item item = tkui_menu_item_default(), read;
    tkui_menu_item_utf8 utf8 = tkui_menu_item_default_utf8();
    tkui_layout layout = tkui_layout_default();
    tkui_widget_id previous_id;
    SDL_Thread *worker;
    size_t baseline = tkui_test_live_allocations(), live;
    int parent, child, result = -1;
    app = tkui_app_create();
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    scene.window = tkui_window_create_utf8(app, "SDL Menu model", 320, 240);
    CHECK(scene.window);
    if (!scene.window)
    {
        tkui_app_destroy(app);
        return 1;
    }
    first = tkui_spacer(scene.window);
    CHECK(first);
    if (!first)
    {
        tkui_app_destroy(app);
        return 1;
    }
    previous_id = app->state.last_widget_id;
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_menu(scene.window));
    tkui_test_reset_allocations();
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY &&
          app->state.last_widget_id == previous_id && tkui_test_live_allocations() == live);
    first->measure = measure_failure;
    first->state.layout.width = TKUI_AUTO;
    /* The hidden model is not involved in the placement and should not cause a failing measure neighbor. */
    scene.menu = tkui_menu(scene.window);
    CHECK(scene.menu && tkui_app_last_status(app) == TKUI_OK &&
          app->state.last_widget_id == previous_id + 1);
    first->measure = NULL;
    second = tkui_spacer(scene.window);
    CHECK(scene.menu && second);
    if (!scene.menu || !second)
    {
        tkui_app_destroy(app);
        return 1;
    }
    CHECK(tkui_get_kind(scene.menu) == TKUI_MENU_FLYOUT && !tkui_get_visible(scene.menu));
    CHECK(!tkui_menu(scene.menu));
    layout.width = TKUI_FILL;
    layout.height = 20;
    layout.grow = 0;
    CHECK(tkui_set_layout(first, &layout) == TKUI_OK &&
          tkui_set_layout(second, &layout) == TKUI_OK);
    tkui_set_visible(scene.menu, 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK && !scene.menu->state.layout_placed);
    CHECK(second->state.layout_bounds.top - first->state.layout_bounds.bottom ==
          tkui_sdl_app_px(scene.window, tkui_window_root(scene.window)->state.layout.gap));
    item.kind = TKUI_MENU_SUBMENU;
    item.text = L"\u0416\U0001F680";
    parent = tkui_menu_add_item(scene.menu, -1, &item);
    utf8.text = sample;
    child = tkui_menu_add_item_utf8(scene.menu, parent, &utf8);
    scene.command = tkui_menu_add_item_utf8(scene.menu, -1, &utf8);
    CHECK(parent == 0 && child == 1 && scene.command == 2 &&
          tkui_menu_get_item_count(scene.menu) == 3);
    CHECK(tkui_menu_get_parent_item_id(scene.menu, child) == parent &&
          tkui_menu_get_parent_item_id(scene.menu, parent) == -1);
    CHECK(tkui_menu_get_item(scene.menu, parent, &read) == TKUI_OK &&
          !wcscmp(read.text, item.text));
    CHECK(tkui_menu_get_item_utf8(scene.menu, scene.command, &scene.snapshot) == TKUI_OK &&
          !strcmp(scene.snapshot.item.text, sample));
    utf8.text = "\xc0\xaf";
    CHECK(tkui_menu_set_item_utf8(scene.menu, scene.command, &utf8) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_menu_add_item_utf8(first, -1, &utf8) == -1 &&
          tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    worker = SDL_CreateThread(foreign_thread, "menu-thread", &scene);
    CHECK(worker);
    if (worker)
    {
        SDL_WaitThread(worker, &result);
        CHECK(result == 0);
    }
    test_failures(&scene);
    test_bindings(&scene, first);
    /* The model and closure are available without text; a non-empty popup explicitly indicates the absence of a renderer. */
    CHECK(tkui_menu_hide(scene.menu) == TKUI_OK && !tkui_menu_is_open(scene.menu));
#ifndef TACTIK_SDL_APP_TEXT
    tkui_window_show(scene.window);
    CHECK(tkui_menu_show(scene.menu, first) == TKUI_ERROR_UNSUPPORTED);
    tkui_set_visible(scene.window, 0);
#endif
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_menu_remove_item(scene.menu, parent) == TKUI_OK);
    CHECK(tkui_menu_get_item_count(scene.menu) == 1);
    CHECK(tkui_menu_clear(scene.menu) == TKUI_OK && tkui_menu_clear(scene.menu) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!strcmp(scene.snapshot.item.text, sample));
    CHECK(tkui_on_event_utf8(scene.window, close_window, &scene, NULL) == TKUI_OK);
    tkui_window_close(scene.window);
    CHECK(scene.closes == 1 && scene.window->state.dead && !scene.window->native);
    CHECK(!strcmp(scene.snapshot.item.text, sample));
    tkui_app_destroy(app);
    tkui_menu_item_snapshot_clear_utf8(&scene.snapshot);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
