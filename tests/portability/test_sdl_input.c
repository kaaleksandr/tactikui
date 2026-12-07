/**
 * @file test_sdl_input.c
 * @brief Checks the path SDL queue -> common input -> logical tree and public callback.
 * @note Insert events do not check for the actual IME or window system capture.
 */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_input.h"
#include <tactik/core/tkui_events.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief The minimal backend stores the real state and actual geometry without HWND. */
struct tkui_widget
{
    tkui_widget_state state;
    tkui_core_rect bounds, clip;
    int target, blocks_input, pressable, custom_capture;
};

/** @brief Attachments are only triggered by the explicitly selected callback and only once. */
typedef enum test_action
{
    ACTION_NONE,
    ACTION_NEST_POINTER,
    ACTION_REPLACE_BINDING,
    ACTION_DELETE_SOURCE,
    ACTION_CONSUME_UP,
    ACTION_MOVE_ON_UP,
    ACTION_MOVE_ON_HOVER,
    ACTION_CANCEL_CHECK,
    ACTION_CANCEL_FOCUS,
    ACTION_DETACH
} test_action;

/** @brief All borrowed router data live until returned from the in-built delivery. */
typedef struct test_scene
{
    tkui_sdl_window *window;
    SDL_Window *native;
    tkui_sdl_input input;
    tkui_core_tree tree;
    tkui_widget root, first, second, overlay;
    tkui_binding *retired;
    tkui_sdl_size size;
    int depth, first_clicks, second_clicks, replacement_clicks, redraws, text_events;
    tkui_widget_id text_target;
    test_action action;
    char last_text[64];
} test_scene;

static int failures;

/**
 * @brief Recordes clear diagnostics of a failed request.
 * @param condition Nonzero on success.
 * @param expression Borrowed description; not NULL.
 * @param line The test line number.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "line %d: %s; SDL: %s\n", line, expression, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the tested expression once and saves the diagnostic string. */
#define CHECK(condition) check((condition) != 0, #condition, __LINE__)

/**
 * @brief Reads the actual embedded-state links.
 * @param node Borrowed tkui_widget; not NULL.
 * @param snapshot Required full-frame receiver.
 * @param context Not used; NULL allowed.
 * @return Returns nothing; no user code is called.
 */
static void read_tree(const void *node, tkui_core_tree_state *snapshot, void *context)
{
    const tkui_widget *widget = (const tkui_widget *)node;
    (void)context;
    tkui_widget_state_read_tree(&widget->state, snapshot);
}

/**
 * @brief Writes the connections to the unique state of the node.
 * @param node Modifiable tkui_widget; not NULL.
 * @param links Mandatory non-dependent links.
 * @param context Not used; NULL allowed.
 * @return It returns nothing; the possession of memory does not change.
 */
static void write_tree(void *node, const tkui_core_tree_links *links, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    (void)context;
    tkui_widget_state_write_links(&widget->state, links);
}

/**
 * @brief Provides actual geometry and focus permissibility independent of the SDL window.
 * @param node Borrowed from the active tkui_widget; not NULL.
 * @param target Required receiver of all fields of the image.
 * @param context Borrowed test_scene; not NULL.
 * @return Returns nothing; the tree state is not changed.
 */
static void read_target(void *node, tkui_sdl_input_target *target, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    test_scene *scene = (test_scene *)context;
    memset(target, 0, sizeof(*target));
    target->state = &widget->state;
    target->hit.bounds = widget->bounds;
    target->hit.clip = widget->clip;
    target->hit.alive = !widget->state.dead;
    target->hit.visible = widget->state.visible;
    target->hit.enabled = widget->state.enabled;
    target->hit.target = widget->target;
    target->hit.blocks_input = widget->blocks_input;
    target->focus.policy = widget->state.focus_policy;
    target->focus.alive = !widget->state.dead;
    target->focus.enabled = tkui_core_tree_enabled(&scene->tree, widget);
    target->focus.visible = tkui_core_tree_visible(&scene->tree, widget, NULL, NULL);
    target->focus.focusable = widget->state.kind == TKUI_BUTTON;
    target->focus.tab_stop = 1;
    target->pressable = widget->pressable;
    target->custom_capture = widget->custom_capture;
    /* The policy is taken from the single core record, as in the public SDL backend. */
    target->click_mode = widget->state.button.click_mode;
    target->track_press_inside = widget->state.kind == TKUI_BUTTON;
    target->keys_down = TKUI_PRESS_KEY_SPACE | TKUI_PRESS_KEY_ENTER;
    target->keys_up = target->keys_down;
}

/**
 * @brief Considers delivery through the new binding after replacement within the old callback.
 * @param event Modifiable public TKUI_CLICK; not NULL.
 * @param context Borrowed test_scene; not NULL.
 * @return Returns nothing; increases the counter of the new handler record.
 */
static void replacement_handler(tkui_event *event, void *context)
{
    test_scene *scene = (test_scene *)context;
    CHECK(scene->depth > 0 && event->type == TKUI_CLICK && event->source == &scene->second);
    ++scene->replacement_clicks;
}

/**
 * @brief Provides the component action and on request changes the binding or removes the source.
 * @param event Borrowed TKUI_CLICK from live source; not NULL.
 * @param context Borrowed test_scene; not NULL.
 * @return Returns nothing; release of removed records is postponed until the end of the route.
 */
static void click_handler(tkui_event *event, void *context)
{
    test_scene *scene = (test_scene *)context;
    tkui_widget *source = event->source;
    CHECK(scene->depth > 0 && event->type == TKUI_CLICK);
    CHECK(source == &scene->first || source == &scene->second);
    if (source == &scene->first)
    {
        ++scene->first_clicks;
    }
    else if (source == &scene->second)
    {
        ++scene->second_clicks;
    }
    if (scene->action == ACTION_REPLACE_BINDING)
    {
        scene->action = ACTION_NONE;
        CHECK(tkui_events_replace(
                  &source->state.binding, &scene->retired, replacement_handler, scene, NULL) ==
              TKUI_OK);
        CHECK(scene->retired != NULL);
    }
    else if (scene->action == ACTION_DELETE_SOURCE)
    {
        scene->action = ACTION_NONE;
        source->state.dead = 1;
        CHECK(tkui_core_tree_detach(&scene->tree, source, 1));
        CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    }
}

/**
 * @brief Implements backend effects and checks re-entry into routing.
 * @param node The recipient of the current effect; not NULL, borrowed until returned.
 * @param notice The type of effect or raw event.
 * @param event Borrowed SDL snapshot or NULL for software effect.
 * @param context Borrowed test_scene; not NULL.
 * @return 1 only for clearly absorbed release; otherwise 0.
 */
static int notify_target(void *node,
                         tkui_sdl_input_notice notice,
                         const tkui_sdl_event *event,
                         void *context)
{
    test_scene *scene = (test_scene *)context;
    tkui_widget *widget = (tkui_widget *)node;
    CHECK(scene->depth > 0);
    if (notice == TKUI_SDL_INPUT_ACTIVATE)
    {
        tkui_event action = { 0 };
        action.type = TKUI_CLICK;
        action.source = widget;
        CHECK(tkui_events_dispatch(&scene->depth, widget->state.binding, &action));
    }
    else if (notice == TKUI_SDL_INPUT_REDRAW)
    {
        ++scene->redraws;
        if (scene->action == ACTION_CANCEL_CHECK || scene->action == ACTION_CANCEL_FOCUS)
        {
            test_action action = scene->action;
            scene->action = ACTION_NONE;
            CHECK(!scene->input.captured && !scene->input.key_owner && !scene->input.held_key);
            CHECK(!scene->first.state.pressed && !scene->second.state.pressed);
            if (action == ACTION_CANCEL_FOCUS)
            {
                CHECK(tkui_sdl_input_focus(&scene->input, scene->second.state.id) == TKUI_SDL_OK);
            }
        }
        if (scene->action == ACTION_MOVE_ON_HOVER && widget == &scene->second &&
            widget->state.hover)
        {
            scene->action = ACTION_NONE;
            /* The callback intentionally does not call refresh: the current route rereads the geometry. */
            widget->bounds.left = widget->bounds.right;
        }
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        if (event->type == TKUI_SDL_EVENT_TEXT)
        {
            size_t length = event->text ? strlen(event->text) : 0;
            CHECK(event->text && length < sizeof(scene->last_text));
            if (event->text && length < sizeof(scene->last_text))
            {
                memcpy(scene->last_text, event->text, length + 1);
            }
            ++scene->text_events;
            scene->text_target = widget->state.id;
        }
        if (scene->action == ACTION_NEST_POINTER && widget == &scene->first &&
            event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            tkui_sdl_event nested = *event;
            scene->action = ACTION_NONE;
            nested.x = scene->size.width * 0.75f;
            nested.y = scene->size.height * 0.75f;
            CHECK(tkui_sdl_input_handle(&scene->input, &nested) == TKUI_SDL_OK);
        }
        else if (scene->action == ACTION_CONSUME_UP &&
                 (event->type == TKUI_SDL_EVENT_POINTER_UP || event->type == TKUI_SDL_EVENT_KEY_UP))
        {
            scene->action = ACTION_NONE;
            return 1;
        }
        else if (scene->action == ACTION_MOVE_ON_UP && event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            scene->action = ACTION_NONE;
            /* Release should not activate the previous hit after changing bounds. */
            widget->bounds.left = widget->bounds.right;
        }
        else if (scene->action == ACTION_DETACH)
        {
            scene->action = ACTION_NONE;
            tkui_sdl_input_detach(&scene->input);
        }
    }
    return 0;
}

/**
 * @brief Passes the inserted event through the current queue and SDL translation.
 * @param scene The active test scene; not NULL.
 * @param native A required SDL event with the scene window ID; copied to the queue.
 * @param expected The expected semantic type.
 * @return Returns nothing; timeout is limited to one second.
 * @note External desktop notifications do not affect the deterministic scenario.
 */
static void route_native(test_scene *scene, SDL_Event *native, tkui_sdl_event_type expected)
{
    tkui_sdl_event event = { 0 };
    uint64_t started = tkui_sdl_ticks();
    int received = 0;
    CHECK(SDL_PushEvent(native));
    while (tkui_sdl_ticks() - started < 1000)
    {
        tkui_sdl_status status = tkui_sdl_wait(&event, 25);
        CHECK(status == TKUI_SDL_OK || status == TKUI_SDL_TIMEOUT);
        if (status != TKUI_SDL_OK && status != TKUI_SDL_TIMEOUT)
        {
            break;
        }
        if (status == TKUI_SDL_OK && event.type == expected && event.window == scene->window)
        {
            received = 1;
            CHECK(tkui_sdl_input_handle(&scene->input, &event) == TKUI_SDL_OK);
            break;
        }
    }
    CHECK(received && !scene->depth);
    tkui_sdl_event_clear(&event);
}

/**
 * @brief Inserts the pointer button action in fractions of the window size, not the framebuffer.
 * @param scene The current scene; not NULL.
 * @param down Non-zero value pushes the button, zero releases.
 * @param button The SDL button number; unsupported numbers are allowed for filter testing.
 * @param x The percentage of the window width, can be negative or greater than one.
 * @param y The percentage of the window height, can be negative or greater than one.
 * @return Returns nothing; the event passes through the queue and the router synchronously.
 */
static void pointer_button(test_scene *scene, int down, Uint8 button, float x, float y)
{
    SDL_Event native = { 0 };
    native.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    native.button.windowID = SDL_GetWindowID(scene->native);
    native.button.button = button;
    native.button.x = scene->size.width * x;
    native.button.y = scene->size.height * y;
    route_native(scene, &native, down ? TKUI_SDL_EVENT_POINTER_DOWN : TKUI_SDL_EVENT_POINTER_UP);
}

/**
 * @brief Inserts a command key without generating TEXT.
 * @param scene The current scene; not NULL.
 * @param down Non-zero values are set by keydown, zero by keyup.
 * @param code The SDL logic key.
 * @param modifiers The mask of the modifiers of the event itself.
 * @param repeat A non-zero value sets the keydown repeat.
 * @return Returns nothing; the event is processed synchronously.
 */
static void key(test_scene *scene, int down, SDL_Keycode code, SDL_Keymod modifiers, int repeat)
{
    SDL_Event native = { 0 };
    native.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    native.key.windowID = SDL_GetWindowID(scene->native);
    native.key.key = code;
    native.key.mod = modifiers;
    native.key.repeat = repeat != 0;
    route_native(scene, &native, down ? TKUI_SDL_EVENT_KEY_DOWN : TKUI_SDL_EVENT_KEY_UP);
}

/**
 * @brief Passes the window state event without fictitious pointer coordinates.
 * @param scene The current scene; not NULL.
 * @param native_type The SDL window event type.
 * @param type The corresponding semantic type of the service.
 * @return Returns nothing; the event passes the current queue.
 */
static void window_event(test_scene *scene, Uint32 native_type, tkui_sdl_event_type type)
{
    SDL_Event native = { 0 };
    native.type = native_type;
    native.window.windowID = SDL_GetWindowID(scene->native);
    route_native(scene, &native, type);
}

/**
 * @brief Releases handlers only after all nested routes have been completed.
 * @param scene The current scene with depth == 0; not NULL.
 * @return Returns nothing; the retired queue is emptied.
 */
static void collect_bindings(test_scene *scene)
{
    tkui_binding *binding;
    CHECK(!scene->depth);
    while ((binding = tkui_events_take_retired(&scene->retired)) != NULL)
    {
        ++scene->depth;
        tkui_events_dispose(binding);
        --scene->depth;
    }
}

/**
 * @brief Checks clip, disabled overlay, override, and physical capture independence.
 * @param scene A ready scene with two buttons; not NULL.
 * @return It returns nothing; snapshots and callbacks are checked through common assistants.
 */
static void test_pointer(test_scene *scene)
{
    SDL_Event native = { 0 };
    int before;
    native.type = SDL_EVENT_MOUSE_MOTION;
    native.motion.windowID = SDL_GetWindowID(scene->native);
    native.motion.x = scene->size.width * 0.25f;
    native.motion.y = scene->size.height * 0.25f;
    route_native(scene, &native, TKUI_SDL_EVENT_POINTER_MOVE);
    CHECK(scene->input.hovered == scene->first.state.id && scene->first.state.hover);
    scene->first.state.visible = 0;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(!scene->input.hovered && !scene->first.state.hover);
    scene->first.state.visible = 1;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(scene->input.hovered == scene->first.state.id && scene->first.state.hover);
    window_event(scene, SDL_EVENT_WINDOW_MOUSE_LEAVE, TKUI_SDL_EVENT_POINTER_LEAVE);
    CHECK(!scene->input.hovered && !scene->first.state.hover);
    window_event(scene, SDL_EVENT_WINDOW_MOUSE_ENTER, TKUI_SDL_EVENT_POINTER_ENTER);
    CHECK(!scene->input.hovered);

    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.25f, 0.25f);
    CHECK(scene->input.captured == scene->first.state.id && scene->first.state.pressed);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.25f, 0.25f);
    CHECK(scene->first_clicks == 1 && !scene->first.state.pressed && !scene->input.captured);
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.25f, 0.25f);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 1.1f, 1.1f);
    CHECK(scene->first_clicks == 1 && !scene->first.state.pressed && !scene->input.captured);

    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.25f, 0.75f);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.25f, 0.75f);
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.125f);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.125f);
    CHECK(scene->first_clicks == 1 && !scene->second_clicks && !scene->input.captured);
    pointer_button(scene, 1, 6, 0.75f, 0.75f);
    pointer_button(scene, 0, 6, 0.75f, 0.75f);
    CHECK(!scene->second_clicks && !scene->second.state.pressed && !scene->input.captured);

    before = scene->second_clicks;
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    scene->action = ACTION_CONSUME_UP;
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == before && !scene->second.state.pressed && !scene->input.captured);

    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    window_event(scene, SDL_EVENT_WINDOW_FOCUS_LOST, TKUI_SDL_EVENT_FOCUS_LOST);
    CHECK(!scene->second.state.pressed && !scene->input.captured);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == before);
    window_event(scene, SDL_EVENT_WINDOW_FOCUS_GAINED, TKUI_SDL_EVENT_FOCUS_GAINED);
}

/**
 * @brief Checks Tab/ShiftTab, repeat, foreign keyup and independent UTF-8 delivery.
 * @param scene A ready scene; not NULL.
 * @return Returns nothing; raw TEXT is copied until the SDL snapshot is released.
 */
static void test_keyboard(test_scene *scene)
{
    SDL_Event native = { 0 };
    int before = scene->second_clicks;
    CHECK(tkui_sdl_input_focus(&scene->input, 0) == TKUI_SDL_OK);
    key(scene, 1, SDLK_TAB, 0, 0);
    CHECK(scene->input.focused == scene->first.state.id);
    key(scene, 1, SDLK_TAB, SDL_KMOD_SHIFT, 0);
    CHECK(scene->input.focused == scene->second.state.id);
    key(scene, 1, SDLK_SPACE, 0, 0);
    key(scene, 1, SDLK_SPACE, 0, 1);
    key(scene, 0, SDLK_RETURN, 0, 0);
    CHECK(scene->second_clicks == before && scene->second.state.pressed);
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(scene->second_clicks == before + 1 && !scene->second.state.pressed);
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(scene->second_clicks == before + 1 && !scene->text_events);

    key(scene, 1, SDLK_SPACE, 0, 0);
    scene->action = ACTION_CONSUME_UP;
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(scene->second_clicks == before + 1 && !scene->second.state.pressed);
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(scene->second_clicks == before + 1);

    native.type = SDL_EVENT_TEXT_INPUT;
    native.text.windowID = SDL_GetWindowID(scene->native);
    native.text.text = "\xd0\x96\xf0\x9f\x98\x80";
    route_native(scene, &native, TKUI_SDL_EVENT_TEXT);
    CHECK(scene->text_events == 1 && strcmp(scene->last_text, native.text.text) == 0);
}

/**
 * @brief Checks the change of capabilities, own capture and geometry before action.
 * @param scene A ready-made scene with live buttons; not NULL.
 * @return Returns nothing; at the end restores the pressable and the geometry of the second node.
 */
static void test_mutated_target(test_scene *scene)
{
    tkui_core_rect bounds = scene->second.bounds;
    SDL_Event text = { 0 };
    int before = scene->second_clicks;
    int text_before = scene->text_events;
    CHECK(tkui_sdl_input_focus(&scene->input, scene->second.state.id) == TKUI_SDL_OK);
    key(scene, 1, SDLK_SPACE, 0, 0);
    CHECK(scene->second.state.pressed);
    scene->second.pressable = 0;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(scene->input.focused == scene->second.state.id && !scene->second.state.pressed &&
          !scene->input.key_owner);
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(scene->second_clicks == before && !scene->second.state.pressed);

    /* The field can accept focus and text without supporting the clickable button behavior. */
    CHECK(tkui_sdl_input_focus(&scene->input, scene->first.state.id) == TKUI_SDL_OK);
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->input.focused == scene->second.state.id && !scene->input.captured &&
          !scene->second.state.pressed);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == before);
    /* The own capture is refreshed without button activation support. */
    scene->second.custom_capture = 1;
    scene->input.captured = scene->second.state.id;
    scene->second.state.pressed = 1;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(scene->input.captured == scene->second.state.id && scene->second.state.pressed);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(!scene->input.captured && !scene->second.state.pressed && scene->second_clicks == before);
    scene->input.captured = scene->second.state.id;
    scene->second.state.pressed = 1;
    scene->second.custom_capture = 0;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(!scene->input.captured && !scene->second.state.pressed);
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.windowID = SDL_GetWindowID(scene->native);
    text.text.text = "\xd0\xbf\xd0\xbe\xd0\xbb\xd0\xb5";
    route_native(scene, &text, TKUI_SDL_EVENT_TEXT);
    CHECK(scene->text_events == text_before + 1 && scene->text_target == scene->second.state.id &&
          strcmp(scene->last_text, text.text.text) == 0);
    scene->second.pressable = 1;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);

    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->input.captured == scene->second.state.id && scene->second.state.pressed);
    scene->action = ACTION_MOVE_ON_UP;
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->action == ACTION_NONE && scene->second_clicks == before &&
          !scene->input.captured && !scene->second.state.pressed);
    scene->second.bounds = bounds;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);

    window_event(scene, SDL_EVENT_WINDOW_MOUSE_LEAVE, TKUI_SDL_EVENT_POINTER_LEAVE);
    scene->action = ACTION_MOVE_ON_HOVER;
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->action == ACTION_NONE && !scene->input.captured && !scene->second.state.pressed);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == before);
    scene->second.bounds = bounds;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
}

/**
 * @brief Tests the undo of a specific gesture and the re-hit test after the hover REDRAW callback.
 * @param scene A ready-connected scene; not NULL.
 * @return Returns nothing; restores bounds and the base RELEASE policy.
 */
static void test_click_policy(test_scene *scene)
{
    SDL_Event native = { 0 };
    tkui_core_rect bounds = scene->second.bounds;
    int before = scene->second_clicks;
    CHECK(tkui_sdl_input_cancel_press(NULL, 1) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_input_cancel_press(&scene->input, 0) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_input_cancel_press(&scene->input, 9999) == TKUI_SDL_ARGUMENT);
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(tkui_sdl_input_cancel_press(&scene->input, scene->second.state.id) == TKUI_SDL_OK);
    CHECK(!scene->input.captured && !scene->second.state.pressed && scene->second.state.hover);
    CHECK(scene->input.focused == scene->second.state.id);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == before);

    window_event(scene, SDL_EVENT_WINDOW_MOUSE_LEAVE, TKUI_SDL_EVENT_POINTER_LEAVE);
    scene->second.state.button.click_mode = TKUI_CLICK_HOVER;
    scene->action = ACTION_MOVE_ON_HOVER;
    native.type = SDL_EVENT_MOUSE_MOTION;
    native.motion.windowID = SDL_GetWindowID(scene->native);
    native.motion.x = scene->size.width * 0.75f;
    native.motion.y = scene->size.height * 0.75f;
    route_native(scene, &native, TKUI_SDL_EVENT_POINTER_MOVE);
    CHECK(scene->action == ACTION_NONE && scene->second_clicks == before);
    scene->second.bounds = bounds;
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(scene->second_clicks == before);
    window_event(scene, SDL_EVENT_WINDOW_MOUSE_LEAVE, TKUI_SDL_EVENT_POINTER_LEAVE);
    route_native(scene, &native, TKUI_SDL_EVENT_POINTER_MOVE);
    CHECK(scene->second_clicks == before + 1);
    scene->second.state.button.click_mode = TKUI_CLICK_RELEASE;
}

/**
 * @brief Checks the nested route, binding replacement, source removal, and detach from callback.
 * @param scene A finished scene; not NULL, remains in memory until each route is completed.
 * @return Returns nothing; at the end the router is disabled, but the window still belongs to the test.
 */
static void test_reentrant(test_scene *scene)
{
    int first_before = scene->first_clicks;
    int second_before = scene->second_clicks;
    scene->action = ACTION_NEST_POINTER;
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.25f, 0.25f);
    CHECK(scene->input.captured == scene->second.state.id && scene->second.state.pressed &&
          !scene->first.state.pressed);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == second_before + 1 && scene->first_clicks == first_before);

    scene->action = ACTION_REPLACE_BINDING;
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.75f, 0.75f);
    CHECK(scene->second_clicks == second_before + 2 && scene->retired != NULL);
    collect_bindings(scene);
    key(scene, 1, SDLK_SPACE, 0, 0);
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(scene->replacement_clicks == 1 && scene->second_clicks == second_before + 2);

    scene->action = ACTION_DELETE_SOURCE;
    pointer_button(scene, 1, SDL_BUTTON_LEFT, 0.25f, 0.25f);
    pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.25f, 0.25f);
    CHECK(scene->first.state.dead && scene->first_clicks == first_before + 1);
    CHECK(!tkui_core_tree_find(&scene->tree, &scene->root, scene->first.state.id));
    CHECK(scene->input.focused != scene->first.state.id &&
          scene->input.hovered != scene->first.state.id && !scene->input.captured);

    CHECK(tkui_sdl_input_focus(&scene->input, scene->second.state.id) == TKUI_SDL_OK);
    key(scene, 1, SDLK_SPACE, 0, 0);
    scene->action = ACTION_DETACH;
    key(scene, 0, SDLK_SPACE, 0, 0);
    CHECK(!scene->input.window && !scene->input.focused && !scene->input.hovered &&
          !scene->input.captured && !scene->second.state.pressed);
    CHECK(scene->replacement_clicks == 1);
}

/**
 * @brief Creates two logical elements and a disabled overlapping area without HWND.
 * @param scene A reset scene with a ready window/native; not NULL.
 * @return 1 if successful, otherwise 0; partial bindings are released to main.
 */
static int initialize_scene(test_scene *scene)
{
    int width, height;
    scene->tree.read = read_tree;
    scene->tree.write = write_tree;
    scene->tree.context = scene;
    if (tkui_sdl_window_size(scene->window, &scene->size) != TKUI_SDL_OK)
    {
        return 0;
    }
    width = scene->size.pixel_width;
    height = scene->size.pixel_height;
    tkui_widget_state_init(&scene->root.state, NULL, NULL, TKUI_WINDOW, 1);
    tkui_widget_state_init(&scene->first.state, NULL, NULL, TKUI_BUTTON, 2);
    tkui_widget_state_init(&scene->second.state, NULL, NULL, TKUI_BUTTON, 3);
    tkui_widget_state_init(&scene->overlay.state, NULL, NULL, TKUI_BUTTON, 4);
    scene->root.bounds.right = width;
    scene->root.bounds.bottom = height;
    scene->root.clip = scene->root.bounds;
    scene->first.bounds = scene->root.bounds;
    scene->first.bounds.right = width / 2;
    scene->first.clip = scene->first.bounds;
    scene->first.clip.bottom = height / 2;
    scene->first.target = scene->first.blocks_input = 1;
    scene->first.pressable = 1;
    scene->first.state.focus_policy = TKUI_FOCUS_STRONG;
    scene->second.bounds = scene->root.bounds;
    scene->second.bounds.left = width / 2;
    scene->second.clip = scene->second.bounds;
    scene->second.target = scene->second.blocks_input = 1;
    scene->second.pressable = 1;
    scene->second.state.focus_policy = TKUI_FOCUS_STRONG;
    scene->overlay.bounds = scene->second.bounds;
    scene->overlay.bounds.top = 0;
    scene->overlay.bounds.bottom = height / 3;
    scene->overlay.clip = scene->overlay.bounds;
    scene->overlay.target = scene->overlay.blocks_input = 1;
    scene->overlay.pressable = 1;
    scene->overlay.state.enabled = 0;
    scene->overlay.state.focus_policy = TKUI_FOCUS_STRONG;
    if (!tkui_core_tree_append(&scene->tree, &scene->root, &scene->first) ||
        !tkui_core_tree_append(&scene->tree, &scene->root, &scene->second) ||
        !tkui_core_tree_append(&scene->tree, &scene->root, &scene->overlay) ||
        tkui_events_replace(
            &scene->first.state.binding, &scene->retired, click_handler, scene, NULL) != TKUI_OK ||
        tkui_events_replace(
            &scene->second.state.binding, &scene->retired, click_handler, scene, NULL) != TKUI_OK)
    {
        return 0;
    }
    return tkui_sdl_input_initialize(&scene->input,
                                     scene->window,
                                     &scene->root,
                                     &scene->tree,
                                     read_target,
                                     notify_target,
                                     scene,
                                     &scene->depth) == TKUI_SDL_OK;
}

/**
 * @brief Checks atomic undo of different/common owners and reentry from the first REDRAW.
 * @param scene A connected scene with two buttons available; not NULL, borrowed.
 * @return Returns nothing; focus and hover are preserved, old releases do not activate nodes.
 */
static void test_cancel_gestures(test_scene *scene)
{
    int same, nested;
    CHECK(tkui_sdl_input_cancel_gestures(NULL) == TKUI_SDL_ARGUMENT);
    for (same = 0; same < 2; ++same)
    {
        for (nested = 0; nested < 2; ++nested)
        {
            int clicks = scene->first_clicks + scene->second_clicks;
            int redraws = scene->redraws;
            tkui_widget_id hovered = scene->input.hovered;
            CHECK(tkui_sdl_input_focus(&scene->input, scene->first.state.id) == TKUI_SDL_OK);
            scene->input.captured = scene->first.state.id;
            scene->input.key_owner = same ? scene->first.state.id : scene->second.state.id;
            scene->input.held_key = TKUI_PRESS_KEY_SPACE;
            scene->first.state.pressed = 1;
            scene->second.state.pressed = !same;
            scene->action = nested ? ACTION_CANCEL_FOCUS : ACTION_CANCEL_CHECK;
            redraws = scene->redraws;
            CHECK(tkui_sdl_input_cancel_gestures(&scene->input) == TKUI_SDL_OK);
            CHECK(scene->action == ACTION_NONE);
            CHECK(scene->input.focused ==
                  (nested ? scene->second.state.id : scene->first.state.id));
            CHECK(scene->input.hovered == hovered);
            CHECK(scene->redraws - redraws == (nested ? 1 : same ? 1 : 2));
            CHECK(scene->first_clicks + scene->second_clicks == clicks);
            redraws = scene->redraws;
            CHECK(tkui_sdl_input_cancel_gestures(&scene->input) == TKUI_SDL_OK);
            CHECK(scene->redraws == redraws && !scene->depth);
            key(scene, 0, SDLK_SPACE, SDL_KMOD_NONE, 0);
            pointer_button(scene, 0, SDL_BUTTON_LEFT, 0.25f, 0.25f);
            CHECK(scene->first_clicks + scene->second_clicks == clicks);
        }
    }
}

/**
 * @brief Integrates with the current SDL queue and frees up all test resources.
 * @return Zero for success, one for contract violation or lack of video driver.
 */
int main(void)
{
    test_scene scene = { 0 };
    SDL_Window **windows;
    tkui_sdl_event pending = { 0 };
    int count = 0;
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    if (failures)
    {
        return 1;
    }
    CHECK(tkui_sdl_window_create(
              "Tactik logical input", 160, 96, TKUI_SDL_WINDOW_HIDDEN, &scene.window) ==
          TKUI_SDL_OK);
    if (!scene.window)
    {
        CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
        return 1;
    }
    windows = SDL_GetWindows(&count);
    CHECK(windows && count == 1);
    scene.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    if (scene.native && initialize_scene(&scene))
    {
        CHECK(tkui_sdl_window_show(scene.window, 1) == TKUI_SDL_OK);
        while (tkui_sdl_wait(&pending, 0) == TKUI_SDL_OK)
        {
            /* The initial desktop events are not part of the test input sequence. */
        }
        tkui_sdl_event_clear(&pending);
        window_event(&scene, SDL_EVENT_WINDOW_SHOWN, TKUI_SDL_EVENT_SHOWN);
        window_event(&scene, SDL_EVENT_WINDOW_FOCUS_GAINED, TKUI_SDL_EVENT_FOCUS_GAINED);
        test_pointer(&scene);
        test_keyboard(&scene);
        test_mutated_target(&scene);
        test_click_policy(&scene);
        test_cancel_gestures(&scene);
        test_reentrant(&scene);
        CHECK(scene.redraws > 0 && !scene.depth);
    }
    else
    {
        CHECK(0);
    }
    tkui_sdl_input_detach(&scene.input);
    tkui_events_retire(&scene.retired, scene.first.state.binding);
    tkui_events_retire(&scene.retired, scene.second.state.binding);
    scene.first.state.binding = NULL;
    scene.second.state.binding = NULL;
    collect_bindings(&scene);
    CHECK(tkui_sdl_window_destroy(scene.window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    if (!failures)
    {
        puts("SDL logical input, focus, capture and reentrancy checks passed.");
    }
    return failures ? 1 : 0;
}
