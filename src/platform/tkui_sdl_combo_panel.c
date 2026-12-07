/** @file tkui_sdl_combo_panel.c @brief SDL lifecycle, keyboard and pointer unfolded ComboBox. */
#include "tkui_sdl_combo_panel.h"
#include <tactik/core/tkui_number_model.h>
#include <tactik/core/tkui_menu_visual.h>
#include <limits.h>

/**
 * @brief Converts the output of the window service to a public status.
 * @param status The result of the SDL operation.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM.
 */
static tkui_status panel_status(tkui_sdl_status status)
{
    switch (status)
    {
        case TKUI_SDL_OK:
            return TKUI_OK;
        case TKUI_SDL_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_SDL_THREAD:
            return TKUI_ERROR_THREAD;
        case TKUI_SDL_ARGUMENT:
        case TKUI_SDL_BUSY:
            return TKUI_ERROR_ARGUMENT;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Draws an independent snapshot into the provided canvas framebuffer.
 * @param surface Borrowed framebuffer, not NULL.
 * @param context Borrowed live panel, not NULL.
 * @return SDL OK or PLATFORM; no user callbacks are called.
 */
static tkui_sdl_status panel_draw(tkui_raster_surface *surface, void *context)
{
    tkui_sdl_combo_panel *panel = (tkui_sdl_combo_panel *)context;
    return tkui_sdl_combo_view_draw(panel->view, surface, panel->now) == TKUI_OK
               ? TKUI_SDL_OK
               : TKUI_SDL_PLATFORM;
}

/**
 * @brief Ends the row/scrollbar gesture and releases the pointer grip.
 * @param panel Live panel, not NULL.
 * @return Returns nothing; a fallback without a system capture is also correctly dropped.
 */
static void release_pointer(tkui_sdl_combo_panel *panel)
{
    if (panel->captured)
    {
        tkui_sdl_window_capture_pointer(panel->native, 0);
    }
    panel->captured = panel->dragging = 0;
    panel->press_origin = panel->view->pressed = -1;
}

/**
 * @brief Frees the canvas in front of the window and the lines in front of the font, while keeping the owner.
 * @param panel Full/partial panel or NULL; if error, ownership is retained.
 * @return OK or stream/SDK error.
 */
tkui_status tkui_sdl_combo_panel_destroy(tkui_sdl_combo_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_OK;
    }
    status = panel_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    if (panel->view)
    {
        release_pointer(panel);
    }
    status = panel_status(tkui_sdl_canvas_destroy(panel->canvas));
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->canvas = NULL;
    status = panel_status(tkui_sdl_window_destroy(panel->native));
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_combo_view_destroy(panel->view);
    tkui_free(panel);
    return TKUI_OK;
}

/**
 * @brief Updates the actual viewport and the last frame of active line breaks.
 * @param panel Live panel, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum of next term; NULL is allowed.
 * @return OK or error; changing scale returns FORMAT without changing the font of the image.
 */
tkui_status tkui_sdl_combo_panel_frame(tkui_sdl_combo_panel *panel,
                                       uint64_t now,
                                       uint64_t *deadline)
{
    tkui_sdl_size size;
    tkui_status status;
    tkui_menu_colors colors;
    int previous, active;
    if (!panel || !panel->view)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_status(tkui_sdl_window_size(panel->native, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.display_scale != panel->view->scale)
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_sdl_combo_view_prepare(
        panel->view, size.pixel_width, size.pixel_height, panel->view->top);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->size = size;
    panel->now = (uint32_t)now;
    previous = panel->view->motion_active;
    active = tkui_sdl_combo_view_tick(panel->view, panel->now);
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
    colors = tkui_core_menu_colors(
        &panel->view->theme, &panel->view->style, panel->view->high_contrast, 1, 1, 0, 0, 0);
    return panel_status(
        tkui_sdl_canvas_render(panel->canvas, colors.background, panel_draw, panel));
}

/**
 * @brief Creates a snapshot and a hidden child window before publishing the result.
 * @param owner Borrowed live window from SDL, not NULL; lives longer than the panel.
 * @param x The x offset of owner in SDL units.
 * @param y The y offset of owner in SDL units.
 * @param model Borrowing valid model, not NULL; not retained after return.
 * @param options The image settings, not NULL; scale is taken from owner.
 * @param result Required possessive output, NULL on error/empty model.
 * @return OK or error; partial resources are released.
 */
tkui_status tkui_sdl_combo_panel_create(tkui_sdl_window *owner,
                                        int x,
                                        int y,
                                        const tkui_combo_model *model,
                                        const tkui_sdl_combo_view_options *options,
                                        tkui_sdl_combo_panel **result)
{
    tkui_sdl_combo_panel *panel;
    tkui_sdl_combo_view_options local;
    tkui_sdl_size size;
    tkui_status status;
    int64_t width, height;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !options)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_status(tkui_sdl_window_size(owner, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.width <= 0 || size.height <= 0 || size.pixel_width <= 0 || size.pixel_height <= 0)
    {
        return TKUI_ERROR_PLATFORM;
    }
    panel = (tkui_sdl_combo_panel *)tkui_alloc(sizeof(*panel));
    if (!panel)
    {
        return TKUI_ERROR_MEMORY;
    }
    panel->size = size;
    panel->press_origin = -1;
    local = *options;
    local.scale = size.display_scale;
    status = tkui_sdl_combo_view_create(model, &local, &panel->view);
    if (status == TKUI_OK && panel->view)
    {
        width = ((int64_t)panel->view->natural_width * size.width + size.pixel_width - 1) /
                size.pixel_width;
        height = ((int64_t)panel->view->natural_height * size.height + size.pixel_height - 1) /
                 size.pixel_height;
        if (width > INT_MAX || height > INT_MAX)
        {
            status = TKUI_ERROR_FORMAT;
        }
        else
        {
            status = panel_status(tkui_sdl_window_create_popup(
                owner, x, y, (int)width, (int)height, TKUI_SDL_WINDOW_HIDDEN, &panel->native));
        }
        if (status == TKUI_OK)
        {
            status = panel_status(tkui_sdl_canvas_create(panel->native, &panel->canvas));
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_combo_panel_frame(panel, tkui_sdl_ticks(), NULL);
        }
    }
    if (status != TKUI_OK || !panel->view)
    {
        tkui_sdl_combo_panel_destroy(panel);
        return status;
    }
    *result = panel;
    return TKUI_OK;
}

/**
 * @brief Displays the prepared popup and negotiates the framebuffer after mapping.
 * @param panel Live panel, not NULL.
 * @return OK or error; the panel remains in the caller's possession.
 */
tkui_status tkui_sdl_combo_panel_show(tkui_sdl_combo_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_status(tkui_sdl_window_show(panel->native, 1));
    if (status == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        status = tkui_sdl_combo_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    return status;
}

/**
 * @brief Scrolls the viewport with a safe limit even with a large wheel delta.
 * @param panel Live panel, not NULL.
 * @param top The requested index is in the int64_t extended range.
 * @return OK or error of preparation; failure preserves the previous frame and top.
 */
static tkui_status scroll_to(tkui_sdl_combo_panel *panel, int64_t top)
{
    int maximum = panel->view->count - panel->view->visible;
    int position = top < 0 ? 0 : top > maximum ? maximum : (int)top;
    tkui_status status =
        tkui_sdl_combo_view_prepare(panel->view, panel->view->width, panel->view->height, position);
    if (status == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    return status;
}

/**
 * @brief Changes the preset by first guaranteeing its visibility.
 * @param panel A live non-empty panel, not NULL.
 * @param selected The requested index, limited by a range of items.
 * @return OK or error; the original ComboBox model is not changed.
 */
tkui_status tkui_sdl_combo_panel_choose(tkui_sdl_combo_panel *panel, int64_t selected)
{
    tkui_sdl_combo_view *view = panel->view;
    int index = selected < 0 ? 0 : selected >= view->count ? view->count - 1 : (int)selected;
    int top = index < view->top                    ? index
              : index >= view->top + view->visible ? index - view->visible + 1
                                                   : view->top;
    tkui_status status = scroll_to(panel, top);
    if (status == TKUI_OK)
    {
        view->selected = index;
        view->hovered = -1;
    }
    return status;
}

/**
 * @brief Tests a physical point in a semi-open rectangle.
 * @param rect Borrowed range, not NULL.
 * @param x Physical coordinate x.
 * @param y Physical coordinate y.
 * @return 1 inside, otherwise 0.
 */
static int contains(const tkui_core_rect *rect, int x, int y)
{
    return x >= rect->left && x < rect->right && y >= rect->top && y < rect->bottom;
}

/**
 * @brief Handles pointer strings and strips, keeping the start of the press until released.
 * @param panel Live panel, not NULL.
 * @param event The borrowed pointer event of the panel, not NULL.
 * @param result Mandatory team exit, initially -1.
 * @return OK or error; capture is not required to work inside the popup.
 */
static tkui_status pointer(tkui_sdl_combo_panel *panel, const tkui_sdl_event *event, int *result)
{
    tkui_sdl_combo_view *view = panel->view;
    tkui_core_rect track, thumb;
    double px = event->x * (double)panel->size.pixel_width / panel->size.width;
    double py = event->y * (double)panel->size.pixel_height / panel->size.height;
    int x, y, hit, bar;
    if (!tkui_core_number_finite(px) || !tkui_core_number_finite(py) || px < INT_MIN ||
        px > INT_MAX || py < INT_MIN || py > INT_MAX)
    {
        return TKUI_OK;
    }
    x = (int)px;
    y = (int)py;
    hit = tkui_sdl_combo_view_hit(view, x, y);
    bar = tkui_sdl_combo_view_scrollbar(view, &track, &thumb);
    view->hovered = hit;
    if (event->type == TKUI_SDL_EVENT_POINTER_MOVE && panel->dragging && bar)
    {
        int span = track.bottom - track.top - (thumb.bottom - thumb.top);
        int64_t offset = (int64_t)y - panel->drag_offset - track.top;
        if (offset < 0)
        {
            offset = 0;
        }
        if (offset > span)
        {
            offset = span;
        }
        return span > 0
                   ? scroll_to(panel, (offset * (view->count - view->visible) + span / 2) / span)
                   : TKUI_OK;
    }
    if (hit >= 0 && !panel->dragging)
    {
        view->selected = hit;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT)
    {
        release_pointer(panel);
        if (bar && contains(&track, x, y))
        {
            if (contains(&thumb, x, y))
            {
                panel->dragging = 1;
                panel->drag_offset = y - thumb.top;
            }
            else
            {
                return scroll_to(
                    panel, (int64_t)view->top + (y < thumb.top ? -view->visible : view->visible));
            }
        }
        else if (hit >= 0)
        {
            panel->press_origin = view->pressed = hit;
        }
        else if (x < 0 || y < 0 || x >= view->width || y >= view->height)
        {
            *result = -2;
        }
        if (panel->dragging || panel->press_origin >= 0)
        {
            panel->captured = tkui_sdl_window_capture_pointer(panel->native, 1) == TKUI_SDL_OK;
        }
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT)
    {
        if (!panel->dragging && hit >= 0 && hit == panel->press_origin)
        {
            *result = hit;
        }
        release_pointer(panel);
    }
    return TKUI_OK;
}

/**
 * @brief Accepts custom events and returns a confirm/cancel without a user code.
 * @param panel Live panel, not NULL.
 * @param event Borrowed snapshot, not NULL; ignores foreign window.
 * @param result Required output -1/no, -2/cancel, >=0/index.
 * @return OK or error; the panel does not destroy itself.
 */
tkui_status tkui_sdl_combo_panel_handle(tkui_sdl_combo_panel *panel,
                                        const tkui_sdl_event *event,
                                        int *result)
{
    tkui_sdl_combo_view *view;
    tkui_status status;
    if (!panel || !event || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = -1;
    if (event->window != panel->native)
    {
        return TKUI_OK;
    }
    status = panel_status(tkui_sdl_canvas_handle(panel->canvas, event));
    if (status != TKUI_OK)
    {
        return status;
    }
    view = panel->view;
    if (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN ||
        event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        release_pointer(panel);
        view->hovered = -1;
        *result = -2;
    }
    else if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
    {
        release_pointer(panel);
        if (event->key == TKUI_SDL_KEY_ESCAPE || event->key == TKUI_SDL_KEY_TAB ||
            event->key == TKUI_SDL_KEY_F4)
        {
            *result = -2;
        }
        else if (event->key == TKUI_SDL_KEY_ENTER || event->key == ' ')
        {
            *result = view->selected;
        }
        else if (event->key == TKUI_SDL_KEY_DOWN || event->key == TKUI_SDL_KEY_RIGHT)
        {
            status = tkui_sdl_combo_panel_choose(panel, (int64_t)view->selected + 1);
        }
        else if (event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_LEFT)
        {
            status = tkui_sdl_combo_panel_choose(panel, (int64_t)view->selected - 1);
        }
        else if (event->key == TKUI_SDL_KEY_HOME || event->key == TKUI_SDL_KEY_END)
        {
            status = tkui_sdl_combo_panel_choose(
                panel, event->key == TKUI_SDL_KEY_HOME ? 0 : view->count - 1);
        }
        else if (event->key == TKUI_SDL_KEY_PAGE_UP || event->key == TKUI_SDL_KEY_PAGE_DOWN)
        {
            status = tkui_sdl_combo_panel_choose(
                panel,
                (int64_t)view->selected +
                    (event->key == TKUI_SDL_KEY_PAGE_UP ? -view->visible : view->visible));
        }
    }
    else if (event->type == TKUI_SDL_EVENT_WHEEL && tkui_core_number_finite(event->delta_y))
    {
        double delta = (double)event->delta_y * 3.0;
        double next;
        int steps;
        delta = delta < -1024 ? -1024 : delta > 1024 ? 1024 : delta;
        next = panel->wheel + delta;
        steps = (int)next;
        status = scroll_to(panel, (int64_t)view->top - steps);
        if (status == TKUI_OK)
        {
            panel->wheel = next - steps;
            release_pointer(panel);
            view->hovered = -1;
        }
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
    {
        view->hovered = -1;
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
             event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        status = pointer(panel, event, result);
    }
    panel->now = (uint32_t)tkui_sdl_ticks();
    tkui_sdl_combo_view_tick(view, panel->now);
    tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    return status;
}
