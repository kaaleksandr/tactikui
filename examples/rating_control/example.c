#include "../shared/component_example.h"

/**
 * @brief Show a read-only aggregate and a separate editable personal rating.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *average_label = tkui_label_utf8(root, "Average rating");
    tkui_widget *average = tkui_rating_control(root, 3.5);
    tkui_widget *personal_label = tkui_label_utf8(root, "Your rating");
    tkui_widget *personal = tkui_rating_control(root, -1.0);
    return average_label && average && personal_label && personal &&
           tkui_rating_control_set_read_only(average, 1) == TKUI_OK &&
           tkui_rating_control_set_clear_enabled(personal, 1) == TKUI_OK;
}

/**
 * @brief Open the rating_control example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - rating_control", example_build, argc, argv);
}
