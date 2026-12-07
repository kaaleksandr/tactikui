/**
 * @file tkui_layout.c
 * @brief General arithmetic of linear placement and grid without Win32, SDL and allocations.
 */
#include "tkui_layout.h"
#include "tkui_limits.h"
#include <string.h>

/**
 * @brief Checks the common public layout constraints for all backends.
 * @param layout Borrowing rules in DIP or NULL.
 * @return 1 if fields are allowed, otherwise 0; does not allocate memory and saves the input.
 */
int tkui_layout_valid(const tkui_layout *layout)
{
    return layout && layout->width >= TKUI_FILL && layout->height >= TKUI_FILL &&
           layout->width <= TKUI_MAX_DIMENSION_DIP && layout->height <= TKUI_MAX_DIMENSION_DIP &&
           layout->min_width >= 0 && layout->min_width <= TKUI_MAX_DIMENSION_DIP &&
           layout->min_height >= 0 && layout->min_height <= TKUI_MAX_DIMENSION_DIP &&
           layout->grow >= 0 && layout->grow <= TKUI_MAX_GROW_WEIGHT && layout->padding >= 0 &&
           layout->padding <= TKUI_MAX_LAYOUT_PADDING_DIP && layout->gap >= 0 &&
           layout->gap <= TKUI_MAX_LAYOUT_GAP_DIP;
}

/**
 * @brief Normalizes one dimension for protected geometry calculations.
 * @param extent Size in pixels, any int is allowed.
 * @return The size of the layout is set to 0 to TKUI_LAYOUT_MAX_EXTENT.
 */
static int layout_extent(int extent)
{
    return extent < 0 ? 0 : (extent > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : extent);
}

/**
 * @brief Adds a non-negative counter with saturation to the int64_t limit.
 * @param first Non-negative counter.
 * @param second Non-negative added value.
 * @return Sum or INT64_MAX when exceeding the range.
 */
static int64_t layout_count_add(int64_t first, int64_t second)
{
    return second > INT64_MAX - first ? INT64_MAX : first + second;
}

/**
 * @brief Divides the balance between the positive weights with the half rounded up.
 * @param remaining Remaining size from 0 to TKUI_LAYOUT_MAX_EXTENT.
 * @param weight The weight of the next element, non-negative.
 * @param weights The sum of the weights not yet allocated is non-negative.
 * @return A percentage from 0 to remaining; a zero weight or sum returns 0.
 */
static int layout_share(int remaining, int weight, int64_t weights)
{
    int64_t product;
    if (remaining <= 0 || weight <= 0 || weights <= 0)
    {
        return 0;
    }
    if ((int64_t)weight >= weights)
    {
        return remaining;
    }
    /* The work is limited to INT_MAX/4*INT_MAX; adding weights/2 is safe. */
    product = (int64_t)remaining * weight;
    return (int)((product + weights / 2) / weights);
}

/**
 * @brief Stacks dimensions with saturation, preventing geometry overflow.
 * @param first The first size in pixels.
 * @param second The second size in pixels.
 * @return A value from 0 to TKUI_LAYOUT_MAX_EXTENT.
 */
int tkui_layout_extent_add(int first, int second)
{
    int64_t sum = (int64_t)first + second;
    return sum > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : (sum < 0 ? 0 : (int)sum);
}

/**
 * @brief Selects the total weight of FILL/grow, excluding elements with custom size.
 * @param grow Non-negative apparent weight; negative value is considered zero.
 * @param specification Fixed size, TKUI_AUTO or TKUI_FILL.
 * @param intrinsic A non-zero value prohibits stretching.
 * @return Weight grow, one for FILL or zero.
 */
int tkui_layout_item_weight(int grow, int specification, int intrinsic)
{
    if (intrinsic)
    {
        return 0;
    }
    return grow > 0 ? grow : (specification == TKUI_FILL ? 1 : 0);
}

/**
 * @brief Calculates the size along the transverse axis with the previous AUTO/FILL semantics.
 * @param specification Fixed size in pixels, TKUI_AUTO or TKUI_FILL.
 * @param natural The natural size in pixels, not negative.
 * @param minimum Minimum size in pixels, non-negative.
 * @param available Available internal size in pixels, non-negative.
 * @param intrinsic A non-zero value is chosen by natural.
 * @return Minimum size limited by the safe range of geometry.
 */
int tkui_layout_cross_size(
    int specification, int natural, int minimum, int available, int intrinsic)
{
    int size = intrinsic ? natural : (specification >= 0 ? specification : available);
    return layout_extent(size > minimum ? size : minimum);
}

/**
 * @brief Starts independent accumulation of dimensions and weights.
 * @param state A mandatory modifiable state of the current pass.
 * @return Returns nothing; fields are reset.
 */
void tkui_layout_axis_reset(tkui_layout_axis_state *state)
{
    memset(state, 0, sizeof(*state));
}

/**
 * @brief Counts one child in the first pass of the linear container.
 * @param state State before begin; not NULL.
 * @param natural Measured size in pixels with minimum already taken into account.
 * @param weight Non-negative weight; negative is considered zero.
 * @param visible A non-zero value includes the child in size and spaces.
 * @return Does not return anything; a hidden child does not change state.
 */
void tkui_layout_axis_add(tkui_layout_axis_state *state, int natural, int weight, int visible)
{
    if (!visible)
    {
        return;
    }
    state->natural = tkui_layout_extent_add(state->natural, layout_extent(natural));
    state->weights = layout_count_add(state->weights, weight > 0 ? weight : 0);
    state->count = layout_count_add(state->count, 1);
}

/**
 * @brief Compounds natural sizes and only the inner spaces of visible children.
 * @param state Full accumulated state; not NULL.
 * @param gap Space in pixels; negative is considered zero.
 * @return Total size with saturation up to TKUI_LAYOUT_MAX_EXTENT.
 */
int tkui_layout_axis_extent(const tkui_layout_axis_state *state, int gap)
{
    int occupied = state->natural;
    gap = layout_extent(gap);
    if (state->count > 1 && gap)
    {
        int64_t gaps = state->count - 1;
        int gap_extent =
            gaps > TKUI_LAYOUT_MAX_EXTENT / gap ? TKUI_LAYOUT_MAX_EXTENT : (int)gaps * gap;
        occupied = tkui_layout_extent_add(occupied, gap_extent);
    }
    return occupied;
}

/**
 * @brief Calculates the free space and the starting coordinate without losing rounding pixels.
 * @param state Full accumulated state; not NULL.
 * @param available The available size in pixels; negative values are considered zero.
 * @param gap The space in pixels; negative values are considered zero.
 * @param origin The initial coordinate in pixels, including negative scroll.
 * @return Returns nothing; the tight container gets a zero balance.
 */
void tkui_layout_axis_begin(tkui_layout_axis_state *state, int available, int gap, int origin)
{
    int occupied = tkui_layout_axis_extent(state, gap);
    state->gap = layout_extent(gap);
    available = layout_extent(available);
    state->remaining = available > occupied ? available - occupied : 0;
    state->remaining_weights = state->weights;
    state->cursor = origin < -TKUI_LAYOUT_MAX_EXTENT
                        ? -TKUI_LAYOUT_MAX_EXTENT
                        : (origin > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : origin);
}

/**
 * @brief Returns the size and coordinate of the next child without referring to its platform.
 * @param state The state of the second pass after begin; not NULL.
 * @param natural The same natural size with the minimum that was passed to add.
 * @param weight The same non-negative weight as passed to add.
 * @param visible The same visibility value as passed to add.
 * @param offset Optional receiver of the current coordinate in pixels.
 * @return The size of the child; hidden gets 0 and does not occupy space.
 */
int tkui_layout_axis_next(
    tkui_layout_axis_state *state, int natural, int weight, int visible, int *offset)
{
    int size, extra;
    int64_t cursor;
    if (offset)
    {
        *offset = state->cursor;
    }
    if (!visible)
    {
        return 0;
    }
    extra = layout_share(state->remaining, weight, state->remaining_weights);
    size = tkui_layout_extent_add(layout_extent(natural), extra);
    state->remaining -= extra;
    if (weight > 0)
    {
        state->remaining_weights =
            state->remaining_weights > weight ? state->remaining_weights - weight : 0;
    }
    cursor = (int64_t)state->cursor + size + state->gap;
    state->cursor = cursor > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : (int)cursor;
    return size;
}

/**
 * @brief Checks the shape of the plot before calculating start + count.
 * @param axis The address of the array; NULL is allowed if count is zero.
 * @param start Non-negative start of the plot.
 * @param count A non-negative length of a section in the available array.
 * @return 1 for the valid form of arguments; the actual memory size is specified by the calling code.
 */
static int grid_range_valid(const tkui_grid_axis *axis, int start, int count)
{
    return start >= 0 && count >= 0 && start <= INT_MAX - count && (!count || axis);
}

/**
 * @brief Selects the track weight for the merged cell request.
 * @param axis Borrowed path; not NULL.
 * @return 0 for fixed size, FILL weight or 1 for AUTO and FILL without weight.
 */
static int grid_axis_weight(const tkui_grid_axis *axis)
{
    if (axis->track.size >= 0)
    {
        return 0;
    }
    return axis->track.size == TKUI_FILL && axis->track.weight > 0 ? axis->track.weight : 1;
}

/**
 * @brief Returns the size of the grid area with spacing and saturation.
 * @param axis Borrowed track array; not NULL if count is greater than zero.
 * @param start Index of the first track from zero.
 * @param count The number of accessible paths of the site, non-negative.
 * @param gap A non-negative space in pixels.
 * @param allocated A non-zero value chooses size instead of natural.
 * @return Size in pixels; 0 for empty area or invalid arguments.
 */
int tkui_grid_axis_extent(const tkui_grid_axis *axis, int start, int count, int gap, int allocated)
{
    int index, extent = 0;
    if (!grid_range_valid(axis, start, count) || gap < 0)
    {
        return 0;
    }
    for (index = start; index < start + count; ++index)
    {
        if (index != start)
        {
            extent = tkui_layout_extent_add(extent, gap);
        }
        extent = tkui_layout_extent_add(extent, allocated ? axis[index].size : axis[index].natural);
    }
    return extent;
}

/**
 * @brief Divides the natural size gap between the AUTO/FILL tracks.
 * @param axis A changeable array of tracks; not NULL if count is greater than zero.
 * @param start Index of the first available track from zero.
 * @param count The number of available paths of the site, non-negative.
 * @param demand The required child size in pixels, non-negative.
 * @param gap Space in pixels, non-negative.
 * @return Returns nothing; fixed paths and invalid arguments are not changed.
 */
void tkui_grid_axis_require(tkui_grid_axis *axis, int start, int count, int demand, int gap)
{
    int index, extent, remaining;
    int64_t weights = 0;
    if (!grid_range_valid(axis, start, count) || demand < 0 || gap < 0)
    {
        return;
    }
    extent = tkui_grid_axis_extent(axis, start, count, gap, 0);
    demand = layout_extent(demand);
    remaining = demand > extent ? demand - extent : 0;
    for (index = start; index < start + count; ++index)
    {
        weights = layout_count_add(weights, grid_axis_weight(axis + index));
    }
    for (index = start; index < start + count && weights > 0; ++index)
    {
        int weight = grid_axis_weight(axis + index);
        if (weight)
        {
            int extra = layout_share(remaining, weight, weights);
            axis[index].natural = tkui_layout_extent_add(axis[index].natural, extra);
            remaining -= extra;
            weights -= weight;
        }
    }
}

/**
 * @brief Allocates the remaining grid space only between FILL tracks.
 * @param axis A changeable array of tracks; not NULL if count is greater than zero.
 * @param count The number of available tracks, non-negative.
 * @param available The size of the inner area in pixels, non-negative.
 * @param gap Space in pixels, non-negative.
 * @return Returns nothing; sets size/offset, keeps natural if space is short.
 */
void tkui_grid_axis_allocate(tkui_grid_axis *axis, int count, int available, int gap)
{
    tkui_layout_axis_state state;
    int index;
    if (!grid_range_valid(axis, 0, count) || available < 0 || gap < 0)
    {
        return;
    }
    tkui_layout_axis_reset(&state);
    for (index = 0; index < count; ++index)
    {
        int weight = axis[index].track.size == TKUI_FILL ? grid_axis_weight(axis + index) : 0;
        tkui_layout_axis_add(&state, axis[index].natural, weight, 1);
    }
    tkui_layout_axis_begin(&state, available, gap, 0);
    for (index = 0; index < count; ++index)
    {
        int weight = axis[index].track.size == TKUI_FILL ? grid_axis_weight(axis + index) : 0;
        axis[index].size =
            tkui_layout_axis_next(&state, axis[index].natural, weight, 1, &axis[index].offset);
    }
}

/**
 * @brief Determines whether a natural measurement of the grid section is required.
 * @param axis Borrowed track array; not NULL if count is greater than zero.
 * @param start Index of the first available track from zero.
 * @param count The number of available paths of the site, non-negative.
 * @return 1 for AUTO; 0 for other tracks, empty sections or invalid arguments.
 */
int tkui_grid_axis_has_auto(const tkui_grid_axis *axis, int start, int count)
{
    int index;
    if (!grid_range_valid(axis, start, count))
    {
        return 0;
    }
    for (index = start; index < start + count; ++index)
    {
        if (axis[index].track.size == TKUI_AUTO)
        {
            return 1;
        }
    }
    return 0;
}
