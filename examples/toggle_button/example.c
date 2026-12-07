#include "../shared/component_example.h"

/**
 * @brief Show or hide details as the toggle changes.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null details label owned by the window.
 * @return No return value.
 */
static void show_details(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_visible((tkui_widget *)context, tkui_get_checked(event->source));
    }
}

/**
 * @brief Toggle the visibility of document details.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *toggle = tkui_toggle_button_utf8(root, "Show details");
    tkui_widget *details = tkui_label_utf8(root, "Format: UTF-8");
    if (!toggle || !details)
    {
        return 0;
    }
    tkui_set_visible(details, 0);
    return tkui_on_event_utf8(toggle, show_details, details, NULL) == TKUI_OK;
}

/**
 * @brief Open the toggle_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - toggle_button", example_build, argc, argv);
}
