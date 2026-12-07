#include "../shared/component_example.h"

/**
 * @brief Set an initial project date inside a bounded year.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    const tkui_date first = { 2027, 1, 1 };
    const tkui_date last = { 2027, 12, 31 };
    const tkui_date initial = { 2027, 7, 1 };
    tkui_widget *label = tkui_label_utf8(root, "Project start");
    tkui_widget *date = tkui_date_picker(root);
    return label && date && tkui_set_labelled_by(date, label) == TKUI_OK &&
           tkui_date_picker_set_range(date, &first, &last) == TKUI_OK &&
           tkui_date_picker_set_date(date, &initial) == TKUI_OK;
}

/**
 * @brief Open the date_picker example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - date_picker", example_build, argc, argv);
}
