/** @file tkui_sdl_picker_view.c @brief CPU-field pickers with independent UTF-8 text and font. */
#include "tkui_sdl_picker_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

/** @brief The resources live independently of the caller; appearance refers only to fields in that snapshot. */
struct tkui_sdl_picker_view
{
    tkui_theme theme;
    tkui_style style;
    tkui_picker_appearance appearance;
    tkui_label_model *model;
    tkui_caption_view *caption;
    tkui_text_font *font;
    tkui_core_rect bounds, arrow;
    tkui_motion_channel hover, press;
    float scale;
    int radius, width, height;
};

/**
 * @brief Converts non-negative DIPs to physical pixels with a renderer limit.
 * @param view A borrowed snapshot with a valid scale, not NULL.
 * @param dip A non-negative size of a theme or style.
 * @return Size 0..32767 px with positive rounding to the nearest integer.
 */
static int picker_pixels(const tkui_sdl_picker_view *view, int dip)
{
    double pixels = (double)dip * view->scale;
    return pixels >= 32767 ? 32767 : (int)(pixels + 0.5);
}

void tkui_sdl_picker_view_destroy(tkui_sdl_picker_view *view)
{
    if (view)
    {
        tkui_caption_view_destroy(view->caption);
        tkui_label_model_destroy(view->model);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

tkui_status tkui_sdl_picker_view_create(const tkui_sdl_picker_options *options,
                                        tkui_sdl_picker_view **result)
{
    tkui_sdl_picker_view *view;
    tkui_core_rect text;
    tkui_status status;
    int width, height, padding, arrow_width;
    unsigned mask;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!options || !tkui_core_theme_valid(options->theme) || !options->style ||
        !tkui_core_style_valid(options->style) || !options->text ||
        !tkui_utf8_validate(options->text) || !(options->scale > 0 && options->scale <= 512) ||
        options->bounds.right < options->bounds.left ||
        options->bounds.bottom < options->bounds.top ||
        (int64_t)options->bounds.right - options->bounds.left > 32767 ||
        (int64_t)options->bounds.bottom - options->bounds.top > 32767 ||
        options->alignment < TKUI_TEXT_ALIGN_LEFT || options->alignment > TKUI_TEXT_ALIGN_RIGHT ||
        strlen(options->text) > 65536)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view = (tkui_sdl_picker_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->theme = *options->theme;
    view->style = *options->style;
    view->scale = options->scale;
    view->bounds = options->bounds;
    view->appearance.theme = &view->theme;
    view->appearance.style = &view->style;
    view->appearance.enabled = options->enabled != 0;
    view->appearance.high_contrast = options->high_contrast != 0;
    view->appearance.invalid = options->invalid != 0;
    view->appearance.has_value = options->has_value != 0;
    view->appearance.open = options->open != 0;
    mask = options->high_contrast ? 0 : view->style.override_mask;
    padding = picker_pixels(view, mask & TKUI_STYLE_PADDING ? view->style.padding : 8);
    view->radius =
        picker_pixels(view, mask & TKUI_STYLE_RADIUS ? view->style.radius : view->theme.radius);
    status = tkui_label_model_create(options->text, &view->model);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_font_open(NULL,
                                        &view->theme,
                                        &view->style,
                                        view->scale,
                                        options->high_contrast,
                                        options->path,
                                        options->face,
                                        &view->font);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(view->model, view->font, &view->caption);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(view->caption, &width, &height);
    }
    if (status == TKUI_OK)
    {
        int natural = tkui_layout_extent_add(
            width, tkui_layout_extent_add(padding * 2, picker_pixels(view, 28)));
        view->width = tkui_raster_internal_min(
            32767, tkui_raster_internal_max(picker_pixels(view, 160), natural));
        natural = tkui_layout_extent_add(height, padding * 2);
        view->height = tkui_raster_internal_min(
            32767,
            tkui_raster_internal_max(picker_pixels(view, view->theme.control_height), natural));
        text = view->bounds;
        arrow_width = tkui_raster_internal_min(picker_pixels(view, 28), text.right - text.left);
        text.right -= arrow_width;
        view->arrow = view->bounds;
        view->arrow.left = text.right;
        status =
            tkui_caption_view_prepare(view->caption, &text, padding, padding, options->alignment);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_picker_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

tkui_status tkui_sdl_picker_view_metrics(const tkui_sdl_picker_view *view, int *width, int *height)
{
    if (!view || !width || !height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *width = view->width;
    *height = view->height;
    return TKUI_OK;
}

void tkui_sdl_picker_view_invalid(tkui_sdl_picker_view *view, int invalid)
{
    if (view)
    {
        view->appearance.invalid = invalid != 0;
    }
}

int tkui_sdl_picker_view_matches_bounds(const tkui_sdl_picker_view *view,
                                        const tkui_core_rect *bounds)
{
    return view && bounds && !memcmp(&view->bounds, bounds, sizeof(*bounds));
}

void tkui_sdl_picker_view_open(tkui_sdl_picker_view *view, int open)
{
    if (view)
    {
        view->appearance.open = open != 0;
    }
}

void tkui_sdl_picker_view_enabled(tkui_sdl_picker_view *view, int enabled)
{
    if (view)
    {
        view->appearance.enabled = enabled != 0;
        if (!enabled)
        {
            memset(&view->hover, 0, sizeof(view->hover));
            memset(&view->press, 0, sizeof(view->press));
        }
    }
}

int tkui_sdl_picker_view_motion(
    tkui_sdl_picker_view *view, int hovered, int pressed, int animate, uint32_t now)
{
    int active = 0, index;
    if (!view)
    {
        return 0;
    }
    for (index = 0; index < 2; ++index)
    {
        tkui_motion_channel *channel = index ? &view->press : &view->hover;
        int available = view->appearance.enabled && view->bounds.right > view->bounds.left &&
                        view->bounds.bottom > view->bounds.top;
        int target = available && (index ? pressed : hovered) ? 255 : 0;
        if (!animate || view->appearance.high_contrast || !available)
        {
            memset(channel, 0, sizeof(*channel));
            channel->from = channel->target = target;
        }
        else
        {
            active |= tkui_motion_retarget(
                channel, target, index ? TKUI_PRESS_DURATION_MS : TKUI_HOVER_DURATION_MS, now);
        }
    }
    return active;
}

void tkui_sdl_picker_view_copy_motion(tkui_sdl_picker_view *target,
                                      const tkui_sdl_picker_view *source)
{
    if (target && source && target->appearance.enabled && !target->appearance.high_contrast)
    {
        target->hover = source->hover;
        target->press = source->press;
    }
}

/**
 * @brief Draws the opening arrow with the previous size and proportions of the native pickers geometry.
 * @param view Borrowed ready snapshot with physical bounds, not NULL.
 * @param surface The borrowed surface, already bounded by the field, is not NULL.
 * @param color The allowed RGB color of the arrow.
 * @return Non-zero if successful/area too small, otherwise zero.
 */
static int picker_arrow(const tkui_sdl_picker_view *view,
                        tkui_raster_surface *surface,
                        tkui_color color)
{
    int width = view->arrow.right - view->arrow.left;
    int height = view->arrow.bottom - view->arrow.top;
    int size =
        tkui_raster_internal_min(picker_pixels(view, 12), tkui_raster_internal_min(width, height));
    tkui_core_rect arrow;
    tkui_raster_point points[3];
    int thickness;
    if (size < 4)
    {
        return 1;
    }
    arrow.left = view->arrow.right - width / 2 - size / 2;
    arrow.right = arrow.left + size;
    arrow.top = view->arrow.top + (height - size) / 2;
    arrow.bottom = arrow.top + size;
    points[0].x = arrow.left + size / 6;
    points[1].x = arrow.left + size / 2;
    points[2].x = arrow.right - size / 6;
    points[0].y = points[2].y =
        view->appearance.open ? arrow.bottom - size / 3 : arrow.top + size / 3;
    points[1].y = view->appearance.open ? arrow.top + size / 3 : arrow.bottom - size / 3;
    thickness = tkui_raster_internal_clamp(picker_pixels(view, 2), 1, size / 4);
    return tkui_raster_stroke(surface, &arrow, points, thickness, color);
}

/**
 * @brief Draws the picker field, arrow, caption and keyboard focus.
 * @param view Borrowed prepared picker snapshot; not NULL.
 * @param surface Borrowed framebuffer with ancestor and dirty clip; not NULL.
 * @param now Current animation time in milliseconds modulo 2^32.
 * @param focused Non-zero draws the keyboard focus indicator when enabled.
 * @return OK for a rendered or clipped field, ARGUMENT for invalid input, or a render error.
 */
tkui_status tkui_sdl_picker_view_draw(const tkui_sdl_picker_view *view,
                                      tkui_raster_surface *surface,
                                      uint32_t now,
                                      int focused)
{
    tkui_raster_surface target;
    tkui_core_rect clip;
    tkui_picker_colors colors;
    if (!view || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    target = *surface;
    target.clip.left = tkui_raster_internal_max(clip.left, view->bounds.left);
    target.clip.top = tkui_raster_internal_max(clip.top, view->bounds.top);
    target.clip.right = tkui_raster_internal_min(clip.right, view->bounds.right);
    target.clip.bottom = tkui_raster_internal_min(clip.bottom, view->bounds.bottom);
    if (target.clip.left >= target.clip.right || target.clip.top >= target.clip.bottom)
    {
        return TKUI_OK;
    }
    colors = tkui_core_picker_colors(&view->appearance,
                                     tkui_motion_sample(&view->hover, now),
                                     tkui_motion_sample(&view->press, now));
    if (!tkui_raster_theme_box(
            &target,
            &view->bounds,
            colors.fill,
            colors.border,
            view->radius,
            view->appearance.enabled && !view->appearance.high_contrast ? &view->theme : NULL,
            picker_pixels(view, 5),
            TKUI_RELIEF_INSET) ||
        !picker_arrow(view, &target, colors.arrow))
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (focused && view->appearance.enabled)
    {
        tkui_core_rect focus = view->bounds;
        int inset = tkui_raster_internal_max(1, picker_pixels(view, 2));
        /* Check the location before changing the coordinates, including bounds around INT_MIN/INT_MAX. */
        if (focus.right - focus.left > inset * 2 && focus.bottom - focus.top > inset * 2)
        {
            focus.left += inset;
            focus.top += inset;
            focus.right -= inset;
            focus.bottom -= inset;
            if (!tkui_raster_focus(&target,
                                   &focus,
                                   view->radius > inset ? view->radius - inset : 0,
                                   view->scale,
                                   &view->theme,
                                   colors.fill,
                                   view->appearance.high_contrast))
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
    }
    return tkui_caption_view_draw(view->caption, &target, colors.text);
}
