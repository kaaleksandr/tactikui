/** @file tkui_gif_clock.c @brief Clean calculations of time and repetitions GifAnimation. */
#include "tkui_gif_clock.h"
#include <tactik/core/tkui_image_decode.h>

/**
 * @brief Rounds the physical wait up without losing the hundredths of the reference millisecond.
 * @param units Logical remainder in hundreds of milliseconds; the whole uint32_t.
 * @param speed_percent Speed 1..10000%; other values are ignored.
 * @return Milliseconds or 0 for zero balance/incorrect speed; memory is not changed.
 */
uint32_t tkui_core_gif_delay(uint32_t units, int speed_percent)
{
    uint32_t speed;
    if (speed_percent < 1 || speed_percent > 10000)
    {
        return 0;
    }
    speed = (uint32_t)speed_percent;
    /* Division by remainder does not overflow uint32_t even with units=UINT32_MAX. */
    return units / speed + (units % speed != 0);
}

/**
 * @brief Preserves an accurate non-negative balance after physical waiting.
 * @param state Borrowing variable record or NULL; rate 1..10000%.
 * @param elapsed_ms Physical time in ms, entire uint32_t range.
 * @return 1 for success; 0 for incorrect entry; frame model not needed.
 */
int tkui_core_gif_consume(tkui_gif_state *state, uint32_t elapsed_ms)
{
    uint64_t consumed;
    if (!state || state->speed_percent < 1 || state->speed_percent > 10000)
    {
        return 0;
    }
    consumed = (uint64_t)elapsed_ms * (unsigned)state->speed_percent;
    state->remaining_delay_units = consumed >= state->remaining_delay_units
                                       ? 0
                                       : state->remaining_delay_units - (uint32_t)consumed;
    state->remaining_delay_ms =
        tkui_core_gif_delay(state->remaining_delay_units, state->speed_percent);
    return 1;
}

/**
 * @brief Returns the full delay of the current frame without reading its pixels.
 * @param state Borrowed modifiable record with data/frames and a valid index or NULL.
 * @return 1 for success; 0 no change for incorrect speed/index/overflow.
 */
int tkui_core_gif_reset_delay(tkui_gif_state *state)
{
    uint32_t delay;
    if (!state || !state->data || !state->data->frames || !state->data->count ||
        state->frame_index >= state->data->count || state->speed_percent < 1 ||
        state->speed_percent > 10000)
    {
        return 0;
    }
    delay = state->data->frames[state->frame_index].delay;
    if (delay > UINT32_MAX / 100)
    {
        return 0;
    }
    state->remaining_delay_units = delay * 100;
    state->remaining_delay_ms =
        tkui_core_gif_delay(state->remaining_delay_units, state->speed_percent);
    return 1;
}

/**
 * @brief Advances one frame, retaining the last one when the final number of displays is complete.
 * @param state A borrowed variable record with two or more ready frames or NULL.
 * @return 1 on transition, 0 on completion, -1 no change on incorrect arguments.
 */
int tkui_core_gif_advance(tkui_gif_state *state)
{
    tkui_gif_state next;
    if (!state || !state->data || !state->data->frames || state->data->count < 2 ||
        state->frame_index >= state->data->count || state->speed_percent < 1 ||
        state->speed_percent > 10000)
    {
        return -1;
    }
    next = *state;
    if (next.frame_index == next.data->count - 1)
    {
        if (next.data->total_plays)
        {
            /* Checking up to ++, so even UINT_MAX displays do not override the counter. */
            if (next.completed_plays >= next.data->total_plays - 1)
            {
                next.completed_plays = next.data->total_plays;
                next.requested_playback_state = TKUI_ANIMATION_STOPPED;
                next.playback_finished = 1;
                *state = next;
                return 0;
            }
            ++next.completed_plays;
        }
        next.frame_index = 0;
    }
    else
    {
        ++next.frame_index;
    }
    if (!tkui_core_gif_reset_delay(&next))
    {
        return -1;
    }
    *state = next;
    return 1;
}
