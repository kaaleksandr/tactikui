#include "../shared/component_example.h"

/**
 * @brief Select the indicator mode for the current stage.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null spinner owned by the window.
 * @return No return value.
 */
static void change_mode(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_progress_spinner_set_mode((tkui_widget *)context,
                                       event->value ? TKUI_PROGRESS_DETERMINATE
                                                    : TKUI_PROGRESS_INDETERMINATE);
    }
}

/**
 * @brief Switch a spinner between activity and measured progress.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *spinner = tkui_spinner(root);
    tkui_widget *known = tkui_checkbox_utf8(root, "Known progress");
    if (!spinner || !known)
    {
        return 0;
    }
    tkui_set_value(spinner, 60);
    return tkui_on_event_utf8(known, change_mode, spinner, NULL) == TKUI_OK;
}

/**
 * @brief Open the progress_spinner example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - progress_spinner", example_build, argc, argv);
}
