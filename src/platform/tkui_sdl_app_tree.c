/** @file tkui_sdl_app_tree.c @brief Resources and transactions of the public UTF-8 SDL TreeView. */
#include "tkui_sdl_app_tree_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_hit.h>
#include <SDL3/SDL.h>
#include <string.h>

/**
 * @brief Creates a snapshot of the current model with a clear theme, style and scale.
 * @param node Live TreeView with its own model, not NULL.
 * @param theme A resolved topic, not NULL; borrowed until returned.
 * @param style A verified style, not NULL; borrowed until returned.
 * @param scale Positive window scale up to 512 inclusive.
 * @param high_contrast A non-zero value selects system colors.
 * @param result Required possessive output; NULL on error, destroy required.
 * @return OK or text/memory/geometry error; committed is not changed.
 */
static tkui_status tree_snapshot(tkui_widget *node,
                                 const tkui_theme *theme,
                                 const tkui_style *style,
                                 float scale,
                                 int high_contrast,
                                 tkui_sdl_tree_view **result)
{
    tkui_sdl_tree_view_options options;
    tkui_list_layout metrics;
    tkui_status status;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    memset(&options, 0, sizeof(options));
    options.theme = theme;
    options.style = style;
    options.scale = scale;
    options.high_contrast = high_contrast;
    options.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    options.animate = node->state.app->state.animate_controls;
    options.path = path && *path ? path : NULL;
    options.alignment = (tkui_text_alignment)node->state.text_align;
    options.empty_text = node->text;
    options.row_height = node->state.tree_view.row_height;
    options.indentation = node->state.tree_view.indentation;
    options.checkboxes = node->state.tree_view.checkboxes;
    options.selection_mode = node->state.tree_view.selection_mode;
    options.current = node->state.tree_view.current;
    options.scroll_x = node->state.tree_view.left;
    options.width = 160;
    options.height = 120;
    if (node->tree->view && tkui_sdl_tree_view_metrics(node->tree->view, &metrics) == TKUI_OK)
    {
        options.scroll_y = (int64_t)node->state.tree_view.top * metrics.row_height;
    }
    if (node->state.layout_placed)
    {
        const tkui_core_rect *bounds = &node->state.layout_bounds;
        options.x = bounds->left;
        options.y = bounds->top;
        options.width = bounds->right - bounds->left;
        options.height = bounds->bottom - bounds->top;
        /* A null layout preserves the resource; a common clip excludes it from drawing. */
        if (options.width < 1)
        {
            options.width = 1;
        }
        if (options.height < 1)
        {
            options.height = 1;
        }
    }
    status = tkui_sdl_tree_view_create(&node->tree->model, &options, result);
    if (status == TKUI_OK)
    {
        tkui_sdl_tree_view_copy_motion(*result, node->tree->view);
    }
    return status;
}

/**
 * @brief Releases all the tree's own resources without calling the borrowed data.
 * @param tree The ownership passed on success is either NULL; on failure remains valid.
 * @return OK or session stop error; if the session fails, resources are saved for retry.
 */
tkui_status tkui_sdl_app_tree_destroy(tkui_sdl_tree_resources *tree)
{
    if (tree)
    {
        tkui_status status = tkui_sdl_edit_session_destroy(tree->search_session);
        if (status != TKUI_OK)
        {
            return status;
        }
        tkui_sdl_tree_view_destroy(tree->pending);
        tkui_sdl_tree_view_destroy(tree->view);
        tkui_sdl_tree_view_destroy(tree->batch_view);
        tkui_free(tree->batch_selection);
        tkui_free(tree->edit_original);
        tkui_free(tree->semantic_items);
        tkui_core_tree_projection_dispose(&tree->projection);
        tkui_core_tree_model_dispose(&tree->model);
        tkui_free(tree);
    }
    return TKUI_OK;
}

/**
 * @brief Saves the drawing for the time of the package, leaving a separate snapshot for mutations and hit test.
 * @param node Live TreeView UI thread under SDK guard, not NULL; batch_view equals NULL.
 * @return OK or error; failure preserves the original view and model.
 */
tkui_status tkui_sdl_app_tree_freeze(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_sdl_tree_view *candidate = NULL;
    tkui_status status = tree_snapshot(node,
                                       &node->state.app->state.effective_theme,
                                       &node->state.style,
                                       window->size.display_scale,
                                       node->state.app->state.high_contrast,
                                       &candidate);
    if (status == TKUI_OK)
    {
        node->tree->batch_view = node->tree->view;
        node->tree->view = candidate;
    }
    return status;
}

/**
 * @brief Creates a topic candidate and saves it before the general commit/rollback window.
 * @param node Live TreeView, not NULL; resources may be missing at creation.
 * @param theme Borrowed theme, not NULL; copied on success.
 * @param scale The window scale (0.512].
 * @param high_contrast A non-zero value selects the system palette.
 * @return OK or error; the previous commit remains valid.
 */
tkui_status tkui_sdl_app_tree_stage(tkui_widget *node,
                                    const tkui_theme *theme,
                                    float scale,
                                    int high_contrast)
{
    tkui_sdl_tree_view *candidate = NULL;
    tkui_status status;
    if (!node->tree)
    {
        node->tree = (tkui_sdl_tree_resources *)tkui_alloc(sizeof(*node->tree));
        if (!node->tree)
        {
            return TKUI_ERROR_MEMORY;
        }
        tkui_core_tree_model_init(&node->tree->model);
    }
    status = tree_snapshot(node, theme, &node->state.style, scale, high_contrast, &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_tree_view_destroy(node->tree->pending);
        node->tree->pending = candidate;
        node->tree->theme = *theme;
        node->tree->style = node->state.style;
        node->tree->scale = scale;
        node->tree->high_contrast = high_contrast;
        node->tree->staged = 1;
    }
    return status;
}

/**
 * @brief Conciliates the geometry of the prepared or committed image with the layout.
 * @param window A live owner of the scale, not NULL.
 * @param node A TreeView hosted with resources, not NULL.
 * @return OK or error; previous snapshot is saved on failure.
 */
tkui_status tkui_sdl_app_tree_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_tree_resources *tree = node->tree;
    tkui_sdl_tree_view *candidate = NULL;
    tkui_status status =
        tree_snapshot(node,
                      tree->staged ? &tree->theme : &node->state.app->state.effective_theme,
                      tree->staged ? &tree->style : &node->state.style,
                      tree->staged ? tree->scale : window->size.display_scale,
                      tree->staged ? tree->high_contrast : node->state.app->state.high_contrast,
                      &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_tree_view **target = tree->staged ? &tree->pending : &tree->view;
        tkui_sdl_tree_view_destroy(*target);
        *target = candidate;
        if (!tree->staged)
        {
            tkui_sdl_tree_view_position(
                candidate, &node->state.tree_view.top, &node->state.tree_view.left);
        }
    }
    return status;
}

/**
 * @brief Completes the resource transaction and publishes the actual scroll.
 * @param node A live node, not NULL; no tree is allowed.
 * @param commit A non-zero value publishes pending, zero discards.
 * @return Nothing is returned; no memory is allocated, no events are called.
 */
void tkui_sdl_app_tree_finish(tkui_widget *node, int commit)
{
    tkui_sdl_tree_resources *tree = node->tree;
    if (tree)
    {
        if (commit && tree->pending)
        {
            tkui_sdl_tree_view_destroy(tree->view);
            tree->view = tree->pending;
            tkui_sdl_tree_view_position(
                tree->view, &node->state.tree_view.top, &node->state.tree_view.left);
        }
        else
        {
            tkui_sdl_tree_view_destroy(tree->pending);
        }
        tree->pending = NULL;
        tree->staged = 0;
    }
}

/**
 * @brief Returns the natural size of the tree with DIP scaling.
 * @param node Live TreeView, not NULL.
 * @param width Available width or -1; not used.
 * @param vertical A non-zero value requests height.
 * @param extent Required output of physical pixels.
 * @param context Unused. May be NULL.
 * @return OK; model and pictures do not change.
 */
tkui_status tkui_sdl_app_tree_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    (void)width;
    (void)context;
    *extent = tkui_sdl_app_px(window, vertical ? 120 : 160);
    return TKUI_OK;
}

/**
 * @brief Conciliates hover/press of permanent IDs and the nearest awakening of a common SDL loop.
 * @param node TreeView UI thread until deferred release, not NULL.
 * @param now SDL monotonous milliseconds; transitions use the younger word.
 * @param deadline Optional minimum time input/output, UINT64_MAX no time.
 * @param reset A non-zero value immediately ends visual transitions.
 * @return 1 for active transitions, otherwise 0; no allocations and user events.
 */
int tkui_sdl_app_tree_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    tkui_sdl_tree_resources *tree = node->tree;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int available, active;
    if (!tree || !tree->view)
    {
        return 0;
    }
    available = !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    node->state.tree_view.hover = -1;
    if (available && node->state.hover && window->input.pointer_valid)
    {
        int32_t x, y;
        tkui_tree_hit_part part;
        if (tkui_core_point_to_pixels(window->input.pointer_x,
                                      window->input.pointer_y,
                                      window->size.width,
                                      window->size.height,
                                      window->size.pixel_width,
                                      window->size.pixel_height,
                                      &x,
                                      &y))
        {
            node->state.tree_view.hover = tkui_sdl_tree_view_hit(tree->view, x, y, &part);
        }
    }
    if (!available || !node->state.pressed || window->input.captured != node->state.id ||
        !tkui_core_tree_model_item(&tree->model, node->state.tree_view.pressed))
    {
        node->state.tree_view.pressed = -1;
        node->state.tree_view.pressed_part = TKUI_TREE_HIT_NONE;
        node->state.tree_view.pressed_double = 0;
    }
    tkui_sdl_tree_view_state(tree->view,
                             available,
                             !reset && !node->state.tree_view.update_depth &&
                                 node->state.app->state.animate_controls);
    active = tkui_sdl_tree_view_tick(
        tree->view, node->state.tree_view.hover, node->state.tree_view.pressed, (uint32_t)now);
    if (active || tree->motion_active || reset)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    tree->motion_active = active;
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return active;
}
