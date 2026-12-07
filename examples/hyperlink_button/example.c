#include "../shared/component_example.h"

/**
 * @brief Switch to the profile tab.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null tab view owned by the window.
 * @return No return value.
 */
static void open_profile(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_tab_view_set_current_index((tkui_widget *)context, 1);
    }
}

/**
 * @brief Navigate to the profile page through an in-app link.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *tabs = tkui_tab_view(root);
    tkui_widget *home = tkui_tab_view_add_item_utf8(tabs, "Home");
    tkui_widget *profile = tkui_tab_view_add_item_utf8(tabs, "Profile");
    tkui_widget *link = tkui_hyperlink_button_utf8(home, "Edit profile");
    return example_size(tabs, TKUI_FILL, TKUI_FILL) && home && profile && link &&
           tkui_edit_line_utf8(profile, "Ada") &&
           tkui_tab_view_set_current_index(tabs, 0) == TKUI_OK &&
           tkui_on_event_utf8(link, open_profile, tabs, NULL) == TKUI_OK;
}

/**
 * @brief Open the hyperlink_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - hyperlink_button", example_build, argc, argv);
}
