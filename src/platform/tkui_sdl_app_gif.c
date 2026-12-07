/** @file tkui_sdl_app_gif.c @brief Public SDL GifAnimation: model, load and playback API. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_gif_clock.h>
#include <tactik/core/tkui_image_decode.h>
#include <limits.h>

/**
 * @brief Checks the stream and view before calling the GIF model.
 * @param widget Borrowed UI thread handle or NULL; must be GifAnimation.
 * @return OK or ARGUMENT/THREAD; status is written to the attachment of the active handle.
 */
static tkui_status gif_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(widget->state.app,
                                 widget->state.kind == TKUI_GIF_ANIMATION ? TKUI_OK
                                                                          : TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Saves the balance before changing the speed, index, or play request.
 * @param widget Verified borrowed GIF of UI thread; not NULL.
 * @return Returns nothing; the existing deadline is removed without SDK timer operations.
 */
static void gif_suspend(tkui_widget *widget)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_gif_suspend(widget, tkui_sdl_ticks());
#else
    (void)widget;
#endif
}

/**
 * @brief Negotiates a new playback and disables the current area without allocations and callbacks.
 * @param widget Verified borrowed GIF of UI thread; not NULL.
 * @return OK or UNSUPPORTED without APP_TEXT; frame model is not replaced.
 */
static tkui_status gif_changed(tkui_widget *widget)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_sdl_app_gif_refresh(widget);
    tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Publish or clean the finished model along with dimensions and mixed-tree layout.
 * @param widget Verified borrowed GIF of UI thread; not NULL.
 * @param data New custom frameset or NULL; consumed on any result.
 * @return OK or error with previous model, frame, geometry and deadline.
 */
static tkui_status gif_publish(tkui_widget *widget, tkui_decoded_gif *data)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_gif_state next = widget->state.gif;
    tkui_picture_state picture = widget->state.picture;
    next.data = data;
    next.frame_index = next.completed_plays = 0;
    next.remaining_delay_ms = next.remaining_delay_units = 0;
    next.playback_finished = 0;
    next.requested_playback_state =
        data && data->count > 1 ? TKUI_ANIMATION_PLAYING : TKUI_ANIMATION_STOPPED;
    picture.pixels = data ? data->frames[0].pixels : NULL;
    picture.width = data ? data->width : 0;
    picture.height = data ? data->height : 0;
    if (data)
    {
        tkui_core_gif_reset_delay(&next);
    }
    return tkui_sdl_app_image_publish(widget, picture, &next);
#else
    tkui_decoded_gif_destroy(data);
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Decodes all GIF frames before atomic replacement of the previous model.
 * @param widget Borrowed live GifAnimation of current thread; not NULL.
 * @param data Borrowing GIF bytes before returning; not NULL, other formats are not accepted.
 * @param size Size 1..INT_MAX bytes; decoded limits 4096 frames and 64 MiB.
 * @return OK or decoder/layout error; multiframe GIF receives play request.
 */
tkui_status tkui_gif_animation_load_memory(tkui_widget *widget, const void *data, size_t size)
{
    tkui_decoded_gif *decoded = NULL;
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_decode_gif_memory(data, size, &decoded);
    return status == TKUI_OK ? gif_publish(widget, decoded)
                             : tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Reads a strict UTF-8 file through a common CRT reader and loads the finished GIF frames.
 * @param widget Borrowed live GifAnimation of current thread; not NULL.
 * @param path Borrowed non-empty UTF-8 path; not NULL, not used after return.
 * @return OK or check/IO/decoder/layout error; previous animation is retained on failure.
 */
tkui_status tkui_gif_animation_load_file_utf8(tkui_widget *widget, const char *path)
{
    unsigned char *data = NULL;
    size_t bytes = 0;
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_core_read_file_utf8(path, INT_MAX, &data, &bytes);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    /* After loading the widget do not read: layout callback can close the window. */
    status = tkui_gif_animation_load_memory(widget, data, bytes);
    tkui_free(data);
    return status;
}

/**
 * @brief Cleans up frames and deadline while preserving speed, image mode and style.
 * @param widget Borrowed live GifAnimation of current thread; not NULL.
 * @return OK or check/layout error; re-clean does not allocate memory.
 */
tkui_status tkui_gif_animation_clear(tkui_widget *widget)
{
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return widget->state.gif.data ? gif_publish(widget, NULL) : TKUI_OK;
}

/**
 * @brief Continues the current frame or starts the GIF first after the natural completion.
 * @param widget Borrowed live GifAnimation of the current thread with frames; not NULL.
 * @return OK or ARGUMENT without frames; for one frame STOPPED is kept without deadline.
 */
tkui_status tkui_gif_animation_play(tkui_widget *widget)
{
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!widget->state.gif.data)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.gif.data->count < 2)
    {
        return TKUI_OK;
    }
    if (widget->state.gif.playback_finished)
    {
        gif_suspend(widget);
        widget->state.gif.frame_index = widget->state.gif.completed_plays = 0;
        widget->state.gif.playback_finished = 0;
        widget->state.picture.pixels = widget->state.gif.data->frames[0].pixels;
        tkui_core_gif_reset_delay(&widget->state.gif);
    }
    widget->state.gif.requested_playback_state = TKUI_ANIMATION_PLAYING;
    return gif_changed(widget);
}

/**
 * @brief Preserves the frame and the logical remainder until the next frame.
 * @param widget Borrowed live GifAnimation of the current thread; not NULL, frames are optional.
 * @return OK or check error; pause only changes PLAYING, no allocations or events.
 */
tkui_status tkui_gif_animation_pause(tkui_widget *widget)
{
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.gif.requested_playback_state == TKUI_ANIMATION_PLAYING)
    {
        gif_suspend(widget);
        widget->state.gif.requested_playback_state = TKUI_ANIMATION_PAUSED;
    }
    return gif_changed(widget);
}

/**
 * @brief Removes the deadline and returns the first frame with full delay.
 * @param widget Borrowed live GifAnimation of the current thread; not NULL, frames are optional.
 * @return OK or check error; speed, model and mode do not change, no events.
 */
tkui_status tkui_gif_animation_stop(tkui_widget *widget)
{
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    gif_suspend(widget);
    widget->state.gif.frame_index = widget->state.gif.completed_plays = 0;
    widget->state.gif.playback_finished = 0;
    widget->state.gif.requested_playback_state = TKUI_ANIMATION_STOPPED;
    if (widget->state.gif.data)
    {
        widget->state.picture.pixels = widget->state.gif.data->frames[0].pixels;
        tkui_core_gif_reset_delay(&widget->state.gif);
    }
    return gif_changed(widget);
}

/**
 * @brief Selects a frame with full delay, keeping the play/pause/stop request.
 * @param widget Borrowed live GifAnimation of the current thread with frames; not NULL.
 * @param index Index 0..count-1; re-picking restarts the full delay.
 * @return OK or ARGUMENT/THREAD; the error index retains the previous state.
 */
tkui_status tkui_gif_animation_set_frame_index(tkui_widget *widget, int index)
{
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!widget->state.gif.data || index < 0 || (unsigned)index >= widget->state.gif.data->count)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    gif_suspend(widget);
    widget->state.gif.frame_index = (unsigned)index;
    widget->state.gif.completed_plays = 0;
    widget->state.gif.playback_finished = 0;
    widget->state.picture.pixels = widget->state.gif.data->frames[index].pixels;
    tkui_core_gif_reset_delay(&widget->state.gif);
    return gif_changed(widget);
}

/**
 * @brief Changes the speed without losing the fractional remainder of the current frame.
 * @param widget Borrowed live GifAnimation of the current thread; not NULL, frames are optional.
 * @param percent Integer percentages 1..10000; 100 corresponds to the baseline duration of the GIF.
 * @return OK or ARGUMENT/THREAD; wrong speed saves frame, remainder and deadline.
 */
tkui_status tkui_gif_animation_set_speed(tkui_widget *widget, int percent)
{
    tkui_status status = gif_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (percent < 1 || percent > 10000)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.gif.speed_percent != percent)
    {
        gif_suspend(widget);
        widget->state.gif.speed_percent = percent;
        widget->state.gif.remaining_delay_ms =
            tkui_core_gif_delay(widget->state.gif.remaining_delay_units, percent);
        return gif_changed(widget);
    }
    return TKUI_OK;
}

/**
 * @brief Changes the image geometry atomically, preserving playback and remaining delay.
 * @param widget Borrowed live GifAnimation of current thread; not NULL.
 * @param mode NORMAL..FILL; AUTO_SIZE ignores width/height/grow, takes minimums into account.
 * @return OK or check/layout error; if failed, the old mode and model are retained.
 */
tkui_status tkui_gif_animation_set_size_mode(tkui_widget *widget, tkui_picture_size_mode mode)
{
    tkui_status status = gif_check(widget);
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
        tkui_picture_state picture = widget->state.picture;
        tkui_gif_state gif = widget->state.gif;
        picture.size_mode = mode;
        return tkui_sdl_app_image_publish(widget, picture, &gif);
    }
#endif
    return TKUI_OK;
}

/**
 * @brief Returns the source GIF canvas without memory allocation.
 * @param widget Borrowed live GifAnimation of current thread; not NULL.
 * @param width Required output of the source width in pixels; saved on error.
 * @param height Required output of the base height in pixels; saved on error.
 * @return OK, including 0/0 without frames, or ARGUMENT/THREAD.
 */
tkui_status tkui_gif_animation_get_image_size(const tkui_widget *widget, int *width, int *height)
{
    tkui_status status = gif_check(widget);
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
 * @brief Reads the number of completed frames, 0 without model without model change and memory allocation.
 * @param widget Borrowed GifAnimation of current thread or NULL.
 * @return number of completed frames, 0 without model; 0 if the check is wrong, written in the handle application.
 */
int tkui_gif_animation_get_frame_count(const tkui_widget *widget)
{
    if (gif_check(widget) != TKUI_OK)
    {
        return 0;
    }
    return widget->state.gif.data ? (int)widget->state.gif.data->count : 0;
}

/**
 * @brief Reads the current frame index, -1 without model without changing the model and allocating memory.
 * @param widget Borrowed GifAnimation of current thread or NULL.
 * @return current frame index, -1 without model; -1 if check error is written in handle.
 */
int tkui_gif_animation_get_frame_index(const tkui_widget *widget)
{
    if (gif_check(widget) != TKUI_OK)
    {
        return -1;
    }
    return widget->state.gif.data ? (int)widget->state.gif.frame_index : -1;
}

/**
 * @brief Reads speed in percentages 1..10000 without changing model and memory allocation.
 * @param widget Borrowed GifAnimation of current thread or NULL.
 * @return speed in percent 1..10000; 0 if the check written in the handle application fails.
 */
int tkui_gif_animation_get_speed(const tkui_widget *widget)
{
    if (gif_check(widget) != TKUI_OK)
    {
        return 0;
    }
    return widget->state.gif.speed_percent;
}

/**
 * @brief Reads the desired play/pause/stop regardless of visibility without changing the model and allocating memory.
 * @param widget Borrowed GifAnimation of current thread or NULL.
 * @return desired play/pause/stop regardless of visibility; TKUI_ANIMATION_STOPPED when a check error is written to the handle application.
 */
tkui_animation_state tkui_gif_animation_get_requested_playback_state(const tkui_widget *widget)
{
    if (gif_check(widget) != TKUI_OK)
    {
        return TKUI_ANIMATION_STOPPED;
    }
    return widget->state.gif.requested_playback_state;
}

/**
 * @brief Reads one of six placement modes without changing the model and memory allocation.
 * @param widget Borrowed GifAnimation of current thread or NULL.
 * @return one of six positioning modes; TKUI_PICTURE_ZOOM on check error written to handle.
 */
tkui_picture_size_mode tkui_gif_animation_get_size_mode(const tkui_widget *widget)
{
    if (gif_check(widget) != TKUI_OK)
    {
        return TKUI_PICTURE_ZOOM;
    }
    return widget->state.picture.size_mode;
}

/**
 * @brief Checks the actual deadline and visibility without switching the frame from the getter.
 * @param widget Borrowed GifAnimation of current thread or NULL.
 * @return 1 if actual playback, otherwise 0; wrong stream/handle saves error.
 */
int tkui_gif_animation_is_playing(const tkui_widget *widget)
{
    if (gif_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_gif_running(widget);
#else
    return 0;
#endif
}
