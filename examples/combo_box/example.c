#include "../shared/component_example.h"

/**
 * @brief Choose a time zone with keyboard search and an initial selection.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *label = tkui_label_utf8(root, "Time zone");
    tkui_widget *zones = tkui_combo_box(root);
    return label && zones && tkui_set_labelled_by(zones, label) == TKUI_OK &&
           tkui_combo_box_add_item_utf8(zones, "London", NULL) == TKUI_OK &&
           tkui_combo_box_add_item_utf8(zones, "Paris", NULL) == TKUI_OK &&
           tkui_combo_box_add_item_utf8(zones, "Tokyo", NULL) == TKUI_OK &&
           tkui_combo_box_set_text_search_enabled(zones, 1) == TKUI_OK &&
           tkui_combo_box_set_current_index(zones, 0) == TKUI_OK;
}

/**
 * @brief Open the combo_box example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - combo_box", example_build, argc, argv);
}
