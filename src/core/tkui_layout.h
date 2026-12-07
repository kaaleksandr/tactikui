/**
 * @file tkui_layout.h
 * @brief Window system-independent calculations of linear layout and grid paths.
 * @note All dimensions are already translated into physical pixels. Text measurement, DPI and
 * geometry application belong to the adapter; the functions of this module do not allocate
 * memory or callbacks.
 */
#ifndef TACTIK_CORE_LAYOUT_H
#define TACTIK_CORE_LAYOUT_H

#include "tactik/tui.h"
#include <limits.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Range reserve for padding, coordinates and sizes of nested containers. */
enum
{
    TKUI_LAYOUT_MAX_EXTENT = INT_MAX / 4
};

/** @brief Grid path: the public description in DIP and the results of the current pass in pixels. */
typedef struct tkui_grid_axis
{
    tkui_grid_track track;
    int natural, size, offset;
} tkui_grid_axis;

/**
 * @brief A two-pass distribution of a single row or column axis without a time-based child array.
 * @note After reset add, begin and next are called for all children in the same order and with
 * the same arguments. Hidden children do not occupy space and size. The state belongs to one
 * pass.
 */
typedef struct tkui_layout_axis_state
{
    int natural, remaining, cursor, gap;
    int64_t count, weights, remaining_weights;
} tkui_layout_axis_state;

/**
 * @brief Checks the public rules for placement in the DIP without a window system.
 * @param layout Borrowing rules are either NULL; fields are not changed.
 * @return 1 for allowed sizes/AUTO/FILL, minimums, grow, padding and gap, otherwise 0.
 */
int tkui_layout_valid(const tkui_layout *layout);

/**
 * @brief Stacks dimensions with saturation, preventing geometry overflow.
 * @param first The first size in pixels.
 * @param second The second size in pixels.
 * @return A value from 0 to TKUI_LAYOUT_MAX_EXTENT.
 */
int tkui_layout_extent_add(int first, int second);

/**
 * @brief Selects the stretch weight by the common grow/FILL semantics and intrinsic size.
 * @param grow Non-negative apparent weight; 0 leaves the solution for specification.
 * @param specification A fixed size, TKUI_AUTO or TKUI_FILL; units are not important.
 * @param intrinsic A non-zero value prohibits stretching, for example for AUTO_SIZE images.
 * @return Non-negative weight; explicit grow has priority over FILL when intrinsic is zero.
 */
int tkui_layout_item_weight(int grow, int specification, int intrinsic);

/**
 * @brief Calculates the size of the child along the transverse axis of the linear container.
 * @param specification Fixed size in pixels, TKUI_AUTO or TKUI_FILL.
 * @param natural Measured natural size in pixels, non-negative.
 * @param minimum The apparent minimum in pixels, not negative.
 * @param available The size of the inner area in pixels, non-negative.
 * @param intrinsic A non-zero value selects natural regardless of specification.
 * @return Size with minimum and saturation; AUTO and FILL are available.
 */
int tkui_layout_cross_size(
    int specification, int natural, int minimum, int available, int intrinsic);

/**
 * @brief Clears the build for the new axis.
 * @param state A mandatory modifiable state that belongs to the calling code.
 * @return Returns nothing; all fields are set to null.
 */
void tkui_layout_axis_reset(tkui_layout_axis_state *state);

/**
 * @brief Takes into account the measured height and weight of one child in the first pass.
 * @param state State after reset and before begin; not NULL.
 * @param natural The measured size in pixels, already including the minimum size.
 * @param weight Non-negative stretch weight from tkui_layout_item_weight.
 * @param visible Zero excludes the child from the size, intervals, and weight sum.
 * @return Returns nothing; counters and sums are protected from overflow.
 */
void tkui_layout_axis_add(tkui_layout_axis_state *state, int natural, int weight, int visible);

/**
 * @brief Returns the natural size of the accumulated axis with spaces.
 * @param state Full accumulated balance; not NULL, borrowed unchanged.
 * @param gap Space in pixels; negative is considered zero.
 * @return Size from 0 to TKUI_LAYOUT_MAX_EXTENT; empty container returns 0.
 */
int tkui_layout_axis_extent(const tkui_layout_axis_state *state, int gap);

/**
 * @brief Completes the accumulation and prepares for the sequential size output.
 * @param state The state with the full set add; not NULL.
 * @param available The available internal size in pixels; negative is considered zero.
 * @param gap The space between visible children in pixels; negative is considered zero.
 * @param origin The initial coordinate in pixels; may be negative when scrolling.
 * @return Nothing returns; with a tight container, the natural dimensions are not compressed.
 */
void tkui_layout_axis_begin(tkui_layout_axis_state *state, int available, int gap, int origin);

/**
 * @brief Returns the size of the next child and moves the second pass coordinate.
 * @param state State after begin; not NULL.
 * @param natural The same measured size that was passed to add for this child.
 * @param weight The same non-negative weight that was passed to add.
 * @param visible Same value of visibility; the hidden child does not move the coordinate.
 * @param offset Optional output coordinate in pixels; does not transfer ownership.
 * @return Selected size; 0 for hidden child. The last stretch gets the remainder.
 */
int tkui_layout_axis_next(
    tkui_layout_axis_state *state, int natural, int weight, int visible, int *offset);

/**
 * @brief Calculates the size of the tracks area together with the inner spaces.
 * @param axis Borrowed track array; not NULL if count is greater than zero.
 * @param start Index of the first track from zero.
 * @param count The number of paths in the accessible part of the array, not negative.
 * @param gap Space in pixels, non-negative.
 * @param allocated A non-zero value selects the selected dimensions, otherwise natural.
 * @return Size in pixels with saturation; 0 for empty area or invalid arguments.
 */
int tkui_grid_axis_extent(const tkui_grid_axis *axis, int start, int count, int gap, int allocated);

/**
 * @brief Distributes the requirements of the merged cell among the flexible paths.
 * @param axis A changeable array of tracks; not NULL if count is greater than zero.
 * @param start Index of the first track from zero.
 * @param count The number of paths in the accessible part of the array, not negative.
 * @param demand The required natural child size in pixels, non-negative.
 * @param gap Space in pixels, non-negative.
 * @return Returns nothing; fixed paths are preserved, invalid arguments are omitted.
 */
void tkui_grid_axis_require(tkui_grid_axis *axis, int start, int count, int demand, int gap);

/**
 * @brief Allocates the remaining space to FILL tracks without compressing the natural size.
 * @param axis A changeable array of tracks; not NULL if count is greater than zero.
 * @param count The number of available tracks, non-negative.
 * @param available The available size of the inner area in pixels, non-negative.
 * @param gap Space in pixels, non-negative.
 * @return Returns nothing; writes the dimensions and offsets, invalid arguments are omitted.
 */
void tkui_grid_axis_allocate(tkui_grid_axis *axis, int count, int available, int gap);

/**
 * @brief Determines whether a natural measurement of the AUTO section contents is required.
 * @param axis Borrowed track array; not NULL if count is greater than zero.
 * @param start Index of the first track from zero.
 * @param count The number of paths in the accessible part of the array, not negative.
 * @return 1 if AUTO is present, otherwise 0; false arguments return 0.
 */
int tkui_grid_axis_has_auto(const tkui_grid_axis *axis, int start, int count);

#ifdef __cplusplus
}
#endif
#endif
