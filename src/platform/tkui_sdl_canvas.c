/**
 * @file tkui_sdl_canvas.c
 * @brief Control CPU framebuffer and display frames when resizing SDL window.
 */
#include "tkui_sdl_canvas.h"
#include "tactik/tui.h"
#include <SDL3/SDL.h>

/** @brief The memory limit is consistent with the existing Windows CPU renderer: 64 MiB pixels. */
#define TKUI_SDL_CANVAS_MAX_PIXELS (16u * 1024u * 1024u)

/** @brief The canvas owns only pixels; the window belongs to the calling application. */
struct tkui_sdl_canvas
{
    tkui_sdl_window *window;
    SDL_WindowID window_id;
    SDL_Surface *frame; /**< Introducing pixels for resizing in Windows. */
    uint32_t *pixels;
    int width, height, busy, full_dirty, has_dirty;
    int frame_ready;    /**< The buffer contains a complete frame that is ready for display. */
    int resize_pending; /**< The new sized surface is still waiting for the first frame. */
    uint32_t background;
    tkui_core_rect dirty;
};

/**
 * @brief Checks the dimensions before selecting pixels of the canvas or SDL window surface.
 * @param width The width of the frame in physical pixels.
 * @param height The frame height in physical pixels.
 * @return A non-zero value for positive sizes within the CPU renderer budget.
 */
static int canvas_size_supported(int width, int height)
{
    return width > 0 && height > 0 && width <= 32767 && height <= 32767 &&
           (size_t)width * (size_t)height <= TKUI_SDL_CANVAS_MAX_PIXELS;
}

/**
 * @brief Displays the finished pixels in the original scale against the new client size.
 * @param canvas Borrowed canvas with completed frame; occupied until end of show, not NULL.
 * @param window The borrowed window of this canvas in the UI thread is not NULL.
 * @return true after display, false on SDL error; the original frame remains on the canvas.
 */
static bool canvas_present_resize(tkui_sdl_canvas *canvas, SDL_Window *window)
{
    SDL_Surface *target;
    int width, height;
    if (!SDL_GetWindowSizeInPixels(window, &width, &height) ||
        !canvas_size_supported(width, height))
    {
        return false;
    }
    target = SDL_GetWindowSurface(window);
    if (!target)
    {
        return false;
    }
    if (target->w > canvas->width || target->h > canvas->height)
    {
        uint32_t rgb = canvas->background;
        Uint32 fill = SDL_MapSurfaceRGB(target, (Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb);
        if (!SDL_FillSurfaceRect(target, NULL, fill))
        {
            return false;
        }
    }

    /* The rendering borrows opaque pixels. SDL cuts them along the new edges of the window. */
    return SDL_BlitSurface(canvas->frame, NULL, target, NULL) && SDL_UpdateWindowSurface(window);
}

/**
 * @brief Restores the drawing during the system drag cycle of the window border.
 * @param context Borrowing canvas before removing the observer; used only in the UI thread.
 * @param event Borrowed SDL event, not NULL; remains in queue for normal layout.
 * @return true; the observer does not filter the event and does not call the application handlers.
 */
static bool SDLCALL canvas_watch_resize(void *context, SDL_Event *event)
{
    tkui_sdl_canvas *canvas = (tkui_sdl_canvas *)context;
    if ((event->type != SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
         event->type != SDL_EVENT_WINDOW_EXPOSED) ||
        !SDL_IsMainThread() || event->window.windowID != canvas->window_id)
    {
        return true;
    }
    if (event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
    {
        /* SDL only marks the surface as obsolete after this event is sent. */
        canvas->resize_pending = 1;
        canvas->full_dirty = 1;
    }
    else if (canvas->resize_pending && canvas->frame_ready && !canvas->busy)
    {
        SDL_Window *window = SDL_GetWindowFromEvent(event);
        if (window)
        {
            canvas->busy = 1;
            canvas->resize_pending = 0;
            if (!canvas_present_resize(canvas, window))
            {
                canvas->resize_pending = 1;
            }
            canvas->busy = 0;
        }
    }
    return true;
}

/**
 * @brief Merges a non-empty area with the waiting one without calling user code.
 * @param canvas Borrowing canvas of current thread; not NULL.
 * @param dirty A borrowed non-empty area in physical pixels; not NULL.
 * @return Returns nothing; the union does not perform coordinate readings.
 */
static void canvas_merge(tkui_sdl_canvas *canvas, const tkui_core_rect *dirty)
{
    if (!canvas->has_dirty)
    {
        canvas->dirty = *dirty;
        canvas->has_dirty = 1;
        return;
    }
    if (dirty->left < canvas->dirty.left)
    {
        canvas->dirty.left = dirty->left;
    }
    if (dirty->top < canvas->dirty.top)
    {
        canvas->dirty.top = dirty->top;
    }
    if (dirty->right > canvas->dirty.right)
    {
        canvas->dirty.right = dirty->right;
    }
    if (dirty->bottom > canvas->dirty.bottom)
    {
        canvas->dirty.bottom = dirty->bottom;
    }
}

/**
 * @brief Checks the stream/window and gets the size without changing the canvas state.
 * @param canvas Borrowed canvas or NULL for the error being diagnosed.
 * @param size Required output of the actual physical size.
 * @return OK or argument, window, or stream error; output is saved if service fails.
 */
static tkui_sdl_status canvas_check(tkui_sdl_canvas *canvas, tkui_sdl_size *size)
{
    if (!canvas)
    {
        return TKUI_SDL_ARGUMENT;
    }
    return tkui_sdl_window_size(canvas->window, size);
}

/**
 * @brief Creates a canvas and enables the display of the finished frame when the window is resized.
 * @param window The active window of the current thread; not NULL.
 * @param result Mandatory ownership output; gets NULL on error.
 * @return OK or window, stream, argument, or memory error; frame buffer not yet selected.
 */
tkui_sdl_status tkui_sdl_canvas_create(tkui_sdl_window *window, tkui_sdl_canvas **result)
{
    tkui_sdl_canvas *canvas;
    void *native = NULL;
    tkui_sdl_status status;
    if (!result)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *result = NULL;
    status = tkui_sdl_window_native_handle(window, &native);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    canvas = (tkui_sdl_canvas *)tkui_alloc(sizeof(*canvas));
    if (!canvas)
    {
        return TKUI_SDL_MEMORY;
    }
    status = tkui_sdl_window_canvas_ref(window, 1);
    if (status != TKUI_SDL_OK)
    {
        tkui_free(canvas);
        return status;
    }
    canvas->window = window;
    canvas->full_dirty = 1;
    /* In Windows, the system loop blocks the normal render. On Wayland, EXPOSED can come before the
       configure confirmation: the surface there publishes only the main loop. */
    if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "windows") == 0)
    {
        canvas->window_id = SDL_GetWindowID((SDL_Window *)native);
        if (!SDL_AddEventWatch(canvas_watch_resize, canvas))
        {
            tkui_sdl_window_canvas_ref(window, 0);
            tkui_free(canvas);
            return TKUI_SDL_MEMORY;
        }
    }
    *result = canvas;
    return TKUI_SDL_OK;
}

/**
 * @brief Removes the SDL observer and releases the canvas data from the active drawing.
 * @param canvas Owner canvas or NULL; window remains active with owner.
 * @return OK on release; error saves canvas and its pixels.
 */
tkui_sdl_status tkui_sdl_canvas_destroy(tkui_sdl_canvas *canvas)
{
    tkui_sdl_status status;
    if (!canvas)
    {
        return TKUI_SDL_OK;
    }
    status = tkui_sdl_check_thread();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (canvas->busy)
    {
        return TKUI_SDL_BUSY;
    }
    if (canvas->window_id)
    {
        SDL_RemoveEventWatch(canvas_watch_resize, canvas);
    }
    tkui_sdl_window_canvas_ref(canvas->window, 0);
    SDL_DestroySurface(canvas->frame);
    tkui_free(canvas->pixels);
    tkui_free(canvas);
    return TKUI_SDL_OK;
}

/**
 * @brief Marks the area for the current or next frame with a safe cut.
 * @param canvas Borrowing canvas of current thread; not NULL.
 * @param dirty The semi-open area of physical pixels or NULL for a full frame.
 * @return OK or error; the overturned area does not change the accumulated state.
 */
tkui_sdl_status tkui_sdl_canvas_invalidate(tkui_sdl_canvas *canvas, const tkui_core_rect *dirty)
{
    tkui_sdl_size size;
    tkui_core_rect clipped;
    tkui_sdl_status status = canvas_check(canvas, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!dirty)
    {
        canvas->full_dirty = 1;
        return TKUI_SDL_OK;
    }
    if (dirty->right < dirty->left || dirty->bottom < dirty->top)
    {
        return TKUI_SDL_ARGUMENT;
    }
    clipped = *dirty;
    if (clipped.left < 0)
    {
        clipped.left = 0;
    }
    if (clipped.top < 0)
    {
        clipped.top = 0;
    }
    if (clipped.right > size.pixel_width)
    {
        clipped.right = size.pixel_width;
    }
    if (clipped.bottom > size.pixel_height)
    {
        clipped.bottom = size.pixel_height;
    }
    if (clipped.left < clipped.right && clipped.top < clipped.bottom)
    {
        canvas_merge(canvas, &clipped);
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Converts window events that lose content to a full redrawing request.
 * @param canvas Borrowed active canvas; not NULL.
 * @param event Borrowing event snapshot; not NULL, data is not retained.
 * @return OK or window/stream/argument error; the canvas is not affected by the external event.
 */
tkui_sdl_status tkui_sdl_canvas_handle(tkui_sdl_canvas *canvas, const tkui_sdl_event *event)
{
    tkui_sdl_size size;
    tkui_sdl_status status = canvas_check(canvas, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!event)
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (event->window == canvas->window &&
        (event->type == TKUI_SDL_EVENT_EXPOSED || event->type == TKUI_SDL_EVENT_SHOWN ||
         event->type == TKUI_SDL_EVENT_RESIZED || event->type == TKUI_SDL_EVENT_SCALE_CHANGED))
    {
        canvas->full_dirty = 1;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Checks the frame budget and replaces the buffer after successful allocation for the new size.
 * @param canvas Borrowed canvas out of draw; not NULL.
 * @param size Borrowed current SDL window size; not NULL.
 * @return OK or MEMORY; old pixels and sizes are retained on failure.
 */
static tkui_sdl_status canvas_resize(tkui_sdl_canvas *canvas, const tkui_sdl_size *size)
{
    uint32_t *pixels;
    size_t count;
    if (canvas->width == size->pixel_width && canvas->height == size->pixel_height)
    {
        return TKUI_SDL_OK;
    }
    canvas->full_dirty = 1;
    if (!canvas_size_supported(size->pixel_width, size->pixel_height))
    {
        return TKUI_SDL_MEMORY;
    }
    count = (size_t)size->pixel_width * (size_t)size->pixel_height;
    /* The upper limit of 16 million pixels leaves the size in bytes represented by x86. */
    pixels = (uint32_t *)tkui_alloc(count * sizeof(*pixels));
    if (!pixels)
    {
        return TKUI_SDL_MEMORY;
    }
    if (canvas->window_id)
    {
        /* Both parts of the finished frame are replaced only after successful selection. */
        SDL_Surface *frame = SDL_CreateSurfaceFrom(size->pixel_width,
                                                   size->pixel_height,
                                                   SDL_PIXELFORMAT_XRGB8888,
                                                   pixels,
                                                   size->pixel_width * 4);
        if (!frame)
        {
            tkui_free(pixels);
            return TKUI_SDL_MEMORY;
        }
        SDL_DestroySurface(canvas->frame);
        canvas->frame = frame;
    }
    tkui_free(canvas->pixels);
    canvas->pixels = pixels;
    canvas->width = size->pixel_width;
    canvas->height = size->pixel_height;
    return TKUI_SDL_OK;
}

/**
 * @brief Draws and displays the accumulated frame, saving the new invalidation from the callback.
 * @param canvas Borrowing canvas of current thread; not NULL.
 * @param background Color 0xRRGGBB for cleanup; the older byte is ignored.
 * @param draw Scene handler or NULL for solid fill.
 * @param context Borrowing data from the processor; NULL is allowed by its contract.
 * @return OK for shown/clean frame or frame deferred due to new SDK size. Draw/present error
 * saves dirty. Only completed frame is available for display when resize.
 */
tkui_sdl_status tkui_sdl_canvas_render(tkui_sdl_canvas *canvas,
                                       uint32_t background,
                                       tkui_sdl_canvas_draw_fn draw,
                                       void *context)
{
    tkui_sdl_size size;
    tkui_raster_surface surface;
    tkui_core_rect dirty;
    tkui_sdl_rect present;
    tkui_sdl_status status = canvas_check(canvas, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (canvas->busy)
    {
        return TKUI_SDL_BUSY;
    }
    status = canvas_resize(canvas, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    background &= 0x00ffffffu;
    if (canvas->background != background)
    {
        canvas->full_dirty = 1;
    }
    if (!canvas->full_dirty && !canvas->has_dirty)
    {
        return TKUI_SDL_OK;
    }
    if (canvas->full_dirty)
    {
        dirty.left = 0;
        dirty.top = 0;
        dirty.right = canvas->width;
        dirty.bottom = canvas->height;
    }
    else
    {
        dirty = canvas->dirty;
    }
    surface.pixels = canvas->pixels;
    surface.width = canvas->width;
    surface.height = canvas->height;
    surface.stride_pixels = (size_t)canvas->width;
    surface.clip = dirty;
    surface.alpha = 0xff000000u;
    /* After the snapshot, new requests belong to the next frame even with an embedded callback. */
    canvas->full_dirty = 0;
    canvas->has_dirty = 0;
    canvas->busy = 1;
    canvas->frame_ready = 0;
    if (!tkui_raster_fill(&surface, background))
    {
        status = TKUI_SDL_ARGUMENT;
    }
    else if (draw)
    {
        status = draw(&surface, context);
    }
    if (status == TKUI_SDL_OK)
    {
        present.x = dirty.left;
        present.y = dirty.top;
        present.width = dirty.right - dirty.left;
        present.height = dirty.bottom - dirty.top;
        /* A change in size within present should remain a request for the next display. */
        canvas->resize_pending = 0;
        status = tkui_sdl_window_present(canvas->window,
                                         canvas->pixels,
                                         canvas->width,
                                         canvas->height,
                                         (size_t)canvas->width * sizeof(*canvas->pixels),
                                         &present);
        if (status == TKUI_SDL_OK)
        {
            canvas->frame_ready = 1;
            canvas->background = background;
        }
        else if (status == TKUI_SDL_ARGUMENT)
        {
            tkui_sdl_size current;
            tkui_sdl_status refreshed = tkui_sdl_window_size(canvas->window, &current);
            if (refreshed != TKUI_SDL_OK)
            {
                status = refreshed;
            }
            else if (current.pixel_width != canvas->width || current.pixel_height != canvas->height)
            {
                /* SDK could change size after canvas_check, including the first Wayland configure. Do not show
                   old pixels and do not repeat user draw inside the frame. */
                canvas->full_dirty = 1;
                status = tkui_sdl_window_request_redraw(canvas->window);
            }
        }
    }
    canvas->busy = 0;
    if (status != TKUI_SDL_OK)
    {
        canvas_merge(canvas, &dirty);
        return status;
    }
    return TKUI_SDL_OK;
}
