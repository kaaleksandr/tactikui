/**
 * @file tkui_lifetime.h
 * @brief Delayed release procedure without dependence on the window system.
 */
#ifndef TACTIK_CORE_LIFETIME_H
#define TACTIK_CORE_LIFETIME_H

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Removes a record from the queue before sending it to the releasing callback.
 * @param owner Borrowed queue context; NULL is allowed if the adapter accepts it.
 * @return The extracted record is either NULL for an empty queue; ownership passes to dispose.
 */
typedef void *(*tkui_lifetime_take_fn)(void *owner);

/**
 * @brief Releases the checked-out record or the resources that belong to it.
 * @param owner The borrowed queue context that is active until collect is completed.
 * @param item The extracted record, not NULL; the release of the record itself is allowed.
 * @return Does not return anything; may add a job to both queues and recall collect.
 * @note Changes to the dispatch_depth counter within the callback must be balanced.
 */
typedef void (*tkui_lifetime_dispose_fn)(void *owner, void *item);

/**
 * @brief Checks for jobs in either of the two queues.
 * @param owner Borrowing context of queues, the same as take and dispose.
 * @return A non-zero value if records are present; does not change queues or trigger events.
 */
typedef int (*tkui_lifetime_pending_fn)(void *owner);

/** @brief Queue Adapter: Host resources are released before handler contexts. */
typedef struct tkui_lifetime_ops
{
    tkui_lifetime_take_fn take_node;
    tkui_lifetime_dispose_fn dispose_node;
    tkui_lifetime_take_fn take_binding;
    tkui_lifetime_dispose_fn dispose_binding;
    tkui_lifetime_pending_fn has_pending;
} tkui_lifetime_ops;

/**
 * @brief Collects the deferred records after exiting all event handlers.
 * @param owner Borrowed adapter context; must live until return, NULL allowed.
 * @param dispatch_depth Total count of nested calls; non-NULL, non-negative.
 * @param collecting Active build sign; not NULL, belongs to the same UI thread.
 * @param ops Mandatory table of all five functions; unchanged until returned.
 * @return Returns nothing; does nothing when active dispatching or assembly.
 * @note Memory is not allocated. Both queues are serviced until emptied, including records
 * added from destructors. Each dispose_binding holds dispatch_depth. Incomplete array and NULL
 * counters are rejected without changing state.
 */
void tkui_lifetime_collect(void *owner,
                           int *dispatch_depth,
                           int *collecting,
                           const tkui_lifetime_ops *ops);

#ifdef __cplusplus
}
#endif
#endif
