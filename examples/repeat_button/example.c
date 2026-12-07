#include "../shared/component_example.h"

/**
 * @brief Advance the bounded indicator by one unit.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null progress bar owned by the window.
 * @return No return value.
 */
static void increment(tkui_event_utf8 *event, void *context)
{
    tkui_widget *level = (tkui_widget *)context;
    if (event->type == TKUI_CLICK)
    {
        tkui_set_value(level, tkui_get_value(level) + 1);
    }
}

/**
 * @brief Increment a level repeatedly while the button is held.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *level = tkui_progress_bar(root, 0);
    tkui_widget *add = tkui_repeat_button_utf8(root, "Add one");
    return level && add && tkui_progress_bar_set_show_text(level, 1) == TKUI_OK &&
           tkui_repeat_button_set_interval_ms(add, 100) == TKUI_OK &&
           tkui_on_event_utf8(add, increment, level, NULL) == TKUI_OK;
}

/**
 * @brief Open the repeat_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - repeat_button", example_build, argc, argv);
}
