/** @file code_view_smoke.h @brief Tests the actions of the standalone editor showcase. */
#ifndef TACTIK_CODE_VIEW_SMOKE_H
#define TACTIK_CODE_VIEW_SMOKE_H

#include "../shared/sdl_smoke_surface.h"

/** @brief Frame check data borrowed by the handler only for the app_run time. */
typedef struct code_view_frame
{
    code_view_context *view;
    SDL_WindowID native;
    int checked;
    int success;
} code_view_frame;

/**
 * @brief Sends the same event to the handler as the example pane.
 * @param view A required built state of the UI thread.
 * @param id An existing panel item.
 * @param type Event type; additional fields are left null.
 * @return 1 for successful processing, 0 for error with a message in stderr.
 */
static int code_view_smoke_event(code_view_context *view, code_control id, tkui_event_type type)
{
    tkui_event_utf8 event = { 0 };
    event.source = view->controls[id];
    event.type = type;
    code_view_event(&event, view);
    if (view->status != TKUI_OK)
    {
        fprintf(stderr, "code_view: control %d, status %d\n", (int)id, (int)view->status);
        return 0;
    }
    return 1;
}

/**
 * @brief Compares the entire UTF-8 document with the sample, including the combination characters.
 * @param view A required editor state.
 * @param expected Expected UTF-8 string with zero, not NULL.
 * @return 1 for exact match, 0 for read error or difference.
 */
static int code_view_smoke_text(code_view_context *view, const char *expected)
{
    size_t bytes = tkui_get_text_utf8(view->controls[CODE_EDITOR], NULL, 0);
    char *text = bytes ? (char *)tkui_alloc(bytes) : NULL;
    int equal = text && tkui_get_text_utf8(view->controls[CODE_EDITOR], text, bytes) == bytes &&
                strcmp(text, expected) == 0;
    tkui_free(text);
    if (!equal)
    {
        fprintf(stderr, "code_view: unexpected document contents\n");
    }
    return equal;
}

/**
 * @brief Checks carts, navigation, duplicates and history via the dashboard.
 * @param view A mandatory displayed window; the application belongs to the calling code.
 * @return 0 for success, 1 for failure.
 */
static int code_view_smoke(code_view_context *view)
{
    tkui_widget *editor = view->controls[CODE_EDITOR];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    const tkui_code_annotation *annotations;
    size_t count;
    size_t diagnostic_count;
    size_t index;
    uint64_t revision;
    int preset;
    int mode;
    tkui_event_utf8 invalid = { 0 };
    if (!code_view_smoke_text(view, code_source))
    {
        return 1;
    }
    /* The switch also restricts the panel's own buttons, while retaining the original text. */
    revision = tkui_code_document_revision(document);
    tkui_set_checked(view->controls[CODE_READ_ONLY], 1);
    if (!code_view_smoke_event(view, CODE_READ_ONLY, TKUI_CHANGE) ||
        !tkui_code_editor_get_read_only(editor) || tkui_get_enabled(view->controls[CODE_REPLACE]) ||
        tkui_get_enabled(view->controls[CODE_ACCEPT]))
    {
        return 1;
    }
    view->action = CODE_COMMENT;
    code_view_execute(view);
    if (!code_view_smoke_event(view, CODE_REPLACE, TKUI_CLICK) ||
        tkui_code_document_revision(document) != revision ||
        !code_view_smoke_text(view, code_source))
    {
        return 1;
    }
    tkui_set_checked(view->controls[CODE_READ_ONLY], 0);
    if (!code_view_smoke_event(view, CODE_READ_ONLY, TKUI_CHANGE) ||
        tkui_code_editor_get_read_only(editor) || !tkui_get_enabled(view->controls[CODE_REPLACE]))
    {
        return 1;
    }
    /* New commands are selected from a list, not just a direct call to the model. */
    {
        static const struct
        {
            code_action action;
            tkui_code_command position;
            const char *expected;
        } cases[] = { { CODE_DELETE_WORD_LEFT, TKUI_CODE_DOC_END, "one two\n" },
                      { CODE_DELETE_WORD_RIGHT, TKUI_CODE_DOC_HOME, "two\nthree" },
                      { CODE_DELETE_LINES, TKUI_CODE_DOC_HOME, "three" },
                      { CODE_CURSOR_UNDO, TKUI_CODE_DOC_END, "one two\nthree" },
                      { CODE_SELECT_LINES, TKUI_CODE_DOC_HOME, "one two\nthree" },
                      { CODE_INSERT_LINE_BELOW, TKUI_CODE_DOC_HOME, "one two\n\nthree" },
                      { CODE_INSERT_LINE_ABOVE, TKUI_CODE_DOC_END, "one two\n\nthree" },
                      { CODE_JOIN_LINES, TKUI_CODE_DOC_HOME, "one two three" },
                      { CODE_CURSORS_AT_LINE_ENDS, TKUI_CODE_DOC_HOME, "one two\nthree" },
                      { CODE_MOVE_LINES_UP, TKUI_CODE_DOC_END, "three\none two" },
                      { CODE_MOVE_LINES_DOWN, TKUI_CODE_DOC_HOME, "three\none two" },
                      { CODE_COPY_LINES_UP, TKUI_CODE_DOC_END, "one two\nthree\nthree" },
                      { CODE_COPY_LINES_DOWN, TKUI_CODE_DOC_HOME, "one two\none two\nthree" },
                      { CODE_DELETE_TO_LINE_START, TKUI_CODE_DOC_END, "one two\n" },
                      { CODE_DELETE_TO_LINE_END, TKUI_CODE_DOC_HOME, "\nthree" },
                      { CODE_INSERT_FINAL_NEWLINE, TKUI_CODE_DOC_HOME, "one two\nthree\n" } };

        for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
        {
            if (tkui_set_text_utf8(editor, "one two\nthree") != TKUI_OK ||
                tkui_code_editor_command(editor, cases[index].position, 0) != TKUI_OK ||
                tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 cases[index].action) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                !code_view_smoke_text(view, cases[index].expected))
            {
                return 1;
            }
            if (cases[index].action == CODE_SELECT_LINES &&
                (tkui_code_document_selection(document, 0).anchor != 0 ||
                 tkui_code_document_selection(document, 0).caret != strlen("one two\n")))
            {
                return 1;
            }
            if (cases[index].action == CODE_CURSOR_UNDO &&
                tkui_code_document_selection(document, 0).caret != 0)
            {
                return 1;
            }
            if (cases[index].action == CODE_CURSORS_AT_LINE_ENDS &&
                (tkui_code_document_selection(document, 0).anchor != strlen("one two") ||
                 tkui_code_document_selection(document, 0).caret != strlen("one two")))
            {
                return 1;
            }
        }
        /* A separate sample tests the trimming of mixed translations through the list panel. */
        if (tkui_set_text_utf8(editor, "one\r\n\n") != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_TRIM_FINAL_NEWLINES) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            !code_view_smoke_text(view, "one\r\n"))
        {
            return 1;
        }
        /* Duplicate through the panel copies the row of an empty cart. */
        if (tkui_set_text_utf8(editor, "one\r\ntwo") != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_DUPLICATE_SELECTION) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            !code_view_smoke_text(view, "one\r\none\r\ntwo"))
        {
            return 1;
        }
        /* Both directions of adding carts are available from the actual list panel. */
        for (index = 0; index < 2; ++index)
        {
            if (tkui_set_text_utf8(editor, "abcd\nx\nabcd") != TKUI_OK ||
                tkui_code_editor_command(
                    editor, index ? TKUI_CODE_DOC_HOME : TKUI_CODE_DOC_END, 0) != TKUI_OK ||
                tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 index ? CODE_ADD_CURSOR_BELOW
                                                       : CODE_ADD_CURSOR_ABOVE) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                tkui_code_document_selection_count(document) != 3 ||
                tkui_code_document_selection(document, 0).caret != (index ? 0u : 4u) ||
                tkui_code_document_selection(document, 1).caret != (index ? 5u : 6u) ||
                tkui_code_document_selection(document, 2).caret != (index ? 7u : 11u) ||
                !code_view_smoke_text(view, "abcd\nx\nabcd"))
            {
                return 1;
            }
        }
        if (tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_REMOVE_SECONDARY_CURSORS) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            tkui_code_document_selection_count(document) != 1 ||
            tkui_code_document_selection(document, 0).caret != 0 ||
            !code_view_smoke_text(view, "abcd\nx\nabcd"))
        {
            return 1;
        }
        /* Replacement is available from the actual panel list and can be undone in one step. */
        if (tkui_set_text_utf8(editor, "ab😀") != TKUI_OK ||
            tkui_code_editor_command(editor, TKUI_CODE_DOC_END, 0) != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_TRANSPOSE_CHARACTERS) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            !code_view_smoke_text(view, "a😀b") ||
            tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
            !code_view_smoke_text(view, "ab😀"))
        {
            return 1;
        }
        /* Both bracket transition modes pass through the panel even before the backlight is ready. */
        for (index = 0; index < 2; ++index)
        {
            if (tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 index ? CODE_SELECT_TO_BRACKET
                                                       : CODE_GOTO_BRACKET) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) || view->status != TKUI_OK ||
                !code_view_smoke_text(view, "ab😀"))
            {
                return 1;
            }
        }
        /* The transition finds the next indent frame without collapse. */
        if (tkui_set_text_utf8(editor, "left:\n  x\nright:\n  y") != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION], CODE_GOTO_NEXT_FOLD) !=
                TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            tkui_code_document_selection(tkui_code_editor_document(editor), 0).caret != 10)
        {
            return 1;
        }
        /* Collapse of the remaining blocks leaves the block at the current cart open. */
        if (tkui_combo_box_set_current_index(view->controls[CODE_ACTION], CODE_FOLD_ALL_EXCEPT) !=
                TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK))
        {
            return 1;
        }
        annotations = tkui_code_editor_annotations(editor, &count);
        if (!annotations || count != 2 || !annotations[0].collapsed || annotations[1].collapsed)
        {
            return 1;
        }
        /* The binding can be switched from the command list and checked in the annotation collection. */
        if (tkui_set_text_utf8(editor, "{\nx\n}") != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_TOGGLE_CURRENT_FOLD) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK))
        {
            return 1;
        }
        annotations = tkui_code_editor_annotations(editor, &count);
        if (!annotations || count != 1 || !annotations[0].collapsed ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK))
        {
            return 1;
        }
        annotations = tkui_code_editor_annotations(editor, &count);
        if (!annotations || count != 1 || annotations[0].collapsed)
        {
            return 1;
        }
        /* Recursive commands from the list detect nested blocks by indentation. */
        if (tkui_set_text_utf8(editor, "outer:\n  inner:\n    x\nend") != TKUI_OK)
        {
            return 1;
        }
        for (index = 0; index < 2; ++index)
        {
            if (tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 index ? CODE_UNFOLD_RECURSIVELY
                                                       : CODE_FOLD_RECURSIVELY) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK))
            {
                return 1;
            }
            annotations = tkui_code_editor_annotations(editor, &count);
            if (!annotations || count != 2 || annotations[0].collapsed != !index ||
                annotations[1].collapsed != !index)
            {
                return 1;
            }
        }
        /* The level team leaves the first block with the main cart open. */
        if (tkui_set_text_utf8(editor, "left:\n  x\nright:\n  y") != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION], CODE_FOLD_LEVEL_1) !=
                TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK))
        {
            return 1;
        }
        annotations = tkui_code_editor_annotations(editor, &count);
        if (!annotations || count != 2 || annotations[0].collapsed || !annotations[1].collapsed)
        {
            return 1;
        }
        /* All four actions on the name parts go through the actual list of the panel. */
        for (index = 0; index < 4; ++index)
        {
            int right = (index & 1) != 0;
            const char *expected = index < 2 ? "camelCaseName" : right ? "CaseName" : "camelCase";
            size_t target = index < 2 ? (right ? 5 : 9) : (right ? 0 : 9);
            if (tkui_set_text_utf8(editor, "camelCaseName") != TKUI_OK ||
                tkui_code_editor_command(
                    editor, right ? TKUI_CODE_DOC_HOME : TKUI_CODE_DOC_END, 0) != TKUI_OK ||
                tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 CODE_WORD_PART_LEFT + (int)index) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                !code_view_smoke_text(view, expected) ||
                tkui_code_document_selection(document, 0).caret != target)
            {
                return 1;
            }
            if (index >= 2 && (tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
                               !code_view_smoke_text(view, "camelCaseName")))
            {
                return 1;
            }
        }
        if (tkui_set_text_utf8(editor, "one \t\r\ntwo  \n") != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_TRIM_TRAILING_WHITESPACE) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            !code_view_smoke_text(view, "one\r\ntwo\n") ||
            tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
            !code_view_smoke_text(view, "one \t\r\ntwo  \n"))
        {
            return 1;
        }
        /* The command list sorts the selected lines and saves all the edits in a single undo. */
        for (index = 0; index < 3; ++index)
        {
            if (tkui_set_text_utf8(editor, "b\r\na\nz") != TKUI_OK ||
                tkui_code_editor_command(editor, TKUI_CODE_SELECT_ALL, 0) != TKUI_OK ||
                tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 index == 2 ? CODE_REVERSE_LINES
                                                 : index ? CODE_SORT_LINES_DESCENDING
                                                         : CODE_SORT_LINES_ASCENDING) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                !code_view_smoke_text(view,
                                      index == 2 ? "z\r\na\nb"
                                      : index    ? "z\r\nb\na"
                                                 : "a\r\nb\nz") ||
                tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
                !code_view_smoke_text(view, "b\r\na\nz"))
            {
                return 1;
            }
        }
        /* The removal of duplicates is done through the panel and can be undone with one action. */
        if (tkui_set_text_utf8(editor, "b\r\na\nb") != TKUI_OK ||
            tkui_code_editor_command(editor, TKUI_CODE_SELECT_ALL, 0) != TKUI_OK ||
            tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                             CODE_DELETE_DUPLICATE_LINES) != TKUI_OK ||
            !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
            !code_view_smoke_text(view, "b\r\na") ||
            tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
            !code_view_smoke_text(view, "b\r\na\nb"))
        {
            return 1;
        }
        /* The indentation conversion is available from the panel and saves one undo step. */
        for (index = 0; index < 2; ++index)
        {
            const char *source = index ? "    x\r\n  y" : "\tx\r\n  y";
            const char *expected = index ? "\tx\r\n  y" : "    x\r\n  y";
            if (tkui_set_text_utf8(editor, source) != TKUI_OK ||
                tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 index ? CODE_INDENTATION_TO_TABS
                                                       : CODE_INDENTATION_TO_SPACES) != TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                !code_view_smoke_text(view, expected) ||
                tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
                !code_view_smoke_text(view, source))
            {
                return 1;
            }
        }
        /* EOL format changes through the same panel in both demos without losing history. */
        for (index = 0; index < 2; ++index)
        {
            if (tkui_set_text_utf8(editor, "x\r\ny\n") != TKUI_OK ||
                tkui_combo_box_set_current_index(view->controls[CODE_ACTION],
                                                 index ? CODE_EOL_TO_CRLF : CODE_EOL_TO_LF) !=
                    TKUI_OK ||
                !code_view_smoke_event(view, CODE_EXECUTE, TKUI_CLICK) ||
                !code_view_smoke_text(view, index ? "x\r\ny\r\n" : "x\ny\n") ||
                tkui_code_editor_command(editor, TKUI_CODE_UNDO, 0) != TKUI_OK ||
                !code_view_smoke_text(view, "x\r\ny\n"))
            {
                return 1;
            }
        }
        if (tkui_set_text_utf8(editor, code_source) != TKUI_OK ||
            code_view_annotations(view) != TKUI_OK)
        {
            return 1;
        }
    }
    /* Search and bulk replacement are handled by the same processor as button clicks. */
    if (!code_view_smoke_event(view, CODE_FIND, TKUI_CLICK) ||
        tkui_code_document_selection(document, 0).anchor ==
            tkui_code_document_selection(document, 0).caret ||
        !code_view_smoke_event(view, CODE_EDITOR, TKUI_CODE_SAVE) || !view->saved ||
        !code_view_smoke_event(view, CODE_REPLACE, TKUI_CLICK) ||
        tkui_code_document_length(document) == strlen(code_source))
    {
        return 1;
    }
    view->action = CODE_UNDO;
    code_view_execute(view);
    if (view->status != TKUI_OK || !code_view_smoke_text(view, code_source))
    {
        return 1;
    }

    /* RegEx and case-insensitive search: the wrong pattern does not change the text. */
    tkui_set_text_utf8(view->controls[CODE_QUERY], "FR.MES");
    tkui_set_checked(view->controls[CODE_REGEX], 1);
    tkui_set_checked(view->controls[CODE_IGNORE_CASE], 1);
    if (!code_view_smoke_event(view, CODE_FIND, TKUI_CLICK) ||
        !tkui_code_count_matches(
            document, "FR.MES", TKUI_CODE_SEARCH_REGEX | TKUI_CODE_SEARCH_IGNORE_CASE, &count) ||
        count != 3)
    {
        return 1;
    }
    tkui_set_text_utf8(view->controls[CODE_QUERY], "(");
    invalid.source = view->controls[CODE_FIND];
    invalid.type = TKUI_CLICK;
    code_view_event(&invalid, view);
    if (view->status != TKUI_ERROR_ARGUMENT || !code_view_smoke_text(view, code_source))
    {
        return 1;
    }
    tkui_set_text_utf8(view->controls[CODE_QUERY], "frames");
    tkui_set_checked(view->controls[CODE_REGEX], 0);
    tkui_set_checked(view->controls[CODE_IGNORE_CASE], 0);
    if (!code_view_smoke_event(view, CODE_QUERY, TKUI_CHANGE))
    {
        return 1;
    }
    view->action = CODE_REDO;
    code_view_execute(view);
    if (view->status != TKUI_OK || tkui_code_document_length(document) == strlen(code_source))
    {
        return 1;
    }
    view->action = CODE_RESTORE;
    code_view_execute(view);
    if (view->status != TKUI_OK || !code_view_smoke_text(view, code_source))
    {
        return 1;
    }

    /* Three carts accept one insert, which is cancelled entirely. */
    if (!code_view_smoke_event(view, CODE_GOTO, TKUI_CLICK))
    {
        return 1;
    }
    view->action = CODE_MULTIPLE;
    code_view_execute(view);
    if (view->status != TKUI_OK || tkui_code_document_selection_count(document) != 3 ||
        !code_view_smoke_event(view, CODE_ACCEPT, TKUI_CLICK) ||
        tkui_code_document_length(document) != strlen(code_source) + 3 * strlen("frames"))
    {
        return 1;
    }
    view->action = CODE_UNDO;
    code_view_execute(view);
    if (!code_view_smoke_text(view, code_source) ||
        !code_view_smoke_event(view, CODE_GOTO, TKUI_CLICK))
    {
        return 1;
    }
    view->action = CODE_RECTANGLE;
    code_view_execute(view);
    if (view->status != TKUI_OK || tkui_code_document_selection_count(document) != 3)
    {
        return 1;
    }

    /* Changing wraps and breakpoints preserves virtual captions and diagnostics. */
    if (code_view_annotations(view) != TKUI_OK || code_view_marks(view, 14) != TKUI_OK ||
        code_view_marks(view, 14) != TKUI_OK)
    {
        return 1;
    }
    view->action = CODE_FOLD;
    code_view_execute(view);
    annotations = tkui_code_editor_annotations(editor, &count);
    if (view->status != TKUI_OK || count < 6 ||
        !tkui_code_editor_diagnostics(editor, &diagnostic_count) || diagnostic_count != 2)
    {
        return 1;
    }
    for (index = 0; index < count; ++index)
    {
        if (annotations[index].kind == TKUI_CODE_ANNOTATION_FOLD && !annotations[index].collapsed)
        {
            return 1;
        }
    }
    tkui_set_checked(view->controls[CODE_ANNOTATIONS], 0);
    if (!code_view_smoke_event(view, CODE_ANNOTATIONS, TKUI_CHANGE))
    {
        return 1;
    }
    tkui_code_editor_annotations(editor, &count);
    tkui_code_editor_diagnostics(editor, &diagnostic_count);
    if (count != 0 || diagnostic_count != 0)
    {
        return 1;
    }
    tkui_set_checked(view->controls[CODE_ANNOTATIONS], 1);
    if (!code_view_smoke_event(view, CODE_ANNOTATIONS, TKUI_CHANGE))
    {
        return 1;
    }

    /* Changing the parser preserves the revision; loading the sample explicitly overwrites the document. */
    for (index = 0; index < TKUI_CODE_LANGUAGE_COUNT + 3; ++index)
    {
        revision = tkui_code_document_revision(document);
        if (tkui_combo_box_set_current_index(view->controls[CODE_LANGUAGE], (int)index) !=
                TKUI_OK ||
            !code_view_smoke_event(view, CODE_LANGUAGE, TKUI_CHANGE) ||
            tkui_code_document_revision(document) != revision ||
            !code_view_smoke_event(view, CODE_SAMPLE, TKUI_CLICK))
        {
            return 1;
        }
    }
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        tkui_combo_box_set_current_index(view->controls[CODE_PRESET], preset);
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            tkui_combo_box_set_current_index(view->controls[CODE_MODE], mode);
            tkui_set_checked(view->controls[CODE_PALETTE], mode == TKUI_THEME_MODE_DARK);
            if (!code_view_smoke_event(view, CODE_MODE, TKUI_CHANGE))
            {
                return 1;
            }
        }
    }
    tkui_combo_box_set_current_index(view->controls[CODE_TAB_WIDTH], 3);
    tkui_set_checked(view->controls[CODE_KEYMAP], 1);
    if (!code_view_smoke_event(view, CODE_TAB_WIDTH, TKUI_CHANGE) ||
        tkui_code_document_tab_width(document) != 8 ||
        !code_view_smoke_event(view, CODE_KEYMAP, TKUI_CHANGE) ||
        !code_view_smoke_event(view, CODE_EDITOR, TKUI_CODE_COMPLETE) ||
        !code_view_smoke_event(view, CODE_TOP, TKUI_CLICK) ||
        !code_view_smoke_event(view, CODE_BOTTOM, TKUI_CLICK))
    {
        return 1;
    }
    for (index = 0; index < 4; ++index)
    {
        tkui_combo_box_set_current_index(view->controls[CODE_FONT], (int)index);
        if (!code_view_smoke_event(view, CODE_FONT, TKUI_CHANGE))
        {
            return 1;
        }
    }
    tkui_set_checked(view->controls[CODE_DISABLED], 1);
    if (!code_view_smoke_event(view, CODE_DISABLED, TKUI_CHANGE) || tkui_get_enabled(editor))
    {
        return 1;
    }
    tkui_set_checked(view->controls[CODE_DISABLED], 0);
    if (!code_view_smoke_event(view, CODE_DISABLED, TKUI_CHANGE) || !tkui_get_enabled(editor))
    {
        return 1;
    }
    return 0;
}

/**
 * @brief Checks the actual frame and screen binding before releasing the window.
 * @param event A required snapshot of the UI thread event borrowed before returning.
 * @param context A required local code_view_frame record, which lives until the end of app_run.
 * @return Returns nothing; saves the test result and an optional BMP snapshot.
 */
static void code_view_smoke_frame(tkui_event_utf8 *event, void *context)
{
    code_view_frame *frame = (code_view_frame *)context;
    if (event->type == TKUI_CLOSE)
    {
        SDL_Window *native = SDL_GetWindowFromID(frame->native);
        SDL_Surface *surface = native ? SDL_GetWindowSurface(native) : NULL;
        const char *capture =
            SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_SMOKE_CAPTURE");
        tkui_pixel_rect anchor;
        frame->checked = 1;
        frame->success = sdl_app_smoke_surface(surface, capture) &&
                         tkui_code_editor_anchor(frame->view->controls[CODE_EDITOR], 0, &anchor) &&
                         anchor.width > 0 && anchor.height > 0 && anchor.y >= 0 &&
                         anchor.y + anchor.height <= surface->h;
        /* The tooltip check now uses the metrics of the actual frame being presented. */
        code_view_hint(frame->view, 1);
    }
}

/**
 * @brief Checks the panel commands, then presents and takes a light or dark frame.
 * @param view A required built-in window belonging to the calling code.
 * @return 0 if checks are successful and close through event loop, otherwise 1.
 */
static int code_view_smoke_run(code_view_context *view)
{
    code_view_frame frame = { 0 };
    SDL_Event event = { 0 };
    SDL_Window **windows;
    int count = 0;
    int result;
    if (code_view_smoke(view))
    {
        return 1;
    }
    tkui_combo_box_set_current_index(view->controls[CODE_LANGUAGE], TKUI_CODE_LANGUAGE_CPP);
    tkui_combo_box_set_current_index(view->controls[CODE_PRESET], TKUI_THEME_TURQUOISE);
    tkui_combo_box_set_current_index(view->controls[CODE_FONT], 0);
    tkui_combo_box_set_current_index(view->controls[CODE_TAB_WIDTH], 1);
    tkui_set_checked(view->controls[CODE_KEYMAP], 0);
    tkui_combo_box_set_current_index(view->controls[CODE_MODE],
                                     getenv("TACTIK_CODE_VIEW_DARK") ? TKUI_THEME_MODE_DARK
                                                                     : TKUI_THEME_MODE_LIGHT);
    tkui_set_checked(view->controls[CODE_PALETTE], getenv("TACTIK_CODE_VIEW_DARK") != NULL);
    if (!code_view_smoke_event(view, CODE_LANGUAGE, TKUI_CHANGE) ||
        !code_view_smoke_event(view, CODE_SAMPLE, TKUI_CLICK) ||
        !code_view_smoke_event(view, CODE_MODE, TKUI_CHANGE) ||
        !code_view_smoke_event(view, CODE_TAB_WIDTH, TKUI_CHANGE) ||
        !code_view_smoke_event(view, CODE_KEYMAP, TKUI_CHANGE))
    {
        return 1;
    }
    if (tkui_code_editor_set_overwrite(view->controls[CODE_EDITOR], 1) != TKUI_OK)
    {
        return 1;
    }
    windows = SDL_GetWindows(&count);
    frame.native = windows && count == 1 ? SDL_GetWindowID(windows[0]) : 0;
    SDL_free(windows);
    frame.view = view;
    if (!frame.native ||
        tkui_on_event_utf8((tkui_widget *)view->window, code_view_smoke_frame, &frame, NULL) !=
            TKUI_OK)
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
    return result || !frame.checked || !frame.success || view->status != TKUI_OK;
}

#endif
