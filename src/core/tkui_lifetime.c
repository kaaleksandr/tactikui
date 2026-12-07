/** @file tkui_lifetime.c @brief The general procedure for releasing nodes and replaced processors. */
#include "tkui_lifetime.h"

/**
 * @brief Releases queues with nested dispatching and re-entry protection.
 * @param owner Adapter context valid until return; NULL is resolved by the adapter.
 * @param dispatch_depth The total non-negative counter of the current UI thread, not NULL.
 * @param collecting The sign of active build of the same application, not NULL.
 * @param ops Borrowed full table of operations, not NULL.
 * @return Returns nothing; after a successful build, collecting and dispatch_depth are zero.
 */
void tkui_lifetime_collect(void *owner,
                           int *dispatch_depth,
                           int *collecting,
                           const tkui_lifetime_ops *ops)
{
    void *item;
    if (!dispatch_depth || !collecting || !ops || !ops->take_node || !ops->dispose_node ||
        !ops->take_binding || !ops->dispose_binding || !ops->has_pending)
    {
        return;
    }
    if (*dispatch_depth || *collecting)
    {
        return;
    }
    *collecting = 1;
    while (ops->has_pending(owner))
    {
        /* The adapter removes the record from the queue before callback; after disposal, its memory is not read. */
        while ((item = ops->take_node(owner)) != 0)
        {
            ops->dispose_node(owner, item);
        }
        while ((item = ops->take_binding(owner)) != 0)
        {
            ++*dispatch_depth;
            ops->dispose_binding(owner, item);
            --*dispatch_depth;
        }
        /* The processor destroyer could add nodes: the next pass starts again with them. */
    }
    *collecting = 0;
}
