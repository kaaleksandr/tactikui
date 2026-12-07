#include "../shared/component_example.h"

/**
 * @brief Keep a caption and a stretchable input on one row.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *row = tkui_row_layout(root);
    tkui_widget *label = tkui_label_utf8(row, "Name");
    tkui_widget *name = tkui_edit_line_utf8(row, "Ada");
    return example_size(row, TKUI_FILL, TKUI_AUTO) && label &&
           example_size(name, TKUI_FILL, TKUI_AUTO) && tkui_set_labelled_by(name, label) == TKUI_OK;
}

/**
 * @brief Open the row_layout example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - row_layout", example_build, argc, argv);
}
