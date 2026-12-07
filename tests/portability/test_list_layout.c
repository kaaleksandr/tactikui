/** @file test_list_layout.c @brief Row metrics, compact areas and large scroll without window. */
#include <tactik/core/tkui_list_layout.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>
static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The string of the condition to be tested.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "list layout: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks for automatic and explicit sizes, header and compact clipping.
 * @return Returns nothing; geometry depends only on physical metrics.
 */
static void metrics(void)
{
    tkui_core_rect client = { 0, 0, 200, 100 };
    tkui_list_layout result, before;
    int width, height, details;
    CHECK(tkui_core_list_layout(&client, 16, 4, 28, 0, 1, 300, &result) == TKUI_OK);
    CHECK(result.row_height == 28 && result.header_height == 28 && result.total_width == 300);
    CHECK(result.body.left == 1 && result.body.top == 29 && result.body.right == 199 &&
          result.body.bottom == 99);
    CHECK(tkui_core_list_layout(&client, 16, 4, 28, 12, 1, 300, &result) == TKUI_OK);
    CHECK(result.row_height == 12 && result.header_height == 28);
    CHECK(tkui_core_list_layout(&client, 30, 6, 28, 0, 0, 300, &result) == TKUI_OK);
    CHECK(result.row_height == 42 && !result.header_height && result.total_width == 198);
    CHECK(result.body.top == 1);
    before = result;
    CHECK(tkui_core_list_layout(&client, -1, 4, 28, 0, 0, 0, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&result, &before, sizeof(result)));
    CHECK(tkui_core_list_layout(NULL, 16, 4, 28, 0, 0, 0, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_list_layout(&client, 16, 4, 28, 0, 0, 0, NULL) == TKUI_ERROR_ARGUMENT);
    for (width = 0; width < 5; ++width)
    {
        for (height = 0; height < 5; ++height)
        {
            for (details = 0; details <= 1; ++details)
            {
                client.right = width;
                client.bottom = height;
                CHECK(tkui_core_list_layout(&client, 16, 4, 28, 0, details, 100, &result) ==
                      TKUI_OK);
                CHECK(result.body.left <= result.body.right &&
                      result.body.top <= result.body.bottom);
                CHECK(result.body.right == (width <= 1 ? width : width - 1));
                CHECK(result.body.bottom == (height <= 1 ? height : height - 1));
                CHECK(!details || result.body.top == result.body.bottom);
            }
        }
    }
    client.left = INT_MIN;
    client.top = INT_MAX - 10;
    client.right = client.bottom = INT_MAX;
    CHECK(tkui_core_list_layout(&client, INT_MAX, INT_MAX, 0, 0, 0, 0, &result) == TKUI_OK);
    CHECK(result.row_height == INT_MAX && result.total_width == INT_MAX);
    CHECK(tkui_core_list_layout(&result.body, INT_MAX, 0, 0, 1, 1, INT_MAX, &result) == TKUI_OK);
    CHECK(result.row_height == 1 && result.header_height == INT_MAX &&
          result.body.top == result.body.bottom);
    client.left = 5;
    client.right = 4;
    CHECK(tkui_core_list_layout(&client, 0, 0, 0, 0, 0, 0, &result) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks for excluding edges, fractional scroll string, and int64_t limits.
 * @return Returns nothing; empty and over-deleted lines fail.
 */
static void hit_testing(void)
{
    tkui_core_rect body = { 1, 29, 199, 99 };
    CHECK(tkui_core_list_row_at(&body, 28, 10, 0, 1, 29) == 0);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 0, 198, 56) == 0);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 0, 1, 57) == 1);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 27, 1, 29) == 0);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 27, 1, 30) == 1);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 0, 199, 29) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 0, 1, 99) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, 10, 0, 0, 29) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, 10, -1, 1, 29) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, 10, -1, 1, 30) == 0);
    CHECK(tkui_core_list_row_at(&body, 28, 1, 0, 1, 57) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, INT_MAX, INT64_MAX, 1, 98) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, INT_MAX, INT64_MIN, 1, 98) == -1);
    CHECK(tkui_core_list_row_at(&body, INT_MAX, INT_MAX, (int64_t)(INT_MAX - 1) * INT_MAX, 1, 29) ==
          INT_MAX - 1);
    CHECK(tkui_core_list_row_at(&body, 0, 10, 0, 1, 29) == -1);
    CHECK(tkui_core_list_row_at(NULL, 28, 10, 0, 1, 29) == -1);
    CHECK(tkui_core_list_row_at(&body, 28, 0, 0, 1, 29) == -1);
}

/** @brief Verified indexes and variable physical widths of three columns. */
typedef struct column_fixture
{
    int order[3], widths[3];
} column_fixture;

/**
 * @brief Transmits column data without dependence on native/SDL model.
 * @param context Borrowed column_fixture, not NULL.
 * @param position Verified position 0..2.
 * @param logical Required output of the logical index.
 * @param width Required output of physical width.
 * @return 1 for existing logical index, otherwise 0.
 */
static int read_column(const void *context, int position, int *logical, int *width)
{
    const column_fixture *data = (const column_fixture *)context;
    *logical = data->order[position];
    if (*logical < 0 || *logical >= 3)
    {
        return 0;
    }
    *width = data->widths[*logical];
    return 1;
}

/**
 * @brief Checks for visual order, excluding edges, large widths, and incorrect data.
 * @return Returns nothing; the bounds error preserves the output values.
 */
static void columns(void)
{
    column_fixture data = { { 2, 0, 1 }, { 10, 20, 30 } };
    tkui_list_columns_geometry geometry = { 3, read_column, &data };
    int64_t left;
    int width;
    CHECK(tkui_core_list_column_bounds(&geometry, 0, &left, &width) && left == 30 && width == 10);
    CHECK(tkui_core_list_column_bounds(&geometry, 1, &left, &width) && left == 40 && width == 20);
    CHECK(tkui_core_list_column_bounds(&geometry, 2, &left, &width) && left == 0 && width == 30);
    CHECK(tkui_core_list_column_at(&geometry, -1) == -1);
    CHECK(tkui_core_list_column_at(&geometry, 0) == 2);
    CHECK(tkui_core_list_column_at(&geometry, 29) == 2);
    CHECK(tkui_core_list_column_at(&geometry, 30) == 0);
    CHECK(tkui_core_list_column_at(&geometry, 39) == 0);
    CHECK(tkui_core_list_column_at(&geometry, 40) == 1);
    CHECK(tkui_core_list_column_at(&geometry, 59) == 1);
    CHECK(tkui_core_list_column_at(&geometry, 60) == -1);
    data.widths[0] = data.widths[1] = data.widths[2] = INT_MAX;
    CHECK(tkui_core_list_column_bounds(&geometry, 1, &left, &width) &&
          left == (int64_t)INT_MAX * 2);
    CHECK(tkui_core_list_column_at(&geometry, left) == 1);
    CHECK(tkui_core_list_column_at(&geometry, INT64_MAX) == -1);
    data.widths[2] = 0;
    left = 123;
    width = 456;
    CHECK(!tkui_core_list_column_bounds(&geometry, 0, &left, &width) && left == 123 &&
          width == 456);
    CHECK(tkui_core_list_column_at(&geometry, 0) == -1);
    data.order[0] = 3;
    CHECK(tkui_core_list_column_at(&geometry, 0) == -1);
    CHECK(!tkui_core_list_column_bounds(&geometry, 3, &left, &width));
    geometry.count = 0;
    CHECK(tkui_core_list_column_at(&geometry, 0) == -1);
    CHECK(!tkui_core_list_column_bounds(&geometry, 0, &left, &width));
    CHECK(tkui_core_list_column_at(NULL, 0) == -1);
}

/**
 * @brief Checks the clipping of extended coordinates to narrow and alias input/output.
 * @return Returns nothing; empty intersections are completely reset.
 */
static void clipping(void)
{
    tkui_core_rect clip = { 10, 20, 90, 80 }, result;
    CHECK(tkui_core_list_clip(INT64_MIN, INT64_MIN, INT64_MAX, INT64_MAX, &clip, &result));
    CHECK(!memcmp(&clip, &result, sizeof(clip)));
    CHECK(tkui_core_list_clip(0, 30, 40, 100, &clip, &result));
    CHECK(result.left == 10 && result.top == 30 && result.right == 40 && result.bottom == 80);
    CHECK(!tkui_core_list_clip(90, 20, 100, 50, &clip, &result));
    CHECK(!result.left && !result.top && !result.right && !result.bottom);
    CHECK(!tkui_core_list_clip(INT64_MAX - 1, 0, INT64_MAX, 50, &clip, &result));
    CHECK(!tkui_core_list_clip(0, INT64_MIN, 50, INT64_MIN + 1, &clip, &result));
    CHECK(tkui_core_list_clip(20, 30, 60, 70, &clip, &clip));
    CHECK(clip.left == 20 && clip.top == 30 && clip.right == 60 && clip.bottom == 70);
    CHECK(!tkui_core_list_clip(0, 0, 100, 100, NULL, &result));
    CHECK(!tkui_core_list_clip(0, 0, 100, 100, &clip, NULL));
}

/**
 * @brief Checks for general keyboard string breaks, no current string, and int limits.
 * @return Returns nothing; the table sets user behavior independently of the backend.
 */
static void navigation(void)
{
    static const struct
    {
        int count, current, page;
        tkui_row_navigation command;
        int expected;
    } cases[] = { { 0, -1, 1, TKUI_ROW_DOWN, -1 },
                  { -1, -1, 1, TKUI_ROW_UP, -1 },
                  { 10, -2, 1, TKUI_ROW_DOWN, -1 },
                  { 10, 10, 1, TKUI_ROW_UP, -1 },
                  { 10, 0, 0, TKUI_ROW_DOWN, -1 },
                  { 10, 0, -1, TKUI_ROW_DOWN, -1 },
                  { 10, 0, 1, (tkui_row_navigation)-1, -1 },
                  { 10, 0, 1, (tkui_row_navigation)6, -1 },
                  { 10, -1, 7, TKUI_ROW_UP, 9 },
                  { 10, -1, 7, TKUI_ROW_DOWN, 0 },
                  { 10, -1, 7, TKUI_ROW_HOME, 0 },
                  { 10, -1, 7, TKUI_ROW_END, 9 },
                  { 10, -1, 7, TKUI_ROW_PAGE_UP, 0 },
                  { 10, -1, 7, TKUI_ROW_PAGE_DOWN, 0 },
                  { 10, 0, 7, TKUI_ROW_UP, 0 },
                  { 10, 0, 7, TKUI_ROW_DOWN, 1 },
                  { 10, 0, 7, TKUI_ROW_PAGE_UP, 0 },
                  { 10, 0, 7, TKUI_ROW_PAGE_DOWN, 7 },
                  { 10, 9, 7, TKUI_ROW_DOWN, 9 },
                  { 10, 9, 7, TKUI_ROW_UP, 8 },
                  { 10, 9, 7, TKUI_ROW_PAGE_UP, 2 },
                  { 10, 9, 7, TKUI_ROW_PAGE_DOWN, 9 },
                  { 10, 5, 7, TKUI_ROW_HOME, 0 },
                  { 10, 5, 7, TKUI_ROW_END, 9 },
                  { 1, -1, INT_MAX, TKUI_ROW_UP, 0 },
                  { 1, 0, INT_MAX, TKUI_ROW_PAGE_DOWN, 0 },
                  { INT_MAX, INT_MAX - 2, INT_MAX, TKUI_ROW_DOWN, INT_MAX - 1 },
                  { INT_MAX, INT_MAX - 1, INT_MAX, TKUI_ROW_DOWN, INT_MAX - 1 },
                  { INT_MAX, INT_MAX - 1, INT_MAX, TKUI_ROW_PAGE_DOWN, INT_MAX - 1 },
                  { INT_MAX, INT_MAX - 1, INT_MAX, TKUI_ROW_PAGE_UP, 0 },
                  { INT_MAX, 0, INT_MAX - 1, TKUI_ROW_PAGE_DOWN, INT_MAX - 1 },
                  { INT_MAX, INT_MAX - 1, INT_MAX - 1, TKUI_ROW_PAGE_UP, 0 } };

    size_t index;
    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
    {
        CHECK(tkui_core_row_navigate(cases[index].count,
                                     cases[index].current,
                                     cases[index].page,
                                     cases[index].command) == cases[index].expected);
    }
}

/**
 * @brief Checks the geometry and general navigation of visible strings without window resources.
 * @return Zero if successful, otherwise one.
 */
int main(void)
{
    metrics();
    hit_testing();
    columns();
    clipping();
    navigation();
    return failures ? 1 : 0;
}
