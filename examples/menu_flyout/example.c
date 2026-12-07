#include "../shared/component_example.h"

/**
 * @brief Apply the selected context-menu command.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null note field owned by the window.
 * @return No return value.
 */
static void clear_note(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_MENU && event->value == 1)
    {
        tkui_set_text_utf8((tkui_widget *)context, "");
    }
}

/**
 * @brief Attach a context menu with a clear command to a note field.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *note = tkui_edit_line_utf8(root, "Right-click to clear this note");
    tkui_widget *menu = tkui_menu(root);
    tkui_menu_item_utf8 clear = tkui_menu_item_default_utf8();
    clear.text = "Clear note";
    clear.command_id = 1;
    return note && menu && tkui_menu_add_item_utf8(menu, -1, &clear) >= 0 &&
           tkui_set_context_menu(note, menu) == TKUI_OK &&
           tkui_on_event_utf8(menu, clear_note, note, NULL) == TKUI_OK;
}

/**
 * @brief Open the menu_flyout example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - menu_flyout", example_build, argc, argv);
}
