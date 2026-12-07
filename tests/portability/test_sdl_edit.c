/** @file test_sdl_edit.c @brief Checks command input and IME without confirming the unfinished composition. */
#include "../../src/platform/tkui_sdl_edit.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief The counter of violations of the contract of input. */
static int failures;

/**
 * @brief Record the broken contract.
 * @param condition Nonzero on success.
 * @param expression Borrowing description of the expression; not NULL.
 * @param line Call string.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once, with the diagnostics preserved. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/** @brief An isolated clipboard does not change the contents of the user's system clipboard. */
typedef struct test_clipboard
{
    char text[256];
    int reads, writes, fail_read, fail_write;
} test_clipboard;

/**
 * @brief Returns a single snapshot of the test clipboard.
 * @param context Borrowed test_clipboard; not NULL.
 * @param text Required possessive output for clipboard_release; NULL on error.
 * @return OK, MEMORY or forced IO.
 */
static tkui_status clipboard_read(void *context, char **text)
{
    test_clipboard *clipboard = (test_clipboard *)context;
    size_t length = strlen(clipboard->text);
    ++clipboard->reads;
    *text = NULL;
    if (clipboard->fail_read)
    {
        return TKUI_ERROR_IO;
    }
    *text = (char *)tkui_alloc(length + 1);
    if (!*text)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(*text, clipboard->text, length + 1);
    return TKUI_OK;
}

/**
 * @brief Copy selected text to an isolated clipboard.
 * @param context Borrowed test_clipboard; not NULL.
 * @param text Borrowed UTF-8 with zero up to 255 bytes; not NULL.
 * @return OK or IO; reject saves the contents.
 */
static tkui_status clipboard_write(void *context, const char *text)
{
    test_clipboard *clipboard = (test_clipboard *)context;
    ++clipboard->writes;
    if (clipboard->fail_write)
    {
        return TKUI_ERROR_IO;
    }
    if (strlen(text) >= sizeof(clipboard->text))
    {
        return TKUI_ERROR_FORMAT;
    }
    strcpy(clipboard->text, text);
    return TKUI_OK;
}

/**
 * @brief Releases a snapshot of the test clipboard.
 * @param context Borrowing unused context.
 * @param text The tkui_alloc snapshot to be passed; not NULL.
 * @return It returns nothing; it frees memory.
 */
static void clipboard_release(void *context, char *text)
{
    (void)context;
    tkui_free(text);
}

/**
 * @brief Tests copy/cut/paste, first/empty line and read-only through a test clipboard.
 * @param editor Borrowed handler; not NULL.
 * @param model His borrowed model with a maximum of 32 scalars; not NULL.
 * @return Returns nothing; returns the handler to the default SDL provider.
 */
static void test_clipboard_commands(tkui_sdl_edit *editor, tkui_edit_model *model)
{
    test_clipboard clipboard = { { 0 }, 0, 0, 0, 0 };
    tkui_sdl_edit_clipboard provider = {
        &clipboard, clipboard_read, clipboard_write, clipboard_release
    };
    tkui_sdl_event event = { 0 };
    unsigned actions;
    size_t baseline;
    CHECK(tkui_sdl_edit_set_clipboard(editor, &provider) == TKUI_OK);
    CHECK(tkui_edit_model_set(model,
                              "a\xd0\x96"
                              "b") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 1, 3) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    event.key = 'c';
    tkui_edit_model_read_only(model, 1);
    CHECK(tkui_edit_model_is_read_only(model));
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(clipboard.text, "\xd0\x96") == 0 && clipboard.writes == 1);
    event.key = 'x';
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_VALIDATION);
    CHECK(clipboard.writes == 1);
    event.key = 'v';
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_VALIDATION);
    CHECK(clipboard.reads == 0);
    tkui_edit_model_read_only(model, 0);
    event.key = 'x';
    clipboard.fail_write = 1;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_IO);
    CHECK(actions == TKUI_SDL_EDIT_HANDLED);
    CHECK(strcmp(tkui_edit_model_text(model),
                 "a\xd0\x96"
                 "b") == 0);
    clipboard.fail_write = 0;
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_MEMORY);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(strcmp(tkui_edit_model_text(model),
                 "a\xd0\x96"
                 "b") == 0);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "ab") == 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    event.key = 'v';
    clipboard.fail_read = 1;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_IO);
    clipboard.fail_read = 0;
    strcpy(clipboard.text, "e\xcc\x81");
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_MEMORY);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(strcmp(tkui_edit_model_text(model),
                 "a\xd0\x96"
                 "b") == 0);
    tkui_test_reset_allocations();
    strcpy(clipboard.text, "a\nb");
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model), "aab"));
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    strcpy(clipboard.text, "");
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(!strcmp(tkui_edit_model_text(model),
                  "a\xd0\x96"
                  "b"));
    strcpy(clipboard.text, "e\xcc\x81");
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model),
                 "ae\xcc\x81"
                 "b") == 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    event.key = TKUI_SDL_KEY_INSERT;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model),
                 "ae\xcc\x81"
                 "b") == 0);
    CHECK(tkui_sdl_edit_set_clipboard(editor, NULL) == TKUI_OK);
}

/**
 * @brief Checks the Copy/Cut password prohibition before allocations and referring to the clipboard.
 * @param editor Borrowed handler; not NULL.
 * @param model Borrowed model; not NULL, changes on Paste/Undo.
 * @return Returns nothing; disables password and restores the SDL provider.
 */
static void test_password_commands(tkui_sdl_edit *editor, tkui_edit_model *model)
{
    test_clipboard clipboard = { { 'O', 'K', 0 }, 0, 0, 0, 0 };
    tkui_sdl_edit_clipboard provider = {
        &clipboard, clipboard_read, clipboard_write, clipboard_release
    };
    tkui_sdl_event event = { 0 };
    const uint32_t keys[] = { 'c', 'x', TKUI_SDL_KEY_INSERT, TKUI_SDL_KEY_DELETE };
    const unsigned modifiers[] = {
        TKUI_SDL_MOD_CONTROL, TKUI_SDL_MOD_CONTROL, TKUI_SDL_MOD_CONTROL, TKUI_SDL_MOD_SHIFT
    };
    size_t index, anchor, caret;
    unsigned actions;
    CHECK(tkui_sdl_edit_set_clipboard(editor, &provider) == TKUI_OK);
    CHECK(tkui_edit_model_set(model, "secret") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 0, 6) == TKUI_OK);
    tkui_edit_model_password(model, 1);
    CHECK(tkui_edit_model_is_password(model) && tkui_edit_model_is_password(NULL));
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    for (index = 0; index < sizeof(keys) / sizeof(keys[0]); ++index)
    {
        event.key = keys[index];
        event.modifiers = modifiers[index];
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_VALIDATION);
        tkui_test_reset_allocations();
        CHECK(clipboard.reads == 0 && clipboard.writes == 0 && strcmp(clipboard.text, "OK") == 0);
        CHECK(tkui_edit_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
              caret == 6);
        CHECK(strcmp(tkui_edit_model_text(model), "secret") == 0);
    }
    event.key = 'v';
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(clipboard.reads == 1 && clipboard.writes == 0);
    CHECK(strcmp(tkui_edit_model_text(model), "OK") == 0);
    tkui_edit_model_password(model, 0);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "secret") == 0);
    CHECK(tkui_sdl_edit_set_clipboard(editor, NULL) == TKUI_OK);
}

/**
 * @brief Checks commands, IME, snapshot lifetime and memory failure atomicity.
 * @return 0 for success, 1 for contract breach or leak.
 */
int main(void)
{
    tkui_edit_model *model = NULL;
    tkui_sdl_edit *editor = NULL;
    tkui_sdl_event event = { 0 };
    size_t baseline = tkui_test_live_allocations();
    unsigned actions;
    int start, length;
    char preedit[] = "e\xcc\x81";
    CHECK(tkui_edit_model_create(32, &model) == TKUI_OK);
    if (!model)
    {
        return 1;
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_create(model, &editor) == TKUI_ERROR_MEMORY);
    CHECK(editor == NULL);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_edit_create(model, &editor) == TKUI_OK);
    if (!editor)
    {
        tkui_edit_model_destroy(model);
        return 1;
    }
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = 'a';
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK && actions == 0);
    CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = "abc";
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK((actions & TKUI_SDL_EDIT_TEXT) != 0);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text = preedit;
    event.text_start = 1;
    event.text_length = 1;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    preedit[0] = 'q';
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "e\xcc\x81") == 0);
    CHECK(start == 1 && length == 1);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ENTER;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(actions == TKUI_SDL_EDIT_HANDLED);
    event.key = TKUI_SDL_KEY_BACKSPACE;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = "\xd0\x96";
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_MEMORY);
    CHECK(actions == TKUI_SDL_EDIT_HANDLED);
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "e\xcc\x81") == 0);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "abc\xd0\x96") == 0);
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "") == 0);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = 'z';
    event.modifiers = TKUI_SDL_MOD_CONTROL;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "abc") == 0);
    event.key = 'y';
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "abc\xd0\x96") == 0);
    event.key = 'a';
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    event.modifiers = 0;
    event.key = TKUI_SDL_KEY_BACKSPACE;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(strcmp(tkui_edit_model_text(model), "") == 0);
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text = "\xf0\x9f\x98\x80";
    event.text_start = 0;
    event.text_length = 1;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    event.text_start = 2;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_ARGUMENT);
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "\xf0\x9f\x98\x80") == 0);
    event.text_start = 0;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    event.text_start = -1;
    event.text_length = 0;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ESCAPE;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(actions == (TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_PREEDIT));
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text_start = 0;
    event.text_length = 1;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_FOCUS_LOST;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(actions == TKUI_SDL_EDIT_PREEDIT);
    CHECK(strcmp(tkui_sdl_edit_preedit(editor, &start, &length), "") == 0);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ENTER;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(actions == (TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_SUBMIT));
    event.repeat = 1;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(actions == TKUI_SDL_EDIT_HANDLED);
    event.key = TKUI_SDL_KEY_ESCAPE;
    CHECK(tkui_sdl_edit_handle(editor, &event, &actions) == TKUI_OK);
    CHECK(actions == (TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_CANCEL));
    test_password_commands(editor, model);
    test_clipboard_commands(editor, model);
    tkui_sdl_edit_destroy(editor);
    CHECK(strcmp(tkui_edit_model_text(model),
                 "ae\xcc\x81"
                 "b") == 0);
    tkui_edit_model_destroy(model);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
