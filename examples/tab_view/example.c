#include "../shared/component_example.h"

/**
 * @brief Switch between profile and settings pages without rebuilding them.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *tabs = tkui_tab_view(root);
    tkui_widget *profile = tkui_tab_view_add_item_utf8(tabs, "Profile");
    tkui_widget *settings = tkui_tab_view_add_item_utf8(tabs, "Settings");
    return example_size(tabs, TKUI_FILL, TKUI_FILL) && profile && settings &&
           tkui_edit_line_utf8(profile, "Ada") && tkui_checkbox_utf8(settings, "Email updates") &&
           tkui_tab_view_item_set_closable(profile, 0) == TKUI_OK &&
           tkui_tab_view_item_set_closable(settings, 0) == TKUI_OK &&
           tkui_tab_view_set_can_reorder(tabs, 1) == TKUI_OK;
}

/**
 * @brief Open the tab_view example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - tab_view", example_build, argc, argv);
}
