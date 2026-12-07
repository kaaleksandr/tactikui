/** @file tkui_test_hooks.h @brief Counter and simulation of test build memory failures. */
#ifndef TKUI_TEST_HOOKS_H
#define TKUI_TEST_HOOKS_H
#include <stddef.h>
#include "tactik/tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief After the specified number of successful allocations, all subsequent tkui_alloc returns NULL.
 * @param successful_allocations The number of successful allocations before failure; 0 rejects the first.
 * @return Returns nothing; only changes the distribution of the current test process.
 */
void tkui_test_fail_allocations_after(size_t successful_allocations);
/**
 * @brief Returns the normal memory allocation, keeping the live allocation counter.
 * @return Returns nothing; disables the failover in the current test process.
 */
void tkui_test_reset_allocations(void);
/**
 * @brief Returns the number of live blocks of tkui_alloc; internal dependency allocators are not taken into account.
 * @return The number of live allocations tracked by the test dispenser.
 */
size_t tkui_test_live_allocations(void);

/** @brief Node visits during drawing, Label block constructions and width cache misses. */
extern size_t tkui_test_draw_visits;
extern size_t tkui_test_label_blocks;
extern size_t tkui_test_label_widths;

#ifdef __cplusplus
}
#endif
#endif
