/** @file accessibility_form.c @brief Form for external system client UIA or AT-SPI. */
#include <tactik/tui.h>
#include <tactik/tkui_code_editor.h>
#include <limits.h>
#include <string.h>
#include <wchar.h>

/** @brief Borrowing windows and table live until the application exits the cycle. */
typedef struct form_state
{
    tkui_window *owner;
    tkui_window *dialog;
    tkui_widget *table;
    tkui_widget *virtual_table;
    tkui_widget *edit;
    tkui_widget *open;
    tkui_widget *remove;
    tkui_widget *reorder;
    tkui_widget *accept;
    int reversed;
} form_state;

/**
 * @brief Reports a source size far larger than the visible table.
 * @param context Borrowed form, unused.
 * @return INT_MAX rows without allocating a row model.
 */
static int virtual_count(void *context)
{
    (void)context;
    return INT_MAX;
}

/**
 * @brief Maps a visible index to an identity preserved by reordering the first two rows.
 * @param index Zero-based source index.
 * @param context Borrowed form, not NULL.
 * @return Nonzero stable source identity.
 */
static tkui_list_view_item_id virtual_id(int index, void *context)
{
    const form_state *form = context;
    return (tkui_list_view_item_id)(form->reversed && index < 2 ? 1 - index : index) + 1;
}

/**
 * @brief Resolves a source row ID after reordering.
 * @param id Stable source identity.
 * @param context Borrowed form, not NULL.
 * @return Zero-based current index or -1 for an unknown ID.
 */
static int virtual_find(tkui_list_view_item_id id, void *context)
{
    const form_state *form = context;
    if (!id || id > INT_MAX)
    {
        return -1;
    }
    return form->reversed && id <= 2 ? 2 - (int)id : (int)(id - 1);
}

/**
 * @brief Supplies city and country text for the virtual accessibility fixture.
 * @param index Zero-based source index.
 * @param column Zero-based column, with city at 0 and country at 1.
 * @param context Borrowed form, not NULL.
 * @return Borrowed static wide cell text.
 */
static const wchar_t *virtual_text(int index, int column, void *context)
{
    switch (virtual_id(index, context))
    {
        case 1:
            return column == 0 ? L"Virtual Paris" : L"France";
        case 2:
            return column == 0 ? L"Virtual Rome" : L"Italy";
        default:
            return column == 0 ? L"Virtual row" : L"Other country";
    }
}

/**
 * @brief Executes a command that the system client has activated through the platform adapter.
 * @param event The borrowed button event, not NULL.
 * @param context Borrowed form of UI thread, not NULL.
 * @return No return value. Updates the dialog or one of the tables.
 */
static void handle_command(tkui_event *event, void *context)
{
    form_state *form = context;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    if (event->source == form->open)
    {
        wchar_t value[5];
        if (tkui_get_text(form->edit, value, 5) != 5 || wcscmp(value, L"Anna") != 0)
        {
            tkui_set_validation_error(form->edit, L"Check the name");
            tkui_focus(form->edit);
            return;
        }
        tkui_set_validation_error(form->edit, NULL);
        tkui_window_show_dialog_async(form->dialog, form->owner);
        tkui_focus(form->accept);
    }
    else if (event->source == form->remove)
    {
        tkui_list_view_remove_item(form->table, 0);
    }
    else if (event->source == form->reorder)
    {
        form->reversed = !form->reversed;
        const int order[] = { form->reversed, !form->reversed };
        tkui_list_view_set_column_order(form->virtual_table, order, 2);
        tkui_list_view_refresh_data(form->virtual_table);
        tkui_list_view_ensure_visible(form->virtual_table, 0);
    }
    else
    {
        tkui_window_set_dialog_result(form->dialog, TKUI_DIALOG_OK);
    }
}

/**
 * @brief Confirms that an accessibility action reached the CodeEditor document model.
 * @param event Borrowed editor event, not NULL.
 * @param context Borrowed status label, alive while the editor is registered.
 * @return No return value. Updates the status label after the expected edit.
 */
static void check_editor_value(tkui_event *event, void *context)
{
    static const char expected[] = "updated\ncode";
    if (event->type == TKUI_CHANGE)
    {
        const tkui_code_document *document = tkui_code_editor_document(event->source);
        char text[sizeof(expected) - 1];
        if (tkui_code_document_length(document) == sizeof(text) &&
            tkui_code_document_read(document, 0, text, sizeof(text)) == sizeof(text) &&
            !memcmp(text, expected, sizeof(text)))
        {
            tkui_set_text(context, L"Code value updated");
        }
    }
}

/**
 * @brief Changes the first line while keeping the second line and its accessible ID.
 * @param event Borrowed button event, not NULL.
 * @param context Borrowed editor from the same tab, alive while the button is registered.
 * @return No return value. The editor publishes the completed edit to the system client.
 */
static void edit_first_line(tkui_event *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_widget *editor = context;
        const tkui_code_document *document = tkui_code_editor_document(editor);
        const tkui_code_text_edit edit = { 0, tkui_code_document_line_end(document, 0), "revised" };
        tkui_code_editor_apply_edits(editor, &edit, 1, tkui_code_document_revision(document));
    }
}

/**
 * @brief Inserts a line between the existing lines of the editor.
 * @param event Borrowed button event, not NULL.
 * @param context Borrowed editor from the same tab, alive while the button is registered.
 * @return No return value. The editor publishes the completed insertion to the system client.
 */
static void insert_editor_line(tkui_event *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_widget *editor = context;
        const tkui_code_document *document = tkui_code_editor_document(editor);
        size_t start = tkui_code_document_line_start(document, 1);
        const tkui_code_text_edit edit = { start, start, "inserted\n" };
        tkui_code_editor_apply_edits(editor, &edit, 1, tkui_code_document_revision(document));
    }
}

/**
 * @brief Undoes the last document edit through the widget's command API.
 * @param event Borrowed button event, not NULL.
 * @param context Borrowed editor from the same tab, alive while the button is registered.
 * @return No return value. The editor publishes the restored document to the system client.
 */
static void undo_editor_edit(tkui_event *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_code_editor_command(context, TKUI_CODE_UNDO, 0);
    }
}

/**
 * @brief Adds a tree and an editor with edit and undo commands to a two-page tab view.
 * @param root Borrowed live owner of the test controls, not NULL.
 * @return Nonzero if the tab view and editor were prepared successfully.
 */
static int build_editor_tab(tkui_widget *root)
{
    tkui_widget *tabs = tkui_tab_view(root);
    tkui_widget *first = tkui_tab_view_add_item(tabs, L"Summary tab");
    tkui_widget *second = tkui_tab_view_add_item(tabs, L"Editor tab");
    tkui_widget *tree = tkui_tree_view(first);
    int branch = tkui_tree_view_add_item(tree, -1, L"Project files", NULL);
    tkui_widget *label = tkui_label(second, L"Code input");
    tkui_widget *editor = tkui_code_editor_utf8(second, "first\nsecond");
    tkui_widget *status = tkui_label(second, L"Original code value");
    tkui_widget *commands = tkui_row_layout(second);
    tkui_widget *revise = tkui_button(commands, L"Revise first line");
    tkui_widget *insert = tkui_button(commands, L"Insert line");
    tkui_widget *undo = tkui_button(commands, L"Undo edit");
    tkui_layout layout = tkui_layout_default();
    layout.height = 140;
    return first && second && tree && branch >= 0 &&
           tkui_tree_view_add_item(tree, branch, L"Source file", NULL) >= 0 &&
           tkui_tree_view_set_expanded(tree, branch, 0) == TKUI_OK && label && editor && status &&
           revise && insert && undo && tkui_set_layout(tabs, &layout) == TKUI_OK &&
           tkui_set_labelled_by(editor, label) == TKUI_OK &&
           tkui_on_event(revise, edit_first_line, editor, NULL) == TKUI_OK &&
           tkui_on_event(insert, insert_editor_line, editor, NULL) == TKUI_OK &&
           tkui_on_event(undo, undo_editor_edit, editor, NULL) == TKUI_OK &&
           tkui_on_event(editor, check_editor_value, status, NULL) == TKUI_OK;
}

/**
 * @brief Displays a test form with Unicode text and an independent modal window.
 * @return Event loop code or 1 if the required elements are not prepared.
 */
int main(void)
{
    form_state form = { 0 };
    const tkui_list_view_data_source source = { &form,        virtual_count, virtual_id,
                                                virtual_find, virtual_text,  NULL,
                                                NULL,         NULL };
    tkui_app *app = tkui_app_create();
    tkui_widget *root;
    tkui_widget *label;
    tkui_widget *edit;
    tkui_widget *toggle;
    tkui_widget *first;
    tkui_widget *second;
    tkui_widget *slider;
    tkui_layout layout = tkui_layout_default();
    int result = 1;
    if (!app)
    {
        return result;
    }
    form.owner = tkui_window_create(app, L"Accessibility form", 480, 700);
    form.dialog = tkui_window_create(app, L"Confirmation", 240, 150);
    if (form.owner && form.dialog)
    {
        root = tkui_window_root(form.owner);
        label = tkui_label(root, L"Name");
        edit = tkui_edit_line(root, L"A🌍Б");
        form.edit = edit;
        toggle = tkui_toggle_switch(root, L"Toggle");
        first = tkui_radio_button(root, L"First");
        second = tkui_radio_button(root, L"Second");
        slider = tkui_slider(root, 4);
        form.table = tkui_list_view(root);
        form.remove = tkui_button(root, L"Remove");
        form.virtual_table = tkui_list_view(root);
        form.reorder = tkui_button(root, L"Reorder virtual rows");
        form.open = tkui_button(root, L"Open");
        form.accept = tkui_button(tkui_window_root(form.dialog), L"Accept");
        layout.height = 120;
        if (label && edit && first && second && slider && toggle && form.table && form.remove &&
            form.virtual_table && form.reorder && form.open && form.accept &&
            tkui_set_labelled_by(edit, label) == TKUI_OK &&
            tkui_set_validation_error(edit, L"Check the name") == TKUI_OK &&
            tkui_edit_line_set_selection(edit, 1, 2) == TKUI_OK &&
            tkui_radio_button_set_group(first, 1) == TKUI_OK &&
            tkui_radio_button_set_group(second, 1) == TKUI_OK &&
            tkui_set_range(slider, 2, 8) == TKUI_OK &&
            tkui_set_layout(form.table, &layout) == TKUI_OK &&
            tkui_list_view_set_view(form.table, TKUI_LIST_VIEW_DETAILS) == TKUI_OK &&
            tkui_list_view_add_column(form.table, L"City", 160, TKUI_TEXT_LEFT) == TKUI_OK &&
            tkui_list_view_add_item(form.table, L"Paris", NULL) == TKUI_OK &&
            tkui_list_view_add_item(form.table, L"Rome", NULL) == TKUI_OK &&
            tkui_set_layout(form.virtual_table, &layout) == TKUI_OK &&
            tkui_list_view_set_view(form.virtual_table, TKUI_LIST_VIEW_DETAILS) == TKUI_OK &&
            tkui_list_view_add_column(form.virtual_table, L"Virtual city", 160, TKUI_TEXT_LEFT) ==
                TKUI_OK &&
            tkui_list_view_add_column(form.virtual_table, L"Country", 100, TKUI_TEXT_LEFT) ==
                TKUI_OK &&
            tkui_list_view_set_data_source(form.virtual_table, &source) == TKUI_OK &&
            build_editor_tab(root))
        {
            tkui_set_checked(first, 1);
            tkui_on_event(form.open, handle_command, &form, NULL);
            tkui_on_event(form.remove, handle_command, &form, NULL);
            tkui_on_event(form.reorder, handle_command, &form, NULL);
            tkui_on_event(form.accept, handle_command, &form, NULL);
            tkui_window_show(form.owner);
            result = tkui_app_run(app);
        }
    }
    tkui_app_destroy(app);
    return result;
}
