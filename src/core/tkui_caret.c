/** @file tkui_caret.c @brief Cart phase with tick pass and overflow processing. */
#include "tkui_caret.h"

/**
 * @brief Updates the phase only by the passed hours and owner policy.
 * @param clock Null/previously used record to be changed or NULL.
 * @param now Monotonic ms by module 2^32; full turn between calls is not allowed.
 * @param active Permission of focus, visibility and accessibility from the owner.
 * @param interval ms of each phase; 0 disables flashing.
 * @param restart Request new visible phase after insertion/movement of the cart.
 * @param delay Mandatory exit until next shift, 0 if no timer.
 * @return Visibility 0/1, no memory allocations and no user processors.
 */
int tkui_caret_sample(tkui_caret_clock *clock,
                      uint32_t now,
                      int active,
                      uint32_t interval,
                      int restart,
                      uint32_t *delay)
{
    uint32_t elapsed, phases, remainder;
    if (delay)
    {
        *delay = 0;
    }
    if (!clock || !delay)
    {
        return 0;
    }
    if (!active)
    {
        tkui_caret_clock empty = { 0 };
        *clock = empty;
        return 0;
    }
    if (!clock->active || restart || clock->interval != interval)
    {
        clock->started = now;
        clock->visible = 1;
    }
    clock->active = 1;
    clock->interval = interval;
    if (!interval)
    {
        clock->visible = 1;
        return 1;
    }
    /* Signless difference preserves the interval over one counter overflow. */
    elapsed = now - clock->started;
    phases = elapsed / interval;
    remainder = elapsed % interval;
    if (phases & 1)
    {
        clock->visible = !clock->visible;
    }
    clock->started = now - remainder;
    *delay = interval - remainder;
    return clock->visible;
}
