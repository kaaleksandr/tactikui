/** @file tkui_sdl_app_button_image.c @brief Ownership of PBGRA, CRT loading and image API SDL buttons. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_button_internal.h"
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_image_decode.h>
#include <limits.h>

/**
 * @brief Copy only the image property, keeping the variant/click/repeat state.
 * @param target A mandatory modifiable button general record.
 * @param source Borrowed snapshot of parameters; not NULL, target allowed.
 * @return Returns nothing; pixel ownership and action parameters remain unchanged.
 */
static void image_parameters_copy(tkui_button_state *target, const tkui_button_state *source)
{
    target->image_placement = source->image_placement;
    target->image_width = source->image_width;
    target->image_height = source->image_height;
    target->image_gap = source->image_gap;
}

/**
 * @brief Places new content and disables the frame under the external lifetime guard.
 * @param widget Borrowed validated UI thread button; not NULL, app is held by caller.
 * @return OK or layout/view/PLATFORM error; window can be closed from embedded callback.
 */
static tkui_status image_relayout(tkui_widget *widget)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_status status = tkui_sdl_app_layout_window(window);
    if (status == TKUI_OK && !window->state.dead &&
        tkui_sdl_canvas_invalidate(window->canvas, NULL) != TKUI_SDL_OK)
    {
        status = TKUI_ERROR_PLATFORM;
    }
    return status;
}

/**
 * @brief Confirms image resources after successful layout or its delay in the update package.
 * @param widget Borrowed validated UI thread button; not NULL.
 * @param pixels New custom PBGRA for tkui_free on replace, otherwise borrowed current. NULL
 * means image deleted; replace buffer is consumed on any result.
 * @param width The width of the new image in pixels; 0 only if pixels=NULL.
 * @param height The height of the new image in pixels; 0 only if pixels=NULL.
 * @param parameters Borrowed verified snapshot of configuration image; not NULL.
 * @param replace A non-zero value replaces the buffer ownership, zero only changes the parameters.
 * @return OK or memory/layout error; on failure the live node retains the previous resources/geometry.
 */
static tkui_status image_transaction(tkui_widget *widget,
                                     uint32_t *pixels,
                                     int width,
                                     int height,
                                     const tkui_button_state *parameters,
                                     int replace)
{
    tkui_app *app = widget->state.app;
    tkui_sdl_app_button *button = widget->button;
    tkui_button_state previous = widget->state.button;
    tkui_button_content_placement previous_layout = button->image_layout;
    tkui_caption_view *candidate = NULL, *previous_view = button->view;
    uint32_t *previous_pixels = widget->state.picture.pixels;
    int previous_width = widget->state.picture.width,
        previous_height = widget->state.picture.height;
    tkui_status status;
    if (!pixels && !previous_pixels)
    {
        /* Without the image, only the future configuration changes, the text layout is already suitable. */
        image_parameters_copy(&widget->state.button, parameters);
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    status = tkui_caption_view_create(button->model, button->font, &candidate);
    if (status != TKUI_OK)
    {
        if (replace)
        {
            tkui_free(pixels);
        }
        return tkui_sdl_app_remember(app, status);
    }
    tkui_sdl_app_dispatch_begin(app);
    image_parameters_copy(&widget->state.button, parameters);
    button->view = candidate;
    if (replace)
    {
        widget->state.picture.pixels = pixels;
        widget->state.picture.width = width;
        widget->state.picture.height = height;
    }
    status = image_relayout(widget);
    if (status != TKUI_OK && !widget->state.dead)
    {
        image_parameters_copy(&widget->state.button, &previous);
        button->view = previous_view;
        widget->state.picture.pixels = previous_pixels;
        widget->state.picture.width = previous_width;
        widget->state.picture.height = previous_height;
        button->image_layout = previous_layout;
        /* The original caption is kept separate even if the measurement of the neighboring node fails again. */
        image_relayout(widget);
        tkui_caption_view_destroy(candidate);
        if (replace)
        {
            tkui_free(pixels);
        }
    }
    else
    {
        tkui_caption_view_destroy(previous_view);
        if (replace)
        {
            tkui_free(previous_pixels);
        }
    }
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Checks the general image settings before replacing them atomically.
 * @param widget Borrowed validated UI thread button; not NULL.
 * @param next Borrowed image property candidate; not NULL, other properties are ignored.
 * @return OK or ARGUMENT/MEMORY/layout error; without APP_TEXT buttons are not available even when checking.
 */
static tkui_status image_set_parameters(tkui_widget *widget, const tkui_button_state *next)
{
    if (next->image_placement < TKUI_BUTTON_IMAGE_LEFT ||
        next->image_placement > TKUI_BUTTON_IMAGE_BOTTOM || next->image_width < 0 ||
        next->image_width > 4096 || next->image_height < 0 || next->image_height > 4096 ||
        ((next->image_width == 0) != (next->image_height == 0)) || next->image_gap < 0 ||
        next->image_gap > 256)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (next->image_placement == widget->state.button.image_placement &&
        next->image_width == widget->state.button.image_width &&
        next->image_height == widget->state.button.image_height &&
        next->image_gap == widget->state.button.image_gap)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    return image_transaction(widget,
                             widget->state.picture.pixels,
                             widget->state.picture.width,
                             widget->state.picture.height,
                             next,
                             0);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Decodes the first frame of stb_image without borrowing the source bytes after return.
 * @param widget Borrowed live UI thread button; not NULL, has a successful result.
 * @param data Borrowing encoded PNG/JPEG/BMP/GIF bytes; not NULL.
 * @param size Data size 1..INT_MAX; decoded image is limited to 16 million pixels.
 * @return OK or ARGUMENT/THREAD/MEMORY/FORMAT/UNSUPPORTED/layout error; old image saved.
 */
tkui_status tkui_button_load_memory(tkui_widget *widget, const void *data, size_t size)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        uint32_t *pixels = NULL;
        int width, height;
        status = tkui_decode_image_memory(data, size, &pixels, &width, &height);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(widget->state.app, status);
        }
        return image_transaction(widget, pixels, width, height, &widget->state.button, 1);
    }
#else
    (void)data;
    (void)size;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Reads the UTF-8 file through a common CRT reader and decodes the first frame of stb_image.
 * @param widget Borrowed live UI thread button; not NULL, has a successful result.
 * @param path Borrowed non-empty strict UTF-8 path; not NULL, locale not used.
 * @return OK or check/CRT/decoder/layout error; stream and encoded buffer are released before return.
 */
tkui_status tkui_button_load_file_utf8(tkui_widget *widget, const char *path)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        unsigned char *data;
        size_t bytes;
        status = tkui_core_read_file_utf8(path, INT_MAX, &data, &bytes);
        if (status == TKUI_OK)
        {
            /* load_memory can close the node from the embedded callback: after that widget is not read. */
            status = tkui_button_load_memory(widget, data, bytes);
            tkui_free(data);
            return status;
        }
        return tkui_sdl_app_remember(widget->state.app, status);
    }
#else
    (void)path;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Removes the own pixels, keeping the image parameters and the normal caption.
 * @param widget Borrowed live UI thread button; not NULL.
 * @return OK or check/MEMORY/layout error; empty image cleared without allocations.
 */
tkui_status tkui_button_clear_image(tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return image_transaction(widget, NULL, 0, 0, &widget->state.button, 1);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Reads the original size of the decoded image without allocations.
 * @param widget Borrowed live UI thread button; not NULL.
 * @param width Required output width in source pixels; saved on error.
 * @param height Mandatory output height in source pixels; saved on error.
 * @return OK with 0/0 without image or check/argument error.
 */
tkui_status tkui_button_get_image_size(const tkui_widget *widget, int *width, int *height)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!width || !height)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    *width = widget->state.picture.width;
    *height = widget->state.picture.height;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Specifies the position of the image relative to the caption without the CLICK event.
 * @param widget Borrowed live UI thread button; not NULL.
 * @param placement LEFT/RIGHT/TOP/BOTTOM; other values are ignored.
 * @return OK or check/MEMORY/layout error; if failed, the previous settings are saved.
 */
tkui_status tkui_button_set_image_placement(tkui_widget *widget,
                                            tkui_button_image_placement placement)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    tkui_button_state next;
    if (status != TKUI_OK)
    {
        return status;
    }
    next = widget->state.button;
    next.image_placement = placement;
    return image_set_parameters(widget, &next);
}

/**
 * @brief Reads the requested image location without allocations.
 * @param widget Borrowed live UI thread button or NULL.
 * @return LEFT/RIGHT/TOP/BOTTOM or LEFT when error; the cause is saved in the app.
 */
tkui_button_image_placement tkui_button_get_image_placement(const tkui_widget *widget)
{
    if (tkui_sdl_app_button_check(widget) != TKUI_OK)
    {
        return TKUI_BUTTON_IMAGE_LEFT;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.button.image_placement;
}

/**
 * @brief Sets the logical size of the image without reducing the font.
 * @param widget Borrowed live UI thread button; not NULL.
 * @param width Width 1..4096 DIP; 0 is only allowed with height=0.
 * @param height Height 1..4096 DIP; 0/0 uses the source pixels as DIP.
 * @return OK or check/MEMORY/layout error; if failed, the previous pair is retained.
 */
tkui_status tkui_button_set_image_extent(tkui_widget *widget, int width, int height)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    tkui_button_state next;
    if (status != TKUI_OK)
    {
        return status;
    }
    next = widget->state.button;
    next.image_width = width;
    next.image_height = height;
    return image_set_parameters(widget, &next);
}

/**
 * @brief Reads the requested image sizes without referring to SDL and allocations.
 * @param widget Borrowed live UI thread button; not NULL.
 * @param width Mandatory width output in DIP, 0 for source size; saved on error.
 * @param height Mandatory height output in DIP, 0 for base size; saved on error.
 * @return OK or check/argument error; both outputs are published only on success.
 */
tkui_status tkui_button_get_image_extent(const tkui_widget *widget, int *width, int *height)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!width || !height)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    *width = widget->state.button.image_width;
    *height = widget->state.button.image_height;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Specifies the space between the image and the non-empty caption.
 * @param widget Borrowed live UI thread button; not NULL.
 * @param gap Range 0..256 DIP; without caption does not occupy space.
 * @return OK or check/MEMORY/layout error; incorrect value does not change the state.
 */
tkui_status tkui_button_set_image_gap(tkui_widget *widget, int gap)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    tkui_button_state next;
    if (status != TKUI_OK)
    {
        return status;
    }
    next = widget->state.button;
    next.image_gap = gap;
    return image_set_parameters(widget, &next);
}

/**
 * @brief Reads the requested space, which is also saved after the image is cleared.
 * @param widget Borrowed live UI thread button or NULL.
 * @return A space in the DIP or 0 in case of error; the cause is stored in the app.
 */
int tkui_button_get_image_gap(const tkui_widget *widget)
{
    if (tkui_sdl_app_button_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.button.image_gap;
}
