/** @file demo_code_view.h @brief The code editor work tab in the C99 demo. */
#ifndef TACTIK_DEMO_CODE_VIEW_H
#define TACTIK_DEMO_CODE_VIEW_H

#include "../shared/frame_time_source.h"

/**
 * @brief Attaches to the annotation sample a separate diagnostic with a message and code.
 * @param view The live state of the built page belonging to the window.
 * @return Returns nothing, the editor copies all ranges.
 */
static void demo_code_initial_annotations(demo_view *view)
{
    const char *source = demo_frame_source;
    size_t function = (size_t)(strstr(source, "double mean_frame_ms") - source);
    size_t total = (size_t)(strstr(source, "total =") - source);
    size_t sum = (size_t)(strstr(source, "total +=") - source);
    size_t divisor = (size_t)(strstr(source, "/ count;") - source) + 2;
    tkui_code_annotation items[] = {
        { TKUI_CODE_ANNOTATION_FOLD, function, sizeof(demo_frame_source) - 3, NULL, 0 },
        { TKUI_CODE_ANNOTATION_LENS, function, function, "0 references", 0 },
        { TKUI_CODE_ANNOTATION_INLAY, total + 5, total + 5, ": double", 0 },
        { TKUI_CODE_ANNOTATION_BREAKPOINT, sum, sum, NULL, 0 },
        { TKUI_CODE_ANNOTATION_DIFF, total, total, NULL, 0 }
    };
    demo_remember_status(view,
                         tkui_code_editor_set_annotations(
                             view->code_editor, items, sizeof(items) / sizeof(items[0])));
    tkui_code_diagnostic diagnostic = { divisor,
                                        divisor + 5,
                                        TKUI_CODE_DIAGNOSTIC_WARNING,
                                        "Review precision when converting count to double",
                                        "Demo analyzer",
                                        "W001" };
    demo_remember_status(view,
                         tkui_code_editor_set_diagnostics(view->code_editor, &diagnostic, 1, 0));
}

/**
 * @brief Switches the debugger marker, preserving diagnostics, hints, and the state of the wraps.
 * @param view Live page status with editor and result caption.
 * @param line A document line from scratch.
 * @return Returns nothing; if write fails, the old annotations are retained.
 */
static void demo_code_breakpoint(demo_view *view, size_t line)
{
    const tkui_code_document *doc = tkui_code_editor_document(view->code_editor);
    size_t count = 0, i, used = 0;
    const tkui_code_annotation *current = tkui_code_editor_annotations(view->code_editor, &count);
    tkui_code_annotation *items;
    char message[96];
    if (line >= tkui_code_document_line_count(doc) || count >= SIZE_MAX / sizeof(*items))
    {
        return;
    }
    items = (tkui_code_annotation *)tkui_alloc((count + 1) * sizeof(*items));
    if (!items)
    {
        demo_remember_status(view, TKUI_ERROR_MEMORY);
        return;
    }
    for (i = 0; i < count; ++i)
    {
        if (current[i].kind != TKUI_CODE_ANNOTATION_BREAKPOINT ||
            tkui_code_document_line_at(doc, current[i].first) != line)
        {
            items[used++] = current[i];
        }
    }
    if (used == count)
    {
        size_t start = tkui_code_document_line_start(doc, line);
        tkui_code_annotation mark = { TKUI_CODE_ANNOTATION_BREAKPOINT, start, start, NULL, 0 };
        items[used++] = mark;
    }
    demo_remember_status(view, tkui_code_editor_set_annotations(view->code_editor, items, used));
    tkui_free(items);
    demo_utf8_format(message,
                     sizeof(message),
                     "Breakpoint %s on line %zu",
                     used > count ? "set" : "cleared",
                     line + 1);
    demo_remember_status(view, tkui_set_text_utf8(view->code_message, message));
}

/**
 * @brief Shows the position of the main cart and the actual number of selections.
 * @param view The built page of the current window, not NULL.
 * @return Returns nothing; the user coordinates start with a 1.
 */
static void demo_code_position(demo_view *view)
{
    const tkui_code_document *doc = tkui_code_editor_document(view->code_editor);
    size_t pos = tkui_code_document_selection(doc, 0).caret;
    size_t count = tkui_code_document_selection_count(doc);
    char text[128];
    demo_utf8_format(text,
                     sizeof(text),
                     "Ln %zu   Col %zu   |   %zu %s",
                     tkui_code_document_line_at(doc, pos) + 1,
                     tkui_code_document_column(doc, pos) + 1,
                     count,
                     count == 1 ? "cursor" : "cursors");
    demo_remember_status(view, tkui_set_text_utf8(view->code_position, text));
}

/** @brief The three panel actions use the same UTF-8 template and RegEx flags. */
typedef enum demo_code_search_action
{
    DEMO_CODE_COUNT,
    DEMO_CODE_NEXT,
    DEMO_CODE_REPLACE_ALL
} demo_code_search_action;

/**
 * @brief Updates the number of matches, selects the next, or replaces them with a single transaction.
 * @param view The editor page state, not NULL.
 * @param action The selected panel action.
 * @return Returns nothing; errors are displayed next to fields, read-only blocks replacement.
 */
static void demo_code_query(demo_view *view, demo_code_search_action action)
{
    const tkui_code_document *doc = tkui_code_editor_document(view->code_editor);
    unsigned flags = tkui_get_checked(view->code_regex) ? TKUI_CODE_SEARCH_REGEX : 0;
    char query[4 * 257], replacement[4 * 257], text[128];
    const char *message = "Enter a search term";
    size_t count = 0;
    if (action == DEMO_CODE_REPLACE_ALL && tkui_code_editor_get_read_only(view->code_editor))
    {
        demo_remember_status(view, tkui_set_text_utf8(view->code_message, "Read only"));
        return;
    }
    /* Both fields are limited to 256 UTF-16 units. The buffers cover any input encoding. */
    if (!tkui_get_text_utf8(view->code_query, query, sizeof(query)) ||
        !tkui_get_text_utf8(view->code_replacement, replacement, sizeof(replacement)))
    {
        message = "Could not read the search fields";
    }
    else if (*query)
    {
        if (action == DEMO_CODE_REPLACE_ALL)
        {
            tkui_status status =
                tkui_code_editor_replace_all(view->code_editor, query, replacement, flags, &count);
            if (status == TKUI_OK)
            {
                demo_utf8_format(
                    text, sizeof(text), "Replaced %zu %s", count, count == 1 ? "match" : "matches");
                message = text;
            }
            else
            {
                message = "Could not apply the search pattern";
            }
        }
        else if (tkui_code_count_matches(doc, query, flags, &count))
        {
            int found = action == DEMO_CODE_NEXT && count
                            ? tkui_code_editor_find(view->code_editor, query, flags)
                            : 0;
            if (found > 0)
            {
                /* The new match is displayed off-screen with the surrounding context. */
                tkui_code_selection selection = tkui_code_document_selection(doc, 0);
                demo_remember_status(
                    view,
                    tkui_code_editor_reveal_range(view->code_editor,
                                                  selection.anchor,
                                                  selection.caret,
                                                  TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE));
            }
            demo_utf8_format(text, sizeof(text), "%zu %s", count, count == 1 ? "match" : "matches");
            message = found < 0 ? "Could not select this match" : text;
        }
        else
        {
            message = "Invalid search pattern";
        }
    }
    demo_remember_status(view, tkui_set_text_utf8(view->code_message, message));
}

/**
 * @brief Shows custom highlighting and input rules of the C/C++ demo file.
 * @param view A built scene with an editor, not NULL.
 * @return The status of the sequential style and rule installation; the document and history are not changed.
 */
static tkui_status demo_code_custom_syntax(demo_view *view)
{
    static const tkui_code_syntax_rule rules[] = {
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_CUSTOM_FIRST, "FrameStats", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_WORD,
          (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_FIRST + 1),
          "frames",
          NULL,
          0,
          0 },
        { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_COMMENT, "//", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_DIRECTIVE, "#", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING, "\"", "\"", 0, '\\' },
        { TKUI_CODE_SYNTAX_NUMBER, TKUI_CODE_TOKEN_NUMBER, NULL, NULL, 0, 0 }
    };
    static const tkui_code_token_style_entry styles[] = {
        { TKUI_CODE_TOKEN_CUSTOM_FIRST,
          TKUI_CODE_TOKEN_TYPE,
          TKUI_CODE_TOKEN_STYLE_BOLD,
          { 0, 1, 0 } },
        { (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_FIRST + 1),
          TKUI_CODE_TOKEN_KEYWORD,
          TKUI_CODE_TOKEN_STYLE_ITALIC,
          { 0, 0, 1 } }
    };
    tkui_status status = tkui_code_editor_set_editing_rules(view->code_editor, NULL);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_code_editor_set_token_styles(
        view->code_editor, styles, sizeof(styles) / sizeof(styles[0]));
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_code_editor_set_syntax_rules(
        view->code_editor, rules, sizeof(rules) / sizeof(rules[0]));
}

/**
 * @brief Displays a diagnostic message under the cart or pointer in the result row.
 * @param view Borrowed page state, not NULL.
 * @param byte UTF-8 or SIZE_MAX offset when no guidance.
 * @return Returns nothing, copies the displayed text into the entry.
 */
static void demo_code_diagnostic_message(demo_view *view, size_t byte)
{
    const tkui_code_diagnostic *item = tkui_code_editor_diagnostic_at(view->code_editor, byte);
    char text[256];
    if (item)
    {
        demo_utf8_format(text,
                         sizeof(text),
                         "%s %s: %s",
                         item->source ? item->source : "Diagnostic",
                         item->code ? item->code : "",
                         item->message);
    }
    else
    {
        demo_utf8_format(text, sizeof(text), "F8: next diagnostic | Shift+F8: previous");
    }
    demo_remember_status(view, tkui_set_text_utf8(view->code_message, text));
}

/**
 * @brief Enables language selection, search, diagnostic messages, hotkeys and bookmark clicks.
 * @param event The event of the current item, valid only until returned.
 * @param context The borrowed state of the window, not NULL.
 * @return Returns nothing; the commands only modify the demo document.
 */
static void demo_code_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    if (event->source == view->code_editor)
    {
        if (event->type == TKUI_CODE_CURSOR_MOVED)
        {
            demo_code_position(view);
            demo_code_diagnostic_message(
                view,
                tkui_code_document_selection(tkui_code_editor_document(view->code_editor), 0)
                    .caret);
        }
        else if (event->type == TKUI_CODE_HOVER)
        {
            demo_code_diagnostic_message(view, tkui_code_editor_hover(view->code_editor));
        }
        else if (event->type == TKUI_CODE_FIND || event->type == TKUI_CODE_REPLACE)
        {
            tkui_widget *field =
                event->type == TKUI_CODE_FIND ? view->code_query : view->code_replacement;
            tkui_focus(field);
            demo_remember_status(view, tkui_edit_line_select_all(field));
        }
        else if (event->type == TKUI_CODE_GUTTER_CLICK &&
                 tkui_code_editor_gutter(view->code_editor) == TKUI_CODE_GUTTER_MARKER)
        {
            demo_code_breakpoint(view, (size_t)event->value);
        }
        else if (event->type == TKUI_CHANGE)
        {
            demo_remember_status(view, tkui_set_text_utf8(view->code_title, "frame_time.cpp  •"));
            demo_remember_status(view, tkui_set_text_utf8(view->code_message, "Document edited"));
        }
        else if (event->type == TKUI_CODE_SAVE)
        {
            demo_remember_status(
                view, tkui_set_text_utf8(view->code_message, "Save requested for frame_time.cpp"));
        }
    }
    else if (event->source == view->code_language && event->type == TKUI_CHANGE)
    {
        int index = tkui_combo_box_get_current_index(view->code_language);
        if (index == TKUI_CODE_LANGUAGE_COUNT)
        {
            demo_remember_status(view, demo_code_custom_syntax(view));
        }
        else if (index >= 0 && index < TKUI_CODE_LANGUAGE_COUNT)
        {
            /* Changing the layout preserves the text and revision history of the current document. */
            demo_remember_status(
                view, tkui_code_editor_set_language(view->code_editor, (tkui_code_language)index));
        }
    }
    else if ((event->source == view->code_query || event->source == view->code_regex) &&
             event->type == TKUI_CHANGE)
    {
        demo_code_query(view, DEMO_CODE_COUNT);
    }
    else if (event->source == view->code_read_only && event->type == TKUI_CHANGE)
    {
        demo_remember_status(
            view,
            tkui_code_editor_set_read_only(view->code_editor, tkui_get_checked(event->source)));
        int read_only = tkui_code_editor_get_read_only(view->code_editor);
        tkui_set_checked(view->code_read_only, read_only);
        tkui_set_enabled(view->code_replace, !read_only);
        demo_remember_status(view,
                             tkui_set_text_utf8(view->code_message,
                                                read_only ? "Read only: select, copy and search"
                                                          : "Editing enabled"));
    }
    else if (event->source == view->code_whitespace && event->type == TKUI_CHANGE)
    {
        demo_remember_status(
            view,
            tkui_code_editor_set_guides(view->code_editor, 1, tkui_get_checked(event->source)));
    }
    else if ((event->source == view->code_find && event->type == TKUI_CLICK) ||
             (event->source == view->code_query && event->type == TKUI_EDITING_FINISHED &&
              event->value == TKUI_EDIT_FINISH_ENTER))
    {
        demo_code_query(view, DEMO_CODE_NEXT);
    }
    else if (event->source == view->code_replace && event->type == TKUI_CLICK)
    {
        demo_code_query(view, DEMO_CODE_REPLACE_ALL);
    }
}

/**
 * @brief Builds a file page with language selection, search, replace and editor.
 * @param view The C99 gallery state is not NULL.
 * @param page The column of the selected tab, belongs to the window.
 * @return Returns nothing; the first error of the construction is written to the view.
 */
static void demo_build_code_page(demo_view *view, tkui_widget *page)
{
    /* The order of the items is the same as the public list of tkui_code_language. */
    static const char *const languages[TKUI_CODE_LANGUAGE_COUNT] = {
        "C",    "C++", "Python", "JavaScript", "TypeScript", "Java", "C#",  "Go",
        "Rust", "PHP", "Swift",  "Kotlin",     "Ruby",       "SQL",  "Bash"
    };
    tkui_widget *header = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 36, 0, 8);
    tkui_widget *row, *controls[9];
    size_t i;
    view->code_title = demo_label_utf8(view, header, "frame_time.cpp", TKUI_FILL, TKUI_FILL);
    demo_font(view, view->code_title, 20);
    view->code_language = demo_layout(view, tkui_combo_box(header), 150, 36, 0, 0);
    for (i = 0; i < TKUI_CODE_LANGUAGE_COUNT; ++i)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(view->code_language, languages[i], NULL));
    }
    demo_remember_status(view, tkui_combo_box_add_item_utf8(view->code_language, "Custom", NULL));
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->code_language, TKUI_CODE_LANGUAGE_CPP));
    view->code_whitespace =
        demo_layout(view, tkui_checkbox_utf8(header, "Show whitespace"), 182, 32, 0, 0);
    view->code_read_only =
        demo_layout(view, tkui_checkbox_utf8(header, "Read only"), 116, 32, 0, 0);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 38, 0, 8);
    demo_label_utf8(view, row, "Find", 76, 38);
    view->code_query = demo_layout(view, tkui_edit_line_utf8(row, "frames"), TKUI_FILL, 38, 0, 0);
    view->code_regex = demo_layout(view, tkui_checkbox_utf8(row, "RegEx"), 88, 38, 0, 0);
    view->code_find = demo_button_utf8(view, row, "Find next", 112);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 38, 0, 8);
    demo_label_utf8(view, row, "Replace", 76, 38);
    view->code_replacement =
        demo_layout(view, tkui_edit_line_utf8(row, "samples"), TKUI_FILL, 38, 0, 0);
    view->code_replace = demo_button_utf8(view, row, "Replace all", 112);
    demo_remember_status(view, tkui_edit_line_set_max_length(view->code_query, 256));
    demo_remember_status(view, tkui_edit_line_set_max_length(view->code_replacement, 256));
    view->code_editor = demo_layout(
        view, tkui_code_editor_utf8(page, demo_frame_source), TKUI_FILL, TKUI_FILL, 6, 0);
    demo_remember_status(view, tkui_code_editor_set_guides(view->code_editor, 1, 0));
    demo_remember_status(view,
                         tkui_code_editor_set_language(view->code_editor, TKUI_CODE_LANGUAGE_CPP));
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 26, 0, 8);
    view->code_message = demo_label_utf8(view, row, "", TKUI_FILL, 26);
    view->code_position = demo_label_utf8(view, row, "", 228, 26);
    demo_remember_status(view, tkui_set_text_align(view->code_position, TKUI_TEXT_RIGHT));
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Ctrl+Backspace/Delete: delete word    Ctrl+Shift+K: delete line    F8: problem",
            TKUI_FILL,
            28),
        DEMO_MUTED);
    demo_code_initial_annotations(view);
    demo_code_position(view);
    demo_code_query(view, DEMO_CODE_COUNT);
    controls[0] = view->code_editor;
    controls[1] = view->code_query;
    controls[2] = view->code_replacement;
    controls[3] = view->code_find;
    controls[4] = view->code_replace;
    controls[5] = view->code_regex;
    controls[6] = view->code_whitespace;
    controls[7] = view->code_language;
    controls[8] = view->code_read_only;
    for (i = 0; i < sizeof(controls) / sizeof(controls[0]); ++i)
    {
        demo_remember_status(view, tkui_on_event_utf8(controls[i], demo_code_event, view, NULL));
    }
}

#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
/**
 * @brief Checks the scheme and read mode, includes gap markers for frame check.
 * @param view The built scene of the current window.
 * @return Returns nothing; the ordinary smoke continues to check the review.
 */
static void demo_code_smoke_page(demo_view *view)
{
#ifdef _MSC_VER
    char mode[16];
    size_t needed = 0;
    if (!getenv_s(&needed, NULL, 0, "TACTIK_DEMO_SMOKE") && needed <= sizeof(mode) &&
        !getenv_s(&needed, mode, sizeof(mode), "TACTIK_DEMO_SMOKE") &&
        (strcmp(mode, "code") == 0 || strcmp(mode, "code_custom") == 0))
#else
    const char *mode = getenv("TACTIK_DEMO_SMOKE");
    if (mode && (strcmp(mode, "code") == 0 || strcmp(mode, "code_custom") == 0))
#endif
    {
        if (strcmp(mode, "code_custom") == 0)
        {
            /* The choice event uses the same path as the user action. */
            demo_remember_status(
                view,
                tkui_combo_box_set_current_index(view->code_language, TKUI_CODE_LANGUAGE_COUNT));
        }
        demo_remember_status(view,
                             tkui_tab_view_set_current_index(view->pages_parent, DEMO_CODE_PAGE));
        tkui_event_utf8 event;
        memset(&event, 0, sizeof(event));
        event.source = view->code_read_only;
        event.type = TKUI_CHANGE;
        tkui_set_checked(view->code_read_only, 1);
        demo_code_event(&event, view);
        if (!tkui_code_editor_get_read_only(view->code_editor) ||
            tkui_get_enabled(view->code_replace))
        {
            demo_remember_status(view, TKUI_ERROR_VALIDATION);
        }
        tkui_set_checked(view->code_read_only, 0);
        demo_code_event(&event, view);
        event.source = view->code_whitespace;
        tkui_set_checked(view->code_whitespace, 1);
        demo_code_event(&event, view);
        tkui_focus(view->code_editor);
    }
}
#endif
#endif
