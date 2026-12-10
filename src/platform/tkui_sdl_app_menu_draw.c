/** @file tkui_sdl_app_menu_draw.c @brief CPU menu bar with common colors and smoothed marks. */
#include "tkui_sdl_app_menu_view_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_menu_visual.h>
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_theme.h>

/**
 * @brief Rounds the non-negative DIP size of the scene to the renderer's safe limit.
 * @param paint Borrowed scene with positive end scale; not NULL.
 * @param value Non-negative DIP size.
 * @return Physical size 0..32767, half rounded up.
 */
static int menu_draw_pixels(const tkui_sdl_menu_paint *paint, int value)
{
    double pixels = value * (double)paint->scale;
    return pixels >= 32767 ? 32767 : (int)(pixels + 0.5);
}

/**
 * @brief Intersects the clip of the local view with the semi-open rectangle.
 * @param surface Borrowed modifiable copy of surface; not NULL.
 * @param bounds Borrowing ordered boundaries; not NULL.
 * @return Returns nothing; the framebuffer and pixels are not changed.
 */
static void menu_draw_clip(tkui_raster_surface *surface, const tkui_core_rect *bounds)
{
    surface->clip.left = tkui_raster_internal_max(surface->clip.left, bounds->left);
    surface->clip.top = tkui_raster_internal_max(surface->clip.top, bounds->top);
    surface->clip.right = tkui_raster_internal_min(surface->clip.right, bounds->right);
    surface->clip.bottom = tkui_raster_internal_min(surface->clip.bottom, bounds->bottom);
}

/**
 * @brief Draws a check mark or text icon in a restricted column of a row.
 * @param item The borrowed string is a snapshot; not NULL.
 * @param paint Borrowed scene with checked scale; not NULL.
 * @param icon Borrowing ordered geometry of icon column; not NULL.
 * @param color The allowed RGB color of the line.
 * @param surface Borrowed framebuffer from body/dirty clip; not NULL.
 * @return OK or caption error; empty column is skipped without writing.
 */
static tkui_status menu_draw_icon(const tkui_sdl_menu_row *item,
                                  const tkui_sdl_menu_paint *paint,
                                  const tkui_core_rect *icon,
                                  tkui_color color,
                                  tkui_raster_surface *surface)
{
    tkui_raster_surface clipped = *surface;
    tkui_core_rect mark = *icon;
    int size = tkui_raster_internal_min(icon->right - icon->left, icon->bottom - icon->top);
    if (size <= 0)
    {
        return TKUI_OK;
    }
    menu_draw_clip(&clipped, icon);
    if ((item->kind == TKUI_MENU_CHECK || item->kind == TKUI_MENU_RADIO) && item->checked)
    {
        size = tkui_raster_internal_min(size, menu_draw_pixels(paint, 16));
        if (size <= 0)
        {
            return TKUI_OK;
        }
        mark.left += (icon->right - icon->left - size) / 2;
        mark.top += (icon->bottom - icon->top - size) / 2;
        mark.right = mark.left + size;
        mark.bottom = mark.top + size;
        if (item->kind == TKUI_MENU_RADIO)
        {
            int inset = size / 3;
            mark.left += inset;
            mark.top += inset;
            mark.right -= inset;
            mark.bottom -= inset;
            tkui_raster_box(&clipped, &mark, color, color, size);
        }
        else
        {
            tkui_raster_tick(
                &clipped, &mark, tkui_raster_internal_max(1, menu_draw_pixels(paint, 2)), color);
        }
    }
    else if (item->icon.view)
    {
        return tkui_caption_view_draw(item->icon.view, &clipped, color);
    }
    return TKUI_OK;
}

/**
 * @brief Draws a chevron of the submenu within the arrow column through a general smoothed stroke.
 * @param paint Borrowed scene with a valid scale; not NULL.
 * @param arrow Borrowed ordered column; not NULL.
 * @param color Allowed RGB color of text/markers.
 * @param surface Borrowed surface with limited body/dirty clip; not NULL.
 * @return Returns nothing; empty/narrow column is not drawn.
 */
static void menu_draw_arrow(const tkui_sdl_menu_paint *paint,
                            const tkui_core_rect *arrow,
                            tkui_color color,
                            tkui_raster_surface *surface)
{
    tkui_raster_surface clipped = *surface;
    tkui_raster_point points[3];
    int width = arrow->right - arrow->left, height = arrow->bottom - arrow->top;
    int size = tkui_raster_internal_min(menu_draw_pixels(paint, 6),
                                        tkui_raster_internal_min(width, height) / 2);
    int x, y;
    if (size < 1)
    {
        return;
    }
    x = arrow->left + width / 2;
    y = arrow->top + height / 2;
    points[0].x = points[2].x = x - size / 2;
    points[0].y = y - size;
    points[1].x = x + size / 2;
    points[1].y = y;
    points[2].y = y + size;
    menu_draw_clip(&clipped, arrow);
    tkui_raster_stroke(
        &clipped, arrow, points, tkui_raster_internal_max(1, menu_draw_pixels(paint, 2)), color);
}

/**
 * @brief Draws the popup surface, visible rows and shortcut backgrounds within the dirty clip.
 * @param view Borrowed prepared level snapshot; not NULL.
 * @param paint Borrowed scene with allowed theme/style and scale 0..512, excluding 0.
 * @param surface A customizable framebuffer of view size with allowed pixels/stride/alpha; not NULL.
 * @return OK or ARGUMENT/VALIDATION/caption error; no input structures are changed.
 */
tkui_status tkui_sdl_menu_view_draw(const tkui_sdl_menu_view *view,
                                    const tkui_sdl_menu_paint *paint,
                                    tkui_raster_surface *surface)
{
    tkui_raster_surface rows;
    tkui_core_rect bounds, body, clip;
    tkui_menu_colors colors;
    const tkui_theme *relief_theme;
    tkui_color panel_border;
    int radius, selection_radius, gutter, panel_depth, row_depth, index;
    if (!view || !paint || !tkui_core_theme_valid(paint->theme) ||
        !tkui_core_style_valid(paint->style) || !(paint->scale > 0 && paint->scale <= 512) ||
        !tkui_raster_internal_surface_clip(surface, &clip) ||
        surface->width != view->metrics.width || surface->height != view->metrics.height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!view->prepared)
    {
        return TKUI_ERROR_VALIDATION;
    }
    bounds.left = bounds.top = 0;
    bounds.right = surface->width;
    bounds.bottom = surface->height;
    colors = tkui_core_menu_colors(paint->theme, paint->style, paint->high_contrast, 1, 1, 0, 0, 0);
    radius =
        menu_draw_pixels(paint,
                         !paint->high_contrast && (paint->style->override_mask & TKUI_STYLE_RADIUS)
                             ? paint->style->radius
                             : paint->theme->radius);
    selection_radius = !paint->high_contrast && (paint->style->override_mask & TKUI_STYLE_RADIUS)
                           ? radius
                           : tkui_raster_internal_min(radius, menu_draw_pixels(paint, 4));
    gutter = menu_draw_pixels(paint, 2);
    panel_depth = menu_draw_pixels(paint, 5);
    row_depth = menu_draw_pixels(paint, 2);
    relief_theme = paint->high_contrast ? NULL : paint->theme;
    panel_border = colors.border;
    if (!paint->high_contrast && paint->theme->panel_border &&
        !(paint->style->override_mask & (TKUI_STYLE_BORDER | TKUI_STYLE_BACKGROUND)))
    {
        panel_border = paint->theme->panel_border;
    }
    tkui_raster_fill(surface, colors.background);
    tkui_raster_theme_box(surface,
                          &bounds,
                          colors.background,
                          panel_border,
                          radius,
                          relief_theme,
                          panel_depth,
                          TKUI_RELIEF_RAISED);
    if (surface->width <= 2 * (int64_t)view->metrics.inset ||
        surface->height <= 2 * (int64_t)view->metrics.inset)
    {
        return TKUI_OK;
    }
    body.left = body.top = view->metrics.inset;
    body.right = surface->width - view->metrics.inset;
    body.bottom = surface->height - view->metrics.inset;
    rows = *surface;
    rows.clip = clip;
    menu_draw_clip(&rows, &body);
    for (index = view->first; index < view->end; ++index)
    {
        const tkui_sdl_menu_row *item = &view->rows[index];
        tkui_core_rect row, visual;
        tkui_menu_columns columns;
        tkui_status status;
        int hover = tkui_motion_sample(&item->hover_motion, paint->now);
        int pressed = tkui_motion_sample(&item->press_motion, paint->now);
        int selected = item->id == paint->selected || item->id == paint->opened;
        int enabled = item->enabled && paint->enabled;
        tkui_core_menu_project_row(&view->metrics, item->kind, item->offset, view->top, &row);
        if (row.top >= rows.clip.bottom)
        {
            break;
        }
        if (row.bottom <= rows.clip.top)
        {
            continue;
        }
        tkui_core_menu_columns_rect(&view->metrics, &row, &columns);
        if (item->kind == TKUI_MENU_SEPARATOR)
        {
            visual = row;
            visual.left = columns.icon.left;
            visual.right = columns.arrow.right;
            visual.top += (row.bottom - row.top) / 2;
            visual.bottom = visual.top + tkui_raster_internal_max(1, menu_draw_pixels(paint, 1));
            if (visual.right > visual.left)
            {
                tkui_raster_box(&rows, &visual, colors.border, colors.border, 0);
            }
            continue;
        }
        colors = tkui_core_menu_colors(
            paint->theme, paint->style, paint->high_contrast, 1, enabled, selected, hover, pressed);
        visual = row;
        visual.left += tkui_raster_internal_min(gutter, (row.right - row.left) / 2);
        visual.right -= tkui_raster_internal_min(gutter, (row.right - row.left) / 2);
        visual.top += tkui_raster_internal_min(gutter, (row.bottom - row.top) / 2);
        visual.bottom -= tkui_raster_internal_min(gutter, (row.bottom - row.top) / 2);
        if (visual.right > visual.left && visual.bottom > visual.top)
        {
            int relief = enabled ? (selected ? 255 : hover) * (255 - pressed) / 255 - pressed : 0;
            tkui_raster_theme_box(&rows,
                                  &visual,
                                  colors.fill,
                                  colors.fill,
                                  selection_radius,
                                  relief_theme,
                                  row_depth,
                                  relief);
        }
        status = menu_draw_icon(item, paint, &columns.icon, colors.text, &rows);
        if (status == TKUI_OK && item->text.view)
        {
            status = tkui_caption_view_draw(item->text.view, &rows, colors.text);
        }
        if (status == TKUI_OK && item->shortcut.view)
        {
            tkui_color shortcut_text = colors.text;
            tkui_color shortcut_background = paint->theme->shortcut_background;
            if (!paint->high_contrast && shortcut_background &&
                columns.shortcut.right > columns.shortcut.left && visual.bottom > visual.top)
            {
                tkui_core_rect key = visual;
                int width = tkui_raster_internal_min(
                    item->shortcut.width + gutter, columns.shortcut.right - columns.shortcut.left);
                key.left = columns.shortcut.right - width;
                key.right = tkui_raster_internal_min(visual.right, columns.shortcut.right + gutter);
                tkui_raster_box(
                    &rows, &key, shortcut_background, shortcut_background, selection_radius);
                if (item->enabled && paint->enabled &&
                    !(paint->style->override_mask & TKUI_STYLE_TEXT))
                {
                    shortcut_text = tkui_core_contrast_color(
                        paint->theme, 0, shortcut_text, shortcut_background, 4.5);
                }
            }
            status = tkui_caption_view_draw(item->shortcut.view, &rows, shortcut_text);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        if (item->kind == TKUI_MENU_SUBMENU)
        {
            menu_draw_arrow(paint, &columns.arrow, colors.text, &rows);
        }
    }
    return TKUI_OK;
}
