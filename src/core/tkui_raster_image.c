/** @file tkui_raster_image.c @brief Portable PBGRA filtration with precise rational sampling. */
#include "tkui_raster_image.h"
#include "tkui_raster_internal.h"
#include <limits.h>
#include <string.h>

/** @brief The source limit is the same as the decoder; four bytes per pixel gives 64 MiB. */
#define RASTER_IMAGE_MAX_PIXELS (16u * 1024u * 1024u)

/** @brief Coordinate in fractions of 1/256 pixels and exact balance when scaling. */
typedef struct image_axis
{
    int64_t coordinate;
    uint64_t step, remainder, step_remainder, denominator;
} image_axis;

/** @brief Two borrowed source rows and the vertical weight for an output scanline. */
typedef struct image_scanline
{
    const uint32_t *top, *bottom;
    unsigned fraction_y;
} image_scanline;

/**
 * @brief Checks the size and arithmetic of the last available pixel address.
 * @param pixels Borrowing array address; NULL is rejected.
 * @param width Positive width in pixels.
 * @param height Positive height in pixels.
 * @param stride The row pitch in uint32_t; must be at least width.
 * @return 1 for an array of up to 16 million pixels; 0 without access to pixels in case of error.
 */
static int image_buffer_valid(const uint32_t *pixels, int width, int height, size_t stride)
{
    size_t available = (size_t)PTRDIFF_MAX / sizeof(*pixels);
    if (!pixels || width <= 0 || height <= 0 || (unsigned)width > RASTER_IMAGE_MAX_PIXELS ||
        (unsigned)height > RASTER_IMAGE_MAX_PIXELS / (unsigned)width || stride < (size_t)width ||
        stride > available)
    {
        return 0;
    }
    return height == 1 || stride <= (available - (size_t)width) / (size_t)(height - 1);
}

/**
 * @brief Checks the description of the borrowed source without reading its colors.
 * @param image Image description or NULL.
 * @return 1 for allowed memory and geometry, otherwise 0.
 */
static int image_valid(const tkui_raster_image *image)
{
    return image &&
           image_buffer_valid(image->pixels, image->width, image->height, image->stride_pixels);
}

/**
 * @brief Prepares the target pixel center and the exact stretch pitch.
 * @param position Non-negative displacement from the beginning of the full designation, less than extent.
 * @param original Positive source size, no more than 16 million pixels.
 * @param extent Positive size of the assignment, no more than UINT32_MAX.
 * @return Starting coordinate and remainder; works are stacked in uint64_t.
 */
static image_axis image_axis_start(uint64_t position, unsigned original, uint64_t extent)
{
    image_axis axis;
    uint64_t numerator = (position * 2 + 1) * original * 128;
    axis.denominator = extent;
    axis.coordinate = (int64_t)(numerator / extent) - 128;
    axis.remainder = numerator % extent;
    axis.step = (uint64_t)original * 256 / extent;
    axis.step_remainder = (uint64_t)original * 256 % extent;
    return axis;
}

/**
 * @brief Prepares centered Fill trim without a huge allocation.
 * @param position The shift of the visible pixel from the beginning of the area, less than available.
 * @param original Positive size of the source along the current axis.
 * @param available The size of the target area along the current axis, up to UINT32_MAX.
 * @param scale_original The size of the source along the axis that determined the fill scale.
 * @param scale_extent The size of the designation along the axis that determined the fill scale.
 * @return Precise coordinate and pitch; the selected scale guarantees a non-negative numerator.
 */
static image_axis image_fill_axis_start(uint64_t position,
                                        unsigned original,
                                        uint64_t available,
                                        unsigned scale_original,
                                        uint64_t scale_extent)
{
    image_axis axis;
    uint64_t numerator = (uint64_t)original * scale_extent - available * scale_original +
                         (position * 2 + 1) * scale_original;
    uint64_t whole = numerator / scale_extent;
    uint64_t fraction = (numerator % scale_extent) * 128;
    axis.denominator = scale_extent;
    axis.coordinate = (int64_t)(whole * 128 + fraction / scale_extent) - 128;
    axis.remainder = fraction % scale_extent;
    axis.step = (uint64_t)scale_original * 256 / scale_extent;
    axis.step_remainder = (uint64_t)scale_original * 256 % scale_extent;
    return axis;
}

/**
 * @brief Advances the sampling by one physical pixel without splitting.
 * @param axis The current state after start; not NULL, borrowed and changed.
 * @return Returns nothing; the balance does not exceed the denominator after normalization.
 */
static void image_axis_advance(image_axis *axis)
{
    axis->coordinate += (int64_t)axis->step;
    axis->remainder += axis->step_remainder;
    if (axis->remainder >= axis->denominator)
    {
        axis->remainder -= axis->denominator;
        ++axis->coordinate;
    }
}

/**
 * @brief Selects source rows once for a scanline.
 * @param image Verified description; not NULL, pixels are borrowed.
 * @param y Vertical coordinate in units of 1/256 pixels, clamped to the edges.
 * @return Borrowed source rows and the weight of the bottom row in units of 1/256.
 */
static image_scanline image_prepare_scanline(const tkui_raster_image *image, int64_t y)
{
    image_scanline line;
    int64_t maximum = (int64_t)(image->height - 1) * 256;
    unsigned position = (unsigned)(y < 0 ? 0 : (y > maximum ? maximum : y));
    line.top = image->pixels + (size_t)(position / 256) * image->stride_pixels;
    line.fraction_y = position % 256;
    line.bottom = line.fraction_y ? line.top + image->stride_pixels : line.top;
    return line;
}

/**
 * @brief Interpolates two premultiplied pixels along one axis.
 * @param first Pixel in 0xAARRGGBB format at the start of the interval.
 * @param second Pixel in the same format at the end of the interval.
 * @param fraction Weight of the second pixel in units of 1/256.
 * @return Interpolated pixel with each channel rounded independently.
 */
static inline uint32_t image_lerp(uint32_t first, uint32_t second, unsigned fraction)
{
    const uint32_t mask = 0x00ff00ffu;
    unsigned inverse = 256 - fraction;
    uint32_t red_blue = (first & mask) * inverse + (second & mask) * fraction + 0x00800080u;
    uint32_t alpha_green =
        ((first >> 8) & mask) * inverse + ((second >> 8) & mask) * fraction + 0x00800080u;
    return ((red_blue >> 8) & mask) | (alpha_green & (mask << 8));
}

/**
 * @brief Selects or interpolates a PBGRA pixel from the prepared scanline.
 * @param line Borrowed prepared source rows and vertical weight; not NULL.
 * @param x Horizontal coordinate in units of 1/256 pixels, clamped to the edges.
 * @param maximum_x Horizontal coordinate of the last pixel in units of 1/256 pixels.
 * @return One interpolated PBGRA pixel without blending with the background.
 */
static inline uint32_t image_sample(const image_scanline *line, int64_t x, int64_t maximum_x)
{
    unsigned position = (unsigned)(x < 0 ? 0 : (x > maximum_x ? maximum_x : x));
    unsigned column = position / 256;
    unsigned fraction_x = position % 256, fraction_y = line->fraction_y;
    int shift;
    uint32_t top_left, top_right, bottom_left, bottom_right, result = 0;

    top_left = line->top[column];
    if (!fraction_y)
    {
        return fraction_x ? image_lerp(top_left, line->top[column + 1], fraction_x) : top_left;
    }
    bottom_left = line->bottom[column];
    if (!fraction_x)
    {
        return image_lerp(top_left, bottom_left, fraction_y);
    }
    top_right = line->top[column + 1];
    bottom_right = line->bottom[column + 1];
    if (top_left == top_right && bottom_left == bottom_right)
    {
        return image_lerp(top_left, bottom_left, fraction_y);
    }
    for (shift = 0; shift <= 24; shift += 8)
    {
        unsigned top = ((top_left >> shift) & 255) * (256 - fraction_x) +
                       ((top_right >> shift) & 255) * fraction_x;
        unsigned bottom = ((bottom_left >> shift) & 255) * (256 - fraction_x) +
                          ((bottom_right >> shift) & 255) * fraction_x;
        unsigned channel = (top * (256 - fraction_y) + bottom * fraction_y + 32768) / 65536;
        result |= (uint32_t)channel << shift;
    }
    return result;
}

/**
 * @brief Calculates the neutral placement of all six PictureBox modes.
 * @param image Borrowing valid source; not NULL.
 * @param content Borrowing range with positive dimensions up to INT_MAX; not NULL.
 * @param native_width Size with DPI horizontally; positive for NORMAL/CENTER/AUTO_SIZE.
 * @param native_height Size with DPI vertically; positive for NORMAL/CENTER/AUTO_SIZE.
 * @param mode One of six TKUI_PICTURE_*.
 * @param destination Required exit; saved on error, allows alias content.
 * @return 1 for success; 0 for incorrect argument or unrepresentable result.
 */
int tkui_raster_image_destination(const tkui_raster_image *image,
                                  const tkui_core_rect *content,
                                  int native_width,
                                  int native_height,
                                  tkui_picture_size_mode mode,
                                  tkui_core_rect *destination)
{
    int64_t available_width, available_height, width, height, left, top;
    tkui_core_rect result;
    if (!image_valid(image) || !content || !destination || mode < TKUI_PICTURE_NORMAL ||
        mode > TKUI_PICTURE_FILL ||
        ((mode == TKUI_PICTURE_NORMAL || mode == TKUI_PICTURE_CENTER ||
          mode == TKUI_PICTURE_AUTO_SIZE) &&
         (native_width <= 0 || native_height <= 0)))
    {
        return 0;
    }
    available_width = (int64_t)content->right - content->left;
    available_height = (int64_t)content->bottom - content->top;
    if (available_width <= 0 || available_height <= 0 || available_width > INT_MAX ||
        available_height > INT_MAX)
    {
        return 0;
    }
    width = native_width;
    height = native_height;
    if (mode == TKUI_PICTURE_STRETCH || mode == TKUI_PICTURE_FILL)
    {
        width = available_width;
        height = available_height;
    }
    else if (mode == TKUI_PICTURE_ZOOM)
    {
        if (available_width * image->height <= available_height * image->width)
        {
            width = available_width;
            height = ((int64_t)image->height * width + image->width / 2) / image->width;
            height = height < 1 ? 1 : (height > available_height ? available_height : height);
        }
        else
        {
            height = available_height;
            width = ((int64_t)image->width * height + image->height / 2) / image->height;
            width = width < 1 ? 1 : (width > available_width ? available_width : width);
        }
    }
    left = content->left;
    top = content->top;
    if (mode == TKUI_PICTURE_CENTER || mode == TKUI_PICTURE_ZOOM)
    {
        left += (available_width - width) / 2;
        top += (available_height - height) / 2;
    }
    if (left < INT32_MIN || top < INT32_MIN || left + width > INT32_MAX || top + height > INT32_MAX)
    {
        return 0;
    }
    result.left = (int32_t)left;
    result.top = (int32_t)top;
    result.right = (int32_t)(left + width);
    result.bottom = (int32_t)(top + height);
    *destination = result;
    return 1;
}

/**
 * @brief Safely selects PBGRA from the borrowed image.
 * @param image The source description or NULL for a transparent result.
 * @param x Horizontal coordinate in 1/256 pixels, pressed to the edges.
 * @param y Vertical coordinate in 1/256 pixels, pressed to the edges.
 * @return Interpolated pixel or 0 if source is wrong.
 */
uint32_t tkui_raster_image_sample(const tkui_raster_image *image, int64_t x, int64_t y)
{
    image_scanline line;
    if (!image_valid(image))
    {
        return 0;
    }
    line = image_prepare_scanline(image, y);
    return image_sample(&line, x, (int64_t)(image->width - 1) * 256);
}

/**
 * @brief Composites PBGRA over RGB using validated coverage and surface alpha.
 * @param background Existing pixel; lower 24 bits used.
 * @param pixel The pre-multiplied image pixel 0xAARRGGBB.
 * @param coverage Coverage from 0 to 16; false value preserves background.
 * @param enabled A non-zero value preserves the color; zero includes grayscale and half alpha.
 * @param alpha The output alpha mask, 0 or 0xFF000000.
 * @return Mixed pixel; memory is not read or changed.
 */
static inline uint32_t image_composite(
    uint32_t background, uint32_t pixel, int coverage, int enabled, uint32_t alpha)
{
    const unsigned denominator = 16 * 255;
    unsigned amount, pixel_alpha, gray;
    uint32_t result = alpha;
    int shift;
    if (!pixel || !coverage)
    {
        return (background & 0xffffffu) | alpha;
    }
    if (enabled && coverage == RASTER_AA_SAMPLE_COUNT)
    {
        unsigned inverse = 255 - (pixel >> 24);
        if (!inverse)
        {
            return (pixel & 0xffffffu) | alpha;
        }
        /* With full coverage the source term is already integral. Round only the
           remaining background contribution; retain the clamp for external callers. */
        for (shift = 0; shift <= 16; shift += 8)
        {
            unsigned base = ((background >> shift) & 255) * inverse + 128;
            unsigned blended = ((pixel >> shift) & 255) + ((base + (base >> 8)) >> 8);
            result |= (uint32_t)(blended < 255 ? blended : 255) << shift;
        }
        return result;
    }
    amount = (unsigned)coverage * (enabled ? 255 : 128);
    pixel_alpha = (pixel >> 24) * amount;
    gray =
        enabled
            ? 0
            : (((pixel >> 16) & 255) * 77 + ((pixel >> 8) & 255) * 150 + (pixel & 255) * 29) / 256;
    for (shift = 0; shift <= 16; shift += 8)
    {
        unsigned channel = enabled ? ((pixel >> shift) & 255) : gray;
        unsigned base = (background >> shift) & 255;
        unsigned blended = (channel * amount * 255 + base * (denominator * 255 - pixel_alpha) +
                            denominator * 127) /
                           (denominator * 255);
        result |= (uint32_t)(blended < 255 ? blended : 255) << shift;
    }
    return result;
}

/**
 * @brief Composites PBGRA over RGB after checking coverage and output alpha.
 * @param background Existing pixel; lower 24 bits are used for blending.
 * @param pixel Premultiplied pixel in 0xAARRGGBB format.
 * @param coverage Coverage in samples, from 0 to 16.
 * @param enabled Nonzero uses color; zero uses grayscale and half opacity.
 * @param alpha Output alpha mask, 0 or 0xFF000000.
 * @return Composited pixel, or the original background for invalid coverage or alpha.
 */
uint32_t tkui_raster_image_composite(
    uint32_t background, uint32_t pixel, int coverage, int enabled, uint32_t alpha)
{
    if (coverage < 0 || coverage > 16 || (alpha != 0 && alpha != 0xff000000u))
    {
        return background;
    }
    return image_composite(background, pixel, coverage, enabled, alpha);
}

/**
 * @brief Fills the cache with scaled PBGRA or copies the strings at the original size.
 * @param image Borrowing valid source; not NULL.
 * @param pixels Borrowing variable output that does not intersect with the source; not NULL.
 * @param width The positive output width in pixels.
 * @param height Positive output height; up to 16 million pixels aggregate.
 * @param stride_pixels The output string pitch in uint32_t, not less than width.
 * @return 1 on success; 0 no write on incorrect geometry, memory or matching pixels.
 */
int tkui_raster_image_scale(
    const tkui_raster_image *image, uint32_t *pixels, int width, int height, size_t stride_pixels)
{
    image_axis first_x, sample_y;
    int64_t maximum_x;
    int x, y;
    if (!image_valid(image) || !image_buffer_valid(pixels, width, height, stride_pixels) ||
        pixels == image->pixels)
    {
        return 0;
    }
    if (width == image->width && height == image->height)
    {
        /* The cache stores the pre-multiplied channels and the alpha bit by bit; padding is not copied. */
        for (y = 0; y < height; ++y)
        {
            memcpy(pixels + (size_t)y * stride_pixels,
                   image->pixels + (size_t)y * image->stride_pixels,
                   (size_t)width * sizeof(*pixels));
        }
        return 1;
    }
    first_x = image_axis_start(0, (unsigned)image->width, (unsigned)width);
    sample_y = image_axis_start(0, (unsigned)image->height, (unsigned)height);
    maximum_x = (int64_t)(image->width - 1) * 256;
    for (y = 0; y < height; ++y)
    {
        image_axis sample_x = first_x;
        image_scanline line = image_prepare_scanline(image, sample_y.coordinate);
        uint32_t *row = pixels + (size_t)y * stride_pixels;
        for (x = 0; x < width; ++x)
        {
            row[x] = image_sample(&line, sample_x.coordinate, maximum_x);
            image_axis_advance(&sample_x);
        }
        image_axis_advance(&sample_y);
    }
    return 1;
}

/**
 * @brief Draws the image with the common filter into the current clip, preserving the full sample geometry.
 * @param surface Borrowed opaque framebuffer; not NULL.
 * @param image Borrowed PBGRA, not intersecting with framebuffer; not NULL.
 * @param destination A full geometry of the destination with a positive size; not NULL.
 * @param mask Borrowed rounded contour or NULL; empty contour is omitted.
 * @param radius The radius of the mask in pixels, limited by the allowed geometry.
 * @param enabled A non-zero value preserves the color, zero applies a disabled state.
 * @param fill A non-zero value includes centered cropping with proportions.
 * @return 1 for success/empty image; 0 for invalid arguments without framebuffer change.
 */
int tkui_raster_image_draw(tkui_raster_surface *surface,
                           const tkui_raster_image *image,
                           const tkui_core_rect *destination,
                           const tkui_core_rect *mask,
                           int radius,
                           int enabled,
                           int fill)
{
    tkui_core_rect clip;
    uint64_t width, height;
    int64_t maximum_x;
    image_axis first_x = { 0 }, sample_y = { 0 };
    tkui_core_rect mask_center = { 0 };
    int native_size, x, y;
    if (!tkui_raster_internal_surface_clip(surface, &clip) || !image_valid(image) || !destination ||
        surface->pixels == image->pixels || destination->right <= destination->left ||
        destination->bottom <= destination->top)
    {
        return 0;
    }
    if (mask)
    {
        if (mask->right < mask->left || mask->bottom < mask->top)
        {
            return 0;
        }
        clip.left = tkui_raster_internal_max(clip.left, mask->left);
        clip.top = tkui_raster_internal_max(clip.top, mask->top);
        clip.right = tkui_raster_internal_min(clip.right, mask->right);
        clip.bottom = tkui_raster_internal_min(clip.bottom, mask->bottom);
    }
    clip.left = tkui_raster_internal_max(clip.left, destination->left);
    clip.top = tkui_raster_internal_max(clip.top, destination->top);
    clip.right = tkui_raster_internal_min(clip.right, destination->right);
    clip.bottom = tkui_raster_internal_min(clip.bottom, destination->bottom);
    if (clip.left >= clip.right || clip.top >= clip.bottom)
    {
        return 1;
    }
    width = (uint64_t)((int64_t)destination->right - destination->left);
    height = (uint64_t)((int64_t)destination->bottom - destination->top);
    radius = tkui_raster_internal_clamp(radius, 0, 32767);
    if (mask)
    {
        int64_t mask_width = (int64_t)mask->right - mask->left;
        int64_t mask_height = (int64_t)mask->bottom - mask->top;
        radius = (int)((int64_t)radius < mask_width / 2 ? radius : mask_width / 2);
        radius = (int)((int64_t)radius < mask_height / 2 ? radius : mask_height / 2);
        mask_center.left = mask->left + radius;
        mask_center.right = mask->right - radius;
        mask_center.top = mask->top + radius;
        mask_center.bottom = mask->bottom - radius;
    }
    native_size = width == (unsigned)image->width && height == (unsigned)image->height;
    if (!native_size && fill)
    {
        unsigned scale_original;
        uint64_t scale_extent;
        if (width * (unsigned)image->height >= height * (unsigned)image->width)
        {
            scale_original = (unsigned)image->width;
            scale_extent = width;
        }
        else
        {
            scale_original = (unsigned)image->height;
            scale_extent = height;
        }
        first_x = image_fill_axis_start((uint64_t)((int64_t)clip.left - destination->left),
                                        (unsigned)image->width,
                                        width,
                                        scale_original,
                                        scale_extent);
        sample_y = image_fill_axis_start((uint64_t)((int64_t)clip.top - destination->top),
                                         (unsigned)image->height,
                                         height,
                                         scale_original,
                                         scale_extent);
    }
    else if (!native_size)
    {
        first_x = image_axis_start(
            (uint64_t)((int64_t)clip.left - destination->left), (unsigned)image->width, width);
        sample_y = image_axis_start(
            (uint64_t)((int64_t)clip.top - destination->top), (unsigned)image->height, height);
    }
    maximum_x = (int64_t)(image->width - 1) * 256;
    for (y = clip.top; y < clip.bottom; ++y)
    {
        image_axis sample_x = first_x;
        image_scanline line = { 0 };
        uint32_t *target = surface->pixels + (size_t)y * surface->stride_pixels;
        int corner_row = mask && radius > 0 && (y < mask_center.top || y >= mask_center.bottom);
        if (native_size)
        {
            line.top = image->pixels + (size_t)(y - destination->top) * image->stride_pixels;
        }
        else
        {
            line = image_prepare_scanline(image, sample_y.coordinate);
        }
        for (x = clip.left; x < clip.right; ++x)
        {
            int coverage = RASTER_AA_SAMPLE_COUNT;
            if (corner_row && (x < mask_center.left || x >= mask_center.right))
            {
                coverage = tkui_raster_internal_coverage(mask, radius, x, y);
            }
            if (coverage)
            {
                uint32_t pixel = native_size ? line.top[x - destination->left]
                                             : image_sample(&line, sample_x.coordinate, maximum_x);
                target[x] = image_composite(target[x], pixel, coverage, enabled, surface->alpha);
            }
            if (!native_size)
            {
                image_axis_advance(&sample_x);
            }
        }
        if (!native_size)
        {
            image_axis_advance(&sample_y);
        }
    }
    return 1;
}

/** @brief Boundaries of the three segments on one axis. */
typedef struct image_slice_axis
{
    int source[4];
    int32_t destination[4];
} image_slice_axis;

/** @brief Geometry and blend weight of one nine-slice frame. */
typedef struct image_slice_layer
{
    const tkui_raster_slice *frame;
    image_slice_axis horizontal, vertical;
    unsigned weight;
} image_slice_layer;

/** @brief A borrowed atlas patch participating in one destination tile. */
typedef struct image_slice_patch
{
    tkui_raster_image image;
    tkui_core_rect destination;
    unsigned weight;
} image_slice_patch;

/** @brief Maximum simultaneous frame count and total weight before alpha compositing. */
enum
{
    IMAGE_SLICE_LAYERS = 3,
    IMAGE_SLICE_WEIGHT = 255 * 255
};

/**
 * @brief Validates the frame view and both sets of nine-slice insets.
 * @param frame Borrowed candidate frame, possibly NULL.
 * @param surface Validated borrowed destination surface, never NULL.
 * @return 1 for valid geometry, otherwise 0; no pixels are accessed.
 */
static int image_slice_valid(const tkui_raster_slice *frame, const tkui_raster_surface *surface)
{
    int edge;
    if (!frame || !image_valid(&frame->image) || frame->image.pixels == surface->pixels)
    {
        return 0;
    }
    for (edge = 0; edge < 4; ++edge)
    {
        int source = frame->source_insets[edge];
        int destination = frame->destination_insets[edge];
        if (source < 0 || destination < 0 || (!source && destination))
        {
            return 0;
        }
    }
    return frame->source_insets[0] < frame->image.width - frame->source_insets[2] &&
           frame->source_insets[1] < frame->image.height - frame->source_insets[3];
}

/**
 * @brief Places source and destination boundaries along one nine-slice axis.
 * @param axis Borrowed output for the four boundaries of each geometry, never NULL.
 * @param first Inclusive first destination coordinate in physical pixels.
 * @param last Exclusive last destination coordinate in physical pixels, greater than first.
 * @param before Index of the first matching inset in the frame, 0 for x or 1 for y.
 * @param source_extent Positive frame size along the axis in source pixels.
 * @param frame Borrowed validated frame, never NULL.
 * @return No value. Opposing destination edges contract proportionally at small sizes.
 */
static void image_slice_axis_place(image_slice_axis *axis,
                                   int32_t first,
                                   int32_t last,
                                   int before,
                                   int source_extent,
                                   const tkui_raster_slice *frame)
{
    int after = before + 2;
    int64_t extent = (int64_t)last - first;
    int64_t start = frame->destination_insets[before], end = frame->destination_insets[after];
    int64_t total = start + end;
    if (total > extent)
    {
        start = (extent * start + total / 2) / total;
        end = extent - start;
    }
    axis->source[0] = 0;
    axis->source[1] = frame->source_insets[before];
    axis->source[2] = source_extent - frame->source_insets[after];
    axis->source[3] = source_extent;
    axis->destination[0] = first;
    axis->destination[1] = (int32_t)(first + start);
    axis->destination[2] = (int32_t)(last - end);
    axis->destination[3] = last;
}

/**
 * @brief Selects the atlas view and full geometry of a tile's current patch.
 * @param layer Borrowed prepared frame geometry, never NULL.
 * @param tile Borrowed drawable rectangle; right and bottom shrink to the patch boundaries.
 * @param patch Borrowed patch output, never NULL.
 * @return No value. The selected patch is nonempty in both source and destination.
 */
static void image_slice_patch_place(const image_slice_layer *layer,
                                    tkui_core_rect *tile,
                                    image_slice_patch *patch)
{
    const image_slice_axis *horizontal = &layer->horizontal, *vertical = &layer->vertical;
    const tkui_raster_image *image = &layer->frame->image;
    int x = (tile->left >= horizontal->destination[1]) + (tile->left >= horizontal->destination[2]);
    int y = (tile->top >= vertical->destination[1]) + (tile->top >= vertical->destination[2]);

    patch->image.pixels =
        image->pixels + (size_t)vertical->source[y] * image->stride_pixels + horizontal->source[x];
    patch->image.width = horizontal->source[x + 1] - horizontal->source[x];
    patch->image.height = vertical->source[y + 1] - vertical->source[y];
    patch->image.stride_pixels = image->stride_pixels;
    patch->destination.left = horizontal->destination[x];
    patch->destination.top = vertical->destination[y];
    patch->destination.right = horizontal->destination[x + 1];
    patch->destination.bottom = vertical->destination[y + 1];
    patch->weight = layer->weight;
    tile->right = tkui_raster_internal_min(tile->right, patch->destination.right);
    tile->bottom = tkui_raster_internal_min(tile->bottom, patch->destination.bottom);
}

/**
 * @brief Filters and blends the active sprite patches within one common tile.
 * @param surface Borrowed validated framebuffer, never NULL.
 * @param tile Borrowed nonempty rectangle already clipped to the framebuffer, never NULL.
 * @param patches Borrowed active patches, each covering the whole tile, never NULL.
 * @param count Number of active patches, from two to IMAGE_SLICE_LAYERS.
 * @return No value. Blends premultiplied sprite pixels before compositing onto the framebuffer.
 */
static void image_slice_blend(tkui_raster_surface *surface,
                              const tkui_core_rect *tile,
                              const image_slice_patch *patches,
                              int count)
{
    image_axis first_x[IMAGE_SLICE_LAYERS], sample_y[IMAGE_SLICE_LAYERS];
    int64_t maximum_x[IMAGE_SLICE_LAYERS];
    int index, x, y;
    for (index = 0; index < count; ++index)
    {
        const tkui_core_rect *bounds = &patches[index].destination;
        const tkui_raster_image *image = &patches[index].image;
        first_x[index] = image_axis_start((uint64_t)((int64_t)tile->left - bounds->left),
                                          (unsigned)image->width,
                                          (uint64_t)((int64_t)bounds->right - bounds->left));
        sample_y[index] = image_axis_start((uint64_t)((int64_t)tile->top - bounds->top),
                                           (unsigned)image->height,
                                           (uint64_t)((int64_t)bounds->bottom - bounds->top));
        maximum_x[index] = (int64_t)(image->width - 1) * 256;
    }
    for (y = tile->top; y < tile->bottom; ++y)
    {
        image_axis sample_x[IMAGE_SLICE_LAYERS];
        image_scanline lines[IMAGE_SLICE_LAYERS];
        uint32_t *target = surface->pixels + (size_t)y * surface->stride_pixels;
        for (index = 0; index < count; ++index)
        {
            sample_x[index] = first_x[index];
            lines[index] =
                image_prepare_scanline(&patches[index].image, sample_y[index].coordinate);
            image_axis_advance(&sample_y[index]);
        }
        for (x = tile->left; x < tile->right; ++x)
        {
            unsigned channels[4] = { 0 };
            uint32_t pixel = 0;
            int channel;
            for (index = 0; index < count; ++index)
            {
                uint32_t sample =
                    image_sample(&lines[index], sample_x[index].coordinate, maximum_x[index]);
                for (channel = 0; channel < 4; ++channel)
                {
                    channels[channel] += (sample & 255) * patches[index].weight;
                    sample >>= 8;
                }
                image_axis_advance(&sample_x[index]);
            }
            for (channel = 0; channel < 4; ++channel)
            {
                pixel |=
                    (uint32_t)((channels[channel] + IMAGE_SLICE_WEIGHT / 2) / IMAGE_SLICE_WEIGHT)
                    << (channel * 8);
            }
            target[x] =
                image_composite(target[x], pixel, RASTER_AA_SAMPLE_COUNT, 1, surface->alpha);
        }
    }
}

/**
 * @brief Draws nine-slice sprites with alpha-correct crossfades.
 * @param surface Borrowed framebuffer with clip, disjoint from all source frames.
 * @param destination Borrowed full rectangle in physical pixels with positive width and height.
 * @param normal Required borrowed base frame, also used without a hover frame.
 * @param hover Optional borrowed hover frame, also used without a pressed frame.
 * @param pressed Optional borrowed pressed frame.
 * @param hover_amount Hover weight from 0 to 255.
 * @param press_amount Pressed weight from 0 to 255, applied over the normal/hover mix.
 * @return 1 on success, including an empty clip, or 0 on invalid arguments without drawing.
 */
int tkui_raster_slices_draw(tkui_raster_surface *surface,
                            const tkui_core_rect *destination,
                            const tkui_raster_slice *normal,
                            const tkui_raster_slice *hover,
                            const tkui_raster_slice *pressed,
                            unsigned hover_amount,
                            unsigned press_amount)
{
    tkui_core_rect clip, tile;
    image_slice_layer layers[IMAGE_SLICE_LAYERS];
    int count = 0, index, x, y;
    if (!tkui_raster_internal_surface_clip(surface, &clip) || !destination ||
        destination->right <= destination->left || destination->bottom <= destination->top ||
        hover_amount > 255 || press_amount > 255 || !image_slice_valid(normal, surface) ||
        (hover && !image_slice_valid(hover, surface)) ||
        (pressed && !image_slice_valid(pressed, surface)))
    {
        return 0;
    }
    clip.left = tkui_raster_internal_max(clip.left, destination->left);
    clip.top = tkui_raster_internal_max(clip.top, destination->top);
    clip.right = tkui_raster_internal_min(clip.right, destination->right);
    clip.bottom = tkui_raster_internal_min(clip.bottom, destination->bottom);
    if (clip.left >= clip.right || clip.top >= clip.bottom)
    {
        return 1;
    }

    const tkui_raster_slice *frames[IMAGE_SLICE_LAYERS] = {
        normal, hover ? hover : normal, pressed ? pressed : (hover ? hover : normal)
    };
    const unsigned weights[IMAGE_SLICE_LAYERS] = { (255 - hover_amount) * (255 - press_amount),
                                                   hover_amount * (255 - press_amount),
                                                   255 * press_amount };
    for (index = 0; index < IMAGE_SLICE_LAYERS; ++index)
    {
        const tkui_raster_slice *frame = frames[index];
        int existing;
        if (!weights[index])
        {
            continue;
        }
        for (existing = 0; existing < count && layers[existing].frame != frame; ++existing)
        {
        }
        if (existing < count)
        {
            layers[existing].weight += weights[index];
            continue;
        }
        image_slice_layer *layer = &layers[count++];
        layer->frame = frame;
        layer->weight = weights[index];
        image_slice_axis_place(&layer->horizontal,
                               destination->left,
                               destination->right,
                               0,
                               frame->image.width,
                               frame);
        image_slice_axis_place(
            &layer->vertical, destination->top, destination->bottom, 1, frame->image.height, frame);
    }

    /* A tile ends at the next patch boundary of any active frame. Sampling still uses each
       patch's full destination, so both tile cuts and dirty-rectangle cuts are invisible. */
    for (y = clip.top; y < clip.bottom; y = tile.bottom)
    {
        tile.top = y;
        tile.bottom = clip.bottom;
        for (x = clip.left; x < clip.right; x = tile.right)
        {
            image_slice_patch patches[IMAGE_SLICE_LAYERS];
            tile.left = x;
            tile.right = clip.right;
            for (index = 0; index < count; ++index)
            {
                image_slice_patch_place(&layers[index], &tile, &patches[index]);
            }
            if (count == 1)
            {
                const image_slice_patch *patch = &patches[0];
                if (!tkui_raster_image_draw(
                        surface, &patch->image, &patch->destination, NULL, 0, 1, 0))
                {
                    return 0;
                }
            }
            else
            {
                image_slice_blend(surface, &tile, patches, count);
            }
        }
    }
    return 1;
}
