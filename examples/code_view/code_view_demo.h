/** @file code_view_demo.h @brief Interactive showcase of the public code editor API. */
#ifndef TACTIK_CODE_VIEW_DEMO_H
#define TACTIK_CODE_VIEW_DEMO_H

#include "tactik/tkui_utf8.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Initial document; UTF-8, tab, and long string checks the text engine. */
static const char code_source[] =
    "#include <cstddef>\n"
    "\n"
    "/**\n"
    " * @brief Sums the frame durations.\n"
    " * @param frames Durations in milliseconds. May be NULL when count is zero.\n"
    " * @param count Number of elements in the array.\n"
    " * @return Total duration in milliseconds, or zero for an empty array.\n"
    " */\n"
    "double total_frame_ms(const double *frames, std::size_t count)\n"
    "{\n"
    "    double total = 0.0;\n"
    "    // TODO: check for negative durations.\n"
    "    for (std::size_t i = 0; i < count; ++i)\n"
    "    {\n"
    "        total += frames[i];\n"
    "    }\n"
    "\n"
    "    return total;\n"
    "}\n"
    "\n"
    "// Unicode: Ёж, й, р, д, gyp, e\xCC\x81, 世界, 🌍.\n"
    "// Brackets and quotes: () [] {} \"text\". Tab and Shift+Tab change indentation. "
    "Shift+wheel scrolls long lines horizontally.\n"
    "\t// This line starts with a tab character.\n";

/** @brief Panel item identifiers; the array belongs to the window. */
typedef enum code_control
{
    CODE_LANGUAGE,
    CODE_SAMPLE,
    CODE_PRESET,
    CODE_MODE,
    CODE_FONT,
    CODE_PALETTE,
    CODE_DISABLED,
    CODE_READ_ONLY,
    CODE_GUIDES,
    CODE_WHITESPACE,
    CODE_SPACES,
    CODE_INDENT,
    CODE_PAIRS,
    CODE_TAB_WIDTH,
    CODE_ANNOTATIONS,
    CODE_KEYMAP,
    CODE_QUERY,
    CODE_REGEX,
    CODE_IGNORE_CASE,
    CODE_FIND,
    CODE_REPLACEMENT,
    CODE_REPLACE,
    CODE_ACTION,
    CODE_EXECUTE,
    CODE_LINE,
    CODE_GOTO,
    CODE_TOP,
    CODE_BOTTOM,
    CODE_EDITOR,
    CODE_COMPLETION,
    CODE_ACCEPT,
    CODE_STATUS,
    CODE_POSITION,
    CODE_CONTROL_COUNT
} code_control;

/** @brief Panel commands; the first elements correspond to the model command array. */
typedef enum code_action
{
    CODE_UNDO,
    CODE_REDO,
    CODE_SELECT_ALL,
    CODE_COMMENT,
    CODE_TAB,
    CODE_OUTDENT,
    CODE_DELETE_WORD_LEFT,
    CODE_DELETE_WORD_RIGHT,
    CODE_DELETE_LINES,
    CODE_SELECT_NEXT_OCCURRENCE,
    CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE,
    CODE_SELECT_PREVIOUS_OCCURRENCE,
    CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE,
    CODE_SELECT_ALL_OCCURRENCES,
    CODE_SELECT_LINES,
    CODE_EXPAND_SELECTION,
    CODE_SHRINK_SELECTION,
    CODE_INSERT_LINE_BELOW,
    CODE_INSERT_LINE_ABOVE,
    CODE_JOIN_LINES,
    CODE_CURSORS_AT_LINE_ENDS,
    CODE_MOVE_LINES_UP,
    CODE_MOVE_LINES_DOWN,
    CODE_COPY_LINES_UP,
    CODE_COPY_LINES_DOWN,
    CODE_TRIM_TRAILING_WHITESPACE,
    CODE_SORT_LINES_ASCENDING,
    CODE_SORT_LINES_DESCENDING,
    CODE_REVERSE_LINES,
    CODE_DELETE_DUPLICATE_LINES,
    CODE_INDENTATION_TO_SPACES,
    CODE_INDENTATION_TO_TABS,
    CODE_EOL_TO_LF,
    CODE_EOL_TO_CRLF,
    CODE_INSERT_FINAL_NEWLINE,
    CODE_TRIM_FINAL_NEWLINES,
    CODE_DELETE_TO_LINE_START,
    CODE_DELETE_TO_LINE_END,
    CODE_WORD_PART_LEFT,
    CODE_WORD_PART_RIGHT,
    CODE_DELETE_WORD_PART_LEFT,
    CODE_DELETE_WORD_PART_RIGHT,
    CODE_ADD_CURSOR_ABOVE,
    CODE_ADD_CURSOR_BELOW,
    CODE_REMOVE_SECONDARY_CURSORS,
    CODE_TRANSPOSE_CHARACTERS,
    CODE_CURSOR_UNDO,
    CODE_CURSOR_REDO,
    CODE_ADD_LINE_COMMENT,
    CODE_REMOVE_LINE_COMMENT,
    CODE_DUPLICATE_SELECTION,
    CODE_MULTIPLE,
    CODE_RECTANGLE,
    CODE_COMPLETE,
    CODE_SAVE,
    CODE_RESTORE,
    CODE_FOLD,
    CODE_UNFOLD,
    CODE_TOGGLE_CURRENT_FOLD,
    CODE_FOLD_RECURSIVELY,
    CODE_UNFOLD_RECURSIVELY,
    CODE_FOLD_LEVEL_1,
    CODE_FOLD_LEVEL_2,
    CODE_FOLD_LEVEL_3,
    CODE_FOLD_LEVEL_4,
    CODE_FOLD_LEVEL_5,
    CODE_FOLD_LEVEL_6,
    CODE_FOLD_LEVEL_7,
    CODE_GOTO_BRACKET,
    CODE_SELECT_TO_BRACKET,
    CODE_GOTO_PARENT_FOLD,
    CODE_GOTO_PREVIOUS_FOLD,
    CODE_GOTO_NEXT_FOLD,
    CODE_FOLD_ALL_EXCEPT,
    CODE_UNFOLD_ALL_EXCEPT,
    CODE_INSERT_COMPLETION,
    CODE_GO_TO_LINE,
    CODE_CONFIGURE
} code_action;

/** @brief UI thread state; saved — own snapshot, widgets belong to the window. */
typedef struct code_view_context
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *controls[CODE_CONTROL_COUNT];
    tkui_status status;
    char *saved;
    int action;
    int ready;
    unsigned event_depth;
} code_view_context;

/**
 * @brief Handles panel actions and editor events.
 * @param event A photo of the event is required, borrowed before returning.
 * @param context A mandatory UI thread state that lives until the application is deleted.
 * @return Returns nothing; the result of the action is displayed in the status bar.
 */
static void code_view_event(tkui_event_utf8 *event, void *context);

/**
 * @brief Remembers the first error of the initialization or current command.
 * @param view Mandatory condition of the window without transfer of ownership.
 * @param status The status of the public API being checked.
 * @return Returns nothing; a successful call does not erase the previous error.
 */
static void code_view_check(code_view_context *view, tkui_status status)
{
    if (view->status == TKUI_OK && status != TKUI_OK)
    {
        view->status = status;
    }
}

/**
 * @brief Places the widget and connects a single handler to the panel item.
 * @param view Mandatory window state, retains first error.
 * @param widget New borrowed widget; NULL fixes creation error.
 * @param id The controls index or CODE_CONTROL_COUNT for the container or label.
 * @param width The width of DIP, TKUI_AUTO or TKUI_FILL.
 * @param height Height in DIP, TKUI_AUTO or TKUI_FILL.
 * @return Same borrowed widget or NULL on creation error.
 */
static tkui_widget *code_view_place(
    code_view_context *view, tkui_widget *widget, code_control id, int width, int height)
{
    tkui_layout layout = tkui_layout_default();
    if (!widget)
    {
        code_view_check(view, TKUI_ERROR_MEMORY);
        return NULL;
    }

    layout.width = width;
    layout.height = height;
    layout.gap = 8;
    code_view_check(view, tkui_set_layout(widget, &layout));
    if (id < CODE_CONTROL_COUNT)
    {
        view->controls[id] = widget;
        code_view_check(view, tkui_on_event_utf8(widget, code_view_event, view, NULL));
    }
    return widget;
}

/**
 * @brief Creates a drop-down list of captions to be copied.
 * @param view Mandatory window state, saves errors.
 * @param row The borrowed parent that acquires ownership of the list.
 * @param id The index of the list in controls.
 * @param width The width in DIP or TKUI_FILL.
 * @param items Borrowing strings are UTF-8, not NULL.
 * @param count Number of rows greater than zero.
 * @param selected The initial index of zero, less than count.
 * @return Returns nothing; the list is saved in controls.
 */
static void code_view_combo(code_view_context *view,
                            tkui_widget *row,
                            code_control id,
                            int width,
                            const char *const *items,
                            size_t count,
                            int selected)
{
    tkui_widget *combo = code_view_place(view, tkui_combo_box(row), id, width, 36);
    size_t index;
    for (index = 0; index < count; ++index)
    {
        code_view_check(view, tkui_combo_box_add_item_utf8(combo, items[index], NULL));
    }
    code_view_check(view, tkui_combo_box_set_current_index(combo, selected));
}

/**
 * @brief Creates a switch with a starting value.
 * @param view Mandatory window state.
 * @param row The borrowed parent that acquires ownership of the component.
 * @param id The index of the switch in controls.
 * @param title The copyable caption is UTF-8, not NULL.
 * @param checked A non-zero value is marked by the switch.
 * @return Returns nothing; the switch is saved in controls.
 */
static void code_view_checkbox(
    code_view_context *view, tkui_widget *row, code_control id, const char *title, int checked)
{
    tkui_widget *widget = code_view_place(view, tkui_checkbox_utf8(row, title), id, TKUI_AUTO, 36);
    tkui_set_checked(widget, checked);
}

/**
 * @brief Displays the current coordinates, number of carts and document size.
 * @param view Mandatory built state of the window.
 * @return Returns nothing; the user coordinates start with a 1.
 */
static void code_view_position(code_view_context *view)
{
    tkui_widget *editor = view->controls[CODE_EDITOR];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    size_t caret = tkui_code_document_selection(document, 0).caret;
    char text[256];
    snprintf(text,
             sizeof(text),
             "Line %zu : %zu · carets %zu · lines %zu · bytes %zu · revision %llu%s",
             tkui_code_document_line_at(document, caret) + 1,
             tkui_code_document_column(document, caret) + 1,
             tkui_code_document_selection_count(document),
             tkui_code_document_line_count(document),
             tkui_code_document_length(document),
             (unsigned long long)tkui_code_document_revision(document),
             tkui_code_editor_get_overwrite(editor) ? " · Overwrite" : "");
    code_view_check(view, tkui_set_text_utf8(view->controls[CODE_POSITION], text));
}

/**
 * @brief Connects six common annotations and a separate collection of errors and warnings.
 * @param view Required state with editor and annotation switch.
 * @return The status of the sequence installation of collections; the short document gets available strings.
 */
static tkui_status code_view_annotations(code_view_context *view)
{
    tkui_widget *editor = view->controls[CODE_EDITOR];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    size_t lines = tkui_code_document_line_count(document);
    size_t first = tkui_code_document_line_start(document, lines > 10 ? 8 : 0);
    size_t middle = tkui_code_document_line_start(document, lines > 14 ? 14 : lines - 1);
    size_t last = tkui_code_document_line_start(document, lines > 17 ? 17 : lines - 1);
    tkui_code_annotation items[] = {
        { TKUI_CODE_ANNOTATION_FOLD, first, last, NULL, 0 },
        { TKUI_CODE_ANNOTATION_BREAKPOINT, middle, middle, NULL, 0 },
        { TKUI_CODE_ANNOTATION_DIFF, middle, middle, NULL, 0 },
        { TKUI_CODE_ANNOTATION_INLAY, middle, middle, "value: double", 0 },
        { TKUI_CODE_ANNOTATION_LENS, first, first, "Demo CodeLens · 2 references", 0 },
        { TKUI_CODE_ANNOTATION_MARKER, first, first, "→", 0 }
    };
    tkui_code_diagnostic diagnostics[] = {
        { middle,
          tkui_code_document_line_end(document, tkui_code_document_line_at(document, middle)),
          TKUI_CODE_DIAGNOSTIC_ERROR,
          "Example line error",
          "Demo analyzer",
          "E001" },
        { last,
          tkui_code_document_line_end(document, tkui_code_document_line_at(document, last)),
          TKUI_CODE_DIAGNOSTIC_WARNING,
          "Check the expression value",
          "Demo analyzer",
          "W001" }
    };
    tkui_status status;
    if (!tkui_get_checked(view->controls[CODE_ANNOTATIONS]))
    {
        status = tkui_code_editor_set_annotations(editor, NULL, 0);
        return status == TKUI_OK ? tkui_code_editor_set_diagnostics(editor, NULL, 0, 0) : status;
    }
    status = tkui_code_editor_set_annotations(editor, items, sizeof(items) / sizeof(items[0]));
    return status == TKUI_OK
               ? tkui_code_editor_set_diagnostics(
                     editor, diagnostics, sizeof(diagnostics) / sizeof(diagnostics[0]), 0)
               : status;
}

/**
 * @brief Switches the breakpoint, preserving the rest of the editor annotations.
 * @param view Mandatory window state.
 * @param line The valid string for the zero-marker.
 * @return OK or error in memory allocation or range setting.
 */
static tkui_status code_view_marks(code_view_context *view, size_t line)
{
    tkui_widget *editor = view->controls[CODE_EDITOR];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    size_t count = 0;
    const tkui_code_annotation *current = tkui_code_editor_annotations(editor, &count);
    tkui_code_annotation *items;
    size_t index;
    size_t used = 0;
    int removed = 0;
    if (count >= SIZE_MAX / sizeof(*items))
    {
        return TKUI_ERROR_MEMORY;
    }
    items = (tkui_code_annotation *)tkui_alloc((count + 1) * sizeof(*items));
    if (!items)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (index = 0; index < count; ++index)
    {
        if (current[index].kind == TKUI_CODE_ANNOTATION_BREAKPOINT &&
            tkui_code_document_line_at(document, current[index].first) == line)
        {
            removed = 1;
            continue;
        }
        items[used++] = current[index];
    }
    if (!removed)
    {
        size_t byte = tkui_code_document_line_start(document, line);
        tkui_code_annotation mark = { TKUI_CODE_ANNOTATION_BREAKPOINT, byte, byte, NULL, 0 };
        items[used++] = mark;
    }
    /* The captions still belong to the old array; the setter copies them until it is replaced. */
    code_view_check(view, tkui_code_editor_set_annotations(editor, items, used));
    tkui_free(items);
    return view->status;
}

/**
 * @brief Displays the minimum custom background parser for the TODO word.
 * @param user Context not used; assume NULL.
 * @param text An unchangeable UTF-8 snapshot with zero, not NULL.
 * @param length Size of the image without zero in bytes.
 * @param edit The description of the edit is either NULL; the example always parses the entire snapshot.
 * @param emit A mandatory receiver of orderly tokens.
 * @param sink Borrowing context of the receiver before return.
 * @return 1 for successful token transfer, 0 for receiver failure.
 */
static int code_view_parser(void *user,
                            const char *text,
                            size_t length,
                            const tkui_code_parse_edit *edit,
                            tkui_code_emit_fn emit,
                            void *sink)
{
    const char *cursor = text;
    (void)user;
    (void)edit;
    while ((cursor = strstr(cursor, "TODO")) != NULL)
    {
        tkui_code_span span;
        span.start = (size_t)(cursor - text);
        span.end = span.start + 4;
        span.kind = TKUI_CODE_TOKEN_KEYWORD;
        if (span.end > length || !emit(sink, span))
        {
            return 0;
        }
        cursor += 4;
    }
    return 1;
}

/**
 * @brief Changes the default language with input rules or your own scheme without changing the text.
 * @param view Required state with the selected lighting scheme.
 * @return Style and parser configuration status; text and history are saved in case of error.
 */
static tkui_status code_view_language(code_view_context *view)
{
    static const tkui_code_syntax_rule rules[] = {
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_CUSTOM_FIRST, "total", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_WORD,
          (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_FIRST + 1),
          "double",
          NULL,
          0,
          0 },
        { TKUI_CODE_SYNTAX_SYMBOL, TKUI_CODE_TOKEN_OPERATOR, "+=", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_COMMENT, "//", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_DIRECTIVE, "#", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_REGION,
          TKUI_CODE_TOKEN_COMMENT,
          "/*",
          "*/",
          TKUI_CODE_SYNTAX_MULTILINE | TKUI_CODE_SYNTAX_NESTED,
          0 },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING, "\"", "\"", 0, '\\' },
        { TKUI_CODE_SYNTAX_NUMBER, TKUI_CODE_TOKEN_NUMBER, NULL, NULL, 0, 0 }
    };
    int selected = tkui_combo_box_get_current_index(view->controls[CODE_LANGUAGE]);
    tkui_widget *editor = view->controls[CODE_EDITOR];
    if (selected == TKUI_CODE_LANGUAGE_COUNT || selected == TKUI_CODE_LANGUAGE_COUNT + 1)
    {
        tkui_status status = tkui_code_editor_set_editing_rules(editor, NULL);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    if (selected == TKUI_CODE_LANGUAGE_COUNT)
    {
        static const tkui_code_token_style_entry styles[] = {
            { TKUI_CODE_TOKEN_CUSTOM_FIRST,
              TKUI_CODE_TOKEN_KEYWORD,
              TKUI_CODE_TOKEN_STYLE_ITALIC,
              { 0, 0, 1 } },
            { (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_FIRST + 1),
              TKUI_CODE_TOKEN_TYPE,
              TKUI_CODE_TOKEN_STYLE_BOLD,
              { 0, 1, 0 } }
        };
        tkui_status status =
            tkui_code_editor_set_token_styles(editor, styles, sizeof(styles) / sizeof(styles[0]));
        if (status != TKUI_OK)
        {
            return status;
        }
        return tkui_code_editor_set_syntax_rules(editor, rules, sizeof(rules) / sizeof(rules[0]));
    }
    if (selected == TKUI_CODE_LANGUAGE_COUNT + 1)
    {
        return tkui_code_editor_set_parser(editor, code_view_parser, NULL);
    }
    if (selected == TKUI_CODE_LANGUAGE_COUNT + 2)
    {
        tkui_code_editing_rules plain = { 0 };
        tkui_status status = tkui_code_editor_set_editing_rules(editor, &plain);
        if (status != TKUI_OK)
        {
            return status;
        }
        return tkui_code_editor_set_syntax_rules(editor, NULL, 0);
    }
    return tkui_code_editor_set_language(editor, (tkui_code_language)selected);
}

/**
 * @brief Apply a theme, token drawing, and custom font size.
 * @param view Mandatory built state of the window.
 * @return Returns nothing; the system high contrast is handled by the editor itself.
 */
static void code_view_appearance(code_view_context *view)
{
    tkui_theme theme;
    tkui_code_theme palette;
    tkui_style_utf8 style = { 0 };
    int size = tkui_combo_box_get_current_index(view->controls[CODE_FONT]);
    code_view_check(
        view,
        tkui_theme_from_preset(
            &theme,
            (tkui_theme_preset)tkui_combo_box_get_current_index(view->controls[CODE_PRESET]),
            (tkui_theme_mode)tkui_combo_box_get_current_index(view->controls[CODE_MODE])));
    code_view_check(view, tkui_app_set_theme(view->app, &theme));
    if (tkui_get_checked(view->controls[CODE_PALETTE]))
    {
        code_view_check(view, tkui_code_theme_init(&palette, &theme, 0));
        /* We keep the semantic colors and contrast, change only the layout of the tokens. */
        palette.tokens[TKUI_CODE_TOKEN_TYPE].bold = 1;
        palette.tokens[TKUI_CODE_TOKEN_STRING].italic = 1;
        palette.tokens[TKUI_CODE_TOKEN_COMMENT].italic = 0;
        code_view_check(view, tkui_code_editor_set_theme(view->controls[CODE_EDITOR], &palette));
    }
    else
    {
        code_view_check(view, tkui_code_editor_set_theme(view->controls[CODE_EDITOR], NULL));
    }
    if (size > 0)
    {
        style.override_mask = TKUI_STYLE_FONT_SIZE;
        style.font_size = 10 + 4 * size;
    }
    code_view_check(view, tkui_set_style_utf8(view->controls[CODE_EDITOR], &style));
}

/**
 * @brief Performs a model command, including resetting allocations, in a transaction.
 * @param document A mandatory borrowed UI thread model, not destroyed.
 * @param context Mandatory state of the window with the command number and settings.
 * @return The status of the operation; invalid row number returns ARGUMENT.
 */
static tkui_status code_view_operation(tkui_code_document *document, void *context)
{
    static const tkui_code_command commands[] = { TKUI_CODE_UNDO,
                                                  TKUI_CODE_REDO,
                                                  TKUI_CODE_SELECT_ALL,
                                                  TKUI_CODE_COMMENT,
                                                  TKUI_CODE_TAB,
                                                  TKUI_CODE_OUTDENT,
                                                  TKUI_CODE_DELETE_WORD_LEFT,
                                                  TKUI_CODE_DELETE_WORD_RIGHT,
                                                  TKUI_CODE_DELETE_LINES,
                                                  TKUI_CODE_SELECT_NEXT_OCCURRENCE,
                                                  TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE,
                                                  TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE,
                                                  TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE,
                                                  TKUI_CODE_SELECT_ALL_OCCURRENCES,
                                                  TKUI_CODE_SELECT_LINES,
                                                  TKUI_CODE_EXPAND_SELECTION,
                                                  TKUI_CODE_SHRINK_SELECTION,
                                                  TKUI_CODE_INSERT_LINE_BELOW,
                                                  TKUI_CODE_INSERT_LINE_ABOVE,
                                                  TKUI_CODE_JOIN_LINES,
                                                  TKUI_CODE_CURSORS_AT_LINE_ENDS,
                                                  TKUI_CODE_MOVE_LINES_UP,
                                                  TKUI_CODE_MOVE_LINES_DOWN,
                                                  TKUI_CODE_COPY_LINES_UP,
                                                  TKUI_CODE_COPY_LINES_DOWN,
                                                  TKUI_CODE_TRIM_TRAILING_WHITESPACE,
                                                  TKUI_CODE_SORT_LINES_ASCENDING,
                                                  TKUI_CODE_SORT_LINES_DESCENDING,
                                                  TKUI_CODE_REVERSE_LINES,
                                                  TKUI_CODE_DELETE_DUPLICATE_LINES,
                                                  TKUI_CODE_INDENTATION_TO_SPACES,
                                                  TKUI_CODE_INDENTATION_TO_TABS,
                                                  TKUI_CODE_EOL_TO_LF,
                                                  TKUI_CODE_EOL_TO_CRLF,
                                                  TKUI_CODE_INSERT_FINAL_NEWLINE,
                                                  TKUI_CODE_TRIM_FINAL_NEWLINES,
                                                  TKUI_CODE_DELETE_TO_LINE_START,
                                                  TKUI_CODE_DELETE_TO_LINE_END,
                                                  TKUI_CODE_WORD_PART_LEFT,
                                                  TKUI_CODE_WORD_PART_RIGHT,
                                                  TKUI_CODE_DELETE_WORD_PART_LEFT,
                                                  TKUI_CODE_DELETE_WORD_PART_RIGHT,
                                                  TKUI_CODE_ADD_CURSOR_ABOVE,
                                                  TKUI_CODE_ADD_CURSOR_BELOW,
                                                  TKUI_CODE_REMOVE_SECONDARY_CURSORS,
                                                  TKUI_CODE_TRANSPOSE_CHARACTERS,
                                                  TKUI_CODE_CURSOR_UNDO,
                                                  TKUI_CODE_CURSOR_REDO,
                                                  TKUI_CODE_ADD_LINE_COMMENT,
                                                  TKUI_CODE_REMOVE_LINE_COMMENT,
                                                  TKUI_CODE_DUPLICATE_SELECTION };
    code_view_context *view = (code_view_context *)context;
    size_t caret = tkui_code_document_selection(document, 0).caret;
    size_t line = tkui_code_document_line_at(document, caret);
    size_t lines = tkui_code_document_line_count(document);
    if (view->action >= CODE_UNDO && view->action <= CODE_DUPLICATE_SELECTION)
    {
        return tkui_code_document_command(document, commands[view->action], 0);
    }
    if (view->action == CODE_MULTIPLE)
    {
        tkui_code_selection selections[3];
        size_t count = lines - line < 3 ? lines - line : 3;
        size_t index;
        for (index = 0; index < count; ++index)
        {
            size_t byte = tkui_code_document_offset(document, line + index, 4);
            selections[index].anchor = byte;
            selections[index].caret = byte;
        }
        return tkui_code_document_set_selections(document, selections, count);
    }
    if (view->action == CODE_RECTANGLE)
    {
        return tkui_code_document_rectangle(
            document, line, 4, line + 2 < lines ? line + 2 : lines - 1, 9);
    }
    if (view->action == CODE_INSERT_COMPLETION)
    {
        return tkui_code_document_insert(document, "frames", 0);
    }
    if (view->action == CODE_GO_TO_LINE)
    {
        char text[32];
        char *end;
        unsigned long number;
        tkui_code_selection selection;
        if (!tkui_get_text_utf8(view->controls[CODE_LINE], text, sizeof(text)))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        number = strtoul(text, &end, 10);
        if (end == text || *end || number == 0 || number > lines)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        selection.anchor = tkui_code_document_line_start(document, (size_t)number - 1);
        selection.caret = selection.anchor;
        return tkui_code_document_set_selections(document, &selection, 1);
    }
    if (view->action != CODE_CONFIGURE)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return tkui_code_document_configure(
        document,
        (unsigned)(2 + 2 * tkui_combo_box_get_current_index(view->controls[CODE_TAB_WIDTH])),
        tkui_get_checked(view->controls[CODE_SPACES]),
        tkui_get_checked(view->controls[CODE_INDENT]),
        tkui_get_checked(view->controls[CODE_PAIRS]));
}

/**
 * @brief Performs a search, count or replace with one undo step.
 * @param view Mandatory state with fields limited to 256 UTF-16 units.
 * @param action CODE_FIND selects the following, CODE_REPLACE replaces everything, otherwise counts.
 * @return Returns nothing; an incorrect RegEx is displayed as an error, read-only blocks replacement.
 */
static void code_view_search(code_view_context *view, code_control action)
{
    char pattern[4 * 257];
    char replacement[4 * 257];
    char text[160];
    size_t count = 0;
    unsigned flags = tkui_get_checked(view->controls[CODE_REGEX]) ? TKUI_CODE_SEARCH_REGEX : 0;
    tkui_widget *editor = view->controls[CODE_EDITOR];
    if (action == CODE_REPLACE && tkui_code_editor_get_read_only(editor))
    {
        code_view_check(view, tkui_set_text_utf8(view->controls[CODE_STATUS], "Read-only."));
        return;
    }
    if (tkui_get_checked(view->controls[CODE_IGNORE_CASE]))
    {
        flags |= TKUI_CODE_SEARCH_IGNORE_CASE;
    }
    if (!tkui_get_text_utf8(view->controls[CODE_QUERY], pattern, sizeof(pattern)) ||
        !tkui_get_text_utf8(view->controls[CODE_REPLACEMENT], replacement, sizeof(replacement)))
    {
        code_view_check(view, TKUI_ERROR_ARGUMENT);
        return;
    }
    if (!*pattern)
    {
        tkui_set_text_utf8(view->controls[CODE_STATUS], "Enter text or a regular expression.");
        return;
    }
    if (action == CODE_REPLACE)
    {
        code_view_check(view,
                        tkui_code_editor_replace_all(editor, pattern, replacement, flags, &count));
        snprintf(
            text, sizeof(text), "Replacements: %zu. Ctrl+Z undoes the entire operation.", count);
    }
    else
    {
        if (!tkui_code_count_matches(tkui_code_editor_document(editor), pattern, flags, &count) ||
            (action == CODE_FIND && tkui_code_editor_find(editor, pattern, flags) < 0))
        {
            code_view_check(view, TKUI_ERROR_ARGUMENT);
        }
        snprintf(
            text, sizeof(text), "Matches: %zu. Search wraps at the end of the document.", count);
        if (action == CODE_FIND && count && view->status == TKUI_OK)
        {
            /* The search retains the selection, and the range behind the screen gets visible context. */
            tkui_code_selection selection =
                tkui_code_document_selection(tkui_code_editor_document(editor), 0);
            code_view_check(
                view,
                tkui_code_editor_reveal_range(
                    editor, selection.anchor, selection.caret, TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE));
        }
    }
    code_view_check(view, tkui_set_text_utf8(view->controls[CODE_STATUS], text));
}

/**
 * @brief Displays the diagnostics when hovering or the position of the sentence via the screen binding.
 * @param view Mandatory state with editor and sentence caption.
 * @param complete A non-zero value uses the cart; otherwise the last mouse pointer.
 * @return Returns nothing; the diagnostic message is copied, the add-on remains an example.
 */
static void code_view_hint(code_view_context *view, int complete)
{
    tkui_widget *editor = view->controls[CODE_EDITOR];
    const tkui_code_document *document = tkui_code_editor_document(editor);
    size_t byte =
        complete ? tkui_code_document_selection(document, 0).caret : tkui_code_editor_hover(editor);
    tkui_pixel_rect rect;
    char text[256];
    const tkui_code_diagnostic *diagnostic = tkui_code_editor_diagnostic_at(editor, byte);
    if (!complete && diagnostic)
    {
        snprintf(text,
                 sizeof(text),
                 "%s %s: %s",
                 diagnostic->source ? diagnostic->source : "Diagnostics",
                 diagnostic->code ? diagnostic->code : "",
                 diagnostic->message);
        code_view_check(view, tkui_set_text_utf8(view->controls[CODE_COMPLETION], text));
        return;
    }
    if (byte == SIZE_MAX || !tkui_code_editor_anchor(editor, byte, &rect))
    {
        return;
    }
    snprintf(text,
             sizeof(text),
             "%s · line %zu : %zu · anchor %d, %d px",
             complete ? "Suggestion: use the button on the right to insert frames"
                      : "Hover: example tooltip",
             tkui_code_document_line_at(document, byte) + 1,
             tkui_code_document_column(document, byte) + 1,
             rect.x,
             rect.y);
    code_view_check(view, tkui_set_text_utf8(view->controls[CODE_COMPLETION], text));
}

/**
 * @brief Keeps an independent UTF-8 copy of the document in the sample memory.
 * @param view Mandatory state; the previous custom snapshot is released on success.
 * @return Returns nothing; no disk file is created.
 */
static void code_view_save(code_view_context *view)
{
    size_t bytes = tkui_get_text_utf8(view->controls[CODE_EDITOR], NULL, 0);
    char *saved = bytes ? (char *)tkui_alloc(bytes) : NULL;
    char text[160];
    if (!saved)
    {
        code_view_check(view, TKUI_ERROR_MEMORY);
        return;
    }
    if (tkui_get_text_utf8(view->controls[CODE_EDITOR], saved, bytes) != bytes)
    {
        tkui_free(saved);
        code_view_check(view, TKUI_ERROR_ARGUMENT);
        return;
    }
    tkui_free(view->saved);
    view->saved = saved;
    snprintf(text, sizeof(text), "Snapshot saved in memory: %zu UTF-8 bytes.", bytes - 1);
    code_view_check(view, tkui_set_text_utf8(view->controls[CODE_STATUS], text));
}

/**
 * @brief Enables view commands and control of the cart set in view mode.
 * @param action The value of code_action selected by the user.
 * @return 1 for view, load and configuration commands, otherwise 0.
 */
static int code_view_read_only_action(int action)
{
    switch (action)
    {
        case CODE_SELECT_ALL:
        case CODE_SELECT_NEXT_OCCURRENCE:
        case CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE:
        case CODE_SELECT_PREVIOUS_OCCURRENCE:
        case CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE:
        case CODE_SELECT_ALL_OCCURRENCES:
        case CODE_SELECT_LINES:
        case CODE_EXPAND_SELECTION:
        case CODE_SHRINK_SELECTION:
        case CODE_CURSORS_AT_LINE_ENDS:
        case CODE_ADD_CURSOR_ABOVE:
        case CODE_ADD_CURSOR_BELOW:
        case CODE_REMOVE_SECONDARY_CURSORS:
        case CODE_CURSOR_UNDO:
        case CODE_CURSOR_REDO:
        case CODE_GOTO_BRACKET:
        case CODE_SELECT_TO_BRACKET:
        case CODE_GOTO_PARENT_FOLD:
        case CODE_GOTO_PREVIOUS_FOLD:
        case CODE_GOTO_NEXT_FOLD:
        case CODE_FOLD_ALL_EXCEPT:
        case CODE_UNFOLD_ALL_EXCEPT:
        /* Moving through the parts of the name does not change the viewer text. */
        case CODE_WORD_PART_LEFT:
        case CODE_WORD_PART_RIGHT:
        case CODE_MULTIPLE:
        case CODE_RECTANGLE:
        case CODE_SAVE:
        case CODE_RESTORE:
        case CODE_FOLD:
        case CODE_UNFOLD:
        case CODE_TOGGLE_CURRENT_FOLD:
        case CODE_FOLD_RECURSIVELY:
        case CODE_UNFOLD_RECURSIVELY:
        case CODE_FOLD_LEVEL_1:
        case CODE_FOLD_LEVEL_2:
        case CODE_FOLD_LEVEL_3:
        case CODE_FOLD_LEVEL_4:
        case CODE_FOLD_LEVEL_5:
        case CODE_FOLD_LEVEL_6:
        case CODE_FOLD_LEVEL_7:
        case CODE_GO_TO_LINE:
        case CODE_CONFIGURE:
            return 1;
        default:
            return 0;
    }
}

/**
 * @brief Matches the edit action buttons with the read-only mode.
 * @param view Borrowed state with fully built panel, not NULL.
 * @return It does not return anything, only changes the availability of buttons and the state of the switch.
 */
static void code_view_read_only_controls(code_view_context *view)
{
    int read_only = tkui_code_editor_get_read_only(view->controls[CODE_EDITOR]);
    int action = tkui_combo_box_get_current_index(view->controls[CODE_ACTION]);
    tkui_set_checked(view->controls[CODE_READ_ONLY], read_only);
    tkui_set_enabled(view->controls[CODE_REPLACE], !read_only);
    tkui_set_enabled(view->controls[CODE_ACCEPT], !read_only);
    tkui_set_enabled(view->controls[CODE_EXECUTE],
                     !read_only || code_view_read_only_action(action));
}

/**
 * @brief Launches a panel command, including the control of the current rollover.
 * @param view A mandatory state with an action number.
 * @return Returns nothing; errors are sent to status.
 */
static void code_view_execute(code_view_context *view)
{
    if (tkui_code_editor_get_read_only(view->controls[CODE_EDITOR]) &&
        !code_view_read_only_action(view->action))
    {
        code_view_check(view, tkui_set_text_utf8(view->controls[CODE_STATUS], "Read-only."));
        return;
    }
    if (view->action == CODE_SAVE)
    {
        code_view_save(view);
    }
    else if (view->action == CODE_RESTORE)
    {
        if (view->saved)
        {
            code_view_check(view, tkui_set_text_utf8(view->controls[CODE_EDITOR], view->saved));
            code_view_check(view, code_view_annotations(view));
        }
        else
        {
            code_view_check(view, TKUI_ERROR_ARGUMENT);
        }
    }
    else if (view->action == CODE_COMPLETE)
    {
        code_view_hint(view, 1);
    }
    else if (view->action == CODE_GOTO_BRACKET || view->action == CODE_SELECT_TO_BRACKET)
    {
        /* No pair or not yet ready highlighting keeps the current selections. */
        if (tkui_code_editor_goto_bracket(view->controls[CODE_EDITOR],
                                          view->action == CODE_SELECT_TO_BRACKET) < 0)
        {
            code_view_check(view, tkui_app_last_status(view->app));
        }
    }
    else if (view->action >= CODE_GOTO_PARENT_FOLD && view->action <= CODE_GOTO_NEXT_FOLD)
    {
        /* The order of the list items is the same as the editor's order of action. */
        tkui_code_action action = (tkui_code_action)(TKUI_CODE_ACTION_GOTO_PARENT_FOLD +
                                                     (view->action - CODE_GOTO_PARENT_FOLD));
        code_view_check(view, tkui_code_editor_goto_fold(view->controls[CODE_EDITOR], action));
    }
    else if (view->action == CODE_FOLD_ALL_EXCEPT || view->action == CODE_UNFOLD_ALL_EXCEPT)
    {
        code_view_check(view,
                        tkui_code_editor_fold_all_except(view->controls[CODE_EDITOR],
                                                         view->action == CODE_FOLD_ALL_EXCEPT));
    }
    else if (view->action == CODE_FOLD || view->action == CODE_UNFOLD)
    {
        code_view_check(
            view,
            tkui_code_editor_fold_all(view->controls[CODE_EDITOR], view->action == CODE_FOLD));
    }
    else if (view->action >= CODE_TOGGLE_CURRENT_FOLD && view->action <= CODE_UNFOLD_RECURSIVELY)
    {
        /* The common API supports buttons and editor combinations. */
        static const tkui_code_action actions[] = { TKUI_CODE_ACTION_TOGGLE_FOLD,
                                                    TKUI_CODE_ACTION_FOLD_RECURSIVELY,
                                                    TKUI_CODE_ACTION_UNFOLD_RECURSIVELY };
        code_view_check(
            view,
            tkui_code_editor_fold_at_caret(view->controls[CODE_EDITOR],
                                           actions[view->action - CODE_TOGGLE_CURRENT_FOLD]));
    }
    else if (view->action >= CODE_FOLD_LEVEL_1 && view->action <= CODE_FOLD_LEVEL_7)
    {
        /* The list items are numbered in the order of block depth. */
        code_view_check(view,
                        tkui_code_editor_fold_level(view->controls[CODE_EDITOR],
                                                    view->action - CODE_FOLD_LEVEL_1 + 1));
    }
    else
    {
        code_view_check(
            view, tkui_code_editor_apply(view->controls[CODE_EDITOR], code_view_operation, view));
    }
    tkui_focus(view->controls[CODE_EDITOR]);
    code_view_position(view);
}

/**
 * @brief Loads a sample of the selected language with a separate explicit action.
 * @param view Mandatory window state; replacing will undo and discard old annotations.
 * @return Returns nothing; the schema is preserved, annotations are re-created on new lines.
 */
static void code_view_sample(code_view_context *view)
{
    static const char *const samples[TKUI_CODE_LANGUAGE_COUNT] = {
        "/* C99: directive, type, number, string. */\n#include <stddef.h>\n"
        "const double frames[] = { 16.7, 17.2 };\nconst char *title = \"TODO\";\n",
        code_source,
        "# Python: list, string and number.\nframes = [16.7, 17.2]\n"
        "total = sum(frames)\nprint(f\"TODO: {total}\")\n",
        "// JavaScript\nconst frames = [16.7, 17.2];\n"
        "const total = frames[0] + frames[1];\n",
        "// TypeScript\nconst frames: number[] = [16.7, 17.2];\n"
        "const title: string = \"TODO\";\n",
        "// Java\nfinal double[] frames = { 16.7, 17.2 };\nString title = \"TODO\";\n",
        "// C#\nvar frames = new double[] { 16.7, 17.2 };\nstring title = \"TODO\";\n",
        "// Go\npackage main\nvar frames = []float64{16.7, 17.2}\nvar title = \"TODO\"\n",
        "// Rust\nlet frames: [f64; 2] = [16.7, 17.2];\nlet title = \"TODO\";\n",
        "<?php\n// PHP\n$frames = [16.7, 17.2];\n$title = \"TODO\";\n?>\n",
        "// Swift\nlet frames: [Double] = [16.7, 17.2]\nlet title = \"TODO\"\n",
        "// Kotlin\nval frames = listOf(16.7, 17.2)\nval title: String = \"TODO\"\n",
        "# Ruby\nframes = [16.7, 17.2]\ntotal = frames.sum\nputs \"TODO: #{total}\"\n",
        "-- SQL\nSELECT AVG(duration) AS total\nFROM frames\nWHERE duration > 16.7;\n",
        "#!/bin/bash\n# Bash\ntitle=\"TODO\"\nprintf '%s\\n' \"$title\"\n"
    };
    int selected = tkui_combo_box_get_current_index(view->controls[CODE_LANGUAGE]);
    const char *source =
        selected >= 0 && selected < TKUI_CODE_LANGUAGE_COUNT ? samples[selected] : code_source;
    code_view_check(view, tkui_set_text_utf8(view->controls[CODE_EDITOR], source));
    code_view_check(view, code_view_annotations(view));
    code_view_check(view, tkui_code_editor_scroll(view->controls[CODE_EDITOR], 0, 0));
    code_view_position(view);
}

/**
 * @brief Handles panel actions and editor events.
 * @param event A photo of the event is required, borrowed before returning.
 * @param context A mandatory UI thread state that lives until the application is deleted.
 * @return Returns nothing; the result of the action is displayed in the status bar.
 */
static void code_view_event(tkui_event_utf8 *event, void *context)
{
    static const tkui_code_binding binding = { TKUI_CODE_KEY_F6, 0, TKUI_CODE_ACTION_COMPLETE, 0 };
    code_view_context *view = (code_view_context *)context;
    code_control id;
    char error[160];
    if (!view->ready)
    {
        return;
    }
    for (id = 0; id < CODE_CONTROL_COUNT; ++id)
    {
        if (view->controls[id] == event->source)
        {
            break;
        }
    }
    if (id == CODE_CONTROL_COUNT)
    {
        return;
    }
    /* The nested model events should not delete the external command error. */
    if (view->event_depth == 0)
    {
        view->status = TKUI_OK;
    }
    ++view->event_depth;
    if (id == CODE_EDITOR)
    {
        if (event->type == TKUI_CODE_CURSOR_MOVED || event->type == TKUI_CHANGE ||
            event->type == TKUI_CODE_OVERWRITE_CHANGED)
        {
            code_view_position(view);
            if (event->type == TKUI_CHANGE)
            {
                tkui_set_text_utf8(view->controls[CODE_STATUS], "Document changed.");
            }
        }
        else if (event->type == TKUI_CODE_FIND || event->type == TKUI_CODE_REPLACE)
        {
            tkui_widget *field =
                view->controls[event->type == TKUI_CODE_FIND ? CODE_QUERY : CODE_REPLACEMENT];
            tkui_focus(field);
            code_view_check(view, tkui_edit_line_select_all(field));
        }
        else if (event->type == TKUI_CODE_GUTTER_CLICK)
        {
            if (tkui_code_editor_gutter(event->source) == TKUI_CODE_GUTTER_MARKER)
            {
                code_view_check(view, code_view_marks(view, (size_t)event->value));
            }
            tkui_set_text_utf8(
                view->controls[CODE_STATUS],
                "Click the gutter marker to toggle a breakpoint or the arrow to fold a block.");
        }
        else if (event->type == TKUI_CODE_SAVE)
        {
            code_view_save(view);
        }
        else if (event->type == TKUI_CODE_COMPLETE || event->type == TKUI_CODE_HOVER)
        {
            code_view_hint(view, event->type == TKUI_CODE_COMPLETE);
        }
    }
    else if (event->type == TKUI_CHANGE)
    {
        if (id == CODE_LANGUAGE)
        {
            code_view_check(view, code_view_language(view));
            tkui_set_text_utf8(
                view->controls[CODE_STATUS],
                "Language changed. Sample replaces the text. Switching languages preserves history.");
        }
        else if (id == CODE_PRESET || id == CODE_MODE || id == CODE_FONT || id == CODE_PALETTE)
        {
            code_view_appearance(view);
        }
        else if (id == CODE_DISABLED)
        {
            tkui_set_enabled(view->controls[CODE_EDITOR], !tkui_get_checked(event->source));
        }
        else if (id == CODE_READ_ONLY)
        {
            code_view_check(view,
                            tkui_code_editor_set_read_only(view->controls[CODE_EDITOR],
                                                           tkui_get_checked(event->source)));
            code_view_read_only_controls(view);
        }
        else if (id == CODE_ACTION)
        {
            code_view_read_only_controls(view);
        }
        else if (id == CODE_GUIDES || id == CODE_WHITESPACE)
        {
            code_view_check(
                view,
                tkui_code_editor_set_guides(view->controls[CODE_EDITOR],
                                            tkui_get_checked(view->controls[CODE_GUIDES]),
                                            tkui_get_checked(view->controls[CODE_WHITESPACE])));
        }
        else if (id == CODE_SPACES || id == CODE_INDENT || id == CODE_PAIRS || id == CODE_TAB_WIDTH)
        {
            view->action = CODE_CONFIGURE;
            code_view_check(
                view,
                tkui_code_editor_apply(view->controls[CODE_EDITOR], code_view_operation, view));
        }
        else if (id == CODE_ANNOTATIONS)
        {
            code_view_check(view, code_view_annotations(view));
        }
        else if (id == CODE_KEYMAP)
        {
            int enabled = tkui_get_checked(event->source);
            code_view_check(view,
                            tkui_code_editor_set_keymap(view->controls[CODE_EDITOR],
                                                        enabled ? &binding : NULL,
                                                        enabled ? 1 : 0));
        }
        else if (id == CODE_QUERY || id == CODE_REGEX || id == CODE_IGNORE_CASE)
        {
            code_view_search(view, CODE_QUERY);
        }
    }
    else if (event->type == TKUI_CLICK ||
             (event->type == TKUI_EDITING_FINISHED && event->value == TKUI_EDIT_FINISH_ENTER))
    {
        if (id == CODE_FIND || id == CODE_QUERY || id == CODE_REPLACE)
        {
            code_view_search(view, id == CODE_REPLACE ? CODE_REPLACE : CODE_FIND);
        }
        else if (id == CODE_EXECUTE || id == CODE_GOTO || id == CODE_LINE || id == CODE_ACCEPT)
        {
            view->action = id == CODE_EXECUTE
                               ? tkui_combo_box_get_current_index(view->controls[CODE_ACTION])
                               : (id == CODE_ACCEPT ? CODE_INSERT_COMPLETION : CODE_GO_TO_LINE);
            code_view_execute(view);
        }
        else if (id == CODE_SAMPLE)
        {
            code_view_sample(view);
        }
        else if (id == CODE_TOP || id == CODE_BOTTOM)
        {
            const tkui_code_document *document =
                tkui_code_editor_document(view->controls[CODE_EDITOR]);
            code_view_check(view,
                            tkui_code_editor_reveal_range(
                                view->controls[CODE_EDITOR],
                                id == CODE_TOP ? 0 : tkui_code_document_length(document),
                                id == CODE_TOP ? 0 : tkui_code_document_length(document),
                                TKUI_CODE_REVEAL_TOP));
        }
    }
    --view->event_depth;
    if (view->event_depth == 0 && view->status != TKUI_OK)
    {
        snprintf(error,
                 sizeof(error),
                 "Error %d: check the search pattern, line number or snapshot.",
                 (int)view->status);
        tkui_set_text_utf8(view->controls[CODE_STATUS], error);
    }
}

/**
 * @brief Builds a command bar, including duplicate selections, and editor via public API.
 * @param view Required state with app and window created.
 * @return Returns nothing; the first error is stored in status.
 */
static void code_view_build(code_view_context *view)
{
    static const char *const languages[] = { "C",
                                             "C++",
                                             "Python",
                                             "JavaScript",
                                             "TypeScript",
                                             "Java",
                                             "C#",
                                             "Go",
                                             "Rust",
                                             "PHP",
                                             "Swift",
                                             "Kotlin",
                                             "Ruby",
                                             "SQL",
                                             "Bash",
                                             "Custom rules",
                                             "Custom parser: TODO",
                                             "No highlighting" };
    static const char *const modes[] = { "System", "Light", "Dark" };
    static const char *const fonts[] = { "Theme font", "14 DIP", "18 DIP", "22 DIP" };
    static const char *const tabs[] = { "Tab: 2", "Tab: 4", "Tab: 6", "Tab: 8" };
    static const char *const actions[] = { "Undo",
                                           "Redo",
                                           "Select all",
                                           "Comment",
                                           "Indent",
                                           "Outdent",
                                           "Delete word left",
                                           "Delete word right",
                                           "Delete lines",
                                           "Add next match",
                                           "Move last selection (Ctrl+K Ctrl+D)",
                                           "Add previous match",
                                           "Move selection to previous match",
                                           "Select all matches",
                                           "Select lines",
                                           "Expand selection (Shift+Alt+→)",
                                           "Shrink selection (Shift+Alt+←)",
                                           "Insert line below",
                                           "Insert line above",
                                           "Join lines",
                                           "Add carets at line ends",
                                           "Move lines up",
                                           "Move lines down",
                                           "Copy lines up",
                                           "Copy lines down",
                                           "Trim trailing whitespace (Ctrl+K Ctrl+X)",
                                           "Sort lines ascending",
                                           "Sort lines descending",
                                           "Reverse line order",
                                           "Remove duplicate lines",
                                           "Convert indentation to spaces",
                                           "Convert indentation to tabs",
                                           "Line endings: LF",
                                           "Line endings: CRLF",
                                           "Insert final newline",
                                           "Trim trailing blank lines",
                                           "Delete to start of line",
                                           "Delete to end of line",
                                           "Move one identifier part left",
                                           "Move one identifier part right",
                                           "Delete identifier part left",
                                           "Delete identifier part right",
                                           "Add caret above (Ctrl+Alt+↑)",
                                           "Add caret below (Ctrl+Alt+↓)",
                                           "Remove secondary carets (Escape)",
                                           "Transpose adjacent characters (Ctrl+T)",
                                           "Undo selection change (Ctrl+U)",
                                           "Redo caret movement (Ctrl+Shift+U)",
                                           "Add line comments (Ctrl+K Ctrl+C)",
                                           "Remove line comments (Ctrl+K Ctrl+U)",
                                           "Duplicate selection",
                                           "Add 3 carets from the current line",
                                           "Select a 3 × 5 rectangle",
                                           "Suggest completion",
                                           "Save snapshot in memory",
                                           "Restore snapshot",
                                           "Fold all (Ctrl+K Ctrl+0)",
                                           "Unfold all (Ctrl+K Ctrl+J)",
                                           "Toggle fold at caret (Ctrl+K Ctrl+L)",
                                           "Fold block recursively (Ctrl+K Ctrl+[)",
                                           "Unfold block recursively (Ctrl+K Ctrl+])",
                                           "Fold level 1 (Ctrl+K Ctrl+1)",
                                           "Fold level 2 (Ctrl+K Ctrl+2)",
                                           "Fold level 3 (Ctrl+K Ctrl+3)",
                                           "Fold level 4 (Ctrl+K Ctrl+4)",
                                           "Fold level 5 (Ctrl+K Ctrl+5)",
                                           "Fold level 6 (Ctrl+K Ctrl+6)",
                                           "Fold level 7 (Ctrl+K Ctrl+7)",
                                           "Go to matching bracket (Ctrl+Shift+\\)",
                                           "Select to matching bracket",
                                           "Go to parent block",
                                           "Go to previous block",
                                           "Go to next block",
                                           "Fold other blocks (Ctrl+K Ctrl+-)",
                                           "Unfold other blocks (Ctrl+K Ctrl+=)" };
    tkui_widget *root = tkui_window_root(view->window);
    tkui_widget *row;
    tkui_layout layout = tkui_layout_default();
    int preset;
    layout.padding = 16;
    layout.gap = 8;
    code_view_check(view, tkui_set_layout(root, &layout));
    code_view_place(view,
                    tkui_label_utf8(root, "Code View · interactive showcase"),
                    CODE_CONTROL_COUNT,
                    TKUI_FILL,
                    28);

    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_combo(view,
                    row,
                    CODE_LANGUAGE,
                    190,
                    languages,
                    sizeof(languages) / sizeof(languages[0]),
                    TKUI_CODE_LANGUAGE_CPP);
    code_view_place(view, tkui_button_utf8(row, "Load sample / reset"), CODE_SAMPLE, 150, 36);
    code_view_checkbox(view, row, CODE_ANNOTATIONS, "Annotations", 1);
    code_view_checkbox(view, row, CODE_KEYMAP, "F6: completion", 0);
    code_view_checkbox(view, row, CODE_DISABLED, "Disable", 0);
    code_view_checkbox(view, row, CODE_READ_ONLY, "Read-only", 0);

    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_place(view, tkui_combo_box(row), CODE_PRESET, 180, 36);
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        code_view_check(
            view,
            tkui_combo_box_add_item_utf8(view->controls[CODE_PRESET],
                                         tkui_theme_preset_name_utf8((tkui_theme_preset)preset),
                                         NULL));
    }
    code_view_check(
        view, tkui_combo_box_set_current_index(view->controls[CODE_PRESET], TKUI_THEME_TURQUOISE));
    code_view_combo(view, row, CODE_MODE, 145, modes, 3, TKUI_THEME_MODE_LIGHT);
    code_view_combo(view, row, CODE_FONT, 150, fonts, 4, 0);
    code_view_checkbox(view, row, CODE_PALETTE, "Custom token style", 0);

    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_checkbox(view, row, CODE_GUIDES, "Guides", 1);
    code_view_checkbox(view, row, CODE_WHITESPACE, "Spaces", 0);
    code_view_checkbox(view, row, CODE_SPACES, "Tab → spaces", 1);
    code_view_checkbox(view, row, CODE_INDENT, "Auto-indent", 1);
    code_view_checkbox(view, row, CODE_PAIRS, "Auto-pair", 1);
    code_view_combo(view, row, CODE_TAB_WIDTH, 115, tabs, 4, 1);

    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_place(view, tkui_edit_line_utf8(row, "frames"), CODE_QUERY, TKUI_FILL, 36);
    code_view_checkbox(view, row, CODE_REGEX, "RegEx", 0);
    code_view_checkbox(view, row, CODE_IGNORE_CASE, "Ignore case", 0);
    code_view_place(view, tkui_button_utf8(row, "Find next"), CODE_FIND, 140, 36);
    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_place(view, tkui_edit_line_utf8(row, "samples"), CODE_REPLACEMENT, TKUI_FILL, 36);
    code_view_place(view, tkui_button_utf8(row, "Replace all"), CODE_REPLACE, 140, 36);

    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_combo(view, row, CODE_ACTION, 270, actions, sizeof(actions) / sizeof(actions[0]), 0);
    code_view_place(view, tkui_button_utf8(row, "Run"), CODE_EXECUTE, 120, 36);
    code_view_place(view, tkui_edit_line_utf8(row, "11"), CODE_LINE, 65, 36);
    code_view_place(view, tkui_button_utf8(row, "Go to line"), CODE_GOTO, 110, 36);
    code_view_place(view, tkui_button_utf8(row, "Start"), CODE_TOP, 110, 36);
    code_view_place(view, tkui_button_utf8(row, "End"), CODE_BOTTOM, 110, 36);

    code_view_place(
        view, tkui_code_editor_utf8(root, code_source), CODE_EDITOR, TKUI_FILL, TKUI_FILL);
    row = code_view_place(view, tkui_row_layout(root), CODE_CONTROL_COUNT, TKUI_FILL, 36);
    code_view_place(view,
                    tkui_label_utf8(row, "Ctrl+Space: completion · hover over text"),
                    CODE_COMPLETION,
                    TKUI_FILL,
                    36);
    code_view_place(view, tkui_button_utf8(row, "Insert frames"), CODE_ACCEPT, 155, 36);
    code_view_place(view,
                    tkui_label_utf8(root,
                                    "Diagnostics and CodeLens use sample data. "
                                    "Toggle annotations to recreate them."),
                    CODE_STATUS,
                    TKUI_FILL,
                    24);
    code_view_place(view, tkui_label_utf8(root, ""), CODE_POSITION, TKUI_FILL, 24);
    code_view_place(
        view,
        tkui_label_utf8(root,
                        "Ctrl+click: carets · Alt+drag: rectangle · "
                        "Ctrl+L: lines · Ctrl+Enter / Ctrl+Shift+Enter: line below / above"),
        CODE_CONTROL_COUNT,
        TKUI_FILL,
        24);
    code_view_place(view,
                    tkui_label_utf8(root,
                                    "Ctrl+F / Ctrl+H: find / replace · Ctrl+S: snapshot · "
                                    "Ctrl+M: Tab moves focus · Shift+wheel: horizontal scroll"),
                    CODE_CONTROL_COUNT,
                    TKUI_FILL,
                    24);
    if (view->status != TKUI_OK)
    {
        return;
    }
    code_view_check(view, tkui_edit_line_set_max_length(view->controls[CODE_QUERY], 256));
    code_view_check(view, tkui_edit_line_set_max_length(view->controls[CODE_REPLACEMENT], 256));
    code_view_check(view, tkui_edit_line_set_max_length(view->controls[CODE_LINE], 9));
    code_view_check(view,
                    tkui_set_tooltip_utf8(view->controls[CODE_SAMPLE],
                                          "Replaces the text and resets history. "
                                          "Changing the scheme alone preserves the document."));
    code_view_check(view,
                    tkui_set_tooltip_utf8(view->controls[CODE_ACTION],
                                          "The snapshot is held in memory. "
                                          "Restoring it replaces the document and resets undo."));
    code_view_check(view, code_view_language(view));
    code_view_check(view, code_view_annotations(view));
    code_view_check(view, tkui_code_editor_set_guides(view->controls[CODE_EDITOR], 1, 0));
    code_view_appearance(view);
    code_view_position(view);
    view->ready = view->status == TKUI_OK;
}

#endif
