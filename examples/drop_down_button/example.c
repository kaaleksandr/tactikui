#include "../shared/component_example.h"

/**
 * @brief Apply the selected command's alignment to the preview.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null preview label borrowed from the window.
 * @return No return value.
 */
static void align_preview(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_MENU)
    {
        tkui_set_text_align((tkui_widget *)context,
                            event->value == 0 ? TKUI_TEXT_LEFT : TKUI_TEXT_CENTER);
    }
}

/**
 * @brief Apply an alignment from the button's command menu.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *button = tkui_drop_down_button_utf8(root, "Alignment");
    tkui_widget *preview = tkui_label_utf8(root, "Preview text");
    return button && example_size(preview, TKUI_FILL, TKUI_AUTO) &&
           tkui_button_add_command_utf8(button, "Left", NULL) >= 0 &&
           tkui_button_add_command_utf8(button, "Center", NULL) >= 0 &&
           tkui_on_event_utf8(button, align_preview, preview, NULL) == TKUI_OK;
}

/**
 * @brief Open the drop_down_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - drop_down_button", example_build, argc, argv);
}
