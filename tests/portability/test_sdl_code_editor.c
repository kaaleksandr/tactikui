/** @file test_sdl_code_editor.c @brief Editor integration with SDL, focus, events and API IDE. */
#define SDL_MAIN_HANDLED
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include "../tkui_test_hooks.h"
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_code_editor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Callback counters live until the application is deleted. */
typedef struct editor_scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *editor;
    SDL_WindowID native;
    int changes, moved, saves, searches, replaces, completes, close_on_change;
    int host_commands, last_command; /**< User requests are not model revisions. */
} editor_scene;

static int failures;

/** @brief Registers the condition without interrupting the further release of resources. */
#define CHECK(condition)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            fprintf(stderr, "%d: %s\n", __LINE__, #condition);                                     \
            ++failures;                                                                            \
        }                                                                                          \
    }                                                                                              \
    while (0)

/**
 * @brief Processes command events and checks for safe deletion from CHANGE.
 * @param event Editor event snapshot, not NULL.
 * @param context The state of the current test, not NULL.
 * @return Returns nothing; refreshes the counters.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    editor_scene *s = (editor_scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++s->changes;
        if (s->close_on_change)
        {
            tkui_window_destroy(s->window);
        }
    }
    else if (event->type == TKUI_CODE_CURSOR_MOVED)
    {
        ++s->moved;
    }
    else if (event->type == TKUI_CODE_SAVE)
    {
        ++s->saves;
    }
    else if (event->type == TKUI_CODE_FIND)
    {
        ++s->searches;
    }
    else if (event->type == TKUI_CODE_REPLACE)
    {
        ++s->replaces;
    }
    else if (event->type == TKUI_CODE_COMPLETE)
    {
        ++s->completes;
    }
    else if (event->type == TKUI_CODE_COMMAND)
    {
        ++s->host_commands;
        s->last_command = event->value;
    }
}

/**
 * @brief Processes the application queue until the quit is set.
 * @param s Live window state, not NULL.
 * @return Does not return anything; checks for successful preparation and rendering.
 */
static void frame(editor_scene *s)
{
    SDL_Event stop = { 0 };
    stop.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&stop));
    int result = tkui_app_run(s->app);
    if (result != 0)
    {
        fprintf(stderr,
                "frame: result %d, status %d, SDL: %s\n",
                result,
                (int)tkui_app_last_status(s->app),
                SDL_GetError());
    }
    CHECK(result == 0);
}

/**
 * @brief Puts the actual SDL TEXT_INPUT, TEXT_EDITING or KEY_DOWN in the queue.
 * @param s The window state, not NULL.
 * @param type The SDL event type.
 * @param text Text for input/composition or NULL for key.
 * @param key SDL code for KEY_DOWN.
 * @param mod SDL modifiers.
 * @return Returns nothing; performs one delivery cycle.
 */
static void input(editor_scene *s, Uint32 type, const char *text, SDL_Keycode key, SDL_Keymod mod)
{
    SDL_Event e = { 0 };
    e.type = type;
    if (type == SDL_EVENT_TEXT_INPUT)
    {
        e.text.windowID = s->native;
        e.text.text = text;
    }
    else if (type == SDL_EVENT_TEXT_EDITING)
    {
        e.edit.windowID = s->native;
        e.edit.text = text;
    }
    else
    {
        e.key.windowID = s->native;
        e.key.key = key;
        e.key.mod = mod;
    }
    CHECK(SDL_PushEvent(&e));
    int previous_failures = failures;
    frame(s);
    if (failures != previous_failures)
    {
        fprintf(stderr, "input: type %u, key %u, text %s\n", type, key, text ? text : "");
    }
}

/**
 * @brief Checks the content through the regular UTF-8 getter and its two-pass contract.
 * @param widget Live editor, not NULL.
 * @param expected Short UTF-8 string expected.
 * @return Returns nothing; takes into account a read or encoding error.
 */
static void expect(tkui_widget *widget, const char *expected)
{
    char text[160] = { 0 };
    CHECK(tkui_get_text_utf8(widget, text, sizeof(text)) == strlen(expected) + 1);
    if (strcmp(text, expected))
    {
        fprintf(stderr, "expected [%s], got [%s]\n", expected, text);
        ++failures;
    }
}

/**
 * @brief Keeps the normal single cursor at the beginning of the document.
 * @param document The editable editor model, not NULL.
 * @param context Not used; NULL.
 * @return The status of the move command.
 */
static tkui_status home(tkui_code_document *document, void *context)
{
    (void)context;
    return tkui_code_document_command(document, TKUI_CODE_DOC_HOME, 0);
}

/**
 * @brief Undoes the edit through the default widget publish path.
 * @param document The editable editor document, not NULL.
 * @param context Not used, let's say NULL.
 * @return The status of the last revision undo.
 */
static tkui_status undo(tkui_code_document *document, void *context)
{
    (void)context;
    return tkui_code_document_command(document, TKUI_CODE_UNDO, 0);
}

/**
 * @brief Checks for agreed-upon switching of lighting and input, failover, and independent rules.
 * @param s A live UI thread scene with connected events, not NULL; text is replaced.
 * @return Returns nothing, checks for revision, indentation, selection, and undo.
 */
static void editor_language(editor_scene *s)
{
    tkui_widget *w = s->editor;
    tkui_code_editing_rules markdown = { NULL, "<!--", "-->", NULL, 0 };
    tkui_code_document *document = w->code->document;
    tkui_code_text_edit edit = { 0, 1, "A" };
    tkui_code_syntax *syntax;
    const char *prefix;
    uint64_t revision, selection_revision;
    int initial_changes = s->changes, initial_moved = s->moved;
    int changes, moved;
    CHECK(tkui_set_text_utf8(w, "ab") == TKUI_OK);
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    CHECK(tkui_code_document_configure(document, 6, 0, 0, 0) == TKUI_OK);
    syntax = w->code->syntax;
    prefix = tkui_code_document_editing_rules(document)->line_comment;
    revision = tkui_code_document_revision(document);
    selection_revision = tkui_code_document_selection_revision(document);
    changes = s->changes;
    moved = s->moved;
    CHECK(tkui_code_editor_set_language(w, TKUI_CODE_LANGUAGE_COUNT) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_editor_set_language(w, TKUI_CODE_LANGUAGE_PYTHON) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(w->code->syntax == syntax);
    CHECK(tkui_code_document_editing_rules(document)->line_comment == prefix);
    CHECK(tkui_code_editor_set_language(w, TKUI_CODE_LANGUAGE_PYTHON) == TKUI_OK);
    CHECK(strcmp(tkui_code_document_editing_rules(document)->line_comment, "#") == 0);
    CHECK(!tkui_code_document_editing_rules(document)->block_comment_start);
    CHECK(tkui_code_document_tab_width(document) == 6);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_document_selection_revision(document) == selection_revision);
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(tkui_code_editor_set_editing_rules(w, &markdown) == TKUI_OK);
    CHECK(tkui_code_editor_set_parser(w, NULL, NULL) == TKUI_OK);
    CHECK(!tkui_code_document_editing_rules(document)->line_comment);
    CHECK(strcmp(tkui_code_document_editing_rules(document)->block_comment_start, "<!--") == 0);
    CHECK(tkui_code_editor_set_language(w, TKUI_CODE_LANGUAGE_CPP) == TKUI_OK);
    CHECK(strcmp(tkui_code_document_editing_rules(document)->line_comment, "//") == 0);
    CHECK(tkui_code_editor_apply(w, undo, NULL) == TKUI_OK);
    expect(w, "ab");
    CHECK(tkui_code_document_configure(document, 4, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = initial_changes;
    s->moved = initial_moved;
}

/**
 * @brief Tests the copying, sorting, and atomicity of custom token styles.
 * @param s A live UI thread scene with connected events, not NULL; text is replaced.
 * @return Returns nothing, checks for parser saving, selections, revisions, and undo.
 */
static void editor_token_styles(editor_scene *s)
{
    tkui_widget *w = s->editor;
    tkui_code_token_style_entry entries[] = {
        { (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_FIRST + 1),
          TKUI_CODE_TOKEN_COMMENT,
          TKUI_CODE_TOKEN_STYLE_COLOR,
          { 0x123456, 0, 0 } },
        { TKUI_CODE_TOKEN_CUSTOM_FIRST,
          TKUI_CODE_TOKEN_TYPE,
          TKUI_CODE_TOKEN_STYLE_BOLD | TKUI_CODE_TOKEN_STYLE_ITALIC,
          { 0, 1, 0 } }
    };
    tkui_code_token_style_entry invalid;
    tkui_code_text_edit edit = { 0, 1, "A" };
    tkui_code_token_style_entry *saved;
    tkui_code_syntax *syntax = w->code->syntax;
    uint64_t revision, selection_revision;
    int initial_changes = s->changes, initial_moved = s->moved;
    int changes, moved;
    size_t i;
    CHECK(tkui_set_text_utf8(w, "ab") == TKUI_OK);
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    changes = s->changes;
    moved = s->moved;
    revision = tkui_code_document_revision(w->code->document);
    selection_revision = tkui_code_document_selection_revision(w->code->document);
    CHECK(tkui_code_editor_set_token_styles(w, entries, 2) == TKUI_OK);
    saved = w->code->token_styles;
    CHECK(w->code->token_style_count == 2 && saved[0].kind == TKUI_CODE_TOKEN_CUSTOM_FIRST);
    entries[0].style.color = 0;
    CHECK(saved[1].style.color == 0x123456);
    CHECK(tkui_code_editor_set_token_styles(w, NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_set_token_styles(w, entries, SIZE_MAX) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_editor_set_token_styles(w, entries, 2) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    for (i = 0; i < 7; ++i)
    {
        invalid = entries[1];
        switch (i)
        {
            case 0:
                invalid.kind = TKUI_CODE_TOKEN_KEYWORD;
                break;
            case 1:
                invalid.fallback = TKUI_CODE_TOKEN_CUSTOM_FIRST;
                break;
            case 2:
                invalid.override_mask = 128;
                break;
            case 3:
                invalid.style.bold = 2;
                break;
            case 4:
                invalid.style.italic = -1;
                break;
            case 5:
                invalid.override_mask |= TKUI_CODE_TOKEN_STYLE_COLOR;
                invalid.style.color = 0xff000000;
                break;
            default:
                invalid.kind = (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_LAST + 1);
                break;
        }
        CHECK(tkui_code_editor_set_token_styles(w, &invalid, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(w->code->token_styles == saved && w->code->token_style_count == 2);
    }
    entries[0].kind = entries[1].kind;
    CHECK(tkui_code_editor_set_token_styles(w, entries, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(w->code->token_styles == saved && w->code->syntax == syntax);
    CHECK(tkui_code_document_revision(w->code->document) == revision);
    CHECK(tkui_code_document_selection_revision(w->code->document) == selection_revision);
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(tkui_code_editor_set_token_styles(w, NULL, 0) == TKUI_OK);
    CHECK(w->code->token_style_count == 0 && !w->code->token_styles);
    CHECK(tkui_code_editor_apply(w, undo, NULL) == TKUI_OK);
    expect(w, "ab");
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = initial_changes;
    s->moved = initial_moved;
}

/**
 * @brief Checks string ownership, atomicity, revisions, and portability of the diagnostics collection.
 * @param s A live UI thread scene with connected events, not NULL; text is replaced.
 * @return It does not return anything, checks collections and the absence of redundant events.
 */
static void editor_diagnostics(editor_scene *s)
{
    tkui_widget *w = s->editor;
    const tkui_code_document *document = tkui_code_editor_document(w);
    char message[] = "first\nsecond", source[] = "checker", code[] = "E1";
    tkui_code_diagnostic initial = { 0, 3, TKUI_CODE_DIAGNOSTIC_WARNING, message, source, code };
    tkui_code_diagnostic items[] = {
        { 4, 7, TKUI_CODE_DIAGNOSTIC_WARNING, "warning", "checker", "W2" },
        { 0, 7, TKUI_CODE_DIAGNOSTIC_ERROR, "wide", NULL, NULL },
        { 4, 5, TKUI_CODE_DIAGNOSTIC_ERROR, "narrow", "checker", "E2" },
        { 7, 7, TKUI_CODE_DIAGNOSTIC_WARNING, "end", NULL, NULL }
    };
    tkui_code_annotation marker = { TKUI_CODE_ANNOTATION_BREAKPOINT, 0, 0, NULL, 0 };
    tkui_code_text_edit edit = { 0, 0, "x" };
    const tkui_code_diagnostic *saved, *current;
    size_t count, limit;
    uint64_t revision;
    int changes = s->changes, moved = s->moved;
    CHECK(tkui_set_text_utf8(w, "one two") == TKUI_OK);
    revision = tkui_code_document_revision(document);
    CHECK(tkui_code_editor_set_diagnostics(w, &initial, 1, revision) == TKUI_OK);
    saved = tkui_code_editor_diagnostics(w, &count);
    CHECK(saved && count == 1 && saved[0].message != message);
    message[0] = 'X';
    source[0] = 'X';
    code[0] = 'X';
    CHECK(saved && strcmp(saved[0].message, "first\nsecond") == 0);
    CHECK(saved && strcmp(saved[0].source, "checker") == 0 && strcmp(saved[0].code, "E1") == 0);
    CHECK(tkui_code_editor_set_diagnostics(w, items, 4, revision + 1) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_code_editor_set_diagnostics(w, NULL, 1, revision) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_set_diagnostics(w, items, SIZE_MAX, 0) == TKUI_ERROR_ARGUMENT);
    initial.message = "\xff";
    CHECK(tkui_code_editor_set_diagnostics(w, &initial, 1, 0) == TKUI_ERROR_ARGUMENT);
    initial.message = "";
    CHECK(tkui_code_editor_set_diagnostics(w, &initial, 1, 0) == TKUI_ERROR_ARGUMENT);
    initial.message = "valid";
    initial.first = 40;
    CHECK(tkui_code_editor_set_diagnostics(w, &initial, 1, 0) == TKUI_ERROR_ARGUMENT);

    /* The increase of the total projection should also preserve both collections on failure. */
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_code_editor_set_annotations(w, &marker, 1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_editor_diagnostics(w, &count) == saved && count == 1);
    CHECK(!tkui_code_editor_annotations(w, &count) && count == 0);
    CHECK(tkui_code_editor_set_annotations(w, &marker, 1) == TKUI_OK);
    for (limit = 0; limit < 64; ++limit)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_editor_set_diagnostics(w, items, 4, revision);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_editor_diagnostics(w, &count) == saved && count == 1);
    }
    CHECK(limit < 64);
    current = tkui_code_editor_diagnostic_at(w, 4);
    CHECK(current && strcmp(current->message, "narrow") == 0);
    current = tkui_code_editor_diagnostic_at(w, 5);
    CHECK(current && strcmp(current->message, "wide") == 0);
    current = tkui_code_editor_diagnostic_at(w, 7);
    CHECK(current && strcmp(current->message, "end") == 0);
    CHECK(!tkui_code_editor_diagnostic_at(w, SIZE_MAX));
    CHECK(tkui_code_editor_annotations(w, &count) && count == 1);
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(tkui_code_document_revision(document) == revision);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_editor_goto_diagnostic(w, 0) == -1);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_selection(document, 0).caret == 0);
    CHECK(s->changes == changes && s->moved == moved);

    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, revision) == TKUI_OK);
    current = tkui_code_editor_diagnostics(w, &count);
    CHECK(current && count == 4 && current[0].first == 5 && current[0].last == 8);
    edit.first = 5;
    edit.last = 6;
    edit.text = "T";
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    current = tkui_code_editor_diagnostics(w, &count);
    CHECK(current && count == 1 && strcmp(current[0].message, "end") == 0);
    CHECK(tkui_set_text_utf8(w, "e") == TKUI_OK);
    initial.first = 0;
    initial.last = 1;
    CHECK(tkui_code_editor_set_diagnostics(w, &initial, 1, 0) == TKUI_OK);
    edit.first = edit.last = 1;
    edit.text = "\xcc\x81";
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    CHECK(!tkui_code_editor_diagnostics(w, &count) && count == 0);
    CHECK(tkui_code_editor_goto_diagnostic(w, 0) == 0);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Removes a window from the navigation event to check the dispatch lifetime.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowing editor window before first move, not NULL.
 * @return Returns nothing, removes the window only when the cart moves.
 */
static void close_on_diagnostic(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CODE_CURSOR_MOVED)
    {
        tkui_window_destroy((tkui_window *)context);
    }
}

/**
 * @brief Checks the removal of the editor from the Diagnostics or Bracket Jump event.
 * @param app Borrowed live application UI thread, not NULL.
 * @return Returns nothing, checks the call completion and the native window removal.
 */
static void diagnostic_lifetime(tkui_app *app)
{
    int before_count, after_count;
    SDL_Window **windows = SDL_GetWindows(&before_count);
    SDL_free(windows);
    tkui_window *window = tkui_window_create_utf8(app, "Diagnostic lifetime", 240, 160);
    tkui_widget *editor = tkui_code_editor_utf8(window, "ab");
    tkui_code_diagnostic diagnostic = { 1, 2, TKUI_CODE_DIAGNOSTIC_ERROR, "error", NULL, NULL };
    CHECK(window && editor);
    CHECK(tkui_code_editor_set_diagnostics(editor, &diagnostic, 1, 0) == TKUI_OK);
    CHECK(tkui_on_event_utf8(editor, close_on_diagnostic, window, NULL) == TKUI_OK);
    CHECK(tkui_code_editor_goto_diagnostic(editor, 0) == 1);
    windows = SDL_GetWindows(&after_count);
    SDL_free(windows);
    CHECK(after_count == before_count);
    {
        editor_scene bracket_scene = { 0 };
        size_t attempt;
        bracket_scene.app = app;
        bracket_scene.window = tkui_window_create_utf8(app, "Bracket lifetime", 240, 160);
        bracket_scene.editor = tkui_code_editor_utf8(bracket_scene.window, "(x)");
        CHECK(bracket_scene.window && bracket_scene.editor);
        tkui_window_show(bracket_scene.window);
        for (attempt = 0; attempt < 200; ++attempt)
        {
            frame(&bracket_scene);
            if (!bracket_scene.editor->code->submit && !bracket_scene.editor->code->pending)
            {
                break;
            }
            SDL_Delay(1);
        }
        CHECK(attempt < 200);
        CHECK(tkui_on_event_utf8(
                  bracket_scene.editor, close_on_diagnostic, bracket_scene.window, NULL) ==
              TKUI_OK);
        CHECK(tkui_code_editor_goto_bracket(bracket_scene.editor, 0) == 1);
        /* The snapshot of the application is alive, although the window and editor have already been removed by a callback. */
        windows = SDL_GetWindows(&after_count);
        SDL_free(windows);
        CHECK(after_count == before_count);
    }
}

/**
 * @brief Checks for package publication and no events on an outdated result.
 * @param s A live UI thread scene with an event handler connected, not NULL.
 * @return Returns nothing, checks events, annotations, and cancels the package.
 */
static void editor_batch_edits(editor_scene *s)
{
    tkui_code_text_edit edits[] = { { 4, 7, "three" }, { 0, 3, "1" } };
    tkui_code_annotation annotation = { TKUI_CODE_ANNOTATION_WARNING, 4, 7, NULL, 0 };
    const tkui_code_document *document = tkui_code_editor_document(s->editor);
    size_t count;
    uint64_t revision;
    int changes = s->changes;
    int moved = s->moved;
    CHECK(tkui_set_text_utf8(s->editor, "one two") == TKUI_OK);
    revision = tkui_code_document_revision(document);
    CHECK(tkui_code_editor_set_annotations(s->editor, &annotation, 1) == TKUI_OK);
    CHECK(tkui_code_editor_apply_edits(s->editor, edits, 2, revision + 1) == TKUI_ERROR_VALIDATION);
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(tkui_code_editor_apply_edits(s->editor, NULL, 0, revision) == TKUI_OK);
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(tkui_code_editor_apply_edits(s->editor, edits, 2, revision) == TKUI_OK);
    expect(s->editor, "1 three");
    CHECK(s->changes == changes + 1 && s->moved == moved + 1);
    CHECK(tkui_code_document_revision(document) == revision + 1);
    tkui_code_editor_annotations(s->editor, &count);
    CHECK(count == 0);
    CHECK(tkui_code_editor_apply_edits(s->editor, edits, 2, revision) == TKUI_ERROR_VALIDATION);
    CHECK(s->changes == changes + 1 && s->moved == moved + 1);
    CHECK(tkui_code_editor_apply(s->editor, undo, NULL) == TKUI_OK);
    expect(s->editor, "one two");
    CHECK(s->changes == changes + 2);
    CHECK(tkui_set_text_utf8(s->editor, "one\r\ntwo!") == TKUI_OK);
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Tests cyclic search, areas and whole grapheme selection.
 * @param s Created scene with live UI thread editor.
 * @return Does not return anything; retains the number of contract violations.
 */
static void search_boundaries(editor_scene *s)
{
    tkui_widget *w = s->editor;
    const tkui_code_document *d = tkui_code_editor_document(w);
    tkui_code_selection selected;
    CHECK(tkui_set_text_utf8(w, "e\xcc\x81\r\nbe") == TKUI_OK);
    CHECK(tkui_code_editor_find(w, "^", TKUI_CODE_SEARCH_REGEX) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_editor_find(w, "^", TKUI_CODE_SEARCH_REGEX) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 5);
    CHECK(tkui_code_editor_find(w, "^", TKUI_CODE_SEARCH_REGEX) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_editor_find_previous(w, "^", TKUI_CODE_SEARCH_REGEX) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 5);
    CHECK(tkui_code_editor_find_previous(w, "^", TKUI_CODE_SEARCH_REGEX) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_editor_find(w, "\xcc\x81", 0) == 1);
    selected = tkui_code_document_selection(d, 0);
    CHECK(selected.anchor == 0 && selected.caret == 3);
    CHECK(tkui_code_editor_find_previous(w, "e", 0) == 1);
    selected = tkui_code_document_selection(d, 0);
    CHECK(selected.anchor == 6 && selected.caret == 7);
    CHECK(tkui_code_editor_find(w, "(", TKUI_CODE_SEARCH_REGEX) == -1);
    CHECK(tkui_app_last_status(s->app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_find(w, "absent", 0) == 0);
    CHECK(tkui_app_last_status(s->app) == TKUI_OK);
    {
        const tkui_code_selection range = { 2, 6 };
        size_t count = 0;
        CHECK(tkui_set_text_utf8(w, "x\nx\nx\nx") == TKUI_OK);
        CHECK(tkui_code_editor_find_in_range(w, "^", TKUI_CODE_SEARCH_REGEX, &range, 0) == 1);
        CHECK(tkui_code_document_selection(d, 0).caret == 2);
        CHECK(tkui_code_editor_find_in_range(w, "^", TKUI_CODE_SEARCH_REGEX, &range, 1) == 1);
        CHECK(tkui_code_document_selection(d, 0).caret == 6);
        CHECK(tkui_code_editor_find_in_range(w, "x", 0, &range, 0) == 1);
        CHECK(tkui_code_document_selection(d, 0).anchor == 2);
        CHECK(tkui_code_editor_select_matches_in_range(w, "x", 0, &range, &count) == TKUI_OK);
        CHECK(count == 2 && tkui_code_document_selection(d, 1).anchor == 4);
        CHECK(tkui_code_editor_replace_all_in_range(w, "x", "yy", 0, &range, &count) == TKUI_OK);
        CHECK(count == 2);
        expect(w, "x\nyy\nyy\nx");
        CHECK(tkui_code_editor_command(w, TKUI_CODE_UNDO, 0) == TKUI_OK);
        expect(w, "x\nx\nx\nx");
    }
}

/**
 * @brief Tests atomic change of own rules without losing selection and history.
 * @param s Scene with live editor, not NULL.
 * @return Returns nothing; errors are added to the total counter.
 */
static void editor_custom_rules(editor_scene *s)
{
    tkui_code_syntax_rule rule = {
        TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_KEYWORD, "two", NULL, 0, 0
    };
    tkui_widget *w = s->editor;
    tkui_code_syntax *saved;
    tkui_code_selection selection;
    uint64_t revision;
    CHECK(tkui_set_text_utf8(w, "one two") == TKUI_OK);
    {
        size_t replaced;
        CHECK(tkui_code_editor_replace_all(w, "one", "two", 0, &replaced) == TKUI_OK);
    }
    CHECK(tkui_code_editor_find(w, "two", 0) == 1);
    selection = tkui_code_document_selection(tkui_code_editor_document(w), 0);
    revision = tkui_code_document_revision(tkui_code_editor_document(w));
    CHECK(tkui_code_editor_set_syntax_rules(w, &rule, 1) == TKUI_OK);
    saved = w->code->syntax;
    CHECK(tkui_code_editor_set_syntax_rules(w, NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(w->code->syntax == saved);
    rule.start = "";
    CHECK(tkui_code_editor_set_syntax_rules(w, &rule, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(w->code->syntax == saved);
    CHECK(tkui_code_document_revision(tkui_code_editor_document(w)) == revision);
    CHECK(tkui_code_document_selection(tkui_code_editor_document(w), 0).caret == selection.caret);
    CHECK(tkui_code_document_selection(tkui_code_editor_document(w), 0).anchor == selection.anchor);
    expect(w, "two two");
    /* When replacing the background parser, the old rules are released only after the stream is stopped. */
    CHECK(tkui_code_editor_set_parser(
              w, tkui_code_syntax_preset(TKUI_CODE_LANGUAGE_PYTHON), NULL) == TKUI_OK);
    CHECK(tkui_code_editor_set_syntax_rules(w, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_apply(w, undo, NULL) == TKUI_OK);
    expect(w, "one two");
    CHECK(tkui_code_editor_set_parser(w, NULL, NULL) == TKUI_OK);
}

/**
 * @brief Sets two directional selections to test independent scrolling.
 * @param document A changeable UI thread model, not NULL.
 * @param context The borrowed array is exactly two valid allocations, not NULL.
 * @return Status of the nuclear facility of emissions.
 */
static tkui_status reveal_selections(tkui_code_document *document, void *context)
{
    return tkui_code_document_set_selections(document, (const tkui_code_selection *)context, 2);
}

/**
 * @brief Checks display strategies, wrapping, UTF-8 boundaries, and rejects outdated requests.
 * @param s Live shown scene with event handler, not NULL; source text is replaced.
 * @return Returns nothing, checks for saved allocations, revisions, and history.
 */
static void editor_reveal_range(editor_scene *s)
{
    tkui_widget *w = s->editor;
    const tkui_code_document *document = tkui_code_editor_document(w);
    char source[8192];
    size_t i, used = 0, first, last, capacity, expected;
    int changes = s->changes, moved = s->moved;
    tkui_code_selection selections[2];
    tkui_code_text_edit edit = { 0, 1, "R" };
    tkui_code_annotation fold;
    tkui_pixel_rect anchor;
    uint64_t revision;
    uint64_t focused;
    for (i = 0; i < 80; ++i)
    {
        used += (size_t)snprintf(source + used,
                                 sizeof(source) - used,
                                 "row %02u abcdefghijklmnopqrstuvwxyz\r\n",
                                 (unsigned)i);
    }
    CHECK(tkui_set_text_utf8(w, source) == TKUI_OK);
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    selections[0].anchor = 5;
    selections[0].caret = 1;
    selections[1].anchor = tkui_code_document_line_start(document, 1) + 1;
    selections[1].caret = selections[1].anchor + 4;
    CHECK(tkui_code_editor_apply(w, reveal_selections, selections) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    frame(s);
    capacity = tkui_code_view_rows(w->code->view);
    CHECK(capacity > 3 && capacity < 30);
    revision = tkui_code_document_revision(document);
    focused = s->window->input.focused;
    changes = s->changes;
    moved = s->moved;

    first = tkui_code_document_line_start(document, 40);
    last = tkui_code_document_line_start(document, 42);
    CHECK(tkui_code_editor_reveal_range(w, 0, 0, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    CHECK(tkui_code_editor_reveal_range(w, first, last, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    CHECK(tkui_code_editor_reveal_range(w, last, first, TKUI_CODE_REVEAL_TOP) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_reveal_range(w, 0, SIZE_MAX, TKUI_CODE_REVEAL_TOP) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_reveal_range(w, 0, 0, (tkui_code_reveal_type)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(w->code->range_pending && w->code->reveal_first == first);
    frame(s);
    CHECK(w->code->first_line == 40 && !w->code->range_pending);
    CHECK(tkui_code_editor_anchor(w, first, &anchor));
    CHECK(tkui_code_editor_reveal_range(w, first, last, TKUI_CODE_REVEAL_DEFAULT) == TKUI_OK);
    frame(s);
    CHECK(w->code->first_line == 40);
    CHECK(tkui_code_editor_reveal_range(
              w, tkui_code_document_line_start(document, 38), first, TKUI_CODE_REVEAL_DEFAULT) ==
          TKUI_OK);
    frame(s);
    CHECK(w->code->first_line == 38);

    CHECK(tkui_code_editor_reveal_range(w, first, last, TKUI_CODE_REVEAL_CENTER) == TKUI_OK);
    frame(s);
    expected = 40 - (capacity - 2) / 2;
    CHECK(w->code->first_line == expected);
    CHECK(tkui_code_editor_reveal_range(w, first, last, TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE) ==
          TKUI_OK);
    frame(s);
    CHECK(w->code->first_line == expected);

    first = tkui_code_document_line_start(document, 60);
    last = tkui_code_document_line_start(document, 62);
    CHECK(tkui_code_editor_reveal_range(w, first, last, TKUI_CODE_REVEAL_DEFAULT) == TKUI_OK);
    frame(s);
    CHECK(w->code->first_line == 62 - capacity);
    CHECK(tkui_code_editor_anchor(w, first, &anchor));
    CHECK(tkui_code_editor_anchor(w, tkui_code_document_line_end(document, 61), &anchor));
    CHECK(tkui_code_editor_reveal_range(w, first, last, TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE) ==
          TKUI_OK);
    frame(s);
    CHECK(w->code->first_line == 62 - capacity);

    /* The front of the target is involved in the centering as one visible row. */
    fold.kind = TKUI_CODE_ANNOTATION_FOLD;
    fold.first = tkui_code_document_line_start(document, 5);
    fold.last = tkui_code_document_line_end(document, 15);
    fold.text = NULL;
    fold.collapsed = 1;
    CHECK(tkui_code_editor_set_annotations(w, &fold, 1) == TKUI_OK);
    first = tkui_code_document_line_start(document, 20);
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_CENTER) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_code_reveal_range(w->code) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(w->code->range_pending);
    frame(s);
    expected = 10 > (capacity - 1) / 2 ? 10 - (capacity - 1) / 2 : 0;
    if (expected > 5)
    {
        expected += 10;
    }
    CHECK(w->code->first_line == expected);
    CHECK(w->code->annotations[0].collapsed);
    first = tkui_code_document_line_start(document, 10);
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    frame(s);
    CHECK(!w->code->annotations[0].collapsed && w->code->first_line == 10);
    CHECK(tkui_code_editor_anchor(w, first, &anchor));
    CHECK(tkui_code_editor_reveal_range(
              w, first, tkui_code_document_line_end(document, 75), TKUI_CODE_REVEAL_CENTER) ==
          TKUI_OK);
    frame(s);
    CHECK(w->code->first_line == 10);

    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(s->window->input.focused == focused);
    CHECK(tkui_code_document_selection_count(document) == 2);
    for (i = 0; i < 2; ++i)
    {
        tkui_code_selection current = tkui_code_document_selection(document, i);
        CHECK(current.anchor == selections[i].anchor && current.caret == selections[i].caret);
    }
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    CHECK(tkui_code_editor_scroll(w, 0, 0) == TKUI_OK && !w->code->range_pending);
    tkui_set_visible(w, 0);
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    frame(s);
    CHECK(w->code->range_pending);
    tkui_set_visible(w, 1);
    frame(s);
    CHECK(!w->code->range_pending && w->code->first_line == 10);

    /* Edit and re-select cancels the request in the coordinates of the previous model. */
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    CHECK(tkui_code_editor_apply(w, home, NULL) == TKUI_OK && !w->code->range_pending);
    CHECK(tkui_code_editor_apply(w, undo, NULL) == TKUI_OK);
    CHECK(tkui_code_document_read(document, 0, source, 1) == 1 && source[0] == 'r');
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_TOP) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "e\xcc\x81\r\n\xd0\xaf\tend") == TKUI_OK);
    CHECK(!w->code->range_pending);
    CHECK(tkui_code_editor_reveal_range(w, 1, 3, TKUI_CODE_REVEAL_DEFAULT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_reveal_range(w, 4, 5, TKUI_CODE_REVEAL_DEFAULT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_reveal_range(w, 5, 6, TKUI_CODE_REVEAL_DEFAULT) == TKUI_ERROR_ARGUMENT);
    first = tkui_code_document_length(document);
    CHECK(tkui_code_editor_reveal_range(w, first, first, TKUI_CODE_REVEAL_CENTER) == TKUI_OK);
    frame(s);
    CHECK(tkui_code_editor_anchor(w, first, &anchor));
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Compares the UTF-8 of the buffer with the system conversion of LF to CRLF.
 * @param expected Expected text with a terminating NUL, not NULL.
 * @return Returns nothing; records a read error or text mismatch.
 */
static void expect_clipboard(const char *expected)
{
    char *text = SDL_GetClipboardText();
    const char *actual = text, *wanted = expected;
    int matches = text != NULL;
    if (text)
    {
        /* Windows adds CR to LF when writing text to the system clipboard. */
        while (*actual && *wanted)
        {
            if (actual[0] == '\r' && actual[1] == '\n')
            {
                ++actual;
            }
            if (wanted[0] == '\r' && wanted[1] == '\n')
            {
                ++wanted;
            }
            if (*actual != *wanted)
            {
                break;
            }
            ++actual;
            ++wanted;
        }
        matches = !*actual && !*wanted;
    }
    if (text && !matches)
    {
        fprintf(stderr,
                "Clipboard: expected %zu bytes [%s], received %zu bytes [%s]\n",
                strlen(expected),
                expected,
                strlen(text),
                text);
    }
    CHECK(matches);
    SDL_free(text);
}

/**
 * @brief Tests copying and cutting strings through real keyboard events.
 * @param s Live shown scene with native ID, not NULL; ownership is retained.
 * @return Returns nothing; checks buffer, carts, read-only and general undo/redo.
 */
static void editor_line_clipboard(editor_scene *s)
{
    tkui_widget *w = s->editor;
    tkui_code_document *d = w->code->document;
    tkui_code_selection carets[] = { { 1, 1 }, { 2, 2 }, { 7, 7 } };
    tkui_code_selection mixed[] = { { 3, 0 }, { 7, 7 } };

    const struct
    {
        const char *text, *copied, *remaining;
        size_t caret;
    } lines[] = { { "猫\r\nёж", "ёж\n", "猫", strlen("猫\r\nё") },
                  { "a\r\n\r\nb", "\r\n", "a\r\nb", 3 },
                  { "a\r\n", "\n", "a", 3 } };

    size_t i;
    uint64_t revision, selection_revision;
    int changes = s->changes, moved = s->moved;
    tkui_focus(w);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo\r\nlast") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, carets, 3) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_C, SDL_KMOD_CTRL);
    expect_clipboard("one\r\ntwo\r\n");
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_X, SDL_KMOD_CTRL);
    expect_clipboard("one\r\ntwo\r\n");
    expect(w, "last");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
    expect(w, "one\r\ntwo\r\nlast");
    CHECK(tkui_code_document_selection_count(d) == 3);
    CHECK(tkui_code_document_selection(d, 2).caret == 7);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Y, SDL_KMOD_CTRL);
    expect(w, "last");

    /* The last line without EOL and the blank document are copied as a separate line. */
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_C, SDL_KMOD_CTRL);
    expect_clipboard("last\n");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_X, SDL_KMOD_CTRL);
    expect(w, "");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_C, SDL_KMOD_CTRL);
    expect_clipboard("\n");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
    expect(w, "last");

    /* Cutting out empty and last lines preserves CRLF and Unicode correctness. */
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i)
    {
        tkui_code_selection selection = { lines[i].caret, lines[i].caret };
        CHECK(tkui_set_text_utf8(w, lines[i].text) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_X, SDL_KMOD_CTRL);
        expect_clipboard(lines[i].copied);
        expect(w, lines[i].remaining);
        input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
        expect(w, lines[i].text);
        CHECK(tkui_code_document_selection(d, 0).caret == lines[i].caret);
    }

    /* Non-empty selections retain the previous semantics: an empty cart is ignored. */
    CHECK(tkui_set_text_utf8(w, "one\ntwo") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, mixed, 2) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_C, SDL_KMOD_CTRL);
    expect_clipboard("one");
    CHECK(tkui_code_document_command(d, TKUI_CODE_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_C, SDL_KMOD_CTRL);
    expect_clipboard("one\ntwo\n");
    CHECK(SDL_SetClipboardText("protected"));
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_X, SDL_KMOD_CTRL);
    expect_clipboard("protected");
    expect(w, "one\ntwo");
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Tests the insertion of multiple lines from the system clipboard using Ctrl+V.
 * @param s Live shown scene with native ID, not NULL; ownership is retained.
 * @return It returns nothing; it records events, modes, read-only, and undo.
 */
static void editor_paste_spread(editor_scene *s)
{
    tkui_widget *w = s->editor;
    tkui_code_document *d = w->code->document;
    const tkui_code_selection carets[] = { { 1, 1 }, { 8, 5 } };
    int changes = s->changes, moved = s->moved;
    int after_load;
    char *saved = SDL_GetClipboardText();
    tkui_focus(w);
    CHECK(tkui_set_text_utf8(w, "abc\r\nxyz") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, carets, 2) == TKUI_OK);
    CHECK(tkui_code_editor_get_paste_spread(w));
    CHECK(SDL_SetClipboardText("Ж\r\n😀\r\n"));
    after_load = s->changes;
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_V, SDL_KMOD_CTRL);
    expect(w, "aЖbc\r\n😀");
    CHECK(s->changes == after_load + 1);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
    expect(w, "abc\r\nxyz");
    CHECK(tkui_code_document_selection(d, 1).anchor == 8);
    CHECK(tkui_code_document_selection(d, 1).caret == 5);
    CHECK(tkui_code_editor_set_paste_spread(w, 0) == TKUI_OK);
    CHECK(!tkui_code_editor_get_paste_spread(w));
    CHECK(SDL_SetClipboardText("1\r\n2"));
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_V, SDL_KMOD_CTRL);
    expect(w, "a1\r\n2bc\r\n1\r\n2");
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_V, SDL_KMOD_CTRL);
    expect(w, "a1\r\n2bc\r\n1\r\n2");
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_paste_spread(w, 1) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    if (saved)
    {
        CHECK(SDL_SetClipboardText(saved));
        SDL_free(saved);
    }
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Tests smart Home and Shift+Home via SDL in normal and read-only modes.
 * @param s Live shown scene with native ID, not NULL; ownership is retained.
 * @return Returns nothing; checks for anchor, text, and no change events.
 */
static void editor_smart_home(editor_scene *s)
{
    tkui_widget *w = s->editor;
    tkui_code_document *d = w->code->document;
    tkui_code_selection selection = { 7, 7 };
    int changes = s->changes, moved = s->moved;
    int after_load;
    uint64_t revision;
    tkui_focus(w);
    CHECK(tkui_set_text_utf8(w, "  hello") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    after_load = s->changes;
    revision = tkui_code_document_revision(d);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_HOME, 0);
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 0).anchor == 2);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_HOME, SDL_KMOD_SHIFT);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_selection(d, 0).anchor == 2);
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_HOME, SDL_KMOD_SHIFT);
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 0).anchor == 2);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_HOME, SDL_KMOD_CTRL);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(s->changes == after_load);
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Checks read-only with real SDL events, IMEs, and software updates.
 * @param s A live shown scene with native ID and event handler, not NULL.
 * @return Returns nothing, checks text, history, clipboard, focus and resumes input.
 */
static void editor_read_only(editor_scene *s)
{
    static const struct
    {
        SDL_Keycode key;
        SDL_Keymod modifiers;
    } blocked[] = { { SDLK_BACKSPACE, 0 },
                    { SDLK_DELETE, 0 },
                    { SDLK_BACKSPACE, SDL_KMOD_CTRL },
                    { SDLK_DELETE, SDL_KMOD_CTRL },
                    { SDLK_K, SDL_KMOD_CTRL | SDL_KMOD_SHIFT },
                    { SDLK_RETURN, 0 },
                    { SDLK_Z, SDL_KMOD_CTRL },
                    { SDLK_Z, SDL_KMOD_CTRL | SDL_KMOD_SHIFT },
                    { SDLK_Y, SDL_KMOD_CTRL },
                    { SDLK_X, SDL_KMOD_CTRL },
                    { SDLK_V, SDL_KMOD_CTRL },
                    { SDLK_SLASH, SDL_KMOD_CTRL },
                    { SDLK_SLASH, SDL_KMOD_CTRL | SDL_KMOD_SHIFT },
                    { SDLK_H, SDL_KMOD_CTRL },
                    { SDLK_SPACE, SDL_KMOD_CTRL },
                    { SDLK_F6, 0 },
                    { SDLK_F7, 0 } };

    const tkui_code_binding bindings[] = { { TKUI_CODE_KEY_F6, 0, TKUI_CODE_NEWLINE, 0 },
                                           { TKUI_CODE_KEY_F7, 0, TKUI_CODE_ACTION_PASTE, 0 } };
    tkui_widget *w = s->editor;
    tkui_code_text_edit edit = { 0, 1, "A" };
    const tkui_code_document *document = tkui_code_editor_document(w);
    tkui_code_diagnostic diagnostic = {
        1, 3, TKUI_CODE_DIAGNOSTIC_WARNING, "Read-only diagnostic", NULL, NULL
    };
    SDL_Event focus = { 0 };
    char *clipboard;
    size_t i, replaced;
    uint64_t revision, selection_revision;
    int initial_changes = s->changes, initial_moved = s->moved;
    int initial_saves = s->saves, initial_searches = s->searches;
    int initial_replaces = s->replaces, initial_completes = s->completes;
    int changes, moved;
    CHECK(tkui_code_editor_set_read_only(NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_editor_set_read_only(s->window, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_code_editor_get_read_only(s->window));
    CHECK(tkui_app_last_status(s->app) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_code_editor_get_read_only(w));
    CHECK(tkui_set_text_utf8(w, "abc") == TKUI_OK);
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    revision = tkui_code_document_revision(document);
    selection_revision = tkui_code_document_selection_revision(document);
    CHECK(tkui_code_editor_set_diagnostics(w, &diagnostic, 1, revision) == TKUI_OK);
    changes = s->changes;
    moved = s->moved;
    focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    focus.window.windowID = s->native;
    CHECK(SDL_PushEvent(&focus));
    frame(s);
    tkui_focus(w);
    frame(s);
    CHECK(tkui_sdl_edit_session_active(w->code->session));
    input(s, SDL_EVENT_TEXT_EDITING, "ко", 0, 0);
    CHECK(w->code->preedit && *w->code->preedit);
    CHECK(tkui_code_editor_set_read_only(w, -1) == TKUI_OK);
    CHECK(tkui_code_editor_get_read_only(w) == 1);
    CHECK(!w->code->preedit && !tkui_sdl_edit_session_active(w->code->session));
    CHECK(tkui_has_focus(w) && tkui_get_enabled(w));
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_document_selection_revision(document) == selection_revision);
    CHECK(s->changes == changes && s->moved == moved);
    CHECK(SDL_SetClipboardText("readonly clipboard"));
    CHECK(tkui_code_editor_set_keymap(w, bindings, 2) == TKUI_OK);
    input(s, SDL_EVENT_TEXT_INPUT, "猫", 0, 0);
    input(s, SDL_EVENT_TEXT_EDITING, "ко", 0, 0);
    for (i = 0; i < sizeof(blocked) / sizeof(blocked[0]); ++i)
    {
        input(s, SDL_EVENT_KEY_DOWN, NULL, blocked[i].key, blocked[i].modifiers);
    }
    expect(w, "Abc");
    CHECK(!w->code->preedit && !tkui_sdl_edit_session_active(w->code->session));
    CHECK(tkui_code_document_revision(document) == revision && s->changes == changes);
    CHECK(s->replaces == initial_replaces && s->completes == initial_completes);
    clipboard = SDL_GetClipboardText();
    CHECK(clipboard && strcmp(clipboard, "readonly clipboard") == 0);
    SDL_free(clipboard);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_A, SDL_KMOD_CTRL);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_C, SDL_KMOD_CTRL);
    clipboard = SDL_GetClipboardText();
    CHECK(clipboard && strcmp(clipboard, "Abc") == 0);
    SDL_free(clipboard);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_RIGHT, 0);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_LEFT, SDL_KMOD_SHIFT);
    CHECK(tkui_code_document_selection(document, 0).anchor == 3);
    CHECK(tkui_code_document_selection(document, 0).caret == 2);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F, SDL_KMOD_CTRL);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_S, SDL_KMOD_CTRL);
    CHECK(s->searches == initial_searches + 1 && s->saves == initial_saves + 1);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F8, 0);
    CHECK(tkui_code_document_selection(document, 0).caret == 1);
    CHECK(tkui_code_document_selection(document, 0).anchor == 3);
    CHECK(tkui_code_editor_find(w, "bc", 0) == 1);
    /* The history was not changed from the locked keys; the application can still apply it. */
    CHECK(tkui_code_editor_apply(w, undo, NULL) == TKUI_OK);
    expect(w, "abc");
    CHECK(tkui_code_editor_get_read_only(w));
    CHECK(tkui_code_editor_apply_edits(w, &edit, 1, 0) == TKUI_OK);
    CHECK(tkui_code_editor_replace_all(w, "A", "X", 0, &replaced) == TKUI_OK && replaced == 1);
    expect(w, "Xbc");
    CHECK(tkui_set_text_utf8(w, "host") == TKUI_OK);
    CHECK(tkui_code_editor_get_read_only(w));
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    CHECK(!tkui_code_editor_get_read_only(w));
    CHECK(tkui_sdl_edit_session_active(w->code->session));
    input(s, SDL_EVENT_TEXT_INPUT, "!", 0, 0);
    expect(w, "!host");
    CHECK(tkui_code_editor_set_keymap(w, NULL, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = initial_changes;
    s->moved = initial_moved;
    s->saves = initial_saves;
    s->searches = initial_searches;
    s->replaces = initial_replaces;
    s->completes = initial_completes;
}

/**
 * @brief Checks IME filtering, Unicode input, search, history, and notifications.
 * @param s The state of the displayed window, not NULL.
 * @return Returns nothing; at the end closes the window from the change handler.
 */
static void editing(editor_scene *s)
{
    tkui_widget *w = s->editor;
    tkui_code_binding save = { TKUI_CODE_KEY_F2, 0, TKUI_CODE_ACTION_SAVE, 0 };
    tkui_code_annotation a = { TKUI_CODE_ANNOTATION_WARNING, 5, 9, NULL, 0 };
    const tkui_code_annotation *annotations;
    tkui_pixel_rect anchor;
    size_t count = 0;
    SDL_Event focus = { 0 };
    focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    focus.window.windowID = s->native;
    CHECK(SDL_PushEvent(&focus));
    frame(s);
    tkui_focus(w);
    frame(s);
    CHECK(tkui_code_editor_anchor(w, 0, &anchor) && anchor.height > 0);
    CHECK(tkui_code_editor_set_annotations(w, &a, 1) == TKUI_OK);
    input(s, SDL_EVENT_TEXT_EDITING, "ко", 0, 0);
    expect(w, "one\r\ntwo!");
    input(s, SDL_EVENT_TEXT_INPUT, "猫", 0, 0);
    expect(w, "猫one\r\ntwo!");
    annotations = tkui_code_editor_annotations(w, &count);
    CHECK(annotations && count == 1 && annotations[0].first == 8);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_RETURN, 0);
    expect(w, "猫\r\none\r\ntwo!");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
    expect(w, "猫one\r\ntwo!");
    CHECK(tkui_code_editor_find(w, "t.o", TKUI_CODE_SEARCH_REGEX) == 1);
    CHECK(tkui_code_editor_replace_all(w, "[oe]", "_", TKUI_CODE_SEARCH_REGEX, &count) == TKUI_OK);
    CHECK(count == 3);
    expect(w, "猫_n_\r\ntw_!");
    CHECK(tkui_code_editor_apply(w, home, NULL) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(w, &save, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F2, 0);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F, SDL_KMOD_CTRL);
    CHECK(s->saves == 1 && s->searches == 1 && s->moved && s->changes >= 3);
    /* The new upload will drop the composition and end tag of the previous file. */
    a.kind = TKUI_CODE_ANNOTATION_BREAKPOINT;
    a.first = a.last = tkui_code_document_length(tkui_code_editor_document(w));
    CHECK(tkui_code_editor_set_annotations(w, &a, 1) == TKUI_OK);
    input(s, SDL_EVENT_TEXT_EDITING, "ко", 0, 0);
    CHECK(tkui_set_text(w, L"next") == TKUI_OK);
    CHECK(!tkui_code_editor_annotations(w, &count) && count == 0);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_RETURN, 0);
    expect(w, "\nnext");
    s->close_on_change = 1;
    input(s, SDL_EVENT_TEXT_INPUT, "!", 0, 0);
}

/**
 * @brief Checks for real combinations of deletions, application commands, read-only and annotations.
 * @param s Live shown scene with editor focus, not NULL; text is replaced.
 * @return Returns nothing, checks events, history, and user binding.
 */
static void editor_delete_commands(editor_scene *s)
{
    tkui_widget *w = s->editor;
    const tkui_code_document *document = tkui_code_editor_document(w);
    const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_DELETE_LINES, 0 };
    tkui_code_annotation fold = { TKUI_CODE_ANNOTATION_FOLD, 0, 13, NULL, 1 };
    int initial_changes = s->changes, initial_moved = s->moved;
    int changes;
    uint64_t revision;
    CHECK(tkui_set_text_utf8(w, "one two\r\nthree four") == TKUI_OK);
    CHECK(tkui_code_editor_command(NULL, TKUI_CODE_DELETE_LINES, 0) == TKUI_ERROR_ARGUMENT);
    revision = tkui_code_document_revision(document);
    CHECK(tkui_code_editor_command(w, (tkui_code_command)1000, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_revision(document) == revision);
    changes = s->changes;
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_DELETE, SDL_KMOD_CTRL);
    expect(w, "two\r\nthree four");
    CHECK(s->changes == changes + 1);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
    expect(w, "one two\r\nthree four");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_END, SDL_KMOD_CTRL);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_BACKSPACE, SDL_KMOD_CTRL);
    expect(w, "one two\r\nthree ");
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_K, SDL_KMOD_CTRL | SDL_KMOD_SHIFT);
    expect(w, "one two");
    CHECK(tkui_code_editor_command(w, TKUI_CODE_UNDO, 0) == TKUI_OK);
    expect(w, "one two\r\nthree ");
    CHECK(tkui_code_editor_command(w, TKUI_CODE_UNDO, 0) == TKUI_OK);
    expect(w, "one two\r\nthree four");

    /* Collapsed lines are not deleted with the visible header without explicit selection. */
    CHECK(tkui_set_text_utf8(w, "one\ntwo\nthree") == TKUI_OK);
    CHECK(tkui_code_editor_set_annotations(w, &fold, 1) == TKUI_OK);
    frame(s);
    CHECK(w->code->annotations[0].collapsed);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_K, SDL_KMOD_CTRL | SDL_KMOD_SHIFT);
    expect(w, "two\nthree");
    CHECK(tkui_code_editor_set_keymap(w, &binding, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    revision = tkui_code_document_revision(document);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F6, 0);
    expect(w, "two\nthree");
    CHECK(tkui_code_document_revision(document) == revision);
    /* The application API retains the right to modify the document even in view mode. */
    CHECK(tkui_code_editor_command(w, TKUI_CODE_DELETE_LINES, 0) == TKUI_OK);
    expect(w, "three");
    CHECK(tkui_code_editor_command(w, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F6, 0);
    expect(w, "three");
    CHECK(tkui_code_editor_set_keymap(w, NULL, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = initial_changes;
    s->moved = initial_moved;
}

/**
 * @brief Checks multi-select with real SDL keys, unwrap and general undo.
 * @param s Live shown scene with editor focus, not NULL; text is temporarily replaced.
 * @return Returns nothing, checks events, is read-only, and displays the added match.
 */
static void editor_occurrences(editor_scene *s)
{
    tkui_widget *w = s->editor;
    const tkui_code_document *document = tkui_code_editor_document(w);
    tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0 };
    tkui_code_annotation fold = { TKUI_CODE_ANNOTATION_FOLD, 0, 0, NULL, 1 };
    char source[512], restored[512];
    size_t i, used = 3, target;
    int changes = s->changes, moved = s->moved;
    int before_changes;
    uint64_t revision;
    tkui_pixel_rect anchor;
    memcpy(source, "foo", 3);
    for (i = 0; i < 40; ++i)
    {
        memcpy(source + used, "\nline", 5);
        used += 5;
    }
    memcpy(source + used, "\nfoo\nfoo", 9);
    CHECK(tkui_set_text_utf8(w, source) == TKUI_OK);
    fold.first = tkui_code_document_line_start(document, 39);
    fold.last = tkui_code_document_line_end(document, 42);
    CHECK(tkui_code_editor_set_annotations(w, &fold, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    revision = tkui_code_document_revision(document);
    before_changes = s->changes;
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_D, SDL_KMOD_CTRL);
    CHECK(tkui_code_document_selection_count(document) == 1);
    CHECK(tkui_code_document_selection(document, 0).caret == 3);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_D, SDL_KMOD_CTRL);
    CHECK(tkui_code_document_selection_count(document) == 2);
    CHECK(!w->code->annotations[0].collapsed);
    target = tkui_code_document_selection(document, 1).caret;
    CHECK(tkui_code_document_line_at(document, target) == 41);
    CHECK(w->code->first_line > 0);
    CHECK(tkui_code_editor_anchor(w, target, &anchor));
    CHECK(s->changes == before_changes && tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    input(s, SDL_EVENT_TEXT_INPUT, "X", 0, 0);
    CHECK(tkui_code_document_length(document) == strlen(source) - 4);
    CHECK(s->changes == before_changes + 1);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_Z, SDL_KMOD_CTRL);
    CHECK(tkui_get_text_utf8(w, restored, sizeof(restored)) == strlen(source) + 1);
    CHECK(strcmp(restored, source) == 0);
    CHECK(tkui_code_document_selection_count(document) == 2);
    CHECK(tkui_code_editor_set_read_only(w, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_L, SDL_KMOD_CTRL | SDL_KMOD_SHIFT);
    CHECK(tkui_code_document_selection_count(document) == 3);
    CHECK(tkui_code_editor_set_keymap(w, &binding, 1) == TKUI_OK);
    CHECK(tkui_code_editor_command(w, TKUI_CODE_DOC_HOME, 0) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F6, 0);
    CHECK(tkui_code_document_selection_count(document) == 3);
    CHECK(tkui_code_editor_set_keymap(w, NULL, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(w, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
    s->changes = changes;
    s->moved = moved;
}

/**
 * @brief Checks the end number of the application commands and delivers to read-only without editing.
 * @param s Live shown scene with editor focus, not NULL.
 * @return Returns nothing, checks events, audits, and rejects a bad binding.
 */
static void editor_host_commands(editor_scene *s)
{
    tkui_code_binding binding = { TKUI_CODE_KEY_F9, 0, TKUI_CODE_ACTION_CUSTOM_LAST, 0 };
    const tkui_code_document *document = tkui_code_editor_document(s->editor);
    uint64_t revision = tkui_code_document_revision(document);
    int received = s->host_commands;
    CHECK(tkui_code_editor_set_keymap(s->editor, &binding, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F9, 0);
    CHECK(s->host_commands == received + 1 && s->last_command == TKUI_CODE_ACTION_CUSTOM_LAST);
    binding.command = TKUI_CODE_ACTION_CUSTOM_LAST + 1;
    CHECK(tkui_code_editor_set_keymap(s->editor, &binding, 1) == TKUI_ERROR_ARGUMENT);
    binding.command = TKUI_CODE_ACTION_CUSTOM_FIRST;
    CHECK(tkui_code_editor_set_keymap(s->editor, &binding, 1) == TKUI_OK);
    CHECK(tkui_code_editor_set_read_only(s->editor, 1) == TKUI_OK);
    input(s, SDL_EVENT_KEY_DOWN, NULL, SDLK_F9, 0);
    CHECK(s->host_commands == received + 2 && s->last_command == TKUI_CODE_ACTION_CUSTOM_FIRST);
    CHECK(tkui_code_document_revision(document) == revision);
    CHECK(tkui_code_editor_set_read_only(s->editor, 0) == TKUI_OK);
    CHECK(tkui_code_editor_set_keymap(s->editor, NULL, 0) == TKUI_OK);
}

/**
 * @brief Compares the cart coordinates after four narrow and four wide letters.
 * @param editor The editor shown with two lines "iiii" and "WWWW" is not NULL.
 * @param monospace A non-zero value expects columns to match on both rows.
 * @return Returns nothing; checks the physical coordinates of the actual widget.
 */
static void check_font_columns(tkui_widget *editor, int monospace)
{
    tkui_pixel_rect narrow, wide;
    if (!tkui_code_editor_anchor(editor, 4, &narrow) || !tkui_code_editor_anchor(editor, 9, &wide))
    {
        CHECK(0);
        return;
    }
    CHECK(wide.y > narrow.y);
    CHECK(monospace ? narrow.x == wide.x : narrow.x < wide.x);
}

/**
 * @brief Checks the system editor font selection, explicit family and high contrast.
 * @param s Scene with an empty window created and a system font directory, not NULL.
 * @return Returns nothing; checks columns after each style change.
 */
static void editor_fonts(editor_scene *s)
{
    tkui_style style = { 0 };
    tkui_layout layout = { 0 };
    tkui_theme theme = tkui_app_theme(s->app);
    memcpy(theme.font_family, L"sans-serif", sizeof(L"sans-serif"));
    CHECK(tkui_app_set_theme(s->app, &theme) == TKUI_OK);
    s->app->state.high_contrast = 0;
    s->editor = tkui_code_editor_utf8(s->window, "iiii\nWWWW");
    CHECK(s->editor);
    layout.width = TKUI_FILL;
    layout.height = TKUI_FILL;
    CHECK(tkui_set_layout(s->editor, &layout) == TKUI_OK);
    tkui_window_show(s->window);
    frame(s);
    check_font_columns(s->editor, 1);

    style.override_mask = TKUI_STYLE_FONT_FAMILY;
    memcpy(style.font_family, L"sans-serif", sizeof(L"sans-serif"));
    CHECK(tkui_set_style(s->editor, &style) == TKUI_OK);
    check_font_columns(s->editor, 0);
    /* An empty family with a bit set inherits the proportional font of the theme. */
    style.font_family[0] = 0;
    CHECK(tkui_set_style(s->editor, &style) == TKUI_OK);
    check_font_columns(s->editor, 0);
    style.override_mask = 0;
    CHECK(tkui_set_style(s->editor, &style) == TKUI_OK);
    check_font_columns(s->editor, 1);

    /* System mode overrides both the default fixed-width font and the explicit style. */
    s->app->state.high_contrast = 1;
    check_font_columns(s->editor, 0);
    style.override_mask = TKUI_STYLE_FONT_FAMILY;
    memcpy(style.font_family, L"monospace", sizeof(L"monospace"));
    CHECK(tkui_set_style(s->editor, &style) == TKUI_OK);
    check_font_columns(s->editor, 0);
}

/**
 * @brief Tests the display of the position after changing the geometry, font, DPI and virtual string.
 * @param s Live shown scene with editor; source text and style are replaced, not NULL.
 * @return Returns nothing, checks the binding of the beginning of the range in the compact component.
 */
static void editor_reveal_metrics(editor_scene *s)
{
    tkui_style style = { 0 };
    tkui_layout layout = { 0 };
    tkui_code_annotation lens = { TKUI_CODE_ANNOTATION_LENS, 0, 0, "CodeLens", 0 };
    char source[128];
    size_t i;
    tkui_pixel_rect anchor;
    float saved_scale = s->window->size.display_scale;
    s->app->state.high_contrast = 0;
    memset(source, 'W', sizeof(source) - 1);
    source[0] = '\t';
    source[sizeof(source) - 1] = 0;
    CHECK(tkui_set_text_utf8(s->editor, source) == TKUI_OK);
    CHECK(tkui_code_editor_set_annotations(s->editor, &lens, 1) == TKUI_OK);
    layout.width = 190;
    layout.height = 100;
    CHECK(tkui_set_layout(s->editor, &layout) == TKUI_OK);
    frame(s);
    style.override_mask = TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.padding = 3;
    for (i = 0; i < 2; ++i)
    {
        style.font_size = i ? 22 : 14;
        memcpy(style.font_family,
               i ? L"sans-serif" : L"monospace",
               i ? sizeof(L"sans-serif") : sizeof(L"monospace"));
        CHECK(tkui_set_style(s->editor, &style) == TKUI_OK);
        s->window->size.display_scale = i ? 1.5f : 1.0f;
        /* The pre-frame request should take into account the new metrics, not the capacity of the old image. */
        CHECK(tkui_code_editor_reveal_range(s->editor, 105, 107, TKUI_CODE_REVEAL_CENTER) ==
              TKUI_OK);
        CHECK(tkui_code_editor_anchor(s->editor, 105, &anchor));
        CHECK(anchor.width > 0 && anchor.height > 0);
        CHECK(tkui_code_document_selection(s->editor->code->document, 0).caret == 0);
    }
    s->window->size.display_scale = saved_scale;
}

/**
 * @brief Delays C++ parsing with an atomic flag to check the intermediate frame.
 * @param user Borrowed atomic flag for pause before parser replacement; not NULL.
 * @param text UTF-8 snapshot with zero, not NULL.
 * @param length Size of the image without zero in bytes.
 * @param edit Edit the previous snapshot or NULL for full analysis.
 * @param emit Token receiver, not NULL.
 * @param sink Borrowing context of the receiver.
 * @return The result of the default C++ lexer after the test stream is resolved.
 */
static int gated_cpp(void *user,
                     const char *text,
                     size_t length,
                     const tkui_code_parse_edit *edit,
                     tkui_code_emit_fn emit,
                     void *sink)
{
    while (SDL_GetAtomicInt((SDL_AtomicInt *)user))
    {
        SDL_Delay(1);
    }
    return tkui_code_syntax_preset(TKUI_CODE_LANGUAGE_CPP)(NULL, text, length, edit, emit, sink);
}

/**
 * @brief Prepares the visible frame, waiting for backlighting if necessary.
 * @param s Live shown scene, not NULL.
 * @param wait A non-zero value expects a result within three seconds.
 * @return Does not return anything; verifies successful training.
 */
static void syntax_frame(editor_scene *s, int wait)
{
    Uint64 until = SDL_GetTicks() + 3000;
    do
    {
        uint64_t deadline = UINT64_MAX;
        CHECK(tkui_sdl_code_update(s->editor, s->window, SDL_GetTicks(), &deadline) == TKUI_OK);
        if (!wait || !s->editor->code->pending)
        {
            return;
        }
        SDL_Delay(1);
    }
    while (SDL_GetTicks() < until);
    CHECK(0);
}

/**
 * @brief Compares the real pixels of the separate diagnostics with the normal annotations.
 * @param s The live shown scene with the editor is 480 by 320 pixels, not NULL.
 * @return Returns nothing, checks presets, light/dark mode, disabled and high contrast.
 */
static void diagnostics_rendering(editor_scene *s)
{
    static uint32_t actual[480 * 320], expected[480 * 320];
    tkui_raster_surface image = { actual, 480, 320, 480, { 0, 0, 480, 320 }, 0xff000000u };
    tkui_code_diagnostic diagnostics[] = {
        { 0, 4, TKUI_CODE_DIAGNOSTIC_ERROR, "error", "test", "E1" },
        { 5, 11, TKUI_CODE_DIAGNOSTIC_WARNING, "warning", "test", "W1" }
    };
    tkui_code_annotation annotations[] = { { TKUI_CODE_ANNOTATION_BREAKPOINT, 0, 0, NULL, 0 },
                                           { TKUI_CODE_ANNOTATION_ERROR, 0, 4, NULL, 0 },
                                           { TKUI_CODE_ANNOTATION_WARNING, 5, 11, NULL, 0 } };
    tkui_widget *w = s->editor;
    tkui_code_theme palette = { 0 };
    int preset, mode, state;
    CHECK(tkui_set_text_utf8(w, "Ágj\nsecond\nthird") == TKUI_OK);
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = 0; mode < 2; ++mode)
        {
            tkui_theme theme;
            CHECK(tkui_theme_from_preset(&theme,
                                         (tkui_theme_preset)preset,
                                         mode ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                  TKUI_OK);
            CHECK(tkui_app_set_theme(s->app, &theme) == TKUI_OK);
            CHECK(tkui_code_theme_init(&palette, &theme, 0) == TKUI_OK);
            palette.error = 0xaa2244;
            palette.warning = 0x775500;
            for (state = 0; state < 4; ++state)
            {
                tkui_set_enabled(w, state != 1);
                s->app->state.high_contrast = state == 2;
                /* The explicit palette is also checked with the system priority high contrast. */
                CHECK(tkui_code_editor_set_theme(w, state >= 2 ? &palette : NULL) == TKUI_OK);
                CHECK(tkui_code_editor_set_annotations(w, annotations, 1) == TKUI_OK);
                CHECK(tkui_code_editor_set_diagnostics(w, diagnostics, 2, 0) == TKUI_OK);
                syntax_frame(s, 1);
                tkui_code_view_set_caret_visible(w->code->view, 0);
                memset(actual, 0, sizeof(actual));
                image.pixels = actual;
                CHECK(tkui_code_view_draw(w->code->view, &image) == TKUI_OK);
                CHECK(tkui_code_editor_set_diagnostics(w, NULL, 0, 0) == TKUI_OK);
                CHECK(tkui_code_editor_set_annotations(w, annotations, 3) == TKUI_OK);
                syntax_frame(s, 1);
                tkui_code_view_set_caret_visible(w->code->view, 0);
                memset(expected, 0, sizeof(expected));
                image.pixels = expected;
                CHECK(tkui_code_view_draw(w->code->view, &image) == TKUI_OK);
                CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
            }
        }
    }
    s->app->state.high_contrast = 0;
    tkui_set_enabled(w, 1);
    CHECK(tkui_code_editor_set_theme(w, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
}

/**
 * @brief Compares the actual pixels of comments during input and after C++ parsing.
 * @param s The live shown scene with the editor is 480 by 320 pixels, not NULL.
 * @return Returns nothing; checks color, italic, and range shift without flicker.
 */
static void comment_highlight(editor_scene *s)
{
    static uint32_t pending[480 * 320], ready[480 * 320];
    tkui_raster_surface image = { pending, 480, 320, 480, { 0, 0, 480, 320 }, 0xff000000u };
    tkui_widget *w = s->editor;
    SDL_AtomicInt paused = { 0 };
    int mode;
    CHECK(tkui_code_editor_set_parser(w, gated_cpp, &paused) == TKUI_OK);
    for (mode = 0; mode < 2; ++mode)
    {
        tkui_theme theme;
        tkui_code_selection selection = { 0 };
        CHECK(tkui_theme_from_preset(
                  &theme, TKUI_THEME_BLUE, mode ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
              TKUI_OK);
        CHECK(tkui_app_set_theme(s->app, &theme) == TKUI_OK);
        CHECK(tkui_set_text_utf8(w, "// Ágj\n/* comment */\nint value;\n// tail") == TKUI_OK);
        syntax_frame(s, 1);
        CHECK(w->code->span_count >= 3);

        /* The workflow remains locked on all subsequent commits. */
        SDL_SetAtomicInt(&paused, 1);
        selection.anchor = selection.caret = 5;
        CHECK(tkui_code_document_set_selections(w->code->document, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_insert(w->code->document, "猫", 0) == TKUI_OK);
        tkui_sdl_code_changed(w, 0);
        syntax_frame(s, 0);
        CHECK(w->code->pending && w->code->span_count >= 3);
        CHECK(w->code->spans[0].kind == TKUI_CODE_TOKEN_COMMENT);
        CHECK(w->code->spans[0].end == strlen("// Á猫gj"));
        CHECK(w->code->spans[1].start == strlen("// Á猫gj\n"));

        /* A few corrections before publication: shift all tokens and insert at the end of the comment. */
        selection.anchor = selection.caret = 0;
        CHECK(tkui_code_document_set_selections(w->code->document, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_insert(w->code->document, " ", 0) == TKUI_OK);
        tkui_sdl_code_changed(w, 0);
        syntax_frame(s, 0);
        CHECK(w->code->spans[0].start == 1);
        selection.anchor = selection.caret = tkui_code_document_length(w->code->document);
        CHECK(tkui_code_document_set_selections(w->code->document, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_insert(w->code->document, "gj", 0) == TKUI_OK);
        tkui_sdl_code_changed(w, 0);
        syntax_frame(s, 0);
        CHECK(w->code->spans[w->code->span_count - 1].end ==
              tkui_code_document_length(w->code->document));
        CHECK(tkui_code_document_command(w->code->document, TKUI_CODE_BACKSPACE, 0) == TKUI_OK);
        tkui_sdl_code_changed(w, 0);
        syntax_frame(s, 0);
        CHECK(w->code->pending);
        tkui_code_view_set_caret_visible(w->code->view, 0);
        CHECK(tkui_code_view_draw(w->code->view, &image) == TKUI_OK);

        /* Only the last revision of the entire revision run is published. */
        SDL_SetAtomicInt(&paused, 0);
        syntax_frame(s, 1);
        tkui_code_view_set_caret_visible(w->code->view, 0);
        image.pixels = ready;
        CHECK(tkui_code_view_draw(w->code->view, &image) == TKUI_OK);
        CHECK(memcmp(pending, ready, sizeof(pending)) == 0);
        image.pixels = pending;
    }
    CHECK(tkui_code_editor_set_parser(w, NULL, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(w, "one\r\ntwo!") == TKUI_OK);
}

/**
 * @brief Tests the editor through the public interface, including the absence of leaks.
 * @param argc The number of command line arguments, including the program name.
 * @param argv Process arguments; --font-columns selects system families check.
 * @return 0 for success; 1 for breach of editor's contract.
 */
int main(int argc, char **argv)
{
    editor_scene s = { 0 };
    int test_fonts = argc == 2 && strcmp(argv[1], "--font-columns") == 0;
    const size_t length = 100000;
    char *large = test_fonts ? NULL : (char *)malloc(length + 1);
    SDL_Window **windows;
    int count;
    size_t live = tkui_test_live_allocations();
    s.app = tkui_app_create();
    s.window = tkui_window_create_utf8(s.app, "Code editor", 480, 320);
    CHECK(s.app && s.window && (large || test_fonts));
    if (test_fonts && s.window)
    {
        editor_fonts(&s);
        editor_reveal_metrics(&s);
    }
    else if (large && s.window)
    {
        memset(large, 'x', length);
        large[length] = 0;
        s.editor = tkui_code_editor_utf8(s.window, large);
        CHECK(s.editor && tkui_get_text_utf8(s.editor, NULL, 0) == length + 1);
        CHECK(tkui_get_text(s.editor, NULL, 0) == length + 1);
        search_boundaries(&s);
        editor_custom_rules(&s);
        CHECK(tkui_set_text_utf8(s.editor, "one\r\ntwo!") == TKUI_OK);
        CHECK(tkui_on_event_utf8(s.editor, receive, &s, NULL) == TKUI_OK);
        editor_batch_edits(&s);
        editor_language(&s);
        editor_token_styles(&s);
        editor_diagnostics(&s);
        diagnostic_lifetime(s.app);
        tkui_window_show(s.window);
        frame(&s);
        windows = SDL_GetWindows(&count);
        CHECK(windows && count == 1);
        if (windows && s.editor)
        {
            s.native = SDL_GetWindowID(windows[0]);
            CHECK(SDL_SyncWindow(windows[0]));
            comment_highlight(&s);
            diagnostics_rendering(&s);
            editor_reveal_range(&s);
            editor_read_only(&s);
            editor_line_clipboard(&s);
            editor_paste_spread(&s);
            editor_smart_home(&s);
            editor_delete_commands(&s);
            editor_occurrences(&s);
            editor_host_commands(&s);
            editing(&s);
        }
        SDL_free(windows);
    }
    free(large);
    tkui_app_destroy(s.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
