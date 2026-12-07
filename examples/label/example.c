#include "../shared/component_example.h"

/**
 * @brief Make an order reference selectable for copying into another field.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *reference = tkui_label_utf8(root, "Order reference: TK-2048");
    tkui_widget *field = tkui_edit_line_utf8(root, "");
    return reference && field && tkui_label_set_selectable(reference, 1) == TKUI_OK &&
           tkui_edit_line_set_placeholder_utf8(field, "Paste the reference here") == TKUI_OK;
}

/**
 * @brief Open the label example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - label", example_build, argc, argv);
}
