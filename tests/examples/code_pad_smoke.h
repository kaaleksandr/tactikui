/** @file code_pad_smoke.h @brief Checks the file editor, tab history and the actual frame. */
#ifndef TACTIK_CODE_PAD_SMOKE_H
#define TACTIK_CODE_PAD_SMOKE_H
#include "sdl_smoke_surface.h"

/** @brief The validation state of the presented frame; lives until app_run returns. */
typedef struct pad_smoke_frame
{
    pad_view *view;
    SDL_WindowID native;
    int checked, success;
} pad_smoke_frame;

/**
 * @brief Logs the validation error, while keeping the files and application released.
 * @param condition The Boolean condition to be tested.
 * @param line The line number of the diagnostic source.
 * @return 1 on success, 0 with a message in stderr on failure.
 */
static int pad_smoke_check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "code_pad:%d: check failed\n", line);
    }
    return condition;
}

/** @brief Checks the condition and proceeds to the single release of the temporary file. */
#define PAD_CHECK(condition)                                                                       \
    do                                                                                             \
    {                                                                                              \
        if (!pad_smoke_check((condition) != 0, __LINE__))                                          \
        {                                                                                          \
            goto cleanup;                                                                          \
        }                                                                                          \
    }                                                                                              \
    while (0)

/**
 * @brief Delivers a synthetic key sequence after settling native focus changes.
 * @param view Borrowed shown application, not NULL.
 * @param target Borrowed widget for focus or NULL for active editor.
 * @param key SDL key code.
 * @param modifiers SDL modifier mask.
 * @param chord A non-zero value sends Ctrl+K before the key.
 * @param text Borrowed UTF-8 from the following TEXT_INPUT or NULL.
 * @return 1 if processing without error, otherwise 0.
 */
static int pad_smoke_input(pad_view *view,
                           tkui_widget *target,
                           SDL_Keycode key,
                           SDL_Keymod modifiers,
                           int chord,
                           const char *text)
{
    SDL_Event event = { 0 };
    SDL_Window **windows;
    int count;
    windows = SDL_GetWindows(&count);
    event.key.windowID = windows && count == 1 ? SDL_GetWindowID(windows[0]) : 0;
    SDL_free(windows);
    if (!event.key.windowID)
    {
        return 0;
    }
    SDL_PumpEvents();
    /* A pending native blur would clear the new logical focus before the synthetic key arrives. */
    SDL_FlushEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    target = target ? target : pad_current(view)->editor;
    tkui_focus(target);
    if (!tkui_has_focus(target))
    {
        return 0;
    }
    {
        SDL_Event focus = { 0 };
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        focus.window.windowID = event.key.windowID;
        if (!SDL_PushEvent(&focus))
        {
            return 0;
        }
    }
    event.type = SDL_EVENT_KEY_DOWN;
    if (chord)
    {
        event.key.key = SDLK_K;
        event.key.mod = SDL_KMOD_CTRL;
        if (!SDL_PushEvent(&event))
        {
            return 0;
        }
    }
    event.key.key = key;
    event.key.mod = modifiers;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    if (text)
    {
        SDL_Event input = { 0 };
        input.type = SDL_EVENT_TEXT_INPUT;
        input.text.windowID = event.key.windowID;
        input.text.text = text;
        if (!SDL_PushEvent(&input))
        {
            return 0;
        }
    }
    event.type = SDL_EVENT_QUIT;
    return SDL_PushEvent(&event) && tkui_app_run(view->app) == 0;
}

/**
 * @brief Deliver one key and complete the loop without removing the application.
 * @param view Borrowed shown application, not NULL.
 * @param target Borrowed field for focus or NULL for active editor.
 * @param key SDL key code.
 * @param modifiers SDL modifier mask.
 * @return 1 if processing without error, otherwise 0.
 */
static int pad_smoke_key(pad_view *view, tkui_widget *target, SDL_Keycode key, SDL_Keymod modifiers)
{
    return pad_smoke_input(view, target, key, modifiers, 0, NULL);
}

/**
 * @brief Tests quick selection, palette and mode switching via SDL queue.
 * @param view Borrowed visible application with two tabs, not NULL.
 * @param first Borrowing first tab with Cyrillic in the filename, not NULL.
 * @param second Borrowed active second tab, not NULL.
 * @return 1 if the second tab is successfully restored, otherwise 0.
 */
static int pad_smoke_picker(pad_view *view, pad_document *first, pad_document *second)
{
    const tkui_code_document *model = tkui_code_editor_document(second->editor);
    int success = 0;
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_P, SDL_KMOD_CTRL));
    PAD_CHECK(tkui_get_visible(view->picker) && tkui_has_focus(view->picker_query));
    PAD_CHECK(tkui_list_box_count(view->picker_list) == 2);
    PAD_CHECK(pad_smoke_key(view, view->picker_query, SDLK_DOWN, SDL_KMOD_NONE));
    PAD_CHECK(tkui_list_box_get_current_index(view->picker_list) == 1);
    PAD_CHECK(pad_smoke_input(view, view->picker_query, SDLK_UNKNOWN, SDL_KMOD_NONE, 0, "ЁЖ"));
    PAD_CHECK(tkui_list_box_count(view->picker_list) == 1);
    PAD_CHECK(pad_smoke_key(view, view->picker_query, SDLK_RETURN, SDL_KMOD_NONE));
    PAD_CHECK(!tkui_get_visible(view->picker) && pad_current(view) == first);
    PAD_CHECK(tkui_has_focus(first->editor));

    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_P, SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    PAD_CHECK(view->picker_palette && tkui_has_focus(view->picker_query));
    PAD_CHECK(
        pad_smoke_input(view, view->picker_query, SDLK_UNKNOWN, SDL_KMOD_NONE, 0, "LAST TAB"));
    PAD_CHECK(pad_smoke_key(view, view->picker_query, SDLK_RETURN, SDL_KMOD_NONE));
    PAD_CHECK(!tkui_get_visible(view->picker) && pad_current(view) == second);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F1, SDL_KMOD_NONE));
    PAD_CHECK(tkui_get_visible(view->picker));
    PAD_CHECK(pad_smoke_key(view, view->picker_query, SDLK_ESCAPE, SDL_KMOD_NONE));
    PAD_CHECK(!tkui_get_visible(view->picker) && tkui_has_focus(second->editor));

    PAD_CHECK(pad_smoke_input(view, NULL, SDLK_Z, SDL_KMOD_NONE, 1, NULL));
    PAD_CHECK(view->zen_mode && !tkui_get_visible(view->menu) && !tkui_get_visible(view->status));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F, SDL_KMOD_CTRL));
    PAD_CHECK(tkui_get_visible(view->find_bar) && view->zen_mode);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_ESCAPE, SDL_KMOD_NONE));
    PAD_CHECK(!tkui_get_visible(view->find_bar) && view->zen_mode);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_ESCAPE, SDL_KMOD_NONE));
    PAD_CHECK(!view->zen_mode && tkui_get_visible(view->menu) && tkui_get_visible(view->status));

    /* Full-screen mode is tested through Win32, where there is a system window. */
    if (strcmp(SDL_GetCurrentVideoDriver(), "windows") == 0)
    {
        SDL_Window *window = (SDL_Window *)tkui_native_handle((tkui_widget *)view->window);
        PAD_CHECK(window && !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F11, SDL_KMOD_NONE));
        PAD_CHECK(SDL_SyncWindow(window) && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F11, SDL_KMOD_NONE));
        PAD_CHECK(SDL_SyncWindow(window) && !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
    }

    pad_execute(view, PAD_SELECT_MATCHES);
    PAD_CHECK(tkui_code_document_selection_count(model) == 2);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_ESCAPE, SDL_KMOD_NONE));
    PAD_CHECK(tkui_code_document_selection_count(model) == 1);
    PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_DOC_HOME, 0) == TKUI_OK);
    success = 1;
cleanup:
    return success;
}

/**
 * @brief Tests search, select and replace in the saved area of the file editor.
 * @param view Borrowed displayed application, not NULL; changes the text of the active tab.
 * @return 1 if merge, replace, undo and obsolete area protection work, otherwise 0.
 */
static int pad_smoke_find_scope(pad_view *view)
{
    const char original[] = "cat\r\ncat cat\r\ncat";
    tkui_widget *editor = pad_current(view)->editor;
    const tkui_code_document *model = tkui_code_editor_document(editor);
    char *text = NULL;
    int ok = 0;
    PAD_CHECK(tkui_set_text_utf8(editor, original) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_find(editor, "cat cat", 0) == 1);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_L, SDL_KMOD_ALT));
    PAD_CHECK(tkui_get_visible(view->find_bar) && tkui_get_checked(view->find_in_selection));
    PAD_CHECK(!tkui_get_visible(view->replace_row));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_H, SDL_KMOD_CTRL));
    PAD_CHECK(tkui_get_visible(view->replace_row) && tkui_get_checked(view->find_in_selection));
    PAD_CHECK(tkui_set_text_utf8(view->query, "cat") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "doggy") == TKUI_OK);
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_NONE));
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == 5);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F3, SDL_KMOD_SHIFT));
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == 9);
    pad_search(view, PAD_REPLACE_ALL);
    PAD_CHECK(tkui_code_document_length(model) == strlen(original));
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    pad_search(view, PAD_FIND_SELECT_ALL);
    PAD_CHECK(tkui_code_document_selection_count(model) == 2);
    PAD_CHECK(tkui_code_document_selection(model, 1).anchor == 9);
    PAD_CHECK(pad_smoke_key(view, view->replacement, SDLK_RETURN, SDL_KMOD_NONE));
    text = pad_text(editor);
    PAD_CHECK(text && !strcmp(text, "cat\r\ndoggy cat\r\ncat"));
    tkui_free(text);
    text = NULL;
    pad_search(view, PAD_REPLACE_ALL);
    text = pad_text(editor);
    PAD_CHECK(text && !strcmp(text, "cat\r\ndoggy doggy\r\ncat"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    pad_search(view, PAD_REPLACE_ALL);
    text = pad_text(editor);
    PAD_CHECK(text && !strcmp(text, "cat\r\ndoggy cat\r\ncat"));
    pad_execute(view, PAD_HIDE_FIND);
    PAD_CHECK(!tkui_get_checked(view->find_in_selection));
    ok = 1;
cleanup:
    tkui_free(text);
    return ok;
}

/**
 * @brief Checks the selection, zoom, search parameters, and query history keys.
 * @param view The borrowed shown application with the saved sample is not NULL.
 * @return 1 on success, 0 on first violation; releases a copy of the field text.
 */
static int pad_smoke_editor_commands(pad_view *view)
{
    tkui_widget *editor = pad_current(view)->editor;
    const tkui_code_document *model = tkui_code_editor_document(editor);
    const SDL_Keymod smart = SDL_KMOD_SHIFT | SDL_KMOD_ALT;
    const int size = tkui_app_effective_theme(view->app, NULL).font_size;
    size_t byte = strlen("// Ё");
    const int ignore_case = tkui_get_checked(view->ignore_case);
    const int regex = tkui_get_checked(view->regex);
    char *text = NULL;
    int ok = 0;
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_apply(editor, pad_select_position, &byte) == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_RIGHT, smart));
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == 3);
    PAD_CHECK(tkui_code_document_selection(model, 0).caret == strlen("// Ёж"));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_LEFT, smart));
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == byte);
    PAD_CHECK(tkui_code_document_selection(model, 0).caret == byte);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_EQUALS, SDL_KMOD_CTRL));
    PAD_CHECK(tkui_get_style(editor).override_mask & TKUI_STYLE_FONT_SIZE);
    PAD_CHECK(tkui_get_style(editor).font_size == size + 1);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_0, SDL_KMOD_CTRL));
    PAD_CHECK(!(tkui_get_style(editor).override_mask & TKUI_STYLE_FONT_SIZE));
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);

    pad_execute(view, PAD_HIDE_FIND);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_C, SDL_KMOD_ALT));
    PAD_CHECK(tkui_get_visible(view->find_bar));
    PAD_CHECK(tkui_get_checked(view->ignore_case) != ignore_case);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_C, SDL_KMOD_ALT));
    PAD_CHECK(tkui_get_checked(view->ignore_case) == ignore_case);
    PAD_CHECK(tkui_set_text_utf8(view->query, "Ёж") == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_NONE));
    PAD_CHECK(tkui_set_text_utf8(view->query, "return") == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_NONE));
    PAD_CHECK(tkui_set_text_utf8(view->query, "черновик") == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_UP, SDL_KMOD_NONE));
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_UP, SDL_KMOD_NONE));
    text = pad_text(view->query);
    PAD_CHECK(text && !strcmp(text, "Ёж"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_DOWN, SDL_KMOD_NONE));
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_DOWN, SDL_KMOD_NONE));
    text = pad_text(view->query);
    PAD_CHECK(text && !strcmp(text, "черновик"));
    tkui_free(text);
    text = NULL;

    pad_execute(view, PAD_HIDE_FIND);
    tkui_set_checked(view->regex, 0);
    PAD_CHECK(tkui_code_editor_find(editor, "main(void)", 0) == 1);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_R, SDL_KMOD_ALT));
    PAD_CHECK(tkui_get_checked(view->regex));
    text = pad_text(view->query);
    PAD_CHECK(text && !strcmp(text, "main\\(void\\)"));
    tkui_set_checked(view->regex, regex);
    ok = 1;
cleanup:
    tkui_free(text);
    return ok;
}

/**
 * @brief Checks the input settings, moves to edit and selects to the parenthesis.
 * @param view Borrowed visible application with active tab, not NULL.
 * @return 1 on success, otherwise 0; closes the temporary tab on success.
 */
static int pad_smoke_navigation_and_indentation(pad_view *view)
{
    const char sample[] = "{\r\n\tёж\r\n}\r\n";
    pad_document *original = pad_current(view);
    pad_document *temporary = pad_add(view, sample, NULL, PAD_UTF8);
    tkui_widget *editor;
    const tkui_code_document *model;
    tkui_code_text_edit edit = { 4, 4, "д" };
    size_t byte = 0;
    char prefix[3];
    int success = 0;
    int whitespace = tkui_get_checked(view->whitespace);
    PAD_CHECK(temporary);
    editor = temporary->editor;
    model = tkui_code_editor_document(editor);

    /* The size and type of indentation change the Tab input without marking the tab as changed. */
    pad_execute(view, PAD_INDENT_WIDTH_1 + 1);
    pad_execute(view, PAD_INDENT_WITH_TABS);
    PAD_CHECK(tkui_code_document_tab_width(model) == 2);
    PAD_CHECK(!tkui_code_document_indents_with_spaces(model));
    PAD_CHECK(tkui_code_document_tab_width(tkui_code_editor_document(original->editor)) == 4);
    PAD_CHECK(!pad_is_dirty(temporary));
    pad_execute(view, PAD_TOGGLE_TAB_FOCUS);
    PAD_CHECK(tkui_code_editor_get_tab_focus(editor));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_TAB, SDL_KMOD_NONE));
    PAD_CHECK(!tkui_has_focus(editor) && !pad_is_dirty(temporary));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_M, SDL_KMOD_CTRL));
    PAD_CHECK(!tkui_code_editor_get_tab_focus(editor));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_TAB, SDL_KMOD_NONE));
    PAD_CHECK(tkui_code_document_read(model, 0, prefix, sizeof(prefix)) == sizeof(prefix));
    PAD_CHECK(prefix[0] == '\t');
    PAD_CHECK(tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    pad_execute(view, PAD_INDENT_WITH_SPACES);
    PAD_CHECK(tkui_code_document_indents_with_spaces(model));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_TAB, SDL_KMOD_NONE));
    PAD_CHECK(tkui_code_document_read(model, 0, prefix, sizeof(prefix)) == sizeof(prefix));
    PAD_CHECK(memcmp(prefix, "  {", sizeof(prefix)) == 0);
    PAD_CHECK(tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) == TKUI_OK);

    pad_execute(view, PAD_TOGGLE_WHITESPACE);
    PAD_CHECK(tkui_get_checked(view->whitespace) != whitespace);
    pad_execute(view, PAD_TOGGLE_INDENT_GUIDES);
    PAD_CHECK(view->hide_indent_guides && tkui_get_checked(view->whitespace) != whitespace);
    pad_execute(view, PAD_TOGGLE_INDENT_GUIDES);
    pad_execute(view, PAD_TOGGLE_WHITESPACE);
    PAD_CHECK(!view->hide_indent_guides && tkui_get_checked(view->whitespace) == whitespace);
    PAD_CHECK(!pad_is_dirty(temporary));

    PAD_CHECK(tkui_code_editor_apply_edits(editor, &edit, 1, 0) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_apply(editor, pad_select_position, &byte) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    PAD_CHECK(pad_smoke_input(view, NULL, SDLK_Q, SDL_KMOD_CTRL, 1, NULL));
    PAD_CHECK(tkui_code_document_selection(model, 0).caret == edit.first);
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 0) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_apply(editor, pad_select_position, &byte) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_set_read_only(editor, 1) == TKUI_OK);
    /* Backlight comes from the background analyzer after the frame is presented. */
    for (size_t attempt = 0; attempt < 100; ++attempt)
    {
        pad_execute(view, PAD_SELECT_TO_BRACKET);
        if (tkui_code_document_selection(model, 0).caret != 0)
        {
            break;
        }
        SDL_Delay(1);
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F6, SDL_KMOD_NONE));
    }
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == 0);
    PAD_CHECK(tkui_code_document_selection(model, 0).caret == strlen(sample) - 3);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_L, SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT));
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == 0);
    PAD_CHECK(tkui_code_document_selection(model, 0).caret == strlen(sample) - 3);
    PAD_CHECK(pad_smoke_input(view, NULL, SDLK_TAB, SDL_KMOD_NONE, 1, NULL));
    PAD_CHECK(pad_current(view) == original);
    PAD_CHECK(pad_smoke_input(view, NULL, SDLK_TAB, SDL_KMOD_NONE, 1, NULL));
    PAD_CHECK(pad_current(view) == temporary);
    PAD_CHECK(!pad_is_dirty(temporary));
    {
        uint64_t revision = tkui_code_document_revision(model);
        /* Settings are available in view mode and do not change the content. */
        pad_execute(view, PAD_DETECT_INDENTATION);
        PAD_CHECK(!tkui_code_document_indents_with_spaces(model));
        PAD_CHECK(tkui_code_document_tab_width(model) == 2);
        PAD_CHECK(revision == tkui_code_document_revision(model));
    }
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F4, SDL_KMOD_CTRL));
    PAD_CHECK(pad_current(view) == original);
    temporary = pad_add(view, "a\n   b\n      c\n   d\ne\n", NULL, PAD_UTF8);
    PAD_CHECK(temporary);
    pad_execute(view, PAD_DETECT_INDENTATION);
    model = tkui_code_editor_document(temporary->editor);
    PAD_CHECK(tkui_code_document_indents_with_spaces(model));
    PAD_CHECK(tkui_code_document_tab_width(model) == 3 && !pad_is_dirty(temporary));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F4, SDL_KMOD_CTRL));
    PAD_CHECK(pad_current(view) == original);
    success = 1;
cleanup:
    return success;
}

/**
 * @brief Checks panel keys with a queued native blur, then replacement, clipboard and drafts.
 * @param view Borrowed shown application, not NULL.
 * @return 1 if successful, otherwise 0. The created tab is closed after undo.
 */
static int pad_smoke_panel_keys(pad_view *view)
{
    pad_document *doc = pad_add(view, "cat dog cat", NULL, PAD_UTF8);
    const tkui_code_document *model;
    SDL_Event previous_focus = { 0 };
    char *text = NULL, *clipboard = NULL;
    int success = 0;
    PAD_CHECK(doc);
    model = tkui_code_editor_document(doc->editor);
    pad_execute(view, PAD_REPLACE);
    PAD_CHECK(tkui_set_text_utf8(view->query, "cat") == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_SHIFT));
    PAD_CHECK(tkui_code_document_selection(model, 0).anchor == 8);
    previous_focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    previous_focus.window.windowID = SDL_GetWindowID(tkui_native_handle(view->window));
    PAD_CHECK(SDL_PushEvent(&previous_focus));
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_ALT));
    PAD_CHECK(tkui_code_document_selection_count(model) == 2);
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "owl") == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->replacement, SDLK_RETURN, SDL_KMOD_CTRL | SDL_KMOD_ALT));
    text = pad_text(doc->editor);
    PAD_CHECK(text && !strcmp(text, "owl dog owl"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "черновик") == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, view->replacement, SDLK_UP, SDL_KMOD_NONE));
    text = pad_text(view->replacement);
    PAD_CHECK(text && !strcmp(text, "owl"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(pad_smoke_key(view, view->replacement, SDLK_DOWN, SDL_KMOD_NONE));
    text = pad_text(view->replacement);
    PAD_CHECK(text && !strcmp(text, "черновик"));
    PAD_CHECK(pad_smoke_key(view, view->replacement, SDLK_ESCAPE, SDL_KMOD_NONE));
    PAD_CHECK(!tkui_get_visible(view->find_bar));
    PAD_CHECK(tkui_code_editor_command(doc->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    PAD_CHECK(!pad_is_dirty(doc));
    /* In view mode, copying is available, cutting is blocked. */
    PAD_CHECK(tkui_code_editor_command(doc->editor, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_set_read_only(doc->editor, 1) == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_INSERT, SDL_KMOD_CTRL));
    clipboard = SDL_GetClipboardText();
    PAD_CHECK(clipboard && !strcmp(clipboard, "cat dog cat"));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_DELETE, SDL_KMOD_SHIFT));
    PAD_CHECK(!pad_is_dirty(doc));
    PAD_CHECK(tkui_code_editor_set_read_only(doc->editor, 0) == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_DELETE, SDL_KMOD_SHIFT));
    PAD_CHECK(tkui_code_document_length(model) == 0);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_INSERT, SDL_KMOD_SHIFT));
    PAD_CHECK(!pad_is_dirty(doc));
    PAD_CHECK(pad_close(view, tkui_tab_view_get_current_index(view->tabs)));
    success = 1;
cleanup:
    SDL_free(clipboard);
    tkui_free(text);
    return success;
}

/**
 * @brief Checks tabs, search, edits, rollbacks, undoes and encodings.
 * @param view Built-in UI thread editor, not NULL; check data replaces empty tab.
 * @return 1 on success, 0 on failure; temporary files are deleted in both cases.
 */
static int pad_smoke_documents(pad_view *view)
{
    char path[160];
    const char sample[] = "// Ёж 🌍\r\nint main(void)\r\n{\r\n    return 0;\r\n}\r\n";
    pad_document *first = pad_current(view), *second;
    tkui_code_text_edit edit = { 0, 0, "// changed\r\n" };
    size_t i, size = 0;
    unsigned char *bytes = NULL;
    char *text = NULL, *clipboard = NULL;
    pad_encoding encoding;
    int success = 0, created = 0;
    snprintf(path, sizeof(path), "code-pad-test-%llu-ёж.txt", (unsigned long long)SDL_GetTicksNS());
    PAD_CHECK(!pad_exists(path));
    PAD_CHECK(first && !pad_is_dirty(first));
    PAD_CHECK(tkui_set_text_utf8(first->editor, sample) == TKUI_OK);
    PAD_CHECK(pad_is_dirty(first));
    PAD_CHECK(pad_save_path(view, first, path));
    created = 1;
    PAD_CHECK(!pad_is_dirty(first));
    PAD_CHECK(pad_open_path(view, path) && view->count == 1);
    PAD_CHECK(tkui_code_editor_apply_edits(first->editor, &edit, 1, 0) == TKUI_OK);
    PAD_CHECK(pad_is_dirty(first));
    PAD_CHECK(tkui_code_editor_command(first->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    PAD_CHECK(!pad_is_dirty(first));
    second = pad_add(view, "alpha beta\nalpha beta\n", NULL, PAD_UTF8);
    PAD_CHECK(second && view->count == 2 && pad_current(view) == second);
    PAD_CHECK(pad_smoke_picker(view, first, second));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_PAGEUP, SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    PAD_CHECK(view->documents[0] == second && view->documents[1] == first);
    PAD_CHECK(pad_current(view) == second);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_PAGEDOWN, SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_PAGEUP, SDL_KMOD_CTRL));
    PAD_CHECK(pad_current(view) == first);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_PAGEDOWN, SDL_KMOD_CTRL));
    PAD_CHECK(pad_current(view) == second);
    PAD_CHECK(pad_set_language(first, TKUI_CODE_LANGUAGE_CPP) == TKUI_OK);
    PAD_CHECK(pad_set_language(second, TKUI_CODE_LANGUAGE_PYTHON) == TKUI_OK);
    PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
    pad_execute(view, PAD_SELECT_MATCHES);
    PAD_CHECK(tkui_code_document_selection_count(tkui_code_editor_document(second->editor)) == 2);
    PAD_CHECK(!pad_is_dirty(second));
    pad_execute(view, PAD_CURSOR_UNDO);
    PAD_CHECK(tkui_code_document_selection_count(tkui_code_editor_document(second->editor)) == 1);
    pad_execute(view, PAD_CURSOR_REDO);
    PAD_CHECK(tkui_code_document_selection_count(tkui_code_editor_document(second->editor)) == 2);
    pad_execute(view, PAD_CURSOR_UNDO);
    PAD_CHECK(!pad_is_dirty(second));
    PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
    {
        tkui_code_text_edit tail = { 10, 10, " \t" };
        PAD_CHECK(tkui_code_editor_apply_edits(second->editor, &tail, 1, 0) == TKUI_OK);
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
        pad_execute(view, PAD_TRIM_TRAILING_WHITESPACE);
        PAD_CHECK(pad_is_dirty(second));
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        pad_execute(view, PAD_TRIM_TRAILING_WHITESPACE);
        PAD_CHECK(!pad_is_dirty(second));
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        PAD_CHECK(pad_is_dirty(second));
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        PAD_CHECK(!pad_is_dirty(second));
    }
    PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_DOC_HOME, 0) == TKUI_OK);
    {
        /* Changes from the Format menu are available for writing and can be undone separately. */
        PAD_CHECK(tkui_set_text_utf8(second->editor, "x\r\ny") == TKUI_OK);
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
        pad_execute(view, PAD_INSERT_FINAL_NEWLINE);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "x\r\ny"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        pad_execute(view, PAD_INSERT_FINAL_NEWLINE);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "x\r\ny\r\n"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_set_text_utf8(second->editor, "x\r\ny\r\n\n") == TKUI_OK);
        pad_execute(view, PAD_TRIM_FINAL_NEWLINES);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "x\r\ny\r\n"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "x\r\ny\r\n\n"));
        tkui_free(text);
        text = NULL;
        /* The menu command duplicates the first row and undoes it in one action. */
        pad_execute(view, PAD_DUPLICATE_SELECTION);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "x\r\nx\r\ny\r\n\n"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "x\r\ny\r\n\n"));
        tkui_free(text);
        text = NULL;
        /* The reposition menu respects view mode; the actual edit is completely undone. */
        PAD_CHECK(tkui_set_text_utf8(second->editor, "ab😀") == TKUI_OK);
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_DOC_END, 0) == TKUI_OK);
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
        pad_execute(view, PAD_TRANSPOSE_CHARACTERS);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "ab😀"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        pad_execute(view, PAD_TRANSPOSE_CHARACTERS);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "a😀b"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "ab😀"));
        tkui_free(text);
        text = NULL;
        /* The sorting menu works in both directions and respects the viewing mode. */
        PAD_CHECK(tkui_set_text_utf8(second->editor, "b\r\na\nz") == TKUI_OK);
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
        pad_execute(view, PAD_SORT_LINES_ASCENDING);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "b\r\na\nz"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        pad_execute(view, PAD_SORT_LINES_ASCENDING);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "a\r\nb\nz"));
        tkui_free(text);
        text = NULL;
        pad_execute(view, PAD_REVERSE_LINES);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "z\r\nb\na"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        pad_execute(view, PAD_SORT_LINES_DESCENDING);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "z\r\nb\na"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "b\r\na\nz"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_set_text_utf8(second->editor, "b\r\na\nb") == TKUI_OK);
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
        pad_execute(view, PAD_DELETE_DUPLICATE_LINES);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "b\r\na\nb"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        pad_execute(view, PAD_DELETE_DUPLICATE_LINES);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "b\r\na"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        text = pad_text(second->editor);
        PAD_CHECK(text && !strcmp(text, "b\r\na\nb"));
        tkui_free(text);
        text = NULL;
        /* Both menu commands are view mode-sensitive and are completely deprecated. */
        {
            int tabs;
            for (tabs = 0; tabs <= 1; ++tabs)
            {
                const char *source = tabs ? "    x\r\n  y" : "\tx\r\n  y";
                const char *expected = tabs ? "\tx\r\n  y" : "    x\r\n  y";
                int command = tabs ? PAD_INDENTATION_TO_TABS : PAD_INDENTATION_TO_SPACES;
                PAD_CHECK(tkui_set_text_utf8(second->editor, source) == TKUI_OK);
                PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
                pad_execute(view, command);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, source));
                tkui_free(text);
                text = NULL;
                PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
                pad_execute(view, command);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, expected));
                tkui_free(text);
                text = NULL;
                PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, source));
                tkui_free(text);
                text = NULL;
            }
        }
        /* The delete to the end of the line menu is read-only and saves selections in undo. */
        {
            int right;
            for (right = 0; right < 2; ++right)
            {
                tkui_code_selection selection = { 2, 2 };
                int command = right ? PAD_DELETE_TO_LINE_END : PAD_DELETE_TO_LINE_START;
                PAD_CHECK(tkui_set_text_utf8(second->editor, "abcd\r\nend") == TKUI_OK);
                PAD_CHECK(tkui_code_document_set_selections(
                              (tkui_code_document *)tkui_code_editor_document(second->editor),
                              &selection,
                              1) == TKUI_OK);
                PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
                pad_execute(view, command);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, "abcd\r\nend"));
                tkui_free(text);
                text = NULL;
                PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
                pad_execute(view, command);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, right ? "ab\r\nend" : "cd\r\nend"));
                tkui_free(text);
                text = NULL;
                PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, "abcd\r\nend"));
                tkui_free(text);
                text = NULL;
                PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 0)
                              .caret == 2);
            }
        }
        /* The EOL switch menu takes into account read-only and saves mixed EOLs in undo. */
        {
            int crlf;
            for (crlf = 0; crlf <= 1; ++crlf)
            {
                size_t byte = 3;
                int command = crlf ? PAD_CRLF : PAD_LF;
                PAD_CHECK(tkui_set_text_utf8(second->editor, "x\r\ny\n") == TKUI_OK);
                PAD_CHECK(tkui_code_editor_apply(second->editor, pad_select_position, &byte) ==
                          TKUI_OK);
                PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
                pad_execute(view, command);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, "x\r\ny\n"));
                tkui_free(text);
                PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
                pad_execute(view, command);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, crlf ? "x\r\ny\r\n" : "x\ny\n"));
                tkui_free(text);
                PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 0)
                              .caret == (crlf ? 3u : 2u));
                PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
                text = pad_text(second->editor);
                PAD_CHECK(text && !strcmp(text, "x\r\ny\n"));
                tkui_free(text);
                PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 0)
                              .caret == 3);
                text = NULL;
            }
        }
        {
            size_t fold_count = 0;
            const tkui_code_annotation *fold;
            /* The menu command also controls the compression when the file is opened as read-only. */
            PAD_CHECK(tkui_set_text_utf8(second->editor, "{\nx\n}") == TKUI_OK);
            PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
            pad_execute(view, PAD_FOLD_CURRENT);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 1 && fold[0].collapsed);
            pad_execute(view, PAD_UNFOLD_CURRENT);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 1 && !fold[0].collapsed);
            pad_execute(view, PAD_TOGGLE_CURRENT_FOLD);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 1 && fold[0].collapsed);
            pad_execute(view, PAD_UNFOLD_ALL);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 1 && !fold[0].collapsed);
            pad_execute(view, PAD_FOLD_ALL);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 1 && fold[0].collapsed);

            /* The new file gets the nested boxes by indentation without preparing the annotations. */
            PAD_CHECK(tkui_set_text_utf8(second->editor, "outer:\r\n\tinner:\r\n\t\tx\r\nend") ==
                      TKUI_OK);
            pad_execute(view, PAD_FOLD_RECURSIVELY);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 2 && fold[0].collapsed && fold[1].collapsed);
            pad_execute(view, PAD_UNFOLD_RECURSIVELY);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 2 && !fold[0].collapsed && !fold[1].collapsed);
            PAD_CHECK(tkui_set_text_utf8(second->editor, "left:\n  x\nright:\n  y") == TKUI_OK);
            pad_execute(view, PAD_FOLD_LEVEL_1);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 2 && !fold[0].collapsed && fold[1].collapsed);
            pad_execute(view, PAD_GOTO_NEXT_FOLD);
            PAD_CHECK(
                tkui_code_document_selection(tkui_code_editor_document(second->editor), 0).caret ==
                10);
            pad_execute(view, PAD_FOLD_ALL_EXCEPT);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 2 && fold[0].collapsed && fold[1].collapsed);
            pad_execute(view, PAD_UNFOLD_ALL_EXCEPT);
            fold = tkui_code_editor_annotations(second->editor, &fold_count);
            PAD_CHECK(fold && fold_count == 2 && !fold[0].collapsed && fold[1].collapsed);
            PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        }
        {
            const tkui_code_document *document = tkui_code_editor_document(second->editor);
            int first, length;
            /* Ctrl+G highlights the old address; Enter moves graphem by graphem even in read-only. */
            PAD_CHECK(tkui_set_text_utf8(second->editor, "x\r\nе\xcc\x81\tz") == TKUI_OK);
            PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, NULL, SDLK_G, SDL_KMOD_CTRL));
            PAD_CHECK(tkui_edit_line_get_selection(view->line, &first, &length) == TKUI_OK);
            PAD_CHECK(first == 0 && length == 1);
            PAD_CHECK(tkui_set_text_utf8(view->line, "2:2") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 7);
            PAD_CHECK(tkui_set_text_utf8(view->line, "2:999") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 9);
            PAD_CHECK(tkui_set_text_utf8(view->line, "99:-2") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 7);
            PAD_CHECK(tkui_set_text_utf8(view->line, "::-1") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 8);
            PAD_CHECK(tkui_set_text_utf8(view->line, "::3") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 3);
            PAD_CHECK(tkui_set_text_utf8(view->line, "2:999") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_set_text_utf8(view->line, "2:18446744073709551616") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 9);
            PAD_CHECK(tkui_set_text_utf8(view->line, "2") == TKUI_OK);
            PAD_CHECK(pad_smoke_key(view, view->line, SDLK_RETURN, SDL_KMOD_NONE));
            PAD_CHECK(tkui_code_document_selection(document, 0).caret == 3);
            PAD_CHECK(tkui_set_text_utf8(view->line, "1") == TKUI_OK);
            PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        }
        PAD_CHECK(tkui_set_text_utf8(second->editor, "alpha beta\nalpha beta\n") == TKUI_OK);
    }
    PAD_CHECK(pad_detect_language("тест.PY") == TKUI_CODE_LANGUAGE_PYTHON);
    PAD_CHECK(pad_detect_language("main.java") == TKUI_CODE_LANGUAGE_JAVA);
    PAD_CHECK(pad_detect_language("notes.txt") == TKUI_CODE_LANGUAGE_COUNT);
    PAD_CHECK(tkui_set_text_utf8(view->query, "alpha") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "gamma") == TKUI_OK);
    /* Shift+F3 also bypasses matches when opened as read-only. */
    PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F3, SDL_KMOD_SHIFT));
    PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 0).anchor ==
              strlen("alpha beta\n"));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F3, SDL_KMOD_SHIFT));
    PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 0).anchor ==
              0);
    pad_execute(view, PAD_FIND);
    PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_NONE));
    PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 0).anchor ==
              strlen("alpha beta\n"));
    pad_execute(view, PAD_HIDE_FIND);
    /* You can also highlight RegEx results in read-only mode. */
    PAD_CHECK(tkui_set_text_utf8(view->query, "a[a-z]+a") == TKUI_OK);
    tkui_set_checked(view->regex, 1);
    pad_execute(view, PAD_FIND_SELECT_ALL);
    PAD_CHECK(tkui_code_document_selection_count(tkui_code_editor_document(second->editor)) == 2);
    PAD_CHECK(tkui_code_document_selection(tkui_code_editor_document(second->editor), 1).caret ==
              strlen("alpha beta\nalpha"));
    PAD_CHECK(!pad_is_dirty(second));
    tkui_set_checked(view->regex, 0);
    PAD_CHECK(tkui_set_text_utf8(view->query, "alpha") == TKUI_OK);
    PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
    {
        const tkui_code_document *document = tkui_code_editor_document(second->editor);
        const char selection[] = "β[1].";
        const size_t second_offset = strlen("β[1]. β1x\r\n");
        PAD_CHECK(tkui_set_text_utf8(second->editor, "β[1]. β1x\r\nβ[1].") == TKUI_OK);
        PAD_CHECK(tkui_code_editor_find(second->editor, selection, 0) == 1);
        PAD_CHECK(tkui_code_document_selection(document, 0).anchor == 0);
        /* The RegEx remains enabled, and the brackets and period in the selection are searched literally. */
        tkui_set_checked(view->regex, 1);
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F, SDL_KMOD_CTRL));
        text = pad_text(view->query);
        PAD_CHECK(text && !strcmp(text, "β\\[1\\]\\."));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(pad_smoke_key(view, view->query, SDLK_RETURN, SDL_KMOD_NONE));
        PAD_CHECK(tkui_code_document_selection(document, 0).anchor == second_offset);
        pad_execute(view, PAD_HIDE_FIND);
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F3, SDL_KMOD_CTRL));
        PAD_CHECK(tkui_code_document_selection(document, 0).anchor == 0);
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F3, SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
        PAD_CHECK(tkui_code_document_selection(document, 0).anchor == second_offset);
        PAD_CHECK(!tkui_get_visible(view->find_bar));
        PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
        tkui_set_checked(view->regex, 0);
        PAD_CHECK(tkui_set_text_utf8(view->query, "alpha") == TKUI_OK);
    }
    PAD_CHECK(pad_smoke_find_scope(view));
    {
        const tkui_code_document *model = tkui_code_editor_document(second->editor);
        size_t byte = 2;
        PAD_CHECK(tkui_set_text_utf8(second->editor, "тест тест") == TKUI_OK);
        PAD_CHECK(tkui_code_editor_apply(second->editor, pad_select_position, &byte) == TKUI_OK);
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_F, SDL_KMOD_CTRL));
        text = pad_text(view->query);
        PAD_CHECK(text && !strcmp(text, "тест"));
        tkui_free(text);
        text = NULL;
        PAD_CHECK(tkui_code_document_selection(model, 0).anchor == byte &&
                  tkui_code_document_selection(model, 0).caret == byte);
        pad_execute(view, PAD_HIDE_FIND);
        byte = strlen("тест");
        PAD_CHECK(tkui_code_editor_apply(second->editor, pad_select_position, &byte) == TKUI_OK);
        PAD_CHECK(tkui_set_text_utf8(view->query, "старый запрос") == TKUI_OK);
        PAD_CHECK(pad_smoke_key(view, NULL, SDLK_H, SDL_KMOD_CTRL));
        text = pad_text(view->query);
        PAD_CHECK(text && !strcmp(text, "старый запрос"));
        tkui_free(text);
        text = NULL;
        pad_execute(view, PAD_HIDE_FIND);
    }
    PAD_CHECK(tkui_set_text_utf8(view->query, "alpha") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "gamma") == TKUI_OK);
    /* The check mark is passed to both replacement teams. */
    PAD_CHECK(tkui_set_text_utf8(second->editor, "alpha_id alpha\r\n") == TKUI_OK);
    tkui_set_checked(view->whole_word, 1);
    pad_search(view, PAD_REPLACE_NEXT);
    text = pad_text(second->editor);
    PAD_CHECK(text && !strcmp(text, "alpha_id gamma\r\n"));
    tkui_free(text);
    PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    pad_search(view, PAD_REPLACE_ALL);
    text = pad_text(second->editor);
    PAD_CHECK(text && !strcmp(text, "alpha_id gamma\r\n"));
    tkui_free(text);
    tkui_set_checked(view->whole_word, 0);
    /* Single substitution reveals the match and adds LF/TAB from the single-line field. */
    text = NULL;
    PAD_CHECK(tkui_set_text_utf8(second->editor, "id12\r\nid34") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(view->query, "\\d+") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "[$0]\\n\\t") == TKUI_OK);
    tkui_set_checked(view->regex, 1);
    pad_search(view, PAD_REPLACE_NEXT);
    text = pad_text(second->editor);
    PAD_CHECK(text && !strcmp(text, "id[12]\n\t\r\nid34"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    text = pad_text(second->editor);
    PAD_CHECK(text && !strcmp(text, "id12\r\nid34"));
    tkui_free(text);
    text = NULL;
    tkui_set_checked(view->regex, 0);
    PAD_CHECK(tkui_set_text_utf8(view->query, "alpha") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(view->replacement, "gamma") == TKUI_OK);
    PAD_CHECK(tkui_set_text_utf8(second->editor, "alpha beta\nalpha beta\n") == TKUI_OK);
    pad_search(view, PAD_REPLACE_ALL);
    text = pad_text(second->editor);
    PAD_CHECK(text && !strcmp(text, "gamma beta\ngamma beta\n"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    PAD_CHECK(!pad_is_dirty(second));
    pad_convert_eol(view, 1);
    text = pad_text(second->editor);
    PAD_CHECK(text && !strcmp(text, "alpha beta\r\nalpha beta\r\n"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(tkui_code_editor_command(second->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
    PAD_CHECK(!pad_is_dirty(second));
    PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 1) == TKUI_OK);
    pad_search(view, PAD_REPLACE_ALL);
    PAD_CHECK(!pad_is_dirty(second));
    PAD_CHECK(tkui_code_editor_set_read_only(second->editor, 0) == TKUI_OK);
    pad_execute(view, PAD_PREVIOUS_TAB);
    PAD_CHECK(pad_current(view) == first && first->language == TKUI_CODE_LANGUAGE_CPP);
    PAD_CHECK(!pad_save_path(view, second, path));
    for (i = PAD_UTF8; i <= PAD_UTF16_BE; ++i)
    {
        first->encoding = (pad_encoding)i;
        PAD_CHECK(pad_save_path(view, first, path));
        bytes = pad_read(first->path, &size);
        text = bytes ? pad_decode(bytes, size, &encoding) : NULL;
        PAD_CHECK(text && encoding == (pad_encoding)i && !strcmp(text, sample));
        tkui_free(bytes);
        tkui_free(text);
        bytes = NULL;
        text = NULL;
    }
    PAD_CHECK(!pad_decode((const unsigned char *)"\xff\xfe\0\xd8", 4, &encoding));
    PAD_CHECK(!pad_decode((const unsigned char *)"a\0b", 3, &encoding));
    PAD_CHECK(!pad_decode((const unsigned char *)"\xff", 1, &encoding));
    PAD_CHECK(!pad_decode((const unsigned char *)"\xff\xfe\x61", 3, &encoding));
    {
        const unsigned char empty[] = { 0 };
        text = pad_decode(empty, 0, &encoding);
        PAD_CHECK(text && !*text && encoding == PAD_UTF8);
        tkui_free(text);
        text = NULL;
    }
    PAD_CHECK(!pad_save_path(view, first, "nonexistent-code-pad-folder/document.txt"));
    PAD_CHECK(!pad_is_dirty(first));
    pad_close(view, 1);
    PAD_CHECK(view->count == 1 && pad_current(view) == first);
    PAD_CHECK(tkui_code_editor_set_read_only(first->editor, 1) == TKUI_OK);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_N, SDL_KMOD_CTRL));
    PAD_CHECK(view->count == 2 && pad_current(view) != first);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_TAB, SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    PAD_CHECK(pad_current(view) == first);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_TAB, SDL_KMOD_CTRL));
    PAD_CHECK(pad_current(view) != first);
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_W, SDL_KMOD_CTRL));
    PAD_CHECK(view->count == 1 && pad_current(view) == first);
    PAD_CHECK(tkui_code_editor_set_read_only(first->editor, 0) == TKUI_OK);
    PAD_CHECK(pad_add(view, "", NULL, PAD_UTF8));
    PAD_CHECK(pad_add(view, "", NULL, PAD_UTF8));
    PAD_CHECK(tkui_tab_view_set_current_index(view->tabs, 1) == TKUI_OK);
    pad_execute(view, PAD_CLOSE_TO_RIGHT);
    PAD_CHECK(view->count == 2 && tkui_tab_view_get_current_index(view->tabs) == 1);
    PAD_CHECK(pad_close(view, 0));
    PAD_CHECK(pad_smoke_key(view, NULL, SDLK_T, SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    first = pad_current(view);
    PAD_CHECK(view->count == 2 && first && first->path && pad_exists(first->path));
    PAD_CHECK(first->encoding == PAD_UTF16_BE);
    pad_execute(view, PAD_CLOSE_OTHERS);
    PAD_CHECK(view->count == 1 && pad_current(view) == first);
    PAD_CHECK(pad_smoke_editor_commands(view));
    PAD_CHECK(pad_smoke_panel_keys(view));
    PAD_CHECK(pad_smoke_navigation_and_indentation(view));
    PAD_CHECK(pad_current(view) == first);
    PAD_CHECK(pad_smoke_input(view, NULL, SDLK_P, SDL_KMOD_NONE, 1, "p"));
    clipboard = SDL_GetClipboardText();
    PAD_CHECK(clipboard && !strcmp(clipboard, first->path));
    SDL_free(clipboard);
    pad_execute(view, PAD_COPY_FILE_NAME);
    clipboard = SDL_GetClipboardText();
    PAD_CHECK(clipboard && !strcmp(clipboard, path));
    PAD_CHECK(!pad_is_dirty(first));
    PAD_CHECK(tkui_code_editor_apply_edits(first->editor, &edit, 1, 0) == TKUI_OK);
    PAD_CHECK(pad_smoke_input(view, NULL, SDLK_S, SDL_KMOD_NONE, 1, "s"));
    PAD_CHECK(!pad_is_dirty(first));
    PAD_CHECK(pad_write(first->path, (const unsigned char *)"\xff", 1));
    PAD_CHECK(!pad_reload_file(view, first));
    PAD_CHECK(first->encoding == PAD_UTF16_BE && !pad_is_dirty(first));
    PAD_CHECK(pad_write(first->path, (const unsigned char *)"fresh\n", 6));
    pad_execute(view, PAD_RELOAD_FILE);
    PAD_CHECK(first->encoding == PAD_UTF8 && !pad_is_dirty(first));
    {
        size_t byte = 2;
        const tkui_code_document *model = tkui_code_editor_document(first->editor);
        PAD_CHECK(tkui_code_editor_apply(first->editor, pad_select_position, &byte) == TKUI_OK);
        pad_execute(view, PAD_GOTO_LAST_EDIT);
        PAD_CHECK(tkui_code_document_selection(model, 0).caret == byte);
    }
    text = pad_text(first->editor);
    PAD_CHECK(text && !strcmp(text, "fresh\n"));
    tkui_free(text);
    text = NULL;
    PAD_CHECK(pad_write(first->path, (const unsigned char *)sample, strlen(sample)));
    pad_execute(view, PAD_RELOAD_FILE);
    PAD_CHECK(!pad_is_dirty(first));
    {
        pad_document *blank = pad_add(view, "", NULL, PAD_UTF8);
        PAD_CHECK(blank && view->count == 2);
        PAD_CHECK(tkui_code_editor_apply_edits(first->editor, &edit, 1, 0) == TKUI_OK);
        pad_execute(view, PAD_CLOSE_SAVED);
        PAD_CHECK(view->count == 2 && pad_current(view) == blank);
        PAD_CHECK(tkui_code_editor_command(first->editor, TKUI_CODE_UNDO, 0) == TKUI_OK);
        pad_execute(view, PAD_CLOSE_SAVED);
        PAD_CHECK(view->count == 1 && pad_current(view) == blank);
        pad_execute(view, PAD_REOPEN_CLOSED);
        PAD_CHECK(view->count == 2 && pad_current(view)->path);
        PAD_CHECK(pad_smoke_input(view, NULL, SDLK_W, SDL_KMOD_CTRL, 1, NULL));
        PAD_CHECK(view->count == 1 && pad_current(view) && !pad_current(view)->path);
        PAD_CHECK(tkui_code_document_length(tkui_code_editor_document(pad_current(view)->editor)) ==
                  0);
        pad_execute(view, PAD_REOPEN_CLOSED);
        PAD_CHECK(view->count == 2 && pad_current(view)->path);
        pad_execute(view, PAD_CLOSE_OTHERS);
        PAD_CHECK(view->count == 1);
    }
    pad_execute(view, PAD_FIND);
    PAD_CHECK(tkui_get_visible(view->find_bar));
    pad_refresh(view);
    pad_notice(view, "File editor with tabs, search, encodings and per-document history.");
    success = 1;
cleanup:
    SDL_free(clipboard);
    tkui_free(bytes);
    tkui_free(text);
#ifdef _WIN32
    {
        wchar_t *wide = created ? pad_wide(path) : NULL;
        if (wide)
        {
            _wremove(wide);
        }
        tkui_free(wide);
    }
#else
    if (created)
    {
        remove(path);
    }
#endif
    return success;
}

#undef PAD_CHECK

/**
 * @brief Checks the real surface after the first presentation and allows closure.
 * @param event The borrowed window event, not NULL.
 * @param context Borrowed pad_smoke_frame before returning app_run, not NULL.
 * @return Returns nothing; preserves the result of the frame check.
 */
static void pad_smoke_window(tkui_event_utf8 *event, void *context)
{
    pad_smoke_frame *frame = (pad_smoke_frame *)context;
    if (event->type == TKUI_CLOSE)
    {
        SDL_Window *window = SDL_GetWindowFromID(frame->native);
        SDL_Surface *surface = window ? SDL_GetWindowSurface(window) : NULL;
        tkui_pixel_rect anchor;
        frame->checked = 1;
        frame->success = sdl_app_smoke_surface(surface, getenv("TACTIK_PAD_CAPTURE")) &&
                         tkui_code_editor_anchor(pad_current(frame->view)->editor, 0, &anchor);
    }
}

/**
 * @brief Runs file checks and takes a real light or dark editor frame.
 * @param view The built shown application is not NULL.
 * @return 0 for successful checks, otherwise 1; the application deletes the calling code.
 */
static int pad_smoke_run(pad_view *view)
{
    pad_smoke_frame frame = { 0 };
    SDL_Event event = { 0 };
    SDL_Window **windows;
    int count, result;
    int dark = getenv("TACTIK_CODE_VIEW_DARK") != NULL;
    /* Check both the input and the presented frame at the same preset. */
    if (tkui_app_set_preset(view->app,
                            TKUI_THEME_TURQUOISE,
                            dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) != TKUI_OK)
    {
        return 1;
    }
    tkui_set_checked(view->dark, dark);
    if (!pad_smoke_documents(view))
    {
        return 1;
    }
    pad_execute(view, PAD_TOGGLE_OVERWRITE);
    if (!tkui_code_editor_get_overwrite(pad_current(view)->editor))
    {
        return 1;
    }
    windows = SDL_GetWindows(&count);
    frame.native = windows && count == 1 ? SDL_GetWindowID(windows[0]) : 0;
    SDL_free(windows);
    frame.view = view;
    if (!frame.native ||
        tkui_on_event_utf8((tkui_widget *)view->window, pad_smoke_window, &frame, NULL) != TKUI_OK)
    {
        return 1;
    }
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = frame.native;
    if (!SDL_PushEvent(&event))
    {
        return 1;
    }
    result = tkui_app_run(view->app);
    return result || !frame.checked || !frame.success;
}
#endif
