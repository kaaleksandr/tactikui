/** @file test_calendar_layout.c @brief Compact Calendar areas and precise grid boundaries. */
#include <tactik/core/tkui_calendar_layout.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a violation of the invariant with the line number.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar layout: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check expression once, regardless of the assembly mode. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the order of the area and its location within the given boundaries.
 * @param bounds External coordinates by value; the difference may be larger int.
 * @param rect Verified coordinates without ownership.
 * @return Unit for ordered nested area, including empty, otherwise zero.
 */
static int inside(tkui_core_rect bounds, tkui_core_rect rect)
{
    return rect.left >= bounds.left && rect.top >= bounds.top && rect.right <= bounds.right &&
           rect.bottom <= bounds.bottom && rect.right >= rect.left && rect.bottom >= rect.top;
}

/**
 * @brief Tests the topology of all domains regardless of the selected physical metrics.
 * @param layout Borrowed layout success, not NULL.
 * @return Does not return anything; does not recalculate the geometry.
 */
static void topology(const tkui_calendar_layout *layout)
{
    CHECK(inside(layout->bounds, layout->header));
    CHECK(inside(layout->header, layout->previous));
    CHECK(inside(layout->header, layout->title));
    CHECK(inside(layout->header, layout->next));
    CHECK(inside(layout->bounds, layout->weekdays));
    CHECK(inside(layout->bounds, layout->grid));
    CHECK(inside(layout->bounds, layout->picker));
    CHECK(inside(layout->bounds, layout->today));
    CHECK(layout->previous.right == layout->title.left);
    CHECK(layout->title.right == layout->next.left);
    CHECK(layout->header.bottom == layout->weekdays.top);
    CHECK(layout->weekdays.bottom == layout->grid.top);
    CHECK(layout->grid.bottom == layout->today.top);
    CHECK(layout->picker.top == layout->header.bottom);
    CHECK(layout->picker.bottom == layout->today.top);
}

/**
 * @brief Selects compact sizes, three font heights and custom indentations.
 * @return Returns nothing; checks to save strings when they are placed in the component.
 */
static void compact_cases(void)
{
    static const int fonts[] = { 9, 16, 32 };
    static const int paddings[] = { 0, 4, 40 };
    tkui_calendar_layout_input input = { 0 };
    tkui_calendar_layout layout;
    int width, height, mode, today;
    size_t font, padding;
    input.control_height = 32;
    input.text_padding = 4;
    input.edge = 1;
    input.bounds.left = -37;
    input.bounds.top = -19;
    for (mode = TKUI_CALENDAR_DAYS; mode <= TKUI_CALENDAR_YEARS; ++mode)
    {
        input.view = (tkui_calendar_view)mode;
        for (today = 0; today <= 1; ++today)
        {
            input.today_visible = today;
            for (font = 0; font < sizeof(fonts) / sizeof(*fonts); ++font)
            {
                input.font_height = fonts[font];
                for (padding = 0; padding < sizeof(paddings) / sizeof(*paddings); ++padding)
                {
                    input.padding = paddings[padding];
                    for (width = 0; width <= 160; ++width)
                    {
                        input.bounds.right = input.bounds.left + width;
                        for (height = 0; height <= 180; ++height)
                        {
                            int rows = mode == TKUI_CALENDAR_DAYS ? 8 : 5;
                            input.bounds.bottom = input.bounds.top + height;
                            CHECK(tkui_core_calendar_layout(&input, &layout));
                            topology(&layout);
                            if (height >= (rows + today) * input.font_height + 2)
                            {
                                CHECK(layout.header.bottom - layout.header.top >=
                                      input.font_height);
                                CHECK(layout.weekdays.bottom - layout.weekdays.top >=
                                      input.font_height);
                            }
                            if (!today)
                            {
                                CHECK(layout.today.top == layout.today.bottom);
                            }
                            if (failures > 20)
                            {
                                return;
                            }
                        }
                    }
                }
            }
        }
    }
}

/**
 * @brief Checks for accurate minimum row height and reduction of large padding.
 * @return Returns nothing; days have six lines, months/years have four.
 */
static void known_cases(void)
{
    tkui_calendar_layout_input input = { 0 };
    tkui_calendar_layout layout;
    input.bounds.right = 400;
    input.bounds.bottom = 138;
    input.font_height = 16;
    input.control_height = 32;
    input.text_padding = 4;
    input.padding = 4;
    input.edge = 1;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    CHECK(layout.header.top == 5 && layout.header.bottom == 21);
    CHECK(layout.weekdays.top == 21 && layout.weekdays.bottom == 37);
    CHECK(layout.grid.top == 37 && layout.grid.bottom == 133);
    CHECK(layout.previous.right == 21 && layout.next.left == 379);
    input.padding = INT_MAX;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    CHECK(layout.header.top == 5 && layout.grid.bottom == 133);
    input.today_visible = 1;
    input.bounds.bottom = 154;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    CHECK(layout.today.top == 133 && layout.today.bottom == 149);
    input.view = TKUI_CALENDAR_MONTHS;
    input.today_visible = 0;
    input.bounds.bottom = 90;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    CHECK(layout.picker.top == 21 && layout.picker.bottom == 85);
}

/**
 * @brief Checks for gaps and overlaps in both grids on all small dimensions.
 * @return Returns nothing; the common boundaries of the neighbors match, alias bounds/result for example.
 */
static void cell_cases(void)
{
    int picker, width, height, index;
    tkui_core_rect bounds = { -20, -10, 0, 0 }, cell, previous;
    for (picker = 0; picker <= 1; ++picker)
    {
        int columns = picker ? 3 : 7;
        int count = picker ? 12 : 42;
        for (width = 0; width <= 80; ++width)
        {
            bounds.right = bounds.left + width;
            for (height = 0; height <= 80; ++height)
            {
                bounds.bottom = bounds.top + height;
                for (index = 0; index < count; ++index)
                {
                    CHECK(tkui_core_calendar_cell_rect(&bounds, picker, index, &cell));
                    CHECK(inside(bounds, cell));
                    if (index % columns)
                    {
                        CHECK(previous.right == cell.left && previous.top == cell.top &&
                              previous.bottom == cell.bottom);
                    }
                    else
                    {
                        CHECK(cell.left == bounds.left);
                        if (index)
                        {
                            CHECK(previous.bottom == cell.top);
                        }
                    }
                    if (index % columns == columns - 1)
                    {
                        CHECK(cell.right == bounds.right);
                    }
                    previous = cell;
                }
                CHECK(cell.bottom == bounds.bottom);
            }
        }
    }
    bounds.left = 0;
    bounds.top = 0;
    bounds.right = 10;
    bounds.bottom = 6;
    CHECK(tkui_core_calendar_cell_rect(&bounds, 0, 1, &cell));
    CHECK(cell.left == 1 && cell.right == 3 && cell.top == 0 && cell.bottom == 1);
    CHECK(tkui_core_calendar_cell_rect(&bounds, 0, 1, &bounds));
    CHECK(!memcmp(&cell, &bounds, sizeof(cell)));
}

/**
 * @brief Checks extreme coordinates, broad arithmetic, and output saving on error.
 * @return Returns nothing; all successful areas are within the source bounds.
 */
static void boundary_cases(void)
{
    tkui_calendar_layout_input input = { 0 };
    tkui_calendar_layout layout, previous;
    tkui_core_rect cell = { 1, 2, 3, 4 }, saved = cell;
    input.bounds.left = INT_MIN;
    input.bounds.top = INT_MIN;
    input.bounds.right = INT_MAX;
    input.bounds.bottom = INT_MAX;
    input.font_height = 1;
    input.control_height = TKUI_LAYOUT_MAX_EXTENT;
    input.text_padding = TKUI_LAYOUT_MAX_EXTENT;
    input.padding = INT_MAX;
    input.edge = INT_MAX;
    input.today_visible = INT_MAX;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    topology(&layout);
    input.padding = 0;
    input.edge = 0;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    topology(&layout);
    input.font_height = TKUI_LAYOUT_MAX_EXTENT;
    CHECK(tkui_core_calendar_layout(&input, &layout));
    topology(&layout);
    CHECK(tkui_core_calendar_cell_rect(&input.bounds, 0, 41, &cell));
    CHECK(cell.right == INT_MAX && cell.bottom == INT_MAX);
    previous = layout;
    input.font_height = 0;
    CHECK(!tkui_core_calendar_layout(&input, &layout));
    CHECK(!memcmp(&layout, &previous, sizeof(layout)));
    input.font_height = 1;
    {
        int *fields[] = { &input.font_height,
                          &input.control_height,
                          &input.text_padding,
                          &input.padding,
                          &input.edge };
        size_t index;
        for (index = 0; index < sizeof(fields) / sizeof(*fields); ++index)
        {
            int saved_value = *fields[index];
            *fields[index] = -1;
            CHECK(!tkui_core_calendar_layout(&input, &layout));
            CHECK(!memcmp(&layout, &previous, sizeof(layout)));
            *fields[index] = saved_value;
        }
    }
    input.view = (tkui_calendar_view)-1;
    CHECK(!tkui_core_calendar_layout(&input, &layout));
    CHECK(!tkui_core_calendar_layout(NULL, &layout));
    CHECK(!tkui_core_calendar_layout(&input, NULL));
    CHECK(!memcmp(&layout, &previous, sizeof(layout)));
    cell = saved;
    CHECK(!tkui_core_calendar_cell_rect(NULL, 0, 0, &cell));
    CHECK(!tkui_core_calendar_cell_rect(&input.bounds, 0, -1, &cell));
    CHECK(!tkui_core_calendar_cell_rect(&input.bounds, 0, 42, &cell));
    CHECK(!tkui_core_calendar_cell_rect(&input.bounds, 1, 12, &cell));
    CHECK(!tkui_core_calendar_cell_rect(&input.bounds, 1, 0, NULL));
    CHECK(!memcmp(&cell, &saved, sizeof(cell)));
}

/**
 * @brief Runs portable physical layout checks without windows and font SDKs.
 * @return Zero on success, one on violation of the geometric contract.
 */
int main(void)
{
    known_cases();
    compact_cases();
    cell_cases();
    boundary_cases();
    return failures ? 1 : 0;
}
