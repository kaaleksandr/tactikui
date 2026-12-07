/** @file tkui_app_loop.c @brief Common rules for launch, error, and end of UI loop. */
#include "tkui_app_loop.h"

/**
 * @brief Performs the overall loop, leaving the waiting and delivery of events to the backend.
 * @param state Live variable state of the UI thread; not NULL.
 * @param ops Unchangeable operations until return; not NULL, has_windows/step are required.
 * @param context Borrowing context of all transactions; NULL is allowed for their contracts.
 * @return Exit code or -1 for entry failure/step error; no memory allocated.
 */
int tkui_app_loop_run(tkui_app_state *state, const tkui_app_loop_ops *ops, void *context)
{
    if (!state || !ops || !ops->has_windows || !ops->step || state->running || state->modal_depth)
    {
        return -1;
    }
    state->running = 1;
    state->exit_code = 0;
    state->quit_requested = 0;
    while (ops->has_windows(context) && !state->quit_requested)
    {
        int stopped = 0, exit_code = 0;
        tkui_status status = ops->step(context, &stopped, &exit_code);
        if (status != TKUI_OK)
        {
            state->exit_code = -1;
            state->last_status = status;
            break;
        }
        if (stopped)
        {
            state->exit_code = exit_code;
            break;
        }
    }
    /* running remains active when displays are cancelled: rerun from callback is prohibited. */
    if (ops->finish)
    {
        ops->finish(context);
    }
    state->running = 0;
    return state->exit_code;
}

/**
 * @brief Saves code only when there is an active job, without calling the OS queue.
 * @param state The state to be changed is either NULL.
 * @param exit_code New completion code.
 * @param async_active A non-zero value means open asynchronous backend displays.
 * @return 1 if state changes, otherwise 0; the waiting wake is performed by the backend.
 */
int tkui_app_loop_quit(tkui_app_state *state, int exit_code, int async_active)
{
    if (!state || (!state->running && !state->modal_depth && !async_active))
    {
        return 0;
    }
    state->exit_code = exit_code;
    state->quit_requested = 1;
    return 1;
}
