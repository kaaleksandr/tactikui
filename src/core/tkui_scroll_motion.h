/** @file tkui_scroll_motion.h @brief Smooth scrolling without clock, timers and window system. */
#ifndef TACTIK_TKUI_SCROLL_MOTION_H
#define TACTIK_TKUI_SCROLL_MOTION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The duration of the scroll transition in milliseconds; the logical target changes immediately. */
enum
{
    TKUI_SCROLL_DURATION_MS = 180
};

/**
 * @brief The offsets of the drawing are one axis; from/target are in 0..INT64_MAX.
 * @note duration is 0..INT32_MAX; zero means ready target. Time is monotonous by module 2^32
 * ms; between started and used now should not pass a full turn of the counter.
 */
typedef struct tkui_scroll_channel
{
    int64_t from, target;
    uint32_t started, duration;
} tkui_scroll_channel;

/**
 * @brief Divides a long offset without the platform-specific 64-bit x86 partition wizard.
 * @param value Divisible in the entire int64_t range, including INT64_MIN.
 * @param divisor Positive divisor 1..INT32_MAX; zero is not allowed.
 * @return Private, rounded to zero; memory does not allocate.
 */
int64_t tkui_scroll_divide(int64_t value, int divisor);

/**
 * @brief Reads the current position with cubic delay without changing the channel.
 * @param channel Borrowed channel with from/target in 0..INT64_MAX, not NULL.
 * @param now Monotonic milliseconds modulo 2^32 without full turn per transition.
 * @return Position between from and target; after completion or when duration == 0, target.
 */
int64_t tkui_scroll_channel_sample(const tkui_scroll_channel *channel, uint32_t now);

/**
 * @brief Continues to move to a new target from the current position without jumping.
 * @param channel A changeable channel with non-negative offsets, not NULL.
 * @param target New target 0..INT64_MAX in physical pixels.
 * @param now Monotonic milliseconds modulo 2^32 without full turn per transition.
 * @return 1, if next frames are needed, otherwise 0; does not start timers.
 * @note The previous target does not restart the transition. The animation ban is applied by
 * the adapter, setting from == target and duration == 0 until the next read.
 */
int tkui_scroll_channel_retarget(tkui_scroll_channel *channel, int64_t target, uint32_t now);

/**
 * @brief Apply full wheel steps with fractional balance and saturation of position.
 * @param delta A finite number of steps; a positive value increases the position.
 * @param remainder Mandatory closing balance in (-1,1), updated on success.
 * @param position The current position 0..maximum in rows or pixels.
 * @param maximum Non-negative upper limit of the position.
 * @param step The final non-negative size of the full step in position units.
 * @return Position 0..maximum; at the edge the remainder is dropped. Invalid arguments save the
 * remainder and return position; no allocations and platform calls.
 */
int tkui_scroll_wheel_axis(double delta, double *remainder, int position, int maximum, double step);

#ifdef __cplusplus
}
#endif
#endif
