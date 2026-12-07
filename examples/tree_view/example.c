#include "../shared/component_example.h"

/**
 * @brief Create an editable project tree using stable parent identifiers.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *tree = tkui_tree_view(root);
    if (!example_size(tree, TKUI_FILL, TKUI_FILL))
    {
        return 0;
    }
    int project = tkui_tree_view_add_item_utf8(tree, -1, "Project", NULL);
    return project >= 0 && tkui_tree_view_add_item_utf8(tree, project, "main.c", NULL) >= 0 &&
           tkui_tree_view_add_item_utf8(tree, project, "readme.md", NULL) >= 0 &&
           tkui_tree_view_set_expanded(tree, project, 1) == TKUI_OK &&
           tkui_tree_view_set_editable(tree, 1) == TKUI_OK;
}

/**
 * @brief Open the tree_view example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - tree_view", example_build, argc, argv);
}
