#include "../shared/component_example.h"

/**
 * @brief Restore the default title when the menu command is selected.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null title field owned by the window.
 * @return No return value.
 */
static void reset_title(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_MENU && event->value == 1)
    {
        tkui_set_text_utf8((tkui_widget *)context, "Untitled");
    }
}

/**
 * @brief Route a submenu command to the document title field.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *menu = tkui_menu_bar(root);
    tkui_widget *title = tkui_edit_line_utf8(root, "Untitled");
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    item.kind = TKUI_MENU_SUBMENU;
    item.text = "Document";
    int document = tkui_menu_add_item_utf8(menu, -1, &item);
    item.kind = TKUI_MENU_COMMAND;
    item.text = "Reset title";
    item.command_id = 1;
    return menu && title && document >= 0 && tkui_menu_add_item_utf8(menu, document, &item) >= 0 &&
           tkui_on_event_utf8(menu, reset_title, title, NULL) == TKUI_OK;
}

/**
 * @brief Open the menu_bar example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - menu_bar", example_build, argc, argv);
}
