#include "../shared/component_example.h"

/**
 * @brief Build a two-column dashboard with a heading spanning both columns.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *grid = tkui_grid_layout(root, 2, 2);
    tkui_widget *heading = tkui_label_utf8(grid, "Build summary");
    tkui_widget *passed = tkui_badge_utf8(grid, "Passed: 12");
    tkui_widget *pending = tkui_badge_utf8(grid, "Pending: 2");
    tkui_grid_track track = tkui_grid_track_default();
    track.size = TKUI_FILL;
    return example_size(grid, TKUI_FILL, TKUI_AUTO) && heading &&
           example_size(passed, TKUI_FILL, TKUI_AUTO) &&
           example_size(pending, TKUI_FILL, TKUI_AUTO) &&
           tkui_grid_set_column(grid, 0, &track) == TKUI_OK &&
           tkui_grid_set_column(grid, 1, &track) == TKUI_OK &&
           tkui_grid_set_cell(heading, 0, 0, 1, 2) == TKUI_OK &&
           tkui_grid_set_cell(passed, 1, 0, 1, 1) == TKUI_OK &&
           tkui_grid_set_cell(pending, 1, 1, 1, 1) == TKUI_OK;
}

/**
 * @brief Open the grid_layout example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - grid_layout", example_build, argc, argv);
}
