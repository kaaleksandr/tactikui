/** @file tkui_sdl_breadcrumb_view.c @brief Rendering path with common metrics and caption renderer. */
#include "tkui_sdl_breadcrumb_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_breadcrumb_visual.h>
#include <tactik/core/tkui_raster_marks.h>
#include <limits.h>
#include <string.h>

/** @brief Independent caption; left is not saturated for exact long-path differences. */
typedef struct breadcrumb_item_view
{
    tkui_label_model *model;
    tkui_caption_view *caption;
    tkui_core_rect rect;
    int width, visible;
    int64_t left;
    tkui_motion_channel hover, press;
} breadcrumb_item_view;

/** @brief The last items element stores the caption of the dot, the rest are the source path. */
struct tkui_sdl_breadcrumb_view
{
    tkui_text_font *font;
    breadcrumb_item_view *items;
    tkui_breadcrumb_geometry geometry;
    tkui_breadcrumb_layout layout;
    tkui_theme theme;
    tkui_style style;
    float scale;
    int padding, height, high_contrast, enabled;
};

/**
 * @brief Converts DIP to limited physical pixels.
 * @param view A snapshot with a checked scale, not NULL.
 * @param value Non-negative DIP size.
 * @return Rounded size from 0 to 32767.
 */
static int breadcrumb_pixels(const tkui_sdl_breadcrumb_view *view, int value)
{
    double pixels = (double)value * view->scale;
    return pixels >= 32767 ? 32767 : (int)(pixels + 0.5);
}

/**
 * @brief Passes the unchangeable dimensions of the own image to the general layout.
 * @param context Borrowed snapshot, not NULL.
 * @param index Checked item index.
 * @param width Required output of physical width.
 * @param left Requires physical prefix output.
 * @return Returns nothing; the state is unchanged.
 */
static void breadcrumb_read(const void *context, int index, int *width, int64_t *left)
{
    const tkui_sdl_breadcrumb_view *view = (const tkui_sdl_breadcrumb_view *)context;
    *width = view->items[index].width;
    *left = view->items[index].left;
}

void tkui_sdl_breadcrumb_view_destroy(tkui_sdl_breadcrumb_view *view)
{
    if (view)
    {
        int index;
        for (index = 0; view->items && index <= view->geometry.count; ++index)
        {
            tkui_caption_view_destroy(view->items[index].caption);
            tkui_label_model_destroy(view->items[index].model);
        }
        tkui_free(view->items);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Measures all independent captions and common prefix before placement.
 * @param view A picture with own models and open font, not NULL.
 * @return OK or shaping/memory error; partial resources are released by destroy.
 */
static tkui_status breadcrumb_measure(tkui_sdl_breadcrumb_view *view)
{
    int index;
    int64_t prefix = 0;
    for (index = 0; index <= view->geometry.count; ++index)
    {
        breadcrumb_item_view *item = &view->items[index];
        int width, height;
        tkui_status status = tkui_caption_view_create(item->model, view->font, &item->caption);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_measure(item->caption, &width, &height);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        if (height > view->height)
        {
            view->height = height;
        }
        item->left = prefix;
        item->width = width > INT_MAX - 2 * view->padding ? INT_MAX : width + 2 * view->padding;
        if (item->width < 1)
        {
            item->width = 1;
        }
        if (index < view->geometry.count)
        {
            prefix += item->width;
            if (index + 1 < view->geometry.count)
            {
                prefix += view->geometry.separator;
            }
        }
    }
    view->geometry.total = prefix > INT_MAX ? INT_MAX : (int)prefix;
    view->geometry.overflow_width = tkui_raster_internal_max(
        breadcrumb_pixels(view, 32), view->items[view->geometry.count].width);
    view->height += breadcrumb_pixels(view, 8);
    view->height =
        tkui_raster_internal_max(view->height, breadcrumb_pixels(view, view->theme.control_height));
    return TKUI_OK;
}

tkui_status tkui_sdl_breadcrumb_view_create(const tkui_combo_model *model,
                                            const tkui_sdl_breadcrumb_options *options,
                                            tkui_sdl_breadcrumb_view **result)
{
    tkui_sdl_breadcrumb_view *view;
    tkui_status status = TKUI_OK;
    int index;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || model->count < 0 || model->count == INT_MAX || (model->count && !model->items) ||
        !options || !tkui_core_theme_valid(options->theme) || !options->style ||
        !tkui_core_style_valid(options->style) || !(options->scale > 0 && options->scale <= 512) ||
        options->alignment < TKUI_TEXT_ALIGN_LEFT || options->alignment > TKUI_TEXT_ALIGN_RIGHT ||
        options->bounds.right < options->bounds.left ||
        options->bounds.bottom < options->bounds.top ||
        (int64_t)options->bounds.right - options->bounds.left > 32767 ||
        (int64_t)options->bounds.bottom - options->bounds.top > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((size_t)model->count + 1 > SIZE_MAX / sizeof(breadcrumb_item_view))
    {
        return TKUI_ERROR_MEMORY;
    }
    view = (tkui_sdl_breadcrumb_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->geometry.count = model->count;
    view->geometry.read = breadcrumb_read;
    view->geometry.context = view;
    view->theme = *options->theme;
    view->style = *options->style;
    view->scale = options->scale;
    view->high_contrast = !!options->high_contrast;
    view->enabled = !!options->enabled;
    view->padding =
        breadcrumb_pixels(view,
                          !view->high_contrast && (view->style.override_mask & TKUI_STYLE_PADDING)
                              ? view->style.padding
                              : 8);
    view->geometry.separator = breadcrumb_pixels(view, 16);
    view->items =
        (breadcrumb_item_view *)tkui_alloc(((size_t)model->count + 1) * sizeof(*view->items));
    if (!view->items)
    {
        status = TKUI_ERROR_MEMORY;
    }
    for (index = 0; status == TKUI_OK && index <= model->count; ++index)
    {
        status = tkui_label_model_create(index == model->count ? "…" : model->items[index].text,
                                         &view->items[index].model);
    }
    /* Copying the text is completed to the possible callbacks of the font directory. */
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_font_open(NULL,
                                        options->theme,
                                        options->style,
                                        options->scale,
                                        options->high_contrast,
                                        options->path,
                                        options->face,
                                        &view->font);
    }
    if (status == TKUI_OK)
    {
        status = breadcrumb_measure(view);
    }
    if (status == TKUI_OK)
    {
        status = tkui_core_breadcrumb_layout(&view->geometry, &options->bounds, &view->layout);
    }
    for (index = 0; status == TKUI_OK && index <= view->geometry.count; ++index)
    {
        breadcrumb_item_view *item = &view->items[index];
        int target = index == view->geometry.count ? TKUI_CORE_BREADCRUMB_OVERFLOW : index;
        item->visible =
            tkui_core_breadcrumb_item_rect(&view->geometry, &view->layout, target, &item->rect);
        if (item->visible)
        {
            status = tkui_caption_view_prepare(item->caption,
                                               &item->rect,
                                               view->padding,
                                               view->padding,
                                               target == TKUI_CORE_BREADCRUMB_OVERFLOW
                                                   ? TKUI_TEXT_ALIGN_CENTER
                                                   : options->alignment);
        }
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_breadcrumb_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

tkui_status tkui_sdl_breadcrumb_view_metrics(const tkui_sdl_breadcrumb_view *view,
                                             tkui_breadcrumb_layout *layout,
                                             int *width,
                                             int *height)
{
    if (!view || !layout || !width || !height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *layout = view->layout;
    *width = view->geometry.total;
    *height = view->height;
    return TKUI_OK;
}

int tkui_sdl_breadcrumb_view_hit(const tkui_sdl_breadcrumb_view *view, int x, int y)
{
    int index;
    if (view)
    {
        for (index = 0; index <= view->geometry.count; ++index)
        {
            const breadcrumb_item_view *item = &view->items[index];
            if (item->visible && x >= item->rect.left && x < item->rect.right &&
                y >= item->rect.top && y < item->rect.bottom)
            {
                return index == view->geometry.count ? TKUI_CORE_BREADCRUMB_OVERFLOW : index;
            }
        }
    }
    return TKUI_CORE_BREADCRUMB_NONE;
}

int tkui_sdl_breadcrumb_view_motion(
    tkui_sdl_breadcrumb_view *view, int hover, int pressed, int enabled, int animate, uint32_t now)
{
    int index, active = 0;
    view->enabled = !!enabled;
    for (index = 0; index <= view->geometry.count; ++index)
    {
        breadcrumb_item_view *item = &view->items[index];
        int target = index == view->geometry.count ? TKUI_CORE_BREADCRUMB_OVERFLOW : index;
        int over = enabled && item->visible && target == hover ? 255 : 0;
        int down = enabled && item->visible && target == pressed ? 255 : 0;
        if (!enabled || !animate || view->high_contrast)
        {
            memset(&item->hover, 0, sizeof(item->hover));
            memset(&item->press, 0, sizeof(item->press));
            item->hover.from = item->hover.target = over;
            item->press.from = item->press.target = down;
        }
        else
        {
            active |= tkui_motion_retarget(&item->hover, over, TKUI_HOVER_DURATION_MS, now);
            active |= tkui_motion_retarget(&item->press, down, TKUI_PRESS_DURATION_MS, now);
        }
    }
    return active;
}

void tkui_sdl_breadcrumb_view_copy_motion(tkui_sdl_breadcrumb_view *view,
                                          const tkui_sdl_breadcrumb_view *previous)
{
    if (previous && previous->geometry.count == view->geometry.count)
    {
        int index;
        for (index = 0; index <= view->geometry.count; ++index)
        {
            view->items[index].hover = previous->items[index].hover;
            view->items[index].press = previous->items[index].press;
        }
    }
}

/**
 * @brief Draws the breadcrumb surface and the visible path, overflow, and focus indicators.
 * @param view Borrowed prepared path snapshot; not NULL.
 * @param surface Borrowed framebuffer with ancestor and dirty clip; not NULL.
 * @param now Current animation time in milliseconds modulo 2^32.
 * @param background Resolved RGB background of the breadcrumb bar.
 * @param focused Non-zero draws the keyboard focus indicator when enabled.
 * @param current Requested focused item index, normalized to the visible path.
 * @return OK for a rendered or clipped path, ARGUMENT for invalid input, or a render error.
 */
tkui_status tkui_sdl_breadcrumb_view_draw(const tkui_sdl_breadcrumb_view *view,
                                          tkui_raster_surface *surface,
                                          uint32_t now,
                                          tkui_color background,
                                          int focused,
                                          int current)
{
    tkui_raster_surface clipped;
    tkui_core_rect clip;
    int index, radius, thickness, focus_drawn = 0;
    if (!view || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    clipped = *surface;
    clipped.clip.left = tkui_raster_internal_max(clipped.clip.left, view->layout.bounds.left);
    clipped.clip.top = tkui_raster_internal_max(clipped.clip.top, view->layout.bounds.top);
    clipped.clip.right = tkui_raster_internal_min(clipped.clip.right, view->layout.bounds.right);
    clipped.clip.bottom = tkui_raster_internal_min(clipped.clip.bottom, view->layout.bounds.bottom);
    if (clipped.clip.left >= clipped.clip.right || clipped.clip.top >= clipped.clip.bottom)
    {
        return TKUI_OK;
    }
    radius =
        breadcrumb_pixels(view,
                          !view->high_contrast && (view->style.override_mask & TKUI_STYLE_RADIUS)
                              ? view->style.radius
                              : view->theme.radius);
    thickness = tkui_raster_internal_max(1, breadcrumb_pixels(view, 1));
    current = tkui_core_breadcrumb_navigate(
        view->geometry.count, view->layout.first_visible, current, TKUI_BREADCRUMB_NORMALIZE);
    int raised = view->enabled && !view->high_contrast &&
                 view->theme.surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC;
    tkui_color border = !raised                                         ? background
                        : view->style.override_mask & TKUI_STYLE_BORDER ? view->style.border
                                                                        : view->theme.border;
    if (!tkui_raster_theme_box(&clipped,
                               &view->layout.bounds,
                               background,
                               border,
                               raised ? radius : 0,
                               &view->theme,
                               breadcrumb_pixels(view, 4),
                               raised ? TKUI_RELIEF_RAISED : TKUI_RELIEF_FLAT))
    {
        return TKUI_ERROR_PLATFORM;
    }
    for (index = 0; index <= view->geometry.count; ++index)
    {
        const breadcrumb_item_view *item = &view->items[index];
        tkui_core_rect face;
        int target = index == view->geometry.count ? TKUI_CORE_BREADCRUMB_OVERFLOW : index;
        tkui_breadcrumb_colors colors;
        tkui_status status;
        if (!item->visible)
        {
            continue;
        }
        face = item->rect;
        colors = tkui_core_breadcrumb_colors(&view->theme,
                                             &view->style,
                                             background,
                                             view->high_contrast,
                                             view->enabled,
                                             tkui_motion_sample(&item->hover, now),
                                             tkui_motion_sample(&item->press, now));
        if (raised)
        {
            /* Keep the frame visible around the hovered segment, including at the first corner. */
            int smaller = tkui_raster_internal_min(face.right - face.left, face.bottom - face.top);
            int inset = tkui_raster_internal_min(thickness, (smaller - 1) / 2);
            face.left += inset;
            face.top += inset;
            face.right -= inset;
            face.bottom -= inset;
        }
        if (((!raised || colors.fill != background || colors.border != background) &&
             !tkui_raster_box(&clipped, &face, colors.fill, colors.border, radius)) ||
            (focused && view->enabled && current == target &&
             !tkui_raster_focus(&clipped,
                                &item->rect,
                                radius,
                                view->scale,
                                &view->theme,
                                colors.fill,
                                view->high_contrast)))
        {
            return TKUI_ERROR_PLATFORM;
        }
        if (focused && view->enabled && current == target)
        {
            focus_drawn = 1;
        }
        status = tkui_caption_view_draw(item->caption, &clipped, colors.text);
        if (status != TKUI_OK)
        {
            return status;
        }
        if ((index > view->layout.first_visible && index < view->geometry.count) ||
            (index == view->layout.first_visible && index > 0))
        {
            tkui_core_rect slot = item->rect, arrow;
            tkui_raster_point points[3];
            slot.right = slot.left;
            slot.left -= view->layout.separator;
            colors = tkui_core_breadcrumb_colors(
                &view->theme, &view->style, background, view->high_contrast, view->enabled, 0, 0);
            if (tkui_raster_chevron_geometry(
                    &slot, breadcrumb_pixels(view, 8), 0, &arrow, points) &&
                !tkui_raster_stroke(&clipped, &arrow, points, thickness, colors.text))
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
    }
    if (focused && view->enabled && !focus_drawn &&
        !tkui_raster_focus(&clipped,
                           &view->layout.bounds,
                           radius,
                           view->scale,
                           &view->theme,
                           background,
                           view->high_contrast))
    {
        return TKUI_ERROR_PLATFORM;
    }
    return TKUI_OK;
}
