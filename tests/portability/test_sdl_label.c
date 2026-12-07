/** @file test_sdl_label.c @brief Readonly SDL Label: pointer, clipboard, focus, OOM and flow. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_label.h"
#include "../../src/platform/tkui_sdl_input.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of readonly contract violations. */
static int failures;

/**
 * @brief Considers a violation with the line number.
 * @param condition A sign of success.
 * @param expression Borrowed description; not NULL.
 * @param line The test line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/** @brief The borrowed clipboard provider checks snapshot and destroy/reentry prohibition. */
typedef struct clipboard_probe
{
    tkui_sdl_label *control;
    tkui_label_model *model;
    int calls, replace;
    tkui_status error;
    char text[64];
} clipboard_probe;

/**
 * @brief Writes a test UTF-8, checking the active lifetime of the controller.
 * @param context Borrowed clipboard_probe; not NULL.
 * @param text Independent UTF-8 snapshot before return; non-NULL, up to 63 bytes.
 * @return OK or handled error; context/controller is not released.
 */
static tkui_status write_clipboard(void *context, const char *text)
{
    clipboard_probe *probe = (clipboard_probe *)context;
    ++probe->calls;
    CHECK(tkui_sdl_label_destroy(probe->control) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_label_focus(probe->control, 0) == TKUI_ERROR_ARGUMENT);
    if (probe->error != TKUI_OK)
    {
        return probe->error;
    }
    if (probe->replace)
    {
        CHECK(tkui_label_model_set_text(probe->model, "changed") == TKUI_OK);
    }
    CHECK(strlen(text) < sizeof(probe->text));
    if (strlen(text) >= sizeof(probe->text))
    {
        return TKUI_ERROR_FORMAT;
    }
    memcpy(probe->text, text, strlen(text) + 1);
    return TKUI_OK;
}

/** @brief Unchangeable handles are passed to the worker only for failure testing before reading the state. */
typedef struct thread_probe
{
    tkui_sdl_label *control;
    tkui_sdl_window *window;
    tkui_label_model *model;
    tkui_text_font *font;
} thread_probe;

/**
 * @brief Tests the failure of the worker-stream without destroying the borrowed handles.
 * @param context Borrowed thread_probe before join; not NULL.
 * @return 0 if expected THREAD, otherwise 1; UI state is not changed.
 */
static int SDLCALL wrong_thread(void *context)
{
    thread_probe *probe = (thread_probe *)context;
    tkui_sdl_label *created = NULL;
    tkui_sdl_event event = { 0 };
    unsigned actions = 99;
    int failed = 0;
    if (tkui_sdl_label_create(probe->window, probe->model, probe->font, &created) !=
            TKUI_ERROR_THREAD ||
        created != NULL)
    {
        failed = 1;
    }
    if (tkui_sdl_label_focus(probe->control, 1) != TKUI_ERROR_THREAD)
    {
        failed = 1;
    }
    if (tkui_sdl_label_set_font(probe->control, probe->font) != TKUI_ERROR_THREAD)
    {
        failed = 1;
    }
    if (tkui_sdl_label_handle(probe->control, &event, &actions) != TKUI_ERROR_THREAD ||
        actions != 0)
    {
        failed = 1;
    }
    if (tkui_sdl_label_destroy(probe->control) != TKUI_ERROR_THREAD)
    {
        failed = 1;
    }
    return failed;
}

/**
 * @brief Checks for immediate graphem selection and undo of old drag by caption generation.
 * @param control Borrowed controller with bounds 0,0,200,100, font BDF 13 px; not NULL.
 * @param window Borrowed SDL window; not NULL.
 * @param model Borrowing caption A/CRLF/G; not NULL.
 * @return It returns nothing; it does not require the native capture that the external router owns.
 */
static void test_pointer(tkui_sdl_label *control, tkui_sdl_window *window, tkui_label_model *model)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_size size;
    size_t anchor, caret;
    uint64_t revision = tkui_label_model_revision(model);
    unsigned actions;
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    event.window = window;
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.buttons = TKUI_SDL_BUTTON_LEFT;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(!(actions & TKUI_SDL_LABEL_HANDLED));
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = 50.0f * size.width / size.pixel_width;
    event.y = 20.0f * size.height / size.pixel_height;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK &&
          (actions & TKUI_SDL_LABEL_SELECTION));
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 5);
    CHECK(tkui_label_model_revision(model) == revision);
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    event.x = 0;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 3);
    CHECK(tkui_label_model_set_text(model, "AA") == TKUI_OK &&
          tkui_label_model_revision(model) != revision);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = 50.0f * size.width / size.pixel_width;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && actions == 0);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 0);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.modifiers = 0;
    event.x = 0;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_sdl_label_cancel_pointer(control) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = 50.0f * size.width / size.pixel_width;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && actions == 0);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 0);
}

/**
 * @brief Checks Ctrl+A/copy/Escape, provider errors and readonly TEXT/COMPOSITION.
 * @param control Borrowed controller; not NULL.
 * @param window Borrowed SDL window; not NULL.
 * @param model Borrowed model; not NULL, only changed by test/callback.
 * @return Returns nothing; restores the system clipboard after a separate live check.
 */
static void test_commands(tkui_sdl_label *control, tkui_sdl_window *window, tkui_label_model *model)
{
    clipboard_probe probe = { 0 };
    tkui_sdl_event event = { 0 };
    unsigned actions;
    char ignored[] = "ignored";
    char *saved = NULL, *copied = NULL;
    probe.control = control;
    probe.model = model;
    event.window = window;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    event.key = 'a';
    CHECK(tkui_label_model_set_text(model, "A\r\n\xd0\x96") == TKUI_OK);
    CHECK(tkui_sdl_label_set_clipboard(control, write_clipboard, &probe) == TKUI_OK);
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && actions == 0);
    CHECK(tkui_sdl_label_focus(control, 1) == TKUI_OK);
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK &&
          (actions & TKUI_SDL_LABEL_SELECTION));
    event.key = 'c';
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK &&
          (actions & TKUI_SDL_LABEL_COPY));
    CHECK(probe.calls == 1 && strcmp(probe.text, "A\r\n\xd0\x96") == 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_ERROR_MEMORY &&
          probe.calls == 1);
    tkui_test_reset_allocations();
    probe.error = TKUI_ERROR_IO;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_ERROR_IO &&
          !(actions & TKUI_SDL_LABEL_COPY));
    probe.error = TKUI_OK;
    probe.replace = 1;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(strcmp(probe.text, "A\r\n\xd0\x96") == 0 &&
          strcmp(tkui_label_model_text(model), "changed") == 0);
    probe.replace = 0;
    CHECK(tkui_label_model_set_text(model, "A\r\n\xd0\x96") == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 5) == TKUI_OK);
    CHECK(tkui_sdl_clipboard_get(&saved) == TKUI_SDL_OK);
    if (saved)
    {
        CHECK(tkui_sdl_label_set_clipboard(control, NULL, NULL) == TKUI_OK);
        CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK &&
              (actions & TKUI_SDL_LABEL_COPY));
        CHECK(tkui_sdl_clipboard_get(&copied) == TKUI_SDL_OK);
        CHECK(copied && strcmp(copied, "A\r\n\xd0\x96") == 0);
        CHECK(tkui_sdl_clipboard_set(saved) == TKUI_SDL_OK);
        tkui_sdl_release_text(copied);
        tkui_sdl_release_text(saved);
    }
    CHECK(tkui_sdl_label_set_clipboard(control, write_clipboard, &probe) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = ignored;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && actions == 0);
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && actions == 0);
    CHECK(strcmp(tkui_label_model_text(model), "A\r\n\xd0\x96") == 0);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.text = NULL;
    event.key = TKUI_SDL_KEY_ESCAPE;
    event.modifiers = 0;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK &&
          (actions & TKUI_SDL_LABEL_SELECTION));
    event.key = TKUI_SDL_KEY_INSERT;
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    {
        int calls = probe.calls;
        CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && probe.calls == calls &&
              !(actions & TKUI_SDL_LABEL_COPY));
    }
    CHECK(tkui_sdl_label_set_clipboard(control, NULL, NULL) == TKUI_OK);
}

/** @brief The logical node router; has no separate child window. */
typedef struct label_node
{
    tkui_widget_state state;
    tkui_core_rect bounds;
    tkui_sdl_label *control;
} label_node;

/**
 * @brief Reads embedded core-state links.
 * @param node Borrowed label_node; not NULL.
 * @param state Required output of tree links/properties.
 * @param context Not used, NULL.
 * @return Returns nothing; the state is unchanged.
 */
static void read_node(const void *node, tkui_core_tree_state *state, void *context)
{
    (void)context;
    tkui_widget_state_read_tree(&((const label_node *)node)->state, state);
}

/**
 * @brief Publishes the tree links in the embedded core state.
 * @param node A modifiable label_node; not NULL.
 * @param state Borrowing new links; not NULL.
 * @param context Not used, NULL.
 * @return Returns nothing; no window resources are created.
 */
static void write_node(void *node, const tkui_core_tree_links *state, void *context)
{
    (void)context;
    tkui_widget_state_write_links(&((label_node *)node)->state, state);
}

/**
 * @brief Reads the single target state for pointer/focus/capture.
 * @param node Borrowed label_node; not NULL.
 * @param target Required output; Label pressable only for pointer, keys_* remains null.
 * @param context Not used, NULL.
 * @return Returns nothing; disabled immediately disables focus and action.
 */
static void read_target(void *node, tkui_sdl_input_target *target, void *context)
{
    label_node *item = (label_node *)node;
    (void)context;
    memset(target, 0, sizeof(*target));
    target->state = &item->state;
    target->hit.bounds = item->bounds;
    target->hit.clip = item->bounds;
    target->hit.alive = !item->state.dead;
    target->hit.visible = item->state.visible;
    target->hit.enabled = item->state.enabled;
    target->hit.target = item->control != NULL;
    target->focus.policy = TKUI_FOCUS_STRONG;
    target->focus.alive = target->hit.alive;
    target->focus.visible = target->hit.visible;
    target->focus.enabled = target->hit.enabled;
    target->focus.focusable = target->hit.target;
    target->focus.tab_stop = target->hit.target;
    target->pressable = target->hit.target;
}

/**
 * @brief Apply pointer/focus/cancel to the real controller under router protection.
 * @param node Borrowed label_node; not NULL.
 * @param notice The router effect type; ACTIVATE for readonly labels does not create an action.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param context Not used, NULL.
 * @return HANDLED for keyboard commands, 0 for pointer and other notifications.
 */
static int notify_node(void *node,
                       tkui_sdl_input_notice notice,
                       const tkui_sdl_event *event,
                       void *context)
{
    label_node *item = (label_node *)node;
    unsigned actions = 0;
    (void)context;
    if (!item->control)
    {
        return 0;
    }
    if (notice == TKUI_SDL_INPUT_EVENT)
    {
        CHECK(tkui_sdl_label_handle(item->control, event, &actions) == TKUI_OK);
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        CHECK(tkui_sdl_label_focus(item->control, notice == TKUI_SDL_INPUT_FOCUS_GAINED) ==
              TKUI_OK);
    }
    if (notice == TKUI_SDL_INPUT_REDRAW && !item->state.pressed)
    {
        CHECK(tkui_sdl_label_cancel_pointer(item->control) == TKUI_OK);
    }
    return (actions & TKUI_SDL_LABEL_HANDLED) != 0;
}

/**
 * @brief Checks for general logical capture outside Label and immediate cancel if disabled.
 * @param control Borrowed prepared SDL Label; not NULL.
 * @param window Borrowed SDL window; not NULL.
 * @param model Borrowed model; not NULL, caption and selection are set by test.
 * @return Returns nothing; the router is shut down before the stack nodes exit and control is destroyed.
 */
static void test_router(tkui_sdl_label *control, tkui_sdl_window *window, tkui_label_model *model)
{
    label_node root, label;
    tkui_core_tree tree = { read_node, write_node, NULL };
    tkui_sdl_input input;
    tkui_sdl_event event = { 0 };
    tkui_sdl_size size;
    int depth = 0;
    size_t anchor, caret;
    memset(&root, 0, sizeof(root));
    memset(&label, 0, sizeof(label));
    tkui_widget_state_init(&root.state, NULL, NULL, TKUI_WINDOW, 11);
    tkui_widget_state_init(&label.state, NULL, NULL, TKUI_LABEL, 12);
    root.bounds.right = 256;
    root.bounds.bottom = 128;
    label.bounds.right = 200;
    label.bounds.bottom = 100;
    label.control = control;
    CHECK(tkui_core_tree_append(&tree, &root, &label));
    CHECK(tkui_label_model_set_text(model, "A\r\n\xd0\x96") == TKUI_OK);
    CHECK(tkui_label_model_select(model, 0, 0) == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &label.bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    CHECK(tkui_sdl_input_initialize(
              &input, window, &root, &tree, read_target, notify_node, NULL, &depth) == TKUI_SDL_OK);
    event.window = window;
    event.type = TKUI_SDL_EVENT_SHOWN;
    CHECK(tkui_sdl_input_handle(&input, &event) == TKUI_SDL_OK);
    event.type = TKUI_SDL_EVENT_FOCUS_GAINED;
    CHECK(tkui_sdl_input_handle(&input, &event) == TKUI_SDL_OK);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.buttons = TKUI_SDL_BUTTON_LEFT;
    event.clicks = 2;
    CHECK(tkui_sdl_input_handle(&input, &event) == TKUI_SDL_OK && input.captured == 12 &&
          input.focused == 12);
    CHECK(label.state.pressed && depth == 0);
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = 240.0f * size.width / size.pixel_width;
    event.y = 20.0f * size.height / size.pixel_height;
    CHECK(tkui_sdl_input_handle(&input, &event) == TKUI_SDL_OK && input.captured == 12);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 5);
    label.state.enabled = 0;
    CHECK(tkui_sdl_input_refresh(&input) == TKUI_SDL_OK && !input.captured && !input.focused);
    CHECK(!label.state.pressed && depth == 0);
    label.state.enabled = 1;
    CHECK(tkui_sdl_input_refresh(&input) == TKUI_SDL_OK);
    event.x = 0;
    CHECK(tkui_sdl_input_handle(&input, &event) == TKUI_SDL_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 5);
    tkui_sdl_input_detach(&input);
}

/**
 * @brief Sends a keyboard command and checks the logical range without changing the text.
 * @param control Borrowed prepared controller with focus; not NULL.
 * @param window Borrowed controller window; not NULL.
 * @param model Borrowed controller model; not NULL.
 * @param key SDL key code.
 * @param modifiers Control/Shift bits are either 0.
 * @param expected_anchor The expected base byte limit of the fixed end.
 * @param expected_caret The expected floating-end byte limit.
 * @return Returns nothing; checks HANDLED and the invariance of the text generation.
 */
static void navigate(tkui_sdl_label *control,
                     tkui_sdl_window *window,
                     tkui_label_model *model,
                     int key,
                     unsigned modifiers,
                     size_t expected_anchor,
                     size_t expected_caret)
{
    tkui_sdl_event event = { 0 };
    uint64_t revision = tkui_label_model_revision(model);
    size_t anchor, caret;
    unsigned actions;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.window = window;
    event.key = key;
    event.modifiers = modifiers;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK((actions & TKUI_SDL_LABEL_HANDLED) != 0);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == expected_anchor && caret == expected_caret);
    CHECK(tkui_label_model_revision(model) == revision);
}

/**
 * @brief Checks Shift, two-sided soft wrap, CRLF, RTL and vertical column preservation.
 * @param control Borrowed controller; not NULL.
 * @param window Borrowed window; not NULL.
 * @param model Borrowed model; not NULL.
 * @param font Borrowing source BDF font, restored before return; not NULL.
 * @return Does not return anything; does not change the system clipboard and releases the temporary font.
 */
static void test_navigation(tkui_sdl_label *control,
                            tkui_sdl_window *window,
                            tkui_label_model *model,
                            tkui_text_font *font)
{
    const tkui_core_rect bounds = { 0, 0, 200, 100 }, narrow = { 0, 0, 0, 100 };
    tkui_text_font *rtl = NULL;
    CHECK(tkui_sdl_label_focus(control, 1) == TKUI_OK);
    CHECK(tkui_label_model_set_text(model, "AAA\r\nA\nAAA") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_CENTER, 0) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, 0, 1, 1);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_SHIFT, 1, 2);
    navigate(control, window, model, TKUI_SDL_KEY_END, TKUI_SDL_MOD_SHIFT, 1, 3);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, 0, 3, 3);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, 0, 5, 5);
    navigate(control, window, model, TKUI_SDL_KEY_DOWN, 0, 8, 8);
    navigate(control, window, model, TKUI_SDL_KEY_END, 0, 10, 10);
    navigate(control, window, model, TKUI_SDL_KEY_HOME, TKUI_SDL_MOD_CONTROL, 0, 0);
    navigate(
        control, window, model, TKUI_SDL_KEY_END, TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT, 0, 10);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, 0, 0, 0);
    CHECK(tkui_label_model_select(model, 2, 2) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_DOWN, 0, 6, 6);
    navigate(control, window, model, TKUI_SDL_KEY_DOWN, 0, 9, 9);
    navigate(control, window, model, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_SHIFT, 9, 6);
    navigate(control, window, model, TKUI_SDL_KEY_UP, TKUI_SDL_MOD_SHIFT, 9, 2);
    CHECK(tkui_label_model_set_text(model, "A\xd0\x96") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &narrow, 0, 0, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, 0, 1, 1);
    /* Re-preparation of the same geometry does not lose the side of the common soft-boundary. */
    CHECK(tkui_sdl_label_prepare(control, &narrow, 0, 0, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_SHIFT, 1, 1);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_SHIFT, 1, 3);
    CHECK(tkui_text_font_open("caret-fixture.ttf", 32, &rtl) == TKUI_TEXT_OK);
    CHECK(tkui_sdl_label_set_font(control, rtl) == TKUI_OK);
    CHECK(tkui_label_model_set_text(model, "\xd9\x84\xd8\xa7\n\xd9\x84\xd8\xa7") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_RIGHT, 0) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_SHIFT, 0, 2);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_SHIFT, 0, 4);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_SHIFT, 0, 5);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_SHIFT, 0, 4);
    CHECK(tkui_label_model_set_text(model,
                                    "e\xcc\x81"
                                    "A") == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, 0, 3, 3);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_SHIFT, 3, 0);
    CHECK(tkui_sdl_label_set_font(control, font) == TKUI_OK);
    tkui_text_font_destroy(rtl);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
}

/**
 * @brief Checks for accurate double-click, OOM word-cache and drag whole segments in both directions.
 * @param control Borrowed controller; not NULL.
 * @param window Borrowed window; not NULL.
 * @param model Borrowed model; not NULL.
 * @param font Borrowed BDF font 13 px, restored before return; not NULL.
 * @return Returns nothing; releases temporary layout/font, clipboard is not touched.
 */
static void test_word_pointer(tkui_sdl_label *control,
                              tkui_sdl_window *window,
                              tkui_label_model *model,
                              tkui_text_font *font)
{
    const tkui_core_rect bounds = { 0, 0, 200, 100 };
    tkui_sdl_event event = { 0 };
    tkui_sdl_size size;
    tkui_text_layout *layout = NULL;
    tkui_text_font *rtl = NULL;
    tkui_text_metrics metrics;
    tkui_text_rect rectangles[2];
    size_t required, anchor, caret;
    unsigned actions;
    CHECK(tkui_sdl_window_size(window, &size) == TKUI_SDL_OK);
    CHECK(tkui_label_model_set_text(model, "AA A A") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, "AA A A", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(tkui_text_selection_rects(layout, 1, 2, rectangles, 2, &required) == TKUI_TEXT_OK &&
          required == 1);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.window = window;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.buttons = TKUI_SDL_BUTTON_LEFT;
    event.clicks = 2;
    /* The right half of the last A gives the nearest carriage 2, but belongs to the first word. */
    event.x = (float)(rectangles[0].x + rectangles[0].width - 1) * size.width / size.pixel_width;
    event.y = 1.0f * size.height / size.pixel_height;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_ERROR_MEMORY && actions == 0);
    tkui_test_reset_allocations();
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 0);
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK &&
          !(actions & TKUI_SDL_LABEL_HANDLED));
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 2);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = 199.0f * size.width / size.pixel_width;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 6);
    CHECK(tkui_text_selection_rects(layout, 3, 4, rectangles, 2, &required) == TKUI_TEXT_OK &&
          required == 1);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.x = (float)(rectangles[0].x + 1) * size.width / size.pixel_width;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 3 &&
          caret == 4);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = 0;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 4 &&
          caret == 0);
    event.x = 199.0f * size.width / size.pixel_width;
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 3 &&
          caret == 6);
    event.x = 0;
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK && actions == 0);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 32, &rtl) == TKUI_TEXT_OK);
    CHECK(tkui_sdl_label_set_font(control, rtl) == TKUI_OK);
    CHECK(tkui_label_model_set_text(model, "A \xd9\x84\xd8\xa7 B") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_text_layout_create(rtl, tkui_label_model_text(model), TKUI_TEXT_AUTO, &layout) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    CHECK(tkui_text_selection_rects(layout, 4, 6, rectangles, 2, &required) == TKUI_TEXT_OK &&
          required == 1);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.x = (float)(200 - metrics.width + rectangles[0].x + rectangles[0].width / 2) *
              size.width / size.pixel_width;
    /* A single-line view centers the line vertically in the actual 100 px. */
    event.y = (float)((100 - metrics.height) / 2 + 1) * size.height / size.pixel_height;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 2 &&
          caret == 6);
    CHECK(tkui_sdl_label_cancel_pointer(control) == TKUI_OK);
    tkui_text_layout_destroy(layout);
    CHECK(tkui_sdl_label_set_font(control, font) == TKUI_OK);
    tkui_text_font_destroy(rtl);
}

/**
 * @brief Tests Ctrl+arrows on visual word segments, Shift, RTL, wrap and OOM.
 * @param control Borrowed controller; not NULL.
 * @param window Borrowed window; not NULL.
 * @param model Borrowed model; not NULL.
 * @param font Borrowing source BDF font, restored before return; not NULL.
 * @return Returns nothing; the temporary font is released after the source is restored.
 */
static void test_word_keys(tkui_sdl_label *control,
                           tkui_sdl_window *window,
                           tkui_label_model *model,
                           tkui_text_font *font)
{
    const tkui_core_rect bounds = { 0, 0, 200, 100 }, narrow = { 0, 0, 0, 100 };
    tkui_text_font *rtl = NULL;
    tkui_sdl_event event = { 0 };
    unsigned actions;
    size_t anchor, caret;
    CHECK(tkui_sdl_label_focus(control, 1) == TKUI_OK);
    CHECK(tkui_label_model_set_text(model, "AA A\nAAA") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.window = window;
    event.key = TKUI_SDL_KEY_RIGHT;
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_ERROR_MEMORY && actions == 0);
    tkui_test_reset_allocations();
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 0);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_CONTROL, 2, 2);
    navigate(control,
             window,
             model,
             TKUI_SDL_KEY_RIGHT,
             TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT,
             2,
             3);
    navigate(control,
             window,
             model,
             TKUI_SDL_KEY_RIGHT,
             TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT,
             2,
             4);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_CONTROL, 5, 5);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_CONTROL, 8, 8);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_CONTROL, 5, 5);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_CONTROL, 4, 4);
    CHECK(tkui_label_model_set_text(model, "AAAA") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(
              control, &narrow, 0, 0, TKUI_TEXT_ALIGN_LEFT, TKUI_LABEL_WRAP_UNICODE) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_CONTROL, 4, 4);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_CONTROL, 0, 0);
    navigate(control,
             window,
             model,
             TKUI_SDL_KEY_RIGHT,
             TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT,
             0,
             4);
    CHECK(tkui_text_font_open("caret-fixture.ttf", 32, &rtl) == TKUI_TEXT_OK);
    CHECK(tkui_sdl_label_set_font(control, rtl) == TKUI_OK);
    CHECK(tkui_label_model_set_text(model, "\xd9\x84\xd8\xa7 \xd9\x84\xd8\xa7") == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_RIGHT, 0) == TKUI_OK);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_CONTROL, 4, 4);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_CONTROL, 5, 5);
    navigate(control, window, model, TKUI_SDL_KEY_LEFT, TKUI_SDL_MOD_CONTROL, 9, 9);
    navigate(control,
             window,
             model,
             TKUI_SDL_KEY_RIGHT,
             TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT,
             9,
             5);
    navigate(control,
             window,
             model,
             TKUI_SDL_KEY_RIGHT,
             TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT,
             9,
             4);
    navigate(control,
             window,
             model,
             TKUI_SDL_KEY_RIGHT,
             TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT,
             9,
             0);
    CHECK(tkui_sdl_label_set_font(control, font) == TKUI_OK);
    tkui_text_font_destroy(rtl);
}

/**
 * @brief Checks the external ownership of the view and publishes the new model without allocations.
 * @param window Borrowed active UI thread window; not NULL.
 * @param model Borrowing source model, text replaced with A; not NULL.
 * @param font The physical font borrowed before return; not NULL.
 * @param owned Controller with its own view to check for bind prohibition; not NULL.
 * @return Returns nothing; external views remain valid after the controller is destroyed.
 */
static void test_borrowed(tkui_sdl_window *window,
                          tkui_label_model *model,
                          tkui_text_font *font,
                          tkui_sdl_label *owned)
{
    tkui_label_model *next = NULL;
    tkui_label_view *first = NULL, *second = NULL;
    tkui_sdl_label *control = NULL;
    tkui_core_rect bounds = { 0, 0, 200, 100 };
    tkui_sdl_event event = { 0 };
    unsigned actions;
    size_t baseline, anchor, caret;
    CHECK(tkui_label_model_set_text(model, "A") == TKUI_OK);
    CHECK(tkui_label_model_create("AAA", &next) == TKUI_OK);
    CHECK(tkui_label_view_create(model, font, &first) == TKUI_OK);
    CHECK(tkui_label_view_create(next, font, &second) == TKUI_OK);
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_label_create_borrowed(window, model, first, &control) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!control && tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_label_create_borrowed(window, model, first, &control) == TKUI_OK);
    CHECK(tkui_sdl_label_focus(control, 1) == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_label_bind(owned, next, second) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_label_bind(control, NULL, second) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_label_bind(control, next, second) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.window = window;
    event.key = 'a';
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    CHECK(tkui_sdl_label_handle(control, &event, &actions) == TKUI_OK);
    CHECK((actions & TKUI_SDL_LABEL_HANDLED) && (actions & TKUI_SDL_LABEL_SELECTION));
    CHECK(tkui_label_model_selection(next, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 3);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && !anchor && !caret);
    CHECK(tkui_sdl_label_destroy(control) == TKUI_OK);
    CHECK(tkui_label_view_prepare(first, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    CHECK(tkui_label_view_prepare(second, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    tkui_label_view_destroy(first);
    tkui_label_view_destroy(second);
    tkui_label_model_destroy(next);
}

/**
 * @brief Checks readonly Label, external view ownership and worker failure without native EDIT.
 * @return 0 on success, otherwise 1; releases the controller to window/model/font and SDL shutdown.
 */
int main(void)
{
    tkui_sdl_window *window = NULL;
    tkui_text_font *font = NULL;
    tkui_label_model *model = NULL;
    tkui_sdl_label *control = NULL;
    const tkui_core_rect bounds = { 0, 0, 200, 100 };
    size_t baseline = tkui_test_live_allocations(), owned, attempt;
    thread_probe probe;
    SDL_Thread *thread;
    int thread_result = -1;
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Label checks", 256, 128, TKUI_SDL_WINDOW_HIDDEN, &window) ==
          TKUI_SDL_OK);
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 13, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create("A\r\n\xd0\x96", &model) == TKUI_OK);
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 2; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_sdl_label_create(window, model, font, &control) == TKUI_ERROR_MEMORY &&
              !control);
        tkui_test_reset_allocations();
        CHECK(tkui_test_live_allocations() == owned);
    }
    CHECK(tkui_sdl_label_create(window, model, font, &control) == TKUI_OK);
    CHECK(tkui_sdl_label_prepare(control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 0) == TKUI_OK);
    test_pointer(control, window, model);
    test_commands(control, window, model);
    test_router(control, window, model);
    test_navigation(control, window, model, font);
    test_word_pointer(control, window, model, font);
    test_word_keys(control, window, model, font);
    test_borrowed(window, model, font, control);
    probe.control = control;
    probe.window = window;
    probe.model = model;
    probe.font = font;
    thread = SDL_CreateThread(wrong_thread, "label-worker", &probe);
    CHECK(thread != NULL);
    if (thread)
    {
        SDL_WaitThread(thread, &thread_result);
        CHECK(thread_result == 0);
    }
    CHECK(tkui_sdl_label_destroy(control) == TKUI_OK);
    tkui_label_model_destroy(model);
    tkui_text_font_destroy(font);
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
