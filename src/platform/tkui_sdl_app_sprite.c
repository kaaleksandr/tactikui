/** @file tkui_sdl_app_sprite.c @brief Decoded sprite themes for the SDL component renderer. */
#include "tkui_sdl_app_sprite_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_image_decode.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_raster_image.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/** @brief Decoded premultiplied pixels and a sorted region map. */
struct tkui_sdl_sprite_atlas
{
    uint32_t *pixels;
    int width;
    int dpi;
    size_t count;
    tkui_sprite_region regions[];
};

/**
 * @brief Compares two region keys in kind, part and state order.
 * @param first Borrowed validated region or lookup key; not NULL.
 * @param second Borrowed validated region; not NULL.
 * @return Negative, zero or positive according to key order.
 */
static int sprite_compare(const void *first, const void *second)
{
    const tkui_sprite_region *left = (const tkui_sprite_region *)first;
    const tkui_sprite_region *right = (const tkui_sprite_region *)second;
    if (left->kind != right->kind)
    {
        return (int)left->kind - (int)right->kind;
    }
    if (left->part != right->part)
    {
        return (int)left->part - (int)right->part;
    }
    return (int)left->state - (int)right->state;
}

/**
 * @brief Looks up a region by its exact component part and state.
 * @param atlas Borrowed atlas with a sorted region map; not NULL.
 * @param kind Requested widget kind.
 * @param part Requested component part.
 * @param state Requested combination of supported state flags.
 * @return Borrowed region until replacement of the atlas, or NULL for no mapping.
 */
static const tkui_sprite_region *sprite_region(const tkui_sdl_sprite_atlas *atlas,
                                               tkui_widget_kind kind,
                                               tkui_sprite_part part,
                                               unsigned state)
{
    const tkui_sprite_region key = { kind, part, state, { 0, 0, 0, 0 }, 0, 0, 0, 0 };
    return (const tkui_sprite_region *)bsearch(
        &key, atlas->regions, atlas->count, sizeof(*atlas->regions), sprite_compare);
}

/**
 * @brief Checks whether the renderer exposes a given component part and visual state.
 * @param region Borrowed region description; not NULL, may contain invalid enums.
 * @return 1 if supported by the component's drawing path, otherwise 0.
 */
static int sprite_key_valid(const tkui_sprite_region *region)
{
    const unsigned selection_mask = TKUI_SPRITE_CHECKED | TKUI_SPRITE_INDETERMINATE;
    const unsigned selection = region->state & selection_mask;
    const unsigned interaction = region->state & ~selection_mask;
    const tkui_widget_kind kind = region->kind;
    const tkui_sprite_part part = region->part;
    if ((selection == TKUI_SPRITE_CHECKED && kind != TKUI_CHECKBOX && kind != TKUI_RADIO_BUTTON &&
         kind != TKUI_TOGGLE_BUTTON && kind != TKUI_TOGGLE_SPLIT_BUTTON &&
         kind != TKUI_TOGGLE_SWITCH) ||
        (selection == TKUI_SPRITE_INDETERMINATE && kind != TKUI_CHECKBOX &&
         kind != TKUI_PROGRESS_BAR) ||
        selection == selection_mask)
    {
        return 0;
    }
    if (interaction == TKUI_SPRITE_HOVER || interaction == TKUI_SPRITE_PRESSED)
    {
        if (!tkui_core_button_is_kind(kind) && kind != TKUI_CHECKBOX && kind != TKUI_RADIO_BUTTON &&
            kind != TKUI_SLIDER && kind != TKUI_TOGGLE_SWITCH)
        {
            return 0;
        }
    }
    else if (interaction != TKUI_SPRITE_NORMAL && interaction != TKUI_SPRITE_DISABLED)
    {
        return 0;
    }
    switch (part)
    {
        case TKUI_SPRITE_BODY:
            return tkui_core_button_is_kind(kind) || kind == TKUI_BADGE || kind == TKUI_EDIT_LINE ||
                   kind == TKUI_COMBO_BOX || kind == TKUI_NUMBER_BOX || kind == TKUI_LABEL ||
                   kind == TKUI_WINDOW || kind == TKUI_COLUMN_LAYOUT || kind == TKUI_ROW_LAYOUT ||
                   kind == TKUI_GRID_LAYOUT || kind == TKUI_FORM_LAYOUT;
        case TKUI_SPRITE_TRACK:
            return kind == TKUI_SLIDER || kind == TKUI_PROGRESS_BAR || kind == TKUI_TOGGLE_SWITCH;
        case TKUI_SPRITE_THUMB:
            return kind == TKUI_SLIDER || kind == TKUI_TOGGLE_SWITCH;
        case TKUI_SPRITE_FILL:
            return kind == TKUI_SLIDER || kind == TKUI_PROGRESS_BAR;
        case TKUI_SPRITE_INDICATOR:
            return kind == TKUI_CHECKBOX || kind == TKUI_RADIO_BUTTON;
        default:
            return 0;
    }
}

/**
 * @brief Checks source bounds and nine-slice insets against a decoded atlas.
 * @param region Borrowed sprite declaration; not NULL.
 * @param width Decoded atlas width in pixels.
 * @param height Decoded atlas height in pixels.
 * @return 1 if the frame and its nonempty center fit, otherwise 0.
 */
static int sprite_geometry_valid(const tkui_sprite_region *region, int width, int height)
{
    const tkui_pixel_rect *box = &region->source;
    return box->x >= 0 && box->y >= 0 && box->width > 0 && box->height > 0 &&
           box->width <= width - box->x && box->height <= height - box->y && region->left >= 0 &&
           region->right >= 0 && region->top >= 0 && region->bottom >= 0 &&
           region->left < box->width - region->right && region->top < box->height - region->bottom;
}

/**
 * @brief Decodes the atlas and copies and validates its configuration.
 * @param theme Borrowed configuration and input buffers, retained by caller; not NULL.
 * @param result Required ownership output; unchanged on failure.
 * @return TKUI_OK or an argument, image format, unsupported format, or allocation error.
 */
tkui_status tkui_sdl_app_sprite_create(const tkui_sprite_theme *theme,
                                       tkui_sdl_sprite_atlas **result)
{
    const unsigned animated = TKUI_SPRITE_HOVER | TKUI_SPRITE_PRESSED;
    const size_t key_limit =
        (TKUI_CHART + 1) * (TKUI_SPRITE_INDICATOR + 1) * (2 * TKUI_SPRITE_PRESSED);
    tkui_sdl_sprite_atlas *atlas;
    tkui_status status;
    size_t index;
    int height;
    if (!theme->atlas || !theme->atlas_size || theme->atlas_size > INT_MAX || !theme->regions ||
        !theme->region_count || theme->region_count > key_limit || theme->atlas_dpi < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    atlas = (tkui_sdl_sprite_atlas *)tkui_alloc(sizeof(*atlas) +
                                                theme->region_count * sizeof(*atlas->regions));
    if (!atlas)
    {
        return TKUI_ERROR_MEMORY;
    }
    atlas->pixels = NULL;
    status = tkui_decode_image_memory(
        theme->atlas, theme->atlas_size, &atlas->pixels, &atlas->width, &height);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_sprite_destroy(atlas);
        return status;
    }
    atlas->dpi = theme->atlas_dpi ? theme->atlas_dpi : 96;
    atlas->count = theme->region_count;
    memcpy(atlas->regions, theme->regions, atlas->count * sizeof(*atlas->regions));
    for (index = 0; index < atlas->count; ++index)
    {
        const tkui_sprite_region *region = &atlas->regions[index];
        if (!sprite_key_valid(region) || !sprite_geometry_valid(region, atlas->width, height))
        {
            tkui_sdl_app_sprite_destroy(atlas);
            return TKUI_ERROR_ARGUMENT;
        }
    }
    qsort(atlas->regions, atlas->count, sizeof(*atlas->regions), sprite_compare);
    for (index = 0; index < atlas->count; ++index)
    {
        const tkui_sprite_region *region = &atlas->regions[index];
        if ((index > 0 && sprite_compare(region - 1, region) == 0) ||
            ((region->state & animated) &&
             !sprite_region(atlas, region->kind, region->part, region->state & ~animated)))
        {
            tkui_sdl_app_sprite_destroy(atlas);
            return TKUI_ERROR_ARGUMENT;
        }
    }
    *result = atlas;
    return TKUI_OK;
}

/**
 * @brief Releases the decoded pixels and region map.
 * @param atlas Owned atlas or NULL; a non-NULL pointer is invalid after return.
 * @return No return value.
 */
void tkui_sdl_app_sprite_destroy(tkui_sdl_sprite_atlas *atlas)
{
    if (atlas)
    {
        tkui_free(atlas->pixels);
        tkui_free(atlas);
    }
}

/**
 * @brief Checks whether the resolved style and state allow an atlas region to be drawn.
 * @param widget Borrowed widget of a live window; not NULL.
 * @param state Rest state, possibly checked, mixed or disabled.
 * @return 1 when no explicit surface override or validation border takes priority.
 */
static int sprite_style_allows(const tkui_widget *widget, unsigned state)
{
    return !(widget->state.style.override_mask &
             (TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS)) &&
           (!widget->state.validation.invalid || (state & TKUI_SPRITE_DISABLED));
}

/**
 * @brief Checks whether an ancestor sprite should remain visible beneath a transparent control.
 * @param widget Borrowed widget of a live window; not NULL.
 * @return 1 if there is an effective ancestor sprite surface, otherwise 0.
 */
int tkui_sdl_app_sprite_parent_body(const tkui_widget *widget)
{
    const tkui_app *app = widget->state.app;
    const tkui_widget *parent;
    if (!app->sprite_atlas || app->state.high_contrast ||
        (widget->state.style.override_mask & TKUI_STYLE_BACKGROUND))
    {
        return 0;
    }
    for (parent = widget->state.parent; parent; parent = parent->state.parent)
    {
        unsigned state;
        if (parent->state.style.override_mask & TKUI_STYLE_BACKGROUND)
        {
            break;
        }
        state = tkui_core_tree_enabled(&tkui_sdl_app_tree, parent) ? TKUI_SPRITE_NORMAL
                                                                   : TKUI_SPRITE_DISABLED;
        if (sprite_style_allows(parent, state) &&
            sprite_region(app->sprite_atlas, parent->state.kind, TKUI_SPRITE_BODY, state))
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Forms a bounded atlas view and converts its insets for the current display.
 * @param atlas Borrowed decoded atlas; not NULL.
 * @param region Borrowed validated region of that atlas; not NULL.
 * @param scale Physical display pixels per source atlas pixel.
 * @return Borrowed image view and insets in source and destination pixels.
 */
static tkui_raster_slice sprite_slice(const tkui_sdl_sprite_atlas *atlas,
                                      const tkui_sprite_region *region,
                                      double scale)
{
    tkui_raster_slice slice = { { atlas->pixels + (size_t)region->source.y * atlas->width +
                                      region->source.x,
                                  region->source.width,
                                  region->source.height,
                                  (size_t)atlas->width },
                                { region->left, region->top, region->right, region->bottom },
                                { 0, 0, 0, 0 } };
    int edge;
    for (edge = 0; edge < 4; ++edge)
    {
        double pixels = slice.source_insets[edge] * scale;
        if (pixels > 0)
        {
            slice.destination_insets[edge] =
                pixels >= TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : (int)(pixels + 0.5);
        }
    }
    return slice;
}

/**
 * @brief Samples the center of the stretchable patch inside a nine-slice frame.
 * @param frame Borrowed validated sprite frame; not NULL.
 * @return Bilinearly sampled premultiplied pixel in 0xAARRGGBB format.
 */
static uint32_t sprite_center_sample(const tkui_raster_slice *frame)
{
    int64_t x =
        ((int64_t)frame->source_insets[0] + frame->image.width - frame->source_insets[2] - 1) * 128;
    int64_t y =
        ((int64_t)frame->source_insets[1] + frame->image.height - frame->source_insets[3] - 1) *
        128;
    return tkui_raster_image_sample(&frame->image, x, y);
}

/**
 * @brief Composites the stretchable patch centers using the nine-slice transition weights.
 * @param normal Borrowed validated rest frame; not NULL.
 * @param hover Borrowed validated hover frame; NULL means no hover crossfade.
 * @param pressed Borrowed validated pressed frame; NULL means no press crossfade.
 * @param hover_amount Hover weight from 0 to 255.
 * @param press_amount Pressed weight from 0 to 255, applied over the normal/hover mix.
 * @param background Resolved RGB background behind the sprite.
 * @return Representative RGB fill, independent of the destination clip or repaint order.
 */
static tkui_color sprite_center_color(const tkui_raster_slice *normal,
                                      const tkui_raster_slice *hover,
                                      const tkui_raster_slice *pressed,
                                      unsigned hover_amount,
                                      unsigned press_amount,
                                      tkui_color background)
{
    uint32_t pixel = sprite_center_sample(normal);

    if (hover || pressed)
    {
        const unsigned total = 255 * 255;
        uint32_t hover_pixel = hover ? sprite_center_sample(hover) : pixel;
        uint32_t press_pixel = pressed ? sprite_center_sample(pressed) : hover_pixel;
        unsigned normal_weight = (255 - hover_amount) * (255 - press_amount);
        unsigned hover_weight = hover_amount * (255 - press_amount);
        unsigned press_weight = 255 * press_amount;
        uint32_t mixed = 0;
        int shift;

        /* Blend premultiplied channels before compositing once, as in the actual frame. */
        for (shift = 0; shift < 32; shift += 8)
        {
            unsigned sum = ((pixel >> shift) & 255) * normal_weight +
                           ((hover_pixel >> shift) & 255) * hover_weight +
                           ((press_pixel >> shift) & 255) * press_weight;
            mixed |= (uint32_t)((sum + total / 2) / total) << shift;
        }
        pixel = mixed;
    }
    return tkui_raster_image_composite(background, pixel, RASTER_AA_SAMPLE_COUNT, 1, 0);
}

/**
 * @brief Composes configured sprite frames and optionally samples the composited center.
 * @param surface Borrowed framebuffer with dirty and ancestor clips; not NULL.
 * @param window Borrowed window with active scale and effective theme; not NULL.
 * @param widget Borrowed widget with effective style and validation state; not NULL.
 * @param bounds Full part bounds in physical pixels; not NULL.
 * @param part The component part to draw.
 * @param state Rest state, possibly checked, mixed or disabled.
 * @param hover The current hover transition amount from 0 to 255.
 * @param press The current press transition amount from 0 to 255.
 * @param background Resolved RGB background behind the sprite; used only if fill is provided.
 * @param fill Optional RGB output, unchanged if no sprite is drawn.
 * @return 1 if drawn, 0 to use the procedural drawing path.
 */
static int sprite_draw(tkui_raster_surface *surface,
                       const tkui_window *window,
                       const tkui_widget *widget,
                       const tkui_core_rect *bounds,
                       tkui_sprite_part part,
                       unsigned state,
                       unsigned hover,
                       unsigned press,
                       tkui_color background,
                       tkui_color *fill)
{
    const tkui_app *app = window->state.app;
    const tkui_sdl_sprite_atlas *atlas = app->sprite_atlas;
    const tkui_widget_kind kind = widget->state.kind;
    const tkui_sprite_region *region;
    const tkui_sprite_region *hover_region = NULL;
    const tkui_sprite_region *press_region = NULL;
    tkui_raster_slice idle_slice, hover_slice, press_slice;
    double scale;
    if (!atlas || app->state.high_contrast || !sprite_style_allows(widget, state))
    {
        return 0;
    }
    region = sprite_region(atlas, kind, part, state);
    if (!region)
    {
        return 0;
    }
    if (!(state & TKUI_SPRITE_DISABLED))
    {
        if (hover)
        {
            hover_region = sprite_region(atlas, kind, part, state | TKUI_SPRITE_HOVER);
        }
        if (press)
        {
            press_region = sprite_region(atlas, kind, part, state | TKUI_SPRITE_PRESSED);
        }
    }
    scale = (double)window->size.display_scale * 96 / atlas->dpi;
    idle_slice = sprite_slice(atlas, region, scale);
    if (hover_region)
    {
        hover_slice = sprite_slice(atlas, hover_region, scale);
    }
    if (press_region)
    {
        press_slice = sprite_slice(atlas, press_region, scale);
    }
    const tkui_raster_slice *hover_frame = hover_region ? &hover_slice : NULL;
    const tkui_raster_slice *press_frame = press_region ? &press_slice : NULL;
    press = press_frame ? press : 0;
    if (!tkui_raster_slices_draw(
            surface, bounds, &idle_slice, hover_frame, press_frame, hover, press))
    {
        return 0;
    }
    if (fill)
    {
        *fill =
            sprite_center_color(&idle_slice, hover_frame, press_frame, hover, press, background);
    }
    return 1;
}

/**
 * @brief Composes configured sprite frames with the current hover and press transitions.
 * @param surface Borrowed framebuffer with dirty and ancestor clips; not NULL.
 * @param window Borrowed window with active scale and effective theme; not NULL.
 * @param widget Borrowed widget with effective style and validation state; not NULL.
 * @param bounds Full part bounds in physical pixels; not NULL.
 * @param part The component part to draw.
 * @param state Rest state, possibly checked, mixed or disabled.
 * @param hover The current hover transition amount from 0 to 255.
 * @param press The current press transition amount from 0 to 255.
 * @return 1 if drawn, 0 to use the procedural drawing path.
 */
int tkui_sdl_app_sprite_draw(tkui_raster_surface *surface,
                             const tkui_window *window,
                             const tkui_widget *widget,
                             const tkui_core_rect *bounds,
                             tkui_sprite_part part,
                             unsigned state,
                             unsigned hover,
                             unsigned press)
{
    return sprite_draw(surface, window, widget, bounds, part, state, hover, press, 0, NULL);
}

/**
 * @brief Draws a button body sprite and resolves its representative fill for contrast.
 * @param surface Borrowed framebuffer with dirty and ancestor clips; not NULL.
 * @param window Borrowed window with active scale and effective theme; not NULL.
 * @param widget Borrowed button with effective style and validation state; not NULL.
 * @param bounds Full button bounds in physical pixels; not NULL.
 * @param state Rest state, possibly checked or disabled.
 * @param hover The current hover transition amount from 0 to 255.
 * @param press The current press transition amount from 0 to 255.
 * @param background Resolved RGB background behind the button sprite.
 * @param fill Optional RGB output for the composited center, unchanged if no sprite is drawn.
 * @return 1 if a sprite is active and drawing succeeds, including an empty clip, otherwise 0.
 */
int tkui_sdl_app_sprite_draw_button(tkui_raster_surface *surface,
                                    const tkui_window *window,
                                    const tkui_widget *widget,
                                    const tkui_core_rect *bounds,
                                    unsigned state,
                                    unsigned hover,
                                    unsigned press,
                                    tkui_color background,
                                    tkui_color *fill)
{
    return sprite_draw(
        surface, window, widget, bounds, TKUI_SPRITE_BODY, state, hover, press, background, fill);
}
