/** @file tkui_sdl_app_slider_draw.c @brief Common CPU geometry, palette and caption SDL Slider. */
#include "tkui_sdl_app_slider_internal.h"
#include "tkui_sdl_app_sprite_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_raster_marks.h>

/**
 * @brief Draws the lines of a single mark along the common axis without changing the text and state.
 * @param surface Borrowed framebuffer, already cut off bounds Slider; not NULL.
 * @param window Borrowed scale owner; not NULL.
 * @param node Borrowed placed Slider; not NULL.
 * @param metrics Prepared common geometry; not NULL.
 * @param value The value of the visible mark in the inclusive range.
 * @param color The allowed RGB color of the intersections.
 * @return Returns nothing; only the selected sides in the current clip are drawn.
 */
static void slider_tick(tkui_raster_surface *surface,
                        const tkui_window *window,
                        const tkui_widget *node,
                        const tkui_slider_placement *metrics,
                        int value,
                        tkui_color color)
{
    int span = metrics->axis_end - metrics->axis_start;
    int offset =
        tkui_core_progress_value_pixels(node->state.minimum, node->state.maximum, value, span);
    int thickness = tkui_sdl_app_px(window, 1), side, position;
    if (node->state.slider.reversed)
    {
        offset = span - offset;
    }
    position = metrics->vertical ? metrics->axis_end - offset : metrics->axis_start + offset;
    for (side = 0; side < 2; ++side)
    {
        tkui_core_rect tick;
        int edge;
        if (!(node->state.slider.tick_placement &
              (side ? TKUI_SLIDER_TICKS_AFTER : TKUI_SLIDER_TICKS_BEFORE)))
        {
            continue;
        }
        if (metrics->vertical)
        {
            edge = side ? metrics->knob.right + metrics->tick_gap
                        : metrics->knob.left - metrics->tick_gap;
            tick.left = side ? edge : edge - metrics->tick_length;
            tick.right = tick.left + metrics->tick_length;
            tick.top = position - thickness / 2;
            tick.bottom = tick.top + thickness;
        }
        else
        {
            edge = side ? metrics->knob.bottom + metrics->tick_gap
                        : metrics->knob.top - metrics->tick_gap;
            tick.top = side ? edge : edge - metrics->tick_length;
            tick.bottom = tick.top + metrics->tick_length;
            tick.left = position - thickness / 2;
            tick.right = tick.left + thickness;
        }
        tkui_raster_box(surface, &tick, color, color, thickness / 2);
    }
}

/**
 * @brief Limits the number of regular lines by the physical pixel density.
 * @param surface Borrowed framebuffer from clip Slider; not NULL.
 * @param window Borrowed scale owner; not NULL.
 * @param node Borrowed Slider; not NULL.
 * @param metrics Prepared common geometry; not NULL.
 * @param color The allowed RGB color of the intersections.
 * @return Returns nothing; custom borders are drawn all, regular includes both borders.
 */
static void slider_ticks(tkui_raster_surface *surface,
                         const tkui_window *window,
                         const tkui_widget *node,
                         const tkui_slider_placement *metrics,
                         tkui_color color)
{
    const tkui_slider_model *model = &node->state.slider.ticks;
    if (node->state.slider.tick_placement == TKUI_SLIDER_TICKS_NONE)
    {
        return;
    }
    if (model->count)
    {
        int first, end;
        tkui_core_slider_model_bounds(
            model, node->state.minimum, node->state.maximum, &first, &end);
        while (first < end)
        {
            slider_tick(surface, window, node, metrics, model->ticks[first].value, color);
            ++first;
        }
    }
    else if (node->state.slider.tick_interval > 0)
    {
        uint64_t range = (uint64_t)((int64_t)node->state.maximum - node->state.minimum);
        uint64_t interval = (unsigned)node->state.slider.tick_interval;
        uint64_t steps = range / interval;
        uint64_t limit = (unsigned)(metrics->axis_end - metrics->axis_start) / 3U + 1U;
        uint64_t stride = steps / limit + (steps % limit != 0), index = 0;
        if (!stride)
        {
            stride = 1;
        }
        for (;;)
        {
            int value = (int)((int64_t)node->state.minimum + (int64_t)(index * interval));
            slider_tick(surface, window, node, metrics, value, color);
            if (steps - index < stride)
            {
                break;
            }
            index += stride;
        }
        if (range != index * interval)
        {
            slider_tick(surface, window, node, metrics, node->state.maximum, color);
        }
    }
}

/**
 * @brief Draws optional slider sprites, captions, and current hover, press, and focus feedback.
 * @param surface Borrowed framebuffer from clip Slider; not NULL.
 * @param window Borrowed owner of zoom and focus; not NULL.
 * @param node A hosted Slider with ready resources; not NULL. The active fill fits inside the track outline.
 * @param background The actual RGB background of the element.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM with incorrect geometry/resources; no public events.
 */
tkui_sdl_status tkui_sdl_app_slider_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now)
{
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    tkui_slider_appearance appearance;
    tkui_slider_colors colors;
    tkui_slider_tick_colors ticks;
    tkui_slider_layout_input input;
    tkui_slider_placement metrics;
    tkui_core_rect active;
    int hover = tkui_motion_sample(&node->state.hover_motion, now);
    int press = tkui_motion_sample(&node->state.press_motion, now);
    unsigned state;
    int radius, thickness;
    appearance.theme = theme;
    appearance.style = &node->state.style;
    appearance.background = background;
    appearance.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    appearance.high_contrast = node->state.app->state.high_contrast;
    appearance.invalid = node->state.validation.invalid;
    const tkui_theme *lighting = !appearance.high_contrast && appearance.enabled ? theme : NULL;
    state = appearance.enabled ? TKUI_SPRITE_NORMAL : TKUI_SPRITE_DISABLED;
    tkui_sdl_app_slider_layout_input(window, node, 0, &input);
    if (!tkui_core_slider_layout(&input, &metrics))
    {
        return TKUI_SDL_PLATFORM;
    }
    colors = tkui_core_slider_colors(&appearance, hover, press);
    ticks = tkui_core_slider_tick_colors(&appearance, 0);
    if (!tkui_sdl_app_sprite_parent_body(node) &&
        !tkui_raster_box(surface, &node->state.layout_bounds, background, background, 0))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (metrics.diameter > 0)
    {
        active = metrics.track;
        thickness = metrics.vertical ? active.right - active.left : active.bottom - active.top;
        if (metrics.vertical)
        {
            if (node->state.slider.reversed)
            {
                active.bottom = metrics.center;
            }
            else
            {
                active.top = metrics.center;
            }
        }
        else if (node->state.slider.reversed)
        {
            active.left = metrics.center;
        }
        else
        {
            active.right = metrics.center;
        }
        radius = metrics.diameter / 2;
        if (node->state.style.override_mask & TKUI_STYLE_RADIUS)
        {
            int requested = tkui_sdl_app_px(window, node->state.style.radius);
            radius = requested < radius ? requested : radius;
        }
        /* Full captions may leave the zero axis; empty shapes are not passed to raster_box. */
        if (metrics.track.right > metrics.track.left && metrics.track.bottom > metrics.track.top &&
            !tkui_sdl_app_sprite_draw(surface,
                                      window,
                                      node,
                                      &metrics.track,
                                      TKUI_SPRITE_TRACK,
                                      state,
                                      (unsigned)hover,
                                      (unsigned)press) &&
            !tkui_raster_theme_box(surface,
                                   &metrics.track,
                                   colors.track,
                                   colors.track_border,
                                   thickness / 2,
                                   lighting,
                                   tkui_sdl_app_px(window, 3),
                                   TKUI_RELIEF_INSET))
        {
            return TKUI_SDL_PLATFORM;
        }
        if (active.right > active.left && active.bottom > active.top &&
            !tkui_sdl_app_sprite_draw(surface,
                                      window,
                                      node,
                                      &active,
                                      TKUI_SPRITE_FILL,
                                      state,
                                      (unsigned)hover,
                                      (unsigned)press))
        {
            int track_length = metrics.vertical ? metrics.track.bottom - metrics.track.top
                                                : metrics.track.right - metrics.track.left;
            int active_radius = tkui_raster_internal_track_interior(
                &active,
                &metrics.track,
                tkui_raster_internal_min(thickness, track_length) / 2,
                metrics.vertical);
            if (active.right > active.left && active.bottom > active.top &&
                !tkui_raster_box(surface, &active, colors.active, colors.active, active_radius))
            {
                return TKUI_SDL_PLATFORM;
            }
        }
        if (!tkui_sdl_app_sprite_draw(surface,
                                      window,
                                      node,
                                      &metrics.knob,
                                      TKUI_SPRITE_THUMB,
                                      state,
                                      (unsigned)hover,
                                      (unsigned)press) &&
            !tkui_raster_theme_box(surface,
                                   &metrics.knob,
                                   colors.knob,
                                   colors.knob_border,
                                   radius,
                                   lighting,
                                   tkui_sdl_app_px(window, 4),
                                   TKUI_RELIEF_RAISED - press))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    slider_ticks(surface, window, node, &metrics, ticks.tick);
    if (tkui_slider_view_draw(node->slider->view,
                              surface,
                              &appearance,
                              input.value,
                              tkui_sdl_app_px(window, 2),
                              tkui_sdl_app_px(window, 3)) != TKUI_OK)
    {
        return TKUI_SDL_PLATFORM;
    }
    if (appearance.enabled && window->input.focused == node->state.id)
    {
        tkui_core_rect focus = node->state.layout_bounds;
        int inset = tkui_sdl_app_px(window, 2);
        int width = focus.right - focus.left, height = focus.bottom - focus.top;
        if (width > 2 * inset && height > 2 * inset)
        {
            focus.left += inset;
            focus.right -= inset;
            focus.top += inset;
            focus.bottom -= inset;
            radius = tkui_sdl_app_px(window, theme->radius);
            if (!tkui_raster_focus(surface,
                                   &focus,
                                   radius,
                                   window->size.display_scale,
                                   theme,
                                   background,
                                   appearance.high_contrast))
            {
                return TKUI_SDL_PLATFORM;
            }
        }
    }
    return TKUI_SDL_OK;
}
