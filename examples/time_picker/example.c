#include "../shared/component_example.h"

/**
 * @brief Schedule a meeting at a quarter-hour boundary.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    const tkui_time initial = { 9, 30 };
    tkui_widget *label = tkui_label_utf8(root, "Meeting time");
    tkui_widget *time = tkui_time_picker(root);
    return label && time && tkui_set_labelled_by(time, label) == TKUI_OK &&
           tkui_time_picker_set_clock_format(time, TKUI_CLOCK_24_HOUR) == TKUI_OK &&
           tkui_time_picker_set_minute_increment(time, 15) == TKUI_OK &&
           tkui_time_picker_set_time(time, &initial) == TKUI_OK;
}

/**
 * @brief Open the time_picker example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - time_picker", example_build, argc, argv);
}
