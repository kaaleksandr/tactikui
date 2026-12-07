#include "../shared/component_example.h"

/**
 * @brief Restrict booking to one month and start the week on Monday.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    const tkui_date first = { 2027, 6, 1 };
    const tkui_date last = { 2027, 6, 30 };
    tkui_widget *calendar = tkui_calendar(root);
    return calendar && tkui_calendar_set_range(calendar, &first, &last) == TKUI_OK &&
           tkui_calendar_set_date(calendar, first) == TKUI_OK &&
           tkui_calendar_set_displayed_month(calendar, first.year, first.month) == TKUI_OK &&
           tkui_calendar_set_first_day_of_week(calendar, 0) == TKUI_OK;
}

/**
 * @brief Open the calendar example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - calendar", example_build, argc, argv);
}
