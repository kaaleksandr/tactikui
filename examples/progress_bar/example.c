#include "../shared/component_example.h"

/**
 * @brief Complete one step in the five-step operation.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null progress bar owned by the window.
 * @return No return value.
 */
static void complete_step(tkui_event_utf8 *event, void *context)
{
    tkui_widget *progress = (tkui_widget *)context;
    if (event->type == TKUI_CLICK)
    {
        int completed = tkui_get_value(progress) + 1;
        tkui_set_value(progress, completed);
        tkui_set_enabled(event->source, completed < 5);
    }
}

/**
 * @brief Track five completed steps and disable the action at the limit.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *progress = tkui_progress_bar(root, 0);
    tkui_widget *next = tkui_button_utf8(root, "Complete step");
    return progress && next && tkui_set_range(progress, 0, 5) == TKUI_OK &&
           tkui_progress_bar_set_show_text(progress, 1) == TKUI_OK &&
           tkui_on_event_utf8(next, complete_step, progress, NULL) == TKUI_OK;
}

/**
 * @brief Open the progress_bar example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - progress_bar", example_build, argc, argv);
}
