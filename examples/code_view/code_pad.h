/** @file code_pad.h @brief A standalone document editor above Code View. */
#ifndef TACTIK_CODE_PAD_H
#define TACTIK_CODE_PAD_H
#include "code_pad_files.h"
#include "tactik/tkui_system.h"
#ifdef _WIN32
#include <shlobj.h>
#endif

/** @brief Application menu and combo commands; are not text model commands. */
typedef enum pad_command
{
    PAD_NEW = TKUI_CODE_ACTION_CUSTOM_FIRST,
    PAD_OPEN,
    PAD_SAVE,
    PAD_SAVE_AS,
    PAD_SAVE_ALL,
    PAD_CLOSE,
    PAD_EXIT,
    PAD_UNDO,
    PAD_CURSOR_UNDO,
    PAD_CURSOR_REDO,
    PAD_REDO,
    PAD_FIND,
    PAD_REPLACE,
    PAD_FIND_NEXT,
    PAD_FIND_PREVIOUS,
    PAD_FIND_SELECT_ALL,
    PAD_REPLACE_NEXT,
    PAD_REPLACE_ALL,
    PAD_HIDE_FIND,
    PAD_NEXT_TAB,
    PAD_PREVIOUS_TAB,
    PAD_GO_TO,
    PAD_LF,
    PAD_CRLF,
    PAD_COMMENT,
    PAD_DELETE_LINE,
    PAD_SELECT_NEXT,
    PAD_MOVE_SELECTION_TO_NEXT_OCCURRENCE,
    PAD_SELECT_PREVIOUS,
    PAD_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE,
    PAD_SELECT_MATCHES,
    PAD_TRIM_TRAILING_WHITESPACE,
    PAD_SORT_LINES_ASCENDING,
    PAD_SORT_LINES_DESCENDING,
    PAD_REVERSE_LINES,
    PAD_DELETE_DUPLICATE_LINES,
    PAD_INDENTATION_TO_SPACES,
    PAD_INDENTATION_TO_TABS,
    PAD_DELETE_TO_LINE_START,
    PAD_DELETE_TO_LINE_END,
    PAD_TRANSPOSE_CHARACTERS,
    PAD_INSERT_FINAL_NEWLINE,
    PAD_TRIM_FINAL_NEWLINES,
    PAD_ADD_LINE_COMMENT,
    PAD_REMOVE_LINE_COMMENT,
    PAD_DUPLICATE_SELECTION,
    PAD_GOTO_BRACKET,
    /* The order of the commands before PAD_UNFOLD_RECURSIVELY matches the action table in pad_execute. */
    PAD_FOLD_CURRENT,
    PAD_UNFOLD_CURRENT,
    PAD_TOGGLE_CURRENT_FOLD,
    PAD_FOLD_RECURSIVELY,
    PAD_UNFOLD_RECURSIVELY,
    PAD_FOLD_ALL,
    PAD_UNFOLD_ALL,
    PAD_FOLD_LEVEL_1,
    PAD_FOLD_LEVEL_7 = PAD_FOLD_LEVEL_1 + 6,
    PAD_FIND_SELECTED_NEXT,
    PAD_FIND_SELECTED_PREVIOUS,
    PAD_TOGGLE_FIND_SCOPE,
    PAD_TOGGLE_OVERWRITE,
    PAD_GOTO_PARENT_FOLD,
    PAD_GOTO_PREVIOUS_FOLD,
    PAD_GOTO_NEXT_FOLD,
    PAD_FOLD_ALL_EXCEPT,
    PAD_UNFOLD_ALL_EXCEPT,
    PAD_FIND_TOGGLE_CASE,
    PAD_FIND_TOGGLE_REGEX,
    PAD_FIND_TOGGLE_WHOLE_WORD,
    PAD_EXPAND_SELECTION,
    PAD_SHRINK_SELECTION,
    PAD_REOPEN_CLOSED,
    PAD_CLOSE_OTHERS,
    PAD_CLOSE_TO_RIGHT,
    PAD_ZOOM_IN,
    PAD_ZOOM_OUT,
    PAD_ZOOM_RESET,
    PAD_FIND_OLDER_QUERY,
    PAD_FIND_NEWER_QUERY,
    PAD_MOVE_TAB_LEFT,
    PAD_MOVE_TAB_RIGHT,
    PAD_REPLACE_OLDER_TEXT,
    PAD_REPLACE_NEWER_TEXT,
    PAD_COPY_FILE_PATH,
    PAD_RELOAD_FILE,
    PAD_CLOSE_ALL,
    PAD_CLOSE_SAVED,
    PAD_GOTO_LAST_EDIT,
    PAD_SELECT_TO_BRACKET,
    PAD_COPY_FILE_NAME,
    PAD_TOGGLE_WHITESPACE,
    PAD_INDENT_WITH_SPACES,
    PAD_INDENT_WITH_TABS,
    PAD_INDENT_WIDTH_1,
    PAD_INDENT_WIDTH_8 = PAD_INDENT_WIDTH_1 + 7,
    PAD_TOGGLE_TAB_FOCUS,
    PAD_TOGGLE_INDENT_GUIDES,
    PAD_RECENT_TAB,
    PAD_FIRST_TAB,
    PAD_LAST_TAB,
    PAD_FULLSCREEN,
    PAD_ZEN_MODE,
    PAD_CENTER_CARET,
    PAD_QUICK_OPEN,
    PAD_PICK_PREVIOUS,
    PAD_PICK_NEXT,
    PAD_PICK_ACCEPT,
    PAD_PICK_CANCEL,
    PAD_COMMAND_PALETTE,
    PAD_REVEAL_FILE,
    PAD_DETECT_INDENTATION,
    PAD_COMMAND_END
} pad_command;

typedef struct pad_view pad_view;

/** @brief History of field from old records to new ones. Owns row and draft. */
typedef struct pad_text_history
{
    char *entries[16];
    char *draft; /**< NULL out of history view. */
    size_t count, index;
} pad_text_history;

/** @brief The document owns the path and the saved snapshot; the tab owns the widgets. */
typedef struct pad_document
{
    pad_view *owner;
    tkui_widget *tab, *editor;
    char *path, *saved;
    unsigned number;
    uint64_t activation; /**< The order of the last tab activation, zero to the first display. */
    pad_encoding encoding, saved_encoding;
    int language, dirty;
    uint64_t disk_hash;
    uint64_t loaded_revision; /**< Generation of the last full text load. */
    uint64_t
        checked_revision; /**< The dirty cache does not scan the saved text when the cart is moved. */
    pad_encoding checked_encoding;
    size_t disk_size;
    tkui_code_selection
        find_scope; /**< A snapshot of the borders of the selected fragment in UTF-8 bytes. */
    uint64_t find_scope_revision;
    int find_scope_active;
} pad_document;

/** @brief The application state lives until the UI is completed; documents have stable addresses. */
struct pad_view
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *tabs, *menu, *status, *notice, *find_bar, *replace_row;
    tkui_widget *file_tools, *document_tools;
    tkui_widget *picker, *picker_query, *picker_list;
    int picker_palette;

    struct
    {
        int menu_id, command;
    } palette[PAD_COMMAND_END - PAD_NEW];

    size_t palette_count;
    tkui_widget *query, *replacement, *regex, *ignore_case, *whole_word, *line;
    tkui_widget *find_in_selection;
    tkui_widget *language, *encoding, *read_only, *whitespace, *dark;
    tkui_widget *
        buttons[32]; /**< Buttons are linked to fixed command numbers without changing widget_id. */
    pad_document *documents[64];
    char *closed_paths[16]; /**< The paths of recently closed files from old to new. */
    size_t closed_count;
    pad_text_history queries, replacements;
    size_t count;
    unsigned sequence;
    unsigned
        active_number; /**< The number of the last active tab, zero before the first display. */
    uint64_t activation_sequence;
    int hide_indent_guides; /**< Uniform guide configuration for all tabs. */
    int zen_mode;
    int syncing, ready, closing, failed;
};

static const char *const pad_languages[] = { "C",          "C++",  "Python", "JavaScript",
                                             "TypeScript", "Java", "C#",     "Go",
                                             "Rust",       "PHP",  "Swift",  "Kotlin",
                                             "Ruby",       "SQL",  "Bash",   "Plain text" };
static const char *const pad_encodings[] = { "UTF-8", "UTF-8 BOM", "UTF-16 LE", "UTF-16 BE" };

/**
 * @brief Processes application commands and events of its components.
 * @param event The borrowed event before returning, not NULL.
 * @param context The borrowed pad_view, which lives until the application is removed, is not NULL.
 * @return Returns nothing; errors are displayed in the notification bar.
 */
static void pad_event(tkui_event_utf8 *event, void *context);

/**
 * @brief Processes changes to a single document in a stable context.
 * @param event Borrowed editor event, not NULL.
 * @param context The borrowed pad_document, which lives until the tab is removed, is not NULL.
 * @return Returns nothing; synchronizes the state or executes a command.
 */
static void pad_document_event(tkui_event_utf8 *event, void *context);

/**
 * @brief Executes a command from a menu, palette, or key combination.
 * @param view Borrowed UI thread application, not NULL.
 * @param command A permanent pad_command number.
 * @return Returns nothing; the canceled dialog saves the document.
 */
static void pad_execute(pad_view *view, int command);

/**
 * @brief Returns the current document without transferring ownership.
 * @param view Borrowed built application, not NULL.
 * @return Document or NULL if no tab is selected.
 */
static pad_document *pad_current(pad_view *view)
{
    int index = tkui_tab_view_get_current_index(view->tabs);
    return index >= 0 && (size_t)index < view->count ? view->documents[index] : NULL;
}

/**
 * @brief Displays a short message of the operation without a modal window.
 * @param view Borrowed application with notice, not NULL.
 * @param message Borrowing UTF-8 text, copied, not NULL.
 * @return Returns nothing; only changes the notification string.
 */
static void pad_notice(pad_view *view, const char *message)
{
    tkui_set_text_utf8(view->notice, message);
}

/**
 * @brief Removes its own copy of the component text.
 * @param widget A live text component of the UI thread, not NULL.
 * @return UTF-8 for tkui_free or NULL for memory/read error.
 */
static char *pad_text(tkui_widget *widget)
{
    size_t size = tkui_get_text_utf8(widget, NULL, 0);
    char *text = size ? (char *)tkui_alloc(size) : NULL;
    if (text && tkui_get_text_utf8(widget, text, size) != size)
    {
        tkui_free(text);
        text = NULL;
    }
    return text;
}

/**
 * @brief Places the used text at the end of the recent list.
 * @param history The editable history field, not NULL.
 * @param text The UTF-8 string to be passed from pad_text, not NULL; empty substitution is allowed.
 * @return Returns nothing, removes a duplicate, and limits the number of records.
 */
static void pad_remember_text(pad_text_history *history, char *text)
{
    size_t capacity = sizeof(history->entries) / sizeof(*history->entries);
    size_t index = 0;
    while (index < history->count && strcmp(history->entries[index], text))
    {
        ++index;
    }
    if (index == capacity)
    {
        index = 0;
    }
    if (index < history->count)
    {
        tkui_free(history->entries[index]);
        --history->count;
        memmove(history->entries + index,
                history->entries + index + 1,
                (history->count - index) * sizeof(*history->entries));
    }
    history->entries[history->count++] = text;
    tkui_free(history->draft);
    history->draft = NULL;
}

/**
 * @brief Shows the neighboring entry in the history or returns a draft.
 * @param view Borrowed application with a search bar, not NULL.
 * @param history Field history, not NULL; selects a query or replacement field.
 * @param older A non-zero value is moved to the earlier record.
 * @return Returns nothing, save the current text and position on error.
 */
static void pad_recall_text(pad_view *view, pad_text_history *history, int older)
{
    int replace = history == &view->replacements;
    tkui_widget *field = replace ? view->replacement : view->query;
    size_t index = history->draft ? history->index : history->count;
    if ((older && !index) || (!older && index == history->count))
    {
        return;
    }
    char *draft = history->draft ? NULL : pad_text(field);
    if (!draft && !history->draft)
    {
        pad_notice(view, "Could not save the search draft.");
        return;
    }
    index = older ? index - 1 : index + 1;
    const char *text = index == history->count ? history->draft : history->entries[index];
    if (tkui_set_text_utf8(field, text) != TKUI_OK)
    {
        tkui_free(draft);
        pad_notice(view, "Could not restore the text from history.");
        return;
    }
    if (draft)
    {
        history->draft = draft;
    }
    history->index = index;
    if (index == history->count)
    {
        tkui_free(history->draft);
        history->draft = NULL;
    }
    tkui_set_visible(view->find_bar, 1);
    if (replace)
    {
        tkui_set_visible(view->replace_row, 1);
    }
    tkui_focus(field);
    tkui_edit_line_select_all(field);
}

/**
 * @brief Releases records and draft history after exiting the application.
 * @param history Changeable history, not NULL.
 * @return Nothing returns; the story becomes empty.
 */
static void pad_clear_history(pad_text_history *history)
{
    while (history->count)
    {
        tkui_free(history->entries[--history->count]);
    }
    tkui_free(history->draft);
    history->draft = NULL;
}

/**
 * @brief Hashes bytes to detect external changes before saving.
 * @param bytes Borrowing bytes before returning, not NULL.
 * @param size Size in bytes, zero is allowed.
 * @return 64-bit FNV-1a; size checked separately, no cryptographic guarantee.
 */
static uint64_t pad_hash(const unsigned char *bytes, size_t size)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    size_t i;
    for (i = 0; i < size; ++i)
    {
        hash = (hash ^ bytes[i]) * UINT64_C(1099511628211);
    }
    return hash;
}

/**
 * @brief Compares the model contents with the text snapshot without allocating memory.
 * @param model Borrowed UI thread model, not NULL.
 * @param text Borrowed UTF-8 with a terminating NUL, not NULL.
 * @return 1 if bytes are completely matched, otherwise 0.
 */
static int pad_matches_text(const tkui_code_document *model, const char *text)
{
    size_t length = tkui_code_document_length(model), offset = 0;
    char buffer[4096];
    if (strlen(text) != length)
    {
        return 0;
    }
    while (offset < length)
    {
        size_t count = length - offset < sizeof(buffer) ? length - offset : sizeof(buffer);
        if (tkui_code_document_read(model, offset, buffer, count) != count ||
            memcmp(buffer, text + offset, count))
        {
            return 0;
        }
        offset += count;
    }
    return 1;
}

/**
 * @brief Compares the document with the saved snapshot for revision and encoding.
 * @param doc The borrowed live document with the saved snapshot is not NULL.
 * @return 1 if text or encoding is distinguished, otherwise 0.
 */
static int pad_is_dirty(pad_document *doc)
{
    const tkui_code_document *model = tkui_code_editor_document(doc->editor);
    uint64_t revision = tkui_code_document_revision(model);
    if (doc->checked_revision != revision || doc->checked_encoding != doc->encoding)
    {
        doc->checked_revision = revision;
        doc->checked_encoding = doc->encoding;
        doc->dirty = doc->encoding != doc->saved_encoding || !pad_matches_text(model, doc->saved);
    }
    return doc->dirty;
}

/**
 * @brief Returns the short filename without changing the path string.
 * @param doc Borrowed document, not NULL.
 * @param buffer Output of new document caption, not NULL, minimum 48 bytes.
 * @return A name borrowed from path or buffer; the lifetime is the source.
 */
static const char *pad_name(pad_document *doc, char *buffer)
{
    if (!doc->path)
    {
        snprintf(buffer, 48, "Untitled %u", doc->number);
        return buffer;
    }
    const char *separator = strrchr(doc->path, '/');
#ifdef _WIN32
    /* In Windows, both separators are allowed; in POSIX, the backslash is included in the name. */
    const char *backslash = strrchr(doc->path, '\\');
    if (backslash && (!separator || backslash > separator))
    {
        separator = backslash;
    }
#endif
    return separator ? separator + 1 : doc->path;
}

/**
 * @brief Shows the location of the saved file in the system file manager.
 * @param doc A borrowed document with a non-empty path, not NULL.
 * @return 1 if the system accepted the request, otherwise 0.
 */
static int pad_reveal_file(pad_document *doc)
{
#ifdef _WIN32
    wchar_t *path = pad_wide(doc->path);
    PIDLIST_ABSOLUTE item = NULL;
    HRESULT init = path ? CoInitializeEx(NULL, COINIT_APARTMENTTHREADED) : E_OUTOFMEMORY;
    HRESULT result = init;
    if (SUCCEEDED(init) || init == RPC_E_CHANGED_MODE)
    {
        result = SHParseDisplayName(path, NULL, &item, 0, NULL);
        if (SUCCEEDED(result))
        {
            /* With zero child PIDLs, the driver will select the passed object itself. */
            result = SHOpenFolderAndSelectItems(item, 0, NULL, 0);
        }
        /* PIDL allows unaligned address, exemption does not read content. */
        CoTaskMemFree((void *)item);
        if (SUCCEEDED(init))
        {
            CoUninitialize();
        }
    }
    tkui_free(path);
    return SUCCEEDED(result);
#else
    static const char hex[] = "0123456789ABCDEF";
    char name_buffer[48];
    size_t parent = (size_t)(pad_name(doc, name_buffer) - doc->path);
    int relative = doc->path[0] != '/';
    char *cwd = relative ? tkui_working_directory_utf8() : NULL;
    size_t prefix = cwd ? strlen(cwd) : 0;
    char *url = NULL;
    int result = 0;
    if ((!relative || cwd) && parent <= (SIZE_MAX - 8) / 3 && prefix <= (SIZE_MAX - 8) / 3 - parent)
    {
        url = (char *)tkui_alloc(8 + 3 * (prefix + parent));
    }
    if (url)
    {
        size_t used = 7;
        memcpy(url, "file://", used);
        /* Encode the path bytes so that space, # and % do not change the meaning of the URI. */
        for (size_t i = 0; i < prefix + parent; ++i)
        {
            unsigned char byte = (unsigned char)(i < prefix ? cwd[i] : doc->path[i - prefix]);
            if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
                (byte >= '0' && byte <= '9') || byte == '/' || byte == '-' || byte == '_' ||
                byte == '.' || byte == '~')
            {
                url[used++] = (char)byte;
            }
            else
            {
                url[used++] = '%';
                url[used++] = hex[byte >> 4];
                url[used++] = hex[byte & 15];
            }
        }
        url[used] = 0;
        result = tkui_open_url_utf8(url) == TKUI_OK;
    }
    tkui_free(url);
    tkui_free(cwd);
    return result;
#endif
}

/**
 * @brief Updates the caption and change log of a single tab, including the inactive tab.
 * @param doc Borrowed live UI thread document, not NULL.
 * @return Returns nothing; memory refusal retains the previous caption.
 */
static void pad_header(pad_document *doc)
{
    char temporary[48];
    const char *name = pad_name(doc, temporary);
    size_t size = strlen(name) + 4;
    char *title = (char *)tkui_alloc(size);
    doc->dirty = pad_is_dirty(doc);
    if (title)
    {
        snprintf(title, size, "%s%s", doc->dirty ? "* " : "", name);
        tkui_set_text_utf8(doc->tab, title);
        tkui_free(title);
    }
}

/**
 * @brief Updates the tab, title, document settings, and search box.
 * @param view Built application UI thread, not NULL.
 * @return It does not return anything; it does not change the text, history, or focus.
 */
static void pad_refresh(pad_view *view)
{
    pad_document *doc = pad_current(view);
    const tkui_code_document *model;
    tkui_code_selection selection;
    char temporary[48], status[448];
    const char *name;
    char *title;
    size_t size;
    if (!doc || view->syncing || view->closing)
    {
        return;
    }
    if (view->active_number != doc->number)
    {
        view->active_number = doc->number;
        doc->activation = ++view->activation_sequence;
    }
    view->syncing = 1;
    pad_header(doc);
    name = pad_name(doc, temporary);
    size = strlen(doc->path ? doc->path : name) + 64;
    title = (char *)tkui_alloc(size);
    if (title)
    {
        snprintf(
            title, size, "%s%s — Code Pad", doc->dirty ? "* " : "", doc->path ? doc->path : name);
        tkui_set_text_utf8((tkui_widget *)view->window, title);
        tkui_free(title);
    }
    tkui_combo_box_set_current_index(view->language, doc->language);
    tkui_combo_box_set_current_index(view->encoding, doc->encoding);
    tkui_set_checked(view->read_only, tkui_code_editor_get_read_only(doc->editor));
    model = tkui_code_editor_document(doc->editor);
    tkui_set_checked(view->find_in_selection, doc->find_scope_active);
    selection = tkui_code_document_selection(model, 0);
    snprintf(
        status,
        sizeof(status),
        "Line %zu, column %zu   |   Lines: %zu   |   UTF-8 bytes: %zu   |   Carets: %zu   |   %s   |   %s: %u%s%s%s",
        tkui_code_document_line_at(model, selection.caret) + 1,
        tkui_code_document_column(model, selection.caret) + 1,
        tkui_code_document_line_count(model),
        tkui_code_document_length(model),
        tkui_code_document_selection_count(model),
        pad_encodings[doc->encoding],
        tkui_code_document_indents_with_spaces(model) ? "Spaces" : "TAB",
        tkui_code_document_tab_width(model),
        tkui_code_editor_get_tab_focus(doc->editor) ? "   |   Tab moves focus" : "",
        tkui_code_editor_get_overwrite(doc->editor) ? "   |   Overwrite" : "",
        tkui_code_editor_get_read_only(doc->editor) ? "   |   Read-only" : "");
    tkui_set_text_utf8(view->status, status);
    view->syncing = 0;
}

/**
 * @brief Hosts and connects to the single application handler.
 * @param view The state of the application that saves failed is not NULL.
 * @param widget New component in the tree ownership; NULL sets an error.
 * @param width The width in DIP, TKUI_FILL or TKUI_AUTO.
 * @param height Height in DIP, TKUI_FILL or TKUI_AUTO.
 * @return Borrowed component or NULL on error.
 */
static tkui_widget *pad_place(pad_view *view, tkui_widget *widget, int width, int height)
{
    tkui_layout layout = tkui_layout_default();
    layout.width = width;
    layout.height = height;
    layout.gap = 6;
    if (!widget || tkui_set_layout(widget, &layout) != TKUI_OK ||
        tkui_on_event_utf8(widget, pad_event, view, NULL) != TKUI_OK)
    {
        view->failed = 1;
    }
    return widget;
}

/**
 * @brief Creates a command button without transferring ownership of the state.
 * @param view Borrowed application, not NULL.
 * @param parent The tree container that owns the button is not NULL.
 * @param text The copyable caption is UTF-8, not NULL.
 * @param command The constant number of the pad_command command.
 * @return Returns nothing; preparation errors are recorded in failed.
 */
static void pad_button(pad_view *view, tkui_widget *parent, const char *text, int command)
{
    tkui_widget *button = pad_place(view, tkui_button_utf8(parent, text), TKUI_AUTO, 32);
    if (button)
    {
        view->buttons[command - PAD_NEW] = button;
    }
}

/**
 * @brief Sets the language independently for one tab.
 * @param doc A non-null, borrowed document on its UI thread.
 * @param language Index 0..15, the last one means plain text.
 * @return Configuration status, previous index is retained on failure.
 */
static tkui_status pad_set_language(pad_document *doc, int language)
{
    tkui_status status;
    if (language < 0 || language > TKUI_CODE_LANGUAGE_COUNT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (language == TKUI_CODE_LANGUAGE_COUNT)
    {
        tkui_code_editing_rules plain = { NULL, NULL, NULL, NULL, 0 };
        status = tkui_code_editor_set_syntax_rules(doc->editor, NULL, 0);
        if (status == TKUI_OK)
        {
            status = tkui_code_editor_set_editing_rules(doc->editor, &plain);
        }
    }
    else
    {
        status = tkui_code_editor_set_language(doc->editor, (tkui_code_language)language);
    }
    if (status == TKUI_OK)
    {
        doc->language = language;
    }
    return status;
}

/**
 * @brief Selects one of the built-in name extension schemes.
 * @param path Borrowed path UTF-8, not NULL.
 * @return Language index 0..15, plain text for unknown extension.
 */
static int pad_detect_language(const char *path)
{
    static const char *const extensions[] = { "c",  "cpp", "js",  "ts",    "py", "java", "cs",
                                              "go", "rs",  "php", "swift", "kt", "rb",   "sql",
                                              "sh", "h",   "hpp", "cxx",   "cc", "jsx",  "tsx" };
    static const int languages[] = { 0,  1,  3,  4,  2, 5, 6, 7, 8, 9, 10,
                                     11, 12, 13, 14, 0, 1, 1, 1, 3, 4 };
    const char *extension = strrchr(path, '.');
    char lower[16];
    size_t i, length;
    if (!extension || (length = strlen(++extension)) >= sizeof(lower))
    {
        return TKUI_CODE_LANGUAGE_COUNT;
    }
    for (i = 0; i <= length; ++i)
    {
        char c = extension[i];
        lower[i] = c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
    }
    for (i = 0; i < sizeof(languages) / sizeof(languages[0]); ++i)
    {
        if (!strcmp(lower, extensions[i]))
        {
            return languages[i];
        }
    }
    return TKUI_CODE_LANGUAGE_COUNT;
}

/**
 * @brief Creates an independent tab with its own document and history.
 * @param view Borrowed application with tabs, not NULL.
 * @param text Borrowing strict UTF-8, copied, not NULL.
 * @param path The path of the existing document to be copied; NULL for the new one.
 * @param encoding Encoding of the saved image.
 * @return New document or NULL when failed/reaching the 64 tab limit.
 */
static pad_document *pad_add(pad_view *view,
                             const char *text,
                             const char *path,
                             pad_encoding encoding)
{
    static const tkui_code_binding bindings[] = {
        { 'n', TKUI_CODE_KEY_CTRL, PAD_NEW, 0 },
        { 'p', TKUI_CODE_KEY_CTRL, PAD_QUICK_OPEN, 0 },
        { 'p', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, PAD_COMMAND_PALETTE, 0 },
        { TKUI_CODE_KEY_F1, 0, PAD_COMMAND_PALETTE, 0 },
        { TKUI_CODE_KEY_F11, 0, PAD_FULLSCREEN, 0 },
        { 'z', TKUI_CODE_KEY_AFTER_CTRL_K, PAD_ZEN_MODE, 0 },
        { 'l', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT | TKUI_CODE_KEY_ALT, PAD_CENTER_CARET, 0 },
        { 'o', TKUI_CODE_KEY_CTRL, PAD_OPEN, 0 },
        { 'w', TKUI_CODE_KEY_CTRL, PAD_CLOSE, 0 },
        { TKUI_CODE_KEY_F4, TKUI_CODE_KEY_CTRL, PAD_CLOSE, 0 },
        { 'w', TKUI_CODE_KEY_AFTER_CTRL_K, PAD_CLOSE_ALL, 0 },
        { 'w', TKUI_CODE_KEY_AFTER_CTRL_K | TKUI_CODE_KEY_CTRL, PAD_CLOSE_ALL, 0 },
        { 't', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, PAD_REOPEN_CLOSED, 0 },
        /* The text size changes in the active tab and does not affect the rest of the interface. */
        { '=', TKUI_CODE_KEY_CTRL, PAD_ZOOM_IN, 0 },
        { '-', TKUI_CODE_KEY_CTRL, PAD_ZOOM_OUT, 0 },
        { '0', TKUI_CODE_KEY_CTRL, PAD_ZOOM_RESET, 0 },
        { 's', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, PAD_SAVE_AS, 0 },
        { 's', TKUI_CODE_KEY_AFTER_CTRL_K, PAD_SAVE_ALL, 0 },
        { 'p', TKUI_CODE_KEY_AFTER_CTRL_K, PAD_COPY_FILE_PATH, 0 },
        { 'r', TKUI_CODE_KEY_AFTER_CTRL_K, PAD_REVEAL_FILE, 0 },
        { 'r', TKUI_CODE_KEY_AFTER_CTRL_K | TKUI_CODE_KEY_CTRL, PAD_REVEAL_FILE, 0 },
        { TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_CTRL, PAD_NEXT_TAB, 0 },
        /* Ctrl+Tab takes the tab bar to the editor. */
        { TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_AFTER_CTRL_K, PAD_RECENT_TAB, 0 },
        { TKUI_CODE_KEY_TAB, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, PAD_PREVIOUS_TAB, 0 },
        /* Page keys switch to the next tab, as in VS Code. */
        { TKUI_CODE_KEY_PAGE_UP, TKUI_CODE_KEY_CTRL, PAD_PREVIOUS_TAB, 0 },
        { TKUI_CODE_KEY_PAGE_DOWN, TKUI_CODE_KEY_CTRL, PAD_NEXT_TAB, 0 },
        { TKUI_CODE_KEY_PAGE_UP, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, PAD_MOVE_TAB_LEFT, 0 },
        { TKUI_CODE_KEY_PAGE_DOWN,
          TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
          PAD_MOVE_TAB_RIGHT,
          0 },
        { 'g', TKUI_CODE_KEY_CTRL, PAD_GO_TO, 0 },
        { 'q', TKUI_CODE_KEY_AFTER_CTRL_K | TKUI_CODE_KEY_CTRL, PAD_GOTO_LAST_EDIT, 0 },
        { 'l', TKUI_CODE_KEY_ALT, PAD_TOGGLE_FIND_SCOPE, 0 },
        /* Search bindings are the same as VS Code for Windows. */
        { 'c', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_CASE, 0 },
        { 'r', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_REGEX, 0 },
        { 'w', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_WHOLE_WORD, 0 },
        { TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_ALT, PAD_FIND_SELECT_ALL, 0 },
        { TKUI_CODE_KEY_F3, 0, PAD_FIND_NEXT, 0 },
        { TKUI_CODE_KEY_F3, TKUI_CODE_KEY_SHIFT, PAD_FIND_PREVIOUS, 0 },
        { TKUI_CODE_KEY_F3, TKUI_CODE_KEY_CTRL, PAD_FIND_SELECTED_NEXT, 0 },
        { TKUI_CODE_KEY_F3,
          TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT,
          PAD_FIND_SELECTED_PREVIOUS,
          0 },
        { TKUI_CODE_KEY_ESCAPE, 0, PAD_HIDE_FIND, 0 }
    };
    pad_document *doc;
    if (view->count == 64)
    {
        pad_notice(view, "Up to 64 documents can be open at once.");
        return NULL;
    }
    doc = (pad_document *)tkui_alloc(sizeof(*doc));
    if (!doc)
    {
        return NULL;
    }
    doc->owner = view;
    doc->saved = pad_copy(text);
    doc->path = path ? pad_copy(path) : NULL;
    doc->encoding = doc->saved_encoding = encoding;
    doc->number = ++view->sequence;
    doc->tab = doc->saved && (!path || doc->path)
                   ? tkui_tab_view_add_item_utf8(view->tabs, "Document")
                   : NULL;
    doc->editor = doc->tab ? tkui_code_editor_utf8(doc->tab, text) : NULL;
    if (doc->editor)
    {
        tkui_layout layout = tkui_layout_default();
        layout.width = layout.height = TKUI_FILL;
        if (tkui_set_layout(doc->editor, &layout) != TKUI_OK ||
            tkui_on_event_utf8(doc->editor, pad_document_event, doc, NULL) != TKUI_OK ||
            tkui_code_editor_set_keymap(
                doc->editor, bindings, sizeof(bindings) / sizeof(bindings[0])) != TKUI_OK ||
            pad_set_language(doc, path ? pad_detect_language(path) : TKUI_CODE_LANGUAGE_COUNT) !=
                TKUI_OK)
        {
            doc->editor = NULL;
        }
    }
    if (!doc->editor)
    {
        if (doc->tab)
        {
            tkui_tab_view_remove_item(view->tabs, (int)view->count);
        }
        tkui_free(doc->path);
        tkui_free(doc->saved);
        tkui_free(doc);
        pad_notice(view, "Could not create the document.");
        return NULL;
    }
    doc->loaded_revision = tkui_code_document_revision(tkui_code_editor_document(doc->editor));
    view->documents[view->count++] = doc;
    tkui_tab_view_item_set_closable(doc->tab, 1);
    tkui_code_editor_set_guides(
        doc->editor, !view->hide_indent_guides, tkui_get_checked(view->whitespace));
    tkui_tab_view_set_current_index(view->tabs, (int)view->count - 1);
    pad_refresh(view);
    tkui_focus(doc->editor);
    return doc;
}

/**
 * @brief Changes the font size of the active editor in one DIP increments.
 * @param view Borrowed application, not NULL.
 * @param editor Borrowed Code View of active tab, not NULL.
 * @param command PAD_ZOOM_IN, PAD_ZOOM_OUT or PAD_ZOOM_RESET.
 * @return Returns nothing, restores focus, and reports an error changing style.
 */
static void pad_zoom(pad_view *view, tkui_widget *editor, int command)
{
    tkui_style style = tkui_get_style(editor);
    if (command == PAD_ZOOM_RESET)
    {
        style.override_mask &= ~TKUI_STYLE_FONT_SIZE;
    }
    else
    {
        int size = (style.override_mask & TKUI_STYLE_FONT_SIZE)
                       ? style.font_size
                       : tkui_app_effective_theme(view->app, NULL).font_size;
        size += command == PAD_ZOOM_IN ? 1 : -1;
        /* Limit the size to a range suitable for a multiline editor. */
        if (size >= 8 && size <= 48)
        {
            style.override_mask |= TKUI_STYLE_FONT_SIZE;
            style.font_size = size;
        }
    }
    if (tkui_set_style(editor, &style) != TKUI_OK)
    {
        pad_notice(view, "Could not change the editor font size.");
    }
    tkui_focus(editor);
}

/**
 * @brief Opens a file or activates an already opened tab in the same path.
 * @param view A non-null, live application on its UI thread.
 * @param path Borrowing UTF-8 path of an existing file, not NULL.
 * @return 1 when opened/activated, otherwise 0 with message in the notification bar.
 */
static int pad_open_path(pad_view *view, const char *path)
{
    char *full = pad_path(path), *text;
    unsigned char *bytes;
    size_t size, i;
    pad_encoding encoding;
    pad_document *doc;
    if (!full)
    {
        pad_notice(view, "Could not process the file path.");
        return 0;
    }
    for (i = 0; i < view->count; ++i)
    {
        if (view->documents[i]->path && pad_same_path(view->documents[i]->path, full))
        {
            tkui_tab_view_set_current_index(view->tabs, (int)i);
            pad_refresh(view);
            tkui_focus(view->documents[i]->editor);
            tkui_free(full);
            return 1;
        }
    }
    bytes = pad_read(full, &size);
    text = bytes ? pad_decode(bytes, size, &encoding) : NULL;
    doc = text ? pad_add(view, text, full, encoding) : NULL;
    if (doc)
    {
        doc->disk_hash = pad_hash(bytes, size);
        doc->disk_size = size;
        pad_notice(view, "File opened.");
    }
    else
    {
        pad_notice(
            view,
            "Cannot open file. Use UTF-8 or UTF-16 with a BOM, no NUL bytes, and at most 64 MiB.");
    }
    tkui_free(text);
    tkui_free(bytes);
    tkui_free(full);
    return doc != NULL;
}

/**
 * @brief Rereads the file of the active tab and takes a new disk image.
 * @param view A non-null, live application on its UI thread.
 * @param doc Borrowed file document, not NULL.
 * @return 1 after taking a picture or when the text matches, 0 if there is an error.
 * @note The calling command confirms the loss of unsaved changes before reading.
 */
static int pad_reload_file(pad_view *view, pad_document *doc)
{
    const tkui_code_document *model = tkui_code_editor_document(doc->editor);
    size_t size;
    pad_encoding encoding;
    unsigned char *bytes = pad_read(doc->path, &size);
    char *text = bytes ? pad_decode(bytes, size, &encoding) : NULL;
    if (!text)
    {
        tkui_free(bytes);
        pad_notice(view, "Could not reload the file. The tab still contains your previous text.");
        return 0;
    }
    /* Text matching preserves the carts and the edit history. */
    if (!pad_matches_text(model, text))
    {
        if (tkui_set_text_utf8(doc->editor, text) != TKUI_OK)
        {
            tkui_free(text);
            tkui_free(bytes);
            pad_notice(view, "Could not load the file contents.");
            return 0;
        }
        doc->loaded_revision = tkui_code_document_revision(model);
    }
    tkui_free(doc->saved);
    doc->saved = text;
    doc->encoding = doc->saved_encoding = encoding;
    doc->checked_revision = 0;
    doc->disk_hash = pad_hash(bytes, size);
    doc->disk_size = size;
    doc->find_scope_active = 0;
    tkui_free(bytes);
    pad_header(doc);
    pad_refresh(view);
    tkui_focus(doc->editor);
    pad_notice(view, "File reloaded from disk.");
    return 1;
}

/**
 * @brief Saves the snapshot to the specified path after checking other open tabs.
 * @param view A non-null, live application on its UI thread.
 * @param doc The live document of this application, not NULL.
 * @param path The borrowed path of the UTF-8 target, not NULL; the caller confirms the replacement.
 * @return 1 after successful recording and taking a picture, 0 if failure without taking a dirty.
 */
static int pad_save_path(pad_view *view, pad_document *doc, const char *path)
{
    char *full = pad_path(path), *text = pad_text(doc->editor);
    unsigned char *bytes = NULL;
    size_t size, i;
    int detect_language = !doc->path || (full && !pad_same_path(doc->path, full));
    if (full && text)
    {
        for (i = 0; i < view->count; ++i)
        {
            pad_document *other = view->documents[i];
            if (other != doc && other->path && pad_same_path(other->path, full))
            {
                pad_notice(
                    view,
                    "This file is open in another tab. Save that tab or choose a different name.");
                tkui_free(full);
                tkui_free(text);
                return 0;
            }
        }
        bytes = pad_encode(text, doc->encoding, &size);
    }
    if (!bytes || !pad_write(full, bytes, size))
    {
        tkui_free(full);
        tkui_free(text);
        tkui_free(bytes);
        pad_notice(view, "Could not save the file. The document is still open.");
        return 0;
    }
    tkui_free(doc->path);
    tkui_free(doc->saved);
    doc->path = full;
    doc->saved = text;
    doc->saved_encoding = doc->encoding;
    doc->checked_revision = 0;
    doc->disk_hash = pad_hash(bytes, size);
    doc->disk_size = size;
    tkui_free(bytes);
    if (detect_language)
    {
        pad_set_language(doc, pad_detect_language(full));
    }
    pad_header(doc);
    pad_refresh(view);
    pad_notice(view, "File saved.");
    return 1;
}

/**
 * @brief Selects a save path or saves the current one after checking the external revision.
 * @param view A non-null, live application on its UI thread.
 * @param doc The document of this application is not NULL.
 * @param save_as A non-zero value always indicates a system path choice.
 * @return 1 for save; 0 for undo, conflict, or error.
 */
static int pad_save(pad_view *view, pad_document *doc, int save_as)
{
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selection = { 0 };
    int result = 0;
    if (!save_as && doc->path)
    {
        size_t size;
        unsigned char *disk = pad_read(doc->path, &size);
        int unchanged = disk && size == doc->disk_size && pad_hash(disk, size) == doc->disk_hash;
        tkui_free(disk);
        if (!unchanged &&
            tkui_message_box_utf8(view->app,
                                  view->window,
                                  "File changed on disk",
                                  "Overwrite the external file with the current document?",
                                  TKUI_MESSAGE_YES_NO,
                                  TKUI_MESSAGE_ICON_WARNING,
                                  1) != TKUI_DIALOG_YES)
        {
            return 0;
        }
        return pad_save_path(view, doc, doc->path);
    }
    options.mode = TKUI_FILE_DIALOG_SAVE;
    options.title = "Save document";
    options.initial_file_name = doc->path ? doc->path : "document.txt";
    if (tkui_file_dialog_show_utf8(view->app, view->window, &options, &selection) ==
            TKUI_DIALOG_OK &&
        selection.path_count == 1)
    {
        const char *path = selection.paths[0];
        if (!pad_exists(path) || tkui_message_box_utf8(view->app,
                                                       view->window,
                                                       "Replace file?",
                                                       path,
                                                       TKUI_MESSAGE_YES_NO,
                                                       TKUI_MESSAGE_ICON_WARNING,
                                                       1) == TKUI_DIALOG_YES)
        {
            result = pad_save_path(view, doc, path);
        }
    }
    tkui_file_selection_clear_utf8(&selection);
    return result;
}

/**
 * @brief Asks to save the modified document before closing.
 * @param view A non-null, live application on its UI thread.
 * @param doc Borrowed document, not NULL.
 * @return 1 for closure permission, 0 for cancellation or save error.
 */
static int pad_confirm_close(pad_view *view, pad_document *doc)
{
    tkui_dialog_result result;
    char temporary[48];
    if (!pad_is_dirty(doc))
    {
        return 1;
    }
    result = tkui_message_box_utf8(view->app,
                                   view->window,
                                   pad_name(doc, temporary),
                                   "Save changes before closing?",
                                   TKUI_MESSAGE_YES_NO_CANCEL,
                                   TKUI_MESSAGE_ICON_QUESTION,
                                   2);
    return result == TKUI_DIALOG_NO || (result == TKUI_DIALOG_YES && pad_save(view, doc, 0));
}

/**
 * @brief Adds the path of the closed file to the reopen history.
 * @param view Borrowed application, not NULL.
 * @param path The UTF-8 or NULL path to pass for an untitled tab.
 * @return Nothing returns, frees the displaced paths.
 */
static void pad_remember_closed(pad_view *view, char *path)
{
    size_t capacity = sizeof(view->closed_paths) / sizeof(*view->closed_paths);
    if (!path)
    {
        return;
    }
    if (view->closed_count == capacity)
    {
        tkui_free(view->closed_paths[0]);
        --view->closed_count;
        memmove(view->closed_paths,
                view->closed_paths + 1,
                view->closed_count * sizeof(*view->closed_paths));
    }
    view->closed_paths[view->closed_count++] = path;
}

/**
 * @brief Closes one tab with a confirmation and creates an empty one instead.
 * @param view A non-null, live application on its UI thread.
 * @param index Tab index 0..count-1; invalid index is ignored.
 * @return 1 if tab is closed, 0 for cancel, incorrect index or widget error.
 */
static int pad_close(pad_view *view, int index)
{
    pad_document *doc;
    if (index < 0 || (size_t)index >= view->count)
    {
        return 0;
    }
    doc = view->documents[index];
    if (!pad_confirm_close(view, doc))
    {
        return 0;
    }
    view->syncing = 1;
    if (tkui_tab_view_remove_item(view->tabs, index) != TKUI_OK)
    {
        view->syncing = 0;
        return 0;
    }
    memmove(view->documents + index,
            view->documents + index + 1,
            (view->count - (size_t)index - 1) * sizeof(*view->documents));
    --view->count;
    pad_remember_closed(view, doc->path);
    tkui_free(doc->saved);
    tkui_free(doc);
    view->syncing = 0;
    if (!view->count)
    {
        pad_add(view, "", NULL, PAD_UTF8);
    }
    pad_refresh(view);
    return 1;
}

/**
 * @brief Closes the tabs to the right or all tabs except the active one.
 * @param view Borrowed application with active tab, not NULL.
 * @param only_right A non-zero value limits the command to the tabs to the right.
 * @return Returns nothing, stops at the first undo or error.
 */
static void pad_close_group(pad_view *view, int only_right)
{
    int current = tkui_tab_view_get_current_index(view->tabs);
    int limit = only_right ? current + 1 : 0;
    int index;
    for (index = (int)view->count - 1; index >= limit; --index)
    {
        if (index != current)
        {
            if (!pad_close(view, index))
            {
                break;
            }
            if (index < current)
            {
                /* After deleting the left, the index of the saved tab decreases. */
                --current;
            }
        }
    }
    tkui_tab_view_set_current_index(view->tabs, current);
    pad_refresh(view);
    tkui_focus(view->documents[current]->editor);
}

/**
 * @brief Places a single-line selection or segment at the cart with RegEx mode.
 * @param view Borrowed application with a search bar, not NULL.
 * @param doc Active borrowed document, not NULL.
 * @param seed_from_caret If the value is non-zero, the empty selection is replaced by a segment to search.
 * @return 1 for substitution, 0 for no single-line sample, -1 for error.
 */
static int pad_seed_search(pad_view *view, const pad_document *doc, int seed_from_caret)
{
    const tkui_code_document *document = tkui_code_editor_document(doc->editor);
    tkui_code_selection selection = tkui_code_document_selection(document, 0);
    size_t first, last, length;
    int regex = tkui_get_checked(view->regex);
    char *text, *pattern;
    tkui_status status;

    if (seed_from_caret && selection.anchor == selection.caret &&
        tkui_code_document_word_range(document, selection.caret, &selection) != TKUI_OK)
    {
        return -1;
    }
    first = selection.anchor < selection.caret ? selection.anchor : selection.caret;
    last = selection.anchor > selection.caret ? selection.anchor : selection.caret;
    length = last - first;
    if (!length ||
        last > tkui_code_document_line_end(document, tkui_code_document_line_at(document, first)))
    {
        return 0;
    }
    if (length > (SIZE_MAX - 1) / (regex ? 3u : 1u))
    {
        return -1;
    }
    /* For RegEx, the source bytes and the shielded pattern are stored in the same buffer. */
    text = tkui_alloc(length * (regex ? 3u : 1u) + 1);
    if (!text)
    {
        return -1;
    }
    if (tkui_code_document_read(document, first, text, length) != length)
    {
        tkui_free(text);
        return -1;
    }
    if (memchr(text, '\r', length))
    {
        tkui_free(text);
        return 0;
    }
    pattern = text;
    if (regex)
    {
        size_t i;
        pattern = text + length;
        char *out = pattern;
        for (i = 0; i < length; ++i)
        {
            if (strchr("\\.^$|?*+()[]", text[i]))
            {
                *out++ = '\\';
            }
            *out++ = text[i];
        }
        *out = '\0';
    }
    else
    {
        text[length] = '\0';
    }
    status = tkui_set_text_utf8(view->query, pattern);
    tkui_free(text);
    return status == TKUI_OK ? 1 : -1;
}

/**
 * @brief Remembers the selected fragment for successive search operations.
 * @param view Borrowed application with a search bar, not NULL.
 * @param doc Active document, not NULL.
 * @param enabled A non-zero value includes a range, zero returns a document search.
 * @return 1 if mode is changed, 0 if one non-empty selection is required.
 */
static int pad_set_find_scope(pad_view *view, pad_document *doc, int enabled)
{
    const tkui_code_document *model = tkui_code_editor_document(doc->editor);
    tkui_code_selection selection = tkui_code_document_selection(model, 0);
    if (enabled &&
        (tkui_code_document_selection_count(model) != 1 || selection.anchor == selection.caret))
    {
        pad_notice(view, "Select a single nonempty range to search.");
        pad_refresh(view);
        return 0;
    }
    if (enabled)
    {
        if (selection.anchor > selection.caret)
        {
            size_t end = selection.anchor;
            selection.anchor = selection.caret;
            selection.caret = end;
        }
        doc->find_scope = selection;
        doc->find_scope_revision = tkui_code_document_revision(model);
    }
    doc->find_scope_active = enabled;
    pad_refresh(view);
    return 1;
}

/**
 * @brief Moves the right border of the area after replacing within it.
 * @param doc The borrowed active document with the enabled area is not NULL.
 * @param model The borrowed model of this document after replacement is not NULL.
 * @param old_length The length of the document before replacing in UTF-8 bytes.
 * @return Returns nothing; leaves the area obsolete when merging boundary graphs.
 */
static void pad_update_find_scope(pad_document *doc,
                                  const tkui_code_document *model,
                                  size_t old_length)
{
    size_t left = doc->find_scope.anchor;
    /* Outside the range, the bytes are not changed; the document tail has the same length. */
    size_t right = tkui_code_document_length(model) - (old_length - doc->find_scope.caret);
    if ((left &&
         tkui_code_document_next(model, tkui_code_document_previous(model, left)) != left) ||
        (right &&
         tkui_code_document_next(model, tkui_code_document_previous(model, right)) != right))
    {
        return;
    }
    doc->find_scope.caret = right;
    doc->find_scope_revision = tkui_code_document_revision(model);
}

/**
 * @brief Performs a search or replace in a document or a saved area.
 * @param view Live application with search bar, not NULL.
 * @param command FIND_NEXT, FIND_PREVIOUS, FIND_SELECT_ALL, REPLACE_NEXT or REPLACE_ALL.
 * @return Returns nothing; the result of the search or atomic replacement is published in the notice.
 */
static void pad_search(pad_view *view, int command)
{
    pad_document *doc = pad_current(view);
    char *query = pad_text(view->query), *replacement = pad_text(view->replacement);
    unsigned flags = (tkui_get_checked(view->regex) ? TKUI_CODE_SEARCH_REGEX : 0) |
                     (tkui_get_checked(view->ignore_case) ? TKUI_CODE_SEARCH_IGNORE_CASE : 0) |
                     (tkui_get_checked(view->whole_word) ? TKUI_CODE_SEARCH_WHOLE_WORD : 0);
    size_t count = 0;
    int found = 0;
    tkui_status status = TKUI_OK;
    if (!doc || !query || !*query || !replacement)
    {
        pad_notice(view, "Enter text or a regular expression to search for.");
    }
    else if ((command == PAD_REPLACE_NEXT || command == PAD_REPLACE_ALL) &&
             tkui_code_editor_get_read_only(doc->editor))
    {
        pad_notice(view, "This document is read-only.");
    }
    else
    {
        const tkui_code_document *model = tkui_code_editor_document(doc->editor);
        const tkui_code_selection *range = NULL;
        size_t old_length = tkui_code_document_length(model);
        if (doc->find_scope_active)
        {
            if (doc->find_scope_revision != tkui_code_document_revision(model))
            {
                /* An outdated fragment should not make a replacement a revision of the entire document. */
                pad_notice(view,
                           "The document changed. Toggle Find in selection to choose a new range.");
                tkui_free(query);
                tkui_free(replacement);
                return;
            }
            range = &doc->find_scope;
        }
        if (command == PAD_FIND_SELECT_ALL)
        {
            status =
                tkui_code_editor_select_matches_in_range(doc->editor, query, flags, range, &count);
        }
        else if (command == PAD_REPLACE_ALL)
        {
            status = tkui_code_editor_replace_all_in_range(
                doc->editor, query, replacement, flags, range, &count);
        }
        else if (command == PAD_REPLACE_NEXT)
        {
            /* If the found text is highlighted, it is replaced first. */
            status =
                tkui_code_editor_replace_next_in_range(doc->editor,
                                                       query,
                                                       replacement,
                                                       flags | TKUI_CODE_SEARCH_REPLACE_CURRENT,
                                                       range,
                                                       &count);
        }
        else
        {
            found = tkui_code_editor_find_in_range(
                doc->editor, query, flags, range, command == PAD_FIND_PREVIOUS);
            if (found > 0)
            {
                tkui_code_selection selection =
                    tkui_code_document_selection(tkui_code_editor_document(doc->editor), 0);
                status = tkui_code_editor_reveal_range(doc->editor,
                                                       selection.anchor,
                                                       selection.caret,
                                                       TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE);
            }
        }
        if (range && status == TKUI_OK &&
            (command == PAD_REPLACE_NEXT || command == PAD_REPLACE_ALL) &&
            tkui_code_document_revision(model) != doc->find_scope_revision)
        {
            pad_update_find_scope(doc, model, old_length);
        }
        if (status != TKUI_OK || found < 0)
        {
            pad_notice(view,
                       "Could not process the pattern, allocate memory or apply the replacement.");
        }
        else if (command == PAD_FIND_SELECT_ALL && count)
        {
            char message[96];
            snprintf(message, sizeof(message), "Matches selected: %zu.", count);
            pad_notice(view, message);
            tkui_focus(doc->editor);
        }
        else if ((command == PAD_REPLACE_ALL || command == PAD_REPLACE_NEXT) && count)
        {
            char message[96];
            snprintf(
                message, sizeof(message), "Replaced %zu matches. Press Ctrl+Z to undo.", count);
            pad_notice(view, message);
        }
        else
        {
            pad_notice(view, found ? "Match found." : "No matches.");
        }
        if (status == TKUI_OK && found >= 0)
        {
            pad_remember_text(&view->queries, query);
            query = NULL;
            if (command == PAD_REPLACE_NEXT || command == PAD_REPLACE_ALL)
            {
                /* Empty substitution is also useful in history: it removes a match. */
                pad_remember_text(&view->replacements, replacement);
                replacement = NULL;
            }
        }
    }
    tkui_free(query);
    tkui_free(replacement);
}

/**
 * @brief Places the cart at the checked position of the document.
 * @param document Borrowed UI thread model, not NULL.
 * @param context Borrowed size_t with byte boundary of grapheme, not NULL.
 * @return The status of the single carriage installation.
 */
static tkui_status pad_select_position(tkui_code_document *document, void *context)
{
    size_t byte = *(const size_t *)context;
    tkui_code_selection selection = { byte, byte };
    return tkui_code_document_set_selections(document, &selection, 1);
}

/**
 * @brief Specifies the indentation of the first non-empty lines, preserving the conflicting settings.
 * @param document Borrowed UI thread model, not NULL.
 * @param width Required input and output width of TAB in columns.
 * @param spaces Required output: 1 for spaces, 0 for tabs.
 * @return 1 for format detection, 0 for insufficient or conflicting data.
 */
static int pad_detect_indentation(const tkui_code_document *document, unsigned *width, int *spaces)
{
    size_t lines = tkui_code_document_line_count(document);
    size_t tabs = 0, indented_with_spaces = 0, previous = 0;
    unsigned votes[9] = { 0 };
    unsigned best = 0;
    int have_previous = 0;

    /* Limit work on large files and skip mixed indentations and blank lines. */
    for (size_t line = 0; line < lines && line < 1000; ++line)
    {
        char sample[64];
        size_t start = tkui_code_document_line_start(document, line);
        size_t length = tkui_code_document_line_end(document, line) - start;
        size_t read = tkui_code_document_read(
            document, start, sample, length < sizeof(sample) ? length : sizeof(sample));
        size_t indent = 0;
        while (indent < read && (sample[indent] == ' ' || sample[indent] == '\t'))
        {
            ++indent;
        }
        if (indent == read)
        {
            continue;
        }
        if (indent && memchr(sample, '\t', indent))
        {
            if (!memchr(sample, ' ', indent))
            {
                ++tabs;
            }
            have_previous = 0;
            continue;
        }
        if (indent)
        {
            ++indented_with_spaces;
        }
        if (have_previous && indent != previous)
        {
            size_t change = indent > previous ? indent - previous : previous - indent;
            if (change >= 2 && change < sizeof(votes) / sizeof(*votes))
            {
                ++votes[change];
            }
        }
        previous = indent;
        have_previous = 1;
    }
    if (tabs > indented_with_spaces)
    {
        /* Tab width cannot be restored by its bytes. */
        *spaces = 0;
        return 1;
    }
    if (tabs == indented_with_spaces)
    {
        return 0;
    }
    for (unsigned candidate = 2; candidate < sizeof(votes) / sizeof(*votes); ++candidate)
    {
        if (votes[candidate] > votes[best])
        {
            best = candidate;
        }
    }
    for (unsigned candidate = 2; candidate < sizeof(votes) / sizeof(*votes); ++candidate)
    {
        if (candidate != best && votes[candidate] == votes[best])
        {
            return 0;
        }
    }
    *width = best;
    *spaces = 1;
    return 1;
}

/**
 * @brief Apply the indentation setting to the active tab model.
 * @param document Borrowed editor model, not NULL.
 * @param context Borrowing an int with a mode, width, or discovery command, not NULL.
 * @return OK, UNSUPPORTED if insufficient data or error; text and highlights are preserved.
 */
static tkui_status pad_set_indentation(tkui_code_document *document, void *context)
{
    int command = *(const int *)context;
    unsigned width = tkui_code_document_tab_width(document);
    int spaces = tkui_code_document_indents_with_spaces(document);
    if (command == PAD_DETECT_INDENTATION)
    {
        if (!pad_detect_indentation(document, &width, &spaces))
        {
            return TKUI_ERROR_UNSUPPORTED;
        }
    }
    else if (command == PAD_INDENT_WITH_SPACES || command == PAD_INDENT_WITH_TABS)
    {
        spaces = command == PAD_INDENT_WITH_SPACES;
    }
    else
    {
        width = (unsigned)(command - PAD_INDENT_WIDTH_1 + 1);
    }
    return tkui_code_document_set_indentation(document, width, spaces);
}

/**
 * @brief Reads a positive signless decimal number and the size_t overflow.
 * @param text A mandatory pointer to a zero-string borrowing. If successful, moves to the first
 * character after the number.
 * @param number Mandatory output of a number, saved in case of error.
 * @return 1 for success, 0 for no digits, zero or overflow.
 */
static int pad_read_position_number(const char **text, size_t *number)
{
    const char *cursor = *text;
    size_t value = 0;
    while (*cursor >= '0' && *cursor <= '9')
    {
        unsigned digit = (unsigned)(*cursor - '0');
        if (value > (SIZE_MAX - digit) / 10)
        {
            return 0;
        }
        value = value * 10 + digit;
        ++cursor;
    }
    if (!value)
    {
        return 0;
    }
    *text = cursor;
    *number = value;
    return 1;
}

/**
 * @brief Parses the transition field and calculates the grapheme boundary for the current document.
 * @param document Borrowed UI thread model, not NULL.
 * @param text A borrowed string with zero or NULL; format "string" or "string:column". Negative
 *     column counts from the end of the line, -1 is the last grapheme. "::number" addresses the
 *     grapheme of the entire document from the beginning or, with a minus sign, from the end.
 * @param byte Mandatory byte offset output, saved on error.
 * @return 1 for success with document row/column limit, 0 for incorrect format.
 */
static int pad_parse_position(const tkui_code_document *document, const char *text, size_t *byte)
{
    size_t line, column = 1;
    size_t lines = tkui_code_document_line_count(document);
    int from_end = 0;
    if (!text)
    {
        return 0;
    }
    if (text[0] == ':' && text[1] == ':')
    {
        text += 2;
        if (*text == '-')
        {
            from_end = 1;
            ++text;
        }
        if (!pad_read_position_number(&text, &column) || *text)
        {
            return 0;
        }
        *byte =
            tkui_code_document_grapheme_offset(document, from_end ? column : column - 1, from_end);
        return 1;
    }
    if (!pad_read_position_number(&text, &line))
    {
        return 0;
    }
    if (line > lines)
    {
        line = lines;
    }
    if (*text == ':')
    {
        ++text;
        if (*text == '-')
        {
            from_end = 1;
            ++text;
        }
        if (!pad_read_position_number(&text, &column))
        {
            return 0;
        }
    }
    if (*text)
    {
        return 0;
    }
    if (from_end)
    {
        size_t end = tkui_code_document_line_end(document, line - 1);
        size_t columns = tkui_code_document_column(document, end);
        column = column <= columns ? columns - column + 1 : 1;
    }
    /* Columns use the same graphic numbering as the status bar. */
    *byte = tkui_code_document_offset(document, line - 1, column - 1);
    return 1;
}

/**
 * @brief Converts LF/CRLF by the common model command, preserving the logical positions of the selections.
 * @param view A non-null, live application on its UI thread.
 * @param crlf A non-zero value selects CRLF, otherwise LF.
 * @return Returns nothing; read-only and memory-waiver keep text.
 */
static void pad_convert_eol(pad_view *view, int crlf)
{
    pad_document *doc = pad_current(view);
    if (!doc || tkui_code_editor_get_read_only(doc->editor))
    {
        return;
    }
    if (tkui_code_editor_command(
            doc->editor, crlf ? TKUI_CODE_EOL_TO_CRLF : TKUI_CODE_EOL_TO_LF, 0) != TKUI_OK)
    {
        pad_notice(view, "Could not convert line endings.");
        return;
    }
    pad_notice(view,
               crlf ? "Line endings: CRLF. Press Ctrl+Z to undo."
                    : "Line endings: LF. Press Ctrl+Z to undo.");
}

/**
 * @brief Apply the guides and space settings to all open tabs.
 * @param view Borrowed built application UI thread, not NULL.
 * @return Returns nothing; updates the layout without changing the text.
 */
static void pad_update_guides(pad_view *view)
{
    int whitespace = tkui_get_checked(view->whitespace);
    for (size_t i = 0; i < view->count; ++i)
    {
        tkui_code_editor_set_guides(
            view->documents[i]->editor, !view->hide_indent_guides, whitespace);
    }
}

/**
 * @brief Fills the panel with menu commands or open tabs on request.
 * @param view Borrowed application with a created panel, not NULL.
 * @return Returns nothing; if the list fails, it saves the results that have already been added.
 */
static void pad_filter_picker(pad_view *view)
{
    char *query = pad_text(view->picker_query);
    int matches = 0;
    tkui_list_box_clear(view->picker_list);
    if (view->picker_palette)
    {
        for (size_t i = 0; query && i < view->palette_count; ++i)
        {
            tkui_menu_item_snapshot_utf8 snapshot = { 0 };
            if (tkui_menu_get_item_utf8(view->menu, view->palette[i].menu_id, &snapshot) != TKUI_OK)
            {
                break;
            }
            if (snapshot.item.enabled &&
                (!*query || tkui_utf8_case_find(snapshot.item.text, query)) &&
                tkui_list_box_add_item_utf8(
                    view->picker_list, snapshot.item.text, &view->palette[i].command) == TKUI_OK)
            {
                ++matches;
            }
            tkui_menu_item_snapshot_clear_utf8(&snapshot);
        }
    }
    else
    {
        for (size_t i = 0; query && i < view->count; ++i)
        {
            pad_document *doc = view->documents[i];
            char buffer[48];
            const char *label = doc->path ? doc->path : pad_name(doc, buffer);
            if (!*query || tkui_utf8_case_find(label, query))
            {
                if (tkui_list_box_add_item_utf8(view->picker_list, label, doc) != TKUI_OK)
                {
                    break;
                }
                ++matches;
            }
        }
    }
    if (matches)
    {
        tkui_list_box_set_current_index(view->picker_list, 0);
    }
    tkui_free(query);
}

/**
 * @brief Controls the quick selection of a document or command via a field and a list.
 * @param view Borrowed application with a created panel, not NULL.
 * @param command PAD_QUICK_OPEN, PAD_COMMAND_PALETTE or PAD_PICK_* command.
 * @return Returns nothing; committing an empty result keeps the list open.
 */
static void pad_pick(pad_view *view, int command)
{
    int index = tkui_list_box_get_current_index(view->picker_list);
    if (command == PAD_QUICK_OPEN || command == PAD_COMMAND_PALETTE)
    {
        view->picker_palette = command == PAD_COMMAND_PALETTE;
        tkui_edit_line_set_placeholder_utf8(view->picker_query,
                                            view->picker_palette ? "Enter a command name"
                                                                 : "Name or path of an open file");
        tkui_set_text_utf8(view->picker_query, "");
        pad_filter_picker(view);
        tkui_set_visible(view->picker, 1);
        tkui_focus(view->picker_query);
    }
    else if (command == PAD_PICK_PREVIOUS || command == PAD_PICK_NEXT)
    {
        int next = index + (command == PAD_PICK_PREVIOUS ? -1 : 1);
        if (next >= 0 && next < tkui_list_box_count(view->picker_list))
        {
            tkui_list_box_set_current_index(view->picker_list, next);
        }
    }
    else if (command == PAD_PICK_CANCEL)
    {
        tkui_set_visible(view->picker, 0);
        if (pad_current(view))
        {
            tkui_focus(pad_current(view)->editor);
        }
    }
    else if (index >= 0)
    {
        void *selected = tkui_list_box_get_item_data(view->picker_list, index);
        if (view->picker_palette && selected)
        {
            tkui_set_visible(view->picker, 0);
            if (pad_current(view))
            {
                tkui_focus(pad_current(view)->editor);
            }
            pad_execute(view, *(const int *)selected);
            return;
        }
        for (size_t i = 0; i < view->count; ++i)
        {
            if (view->documents[i] == selected)
            {
                tkui_set_visible(view->picker, 0);
                tkui_tab_view_set_current_index(view->tabs, (int)i);
                pad_refresh(view);
                tkui_focus(view->documents[i]->editor);
                break;
            }
        }
    }
}

/**
 * @brief Routes menus and combinations, including the selection of the search scope.
 * @param view A non-null, live application on its UI thread.
 * @param command A permanent pad_command number.
 * @return Returns nothing; canceled dialogs do not change documents.
 */
static void pad_execute(pad_view *view, int command)
{
    pad_document *doc = pad_current(view);
    size_t i;
    if (command >= PAD_QUICK_OPEN && command <= PAD_COMMAND_PALETTE)
    {
        pad_pick(view, command);
        return;
    }
    /* Hide the results from other commands that can change the tab list. */
    if (tkui_get_visible(view->picker))
    {
        pad_pick(view, PAD_PICK_CANCEL);
    }
    if (command == PAD_NEW)
    {
        pad_add(view, "", NULL, PAD_UTF8);
    }
    else if (command == PAD_OPEN)
    {
        tkui_file_dialog_options_utf8 options = { 0 };
        tkui_file_selection_utf8 selection = { 0 };
        options.mode = TKUI_FILE_DIALOG_OPEN;
        options.title = "Open documents";
        options.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
        if (tkui_file_dialog_show_utf8(view->app, view->window, &options, &selection) ==
            TKUI_DIALOG_OK)
        {
            for (i = 0; i < selection.path_count; ++i)
            {
                pad_open_path(view, selection.paths[i]);
            }
        }
        tkui_file_selection_clear_utf8(&selection);
    }
    else if (command == PAD_REOPEN_CLOSED)
    {
        if (!view->closed_count)
        {
            pad_notice(view, "No recently closed files.");
        }
        else
        {
            char *path = view->closed_paths[view->closed_count - 1];
            /* In case of failure, the path remains available for retry. */
            if (pad_open_path(view, path))
            {
                --view->closed_count;
                tkui_free(path);
            }
        }
    }
    else if (command == PAD_ZEN_MODE)
    {
        /* Search remains available while the permanent panels and status bar are hidden. */
        view->zen_mode = !view->zen_mode;
        tkui_set_visible(view->menu, !view->zen_mode);
        tkui_set_visible(view->file_tools, !view->zen_mode);
        tkui_set_visible(view->document_tools, !view->zen_mode);
        tkui_set_visible(view->notice, !view->zen_mode);
        tkui_set_visible(view->status, !view->zen_mode);
        if (doc)
        {
            tkui_focus(doc->editor);
        }
    }
    else if (command == PAD_FULLSCREEN)
    {
        int fullscreen;
        /* The window manager can also toggle fullscreen. Read its current state. */
        if (tkui_window_get_fullscreen(view->window, &fullscreen) != TKUI_OK ||
            tkui_window_set_fullscreen(view->window, !fullscreen) != TKUI_OK)
        {
            pad_notice(view, "Could not switch full-screen mode.");
        }
        if (doc)
        {
            tkui_focus(doc->editor);
        }
    }
    else if (command == PAD_EXIT)
    {
        tkui_window_close(view->window);
    }
    else if (command == PAD_TOGGLE_WHITESPACE || command == PAD_TOGGLE_INDENT_GUIDES)
    {
        if (command == PAD_TOGGLE_INDENT_GUIDES)
        {
            view->hide_indent_guides = !view->hide_indent_guides;
        }
        else
        {
            tkui_set_checked(view->whitespace, !tkui_get_checked(view->whitespace));
        }
        /* The flag software installation does not publish TKUI_CHANGE. */
        pad_update_guides(view);
        if (doc)
        {
            tkui_focus(doc->editor);
        }
    }
    else if (doc)
    {
        if (command == PAD_SAVE || command == PAD_SAVE_AS)
        {
            pad_save(view, doc, command == PAD_SAVE_AS);
        }
        else if (command == PAD_SAVE_ALL)
        {
            for (i = 0; i < view->count; ++i)
            {
                if (pad_is_dirty(view->documents[i]) && !pad_save(view, view->documents[i], 0))
                {
                    break;
                }
            }
        }
        else if (command == PAD_COPY_FILE_PATH || command == PAD_COPY_FILE_NAME)
        {
            char buffer[48];
            const int copy_name = command == PAD_COPY_FILE_NAME;
            if (!doc->path)
            {
                pad_notice(view, "Save this tab before copying its path.");
            }
            else if (tkui_clipboard_set_text_utf8(copy_name ? pad_name(doc, buffer) : doc->path) !=
                     TKUI_OK)
            {
                pad_notice(view, "Could not copy the file name or path.");
            }
            else
            {
                pad_notice(view,
                           copy_name ? "Copied the active file name."
                                     : "Copied the active file path.");
            }
        }
        else if (command == PAD_REVEAL_FILE)
        {
            if (!doc->path)
            {
                pad_notice(view, "This tab has no file on disk yet.");
            }
            else if (!pad_reveal_file(doc))
            {
                pad_notice(view, "Could not reveal the file in the system file manager.");
            }
        }
        else if (command == PAD_RELOAD_FILE)
        {
            if (!doc->path)
            {
                pad_notice(view, "This tab has no file on disk yet.");
            }
            else if (!pad_is_dirty(doc) ||
                     tkui_message_box_utf8(view->app,
                                           view->window,
                                           "Reload file",
                                           "Discard unsaved changes and reload the file?",
                                           TKUI_MESSAGE_YES_NO,
                                           TKUI_MESSAGE_ICON_WARNING,
                                           1) == TKUI_DIALOG_YES)
            {
                pad_reload_file(view, doc);
            }
        }
        else if (command == PAD_CLOSE)
        {
            pad_close(view, tkui_tab_view_get_current_index(view->tabs));
        }
        else if (command == PAD_CLOSE_ALL || command == PAD_CLOSE_SAVED)
        {
            /* Bypass only the original tabs: after the last one an empty one is created. */
            for (int index = (int)view->count - 1; index >= 0; --index)
            {
                /* Untitled tabs are excluded: they do not have a saved file yet. */
                pad_document *candidate = view->documents[index];
                if (command == PAD_CLOSE_SAVED && (!candidate->path || pad_is_dirty(candidate)))
                {
                    continue;
                }
                if (!pad_close(view, index))
                {
                    break;
                }
            }
            pad_document *remaining = pad_current(view);
            if (remaining)
            {
                tkui_focus(remaining->editor);
            }
        }
        else if (command == PAD_CLOSE_OTHERS || command == PAD_CLOSE_TO_RIGHT)
        {
            pad_close_group(view, command == PAD_CLOSE_TO_RIGHT);
        }
        else if (command == PAD_ZOOM_IN || command == PAD_ZOOM_OUT || command == PAD_ZOOM_RESET)
        {
            pad_zoom(view, doc->editor, command);
        }
        else if (command == PAD_RECENT_TAB)
        {
            uint64_t latest = 0;
            int recent = -1;
            /* Item numbers may change after you drag or close tabs. */
            for (i = 0; i < view->count; ++i)
            {
                pad_document *candidate = view->documents[i];
                if (candidate != doc && candidate->activation > latest)
                {
                    latest = candidate->activation;
                    recent = (int)i;
                }
            }
            if (recent >= 0)
            {
                tkui_tab_view_set_current_index(view->tabs, recent);
                pad_refresh(view);
                tkui_focus(view->documents[recent]->editor);
            }
        }
        else if (command == PAD_FIRST_TAB || command == PAD_LAST_TAB)
        {
            /* The order of the visible tabs is the same as the order of the documents after the rearrangement. */
            size_t edge = command == PAD_FIRST_TAB ? 0 : view->count - 1;
            tkui_tab_view_set_current_index(view->tabs, (int)edge);
            pad_refresh(view);
            tkui_focus(view->documents[edge]->editor);
        }
        else if (command == PAD_NEXT_TAB || command == PAD_PREVIOUS_TAB)
        {
            size_t current = (size_t)tkui_tab_view_get_current_index(view->tabs);
            size_t next = command == PAD_NEXT_TAB ? (current + 1) % view->count
                                                  : (current + view->count - 1) % view->count;
            tkui_tab_view_set_current_index(view->tabs, (int)next);
            pad_refresh(view);
            tkui_focus(view->documents[next]->editor);
        }
        else if (command == PAD_MOVE_TAB_LEFT || command == PAD_MOVE_TAB_RIGHT)
        {
            int current = tkui_tab_view_get_current_index(view->tabs);
            int next = current + (command == PAD_MOVE_TAB_LEFT ? -1 : 1);
            if (next >= 0 && (size_t)next < view->count)
            {
                /* TAB_REORDERED synchronizes documents in the same way as when dragging. */
                if (tkui_tab_view_move_item(view->tabs, current, next) != TKUI_OK)
                {
                    pad_notice(view, "Could not move the tab.");
                }
            }
        }
        else if (command == PAD_FIND || command == PAD_REPLACE)
        {
            /* Re-call the open panel allows you to continue editing the query. */
            if (!tkui_get_visible(view->find_bar) && pad_seed_search(view, doc, 1) < 0)
            {
                pad_notice(view, "Could not populate the search field.");
            }
            tkui_set_visible(view->find_bar, 1);
            tkui_set_visible(view->replace_row, command == PAD_REPLACE);
            tkui_focus(view->query);
            tkui_edit_line_select_all(view->query);
        }
        else if (command == PAD_HIDE_FIND)
        {
            if (!tkui_get_visible(view->find_bar))
            {
                if (view->zen_mode)
                {
                    pad_execute(view, PAD_ZEN_MODE);
                }
                else
                {
                    /* Returns the standard Escape action when the panels are closed. */
                    tkui_code_editor_command(doc->editor, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 0);
                }
                return;
            }
            for (i = 0; i < view->count; ++i)
            {
                view->documents[i]->find_scope_active = 0;
            }
            pad_refresh(view);
            tkui_set_visible(view->find_bar, 0);
            tkui_set_visible(view->replace_row, 0);
            tkui_free(view->queries.draft);
            view->queries.draft = NULL;
            tkui_free(view->replacements.draft);
            view->replacements.draft = NULL;
            tkui_focus(doc->editor);
        }
        else if (command == PAD_FIND_OLDER_QUERY || command == PAD_FIND_NEWER_QUERY)
        {
            pad_recall_text(view, &view->queries, command == PAD_FIND_OLDER_QUERY);
        }
        else if (command == PAD_REPLACE_OLDER_TEXT || command == PAD_REPLACE_NEWER_TEXT)
        {
            pad_recall_text(view, &view->replacements, command == PAD_REPLACE_OLDER_TEXT);
        }
        else if (command == PAD_FIND_TOGGLE_CASE || command == PAD_FIND_TOGGLE_REGEX ||
                 command == PAD_FIND_TOGGLE_WHOLE_WORD)
        {
            tkui_widget *option = view->whole_word;
            if (command == PAD_FIND_TOGGLE_CASE)
            {
                option = view->ignore_case;
            }
            else if (command == PAD_FIND_TOGGLE_REGEX)
            {
                option = view->regex;
            }
            tkui_set_checked(option, !tkui_get_checked(option));
            /* When opened, the substitution uses the already selected RegEx mode. */
            if (!tkui_get_visible(view->find_bar))
            {
                pad_execute(view, PAD_FIND);
            }
        }
        else if (command == PAD_TOGGLE_FIND_SCOPE)
        {
            if (pad_set_find_scope(view, doc, !doc->find_scope_active) && doc->find_scope_active)
            {
                tkui_set_visible(view->find_bar, 1);
                tkui_focus(view->query);
                tkui_edit_line_select_all(view->query);
            }
        }
        else if (command == PAD_FIND_NEXT || command == PAD_FIND_PREVIOUS ||
                 command == PAD_FIND_SELECT_ALL || command == PAD_REPLACE_NEXT ||
                 command == PAD_REPLACE_ALL)
        {
            pad_search(view, command);
        }
        else if (command == PAD_FIND_SELECTED_NEXT || command == PAD_FIND_SELECTED_PREVIOUS)
        {
            int seeded = pad_seed_search(view, doc, 0);
            if (seeded < 0)
            {
                pad_notice(view, "Could not copy the selection into the search field.");
            }
            else if (!seeded)
            {
                pad_notice(view, "Select text within a single line.");
            }
            else
            {
                pad_search(view,
                           command == PAD_FIND_SELECTED_NEXT ? PAD_FIND_NEXT : PAD_FIND_PREVIOUS);
                tkui_focus(doc->editor);
            }
        }
        else if (command == PAD_CENTER_CARET)
        {
            const tkui_code_document *model = tkui_code_editor_document(doc->editor);
            size_t caret = tkui_code_document_selection(model, 0).caret;
            /* Scrolling reveals the hidden row and saves all the carts and selections. */
            if (tkui_code_editor_reveal_range(doc->editor, caret, caret, TKUI_CODE_REVEAL_CENTER) ==
                TKUI_OK)
            {
                tkui_focus(doc->editor);
            }
        }
        else if (command == PAD_GOTO_LAST_EDIT)
        {
            const tkui_code_document *model = tkui_code_editor_document(doc->editor);
            size_t start, old_end, new_end;
            if (doc->loaded_revision == tkui_code_document_revision(model) ||
                !tkui_code_document_change(model, &start, &old_end, &new_end))
            {
                pad_notice(view, "No edits in this tab yet.");
            }
            else
            {
                /* After a graph connection, the beginning of the edit may be inside the graph. */
                size_t line = tkui_code_document_line_at(model, start);
                size_t column = tkui_code_document_column(model, start);
                size_t byte = tkui_code_document_offset(model, line, column);
                if (tkui_code_editor_apply(doc->editor, pad_select_position, &byte) == TKUI_OK)
                {
                    tkui_focus(doc->editor);
                }
                else
                {
                    pad_notice(view, "Could not go to the last edit.");
                }
            }
        }
        else if (command == PAD_DETECT_INDENTATION ||
                 (command >= PAD_INDENT_WITH_SPACES && command <= PAD_INDENT_WIDTH_8))
        {
            tkui_status status = tkui_code_editor_apply(doc->editor, pad_set_indentation, &command);
            if (status == TKUI_OK)
            {
                pad_refresh(view);
                tkui_focus(doc->editor);
            }
            else if (status == TKUI_ERROR_UNSUPPORTED && command == PAD_DETECT_INDENTATION)
            {
                pad_notice(view, "Too little text to detect indentation.");
            }
            else
            {
                pad_notice(view, "Could not change indentation settings.");
            }
        }
        else if (command == PAD_GO_TO)
        {
            if (view->zen_mode)
            {
                pad_execute(view, PAD_ZEN_MODE);
            }
            tkui_focus(view->line);
            tkui_edit_line_select_all(view->line);
        }
        else if (command == PAD_TOGGLE_TAB_FOCUS)
        {
            if (tkui_code_editor_set_tab_focus(
                    doc->editor, !tkui_code_editor_get_tab_focus(doc->editor)) != TKUI_OK)
            {
                pad_notice(view, "Could not change Tab key behavior.");
            }
            tkui_focus(doc->editor);
        }
        else if (command == PAD_TOGGLE_OVERWRITE)
        {
            if (!tkui_code_editor_get_read_only(doc->editor) &&
                tkui_code_editor_set_overwrite(
                    doc->editor, !tkui_code_editor_get_overwrite(doc->editor)) != TKUI_OK)
            {
                pad_notice(view, "Could not switch overwrite mode.");
            }
        }
        else if (command == PAD_GOTO_BRACKET || command == PAD_SELECT_TO_BRACKET)
        {
            if (tkui_code_editor_goto_bracket(doc->editor, command == PAD_SELECT_TO_BRACKET) < 0)
            {
                pad_notice(view, "Could not go to the matching bracket.");
            }
            tkui_focus(doc->editor);
        }
        else if (command >= PAD_GOTO_PARENT_FOLD && command <= PAD_GOTO_NEXT_FOLD)
        {
            /* The order of the menu items is the same as the editor's order of actions. */
            tkui_code_action action = (tkui_code_action)(TKUI_CODE_ACTION_GOTO_PARENT_FOLD +
                                                         (command - PAD_GOTO_PARENT_FOLD));
            if (tkui_code_editor_goto_fold(doc->editor, action) != TKUI_OK)
            {
                pad_notice(view, "Could not go to the block.");
            }
        }
        else if (command == PAD_FOLD_ALL_EXCEPT || command == PAD_UNFOLD_ALL_EXCEPT)
        {
            if (tkui_code_editor_fold_all_except(doc->editor, command == PAD_FOLD_ALL_EXCEPT) !=
                TKUI_OK)
            {
                pad_notice(view, "Could not change folding.");
            }
        }
        else if (command >= PAD_FOLD_CURRENT && command <= PAD_UNFOLD_ALL)
        {
            /* All the wrap commands are also available when viewing the file. */
            static const tkui_code_action actions[] = { TKUI_CODE_ACTION_FOLD,
                                                        TKUI_CODE_ACTION_UNFOLD,
                                                        TKUI_CODE_ACTION_TOGGLE_FOLD,
                                                        TKUI_CODE_ACTION_FOLD_RECURSIVELY,
                                                        TKUI_CODE_ACTION_UNFOLD_RECURSIVELY };
            tkui_status status =
                command <= PAD_UNFOLD_RECURSIVELY
                    ? tkui_code_editor_fold_at_caret(doc->editor,
                                                     actions[command - PAD_FOLD_CURRENT])
                    : tkui_code_editor_fold_all(doc->editor, command == PAD_FOLD_ALL);
            if (status != TKUI_OK)
            {
                pad_notice(view, "Could not change folding.");
            }
            tkui_focus(doc->editor);
        }
        else if (command >= PAD_FOLD_LEVEL_1 && command <= PAD_FOLD_LEVEL_7)
        {
            /* The level is determined by the number of the submenu item, starting from the external one. */
            if (tkui_code_editor_fold_level(doc->editor, command - PAD_FOLD_LEVEL_1 + 1) != TKUI_OK)
            {
                pad_notice(view, "Could not change folding.");
            }
            tkui_focus(doc->editor);
        }
        else if (command == PAD_LF || command == PAD_CRLF)
        {
            pad_convert_eol(view, command == PAD_CRLF);
        }
        else if (command >= PAD_SELECT_NEXT && command <= PAD_SELECT_MATCHES)
        {
            /* The order of the commands corresponds to the match group in the menu enumeration. */
            static const tkui_code_command commands[] = {
                TKUI_CODE_SELECT_NEXT_OCCURRENCE,
                TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE,
                TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE,
                TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE,
                TKUI_CODE_SELECT_ALL_OCCURRENCES
            };
            tkui_status status =
                tkui_code_editor_command(doc->editor, commands[command - PAD_SELECT_NEXT], 0);
            if (status != TKUI_OK)
            {
                pad_notice(view, "Could not select the matches.");
            }
            tkui_focus(doc->editor);
        }
        else if (command >= PAD_TRIM_TRAILING_WHITESPACE && command <= PAD_DUPLICATE_SELECTION &&
                 !tkui_code_editor_get_read_only(doc->editor))
        {
            /* Deletions and conversions are undone in one step for all carts. */
            tkui_code_command model_command =
                command == PAD_SORT_LINES_ASCENDING     ? TKUI_CODE_SORT_LINES_ASCENDING
                : command == PAD_SORT_LINES_DESCENDING  ? TKUI_CODE_SORT_LINES_DESCENDING
                : command == PAD_REVERSE_LINES          ? TKUI_CODE_REVERSE_LINES
                : command == PAD_DELETE_DUPLICATE_LINES ? TKUI_CODE_DELETE_DUPLICATE_LINES
                : command == PAD_INDENTATION_TO_SPACES  ? TKUI_CODE_INDENTATION_TO_SPACES
                : command == PAD_INDENTATION_TO_TABS    ? TKUI_CODE_INDENTATION_TO_TABS
                : command == PAD_DELETE_TO_LINE_START   ? TKUI_CODE_DELETE_TO_LINE_START
                : command == PAD_TRANSPOSE_CHARACTERS   ? TKUI_CODE_TRANSPOSE_CHARACTERS
                : command == PAD_INSERT_FINAL_NEWLINE   ? TKUI_CODE_INSERT_FINAL_NEWLINE
                : command == PAD_TRIM_FINAL_NEWLINES    ? TKUI_CODE_TRIM_FINAL_NEWLINES
                : command == PAD_ADD_LINE_COMMENT       ? TKUI_CODE_ADD_LINE_COMMENT
                : command == PAD_REMOVE_LINE_COMMENT    ? TKUI_CODE_REMOVE_LINE_COMMENT
                : command == PAD_DUPLICATE_SELECTION    ? TKUI_CODE_DUPLICATE_SELECTION
                : command == PAD_DELETE_TO_LINE_END     ? TKUI_CODE_DELETE_TO_LINE_END
                                                        : TKUI_CODE_TRIM_TRAILING_WHITESPACE;
            if (tkui_code_editor_command(doc->editor, model_command, 0) != TKUI_OK)
            {
                pad_notice(view, "Could not transform the lines.");
            }
            tkui_focus(doc->editor);
        }
        else if (command == PAD_EXPAND_SELECTION || command == PAD_SHRINK_SELECTION)
        {
            /* Commands only change selections, so they are available in view mode. */
            tkui_code_command model_command = command == PAD_EXPAND_SELECTION
                                                  ? TKUI_CODE_EXPAND_SELECTION
                                                  : TKUI_CODE_SHRINK_SELECTION;
            if (tkui_code_editor_command(doc->editor, model_command, 0) != TKUI_OK)
            {
                pad_notice(view, "Could not change the selections.");
            }
            tkui_focus(doc->editor);
        }
        else if (command == PAD_CURSOR_UNDO || command == PAD_CURSOR_REDO)
        {
            /* The selection history is also available in read-only mode. */
            tkui_code_editor_command(doc->editor,
                                     command == PAD_CURSOR_UNDO ? TKUI_CODE_CURSOR_UNDO
                                                                : TKUI_CODE_CURSOR_REDO,
                                     0);
            tkui_focus(doc->editor);
        }
        else if (!tkui_code_editor_get_read_only(doc->editor))
        {
            tkui_code_command model_command = command == PAD_UNDO      ? TKUI_CODE_UNDO
                                              : command == PAD_REDO    ? TKUI_CODE_REDO
                                              : command == PAD_COMMENT ? TKUI_CODE_COMMENT
                                                                       : TKUI_CODE_DELETE_LINES;
            if (command == PAD_UNDO || command == PAD_REDO || command == PAD_COMMENT ||
                command == PAD_DELETE_LINE)
            {
                tkui_code_editor_command(doc->editor, model_command, 0);
                tkui_focus(doc->editor);
            }
        }
    }
}

/**
 * @brief Handles changes and single tab requests without using a variable index.
 * @param event Borrowed editor event, not NULL.
 * @param context A stable pad_document, not NULL; can be deleted by a running command.
 * @return Returns nothing; context is not called after the document is closed.
 */
static void pad_document_event(tkui_event_utf8 *event, void *context)
{
    pad_document *doc = (pad_document *)context;
    pad_view *view = doc->owner;
    if (!view->ready || view->syncing)
    {
        return;
    }
    if (event->type == TKUI_CHANGE || event->type == TKUI_CODE_CURSOR_MOVED ||
        event->type == TKUI_CODE_OVERWRITE_CHANGED || event->type == TKUI_CODE_TAB_FOCUS_CHANGED)
    {
        if (doc == pad_current(view))
        {
            pad_refresh(view);
        }
        else if (event->type == TKUI_CHANGE)
        {
            pad_header(doc);
        }
    }
    else if (event->type == TKUI_CODE_COMMAND)
    {
        /* Alt+Enter uses the query of the open panel and saves its settings. */
        if (event->value == PAD_FIND_SELECT_ALL && !tkui_get_visible(view->find_bar))
        {
            return;
        }
        pad_execute(view, event->value);
    }
    else if (event->type == TKUI_CODE_SAVE)
    {
        pad_execute(view, PAD_SAVE);
    }
    else if (event->type == TKUI_CODE_FIND || event->type == TKUI_CODE_REPLACE)
    {
        pad_execute(view, event->type == TKUI_CODE_FIND ? PAD_FIND : PAD_REPLACE);
    }
}

/**
 * @brief Handles menus, search boxes, tabs, and window closure.
 * @param event Borrowed UI thread event, not NULL.
 * @param context Borrowed pad_view before application exit, not NULL.
 * @return Returns nothing; unclosing preserves all remaining tabs.
 */
static void pad_event(tkui_event_utf8 *event, void *context)
{
    pad_view *view = (pad_view *)context;
    pad_document *doc;
    size_t i;
    if (!view->ready || view->syncing)
    {
        return;
    }
    doc = pad_current(view);
    if (event->type == TKUI_CLOSE)
    {
        for (i = 0; i < view->count; ++i)
        {
            if (!pad_confirm_close(view, view->documents[i]))
            {
                event->cancel = 1;
                return;
            }
        }
        view->closing = 1;
    }
    else if (event->source == view->tabs)
    {
        if (tkui_get_visible(view->picker))
        {
            pad_pick(view, PAD_PICK_CANCEL);
        }
        if (event->type == TKUI_TAB_ADD_REQUESTED)
        {
            pad_execute(view, PAD_NEW);
        }
        else if (event->type == TKUI_TAB_CLOSE_REQUESTED)
        {
            pad_close(view, event->index);
        }
        else if (event->type == TKUI_TAB_REORDERED)
        {
            int from = event->value, to = event->index;
            if (from >= 0 && to >= 0 && (size_t)from < view->count && (size_t)to < view->count)
            {
                pad_document *moved = view->documents[from];
                if (from < to)
                {
                    memmove(view->documents + from,
                            view->documents + from + 1,
                            (size_t)(to - from) * sizeof(*view->documents));
                }
                else
                {
                    memmove(view->documents + to + 1,
                            view->documents + to,
                            (size_t)(from - to) * sizeof(*view->documents));
                }
                view->documents[to] = moved;
            }
            pad_refresh(view);
        }
        else if (event->type == TKUI_CHANGE)
        {
            pad_refresh(view);
            if (pad_current(view))
            {
                tkui_focus(pad_current(view)->editor);
            }
        }
    }
    else if (event->source == view->picker_query && event->type == TKUI_CODE_COMMAND)
    {
        pad_pick(view, event->value);
    }
    else if (event->source == view->picker_query && event->type == TKUI_CHANGE)
    {
        pad_filter_picker(view);
    }
    else if (event->source == view->picker_list && event->type == TKUI_ACTIVATE)
    {
        pad_pick(view, PAD_PICK_ACCEPT);
    }
    else if (event->type == TKUI_MENU || event->type == TKUI_CLICK)
    {
        if (event->type == TKUI_MENU)
        {
            pad_execute(view, event->value);
        }
        else
        {
            for (i = 0; i < sizeof(view->buttons) / sizeof(view->buttons[0]); ++i)
            {
                if (event->source == view->buttons[i])
                {
                    pad_execute(view, PAD_NEW + (int)i);
                    break;
                }
            }
        }
    }
    else if (event->type == TKUI_CODE_COMMAND &&
             (event->source == view->query || event->source == view->replacement))
    {
        pad_execute(view, event->value);
    }
    else if (event->source == view->query && event->type == TKUI_EDITING_FINISHED &&
             event->value == TKUI_EDIT_FINISH_ENTER)
    {
        pad_search(view, PAD_FIND_NEXT);
    }
    else if (event->source == view->replacement && event->type == TKUI_EDITING_FINISHED &&
             event->value == TKUI_EDIT_FINISH_ENTER)
    {
        /* Enter in the replacement field executes the same command as the button. */
        pad_search(view, PAD_REPLACE_NEXT);
    }
    else if (event->source == view->line && event->type == TKUI_EDITING_FINISHED &&
             event->value == TKUI_EDIT_FINISH_ENTER && doc)
    {
        char *text = pad_text(view->line);
        size_t byte;
        if (!pad_parse_position(tkui_code_editor_document(doc->editor), text, &byte))
        {
            pad_notice(view, "Enter a line, line:column or ::grapheme number.");
        }
        else if (tkui_code_editor_apply(doc->editor, pad_select_position, &byte) == TKUI_OK)
        {
            tkui_focus(doc->editor);
        }
        else
        {
            pad_notice(view, "Could not go to the requested position.");
        }
        tkui_free(text);
    }
    else if (event->type == TKUI_CHANGE)
    {
        if (event->source == view->language && doc)
        {
            if (pad_set_language(doc, tkui_combo_box_get_current_index(view->language)) != TKUI_OK)
            {
                pad_notice(view, "Could not change the document language.");
            }
        }
        else if (event->source == view->encoding && doc)
        {
            int selected = tkui_combo_box_get_current_index(view->encoding);
            if (selected >= PAD_UTF8 && selected <= PAD_UTF16_BE)
            {
                doc->encoding = (pad_encoding)selected;
            }
        }
        else if (event->source == view->read_only && doc)
        {
            tkui_code_editor_set_read_only(doc->editor, tkui_get_checked(view->read_only));
        }
        else if (event->source == view->find_in_selection && doc)
        {
            pad_set_find_scope(view, doc, tkui_get_checked(view->find_in_selection));
        }
        else if (event->source == view->dark)
        {
            tkui_app_set_preset(view->app,
                                TKUI_THEME_TURQUOISE,
                                tkui_get_checked(view->dark) ? TKUI_THEME_MODE_DARK
                                                             : TKUI_THEME_MODE_LIGHT);
        }
        else if (event->source == view->whitespace)
        {
            pad_update_guides(view);
        }
        pad_refresh(view);
    }
}

/**
 * @brief Adds a menu item with a fixed command number.
 * @param view Borrowed application with a menu bar, not NULL.
 * @param parent Submenu ID or -1 for the top level.
 * @param text The copyable caption is UTF-8, not NULL.
 * @param shortcut The caption of the combination to be copied, NULL if not.
 * @param command The command number or 0 for a submenu.
 * @return The ID of the added item or -1; the error is recorded in failed.
 */
static int pad_menu_item(
    pad_view *view, int parent, const char *text, const char *shortcut, int command)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    int id;
    item.kind = command ? TKUI_MENU_COMMAND : TKUI_MENU_SUBMENU;
    item.text = text;
    item.shortcut_text = shortcut;
    item.command_id = command;
    id = tkui_menu_add_item_utf8(view->menu, parent, &item);
    if (id < 0)
    {
        view->failed = 1;
    }
    else if (command && command != PAD_COMMAND_PALETTE)
    {
        /* Persistent menu IDs allow reading current captions without a second directory. */
        size_t index = view->palette_count++;
        view->palette[index].menu_id = id;
        view->palette[index].command = command;
    }
    return id;
}

/**
 * @brief Builds an editor window with a search bar and command menu.
 * @param view Null state with created app/window, not NULL.
 * @return 1 if the window is ready with an empty tab, otherwise 0.
 */
static int pad_build(pad_view *view)
{
    static const tkui_code_binding picker_keys[] = {
        { 'p', TKUI_CODE_KEY_CTRL, PAD_QUICK_OPEN, 0 },
        { 'p', TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_SHIFT, PAD_COMMAND_PALETTE, 0 },
        { TKUI_CODE_KEY_F1, 0, PAD_COMMAND_PALETTE, 0 },
        { TKUI_CODE_KEY_UP, 0, PAD_PICK_PREVIOUS, 0 },
        { TKUI_CODE_KEY_DOWN, 0, PAD_PICK_NEXT, 0 },
        { TKUI_CODE_KEY_ENTER, 0, PAD_PICK_ACCEPT, 0 },
        { TKUI_CODE_KEY_ESCAPE, 0, PAD_PICK_CANCEL, 0 }
    };
    static const tkui_code_binding query_keys[] = {
        { TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_SHIFT, PAD_FIND_PREVIOUS, 0 },
        { TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_ALT, PAD_FIND_SELECT_ALL, 0 },
        { TKUI_CODE_KEY_ESCAPE, 0, PAD_HIDE_FIND, 0 },
        { TKUI_CODE_KEY_UP, 0, PAD_FIND_OLDER_QUERY, 0 },
        { TKUI_CODE_KEY_DOWN, 0, PAD_FIND_NEWER_QUERY, 0 },
        /* Repeating the search and changing its parameters keeps the focus on the field. */
        { TKUI_CODE_KEY_F3, 0, PAD_FIND_NEXT, 0 },
        { TKUI_CODE_KEY_F3, TKUI_CODE_KEY_SHIFT, PAD_FIND_PREVIOUS, 0 },
        { 'c', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_CASE, 0 },
        { 'r', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_REGEX, 0 },
        { 'w', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_WHOLE_WORD, 0 }
    };
    static const tkui_code_binding replacement_keys[] = {
        { TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_ALT, PAD_FIND_SELECT_ALL, 0 },
        { TKUI_CODE_KEY_ENTER, TKUI_CODE_KEY_CTRL | TKUI_CODE_KEY_ALT, PAD_REPLACE_ALL, 0 },
        { TKUI_CODE_KEY_ESCAPE, 0, PAD_HIDE_FIND, 0 },
        { TKUI_CODE_KEY_UP, 0, PAD_REPLACE_OLDER_TEXT, 0 },
        { TKUI_CODE_KEY_DOWN, 0, PAD_REPLACE_NEWER_TEXT, 0 },
        { TKUI_CODE_KEY_F3, 0, PAD_FIND_NEXT, 0 },
        { TKUI_CODE_KEY_F3, TKUI_CODE_KEY_SHIFT, PAD_FIND_PREVIOUS, 0 },
        { 'c', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_CASE, 0 },
        { 'r', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_REGEX, 0 },
        { 'w', TKUI_CODE_KEY_ALT, PAD_FIND_TOGGLE_WHOLE_WORD, 0 }
    };
    tkui_widget *root = tkui_window_root(view->window), *row;
    tkui_layout layout = tkui_layout_default();
    int file, edit, search, format, display, fold_levels, level, indentation, width;
    tkui_app_set_preset(view->app, TKUI_THEME_TURQUOISE, TKUI_THEME_MODE_LIGHT);
    layout.padding = 8;
    layout.gap = 6;
    tkui_set_layout(root, &layout);
    tkui_window_set_size_limits(view->window, 1000, 560, 0, 0);
    tkui_on_event_utf8((tkui_widget *)view->window, pad_event, view, NULL);
    view->menu = pad_place(view, tkui_menu_bar(root), TKUI_FILL, 28);
    file = pad_menu_item(view, -1, "File", NULL, 0);
    pad_menu_item(view, file, "New", "Ctrl+N", PAD_NEW);
    pad_menu_item(view, file, "Open…", "Ctrl+O", PAD_OPEN);
    pad_menu_item(view, file, "Quick open…", "Ctrl+P", PAD_QUICK_OPEN);
    pad_menu_item(view, file, "Save", "Ctrl+S", PAD_SAVE);
    pad_menu_item(view, file, "Save as…", "Ctrl+Shift+S", PAD_SAVE_AS);
    pad_menu_item(view, file, "Save all", "Ctrl+K S", PAD_SAVE_ALL);
    pad_menu_item(view, file, "Copy file path", "Ctrl+K P", PAD_COPY_FILE_PATH);
    pad_menu_item(view, file, "Copy file name", NULL, PAD_COPY_FILE_NAME);
    pad_menu_item(view, file, "Reveal file in folder", "Ctrl+K R", PAD_REVEAL_FILE);
    pad_menu_item(view, file, "Reload from disk", NULL, PAD_RELOAD_FILE);
    pad_menu_item(view, file, "Close tab", "Ctrl+W", PAD_CLOSE);
    pad_menu_item(view, file, "Close all tabs", "Ctrl+K Ctrl+W", PAD_CLOSE_ALL);
    pad_menu_item(view, file, "Close saved tabs", NULL, PAD_CLOSE_SAVED);
    pad_menu_item(view, file, "Close other tabs", NULL, PAD_CLOSE_OTHERS);
    pad_menu_item(view, file, "Close tabs to the right", NULL, PAD_CLOSE_TO_RIGHT);
    pad_menu_item(view, file, "Reopen closed file", "Ctrl+Shift+T", PAD_REOPEN_CLOSED);
    pad_menu_item(view, file, "Exit", NULL, PAD_EXIT);
    edit = pad_menu_item(view, -1, "Edit", NULL, 0);
    pad_menu_item(view, edit, "Undo", "Ctrl+Z", PAD_UNDO);
    pad_menu_item(view, edit, "Undo selection change", "Ctrl+U", PAD_CURSOR_UNDO);
    pad_menu_item(view, edit, "Redo caret movement", "Ctrl+Shift+U", PAD_CURSOR_REDO);
    pad_menu_item(view, edit, "Expand selection", "Shift+Alt+→", PAD_EXPAND_SELECTION);
    pad_menu_item(view, edit, "Shrink selection", "Shift+Alt+←", PAD_SHRINK_SELECTION);
    pad_menu_item(view, edit, "Redo", "Ctrl+Y", PAD_REDO);
    pad_menu_item(view, edit, "Toggle line comments", "Ctrl+/", PAD_COMMENT);
    pad_menu_item(view, edit, "Add line comments", "Ctrl+K Ctrl+C", PAD_ADD_LINE_COMMENT);
    pad_menu_item(view, edit, "Remove line comments", "Ctrl+K Ctrl+U", PAD_REMOVE_LINE_COMMENT);
    pad_menu_item(view, edit, "Duplicate selection", NULL, PAD_DUPLICATE_SELECTION);
    pad_menu_item(view, edit, "Delete lines", "Ctrl+Shift+K", PAD_DELETE_LINE);
    pad_menu_item(view, edit, "Add next match", "Ctrl+D", PAD_SELECT_NEXT);
    pad_menu_item(view,
                  edit,
                  "Move last selection to next match",
                  "Ctrl+K Ctrl+D",
                  PAD_MOVE_SELECTION_TO_NEXT_OCCURRENCE);
    pad_menu_item(view, edit, "Add previous match", NULL, PAD_SELECT_PREVIOUS);
    pad_menu_item(view,
                  edit,
                  "Move selection to previous match",
                  NULL,
                  PAD_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE);
    pad_menu_item(view, edit, "Select all matches", "Ctrl+Shift+L", PAD_SELECT_MATCHES);
    pad_menu_item(
        view, edit, "Trim trailing whitespace", "Ctrl+K Ctrl+X", PAD_TRIM_TRAILING_WHITESPACE);
    pad_menu_item(
        view, edit, "Delete to start of line", "Ctrl+Shift+Backspace", PAD_DELETE_TO_LINE_START);
    pad_menu_item(view, edit, "Delete to end of line", "Ctrl+Shift+Delete", PAD_DELETE_TO_LINE_END);
    pad_menu_item(view, edit, "Sort lines ascending", NULL, PAD_SORT_LINES_ASCENDING);
    pad_menu_item(view, edit, "Transpose adjacent characters", "Ctrl+T", PAD_TRANSPOSE_CHARACTERS);
    pad_menu_item(view, edit, "Go to matching bracket", "Ctrl+Shift+\\", PAD_GOTO_BRACKET);
    pad_menu_item(view, edit, "Select to matching bracket", NULL, PAD_SELECT_TO_BRACKET);
    pad_menu_item(view, edit, "Toggle overwrite", "Insert", PAD_TOGGLE_OVERWRITE);
    pad_menu_item(view, edit, "Sort lines descending", NULL, PAD_SORT_LINES_DESCENDING);
    pad_menu_item(view, edit, "Reverse line order", NULL, PAD_REVERSE_LINES);
    pad_menu_item(view, edit, "Remove duplicate lines", NULL, PAD_DELETE_DUPLICATE_LINES);
    pad_menu_item(view, edit, "Convert indentation to spaces", NULL, PAD_INDENTATION_TO_SPACES);
    pad_menu_item(view, edit, "Convert indentation to tabs", NULL, PAD_INDENTATION_TO_TABS);
    search = pad_menu_item(view, -1, "Search", NULL, 0);
    pad_menu_item(view, search, "Find…", "Ctrl+F", PAD_FIND);
    pad_menu_item(view, search, "Replace…", "Ctrl+H", PAD_REPLACE);
    pad_menu_item(view, search, "Find next", "F3", PAD_FIND_NEXT);
    pad_menu_item(view, search, "Find previous", "Shift+F3", PAD_FIND_PREVIOUS);
    pad_menu_item(view, search, "Find next selection", "Ctrl+F3", PAD_FIND_SELECTED_NEXT);
    pad_menu_item(
        view, search, "Find previous selection", "Ctrl+Shift+F3", PAD_FIND_SELECTED_PREVIOUS);
    pad_menu_item(view, search, "Select all search results", "Alt+Enter", PAD_FIND_SELECT_ALL);
    pad_menu_item(view, search, "Find in selection", "Alt+L", PAD_TOGGLE_FIND_SCOPE);
    pad_menu_item(view, search, "Toggle match case", "Alt+C", PAD_FIND_TOGGLE_CASE);
    pad_menu_item(view, search, "Toggle regular expressions", "Alt+R", PAD_FIND_TOGGLE_REGEX);
    pad_menu_item(view, search, "Toggle whole words", "Alt+W", PAD_FIND_TOGGLE_WHOLE_WORD);
    pad_menu_item(view, search, "Previous search in history", NULL, PAD_FIND_OLDER_QUERY);
    pad_menu_item(view, search, "Next search in history", NULL, PAD_FIND_NEWER_QUERY);
    pad_menu_item(view, search, "Previous replacement in history", NULL, PAD_REPLACE_OLDER_TEXT);
    pad_menu_item(view, search, "Next replacement in history", NULL, PAD_REPLACE_NEWER_TEXT);
    pad_menu_item(view, search, "Go to line and column…", "Ctrl+G", PAD_GO_TO);
    pad_menu_item(view, search, "Go to last edit", "Ctrl+K Ctrl+Q", PAD_GOTO_LAST_EDIT);
    format = pad_menu_item(view, -1, "Format", NULL, 0);
    indentation = pad_menu_item(view, format, "Indentation", NULL, 0);
    pad_menu_item(
        view, indentation, "Detect indentation from document", NULL, PAD_DETECT_INDENTATION);
    pad_menu_item(view, indentation, "Insert spaces", NULL, PAD_INDENT_WITH_SPACES);
    pad_menu_item(view, indentation, "Insert tabs", NULL, PAD_INDENT_WITH_TABS);
    for (width = 1; width <= 8; ++width)
    {
        char label[32];
        snprintf(label, sizeof(label), "Indent size: %d", width);
        pad_menu_item(view, indentation, label, NULL, PAD_INDENT_WIDTH_1 + width - 1);
    }
    pad_menu_item(view, format, "Line endings: Windows (CRLF)", NULL, PAD_CRLF);
    pad_menu_item(view, format, "Line endings: Unix (LF)", NULL, PAD_LF);
    pad_menu_item(view, format, "Insert final newline", NULL, PAD_INSERT_FINAL_NEWLINE);
    pad_menu_item(view, format, "Trim trailing blank lines", NULL, PAD_TRIM_FINAL_NEWLINES);
    display = pad_menu_item(view, -1, "View", NULL, 0);
    pad_menu_item(view, display, "Command palette…", "Ctrl+Shift+P", PAD_COMMAND_PALETTE);
    pad_menu_item(view, display, "Full screen", "F11", PAD_FULLSCREEN);
    pad_menu_item(view, display, "Hide panels", "Ctrl+K Z", PAD_ZEN_MODE);
    pad_menu_item(view, display, "Center caret in view", "Ctrl+Shift+Alt+L", PAD_CENTER_CARET);
    pad_menu_item(view, display, "Toggle visible whitespace", NULL, PAD_TOGGLE_WHITESPACE);
    pad_menu_item(view, display, "Toggle Tab key focus navigation", "Ctrl+M", PAD_TOGGLE_TAB_FOCUS);
    pad_menu_item(view, display, "Toggle indent guides", NULL, PAD_TOGGLE_INDENT_GUIDES);
    pad_menu_item(view, display, "Increase editor font size", "Ctrl+=", PAD_ZOOM_IN);
    pad_menu_item(view, display, "Decrease editor font size", "Ctrl+-", PAD_ZOOM_OUT);
    pad_menu_item(view, display, "Reset editor font size", "Ctrl+0", PAD_ZOOM_RESET);
    pad_menu_item(view, display, "Previous tab", "Ctrl+PageUp", PAD_PREVIOUS_TAB);
    pad_menu_item(view, display, "Last active tab", "Ctrl+K Tab", PAD_RECENT_TAB);
    pad_menu_item(view, display, "Next tab", "Ctrl+PageDown", PAD_NEXT_TAB);
    pad_menu_item(view, display, "First tab", NULL, PAD_FIRST_TAB);
    pad_menu_item(view, display, "Last tab", NULL, PAD_LAST_TAB);
    pad_menu_item(view, display, "Move tab left", "Ctrl+Shift+PageUp", PAD_MOVE_TAB_LEFT);
    pad_menu_item(view, display, "Move tab right", "Ctrl+Shift+PageDown", PAD_MOVE_TAB_RIGHT);
    /* The wrap combinations are handled by Code View, the menu calls the same operations. */
    pad_menu_item(view, display, "Fold current block", "Ctrl+Shift+[", PAD_FOLD_CURRENT);
    pad_menu_item(view, display, "Unfold current block", "Ctrl+Shift+]", PAD_UNFOLD_CURRENT);
    pad_menu_item(view, display, "Toggle fold at caret", "Ctrl+K Ctrl+L", PAD_TOGGLE_CURRENT_FOLD);
    pad_menu_item(view, display, "Fold block recursively", "Ctrl+K Ctrl+[", PAD_FOLD_RECURSIVELY);
    pad_menu_item(
        view, display, "Unfold block recursively", "Ctrl+K Ctrl+]", PAD_UNFOLD_RECURSIVELY);
    pad_menu_item(view, display, "Fold all", "Ctrl+K Ctrl+0", PAD_FOLD_ALL);
    pad_menu_item(view, display, "Unfold all", "Ctrl+K Ctrl+J", PAD_UNFOLD_ALL);
    pad_menu_item(view, display, "Fold other blocks", "Ctrl+K Ctrl+-", PAD_FOLD_ALL_EXCEPT);
    pad_menu_item(view, display, "Unfold other blocks", "Ctrl+K Ctrl+=", PAD_UNFOLD_ALL_EXCEPT);
    pad_menu_item(view, display, "Go to parent block", NULL, PAD_GOTO_PARENT_FOLD);
    pad_menu_item(view, display, "Go to previous block", NULL, PAD_GOTO_PREVIOUS_FOLD);
    pad_menu_item(view, display, "Go to next block", NULL, PAD_GOTO_NEXT_FOLD);
    fold_levels = pad_menu_item(view, display, "Fold by level", NULL, 0);
    for (level = 1; level <= 7; ++level)
    {
        char text[32], shortcut[20];
        snprintf(text, sizeof(text), "Level %d", level);
        snprintf(shortcut, sizeof(shortcut), "Ctrl+K Ctrl+%d", level);
        pad_menu_item(view, fold_levels, text, shortcut, PAD_FOLD_LEVEL_1 + level - 1);
    }
    view->file_tools = row = pad_place(view, tkui_row_layout(root), TKUI_FILL, 36);
    pad_button(view, row, "New", PAD_NEW);
    pad_button(view, row, "Open…", PAD_OPEN);
    pad_button(view, row, "Save", PAD_SAVE);
    pad_button(view, row, "Save as…", PAD_SAVE_AS);
    pad_button(view, row, "Undo", PAD_UNDO);
    pad_button(view, row, "Redo", PAD_REDO);
    pad_button(view, row, "Find", PAD_FIND);
    view->dark = pad_place(view, tkui_checkbox_utf8(row, "Dark theme"), 145, 32);
    view->document_tools = row = pad_place(view, tkui_row_layout(root), TKUI_FILL, 36);
    view->language = pad_place(view, tkui_combo_box(row), 175, 32);
    view->encoding = pad_place(view, tkui_combo_box(row), 155, 32);
    {
        size_t i;
        for (i = 0; i < 16; ++i)
        {
            tkui_combo_box_add_item_utf8(view->language, pad_languages[i], NULL);
        }
        for (i = 0; i < 4; ++i)
        {
            tkui_combo_box_add_item_utf8(view->encoding, pad_encodings[i], NULL);
        }
    }
    view->whitespace = pad_place(view, tkui_checkbox_utf8(row, "Show whitespace"), 170, 32);
    view->read_only = pad_place(view, tkui_checkbox_utf8(row, "Read-only"), 165, 32);
    pad_place(view, tkui_label_utf8(row, "Line:column"), 130, 32);
    view->line = pad_place(view, tkui_edit_line_utf8(row, "1"), 110, 32);
    view->find_bar = pad_place(view, tkui_column_layout(root), TKUI_FILL, TKUI_AUTO);
    row = pad_place(view, tkui_row_layout(view->find_bar), TKUI_FILL, 36);
    view->query = pad_place(view, tkui_edit_line_utf8(row, ""), TKUI_FILL, 32);
    tkui_edit_line_set_placeholder_utf8(view->query, "Find text or a regular expression");
    view->regex = pad_place(view, tkui_checkbox_utf8(row, "RegEx"), 95, 32);
    view->ignore_case = pad_place(view, tkui_checkbox_utf8(row, "Ignore case"), 145, 32);
    view->whole_word = pad_place(view, tkui_checkbox_utf8(row, "Whole words"), 139, 32);
    pad_button(view, row, "Find next", PAD_FIND_NEXT);
    pad_button(view, row, "Find previous", PAD_FIND_PREVIOUS);
    pad_button(view, row, "Close search", PAD_HIDE_FIND);
    row = pad_place(view, tkui_row_layout(view->find_bar), TKUI_FILL, 36);
    view->find_in_selection = pad_place(view, tkui_checkbox_utf8(row, "In selection"), 145, 32);
    pad_button(view, row, "Select all matches", PAD_FIND_SELECT_ALL);
    /* The replacement string is included separately, keeping the common scope and search parameters. */
    view->replace_row = row = pad_place(view, tkui_row_layout(view->find_bar), TKUI_FILL, 36);
    view->replacement = pad_place(view, tkui_edit_line_utf8(row, ""), TKUI_FILL, 32);
    tkui_edit_line_set_placeholder_utf8(view->replacement, "Replace with");
    /* The fields retain the normal Enter behavior and pass only the assigned commands. */
    if (tkui_edit_line_set_command_keymap(
            view->query, query_keys, sizeof(query_keys) / sizeof(*query_keys)) != TKUI_OK ||
        tkui_edit_line_set_command_keymap(view->replacement,
                                          replacement_keys,
                                          sizeof(replacement_keys) / sizeof(*replacement_keys)) !=
            TKUI_OK)
    {
        view->failed = 1;
    }
    pad_button(view, row, "Replace", PAD_REPLACE_NEXT);
    pad_button(view, row, "Replace all", PAD_REPLACE_ALL);
    tkui_set_visible(view->replace_row, 0);
    tkui_set_visible(view->find_bar, 0);
    view->picker = pad_place(view, tkui_column_layout(root), TKUI_FILL, TKUI_AUTO);
    view->picker_query = pad_place(view, tkui_edit_line_utf8(view->picker, ""), TKUI_FILL, 32);
    view->picker_list = pad_place(view, tkui_list_box(view->picker), TKUI_FILL, 142);
    /* Arrows work in the field, and the mouse selects a line without losing keyboard input. */
    tkui_set_focus_policy(view->picker_list, TKUI_FOCUS_NONE);
    if (tkui_edit_line_set_command_keymap(
            view->picker_query, picker_keys, sizeof(picker_keys) / sizeof(*picker_keys)) != TKUI_OK)
    {
        view->failed = 1;
    }
    tkui_set_visible(view->picker, 0);
    view->tabs = pad_place(view, tkui_tab_view(root), TKUI_FILL, TKUI_FILL);
    tkui_tab_view_set_add_button_visible(view->tabs, 1);
    tkui_tab_view_set_can_reorder(view->tabs, 1);
    tkui_tab_view_set_tab_width_mode(view->tabs, TKUI_TAB_WIDTH_SIZE_TO_CONTENT);
    view->notice = pad_place(
        view,
        tkui_label_utf8(root, "Ctrl+N — new · Ctrl+O — open · Ctrl+S — save · Ctrl+Tab — next tab"),
        TKUI_FILL,
        26);
    view->status = pad_place(view, tkui_label_utf8(root, ""), TKUI_FILL, 26);
    view->ready = 1;
    return !view->failed && pad_add(view, "", NULL, PAD_UTF8) != NULL;
}

/**
 * @brief Opens command line files; Windows reads Unicode arguments directly from the OS.
 * @param view Borrowed built application UI thread, not NULL.
 * @param argc The number of arguments for the process; in Windows, replaced by the Unicode parser of the OS.
 * @param argv Borrowed process arguments; not used in Windows.
 * @return Returns nothing; errors in individual files are shown in notice.
 */
static void pad_open_arguments(pad_view *view, int argc, char **argv)
{
    int i, opened = 0;
#ifdef _WIN32
    wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &argc);
    (void)argv;
    if (!arguments)
    {
        return;
    }
    for (i = 1; i < argc; ++i)
    {
        size_t size = tkui_wide_to_utf8(arguments[i], NULL, 0);
        char *path = size ? (char *)tkui_alloc(size) : NULL;
        if (path)
        {
            tkui_wide_to_utf8(arguments[i], path, size);
            opened |= pad_open_path(view, path);
            tkui_free(path);
        }
    }
    LocalFree(arguments);
#else
    for (i = 1; i < argc; ++i)
    {
        opened |= pad_open_path(view, argv[i]);
    }
#endif
    if (opened && view->count > 1 && !view->documents[0]->path && !pad_is_dirty(view->documents[0]))
    {
        pad_close(view, 0);
    }
}

/**
 * @brief Releases the state of documents after the application tree is deleted.
 * @param view Borrowed state of the finished application, not NULL.
 * @return Does not return anything; does not refer to widgets that have already been deleted.
 */
static void pad_release(pad_view *view)
{
    size_t i;
    for (i = 0; i < view->count; ++i)
    {
        tkui_free(view->documents[i]->saved);
        tkui_free(view->documents[i]->path);
        tkui_free(view->documents[i]);
    }
    view->count = 0;
    while (view->closed_count)
    {
        tkui_free(view->closed_paths[--view->closed_count]);
    }
    pad_clear_history(&view->queries);
    pad_clear_history(&view->replacements);
}
#endif
