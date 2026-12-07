/** @file test_events_core.c @brief Checks for processor replacement, nested events, and lifetime. */
#include "../../src/core/tkui_events.h"
#include "../../src/core/tkui_lifetime.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Source without HWND; released only after returning all callbacks. */
typedef struct test_source
{
    tkui_binding *binding;
    int pending_delete;
} test_source;

/** @brief The application context stores one real queue of processors and a depth counter. */
typedef struct test_owner
{
    test_source *source;
    tkui_binding *retired, *temporary;
    int depth, collecting, source_disposed;
    int called[4], destroyed[4], order[8], order_count;
} test_owner;

/** @brief A separate context memory allows the sanitizer to detect an early destroyer. */
typedef struct test_context
{
    test_owner *owner;
    int generation;
} test_context;

/** @brief Number of violations of conditions in the current process. */
static int failures;

/**
 * @brief Considers the violation of the condition with diagnostics.
 * @param condition Nonzero on success.
 * @param description Borrowed description string; not NULL.
 * @return Nothing returns; failure increases failures.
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
 * @brief Selects a separate context of the processor generation.
 * @param owner Borrowing owner living until the test is complete; not NULL.
 * @param generation Number from 1 to 3.
 * @return The owner context for free or NULL after a memory error is fixed.
 */
static test_context *make_context(test_owner *owner, int generation)
{
    test_context *context = (test_context *)malloc(sizeof(*context));
    require(context != NULL, "allocate callback context");
    if (context)
    {
        context->owner = owner;
        context->generation = generation;
    }
    return context;
}

/**
 * @brief Extracts the remote source before memory is released.
 * @param data Valid test_owner; not NULL.
 * @return The source for dispose is either NULL if no deletion.
 */
static void *take_source(void *data)
{
    test_owner *owner = (test_owner *)data;
    test_source *source = owner->source;
    if (!source || !source->pending_delete)
    {
        return NULL;
    }
    owner->source = NULL;
    return source;
}

/**
 * @brief Releases the source and passes the remaining handler to the shared queue.
 * @param data Valid test_owner; not NULL.
 * @param item Extracted test_source owner; not NULL.
 * @return Returns nothing; the source memory ceases to exist.
 */
static void dispose_source(void *data, void *item)
{
    test_owner *owner = (test_owner *)data;
    test_source *source = (test_source *)item;
    tkui_events_retire(&owner->retired, source->binding);
    owner->order[owner->order_count++] = 0;
    ++owner->source_disposed;
    free(source);
}

/**
 * @brief Extracts the handler from the queue's common implementation.
 * @param data Valid test_owner; not NULL.
 * @return The owner record or NULL if the queue is empty.
 */
static void *take_binding(void *data)
{
    test_owner *owner = (test_owner *)data;
    return tkui_events_take_retired(&owner->retired);
}

/**
 * @brief Passes the extracted record to the common destructor under lifetime protection.
 * @param data Valid test_owner; not NULL.
 * @param item The owner of tkui_binding; not NULL.
 * @return Returns nothing; the destructor is allowed to add new records.
 */
static void dispose_binding(void *data, void *item)
{
    test_owner *owner = (test_owner *)data;
    require(owner->depth == 1 && owner->collecting, "destructor has a dispatch guard");
    require(((tkui_binding *)item)->next == NULL, "removed binding is detached before callback");
    tkui_events_dispose((tkui_binding *)item);
}

/**
 * @brief Tests the operation without changing queues and calling user code.
 * @param data Valid test_owner; not NULL.
 * @return 1 if there is a remote source or removed processors, otherwise 0.
 */
static int pending(void *data)
{
    test_owner *owner = (test_owner *)data;
    return owner->retired != NULL || (owner->source && owner->source->pending_delete);
}

/**
 * @brief Launches the real common assembler for the fixture without windows.
 * @param owner Valid test_owner; not NULL.
 * @return Does not return anything; active delivery delays release.
 */
static void collect(test_owner *owner)
{
    static const tkui_lifetime_ops operations = {
        take_source, dispose_source, take_binding, dispose_binding, pending
    };
    tkui_lifetime_collect(owner, &owner->depth, &owner->collecting, &operations);
}

/**
 * @brief Checks the nested delivery from the destroyer during active assembly.
 * @param event A test event that can be changed; not NULL.
 * @param data Third-generation borrowed context; not NULL.
 * @return Returns nothing; changes the response and call counter.
 */
static void final_handler(tkui_event *event, void *data)
{
    test_context *context = (test_context *)data;
    test_owner *owner = context->owner;
    require(context->generation == 3, "nested destructor uses the new context");
    require(owner->collecting && owner->depth == 2, "nested dispatch retains collector guard");
    require(owner->source_disposed == 1, "source is released before retired callbacks");
    ++owner->called[3];
    event->handled = 1;
    collect(owner);
    require(owner->destroyed[3] == 0, "nested collection cannot destroy current context");
}

/**
 * @brief Destroys the context, and in the second generation creates the nested event and a new queue.
 * @param data Owner of test_context; not NULL.
 * @return Returns nothing; releases data after processing the re-entry.
 */
static void destroy_context(void *data)
{
    test_context *context = (test_context *)data;
    test_owner *owner = context->owner;
    int generation = context->generation;
    require(owner->depth == 1, "context is destroyed outside event callbacks");
    require(owner->destroyed[generation] == 0, "context is destroyed exactly once");
    owner->order[owner->order_count++] = generation;
    ++owner->destroyed[generation];
    if (generation == 2)
    {
        test_context *next = make_context(owner, 3);
        tkui_event event = { 0 };
        if (next)
        {
            tkui_status status = tkui_events_replace(
                &owner->temporary, &owner->retired, final_handler, next, destroy_context);
            require(status == TKUI_OK, "destructor installs a new callback");
            if (status == TKUI_OK)
            {
                require(tkui_events_dispatch(&owner->depth, owner->temporary, &event),
                        "destructor can dispatch through shared core");
                require(event.handled == 1, "nested event response remains readable");
                require(tkui_events_replace(&owner->temporary, &owner->retired, NULL, NULL, NULL) ==
                            TKUI_OK,
                        "destructor adds another retired callback");
            }
            else
            {
                free(next);
            }
        }
    }
    collect(owner);
    free(context);
}

/**
 * @brief Removes itself and removes the source from the embedded callback.
 * @param event A nested event that can be modified; not NULL.
 * @param data Second generation borrowed context; not NULL.
 * @return Returns nothing; the source and both processors remain alive until exit.
 */
static void replacement_handler(tkui_event *event, void *data)
{
    test_context *context = (test_context *)data;
    test_owner *owner = context->owner;
    require(owner->depth == 2, "replacement runs as a nested event");
    require(event->value == 22 && event->source == (tkui_widget *)owner->source,
            "nested source and payload are preserved");
    ++owner->called[2];
    require(tkui_events_replace(&owner->source->binding, &owner->retired, NULL, NULL, NULL) ==
                TKUI_OK,
            "callback removes its own binding");
    owner->source->pending_delete = 1;
    collect(owner);
    require(owner->source_disposed == 0 && owner->destroyed[1] == 0 && owner->destroyed[2] == 0,
            "source and snapshots survive a nested collection request");
    event->cancel = 9;
    event->handled = 1;
}

/**
 * @brief Replaces itself and sends the nested event to the new handler.
 * @param event External event to be modified; not NULL.
 * @param data First generation borrowed context; not NULL.
 * @return Returns nothing; the old context is retained until the external delivery is complete.
 */
static void original_handler(tkui_event *event, void *data)
{
    test_context *context = (test_context *)data;
    test_owner *owner = context->owner;
    test_context *next = make_context(owner, 2);
    tkui_event nested = { 0 };
    require(owner->depth == 1 && event->value == 11, "outer event has its own payload");
    ++owner->called[1];
    if (!next)
    {
        return;
    }
    require(
        tkui_events_replace(
            &owner->source->binding, &owner->retired, replacement_handler, next, destroy_context) ==
            TKUI_OK,
        "callback atomically replaces itself");
    nested.source = event->source;
    nested.value = 22;
    require(tkui_events_dispatch(&owner->depth, owner->source->binding, &nested),
            "replacement receives recursive event");
    require(nested.cancel == 9 && nested.handled == 1, "nested responses are kept in its event");
    require(event->value == 11 && event->cancel == 0,
            "nested delivery does not overwrite outer event");
    require(context->generation == 1 && owner->destroyed[1] == 0,
            "old callback continues with a live context after replacement");
    event->cancel = 7;
}

/**
 * @brief Checks self-replacement, source removal, destructor re-entry, and assembly order.
 * @return Returns nothing; all records and contexts must be destroyed exactly once.
 */
static void test_reentrant_delivery(void)
{
    static const int expected[] = { 0, 2, 3, 1 };
    test_owner owner = { 0 };
    tkui_event event = { 0 };
    test_context *context = make_context(&owner, 1);
    owner.source = (test_source *)calloc(1, sizeof(*owner.source));
    require(owner.source != NULL, "allocate portable source");
    if (!owner.source || !context)
    {
        free(owner.source);
        free(context);
        return;
    }
    require(
        tkui_events_replace(
            &owner.source->binding, &owner.retired, original_handler, context, destroy_context) ==
            TKUI_OK,
        "install original binding");
    event.source = (tkui_widget *)owner.source;
    event.type = TKUI_CLOSE;
    event.value = 11;
    require(tkui_events_dispatch(&owner.depth, owner.source->binding, &event),
            "dispatch outer event");
    require(owner.depth == 0 && event.cancel == 7, "cancel is readable before collection");
    require(owner.source_disposed == 0, "dispatch itself does not collect queued work");
    collect(&owner);
    require(owner.depth == 0 && owner.collecting == 0 && !pending(&owner),
            "collector fully settles");
    require(owner.called[1] == 1 && owner.called[2] == 1 && owner.called[3] == 1,
            "every generation receives one event");
    require(owner.destroyed[1] == 1 && owner.destroyed[2] == 1 && owner.destroyed[3] == 1,
            "every context is released exactly once");
    require(owner.order_count == 4 && memcmp(owner.order, expected, sizeof(expected)) == 0,
            "nodes precede LIFO retired callbacks including destructor additions");
}

/**
 * @brief Calculates the usual callback for failure and depth limit checks.
 * @param event A modifiable event; not NULL.
 * @param data The integer counter address valid until return; not NULL.
 * @return Returns nothing; increases the counter and writes handled.
 */
static void count_handler(tkui_event *event, void *data)
{
    int *count = (int *)data;
    ++*count;
    event->handled = 1;
}

/**
 * @brief Checks for atomic allocation failure, invalid arguments, and dispatching boundaries.
 * @return Returns nothing; the old slot and queue should be preserved in case of error.
 */
static void test_failures_and_limits(void)
{
    tkui_binding *slot = NULL, *retired = NULL, *previous, *taken;
    tkui_event event = { 0 };
    int calls = 0, depth = 0;
    size_t baseline = tkui_test_live_allocations();
    require(tkui_events_replace(&slot, &retired, count_handler, &calls, NULL) == TKUI_OK,
            "install failure fixture");
    previous = slot;
    tkui_test_fail_allocations_after(0);
    require(tkui_events_replace(&slot, &retired, count_handler, &calls, NULL) == TKUI_ERROR_MEMORY,
            "replacement reports allocation failure");
    require(slot == previous && retired == NULL, "failed replacement preserves ownership");
    tkui_test_reset_allocations();
    require(tkui_events_replace(&slot, &retired, NULL, &calls, NULL) == TKUI_ERROR_ARGUMENT,
            "clear rejects a non-null context");
    require(tkui_events_replace(&slot, &slot, NULL, NULL, NULL) == TKUI_ERROR_ARGUMENT,
            "slot cannot alias retired head");
    require(tkui_events_replace(NULL, &retired, count_handler, &calls, NULL) == TKUI_ERROR_ARGUMENT,
            "missing slot is rejected");
    require(slot == previous && retired == NULL, "invalid replacement is atomic");
    require(!tkui_events_dispatch(NULL, slot, &event) &&
                !tkui_events_dispatch(&depth, NULL, &event) &&
                !tkui_events_dispatch(&depth, slot, NULL),
            "missing dispatch inputs do not call user code");
    depth = INT_MAX;
    require(!tkui_events_dispatch(&depth, slot, &event) && depth == INT_MAX,
            "dispatch does not overflow the guard");
    depth = -1;
    require(!tkui_events_dispatch(&depth, slot, &event) && depth == -1,
            "invalid negative guard is not modified");
    depth = INT_MAX - 1;
    require(tkui_events_dispatch(&depth, slot, &event) && depth == INT_MAX - 1,
            "last representable nested call is balanced");
    require(calls == 1 && event.handled == 1,
            "old handler remains callable after failed replacement");
    require(tkui_events_replace(&slot, &retired, NULL, NULL, NULL) == TKUI_OK && slot == NULL,
            "clear retires without allocation");
    taken = tkui_events_take_retired(&retired);
    require(taken == previous && taken->next == NULL && retired == NULL,
            "take transfers ownership and detaches next");
    tkui_events_dispose(taken);
    tkui_events_dispose(NULL);
    require(!tkui_events_take_retired(NULL) && !tkui_events_take_retired(&retired),
            "empty queues are harmless");
    require(tkui_test_live_allocations() == baseline, "binding failure test does not leak");
}

/**
 * @brief Releases the UTF-8 context only after exiting the external delivery.
 * @param data Owner of test_context; not NULL.
 * @return It does not return anything; it marks a generation and frees memory.
 */
static void destroy_utf8_context(void *data)
{
    test_context *context = (test_context *)data;
    require(context->owner->depth == 1, "UTF-8 destructor retains collector guard");
    ++context->owner->destroyed[context->generation];
    free(context);
}

/**
 * @brief Removes itself from the nested UTF-8 event and saves the response until the retired collection.
 * @param event Borrowed UTF-8 modifiable event; not NULL.
 * @param data Second generation borrowed context; not NULL.
 * @return Returns nothing; cancel and handled are available to the caller.
 */
static void nested_utf8_handler(tkui_event_utf8 *event, void *data)
{
    test_context *context = (test_context *)data;
    test_owner *owner = context->owner;
    require(owner->depth == 2 && event->type == TKUI_EDITING_FINISHED,
            "UTF-8 nested payload and depth are preserved");
    ++owner->called[2];
    require(tkui_events_replace_utf8(&owner->temporary, &owner->retired, NULL, NULL, NULL) ==
                TKUI_OK,
            "UTF-8 callback can retire itself");
    event->cancel = event->handled = 1;
    collect(owner);
    require(!owner->destroyed[1] && !owner->destroyed[2],
            "UTF-8 retired contexts survive nested callback");
}

/**
 * @brief Replaces itself and performs nested delivery without re-encoding the string.
 * @param event Borrowed UTF-8 modifiable event; not NULL.
 * @param data First generation borrowed context; not NULL.
 * @return Returns nothing; the source string is retained, the response is returned to event.
 */
static void original_utf8_handler(tkui_event_utf8 *event, void *data)
{
    test_context *context = (test_context *)data;
    test_owner *owner = context->owner;
    test_context *next = make_context(owner, 2);
    tkui_event_utf8 nested = { 0 };
    const char *text = event->text;
    require(owner->depth == 1, "UTF-8 callback retains outer guard");
    ++owner->called[1];
    if (!next)
    {
        return;
    }
    if (tkui_events_replace_utf8(
            &owner->temporary, &owner->retired, nested_utf8_handler, next, destroy_utf8_context) !=
        TKUI_OK)
    {
        free(next);
        require(0, "install nested UTF-8 callback");
        return;
    }
    nested.type = TKUI_EDITING_FINISHED;
    nested.text = text;
    require(tkui_events_dispatch_utf8(&owner->depth, owner->temporary, &nested),
            "nested UTF-8 callback is delivered");
    require(nested.cancel && nested.handled && nested.text == text,
            "UTF-8 response and borrowed snapshot survive callback");
    collect(owner);
    require(!owner->destroyed[1] && !owner->destroyed[2],
            "UTF-8 outer context is retained after nested replacement");
    event->cancel = 1;
}

/**
 * @brief Counts UTF-8 processor calls to check guard limits and slot encoding.
 * @param event Borrowed UTF-8 event; not NULL.
 * @param data The borrowed address is int; not NULL.
 * @return Returns nothing; increases the counter and sets handled.
 */
static void count_utf8_handler(tkui_event_utf8 *event, void *data)
{
    ++*(int *)data;
    event->handled = 1;
}

/**
 * @brief Checks UTF-8 snapshot, replacement/retire, fault injection and dispatch forbidden encoding.
 * @return Returns nothing; frees all contexts from the common queue lifetime.
 */
static void test_utf8_delivery(void)
{
    test_owner owner = { 0 };
    test_context *context = make_context(&owner, 1);
    tkui_event_utf8 event = { 0 };
    tkui_event wide = { 0 };
    tkui_binding *slot = NULL, *retired = NULL;
    int calls = 0, depth = 0;
    const char payload[] = "\xd0\x96"
                           "e\xcc\x81\xf0\x9f\x9a\x80";
    size_t baseline = tkui_test_live_allocations();
    if (!context)
    {
        return;
    }
    tkui_test_fail_allocations_after(0);
    require(tkui_events_replace_utf8(&owner.temporary,
                                     &owner.retired,
                                     original_utf8_handler,
                                     context,
                                     destroy_utf8_context) == TKUI_ERROR_MEMORY,
            "UTF-8 installation reports memory failure without accepting context");
    require(!owner.temporary && !owner.retired && !owner.destroyed[1],
            "failed UTF-8 replacement preserves queues and ownership");
    tkui_test_reset_allocations();
    require(tkui_events_replace_utf8(&owner.temporary,
                                     &owner.retired,
                                     original_utf8_handler,
                                     context,
                                     destroy_utf8_context) == TKUI_OK,
            "UTF-8 initial callback installs");
    event.type = TKUI_VALIDATING;
    event.text = payload;
    require(!tkui_events_dispatch(&owner.depth, owner.temporary, &wide),
            "classic dispatch cannot reinterpret UTF-8 binding");
    require(tkui_events_dispatch_utf8(&owner.depth, owner.temporary, &event),
            "UTF-8 original callback is delivered");
    require(event.cancel && strcmp(event.text, payload) == 0 && !owner.depth &&
                owner.called[1] == 1 && owner.called[2] == 1,
            "UTF-8 payload and cancellation remain readable after nested callbacks");
    collect(&owner);
    require(owner.destroyed[1] == 1 && owner.destroyed[2] == 1 && !owner.retired,
            "UTF-8 contexts are disposed exactly once outside dispatch");
    require(tkui_events_replace(&slot, &retired, count_handler, &calls, NULL) == TKUI_OK,
            "install classic slot before switching encoding");
    require(!tkui_events_dispatch_utf8(&depth, slot, &event) && !calls,
            "UTF-8 dispatch cannot reinterpret classic binding");
    require(tkui_events_replace_utf8(&slot, &retired, count_utf8_handler, &calls, NULL) == TKUI_OK,
            "same slot may switch encoding through deferred replacement");
    depth = INT_MAX;
    require(!tkui_events_dispatch_utf8(&depth, slot, &event) && depth == INT_MAX,
            "UTF-8 depth overflow is refused");
    depth = -1;
    require(!tkui_events_dispatch_utf8(&depth, slot, &event) && depth == -1,
            "UTF-8 negative guard is preserved");
    depth = INT_MAX - 1;
    require(tkui_events_dispatch_utf8(&depth, slot, &event) && depth == INT_MAX - 1 && calls == 1,
            "UTF-8 last representable nested callback is balanced");
    require(tkui_events_replace_utf8(&slot, &retired, NULL, NULL, NULL) == TKUI_OK,
            "clear UTF-8 slot through the same retire queue");
    while ((slot = tkui_events_take_retired(&retired)) != NULL)
    {
        tkui_events_dispose(slot);
    }
    require(tkui_test_live_allocations() == baseline, "UTF-8 bindings and contexts do not leak");
}

/**
 * @brief Performs tests of the actual kernel processors without windows and display.
 * @return Zero on success; one on invariant violation or common allocator leak.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    test_failures_and_limits();
    test_reentrant_delivery();
    test_utf8_delivery();
    require(tkui_test_live_allocations() == baseline, "event tests release all bindings");
    if (!failures)
    {
        puts("portable event dispatch checks passed");
    }
    return failures ? 1 : 0;
}
