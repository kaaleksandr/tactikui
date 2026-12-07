#include "../shared/component_example.h"

/**
 * @brief Group two mutually exclusive page orientations.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *portrait = tkui_radio_button_utf8(root, "Portrait");
    tkui_widget *landscape = tkui_radio_button_utf8(root, "Landscape");
    if (!portrait || !landscape || tkui_radio_button_set_group(portrait, 1) != TKUI_OK ||
        tkui_radio_button_set_group(landscape, 1) != TKUI_OK)
    {
        return 0;
    }
    tkui_set_checked(portrait, 1);
    return 1;
}

/**
 * @brief Open the radio_button example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - radio_button", example_build, argc, argv);
}
