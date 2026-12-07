/** @file tkui_sdl_app_menu_bar.c @brief Public SDL MenuBar: ownership and atomic model change. */
#include "tkui_sdl_app_menu_bar_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_layout.h>
#include <SDL3/SDL.h>

/**
 * @brief Creates a pending snapshot of the current model and transfers the unfinished color channels.
 * @param node Live MenuBar UI thread; not NULL, owns the result.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param scale Positive end content scale window.
 * @param high_contrast A non-zero value disables custom glyph colors and overrides.
 * @return OK or error without replacing the current snapshot; existing pending returns ARGUMENT.
 */
tkui_status tkui_sdl_app_menu_bar_stage(tkui_widget *node,
                                        const tkui_theme *theme,
                                        const tkui_style *style,
                                        float scale,
                                        int high_contrast)
{
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_sdl_menu_bar_view *candidate = NULL;
    tkui_status status;
    int next, old;
    if (node->pending_menu_bar)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_sdl_menu_bar_view_create(&node->state.menu,
                                           theme,
                                           style,
                                           scale,
                                           high_contrast,
                                           path && *path ? path : NULL,
                                           0,
                                           &candidate);
    if (status != TKUI_OK)
    {
        return status;
    }
    old = 0;
    for (next = 0; node->menu_bar && next < candidate->count; ++next)
    {
        /* Append returns ascending IDs, remove retains the order of the roots: a merge pass is enough. */
        while (old < node->menu_bar->count &&
               node->menu_bar->items[old].id < candidate->items[next].id)
        {
            ++old;
        }
        if (old < node->menu_bar->count &&
            candidate->items[next].id == node->menu_bar->items[old].id)
        {
            candidate->items[next].hover_motion = node->menu_bar->items[old].hover_motion;
            candidate->items[next].press_motion = node->menu_bar->items[old].press_motion;
        }
    }
    node->pending_menu_bar = candidate;
    return TKUI_OK;
}

/**
 * @brief Completes the snapshot transaction and matches the selected persistent ID with the model.
 * @param node Borrowed from MenuBar UI thread; not NULL, no pending allowed.
 * @param commit A non-zero value publishes pending, zero only deletes pending.
 * @return Returns nothing; callbacks and SDK are not called.
 */
void tkui_sdl_app_menu_bar_finish(tkui_widget *node, int commit)
{
    if (node->pending_menu_bar)
    {
        if (commit)
        {
            tkui_sdl_menu_bar_view_destroy(node->menu_bar);
            node->menu_bar = node->pending_menu_bar;
            if (!tkui_core_menu_selectable(&node->state.menu, node->menu_current) ||
                tkui_core_menu_node_at(&node->state.menu, node->menu_current)->parent != -1)
            {
                node->menu_current = tkui_core_menu_next(&node->state.menu, -1, -1, 1);
            }
        }
        else
        {
            tkui_sdl_menu_bar_view_destroy(node->pending_menu_bar);
        }
        node->pending_menu_bar = NULL;
    }
}

/**
 * @brief Reads the snapshot physical metrics and excludes padding, which will add a general layout.
 * @param node Borrowed from the live MenuBar UI thread; not NULL.
 * @param width Available width either -1; for single row ignored.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without external padding.
 * @param context Not used, NULL is allowed.
 * @return OK; size is limited by the general layout range, no memory is allocated.
 */
tkui_status tkui_sdl_app_menu_bar_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    const tkui_sdl_menu_bar_view *view =
        node->pending_menu_bar ? node->pending_menu_bar : node->menu_bar;
    const tkui_window *window = (const tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int padding = tkui_sdl_app_px(window,
                                  node->state.style.override_mask & TKUI_STYLE_PADDING
                                      ? node->state.style.padding
                                      : node->state.layout.padding);
    int natural = vertical ? view->metrics.height : view->metrics.width;
    (void)width;
    (void)context;
    natural = natural > 2 * padding ? natural - 2 * padding : 0;
    *extent = natural < TKUI_LAYOUT_MAX_EXTENT ? natural : TKUI_LAYOUT_MAX_EXTENT;
    return TKUI_OK;
}

/**
 * @brief Prepares all text/layout with independent model and changes ownership only after success.
 * @param menu Live checked MenuBar UI thread; not NULL.
 * @param candidate Independent own model, reset on ownership transfer; NULL updates only
 * resources/layout without changing the model and borrowed rows.
 * @return OK or error; all memory failures precede the closure of the popup and the publication of the model.
 */
tkui_status tkui_sdl_app_menu_bar_publish(tkui_widget *menu, tkui_menu_model *candidate)
{
    tkui_app *app = menu->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, menu);
    tkui_menu_model previous_model = menu->state.menu;
    tkui_sdl_app_sdk_guard previous_guard;
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    previous_guard = tkui_sdl_app_sdk_enter(app);
    /* External getters are blocked by SDK guard: the unfinished model is not visible to anyone. */
    if (candidate)
    {
        menu->state.menu = *candidate;
    }
    if (window->state.update_depth)
    {
        status = tkui_sdl_app_menu_bar_stage(menu,
                                             &app->state.effective_theme,
                                             &menu->state.style,
                                             window->size.display_scale,
                                             app->state.high_contrast);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_menu_cancel_branch(window);
        }
    }
    else
    {
        status = tkui_sdl_app_text_relayout_atomic(window);
    }
    if (status == TKUI_OK)
    {
        if (candidate)
        {
            tkui_core_menu_model_init(candidate);
            tkui_core_menu_model_dispose(&previous_model);
        }
        if (window->state.update_depth)
        {
            tkui_sdl_app_menu_bar_finish(menu, 1);
            window->state.layout_pending = 1;
        }
        menu->menu_hover = menu->menu_pressed = -1;
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    else
    {
        menu->state.menu = previous_model;
        if (window->state.update_depth)
        {
            tkui_sdl_app_menu_bar_finish(menu, 0);
        }
    }
    tkui_sdl_app_sdk_leave(app, previous_guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
