#include "../shared/component_example.h"

/**
 * @brief Align two labelled contact fields using shared form columns.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *form = tkui_form_layout(root, 2);
    tkui_widget *name_label = tkui_label_utf8(form, "Name");
    tkui_widget *name = tkui_edit_line_utf8(form, "");
    tkui_widget *email_label = tkui_label_utf8(form, "Email address");
    tkui_widget *email = tkui_edit_line_utf8(form, "");
    return example_size(form, TKUI_FILL, TKUI_AUTO) && name_label && name && email_label && email &&
           tkui_form_set_row(form, 0, name_label, name) == TKUI_OK &&
           tkui_form_set_row(form, 1, email_label, email) == TKUI_OK &&
           tkui_set_labelled_by(name, name_label) == TKUI_OK &&
           tkui_set_labelled_by(email, email_label) == TKUI_OK;
}

/**
 * @brief Open the form_layout example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - form_layout", example_build, argc, argv);
}
