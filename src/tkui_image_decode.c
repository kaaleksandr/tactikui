/**
 * @file tkui_image_decode.c
 * @brief Portable stb_image decoding, memory limits, and independent GIF composition.
 */
#include "tkui_image_decode.h"
#include <limits.h>
#include <string.h>

/** @brief The general limits refer to pixels and the actual memory allocated to the decoder. */
enum
{
    TKUI_IMAGE_MAX_PIXELS = 16 * 1024 * 1024,
    TKUI_IMAGE_SCRATCH_LIMIT = 128 * 1024 * 1024,
    TKUI_GIF_LIMIT = 64 * 1024 * 1024,
    TKUI_GIF_FRAME_LIMIT = 4096
};

/** @brief The stb allocation header preserves the size and sufficient C99 alignment. */
typedef union tkui_stbi_allocation
{
    size_t bytes;
    long double alignment;
    void *pointer_alignment;
} tkui_stbi_allocation;

/** @brief Independent budget of each thread; the decoder does not call user handlers. */
typedef struct tkui_stbi_budget
{
    size_t used, limit;
    int memory_failed, limit_failed;
} tkui_stbi_budget;

#if defined(_MSC_VER)
#define TKUI_IMAGE_TLS __declspec(thread)
#elif defined(__GNUC__) || defined(__clang__)
#define TKUI_IMAGE_TLS __thread
#else
#error "The image decoder requires compiler thread-local storage."
#endif

static TKUI_IMAGE_TLS tkui_stbi_budget tkui_image_budget;

/**
 * @brief Reads a little-endian number without alignment requirements.
 * @param data Borrowing available bytes; not NULL, length not less than count.
 * @param count Number of bytes 2 or 4; verified by the calling code.
 * @return The unsigned value of the first count bytes.
 */
static uint32_t tkui_dib_read(const unsigned char *data, unsigned count)
{
    uint32_t value = 0;
    unsigned index;
    for (index = 0; index < count; ++index)
    {
        value |= (uint32_t)data[index] << (8 * index);
    }
    return value;
}

/**
 * @brief Writes a little-endian DWORD to the BMP header.
 * @param data Required four modifiable bytes of destination.
 * @param value The writeable value without restrictions.
 * @return Returns nothing; writes exactly four bytes.
 */
static void tkui_dib_write(unsigned char *data, uint32_t value)
{
    unsigned index;
    for (index = 0; index < 4; ++index)
    {
        data[index] = (unsigned char)(value >> (8 * index));
    }
}

/**
 * @brief Checks the DIB structure and creates an independent BMP for the common stb_image path.
 * @param data Borrowed DIB; not NULL, available until returned.
 * @param bytes Available bytes; 12..INT_MAX-14 for the allowed DIB.
 * @param encoded Requires custom buffer output for tkui_free; saved on failure.
 * @param encoded_bytes Mandatory size output; saved on failure.
 * @return OK or ARGUMENT/FORMAT/MEMORY; the image limit is 16 million pixels.
 */
tkui_status tkui_image_wrap_dib(const void *data,
                                size_t bytes,
                                unsigned char **encoded,
                                size_t *encoded_bytes)
{
    const unsigned char *source = (const unsigned char *)data;
    uint32_t header, width, height, planes, bits, palette = 0, entry, compression = 0;
    size_t offset;
    unsigned char *result;
    if (!data || !encoded || !encoded_bytes)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (bytes < 12 || bytes > INT_MAX - 14)
    {
        return TKUI_ERROR_FORMAT;
    }
    header = tkui_dib_read(source, 4);
    if (header == 12)
    {
        width = tkui_dib_read(source + 4, 2);
        height = tkui_dib_read(source + 6, 2);
        planes = tkui_dib_read(source + 8, 2);
        bits = tkui_dib_read(source + 10, 2);
        entry = 3;
    }
    else if (header >= 40 && header <= bytes)
    {
        width = tkui_dib_read(source + 4, 4);
        height = tkui_dib_read(source + 8, 4);
        if (height & 0x80000000u)
        {
            height = 0u - height;
        }
        planes = tkui_dib_read(source + 12, 2);
        bits = tkui_dib_read(source + 14, 2);
        compression = tkui_dib_read(source + 16, 4);
        palette = tkui_dib_read(source + 32, 4);
        entry = 4;
    }
    else
    {
        return TKUI_ERROR_FORMAT;
    }
    if (planes != 1 || !width || !height || width > TKUI_IMAGE_MAX_PIXELS ||
        height > TKUI_IMAGE_MAX_PIXELS / width)
    {
        return TKUI_ERROR_FORMAT;
    }
    if (bits > 0 && bits <= 8 && !palette)
    {
        palette = (uint32_t)1 << bits;
    }
    if (palette > (bytes - header) / entry)
    {
        return TKUI_ERROR_FORMAT;
    }
    offset = header + (size_t)palette * entry;
    if (header == 40 && (compression == 3 || compression == 6))
    {
        /* INFOHEADER has external RGB/RGBA masks in the pixels, V3/V4/V5 has them in the header. */
        size_t masks = compression == 3 ? 12 : 16;
        if (masks > bytes - offset)
        {
            return TKUI_ERROR_FORMAT;
        }
        offset += masks;
    }
    if (offset >= bytes)
    {
        return TKUI_ERROR_FORMAT;
    }
    result = (unsigned char *)tkui_alloc(bytes + 14);
    if (!result)
    {
        return TKUI_ERROR_MEMORY;
    }
    /* Reserved WORDs of the BMP header must be null, regardless of the heap contents. */
    memset(result, 0, 14);
    result[0] = 'B';
    result[1] = 'M';
    tkui_dib_write(result + 2, (uint32_t)(bytes + 14));
    tkui_dib_write(result + 10, (uint32_t)(offset + 14));
    memcpy(result + 14, source, bytes);
    *encoded = result;
    *encoded_bytes = bytes + 14;
    return TKUI_OK;
}

/**
 * @brief Allocates the internal unit stb with budget check before calling the allocator.
 * @param bytes The required size in bytes; zero is replaced by one byte.
 * @return Block pointer for tkui_stbi_free or NULL on failure or budget overrun.
 */
static void *tkui_stbi_malloc(size_t bytes)
{
    tkui_stbi_allocation *allocation;
    size_t total;
    if (!bytes)
    {
        bytes = 1;
    }
    if (bytes > (size_t)-1 - sizeof(*allocation))
    {
        tkui_image_budget.limit_failed = 1;
        return NULL;
    }
    total = bytes + sizeof(*allocation);
    if (total > tkui_image_budget.limit - tkui_image_budget.used)
    {
        tkui_image_budget.limit_failed = 1;
        return NULL;
    }
    allocation = (tkui_stbi_allocation *)tkui_alloc(total);
    if (!allocation)
    {
        tkui_image_budget.memory_failed = 1;
        return NULL;
    }
    allocation->bytes = total;
    tkui_image_budget.used += total;
    return allocation + 1;
}

/**
 * @brief Releases the internal block stb and returns its size to the stream budget.
 * @param memory The start of the live block tkui_stbi_malloc or NULL.
 * @return Returns nothing; releases the block through the library's common allocator.
 */
static void tkui_stbi_free(void *memory)
{
    if (memory)
    {
        tkui_stbi_allocation *allocation = (tkui_stbi_allocation *)memory - 1;
        tkui_image_budget.used -= allocation->bytes;
        tkui_free(allocation);
    }
}

/**
 * @brief Reallocates the internal unit, keeping the old one on failure.
 * @param memory The stb block or NULL for the first selection.
 * @param old_bytes The size of the old data in bytes; used as the upper limit of the copy.
 * @param new_bytes The required size of the new block in bytes.
 * @return The new block is either NULL on failure; on success the old block is released.
 */
static void *tkui_stbi_reallocate(void *memory, size_t old_bytes, size_t new_bytes)
{
    void *replacement = tkui_stbi_malloc(new_bytes);
    if (!replacement)
    {
        return NULL;
    }
    if (memory)
    {
        memcpy(replacement, memory, old_bytes < new_bytes ? old_bytes : new_bytes);
        tkui_stbi_free(memory);
    }
    return replacement;
}

#define STBI_MALLOC(bytes) tkui_stbi_malloc(bytes)
#define STBI_REALLOC_SIZED(memory, old_bytes, new_bytes)                                           \
    tkui_stbi_reallocate(memory, old_bytes, new_bytes)
#define STBI_FREE(memory) tkui_stbi_free(memory)
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb/stb_image.h"

/**
 * @brief Starts a separate decoding in the current thread with a limited budget.
 * @param limit The maximum number of bytes of simultaneously live internal blocks stb.
 * @return Returns nothing; there should be no previous live stb blocks in this thread.
 */
static void tkui_stbi_begin(size_t limit)
{
    memset(&tkui_image_budget, 0, sizeof(tkui_image_budget));
    tkui_image_budget.limit = limit;
}

/**
 * @brief Distinguishes between real memory shortage and corrupted or oversized data.
 * @return TKUI_ERROR_MEMORY for allocator failure; TKUI_ERROR_FORMAT for other failures etc.
 */
static tkui_status tkui_stbi_failure(void)
{
    return tkui_image_budget.memory_failed ? TKUI_ERROR_MEMORY : TKUI_ERROR_FORMAT;
}

/**
 * @brief Converts RGBA to the numeric format AARRGGBB with pre-multiplication of channels.
 * @param pixel Four available RGBA bytes; not NULL, ownership is not passed.
 * @return PBGRA pixel for existing software render.
 */
static uint32_t tkui_image_pbgra(const unsigned char *pixel)
{
    unsigned alpha = pixel[3];
    unsigned red = (pixel[0] * alpha + 127) / 255;
    unsigned green = (pixel[1] * alpha + 127) / 255;
    unsigned blue = (pixel[2] * alpha + 127) / 255;
    return (alpha << 24) | (red << 16) | (green << 8) | blue;
}

/**
 * @brief Decodes the first frame, including top-down BMP, with atomic result recording.
 * @param data Borrowing encoded bytes; NULL is not allowed.
 * @param bytes The number of available bytes, from 1 to INT_MAX.
 * @param pixels The host array for tkui_free; changes only on success.
 * @param width Width receiver in pixels; not NULL.
 * @param height Height in pixels; not NULL.
 * @return TKUI_OK or argument error, memory error, corrupted or unsupported format.
 */
tkui_status tkui_decode_image_memory(
    const void *data, size_t bytes, uint32_t **pixels, int *width, int *height)
{
    const unsigned char *encoded = (const unsigned char *)data;
    unsigned char *rgba;
    uint32_t *output;
    int image_width, image_height, channels;
    size_t count, index;
    if (!data || !bytes || bytes > INT_MAX || !pixels || !width || !height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* Formats previously provided by WIC are rejected explicitly and uniformly on all platforms. */
    if ((bytes >= 4 && encoded[0] == 0 && encoded[1] == 0 && encoded[2] == 1 && encoded[3] == 0) ||
        (bytes >= 4 &&
         ((encoded[0] == 'I' && encoded[1] == 'I') || (encoded[0] == 'M' && encoded[1] == 'M'))))
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    tkui_stbi_begin(TKUI_IMAGE_SCRATCH_LIMIT);
    if (!stbi_info_from_memory(encoded, (int)bytes, &image_width, &image_height, &channels))
    {
        return tkui_stbi_failure();
    }
    /* BMP info returns the top-down character height, while load returns its module. */
    if (bytes >= 2 && encoded[0] == 'B' && encoded[1] == 'M' && image_height < 0 &&
        image_height != INT_MIN)
    {
        image_height = -image_height;
    }
    if (image_width <= 0 || image_height <= 0 || image_width > TKUI_IMAGE_MAX_PIXELS ||
        image_height > TKUI_IMAGE_MAX_PIXELS / image_width)
    {
        return TKUI_ERROR_FORMAT;
    }
    rgba = stbi_load_from_memory(encoded, (int)bytes, &image_width, &image_height, &channels, 4);
    if (!rgba)
    {
        return tkui_stbi_failure();
    }
    count = (size_t)image_width * (size_t)image_height;
    output = (uint32_t *)tkui_alloc(count * sizeof(*output));
    if (!output)
    {
        stbi_image_free(rgba);
        return TKUI_ERROR_MEMORY;
    }
    for (index = 0; index < count; ++index)
    {
        output[index] = tkui_image_pbgra(rgba + index * 4);
    }
    stbi_image_free(rgba);
    *pixels = output;
    *width = image_width;
    *height = image_height;
    return TKUI_OK;
}

/** @brief One borrowed GIF frame with metadata and LZW source frames. */
typedef struct tkui_gif_input_frame
{
    const unsigned char *palette, *compressed;
    size_t compressed_bytes;
    unsigned palette_bytes, left, top, width, height;
    unsigned delay, disposal, transparent_index;
    int transparent, interlaced;
} tkui_gif_input_frame;

/** @brief The GIF container cursor to be checked; links remain inside the source buffer. */
typedef struct tkui_gif_cursor
{
    const unsigned char *data, *global_palette;
    size_t bytes, offset;
    unsigned width, height, global_palette_bytes, background, total_plays;
    unsigned delay, disposal, transparent_index;
    int transparent;
} tkui_gif_cursor;

/**
 * @brief Reads a little-endian number without assuming alignment.
 * @param data At least two available bytes; not NULL.
 * @return An unsigned 16-bit number.
 */
static unsigned tkui_gif_word(const unsigned char *data)
{
    return (unsigned)data[0] | ((unsigned)data[1] << 8);
}

/**
 * @brief Skips the declared subblock sequence with boundary check.
 * @param cursor Current GIF cursor; not NULL, changes on reading.
 * @param require_data A non-zero value requires at least one non-empty subblock.
 * @return 1 for full reading, 0 for mandatory data damaged or missing.
 */
static int tkui_gif_skip_blocks(tkui_gif_cursor *cursor, int require_data)
{
    int has_data = 0;
    while (cursor->offset < cursor->bytes)
    {
        unsigned length = cursor->data[cursor->offset++];
        if (!length)
        {
            return !require_data || has_data;
        }
        if (length > cursor->bytes - cursor->offset)
        {
            return 0;
        }
        cursor->offset += length;
        has_data = 1;
    }
    return 0;
}

/**
 * @brief Checks the GIF header and the common palette without allocating memory.
 * @param cursor Cursor receiver; not NULL.
 * @param data Container borrowing bytes; not NULL.
 * @param bytes The available container size in bytes.
 * @return 1 for a valid title with an acceptable canvas, otherwise 0.
 */
static int tkui_gif_open(tkui_gif_cursor *cursor, const unsigned char *data, size_t bytes)
{
    if (bytes < 13 || memcmp(data, "GIF8", 4) || (data[4] != '7' && data[4] != '9') ||
        data[5] != 'a')
    {
        return 0;
    }
    memset(cursor, 0, sizeof(*cursor));
    cursor->data = data;
    cursor->bytes = bytes;
    cursor->offset = 13;
    cursor->width = tkui_gif_word(data + 6);
    cursor->height = tkui_gif_word(data + 8);
    cursor->background = data[11];
    cursor->total_plays = 1;
    if (!cursor->width || !cursor->height || cursor->height > TKUI_GIF_LIMIT / 4 / cursor->width)
    {
        return 0;
    }
    if (data[10] & 128)
    {
        cursor->global_palette_bytes = (2u << (data[10] & 7)) * 3;
        if (cursor->global_palette_bytes > bytes - cursor->offset)
        {
            return 0;
        }
        cursor->global_palette = data + cursor->offset;
        cursor->offset += cursor->global_palette_bytes;
        if (cursor->background >= cursor->global_palette_bytes / 3)
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Reads the next frame and checks the extensions, coordinates, palette, and LZW blocks.
 * @param cursor The cursor of the validated GIF; not NULL.
 * @param frame Receiver of borrowed frame description; not NULL.
 * @return 1 after frame, 0 after terminator, -1 if data is corrupted.
 */
static int tkui_gif_next(tkui_gif_cursor *cursor, tkui_gif_input_frame *frame)
{
    while (cursor->offset < cursor->bytes)
    {
        unsigned marker = cursor->data[cursor->offset++];
        if (marker == 0x3b)
        {
            return 0;
        }
        if (marker == 0x21)
        {
            unsigned label;
            size_t start;
            if (cursor->offset == cursor->bytes)
            {
                return -1;
            }
            label = cursor->data[cursor->offset++];
            start = cursor->offset;
            if (label == 0xf9)
            {
                const unsigned char *control;
                if (cursor->bytes - start < 6)
                {
                    return -1;
                }
                control = cursor->data + start;
                if (control[0] != 4 || control[5] || ((control[1] >> 2) & 7) > 3)
                {
                    return -1;
                }
                cursor->disposal = (control[1] >> 2) & 7;
                cursor->transparent = control[1] & 1;
                cursor->transparent_index = control[4];
                cursor->delay = tkui_gif_word(control + 2) * 10;
                cursor->offset += 6;
            }
            else
            {
                if (!tkui_gif_skip_blocks(cursor, 0))
                {
                    return -1;
                }
                if (label == 0xff && cursor->offset - start >= 12 && cursor->data[start] == 11 &&
                    (!memcmp(cursor->data + start + 1, "NETSCAPE2.0", 11) ||
                     !memcmp(cursor->data + start + 1, "ANIMEXTS1.0", 11)))
                {
                    unsigned repeats;
                    if (cursor->offset - start < 17 || cursor->data[start + 12] != 3 ||
                        cursor->data[start + 13] != 1)
                    {
                        return -1;
                    }
                    repeats = tkui_gif_word(cursor->data + start + 14);
                    cursor->total_plays = repeats ? repeats + 1 : 0;
                }
            }
            continue;
        }
        if (marker != 0x2c || cursor->bytes - cursor->offset < 9)
        {
            return -1;
        }
        {
            const unsigned char *descriptor = cursor->data + cursor->offset;
            unsigned flags = descriptor[8];
            memset(frame, 0, sizeof(*frame));
            frame->left = tkui_gif_word(descriptor);
            frame->top = tkui_gif_word(descriptor + 2);
            frame->width = tkui_gif_word(descriptor + 4);
            frame->height = tkui_gif_word(descriptor + 6);
            frame->interlaced = (flags & 64) != 0;
            frame->delay = cursor->delay < 20 ? 100 : cursor->delay;
            frame->disposal = cursor->disposal;
            frame->transparent = cursor->transparent;
            frame->transparent_index = cursor->transparent_index;
            cursor->offset += 9;
            if (!frame->width || !frame->height || frame->left > cursor->width ||
                frame->top > cursor->height || frame->width > cursor->width - frame->left ||
                frame->height > cursor->height - frame->top)
            {
                return -1;
            }
            frame->palette = cursor->global_palette;
            frame->palette_bytes = cursor->global_palette_bytes;
            if (flags & 128)
            {
                frame->palette_bytes = (2u << (flags & 7)) * 3;
                if (frame->palette_bytes > cursor->bytes - cursor->offset)
                {
                    return -1;
                }
                frame->palette = cursor->data + cursor->offset;
                cursor->offset += frame->palette_bytes;
            }
            if (!frame->palette ||
                (frame->transparent && frame->transparent_index >= frame->palette_bytes / 3) ||
                cursor->offset == cursor->bytes || cursor->data[cursor->offset] < 2 ||
                cursor->data[cursor->offset] > 8)
            {
                return -1;
            }
            frame->compressed = cursor->data + cursor->offset++;
            if (!tkui_gif_skip_blocks(cursor, 1))
            {
                return -1;
            }
            frame->compressed_bytes = (size_t)(cursor->data + cursor->offset - frame->compressed);
            /* The Graphic Control Extension only applies to one subsequent frame. */
            cursor->delay = cursor->disposal = cursor->transparent_index = 0;
            cursor->transparent = 0;
            return 1;
        }
    }
    return -1;
}

/**
 * @brief Determines the canvas background from the common palette and the transparent index of the current frame.
 * @param cursor GIF cursor with common palette; not NULL.
 * @param frame Current frame metadata; not NULL.
 * @return Opaque PBGRA or zero for no background or transparent background.
 */
static uint32_t tkui_gif_background_color(const tkui_gif_cursor *cursor,
                                          const tkui_gif_input_frame *frame)
{
    const unsigned char *color;
    if (!cursor->global_palette ||
        (frame->transparent && frame->transparent_index == cursor->background))
    {
        return 0;
    }
    color = cursor->global_palette + cursor->background * 3;
    return 0xff000000u | ((uint32_t)color[0] << 16) | ((uint32_t)color[1] << 8) | color[2];
}

/**
 * @brief Decodes a separate GIF rectangle via stb and overlays it on the common canvas.
 * @param frame Validated frame with borrowed palette and LZW; not NULL.
 * @param canvas PBGRA is a changeable full canvas; not NULL.
 * @param canvas_width The width of the canvas in pixels.
 * @param available The balance of the temporary allocation budget in bytes.
 * @return TKUI_OK or memory/format error; canvas changes only after successful stb.
 * @note The composition is done by the library, so disposal 2/3 and background are not dependent on stb.
 */
static tkui_status tkui_gif_decode_rectangle(const tkui_gif_input_frame *frame,
                                             uint32_t *canvas,
                                             unsigned canvas_width,
                                             size_t available)
{
    unsigned char *encoded, *rgba;
    size_t encoded_size = 13 + frame->palette_bytes + 8 + 10 + frame->compressed_bytes + 1;
    size_t offset, index;
    unsigned palette_log = 0, colors = frame->palette_bytes / 3;
    int width, height, channels;
    tkui_status result;
    if (encoded_size >= available || encoded_size > INT_MAX)
    {
        return TKUI_ERROR_FORMAT;
    }
    encoded = (unsigned char *)tkui_alloc(encoded_size);
    if (!encoded)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(encoded, "GIF89a", 6);
    encoded[6] = (unsigned char)frame->width;
    encoded[7] = (unsigned char)(frame->width >> 8);
    encoded[8] = (unsigned char)frame->height;
    encoded[9] = (unsigned char)(frame->height >> 8);
    while ((2u << palette_log) < colors)
    {
        ++palette_log;
    }
    encoded[10] = (unsigned char)(128 | palette_log);
    encoded[11] = encoded[12] = 0;
    memcpy(encoded + 13, frame->palette, frame->palette_bytes);
    offset = 13 + frame->palette_bytes;
    encoded[offset++] = 0x21;
    encoded[offset++] = 0xf9;
    encoded[offset++] = 4;
    encoded[offset++] = (unsigned char)frame->transparent;
    encoded[offset++] = 0;
    encoded[offset++] = 0;
    encoded[offset++] = (unsigned char)frame->transparent_index;
    encoded[offset++] = 0;
    encoded[offset++] = 0x2c;
    memset(encoded + offset, 0, 4);
    offset += 4;
    encoded[offset++] = (unsigned char)frame->width;
    encoded[offset++] = (unsigned char)(frame->width >> 8);
    encoded[offset++] = (unsigned char)frame->height;
    encoded[offset++] = (unsigned char)(frame->height >> 8);
    encoded[offset++] = (unsigned char)(frame->interlaced ? 64 : 0);
    memcpy(encoded + offset, frame->compressed, frame->compressed_bytes);
    encoded[encoded_size - 1] = 0x3b;
    tkui_stbi_begin(available - encoded_size);
    rgba = stbi_load_from_memory(encoded, (int)encoded_size, &width, &height, &channels, 4);
    result = rgba ? TKUI_OK : tkui_stbi_failure();
    if (rgba && (width != (int)frame->width || height != (int)frame->height))
    {
        result = TKUI_ERROR_FORMAT;
    }
    if (result == TKUI_OK)
    {
        for (index = 0; index < (size_t)frame->width * frame->height; ++index)
        {
            const unsigned char *pixel = rgba + index * 4;
            if (pixel[3])
            {
                size_t row = index / frame->width + frame->top;
                size_t column = index % frame->width + frame->left;
                canvas[row * canvas_width + column] = tkui_image_pbgra(pixel);
            }
        }
    }
    stbi_image_free(rgba);
    tkui_free(encoded);
    return result;
}

/**
 * @brief Releases a full or partial roster.
 * @param image The set belonging to the caller or NULL; invalid after call.
 * @return Returns nothing; releases all the selections that belong to the set.
 */
void tkui_decoded_gif_destroy(tkui_decoded_gif *image)
{
    unsigned index;
    if (!image)
    {
        return;
    }
    if (image->frames)
    {
        for (index = 0; index < image->count; ++index)
        {
            tkui_free(image->frames[index].pixels);
        }
    }
    tkui_free(image->frames);
    tkui_free(image);
}

/**
 * @brief Checks the entire GIF before allocations and builds independent frames within the specified budget.
 * @param data Borrowed GIF; NULL is not allowed.
 * @param bytes Data size, from 1 to INT_MAX; is included in the total budget of 64 MiB.
 * @param out The owner set receiver for tkui_decoded_gif_destroy; changes only on success.
 * @return TKUI_OK either argument, memory, or format error, including overrunning.
 */
tkui_status tkui_decode_gif_memory(const void *data, size_t bytes, tkui_decoded_gif **out)
{
    tkui_gif_cursor cursor;
    tkui_gif_input_frame frame;
    tkui_decoded_gif *image = NULL;
    uint32_t *canvas = NULL, *restore = NULL;
    unsigned count = 0, index, total_plays;
    size_t canvas_bytes, retained, available, pixel;
    int next;
    tkui_status result = TKUI_ERROR_FORMAT;
    if (!data || !bytes || bytes > INT_MAX || !out)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (bytes >= TKUI_GIF_LIMIT || !tkui_gif_open(&cursor, (const unsigned char *)data, bytes))
    {
        return TKUI_ERROR_FORMAT;
    }
    while ((next = tkui_gif_next(&cursor, &frame)) > 0)
    {
        if (++count > TKUI_GIF_FRAME_LIMIT)
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    if (next < 0 || !count)
    {
        return TKUI_ERROR_FORMAT;
    }
    total_plays = cursor.total_plays;
    canvas_bytes = (size_t)cursor.width * cursor.height * sizeof(uint32_t);
    retained = sizeof(*image) + (size_t)count * sizeof(*image->frames) + bytes;
    if (retained >= TKUI_GIF_LIMIT || canvas_bytes > (TKUI_GIF_LIMIT - retained) / (count + 2))
    {
        return TKUI_ERROR_FORMAT;
    }
    retained += (count + 2) * canvas_bytes;
    available = TKUI_GIF_LIMIT - retained;
    image = (tkui_decoded_gif *)tkui_alloc(sizeof(*image));
    if (!image)
    {
        return TKUI_ERROR_MEMORY;
    }
    image->count = count;
    image->total_plays = total_plays;
    image->width = (int)cursor.width;
    image->height = (int)cursor.height;
    image->frames = (tkui_decoded_gif_frame *)tkui_alloc(count * sizeof(*image->frames));
    canvas = (uint32_t *)tkui_alloc(canvas_bytes);
    restore = (uint32_t *)tkui_alloc(canvas_bytes);
    if (!image->frames || !canvas || !restore)
    {
        result = TKUI_ERROR_MEMORY;
        goto cleanup;
    }
    tkui_gif_open(&cursor, (const unsigned char *)data, bytes);
    for (index = 0; index < count; ++index)
    {
        uint32_t background;
        tkui_gif_next(&cursor, &frame);
        background = tkui_gif_background_color(&cursor, &frame);
        if (!index)
        {
            for (pixel = 0; pixel < canvas_bytes / sizeof(uint32_t); ++pixel)
            {
                canvas[pixel] = background;
            }
        }
        if (frame.disposal == 3)
        {
            memcpy(restore, canvas, canvas_bytes);
        }
        result = tkui_gif_decode_rectangle(&frame, canvas, cursor.width, available);
        if (result != TKUI_OK)
        {
            goto cleanup;
        }
        image->frames[index].pixels = (uint32_t *)tkui_alloc(canvas_bytes);
        if (!image->frames[index].pixels)
        {
            result = TKUI_ERROR_MEMORY;
            goto cleanup;
        }
        memcpy(image->frames[index].pixels, canvas, canvas_bytes);
        image->frames[index].delay = frame.delay;
        if (frame.disposal == 2)
        {
            unsigned row, column;
            for (row = 0; row < frame.height; ++row)
            {
                for (column = 0; column < frame.width; ++column)
                {
                    canvas[(size_t)(frame.top + row) * cursor.width + frame.left + column] =
                        background;
                }
            }
        }
        else if (frame.disposal == 3)
        {
            memcpy(canvas, restore, canvas_bytes);
        }
    }
    *out = image;
    image = NULL;
    result = TKUI_OK;
cleanup:
    tkui_free(canvas);
    tkui_free(restore);
    tkui_decoded_gif_destroy(image);
    return result;
}
