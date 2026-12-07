/**
 * @file tkui_events.h
 * @brief Deliver public events and ownership of handlers without a window system.
 */
#ifndef TACTIK_CORE_EVENTS_H
#define TACTIK_CORE_EVENTS_H

#include "tactik/tui.h"
#include "tactik/tkui_utf8_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief A handler with its own context and deferred release relationship.
 * @note The record belongs to one slot or one retired queue. It cannot be released until
 * dispatch is completed, even if the handler has replaced itself or removed the event source.
 */
typedef struct tkui_binding
{
    tkui_event_fn handler;
    tkui_context_destroy_fn destroy;
    void *context;
    struct tkui_binding *next;
    tkui_event_fn_utf8 handler_utf8; /**< Alternative UTF-8 callback; handler then NULL. */
} tkui_binding;

/**
 * @brief Places the unplugged handler at the beginning of the deferred release queue.
 * @param retired The required queue header address of the current UI thread.
 * @param binding A removed record that is not yet in the queue; NULL does not change anything.
 * @return Returns nothing; passes ownership of the binding queue without a callback.
 */
void tkui_events_retire(tkui_binding **retired, tkui_binding *binding);

/**
 * @brief Atomically replaces or removes the handler without calling user code.
 * @param slot A required address for the current record; different from retired.
 * @param retired A mandatory address for the queue of removed handlers of the same application.
 * @param handler New function; NULL destroys the handler and requires NULL context/destroy_context.
 * @param context New handler data; NULL for example, ownership is transferred only on success.
 * @param destroy_context The context destructor or NULL; called on subsequent build.
 * @return TKUI_OK, TKUI_ERROR_ARGUMENT or TKUI_ERROR_MEMORY; all state is saved in case of error.
 * @note The owner builds the queue after exiting all active handlers.
 */
tkui_status tkui_events_replace(tkui_binding **slot,
                                tkui_binding **retired,
                                tkui_event_fn handler,
                                void *context,
                                tkui_context_destroy_fn destroy_context);

/**
 * @brief Atomically assigns the UTF-8 handler to the same slot and queue of ownership.
 * @param slot The required address of the current record, different from retired.
 * @param retired A mandatory address for the queue of unreleased records of the same UI thread.
 * @param handler New UTF-8 callback or NULL to remove.
 * @param context Context that is only taken on success; NULL allowed.
 * @param destroy_context The context destructor is either NULL; if handler == NULL, it must be NULL.
 * @return OK, ARGUMENT or MEMORY; the previous record is saved in case of error.
 * @note The encoding of the record is explicit: wide/UTF-8 dispatch does not convert or reinterpret the payload.
 */
tkui_status tkui_events_replace_utf8(tkui_binding **slot,
                                     tkui_binding **retired,
                                     tkui_event_fn_utf8 handler,
                                     void *context,
                                     tkui_context_destroy_fn destroy_context);

/**
 * @brief Extracts one removed record before calling its destroyer.
 * @param retired The queue address of the current UI thread; NULL returns NULL.
 * @return A record with either next cleared or NULL; ownership of the extracted record is passed to the caller.
 */
tkui_binding *tkui_events_take_retired(tkui_binding **retired);

/**
 * @brief Calls the context destroyer and releases the extracted record with the common allocator.
 * @param binding Owner record received replace/take_retired; NULL allowed.
 * @return Returns nothing; the record memory is invalid after the call.
 * @note The caller retains the common dispatch_depth and collector protection, since the
 * destroyer can override another handler, remove the source, or send a nested event.
 */
void tkui_events_dispose(tkui_binding *binding);

/**
 * @brief Calls a snapshot of the processor under the protection of the dispatching common counter.
 * @param dispatch_depth A mandatory non-negative application counter of the current UI thread.
 * @param binding A borrowed record snapshot; NULL means no handler.
 * @param event Borrowing variable event; not NULL, payload lives until returned.
 * @return 1 after the handler is called; 0 if it is not called, NULL arguments or depth limit.
 * @note Does not call the event source and does not assemble retired. The caller reads the
 * event response before compiling; the callback is allowed to overwrite the record, but waits
 * for the release of zero depth.
 */
int tkui_events_dispatch(int *dispatch_depth, const tkui_binding *binding, tkui_event *event);

/**
 * @brief Calls the UTF-8 snapshot processor under the same guard time life.
 * @param dispatch_depth Mandatory non-negative UI thread counter up to INT_MAX - 1.
 * @param binding Borrowed snapshot of UTF-8 record or NULL; classic record is omitted.
 * @param event Borrowed UTF-8 modifiable event; not NULL, strings live until returned.
 * @return 1 after callback, otherwise 0 without event/counter change; no allocations.
 * @note The caller holds the source and payload, reads cancel/handled before collecting
 * retired. The handler is allowed to replace the slot and remove the source; release is waiting
 * for zero depth.
 */
int tkui_events_dispatch_utf8(int *dispatch_depth,
                              const tkui_binding *binding,
                              tkui_event_utf8 *event);

#ifdef __cplusplus
}
#endif
#endif
