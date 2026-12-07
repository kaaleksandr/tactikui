#include "../shared/component_example.h"

/**
 * @brief Apply the checkbox state to the name field.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null borrowed edit field.
 * @return No return value.
 */
static void enable_name(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_enabled((tkui_widget *)context, tkui_get_checked(event->source));
    }
}

/**
 * @brief Enable an optional field while preserving its contents.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *custom = tkui_checkbox_utf8(root, "Use a custom name");
    tkui_widget *name = tkui_edit_line_utf8(root, "Untitled");
    if (!custom || !name)
    {
        return 0;
    }
    tkui_set_enabled(name, 0);
    return tkui_on_event_utf8(custom, enable_name, name, NULL) == TKUI_OK;
}

/**
 * @brief Open the checkbox example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - checkbox", example_build, argc, argv);
}
