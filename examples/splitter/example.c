#include "../shared/component_example.h"

/**
 * @brief Separate a navigation pane from an editable detail pane.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *split = tkui_splitter(root, TKUI_HORIZONTAL);
    tkui_widget *navigation = tkui_label_utf8(split, "Documents");
    tkui_widget *editor = tkui_edit_line_utf8(split, "Document title");
    return example_size(split, TKUI_FILL, TKUI_FILL) && navigation && editor &&
           tkui_splitter_set_minimum_sizes(split, 100, 140) == TKUI_OK &&
           tkui_splitter_set_position(split, 160) == TKUI_OK;
}

/**
 * @brief Open the splitter example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - splitter", example_build, argc, argv);
}
