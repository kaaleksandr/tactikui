/** @file tkui_sdl_tab_view.c @brief CPU snapshot of tabs with common geometry, palette and shapes. */
#include "tkui_sdl_tab_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_tab_visual.h>
#include <tactik/core/tkui_raster_marks.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/** @brief A sortable stable ID link to the original header order. */
typedef struct tab_id_entry
{
    tkui_widget_id id;
    int index;
} tab_id_entry;

/** @brief Independent page headers and channels header hover/press, close hover/press. */
typedef struct tab_entry_view
{
    tkui_style style;
    tkui_label_model *text, *icon;
    tkui_caption_view *caption, *icon_caption;
    tkui_text_font *font;
    tkui_tab_header_size size;
    tkui_tab_header_layout layout;
    tkui_motion_channel motion[4];
    tkui_text_alignment alignment;
    int64_t left;
    int width, own_font, enabled, prepared;
} tab_entry_view;

/** @brief Geometry and all resources of the snapshot; source pages and lines after create are not needed. */
struct tkui_sdl_tab_view
{
    tkui_text_font *font;
    tab_entry_view *items;
    tab_id_entry *ids;
    tkui_theme theme;
    tkui_style style;
    tkui_tab_view_state state;
    tkui_tab_width_limits limits;
    tkui_tab_layout layout;
    tkui_motion_channel buttons[3][2];
    tkui_core_rect bounds;
    tkui_color strip, content, border;
    float scale;
    int high_contrast, enabled, radius, strip_height, padding;
};

/**
 * @brief Compares IDs without subtraction so that extreme unsigned values are not overflown.
 * @param left Borrowed tab_id_entry, not NULL.
 * @param right Borrowed tab_id_entry, not NULL.
 * @return -1, 0 or 1 according to the order of the ID; the records and the order of the pages themselves are not changed.
 */
static int tab_compare_id(const void *left, const void *right)
{
    const tab_id_entry *a = (const tab_id_entry *)left;
    const tab_id_entry *b = (const tab_id_entry *)right;
    return a->id < b->id ? -1 : a->id > b->id ? 1 : 0;
}

/**
 * @brief Converts DIP to physical pixels without overflow and with uniform rounding.
 * @param view A snapshot with a checked scale, not NULL.
 * @param value Non-negative DIP size.
 * @return Rounded size from 0 to 32767 pixels.
 */
static int tab_pixels(const tkui_sdl_tab_view *view, int value)
{
    double pixels = (double)value * view->scale;
    return pixels >= 32767 ? 32767 : (int)(pixels + 0.5);
}

/**
 * @brief Selects the page indentation by its size, radius, and explicit image style.
 * @param view A snapshot of measured fonts, radius and padding, not NULL.
 * @param bounds Verified ordered physical boundaries, not NULL.
 * @return Non-negative frame/content indentation in pixels; captions are not changed.
 */
static int tab_content_padding(const tkui_sdl_tab_view *view, const tkui_core_rect *bounds)
{
    int height = bounds->bottom - bounds->top;
    int radius = tkui_raster_internal_min(view->radius, (bounds->right - bounds->left) / 2);
    int padding = tab_pixels(view,
                             (view->style.override_mask & TKUI_STYLE_PADDING) ? view->style.padding
                                                                              : view->padding);
    radius = tkui_raster_internal_min(
        radius, (height - tkui_raster_internal_min(view->strip_height, height)) / 2);
    return tkui_raster_internal_max(padding, tkui_raster_frame_inset(radius));
}

/**
 * @brief Represents an empty strip for calculating only the area of the page with common geometry.
 * @param context Not used, NULL is allowed.
 * @param available A non-negative viewport width in pixels; not used.
 * @return 0; does not read or modify the snapshot or page sources.
 */
static int tab_empty_total(void *context, int available)
{
    (void)context;
    (void)available;
    return 0;
}

/**
 * @brief Gets the page area for the test layout without changing the finished frame.
 * @param view A non-changeable snapshot with valid font metrics, not NULL.
 * @param bounds Ordered borders with sides up to 32767 pixels, not NULL.
 * @param result A bound output of content, saved on error; alias bounds are allowed.
 * @return OK or ARGUMENT; no memory, callbacks, and text preparation.
 */
tkui_status tkui_sdl_tab_view_content_bounds(const tkui_sdl_tab_view *view,
                                             const tkui_core_rect *bounds,
                                             tkui_core_rect *result)
{
    tkui_tab_layout layout;
    tkui_status status;
    if (!view || !bounds || !result || bounds->right < bounds->left ||
        bounds->bottom < bounds->top || (int64_t)bounds->right - bounds->left > 32767 ||
        (int64_t)bounds->bottom - bounds->top > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_core_tab_layout(bounds,
                                  view->strip_height,
                                  tab_pixels(view, 32),
                                  tab_content_padding(view, bounds),
                                  view->state.add_visible,
                                  tab_empty_total,
                                  NULL,
                                  &layout);
    if (status == TKUI_OK)
    {
        *result = layout.content;
    }
    return status;
}

/**
 * @brief Updates only the keyboard outline without selecting the page and preparing the text.
 * @param view A ready-to-edit snapshot, not NULL.
 * @param target The index of the visible enabled tab, NONE or the available ADD button.
 * @return OK or ARGUMENT; the previous focus is retained on failure.
 */
tkui_status tkui_sdl_tab_view_set_focus(tkui_sdl_tab_view *view, int target)
{
    if (!view || target < TKUI_SDL_TAB_ADD || target >= view->state.count ||
        (target == TKUI_SDL_TAB_ADD && !view->state.add_visible) ||
        (target >= 0 && (!view->items[target].size.visible || !view->items[target].enabled)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view->state.focus = target;
    return TKUI_OK;
}

/**
 * @brief Intersects a copy of the surface with the full boundaries of the part without changing the caller.
 * @param surface A modifiable copy of the surface, not NULL.
 * @param bounds Borrowing physical boundaries, not NULL.
 * @return Returns nothing; an empty clip is allowed.
 */
static void tab_clip(tkui_raster_surface *surface, const tkui_core_rect *bounds)
{
    surface->clip.left = tkui_raster_internal_max(surface->clip.left, bounds->left);
    surface->clip.top = tkui_raster_internal_max(surface->clip.top, bounds->top);
    surface->clip.right = tkui_raster_internal_min(surface->clip.right, bounds->right);
    surface->clip.bottom = tkui_raster_internal_min(surface->clip.bottom, bounds->bottom);
}

/**
 * @brief Allows custom color over semantic with HC priority.
 * @param view The theme snapshot is not NULL.
 * @param style Borrowed valid style, not NULL.
 * @param mask BACKGROUND or BORDER.
 * @param fallback The semantic RGB color of the surface or frame.
 * @return RGB color; custom fields are not read outside the selected mask and in HC.
 */
static tkui_color tab_color(const tkui_sdl_tab_view *view,
                            const tkui_style *style,
                            unsigned mask,
                            tkui_color fallback)
{
    if (!view->high_contrast && (style->override_mask & mask))
    {
        return mask == TKUI_STYLE_BACKGROUND ? style->background : style->border;
    }
    return fallback;
}

/**
 * @brief Releases a complete or partial snapshot in the order of ownership.
 * @param view The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; the ID index and partial resources are released, the source pages
 *     are not affected.
 */
void tkui_sdl_tab_view_destroy(tkui_sdl_tab_view *view)
{
    if (view)
    {
        int index;
        for (index = 0; view->items && index < view->state.count; ++index)
        {
            tab_entry_view *item = &view->items[index];
            tkui_caption_view_destroy(item->caption);
            tkui_caption_view_destroy(item->icon_caption);
            tkui_label_model_destroy(item->text);
            tkui_label_model_destroy(item->icon);
            if (item->own_font)
            {
                tkui_text_font_destroy(item->font);
            }
        }
        tkui_free(view->items);
        tkui_free(view->ids);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Measures the full height of the font by superscript and subscript letters.
 * @param font Borrowed fixed font, not NULL.
 * @param height Required output of physical pixels.
 * @return OK or text/memory error; temporary resources are released on any exit.
 */
static tkui_status tab_probe(tkui_text_font *font, int *height)
{
    tkui_label_model *model = NULL;
    tkui_caption_view *caption = NULL;
    int width;
    tkui_status status = tkui_label_model_create("AgЙру", &model);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(model, font, &caption);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(caption, &width, height);
    }
    tkui_caption_view_destroy(caption);
    tkui_label_model_destroy(model);
    return status;
}

/**
 * @brief Scales the custom captions with all selected fonts to the general layout.
 * @param view A snapshot with independent models and a base font, not NULL.
 * @param path Borrowed font path or NULL for the directory before return.
 * @param face TTC index checked; without path is zero.
 * @param strip_height Required output of natural width of the band in physical pixels.
 * @return OK or error; source models are not read even from font callbacks.
 */
static tkui_status tab_measure(tkui_sdl_tab_view *view,
                               const char *path,
                               int face,
                               int *strip_height)
{
    int index, base_height = 0, maximum = 0;
    tkui_status status = tab_probe(view->font, &base_height);
    maximum = base_height;
    for (index = 0; status == TKUI_OK && index < view->state.count; ++index)
    {
        tab_entry_view *item = &view->items[index];
        int height = base_height, measured_height;
        item->own_font = !!(item->style.override_mask & TKUI_STYLE_FONT);
        item->font = item->own_font ? NULL : view->font;
        if (item->own_font)
        {
            status = tkui_sdl_app_font_open(NULL,
                                            &view->theme,
                                            &item->style,
                                            view->scale,
                                            view->high_contrast,
                                            path,
                                            face,
                                            &item->font);
            if (status == TKUI_OK)
            {
                status = tab_probe(item->font, &height);
            }
        }
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_create(item->text, item->font, &item->caption);
        }
        if (status == TKUI_OK)
        {
            status =
                tkui_caption_view_measure(item->caption, &item->size.text_width, &measured_height);
            if (status == TKUI_OK && measured_height > height)
            {
                height = measured_height;
            }
        }
        if (status == TKUI_OK && item->icon)
        {
            status = tkui_caption_view_create(item->icon, item->font, &item->icon_caption);
            if (status == TKUI_OK)
            {
                status = tkui_caption_view_measure(
                    item->icon_caption, &item->size.icon_width, &measured_height);
                if (status == TKUI_OK && measured_height > height)
                {
                    height = measured_height;
                }
            }
            if (item->size.icon_width < height)
            {
                item->size.icon_width = height;
            }
        }
        item->size.font_height = height;
        if (item->size.visible && height > maximum)
        {
            maximum = height;
        }
    }
    *strip_height = tkui_raster_internal_max(tab_pixels(view, 40), maximum + tab_pixels(view, 12));
    return status;
}

/**
 * @brief Counts widths and prefixes of a single pass after all fonts have been measured.
 * @param context Borrowed own snapshot, not NULL.
 * @param available The non-negative available width in physical pixels.
 * @return Total width with saturation up to INT_MAX; no allocations and model changes.
 */
static int tab_total(void *context, int available)
{
    tkui_sdl_tab_view *view = (tkui_sdl_tab_view *)context;
    int index;
    int64_t total = 0;
    for (index = 0; index < view->state.count; ++index)
    {
        tab_entry_view *item = &view->items[index];
        item->width =
            tkui_core_tab_header_width(&view->state, &item->size, &view->limits, index, available);
        item->left = total;
        total += item->width;
    }
    return total > INT_MAX ? INT_MAX : (int)total;
}

/**
 * @brief Prepares only the bounds that cross the viewport, keeping the full bounds before clipping.
 * @param view The image with the final layout, scroll and measurements, not NULL.
 * @return OK or FORMAT/caption error; partial resources are released by destroy.
 */
static tkui_status tab_prepare(tkui_sdl_tab_view *view)
{
    int index;
    for (index = 0; index < view->state.count; ++index)
    {
        tab_entry_view *item = &view->items[index];
        tkui_tab_header_placement placement = { 0 };
        int64_t left = (int64_t)view->layout.viewport.left + item->left - view->state.scroll;
        tkui_status status;
        if (!item->width || left >= view->layout.viewport.right ||
            left + item->width <= view->layout.viewport.left ||
            view->layout.strip.bottom <= view->layout.strip.top)
        {
            continue;
        }
        if (left < INT_MIN || left + item->width > INT_MAX)
        {
            return TKUI_ERROR_FORMAT;
        }
        placement.bounds = view->layout.strip;
        placement.bounds.left = (int)left;
        placement.bounds.right = (int)(left + item->width);
        placement.font_height = item->size.font_height;
        placement.padding = item->size.padding;
        placement.icon_width = item->size.icon_width;
        placement.close_size = view->limits.close;
        placement.close_inset = tab_pixels(view, 4);
        placement.icon_gap = view->limits.icon_gap;
        placement.text_gap = tab_pixels(view, 2);
        placement.show_close = tkui_core_tab_close_visible(
            view->state.width_mode, view->state.current, index, item->size.closable);
        placement.has_icon = item->size.has_icon;
        placement.compact =
            view->state.width_mode == TKUI_TAB_WIDTH_COMPACT && index != view->state.current;
        status = tkui_core_tab_header_layout(&placement, &item->layout);
        if (status == TKUI_OK && item->layout.text.right > item->layout.text.left &&
            item->layout.text.bottom > item->layout.text.top)
        {
            status =
                tkui_caption_view_prepare(item->caption, &item->layout.text, 0, 0, item->alignment);
        }
        if (status == TKUI_OK && item->icon_caption &&
            item->layout.icon.right > item->layout.icon.left &&
            item->layout.icon.bottom > item->layout.icon.top)
        {
            status = tkui_caption_view_prepare(
                item->icon_caption, &item->layout.icon, 0, 0, TKUI_TEXT_ALIGN_CENTER);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        item->prepared = 1;
    }
    return TKUI_OK;
}

/**
 * @brief Copy the headers and prepare an independent strip with common geometry and real fonts.
 * @param entries An array of state.count items; NULL is allowed if zero. text is not NULL,
 *     icon/style is allowed NULL for empty icon/style; strings are strict UTF-8, alignment
 *     LEFT/CENTER/RIGHT. Each id is non-zero and unique; the input page order is preserved.
 * @param options Not NULL; theme/style/state is allowed, scale (0.512), sides bounds 0..32767
 *     px, padding is non-negative in DIP, state.scroll >= 0. path/face corresponds to
 *     font_open.
 * @param result Required possessive output; NULL on failure, destroy required.
 * @return OK or ARGUMENT/MEMORY/text error; source and its data are not retained after return.
 */
tkui_status tkui_sdl_tab_view_create(const tkui_sdl_tab_entry *entries,
                                     const tkui_sdl_tab_options *options,
                                     tkui_sdl_tab_view **result)
{
    tkui_sdl_tab_view *view;
    tkui_status status = TKUI_OK;
    int index, strip_height = 0, padding;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!options || !options->state || options->state->count < 0 ||
        (options->state->count && !entries) || !tkui_core_theme_valid(options->theme) ||
        !options->style || !tkui_core_style_valid(options->style) ||
        !(options->scale > 0 && options->scale <= 512) || options->padding < 0 ||
        options->state->scroll < 0 || options->state->current < -1 ||
        options->state->current >= options->state->count ||
        options->state->focus < TKUI_SDL_TAB_NEXT ||
        options->state->focus >= options->state->count ||
        options->state->width_mode < TKUI_TAB_WIDTH_EQUAL ||
        options->state->width_mode > TKUI_TAB_WIDTH_COMPACT ||
        options->bounds.right < options->bounds.left ||
        options->bounds.bottom < options->bounds.top ||
        (int64_t)options->bounds.right - options->bounds.left > 32767 ||
        (int64_t)options->bounds.bottom - options->bounds.top > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((size_t)options->state->count > SIZE_MAX / sizeof(tab_entry_view) ||
        (size_t)options->state->count > SIZE_MAX / sizeof(tab_id_entry))
    {
        return TKUI_ERROR_MEMORY;
    }
    view = (tkui_sdl_tab_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->state = *options->state;
    view->theme = *options->theme;
    view->style = *options->style;
    view->scale = options->scale;
    view->high_contrast = !!options->high_contrast;
    view->enabled = !!options->enabled;
    view->bounds = options->bounds;
    if (view->state.count)
    {
        view->items =
            (tab_entry_view *)tkui_alloc((size_t)view->state.count * sizeof(*view->items));
        if (!view->items)
        {
            status = TKUI_ERROR_MEMORY;
        }
        if (status == TKUI_OK)
        {
            view->ids = (tab_id_entry *)tkui_alloc((size_t)view->state.count * sizeof(*view->ids));
            if (!view->ids)
            {
                status = TKUI_ERROR_MEMORY;
            }
        }
    }
    /* The index checks uniqueness in O(n log n) without rearranging pages and their resources. */
    if (status == TKUI_OK && view->state.count)
    {
        for (index = 0; index < view->state.count; ++index)
        {
            view->ids[index].id = entries[index].id;
            view->ids[index].index = index;
        }
        qsort(view->ids, (size_t)view->state.count, sizeof(*view->ids), tab_compare_id);
        for (index = 0; index < view->state.count; ++index)
        {
            if (!view->ids[index].id || (index && view->ids[index - 1].id == view->ids[index].id))
            {
                status = TKUI_ERROR_ARGUMENT;
                break;
            }
        }
    }
    for (index = 0; status == TKUI_OK && index < view->state.count; ++index)
    {
        tab_entry_view *item = &view->items[index];
        if (!entries[index].id || !entries[index].text ||
            (entries[index].style && !tkui_core_style_valid(entries[index].style)) ||
            entries[index].alignment < TKUI_TEXT_ALIGN_LEFT ||
            entries[index].alignment > TKUI_TEXT_ALIGN_RIGHT)
        {
            status = TKUI_ERROR_ARGUMENT;
            break;
        }
        if (entries[index].style)
        {
            item->style = *entries[index].style;
        }
        item->alignment = entries[index].alignment;
        item->enabled = !!entries[index].enabled;
        item->size.visible = !!entries[index].visible;
        item->size.closable = !!entries[index].closable;
        item->size.has_icon = entries[index].icon && entries[index].icon[0];
        item->size.padding = tab_pixels(
            view, item->style.override_mask & TKUI_STYLE_PADDING ? item->style.padding : 12);
        status = tkui_label_model_create(entries[index].text, &item->text);
        if (status == TKUI_OK && item->size.has_icon)
        {
            status = tkui_label_model_create(entries[index].icon, &item->icon);
        }
    }
    /* All strings and styles are copied to the possible reentry of the font resolver. */
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_font_open(NULL,
                                        &view->theme,
                                        &view->style,
                                        view->scale,
                                        view->high_contrast,
                                        options->path,
                                        options->face,
                                        &view->font);
    }
    if (status == TKUI_OK)
    {
        status = tab_measure(view, options->path, options->face, &strip_height);
    }
    view->limits.minimum = tab_pixels(view, 96);
    view->limits.equal_maximum = tab_pixels(view, 240);
    view->limits.maximum = tab_pixels(view, 280);
    view->limits.compact = tab_pixels(view, 48);
    view->limits.icon_gap = tab_pixels(view, 8);
    view->limits.close = tab_pixels(view, 28);
    view->radius =
        tab_pixels(view,
                   !view->high_contrast && (view->style.override_mask & TKUI_STYLE_RADIUS)
                       ? view->style.radius
                       : view->theme.radius);
    view->strip_height = strip_height;
    view->padding = options->padding;
    padding = tab_content_padding(view, &view->bounds);
    if (status == TKUI_OK)
    {
        status = tkui_core_tab_layout(&view->bounds,
                                      strip_height,
                                      tab_pixels(view, 32),
                                      padding,
                                      view->state.add_visible,
                                      tab_total,
                                      view,
                                      &view->layout);
    }
    if (status == TKUI_OK)
    {
        int available = view->layout.viewport.right - view->layout.viewport.left;
        int maximum = tkui_raster_internal_max(0, view->layout.total_width - available);
        if (view->state.scroll > maximum)
        {
            view->state.scroll = maximum;
        }
        /* Navigation reveals the focus regardless of the selected document and its Compact width. */
        int reveal = options->reveal_focus ? view->state.focus : view->state.current;
        if ((options->reveal_current || options->reveal_focus) && reveal >= 0)
        {
            const tab_entry_view *item = &view->items[reveal];
            if (item->size.visible)
            {
                view->state.scroll = tkui_core_tab_reveal_scroll(view->state.scroll,
                                                                 available,
                                                                 view->layout.total_width,
                                                                 item->left,
                                                                 item->width);
            }
        }
        status = tab_prepare(view);
    }
    view->strip = tab_color(view, &view->style, TKUI_STYLE_BACKGROUND, view->theme.background);
    view->content = tab_color(view, &view->style, TKUI_STYLE_BACKGROUND, view->theme.surface);
    view->border = tab_color(view,
                             &view->style,
                             TKUI_STYLE_BORDER,
                             view->high_contrast ? view->theme.control_border : view->theme.border);
    if (status == TKUI_OK && view->state.current >= 0 &&
        view->items[view->state.current].size.visible)
    {
        const tkui_style *selected = &view->items[view->state.current].style;
        view->content = tab_color(view, selected, TKUI_STYLE_BACKGROUND, view->content);
        view->border = tab_color(view, selected, TKUI_STYLE_BORDER, view->border);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_tab_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Reads calculated strip/page geometry and limited scroll.
 * @param view A non-null, initialized snapshot.
 * @param result Required output of physical metrics, saved on error.
 * @param scroll Mandatory output of actual offset in pixels, saved on error.
 * @return OK or ARGUMENT; no memory and no events.
 */
tkui_status tkui_sdl_tab_view_metrics(const tkui_sdl_tab_view *view,
                                      tkui_tab_layout *result,
                                      int *scroll)
{
    if (!view || !result || !scroll)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = view->layout;
    *scroll = view->state.scroll;
    return TKUI_OK;
}

/**
 * @brief Clips a rendered tab header to the strip viewport.
 * @param view Borrowed strip snapshot or NULL.
 * @param index Zero-based logical tab index.
 * @param result Required output rectangle in window framebuffer pixels, preserved on failure.
 * @return Nonzero for a visible header, zero for an invalid index or clipped header.
 */
int tkui_sdl_tab_view_header_bounds(const tkui_sdl_tab_view *view,
                                    int index,
                                    tkui_core_rect *result)
{
    tkui_core_rect bounds;
    if (!view || index < 0 || index >= view->state.count || !view->items[index].prepared)
    {
        return 0;
    }
    bounds = view->items[index].layout.tab;
    bounds.left = tkui_raster_internal_max(bounds.left, view->layout.viewport.left);
    bounds.right = tkui_raster_internal_min(bounds.right, view->layout.viewport.right);
    if (bounds.left >= bounds.right || bounds.top >= bounds.bottom)
    {
        return 0;
    }
    *result = bounds;
    return 1;
}

/**
 * @brief Checks the semi-open entry of a point into a rectangle.
 * @param bounds Borrowing area of physical pixels, not NULL.
 * @param x Horizontal coordinate.
 * @param y Vertical coordinate.
 * @return 1 within a non-empty area, otherwise 0.
 */
static int tab_contains(const tkui_core_rect *bounds, int x, int y)
{
    return x >= bounds->left && x < bounds->right && y >= bounds->top && y < bounds->bottom;
}

/**
 * @brief Reads the geometry and availability of the service button lane.
 * @param view A non-null, initialized snapshot.
 * @param index 0 — previous, 1 — next, 2 — add.
 * @param enabled Required accessibility output, including scroll edges.
 * @return Borrowed rectangle; ownership is not transferred.
 */
static const tkui_core_rect *tab_button(const tkui_sdl_tab_view *view, int index, int *enabled)
{
    int available = view->layout.viewport.right - view->layout.viewport.left;
    int maximum = tkui_raster_internal_max(0, view->layout.total_width - available);
    *enabled = view->enabled && (index == 0   ? view->state.scroll > 0
                                 : index == 1 ? view->state.scroll < maximum
                                              : view->state.add_visible);
    return index == 0   ? &view->layout.previous
           : index == 1 ? &view->layout.next
                        : &view->layout.add;
}

/**
 * @brief Returns the visible accessible part below the dot, excluding the page content.
 * @param view The finished snapshot is either NULL.
 * @param x The horizontal coordinate of the framebuffer in physical pixels.
 * @param y The vertical coordinate of the framebuffer in physical pixels.
 * @param close Mandatory output of the closing sign; on failure is zero.
 * @return Header index, ADD/PREVIOUS/NEXT or NONE; takes into account clipping and disabled.
 */
int tkui_sdl_tab_view_hit(const tkui_sdl_tab_view *view, int x, int y, int *close)
{
    int index;
    if (!close)
    {
        return TKUI_SDL_TAB_NONE;
    }
    *close = 0;
    if (!view || !view->enabled || !tab_contains(&view->layout.strip, x, y))
    {
        return TKUI_SDL_TAB_NONE;
    }
    for (index = 0; index < 3; ++index)
    {
        int enabled;
        const tkui_core_rect *bounds = tab_button(view, index, &enabled);
        if (enabled && tab_contains(bounds, x, y))
        {
            return index == 0   ? TKUI_SDL_TAB_PREVIOUS
                   : index == 1 ? TKUI_SDL_TAB_NEXT
                                : TKUI_SDL_TAB_ADD;
        }
    }
    if (!tab_contains(&view->layout.viewport, x, y))
    {
        return TKUI_SDL_TAB_NONE;
    }
    for (index = 0; index < view->state.count; ++index)
    {
        const tab_entry_view *item = &view->items[index];
        if (item->prepared && item->enabled && tab_contains(&item->layout.tab, x, y))
        {
            *close = tab_contains(&item->layout.close, x, y);
            return index;
        }
    }
    return TKUI_SDL_TAB_NONE;
}

/**
 * @brief Changes the target of a channel or immediately ends it according to the animation policy.
 * @param channel Borrowed own channel, not NULL.
 * @param target Degree 0 or 255.
 * @param duration The duration of the new transition, in milliseconds.
 * @param now Monotonic time by modulo 2^32.
 * @param animate A non-zero value allows the transition, zero immediately publishes the target.
 * @return 1 if transition is active, otherwise 0.
 */
static int tab_motion(
    tkui_motion_channel *channel, int target, uint32_t duration, uint32_t now, int animate)
{
    if (!animate)
    {
        memset(channel, 0, sizeof(*channel));
        channel->from = channel->target = target;
        return 0;
    }
    return tkui_motion_retarget(channel, target, duration, now);
}

/**
 * @brief Redirects the header/close and three service button channels from their current values.
 * @param view A non-null, initialized snapshot.
 * @param hover Index or service target; NONE removes guidance.
 * @param hover_close A non-zero value highlights the hover close button of the header.
 * @param pressed Index or service target; NONE releases the press.
 * @param pressed_close A non-zero value highlights the pressed close button of the header.
 * @param enabled The total availability of the component and ancestors.
 * @param animate A non-zero value allows 120/85 ms transitions; HC always disables them.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1, if the next frame is needed, otherwise 0; no timers are created.
 */
int tkui_sdl_tab_view_motion(tkui_sdl_tab_view *view,
                             int hover,
                             int hover_close,
                             int pressed,
                             int pressed_close,
                             int enabled,
                             int animate,
                             uint32_t now)
{
    int index, channel, active = 0;
    view->enabled = !!enabled;
    animate = animate && enabled && !view->high_contrast;
    for (index = 0; index < view->state.count; ++index)
    {
        tab_entry_view *item = &view->items[index];
        int available = enabled && item->enabled && item->prepared;
        for (channel = 0; channel < 4; ++channel)
        {
            int close = channel >= 2, press = channel % 2;
            int part_available =
                available && (!close || (item->layout.close.right > item->layout.close.left &&
                                         item->layout.close.bottom > item->layout.close.top));
            int target =
                part_available && (press ? pressed == index && (pressed_close != 0) == close
                                         : hover == index && (hover_close != 0) == close)
                    ? 255
                    : 0;
            active |= tab_motion(&item->motion[channel],
                                 target,
                                 press ? TKUI_PRESS_DURATION_MS : TKUI_HOVER_DURATION_MS,
                                 now,
                                 animate && part_available);
        }
    }
    for (index = 0; index < 3; ++index)
    {
        int available, target = index == 0   ? TKUI_SDL_TAB_PREVIOUS
                                : index == 1 ? TKUI_SDL_TAB_NEXT
                                             : TKUI_SDL_TAB_ADD;
        const tkui_core_rect *bounds = tab_button(view, index, &available);
        available = available && bounds->right > bounds->left && bounds->bottom > bounds->top;
        active |= tab_motion(&view->buttons[index][0],
                             available && hover == target ? 255 : 0,
                             TKUI_HOVER_DURATION_MS,
                             now,
                             animate && available);
        active |= tab_motion(&view->buttons[index][1],
                             available && pressed == target ? 255 : 0,
                             TKUI_PRESS_DURATION_MS,
                             now,
                             animate && available);
    }
    return active;
}

/**
 * @brief Saves state channels when atomic replacing a snapshot by stable page IDs.
 * @param view New snapshot, not NULL.
 * @param previous Old snapshot or NULL; ownership and geometry remain unchanged.
 * @return Returns nothing; new pages start without a transition. Linear index merge does not
 *     allocate memory and is not dependent on tab order.
 */
void tkui_sdl_tab_view_copy_motion(tkui_sdl_tab_view *view, const tkui_sdl_tab_view *previous)
{
    if (previous && previous != view)
    {
        int index = 0, old = 0;
        /* Both indexes are sorted: deleted and new IDs are passed in one pass. */
        while (index < view->state.count && old < previous->state.count)
        {
            if (view->ids[index].id < previous->ids[old].id)
            {
                ++index;
            }
            else if (view->ids[index].id > previous->ids[old].id)
            {
                ++old;
            }
            else
            {
                memcpy(view->items[view->ids[index].index].motion,
                       previous->items[previous->ids[old].index].motion,
                       sizeof(view->items[0].motion));
                ++index;
                ++old;
            }
        }
        memcpy(view->buttons, previous->buttons, sizeof(view->buttons));
    }
}

/**
 * @brief Draws a general plus, close or side arrow with two/one smoothed dashes.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowing surface from clip part, not NULL.
 * @param bounds Full physical slot boundaries, not NULL.
 * @param kind 0 – plus, 2 – close, -1/1 – left/right arrow.
 * @param color The allowed RGB color of the symbol.
 * @return OK or PLATFORM; too small slot is skipped without error.
 */
static tkui_status tab_symbol(const tkui_sdl_tab_view *view,
                              tkui_raster_surface *surface,
                              const tkui_core_rect *bounds,
                              int kind,
                              tkui_color color)
{
    int size, thickness;
    if (kind == 0 || kind == 2)
    {
        tkui_raster_point points[2][3];
        int index;
        if (!tkui_raster_cross_geometry(bounds, tab_pixels(view, 10), kind == 2, &size, points))
        {
            return TKUI_OK;
        }
        thickness =
            tkui_raster_internal_min(tkui_raster_internal_max(1, tab_pixels(view, 1)), size / 4);
        for (index = 0; index < 2; ++index)
        {
            if (!tkui_raster_stroke(surface, bounds, points[index], thickness, color))
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
    }
    else
    {
        tkui_core_rect arrow;
        tkui_raster_point points[3];
        if (!tkui_raster_navigation_geometry(bounds, tab_pixels(view, 10), kind, &arrow, points))
        {
            return TKUI_OK;
        }
        size = arrow.right - arrow.left;
        thickness =
            tkui_raster_internal_min(tkui_raster_internal_max(1, tab_pixels(view, 2)), size / 4);
        if (!tkui_raster_stroke(surface, &arrow, points, thickness, color))
        {
            return TKUI_ERROR_PLATFORM;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Draws a tab header with a separate rounded underline inside the bar.
 * @param view A non-null, initialized snapshot.
 * @param index The index of the prepared heading is checked.
 * @param surface Borrowed framebuffer from clip component/dirty, not NULL.
 * @param now Monotonic millisecond transitions.
 * @param focused A non-zero value allows the selected keyboard target outline.
 * @return OK or renderer/caption error; no memory and events.
 */
static tkui_status tab_draw_header(const tkui_sdl_tab_view *view,
                                   int index,
                                   tkui_raster_surface *surface,
                                   uint32_t now,
                                   int focused)
{
    const tab_entry_view *item = &view->items[index];
    tkui_raster_surface clipped = *surface;
    tkui_core_rect shape = item->layout.tab;
    int selected = index == view->state.current && item->size.visible;
    int available = view->enabled && item->enabled;
    int radius = !view->high_contrast && (item->style.override_mask & TKUI_STYLE_RADIUS)
                     ? tab_pixels(view, item->style.radius)
                     : view->radius;
    int content_height = tkui_raster_internal_max(
        item->size.font_height, item->layout.close.bottom - item->layout.close.top);
    int spare_height = tkui_raster_internal_max(0, shape.bottom - shape.top - content_height);
    int inset_y = tkui_raster_internal_min(tab_pixels(view, 4), spare_height / 2);
    int inset_x = tkui_raster_internal_min(tab_pixels(view, 2), item->size.padding);
    tkui_color selected_fill =
        tab_color(view,
                  &view->style,
                  TKUI_STYLE_BACKGROUND,
                  view->high_contrast ? view->theme.accent : view->theme.surface_raised);
    tkui_color fill = tab_color(
        view, &item->style, TKUI_STYLE_BACKGROUND, selected ? selected_fill : view->strip);
    tkui_color text, border;
    tkui_status status = TKUI_OK;
    int press = tkui_motion_sample(&item->motion[1], now);
    const tkui_theme *lighting = !view->high_contrast && available ? &view->theme : NULL;
    /* The text, the close button and the hit zone retain the measured dimensions even at the minimum
     * height of the strip. */
    inset_x = tkui_raster_internal_min(inset_x, (shape.right - shape.left) / 4);
    shape.left += inset_x;
    shape.right -= inset_x;
    shape.top += inset_y;
    shape.bottom -= inset_y;
    radius = tkui_raster_internal_min(
        radius, tkui_raster_internal_min(shape.right - shape.left, shape.bottom - shape.top) / 2);
    if (!selected)
    {
        fill = tkui_core_tab_fill(&view->theme,
                                  fill,
                                  view->high_contrast,
                                  available,
                                  tkui_motion_sample(&item->motion[0], now),
                                  press);
    }
    text = tkui_core_tab_text(
        &view->theme, &view->style, &item->style, fill, view->high_contrast, available);
    border = tab_color(view, &item->style, TKUI_STYLE_BORDER, selected ? view->border : fill);
    tab_clip(&clipped, &view->layout.viewport);
    if (!tkui_raster_theme_box(&clipped,
                               &shape,
                               fill,
                               border,
                               radius,
                               lighting,
                               tab_pixels(view, 4),
                               selected ? TKUI_RELIEF_RAISED - press : -press))
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (selected && lighting && lighting->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC)
    {
        int inset = radius / 2 + tab_pixels(view, 2);
        int thickness = tkui_raster_internal_max(1, tab_pixels(view, 2));
        if (shape.right - shape.left > 2 * inset && shape.bottom - shape.top > 2 * thickness)
        {
            tkui_core_rect line = { shape.left + inset,
                                    shape.bottom - 2 * thickness,
                                    shape.right - inset,
                                    shape.bottom - thickness };
            tkui_color mark = tkui_core_contrast_color(lighting, 0, lighting->accent, fill, 3.0);
            if (!tkui_raster_box(&clipped, &line, mark, mark, thickness / 2))
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
    }
    if (focused && available && view->state.focus == index &&
        !tkui_raster_focus(
            &clipped, &shape, radius, view->scale, &view->theme, fill, view->high_contrast))
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (item->icon_caption && item->layout.icon.right > item->layout.icon.left &&
        item->layout.icon.bottom > item->layout.icon.top)
    {
        status = tkui_caption_view_draw(item->icon_caption, &clipped, text);
    }
    if (status == TKUI_OK && item->layout.text.right > item->layout.text.left &&
        item->layout.text.bottom > item->layout.text.top)
    {
        status = tkui_caption_view_draw(item->caption, &clipped, text);
    }
    if (status == TKUI_OK && item->layout.close.right > item->layout.close.left &&
        item->layout.close.bottom > item->layout.close.top)
    {
        tkui_color close_fill = tkui_core_tab_fill(&view->theme,
                                                   fill,
                                                   view->high_contrast,
                                                   available,
                                                   tkui_motion_sample(&item->motion[2], now),
                                                   tkui_motion_sample(&item->motion[3], now));
        text = tkui_core_tab_text(
            &view->theme, &view->style, &item->style, close_fill, view->high_contrast, available);
        if (!tkui_raster_box(&clipped, &item->layout.close, close_fill, close_fill, radius))
        {
            return TKUI_ERROR_PLATFORM;
        }
        status = tab_symbol(view, &clipped, &item->layout.close, 2, text);
    }
    return status;
}

/**
 * @brief Draws the themed page frame, headers and service buttons with common shapes and captions.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed framebuffer from ancestor/dirty clip, not NULL; fields are preserved.
 * @param now Monotonic milliseconds modulo 2^32 for transitions.
 * @param focused A non-zero value indicates the keyboard focus state.focus.
 * @return OK or renderer/caption error; no memory, events, or source page reading.
 */
tkui_status tkui_sdl_tab_view_draw(const tkui_sdl_tab_view *view,
                                   tkui_raster_surface *surface,
                                   uint32_t now,
                                   int focused)
{
    tkui_raster_surface clipped;
    tkui_core_rect clip, panel;
    int index, focus_drawn = 0;
    if (!view || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    clipped = *surface;
    tab_clip(&clipped, &view->bounds);
    if (clipped.clip.left >= clipped.clip.right || clipped.clip.top >= clipped.clip.bottom)
    {
        return TKUI_OK;
    }
    if (view->layout.strip.bottom > view->layout.strip.top &&
        !tkui_raster_box(&clipped, &view->layout.strip, view->strip, view->strip, 0))
    {
        return TKUI_ERROR_PLATFORM;
    }
    panel = view->bounds;
    panel.top = view->layout.strip.bottom;
    if (panel.bottom > panel.top &&
        !tkui_raster_theme_box(&clipped,
                               &panel,
                               view->content,
                               view->border,
                               view->radius,
                               view->enabled && !view->high_contrast ? &view->theme : NULL,
                               tab_pixels(view, 4),
                               TKUI_RELIEF_INSET))
    {
        return TKUI_ERROR_PLATFORM;
    }
    for (index = 0; index < view->state.count; ++index)
    {
        const tab_entry_view *item = &view->items[index];
        if (item->prepared)
        {
            tkui_status status = tab_draw_header(view, index, &clipped, now, focused);
            if (status != TKUI_OK)
            {
                return status;
            }
            if (view->enabled && item->enabled && view->state.focus == index)
            {
                focus_drawn = 1;
            }
        }
    }
    for (index = 0; index < 3; ++index)
    {
        int available, part = index == 0   ? TKUI_SDL_TAB_PREVIOUS
                              : index == 1 ? TKUI_SDL_TAB_NEXT
                                           : TKUI_SDL_TAB_ADD;
        const tkui_core_rect *bounds = tab_button(view, index, &available);
        tkui_color fill, text;
        tkui_status status;
        if (bounds->right <= bounds->left || bounds->bottom <= bounds->top)
        {
            continue;
        }
        fill = tkui_core_tab_fill(&view->theme,
                                  view->strip,
                                  view->high_contrast,
                                  available,
                                  tkui_motion_sample(&view->buttons[index][0], now),
                                  tkui_motion_sample(&view->buttons[index][1], now));
        text = tkui_core_tab_text(
            &view->theme, &view->style, &view->style, fill, view->high_contrast, available);
        if (!tkui_raster_box(&clipped, bounds, fill, fill, view->radius))
        {
            return TKUI_ERROR_PLATFORM;
        }
        status = tab_symbol(view, &clipped, bounds, index == 2 ? 0 : index == 0 ? -1 : 1, text);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (available && view->state.focus == part)
        {
            focus_drawn = 1;
            if (focused && !tkui_raster_focus(&clipped,
                                              bounds,
                                              view->radius,
                                              view->scale,
                                              &view->theme,
                                              fill,
                                              view->high_contrast))
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
    }
    if (focused && view->enabled && !focus_drawn &&
        view->layout.strip.bottom > view->layout.strip.top &&
        !tkui_raster_focus(&clipped,
                           &view->layout.strip,
                           view->radius,
                           view->scale,
                           &view->theme,
                           view->strip,
                           view->high_contrast))
    {
        return TKUI_ERROR_PLATFORM;
    }
    return TKUI_OK;
}
