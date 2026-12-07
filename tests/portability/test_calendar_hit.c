/** @file test_calendar_hit.c @brief Real boundaries of Calendar parts and availability filtering. */
#include <tactik/core/tkui_calendar_input.h>
#include <limits.h>
#include <stdio.h>

/** @brief A bug counter without dependency on NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar hit: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Creates a model with full range and February of a leap year shown.
 * @return Independent model; first day of the week and hours are transmitted separately.
 */
static tkui_calendar_state fixture(void)
{
    tkui_widget_state widget;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_CALENDAR, 1);
    widget.calendar.year = 2024;
    widget.calendar.month = 2;
    widget.calendar.date.year = 2024;
    widget.calendar.date.month = 2;
    widget.calendar.date.day = 29;
    return widget.calendar;
}

/**
 * @brief Prepares the actual general layout for different sizes and levels.
 * @param state Borrowing valid model, not NULL.
 * @param width A non-negative width in physical pixels.
 * @param height A non-negative height in physical pixels.
 * @return A calculated layout with a shifted coordinate start without resources.
 */
static tkui_calendar_layout geometry(const tkui_calendar_state *state, int width, int height)
{
    tkui_calendar_layout_input input = { 0 };
    tkui_calendar_layout layout = { 0 };
    input.bounds.left = -7;
    input.bounds.top = -11;
    input.bounds.right = width - 7;
    input.bounds.bottom = height - 11;
    input.view = state->view;
    input.font_height = 19;
    input.control_height = 32;
    input.text_padding = 4;
    input.padding = 6;
    input.edge = 1;
    input.today_visible = state->today_visible;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    return layout;
}

/**
 * @brief Checks all pixels of all cells, including common edges and degenerate areas.
 * @return Returns nothing; each pixel of a non-empty accessible cell has its exact index.
 */
static void grid_cases(void)
{
    static const int widths[] = { 0, 1, 13, 22, 53, 111, 280 };
    static const int heights[] = { 0, 1, 33, 81, 180, 350 };
    size_t w, h;
    int view, index;
    for (view = TKUI_CALENDAR_DAYS; view <= TKUI_CALENDAR_YEARS; ++view)
    {
        tkui_calendar_state state = fixture();
        state.view = (tkui_calendar_view)view;
        for (w = 0; w < sizeof(widths) / sizeof(*widths); ++w)
        {
            for (h = 0; h < sizeof(heights) / sizeof(*heights); ++h)
            {
                tkui_calendar_layout layout = geometry(&state, widths[w], heights[h]);
                const tkui_core_rect *grid =
                    view == TKUI_CALENDAR_DAYS ? &layout.grid : &layout.picker;
                for (index = 0; index < (view == TKUI_CALENDAR_DAYS ? 42 : 12); ++index)
                {
                    tkui_core_rect cell;
                    int x, y;
                    CHECK(tkui_core_calendar_cell_rect(
                        grid, view != TKUI_CALENDAR_DAYS, index, &cell));
                    for (y = cell.top; y < cell.bottom; ++y)
                    {
                        for (x = cell.left; x < cell.right; ++x)
                        {
                            CHECK(tkui_core_calendar_hit(&state, &layout, 0, state.date, x, y) ==
                                  index);
                        }
                    }
                }
                CHECK(tkui_core_calendar_hit(
                          &state, &layout, 0, state.date, layout.bounds.right, layout.bounds.top) ==
                      TKUI_CORE_CALENDAR_NONE);
                CHECK(
                    tkui_core_calendar_hit(
                        &state, &layout, 0, state.date, layout.bounds.left, layout.bounds.bottom) ==
                    TKUI_CORE_CALENDAR_NONE);
            }
        }
    }
}

/**
 * @brief Checks filtering by range, first day of the week, working parts, and date limits.
 * @return Returns nothing; years header, forbidden arrows/today, and wrong targets are not available.
 */
static void availability_cases(void)
{
    tkui_calendar_state state = fixture();
    tkui_calendar_layout layout = geometry(&state, 280, 350);
    tkui_core_rect cell;
    tkui_date invalid = { 0 };
    int weekday, index;
    CHECK(tkui_core_calendar_hit(
              &state, &layout, 0, state.date, layout.previous.left, layout.previous.top) ==
          TKUI_CORE_CALENDAR_PREVIOUS);
    CHECK(
        tkui_core_calendar_hit(&state, &layout, 0, state.date, layout.next.left, layout.next.top) ==
        TKUI_CORE_CALENDAR_NEXT);
    CHECK(tkui_core_calendar_hit(
              &state, &layout, 0, state.date, layout.title.left, layout.title.top) ==
          TKUI_CORE_CALENDAR_HEADER);
    CHECK(tkui_core_calendar_hit(
              &state, &layout, 0, state.date, layout.today.left, layout.today.top) ==
          TKUI_CORE_CALENDAR_TODAY);
    CHECK(
        tkui_core_calendar_hit(&state, &layout, 0, invalid, layout.today.left, layout.today.top) ==
        TKUI_CORE_CALENDAR_NONE);
    state.minimum = state.date;
    state.maximum = state.date;
    for (weekday = 0; weekday < 7; ++weekday)
    {
        int found = 0;
        for (index = 0; index < 42; ++index)
        {
            tkui_date date;
            int available = tkui_core_calendar_cell_date(&state, weekday, index, &date) &&
                            tkui_core_calendar_selectable(&state, date);
            CHECK(tkui_core_calendar_cell_rect(&layout.grid, 0, index, &cell));
            CHECK(
                tkui_core_calendar_hit(&state, &layout, weekday, state.date, cell.left, cell.top) ==
                (available ? index : TKUI_CORE_CALENDAR_NONE));
            found += available;
        }
        CHECK(found == 1);
    }
    CHECK(tkui_core_calendar_hit(
              &state, &layout, 0, state.date, layout.previous.left, layout.previous.top) ==
          TKUI_CORE_CALENDAR_NONE);
    CHECK(
        tkui_core_calendar_hit(&state, &layout, 0, state.date, layout.next.left, layout.next.top) ==
        TKUI_CORE_CALENDAR_NONE);
    state.view = TKUI_CALENDAR_MONTHS;
    layout = geometry(&state, 280, 350);
    for (index = 0; index < 12; ++index)
    {
        CHECK(tkui_core_calendar_cell_rect(&layout.picker, 1, index, &cell));
        CHECK(tkui_core_calendar_hit(&state, &layout, 0, state.date, cell.left, cell.top) ==
              (index == 1 ? index : TKUI_CORE_CALENDAR_NONE));
    }
    state.view = TKUI_CALENDAR_YEARS;
    layout = geometry(&state, 280, 350);
    CHECK(tkui_core_calendar_hit(
              &state, &layout, 0, state.date, layout.title.left, layout.title.top) ==
          TKUI_CORE_CALENDAR_NONE);
    state = fixture();
    state.year = 1;
    state.month = 1;
    layout = geometry(&state, 280, 350);
    CHECK(tkui_core_calendar_cell_rect(&layout.grid, 0, 0, &cell));
    CHECK(tkui_core_calendar_hit(&state, &layout, 6, state.date, cell.left, cell.top) ==
          TKUI_CORE_CALENDAR_NONE);
    CHECK(tkui_core_calendar_hit(NULL, &layout, 0, state.date, 0, 0) == TKUI_CORE_CALENDAR_NONE);
    CHECK(tkui_core_calendar_hit(&state, NULL, 0, state.date, 0, 0) == TKUI_CORE_CALENDAR_NONE);
    CHECK(tkui_core_calendar_hit(&state, &layout, 7, state.date, 0, 0) == TKUI_CORE_CALENDAR_NONE);
    CHECK(tkui_core_calendar_hit(&state, &layout, 0, state.date, INT_MIN, INT_MAX) ==
          TKUI_CORE_CALENDAR_NONE);
}

/**
 * @brief Runs a headless check of the Calendar pointer on the actual renderer geometry.
 * @return Zero for success, one for violations.
 */
int main(void)
{
    grid_cases();
    availability_cases();
    return failures ? 1 : 0;
}
