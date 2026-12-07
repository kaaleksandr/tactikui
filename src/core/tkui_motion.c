/**
 * @file tkui_motion.c
 * @brief General integer interpolation of short state transitions.
 */
#include "tkui_motion.h"

/**
 * @brief Calculates the state percentage with delay without reading the clock and changing the channel.
 * @param channel A required borrowed channel with from/target from 0 to 255.
 * @param now Monotonic milliseconds modulo 2^32, not further than the full period from started.
 * @return A percentage from 0 to 255; a ready channel returns target immediately.
 */
int tkui_motion_sample(const tkui_motion_channel *channel, uint32_t now)
{
    /* Signless difference preserves the interval at one passage through the counter zero. */
    uint32_t elapsed = now - channel->started;
    int remaining, weight;

    if (!channel->duration || elapsed >= channel->duration)
    {
        return channel->target;
    }

    /* The extension retains the previous rounding and does not overflow for long intervals. */
    remaining = 255 - (int)((uint64_t)elapsed * 255 / channel->duration);
    weight = 255 - remaining * remaining * remaining / (255 * 255);
    return channel->from + (channel->target - channel->from) * weight / 255;
}

/**
 * @brief Redirects the transition from the shown portion, maintaining continuity when turning.
 * @param channel Mandatory variable channel with shares 0..255; ownership is not transferred.
 * @param target Target percentage from 0 to 255.
 * @param duration The duration of the new target in ms; zero finishes the new target immediately.
 * @param now Monotonic milliseconds modulo 2^32, not further than the full period from started.
 * @return 1 for unfinished transition, otherwise 0; previous target does not restart the countdown.
 */
int tkui_motion_retarget(tkui_motion_channel *channel, int target, uint32_t duration, uint32_t now)
{
    int current = tkui_motion_sample(channel, now);

    if (channel->target != target)
    {
        /* When turning start with the shown proportion, so that the color does not jump. */
        channel->from = current;
        channel->target = target;
        channel->started = now;
        channel->duration = current == target ? 0 : duration;
    }
    if (now - channel->started >= channel->duration)
    {
        channel->from = channel->target;
        channel->duration = 0;
    }
    return channel->duration != 0;
}
