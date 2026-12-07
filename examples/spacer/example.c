#include "../shared/component_example.h"

/**
 * @brief Push a status badge to the trailing edge of a project header.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *row = tkui_row_layout(root);
    tkui_widget *title = tkui_label_utf8(row, "Project Atlas");
    tkui_widget *space = tkui_spacer(row);
    tkui_widget *status = tkui_badge_utf8(row, "Online");
    return example_size(row, TKUI_FILL, TKUI_AUTO) && title && status &&
           example_size(space, TKUI_FILL, TKUI_AUTO);
}

/**
 * @brief Open the spacer example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - spacer", example_build, argc, argv);
}
