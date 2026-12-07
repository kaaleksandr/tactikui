#include "../shared/component_example.h"

/**
 * @brief Update guide visibility or the selected style.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null label owned by the window.
 * @return No return value.
 */
static void update_guides(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_visible((tkui_widget *)context, tkui_get_checked(event->source));
    }
    else if (event->type == TKUI_MENU)
    {
        tkui_set_text_utf8((tkui_widget *)context, event->value == 0 ? "Lines" : "Dots");
    }
}

/**
 * @brief Select a guide style independently of its visibility.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *toggle = tkui_toggle_split_button_utf8(root, "Show guides");
    tkui_widget *guides = tkui_label_utf8(root, "Lines");
    if (!toggle || !guides)
    {
        return 0;
    }
    tkui_set_checked(toggle, 1);
    return tkui_button_add_command_utf8(toggle, "Lines", NULL) >= 0 &&
           tkui_button_add_command_utf8(toggle, "Dots", NULL) >= 0 &&
           tkui_on_event_utf8(toggle, update_guides, guides, NULL) == TKUI_OK;
}

/**
 * @brief Open the toggle_split_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - toggle_split_button", example_build, argc, argv);
}
