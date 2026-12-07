/** @file tkui_events.c @brief General snapshots of handlers and deferred ownership of their contexts. */
#include "tkui_events.h"
#include <limits.h>

/**
 * @brief Passes the unrecorded queue record without releasing and calling the handlers.
 * @param retired The queue header address of the current UI thread; NULL does not change anything.
 * @param binding The removed record is out of queue or NULL.
 * @return Returns nothing; with valid arguments the queue gets binding.
 */
void tkui_events_retire(tkui_binding **retired, tkui_binding *binding)
{
    if (!retired || !binding)
    {
        return;
    }
    binding->next = *retired;
    *retired = binding;
}

/**
 * @brief Creates a record with one callback type before publishing and defers the previous one.
 * @param slot The address of the current record; not NULL and not retired.
 * @param retired The header address of the queue of unreleased records of the same application; not NULL.
 * @param handler New classic callback or NULL; not assigned at the same time as handler_utf8.
 * @param handler_utf8 A new UTF-8 callback or NULL; both NULLs delete the record.
 * @param context Context that is only taken on success; NULL allowed.
 * @param destroy_context The context destroyer is either NULL; without callback it must be NULL.
 * @return TKUI_OK or argument/memory error without changing the previous record and queue.
 */
static tkui_status events_replace(tkui_binding **slot,
                                  tkui_binding **retired,
                                  tkui_event_fn handler,
                                  tkui_event_fn_utf8 handler_utf8,
                                  void *context,
                                  tkui_context_destroy_fn destroy_context)
{
    tkui_binding *binding = NULL;
    tkui_binding *previous;
    if (!slot || !retired || slot == retired || (handler && handler_utf8) ||
        (!handler && !handler_utf8 && (context || destroy_context)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (handler || handler_utf8)
    {
        binding = (tkui_binding *)tkui_alloc(sizeof(*binding));
        if (!binding)
        {
            return TKUI_ERROR_MEMORY;
        }
        binding->handler = handler;
        binding->handler_utf8 = handler_utf8;
        binding->context = context;
        binding->destroy = destroy_context;
        binding->next = NULL;
    }
    /* There is no callback between publish and retire: the nested operation will only see the new slot. */
    previous = *slot;
    *slot = binding;
    tkui_events_retire(retired, previous);
    return TKUI_OK;
}

/**
 * @brief Publishes the classic handler with the previous ownership retained on error.
 * @param slot The required address of the current record.
 * @param retired A required queue address; not the slot.
 * @param handler A new callback or NULL to remove.
 * @param context Context that is only taken on success; NULL allowed.
 * @param destroy_context Destructor either NULL; must be NULL when removed.
 * @return OK or ARGUMENT/MEMORY; the previous record is released deferred.
 */
tkui_status tkui_events_replace(tkui_binding **slot,
                                tkui_binding **retired,
                                tkui_event_fn handler,
                                void *context,
                                tkui_context_destroy_fn destroy_context)
{
    return events_replace(slot, retired, handler, NULL, context, destroy_context);
}

/**
 * @brief Publishes the UTF-8 handler to the shared ownership queue.
 * @param slot The required address of the current record.
 * @param retired A required queue address; not the slot.
 * @param handler New UTF-8 callback or NULL to remove.
 * @param context Context that is only taken on success; NULL allowed.
 * @param destroy_context Destructor either NULL; must be NULL when removed.
 * @return OK or ARGUMENT/MEMORY; payload encoding is not converted.
 */
tkui_status tkui_events_replace_utf8(tkui_binding **slot,
                                     tkui_binding **retired,
                                     tkui_event_fn_utf8 handler,
                                     void *context,
                                     tkui_context_destroy_fn destroy_context)
{
    return events_replace(slot, retired, NULL, handler, context, destroy_context);
}

/**
 * @brief Removes the queue header without leaving any links to the extracted record.
 * @param retired Queue address or NULL.
 * @return The owner record for dispose is either NULL if the queue is not present/empty.
 */
tkui_binding *tkui_events_take_retired(tkui_binding **retired)
{
    tkui_binding *binding;
    if (!retired || !*retired)
    {
        return NULL;
    }
    binding = *retired;
    *retired = binding->next;
    binding->next = NULL;
    return binding;
}

/**
 * @brief Destroys the context and record after retrieving from the queue.
 * @param binding The owner record is either NULL; the active callback should have already ended.
 * @return Returns nothing; the caller holds dispatch_depth for the time of the destroyer.
 */
void tkui_events_dispose(tkui_binding *binding)
{
    if (!binding)
    {
        return;
    }
    if (binding->destroy)
    {
        binding->destroy(binding->context);
    }
    tkui_free(binding);
}

/**
 * @brief Deliver an event through a snapshot of the function/context and returns the previous depth.
 * @param dispatch_depth The counter of the current UI thread; not NULL, from zero to INT_MAX - 1.
 * @param binding Record snapshot protected from counter release; NULL allowed.
 * @param event A variable event with a live payload; not NULL.
 * @return 1 after callback, otherwise 0 without changing the event or counter.
 */
int tkui_events_dispatch(int *dispatch_depth, const tkui_binding *binding, tkui_event *event)
{
    tkui_event_fn handler;
    void *context;
    if (!dispatch_depth || !binding || !binding->handler || !event || *dispatch_depth < 0 ||
        *dispatch_depth == INT_MAX)
    {
        return 0;
    }
    handler = binding->handler;
    context = binding->context;
    ++*dispatch_depth;
    handler(event, context);
    --*dispatch_depth;
    return 1;
}

/**
 * @brief Deliver unmodified UTF-8 payload via function/context snapshot.
 * @param dispatch_depth UI thread counter from 0 to INT_MAX - 1; not NULL.
 * @param binding Borrowed UTF-8 entry or NULL; classic entry is omitted.
 * @param event A modifiable UTF-8 event with live strings before return; not NULL.
 * @return 1 after callback, otherwise 0; guard balanced, no allocations/assembly.
 */
int tkui_events_dispatch_utf8(int *dispatch_depth,
                              const tkui_binding *binding,
                              tkui_event_utf8 *event)
{
    tkui_event_fn_utf8 handler;
    void *context;
    if (!dispatch_depth || !binding || !binding->handler_utf8 || !event || *dispatch_depth < 0 ||
        *dispatch_depth == INT_MAX)
    {
        return 0;
    }
    handler = binding->handler_utf8;
    context = binding->context;
    ++*dispatch_depth;
    handler(event, context);
    --*dispatch_depth;
    return 1;
}
