/**
 * @file tkui_motion.h
 * @brief Determined channels of smooth transitions without clocks, timers and window system.
 */
#ifndef TACTIK_TKUI_MOTION_H
#define TACTIK_TKUI_MOTION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Total visual transition times in milliseconds; input takes effect immediately. */
enum
{
    TKUI_HOVER_DURATION_MS = 120,
    TKUI_PRESS_DURATION_MS = 85,
    TKUI_TOGGLE_DURATION_MS = 180
};

/**
 * @brief Transition between state fractions with monotonous time by modulo 2^32 ms.
 * @note from/target are within the range of 0..255. Zero duration means a ready target; the
 * interval between started and the used now must be less than the full period of the counter.
 */
typedef struct tkui_motion_channel
{
    int from, target;
    uint32_t started, duration;
} tkui_motion_channel;

/**
 * @brief Calculates an integer transition with a cubic delay without changing the channel.
 * @param channel A required borrowed channel with from/target from 0 to 255.
 * @param now Monotonic milliseconds by module 2^32; clock transmitted by the platform adapter.
 * @return The current share from 0 to 255; if duration == 0 or after end returns target.
 */
int tkui_motion_sample(const tkui_motion_channel *channel, uint32_t now);

/**
 * @brief Changes the target from the current portion or marks the completion of an existing transition.
 * @param channel Mandatory variable channel with shares 0..255; ownership is not transferred.
 * @param target New state percentage from 0 to 255.
 * @param duration The duration of the new transition in ms; 0 gives an immediate result.
 * @param now Monotonic milliseconds modulo 2^32; interval does not include full turn.
 * @return 1, if you need the next frames, otherwise 0; the function itself does not start the timer.
 * @note With the old target the transition is not restarted and the new duration is not applied.
 */
int tkui_motion_retarget(tkui_motion_channel *channel, int target, uint32_t duration, uint32_t now);

#ifdef __cplusplus
}
#endif
#endif
