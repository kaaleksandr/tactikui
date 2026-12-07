/** @file tkui_sdl_app_gif_clock.c @brief GIF frames through the deadline of the overall SDL UI cycle. */
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_gif_clock.h>
#include <tactik/core/tkui_image_decode.h>

/**
 * @brief Checks the desired play, system policy, and actual visibility without focus requirement.
 * @param node Borrowed GIF of the UI thread before the collector; not NULL.
 * @return 1 if multiframe playback is available; maximized allowed, minimized not.
 */
static int gif_allowed(const tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int visible = 0, focused = 0;
    return !node->state.dead && !node->state.app->state.destroying && node->state.layout_placed &&
           node->state.gif.data && node->state.gif.data->count > 1 &&
           node->state.gif.requested_playback_state == TKUI_ANIMATION_PLAYING &&
           node->state.app->state.animate_controls && !node->state.app->state.high_contrast &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, node) && window && window->native &&
           tkui_sdl_window_input_state(window->native, &visible, &focused) == TKUI_SDL_OK &&
           visible;
}

/**
 * @brief Keeps the balance at the old rate and cancels the current timeout.
 * @param node Borrowed GIF UI thread; not NULL, model is not released.
 * @param now Monotonic SDL ms; if less than started, the time spent is considered to be zero.
 * @return Returns nothing; play and frame_index are unchanged, no allocations.
 */
void tkui_sdl_app_gif_suspend(tkui_widget *node, uint64_t now)
{
    if (node->gif_active)
    {
        uint64_t elapsed = now >= node->gif_started_at ? now - node->gif_started_at : 0;
        tkui_core_gif_consume(&node->state.gif,
                              elapsed > UINT32_MAX ? UINT32_MAX : (uint32_t)elapsed);
    }
    node->gif_active = 0;
    node->gif_started_at = node->gif_deadline = 0;
}

/**
 * @brief Supports one ready frame and adds the next waiting for the overall UI cycle.
 * @param node Borrowed GIF UI thread; not NULL, dead allowed before collector.
 * @param now Monotonic SDL ms; absolute timeout saturates UINT64_MAX.
 * @param deadline Optional minimum absolute term; NULL disables its recording.
 * @param pause A non-zero value immediately saves the balance and deactivates the activity.
 * @return It returns nothing; there are no timers, threads, callbacks, or allocations.
 */
void tkui_sdl_app_gif_frame(tkui_widget *node, uint64_t now, uint64_t *deadline, int pause)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    if (pause || !gif_allowed(node))
    {
        tkui_sdl_app_gif_suspend(node, now);
        return;
    }
    if (node->gif_active && now >= node->gif_deadline)
    {
        tkui_sdl_app_gif_suspend(node, now);
        if (tkui_core_gif_advance(&node->state.gif) <= 0)
        {
            return;
        }
        node->state.picture.pixels =
            node->state.gif.data->frames[node->state.gif.frame_index].pixels;
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    if (!node->gif_active)
    {
        uint32_t delay = node->state.gif.remaining_delay_ms;
        /* Keep the minimum 10-ms period of the existing native GIF backend. */
        delay = delay < 10 ? 10 : delay;
        node->gif_started_at = now;
        node->gif_deadline = now > UINT64_MAX - delay ? UINT64_MAX : now + delay;
        node->gif_active = 1;
    }
    if (deadline && node->gif_deadline < *deadline)
    {
        *deadline = node->gif_deadline;
    }
}

/**
 * @brief Reads actual activity without spending balance and switching frame from getter.
 * @param node Borrowed live GIF of the UI thread; not NULL.
 * @return 1 only if deadline is in effect and playback is available, otherwise 0.
 */
int tkui_sdl_app_gif_running(const tkui_widget *node)
{
    return node->gif_active && gif_allowed(node);
}

/**
 * @brief Negotiates GIF timeout of branch immediately after show/enable, without waiting for the next prepare.
 * @param root Borrowing live root of UI thread branch; not NULL.
 * @return Returns nothing; already running frame is not switched from setter, no allocations.
 */
void tkui_sdl_app_gif_refresh(tkui_widget *root)
{
    tkui_widget *node;
    uint64_t now = tkui_sdl_ticks();
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (node->state.kind == TKUI_GIF_ANIMATION && (!node->gif_active || !gif_allowed(node)))
        {
            /* The timeout active frame will only be handled by UI prepare, as native WM_TIMER. */
            tkui_sdl_app_gif_frame(node, now, NULL, 0);
        }
    }
}
