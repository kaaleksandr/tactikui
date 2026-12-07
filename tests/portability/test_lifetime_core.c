/** @file test_lifetime_core.c @brief Tests re-entry and release queues without windows. */
#include "../../src/core/tkui_lifetime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The test record owns its memory before the call dispose. */
typedef struct test_item
{
    struct test_item *next;
    int value;
} test_item;

/** @brief Two queues, a common counter and the observed release sequence. */
typedef struct test_owner
{
    test_item *nodes, *bindings;
    int depth, collecting, created, disposed, nested_calls;
    int sequence[16];
    size_t length;
} test_owner;

/** @brief Number of breached checks in the ongoing process. */
static int failures;
/** @brief The adapter table is announced in advance for re-entry from dispose. */
static const tkui_lifetime_ops operations;

/**
 * @brief Considers violation of the condition being tested.
 * @param condition Nonzero on success.
 * @param description Borrowed description string, not NULL.
 * @return Returns nothing; error increases failures.
 */
static void require(int condition, const char *description)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        ++failures;
    }
}

/**
 * @brief Adds a stand-alone entry to the beginning of the selected queue.
 * @param owner Borrowing test context, not NULL.
 * @param binding A non-zero value selects the handler queue.
 * @param value Record marker to check the order.
 * @return Returns nothing; the queue takes ownership of the new record.
 */
static void enqueue(test_owner *owner, int binding, int value)
{
    test_item *item = (test_item *)malloc(sizeof(*item));
    test_item **queue = binding ? &owner->bindings : &owner->nodes;
    require(item != NULL, "allocate fixture");
    if (!item)
    {
        return;
    }
    item->value = value;
    item->next = *queue;
    *queue = item;
    ++owner->created;
}

/**
 * @brief Pull a node out of the queue before releasing it.
 * @param context Borrowed test_owner, not NULL.
 * @return The passed dispose node is either NULL if the queue is empty.
 */
static void *take_node(void *context)
{
    test_owner *owner = (test_owner *)context;
    test_item *item = owner->nodes;
    if (item)
    {
        owner->nodes = item->next;
    }
    return item;
}

/**
 * @brief Checks out the handler, keeping the remaining records available for re-login.
 * @param context Borrowed test_owner, not NULL.
 * @return The passed disposition record is either NULL if the queue is empty.
 */
static void *take_binding(void *context)
{
    test_owner *owner = (test_owner *)context;
    test_item *item = owner->bindings;
    if (item)
    {
        owner->bindings = item->next;
    }
    return item;
}

/**
 * @brief Remembers the order and frees up memory so that the sanitizer can detect a later reading.
 * @param owner Borrowing test context, not NULL.
 * @param item The withdrawn record that is being taken over is not NULL.
 * @return The value of the released record; its memory is no longer available to the calling code.
 */
static int release_item(test_owner *owner, test_item *item)
{
    int value = item->value;
    require(owner->collecting == 1, "collector is active during disposal");
    require(owner->length < sizeof(owner->sequence) / sizeof(owner->sequence[0]), "trace fits");
    if (owner->length < sizeof(owner->sequence) / sizeof(owner->sequence[0]))
    {
        owner->sequence[owner->length++] = value;
    }
    free(item);
    ++owner->disposed;
    return value;
}

/**
 * @brief Verifies that re-login does not trigger a second bypass even for new records.
 * @param owner Borrowing context of active build, not NULL.
 * @return Returns nothing; the queue state must preserve the external bypass order.
 */
static void reenter(test_owner *owner)
{
    int disposed = owner->disposed;
    int depth = owner->depth;
    ++owner->nested_calls;
    tkui_lifetime_collect(owner, &owner->depth, &owner->collecting, &operations);
    require(owner->disposed == disposed && owner->depth == depth && owner->collecting == 1,
            "reentrant collect leaves the outer traversal intact");
}

/**
 * @brief Releases a node and simulates the creation of backlog work by its resources.
 * @param context Borrowed test_owner, not NULL.
 * @param pointer The extracted test_item, passing ownership, is not NULL.
 * @return Returns nothing; new nodes precede handler context queues.
 */
static void dispose_node(void *context, void *pointer)
{
    test_owner *owner = (test_owner *)context;
    int value = release_item(owner, (test_item *)pointer);
    require(owner->depth == 0, "node cleanup preserves the native zero-depth contract");
    if (value == 1)
    {
        enqueue(owner, 0, 2);
        enqueue(owner, 1, 12);
        reenter(owner);
    }
}

/**
 * @brief Simulates a context destroyer that queues new nodes and contexts.
 * @param context Borrowed test_owner, not NULL.
 * @param pointer The test_item ownership is not NULL.
 * @return Returns nothing; dispose is called under the hold of general dispatching.
 */
static void dispose_binding(void *context, void *pointer)
{
    test_owner *owner = (test_owner *)context;
    int value = release_item(owner, (test_item *)pointer);
    require(owner->depth == 1, "context destructor holds dispatch depth");
    if (value == 12)
    {
        enqueue(owner, 0, 3);
        enqueue(owner, 1, 13);
        reenter(owner);
    }
}

/**
 * @brief Determines the availability of jobs without changing queues.
 * @param context Borrowed test_owner, not NULL.
 * @return 1 for a non-empty queue of hosts or processors, otherwise 0.
 */
static int has_pending(void *context)
{
    test_owner *owner = (test_owner *)context;
    return owner->nodes != NULL || owner->bindings != NULL;
}

/** @brief The same adapter boundaries used by the current Windows backend. */
static const tkui_lifetime_ops operations = {
    take_node, dispose_node, take_binding, dispose_binding, has_pending
};

/**
 * @brief Checks for nested events, re-login, and re-population of queues.
 * @return Returns nothing; all selected records are released by the overall build.
 */
static void test_nested_disposal(void)
{
    static const int expected[] = { 1, 2, 12, 13, 11, 3 };
    test_owner owner = { 0 };
    enqueue(&owner, 0, 1);
    enqueue(&owner, 1, 11);
    owner.depth = 2;
    tkui_lifetime_collect(&owner, &owner.depth, &owner.collecting, &operations);
    require(owner.disposed == 0 && owner.collecting == 0, "outer callback retains records");
    --owner.depth;
    tkui_lifetime_collect(&owner, &owner.depth, &owner.collecting, &operations);
    require(owner.disposed == 0, "nested callback return is not the end of dispatch");
    --owner.depth;
    tkui_lifetime_collect(&owner, &owner.depth, &owner.collecting, &operations);
    require(owner.length == sizeof(expected) / sizeof(expected[0]) &&
                memcmp(owner.sequence, expected, sizeof(expected)) == 0,
            "node and binding priorities survive reentrant destructors");
    require(owner.created == 6 && owner.disposed == owner.created, "every record freed once");
    require(owner.nested_calls == 2 && owner.depth == 0 && owner.collecting == 0,
            "guards restored after all callbacks");
    require(!has_pending(&owner), "work added by destructors is fully drained");
    tkui_lifetime_collect(&owner, &owner.depth, &owner.collecting, &operations);
    require(owner.disposed == 6, "collecting an empty queue is harmless");
}

/**
 * @brief Checks for empty queue and fails if the adapter is not full without referring to context.
 * @return Returns nothing; incorrect parameters do not change the state.
 */
static void test_invalid_adapter(void)
{
    tkui_lifetime_ops incomplete = operations;
    int depth = 0;
    int collecting = 0;
    incomplete.dispose_binding = NULL;
    tkui_lifetime_collect(NULL, &depth, &collecting, &incomplete);
    tkui_lifetime_collect(NULL, NULL, &collecting, &operations);
    tkui_lifetime_collect(NULL, &depth, NULL, &operations);
    tkui_lifetime_collect(NULL, &depth, &collecting, NULL);
    require(depth == 0 && collecting == 0, "invalid adapter does not start collection");
}

/**
 * @brief Runs total lifetime checks without SDL and Windows SDK.
 * @return 0 if all scenarios are successful, otherwise 1.
 */
int main(void)
{
    test_nested_disposal();
    test_invalid_adapter();
    return failures ? 1 : 0;
}
