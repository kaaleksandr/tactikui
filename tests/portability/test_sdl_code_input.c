/** @file test_sdl_code_input.c @brief Routing input to editor with wraps and multicursor. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_code_editor.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

/** @brief Number of test contract violations. */
static int failures;

/**
 * @brief Saves the failed check with the row number.
 * @param condition The condition to be tested.
 * @param line The test line number.
 * @param expr Borrowed verification caption, not NULL.
 * @return Returns nothing, increases the counter on error.
 */
static void check(int condition, int line, const char *expr)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expr);
        ++failures;
    }
}

/** @brief The check is not dependent on NDEBUG. */
#define CHECK(expr) check((expr) != 0, __LINE__, #expr)

/**
 * @brief Prepares the real SDL frame for the coordinates of the cursor and pointer to be agreed.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing, checks the loop return code.
 */
static void frame(tkui_app *app)
{
    SDL_Event quit = { 0 };
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit));
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Passes the routed command key snapshot to the editor.
 * @param editor Live editor under check, not NULL.
 * @param window Window owner, not NULL.
 * @param key Interface key tkui_code_key.
 * @param mods Modifier bits.
 * @return Returns nothing, checks the handling of the event.
 */
static void press(tkui_widget *editor, tkui_window *window, uint32_t key, unsigned mods)
{
    tkui_sdl_event event = { 0 };
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.modifiers = mods;
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &event, window));
    CHECK(window->input_status == TKUI_OK);
}

/**
 * @brief Checks hidden rows, including their rollovers and column preservation on transition.
 * @param editor Live editor with test text, not NULL.
 * @param window Window owner, not NULL.
 * @return Returns nothing, checks absolute positions of the model after routing.
 */
static void folded_navigation(tkui_widget *editor, tkui_window *window)
{
    tkui_sdl_code_editor *code = editor->code;
    tkui_code_document *d = code->document;
    tkui_code_annotation folds[2] = { { 0 } };
    tkui_code_selection r = { 0, 0 };
    tkui_sdl_event wheel = { 0 };
    size_t n = 0;
    folds[0].first = tkui_code_document_line_start(d, 1);
    folds[0].last = tkui_code_document_line_end(d, 2);
    folds[0].collapsed = 1;
    folds[1].first = 0;
    folds[1].last = tkui_code_document_line_end(d, 3);
    CHECK(tkui_code_editor_set_annotations(editor, folds, 2) == TKUI_OK);
    r.anchor = r.caret = tkui_code_document_line_start(d, 3);
    CHECK(tkui_code_document_set_selections(d, &r, 1) == TKUI_OK);
    CHECK(tkui_sdl_code_fold(editor, 0, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_end(d, 0));
    CHECK(tkui_code_editor_annotations(editor, &n) && n == 2);
    press(editor, window, TKUI_CODE_KEY_RIGHT, 0);
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_start(d, 4));
    press(editor, window, TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_end(d, 0));
    /* Part-of-name navigation bypasses the same closed block in both directions. */
    press(editor, window, TKUI_CODE_KEY_RIGHT, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT);
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_start(d, 4));
    press(editor, window, TKUI_CODE_KEY_LEFT, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT);
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_end(d, 0));
    press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_SHIFT);
    r = tkui_code_document_selection(d, 0);
    CHECK(r.anchor == tkui_code_document_line_end(d, 0));
    CHECK(r.caret == tkui_code_document_offset(d, 4, 6));
    press(editor, window, TKUI_CODE_KEY_PAGE_DOWN, 0);
    CHECK(tkui_code_document_line_at(d, tkui_code_document_selection(d, 0).caret) >= 4);
    code->first_line = 0;
    wheel.type = TKUI_SDL_EVENT_WHEEL;
    wheel.delta_y = -0.25f;
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &wheel, window));
    CHECK(code->first_line == 4);
    wheel.delta_y = 0.25f;
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &wheel, window));
    CHECK(code->first_line == 0);
    tkui_sdl_code_reveal_folds(code, tkui_code_document_line_start(d, 2));
    CHECK(!code->annotations[0].collapsed && !code->annotations[1].collapsed);
}

/**
 * @brief Routes the mouse event with Ctrl to the beginning of the visible grapheme.
 * @param editor Live displayed editor, not NULL.
 * @param window The window with the current geometry, not NULL.
 * @param type The type of pointer event.
 * @param byte Displacement of the visible grapheme.
 * @return Does not return anything, checks the original hit and status.
 */
static void pointer(tkui_widget *editor, tkui_window *window, tkui_sdl_event_type type, size_t byte)
{
    tkui_pixel_rect rect;
    tkui_sdl_event event = { 0 };
    if (!tkui_code_editor_anchor(editor, byte, &rect))
    {
        CHECK(0);
        return;
    }
    event.type = type;
    event.window = window->native;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    event.buttons = type == TKUI_SDL_EVENT_POINTER_UP ? 0 : TKUI_SDL_BUTTON_LEFT;
    event.x = (float)((rect.x + 0.1) * window->size.width / window->size.pixel_width);
    event.y =
        (float)((rect.y + rect.height * 0.5) * window->size.height / window->size.pixel_height);
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    CHECK(window->input_status == TKUI_OK);
}

/**
 * @brief Tests whether the previous cart is restored when Ctrl-dragging back through it.
 * @param editor Editor with ready frame, not NULL.
 * @param window Live window owner, not NULL.
 * @return Returns nothing, reconciles two ranges and releases the shot on release.
 */
static void ctrl_drag(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *d = editor->code->document;
    tkui_code_selection base = { 2, 2 };
    CHECK(tkui_code_document_set_selections(d, &base, 1) == TKUI_OK);
    pointer(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 0);
    pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 4);
    CHECK(tkui_code_document_selection_count(d) == 1);
    pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 1);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    CHECK(tkui_code_document_selection(d, 1).caret == 2);
    pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 1);
    CHECK(!editor->code->drag_base && !editor->code->dragging);
    CHECK(!window->input.captured && !window->input.native_capture);
}

/**
 * @brief Simulates the interface update from the trolley change handler in demo.
 * @param event Borrowed editor notification, not NULL.
 * @param context Editor window, not NULL; ownership is retained.
 * @return Returns nothing; refresh checks to save the current gesture.
 */
static void refresh_cursor(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CODE_CURSOR_MOVED)
    {
        CHECK(tkui_sdl_app_refresh_input((tkui_window *)context) == TKUI_OK);
    }
}

/**
 * @brief Delivering mouse event through window router under SDK and lifetime guard.
 * @param editor The editor displayed with the finished frame, not NULL.
 * @param window Owner window, not NULL.
 * @param type Press, move, or release the cursor.
 * @param byte The shift of the visible grapheme in UTF-8 bytes.
 * @param mods Pointer modifier mask.
 * @param clicks The number of consecutive clicks, as in SDL.
 * @param shift_x The shift from the cart to the right in physical pixels can be negative.
 * @return Returns nothing; checks the routing result.
 */
static void route_pointer_at(tkui_widget *editor,
                             tkui_window *window,
                             tkui_sdl_event_type type,
                             size_t byte,
                             unsigned mods,
                             unsigned clicks,
                             int shift_x)
{
    tkui_pixel_rect rect;
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    if (!tkui_code_editor_anchor(editor, byte, &rect))
    {
        CHECK(0);
        return;
    }
    event.type = type;
    event.window = window->native;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.modifiers = mods;
    event.clicks = clicks;
    event.buttons = type == TKUI_SDL_EVENT_POINTER_UP ? 0 : TKUI_SDL_BUTTON_LEFT;
    event.x = (float)((rect.x + shift_x + 0.1) * window->size.width / window->size.pixel_width);
    event.y =
        (float)((rect.y + rect.height * 0.5) * window->size.height / window->size.pixel_height);
    tkui_sdl_app_dispatch_begin(window->state.app);
    guard = tkui_sdl_app_sdk_enter(window->state.app);
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    CHECK(tkui_sdl_app_dispatch_end(window->state.app, window->input_status) == TKUI_OK);
    CHECK(window->input_status == TKUI_OK);
}

/**
 * @brief Passes a single gesture to the visible edge of the editor grapheme.
 * @param editor The editor displayed with the finished frame, not NULL.
 * @param window Owner window, not NULL.
 * @param type Press, move, or release the cursor.
 * @param byte The shift of the visible grapheme in UTF-8 bytes.
 * @param mods Pointer modifier mask.
 * @return Returns nothing, checks the event is passing through the router.
 */
static void route_pointer(
    tkui_widget *editor, tkui_window *window, tkui_sdl_event_type type, size_t byte, unsigned mods)
{
    route_pointer_at(editor, window, type, byte, mods, 1, 0);
}

/**
 * @brief Tests the identification and string selection with directional change when dragged.
 * @param editor Live displayed editor with active geometry, not NULL.
 * @param window Borrowed editor window, not NULL.
 * @return Returns nothing, checks document ranges and completes capture.
 */
static void repeated_clicks(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *doc = editor->code->document;
    tkui_code_selection range;
    CHECK(tkui_set_text_utf8(editor, "first e\xcc\x81lan_2, last\r\n\r\nend") == TKUI_OK);
    CHECK(tkui_code_editor_scroll(editor, 0, 0) == TKUI_OK);
    frame(window->state.app);
    CHECK(tkui_on_event_utf8(editor, refresh_cursor, window, NULL) == TKUI_OK);

    /* The last pixel of the digit is closer to the decimal, but still belongs to the identifier. */
    route_pointer_at(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 14, 0, 2, -1);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 6 && range.caret == 14);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 18, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 6 && range.caret == 20);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 2, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 14 && range.caret == 0);
    CHECK(!window->input.captured && !window->input.native_capture && !editor->code->dragging);

    /* A Shift-click keeps the previous anchor, even if SDL continues the click count. */
    route_pointer_at(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 10, TKUI_SDL_MOD_SHIFT, 2, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 14 && range.caret == 10);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 10, 0);

    route_pointer_at(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 22, 0, 3, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 22 && range.caret == 24);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 4, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 24 && range.caret == 0);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 25, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 22 && range.caret == 27);
    CHECK(!window->input.captured && !editor->code->dragging);
    CHECK(tkui_on_event_utf8(editor, NULL, NULL, NULL) == TKUI_OK);
}

/**
 * @brief Checks the stationary mouse after scrolling to the end of a triple-clicked line.
 * @param editor The displayed editor, not NULL, gets a multiline test text.
 * @param window Borrowed editor window with current geometry, not NULL.
 * @return Returns nothing, checks autoscroll, selected string, and uncapture.
 */
static void stationary_release(tkui_widget *editor, tkui_window *window)
{
    char lines[257];
    size_t i, start;
    tkui_sdl_event event = { 0 };
    tkui_code_selection range;
    for (i = 0; i + 1 < sizeof(lines) - 1; i += 2)
    {
        lines[i] = 'x';
        lines[i + 1] = '\n';
    }
    lines[i] = 0;
    CHECK(tkui_set_text_utf8(editor, lines) == TKUI_OK);
    CHECK(tkui_code_editor_scroll(editor, 0, 0) == TKUI_OK);
    frame(window->state.app);
    start = (tkui_code_view_rows(editor->code->view) - 1) * 2;
    route_pointer_at(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, start, 0, 3, 0);
    event.window = window->native;
    event.x = window->input.pointer_x;
    event.y = window->input.pointer_y;
    frame(window->state.app);
    CHECK(editor->code->first_line > 0);
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    event.button = TKUI_SDL_BUTTON_LEFT;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    range = tkui_code_document_selection(editor->code->document, 0);
    CHECK(range.anchor == start && range.caret == start + 2);
    CHECK(!window->input.captured && !editor->code->dragging);

    /* The lost release is determined by the next movement without the buttons being pressed. */
    route_pointer_at(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, start, 0, 2, 0);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.button = 0;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    range = tkui_code_document_selection(editor->code->document, 0);
    CHECK(range.anchor == start && range.caret == start + 1);
    CHECK(!window->input.captured && !editor->code->dragging);
}

/**
 * @brief Checks the selection with an inline refresh without manually replacing the capture.
 * @param editor The displayed editor with text 0123456789, not NULL.
 * @param window The owner window with the ready geometry, not NULL.
 * @return Returns nothing; checks for forward, reverse, and undo gestures.
 */
static void routed_drag(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *doc = editor->code->document;
    tkui_code_selection range = { 0, 0 };
    CHECK(tkui_code_document_set_selections(doc, &range, 1) == TKUI_OK);
    tkui_sdl_code_changed(editor, 0);
    CHECK(tkui_sdl_input_focus(&window->input, 0) == TKUI_SDL_OK);
    CHECK(tkui_on_event_utf8(editor, refresh_cursor, window, NULL) == TKUI_OK);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 2, 0);
    CHECK(window->input.focused == editor->state.id);
    CHECK(window->input.captured == editor->state.id);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 7, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 2 && range.caret == 7);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 1, 0);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 2 && range.caret == 1);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 1, 0);
    CHECK(!window->input.captured && !editor->code->dragging);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 8, TKUI_SDL_MOD_SHIFT);
    range = tkui_code_document_selection(doc, 0);
    CHECK(range.anchor == 2 && range.caret == 8);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 8, 0);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 0, TKUI_SDL_MOD_CONTROL);
    CHECK(editor->code->drag_base != NULL);
    tkui_set_enabled(editor, 0);
    CHECK(!window->input.captured && !editor->code->dragging && !editor->code->drag_base);
    tkui_set_enabled(editor, 1);
    CHECK(tkui_on_event_utf8(editor, NULL, NULL, NULL) == TKUI_OK);
}

/**
 * @brief Checks focus return and selection after another field and editor hidden.
 * @param editor The editor displayed with text 0123456789; not NULL, borrowed.
 * @param window Editor window; not NULL, borrowed.
 * @return Returns nothing; records focus and mouse capture violations.
 */
static void return_focus_drag(tkui_widget *editor, tkui_window *window)
{
    tkui_widget *other = tkui_edit_line_utf8(window, "Other input");
    int pass;
    CHECK(other != NULL);
    frame(window->state.app);
    window->input.keyboard_active = 1;
    for (pass = 0; pass < 2; ++pass)
    {
        tkui_code_selection range;
        tkui_focus(other);
        CHECK(tkui_has_focus(other));
        if (!pass)
        {
            int count;
            SDL_Window **native = SDL_GetWindows(&count);
            CHECK(native && count == 1 && SDL_TextInputActive(native[0]));
            CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
            CHECK(native && count == 1 && SDL_TextInputActive(native[0]));
            CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
            CHECK(native && count == 1 && SDL_TextInputActive(native[0]));
            SDL_free(native);
        }
        if (pass)
        {
            /* Toggle the demo page hides and shows the editor again. */
            tkui_set_visible(editor, 0);
            frame(window->state.app);
            tkui_set_visible(editor, 1);
            frame(window->state.app);
        }
        route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 2, 0);
        CHECK(tkui_has_focus(editor));
        CHECK(tkui_sdl_edit_session_active(editor->code->session));
        CHECK(window->input.captured == editor->state.id);
        route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 7, 0);
        range = tkui_code_document_selection(editor->code->document, 0);
        CHECK(range.anchor == 2 && range.caret == 7);
        route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 7, 0);
        CHECK(!window->input.captured && !editor->code->dragging);
    }
    tkui_set_visible(other, 0);
}

/**
 * @brief Checks mouse selection after switching to a neighboring tab and back.
 * @param app UI thread application; non-NULL, borrowed, has a test window.
 * @return Returns nothing; checks focus and range after return.
 */
static void tab_return_drag(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tab return", 480, 320);
    tkui_widget *tabs = tkui_tab_view(window);
    tkui_widget *page = tkui_tab_view_add_item_utf8(tabs, "Code view");
    tkui_widget *other_page = tkui_tab_view_add_item_utf8(tabs, "Other component");
    tkui_widget *editor = tkui_code_editor_utf8(page, "0123456789");
    tkui_code_selection range;
    CHECK(window && tabs && page && other_page && editor);
    tkui_window_show(window);
    frame(app);
    tkui_focus(editor);
    CHECK(tkui_tab_view_set_current_index(tabs, 1) == TKUI_OK);
    frame(window->state.app);
    CHECK(tkui_tab_view_set_current_index(tabs, 0) == TKUI_OK);
    frame(window->state.app);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 2, 0);
    CHECK(tkui_has_focus(editor));
    CHECK(window->input.captured == editor->state.id);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_MOVE, 7, 0);
    range = tkui_code_document_selection(editor->code->document, 0);
    CHECK(range.anchor == 2 && range.caret == 7);
    route_pointer(editor, window, TKUI_SDL_EVENT_POINTER_UP, 7, 0);
    CHECK(!window->input.captured && !editor->code->dragging);
    tkui_window_destroy(window);
}

/**
 * @brief Deliver a key through the window router with the current focus.
 * @param window Live displayed window, not NULL.
 * @param key The editor key code or ASCII string.
 * @param mods Keyboard modifier mask.
 * @param repeat A non-zero value simulates auto-repeat.
 * @return Returns nothing, checks the status of routing and command processing.
 */
static void route_key(tkui_window *window, uint32_t key, unsigned mods, int repeat)
{
    tkui_sdl_event event = { 0 };
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.window = window->native;
    event.key = key;
    event.modifiers = mods;
    event.repeat = repeat;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    CHECK(window->input_status == TKUI_OK);
}

/**
 * @brief Checks block indentation and Tab output, including read-only and user bindings.
 * @param editor The live editor in the first field of the window is not NULL.
 * @param window The displayed editor window is not NULL.
 * @return Returns nothing, matches text, allows key reassignment and focus.
 */
static void keyboard_indent(tkui_widget *editor, tkui_window *window)
{
    tkui_widget *after = tkui_button_utf8(window, "After editor");
    const tkui_code_binding key = { '[', TKUI_CODE_KEY_CTRL, TKUI_CODE_OUTDENT, 0 };
    char text[32] = { 0 };
    CHECK(after != NULL);
    CHECK(tkui_set_text_utf8(editor, "ab\ncd") == TKUI_OK);
    window->input.keyboard_active = 1;
    tkui_focus(editor);
    route_key(window, 'a', TKUI_CODE_KEY_CTRL, 0);
    route_key(window, TKUI_CODE_KEY_TAB, 0, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == sizeof("    ab\n    cd"));
    CHECK(strcmp(text, "    ab\n    cd") == 0);
    route_key(window, TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_SHIFT, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == sizeof("ab\ncd"));
    CHECK(strcmp(text, "ab\ncd") == 0);
    /* Even a custom Tab binding to a revision should not lock the focus in the viewer. */
    {
        const tkui_code_binding tab = { TKUI_CODE_KEY_TAB, 0, TKUI_CODE_TAB, 0 };
        CHECK(tkui_code_editor_set_keymap(editor, &tab, 1) == TKUI_OK);
        CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
        tkui_focus(editor);
        route_key(window, TKUI_CODE_KEY_TAB, 0, 0);
        CHECK(after && window->input.focused == after->state.id);
        route_key(window, TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_SHIFT, 0);
        CHECK(window->input.focused == editor->state.id);
        CHECK(!tkui_sdl_edit_session_active(editor->code->session));
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == sizeof("ab\ncd"));
        CHECK(strcmp(text, "ab\ncd") == 0);
        CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
        CHECK(tkui_code_editor_set_keymap(editor, &key, 1) == TKUI_OK);
    }
    CHECK(window->input.focused == editor->state.id);

    /* Auto-repeat of Ctrl+M save the selected bypass mode. */
    route_key(window, 'm', TKUI_CODE_KEY_CTRL, 0);
    route_key(window, 'm', TKUI_CODE_KEY_CTRL, 1);
    route_key(window, TKUI_CODE_KEY_TAB, 0, 0);
    CHECK(after && window->input.focused == after->state.id);
    route_key(window, TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_SHIFT, 0);
    CHECK(window->input.focused == editor->state.id);
    route_key(window, TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_SHIFT, 0);
    CHECK(after && window->input.focused == after->state.id);

    tkui_focus(editor);
    route_key(window, 'm', TKUI_CODE_KEY_CTRL, 0);
    route_key(window, TKUI_CODE_KEY_TAB, 0, 0);
    CHECK(window->input.focused == editor->state.id);
    CHECK(tkui_code_editor_set_keymap(editor, &key, 1) == TKUI_OK);
    route_key(window, '[', TKUI_CODE_KEY_CTRL, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == sizeof("ab\ncd"));
    CHECK(strcmp(text, "ab\ncd") == 0);
}

/**
 * @brief Checks the phases of the cart, reset after input and cancel the timer without focus.
 * @param editor Live displayed editor, not NULL.
 * @param window Editor window, not NULL.
 * @return Returns nothing; restores the application system policy.
 */
static void caret_blink(tkui_widget *editor, tkui_window *window)
{
    tkui_sdl_code_editor *code = editor->code;
    tkui_system_preferences saved = window->state.app->preferences;
    uint64_t deadline = UINT64_MAX;
    tkui_core_rect before, after;
    tkui_code_selection selection = { 0, 0 };
    window->state.app->preferences.animations = 1;
    window->state.app->preferences.high_contrast = 0;
    window->state.app->preferences.caret_interval = 500;
    window->input.keyboard_active = 1;
    tkui_focus(editor);
    code->caret_restart = 1;
    CHECK(tkui_sdl_code_update(editor, window, 1000, &deadline) == TKUI_OK);
    CHECK(code->caret_visible && code->caret_clock.active && deadline <= 1500);
    CHECK(tkui_code_view_anchor(code->view, 0, &before));
    CHECK(tkui_sdl_code_update(editor, window, 1500, &deadline) == TKUI_OK);
    CHECK(!code->caret_visible);
    CHECK(tkui_code_view_anchor(code->view, 0, &after));
    CHECK(memcmp(&before, &after, sizeof(before)) == 0);
    /* Changing the allocation via the public API also starts the visible phase. */
    CHECK(tkui_code_document_set_selections(code->document, &selection, 1) == TKUI_OK);
    tkui_sdl_code_changed(editor, 0);
    CHECK(tkui_sdl_code_update(editor, window, 1600, &deadline) == TKUI_OK);
    CHECK(code->caret_visible && code->caret_clock.started == 1600);
    CHECK(tkui_sdl_code_update(editor, window, 2100, &deadline) == TKUI_OK);
    CHECK(!code->caret_visible);
    window->state.app->preferences.animations = 0;
    CHECK(tkui_sdl_code_update(editor, window, 2200, &deadline) == TKUI_OK);
    CHECK(code->caret_visible && code->caret_clock.interval == 0);
    window->input.keyboard_active = 0;
    CHECK(tkui_sdl_code_update(editor, window, 2300, &deadline) == TKUI_OK);
    CHECK(!code->caret_visible && !code->caret_clock.active);
    window->input.keyboard_active = 1;
    window->state.app->preferences = saved;
}

/**
 * @brief Checks the arrow across the panel width and the text cursor on the code border.
 * @param editor Live editor with prepared frame, not NULL; ownership is retained.
 * @param window Live editor window, not NULL; coordinates are set in framebuffer pixels.
 * @return Returns nothing; logs cursor selection errors.
 */
static void gutter_cursor(tkui_widget *editor, tkui_window *window)
{
    tkui_core_rect anchor;
    tkui_sdl_cursor_kind kind;
    int x, pass;
    CHECK(tkui_code_view_anchor(editor->code->view, 0, &anchor));
    window->input.hovered = editor->state.id;
    /* Check the empty space below the rows: the panel occupies the entire height of the control. */
    for (pass = 0; pass < 2; ++pass)
    {
        window->input.pointer_y = pass ? editor->state.layout_bounds.bottom - 2 : anchor.top;
        for (x = editor->state.layout_bounds.left + 1; x <= anchor.left; ++x)
        {
            window->input.pointer_x = x;
            CHECK(tkui_sdl_app_refresh_cursor(window) == TKUI_OK);
            CHECK(tkui_sdl_window_get_cursor(window->native, &kind) == TKUI_SDL_OK);
            CHECK(kind == (x < anchor.left ? TKUI_SDL_CURSOR_DEFAULT : TKUI_SDL_CURSOR_TEXT));
        }
    }
}

/**
 * @brief Tests F8, Shift+F8, loop bypass, and unwrap with diagnostics.
 * @param editor Live displayed UI thread editor, not NULL; text is replaced.
 * @param window Editor window, not NULL.
 * @return Returns nothing, checks the cart, selects and saves the revision of the text.
 */
static void diagnostic_navigation(tkui_widget *editor, tkui_window *window)
{
    tkui_code_annotation fold = { TKUI_CODE_ANNOTATION_FOLD, 0, 9, NULL, 1 };
    tkui_code_diagnostic items[] = { { 10, 14, TKUI_CODE_DIAGNOSTIC_ERROR, "last", NULL, NULL },
                                     { 0, 14, TKUI_CODE_DIAGNOSTIC_ERROR, "wide", NULL, NULL },
                                     { 5, 9, TKUI_CODE_DIAGNOSTIC_WARNING, "body", NULL, NULL },
                                     { 14, 14, TKUI_CODE_DIAGNOSTIC_WARNING, "end", NULL, NULL } };
    tkui_code_document *document = editor->code->document;
    uint64_t revision;
    size_t count;
    const tkui_code_annotation *annotations;
    CHECK(tkui_set_text_utf8(editor, "head\nbody\nlast") == TKUI_OK);
    revision = tkui_code_document_revision(document);
    CHECK(tkui_code_editor_set_annotations(editor, &fold, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_diagnostics(editor, items, 4, revision) == TKUI_OK);
    frame(window->state.app);
    press(editor, window, TKUI_CODE_KEY_F8, 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 5);
    CHECK(tkui_code_document_selection(document, 0).anchor == 9);
    frame(window->state.app);
    annotations = tkui_code_editor_annotations(editor, &count);
    CHECK(annotations && count == 1 && !annotations[0].collapsed);
    press(editor, window, TKUI_CODE_KEY_F8, 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 10);
    press(editor, window, TKUI_CODE_KEY_F8, TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).caret == 5);
    press(editor, window, TKUI_CODE_KEY_F8, TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    press(editor, window, TKUI_CODE_KEY_F8, TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).caret == 14);
    press(editor, window, TKUI_CODE_KEY_F8, 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_diagnostics(editor, &count) && count == 4);
    CHECK(tkui_code_editor_set_diagnostics(editor, NULL, 0, revision) == TKUI_OK);
    CHECK(tkui_code_editor_goto_diagnostic(editor, 0) == 0);
}

/**
 * @brief Checks whether to exclude a user comment from the automatic envelope search.
 * @param editor Live UI thread editor, not NULL; text and parser are replaced.
 * @return Returns nothing, checks the actual closing parenthesis outside the comment.
 */
static void custom_comment_fold(tkui_widget *editor)
{
    const char *source = "header\n{\n/* } */\nbody\n}\nlast";
    tkui_code_span span = { 0, 0, TKUI_CODE_TOKEN_CUSTOM_FIRST };
    tkui_code_token_style_entry style = {
        TKUI_CODE_TOKEN_CUSTOM_FIRST, TKUI_CODE_TOKEN_COMMENT, 0, { 0, 0, 0 }
    };
    const tkui_code_annotation *annotations;
    size_t count;
    CHECK(tkui_set_text_utf8(editor, source) == TKUI_OK);
    span.start = (size_t)(strstr(source, "/*") - source);
    span.end = (size_t)(strstr(source, "*/") - source) + 2;
    CHECK(tkui_code_editor_set_token_styles(editor, &style, 1) == TKUI_OK);
    /* The controlled token snapshot lives until the synchronous search is completed. */
    editor->code->spans = &span;
    editor->code->span_count = 1;
    CHECK(tkui_sdl_code_fold(editor, 1, 0) == TKUI_OK);
    annotations = tkui_code_editor_annotations(editor, &count);
    CHECK(annotations && count == 1);
    CHECK(annotations && annotations[0].last == (size_t)(strrchr(source, '}') - source));
    CHECK(tkui_code_editor_set_parser(editor, NULL, NULL) == TKUI_OK);
    CHECK(tkui_code_editor_set_token_styles(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks language comments and block comment combinations through input.
 * @param editor Live UI thread editor, not NULL; text and language are replaced.
 * @param window Editor window, not NULL.
 * @return Returns nothing, checks for exact text and reversibility of commands.
 */
static void language_commands(tkui_widget *editor, tkui_window *window)
{
    char text[64] = { 0 };
    tkui_code_editing_rules markdown = { NULL, "<!--", "-->", NULL, 0 };
    CHECK(tkui_set_text_utf8(editor, "line") == TKUI_OK);
    CHECK(tkui_code_editor_set_language(editor, TKUI_CODE_LANGUAGE_PYTHON) == TKUI_OK);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == strlen("# line") + 1);
    CHECK(strcmp(text, "# line") == 0);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_editor_set_language(editor, TKUI_CODE_LANGUAGE_SQL) == TKUI_OK);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == strlen("-- line") + 1);
    CHECK(strcmp(text, "-- line") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'a', TKUI_CODE_KEY_CTRL);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == strlen("/*line*/") + 1);
    CHECK(strcmp(text, "/*line*/") == 0);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_editor_set_editing_rules(editor, &markdown) == TKUI_OK);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == strlen("<!--line-->") + 1);
    CHECK(strcmp(text, "<!--line-->") == 0);
    press(editor, window, '/', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == strlen("line") + 1);
    CHECK(strcmp(text, "line") == 0);
    CHECK(tkui_code_editor_set_language(editor, TKUI_CODE_LANGUAGE_CPP) == TKUI_OK);
}

/**
 * @brief Checks for line command keys, read-only and override combinations.
 * @param editor Borrowed UI thread editor, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; checks text, highlights, and undoes through the current input.
 */
static void line_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_INSERT_LINE_ABOVE, 0 };
    CHECK(tkui_set_text_utf8(editor, "  x\nend") == TKUI_OK);
    press(editor, window, 'l', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection(document, 0).caret == 4);
    press(editor, window, TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x\nend\n") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection(document, 0).caret == 4);
    CHECK(tkui_set_text_utf8(editor, "  x\nend") == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  \n  x\nend") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x\nend") == 0);
    press(editor, window, 'l', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection(document, 0).caret == 4);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x\nend") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x\n\nend") == 0);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks string merge, read-only prohibition, and user binding.
 * @param editor Borrowed UI thread editor, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; checks input, undo/redo and save selections.
 */
static void join_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_JOIN_LINES, 0 };
    CHECK(tkui_set_text_utf8(editor, "  x  \r\n\t y\nend") == TKUI_OK);
    press(editor, window, 'j', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x y\nend") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x  \r\n\t y\nend") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, 'j', TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x  \r\n\t y\nend") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x y\nend") == 0);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    press(editor, window, 'a', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'j', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "  x y end") == 0);
    CHECK(tkui_code_document_selection(document, 0).anchor == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == strlen(text));
}

/**
 * @brief Tests Ctrl+T, reassign, undo, and disable user edit in read-only.
 * @param editor Borrowed UI thread editor, not NULL; text and history are replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void transpose_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_TRANSPOSE_CHARACTERS, 0 };
    CHECK(tkui_set_text_utf8(editor, "e\xcc\x81😀x") == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_RIGHT, 0);
    press(editor, window, 't', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "😀e\xcc\x81x"));
    CHECK(tkui_code_document_selection(document, 0).caret == 7);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "e\xcc\x81😀x"));
    CHECK(tkui_code_document_selection(document, 0).caret == 3);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, 't', TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "e\xcc\x81😀x"));
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "😀e\xcc\x81x"));
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Simulates a parser failure to check navigation without valid tokens.
 * @param user Unused borrowed context; NULL is allowed.
 * @param text Borrowed UTF-8 from the current snapshot, not NULL; not readable.
 * @param length The length of text in bytes; not used.
 * @param edit Borrowed change or NULL; not used.
 * @param emit Token receiver; not called.
 * @param sink Borrowing context emit; not used.
 * @return Always 0: the analysis result is considered unreliable.
 */
static int failed_bracket_parser(void *user,
                                 const char *text,
                                 size_t length,
                                 const tkui_code_parse_edit *edit,
                                 tkui_code_emit_fn emit,
                                 void *sink)
{
    (void)user;
    (void)text;
    (void)length;
    (void)edit;
    (void)emit;
    (void)sink;
    return 0;
}

/**
 * @brief Checks for parentheses, line/comment exclusions, read-only and memory failures.
 * @param editor Borrowed UI thread editor shown, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; checks keys, API, several carts, and extension.
 */
static void bracket_shortcuts(tkui_widget *editor, tkui_window *window)
{
    const char *text = "{\r\n  const char *s = \"}\";\r\n  /* } */ (x[0]);\r\n}";
    tkui_code_document *document = editor->code->document;
    tkui_code_selection selections[2] = { { 0, 0 }, { 0, 0 } };
    tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_GOTO_BRACKET, 1 };
    size_t length = strlen(text), attempt;
    uint64_t revision, selection_revision;
    CHECK(tkui_code_editor_goto_bracket(NULL, 0) == -1);
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, text) == TKUI_OK);
    /* Until the tokens are received, the command saves the carts, excluding incorrect line jumps. */
    CHECK(tkui_code_editor_goto_bracket(editor, 0) == 0);
    for (attempt = 0; attempt < 200; ++attempt)
    {
        frame(window->state.app);
        if (!editor->code->submit && !editor->code->pending)
        {
            break;
        }
        SDL_Delay(1);
    }
    CHECK(attempt < 200);
    revision = tkui_code_document_revision(document);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, '\\', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).caret == length - 1);
    press(editor, window, '\\', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_code_document_selection(document, 0).anchor == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == length - 1);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    selections[0].anchor = selections[0].caret = 1;
    CHECK(tkui_code_document_set_selections(document, selections, 1) == TKUI_OK);
    CHECK(tkui_code_editor_goto_bracket(editor, 0) == 1);
    CHECK(tkui_code_document_selection(document, 0).caret == length);
    CHECK(tkui_code_editor_goto_bracket(editor, 0) == 1);
    CHECK(tkui_code_document_selection(document, 0).caret == 1);
    selections[0].anchor = selections[0].caret = (size_t)(strchr(text, '}') - text);
    CHECK(tkui_code_document_set_selections(document, selections, 1) == TKUI_OK);
    CHECK(tkui_code_editor_goto_bracket(editor, 0) == 0);
    selections[0].anchor = selections[0].caret = 0;
    selections[1].anchor = selections[1].caret = (size_t)(strchr(text, '[') - text);
    CHECK(tkui_code_document_set_selections(document, selections, 2) == TKUI_OK);
    selection_revision = tkui_code_document_selection_revision(document);
    for (attempt = 0; attempt < 2; ++attempt)
    {
        /* Both memory allocations are performed before at least one cart is changed. */
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_code_editor_goto_bracket(editor, 0) == -1);
        tkui_test_reset_allocations();
        CHECK(tkui_code_document_selection_revision(document) == selection_revision);
        CHECK(tkui_code_document_selection(document, 0).caret == 0);
        CHECK(tkui_code_document_selection(document, 1).caret == selections[1].caret);
    }
    CHECK(tkui_code_editor_goto_bracket(editor, 0) == 1);
    CHECK(tkui_code_document_selection_count(document) == 2);
    CHECK(tkui_code_document_selection(document, 0).caret == selections[1].caret + 2);
    CHECK(tkui_code_document_selection(document, 1).caret == length - 1);
    CHECK(tkui_code_document_revision(document) == revision);
    {
        tkui_code_annotation fold = { TKUI_CODE_ANNOTATION_FOLD, 0, length - 1, NULL, 1 };
        const tkui_code_annotation *annotations;
        size_t annotation_count = 0;
        selections[0].anchor = selections[0].caret = 0;
        CHECK(tkui_code_document_set_selections(document, selections, 1) == TKUI_OK);
        CHECK(tkui_code_editor_set_annotations(editor, &fold, 1) == TKUI_OK);
        CHECK(tkui_code_editor_goto_bracket(editor, 0) == 1);
        frame(window->state.app);
        annotations = tkui_code_editor_annotations(editor, &annotation_count);
        CHECK(annotation_count == 1 && annotations && !annotations[0].collapsed);
        CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    }
    /* The parser error removes the pending, but does not allow the strings to be treated as normal code. */
    CHECK(tkui_code_editor_set_parser(editor, failed_bracket_parser, NULL) == TKUI_OK);
    for (attempt = 0; attempt < 200; ++attempt)
    {
        frame(window->state.app);
        if (!editor->code->submit && !editor->code->pending)
        {
            break;
        }
        SDL_Delay(1);
    }
    CHECK(attempt < 200);
    selections[0].anchor = selections[0].caret = 0;
    CHECK(tkui_code_document_set_selections(document, selections, 1) == TKUI_OK);
    CHECK(tkui_code_editor_goto_bracket(editor, 0) == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    CHECK(tkui_code_editor_set_parser(editor, NULL, NULL) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Tests Shift+Alt+I, custom keymap and read-only string carts.
 * @param editor Borrowed UI thread editor, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; checks carts, common input, and undo.
 */
static void line_end_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    tkui_sdl_event input = { 0 };
    const tkui_code_document *document = tkui_code_editor_document(editor);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_CURSORS_AT_LINE_ENDS, 0 };
    CHECK(tkui_set_text_utf8(editor, "a\r\n\r\nЖ") == TKUI_OK);
    press(editor, window, 'a', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, 'i', TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT);
    CHECK(tkui_code_document_selection_count(document) == 3);
    CHECK(tkui_code_document_selection(document, 0).caret == 1);
    CHECK(tkui_code_document_selection(document, 1).caret == 3);
    CHECK(tkui_code_document_selection(document, 2).caret == 7);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, 'a', TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_code_document_selection_count(document) == 3);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    input.type = TKUI_SDL_EVENT_TEXT;
    input.text = ";";
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &input, window));
    CHECK(window->input_status == TKUI_OK);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "a;\r\n;\r\nЖ;") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "a\r\n\r\nЖ") == 0);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks the move and copy keys and the user edit lock.
 * @param editor Borrowed UI thread editor, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; records breaks of selections, read-only, and general undo.
 */
static void reorder_line_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_COPY_LINES_DOWN, 0 };
    CHECK(tkui_set_text_utf8(editor, "one\r\ntwo\r\nlast") == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_DOWN, 0);
    press(editor, window, TKUI_CODE_KEY_UP, TKUI_CODE_KEY_ALT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "two\r\none\r\nlast") == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_ALT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "one\r\ntwo\r\nlast") == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 5);
    press(editor, window, TKUI_CODE_KEY_UP, TKUI_CODE_KEY_ALT | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "one\r\ntwo\r\ntwo\r\nlast") == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 5);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_UP, TKUI_CODE_KEY_ALT);
    press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_ALT);
    press(editor, window, TKUI_CODE_KEY_UP, TKUI_CODE_KEY_ALT | TKUI_CODE_KEY_SHIFT);
    press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_ALT | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "one\r\ntwo\r\nlast") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "one\r\ntwo\r\ntwo\r\nlast") == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 10);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "one\r\ntwo\r\nlast") == 0);
}

/**
 * @brief Checks the binding of tail cleanup, read-only and viewer patch.
 * @param editor Borrowed UI thread editor, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; records text, general revocation, and access mode violations.
 */
static void trim_whitespace_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    const tkui_code_binding binding = {
        TKUI_CODE_KEY_F6, 0, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0
    };
    CHECK(tkui_set_text_utf8(editor, " a \t\r\nb  ") == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, " a \t\r\nb  ") == 0);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, " a\r\nb") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, " a \t\r\nb  ") == 0);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, " a\r\nb") == 0);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks overrides and deletes repeats from the keymap, view mode and undo.
 * @param editor Borrowed live UI thread editor, not NULL; text is replaced.
 * @param window Live editor window, not NULL.
 * @return Returns nothing; logs result and access mode violations.
 */
static void sort_line_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    const tkui_code_binding bindings[] = {
        { TKUI_CODE_KEY_F6, 0, TKUI_CODE_SORT_LINES_ASCENDING, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_SHIFT, TKUI_CODE_SORT_LINES_DESCENDING, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_CTRL, TKUI_CODE_REVERSE_LINES, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_ALT, TKUI_CODE_DELETE_DUPLICATE_LINES, 0 }
    };
    CHECK(tkui_set_text_utf8(editor, "b\r\na\nz") == TKUI_OK);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, bindings, 4) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "b\r\na\nz") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "a\r\nb\nz") == 0);
    press(editor, window, TKUI_CODE_KEY_F6, TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "z\r\nb\na") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "a\r\nb\nz") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "b\r\na\nz") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_SORT_LINES_ASCENDING, 0) == TKUI_OK);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "a\r\nb\nz") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "z\r\nb\na") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "a\r\nb\nz") == 0);
    CHECK(tkui_set_text_utf8(editor, "b\r\na\nb") == TKUI_OK);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, TKUI_CODE_KEY_ALT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "b\r\na\nb") == 0);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_DELETE_DUPLICATE_LINES, 0) == TKUI_OK);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "b\r\na") == 0);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_F6, TKUI_CODE_KEY_ALT);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "b\r\na") == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(strcmp(text, "b\r\na\nb") == 0);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks the keymap for indentation/EOL conversions and disables read-only user edits.
 * @param editor Borrowed live UI thread editor, not NULL; text and keymap are replaced.
 * @param window Borrowed editor window, not NULL.
 * @return Returns nothing; records text and history violations.
 */
static void indentation_shortcuts(tkui_widget *editor, tkui_window *window)
{
    char text[64];
    size_t index;
    const char *sources[] = { "\tx\r\n  y", "    x\r\n  y", "x\r\ny\n", "x\r\ny\n" };
    const char *results[] = { "    x\r\n  y", "\tx\r\n  y", "x\ny\n", "x\r\ny\r\n" };
    const tkui_code_binding bindings[] = {
        { TKUI_CODE_KEY_F6, 0, TKUI_CODE_INDENTATION_TO_SPACES, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_SHIFT, TKUI_CODE_INDENTATION_TO_TABS, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_CTRL, TKUI_CODE_EOL_TO_LF, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_ALT, TKUI_CODE_EOL_TO_CRLF, 0 }
    };
    CHECK(tkui_code_editor_set_keymap(editor, bindings, 4) == TKUI_OK);
    for (index = 0; index < 4; ++index)
    {
        const char *source = sources[index];
        const char *expected = results[index];
        unsigned modifiers = bindings[index].modifiers;
        CHECK(tkui_set_text_utf8(editor, source) == TKUI_OK);
        CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
        press(editor, window, TKUI_CODE_KEY_F6, modifiers);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, source) == 0);
        /* The program command, like apply_edits, remains available in read-only. */
        CHECK(tkui_code_editor_command(editor, (tkui_code_command)bindings[index].command, 0) ==
              TKUI_OK);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, expected) == 0);
        CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
        press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
        press(editor, window, TKUI_CODE_KEY_F6, modifiers);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, expected) == 0);
        press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, source) == 0);
    }
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks for keystrike, read-only, and custom keymap.
 * @param editor Borrowed live UI thread editor, not NULL; text is replaced.
 * @param window Live window owner, not NULL.
 * @return Returns nothing; checks the result and undoes the changes of several carts.
 */
static void delete_edge_shortcuts(tkui_widget *editor, tkui_window *window)
{
    static const tkui_code_binding bindings[] = {
        { TKUI_CODE_KEY_F6, 0, TKUI_CODE_DELETE_TO_LINE_START, 0 },
        { TKUI_CODE_KEY_F6, TKUI_CODE_KEY_SHIFT, TKUI_CODE_DELETE_TO_LINE_END, 0 }
    };
    const char *source = "abcd\r\nefgh";
    tkui_code_selection selections[] = { { 2, 2 }, { 8, 8 } };
    char text[64];
    size_t i;
    for (i = 0; i < 2; ++i)
    {
        uint32_t key = i ? TKUI_CODE_KEY_DELETE : TKUI_CODE_KEY_BACKSPACE;
        const char *expected = i ? "ab\r\nef" : "cd\r\ngh";
        CHECK(tkui_set_text_utf8(editor, source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(editor->code->document, selections, 2) == TKUI_OK);
        CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
        press(editor, window, key, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, source) == 0);
        CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
        press(editor, window, key, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, expected) == 0);
        press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
        CHECK(tkui_code_document_selection_count(editor->code->document) == 2);
        CHECK(tkui_code_document_selection(editor->code->document, 1).caret == 8);
        CHECK(tkui_code_editor_set_keymap(editor, bindings, 2) == TKUI_OK);
        CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
        press(editor, window, TKUI_CODE_KEY_F6, bindings[i].modifiers);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, source) == 0);
        CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
        press(editor, window, TKUI_CODE_KEY_F6, bindings[i].modifiers);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, expected) == 0);
        press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, source) == 0);
        CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    }
}

/**
 * @brief Checks the keys of name parts, Shift, read-only, keymap and multi-keys.
 * @param editor Borrowed live UI thread editor, not NULL; text is replaced.
 * @param window Live window owner, not NULL.
 * @return Returns nothing; checks positions, text, and single undo step.
 */
static void word_part_shortcuts(tkui_widget *editor, tkui_window *window)
{
    static const struct
    {
        uint32_t key;
        tkui_code_command command;
        int extend;
        size_t target;
        const char *expected;
    } cases[] = { { TKUI_CODE_KEY_LEFT, TKUI_CODE_WORD_PART_LEFT, 0, 0, "camelCaseName" },
                  { TKUI_CODE_KEY_RIGHT, TKUI_CODE_WORD_PART_RIGHT, 0, 9, "camelCaseName" },
                  { TKUI_CODE_KEY_LEFT, TKUI_CODE_WORD_PART_LEFT, 1, 0, "camelCaseName" },
                  { TKUI_CODE_KEY_RIGHT, TKUI_CODE_WORD_PART_RIGHT, 1, 9, "camelCaseName" },
                  { TKUI_CODE_KEY_BACKSPACE, TKUI_CODE_DELETE_WORD_PART_LEFT, 0, 0, "CaseName" },
                  { TKUI_CODE_KEY_DELETE, TKUI_CODE_DELETE_WORD_PART_RIGHT, 0, 5, "camelName" } };

    tkui_code_document *d = editor->code->document;
    size_t i;
    int custom, read_only;
    char text[64];
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        for (custom = 0; custom < 2; ++custom)
        {
            tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, cases[i].command, cases[i].extend };
            unsigned modifiers = TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT;
            int erase = i >= 4;
            if (cases[i].extend)
            {
                modifiers |= TKUI_CODE_KEY_SHIFT;
            }
            CHECK(tkui_code_editor_set_keymap(editor, custom ? &binding : NULL, custom) == TKUI_OK);
            for (read_only = 0; read_only < 2; ++read_only)
            {
                tkui_code_selection seed = { 5, 5 };
                int blocked = read_only && erase;
                uint64_t revision;
                CHECK(tkui_set_text_utf8(editor, "camelCaseName") == TKUI_OK);
                CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
                CHECK(tkui_code_editor_set_read_only(editor, read_only) == TKUI_OK);
                revision = tkui_code_document_revision(d);
                press(editor, window, custom ? binding.key : cases[i].key, custom ? 0 : modifiers);
                CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
                CHECK(strcmp(text, blocked ? "camelCaseName" : cases[i].expected) == 0);
                CHECK(tkui_code_document_selection(d, 0).caret == (blocked ? 5 : cases[i].target));
                CHECK(tkui_code_document_selection(d, 0).anchor ==
                      (blocked || cases[i].extend ? 5 : cases[i].target));
                if (!erase || blocked)
                {
                    CHECK(tkui_code_document_revision(d) == revision);
                }
                else
                {
                    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
                    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
                    CHECK(strcmp(text, "camelCaseName") == 0);
                    CHECK(tkui_code_document_selection(d, 0).caret == 5);
                }
            }
        }
    }
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    for (i = 0; i < 2; ++i)
    {
        tkui_code_selection seeds[] = { { 5, 5 }, { 19, 19 } };
        const char *expected = i ? "camelName\r\nHTTP" : "CaseName\r\nServer";
        CHECK(tkui_set_text_utf8(editor, "camelCaseName\r\nHTTPServer") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, seeds, 2) == TKUI_OK);
        press(editor,
              window,
              i ? TKUI_CODE_KEY_DELETE : TKUI_CODE_KEY_BACKSPACE,
              TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, expected) == 0);
        press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
        CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
        CHECK(strcmp(text, "camelCaseName\r\nHTTPServer") == 0);
        CHECK(tkui_code_document_selection_count(d) == 2);
        CHECK(tkui_code_document_selection(d, 1).caret == 19);
    }
}

/**
 * @brief Checks the vertical cart keys, reassignment, and read-only mode.
 * @param editor Live test window editor, not NULL; text is replaced.
 * @param window Owner's borrowed window, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void vertical_cursor_shortcuts(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *d = editor->code->document;
    size_t direction, custom, read_only;
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    for (direction = 0; direction < 2; ++direction)
    {
        for (custom = 0; custom < 2; ++custom)
        {
            tkui_code_binding binding = { TKUI_CODE_KEY_F6,
                                          0,
                                          direction ? TKUI_CODE_ADD_CURSOR_ABOVE
                                                    : TKUI_CODE_ADD_CURSOR_BELOW,
                                          0 };
            CHECK(tkui_code_editor_set_keymap(editor, custom ? &binding : NULL, custom) == TKUI_OK);
            for (read_only = 0; read_only < 2; ++read_only)
            {
                tkui_code_selection seed = { direction ? 11 : 4, direction ? 11 : 4 };
                uint64_t revision;
                size_t i;
                CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
                CHECK(tkui_set_text_utf8(editor, "abcdef\nx\nabcdef") == TKUI_OK);
                CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
                CHECK(tkui_code_editor_set_read_only(editor, (int)read_only) == TKUI_OK);
                revision = tkui_code_document_revision(d);
                for (i = 0; i < 2; ++i)
                {
                    press(editor,
                          window,
                          custom      ? TKUI_CODE_KEY_F6
                          : direction ? TKUI_CODE_KEY_UP
                                      : TKUI_CODE_KEY_DOWN,
                          custom ? 0 : TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT);
                }
                CHECK(tkui_code_document_selection_count(d) == 3);
                CHECK(tkui_code_document_selection(d, 0).caret == (direction ? 2 : 4));
                CHECK(tkui_code_document_selection(d, 1).caret == 8);
                CHECK(tkui_code_document_selection(d, 2).caret == (direction ? 11 : 13));
                CHECK(tkui_code_document_revision(d) == revision);
            }
        }
    }
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "header\nhidden\nlast") == TKUI_OK);
    {
        tkui_code_annotation fold = { TKUI_CODE_ANNOTATION_FOLD, 0, 13, NULL, 1 };
        CHECK(tkui_code_editor_set_annotations(editor, &fold, 1) == TKUI_OK);
        press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT);
        frame(window->state.app);
        CHECK(tkui_code_document_selection_count(d) == 2);
        CHECK(tkui_code_document_selection(d, 1).caret == 7);
        CHECK(!editor->code->annotations[0].collapsed);
    }
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks Escape, Reassignment, Read-Only, and Priority of IME Compositions.
 * @param editor Live test window editor, not NULL; text is replaced.
 * @param window Owner's borrowed window, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void remove_cursor_shortcuts(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *d = editor->code->document;
    tkui_code_selection selections[] = { { 3, 1 }, { 6, 6 } };
    tkui_sdl_event escape = { 0 }, composition = { 0 };
    tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 0 };
    size_t read_only;
    escape.type = TKUI_SDL_EVENT_KEY_DOWN;
    escape.key = TKUI_CODE_KEY_ESCAPE;
    CHECK(tkui_set_text_utf8(editor, "abcdefghi") == TKUI_OK);
    for (read_only = 0; read_only < 2; ++read_only)
    {
        uint64_t revision = tkui_code_document_revision(d);
        CHECK(tkui_code_editor_set_read_only(editor, (int)read_only) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        press(editor, window, TKUI_CODE_KEY_ESCAPE, 0);
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_document_selection(d, 0).anchor == 3);
        CHECK(tkui_code_document_selection(d, 0).caret == 1);
        CHECK(tkui_code_document_revision(d) == revision);
        /* The repeated Escape should continue the routing while preserving the main selection. */
        CHECK(!tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &escape, window));
        CHECK(tkui_code_document_selection(d, 0).anchor == 3);
        press(editor, window, 'u', TKUI_CODE_KEY_CTRL);
        CHECK(tkui_code_document_selection_count(d) == 2);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        press(editor, window, TKUI_CODE_KEY_F6, 0);
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    }
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    composition.type = TKUI_SDL_EVENT_COMPOSITION;
    composition.text = "あ";
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &composition, window));
    CHECK(!tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &escape, window));
    CHECK(tkui_code_document_selection_count(d) == 2);
    composition.text = "";
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &composition, window));
    /* Explicit Escape reassignment has priority over standard carriage removal. */
    binding.key = TKUI_CODE_KEY_ESCAPE;
    binding.command = TKUI_CODE_SELECT_ALL;
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_ESCAPE, 0);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 0).caret == 9);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks single and bulk wrapping, memory preview and memory failures.
 * @param editor Live UI thread editor, not NULL; text and annotations are replaced.
 * @param window Window owner, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void fold_shortcuts(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *d = editor->code->document;
    tkui_code_annotation folds[2] = { { 0 }, { 0 } };
    tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_FOLD, 0 };
    tkui_code_selection selection;
    uint64_t revision, selection_revision;
    CHECK(tkui_set_text_utf8(editor, "outer {\ninner {\nx\n}\n}\nend") == TKUI_OK);
    folds[0].kind = folds[1].kind = TKUI_CODE_ANNOTATION_FOLD;
    folds[0].last = tkui_code_document_line_start(d, 4);
    folds[1].first = tkui_code_document_line_start(d, 1);
    folds[1].last = tkui_code_document_line_start(d, 3);
    CHECK(tkui_code_editor_set_annotations(editor, folds, 2) == TKUI_OK);
    selection.anchor = selection.caret = tkui_code_document_line_start(d, 2);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_editor_fold_at_caret(editor, TKUI_CODE_ACTION_FOLD) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(!editor->code->annotations[0].collapsed && !editor->code->annotations[1].collapsed);

    press(editor, window, '[', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(!editor->code->annotations[0].collapsed && editor->code->annotations[1].collapsed);
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_end(d, 1));
    press(editor, window, '[', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(!editor->code->annotations[0].collapsed && editor->code->annotations[1].collapsed);
    press(editor, window, ']', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(!editor->code->annotations[0].collapsed && !editor->code->annotations[1].collapsed);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'l', TKUI_CODE_KEY_CTRL);
    CHECK(!editor->code->annotations[0].collapsed && editor->code->annotations[1].collapsed);
    CHECK(tkui_code_editor_fold_at_caret(editor, TKUI_CODE_ACTION_UNFOLD) == TKUI_OK);
    CHECK(!editor->code->annotations[1].collapsed);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(editor->code->annotations[1].collapsed);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);

    /* The heading with brackets is collapsed without the annotations being transmitted. */
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    press(editor, window, '[', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(editor->code->annotation_count == 1 && editor->code->annotations[0].collapsed);
    CHECK(editor->code->annotations[0].first == folds[1].first);
    CHECK(tkui_code_editor_fold_at_caret(editor, TKUI_CODE_ACTION_COPY) == TKUI_ERROR_ARGUMENT);

    /* The nested header is hidden by the outer wrap along with both ends of the selection. */
    CHECK(tkui_code_editor_set_annotations(editor, folds, 2) == TKUI_OK);
    selection.anchor = tkui_code_document_line_start(d, 1);
    selection.caret = tkui_code_document_line_start(d, 3);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    selection_revision = tkui_code_document_selection_revision(d);
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_code_editor_fold_all(editor, 1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(!editor->code->annotations[0].collapsed && !editor->code->annotations[1].collapsed);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, '0', TKUI_CODE_KEY_CTRL);
    CHECK(editor->code->annotations[0].collapsed && editor->code->annotations[1].collapsed);
    CHECK(tkui_code_document_selection(d, 0).anchor == tkui_code_document_line_end(d, 0));
    CHECK(tkui_code_document_selection(d, 0).caret == tkui_code_document_line_end(d, 0));
    selection_revision = tkui_code_document_selection_revision(d);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'j', TKUI_CODE_KEY_CTRL);
    CHECK(!editor->code->annotations[0].collapsed && !editor->code->annotations[1].collapsed);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_editor_set_annotations(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Checks for recursive combinations, block boundaries, and memory failure.
 * @param editor Live UI thread editor, not NULL; text and annotations are replaced.
 * @param window Window owner, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void recursive_folds(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *document = editor->code->document;
    tkui_code_selection selections[2];
    const tkui_code_annotation *folds;
    size_t count;
    uint64_t revision;
    CHECK(tkui_set_text_utf8(editor, "outer:\r\n\tinner:\r\n\t\tx\r\nother:\r\n\ty") == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    selections[0].anchor = 0;
    selections[0].caret = 0;
    selections[1].anchor = tkui_code_document_line_start(document, 2);
    selections[1].caret = tkui_code_document_line_start(document, 4);
    CHECK(tkui_code_document_set_selections(document, selections, 2) == TKUI_OK);
    revision = tkui_code_document_revision(document);

    /* Failure to prepare ranges preserves existing allocations. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_editor_fold_at_caret(editor, TKUI_CODE_ACTION_FOLD_RECURSIVELY) ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    tkui_code_editor_annotations(editor, &count);
    CHECK(count == 0 && tkui_code_document_selection(document, 1).anchor == selections[1].anchor);

    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, '[', TKUI_CODE_KEY_CTRL);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 3 && folds[0].collapsed && folds[1].collapsed && !folds[2].collapsed);
    CHECK(tkui_code_document_selection(document, 1).anchor ==
          tkui_code_document_line_end(document, 0));
    CHECK(tkui_code_document_selection(document, 1).caret == selections[1].caret);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, ']', TKUI_CODE_KEY_CTRL);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 3 && !folds[0].collapsed && !folds[1].collapsed && !folds[2].collapsed);

    /* You can also unfold a closed nested box from an open header. */
    selections[1].anchor = selections[1].caret = tkui_code_document_line_start(document, 1);
    CHECK(tkui_code_document_set_selections(document, &selections[1], 1) == TKUI_OK);
    CHECK(tkui_code_editor_fold_at_caret(editor, TKUI_CODE_ACTION_FOLD) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(document, selections, 1) == TKUI_OK);
    CHECK(tkui_code_editor_fold_at_caret(editor, TKUI_CODE_ACTION_UNFOLD_RECURSIVELY) == TKUI_OK);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 3 && !folds[1].collapsed);
    CHECK(tkui_code_document_revision(document) == revision);

    /* The outer block without indentation is defined by the brackets, the inner one by the indent. */
    CHECK(tkui_set_text_utf8(editor, "outer {\ninner {\n  x\n}\n}\nend") == TKUI_OK);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, '[', TKUI_CODE_KEY_CTRL);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 2 && folds[0].collapsed && folds[1].collapsed);
    CHECK(folds && count == 2 && tkui_code_document_line_at(document, folds[0].last) == 4);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Tests the normal and recursive click on the drawn wrapper field.
 * @param editor The UI thread editor displayed, not NULL; text is replaced.
 * @param window Owner window, not NULL; geometry is updated before each click.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void fold_gutter_shortcuts(tkui_widget *editor, tkui_window *window)
{
    const unsigned modifiers[] = { TKUI_SDL_MOD_SHIFT, 0, TKUI_SDL_MOD_SHIFT, TKUI_SDL_MOD_SHIFT };
    const int outer_collapsed[] = { 1, 0, 1, 0 };
    const int inner_collapsed[] = { 1, 1, 1, 0 };
    size_t i;
    /* The outer block is defined by parentheses, the inner by the x line indentation. */
    CHECK(tkui_set_text_utf8(editor, "outer {\ninner {\n  x\n}\n}\nend") == TKUI_OK);
    for (i = 0; i < sizeof(modifiers) / sizeof(modifiers[0]); ++i)
    {
        tkui_pixel_rect anchor;
        size_t line, byte, count;
        int x, y, gutter = TKUI_CODE_GUTTER_NONE;
        const tkui_code_annotation *folds;
        frame(window->state.app);
        if (!tkui_code_editor_anchor(editor, 0, &anchor))
        {
            CHECK(0);
            return;
        }
        y = anchor.y + anchor.height / 2;
        /* Determine the coordinate in the drawn field taking into account the font and the window scale. */
        for (x = anchor.x - 1; x >= 0; --x)
        {
            if (tkui_code_view_hit(editor->code->view, x, y, &line, &byte, &gutter, NULL) &&
                gutter == TKUI_CODE_GUTTER_FOLD)
            {
                break;
            }
        }
        if (x < 0 || line != 0)
        {
            CHECK(0);
            return;
        }
        route_pointer_at(
            editor, window, TKUI_SDL_EVENT_POINTER_DOWN, 0, modifiers[i], 1, x - anchor.x);
        route_pointer_at(
            editor, window, TKUI_SDL_EVENT_POINTER_UP, 0, modifiers[i], 1, x - anchor.x);
        folds = tkui_code_editor_annotations(editor, &count);
        CHECK(folds && count == 2 && folds[0].collapsed == outer_collapsed[i] &&
              folds[1].collapsed == inner_collapsed[i]);
        CHECK(folds && count == 2 &&
              tkui_code_document_line_at(editor->code->document, folds[0].last) == 4);
    }
}

/**
 * @brief Checks the winding levels, main carriage protection and atomicity.
 * @param editor Live UI thread editor, not NULL; text and highlights are replaced.
 * @param window Window owner, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void fold_levels(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *document = editor->code->document;
    tkui_code_annotation right = { TKUI_CODE_ANNOTATION_FOLD, 0, 0, NULL, 0 };
    tkui_code_selection selections[2];
    tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_FOLD_LEVEL_1, 0 };
    const tkui_code_annotation *folds;
    size_t count;
    uint64_t revision, selection_revision;
    CHECK(tkui_set_text_utf8(
              editor, "left:\n  near:\n    x\nright:\n  remote:\n    deeper:\n      y\nend") ==
          TKUI_OK);
    /* The explicit annotation is the first in the array, although its lines are after the left block. */
    right.first = tkui_code_document_line_start(document, 3);
    right.last = tkui_code_document_line_end(document, 6);
    CHECK(tkui_code_editor_set_annotations(editor, &right, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    selections[0].anchor = selections[0].caret = tkui_code_document_line_start(document, 2);
    selections[1].anchor = selections[1].caret = tkui_code_document_line_start(document, 6);
    CHECK(tkui_code_document_set_selections(document, selections, 2) == TKUI_OK);
    revision = tkui_code_document_revision(document);
    CHECK(tkui_code_editor_fold_level(editor, 0) == TKUI_ERROR_ARGUMENT);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, '2', TKUI_CODE_KEY_CTRL);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 5 && !folds[0].collapsed && !folds[1].collapsed &&
          !folds[2].collapsed && folds[3].collapsed && !folds[4].collapsed);
    CHECK(tkui_code_document_selection(document, 0).caret == selections[0].caret);
    CHECK(tkui_code_document_selection(document, 1).caret ==
          tkui_code_document_line_end(document, 4));
    CHECK(tkui_code_editor_fold_all(editor, 0) == TKUI_OK);

    /* Failure to prepare a closed-line map does not publish a new level snapshot. */
    selection_revision = tkui_code_document_selection_revision(document);
    tkui_test_fail_allocations_after(2);
    CHECK(tkui_code_editor_fold_level(editor, 3) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_selection_revision(document) == selection_revision);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 5 && !folds[4].collapsed);
    CHECK(tkui_code_editor_fold_level(editor, 3) == TKUI_OK);
    CHECK(tkui_code_editor_fold_level(editor, 10) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 5 && folds[0].collapsed && !folds[1].collapsed && !folds[2].collapsed &&
          !folds[3].collapsed && folds[4].collapsed);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Checks for block transitions, hidden target, and memory allocation failure.
 * @param editor Live UI thread editor, not NULL; text and highlights are replaced.
 * @param window Window owner, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void fold_navigation(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *document = editor->code->document;
    tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_GOTO_PREVIOUS_FOLD, 0 };
    const tkui_code_annotation *folds;
    size_t count, i;
    CHECK(tkui_set_text_utf8(editor,
                             "outer:\r\n  left:\r\n    x\r\n  right:\r\n    y\r\n"
                             "next:\r\n  z\r\nend") == TKUI_OK);
    uint64_t revision = tkui_code_document_revision(document);
    size_t left = tkui_code_document_line_start(document, 1);
    size_t right = tkui_code_document_line_start(document, 3);
    size_t next = tkui_code_document_line_start(document, 5);
    tkui_code_selection selections[] = { { 1, 0 }, { next, next } };
    CHECK(tkui_code_document_set_selections(document, selections, 2) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    CHECK(tkui_code_editor_goto_fold(editor, TKUI_CODE_ACTION_FOLD) == TKUI_ERROR_ARGUMENT);
    uint64_t selection_revision = tkui_code_document_selection_revision(document);
    /* The missing target does not collapse the current allocations. */
    CHECK(tkui_code_editor_goto_fold(editor, TKUI_CODE_ACTION_GOTO_PARENT_FOLD) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(document) == selection_revision);
    tkui_status status = TKUI_ERROR_MEMORY;
    for (i = 0; i < 32 && status == TKUI_ERROR_MEMORY; ++i)
    {
        tkui_test_fail_allocations_after(i);
        status = tkui_code_editor_goto_fold(editor, TKUI_CODE_ACTION_GOTO_NEXT_FOLD);
        tkui_test_reset_allocations();
        if (status == TKUI_ERROR_MEMORY)
        {
            CHECK(tkui_code_document_selection_revision(document) == selection_revision);
        }
    }
    CHECK(status == TKUI_OK);
    CHECK(tkui_code_document_selection_count(document) == 1);
    CHECK(tkui_code_document_selection(document, 0).caret == next);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(document) == 2);
    CHECK(tkui_code_document_selection(document, 0).anchor == 1);

    CHECK(tkui_code_editor_fold_all(editor, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(document, &(tkui_code_selection){ right, right }, 1) ==
          TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_code_document_selection(document, 0).caret == left);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 4 && !folds[0].collapsed && folds[1].collapsed);
    CHECK(tkui_code_editor_goto_fold(editor, TKUI_CODE_ACTION_GOTO_NEXT_FOLD) == TKUI_OK);
    CHECK(tkui_code_document_selection(document, 0).caret == right);
    CHECK(tkui_code_editor_goto_fold(editor, TKUI_CODE_ACTION_GOTO_PARENT_FOLD) == TKUI_OK);
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Tests for random keyboard collapse and atomicity of errors.
 * @param editor Live UI thread editor, not NULL; text and highlights are replaced.
 * @param window Window owner, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void fold_except_selected(tkui_widget *editor, tkui_window *window)
{
    tkui_code_document *document = editor->code->document;
    const tkui_code_annotation *folds;
    size_t count, i;
    CHECK(tkui_set_text_utf8(editor,
                             "outer:\n  keep:\n    child:\n      x\n  fold:\n    y\n"
                             "keepToo:\n  z\nfoldToo:\n  q\nend") == TKUI_OK);
    uint64_t revision = tkui_code_document_revision(document);
    size_t keep = tkui_code_document_line_start(document, 1);
    size_t keep_too = tkui_code_document_line_start(document, 6);
    tkui_code_selection selections[] = { { keep, keep }, { keep_too + 2, keep_too } };
    CHECK(tkui_code_document_set_selections(document, selections, 2) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    uint64_t selection_revision = tkui_code_document_selection_revision(document);
    /* Each possible failure until the first successful wrapping saves the original snapshot. */
    tkui_status status = TKUI_ERROR_MEMORY;
    for (i = 0; i < 32 && status == TKUI_ERROR_MEMORY; ++i)
    {
        tkui_test_fail_allocations_after(i);
        status = tkui_code_editor_fold_all_except(editor, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_ERROR_MEMORY)
        {
            tkui_code_editor_annotations(editor, &count);
            CHECK(count == 0);
            CHECK(tkui_code_document_selection_revision(document) == selection_revision);
        }
    }
    CHECK(status == TKUI_OK);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 6 && !folds[0].collapsed && !folds[1].collapsed &&
          !folds[2].collapsed && folds[3].collapsed && !folds[4].collapsed && folds[5].collapsed);
    CHECK(tkui_code_document_selection_revision(document) == selection_revision);

    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, '=', TKUI_CODE_KEY_CTRL);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 6 && !folds[3].collapsed && !folds[5].collapsed);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, '-', TKUI_CODE_KEY_CTRL);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 6 && folds[3].collapsed && folds[5].collapsed);

    /* After all frames are collapsed, the exception leaves the selected header closed. */
    CHECK(tkui_code_editor_fold_all(editor, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(
              document, &(tkui_code_selection){ keep_too, keep_too }, 1) == TKUI_OK);
    CHECK(tkui_code_editor_fold_all_except(editor, 0) == TKUI_OK);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 6 && !folds[0].collapsed && !folds[1].collapsed &&
          !folds[2].collapsed && !folds[3].collapsed && folds[4].collapsed && !folds[5].collapsed);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Checks for the search of the envelopes by indentation, recount after editing and explicit priority.
 * @param editor Live UI thread editor, not NULL; text and annotations are replaced.
 * @return Returns nothing, checks CRLF boundaries, carts, and atomicity.
 */
static void indentation_folds(tkui_widget *editor)
{
    tkui_code_document *document = editor->code->document;
    tkui_code_annotation explicit_fold = { TKUI_CODE_ANNOTATION_FOLD, 0, 0, NULL, 0 };
    tkui_code_selection selection;
    tkui_code_text_edit edit;
    const tkui_code_annotation *folds;
    size_t count, limit;
    uint64_t revision, selection_revision;
    CHECK(tkui_set_text_utf8(editor, "outer:\r\n\tinner:\r\n\r\n\t  x\r\n\r\nend") == TKUI_OK);
    explicit_fold.first = tkui_code_document_line_start(document, 1);
    explicit_fold.last = tkui_code_document_line_start(document, 4);
    CHECK(tkui_code_editor_set_annotations(editor, &explicit_fold, 1) == TKUI_OK);
    selection.anchor = selection.caret = tkui_code_document_line_end(document, 3);
    CHECK(tkui_code_document_set_selections(document, &selection, 1) == TKUI_OK);
    revision = tkui_code_document_revision(document);
    selection_revision = tkui_code_document_selection_revision(document);
    for (limit = 0; limit < 32; ++limit)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_editor_fold_all(editor, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_code_document_selection_revision(document) == selection_revision);
        CHECK(tkui_code_document_revision(document) == revision);
        folds = tkui_code_editor_annotations(editor, &count);
        CHECK(folds && count == 1 && !folds[0].collapsed);
    }
    CHECK(limit < 32);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 2 && folds[0].collapsed && folds[1].collapsed);
    CHECK(folds && count == 2 && folds[0].last == explicit_fold.last && folds[1].first == 0 &&
          folds[1].last == tkui_code_document_line_start(document, 3));
    CHECK(tkui_code_document_selection(document, 0).caret ==
          tkui_code_document_line_end(document, 0));
    CHECK(tkui_code_editor_fold_all(editor, 0) == TKUI_OK);

    /* Editing beyond the previous boundary increases the automatically found block. */
    edit.first = edit.last = tkui_code_document_line_start(document, 5);
    edit.text = "\tlast\r\n";
    CHECK(tkui_code_editor_apply_edits(editor, &edit, 1, revision) == TKUI_OK);
    CHECK(tkui_code_editor_fold_all(editor, 1) == TKUI_OK);
    folds = tkui_code_editor_annotations(editor, &count);
    CHECK(folds && count == 2 && folds[0].last == explicit_fold.last &&
          folds[1].last == tkui_code_document_line_start(document, 5));
}

/**
 * @brief Checks two-step commands, keymap priority, undo and no auto-repeat.
 * @param editor Live UI thread editor, not NULL; text is replaced.
 * @param window Window owner, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void chord_shortcuts(tkui_widget *editor, tkui_window *window)
{
    const tkui_code_document *d = tkui_code_editor_document(editor);
    tkui_code_binding binding = { 'd', TKUI_CODE_KEY_CTRL, TKUI_CODE_SELECT_ALL, 0 };
    tkui_sdl_event repeat = { 0 }, modifier = { 0 };
    repeat.type = TKUI_SDL_EVENT_KEY_DOWN;
    repeat.key = 'x';
    repeat.modifiers = TKUI_CODE_KEY_CTRL;
    repeat.repeat = 1;
    modifier.type = TKUI_SDL_EVENT_KEY_DOWN;
    modifier.key = TKUI_SDL_KEY_UNKNOWN;
    modifier.modifiers = TKUI_CODE_KEY_CTRL;
    CHECK(tkui_set_text_utf8(editor, "one one one \t") == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    CHECK(!tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &modifier, window));
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 1).anchor == 8);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'x', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_length(d) == 13);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'x', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &repeat, window));
    CHECK(tkui_code_document_length(d) == 11);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_length(d) == 13);

    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_ESCAPE, 0);
    CHECK(tkui_code_document_selection_count(d) == 2);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection_count(d) == 3);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    editor->code->chord_deadline = tkui_sdl_ticks();
    press(editor, window, TKUI_CODE_KEY_ESCAPE, 0);
    CHECK(tkui_code_document_selection_count(d) == 1);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, TKUI_CODE_KEY_RIGHT, 0);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);

    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection(d, 0).caret == 13);
    binding.key = 'k';
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    CHECK(editor->code->chord_deadline == 0);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks comment commands through two-step combinations and custom keymap.
 * @param editor A non-null, live editor on its UI thread.
 * @param window Window owner, not NULL.
 * @return Returns nothing, checks content, cancels, and view mode.
 */
static void line_comment_shortcuts(tkui_widget *editor, tkui_window *window)
{
    const tkui_code_document *d = tkui_code_editor_document(editor);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_REMOVE_LINE_COMMENT, 0 };
    char text[32] = { 0 };

    CHECK(tkui_set_text_utf8(editor, "one\r\n// two") == TKUI_OK);
    press(editor, window, 'a', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'c', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_read(d, 0, text, sizeof(text)) == 17);
    CHECK(memcmp(text, "// one\r\n// // two", 17) == 0);

    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'u', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_length(d) == 17);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    press(editor, window, 'k', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'u', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_read(d, 0, text, sizeof(text)) == 11);
    CHECK(memcmp(text, "one\r\n// two", 11) == 0);

    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_code_document_read(d, 0, text, sizeof(text)) == 8);
    CHECK(memcmp(text, "one\r\ntwo", 8) == 0);
    press(editor, window, 'z', TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_length(d) == 11);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Checks standard and custom search and move combinations in the view.
 * @param editor Live UI thread editor, not NULL; result mode is available for writing again.
 * @param window Window owner, not NULL.
 * @return Returns nothing, checks the active range and no edit.
 */
static void move_occurrence_shortcut(tkui_widget *editor, tkui_window *window)
{
    const tkui_code_binding binding = {
        TKUI_CODE_KEY_F6, 0, TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE, 0
    };
    const tkui_code_document *document = tkui_code_editor_document(editor);
    uint64_t revision;
    CHECK(tkui_set_text_utf8(editor, "one one one") == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    revision = tkui_code_document_revision(document);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL);
    press(editor, window, 'd', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection_count(document) == 2);
    CHECK(tkui_code_document_selection(document, 0).anchor == 0);
    CHECK(tkui_code_document_selection(document, 1).anchor == 8);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(tkui_code_document_selection(document, 1).anchor == 4);
    press(editor, window, TKUI_CODE_KEY_F2, TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection_count(document) == 3);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);

    /* The empty carriage takes the Unicode segment, and the literal search is case sensitive. */
    CHECK(tkui_set_text_utf8(editor, "кот КОТ\r\nкот") == TKUI_OK);
    revision = tkui_code_document_revision(document);
    press(editor, window, TKUI_CODE_KEY_F3, TKUI_CODE_KEY_CTRL);
    CHECK(tkui_code_document_selection_count(document) == 1);
    CHECK(tkui_code_document_selection(document, 0).anchor == strlen("кот КОТ\r\n"));
    press(editor, window, TKUI_CODE_KEY_F3, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).anchor == 0);
    CHECK(tkui_code_document_selection(document, 0).caret == strlen("кот"));
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Tests keyboard scrolling of lines and pages with scrollback in view mode.
 * @param editor Live UI thread editor, not NULL; after verification, available for writing again.
 * @param window Window owner, not NULL.
 * @return Returns nothing, checks the position of the view and audit selections window.
 */
static void keyboard_scroll(tkui_widget *editor, tkui_window *window)
{
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_SCROLL_PAGE_DOWN, 0 };
    tkui_sdl_code_editor *code = editor->code;
    const tkui_code_document *document = code->document;
    tkui_code_annotation fold = { 0 };
    char source[257];
    size_t i, rows;
    uint64_t revision, selection_revision;
    for (i = 0; i < sizeof(source) - 1; i += 2)
    {
        source[i] = 'x';
        source[i + 1] = '\n';
    }
    source[i] = '\0';
    CHECK(tkui_set_text_utf8(editor, source) == TKUI_OK);
    fold.last = tkui_code_document_line_end(document, 3);
    fold.collapsed = 1;
    CHECK(tkui_code_editor_set_annotations(editor, &fold, 1) == TKUI_OK);
    CHECK(tkui_code_editor_command(editor, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    CHECK(tkui_code_editor_scroll(editor, 0, 0) == TKUI_OK);
    rows = tkui_code_view_rows(code->view);
    CHECK(rows > 0 && rows < 120);
    revision = tkui_code_document_revision(document);
    selection_revision = tkui_code_document_selection_revision(document);

    press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_CTRL);
    CHECK(code->first_line == 4);
    press(editor, window, TKUI_CODE_KEY_UP, TKUI_CODE_KEY_CTRL);
    CHECK(code->first_line == 0);
    press(editor, window, TKUI_CODE_KEY_PAGE_DOWN, TKUI_CODE_KEY_ALT);
    CHECK(code->first_line == rows + 3);
    press(editor, window, TKUI_CODE_KEY_PAGE_UP, TKUI_CODE_KEY_ALT);
    CHECK(code->first_line == 0);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(code->first_line == rows + 3);
    CHECK(tkui_code_editor_scroll(editor, 128, 0) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_DOWN, TKUI_CODE_KEY_CTRL);
    CHECK(code->first_line == 128);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_document_selection_revision(document) == selection_revision);
    CHECK(code->annotations[0].collapsed);

    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
}

/**
 * @brief Checks Insert, AutoRepeat, IME and Read-Only Input Blocking.
 * @param editor Live editor of test window, not NULL; changes text and modes.
 * @param window Borrowed editor window, not NULL.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void overwrite_shortcut(tkui_widget *editor, tkui_window *window)
{
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_TOGGLE_OVERWRITE, 0 };
    tkui_sdl_event input = { 0 };
    char text[32] = { 0 };
    CHECK(tkui_set_text_utf8(editor, "e\xcc\x81😀c") == TKUI_OK);
    CHECK(!tkui_code_editor_get_overwrite(editor));
    press(editor, window, TKUI_CODE_KEY_INSERT, 0);
    CHECK(tkui_code_editor_get_overwrite(editor));
    input.type = TKUI_SDL_EVENT_KEY_DOWN;
    input.key = TKUI_CODE_KEY_INSERT;
    input.repeat = 1;
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &input, window));
    CHECK(tkui_code_editor_get_overwrite(editor));
    input.type = TKUI_SDL_EVENT_TEXT;
    input.text = "(";
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &input, window));
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "(😀c"));
    input.type = TKUI_SDL_EVENT_COMPOSITION;
    input.text = "あ";
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &input, window));
    input.type = TKUI_SDL_EVENT_TEXT;
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &input, window));
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "(あ😀c"));
    CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_INSERT, 0);
    CHECK(tkui_sdl_code_notify(editor, TKUI_SDL_INPUT_EVENT, &input, window));
    CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "(あ😀c"));
    CHECK(tkui_code_editor_get_overwrite(editor));
    CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(editor, &binding, 1) == TKUI_OK);
    press(editor, window, TKUI_CODE_KEY_F6, 0);
    CHECK(!tkui_code_editor_get_overwrite(editor));
    CHECK(tkui_code_editor_set_keymap(editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Runs keyboard input, navigation, scroll, and multi-selection tests.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    tkui_app *app = tkui_app_create();
    tkui_window *window = tkui_window_create_utf8(app, "Editor input", 480, 320);
    tkui_widget *editor = tkui_code_editor_utf8(window, "header\n{\nx\n}\nabcdefg\nlast");
    CHECK(app && window && editor);
    if (editor)
    {
        tkui_window_show(window);
        frame(app);
        gutter_cursor(editor, window);
        folded_navigation(editor, window);
        custom_comment_fold(editor);
        diagnostic_navigation(editor, window);
        language_commands(editor, window);
        line_shortcuts(editor, window);
        join_shortcuts(editor, window);
        transpose_shortcuts(editor, window);
        bracket_shortcuts(editor, window);
        line_end_shortcuts(editor, window);
        reorder_line_shortcuts(editor, window);
        trim_whitespace_shortcuts(editor, window);
        sort_line_shortcuts(editor, window);
        indentation_shortcuts(editor, window);
        delete_edge_shortcuts(editor, window);
        word_part_shortcuts(editor, window);
        vertical_cursor_shortcuts(editor, window);
        remove_cursor_shortcuts(editor, window);
        overwrite_shortcut(editor, window);
        move_occurrence_shortcut(editor, window);
        chord_shortcuts(editor, window);
        line_comment_shortcuts(editor, window);
        fold_shortcuts(editor, window);
        indentation_folds(editor);
        recursive_folds(editor, window);
        fold_gutter_shortcuts(editor, window);
        fold_levels(editor, window);
        fold_navigation(editor, window);
        fold_except_selected(editor, window);
        keyboard_scroll(editor, window);
        CHECK(tkui_set_text_utf8(editor, "0123456789") == TKUI_OK);
        CHECK(tkui_code_editor_scroll(editor, 0, 0) == TKUI_OK);
        frame(app);
        return_focus_drag(editor, window);
        CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
        routed_drag(editor, window);
        CHECK(!tkui_sdl_edit_session_active(editor->code->session));
        CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
        ctrl_drag(editor, window);
        repeated_clicks(editor, window);
        stationary_release(editor, window);
        keyboard_indent(editor, window);
        caret_blink(editor, window);
        tab_return_drag(app);
    }
    tkui_app_destroy(app);
    return failures ? 1 : 0;
}
