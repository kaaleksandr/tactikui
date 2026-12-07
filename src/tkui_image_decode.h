/**
 * @file tkui_image_decode.h
 * @brief Window-independent decoding of images and GIF framing.
 */
#ifndef TKUI_IMAGE_DECODE_H
#define TKUI_IMAGE_DECODE_H

#include "tactik/tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Full frame PBGRA with playback delay in milliseconds. */
typedef struct tkui_decoded_gif_frame
{
    uint32_t *pixels;
    uint32_t delay;
} tkui_decoded_gif_frame;

/** @brief The current set of frames; zero total_plays means infinite replay. */
typedef struct tkui_decoded_gif
{
    tkui_decoded_gif_frame *frames;
    unsigned count, total_plays;
    int width, height;
} tkui_decoded_gif;

/**
 * @brief Decodes the first frame of PNG/JPEG/BMP/GIF without system graphics services.
 * @param data Encoded bytes borrowed before return; NULL is not allowed.
 * @param bytes The number of available bytes, from 1 to INT_MAX.
 * @param pixels The output PBGRA array for tkui_free; changes only on success.
 * @param width Output width in pixels; not NULL, changes only on success.
 * @param height Output height in pixels; not NULL, changes only on success.
 * @return TKUI_OK either argument, memory, format, or non-supported error.
 */
tkui_status tkui_decode_image_memory(
    const void *data, size_t bytes, uint32_t **pixels, int *width, int *height);

/**
 * @brief Adds a BMP header to the packed DIB without Windows SDK and decoding.
 * @param data Borrowing DIB of RT_BITMAP resource; not NULL, available until returned.
 * @param bytes DIB size 12..INT_MAX-14; header, palette and masks are checked before selection.
 * @param encoded Requires custom BMP buffer output for tkui_free; atomar on error.
 * @param encoded_bytes Required output size of BMP; atomic on error.
 * @return OK or ARGUMENT/FORMAT/MEMORY; the decoder separately checks the compression and pixel array.
 */
tkui_status tkui_image_wrap_dib(const void *data,
                                size_t bytes,
                                unsigned char **encoded,
                                size_t *encoded_bytes);

/**
 * @brief Checks and compiles all GIF frames with a limit of 4096 frames and 64 MiB of memory.
 * @param data Encoded GIF borrowed before return; NULL is not allowed.
 * @param bytes The number of available bytes, from 1 to INT_MAX.
 * @param out The receiver of the caller's set; changes only on success.
 * @return TKUI_OK either argument, memory, or format error; the previous out is retained.
 */
tkui_status tkui_decode_gif_memory(const void *data, size_t bytes, tkui_decoded_gif **out);

/**
 * @brief Releases a full or partial roster.
 * @param image The set belonging to the caller or NULL; invalid after call.
 * @return Does not return anything; releases the frames, their array and description.
 */
void tkui_decoded_gif_destroy(tkui_decoded_gif *image);

#ifdef __cplusplus
}
#endif

#endif
