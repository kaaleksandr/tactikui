#include "../shared/component_example.h"

/**
 * @brief Request closure when the button is activated.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null borrowed window containing the button.
 * @return No return value.
 */
static void close_window(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_window_close((tkui_window *)context);
    }
}

/**
 * @brief Set a minimum client size and close the window from a command.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *close = tkui_button_utf8(root, "Close");
    return close && tkui_window_set_size_limits(window, 280, 160, 0, 0) == TKUI_OK &&
           tkui_on_event_utf8(close, close_window, window, NULL) == TKUI_OK;
}

/**
 * @brief Open the window example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - window", example_build, argc, argv);
}
