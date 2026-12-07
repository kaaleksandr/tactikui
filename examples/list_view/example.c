#include "../shared/component_example.h"

/**
 * @brief Build a sortable task table with resizable columns.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *tasks = tkui_list_view(root);
    return example_size(tasks, TKUI_FILL, TKUI_FILL) &&
           tkui_list_view_set_view(tasks, TKUI_LIST_VIEW_DETAILS) == TKUI_OK &&
           tkui_list_view_add_column_utf8(tasks, "Task", 200, TKUI_TEXT_LEFT) == TKUI_OK &&
           tkui_list_view_add_column_utf8(tasks, "State", 120, TKUI_TEXT_LEFT) == TKUI_OK &&
           tkui_list_view_add_item_utf8(tasks, "Review", NULL) == TKUI_OK &&
           tkui_list_view_add_item_utf8(tasks, "Build", NULL) == TKUI_OK &&
           tkui_list_view_set_item_text_utf8(tasks, 0, 1, "Pending") == TKUI_OK &&
           tkui_list_view_set_item_text_utf8(tasks, 1, 1, "Done") == TKUI_OK &&
           tkui_list_view_set_sortable(tasks, 1) == TKUI_OK &&
           tkui_list_view_set_columns_resizable(tasks, 1) == TKUI_OK;
}

/**
 * @brief Open the list_view example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - list_view", example_build, argc, argv);
}
