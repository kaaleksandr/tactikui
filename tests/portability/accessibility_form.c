/** @file accessibility_form.c @brief Form for external system client UIA or AT-SPI. */
#include <tactik/tui.h>
#include <wchar.h>

/** @brief Borrowing windows and table live until the application exits the cycle. */
typedef struct form_state
{
    tkui_window *owner;
    tkui_window *dialog;
    tkui_widget *table;
    tkui_widget *edit;
    tkui_widget *open;
    tkui_widget *remove;
    tkui_widget *accept;
} form_state;

/**
 * @brief Executes a command that the system client has activated through the platform adapter.
 * @param event The borrowed button event, not NULL.
 * @param context Borrowed form of UI thread, not NULL.
 * @return Returns nothing, opens a dialog, closes it, or deletes the first line.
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
    else
    {
        tkui_window_set_dialog_result(form->dialog, TKUI_DIALOG_OK);
    }
}

/**
 * @brief Displays a test form with Unicode text and an independent modal window.
 * @return Event loop code or 1 if the required elements are not prepared.
 */
int main(void)
{
    form_state form = { 0 };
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
    form.owner = tkui_window_create(app, L"Accessibility form", 480, 600);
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
        form.open = tkui_button(root, L"Open");
        form.accept = tkui_button(tkui_window_root(form.dialog), L"Accept");
        layout.height = 120;
        if (label && edit && first && second && slider && toggle && form.table && form.remove &&
            form.open && form.accept && tkui_set_labelled_by(edit, label) == TKUI_OK &&
            tkui_set_validation_error(edit, L"Check the name") == TKUI_OK &&
            tkui_edit_line_set_selection(edit, 1, 2) == TKUI_OK &&
            tkui_radio_button_set_group(first, 1) == TKUI_OK &&
            tkui_radio_button_set_group(second, 1) == TKUI_OK &&
            tkui_set_range(slider, 2, 8) == TKUI_OK &&
            tkui_set_layout(form.table, &layout) == TKUI_OK &&
            tkui_list_view_set_view(form.table, TKUI_LIST_VIEW_DETAILS) == TKUI_OK &&
            tkui_list_view_add_column(form.table, L"City", 160, TKUI_TEXT_LEFT) == TKUI_OK &&
            tkui_list_view_add_item(form.table, L"Paris", NULL) == TKUI_OK &&
            tkui_list_view_add_item(form.table, L"Rome", NULL) == TKUI_OK)
        {
            tkui_set_checked(first, 1);
            tkui_on_event(form.open, handle_command, &form, NULL);
            tkui_on_event(form.remove, handle_command, &form, NULL);
            tkui_on_event(form.accept, handle_command, &form, NULL);
            tkui_window_show(form.owner);
            result = tkui_app_run(app);
        }
    }
    tkui_app_destroy(app);
    return result;
}
