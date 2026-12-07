#include "../shared/component_example.h"
#include <stdio.h>

/**
 * @brief Scroll through a checklist taller than its viewport.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *view = tkui_scroll_view(root);
    if (!example_size(view, TKUI_FILL, 180) || tkui_scroll_view_set_axes(view, 0, 1) != TKUI_OK)
    {
        return 0;
    }
    for (int index = 1; index <= 16; ++index)
    {
        char title[32];
        snprintf(title, sizeof(title), "Task %d", index);
        if (!example_size(tkui_checkbox_utf8(view, title), TKUI_FILL, 32))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Open the scroll_view example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - scroll_view", example_build, argc, argv);
}
