/** @file tkui_scroll_motion.c @brief Independent arithmetic of smooth long scroll. */
#include "tkui_scroll_motion.h"
#include "tkui_number_model.h"
#include <limits.h>

enum
{
    TKUI_SCROLL_WEIGHT = 1000
};

/**
 * @brief Calculates full wheel steps for lists and trees without a window system.
 * @param delta Finite number of device steps; positive increases position.
 * @param remainder Mandatory closing balance in (-1,1); updated on success.
 * @param position The current position 0..maximum in rows or pixels.
 * @param maximum Non-negative upper limit of the position.
 * @param step The final non-negative size of the full step.
 * @return New position 0..maximum; false arguments preserve the balance and position.
 */
int tkui_scroll_wheel_axis(double delta, double *remainder, int position, int maximum, double step)
{
    double total, target;
    int ticks;
    if (!remainder || !tkui_core_number_finite(delta) || !tkui_core_number_finite(step) ||
        !tkui_core_number_finite(*remainder) || *remainder <= -1 || *remainder >= 1 ||
        position < 0 || maximum < position || step < 0)
    {
        return position;
    }
    if (!step || !maximum || (delta < 0 && !position) || (delta > 0 && position >= maximum))
    {
        *remainder = 0;
        return position;
    }
    total = *remainder + delta;
    total = total < -INT_MAX ? -INT_MAX : (total > INT_MAX ? INT_MAX : total);
    ticks = (int)total;
    *remainder = total - ticks;
    target = position + step * ticks;
    if (ticks && (target <= 0 || target >= maximum))
    {
        *remainder = 0;
    }
    return target <= 0 ? 0 : (target >= maximum ? maximum : (int)target);
}

/**
 * @brief Divides offset without the 64-bit x86 partitioning auxiliary function.
 * @param value Divisible in the entire int64_t range, including INT64_MIN.
 * @param divisor Positive divisor within int; zero is not allowed.
 * @return Private, rounded to zero.
 */
int64_t tkui_scroll_divide(int64_t value, int divisor)
{
    /* The module gets a signless subtraction even for INT64_MIN without a sign overflow. */
    uint64_t magnitude = value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
    uint32_t upper = (uint32_t)(magnitude >> 32);
    uint32_t lower = (uint32_t)magnitude;
    uint32_t denominator = (uint32_t)divisor;
    uint32_t remainder, quotient_upper, quotient_lower = 0;
    uint64_t quotient;
    int bit;

    if (!upper)
    {
        quotient = lower / denominator;
    }
    else
    {
        quotient_upper = upper / denominator;
        remainder = upper % denominator;
        for (bit = 31; bit >= 0; --bit)
        {
            remainder = (remainder << 1) | ((lower >> bit) & 1u);
            quotient_lower <<= 1;
            if (remainder >= denominator)
            {
                remainder -= denominator;
                quotient_lower |= 1u;
            }
        }
        quotient = ((uint64_t)quotient_upper << 32) | quotient_lower;
    }
    if (value < 0 && quotient)
    {
        return -(int64_t)(quotient - 1) - 1;
    }
    return (int64_t)quotient;
}

/**
 * @brief Calculates a smooth deceleration over integers without overflowing a long distance.
 * @param channel Borrowed channel with from/target in 0..INT64_MAX, not NULL.
 * @param now Monotonic milliseconds modulo 2^32 without full turn per transition.
 * @return The current visual position of the axis in physical pixels; target after the end of the transition.
 */
int64_t tkui_scroll_channel_sample(const tkui_scroll_channel *channel, uint32_t now)
{
    /* Signless difference preserves the time elapsed when the Windows counter overflows. */
    uint32_t elapsed = now - channel->started;
    int remaining, weight;
    if (!channel->duration || elapsed >= channel->duration)
    {
        return channel->target;
    }
    remaining = TKUI_SCROLL_WEIGHT - (int)tkui_scroll_divide((int64_t)elapsed * TKUI_SCROLL_WEIGHT,
                                                             (int)channel->duration);
    weight = TKUI_SCROLL_WEIGHT -
             remaining * remaining * remaining / (TKUI_SCROLL_WEIGHT * TKUI_SCROLL_WEIGHT);
    {
        /* Divide the distance by the whole part and the remainder, so that the multiplication does not overflow. */
        int64_t distance = channel->target - channel->from;
        int64_t quotient = tkui_scroll_divide(distance, TKUI_SCROLL_WEIGHT);
        int64_t remainder = distance - quotient * TKUI_SCROLL_WEIGHT;
        return channel->from + quotient * weight +
               tkui_scroll_divide(remainder * weight, TKUI_SCROLL_WEIGHT);
    }
}

/**
 * @brief Continues to move to a new target from the calculated current position without jumping.
 * @param channel A changeable channel with non-negative offsets, not NULL.
 * @param target New target offset 0..INT64_MAX in physical pixels.
 * @param now Monotonic milliseconds modulo 2^32 without full turn per transition.
 * @return 1, if next frames are needed, otherwise 0; does not start timers.
 */
int tkui_scroll_channel_retarget(tkui_scroll_channel *channel, int64_t target, uint32_t now)
{
    int64_t current = tkui_scroll_channel_sample(channel, now);
    if (channel->target != target)
    {
        channel->from = current;
        channel->target = target;
        channel->started = now;
        channel->duration = current == target ? 0 : TKUI_SCROLL_DURATION_MS;
    }
    if (now - channel->started >= channel->duration)
    {
        channel->from = channel->target;
        channel->duration = 0;
    }
    return channel->duration != 0;
}
