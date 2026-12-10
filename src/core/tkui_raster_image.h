/**
 * @file tkui_raster_image.h
 * @brief General geometry, filtering and composition of PBGRA for CPU renderer.
 */
#ifndef TACTIK_CORE_RASTER_IMAGE_H
#define TACTIK_CORE_RASTER_IMAGE_H

#include "tkui_raster.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Borrowing image with pre-multiplied channels in numerical 0xAARRGGBB.
 * @note Dimensions are positive; product is not greater than 16*1024*1024 pixels. stride_pixels
 * is not less than width; available (height-1)*stride_pixels+width elements. Color channels are
 * not greater than alpha; source does not intersect with destination buffer.
 */
typedef struct tkui_raster_image
{
    const uint32_t *pixels;
    int width, height;
    size_t stride_pixels;
} tkui_raster_image;

/** @brief Borrowed sprite frame and its left, top, right and bottom nine-slice insets. */
typedef struct tkui_raster_slice
{
    tkui_raster_image image;   /**< Frame-local view with the atlas row pitch. */
    int source_insets[4];      /**< Nonnegative insets in source pixels, with a positive center. */
    int destination_insets[4]; /**< Nonnegative insets in physical destination pixels. */
} tkui_raster_slice;

/**
 * @brief Calculates the full geometry of the image, preserving the mode and rounding of Windows.
 * @param image Borrowing valid source; not NULL.
 * @param content Available range of physical pixels; not NULL, sizes from 1 to INT_MAX.
 * @param native_width Positive width with DPI for NORMAL/CENTER/AUTO_SIZE; otherwise ignored.
 * @param native_height Positive height with DPI for NORMAL/CENTER/AUTO_SIZE; otherwise ignored.
 * @param mode One of TKUI_PICTURE_*; AUTO_SIZE is placed here as NORMAL.
 * @param destination Required output of full rectangle before cutting; can match content, saved
 * on error. FILL returns content, draw does the cutting.
 * @return 1 for success; 0 for invalid argument or output beyond int32_t.
 */
int tkui_raster_image_destination(const tkui_raster_image *image,
                                  const tkui_core_rect *content,
                                  int native_width,
                                  int native_height,
                                  tkui_picture_size_mode mode,
                                  tkui_core_rect *destination);

/**
 * @brief Selects one PBGRA pixel by a binary filter with a source edge squeeze.
 * @param image Borrowing valid source; NULL or invalid fields result in a transparent pixel.
 * @param x Horizontal coordinate in units of 1/256 of the source pixel; for example, the whole int64_t.
 * @param y Vertical coordinate in units of 1/256 of the source pixel; for example, the whole int64_t.
 * @return Interpolated PBGRA or 0 for incorrect source; memory is not changed.
 */
uint32_t tkui_raster_image_sample(const tkui_raster_image *image, int64_t x, int64_t y);

/**
 * @brief Blends PBGRA with opaque background over a smoothed mask coating.
 * @param background The color of the existing pixel; the younger 24-bit RGB.
 * @param pixel PBGRA pixel; channels are pre-multiplied by its alpha.
 * @param coverage The number of covered subpoints from 0 to 16.
 * @param enabled A non-zero value preserves colors; zero returns the previous grayscale and translucency.
 * @param alpha Senior result byte: 0 for DIB or 0xFF000000 for SDL.
 * @return Composite pixel; if coverage/alpha is incorrect, the original background is not changed.
 */
uint32_t tkui_raster_image_composite(
    uint32_t background, uint32_t pixel, int coverage, int enabled, uint32_t alpha);

/**
 * @brief Fills the borrowed array with scaled PBGRA without blending with the background.
 * @param image Borrowing valid source; not NULL.
 * @param pixels Top-down modifiable output; not NULL, not intersecting with the source.
 * @param width Positive output width; the product of the dimensions is not greater than 16 million pixels.
 * @param height Positive exit height.
 * @param stride_pixels The output pitch in uint32_t is not less than width; padding is preserved.
 * @return 1 for success; 0 for no write for incorrect arguments. No memory is allocated.
 */
int tkui_raster_image_scale(
    const tkui_raster_image *image, uint32_t *pixels, int width, int height, size_t stride_pixels);

/**
 * @brief Draws a scaled PBGRA into a common framebuffer with a clip and a rounded mask.
 * @param surface Borrowed permissible surface; not NULL, the source does not intersect with it.
 * @param image Borrowing valid source; not NULL, lives until returned.
 * @param destination Full geometry of the image before the cut; not NULL, positive size,
 * borders can occupy the entire int32_t. For fill this is the centered crop area.
 * @param mask Optional rounded outline in physical pixels; NULL disables mask. Empty outline
 * results in empty drawing, inverted borders are rejected.
 * @param radius The radius of the mask in physical pixels; limited to 0..32767 and half a side.
 * @param enabled A non-zero value preserves the color; zero includes a disabled state.
 * @param fill A non-zero value preserves proportions with centered clipping; zero stretches.
 * @return 1 for success, including empty clip; 0 without writing for incorrect arguments.
 * @note NORMAL/CENTER/ZOOM are predefined via destination; sampling is bound to the full
 * geometry, so the partial pattern matches the corresponding part of the full.
 */
int tkui_raster_image_draw(tkui_raster_surface *surface,
                           const tkui_raster_image *image,
                           const tkui_core_rect *destination,
                           const tkui_core_rect *mask,
                           int radius,
                           int enabled,
                           int fill);

/**
 * @brief Draws nine-slice sprites with animated hover and press blending.
 * @param surface Borrowed framebuffer and dirty clip, disjoint from all source frames.
 * @param destination Borrowed full rectangle in physical pixels with positive width and height.
 * @param normal Required borrowed base frame, also used without a hover frame.
 * @param hover Optional borrowed hover frame, also used without a pressed frame.
 * @param pressed Optional borrowed pressed frame.
 * @param hover_amount Hover weight from 0 to 255.
 * @param press_amount Pressed weight from 0 to 255, applied over the normal/hover mix.
 * @return 1 on success, including an empty clip, or 0 on invalid arguments without drawing.
 * @note A zero source inset requires a zero destination inset on the same side. Opposing
 * destination insets shrink proportionally if they cannot both fit. The interpolated PBGRA
 * pixel is composited once, preserving transparent corners and dirty-rectangle consistency.
 */
int tkui_raster_slices_draw(tkui_raster_surface *surface,
                            const tkui_core_rect *destination,
                            const tkui_raster_slice *normal,
                            const tkui_raster_slice *hover,
                            const tkui_raster_slice *pressed,
                            unsigned hover_amount,
                            unsigned press_amount);

#ifdef __cplusplus
}
#endif
#endif
