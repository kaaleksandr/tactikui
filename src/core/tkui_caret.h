/** @file tkui_caret.h @brief Deterministic cart without platform clocks and timers. */
#ifndef TACTIK_CORE_TKUI_CARET_H
#define TACTIK_CORE_TKUI_CARET_H
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Zero initialization is required; the entire record belongs to the UI thread. */
typedef struct tkui_caret_clock
{
    uint32_t started, interval;
    int active, visible;
} tkui_caret_clock;

/**
 * @brief Calculates the phase and time of the next change without creating a system timer.
 * @param clock The variable clock is either NULL; a null entry means an inactive cart.
 * @param now Monotonic milliseconds modulo 2^32; between calls of less than a full turn.
 * @param active A non-zero value allows the cart; otherwise the clock is completely reset.
 * @param interval The duration of each phase in ms; 0 gives a constant carriage without a timer.
 * @param restart A non-zero value starts a new visible phase, e.g. after input.
 * @param delay Required output: ms before phase change, 0 means no timer.
 * @return 0/1 visibility; if NULL clock/delay returns 0 and sets the available delay to zero.
 * @note Changing the interval starts the visible phase. Missed tics do not shift the rhythm.
 */
int tkui_caret_sample(tkui_caret_clock *clock,
                      uint32_t now,
                      int active,
                      uint32_t interval,
                      int restart,
                      uint32_t *delay);
#ifdef __cplusplus
}
#endif
#endif
