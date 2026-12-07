/** @file tkui_sdl_loop.h @brief Waiting for SDL events and the nearest due date over the overall UI cycle. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_LOOP_H
#define TACTIK_PLATFORM_TKUI_SDL_LOOP_H
#include "tkui_sdl.h"
#include <tactik/core/tkui_app_loop.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Refreshes animations/cart and shows the accumulated dirty area before waiting.
 * @param context Borrowed backend context before returning run; NULL is allowed by its contract.
 * @param now The monotonous SDL milliseconds since the service starts.
 * @param deadline Mandatory absolute deadline expiration in the same ms; initially UINT64_MAX
 * means no task and waiting for event without timer. Deadline <= current time triggers query
 * without waiting; processed job must move or cancel its deadline.
 * @return OK or a preparation/drawing error, ending run with code -1.
 */
typedef tkui_status (*tkui_sdl_loop_prepare_fn)(void *context, uint64_t now, uint64_t *deadline);
/**
 * @brief Sends a semantic SDL event to the window/tree owner in the UI thread.
 * @param context Borrowing the backend context before returning run.
 * @param event The borrowed snapshot before return; not NULL. Cannot be cleared or retain text.
 * @return OK or error, terminating run; the owner accepts/cancels CLOSE and QUIT, calls
 * tkui_app_loop_quit and holds public callbacks via dispatch_depth.
 */
typedef tkui_status (*tkui_sdl_loop_event_fn)(void *context, const tkui_sdl_event *event);

/**
 * @brief Encloses an SDL expectation that can synchronously call external SDK callbacks.
 * @param context Borrowing the backend context before returning run.
 * @param entering One before wait, zero immediately after it, including error/timeout.
 * @return It returns nothing; the callback only changes the guard, no events and no nested wait.
 */
typedef void (*tkui_sdl_loop_wait_guard_fn)(void *context, int entering);

/** @brief All operations are mandatory except finish/wait_guard; has_windows does not call callbacks. */
typedef struct tkui_sdl_loop_ops
{
    tkui_app_loop_pending_fn has_windows;
    tkui_sdl_loop_prepare_fn prepare;
    tkui_sdl_loop_event_fn event;
    tkui_app_loop_finish_fn finish;
    tkui_sdl_loop_wait_guard_fn wait_guard;
} tkui_sdl_loop_ops;

/**
 * @brief Runs the SDL main loop while waiting for an event or the nearest absolute time.
 * @param state The UI thread application state, live before return; not NULL.
 * @param ops Unchangeable borrowed adapter until returned; not NULL.
 * @param context Borrowing context of transactions; NULL is allowed for their contracts.
 * @return Exit code or -1 on error. Operation errors are stored in last_status. Invalid
 * arguments/threads/nested SDL runs are rejected until callbacks without changing state.
 * @note The service is pre-initialized by the owner; the runner does not own the
 * windows/models. The general SDL queue allows only one runner, including different states. On
 * error/quit, the snapshot of the event is released until finish. Context and state cannot be
 * released from callbacks.
 */
int tkui_sdl_loop_run(tkui_app_state *state, const tkui_sdl_loop_ops *ops, void *context);
#ifdef __cplusplus
}
#endif
#endif
