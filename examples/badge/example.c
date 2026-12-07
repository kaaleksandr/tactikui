#include "../shared/component_example.h"

/**
 * @brief Refresh the badge after a review state change.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null status badge owned by the window.
 * @return No return value.
 */
static void update_badge(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_text_utf8((tkui_widget *)context,
                           tkui_get_checked(event->source) ? "Reviewed" : "Draft");
    }
}

/**
 * @brief Display the current review state as a badge.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *badge = tkui_badge_utf8(root, "Draft");
    tkui_widget *reviewed = tkui_checkbox_utf8(root, "Reviewed");
    return badge && reviewed && tkui_on_event_utf8(reviewed, update_badge, badge, NULL) == TKUI_OK;
}

/**
 * @brief Open the badge example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - badge", example_build, argc, argv);
}
