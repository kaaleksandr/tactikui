/** @file test_sdl_edit_session.c @brief Checks SDL IME ownership when switching editors and windows. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_edit_session.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief Number of contract violations. */
static int failures;

/**
 * @brief Logs a violation with an expression and a string.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line Source line number of the check.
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

/** @brief Calculates the tested expression exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Tests input transmission between editor and search without model/cart.
 * @param window Borrowed window, not NULL.
 * @param native Its borrowed SDL handle is not NULL.
 * @param editor Editor session of the same window, not NULL; inactive after verification.
 * @return Returns nothing; both search sessions are released.
 */
static void search_sessions(tkui_sdl_window *window,
                            SDL_Window *native,
                            tkui_sdl_edit_session *editor)
{
    tkui_sdl_edit_session *first = NULL, *second = NULL;
    tkui_sdl_event event = { 0 };
    tkui_sdl_rect area = { 10, 12, 80, 24 };
    unsigned actions = 100;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_session_create_search(window, &first) == TKUI_ERROR_MEMORY && !first);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_edit_session_create_search(window, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_edit_session_create_search(window, &first) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_create_search(window, &second) == TKUI_OK);
    if (first && second)
    {
        CHECK(tkui_sdl_edit_session_area(first, &area, 10) == TKUI_OK);
        CHECK(tkui_sdl_edit_session_focus(editor, 1) == TKUI_OK);
        CHECK(tkui_sdl_edit_session_focus(first, 1) == TKUI_OK);
        CHECK(!tkui_sdl_edit_session_active(editor) && tkui_sdl_edit_session_active(first));
        CHECK(SDL_TextInputActive(native));
        CHECK(tkui_sdl_edit_session_focus(second, 0) == TKUI_OK && SDL_TextInputActive(native));
        event.window = window;
        event.type = TKUI_SDL_EVENT_TEXT;
        event.text = "search";
        CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK && !actions);
        CHECK(tkui_sdl_edit_session_focus(second, 1) == TKUI_OK);
        CHECK(!tkui_sdl_edit_session_active(first) && tkui_sdl_edit_session_active(second));
        CHECK(tkui_sdl_edit_session_destroy(first) == TKUI_OK);
        first = NULL;
        CHECK(SDL_TextInputActive(native));
        event.type = TKUI_SDL_EVENT_FOCUS_LOST;
        CHECK(tkui_sdl_edit_session_handle(second, &event, &actions) == TKUI_OK && !actions);
        CHECK(!tkui_sdl_edit_session_active(second) && !SDL_TextInputActive(native));
        CHECK(tkui_sdl_edit_session_focus(editor, 1) == TKUI_OK);
        CHECK(tkui_sdl_edit_session_focus(second, 1) == TKUI_OK);
        CHECK(!tkui_sdl_edit_session_active(editor));
    }
    CHECK(tkui_sdl_edit_session_destroy(first) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_destroy(second) == TKUI_OK);
    CHECK(!SDL_TextInputActive(native));
}

/**
 * @brief Retrieves the single SDL window before creating the second test window.
 * @return Borrowed window or NULL if incorrect number; list is released.
 */
static SDL_Window *only_window(void)
{
    int count;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Window *result = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    return result;
}

/**
 * @brief Tests the failure of session operations from a foreign stream without changing its state.
 * @param context The borrowed active session that lives until the thread is completed; not NULL.
 * @return 0 if expected THREAD/zero actions, otherwise 1; session is preserved.
 */
static int SDLCALL wrong_thread(void *context)
{
    tkui_sdl_edit_session *session = (tkui_sdl_edit_session *)context;
    tkui_sdl_event event = { 0 };
    tkui_sdl_rect area = { 0, 0, 10, 10 };
    unsigned actions = 100;
    return tkui_sdl_edit_session_focus(session, 0) == TKUI_ERROR_THREAD &&
                   tkui_sdl_edit_session_area(session, &area, 0) == TKUI_ERROR_THREAD &&
                   tkui_sdl_edit_session_handle(session, &event, &actions) == TKUI_ERROR_THREAD &&
                   actions == 0 && tkui_sdl_edit_session_destroy(session) == TKUI_ERROR_THREAD
               ? 0
               : 1;
}

/**
 * @brief Checks preedit without commit, transfer of ownership, Escape, and exit on window events.
 * @param window Borrowing main window; not NULL.
 * @param other Borrowed foreign window; not NULL.
 * @param native Borrowed SDL main window; not NULL.
 * @param first The first borrowed session of the main window; not NULL.
 * @param second The second borrowed session of the main window; not NULL.
 * @param editor First session handler; not NULL.
 * @param model The first session model; not NULL.
 * @return Returns nothing; both sessions remain inactive.
 */
static void test_session(tkui_sdl_window *window,
                         tkui_sdl_window *other,
                         SDL_Window *native,
                         tkui_sdl_edit_session *first,
                         tkui_sdl_edit_session *second,
                         tkui_sdl_edit *editor,
                         tkui_edit_model *model)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_rect area = { 8, 10, 90, 25 }, other_area = { 70, 50, 20, 20 };
    SDL_Rect before, after;
    SDL_Thread *thread;
    int cursor_before, cursor_after, start, length, thread_result, index;
    const tkui_sdl_event_type losses[] = { TKUI_SDL_EVENT_FOCUS_LOST,
                                           TKUI_SDL_EVENT_HIDDEN,
                                           TKUI_SDL_EVENT_CLOSE };
    unsigned actions;
    CHECK(tkui_sdl_edit_session_area(first, &area, 26) == TKUI_OK);
    CHECK(!SDL_TextInputActive(native));
    CHECK(tkui_sdl_edit_session_focus(first, 1) == TKUI_OK);
    CHECK(SDL_TextInputActive(native) && tkui_sdl_edit_session_active(first));
    CHECK(SDL_GetTextInputArea(native, &before, &cursor_before));
    CHECK(tkui_sdl_edit_session_area(second, &other_area, 75) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_focus(first, 1) == TKUI_OK);
    CHECK(SDL_GetTextInputArea(native, &after, &cursor_after));
    CHECK(before.x == after.x && before.y == after.y && before.w == after.w &&
          before.h == after.h && cursor_before == cursor_after);
    event.window = other;
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = "ignored";
    CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK && !actions);
    event.window = window;
    CHECK(tkui_sdl_edit_session_handle(second, &event, &actions) == TKUI_OK && !actions);
    CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text = "\xd0\x96";
    event.text_start = 0;
    event.text_length = 1;
    CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), event.text) == 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_ERROR_MEMORY && !actions);
    tkui_test_reset_allocations();
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), event.text) == 0);
    thread = SDL_CreateThread(wrong_thread, "edit-session-thread", first);
    CHECK(thread != NULL);
    if (thread)
    {
        SDL_WaitThread(thread, &thread_result);
        CHECK(thread_result == 0);
    }
    CHECK(tkui_sdl_edit_session_active(first) && SDL_TextInputActive(native));
    CHECK(tkui_sdl_edit_session_focus(second, 1) == TKUI_OK);
    CHECK(!tkui_sdl_edit_session_active(first) && tkui_sdl_edit_session_active(second));
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "") == 0);
    CHECK(tkui_sdl_edit_session_focus(first, 0) == TKUI_OK && SDL_TextInputActive(native));
    CHECK(SDL_GetTextInputArea(native, &after, &cursor_after));
    CHECK(after.x != before.x && after.y != before.y);
    CHECK(tkui_sdl_edit_session_focus(first, 1) == TKUI_OK);
    CHECK(!tkui_sdl_edit_session_active(second));
    CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ESCAPE;
    CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK);
    CHECK(actions == (TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_PREEDIT));
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "") == 0);
    CHECK(SDL_TextInputActive(native));
    /* The confirmation is sent as a separate TEXT and remains available for Undo. */
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = "abc";
    CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    for (index = 0; index < (int)(sizeof(losses) / sizeof(losses[0])); ++index)
    {
        CHECK(tkui_sdl_edit_session_focus(first, 1) == TKUI_OK);
        event.type = TKUI_SDL_EVENT_COMPOSITION;
        CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK);
        event.type = losses[index];
        CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK);
        CHECK(actions == TKUI_SDL_EDIT_PREEDIT);
        CHECK(!tkui_sdl_edit_session_active(first) && !SDL_TextInputActive(native));
        CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "") == 0);
        event.type = TKUI_SDL_EVENT_TEXT;
        CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK && !actions);
        event.type = TKUI_SDL_EVENT_FOCUS_GAINED;
        CHECK(tkui_sdl_edit_session_handle(first, &event, &actions) == TKUI_OK && !actions);
        CHECK(!tkui_sdl_edit_session_active(first));
        CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
    }
}

/**
 * @brief Runs real SDL text input checks and releases sessions to editors/windows.
 * @return 0 if all tests are successful, otherwise 1.
 */
int main(void)
{
    tkui_sdl_window *window = NULL, *other = NULL;
    tkui_edit_model *model = NULL, *second_model = NULL;
    tkui_sdl_edit *editor = NULL, *second_editor = NULL;
    tkui_sdl_edit_session *first = NULL, *second = NULL, *invalid = NULL;
    SDL_Window *native;
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("IME sessions", 160, 96, 0, &window) == TKUI_SDL_OK);
    native = only_window();
    CHECK(tkui_sdl_window_create("Other IME window", 160, 96, 0, &other) == TKUI_SDL_OK);
    CHECK(tkui_edit_model_create(128, &model) == TKUI_OK);
    CHECK(tkui_edit_model_create(128, &second_model) == TKUI_OK);
    if (model && second_model)
    {
        CHECK(tkui_sdl_edit_create(model, &editor) == TKUI_OK);
        CHECK(tkui_sdl_edit_create(second_model, &second_editor) == TKUI_OK);
    }
    if (window && other && native && editor && second_editor)
    {
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_edit_session_create(window, editor, &first) == TKUI_ERROR_MEMORY && !first);
        tkui_test_reset_allocations();
        CHECK(tkui_sdl_edit_session_create(window, editor, &first) == TKUI_OK);
        CHECK(tkui_sdl_edit_session_create(window, editor, &invalid) == TKUI_ERROR_ARGUMENT &&
              !invalid);
        CHECK(tkui_sdl_edit_session_create(window, second_editor, &second) == TKUI_OK);
        if (first && second)
        {
            test_session(window, other, native, first, second, editor, model);
            search_sessions(window, native, first);
            CHECK(tkui_sdl_edit_session_focus(second, 1) == TKUI_OK);
            CHECK(tkui_sdl_edit_session_destroy(first) == TKUI_OK);
            first = NULL;
            CHECK(SDL_TextInputActive(native));
            CHECK(tkui_sdl_edit_session_destroy(second) == TKUI_OK);
            second = NULL;
            CHECK(!SDL_TextInputActive(native));
        }
    }
    CHECK(tkui_sdl_edit_session_destroy(first) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_destroy(second) == TKUI_OK);
    tkui_sdl_edit_destroy(editor);
    tkui_sdl_edit_destroy(second_editor);
    tkui_edit_model_destroy(model);
    tkui_edit_model_destroy(second_model);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_window_destroy(other) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    return failures ? 1 : 0;
}
