#include "../shared/component_example.h"

/**
 * @brief Insert the chosen template at the field's selection.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null borrowed edit field.
 * @return No return value.
 */
static void insert_template(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_edit_line_replace_selection_utf8((tkui_widget *)context, "Note: ");
    }
    else if (event->type == TKUI_MENU)
    {
        tkui_edit_line_replace_selection_utf8((tkui_widget *)context,
                                              event->value == 0 ? "Task: " : "Idea: ");
    }
}

/**
 * @brief Insert the default template or select a different one from the arrow menu.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *insert = tkui_split_button_utf8(root, "Insert note");
    tkui_widget *field = tkui_edit_line_utf8(root, "");
    return insert && field && tkui_button_add_command_utf8(insert, "Task", NULL) >= 0 &&
           tkui_button_add_command_utf8(insert, "Idea", NULL) >= 0 &&
           tkui_on_event_utf8(insert, insert_template, field, NULL) == TKUI_OK;
}

/**
 * @brief Open the split_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - split_button", example_build, argc, argv);
}
