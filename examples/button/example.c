#include "../shared/component_example.h"

/**
 * @brief Display the review result.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null status label owned by the window.
 * @return No return value.
 */
static void review(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_set_text_utf8((tkui_widget *)context, "Reviewed");
    }
}

/**
 * @brief Mark a draft as reviewed when the primary command is activated.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *status = tkui_label_utf8(root, "Draft");
    tkui_widget *button = tkui_button_utf8(root, "Mark reviewed");
    return status && button && tkui_on_event_utf8(button, review, status, NULL) == TKUI_OK;
}

/**
 * @brief Open the button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - button", example_build, argc, argv);
}
