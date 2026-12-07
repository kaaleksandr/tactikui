#include "../shared/component_example.h"

/**
 * @brief Accept quantities and simple calculations within a bounded range.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *label = tkui_label_utf8(root, "Quantity (1 to 100)");
    tkui_widget *quantity = tkui_number_box(root, 1.0);
    return label && quantity && tkui_set_labelled_by(quantity, label) == TKUI_OK &&
           tkui_number_box_set_range(quantity, 1.0, 100.0) == TKUI_OK &&
           tkui_number_box_set_small_change(quantity, 1.0) == TKUI_OK &&
           tkui_number_box_set_accepts_expression(quantity, 1) == TKUI_OK;
}

/**
 * @brief Open the number_box example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - number_box", example_build, argc, argv);
}
