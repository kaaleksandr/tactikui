/** @file tkui_app_loop.h @brief Main cycle control without window messages and OS clock. */
#ifndef TACTIK_CORE_TKUI_APP_LOOP_H
#define TACTIK_CORE_TKUI_APP_LOOP_H
#include "tkui_app_state.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Checks for the logical windows for which the main loop is running.
 * @param context Borrowed backend context before returning run; NULL is allowed by its contract.
 * @return A non-zero value continues to work; it does not delete the state and does not call user code.
 */
typedef int (*tkui_app_loop_pending_fn)(void *context);
/**
 * @brief Waits for the nearest event/due date and performs one iteration in the UI thread.
 * @param context Borrowing the backend context before returning run.
 * @param stopped Required exit; a non-zero value terminates the loop without a quit request.
 * @param exit_code Required code output on stopped; both outputs are initially zero.
 * @return OK or platform/memory error; the error ends the loop with -1 and is saved in the state.
 * @note The backend keeps the lifetime of user callbacks in common dispatch_depth.
 */
typedef tkui_status (*tkui_app_loop_step_fn)(void *context, int *stopped, int *exit_code);
/**
 * @brief Completes the remaining asynchronous displays before removing the running attribute.
 * @param context Borrowing the backend context before returning run.
 * @return Returns nothing; state and context must remain alive.
 */
typedef void (*tkui_app_loop_finish_fn)(void *context);

/** @brief Invariant loop adapter; finish can be NULL, other functions are required. */
typedef struct tkui_app_loop_ops
{
    tkui_app_loop_pending_fn has_windows;
    tkui_app_loop_step_fn step;
    tkui_app_loop_finish_fn finish;
} tkui_app_loop_ops;

/**
 * @brief Starts a common main loop with common re-entry and exit rules.
 * @param state The borrowed state of the UI thread, live before return; not NULL.
 * @param ops Borrowed unchangeable adapter until returned; not NULL.
 * @param context Context of all transactions; NULL is allowed for their contracts.
 * @return Exit code, or -1 on error/rerun/modal_depth active. Invalid arguments do not change
 * state; the backend checks the thread ownership before calling.
 * @note On successful login, the previous quit is dropped; finish is called exactly once,
 * including the lack of windows and the step error. The general function does not allocate
 * memory and does not read the OS.
 */
int tkui_app_loop_run(tkui_app_state *state, const tkui_app_loop_ops *ops, void *context);
/**
 * @brief Requests the completion of the active primary/modal/asynchronous display.
 * @param state The variable state of the UI thread or NULL.
 * @param exit_code The return code requested; the re-request replaces the previous code.
 * @param async_active Availability of asynchronous displays at the backend outside the main cycle.
 * @return 1 if request is saved, otherwise 0 without changing the state; the backend then
 * cancels the displays and wakes the platform waiting. Without active work the request is not
 * saved.
 */
int tkui_app_loop_quit(tkui_app_state *state, int exit_code, int async_active);
#ifdef __cplusplus
}
#endif
#endif
