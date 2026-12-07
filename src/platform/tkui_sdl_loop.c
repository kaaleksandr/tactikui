/** @file tkui_sdl_loop.c @brief A common loop SDL adapter without a background timer stream. */
#include "tkui_sdl_loop.h"
#include <limits.h>

/** @brief Borrowings of a single run; the record lives on the run stack. */
typedef struct sdl_loop_context
{
    tkui_app_state *state;
    const tkui_sdl_loop_ops *ops;
    void *owner;
} sdl_loop_context;

/** @brief The only user in the shared queue; read only after checking the UI thread. */
static int sdl_loop_active;

/**
 * @brief Requests the current availability of windows from the owner.
 * @param context Borrowed sdl_loop_context; not NULL.
 * @return A non-zero value when work is available; memory is not changed.
 */
static int sdl_loop_pending(void *context)
{
    sdl_loop_context *loop = (sdl_loop_context *)context;
    return loop->ops->has_windows(loop->owner);
}

/**
 * @brief Prepares the frame and expects an event, taking into account the time spent on prepare.
 * @param context Borrowed sdl_loop_context; not NULL.
 * @param stopped Required exit core; unchanged, quit is stored in the common state.
 * @param exit_code Required output core; unchanged, code is stored in common state.
 * @return OK for event/timeout or preparation, handler or SDL error.
 */
static tkui_status sdl_loop_step(void *context, int *stopped, int *exit_code)
{
    sdl_loop_context *loop = (sdl_loop_context *)context;
    tkui_sdl_event event = { 0 };
    uint64_t deadline = UINT64_MAX, now;
    tkui_sdl_status waited;
    tkui_status status;
    int timeout = -1;
    (void)stopped;
    (void)exit_code;
    status = loop->ops->prepare(loop->owner, tkui_sdl_ticks(), &deadline);
    if (status != TKUI_OK || loop->state->quit_requested || !sdl_loop_pending(context))
    {
        return status;
    }
    now = tkui_sdl_ticks();
    if (deadline != UINT64_MAX)
    {
        uint64_t remaining = deadline > now ? deadline - now : 0;
        timeout = remaining > INT_MAX ? INT_MAX : (int)remaining;
    }
    if (loop->ops->wait_guard)
    {
        loop->ops->wait_guard(loop->owner, 1);
    }
    waited = tkui_sdl_wait(&event, timeout);
    if (loop->ops->wait_guard)
    {
        loop->ops->wait_guard(loop->owner, 0);
    }
    if (waited == TKUI_SDL_OK)
    {
        status = loop->ops->event(loop->owner, &event);
    }
    else if (waited != TKUI_SDL_TIMEOUT)
    {
        status = waited == TKUI_SDL_MEMORY ? TKUI_ERROR_MEMORY : TKUI_ERROR_PLATFORM;
    }
    tkui_sdl_event_clear(&event);
    return status;
}

/**
 * @brief Ends the owner's work before removing the running and global guard queue.
 * @param context Borrowed sdl_loop_context; not NULL.
 * @return Returns nothing; the SDL runner remains protected from re-entry.
 */
static void sdl_loop_finish(void *context)
{
    sdl_loop_context *loop = (sdl_loop_context *)context;
    if (loop->ops->finish)
    {
        loop->ops->finish(loop->owner);
    }
}

/**
 * @brief Connects the single SDL queue waiting to the common run/quit.
 * @param state The state borrowed from the UI thread before returning; not NULL.
 * @param ops Adapter unchangeable until return; not NULL, finish/wait_guard may be omitted.
 * @param context Owner's borrowed context before return; NULL is allowed for its contracts.
 * @return Exit code is either -1; the refusal of entry does not initiate an operation and does not change the state.
 */
int tkui_sdl_loop_run(tkui_app_state *state, const tkui_sdl_loop_ops *ops, void *context)
{
    static const tkui_app_loop_ops operations = { sdl_loop_pending,
                                                  sdl_loop_step,
                                                  sdl_loop_finish };
    sdl_loop_context loop;
    int result;
    if (tkui_sdl_check_thread() != TKUI_SDL_OK || !state || !ops || !ops->has_windows ||
        !ops->prepare || !ops->event || sdl_loop_active)
    {
        return -1;
    }
    loop.state = state;
    loop.ops = ops;
    loop.owner = context;
    sdl_loop_active = 1;
    result = tkui_app_loop_run(state, &operations, &loop);
    sdl_loop_active = 0;
    return result;
}
