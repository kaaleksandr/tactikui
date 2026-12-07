/** @file tkui_sdl_app_spinner_draw.c @brief A public SDL ring without OS or font resources. */
#include "tkui_sdl_app_spinner_internal.h"
#include <tactik/core/tkui_raster_arc.h>

/**
 * @brief Returns the same natural size of both sides of a circle indicator.
 * @param node Live ProgressSpinner with owner window; not NULL, resources are borrowed.
 * @param width Available width or -1; not used.
 * @param vertical Zero for width, one for height; does not change diameter.
 * @param extent Required output of physical pixels without external padding.
 * @param context Unused. May be NULL.
 * @return OK; diameter corresponds to native 40 DIP and is not dependent on caption/font.
 */
tkui_status tkui_sdl_app_spinner_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    (void)width;
    (void)vertical;
    (void)context;
    *extent = tkui_sdl_app_px(window, 40);
    return TKUI_OK;
}

/**
 * @brief Match DPI, numeric range and saved phase to common geometry/colors/arc.
 * @param surface Borrowed framebuffer with active clip; not NULL.
 * @param window Borrowed live window scale; not NULL.
 * @param node Hosted ProgressSpinner UI thread; not NULL, under SDK guard.
 * @param background The allowed actual background color RGB.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM; diameter less than three pixels only preserves the background.
 */
tkui_sdl_status tkui_sdl_app_spinner_draw(tkui_raster_surface *surface,
                                          tkui_window *window,
                                          tkui_widget *node,
                                          tkui_color background,
                                          uint32_t now)
{
    tkui_spinner_layout_input input = { 0 };
    tkui_spinner_placement placement;
    tkui_spinner_colors colors =
        tkui_core_spinner_colors(&node->state.app->state.effective_theme,
                                 &node->state.style,
                                 background,
                                 node->state.app->state.high_contrast,
                                 tkui_core_tree_enabled(&tkui_sdl_app_tree, node));
    if (node->state.validation.invalid && !node->state.app->state.high_contrast &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, node))
    {
        const tkui_theme *theme = &node->state.app->state.effective_theme;
        /* As in native, the error uses the input surface or the explicit background of the component. */
        tkui_color error_surface = node->state.style.override_mask & TKUI_STYLE_BACKGROUND
                                       ? node->state.style.background
                                       : theme->surface;
        colors.track = tkui_core_validation_border_color(theme->error, error_surface, 0);
    }
    input.bounds = node->state.layout_bounds;
    input.padding = tkui_sdl_app_px(window,
                                    node->state.style.override_mask & TKUI_STYLE_PADDING
                                        ? node->state.style.padding
                                        : node->state.layout.padding);
    input.stroke = tkui_sdl_app_px(window, node->state.progress.stroke_width);
    input.minimum = node->state.minimum;
    input.maximum = node->state.maximum;
    input.value = node->state.value;
    input.indeterminate = node->state.progress.mode == TKUI_PROGRESS_INDETERMINATE;
    input.phase = tkui_core_progress_phase(
        node->state.progress.phase, node->state.progress.started, node->activity_active, now);
    if (!tkui_core_spinner_layout(&input, &placement) ||
        !tkui_raster_box(surface, &node->state.layout_bounds, background, background, 0))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (!placement.stroke)
    {
        return TKUI_SDL_OK;
    }
    return tkui_raster_arc(surface,
                           &placement.ring,
                           placement.stroke,
                           placement.start,
                           placement.sweep,
                           colors.active,
                           colors.track)
               ? TKUI_SDL_OK
               : TKUI_SDL_PLATFORM;
}
