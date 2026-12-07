/** @file test_caret_core.c @brief Time limits, tick pass and carriage stop. */
#include <tactik/core/tkui_caret.h>
/* The checks remain active in the Release build. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stddef.h>

/**
 * @brief Checks the observed phase and the absence of redundant timers without actual waiting.
 * @return 0 on success; invariant violation stops the test via assert.
 */
int main(void)
{
    tkui_caret_clock clock = { 0 };
    uint32_t delay = 99;
    assert(!tkui_caret_sample(NULL, 0, 1, 500, 0, &delay) && !delay);
    assert(!tkui_caret_sample(&clock, 0, 1, 500, 0, NULL));
    assert(tkui_caret_sample(&clock, 100, 1, 500, 0, &delay) && delay == 500);
    assert(tkui_caret_sample(&clock, 599, 1, 500, 0, &delay) && delay == 1);
    assert(!tkui_caret_sample(&clock, 600, 1, 500, 0, &delay) && delay == 500);
    assert(!tkui_caret_sample(&clock, 1099, 1, 500, 0, &delay) && delay == 1);
    assert(tkui_caret_sample(&clock, 1100, 1, 500, 0, &delay) && delay == 500);
    /* Five missed half-periods change the phase but do not shift the boundary. */
    assert(!tkui_caret_sample(&clock, 3699, 1, 500, 0, &delay) && delay == 401);
    assert(tkui_caret_sample(&clock, 3700, 1, 500, 1, &delay) && delay == 500);
    assert(tkui_caret_sample(&clock, 3701, 1, 300, 0, &delay) && delay == 300);
    assert(!tkui_caret_sample(&clock, 4001, 1, 300, 0, &delay));
    assert(tkui_caret_sample(&clock, 4002, 1, 0, 0, &delay) && !delay);
    assert(tkui_caret_sample(&clock, UINT32_MAX, 1, 0, 0, &delay) && !delay);
    assert(!tkui_caret_sample(&clock, 0, 0, 500, 0, &delay) && !delay && !clock.active);
    assert(tkui_caret_sample(&clock, UINT32_MAX - 99, 1, 500, 0, &delay));
    assert(tkui_caret_sample(&clock, 399, 1, 500, 0, &delay) && delay == 1);
    assert(!tkui_caret_sample(&clock, 400, 1, 500, 0, &delay) && delay == 500);
    assert(!tkui_caret_sample(&clock, 401, 0, 500, 0, &delay) && !delay);
    assert(tkui_caret_sample(&clock, 402, 1, UINT32_MAX, 0, &delay));
    assert(delay == UINT32_MAX);
    return 0;
}
