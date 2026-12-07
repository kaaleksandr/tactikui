#include "../shared/component_example.h"

/**
 * @brief Copy the slider value to the level indicator.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null progress bar owned by the window.
 * @return No return value.
 */
static void update_level(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_value((tkui_widget *)context, event->value);
    }
}

/**
 * @brief Update a level indicator as the slider changes.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *slider = tkui_slider(root, 40);
    tkui_widget *level = tkui_progress_bar(root, 40);
    return slider && level && tkui_slider_set_steps(slider, 5, 20) == TKUI_OK &&
           tkui_progress_bar_set_show_text(level, 1) == TKUI_OK &&
           tkui_on_event_utf8(slider, update_level, level, NULL) == TKUI_OK;
}

/**
 * @brief Open the slider example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - slider", example_build, argc, argv);
}
