/** @file tkui_sdl_datetime_view.c @brief Signatures, closed lists and buttons of the SDL working panel. */
#include "tkui_sdl_datetime_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_button_visual.h>
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

/** @brief Prepared geometry and derived resources are published in one assignment. */
typedef struct datetime_frame
{
    tkui_sdl_picker_view *fields[3];
    tkui_caption_view *captions[5];
    tkui_core_rect parts[5];
    int width, height, prepared;
} datetime_frame;

/** @brief All resources belong to the snapshot; after create there are no external models or strings. */
struct tkui_sdl_datetime_view
{
    tkui_theme theme;
    tkui_style style;
    tkui_text_font *font;
    tkui_label_model *labels[5], *values[3];
    char *path;
    datetime_frame frame;
    tkui_motion_channel hover[2], press[2];
    float scale;
    int order[3], count, high_contrast, animate;
    int natural_width, natural_height, line_height, control_height;
    int inset, gap, padding, radius, focused, opened;
};

/**
 * @brief Converts DIP to limited physical pixels without overflow.
 * @param view A borrowed image with a positive scale, not NULL.
 * @param dip Non-negative DIP size.
 * @return Size 0..32767 px, rounded to the nearest integer.
 */
static int datetime_pixels(const tkui_sdl_datetime_view *view, int dip)
{
    double value = (double)dip * view->scale;
    return value >= 32767 ? 32767 : (int)(value + 0.5);
}

/**
 * @brief Releases a full or partial derivative frame.
 * @param frame A custom frame that can be changed, not NULL.
 * @return Returns nothing; owner patterns/fonts are preserved.
 */
static void datetime_frame_destroy(datetime_frame *frame)
{
    int index;
    for (index = 0; index < 3; ++index)
    {
        tkui_sdl_picker_view_destroy(frame->fields[index]);
    }
    for (index = 0; index < 5; ++index)
    {
        tkui_caption_view_destroy(frame->captions[index]);
    }
    memset(frame, 0, sizeof(*frame));
}

void tkui_sdl_datetime_view_destroy(tkui_sdl_datetime_view *view)
{
    if (view)
    {
        int index;
        datetime_frame_destroy(&view->frame);
        for (index = 0; index < 5; ++index)
        {
            tkui_label_model_destroy(view->labels[index]);
        }
        for (index = 0; index < 3; ++index)
        {
            tkui_label_model_destroy(view->values[index]);
        }
        tkui_text_font_destroy(view->font);
        tkui_free(view->path);
        tkui_free(view);
    }
}

/**
 * @brief Bounds the viewport rectangle while maintaining the borders order.
 * @param bounds Reference non-negative coordinates not more than 98301, by value.
 * @param width Width of viewport 0..32767 px.
 * @param height Viewport height 0..32767 px.
 * @return A sorted area inside the viewport; lack of space results in an empty area.
 */
static tkui_core_rect datetime_clipped(tkui_core_rect bounds, int width, int height)
{
    bounds.left = tkui_raster_internal_clamp(bounds.left, 0, width);
    bounds.right = tkui_raster_internal_clamp(bounds.right, bounds.left, width);
    bounds.top = tkui_raster_internal_clamp(bounds.top, 0, height);
    bounds.bottom = tkui_raster_internal_clamp(bounds.bottom, bounds.top, height);
    return bounds;
}

/**
 * @brief Calculates uniform geometry of captions/fields/buttons for a narrow viewport.
 * @param view A borrowed snapshot with ready metrics, not NULL.
 * @param frame Candidate with width/height specified, not NULL.
 * @param labels Required output of three field caption areas, not NULL.
 * @return Returns nothing; horizontal remains are distributed without pixel loss.
 */
static void datetime_geometry(const tkui_sdl_datetime_view *view,
                              datetime_frame *frame,
                              tkui_core_rect labels[3])
{
    int inset_x = tkui_raster_internal_min(view->inset, frame->width / 2);
    int inset_y = tkui_raster_internal_min(
        view->inset, tkui_raster_internal_max(0, (frame->height - view->line_height * 3) / 2));
    int available = frame->width - inset_x * 2;
    int vertical = frame->height - inset_y * 2;
    int gap_y = tkui_raster_internal_min(
        view->gap, tkui_raster_internal_max(0, (vertical - view->line_height * 3) / 3));
    int label_height = tkui_raster_internal_min(view->line_height, vertical / 3);
    int button_height =
        tkui_raster_internal_min(view->control_height, (vertical - label_height - gap_y * 3) / 2);
    int button_top = frame->height - inset_y - button_height;
    int row_bottom = tkui_raster_internal_max(inset_y, button_top - gap_y * 2);
    int gap = tkui_raster_internal_min(view->gap, available / (view->count + 1));
    int fields_width = available - gap * (view->count - 1);
    int label_bottom = tkui_raster_internal_min(inset_y + label_height, row_bottom);
    int field_top = tkui_raster_internal_min(label_bottom + gap_y, row_bottom);
    int field_bottom = tkui_raster_internal_min(field_top + button_height, row_bottom);
    int index;
    /* First, reduce the indentation and height of controls: with space for three lines of caption,
     * the field and buttons retain the full height of the glyph without reducing the font. */
    memset(labels, 0, sizeof(tkui_core_rect) * 3);
    for (index = 0; index < view->count; ++index)
    {
        int field = view->order[index];
        int left = inset_x + fields_width * index / view->count + gap * index;
        int right = inset_x + fields_width * (index + 1) / view->count + gap * index;
        frame->parts[field] = datetime_clipped(
            (tkui_core_rect){ left, field_top, right, field_bottom }, frame->width, frame->height);
        labels[field] = datetime_clipped(
            (tkui_core_rect){ left, inset_y, right, label_bottom }, frame->width, frame->height);
    }
    gap = tkui_raster_internal_min(view->gap, available);
    available -= gap;
    frame->parts[3] = datetime_clipped(
        (tkui_core_rect){
            inset_x, button_top, inset_x + available / 2, button_top + button_height },
        frame->width,
        frame->height);
    frame->parts[4] = datetime_clipped((tkui_core_rect){ inset_x + available / 2 + gap,
                                                         button_top,
                                                         frame->width - inset_x,
                                                         button_top + button_height },
                                       frame->width,
                                       frame->height);
}

tkui_status tkui_sdl_datetime_view_prepare(tkui_sdl_datetime_view *view, int width, int height)
{
    datetime_frame candidate = { 0 };
    tkui_core_rect labels[3];
    tkui_status status = TKUI_OK;
    int index;
    if (!view || width < 0 || width > 32767 || height < 0 || height > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (view->frame.prepared && view->frame.width == width && view->frame.height == height)
    {
        return TKUI_OK;
    }
    candidate.width = width;
    candidate.height = height;
    datetime_geometry(view, &candidate, labels);
    for (index = 0; index < view->count && status == TKUI_OK; ++index)
    {
        int field = view->order[index];
        tkui_sdl_picker_options options = { 0 };
        options.theme = &view->theme;
        options.style = &view->style;
        options.text = tkui_label_model_text(view->values[field]);
        options.path = view->path;
        options.bounds = candidate.parts[field];
        options.scale = view->scale;
        options.enabled = options.has_value = 1;
        options.open = view->opened == field;
        options.high_contrast = view->high_contrast;
        status = tkui_sdl_picker_view_create(&options, &candidate.fields[field]);
        if (status == TKUI_OK)
        {
            tkui_sdl_picker_view_copy_motion(candidate.fields[field], view->frame.fields[field]);
        }
    }
    for (index = 0; index < 5 && status == TKUI_OK; ++index)
    {
        tkui_core_rect bounds;
        if (!view->labels[index])
        {
            continue;
        }
        bounds = index < 3 ? labels[index] : candidate.parts[index];
        status =
            tkui_caption_view_create(view->labels[index], view->font, &candidate.captions[index]);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_prepare(candidate.captions[index],
                                               &bounds,
                                               index < 3 ? 0 : view->padding,
                                               0,
                                               index < 3 ? TKUI_TEXT_ALIGN_LEFT
                                                         : TKUI_TEXT_ALIGN_CENTER);
        }
    }
    if (status == TKUI_OK)
    {
        /* The previous drawing and geometry are changed only after each resource is prepared. */
        datetime_frame_destroy(&view->frame);
        candidate.prepared = 1;
        view->frame = candidate;
    }
    else
    {
        datetime_frame_destroy(&candidate);
    }
    return status;
}

/**
 * @brief Creates its own string and measures its common caption geometry.
 * @param view A custom snapshot with an open font, not NULL.
 * @param text Copyable UTF-8 with zero, not NULL.
 * @param model Required possessive output of the model, NULL on creation error.
 * @param width Mandatory output of natural width px, saved on error.
 * @param height Mandatory output of full height px, saved on error.
 * @return OK or memory/text error; the created model belongs to view/caller at any output.
 */
static tkui_status datetime_model(tkui_sdl_datetime_view *view,
                                  const char *text,
                                  tkui_label_model **model,
                                  int *width,
                                  int *height)
{
    tkui_caption_view *caption = NULL;
    tkui_status status = tkui_label_model_create(text, model);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(*model, view->font, &caption);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(caption, width, height);
    }
    tkui_caption_view_destroy(caption);
    return status;
}

tkui_status tkui_sdl_datetime_view_create(const tkui_sdl_datetime_view_options *options,
                                          tkui_sdl_datetime_view **result)
{
    static const char *date_labels[3] = { "Year", "Month", "Day" };
    static const char *time_labels[3] = { "Hours", "Minutes", "AM/PM" };
    tkui_sdl_datetime_view *view;
    tkui_status status;
    unsigned mask, seen = 0;
    int index, column_width, width, height;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!options || !tkui_core_theme_valid(options->theme) ||
        !tkui_core_style_valid(options->style) || !options->style || !options->lists ||
        !(options->scale > 0 && options->scale <= 512) ||
        (options->lists->kind != TKUI_DATE_PICKER && options->lists->kind != TKUI_TIME_PICKER) ||
        options->lists->count < 1 || options->lists->count > 3 ||
        (options->path && (!tkui_utf8_validate(options->path) || strlen(options->path) > 65536)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = 0; index < options->lists->count; ++index)
    {
        int field = options->lists->order[index];
        if (field < 0 || field > 2 || (seen & (1u << field)) ||
            options->lists->selected[field] < 0 ||
            options->lists->selected[field] >= options->lists->fields[field].count ||
            !options->lists->fields[field].items ||
            !options->lists->fields[field].items[options->lists->selected[field]].text)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        seen |= 1u << field;
    }
    view = (tkui_sdl_datetime_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->theme = *options->theme;
    view->style = *options->style;
    view->scale = options->scale;
    view->count = options->lists->count;
    memcpy(view->order, options->lists->order, sizeof(view->order));
    view->high_contrast = options->high_contrast != 0;
    view->animate = options->animate != 0;
    view->focused = view->opened = -1;
    mask = view->high_contrast ? 0 : view->style.override_mask;
    view->inset = datetime_pixels(view, 12);
    view->gap = datetime_pixels(view, 8);
    view->padding = datetime_pixels(view, mask & TKUI_STYLE_PADDING ? view->style.padding : 8);
    view->radius =
        datetime_pixels(view, mask & TKUI_STYLE_RADIUS ? view->style.radius : view->theme.radius);
    status = TKUI_OK;
    if (options->path)
    {
        size_t bytes = strlen(options->path) + 1;
        view->path = (char *)tkui_alloc(bytes);
        if (!view->path)
        {
            status = TKUI_ERROR_MEMORY;
        }
        else
        {
            memcpy(view->path, options->path, bytes);
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_font_open(NULL,
                                        &view->theme,
                                        &view->style,
                                        view->scale,
                                        view->high_contrast,
                                        view->path,
                                        0,
                                        &view->font);
    }
    column_width = datetime_pixels(view, 88);
    for (index = 0; index < view->count && status == TKUI_OK; ++index)
    {
        int field = view->order[index];
        const char *text =
            options->lists->fields[field].items[options->lists->selected[field]].text;
        status = datetime_model(view, text, &view->values[field], &width, &height);
        if (status == TKUI_OK)
        {
            int extent = width + view->padding * 2 + datetime_pixels(view, 28);
            column_width = tkui_raster_internal_max(column_width, extent);
            view->line_height = tkui_raster_internal_max(view->line_height, height);
            text =
                options->lists->kind == TKUI_DATE_PICKER ? date_labels[field] : time_labels[field];
            status = datetime_model(view, text, &view->labels[field], &width, &height);
        }
        if (status == TKUI_OK)
        {
            column_width = tkui_raster_internal_max(column_width, width);
            view->line_height = tkui_raster_internal_max(view->line_height, height);
        }
    }
    for (index = 3; index < 5 && status == TKUI_OK; ++index)
    {
        status = datetime_model(
            view, index == 3 ? "OK" : "Cancel", &view->labels[index], &width, &height);
        if (status == TKUI_OK)
        {
            column_width = tkui_raster_internal_max(column_width, width + view->padding * 2);
            view->line_height = tkui_raster_internal_max(view->line_height, height);
        }
    }
    if (status == TKUI_OK)
    {
        view->control_height = tkui_raster_internal_min(
            32767,
            tkui_raster_internal_max(datetime_pixels(view, view->theme.control_height),
                                     view->line_height + view->padding * 2));
        view->natural_width = tkui_raster_internal_min(
            32767,
            tkui_raster_internal_max(datetime_pixels(view, 320),
                                     column_width * view->count + view->gap * (view->count - 1) +
                                         view->inset * 2));
        view->natural_height = tkui_raster_internal_min(
            32767, view->inset * 2 + view->line_height + view->gap * 3 + view->control_height * 2);
        status = tkui_sdl_datetime_view_prepare(view, view->natural_width, view->natural_height);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_datetime_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

tkui_status tkui_sdl_datetime_view_metrics(const tkui_sdl_datetime_view *view,
                                           int *width,
                                           int *height)
{
    if (!view || !width || !height || width == height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *width = view->natural_width;
    *height = view->natural_height;
    return TKUI_OK;
}

int tkui_sdl_datetime_view_rect(const tkui_sdl_datetime_view *view,
                                int target,
                                tkui_core_rect *bounds)
{
    if (!bounds)
    {
        return 0;
    }
    memset(bounds, 0, sizeof(*bounds));
    if (!view || !view->frame.prepared || target < 0 || target > 4)
    {
        return 0;
    }
    if (view->frame.parts[target].left >= view->frame.parts[target].right ||
        view->frame.parts[target].top >= view->frame.parts[target].bottom)
    {
        return 0;
    }
    *bounds = view->frame.parts[target];
    return 1;
}

int tkui_sdl_datetime_view_hit(const tkui_sdl_datetime_view *view, int x, int y)
{
    int index;
    for (index = 0; index < 5; ++index)
    {
        tkui_core_rect bounds;
        if (tkui_sdl_datetime_view_rect(view, index, &bounds) && x >= bounds.left &&
            x < bounds.right && y >= bounds.top && y < bounds.bottom)
        {
            return index;
        }
    }
    return -1;
}

int tkui_sdl_datetime_view_motion(
    tkui_sdl_datetime_view *view, int hovered, int pressed, int focus, uint32_t now)
{
    int index, active = 0;
    tkui_core_rect bounds;
    if (!view)
    {
        return 0;
    }
    view->focused = tkui_sdl_datetime_view_rect(view, focus, &bounds) ? focus : -1;
    for (index = 0; index < 3; ++index)
    {
        active |= tkui_sdl_picker_view_motion(
            view->frame.fields[index], hovered == index, pressed == index, view->animate, now);
    }
    for (index = 0; index < 2; ++index)
    {
        int channel_index;
        int available = tkui_sdl_datetime_view_rect(view, index + 3, &bounds);
        for (channel_index = 0; channel_index < 2; ++channel_index)
        {
            tkui_motion_channel *channel =
                channel_index ? &view->press[index] : &view->hover[index];
            int target = available && (channel_index ? pressed : hovered) == index + 3 ? 255 : 0;
            if (!view->animate || view->high_contrast || !available)
            {
                memset(channel, 0, sizeof(*channel));
                channel->from = channel->target = target;
            }
            else
            {
                active |= tkui_motion_retarget(channel,
                                               target,
                                               channel_index ? TKUI_PRESS_DURATION_MS
                                                             : TKUI_HOVER_DURATION_MS,
                                               now);
            }
        }
    }
    return active;
}

void tkui_sdl_datetime_view_open(tkui_sdl_datetime_view *view, int target)
{
    if (view)
    {
        int index;
        view->opened = target >= 0 && target < 3 && view->values[target] ? target : -1;
        for (index = 0; index < 3; ++index)
        {
            tkui_sdl_picker_view_open(view->frame.fields[index], view->opened == index);
        }
    }
}

void tkui_sdl_datetime_view_copy_motion(tkui_sdl_datetime_view *target,
                                        const tkui_sdl_datetime_view *source)
{
    if (target && source && !target->high_contrast && target->animate)
    {
        int index;
        for (index = 0; index < 3; ++index)
        {
            tkui_sdl_picker_view_copy_motion(target->frame.fields[index],
                                             source->frame.fields[index]);
        }
        memcpy(target->hover, source->hover, sizeof(target->hover));
        memcpy(target->press, source->press, sizeof(target->press));
    }
}

void tkui_sdl_datetime_view_reset_motion(tkui_sdl_datetime_view *view, uint32_t now)
{
    if (view)
    {
        int index;
        for (index = 0; index < 3; ++index)
        {
            tkui_sdl_picker_view_motion(view->frame.fields[index], 0, 0, 0, now);
        }
        memset(view->hover, 0, sizeof(view->hover));
        memset(view->press, 0, sizeof(view->press));
    }
}

/**
 * @brief Draws the button with common colors, a focus glow and the prepared caption.
 * @param view Borrowed ready snapshot, not NULL.
 * @param surface Borrowing surface from clip panel, not NULL.
 * @param target Index 3 for OK or 4 for Cancel.
 * @param now Monotonic milliseconds modulo uint32_t.
 * @return OK or raster/caption error; empty button does not change surface.
 */
static tkui_status datetime_button(const tkui_sdl_datetime_view *view,
                                   tkui_raster_surface *surface,
                                   int target,
                                   uint32_t now)
{
    tkui_button_appearance appearance = { 0 };
    tkui_core_rect bounds;
    tkui_color fill, border, text;
    int press;
    if (!tkui_sdl_datetime_view_rect(view, target, &bounds))
    {
        return TKUI_OK;
    }
    appearance.theme = &view->theme;
    appearance.style = &view->style;
    appearance.background = appearance.parent_background = view->theme.surface;
    appearance.variant = target == 3 ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY;
    appearance.enabled = 1;
    appearance.high_contrast = view->high_contrast;
    press = tkui_motion_sample(&view->press[target - 3], now);
    fill = tkui_core_button_fill(
        &appearance, tkui_motion_sample(&view->hover[target - 3], now), press);
    border = tkui_core_button_border(&appearance, fill);
    text = tkui_core_button_text(&appearance, fill);
    if (!tkui_raster_theme_box_gradient(surface,
                                        &bounds,
                                        tkui_core_button_top(&appearance, fill, press),
                                        fill,
                                        border,
                                        view->radius,
                                        view->high_contrast ? NULL : &view->theme,
                                        datetime_pixels(view, 4),
                                        TKUI_RELIEF_RAISED - 2 * press,
                                        0))
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (view->focused == target)
    {
        int inset = tkui_raster_internal_max(1, datetime_pixels(view, 2));
        if (bounds.right - bounds.left > inset * 2 && bounds.bottom - bounds.top > inset * 2)
        {
            bounds.left += inset;
            bounds.right -= inset;
            bounds.top += inset;
            bounds.bottom -= inset;
            if (!tkui_raster_focus(surface,
                                   &bounds,
                                   tkui_raster_internal_max(0, view->radius - inset),
                                   view->scale,
                                   &view->theme,
                                   fill,
                                   view->high_contrast))
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
    }
    return tkui_caption_view_draw(view->frame.captions[target], surface, text);
}

/**
 * @brief Draws a date or time panel with its visible fields and action buttons.
 * @param view Borrowed prepared panel snapshot; not NULL.
 * @param surface Borrowed framebuffer initialized with the current panel clip; not NULL.
 * @param now Current animation time in milliseconds modulo 2^32.
 * @return OK for a rendered or clipped panel, ARGUMENT for invalid input, or a render error.
 */
tkui_status tkui_sdl_datetime_view_draw(const tkui_sdl_datetime_view *view,
                                        tkui_raster_surface *surface,
                                        uint32_t now)
{
    tkui_raster_surface target;
    tkui_core_rect clip, bounds;
    tkui_color fill, border, text;
    unsigned mask;
    tkui_status status = TKUI_OK;
    int index;
    if (!view || !view->frame.prepared || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    target = *surface;
    target.clip.left = tkui_raster_internal_max(0, clip.left);
    target.clip.top = tkui_raster_internal_max(0, clip.top);
    target.clip.right = tkui_raster_internal_min(view->frame.width, clip.right);
    target.clip.bottom = tkui_raster_internal_min(view->frame.height, clip.bottom);
    if (target.clip.left >= target.clip.right || target.clip.top >= target.clip.bottom)
    {
        return TKUI_OK;
    }
    mask = view->high_contrast ? 0 : view->style.override_mask;
    fill = mask & TKUI_STYLE_BACKGROUND ? view->style.background : view->theme.surface;
    border = mask & TKUI_STYLE_BORDER ? view->style.border : view->theme.border;
    text = mask & TKUI_STYLE_TEXT
               ? view->style.text
               : tkui_core_contrast_color(
                     &view->theme, view->high_contrast, view->theme.text, fill, 4.5);
    bounds = (tkui_core_rect){ 0, 0, view->frame.width, view->frame.height };
    if (!tkui_raster_theme_box(&target,
                               &bounds,
                               fill,
                               border,
                               view->radius,
                               view->high_contrast ? NULL : &view->theme,
                               datetime_pixels(view, 5),
                               TKUI_RELIEF_RAISED))
    {
        return TKUI_ERROR_PLATFORM;
    }
    for (index = 0; index < view->count && status == TKUI_OK; ++index)
    {
        int field = view->order[index];
        status = tkui_caption_view_draw(view->frame.captions[field], &target, text);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_picker_view_draw(
                view->frame.fields[field], &target, now, view->focused == field);
        }
    }
    for (index = 3; index < 5 && status == TKUI_OK; ++index)
    {
        status = datetime_button(view, &target, index, now);
    }
    return status;
}
