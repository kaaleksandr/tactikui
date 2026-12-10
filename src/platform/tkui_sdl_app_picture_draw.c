/** @file tkui_sdl_app_picture_draw.c @brief General geometry and PBGRA rendering SDL PictureBox. */
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_raster_image.h>
#include <tactik/core/tkui_layout.h>

/**
 * @brief Measures the image with the frame without adding external padding a second time.
 * @param widget Borrowed PictureBox of current thread; not NULL.
 * @param width Available physical width or -1; does not affect the source image.
 * @param vertical Zero selects width, one selects height.
 * @param extent Required output of physical pixels without external padding.
 * @param context Not used, NULL is allowed.
 * @return OK; size is limited to 16000 DIP with frame and indentation as in the native backend.
 */
tkui_status tkui_sdl_app_picture_measure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    int size = vertical ? widget->state.picture.height : widget->state.picture.width;
    int padding = tkui_sdl_app_px(window,
                                  widget->state.style.override_mask & TKUI_STYLE_PADDING
                                      ? widget->state.style.padding
                                      : widget->state.layout.padding);
    int maximum = tkui_sdl_app_px(window, 16000);
    int total;
    (void)width;
    (void)context;
    if (!widget->state.picture.pixels)
    {
        size = vertical ? 120 : 160;
    }
    total = tkui_layout_extent_add(tkui_sdl_app_px(window, size > 16000 ? 16000 : size),
                                   2 * tkui_sdl_app_px(window, 1));
    total = tkui_layout_extent_add(total, 2 * padding);
    total = total < maximum ? total : maximum;
    *extent = total > 2 * padding ? total - 2 * padding : 0;
    return TKUI_OK;
}

/**
 * @brief Draws the themed frame and image with ancestor and dirty-region clipping.
 * @param surface Borrowed framebuffer with valid clip; not NULL.
 * @param window Live window of the current frame under SDK guard; not NULL.
 * @param node The placed PictureBox of the current window; not NULL, pixels are borrowed before returned.
 * @return SDL_OK or PLATFORM for incorrect invariants; memory and state remain unchanged.
 */
tkui_sdl_status tkui_sdl_app_picture_draw(tkui_raster_surface *surface,
                                          tkui_window *window,
                                          tkui_widget *node)
{
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    unsigned mask = node->state.style.override_mask;
    int high_contrast = node->state.app->state.high_contrast;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    tkui_color background = !high_contrast && (mask & TKUI_STYLE_BACKGROUND)
                                ? node->state.style.background
                                : theme->surface;
    tkui_color border =
        !high_contrast && (mask & TKUI_STYLE_BORDER) ? node->state.style.border : theme->border;
    int radius = high_contrast ? 0
                               : tkui_sdl_app_px(window,
                                                 mask & TKUI_STYLE_RADIUS ? node->state.style.radius
                                                                          : theme->radius);
    int thickness = tkui_sdl_app_px(window, 1);
    int padding = tkui_sdl_app_px(
        window, mask & TKUI_STYLE_PADDING ? node->state.style.padding : node->state.layout.padding);
    tkui_core_rect bounds = node->state.layout_bounds, inner = bounds, content, destination;
    tkui_raster_surface clipped = *surface;
    tkui_raster_image image = { node->state.picture.pixels,
                                node->state.picture.width,
                                node->state.picture.height,
                                (size_t)node->state.picture.width };
    if (!tkui_raster_theme_box(surface,
                               &bounds,
                               background,
                               border,
                               radius,
                               high_contrast ? NULL : theme,
                               tkui_sdl_app_px(window, 4),
                               enabled ? TKUI_RELIEF_RAISED : TKUI_RELIEF_FLAT))
    {
        return TKUI_SDL_PLATFORM;
    }
    inner.left += thickness;
    inner.top += thickness;
    inner.right -= thickness;
    inner.bottom -= thickness;
    content = inner;
    content.left += padding;
    content.top += padding;
    content.right -= padding;
    content.bottom -= padding;
    if (!image.pixels || content.right <= content.left || content.bottom <= content.top)
    {
        return TKUI_SDL_OK;
    }
    if (!tkui_raster_image_destination(&image,
                                       &content,
                                       tkui_sdl_app_px(window, image.width),
                                       tkui_sdl_app_px(window, image.height),
                                       node->state.picture.size_mode,
                                       &destination))
    {
        return TKUI_SDL_PLATFORM;
    }
    /* The mask limits rounding, content separately saves padding at NORMAL/CENTER. */
    if (clipped.clip.left < content.left)
    {
        clipped.clip.left = content.left;
    }
    if (clipped.clip.top < content.top)
    {
        clipped.clip.top = content.top;
    }
    if (clipped.clip.right > content.right)
    {
        clipped.clip.right = content.right;
    }
    if (clipped.clip.bottom > content.bottom)
    {
        clipped.clip.bottom = content.bottom;
    }
    if (clipped.clip.right <= clipped.clip.left || clipped.clip.bottom <= clipped.clip.top ||
        destination.right <= destination.left || destination.bottom <= destination.top)
    {
        return TKUI_SDL_OK;
    }
    return tkui_raster_image_draw(&clipped,
                                  &image,
                                  &destination,
                                  &inner,
                                  radius > thickness ? radius - thickness : 0,
                                  enabled,
                                  node->state.picture.size_mode == TKUI_PICTURE_FILL)
               ? TKUI_SDL_OK
               : TKUI_SDL_PLATFORM;
}
