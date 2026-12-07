#include "../shared/component_example.h"

/**
 * @brief Configure a notification preference with distinct on and off captions.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *notifications = tkui_toggle_switch_utf8(root, "Notifications");
    return notifications &&
           tkui_toggle_switch_set_on_content_utf8(notifications, "Receive updates") == TKUI_OK &&
           tkui_toggle_switch_set_off_content_utf8(notifications, "Muted") == TKUI_OK &&
           tkui_toggle_switch_set_is_on(notifications, 1) == TKUI_OK;
}

/**
 * @brief Open the toggle_switch example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - toggle_switch", example_build, argc, argv);
}
