/** @file tkui_sdl_number_panel.c @brief Vertical spin commands in the SDL popup child. */
#include "tkui_sdl_number_panel.h"
#include <tactik/core/tkui_number_layout.h>
#include <tactik/core/tkui_number_model.h>

/**
 * @brief Converts the DIP size to physical pixels with renderer limit.
 * @param panel Live panel with SDL scale, not NULL.
 * @param dip Non-negative DIP size.
 * @return Size 0..32767 physical pixels; apparent zero radius is preserved.
 */
static int panel_px(const tkui_sdl_number_panel *panel, int dip)
{
    double value = dip * (double)panel->size.display_scale;
    return value >= 32767 ? 32767 : value <= 0 ? 0 : (int)(value + 0.5);
}

/**
 * @brief Calculates the top and bottom buttons within a single-pixel frame.
 * @param panel Live panel with actual sizes, not NULL.
 * @param parts Output of two areas: down, up; not NULL.
 * @return Returns nothing; a very narrow popup returns empty areas.
 */
static void panel_parts(const tkui_sdl_number_panel *panel, tkui_core_rect parts[2])
{
    tkui_core_rect bounds = { 0, 0, panel->size.pixel_width, panel->size.pixel_height };
    if (bounds.right > 2 && bounds.bottom > 2)
    {
        bounds.left = bounds.top = 1;
        --bounds.right;
        --bounds.bottom;
    }
    tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_HIDDEN, 0, 1, &parts[0], &parts[1]);
}

/**
 * @brief Updates independent channels, instantly removing unavailable states.
 * @param panel A live panel with the current now, not NULL.
 * @return 1 for active transition; 0 for rest/high contrast/reduced motion.
 */
static int panel_motion(tkui_sdl_number_panel *panel)
{
    int part, active = 0;
    for (part = 0; part < 2; ++part)
    {
        int available = (panel->available & (1u << part)) != 0;
        int hover = available && panel->hovered == part ? 255 : 0;
        int press = available && panel->pressed == part && panel->hovered == part ? 255 : 0;
        int snap = !panel->animate || panel->high_contrast || !available;
        if (snap)
        {
            panel->hover[part].from = panel->hover[part].target = hover;
            panel->press[part].from = panel->press[part].target = press;
            panel->hover[part].duration = panel->press[part].duration = 0;
            continue;
        }
        active |= tkui_motion_retarget(
            &panel->hover[part], hover, snap ? 0 : TKUI_HOVER_DURATION_MS, panel->now);
        active |= tkui_motion_retarget(
            &panel->press[part], press, snap ? 0 : TKUI_PRESS_DURATION_MS, panel->now);
    }
    return active;
}

/**
 * @brief Draws the popup frame and both spin commands inside the dirty framebuffer area.
 * @param surface The borrowed framebuffer before returning is not NULL.
 * @param context Borrowed live panel, not NULL.
 * @return SDL OK or PLATFORM when the general renderer fails.
 */
static tkui_sdl_status panel_draw(tkui_raster_surface *surface, void *context)
{
    tkui_sdl_number_panel *panel = (tkui_sdl_number_panel *)context;
    tkui_number_appearance appearance = {
        &panel->theme, &panel->style, 1, panel->high_contrast, 0
    };
    tkui_number_colors field = tkui_core_number_colors(&appearance);
    tkui_core_rect bounds = { 0, 0, surface->width, surface->height }, parts[2];
    tkui_number_button_metrics metrics = {
        panel_px(panel, 2),
        panel_px(panel,
                 !panel->high_contrast && (panel->style.override_mask & TKUI_STYLE_RADIUS)
                     ? panel->style.radius
                     : panel->theme.radius),
        panel_px(panel, 10),
        panel_px(panel, 1)
    };
    int part;
    if (metrics.thickness < 1)
    {
        metrics.thickness = 1;
    }
    if (!tkui_raster_theme_box(surface,
                               &bounds,
                               field.fill,
                               field.border,
                               metrics.radius,
                               panel->high_contrast ? NULL : &panel->theme,
                               panel_px(panel, 4),
                               TKUI_RELIEF_RAISED))
    {
        return TKUI_SDL_PLATFORM;
    }
    panel_parts(panel, parts);
    for (part = 0; part < 2; ++part)
    {
        tkui_number_colors colors =
            tkui_core_number_button_colors(&appearance,
                                           field.fill,
                                           (panel->available & (1u << part)) != 0,
                                           tkui_motion_sample(&panel->hover[part], panel->now),
                                           tkui_motion_sample(&panel->press[part], panel->now));
        if (!tkui_core_number_draw_button(
                surface, &parts[part], &colors, &metrics, part ? 1 : -1, 0))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Releases its own resources strictly until owner is destroyed.
 * @param panel The panel to be passed is either NULL; in case of error remains in the caller's possession.
 * @return SDL OK or stream/canvas/native error; NULL is acceptable.
 */
tkui_sdl_status tkui_sdl_number_panel_destroy(tkui_sdl_number_panel *panel)
{
    tkui_sdl_status status;
    if (!panel)
    {
        return TKUI_SDL_OK;
    }
    status = tkui_sdl_check_thread();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (panel->captured)
    {
        tkui_sdl_window_capture_pointer(panel->native, 0);
        panel->captured = 0;
    }
    status = tkui_sdl_canvas_destroy(panel->canvas);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    panel->canvas = NULL;
    status = tkui_sdl_window_destroy(panel->native);
    if (status == TKUI_SDL_OK)
    {
        tkui_free(panel);
    }
    return status;
}

/**
 * @brief Updates size, frame and deadline without a timer at rest.
 * @param panel Live custom panel, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum time of next frame, NULL is allowed.
 * @return SDL OK or resource error; if fails, the panel remains alive.
 */
tkui_sdl_status tkui_sdl_number_panel_frame(tkui_sdl_number_panel *panel,
                                            uint64_t now,
                                            uint64_t *deadline)
{
    tkui_sdl_status status;
    int active, previous, part;
    if (!panel)
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_size(panel->native, &panel->size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    panel->now = (uint32_t)now;
    previous = 0;
    for (part = 0; part < 2; ++part)
    {
        previous |= panel->hover[part].duration != 0 || panel->press[part].duration != 0;
    }
    active = panel_motion(panel);
    if (active || previous)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return tkui_sdl_canvas_render(panel->canvas, panel->theme.surface, panel_draw, panel);
}

/**
 * @brief Creates a hidden panel relative to owner without reading the global cursor position.
 * @param owner Live window of SDL UI thread, not NULL; remains with caller.
 * @param x Horizontal offset from owner in SDL window units.
 * @param y Vertical offset from owner in SDL window units.
 * @param appearance Borrowed theme/style, not NULL; copied.
 * @param available Permitted bits are 1/2 for down/up.
 * @param animate Resolution of short transitions, high contrast has priority.
 * @param result Mandatory exit of ownership, NULL on failure.
 * @return SDL OK or error without publishing partially created panel.
 */
tkui_sdl_status tkui_sdl_number_panel_create(tkui_sdl_window *owner,
                                             int x,
                                             int y,
                                             const tkui_number_appearance *appearance,
                                             unsigned available,
                                             int animate,
                                             tkui_sdl_number_panel **result)
{
    tkui_sdl_number_panel *panel;
    tkui_sdl_size size;
    tkui_sdl_status status;
    int width, height;
    if (!result)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *result = NULL;
    if (!appearance || !appearance->theme || !appearance->style || available > 3)
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_size(owner, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (size.width <= 0 || size.height <= 0 || size.pixel_width <= 0 || size.pixel_height <= 0)
    {
        return TKUI_SDL_PLATFORM;
    }
    panel = (tkui_sdl_number_panel *)tkui_alloc(sizeof(*panel));
    if (!panel)
    {
        return TKUI_SDL_MEMORY;
    }
    panel->size = size;
    panel->theme = *appearance->theme;
    panel->style = *appearance->style;
    panel->available = appearance->enabled ? available : 0;
    panel->high_contrast = appearance->high_contrast;
    panel->animate = animate;
    panel->hovered = panel->pressed = -1;
    /* The pixel density and the recommended interface scale do not have to match. */
    width = (int)(((int64_t)panel_px(panel, 32) * size.width + size.pixel_width - 1) /
                  size.pixel_width);
    height = (int)(((int64_t)panel_px(panel, 64) * size.height + size.pixel_height - 1) /
                   size.pixel_height);
    status = tkui_sdl_window_create_popup(
        owner, x, y, width, height, TKUI_SDL_WINDOW_HIDDEN, &panel->native);
    if (status == TKUI_SDL_OK)
    {
        status = tkui_sdl_canvas_create(panel->native, &panel->canvas);
    }
    if (status == TKUI_SDL_OK)
    {
        status = tkui_sdl_number_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    if (status != TKUI_SDL_OK)
    {
        tkui_sdl_number_panel_destroy(panel);
        return status;
    }
    *result = panel;
    return TKUI_SDL_OK;
}

/**
 * @brief Shows a fully prepared popup and updates the mapped sizes.
 * @param panel A live panel, not NULL; the caller retains ownership.
 * @return SDL OK or display/frame error.
 */
tkui_sdl_status tkui_sdl_number_panel_show(tkui_sdl_number_panel *panel)
{
    tkui_sdl_status status;
    if (!panel)
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_show(panel->native, 1);
    if (status == TKUI_SDL_OK)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        status = tkui_sdl_number_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    return status;
}

/**
 * @brief Changes the availability of commands and discards unavailable clicks.
 * @param panel Live panel, not NULL.
 * @param available Down/up bits in the range 0..3.
 * @return SDL OK or error; the previous mask is retained with the wrong argument.
 */
tkui_sdl_status tkui_sdl_number_panel_available(tkui_sdl_number_panel *panel, unsigned available)
{
    tkui_sdl_status status = tkui_sdl_check_thread();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!panel || available > 3)
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (panel->available != available)
    {
        panel->available = available;
        if (panel->pressed >= 0 && !(available & (1u << panel->pressed)))
        {
            panel->pressed = -1;
        }
        panel->now = (uint32_t)tkui_sdl_ticks();
        panel_motion(panel);
        return tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Handles pointer and keyboard commands without closing the panel itself.
 * @param panel Live UI thread panel, not NULL.
 * @param event Borrowed SDL snapshot, not NULL; coordinates in window units.
 * @param actions Mandatory output of commands, not NULL; foreign event returns zero.
 * @return SDL OK or error; the command does not call external callbacks inside the handler.
 */
tkui_sdl_status tkui_sdl_number_panel_handle(tkui_sdl_number_panel *panel,
                                             const tkui_sdl_event *event,
                                             unsigned *actions)
{
    tkui_sdl_status status;
    if (!panel || !event || !actions)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *actions = 0;
    if (event->window != panel->native)
    {
        return TKUI_SDL_OK;
    }
    status = tkui_sdl_canvas_handle(panel->canvas, event);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN)
    {
        *actions = TKUI_NUMBER_PANEL_CANCEL;
    }
    else if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
    {
        int part = -1;
        if (event->key == TKUI_SDL_KEY_ESCAPE || event->key == TKUI_SDL_KEY_TAB ||
            event->key == TKUI_SDL_KEY_ENTER)
        {
            *actions = TKUI_NUMBER_PANEL_CANCEL;
        }
        else if (event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_PAGE_UP)
        {
            part = 1;
        }
        else if (event->key == TKUI_SDL_KEY_DOWN || event->key == TKUI_SDL_KEY_PAGE_DOWN)
        {
            part = 0;
        }
        if (part >= 0 && (panel->available & (1u << part)))
        {
            *actions = part ? TKUI_NUMBER_PANEL_UP : TKUI_NUMBER_PANEL_DOWN;
            if (event->key == TKUI_SDL_KEY_PAGE_UP || event->key == TKUI_SDL_KEY_PAGE_DOWN)
            {
                *actions |= TKUI_NUMBER_PANEL_LARGE;
            }
        }
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE ||
             event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        panel->hovered = -1;
        if (event->type == TKUI_SDL_EVENT_FOCUS_LOST)
        {
            panel->pressed = -1;
            *actions = TKUI_NUMBER_PANEL_CANCEL;
        }
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
             event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        tkui_core_rect parts[2];
        double x, y;
        int part = -1;
        status = tkui_sdl_window_size(panel->native, &panel->size);
        if (status != TKUI_SDL_OK)
        {
            return status;
        }
        x = event->x * (double)panel->size.pixel_width / panel->size.width;
        y = event->y * (double)panel->size.pixel_height / panel->size.height;
        panel_parts(panel, parts);
        if (tkui_core_number_finite(x) && tkui_core_number_finite(y) && x >= 0 && y >= 0 &&
            x < panel->size.pixel_width && y < panel->size.pixel_height)
        {
            part = tkui_core_number_hit(&parts[0], &parts[1], (int)x, (int)y);
        }
        panel->hovered = part;
        if (event->button == TKUI_SDL_BUTTON_LEFT && event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            panel->pressed = part >= 0 && (panel->available & (1u << part)) ? part : -1;
            if (part < 0)
            {
                *actions = TKUI_NUMBER_PANEL_CANCEL;
            }
            if (panel->pressed >= 0)
            {
                panel->captured = tkui_sdl_window_capture_pointer(panel->native, 1) == TKUI_SDL_OK;
            }
        }
        else if (event->button == TKUI_SDL_BUTTON_LEFT && event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            if (part >= 0 && part == panel->pressed && (panel->available & (1u << part)))
            {
                *actions = part ? TKUI_NUMBER_PANEL_UP : TKUI_NUMBER_PANEL_DOWN;
            }
            panel->pressed = -1;
            if (panel->captured)
            {
                tkui_sdl_window_capture_pointer(panel->native, 0);
                panel->captured = 0;
            }
        }
    }
    panel->now = (uint32_t)tkui_sdl_ticks();
    panel_motion(panel);
    return tkui_sdl_canvas_invalidate(panel->canvas, NULL);
}
