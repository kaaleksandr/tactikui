/** @file tkui_sdl_app_slider_text.c @brief Paired transactions of public SDL Slider fonts and captions. */
#include "tkui_sdl_app_slider_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <SDL3/SDL.h>
#include <string.h>

/**
 * @brief Discards independent font/views before re-staging.
 * @param slider Borrowing owner or NULL.
 * @return Returns nothing; the committed pair remains ready to draw.
 */
static void slider_discard(tkui_sdl_app_slider *slider)
{
    if (slider)
    {
        tkui_slider_view_destroy(slider->pending_view);
        tkui_text_font_destroy(slider->pending_font);
        slider->pending_view = NULL;
        slider->pending_font = NULL;
    }
}

/**
 * @brief Removes all derivative captions and fonts without a common model.
 * @param slider Ownership to be transferred or NULL.
 * @return Returns nothing; no user callbacks.
 */
void tkui_sdl_app_slider_destroy(tkui_sdl_app_slider *slider)
{
    if (slider)
    {
        slider_discard(slider);
        tkui_slider_view_destroy(slider->view);
        tkui_text_font_destroy(slider->font);
        tkui_free(slider->path);
        tkui_free(slider);
    }
}

/**
 * @brief Prepares an independent pair with the current interpolation model and the new physical font.
 * @param node Borrowed Slider under SDK/lifetime guard; not NULL.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param scale Positive content scale window, em 1..512 px.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @return OK or error; committed resources are retained, partial pending is released.
 */
tkui_status tkui_sdl_app_slider_stage(tkui_widget *node,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast)
{
    tkui_sdl_app_slider *slider = node->slider;
    tkui_status status;
    slider_discard(slider);
    status = tkui_sdl_app_font_open(node->state.app->font_cache,
                                    theme,
                                    style,
                                    scale,
                                    high_contrast,
                                    slider->path,
                                    0,
                                    &slider->pending_font);
    if (status == TKUI_OK)
    {
        status = tkui_slider_view_create(&node->state.slider.ticks,
                                         node->state.minimum,
                                         node->state.maximum,
                                         slider->pending_font,
                                         &slider->pending_view);
    }
    if (status != TKUI_OK)
    {
        slider_discard(slider);
    }
    return status;
}

/**
 * @brief Publishes both parts of the prepared resource in one step.
 * @param node Borrowed node with or without Slider resource; not NULL.
 * @param commit A non-zero value confirms the test layout, a zero cancels it.
 * @return Returns nothing; custom models and fonts are released in the correct order.
 */
void tkui_sdl_app_slider_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_slider *slider = node->slider;
    if (!slider)
    {
        return;
    }
    if (commit && slider->pending_view)
    {
        tkui_slider_view_destroy(slider->view);
        tkui_text_font_destroy(slider->font);
        slider->view = slider->pending_view;
        slider->font = slider->pending_font;
        slider->pending_view = NULL;
        slider->pending_font = NULL;
    }
    else if (!commit)
    {
        slider_discard(slider);
    }
}

/**
 * @brief Creates the new node's derivative resources without publishing to the tree.
 * @param node New Slider UI thread; not NULL, cleanup belongs to the factory.
 * @param scale Positive content scale window.
 * @return OK or error; even partial resource is available via node->slider for cleanup.
 */
tkui_status tkui_sdl_app_slider_create(tkui_widget *node, float scale)
{
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_status status;
    node->slider = (tkui_sdl_app_slider *)tkui_alloc(sizeof(*node->slider));
    if (!node->slider)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (path && *path)
    {
        size_t bytes = strlen(path);
        node->slider->path = (char *)tkui_alloc(bytes + 1);
        if (!node->slider->path)
        {
            return TKUI_ERROR_MEMORY;
        }
        memcpy(node->slider->path, path, bytes + 1);
    }
    status = tkui_sdl_app_slider_stage(node,
                                       &node->state.app->state.effective_theme,
                                       &node->state.style,
                                       scale,
                                       node->state.app->state.high_contrast);
    if (status == TKUI_OK)
    {
        tkui_sdl_app_slider_finish(node, 1);
    }
    return status;
}

/**
 * @brief Collects the common geometry with the visible non-empty caption metrics.
 * @param window Borrowed scale owner; not NULL.
 * @param node Borrowed Slider; not NULL.
 * @param pending A non-zero value selects a pending view if it exists.
 * @param input Obligation to output physical sizes without possession.
 * @return Returns nothing; font caches and current geometry are not changed.
 */
void tkui_sdl_app_slider_layout_input(const tkui_window *window,
                                      const tkui_widget *node,
                                      int pending,
                                      tkui_slider_layout_input *input)
{
    tkui_slider_view *view =
        pending && node->slider->pending_view ? node->slider->pending_view : node->slider->view;
    int first, end;
    memset(input, 0, sizeof(*input));
    input->bounds = node->state.layout_bounds;
    input->minimum = node->state.minimum;
    input->maximum = node->state.maximum;
    input->value = node->state.slider.dragging ? node->state.slider.position : node->state.value;
    input->vertical = node->state.slider.orientation == TKUI_VERTICAL;
    input->reversed = node->state.slider.reversed;
    input->tick_placement = node->state.slider.tick_placement;
    tkui_core_slider_model_bounds(
        &node->state.slider.ticks, input->minimum, input->maximum, &first, &end);
    input->ticks_visible =
        node->state.slider.ticks.count ? end > first : node->state.slider.tick_interval > 0;
    if (input->tick_placement != TKUI_SLIDER_TICKS_NONE)
    {
        tkui_slider_view_metrics(
            view, &input->label_width, &input->font_height, &input->label_count);
        if (input->label_count && !input->vertical)
        {
            input->label_width += tkui_sdl_app_px(window, 2);
        }
    }
    input->padding = tkui_sdl_app_px(window,
                                     node->state.style.override_mask & TKUI_STYLE_PADDING
                                         ? node->state.style.padding
                                         : node->state.layout.padding);
    input->diameter = tkui_sdl_app_px(window, 20);
    input->thickness = tkui_sdl_app_px(window, 4);
    input->tick_gap = tkui_sdl_app_px(window, 3);
    input->tick_length = tkui_sdl_app_px(window, 5);
    input->label_gap = tkui_sdl_app_px(window, 4);
    input->preferred_axis = tkui_sdl_app_px(window, 160);
    input->preferred_lane =
        tkui_sdl_app_px(window, node->state.app->state.effective_theme.control_height);
    input->preferred_tick_reserve = tkui_sdl_app_px(window, 8);
    input->label_spacing = tkui_sdl_app_px(window, 2);
}

/**
 * @brief Measures the natural size of the common core and excludes the external padding layout.
 * @param node Live Slider UI thread; not NULL.
 * @param width Available internal width either -1; not used by single-line measurement.
 * @param vertical Zero selects width, one selects height.
 * @param extent Required output of physical pixels without external padding.
 * @param context Unused. May be NULL.
 * @return OK or FORMAT for incorrect physical dimensions; states do not change.
 */
tkui_status tkui_sdl_app_slider_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_slider_layout_input input;
    int natural_width, natural_height, natural;
    (void)width;
    (void)context;
    tkui_sdl_app_slider_layout_input(window, node, 1, &input);
    if (!tkui_core_slider_measure(&input, &natural_width, &natural_height))
    {
        return TKUI_ERROR_FORMAT;
    }
    natural = vertical ? natural_height : natural_width;
    *extent = natural > 2LL * input.padding ? natural - 2 * input.padding : 0;
    return TKUI_OK;
}

/**
 * @brief Prepares current or pending captions after the general layout.
 * @param window Borrowed live window; not NULL.
 * @param node Borrowed placed Slider; not NULL.
 * @return OK or error with previous ready set on failure.
 */
tkui_status tkui_sdl_app_slider_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_slider_layout_input input;
    tkui_sdl_app_slider_layout_input(window, node, 1, &input);
    return tkui_slider_view_prepare(node->slider->pending_view ? node->slider->pending_view
                                                               : node->slider->view,
                                    &input,
                                    tkui_sdl_app_px(window, 2));
}

/**
 * @brief Publishes candidate properties via a common atomic text transaction.
 * @param node Live Slider under SDK/lifetime guard; not NULL, caller rolls back properties on failure.
 * @return OK or error saving the committed drawing; update-package postpones the commit.
 */
tkui_status tkui_sdl_app_slider_publish(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_status status;
    if (window->state.update_depth)
    {
        status = tkui_sdl_app_slider_stage(node,
                                           &node->state.app->state.effective_theme,
                                           &node->state.style,
                                           window->size.display_scale,
                                           node->state.app->state.high_contrast);
        /* In the update package the drawing is postponed: the new current is placed once at end_update. */
        tkui_sdl_app_slider_finish(node, status == TKUI_OK);
        if (status == TKUI_OK)
        {
            window->state.layout_pending = 1;
        }
    }
    else
    {
        status = tkui_sdl_app_text_relayout_atomic(window);
    }
    if (status == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    return status;
}
