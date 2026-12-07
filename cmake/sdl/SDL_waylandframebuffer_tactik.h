/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty. In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/

/**
 * @file
 * @brief Upstream port of SDL 8167913 Wayland SHM framebuffer for SDL 3.2.30. Modified Tactik
 * UI: separate error and size checks, old Wayland API. Private implementation is included only
 * in SDL_waylandvideo.c, not in the public SDL API.
 */
#ifndef SDL_waylandframebuffer_tactik_h_
#define SDL_waylandframebuffer_tactik_h_

#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#define TACTIK_WAYLAND_BUFFER_COUNT 3

typedef struct Tactik_WaylandBuffer
{
    struct wl_buffer *buffer;
    struct Tactik_WaylandFramebuffer *owner;
    void *pixels;
    bool busy;
} Tactik_WaylandBuffer;

struct Tactik_WaylandFramebuffer
{
    Tactik_WaylandBuffer buffers[TACTIK_WAYLAND_BUFFER_COUNT];
    SDL_WindowData *window_data;
    struct wl_display *display;
    void *mapping;
    void *pixels;
    size_t bytes;
    size_t mapping_bytes;
    bool pending;
};

/**
 * @brief Sends the last full CPU frame to the free buffer without waiting for the compositor.
 * @param entry Borrowed free buffer of live framebuffer; not NULL.
 * @return true after sending; false when Wayland connection is broken.
 */
static bool Tactik_WaylandSubmitBuffer(Tactik_WaylandBuffer *entry)
{
    struct Tactik_WaylandFramebuffer *framebuffer = entry->owner;
    struct wl_surface *surface = framebuffer->window_data->surface;
    SDL_memcpy(entry->pixels, framebuffer->pixels, framebuffer->bytes);
    entry->busy = true;
    framebuffer->pending = false;
    wl_surface_attach(surface, entry->buffer, 0, 0);
    if (wl_surface_get_version(surface) >= WL_SURFACE_DAMAGE_BUFFER_SINCE_VERSION)
    {
        wl_surface_damage_buffer(surface, 0, 0, SDL_MAX_SINT32, SDL_MAX_SINT32);
    }
    else
    {
        wl_surface_damage(surface, 0, 0, SDL_MAX_SINT32, SDL_MAX_SINT32);
    }
    wl_surface_commit(surface);
    if (WAYLAND_wl_display_flush(framebuffer->display) < 0 && errno != EAGAIN)
    {
        return SDL_SetError("Wayland framebuffer flush failed");
    }
    return true;
}

/**
 * @brief Marks the buffer free only after the compositor confirms.
 * @param data Borrowed Tactik_WaylandBuffer before proxy destruction; not NULL.
 * @param buffer The borrowed proxy of the sent buffer; not NULL.
 * @return Does not return anything; if there is a waiting frame, it is immediately presented.
 */
static void Tactik_WaylandBufferRelease(void *data, struct wl_buffer *buffer)
{
    Tactik_WaylandBuffer *entry = (Tactik_WaylandBuffer *)data;
    (void)buffer;
    entry->busy = false;
    /* The callback is handled by the normal SDL pump in the UI thread and does not call user code.
     * While the window is hidden, the compositor can hold buffers: the UI thread should not
     * wait for release.
     */
    if (entry->owner->pending &&
        !(entry->owner->window_data->sdlwindow->flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)))
    {
        (void)Tactik_WaylandSubmitBuffer(entry);
    }
}

static const struct wl_buffer_listener tactik_wayland_buffer_listener = {
    Tactik_WaylandBufferRelease
};

/**
 * @brief Releases the partially created framebuffer of the window.
 * @param device Borrowed SDL video device of UI thread; not NULL.
 * @param window Borrowed window; internal can be NULL on exit.
 * @return Returns nothing; frees proxy, mmap and CPU pixels.
 */
static void Tactik_WaylandDestroyFramebuffer(SDL_VideoDevice *device, SDL_Window *window)
{
    SDL_WindowData *wind = window->internal;
    struct Tactik_WaylandFramebuffer *framebuffer;
    int index;
    (void)device;
    if (!wind || !wind->tactik_framebuffer)
    {
        return;
    }
    framebuffer = wind->tactik_framebuffer;
    wind->tactik_framebuffer = NULL;
    for (index = 0; index < TACTIK_WAYLAND_BUFFER_COUNT; ++index)
    {
        if (framebuffer->buffers[index].buffer)
        {
            wl_buffer_destroy(framebuffer->buffers[index].buffer);
        }
    }
    if (framebuffer->mapping)
    {
        munmap(framebuffer->mapping, framebuffer->mapping_bytes);
    }
    SDL_free(framebuffer->pixels);
    SDL_free(framebuffer);
}

/**
 * @brief Creates a temporary SHM file with a limited size.
 * @param bytes The number of bytes in the 1..INT32_MAX range; checked by the caller code.
 * @return The appropriate caller fd or -1 with SDL error; file is not saved to disk.
 */
static int Tactik_WaylandSHMFile(size_t bytes)
{
    const char *runtime = SDL_getenv("XDG_RUNTIME_DIR");
    char *path = NULL;
    int descriptor;
    if (!runtime || SDL_asprintf(&path, "%s/tactik-sdl-shm-XXXXXX", runtime) < 0)
    {
        SDL_SetError("Cannot prepare Wayland SHM path");
        return -1;
    }
    descriptor = mkostemp(path, O_CLOEXEC);
    if (descriptor >= 0)
    {
        /* Do not leave temporary files after close, application crash or resize. */
        if (unlink(path) < 0 || ftruncate(descriptor, (off_t)bytes) < 0)
        {
            close(descriptor);
            descriptor = -1;
        }
    }
    SDL_free(path);
    if (descriptor < 0)
    {
        SDL_SetError("Cannot allocate Wayland SHM file");
    }
    return descriptor;
}

/**
 * @brief Creates a CPU surface and three SHM buffers without loading OpenGL/Mesa.
 * @param device Borrowed SDL video device of UI thread; not NULL.
 * @param window A Wayland-borrowed window with a negotiated physical size; not NULL.
 * @param format Required output ARGB8888, guaranteed by the Wayland protocol.
 * @param pixels Required output of borrowed CPU pixels before resize/destroy.
 * @param pitch The required output of the string step in bytes, positive and multiple of four.
 * @return true on success; false on SDL error and partial resource release.
 */
static bool Tactik_WaylandCreateFramebuffer(
    SDL_VideoDevice *device, SDL_Window *window, SDL_PixelFormat *format, void **pixels, int *pitch)
{
    SDL_WindowData *wind = window->internal;
    struct Tactik_WaylandFramebuffer *framebuffer;
    struct wl_shm_pool *pool;
    int width = wind->current.pixel_width;
    int height = wind->current.pixel_height;
    int descriptor;
    int index;
    size_t bytes;
    Tactik_WaylandDestroyFramebuffer(device, window);
    /* wl_shm uses 32-bit sign sizes and offsets. */
    if (width <= 0 || height <= 0 || width > SDL_MAX_SINT32 / 4 ||
        (size_t)height > (size_t)SDL_MAX_SINT32 / TACTIK_WAYLAND_BUFFER_COUNT / 4 / width)
    {
        return SDL_SetError("Wayland framebuffer dimensions exceed SHM limits");
    }
    bytes = (size_t)width * height * 4;
    framebuffer = SDL_calloc(1, sizeof(*framebuffer));
    if (!framebuffer)
    {
        return false;
    }
    wind->tactik_framebuffer = framebuffer;
    framebuffer->bytes = bytes;
    framebuffer->window_data = wind;
    framebuffer->display = device->internal->display;
    framebuffer->mapping_bytes = bytes * TACTIK_WAYLAND_BUFFER_COUNT;
    framebuffer->pixels = SDL_calloc(1, bytes);
    if (!framebuffer->pixels)
    {
        goto failed;
    }
    descriptor = Tactik_WaylandSHMFile(framebuffer->mapping_bytes);
    if (descriptor < 0)
    {
        goto failed;
    }
    framebuffer->mapping =
        mmap(NULL, framebuffer->mapping_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, descriptor, 0);
    if (framebuffer->mapping == MAP_FAILED)
    {
        framebuffer->mapping = NULL;
        close(descriptor);
        SDL_SetError("Cannot map Wayland framebuffer");
        goto failed;
    }
    pool = wl_shm_create_pool(device->internal->shm, descriptor, (int)framebuffer->mapping_bytes);
    close(descriptor);
    if (!pool)
    {
        goto failed;
    }
    for (index = 0; index < TACTIK_WAYLAND_BUFFER_COUNT; ++index)
    {
        Tactik_WaylandBuffer *entry = &framebuffer->buffers[index];
        entry->owner = framebuffer;
        entry->pixels = (Uint8 *)framebuffer->mapping + index * bytes;
        entry->buffer = wl_shm_pool_create_buffer(
            pool, (int)(index * bytes), width, height, width * 4, WL_SHM_FORMAT_ARGB8888);
        if (!entry->buffer)
        {
            wl_shm_pool_destroy(pool);
            goto failed;
        }
        if (wl_buffer_add_listener(entry->buffer, &tactik_wayland_buffer_listener, entry) < 0)
        {
            wl_shm_pool_destroy(pool);
            goto failed;
        }
    }
    wl_shm_pool_destroy(pool);
    *format = SDL_PIXELFORMAT_ARGB8888;
    *pixels = framebuffer->pixels;
    *pitch = width * 4;
    return true;
failed:
    Tactik_WaylandDestroyFramebuffer(device, window);
    return SDL_SetError("Cannot create Wayland SHM framebuffer");
}

/**
 * @brief Presents a full CPU frame via a free SHM buffer and wl_surface commit.
 * @param device Borrowed SDL video device of UI thread; not NULL.
 * @param window Borrowed window with framebuffer of current physical size; not NULL.
 * @param rects Borrowing SDL dirty rectangles; assume NULL when numrects == 0.
 * @param numrects The number of dirty rectangles; the full frame is updated for the swappable buffers.
 * @return true after sending or saving the last frame before release; false when disconnected
 * from compositor. No free buffer is expected.
 */
static bool Tactik_WaylandUpdateFramebuffer(SDL_VideoDevice *device,
                                            SDL_Window *window,
                                            const SDL_Rect *rects,
                                            int numrects)
{
    SDL_WindowData *wind = window->internal;
    struct Tactik_WaylandFramebuffer *framebuffer = wind->tactik_framebuffer;
    int index;
    (void)device;
    (void)rects;
    (void)numrects;
    if (WAYLAND_wl_display_get_error(framebuffer->display))
    {
        return SDL_SetError("Wayland framebuffer connection lost");
    }
    framebuffer->pending = true;
    if (window->flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED))
    {
        return true;
    }
    for (index = 0; index < TACTIK_WAYLAND_BUFFER_COUNT; ++index)
    {
        if (!framebuffer->buffers[index].busy)
        {
            return Tactik_WaylandSubmitBuffer(&framebuffer->buffers[index]);
        }
    }
    /* The last frame is stored in CPU pixels; release will send it even after it goes to rest. */
    return true;
}

#endif
