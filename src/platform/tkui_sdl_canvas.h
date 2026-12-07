/**
 * @file tkui_sdl_canvas.h
 * @brief The CPU-owned framebuffer of SDL windows with general rasterization and partial refresh.
 * @note The experimental layer does not create components. All operations belong to the SDL
 * stream. The window is preserved until the canvas is successfully destroyed; one canvas is the
 * only owner of the window drawing. You cannot simultaneously use another renderer or directly
 * change the SDL surface.
 */
#ifndef TACTIK_SDL_CANVAS_H
#define TACTIK_SDL_CANVAS_H

#include "tkui_sdl.h"
#include "../core/tkui_raster.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Owner of pixels and accumulated refresh area of one borrowed window. */
typedef struct tkui_sdl_canvas tkui_sdl_canvas;

/**
 * @brief Draws the scene into a limited area of the already cleared opaque framebuffer.
 * @param surface Borrowed view; not NULL, only valid until returned. Coordinates refer to the
 * entire framebuffer; drawing is allowed only inside the clip. View fields are not changed,
 * pixels are not saved and are not released by the handler.
 * @param context Borrowing scene data; the handler determines the NULL validity.
 * @return OK to show the frame; other code defers the display and saves the area for repeat.
 * @note Each call redraws the entire scene that enters the clip, including overlays. Invalidate
 * is enabled and schedules the next frame; nested render/destroy returns BUSY. You cannot
 * destroy a window from the handler; its closure is performed after render.
 */
typedef tkui_sdl_status (*tkui_sdl_canvas_draw_fn)(tkui_raster_surface *surface, void *context);

/**
 * @brief Creates a canvas; the physical pixel buffer is extracted on the first render.
 * @param window Borrowed active window; not NULL, preserved until destroy.
 * @param result Required possession output; NULL on failure, destroy required on success.
 * @return OK or argument, thread, window, or memory error.
 */
tkui_sdl_status tkui_sdl_canvas_create(tkui_sdl_window *window, tkui_sdl_canvas **result);

/**
 * @brief Releases the canvas and its pixels, keeping the window to the owner.
 * @param canvas Passed active canvas or NULL for no work.
 * @return OK on release; BUSY inside draw or error stream/window retains ownership.
 */
tkui_sdl_status tkui_sdl_canvas_destroy(tkui_sdl_canvas *canvas);

/**
 * @brief Merges the modified area with the pending redrawing part of the frame.
 * @param canvas Borrowed active canvas; not NULL.
 * @param dirty Borrowing a semi-open rectangle of physical pixels or NULL for the entire frame.
 * Empty/outer area is omitted; inverted borders are not allowed.
 * @return OK or argument/stream/window error; the range does not change on error.
 */
tkui_sdl_status tkui_sdl_canvas_invalidate(tkui_sdl_canvas *canvas, const tkui_core_rect *dirty);

/**
 * @brief Requests a full frame when exposing, showing, resizing or zooming a window.
 * @param canvas Borrowed active canvas; not NULL.
 * @param event Borrowed SDL snapshot; not NULL, foreign and other events are skipped.
 * @return OK or argument/stream/window error; the event contents are not changed.
 */
tkui_sdl_status tkui_sdl_canvas_handle(tkui_sdl_canvas *canvas, const tkui_sdl_event *event);

/**
 * @brief Updates the physical size, draws the waiting area, and displays it via SDL.
 * @param canvas Borrowed active canvas; not NULL.
 * @param background Opaque background color 0xRRGGBB; senior byte ignored. Change of color
 * requests full frame; cleanup is done before draw.
 * @param draw Optional handler of the entire scene; NULL displays only the background.
 * @param context Borrowing draw; NULL is allowed by its contract.
 * @return OK, including a blank frame without draw and a frame deferred after new SDK resize;
 * BUSY when embedded call, MEMORY when failure to draw or exceeding 16 million pixels/32767 on
 * the axis, otherwise SDL/draw error.
 * @note Resize completely refreshes the buffer. If the selection fails, the previous memory is
 * retained; if draw/present fails, the area is left for redrawing. If resize is successful, the
 * previous representations are invalid. Dimensions are read in physical pixels, not DIP. If the
 * owner has not presented a new size frame, EXPOSED in the Windows loop displays the last
 * completed frame and fills the opened area with its background. If the SDK has resized between
 * draw and present, a full EXPOSED of the next frame is requested. draw is not recalled within
 * the current render; incorrect size of direct present is still rejected by the window service.
 */
tkui_sdl_status tkui_sdl_canvas_render(tkui_sdl_canvas *canvas,
                                       uint32_t background,
                                       tkui_sdl_canvas_draw_fn draw,
                                       void *context);

#ifdef __cplusplus
}
#endif
#endif
