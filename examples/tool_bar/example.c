#include "../shared/component_example.h"

/**
 * @brief Select all text in the associated field.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null borrowed edit field.
 * @return No return value.
 */
static void select_text(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_edit_line_select_all((tkui_widget *)context);
    }
}

/**
 * @brief Clear the field from the overflow command.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null borrowed edit field.
 * @return No return value.
 */
static void clear_text(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_set_text_utf8((tkui_widget *)context, "");
    }
}

/**
 * @brief Keep selection on the toolbar and place clearing in its overflow menu.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *bar = tkui_tool_bar(root);
    tkui_widget *select = tkui_button_utf8(bar, "Select all");
    tkui_widget *clear = tkui_button_utf8(bar, "Clear");
    tkui_widget *field = tkui_edit_line_utf8(root, "Edit this text");
    return bar && select && clear && field &&
           tkui_tool_bar_set_item_overflow(select, TKUI_TOOL_BAR_OVERFLOW_NEVER) == TKUI_OK &&
           tkui_tool_bar_set_item_overflow(clear, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK &&
           tkui_on_event_utf8(select, select_text, field, NULL) == TKUI_OK &&
           tkui_on_event_utf8(clear, clear_text, field, NULL) == TKUI_OK;
}

/**
 * @brief Open the tool_bar example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - tool_bar", example_build, argc, argv);
}
