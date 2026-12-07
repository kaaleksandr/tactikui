#include "../shared/component_example.h"

/**
 * @brief Select recipients in a persistent extended-selection list.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    static const char *const names[] = { "Ada", "Grace", "Linus", "Margaret" };
    tkui_widget *recipients = tkui_list_box(root);
    if (!example_size(recipients, TKUI_FILL, 160))
    {
        return 0;
    }
    for (size_t index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
    {
        if (tkui_list_box_add_item_utf8(recipients, names[index], NULL) != TKUI_OK)
        {
            return 0;
        }
    }
    return tkui_list_box_set_selection_mode(recipients, TKUI_LIST_VIEW_EXTENDED_SELECTION) ==
           TKUI_OK;
}

/**
 * @brief Open the list_box example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - list_box", example_build, argc, argv);
}
