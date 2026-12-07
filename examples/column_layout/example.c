#include "../shared/component_example.h"

/**
 * @brief Stack a profile heading and a labelled input with consistent spacing.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *column = tkui_column_layout(root);
    tkui_layout layout = tkui_layout_default();
    layout.width = TKUI_FILL;
    layout.gap = 8;
    if (!column || tkui_set_layout(column, &layout) != TKUI_OK ||
        !tkui_label_utf8(column, "Profile"))
    {
        return 0;
    }
    tkui_widget *name = tkui_label_utf8(column, "Display name");
    tkui_widget *field = tkui_edit_line_utf8(column, "Ada");
    return name && example_size(field, TKUI_FILL, TKUI_AUTO) &&
           tkui_set_labelled_by(field, name) == TKUI_OK;
}

/**
 * @brief Open the column_layout example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - column_layout", example_build, argc, argv);
}
