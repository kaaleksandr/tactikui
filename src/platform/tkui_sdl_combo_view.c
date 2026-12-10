/** @file tkui_sdl_combo_view.c @brief Common captions and palette independent scene ComboBox popup. */
#include "tkui_sdl_combo_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_menu_visual.h>
#include <tactik/core/tkui_theme.h>
#include <string.h>

/**
 * @brief Converts DIP to limited physical pixels without losing the apparent zero.
 * @param view A live snapshot with a checked scale, not NULL.
 * @param dip Non-negative DIP size.
 * @return Size 0..32767 px rounded to the nearest.
 */
static int pixels(const tkui_sdl_combo_view *view, int dip)
{
    double value = (double)dip * view->scale;
    return value >= 32767 ? 32767 : value <= 0 ? 0 : (int)(value + 0.5);
}

/**
 * @brief Releases independent resources in borrowing order.
 * @param view Your own full/partial snapshot or NULL.
 * @return Returns nothing; partially prepared create is allowed.
 */
void tkui_sdl_combo_view_destroy(tkui_sdl_combo_view *view)
{
    if (view)
    {
        int index;
        for (index = 0; index < view->count; ++index)
        {
            tkui_caption_view_destroy(view->rows[index].caption);
            tkui_label_model_destroy(view->rows[index].model);
        }
        tkui_free(view->rows);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Calculates the boundaries of the visible string without arithmetic going beyond the renderer range.
 * @param view The prepared or preparing snapshot is not NULL.
 * @param index The index of the string within top..top+visible-1.
 * @return A rectangle line in physical coordinates, limited viewport.
 */
static tkui_core_rect row_bounds(const tkui_sdl_combo_view *view, int index)
{
    tkui_core_rect bounds;
    bounds.left = view->inset;
    bounds.right = view->width - view->inset - view->scrollbar;
    if (bounds.right < bounds.left)
    {
        bounds.right = bounds.left;
    }
    bounds.top = view->inset + (index - view->top) * view->row_height;
    bounds.bottom = bounds.top + view->row_height;
    if (bounds.bottom > view->height - view->inset)
    {
        bounds.bottom = view->height - view->inset;
    }
    if (bounds.bottom < bounds.top)
    {
        bounds.bottom = bounds.top;
    }
    return bounds;
}

/**
 * @brief Prepares visible captions and reuses their layouts when scrolling.
 * @param view Live snapshot, not NULL.
 * @param width Width 1..32767 physical pixels.
 * @param height Height 1..32767 physical pixels.
 * @param top The requested top row index; limited to full lines.
 * @return OK or ARGUMENT/caption error; if failed, the previously completed frame is retained.
 */
tkui_status tkui_sdl_combo_view_prepare(tkui_sdl_combo_view *view, int width, int height, int top)
{
    int index, slots;
    tkui_sdl_combo_view next;
    tkui_caption_view **captions;
    tkui_status status = TKUI_OK;
    if (!view || width < 1 || width > 32767 || height < 1 || height > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next = *view;
    next.width = width;
    next.height = height;
    slots = height > view->inset * 2 ? (height - view->inset * 2) / view->row_height : 0;
    /* A narrow viewport still shows a limited portion of a single line. */
    if (!slots)
    {
        slots = 1;
    }
    next.visible = slots < view->count ? slots : view->count;
    next.top = top < 0 ? 0 : top > view->count - next.visible ? view->count - next.visible : top;
    next.scrollbar = next.visible < view->count ? pixels(view, 8) : 0;
    if (view->prepared && view->width == width && view->height == height)
    {
        if (view->top == next.top)
        {
            return TKUI_OK;
        }
        /* The rest are hidden in the previous frame: their preparation may fail without changing its
           pattern and position. */
        for (index = next.top; index < next.top + next.visible; ++index)
        {
            if (index < view->top || index >= view->top + view->visible)
            {
                tkui_core_rect bounds = row_bounds(&next, index);
                status = tkui_caption_view_prepare(view->rows[index].caption,
                                                   &bounds,
                                                   view->padding,
                                                   view->padding,
                                                   view->alignment);
                if (status != TKUI_OK)
                {
                    return status;
                }
            }
        }
        view->top = next.top;
        return TKUI_OK;
    }
    captions = (tkui_caption_view **)tkui_alloc((size_t)next.visible * sizeof(*captions));
    if (!captions)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (index = 0; index < next.visible && status == TKUI_OK; ++index)
    {
        tkui_core_rect bounds = row_bounds(&next, next.top + index);
        status = tkui_caption_view_create(
            view->rows[next.top + index].model, view->font, &captions[index]);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_prepare(
                captions[index], &bounds, view->padding, view->padding, view->alignment);
        }
    }
    if (status == TKUI_OK)
    {
        /* Publish geometry and captions together; the old frame is preserved in any failure. */
        for (index = 0; index < next.visible; ++index)
        {
            tkui_caption_view_destroy(view->rows[next.top + index].caption);
            view->rows[next.top + index].caption = captions[index];
            captions[index] = NULL;
        }
        next.prepared = 1;
        *view = next;
    }
    for (index = 0; index < next.visible; ++index)
    {
        tkui_caption_view_destroy(captions[index]);
    }
    tkui_free(captions);
    return status;
}

/**
 * @brief Copy UTF-8 strings and resolve the popup font and radius before publishing the snapshot.
 * @param model A valid borrowed item model, not NULL.
 * @param options The theme/style/scale/font/geometry parameters to check; not NULL.
 * @param result Mandatory possessive output; NULL on error and empty list.
 * @return OK or ARGUMENT/MEMORY/FORMAT/text error; partial resources are released.
 */
tkui_status tkui_sdl_combo_view_create(const tkui_combo_model *model,
                                       const tkui_sdl_combo_view_options *options,
                                       tkui_sdl_combo_view **result)
{
    tkui_sdl_combo_view *view;
    tkui_status status;
    int index, rows, width = 0, height = 0;
    int64_t natural;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !options || !tkui_core_theme_valid(options->theme) || !options->style ||
        !tkui_core_style_valid(options->style) || !(options->scale > 0 && options->scale <= 512) ||
        options->max_rows < 1 || options->max_rows > 1000 || options->minimum_width < 1 ||
        options->minimum_width > 32767 || options->selected < -1 ||
        options->selected >= model->count || options->alignment < TKUI_TEXT_ALIGN_LEFT ||
        options->alignment > TKUI_TEXT_ALIGN_RIGHT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!model->count)
    {
        return TKUI_OK;
    }
    if ((size_t)model->count > SIZE_MAX / sizeof(*view->rows))
    {
        return TKUI_ERROR_MEMORY;
    }
    view = (tkui_sdl_combo_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->theme = *options->theme;
    view->style = *options->style;
    view->scale = options->scale;
    view->alignment = options->alignment;
    view->high_contrast = options->high_contrast;
    view->animate = options->animate;
    view->selected = options->selected;
    view->hovered = view->pressed = -1;
    view->inset = pixels(view, 2);
    if (!view->inset)
    {
        view->inset = 1;
    }
    view->padding =
        pixels(view, view->style.override_mask & TKUI_STYLE_PADDING ? view->style.padding : 8);
    view->radius = view->high_contrast
                       ? 0
                       : pixels(view,
                                view->style.override_mask & TKUI_STYLE_RADIUS ? view->style.radius
                                                                              : view->theme.radius);
    status = tkui_sdl_app_font_open(NULL,
                                    options->theme,
                                    options->style,
                                    options->scale,
                                    options->high_contrast,
                                    options->path,
                                    options->face,
                                    &view->font);
    if (status == TKUI_OK)
    {
        view->rows = (tkui_sdl_combo_row *)tkui_alloc((size_t)model->count * sizeof(*view->rows));
        if (!view->rows)
        {
            status = TKUI_ERROR_MEMORY;
        }
    }
    for (index = 0; status == TKUI_OK && index < model->count; ++index)
    {
        tkui_sdl_combo_row *row = view->rows + index;
        int row_width, row_height;
        ++view->count;
        status = tkui_label_model_create(model->items[index].text, &row->model);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_create(row->model, view->font, &row->caption);
        }
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_measure(row->caption, &row_width, &row_height);
        }
        if (status == TKUI_OK)
        {
            if (row_width > width)
            {
                width = row_width;
            }
            if (row_height > height)
            {
                height = row_height;
            }
        }
    }
    rows = model->count < options->max_rows ? model->count : options->max_rows;
    natural = (int64_t)height + 2 * view->padding;
    if (natural < pixels(view, view->theme.control_height))
    {
        natural = pixels(view, view->theme.control_height);
    }
    if (natural < 1)
    {
        natural = 1;
    }
    if (natural * rows + 2 * view->inset > 32767)
    {
        status = status == TKUI_OK ? TKUI_ERROR_FORMAT : status;
    }
    if (status == TKUI_OK)
    {
        view->row_height = (int)natural;
        view->natural_height = view->row_height * rows + 2 * view->inset;
        natural = (int64_t)width + 2 * view->padding + 2 * view->inset +
                  (rows < model->count ? pixels(view, 8) : 0);
        view->natural_width = natural > 32767 ? 32767 : (int)natural;
        if (view->natural_width < options->minimum_width)
        {
            view->natural_width = options->minimum_width;
        }
        status = tkui_sdl_combo_view_prepare(
            view,
            view->natural_width,
            view->natural_height,
            options->selected >= rows ? options->selected - rows + 1 : 0);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_combo_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Finds a string inside the body, excluding the frame and scrollbar.
 * @param view The prepared snapshot is either NULL.
 * @param x The physical coordinate x relative to the viewport.
 * @param y Physical y coordinate relative to the viewport.
 * @return Index either -1 outside the visible content.
 */
int tkui_sdl_combo_view_hit(const tkui_sdl_combo_view *view, int x, int y)
{
    int index;
    if (!view || !view->prepared || x < view->inset || y < view->inset ||
        x >= view->width - view->inset - view->scrollbar || y >= view->height - view->inset)
    {
        return -1;
    }
    index = view->top + (y - view->inset) / view->row_height;
    return index < view->top + view->visible ? index : -1;
}

/**
 * @brief Calculates one slider geometry for CPU renderer and controller.
 * @param view The prepared snapshot is either NULL.
 * @param track A separate output area of the band is required.
 * @param thumb Requires a separate slider output area.
 * @return 1 if lane is available, otherwise 0 and empty outputs.
 */
int tkui_sdl_combo_view_scrollbar(const tkui_sdl_combo_view *view,
                                  tkui_core_rect *track,
                                  tkui_core_rect *thumb)
{
    int length, thumb_length;
    memset(track, 0, sizeof(*track));
    memset(thumb, 0, sizeof(*thumb));
    if (!view || !view->prepared || !view->scrollbar || view->height <= 2 * view->inset ||
        view->width <= 2 * view->inset + view->scrollbar)
    {
        return 0;
    }
    track->left = view->width - view->inset - view->scrollbar;
    track->right = view->width - view->inset;
    track->top = view->inset;
    track->bottom = view->height - view->inset;
    length = track->bottom - track->top;
    thumb_length = (int)((int64_t)length * view->visible / view->count);
    if (thumb_length < pixels(view, 8))
    {
        thumb_length = pixels(view, 8);
    }
    if (thumb_length > length)
    {
        thumb_length = length;
    }
    *thumb = *track;
    thumb->top +=
        (int)((int64_t)(length - thumb_length) * view->top / (view->count - view->visible));
    thumb->bottom = thumb->top + thumb_length;
    return 1;
}

/**
 * @brief Updates the current line under the mouse and the unfinished transitions of previous lines.
 * @param view Live snapshot, not NULL; logical indexes are set by the controller.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return A non-zero value requires the next frame; in HC/reduced motion, zero.
 */
int tkui_sdl_combo_view_tick(tkui_sdl_combo_view *view, uint32_t now)
{
    int *link = &view->motion_head;
    int active = 0;
    /* The indexes in the chain are increased by one: zero indicates the end. Include the string after
       the end of the guidance, as long as it retains a non-zero target. */
    if (view->hovered >= 0 && view->hovered < view->count && !view->rows[view->hovered].tracked)
    {
        tkui_sdl_combo_row *row = &view->rows[view->hovered];
        row->tracked = 1;
        row->motion_next = *link;
        *link = view->hovered + 1;
    }
    while (*link)
    {
        int index = *link - 1;
        tkui_sdl_combo_row *row = view->rows + index;
        int hover = index == view->hovered ? 255 : 0;
        int press = index == view->pressed && index == view->hovered ? 255 : 0;
        if (!view->animate || view->high_contrast)
        {
            row->hover.from = row->hover.target = hover;
            row->press.from = row->press.target = press;
            row->hover.duration = row->press.duration = 0;
        }
        else
        {
            active |= tkui_motion_retarget(&row->hover, hover, TKUI_HOVER_DURATION_MS, now);
            active |= tkui_motion_retarget(&row->press, press, TKUI_PRESS_DURATION_MS, now);
        }
        if (!hover && !row->hover.duration && !row->press.duration)
        {
            *link = row->motion_next;
            row->tracked = 0;
        }
        else
        {
            link = &row->motion_next;
        }
    }
    view->motion_active = active;
    return active;
}

/**
 * @brief Draws the popup surface and visible rows in the current scroll coordinates.
 * @param view Prepared non-changeable snapshot, not NULL.
 * @param surface Framebuffer not less than viewport, not NULL.
 * @param now Monotonic time for sample hover/press.
 * @return OK or ARGUMENT/VALIDATION/caption error; no allocations.
 */
tkui_status tkui_sdl_combo_view_draw(const tkui_sdl_combo_view *view,
                                     tkui_raster_surface *surface,
                                     uint32_t now)
{
    tkui_core_rect bounds;
    tkui_menu_colors colors;
    const tkui_theme *relief_theme;
    int depth, index;
    if (!view || !surface || surface->width < view->width || surface->height < view->height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!view->prepared)
    {
        return TKUI_ERROR_VALIDATION;
    }
    bounds.left = bounds.top = 0;
    bounds.right = view->width;
    bounds.bottom = view->height;
    relief_theme = view->high_contrast ? NULL : &view->theme;
    depth = pixels(view, 2);
    colors = tkui_core_menu_colors(&view->theme, &view->style, view->high_contrast, 1, 1, 0, 0, 0);
    if (!tkui_raster_theme_box(surface,
                               &bounds,
                               colors.background,
                               colors.border,
                               view->radius,
                               relief_theme,
                               pixels(view, 5),
                               TKUI_RELIEF_RAISED))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = view->top; index < view->top + view->visible; ++index)
    {
        const tkui_sdl_combo_row *row = view->rows + index;
        tkui_status status;
        int selected = index == view->selected;
        int hover = tkui_motion_sample(&row->hover, now);
        int pressed = tkui_motion_sample(&row->press, now);
        int relief = (selected ? 255 : hover) * (255 - pressed) / 255 - pressed;
        bounds = row_bounds(view, index);
        if (bounds.right <= bounds.left || bounds.bottom <= bounds.top)
        {
            continue;
        }
        colors = tkui_core_menu_colors(
            &view->theme, &view->style, view->high_contrast, 1, 1, selected, hover, pressed);
        if (!tkui_raster_theme_box(surface,
                                   &bounds,
                                   colors.fill,
                                   colors.fill,
                                   view->radius,
                                   relief_theme,
                                   depth,
                                   relief))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        status = tkui_caption_view_draw_at(row->caption,
                                           surface,
                                           colors.text,
                                           &bounds,
                                           view->padding,
                                           view->padding,
                                           view->alignment);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    {
        tkui_core_rect track, thumb;
        if (tkui_sdl_combo_view_scrollbar(view, &track, &thumb))
        {
            /* The full width of the track is available for input; the indicator itself remains moderately thin. */
            thumb.left += view->scrollbar / 2;
            thumb.right = thumb.left + 1 + view->scrollbar / 3;
            if (thumb.right > track.right)
            {
                thumb.right = track.right;
            }
            tkui_raster_box(surface,
                            &thumb,
                            view->theme.control_border,
                            view->theme.control_border,
                            view->scrollbar);
        }
    }
    return TKUI_OK;
}
