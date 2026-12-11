/** @file tkui_sdl_app_progress_draw.c @brief Total CPU rendering and SDL ProgressBar wait cycle. */
#include "tkui_sdl_app_progress_internal.h"
#include "tkui_sdl_app_sprite_internal.h"
#include "../core/tkui_raster_internal.h"

/**
 * @brief Reconciliates cycle activity with visibility, availability, and system policies.
 * @param node Live ProgressBar/ProgressSpinner UI thread; not NULL, dead allowed before collector.
 * @param now The absolute monotonous SDL time in milliseconds.
 * @param deadline Optional minimum absolute timeout; idle does not change it.
 * @param pause A non-zero value immediately preserves the phase and deactivates the activity.
 * @return Returns nothing; SDK timer is not created, next frame is requested in 16ms.
 */
void tkui_sdl_app_progress_frame(tkui_widget *node, uint64_t now, uint64_t *deadline, int pause)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int previous = node->activity_active, normal = 0;
    int allowed = !pause && !node->state.dead && node->state.layout_placed &&
                  node->state.progress.mode == TKUI_PROGRESS_INDETERMINATE &&
                  node->state.app->state.animate_controls &&
                  !node->state.app->state.high_contrast &&
                  tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) &&
                  tkui_core_tree_enabled(&tkui_sdl_app_tree, node) && window && window->native &&
                  tkui_sdl_window_normal(window->native, &normal) == TKUI_SDL_OK && normal;
    if (previous && !allowed)
    {
        node->state.progress.phase = tkui_core_progress_phase(
            node->state.progress.phase, node->state.progress.started, 1, (uint32_t)now);
        node->activity_active = 0;
    }
    else if (!previous && allowed)
    {
        node->state.progress.started = (uint32_t)now;
        node->activity_active = 1;
    }
    if ((node->activity_active || previous != node->activity_active) && window && window->canvas)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    if (node->activity_active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 16 ? UINT64_MAX : now + 16;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
}

/**
 * @brief Draws captions on non-intersecting horizontal spans with the color of the actual cover.
 * @param surface Borrowed framebuffer from clip component/dirty; not NULL.
 * @param view Borrowed prepared caption of current track; not NULL.
 * @param track Borrowing semi-open text borders; not NULL.
 * @param active Borrowed rounded filled area; not NULL, empty is allowed.
 * @param radius Active radius limited by half of the smaller side; non-negative.
 * @param colors Borrowed palette of text above path and fill; not NULL.
 * @return SDL_OK or PLATFORM when prepared view is violated; no memory is allocated.
 */
static tkui_sdl_status progress_draw_text(tkui_raster_surface *surface,
                                          tkui_caption_view *view,
                                          const tkui_core_rect *track,
                                          const tkui_core_rect *active,
                                          int radius,
                                          const tkui_progress_colors *colors)
{
    int y, left = tkui_raster_internal_max(surface->clip.left, track->left);
    int right = tkui_raster_internal_min(surface->clip.right, track->right);
    int top = tkui_raster_internal_max(surface->clip.top, track->top);
    int bottom = tkui_raster_internal_min(surface->clip.bottom, track->bottom);
    if (colors->on_track == colors->on_fill || active->left >= active->right ||
        active->top >= active->bottom || active->right <= left || active->left >= right ||
        active->bottom <= top || active->top >= bottom)
    {
        tkui_raster_surface clipped = *surface;
        clipped.clip = (tkui_core_rect){ left, top, right, bottom };
        return tkui_caption_view_draw(view, &clipped, colors->on_track) == TKUI_OK
                   ? TKUI_SDL_OK
                   : TKUI_SDL_PLATFORM;
    }
    for (y = top; y < bottom; ++y)
    {
        int x = left;
        while (x < right)
        {
            tkui_raster_surface row = *surface;
            int start = x;
            int coverage = tkui_raster_internal_coverage(active, radius, x, y);
            tkui_color color;
            ++x;
            while (x < right && tkui_raster_internal_coverage(active, radius, x, y) == coverage)
            {
                ++x;
            }
            row.clip.left = start;
            row.clip.right = x;
            row.clip.top = y;
            row.clip.bottom = y + 1;
            /* The same AA samples define the fill and border color within the entire glyph. */
            color = tkui_core_color_mix(colors->on_track,
                                        colors->on_fill,
                                        (unsigned)(coverage * 255 + RASTER_AA_SAMPLE_COUNT / 2) /
                                            RASTER_AA_SAMPLE_COUNT);
            if (tkui_caption_view_draw(view, &row, color) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
        }
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Draws the caption with contrast against the composited sprite pixels under each span.
 * @param surface Borrowed framebuffer with the rendered track and a valid dirty clip; not NULL.
 * @param view Borrowed prepared caption; not NULL.
 * @param track Borrowed track bounds in physical pixels; not NULL.
 * @param theme Borrowed palette for the caption colors; not NULL.
 * @param preferred Preferred RGB caption color before contrast correction.
 * @return SDL_OK or PLATFORM when the prepared caption cannot be drawn.
 */
static tkui_sdl_status progress_draw_sprite_text(tkui_raster_surface *surface,
                                                 tkui_caption_view *view,
                                                 const tkui_core_rect *track,
                                                 const tkui_theme *theme,
                                                 tkui_color preferred)
{
    int left = tkui_raster_internal_max(surface->clip.left, track->left);
    int right = tkui_raster_internal_min(surface->clip.right, track->right);
    int top = tkui_raster_internal_max(surface->clip.top, track->top);
    int bottom = tkui_raster_internal_min(surface->clip.bottom, track->bottom);
    for (int y = top; y < bottom && left < right; ++y)
    {
        const uint32_t *pixels = surface->pixels + (size_t)y * surface->stride_pixels;
        tkui_raster_surface row = *surface;
        uint32_t previous = pixels[left];
        tkui_color color = tkui_core_contrast_color(theme, 0, preferred, previous, 4.5);
        row.clip.left = left;
        row.clip.top = y;
        row.clip.bottom = y + 1;
        for (int x = left + 1; x < right; ++x)
        {
            if (previous == pixels[x])
            {
                continue;
            }
            previous = pixels[x];
            tkui_color next = tkui_core_contrast_color(theme, 0, preferred, previous, 4.5);
            if (next != color)
            {
                row.clip.right = x;
                if (tkui_caption_view_draw(view, &row, color) != TKUI_OK)
                {
                    return TKUI_SDL_PLATFORM;
                }
                row.clip.left = x;
                color = next;
            }
        }
        row.clip.right = right;
        if (tkui_caption_view_draw(view, &row, color) != TKUI_OK)
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Draws the outlined or sprite track, the active fill and the caption.
 * @param surface Borrowed framebuffer with active clip; not NULL.
 * @param window Borrowed live window; not NULL, resources retained by SDK guard.
 * @param node A placed ProgressBar with a committed caption; not NULL.
 * @param now The current monotonous time modulo 2^32 milliseconds.
 * @return SDL_OK or PLATFORM; model, geometry and resources remain unchanged.
 */
tkui_sdl_status tkui_sdl_app_progress_draw(tkui_raster_surface *surface,
                                           tkui_window *window,
                                           tkui_widget *node,
                                           uint32_t now)
{
    tkui_sdl_app_progress *progress = node->progress;
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    tkui_progress_layout_input input = { 0 };
    tkui_progress_placement placement;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    tkui_progress_colors colors = tkui_core_progress_colors(
        theme, &node->state.style, node->state.app->state.high_contrast, enabled);
    unsigned state;
    int radius, track_sprite, fill_sprite;
    /* The frame only changes the fill within the already confirmed track geometry. */
    input.bounds = progress->placement.track;
    input.show_text = 1;
    input.radius = progress->placement.radius;
    input.minimum = node->state.minimum;
    input.maximum = node->state.maximum;
    input.value = node->state.value;
    input.indeterminate = node->state.progress.mode == TKUI_PROGRESS_INDETERMINATE;
    state = input.indeterminate ? TKUI_SPRITE_INDETERMINATE : TKUI_SPRITE_NORMAL;
    if (!enabled)
    {
        state |= TKUI_SPRITE_DISABLED;
    }
    input.phase = tkui_core_progress_phase(
        node->state.progress.phase, node->state.progress.started, node->activity_active, now);
    if (!tkui_core_progress_layout(&input, &placement))
    {
        return TKUI_SDL_PLATFORM;
    }
    track_sprite = tkui_sdl_app_sprite_draw(
        surface, window, node, &placement.track, TKUI_SPRITE_TRACK, state, 0, 0);
    if (!track_sprite &&
        !tkui_raster_theme_box(surface,
                               &placement.track,
                               colors.track,
                               colors.border,
                               placement.radius,
                               enabled && !node->state.app->state.high_contrast ? theme : NULL,
                               tkui_sdl_app_px(window, 3),
                               TKUI_RELIEF_INSET))
    {
        return TKUI_SDL_PLATFORM;
    }
    fill_sprite = placement.active.left < placement.active.right &&
                  tkui_sdl_app_sprite_draw(
                      surface, window, node, &placement.active, TKUI_SPRITE_FILL, state, 0, 0);
    radius = placement.radius;
    if (!fill_sprite && placement.active.left < placement.active.right)
    {
        radius = tkui_raster_internal_track_interior(
            &placement.active,
            &placement.track,
            tkui_raster_internal_min(radius, (placement.track.right - placement.track.left) / 2),
            0);
        if (placement.active.left < placement.active.right &&
            placement.active.top < placement.active.bottom &&
            !tkui_raster_box(surface, &placement.active, colors.fill, colors.fill, radius))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    if (!node->state.progress.show_text)
    {
        return TKUI_SDL_OK;
    }
    if ((track_sprite || fill_sprite) && !(node->state.style.override_mask & TKUI_STYLE_TEXT))
    {
        return progress_draw_sprite_text(
            surface, progress->caption->view, &placement.track, theme, colors.on_track);
    }
    return progress_draw_text(
        surface, progress->caption->view, &placement.track, &placement.active, radius, &colors);
}
