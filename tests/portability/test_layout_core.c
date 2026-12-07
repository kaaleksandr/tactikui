/**
 * @file test_layout_core.c
 * @brief Checks the general geometry of rows, columns and grids without a window system.
 */
#include "../../src/core/tkui_layout.h"
#include <stdio.h>

/** @brief Number of conditions breached. */
static int failures;

/**
 * @brief Considers the result of one independent condition.
 * @param condition Nonzero on success.
 * @param message Required ASCII borrowed description; not NULL.
 * @return Returns nothing; error increases failures and is output to stderr.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Checks the co-location of fixed, AUTO, FILL, grow and the hidden child.
 * @return Returns nothing; checks the total boundary, dimensions, and inner spaces.
 */
static void test_linear_mixed(void)
{
    tkui_layout_axis_state axis;
    int offset = -1;
    int fill = tkui_layout_item_weight(0, TKUI_FILL, 0);
    int grow = tkui_layout_item_weight(3, TKUI_AUTO, 0);

    require(tkui_layout_item_weight(0, 30, 0) == 0, "fixed item has no implicit weight");
    require(tkui_layout_item_weight(0, TKUI_AUTO, 0) == 0, "AUTO has no implicit weight");
    require(tkui_layout_item_weight(5, 30, 0) == 5, "explicit grow also applies to fixed size");
    require(tkui_layout_item_weight(3, TKUI_FILL, 1) == 0, "intrinsic picture excludes stretching");
    require(fill == 1 && grow == 3, "FILL and grow weights");

    tkui_layout_axis_reset(&axis);
    tkui_layout_axis_add(&axis, 30, 0, 1);
    tkui_layout_axis_add(&axis, INT_MAX, INT_MAX, 0);
    tkui_layout_axis_add(&axis, 20, 0, 1);
    tkui_layout_axis_add(&axis, 10, fill, 1);
    tkui_layout_axis_add(&axis, 5, grow, 1);
    require(tkui_layout_axis_extent(&axis, 2) == 71,
            "hidden item contributes neither size nor gap");
    tkui_layout_axis_begin(&axis, 111, 2, 7);

    require(tkui_layout_axis_next(&axis, 30, 0, 1, &offset) == 30 && offset == 7,
            "fixed item retains its basis");
    require(tkui_layout_axis_next(&axis, INT_MAX, INT_MAX, 0, &offset) == 0 && offset == 39,
            "hidden item does not advance cursor");
    require(tkui_layout_axis_next(&axis, 20, 0, 1, &offset) == 20 && offset == 39,
            "AUTO retains measured size");
    require(tkui_layout_axis_next(&axis, 10, fill, 1, &offset) == 20 && offset == 61,
            "FILL receives one quarter of remaining space");
    require(tkui_layout_axis_next(&axis, 5, grow, 1, &offset) == 35 && offset == 83,
            "grow receives the remaining three quarters");
    require(offset + 35 == 118 && axis.remaining == 0 && axis.remaining_weights == 0,
            "last item ends at origin plus the available extent");
}

/**
 * @brief Checks for pixel rounding, tight containers, and negative scroll start.
 * @return Returns nothing; natural minimums are maintained even outside the container.
 */
static void test_linear_rounding_and_shortage(void)
{
    tkui_layout_axis_state axis;
    int index, offset;
    const int expected[] = { 1, 1, 0 };

    tkui_layout_axis_reset(&axis);
    for (index = 0; index < 3; ++index)
    {
        tkui_layout_axis_add(&axis, 0, 1, 1);
    }
    tkui_layout_axis_begin(&axis, 2, 0, 0);
    for (index = 0; index < 3; ++index)
    {
        require(tkui_layout_axis_next(&axis, 0, 1, 1, NULL) == expected[index],
                "round half up preserves legacy pixel allocation");
    }
    require(axis.cursor == 2 && axis.remaining == 0, "rounding loses no pixels");

    tkui_layout_axis_reset(&axis);
    tkui_layout_axis_add(&axis, 30, 1, 1);
    tkui_layout_axis_add(&axis, 20, 3, 1);
    tkui_layout_axis_begin(&axis, 12, 5, -40);
    require(tkui_layout_axis_next(&axis, 30, 1, 1, &offset) == 30 && offset == -40,
            "tight container retains measured minimum and negative scroll origin");
    require(tkui_layout_axis_next(&axis, 20, 3, 1, &offset) == 20 && offset == -5,
            "tight container retains second minimum and gap");

    tkui_layout_axis_reset(&axis);
    require(tkui_layout_axis_extent(&axis, INT_MAX) == 0, "empty container has no gap");
    tkui_layout_axis_begin(&axis, -1, -5, 12);
    require(axis.remaining == 0 && axis.gap == 0 && axis.cursor == 12,
            "negative available size and gap are normalized");
}

/**
 * @brief Checks the horizontal size with minimums and the image's own size.
 * @return Returns nothing; AUTO/FILL retains the previous semantics of linear containers.
 */
static void test_cross_axis(void)
{
    require(tkui_layout_cross_size(20, 40, 30, 100, 0) == 30,
            "minimum takes precedence over fixed size");
    require(tkui_layout_cross_size(TKUI_AUTO, 40, 20, 70, 0) == 70,
            "cross-axis AUTO fills the available space");
    require(tkui_layout_cross_size(TKUI_FILL, 40, 80, 70, 0) == 80,
            "cross-axis FILL retains a larger minimum");
    require(tkui_layout_cross_size(TKUI_FILL, 45, 20, 100, 1) == 45,
            "intrinsic image keeps natural size");
    require(tkui_layout_cross_size(20, 45, 60, 100, 1) == 60,
            "intrinsic image still respects minimum");
}

/**
 * @brief Checks merged cells, FILL weights, fixed tracks and offsets.
 * @return Returns nothing; natural sizes do not change after allocate.
 */
static void test_grid_tracks(void)
{
    tkui_grid_axis tracks[] = { { { 10, 0, 0 }, 10, 0, 0 },
                                { { TKUI_AUTO, 0, 0 }, 0, 0, 0 },
                                { { TKUI_FILL, 0, 2 }, 3, 0, 0 },
                                { { TKUI_FILL, 0, 0 }, 0, 0, 0 } };

    require(tkui_grid_axis_has_auto(tracks, 0, 4), "AUTO requires content measurement");
    require(!tkui_grid_axis_has_auto(tracks, 2, 2), "FILL does not implicitly become AUTO");
    tkui_grid_axis_require(tracks, 1, 3, 20, 1);
    require(tracks[0].natural == 10 && tracks[1].natural == 4 && tracks[2].natural == 10 &&
                tracks[3].natural == 4,
            "spanned demand is split between AUTO and weighted FILL");
    require(tkui_grid_axis_extent(tracks, 1, 3, 1, 0) == 20,
            "spanned demand counts only its internal gaps");
    tkui_grid_axis_require(tracks, 0, 1, 999, 1);
    require(tracks[0].natural == 10, "fixed track ignores content demand");

    tkui_grid_axis_allocate(tracks, 4, 51, 1);
    require(tracks[0].size == 10 && tracks[1].size == 4 && tracks[2].size == 23 &&
                tracks[3].size == 11,
            "only FILL receives additional room");
    require(tracks[0].offset == 0 && tracks[1].offset == 11 && tracks[2].offset == 16 &&
                tracks[3].offset == 40,
            "grid offsets preserve exact gaps and final edge");
    require(tkui_grid_axis_extent(tracks, 0, 4, 1, 1) == 51,
            "grid allocation consumes its available width");
    require(tkui_grid_axis_extent(tracks, 0, 4, 1, 0) == 31,
            "allocation does not overwrite natural sizes");

    tkui_grid_axis_allocate(tracks, 4, 2, 1);
    require(tracks[0].size == 10 && tracks[1].size == 4 && tracks[2].size == 10 &&
                tracks[3].size == 4,
            "tight grid preserves natural minima for clipping by its container");
}

/**
 * @brief Checks sequential overlapping requests without stretching AUTO.
 * @return Returns nothing; the extra space remains free without FILL.
 */
static void test_grid_overlapping_spans(void)
{
    tkui_grid_axis tracks[] = { { { TKUI_AUTO, 0, 0 }, 0, 0, 0 },
                                { { TKUI_AUTO, 0, 0 }, 0, 0, 0 } };
    tkui_grid_axis_require(tracks, 0, 2, 11, 1);
    require(tracks[0].natural == 5 && tracks[1].natural == 5, "equal span grows both AUTO tracks");
    tkui_grid_axis_require(tracks, 0, 1, 8, 1);
    require(tracks[0].natural == 8 && tracks[1].natural == 5,
            "overlapping demand preserves the other track");
    tkui_grid_axis_allocate(tracks, 2, 100, 1);
    require(tracks[0].size == 8 && tracks[1].size == 5 && tracks[1].offset == 9,
            "AUTO tracks do not consume surplus space");
}

/**
 * @brief Checks for geometry saturation and weight sums that exceed the 32-bit int range.
 * @return Returns nothing; the calculations must also be run by UBSan without overflows.
 */
static void test_extreme_dimensions(void)
{
    tkui_layout_axis_state axis;
    tkui_grid_axis tracks[4] = { 0 };
    const int expected[] = { 2, 2, 3, 2 };
    int index, offset;

    require(tkui_layout_extent_add(INT_MAX, INT_MAX) == TKUI_LAYOUT_MAX_EXTENT,
            "large geometry saturates without signed overflow");
    require(tkui_layout_extent_add(INT_MIN, INT_MIN) == 0, "negative geometry saturates at zero");
    tkui_layout_axis_reset(&axis);
    for (index = 0; index < 4; ++index)
    {
        tkui_layout_axis_add(&axis, 0, INT_MAX, 1);
        tracks[index].track.size = TKUI_FILL;
        tracks[index].track.weight = INT_MAX;
    }
    require(axis.weights > INT_MAX, "weight accumulation uses a wider integer");
    tkui_layout_axis_begin(&axis, 9, 0, 0);
    for (index = 0; index < 4; ++index)
    {
        require(tkui_layout_axis_next(&axis, 0, INT_MAX, 1, NULL) == expected[index],
                "large weights preserve proportional allocation and rounding");
    }
    tkui_grid_axis_allocate(tracks, 4, 9, 0);
    for (index = 0; index < 4; ++index)
    {
        require(tracks[index].size == expected[index], "grid shares the same safe rounding");
    }

    tkui_layout_axis_reset(&axis);
    tkui_layout_axis_add(&axis, INT_MAX, 0, 1);
    tkui_layout_axis_add(&axis, INT_MAX, 0, 1);
    require(tkui_layout_axis_extent(&axis, INT_MAX) == TKUI_LAYOUT_MAX_EXTENT,
            "large natural size and gaps saturate");
    tkui_layout_axis_begin(&axis, INT_MAX, INT_MAX, INT_MAX);
    require(tkui_layout_axis_next(&axis, INT_MAX, 0, 1, &offset) == TKUI_LAYOUT_MAX_EXTENT &&
                offset == TKUI_LAYOUT_MAX_EXTENT && axis.cursor == TKUI_LAYOUT_MAX_EXTENT,
            "cursor saturates even when size and gap are large");
    require(tkui_grid_axis_extent(NULL, 0, 0, 0, 0) == 0, "empty grid does not dereference NULL");
    require(tkui_grid_axis_extent(tracks, INT_MAX, 2, 0, 0) == 0,
            "invalid range is rejected before index overflow");
}

/**
 * @brief Runs common calculation checks without display or platform libraries.
 * @return 0 for success; 1 for violation of the geometric contract.
 */
int main(void)
{
    test_linear_mixed();
    test_linear_rounding_and_shortage();
    test_cross_axis();
    test_grid_tracks();
    test_grid_overlapping_spans();
    test_extreme_dimensions();
    return failures ? 1 : 0;
}
