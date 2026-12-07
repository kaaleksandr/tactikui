/** @file test_sdl_app_menu_bar.c @brief Public SDL MenuBar: Model, Tree, Pixels and OOM. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_menu_bar_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_app_menu_panel_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/** @brief Borrowings are effective until app_destroy; model changes do not trigger callbacks. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *bar, *label, *button;
    SDL_Window *native;
    int commands, expected_id, clear_on_menu, close_on_menu;
    const char *expected_text;
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The source row number.
 * @return Returns nothing; outputs diagnostics and increases failures when failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the check once with the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Runs the current public loop until the specified SDL quit.
 * @param value Live visible scene; not NULL, callback can close by owner.
 * @return Returns nothing; checks for successful run.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(value->app) == 0);
}

/**
 * @brief Draws committed resources without re-layout and reads the actual SDL surface.
 * @param value A live visible scene with confirmed geometry; not NULL.
 * @return Independent ARGB8888 snapshot for free or NULL on error.
 */
static uint32_t *pixels(scene *value)
{
    SDL_Surface *surface;
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    uint32_t *result = (uint32_t *)malloc((size_t)width * height * sizeof(*result));
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                 value->app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 value->window) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface(value->native);
    CHECK(result && surface);
    if (!result || !surface || !SDL_LockSurface(surface))
    {
        free(result);
        return NULL;
    }
    CHECK(SDL_ConvertPixels(width,
                            height,
                            surface->format,
                            surface->pixels,
                            surface->pitch,
                            SDL_PIXELFORMAT_ARGB8888,
                            result,
                            width * 4));
    SDL_UnlockSurface(surface);
    return result;
}

/**
 * @brief Adds the copied root item or child to the public Menu model.
 * @param value Live UI thread scene; not NULL.
 * @param parent SUBMENU ID or -1 for root.
 * @param kind Permitted item type.
 * @param text The copyable strict UTF-8 text; not NULL.
 * @return A permanent ID or -1 with an error logged.
 */
static int append(scene *value, int parent, tkui_menu_item_kind kind, const char *text)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    item.kind = kind;
    item.text = text;
    item.command_id = 71;
    item.data = value;
    return tkui_menu_add_item_utf8(value->bar, parent, &item);
}

/**
 * @brief Checks the factory on each TUI allocation failure without changing the tree/ID.
 * @param value Live UI thread scene; not NULL.
 * @return Returns nothing; all temporary windows are destroyed.
 */
static void factory_transactions(scene *value)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 96 && !succeeded; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "bar OOM", 200, 100);
        tkui_widget_id previous_id = value->app->state.last_widget_id;
        size_t baseline = tkui_test_live_allocations();
        tkui_widget *bar;
        tkui_test_fail_allocations_after(attempt);
        bar = tkui_menu_bar(window);
        tkui_test_reset_allocations();
        if (!bar)
        {
            CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(value->app->state.last_widget_id == previous_id);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
        else
        {
            succeeded = 1;
            CHECK(bar->menu_bar && bar->menu_bar->metrics.height > 0);
        }
        tkui_window_destroy(window);
    }
    CHECK(succeeded);
}

/**
 * @brief Apply one public change to verify each OOM.
 * @param value Live visible scene; not NULL.
 * @param operation 0 ADD, 1 SET, 2 REMOVE, 3 CLEAR, 4 STYLE.
 * @return OK or error; the source properties for SET are borrowed only before the setter call.
 */
static tkui_status change(scene *value, int operation)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_style style = { 0 };
    item.kind = TKUI_MENU_SUBMENU;
    item.text = "A A\xcc\x81gy: a longer heading";
    switch (operation)
    {
        case 0:
            return append(value, -1, TKUI_MENU_COMMAND, "Added Agy") < 0
                       ? tkui_app_last_status(value->app)
                       : TKUI_OK;
        case 1:
            return tkui_menu_set_item_utf8(value->bar, 0, &item);
        case 2:
            return tkui_menu_remove_item(value->bar, 2);
        case 3:
            return tkui_menu_clear(value->bar);
        default:
            style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
            style.font_size = 21;
            style.padding = 7;
            return tkui_set_style(value->bar, &style);
    }
}

/**
 * @brief Checks the atomicity of all mutations and styles on a mixed scene with adjacent text.
 * @param value A live visible scene with four starting points; not NULL.
 * @param operation 0 ADD, 1 SET, 2 REMOVE, 3 CLEAR, 4 STYLE.
 * @return Returns nothing; each OOM saves the ready drawing without a new layout.
 */
static void mutation_transactions(scene *value, int operation)
{
    uint32_t *before = pixels(value);
    tkui_core_rect bar_bounds = value->bar->state.layout_bounds;
    tkui_core_rect label_bounds = value->label->state.layout_bounds;
    tkui_core_rect button_bounds = value->button->state.layout_bounds;
    size_t bytes = (size_t)value->window->size.pixel_width * value->window->size.pixel_height * 4;
    int attempt, succeeded = 0;
    int previous_count = tkui_menu_get_item_count(value->bar);
    for (attempt = 0; attempt < 192 && !succeeded; ++attempt)
    {
        tkui_menu_node *model = value->bar->state.menu.items;
        tkui_sdl_menu_bar_view *view = value->bar->menu_bar;
        tkui_caption_view *button_view = value->button->button->view;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = change(value, operation);
        tkui_test_reset_allocations();
        if (status != TKUI_OK)
        {
            uint32_t *after;
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(value->bar->state.menu.items == model && value->bar->menu_bar == view);
            CHECK(value->button->button->view == button_view);
            CHECK(!value->bar->pending_menu_bar && !value->button->button->pending_view);
            CHECK(tkui_menu_get_item_count(value->bar) == previous_count);
            CHECK(!memcmp(&bar_bounds, &value->bar->state.layout_bounds, sizeof(bar_bounds)));
            CHECK(!memcmp(&label_bounds, &value->label->state.layout_bounds, sizeof(label_bounds)));
            CHECK(!memcmp(
                &button_bounds, &value->button->state.layout_bounds, sizeof(button_bounds)));
            after = pixels(value);
            CHECK(before && after && !memcmp(before, after, bytes));
            free(after);
        }
        else
        {
            succeeded = 1;
            if (operation == 4)
            {
                /* Style is not a replacement of the Menu model and retains borrowed strings. */
                CHECK(value->bar->state.menu.items == model);
            }
        }
    }
    CHECK(succeeded && value->bar->menu_bar->prepared);
    free(before);
}

/**
 * @brief Checks properties, update-package, persistent IDs and classic/UTF-8 getter contracts.
 * @param value Live UI thread scene; not NULL.
 * @return Returns nothing; the MenuBar at the end contains the new submenu and its command.
 */
static void properties(scene *value)
{
    tkui_menu_item classic;
    tkui_menu_item_snapshot_utf8 snapshot = { 0 };
    int id;
    CHECK(tkui_get_kind(value->bar) == TKUI_MENU_BAR);
    CHECK(tkui_get_focus_policy(value->bar) == TKUI_FOCUS_STRONG);
    CHECK(tkui_menu_get_item_count(value->bar) == 0);
    CHECK(tkui_menu_get_item(value->bar, 0, &classic) == TKUI_ERROR_ARGUMENT);
    CHECK(append(value, 99, TKUI_MENU_COMMAND, "bad parent") == -1);
    CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    id = append(value, -1, TKUI_MENU_SUBMENU, "A\xd0\x96");
    CHECK(id == 5);
    CHECK(append(value, id, TKUI_MENU_COMMAND, "Agy") == 6);
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    CHECK(tkui_menu_get_parent_item_id(value->bar, 6) == 5);
    CHECK(tkui_menu_get_item_utf8(value->bar, 5, &snapshot) == TKUI_OK);
    CHECK(!strcmp(snapshot.item.text, "A\xd0\x96"));
    tkui_menu_item_snapshot_clear_utf8(&snapshot);
    CHECK(tkui_menu_get_item(value->bar, 5, &classic) == TKUI_OK);
    CHECK(classic.kind == TKUI_MENU_SUBMENU && classic.text[1] == 0x416);
}

/**
 * @brief Checks the independent MENU payload and allows the model/window to be removed from the callback.
 * @param event Borrowing event before return; not NULL.
 * @param context Borrowed scene before testing is complete; not NULL.
 * @return Returns nothing; the event text remains valid after the model is cleared.
 */
static void command(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    const char *text = value->expected_text ? value->expected_text : "Command Agy";
    CHECK(event->type == TKUI_MENU && event->source == value->bar);
    CHECK(event->index == value->expected_id && event->value == 71);
    CHECK(event->data == value);
    CHECK(event->text && !strcmp(event->text, text));
    CHECK(!tkui_menu_is_open(value->bar));
    ++value->commands;
    if (value->clear_on_menu)
    {
        CHECK(tkui_menu_clear(value->bar) == TKUI_OK);
        CHECK(!strcmp(event->text, text));
    }
    if (value->close_on_menu)
    {
        tkui_window_destroy(value->window);
        CHECK(!strcmp(event->text, text));
    }
}

/**
 * @brief Sets the synthetic key SDL owner after normalization of the activity queue.
 * @param value Live scene before possible closure from MENU; not NULL.
 * @param key SDL key code.
 * @param modifiers SDL modifier mask; AltGr includes Ctrl and is not a mnemonic.
 * @param repeat Non-zero sign of repeated DOWN.
 * @return Returns nothing; one loop performs DOWN and UP, repeat does not create a command.
 * @note The real OS focus is checked separately; here the activity of the logical router is set.
 */
static void modified_key(scene *value, SDL_Keycode key, SDL_Keymod modifiers, int repeat)
{
    SDL_Event event = { 0 };
    /* The deferred FOCUS_LOST OS otherwise erases the software focus before our FOCUS_GAINED. */
    SDL_PumpEvents();
    SDL_FlushEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = key;
    event.key.mod = modifiers;
    event.key.repeat = repeat != 0;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
    frame(value);
}

/**
 * @brief Sends a regular key without modifiers through the common SDL test script.
 * @param value Live scene before possible closure from MENU; not NULL.
 * @param key SDL key code, including the logical Unicode keys of the current layout.
 * @param repeat Non-zero sign of repeated DOWN.
 * @return Returns nothing; one loop processes DOWN and UP.
 */
static void key(scene *value, SDL_Keycode key, int repeat)
{
    modified_key(value, key, SDL_KMOD_NONE, repeat);
}

/**
 * @brief Checks the classic adapter with the same contract of the independent UTF-8 payload.
 * @param event Borrowed classic event before return; not NULL.
 * @param context Borrowed scene before testing is complete; not NULL.
 * @return Returns nothing; the time string is not held by the handler.
 */
static void command_classic(tkui_event *event, void *context)
{
    tkui_event_utf8 converted = { 0 };
    char text[64];
    CHECK(tkui_wide_to_utf8(event->text, text, sizeof(text)) > 0);
    converted.type = event->type;
    converted.source = event->source;
    converted.index = event->index;
    converted.value = event->value;
    converted.data = event->data;
    converted.text = text;
    command(&converted, context);
}

/**
 * @brief Checks the duration, retarget and absence of idle deadline of each header.
 * @param value Live placed scene without popup; not NULL.
 * @return Returns nothing; restores animation settings and neutral channels.
 */
static void motion(scene *value)
{
    tkui_sdl_menu_bar_item *item = &value->bar->menu_bar->items[0];
    uint64_t deadline = UINT64_MAX;
    int animated = value->app->state.animate_controls;
    int contrast = value->app->state.high_contrast;
    value->app->state.animate_controls = 1;
    value->app->state.high_contrast = 0;
    value->bar->state.hover = 1;
    value->bar->menu_hover = item->id;
    CHECK(tkui_sdl_app_menu_bar_motion(value->bar, 1000, &deadline, 0));
    CHECK(item->hover_motion.duration == 120 && deadline == 1015);
    value->bar->state.hover = 0;
    CHECK(tkui_sdl_app_menu_bar_motion(value->bar, 1060, NULL, 0));
    CHECK(item->hover_motion.from > 0 && item->hover_motion.from < 255);
    deadline = UINT64_MAX;
    CHECK(!tkui_sdl_app_menu_bar_motion(value->bar, 1300, &deadline, 0));
    CHECK(deadline == UINT64_MAX && !item->hover_motion.duration);
    value->bar->state.hover = value->bar->state.pressed = 1;
    value->bar->menu_pressed = item->id;
    CHECK(tkui_sdl_app_menu_bar_motion(value->bar, 1400, NULL, 0));
    CHECK(item->press_motion.duration == 85);
    value->app->state.high_contrast = 1;
    CHECK(!tkui_sdl_app_menu_bar_motion(value->bar, 1410, NULL, 0));
    CHECK(!item->hover_motion.duration && !item->press_motion.duration);
    value->app->state.high_contrast = 0;
    value->app->state.animate_controls = 0;
    value->bar->state.hover = value->bar->state.pressed = 0;
    CHECK(!tkui_sdl_app_menu_bar_motion(value->bar, 1420, NULL, 0));
    CHECK(!item->hover_motion.target && !item->press_motion.target);
    value->app->state.animate_controls = animated;
    value->app->state.high_contrast = contrast;
}

/**
 * @brief Sends the pointer to the center of the physical header through the real SDL queue.
 * @param value Live scene with prepared layout; not NULL.
 * @param id The persistent ID of an existing root header.
 * @param type SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_BUTTON_DOWN or UP.
 * @return Returns nothing; the callback can clear the model or close the owner.
 */
static void pointer(scene *value, int id, Uint32 type)
{
    SDL_Event event = { 0 };
    int index;
    for (index = 0; index < value->bar->menu_bar->count; ++index)
    {
        tkui_sdl_menu_bar_item *item = &value->bar->menu_bar->items[index];
        if (item->id == id)
        {
            float x =
                (float)(value->bar->state.layout_bounds.left + (item->left + item->right) / 2) *
                value->window->size.width / value->window->size.pixel_width;
            float y = (float)(value->bar->state.layout_bounds.top + 4) *
                      value->window->size.height / value->window->size.pixel_height;
            event.type = type;
            if (type == SDL_EVENT_MOUSE_MOTION)
            {
                event.motion.windowID = SDL_GetWindowID(value->native);
                event.motion.x = x;
                event.motion.y = y;
            }
            else
            {
                event.button.windowID = SDL_GetWindowID(value->native);
                event.button.button = SDL_BUTTON_LEFT;
                event.button.x = x;
                event.button.y = y;
            }
            CHECK(SDL_PushEvent(&event));
            frame(value);
            return;
        }
    }
    CHECK(0);
}

/**
 * @brief Checks Unicode mnemonics, duplicates, modifiers and searches for nested commands.
 * @param value Live placed scene with MENU handler; not NULL.
 * @param first The ID of the first SUBMENU with the &First caption and Command/Nested descendants.
 * @param child ID of Command Agy of the daughter team.
 * @param direct The ID of the root Command Agy command.
 * @param popups A non-zero value allows the actual window driver popup.
 * @return Returns nothing; the time items are deleted, the MENU counter is increased.
 */
static void character_input(scene *value, int first, int child, int direct, int popups)
{
    int before = value->commands;
    int duplicate = append(value, -1, TKUI_MENU_COMMAND, "Command Agy");
    int unicode;
    tkui_focus(value->bar);
    key(value, SDLK_HOME, 0);
    modified_key(value, SDLK_C, SDL_KMOD_CTRL | SDL_KMOD_ALT, 0);
    CHECK(value->commands == before && value->bar->menu_current == first);
    key(value, SDLK_C, 0);
    CHECK(value->commands == before && value->bar->menu_current == direct);
    key(value, SDLK_C, 0);
    CHECK(value->commands == before && value->bar->menu_current == duplicate);
    CHECK(tkui_menu_remove_item(value->bar, duplicate) == TKUI_OK);
    value->expected_id = direct;
    key(value, SDLK_C, 1);
    CHECK(value->commands == before);
    key(value, SDLK_C, 0);
    CHECK(value->commands == before + 1);
    unicode = append(value, -1, TKUI_MENU_COMMAND, "\xd0\x96");
    value->expected_id = unicode;
    value->expected_text = "\xd0\x96";
    tkui_focus(value->button);
    modified_key(value, (SDL_Keycode)0x0436, SDL_KMOD_ALT, 0);
    CHECK(value->commands == before + 2);
    CHECK(tkui_menu_remove_item(value->bar, unicode) == TKUI_OK);
    unicode = append(value, -1, TKUI_MENU_COMMAND, "\xf0\x90\x90\x80");
    value->expected_id = unicode;
    value->expected_text = "\xf0\x90\x90\x80";
    tkui_focus(value->button);
    modified_key(value, (SDL_Keycode)0x10428, SDL_KMOD_ALT, 0);
    CHECK(value->commands == before + 3);
    CHECK(tkui_menu_remove_item(value->bar, unicode) == TKUI_OK);
    value->expected_text = NULL;
    if (popups)
    {
        tkui_focus(value->button);
        modified_key(value, SDLK_F, SDL_KMOD_ALT, 0);
        CHECK(tkui_menu_is_open(value->bar) && value->bar->menu_current == first);
        key(value, SDLK_N, 0);
        CHECK(value->bar->menu_popup && value->bar->menu_popup->next);
        key(value, SDLK_ESCAPE, 0);
        value->expected_id = child;
        key(value, SDLK_C, 0);
        CHECK(value->commands == before + 4 && !tkui_menu_is_open(value->bar));
        duplicate = append(value, first, TKUI_MENU_COMMAND, "Command Agy");
        modified_key(value, SDLK_F, SDL_KMOD_ALT, 0);
        key(value, SDLK_C, 0);
        CHECK(value->bar->menu_popup && value->bar->menu_popup->selected == duplicate);
        key(value, SDLK_C, 0);
        CHECK(value->bar->menu_popup && value->bar->menu_popup->selected == child);
        CHECK(value->commands == before + 4);
        key(value, SDLK_RETURN, 0);
        CHECK(value->commands == before + 5);
        CHECK(tkui_menu_remove_item(value->bar, duplicate) == TKUI_OK);
    }
}

/**
 * @brief Checks navigation, DOWN commands, popup-transitions, OOM and callback removal owner.
 * @param value Live scene after model checks; not NULL, at the end the window is destroyed.
 * @return Returns nothing; dummy/offscreen checks input without unsupported popups.
 * @note The initial queue intentionally contains the delayed loss of focus of the previous frame.
 */
static void input(scene *value)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    int first, child, nested, second, disabled, direct, before;
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    SDL_Event pending = { 0 };
    CHECK(tkui_menu_clear(value->bar) == TKUI_OK);
    first = append(value, -1, TKUI_MENU_SUBMENU, "&First");
    child = append(value, first, TKUI_MENU_COMMAND, "Command Agy");
    nested = append(value, first, TKUI_MENU_SUBMENU, "Nested");
    CHECK(append(value, nested, TKUI_MENU_COMMAND, "Command Agy") >= 0);
    second = append(value, -1, TKUI_MENU_SUBMENU, "Second");
    CHECK(append(value, second, TKUI_MENU_CHECK, "Command Agy") >= 0);
    disabled = append(value, -1, TKUI_MENU_COMMAND, "Disabled");
    item.text = "Disabled";
    item.enabled = 0;
    CHECK(tkui_menu_set_item_utf8(value->bar, disabled, &item) == TKUI_OK);
    direct = append(value, -1, TKUI_MENU_COMMAND, "Command Agy");
    CHECK(tkui_on_event_utf8(value->bar, command, value, NULL) == TKUI_OK);
    frame(value);
    motion(value);
    tkui_focus(value->button);
    /* Reproduce the queue that occurs when the window is activated late in the full set. */
    pending.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    pending.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&pending));
    key(value, SDLK_F10, 0);
    CHECK(value->window->input.focused == value->bar->state.id);
    key(value, SDLK_F10, 0);
    CHECK(value->window->input.focused == value->button->state.id);
    key(value, SDLK_F10, 0);
    key(value, SDLK_ESCAPE, 0);
    CHECK(value->window->input.focused == value->button->state.id);
    key(value, SDLK_F10, 0);
    tkui_set_enabled(value->button, 0);
    key(value, SDLK_ESCAPE, 0);
    CHECK(value->window->input.focused == TKUI_WIDGET_ID_NONE);
    tkui_set_enabled(value->button, 1);
    CHECK(tkui_label_set_selectable(value->label, 1) == TKUI_OK);
    tkui_focus(value->label);
    key(value, SDLK_F10, 0);
    CHECK(tkui_label_set_selectable(value->label, 0) == TKUI_OK);
    key(value, SDLK_ESCAPE, 0);
    CHECK(value->window->input.focused == TKUI_WIDGET_ID_NONE);
    tkui_focus(value->button);
    key(value, SDLK_F10, 0);
    key(value, SDLK_HOME, 0);
    CHECK(value->bar->menu_current == first);
    key(value, SDLK_LEFT, 0);
    CHECK(value->bar->menu_current == direct && value->commands == 0);
    value->expected_id = direct;
    key(value, SDLK_SPACE, 1);
    CHECK(value->commands == 0);
    key(value, SDLK_SPACE, 0);
    CHECK(value->commands == 1);
    key(value, SDLK_RETURN, 0);
    CHECK(value->commands == 2);
    pointer(value, direct, SDL_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(value->commands == 3);
    pointer(value, direct, SDL_EVENT_MOUSE_BUTTON_UP);
    CHECK(value->commands == 3);
    key(value, SDLK_LEFT, 0);
    CHECK(value->bar->menu_current == second);
    key(value, SDLK_TAB, 0);
    CHECK(value->window->input.focused == value->button->state.id);
    key(value, SDLK_LALT, 0);
    CHECK(value->window->input.focused == value->bar->state.id);
    CHECK(tkui_menu_show(value->bar, value->button) == TKUI_ERROR_ARGUMENT);
    if (driver && strcmp(driver, "dummy") && strcmp(driver, "offscreen"))
    {
        tkui_sdl_menu_panel *previous;
        size_t live;
        key(value, SDLK_HOME, 0);
        key(value, SDLK_DOWN, 0);
        CHECK(tkui_menu_is_open(value->bar) && value->bar->menu_popup->parent_item == first);
        previous = value->bar->menu_popup;
        live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_menu_bar_step(value->bar, 1) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(value->bar->menu_popup == previous && value->bar->menu_current == first);
        CHECK(tkui_test_live_allocations() == live);
        {
            tkui_sdl_size size;
            int selected = previous->selected;
            previous->paint.scale += 1.0f;
            frame(value);
            CHECK(value->bar->menu_popup == previous && previous->selected == selected);
            CHECK(tkui_sdl_window_size(previous->native, &size) == TKUI_SDL_OK);
            CHECK(previous->paint.scale == size.display_scale);
        }
        key(value, SDLK_DOWN, 0);
        key(value, SDLK_RIGHT, 0);
        CHECK(value->bar->menu_popup && value->bar->menu_popup->next &&
              value->bar->menu_popup->next->parent_item == nested);
        key(value, SDLK_LEFT, 0);
        CHECK(value->bar->menu_popup && !value->bar->menu_popup->next &&
              value->bar->menu_current == first);
        key(value, SDLK_HOME, 0);
        key(value, SDLK_RIGHT, 0);
        CHECK(tkui_menu_is_open(value->bar) && value->bar->menu_current == second);
        key(value, SDLK_LEFT, 0);
        CHECK(tkui_menu_is_open(value->bar) && value->bar->menu_current == first);
        pointer(value, second, SDL_EVENT_MOUSE_MOTION);
        CHECK(tkui_menu_is_open(value->bar) && value->bar->menu_current == second);
        pointer(value, direct, SDL_EVENT_MOUSE_MOTION);
        CHECK(!tkui_menu_is_open(value->bar) && value->commands == 3);
        pointer(value, first, SDL_EVENT_MOUSE_BUTTON_DOWN);
        CHECK(tkui_menu_is_open(value->bar));
        value->expected_id = child;
        key(value, SDLK_RETURN, 0);
        CHECK(value->commands == 4 && !tkui_menu_is_open(value->bar));
        key(value, SDLK_HOME, 0);
        key(value, SDLK_DOWN, 0);
        tkui_set_enabled(value->bar, 0);
        CHECK(!tkui_menu_is_open(value->bar));
        tkui_set_enabled(value->bar, 1);
        key(value, SDLK_HOME, 0);
        key(value, SDLK_DOWN, 0);
        key(value, SDLK_ESCAPE, 0);
        CHECK(!tkui_menu_is_open(value->bar));
        CHECK(value->window->input.focused == value->button->state.id);
    }
    character_input(value,
                    first,
                    child,
                    direct,
                    driver && strcmp(driver, "dummy") && strcmp(driver, "offscreen"));
    before = value->commands;
    value->expected_id = direct;
    value->clear_on_menu = 1;
    CHECK(tkui_on_event(value->bar, command_classic, value, NULL) == TKUI_OK);
    tkui_focus(value->bar);
    key(value, SDLK_END, 0);
    pointer(value, direct, SDL_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(value->commands == before + 1 && tkui_menu_get_item_count(value->bar) == 0);
    value->clear_on_menu = 0;
    CHECK(tkui_on_event_utf8(value->bar, command, value, NULL) == TKUI_OK);
    value->expected_id = append(value, -1, TKUI_MENU_COMMAND, "Command Agy");
    frame(value);
    value->close_on_menu = 1;
    modified_key(value, SDLK_C, SDL_KMOD_ALT, 0);
    CHECK(value->commands == before + 2);
    value->window = NULL;
    value->bar = NULL;
    value->native = NULL;
}

/**
 * @brief Checks for early THREAD failure of new factory/model operations.
 * @param context Borrowed scene before SDL_WaitThread; not NULL.
 * @return 0; UI state remains unchanged, failures are read after join.
 */
static int SDLCALL worker(void *context)
{
    scene *value = (scene *)context;
    CHECK(!tkui_menu_bar(value->window));
    CHECK(tkui_menu_clear(value->bar) == TKUI_ERROR_THREAD);
    CHECK(!tkui_menu_get_item_count(value->bar));
    return 0;
}

/**
 * @brief Runs public MenuBar factory/mutation/render checks and monitors TUI leaks.
 * @return 0 on success, otherwise 1; app and SDL are destroyed before return.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    SDL_Thread *thread;
    int count, operation;
    size_t baseline = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public menu bar", 600, 400);
    value.bar = tkui_menu_bar(value.window);
    value.label = tkui_label_utf8(value.window, "A A\xcc\x81gy: neighboring label");
    value.button = tkui_button_utf8(value.window, "Agy neighboring button");
    CHECK(value.bar && value.label && value.button);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.bar && value.label && value.button && value.native)
    {
        factory_transactions(&value);
        CHECK(append(&value, -1, TKUI_MENU_SUBMENU, "First Agy") == 0);
        CHECK(append(&value, 0, TKUI_MENU_COMMAND, "Child Agy") == 1);
        CHECK(append(&value, -1, TKUI_MENU_COMMAND, "Second Agy") == 2);
        CHECK(append(&value, -1, TKUI_MENU_COMMAND, "Third Agy") == 3);
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        for (operation = 0; operation < 3; ++operation)
        {
            mutation_transactions(&value, operation);
        }
        mutation_transactions(&value, 4);
        mutation_transactions(&value, 3);
        properties(&value);
        thread = SDL_CreateThread(worker, "menu bar thread", &value);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        input(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
