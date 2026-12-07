/** @file tkui_gif_clock.h @brief Delays and transitions of ready-made GIF frames without clock and SDK timers. */
#ifndef TACTIK_CORE_TKUI_GIF_CLOCK_H
#define TACTIK_CORE_TKUI_GIF_CLOCK_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Converts the logical balance to a waiting with rounding up.
 * @param units Rest of the source GIF in hundreds of milliseconds; the entire uint32_t range.
 * @param speed_percent Speed 1..10000%; 100 corresponds to the reference duration.
 * @return Milliseconds of waiting; 0 for zero balance or incorrect speed.
 * @note The minimum SDK timer period does not apply here; the backend keeps its limit.
 */
uint32_t tkui_core_gif_delay(uint32_t units, int speed_percent);

/**
 * @brief Subtracts the physical time elapsed at the current speed, maintaining the accuracy of the balance.
 * @param state Changeable borrowed record with speed 1..10000%; NULL is rejected. Frame model
 * is not required, remaining_delay_ms is recalculated from remaining_delay_units.
 * @param elapsed_ms The milliseconds passed, already calculated by the backend; the whole uint32_t.
 * @return 1 for success, including exhaustion of balance; 0 without change for incorrect entry.
 */
int tkui_core_gif_consume(tkui_gif_state *state, uint32_t elapsed_ms);

/**
 * @brief Sets the full logic delay of the current finished frame.
 * @param state A modifiable borrowed record with non-empty data/frames and a valid frame_index.
 * Rate 1..10000%, frame delay 0..UINT32_MAX/100ms; NULL is rejected.
 * @return 1 on success; 0 no change on incorrect parameters or delay overflow.
 * @note Pixels are not read; the function does not change ownership of the model or frames.
 */
int tkui_core_gif_reset_delay(tkui_gif_state *state);

/**
 * @brief Switches one ready frame or finishes the last final show.
 * @param state A modified borrowed record with data/frames, count>=2 and allowed frame_index;
 * rate 1..10000%. The next frame must have a delay of 0..UINT32_MAX/100ms. NULL is rejected.
 * Caller checks play/visibility and current wait timeout.
 * @return 1 for transition with full delay, 0 for completion with last frame retained,
 * -1 no change if incorrect entry. The final counter is filled with the number of impressions.
 * @note Infinite plays do not increase completed_plays. Callback, clock, and allocation are not available.
 */
int tkui_core_gif_advance(tkui_gif_state *state);

#ifdef __cplusplus
}
#endif
#endif
