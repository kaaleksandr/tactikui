/**
 * @file tkui_memory.c
 * @brief Common CRT allocator with failover checks and accounting for memory belonging to the library.
 */
#include "tactik/tui.h"
#include <stdlib.h>

#ifdef TACTIK_TESTING
#include "tkui_test_hooks.h"

/* The allocation restrictions are only available to the test build and apply to its UI thread. */
static int allocation_failures_enabled;
static size_t allocations_until_failure;
static size_t live_allocations;

/**
 * @brief Specifies the number of successful allocations before a permanent failed attempt.
 * @param successful_allocations The number of allowable selections; zero rejects the next selection.
 * @return Returns nothing; includes failing simulation without altering the already live memory.
 */
void tkui_test_fail_allocations_after(size_t successful_allocations)
{
    allocation_failures_enabled = 1;
    allocations_until_failure = successful_allocations;
}

/**
 * @brief Returns the normal memory allocation after artificial failures.
 * @return Returns nothing; preserves the number of still active selections.
 */
void tkui_test_reset_allocations(void)
{
    allocation_failures_enabled = 0;
}

/**
 * @brief Returns the number of unreleased areas of the common allocator.
 * @return The number of successful allocations for which tkui_free has not yet been called.
 */
size_t tkui_test_live_allocations(void)
{
    return live_allocations;
}
#endif

/**
 * @brief Allocates CRT memory with uniform ownership and failover rules.
 * @param bytes The number of bytes required; zero allocates one byte.
 * @param clear A non-zero value requires the entire selection to be reset.
 * @return Pointer to tkui_free or NULL in case of real or artificial failure.
 */
static void *tkui_crt_alloc(size_t bytes, int clear)
{
    void *memory;
#ifdef TACTIK_TESTING
    if (allocation_failures_enabled && !allocations_until_failure)
    {
        return NULL;
    }
#endif

    /* A null request retains the previous contract and is independent of malloc(0) behavior. */
    if (!bytes)
    {
        bytes = 1;
    }
    memory = clear ? calloc(1, bytes) : malloc(bytes);

#ifdef TACTIK_TESTING
    if (memory)
    {
        ++live_allocations;
        if (allocation_failures_enabled)
        {
            /* A real CRT failure does not consume the allowed successful test allocations. */
            --allocations_until_failure;
        }
    }
#endif
    return memory;
}

/**
 * @brief Allocates reset memory belonging to the library.
 * @param bytes The number of bytes required; zero will allocate one null byte.
 * @return Pointer to tkui_free or NULL on failure; ownership is passed to the calling code.
 */
void *tkui_alloc(size_t bytes)
{
    return tkui_crt_alloc(bytes, 1);
}

/**
 * @brief Allocates the memory that the calling code will fill up before the first read.
 * @param bytes The number of bytes required; zero allocates one uninitialized byte.
 * @return Pointer to tkui_free or NULL on failure; ownership is passed to the calling code.
 */
void *tkui_alloc_uninitialized(size_t bytes)
{
    return tkui_crt_alloc(bytes, 0);
}

/**
 * @brief Releases the common allocator area in the same CRT module where it was received.
 * @param memory The start of the live area tkui_alloc or tkui_alloc_uninitialized; NULL is allowed.
 * @return Returns nothing; frees memory and reduces the check counter.
 */
void tkui_free(void *memory)
{
    if (memory)
    {
        free(memory);
#ifdef TACTIK_TESTING
        --live_allocations;
#endif
    }
}
