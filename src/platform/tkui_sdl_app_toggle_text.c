/** @file tkui_sdl_app_toggle_text.c @brief SDL ToggleSwitch: general layout and CPU drawing. */
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_sprite_internal.h"
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_raster_marks.h>

/**
 * @brief Selects the current/pending caption without changing ownership.
 * @param caption Live caption entry of UI thread; not NULL.
 * @return Borrowed view until transaction is completed or owner is removed.
 */
static tkui_caption_view *toggle_view(tkui_sdl_app_button *caption)
{
    return caption->pending_view ? caption->pending_view : caption->view;
}

/**
 * @brief Measures the header and both captions with a single font snapshot.
 * @param button Borrowed owner header/Off/On; not NULL.
 * @param widths Mandatory output of three widths in pixels: header, Off, On.
 * @param height Mandatory output of full maximum height of three caption fonts.
 * @return OK or first error; geometry and visible text remain unchanged.
 */
static tkui_status toggle_measure_captions(tkui_sdl_app_button *button, int widths[3], int *height)
{
    tkui_sdl_app_button *captions[] = { button,
                                        button->toggle_content[0],
                                        button->toggle_content[1] };
    int index;
    *height = 0;
    for (index = 0; index < 3; ++index)
    {
        int measured_height;
        tkui_status status = tkui_caption_view_measure(
            toggle_view(captions[index]), &widths[index], &measured_height);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (measured_height > *height)
        {
            *height = measured_height;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Reserves both caption width and natural height regardless of on/off.
 * @param widget Live ToggleSwitch UI thread; not NULL, borrowed.
 * @param width Internal width is either -1, ignored for a single row.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without padding in pixels.
 * @param context Borrowed own header caption; not NULL.
 * @return OK or text error without model/geometry change.
 */
tkui_status tkui_sdl_app_toggle_measure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    tkui_sdl_app_button *button = (tkui_sdl_app_button *)context;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    int widths[3], height, natural, minimum;
    tkui_status status = toggle_measure_captions(button, widths, &height);
    (void)width;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (vertical)
    {
        minimum = tkui_sdl_app_px(
            window, TKUI_CORE_TOGGLE_TRACK_HEIGHT + 2 * TKUI_CORE_TOGGLE_FOCUS_MARGIN);
        natural = height > minimum ? height : minimum;
        if (*tkui_label_model_text(button->model))
        {
            natural = tkui_layout_extent_add(
                natural,
                tkui_layout_extent_add(height,
                                       tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_HEADER_GAP)));
        }
    }
    else
    {
        int content_width = widths[1] > widths[2] ? widths[1] : widths[2];
        natural = tkui_sdl_app_px(window,
                                  TKUI_CORE_TOGGLE_TRACK_WIDTH + 2 * TKUI_CORE_TOGGLE_FOCUS_MARGIN);
        if (content_width > 0)
        {
            natural = tkui_layout_extent_add(
                natural,
                tkui_layout_extent_add(content_width,
                                       tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_CONTENT_GAP)));
        }
        if (natural < widths[0])
        {
            natural = widths[0];
        }
    }
    *extent = natural;
    return TKUI_OK;
}

/**
 * @brief Prepares all three captions and the general physical geometry before committing the transaction.
 * @param window Live window scale; not NULL, borrowed.
 * @param node Hosted ToggleSwitch; not NULL, borrowed.
 * @return OK or first error without replacing committed geometry with pending resources.
 */
tkui_status tkui_sdl_app_toggle_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_button *button = node->button;
    tkui_toggle_layout_input input = { 0 };
    tkui_toggle_placement placement;
    int widths[3], index;
    tkui_status status = toggle_measure_captions(button, widths, &input.font_height);
    if (status != TKUI_OK)
    {
        return status;
    }
    input.bounds = node->state.layout_bounds;
    input.padding = tkui_sdl_app_px(window,
                                    node->state.style.override_mask & TKUI_STYLE_PADDING
                                        ? node->state.style.padding
                                        : node->state.layout.padding);
    input.track_width = tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_TRACK_WIDTH);
    input.track_height = tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_TRACK_HEIGHT);
    input.thumb_inset = tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_THUMB_INSET);
    input.focus_margin = tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_FOCUS_MARGIN);
    input.content_gap = tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_CONTENT_GAP);
    input.header_gap = tkui_sdl_app_px(window, TKUI_CORE_TOGGLE_HEADER_GAP);
    input.has_header = *tkui_label_model_text(button->model) != 0;
    input.has_content = *tkui_label_model_text(button->toggle_content[0]->model) != 0 ||
                        *tkui_label_model_text(button->toggle_content[1]->model) != 0;
    input.on_amount = node->state.checked ? 255 : 0;
    if (!tkui_core_toggle_layout(&input, &placement))
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_caption_view_prepare(
        toggle_view(button), &placement.header, 0, 0, (tkui_text_alignment)node->state.text_align);
    for (index = 0; status == TKUI_OK && index < 2; ++index)
    {
        status = tkui_caption_view_prepare(toggle_view(button->toggle_content[index]),
                                           &placement.content,
                                           0,
                                           0,
                                           (tkui_text_alignment)node->state.text_align);
    }
    if (status == TKUI_OK)
    {
        if (button->pending_view)
        {
            button->pending_toggle_input = input;
        }
        else
        {
            button->toggle_input = input;
        }
    }
    return status;
}

/**
 * @brief Draws the captions, themed switch track and thumb with optional sprites, and focus glow.
 * @param surface Framebuffer with clip component and dirty; not NULL, borrowed.
 * @param window Live frame window under SDK guard; not NULL, borrowed.
 * @param node Hosted ToggleSwitch with committed resources; not NULL, borrowed.
 * @param background The parent's RGB background, already resolved with HC.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM; drawing does not allocate memory and does not call callbacks.
 */
tkui_sdl_status tkui_sdl_app_toggle_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now)
{
    tkui_app *app = node->state.app;
    tkui_toggle_layout_input input = node->button->toggle_input;
    tkui_toggle_placement placement;
    tkui_toggle_appearance appearance;
    tkui_toggle_colors colors;
    int hover = tkui_motion_sample(&node->state.hover_motion, now);
    int press = tkui_motion_sample(&node->state.press_motion, now);
    unsigned state = node->state.checked ? TKUI_SPRITE_CHECKED : TKUI_SPRITE_NORMAL;
    int radius;
    input.on_amount = tkui_motion_sample(&node->state.toggle_motion, now);
    if (!tkui_core_toggle_layout(&input, &placement))
    {
        return TKUI_SDL_PLATFORM;
    }
    appearance.theme = &app->state.effective_theme;
    appearance.style = &node->state.style;
    appearance.background = background;
    appearance.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    appearance.high_contrast = app->state.high_contrast;
    appearance.invalid = node->state.validation.invalid;
    const tkui_theme *lighting =
        appearance.enabled && !appearance.high_contrast &&
                appearance.theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC
            ? appearance.theme
            : NULL;
    if (!appearance.enabled)
    {
        state |= TKUI_SPRITE_DISABLED;
    }
    colors = tkui_core_toggle_colors(&appearance, input.on_amount, hover, press);
    radius = (placement.track.bottom - placement.track.top) / 2;
    if (!appearance.high_contrast && (node->state.style.override_mask & TKUI_STYLE_RADIUS))
    {
        int requested = tkui_sdl_app_px(window, node->state.style.radius);
        if (radius > requested)
        {
            radius = requested;
        }
    }
    if (placement.track.right > placement.track.left &&
        placement.track.bottom > placement.track.top &&
        !tkui_sdl_app_sprite_draw(surface,
                                  window,
                                  node,
                                  &placement.track,
                                  TKUI_SPRITE_TRACK,
                                  state,
                                  (unsigned)hover,
                                  (unsigned)press) &&
        !tkui_raster_theme_box(surface,
                               &placement.track,
                               colors.fill,
                               colors.border,
                               radius,
                               lighting,
                               tkui_sdl_app_px(window, 4),
                               TKUI_RELIEF_INSET))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (placement.thumb.right > placement.thumb.left &&
        placement.thumb.bottom > placement.thumb.top &&
        !tkui_sdl_app_sprite_draw(surface,
                                  window,
                                  node,
                                  &placement.thumb,
                                  TKUI_SPRITE_THUMB,
                                  state,
                                  (unsigned)hover,
                                  (unsigned)press) &&
        !(lighting
              ? tkui_raster_theme_box(surface,
                                      &placement.thumb,
                                      colors.thumb,
                                      colors.thumb_border,
                                      (placement.thumb.bottom - placement.thumb.top) / 2,
                                      lighting,
                                      tkui_sdl_app_px(window, 3),
                                      TKUI_RELIEF_RAISED - press)
              : tkui_raster_circle(surface, &placement.thumb, colors.thumb, colors.thumb_border)))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (appearance.enabled && window->input.focused == node->state.id &&
        placement.focus.right > placement.focus.left &&
        placement.focus.bottom > placement.focus.top &&
        !tkui_raster_focus(surface,
                           &placement.focus,
                           radius + input.focus_margin,
                           window->size.display_scale,
                           appearance.theme,
                           background,
                           appearance.high_contrast))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (tkui_caption_view_draw(node->button->view, surface, colors.text) != TKUI_OK ||
        tkui_caption_view_draw(node->button->toggle_content[node->state.checked != 0]->view,
                               surface,
                               colors.text) != TKUI_OK)
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}
