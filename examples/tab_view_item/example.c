#include "../shared/component_example.h"

/**
 * @brief Remove the requested scratch page.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null tab view owned by the window.
 * @return No return value.
 */
static void close_scratch(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_TAB_CLOSE_REQUESTED)
    {
        tkui_tab_view_remove_item((tkui_widget *)context, event->index);
    }
}

/**
 * @brief Give a scratch page its own content and handle its close request.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *tabs = tkui_tab_view(root);
    tkui_widget *home = tkui_tab_view_add_item_utf8(tabs, "Home");
    tkui_widget *scratch = tkui_tab_view_add_item_utf8(tabs, "Scratch");
    return example_size(tabs, TKUI_FILL, TKUI_FILL) && home && scratch &&
           tkui_label_utf8(home, "Workspace") && tkui_edit_line_utf8(scratch, "Temporary note") &&
           tkui_tab_view_item_set_closable(home, 0) == TKUI_OK &&
           tkui_tab_view_item_set_closable(scratch, 1) == TKUI_OK &&
           tkui_on_event_utf8(tabs, close_scratch, tabs, NULL) == TKUI_OK;
}

/**
 * @brief Open the tab_view_item example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - tab_view_item", example_build, argc, argv);
}
