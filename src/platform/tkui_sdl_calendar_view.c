/** @file tkui_sdl_calendar_view.c @brief Custom text and common CPU Calendar models. */
#include "tkui_sdl_calendar_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_date.h>
#include <tactik/core/tkui_raster_marks.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Converts the physical key to an independent Calendar command.
 * @param key A special TKUI_SDL_KEY or Unicode scalar value.
 * @param command Requires command exit; saved for unsupported key.
 * @return 1 for a known command, otherwise 0; the enumeration always contains a valid command.
 */
int tkui_sdl_calendar_command(uint32_t key, tkui_calendar_key_command *command)
{
    switch (key)
    {
        case TKUI_SDL_KEY_LEFT:
            *command = TKUI_CALENDAR_KEY_LEFT;
            return 1;
        case TKUI_SDL_KEY_RIGHT:
            *command = TKUI_CALENDAR_KEY_RIGHT;
            return 1;
        case TKUI_SDL_KEY_UP:
            *command = TKUI_CALENDAR_KEY_UP;
            return 1;
        case TKUI_SDL_KEY_DOWN:
            *command = TKUI_CALENDAR_KEY_DOWN;
            return 1;
        case TKUI_SDL_KEY_HOME:
            *command = TKUI_CALENDAR_KEY_HOME;
            return 1;
        case TKUI_SDL_KEY_END:
            *command = TKUI_CALENDAR_KEY_END;
            return 1;
        case TKUI_SDL_KEY_PAGE_UP:
            *command = TKUI_CALENDAR_KEY_PAGE_UP;
            return 1;
        case TKUI_SDL_KEY_PAGE_DOWN:
            *command = TKUI_CALENDAR_KEY_PAGE_DOWN;
            return 1;
        case TKUI_SDL_KEY_ENTER:
        case ' ':
            *command = TKUI_CALENDAR_KEY_ENTER;
            return 1;
        case TKUI_SDL_KEY_ESCAPE:
            *command = TKUI_CALENDAR_KEY_ESCAPE;
            return 1;
        default:
            return 0;
    }
}

/** @brief Cache indexes and channel numbers; five service codes include NONE without a channel. */
enum
{
    CALENDAR_WEEKDAY = 42,
    CALENDAR_TITLE = 49,
    CALENDAR_TODAY = 50,
    CALENDAR_CAPTIONS = 51,
    CALENDAR_TARGETS = 46
};

/** @brief The caption owns the model and cache; the geometry and attributes do not contain pointers. */
typedef struct calendar_caption
{
    tkui_label_model *model;
    tkui_caption_view *caption;
    tkui_core_rect bounds;
    tkui_calendar_cell_visual visual;
} calendar_caption;

/** @brief All source strings are copied before opening the font and possible font callbacks. */
struct tkui_sdl_calendar_view
{
    tkui_text_font *font;
    tkui_theme theme;
    tkui_style style;
    tkui_calendar_state state;
    tkui_calendar_palette palette;
    tkui_calendar_layout layout;
    tkui_date today;
    calendar_caption captions[CALENDAR_CAPTIONS];
    tkui_motion_channel motion[CALENDAR_TARGETS][2];
    tkui_text_alignment alignment;
    float scale;
    int first_weekday, radius, padding, edge, width, height;
};

/**
 * @brief Converts DIP to physical pixels with renderer size limit.
 * @param view A picture with a correct scale, not NULL.
 * @param value Non-negative DIP size.
 * @return Size 0..32767 px with positive rounding to the nearest integer.
 */
static int calendar_pixels(const tkui_sdl_calendar_view *view, int value)
{
    double pixels = (double)value * view->scale;
    return pixels >= 32767 ? 32767 : (int)(pixels + 0.5);
}

/**
 * @brief Shrinks the rectangle while preserving the pixel of the non-empty cell.
 * @param rect A rectangle with sides 0..32767 px by value.
 * @param padding The non-negative desired offset in physical pixels.
 * @return Nested arranged area; empty area is retained.
 */
static tkui_core_rect calendar_inset(tkui_core_rect rect, int padding)
{
    int size = tkui_raster_internal_min(rect.right - rect.left, rect.bottom - rect.top);
    int inset = size > 0 ? tkui_raster_internal_min(padding, (size - 1) / 2) : 0;
    rect.left += inset;
    rect.top += inset;
    rect.right -= inset;
    rect.bottom -= inset;
    return rect;
}

void tkui_sdl_calendar_view_destroy(tkui_sdl_calendar_view *view)
{
    if (view)
    {
        int index;
        for (index = 0; index < CALENDAR_CAPTIONS; ++index)
        {
            tkui_caption_view_destroy(view->captions[index].caption);
            tkui_label_model_destroy(view->captions[index].model);
        }
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Copy active UTF-8 captions and cell semantics to font callbacks.
 * @param view Partial snapshot with state copy, not NULL.
 * @param labels Borrowing set of localized captions, not NULL.
 * @return OK or strict UTF-8/memory error; destroy releases partial result.
 */
static tkui_status calendar_copy_labels(tkui_sdl_calendar_view *view,
                                        const tkui_sdl_calendar_labels *labels)
{
    int index;
    tkui_status status =
        tkui_label_model_create(labels->title, &view->captions[CALENDAR_TITLE].model);
    if (status == TKUI_OK && view->state.today_visible)
    {
        status = tkui_label_model_create(labels->today, &view->captions[CALENDAR_TODAY].model);
    }
    for (index = 0; status == TKUI_OK && index < 7 && view->state.view == TKUI_CALENDAR_DAYS;
         ++index)
    {
        status = tkui_label_model_create(labels->weekdays[(view->first_weekday + index) % 7],
                                         &view->captions[CALENDAR_WEEKDAY + index].model);
    }
    for (index = 0; status == TKUI_OK && index < (view->state.view == TKUI_CALENDAR_DAYS ? 42 : 12);
         ++index)
    {
        calendar_caption *item = &view->captions[index];
        tkui_date date;
        char number[16];
        const char *text = number;
        if (view->state.view == TKUI_CALENDAR_DAYS)
        {
            if (!tkui_core_calendar_cell_date(&view->state, view->first_weekday, index, &date))
            {
                continue;
            }
            snprintf(number, sizeof(number), "%d", date.day);
            item->visual.available = tkui_core_calendar_selectable(&view->state, date);
            item->visual.selected = tkui_core_date_compare(date, view->state.date) == 0;
            item->visual.marked = tkui_core_date_compare(date, view->today) == 0;
            item->visual.adjacent = date.month != view->state.month;
        }
        else
        {
            if (!tkui_core_calendar_picker_item(&view->state, index, &date))
            {
                continue;
            }
            snprintf(number, sizeof(number), "%d", date.year);
            if (view->state.view == TKUI_CALENDAR_MONTHS)
            {
                text = labels->months[index];
            }
            item->visual.available = tkui_core_calendar_picker_selectable(&view->state, index);
            item->visual.selected =
                date.year == view->state.date.year &&
                (view->state.view == TKUI_CALENDAR_YEARS || date.month == view->state.date.month);
            item->visual.marked =
                date.year == view->state.year &&
                (view->state.view == TKUI_CALENDAR_YEARS || date.month == view->state.month);
        }
        status = tkui_label_model_create(text, &item->model);
    }
    return status;
}

/**
 * @brief Measures all captions, then prepares layout and compact text areas.
 * @param view Partial snapshot with custom models and font, not NULL.
 * @param bounds Borrowed ordered physical borders with sides up to 32767 px.
 * @return OK or text/memory/geometry error; partial result releases destroy.
 */
static tkui_status calendar_prepare(tkui_sdl_calendar_view *view, const tkui_core_rect *bounds)
{
    tkui_calendar_layout_input input = { 0 };
    int index, font_height = 1, row;
    tkui_status status = TKUI_OK;
    for (index = 0; status == TKUI_OK && index < CALENDAR_CAPTIONS; ++index)
    {
        calendar_caption *item = &view->captions[index];
        int width, height;
        if (!item->model)
        {
            continue;
        }
        status = tkui_caption_view_create(item->model, view->font, &item->caption);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_measure(item->caption, &width, &height);
        }
        if (status == TKUI_OK)
        {
            font_height = tkui_raster_internal_max(font_height, height);
        }
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    input.bounds = *bounds;
    input.view = view->state.view;
    input.font_height = font_height;
    input.control_height = calendar_pixels(view, view->theme.control_height);
    input.text_padding = calendar_pixels(view, 4);
    input.padding = view->padding;
    input.edge = view->edge;
    input.today_visible = view->state.today_visible;
    if (!tkui_core_calendar_layout(&input, &view->layout))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    row = tkui_raster_internal_max(input.control_height, font_height + 2 * input.text_padding);
    view->width = tkui_raster_internal_min(32767, calendar_pixels(view, 280) + 2 * view->padding);
    view->height =
        tkui_raster_internal_min(32767,
                                 (7 + !!view->state.today_visible) * row + font_height +
                                     input.text_padding + 2 * view->padding + 2 * view->edge);
    for (index = 0; status == TKUI_OK && index < CALENDAR_CAPTIONS; ++index)
    {
        calendar_caption *item = &view->captions[index];
        tkui_text_alignment alignment = TKUI_TEXT_ALIGN_CENTER;
        if (!item->caption)
        {
            continue;
        }
        if (index < CALENDAR_WEEKDAY)
        {
            tkui_core_calendar_cell_rect(
                view->state.view == TKUI_CALENDAR_DAYS ? &view->layout.grid : &view->layout.picker,
                view->state.view != TKUI_CALENDAR_DAYS,
                index,
                &item->bounds);
        }
        else if (index < CALENDAR_TITLE)
        {
            /* Same rounded columns as in days, but the height belongs to the weekdays string. */
            tkui_core_rect column;
            tkui_core_calendar_cell_rect(&view->layout.grid, 0, index - CALENDAR_WEEKDAY, &column);
            item->bounds = view->layout.weekdays;
            item->bounds.left = column.left;
            item->bounds.right = column.right;
        }
        else if (index == CALENDAR_TITLE)
        {
            item->bounds = view->layout.title;
            alignment = view->alignment;
        }
        else
        {
            item->bounds = view->layout.today;
        }
        status = tkui_caption_view_prepare(item->caption,
                                           &item->bounds,
                                           calendar_pixels(view, 1),
                                           calendar_pixels(view, 1),
                                           alignment);
    }
    return status;
}

tkui_status tkui_sdl_calendar_view_create(const tkui_sdl_calendar_options *options,
                                          tkui_sdl_calendar_view **result)
{
    tkui_sdl_calendar_view *view;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!options || !options->state || !options->labels || !tkui_core_theme_valid(options->theme) ||
        !options->style || !tkui_core_style_valid(options->style) ||
        !(options->scale > 0 && options->scale <= 512) || options->first_weekday < 0 ||
        options->first_weekday > 6 || options->alignment < TKUI_TEXT_ALIGN_LEFT ||
        options->alignment > TKUI_TEXT_ALIGN_RIGHT || options->state->view < TKUI_CALENDAR_DAYS ||
        options->state->view > TKUI_CALENDAR_YEARS ||
        !tkui_core_calendar_selectable(options->state, options->state->date) ||
        !tkui_core_calendar_month_available(
            options->state, options->state->year, options->state->month) ||
        options->bounds.right < options->bounds.left ||
        options->bounds.bottom < options->bounds.top ||
        (int64_t)options->bounds.right - options->bounds.left > 32767 ||
        (int64_t)options->bounds.bottom - options->bounds.top > 32767 ||
        ((options->today.year || options->today.month || options->today.day) &&
         !tkui_core_date_valid(options->today)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view = (tkui_sdl_calendar_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->theme = *options->theme;
    view->style = *options->style;
    view->state = *options->state;
    view->today = options->today;
    view->scale = options->scale;
    view->first_weekday = options->first_weekday;
    view->alignment = options->alignment;
    view->palette = tkui_core_calendar_palette(
        &view->theme, &view->style, options->high_contrast, options->enabled);
    view->radius =
        calendar_pixels(view,
                        !options->high_contrast && (view->style.override_mask & TKUI_STYLE_RADIUS)
                            ? view->style.radius
                            : view->theme.radius);
    view->padding =
        calendar_pixels(view,
                        !options->high_contrast && (view->style.override_mask & TKUI_STYLE_PADDING)
                            ? view->style.padding
                            : 4);
    view->edge = tkui_raster_internal_max(1, calendar_pixels(view, 1));
    status = calendar_copy_labels(view, options->labels);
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
        status = calendar_prepare(view, &options->bounds);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_calendar_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Checks the part for availability without changing the snapshot state.
 * @param view A non-null, initialized snapshot.
 * @param part The index or negative code of the target; other values are not available.
 * @return Unit for the available part of the enabled snapshot, otherwise zero.
 */
static int calendar_available(const tkui_sdl_calendar_view *view, int part)
{
    const tkui_core_rect *bounds;
    if (!view->palette.enabled)
    {
        return 0;
    }
    if (part >= 0)
    {
        return part < (view->state.view == TKUI_CALENDAR_DAYS ? 42 : 12) &&
               view->captions[part].bounds.left < view->captions[part].bounds.right &&
               view->captions[part].bounds.top < view->captions[part].bounds.bottom &&
               view->captions[part].visual.available;
    }
    bounds = part == TKUI_CORE_CALENDAR_PREVIOUS ? &view->layout.previous
             : part == TKUI_CORE_CALENDAR_NEXT   ? &view->layout.next
             : part == TKUI_CORE_CALENDAR_HEADER ? &view->layout.title
                                                 : &view->layout.today;
    if (bounds->left >= bounds->right || bounds->top >= bounds->bottom)
    {
        return 0;
    }
    switch (part)
    {
        case TKUI_CORE_CALENDAR_PREVIOUS:
            return tkui_core_calendar_can_browse(&view->state, -1);
        case TKUI_CORE_CALENDAR_NEXT:
            return tkui_core_calendar_can_browse(&view->state, 1);
        case TKUI_CORE_CALENDAR_HEADER:
            return view->state.view != TKUI_CALENDAR_YEARS;
        case TKUI_CORE_CALENDAR_TODAY:
            return view->state.today_visible &&
                   tkui_core_calendar_selectable(&view->state, view->today);
        default:
            return 0;
    }
}

int tkui_sdl_calendar_view_motion(
    tkui_sdl_calendar_view *view, int hover, int pressed, int enabled, int animate, uint32_t now)
{
    int index, active = 0;
    if (!view)
    {
        return 0;
    }
    enabled = enabled && view->palette.enabled;
    for (index = 0; index < CALENDAR_TARGETS; ++index)
    {
        int part = index < 42 ? index : 40 - index;
        int available = enabled && calendar_available(view, part);
        int channel;
        for (channel = 0; channel < 2; ++channel)
        {
            tkui_motion_channel *motion = &view->motion[index][channel];
            int target = available && part == (channel ? pressed : hover) ? 255 : 0;
            if (!enabled || !animate || view->palette.high_contrast)
            {
                memset(motion, 0, sizeof(*motion));
                motion->from = motion->target = target;
            }
            else
            {
                active |= tkui_motion_retarget(
                    motion, target, channel ? TKUI_PRESS_DURATION_MS : TKUI_HOVER_DURATION_MS, now);
            }
        }
    }
    return active;
}

void tkui_sdl_calendar_view_copy_motion(tkui_sdl_calendar_view *view,
                                        const tkui_sdl_calendar_view *previous)
{
    if (view && previous && view->palette.enabled && !view->palette.high_contrast &&
        view->state.view == previous->state.view && view->state.year == previous->state.year &&
        view->state.month == previous->state.month &&
        view->first_weekday == previous->first_weekday &&
        view->state.today_visible == previous->state.today_visible &&
        tkui_core_date_compare(view->today, previous->today) == 0 &&
        tkui_core_date_compare(view->state.minimum, previous->state.minimum) == 0 &&
        tkui_core_date_compare(view->state.maximum, previous->state.maximum) == 0)
    {
        memcpy(view->motion, previous->motion, sizeof(view->motion));
    }
}

void tkui_sdl_calendar_view_enabled(tkui_sdl_calendar_view *view, int enabled)
{
    if (view)
    {
        view->palette = tkui_core_calendar_palette(
            &view->theme, &view->style, view->palette.high_contrast, enabled);
        if (!enabled)
        {
            memset(view->motion, 0, sizeof(view->motion));
        }
    }
}

int tkui_sdl_calendar_view_hit(const tkui_sdl_calendar_view *view, int x, int y)
{
    return view && view->palette.enabled
               ? tkui_core_calendar_hit(
                     &view->state, &view->layout, view->first_weekday, view->today, x, y)
               : TKUI_CORE_CALENDAR_NONE;
}

tkui_status tkui_sdl_calendar_view_metrics(const tkui_sdl_calendar_view *view,
                                           tkui_calendar_layout *layout,
                                           int *width,
                                           int *height)
{
    if (!view || !layout || !width || !height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *layout = view->layout;
    *width = view->width;
    *height = view->height;
    return TKUI_OK;
}

/**
 * @brief Draws the background of the part and the separately available focus, using the common colors of the current parts.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed surface from clip component, not NULL.
 * @param part The valid cell index is either PREVIOUS/NEXT/HEADER/TODAY.
 * @param bounds The semi-open area of the part with sides 0..32767 px by value.
 * @param appearance Semantic attributes by meaning; transition percentages are taken from the image.
 * @param now Monotonic milliseconds of transition.
 * @param colors Mandatory RGB color output for subsequent caption, not NULL.
 * @return OK or renderer error; no memory allocated.
 */
static tkui_status calendar_draw_part(const tkui_sdl_calendar_view *view,
                                      tkui_raster_surface *surface,
                                      int part,
                                      tkui_core_rect bounds,
                                      tkui_calendar_cell_visual appearance,
                                      uint32_t now,
                                      tkui_calendar_cell_colors *colors)
{
    int index = part >= 0 ? part : 40 - part;
    tkui_core_rect visual = calendar_inset(
        bounds, calendar_pixels(view, part >= 0 && view->state.view != TKUI_CALENDAR_DAYS ? 3 : 2));
    appearance.hover = tkui_motion_sample(&view->motion[index][0], now);
    appearance.pressed = tkui_motion_sample(&view->motion[index][1], now);
    *colors = tkui_core_calendar_cell_colors(&view->theme, &view->palette, &appearance);
    if (bounds.left >= bounds.right || bounds.top >= bounds.bottom)
    {
        return TKUI_OK;
    }
    if (!tkui_raster_box(surface, &visual, colors->fill, colors->border, view->radius) ||
        (appearance.focused && appearance.available && view->palette.enabled &&
         !tkui_raster_focus(surface,
                            &visual,
                            view->radius,
                            view->scale,
                            &view->theme,
                            colors->fill,
                            view->palette.high_contrast)))
    {
        return TKUI_ERROR_PLATFORM;
    }
    return TKUI_OK;
}

/**
 * @brief Draws the calendar surface, navigation, cells and focus state.
 * @param view Borrowed prepared calendar snapshot; not NULL.
 * @param surface Borrowed framebuffer with ancestor and dirty clip; not NULL.
 * @param now Current animation time in milliseconds modulo 2^32.
 * @param focused Non-zero draws the selected or active cell's keyboard focus.
 * @return OK for a rendered or clipped calendar, ARGUMENT for invalid input, or a render error.
 */
tkui_status tkui_sdl_calendar_view_draw(const tkui_sdl_calendar_view *view,
                                        tkui_raster_surface *surface,
                                        uint32_t now,
                                        int focused)
{
    tkui_raster_surface clipped;
    tkui_core_rect clip;
    tkui_calendar_cell_colors colors;
    tkui_calendar_cell_visual appearance = { 0 };
    tkui_status status;
    int index, selected_visible = 0;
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
    if (!tkui_raster_theme_box(&clipped,
                               &view->layout.bounds,
                               view->palette.background,
                               view->palette.border,
                               view->radius,
                               view->palette.high_contrast ? NULL : &view->theme,
                               calendar_pixels(view, 5),
                               TKUI_RELIEF_RAISED))
    {
        return TKUI_ERROR_PLATFORM;
    }
    appearance.available = calendar_available(view, TKUI_CORE_CALENDAR_HEADER);
    status = calendar_draw_part(
        view, &clipped, TKUI_CORE_CALENDAR_HEADER, view->layout.title, appearance, now, &colors);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_draw(view->captions[CALENDAR_TITLE].caption,
                                        &clipped,
                                        view->state.view == TKUI_CALENDAR_YEARS ? view->palette.text
                                                                                : colors.text);
    }
    for (index = 0; status == TKUI_OK && index < 2; ++index)
    {
        int part = index ? TKUI_CORE_CALENDAR_NEXT : TKUI_CORE_CALENDAR_PREVIOUS;
        tkui_core_rect bounds = index ? view->layout.next : view->layout.previous;
        tkui_core_rect visual = calendar_inset(bounds, calendar_pixels(view, 2)), arrow;
        tkui_raster_point points[3];
        appearance.available = calendar_available(view, part);
        status = calendar_draw_part(view, &clipped, part, bounds, appearance, now, &colors);
        if (status == TKUI_OK &&
            tkui_raster_navigation_geometry(
                &visual, calendar_pixels(view, 10), index ? 1 : -1, &arrow, points))
        {
            int thickness =
                tkui_raster_internal_min(tkui_raster_internal_max(1, calendar_pixels(view, 2)),
                                         (arrow.right - arrow.left) / 4);
            if (!tkui_raster_stroke(&clipped, &arrow, points, thickness, colors.text))
            {
                status = TKUI_ERROR_PLATFORM;
            }
        }
    }
    for (index = 0; status == TKUI_OK && index < CALENDAR_TITLE; ++index)
    {
        const calendar_caption *item = &view->captions[index];
        if (!item->caption)
        {
            continue;
        }
        if (index < CALENDAR_WEEKDAY)
        {
            appearance = item->visual;
            appearance.focused = focused && (view->state.view == TKUI_CALENDAR_DAYS
                                                 ? appearance.selected
                                                 : index == view->state.picker_index);
            selected_visible |= appearance.selected;
            status =
                calendar_draw_part(view, &clipped, index, item->bounds, appearance, now, &colors);
        }
        else
        {
            colors.text = view->palette.text;
        }
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_draw(item->caption, &clipped, colors.text);
        }
    }
    if (status == TKUI_OK && view->state.today_visible)
    {
        memset(&appearance, 0, sizeof(appearance));
        appearance.available = calendar_available(view, TKUI_CORE_CALENDAR_TODAY);
        appearance.marked = 1;
        status = calendar_draw_part(
            view, &clipped, TKUI_CORE_CALENDAR_TODAY, view->layout.today, appearance, now, &colors);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_draw(
                view->captions[CALENDAR_TODAY].caption, &clipped, colors.text);
        }
    }
    if (status == TKUI_OK && focused && view->palette.enabled &&
        view->state.view == TKUI_CALENDAR_DAYS && !selected_visible &&
        !tkui_raster_focus(&clipped,
                           &view->layout.bounds,
                           view->radius,
                           view->scale,
                           &view->theme,
                           view->palette.background,
                           view->palette.high_contrast))
    {
        status = TKUI_ERROR_PLATFORM;
    }
    return status;
}
