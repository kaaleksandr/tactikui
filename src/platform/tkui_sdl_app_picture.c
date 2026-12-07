/** @file tkui_sdl_app_picture.c @brief Public SDL PictureBox and atomic property PBGRA. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#endif
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_image_decode.h>
#include <limits.h>

/**
 * @brief Checks the live PictureBox and stream before accessing the image.
 * @param widget Borrowed handle or NULL; must belong to the current UI thread.
 * @return OK or ARGUMENT/THREAD; the error is written to the attachment of the active handle.
 */
static tkui_status picture_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(
        widget->state.app, widget->state.kind == TKUI_PICTURE_BOX ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Publishes PictureBox/GIF image and tree geometry in one transaction.
 * @param widget Verified borrowed PictureBox/GIF UI thread; not NULL.
 * @param next A new picture frame; a separate pixel is passed on any result for the PictureBox.
 * @param gif New GIF or NULL for PictureBox; separate data is passed on any result. GIF pixels
 * only borrow the current frame data, are not independently released.
 * @return OK or error with previous model/layout/deadline; no CHANGE events.
 */
tkui_status tkui_sdl_app_image_publish(tkui_widget *widget,
                                       tkui_picture_state next,
                                       const tkui_gif_state *gif)
{
    tkui_app *app = widget->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_picture_state previous = widget->state.picture;
    tkui_gif_state previous_gif = widget->state.gif;
    uint64_t started = widget->gif_started_at, deadline = widget->gif_deadline;
    int active = widget->gif_active;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status = TKUI_OK;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    widget->state.picture = next;
    if (gif)
    {
        widget->state.gif = *gif;
        if (gif->data != previous_gif.data)
        {
            widget->gif_active = 0;
            widget->gif_started_at = widget->gif_deadline = 0;
        }
    }
    if (window->state.update_depth)
    {
        window->state.layout_pending = 1;
    }
    else
    {
        status = tkui_sdl_app_text_relayout_atomic(window);
    }
    if (status != TKUI_OK && !widget->state.dead)
    {
        widget->state.picture = previous;
        widget->state.gif = previous_gif;
        widget->gif_active = active;
        widget->gif_started_at = started;
        widget->gif_deadline = deadline;
        if (gif)
        {
            if (gif->data != previous_gif.data)
            {
                tkui_decoded_gif_destroy(gif->data);
            }
        }
        else if (next.pixels != previous.pixels)
        {
            tkui_free(next.pixels);
        }
    }
    else
    {
        if (gif)
        {
            if (gif->data != previous_gif.data)
            {
                tkui_decoded_gif_destroy(previous_gif.data);
            }
            if (!widget->state.dead)
            {
                tkui_sdl_app_gif_refresh(widget);
            }
        }
        else if (next.pixels != previous.pixels)
        {
            tkui_free(previous.pixels);
        }
        if (!window->state.dead)
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Decodes the first PNG/JPEG/BMP/GIF frame and replaces the image after successful layout.
 * @param widget Borrowed live PictureBox of the current thread; not NULL.
 * @param data Borrowing encoded bytes; not NULL, after returning are not used.
 * @param size Size 1..INT_MAX bytes; decoded image is limited to 16 million pixels.
 * @return OK or check/decoder/layout error; previous image is saved on failure.
 */
tkui_status tkui_picture_box_load_memory(tkui_widget *widget, const void *data, size_t size)
{
    tkui_status status = picture_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_picture_state next = widget->state.picture;
        status = tkui_decode_image_memory(data, size, &next.pixels, &next.width, &next.height);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(widget->state.app, status);
        }
        return tkui_sdl_app_image_publish(widget, next, NULL);
    }
#else
    (void)data;
    (void)size;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Reads the file with a common CRT reader, then invokes an atomic boot from memory.
 * @param widget Borrowed live PictureBox of the current thread; not NULL.
 * @param path Borrowed non-empty strict UTF-8 path; not NULL, locale not used.
 * @return OK or check/IO/decoder/layout error; stream and encoded buffer always closed.
 */
tkui_status tkui_picture_box_load_file_utf8(tkui_widget *widget, const char *path)
{
    unsigned char *data = NULL;
    size_t bytes = 0;
    tkui_status status = picture_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_core_read_file_utf8(path, INT_MAX, &data, &bytes);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    /* After publishing, a closing callback is possible: widget is not read again. */
    status = tkui_picture_box_load_memory(widget, data, bytes);
    tkui_free(data);
    return status;
}

/**
 * @brief Cleans the image, preserving mode and style after successful placement.
 * @param widget Borrowed live PictureBox of the current thread; not NULL.
 * @return OK or check/layout error; re-clean does not allocate memory.
 */
tkui_status tkui_picture_box_clear(tkui_widget *widget)
{
    tkui_status status = picture_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.picture.pixels)
    {
        tkui_picture_state next = widget->state.picture;
        next.pixels = NULL;
        next.width = next.height = 0;
        return tkui_sdl_app_image_publish(widget, next, NULL);
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Returns the size of the source image without memory allocation.
 * @param widget Borrowed live PictureBox of the current thread; not NULL.
 * @param width Required output width in source pixels; saved on error.
 * @param height Mandatory output height in source pixels; saved on error.
 * @return OK, including 0/0 without image, or handle/stream/argument error.
 */
tkui_status tkui_picture_box_get_image_size(const tkui_widget *widget, int *width, int *height)
{
    tkui_status status = picture_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!width || !height)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    *width = widget->state.picture.width;
    *height = widget->state.picture.height;
    return TKUI_OK;
}

/**
 * @brief Changes one of six modes, atomically updating the mixed-tree sizes.
 * @param widget Borrowed live PictureBox of the current thread; not NULL.
 * @param mode NORMAL..FILL; AUTO_SIZE ignores width/height/grow, but takes into account minimums.
 * @return OK or check/layout error; old mode and geometry are retained on failure.
 */
tkui_status tkui_picture_box_set_size_mode(tkui_widget *widget, tkui_picture_size_mode mode)
{
    tkui_status status = picture_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode < TKUI_PICTURE_NORMAL || mode > TKUI_PICTURE_FILL)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.picture.size_mode != mode)
    {
        tkui_picture_state next = widget->state.picture;
        next.size_mode = mode;
        return tkui_sdl_app_image_publish(widget, next, NULL);
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads mode without allocating memory and changing the image.
 * @param widget Borrowed PictureBox of current thread or NULL.
 * @return The current mode or ZOOM on error, written in the application of the active handle.
 */
tkui_picture_size_mode tkui_picture_box_get_size_mode(const tkui_widget *widget)
{
    return picture_check(widget) == TKUI_OK ? widget->state.picture.size_mode : TKUI_PICTURE_ZOOM;
}
