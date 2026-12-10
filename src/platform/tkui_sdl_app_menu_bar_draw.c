/** @file tkui_sdl_app_menu_bar_draw.c @brief CPU rendering of horizontal SDL MenuBar snapshot. */
#include "tkui_sdl_app_menu_bar_view_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_menu_visual.h>
#include <tactik/core/tkui_raster_marks.h>

/**
 * @brief Intersects a local clip with the absolute boundaries of a string or header.
 * @param surface Borrowed modifiable copy of surface; not NULL.
 * @param bounds Borrowing ordered physical bounds; not NULL.
 * @return Returns nothing; pixels and fields of the caller source surface are not changed.
 */
static void bar_draw_clip(tkui_raster_surface *surface, const tkui_core_rect *bounds)
{
    surface->clip.left = tkui_raster_internal_max(surface->clip.left, bounds->left);
    surface->clip.top = tkui_raster_internal_max(surface->clip.top, bounds->top);
    surface->clip.right = tkui_raster_internal_min(surface->clip.right, bounds->right);
    surface->clip.bottom = tkui_raster_internal_min(surface->clip.bottom, bounds->bottom);
}

/**
 * @brief Draws horizontal menu items with their current colors, relief and captions.
 * @param view Borrowed prepared snapshot; not NULL, models/font live until returned.
 * @param paint Borrowed permitted scene; selected/current and opened are set as permanent IDs.
 * @param background The actual RGB background of the entire string, already resolved by the caller for HC.
 * @param focused A non-zero value draws the keyboard focus glow of the available current item.
 * @param surface Framebuffer with ancestor/dirty clip; not NULL, ownership and fields remain unchanged.
 * @return OK or ARGUMENT/VALIDATION/caption error; no memory or system resources are allocated.
 */
tkui_status tkui_sdl_menu_bar_view_draw(const tkui_sdl_menu_bar_view *view,
                                        const tkui_sdl_menu_paint *paint,
                                        tkui_color background,
                                        int focused,
                                        tkui_raster_surface *surface)
{
    tkui_raster_surface clipped;
    tkui_core_rect clip;
    const tkui_theme *relief_theme;
    int index, focus_drawn = 0, radius, depth;
    double requested_radius;
    if (!view || !paint || !tkui_core_theme_valid(paint->theme) ||
        !tkui_core_style_valid(paint->style) || !(paint->scale > 0 && paint->scale <= 512) ||
        !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!view->prepared)
    {
        return TKUI_ERROR_VALIDATION;
    }
    clipped = *surface;
    bar_draw_clip(&clipped, &view->bounds);
    if (clipped.clip.left >= clipped.clip.right || clipped.clip.top >= clipped.clip.bottom)
    {
        return TKUI_OK;
    }
    requested_radius =
        paint->scale *
        (double)(!paint->high_contrast && (paint->style->override_mask & TKUI_STYLE_RADIUS)
                     ? paint->style->radius
                 : paint->theme->radius < 4 ? paint->theme->radius
                                            : 4);
    radius = requested_radius >= 32767 ? 32767 : (int)(requested_radius + 0.5);
    depth = (int)(paint->scale * 2 + 0.5);
    relief_theme = paint->high_contrast ? NULL : paint->theme;
    if (!tkui_raster_box(&clipped, &view->bounds, background, background, 0))
    {
        return TKUI_ERROR_PLATFORM;
    }
    for (index = 0; index < view->count; ++index)
    {
        const tkui_sdl_menu_bar_item *item = &view->items[index];
        tkui_raster_surface title = clipped;
        tkui_core_rect row;
        tkui_menu_colors colors;
        int available = paint->enabled && item->enabled;
        int opened = paint->opened == item->id;
        int hover = tkui_motion_sample(&item->hover_motion, paint->now);
        int pressed = tkui_motion_sample(&item->press_motion, paint->now);
        int relief = available ? (opened ? 255 : hover) * (255 - pressed) / 255 - pressed : 0;
        if (!tkui_core_menu_bar_project_item(&view->bounds, item->left, item->right, &row))
        {
            return TKUI_ERROR_FORMAT;
        }
        bar_draw_clip(&title, &row);
        if (title.clip.left >= title.clip.right || title.clip.top >= title.clip.bottom)
        {
            continue;
        }
        colors = tkui_core_menu_bar_colors(paint->theme,
                                           paint->style,
                                           background,
                                           paint->high_contrast,
                                           available,
                                           opened,
                                           hover,
                                           pressed);
        if (!tkui_raster_theme_box(
                &title, &row, colors.fill, colors.fill, radius, relief_theme, depth, relief))
        {
            return TKUI_ERROR_PLATFORM;
        }
        if (focused && available && paint->selected == item->id)
        {
            if (!tkui_raster_focus(&title,
                                   &row,
                                   radius,
                                   paint->scale,
                                   paint->theme,
                                   colors.fill,
                                   paint->high_contrast))
            {
                return TKUI_ERROR_PLATFORM;
            }
            focus_drawn = 1;
        }
        {
            tkui_status status = tkui_caption_view_draw(item->text.view, &title, colors.text);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    if (focused && paint->enabled && !focus_drawn &&
        !tkui_raster_focus(&clipped,
                           &view->bounds,
                           radius,
                           paint->scale,
                           paint->theme,
                           background,
                           paint->high_contrast))
    {
        return TKUI_ERROR_PLATFORM;
    }
    return TKUI_OK;
}
