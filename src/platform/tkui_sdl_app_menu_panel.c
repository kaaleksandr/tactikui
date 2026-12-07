/** @file tkui_sdl_app_menu_panel.c @brief Transactional preparation and release of SDL popup panels. */
#include "tkui_sdl_app_menu_panel_internal.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_menu_visual.h>
#include <limits.h>

/**
 * @brief Compares the result of the low-level SDL service with the public C ABI.
 * @param status The result of the SDL service operation.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM; BUSY means an invalid operation.
 */
static tkui_status menu_panel_status(tkui_sdl_status status)
{
    switch (status)
    {
        case TKUI_SDL_OK:
            return TKUI_OK;
        case TKUI_SDL_ARGUMENT:
        case TKUI_SDL_BUSY:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_SDL_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_SDL_THREAD:
            return TKUI_ERROR_THREAD;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Draws an independent scene into the already cleaned dirty area of the canvas.
 * @param surface Borrowing modifier surface at call time; not NULL.
 * @param context Borrowed tkui_sdl_menu_panel with ready view; not NULL.
 * @return SDL OK or MEMORY/ARGUMENT/PLATFORM when common renderer error; callbacks not called.
 */
static tkui_sdl_status menu_panel_draw(tkui_raster_surface *surface, void *context)
{
    tkui_sdl_menu_panel *panel = (tkui_sdl_menu_panel *)context;
    tkui_status status = tkui_sdl_menu_view_draw(panel->view, &panel->paint, surface);
    if (status == TKUI_OK)
    {
        return TKUI_SDL_OK;
    }
    return status == TKUI_ERROR_MEMORY ? TKUI_SDL_MEMORY : TKUI_SDL_PLATFORM;
}

/**
 * @brief Releases the child SDK windows before the parent, and the view before the common strings/fonts.
 * @param panel The passed custom UI thread panel or NULL.
 * @return OK on release; error stream/SDK retains remaining ownership.
 */
tkui_status tkui_sdl_menu_panel_destroy(tkui_sdl_menu_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_OK;
    }
    status = menu_panel_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_sdl_menu_panel_destroy(panel->next);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->next = NULL;
    status = menu_panel_status(tkui_sdl_canvas_destroy(panel->canvas));
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->canvas = NULL;
    status = menu_panel_status(tkui_sdl_window_destroy(panel->native));
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_menu_view_destroy(panel->view);
    tkui_free(panel);
    return TKUI_OK;
}

/**
 * @brief Reconciliates framebuffer and placement before drawing, without touching the source Menu model.
 * @param panel Borrowed live UI thread panel; not NULL.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return OK or SDL/layout/memory error; changing scale requires a new snapshot and gives FORMAT.
 */
tkui_status tkui_sdl_menu_panel_render(tkui_sdl_menu_panel *panel, uint32_t now)
{
    tkui_sdl_size size;
    tkui_status status;
    tkui_menu_colors colors;
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = menu_panel_status(tkui_sdl_window_size(panel->native, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.display_scale != panel->paint.scale)
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_sdl_menu_view_arrange(
        panel->view, size.pixel_width, size.pixel_height, panel->view->top, panel->alignment);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->size = size;
    panel->paint.now = now;
    colors = tkui_core_menu_colors(
        &panel->theme, &panel->style, panel->paint.high_contrast, 1, 1, 0, 0, 0);
    return menu_panel_status(
        tkui_sdl_canvas_render(panel->canvas, colors.background, menu_panel_draw, panel));
}

/**
 * @brief Limits the requested viewport to the canvas boundaries and converts pixels to SDL units.
 * @param pixels Positive required size of one axis, already limited to 32767.
 * @param physical The positive size of this axis of the parent framebuffer.
 * @param logical The positive size of this axis of the parent SDL window.
 * @return Positive SDL size, rounded up and limited by INT_MAX.
 */
static int menu_panel_units(int pixels, int physical, int logical)
{
    int64_t numerator = (int64_t)pixels * logical + physical - 1;
    int64_t units = numerator / physical;
    return units > INT_MAX ? INT_MAX : units < 1 ? 1 : (int)units;
}

/**
 * @brief Limits the overall framebuffer budget and converts natural viewports to SDL units.
 * @param view A borrowed image with positive natural dimensions; not NULL.
 * @param size Borrowed positive size of the native window; not NULL.
 * @param width Requires positive-width SDL output.
 * @param height Requires positive height SDL output.
 * @return Returns nothing; the area is less than 16 million physical pixels.
 */
static void menu_panel_viewport(const tkui_sdl_menu_view *view,
                                const tkui_sdl_size *size,
                                int *width,
                                int *height)
{
    int pixels_x = view->natural.width > 32767 ? 32767 : view->natural.width;
    int pixels_y = view->natural.height > 32767 ? 32767 : view->natural.height;
    if ((int64_t)pixels_x * pixels_y > 16 * 1024 * 1024)
    {
        pixels_y = 16 * 1024 * 1024 / pixels_x;
    }
    *width = menu_panel_units(pixels_x, size->pixel_width, size->width);
    *height = menu_panel_units(pixels_y, size->pixel_height, size->height);
}

/**
 * @brief Creates a hidden window after the strings are prepared and rolls back all resources on failure.
 * @param model Borrowed valid Menu model before return; not NULL.
 * @param parent_item SUBMENU ID or -1 for root.
 * @param owner Borrowed SDL window of UI thread before destroy panel; not NULL.
 * @param x The SDL offset relative to owner, allows negative values.
 * @param y The SDL offset relative to owner, allows negative values.
 * @param theme Borrowed valid resolved theme; not NULL, is being copied.
 * @param style Borrowed valid style or NULL; copied on success.
 * @param high_contrast A non-zero value includes system colors.
 * @param path Borrowed strict UTF-8 font path or NULL for the directory.
 * @param face TTC index 0..65535; without path should be 0.
 * @param result Mandatory possessive output; NULL on failure or empty level.
 * @return OK or argument/stream/SDK/font/memory error; the source data is not changed.
 */
tkui_status tkui_sdl_menu_panel_create(const tkui_menu_model *model,
                                       int parent_item,
                                       tkui_sdl_window *owner,
                                       int x,
                                       int y,
                                       const tkui_theme *theme,
                                       const tkui_style *style,
                                       int high_contrast,
                                       const char *path,
                                       int face,
                                       tkui_sdl_menu_panel **result)
{
    tkui_sdl_menu_view *view = NULL;
    tkui_sdl_menu_panel *panel;
    tkui_sdl_size size;
    tkui_status status;
    int width, height;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    status = menu_panel_status(tkui_sdl_window_size(owner, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.width <= 0 || size.height <= 0 || size.pixel_width <= 0 || size.pixel_height <= 0)
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_sdl_menu_view_create(
        model, parent_item, theme, style, size.display_scale, high_contrast, path, face, &view);
    if (status != TKUI_OK || !view)
    {
        return status;
    }
    panel = (tkui_sdl_menu_panel *)tkui_alloc(sizeof(*panel));
    if (!panel)
    {
        tkui_sdl_menu_view_destroy(view);
        return TKUI_ERROR_MEMORY;
    }
    panel->view = view;
    panel->parent_item = parent_item;
    panel->selected = panel->hovered = panel->pressed = -1;
    panel->theme = *theme;
    if (style)
    {
        panel->style = *style;
    }
    panel->paint.theme = &panel->theme;
    panel->paint.style = &panel->style;
    panel->paint.scale = size.display_scale;
    panel->paint.high_contrast = high_contrast != 0;
    panel->paint.enabled = 1;
    panel->paint.selected = panel->paint.opened = -1;
    /* A very long menu is scrolling; one framebuffer does not exceed the canvas limit. */
    menu_panel_viewport(view, &size, &width, &height);
    status = menu_panel_status(tkui_sdl_window_create_popup(
        owner, x, y, width, height, TKUI_SDL_WINDOW_HIDDEN, &panel->native));
    if (status == TKUI_OK)
    {
        status = menu_panel_status(tkui_sdl_window_size(panel->native, &panel->size));
    }
    if (status == TKUI_OK && panel->size.display_scale != panel->paint.scale)
    {
        tkui_sdl_menu_view *replacement = NULL;
        /* WM can select a neighboring display with different DPI; the source model is still borrowed. */
        status = tkui_sdl_menu_view_create(model,
                                           parent_item,
                                           theme,
                                           style,
                                           panel->size.display_scale,
                                           high_contrast,
                                           path,
                                           face,
                                           &replacement);
        if (status == TKUI_OK)
        {
            tkui_sdl_menu_view_destroy(panel->view);
            panel->view = replacement;
            panel->paint.scale = panel->size.display_scale;
        }
    }
    if (status == TKUI_OK)
    {
        status = menu_panel_status(tkui_sdl_canvas_create(panel->native, &panel->canvas));
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_menu_panel_render(panel, (uint32_t)tkui_sdl_ticks());
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_menu_panel_destroy(panel);
        return status;
    }
    *result = panel;
    return TKUI_OK;
}

/**
 * @brief Displays the already prepared panel without passing partial resources to the controller.
 * @param panel Borrowed UI thread panel; not NULL, owner must be mapped.
 * @return OK or SDK/drawing error; the panel remains in the caller's possession.
 */
tkui_status tkui_sdl_menu_panel_show(tkui_sdl_menu_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = menu_panel_status(tkui_sdl_window_show(panel->native, 1));
    if (status == TKUI_OK)
    {
        status = menu_panel_status(tkui_sdl_canvas_invalidate(panel->canvas, NULL));
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_menu_panel_render(panel, (uint32_t)tkui_sdl_ticks());
    }
    return status;
}

/**
 * @brief Confirms the first mapping and prepares a scale snapshot before replacing the active menu.
 * @param panel New custom UI thread panel; not NULL, base level still exists.
 * @param model Borrowing the source Menu model before returning; not NULL.
 * @param path Borrowed strict UTF-8 font path or NULL for system directory.
 * @param face TTC index 0..65535; if NULL path is equal to 0.
 * @return OK or error; caller destroys candidate on failure, old popup is retained.
 */
tkui_status tkui_sdl_menu_panel_present(tkui_sdl_menu_panel *panel,
                                        const tkui_menu_model *model,
                                        const char *path,
                                        int face)
{
    tkui_sdl_size size;
    tkui_status status = menu_panel_status(tkui_sdl_window_show(panel->native, 1));
    if (status == TKUI_OK)
    {
        status = menu_panel_status(tkui_sdl_window_sync(panel->native));
    }
    if (status == TKUI_OK)
    {
        status = menu_panel_status(tkui_sdl_window_size(panel->native, &size));
    }
    if (status == TKUI_OK && size.display_scale != panel->paint.scale)
    {
        tkui_sdl_menu_view *replacement = NULL;
        int width, height;
        /* Wayland can only report the actual scale after the first configure/mapping. */
        status = tkui_sdl_menu_view_create(model,
                                           panel->parent_item,
                                           &panel->theme,
                                           &panel->style,
                                           size.display_scale,
                                           panel->paint.high_contrast,
                                           path,
                                           face,
                                           &replacement);
        if (status == TKUI_OK)
        {
            menu_panel_viewport(replacement, &size, &width, &height);
            status = menu_panel_status(tkui_sdl_window_resize(panel->native, width, height));
        }
        if (status == TKUI_OK)
        {
            status = menu_panel_status(tkui_sdl_window_sync(panel->native));
        }
        if (status == TKUI_OK)
        {
            tkui_sdl_menu_view_destroy(panel->view);
            panel->view = replacement;
            panel->paint.scale = size.display_scale;
        }
        else
        {
            tkui_sdl_menu_view_destroy(replacement);
        }
    }
    if (status == TKUI_OK)
    {
        status = menu_panel_status(tkui_sdl_canvas_invalidate(panel->canvas, NULL));
    }
    return status == TKUI_OK ? tkui_sdl_menu_panel_render(panel, (uint32_t)tkui_sdl_ticks())
                             : status;
}
