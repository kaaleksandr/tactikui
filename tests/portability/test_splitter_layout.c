/** @file test_splitter_layout.c @brief The overall geometry of the Splitter without SDL, HWND and display. */
#include <tactik/core/tkui_splitter_layout.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

/** @brief The number of violations also checked in Release. */
static int failures;

/**
 * @brief Acknowledges the violation and prints the line number.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; increases the error counter on failure.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "splitter layout: %d\n", line);
        ++failures;
    }
}

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks a non-empty or null panel for content.
 * @param inner The rectangle to check, not NULL.
 * @param outer Ordered outer borders, not NULL.
 * @return 1 for a nested area, otherwise 0.
 */
static int inside(const tkui_core_rect *inner, const tkui_core_rect *outer)
{
    return inner->left >= outer->left && inner->right <= outer->right && inner->top >= outer->top &&
           inner->bottom <= outer->bottom && inner->left <= inner->right &&
           inner->top <= inner->bottom;
}

/**
 * @brief Checks for exact coordinates, both axes, AUTO and proportional compression of minimums.
 * @return Returns nothing; no allocations or platform calls.
 */
static void examples(void)
{
    tkui_splitter_state state;
    tkui_splitter_layout_input input = { 0 };
    tkui_splitter_layout layout;
    tkui_core_rect empty = { 0, 0, 0, 0 };
    tkui_core_splitter_init(&state);
    CHECK(state.orientation == TKUI_HORIZONTAL && state.position == TKUI_AUTO &&
          state.thickness == 8);
    CHECK(!state.dragging && !state.drag_serial && !state.mutation_serial);
    input.bounds.left = 10;
    input.bounds.top = 20;
    input.bounds.right = 210;
    input.bounds.bottom = 120;
    input.orientation = TKUI_HORIZONTAL;
    input.padding = 5;
    input.thickness = 8;
    input.position = TKUI_AUTO;
    input.visible_mask = 3;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
    CHECK(layout.count == 2 && !layout.vertical && layout.available == 182 &&
          layout.position == 91);
    CHECK(layout.content.left == 15 && layout.content.right == 205);
    CHECK(layout.panes[0].right == 106 && layout.handle.left == 106 && layout.handle.right == 114);
    CHECK(layout.panes[1].left == 114 && layout.panes[1].right == 205);
    input.position = INT_MAX;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK && layout.position == 182);
    input.position = 0;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK && !layout.position);
    input.position = TKUI_AUTO;
    input.minimum[0] = 120;
    input.minimum[1] = 100;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
    CHECK(layout.minimum == 99 && layout.maximum == 99 && layout.position == 99);
    input.orientation = TKUI_VERTICAL;
    input.minimum[0] = input.minimum[1] = 0;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
    CHECK(layout.vertical && layout.available == 82 && layout.position == 41);
    CHECK(layout.handle.top == 66 && layout.handle.bottom == 74);
    input.visible_mask = 2;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
    CHECK(layout.count == 1 && layout.position == 90 && layout.available == 90);
    CHECK(!memcmp(&layout.panes[1], &layout.content, sizeof(layout.content)));
    CHECK(!memcmp(&layout.panes[0], &empty, sizeof(empty)));
    CHECK(!memcmp(&layout.handle, &empty, sizeof(empty)));
    input.visible_mask = 0;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
    CHECK(!layout.count && !layout.position && layout.available == 90);
}

/**
 * @brief Selects narrow areas, indents, visibility and positions, checking for length retention.
 * @return Returns nothing; all panels remain inside the contents, no remains are lost.
 */
static void invariants(void)
{
    tkui_splitter_layout_input input = { 0 };
    tkui_splitter_layout layout;
    int axis, width, height, padding, position;
    unsigned mask;
    for (axis = TKUI_HORIZONTAL; axis <= TKUI_VERTICAL; ++axis)
    {
        input.orientation = (tkui_orientation)axis;
        for (width = 0; width <= 32; ++width)
        {
            for (height = 0; height <= 16; ++height)
            {
                input.bounds.left = -3;
                input.bounds.top = 7;
                input.bounds.right = width - 3;
                input.bounds.bottom = height + 7;
                for (padding = 0; padding <= 20; padding += 5)
                {
                    input.padding = padding;
                    input.thickness = 8;
                    input.minimum[0] = 17;
                    input.minimum[1] = 23;
                    for (mask = 0; mask <= 3; ++mask)
                    {
                        input.visible_mask = mask;
                        for (position = TKUI_AUTO; position <= 40; position += 13)
                        {
                            input.position = position;
                            CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
                            CHECK(inside(&layout.content, &input.bounds));
                            if (mask & 1)
                            {
                                CHECK(inside(&layout.panes[0], &layout.content));
                            }
                            if (mask & 2)
                            {
                                CHECK(inside(&layout.panes[1], &layout.content));
                            }
                            if (mask == 3)
                            {
                                int first = layout.vertical
                                                ? layout.panes[0].bottom - layout.panes[0].top
                                                : layout.panes[0].right - layout.panes[0].left;
                                int second = layout.vertical
                                                 ? layout.panes[1].bottom - layout.panes[1].top
                                                 : layout.panes[1].right - layout.panes[1].left;
                                CHECK(inside(&layout.handle, &layout.content));
                                CHECK(first == layout.position &&
                                      first + second == layout.available);
                                CHECK(layout.minimum <= layout.position &&
                                      layout.position <= layout.maximum);
                            }
                        }
                    }
                }
            }
        }
    }
}

/**
 * @brief Checks int32 boundaries and output invariance with incorrect parameters.
 * @return Returns nothing; minimum/length products do not overflow int64.
 */
static void limits(void)
{
    tkui_splitter_layout_input input = { 0 }, invalid;
    tkui_splitter_layout layout, saved;
    int field;
    input.orientation = TKUI_HORIZONTAL;
    input.bounds.left = INT_MIN;
    input.bounds.right = -1;
    input.bounds.bottom = 1;
    input.visible_mask = 3;
    input.position = TKUI_AUTO;
    input.minimum[0] = input.minimum[1] = INT_MAX;
    CHECK(tkui_core_splitter_layout(&input, &layout) == TKUI_OK);
    CHECK(layout.available == INT_MAX && layout.minimum == INT_MAX / 2);
    CHECK(layout.maximum == layout.minimum && layout.position == layout.minimum);
    CHECK(inside(&layout.panes[0], &input.bounds) && inside(&layout.panes[1], &input.bounds));
    saved = layout;
    for (field = 0; field < 7; ++field)
    {
        invalid = input;
        switch (field)
        {
            case 0:
                invalid.orientation = (tkui_orientation)99;
                break;
            case 1:
                invalid.padding = -1;
                break;
            case 2:
                invalid.thickness = -1;
                break;
            case 3:
                invalid.minimum[0] = -1;
                break;
            case 4:
                invalid.position = TKUI_FILL;
                break;
            case 5:
                invalid.visible_mask = 4;
                break;
            default:
                invalid.bounds.right = INT_MAX;
                break;
        }
        CHECK(tkui_core_splitter_layout(&invalid, &layout) == TKUI_ERROR_ARGUMENT);
        CHECK(!memcmp(&layout, &saved, sizeof(saved)));
    }
    CHECK(tkui_core_splitter_layout(NULL, &layout) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&layout, &saved, sizeof(saved)));
    CHECK(tkui_core_splitter_layout(&input, NULL) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Runs headless checks of the Splitter's common geometry.
 * @return Zero on success, one on any failure; no memory or windows are created.
 */
int main(void)
{
    examples();
    invariants();
    limits();
    return failures ? 1 : 0;
}
