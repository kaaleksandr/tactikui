#include "../shared/component_example.h"

/**
 * @brief Restore the empty date and its placeholder.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null date picker owned by the window.
 * @return No return value.
 */
static void clear_deadline(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        tkui_date_picker_set_date((tkui_widget *)context, NULL);
    }
}

/**
 * @brief Choose or clear an optional deadline.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *deadline = tkui_calendar_date_picker(root);
    tkui_widget *clear = tkui_button_utf8(root, "Clear deadline");
    return deadline && clear && tkui_date_picker_set_date(deadline, NULL) == TKUI_OK &&
           tkui_picker_set_placeholder_utf8(deadline, "Choose a deadline") == TKUI_OK &&
           tkui_on_event_utf8(clear, clear_deadline, deadline, NULL) == TKUI_OK;
}

/**
 * @brief Open the calendar_date_picker example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - calendar_date_picker", example_build, argc, argv);
}
