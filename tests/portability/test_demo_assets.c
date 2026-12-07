/** @file test_demo_assets.c @brief Checks the byte integrity and decoding of demo resources. */
#include "../../examples/shared/demo_assets.h"
#include "../../src/tkui_image_decode.h"
#include "../../src/core/tkui_file.h"
#include <stdio.h>
#include <string.h>

/**
 * @brief Compares the embedded sample with the source file without allocating a large buffer.
 * @param name The relative name of the copied CMake sample; not NULL, borrowed.
 * @param data Non-changeable bytes of the resource; not NULL, borrowed until returned.
 * @param size The number of available bytes of data; must match the full length of the file.
 * @return One for complete match, zero for read error or byte difference.
 */
static int check_asset(const char *name, const unsigned char *data, size_t size)
{
    FILE *file;
    unsigned char buffer[4096];
    size_t offset = 0;
    size_t count;
    int valid = 1;
#ifdef _MSC_VER
    if (fopen_s(&file, name, "rb"))
    {
        return 0;
    }
#else
    file = fopen(name, "rb");
#endif
    if (!file)
    {
        return 0;
    }
    while ((count = fread(buffer, 1, sizeof(buffer), file)) != 0)
    {
        if (count > size - offset || memcmp(buffer, data + offset, count))
        {
            valid = 0;
            break;
        }
        offset += count;
    }
    valid = valid && !ferror(file) && offset == size;
    if (fclose(file))
    {
        valid = 0;
    }
    return valid;
}

/**
 * @brief Match the full UTF-8 path of the source sample with its native bytes.
 * @param path The full UTF-8 path to CMake, including the Unicode checkout directory; not NULL.
 * @param data Borrowing an unchangeable array of source bytes; not NULL.
 * @param size The size of data and the maximum file size in bytes; greater than zero.
 * @return 1 for exact match, zero for error; the temporary buffer is released.
 */
static int check_utf8_path(const char *path, const unsigned char *data, size_t size)
{
    unsigned char *file_data = NULL;
    size_t file_size = 0;
    tkui_status status = tkui_core_read_file_utf8(path, size, &file_data, &file_size);
    int valid = status == TKUI_OK && file_size == size && !memcmp(file_data, data, size);
    tkui_free(file_data);
    return valid;
}

/**
 * @brief Checks generation, UTF-8 paths and full decoding of BMP/GIF without windowing.
 * @return Zero if bytes match, BMP 96x64 and animation is active; otherwise one.
 */
int main(void)
{
    uint32_t *pixels = NULL;
    tkui_decoded_gif *animation = NULL;
    int width = 0;
    int height = 0;
    int valid = check_asset("demo-picture.bmp", demo_picture_bytes, demo_picture_size) &&
                check_asset("demo-animation.gif", demo_animation_bytes, demo_animation_size);
    valid = valid && check_utf8_path(TACTIK_DEMO_ASSET_DIRECTORY "/picture_sample.bmp",
                                     demo_picture_bytes,
                                     demo_picture_size);
    valid = valid && check_utf8_path(TACTIK_DEMO_ASSET_DIRECTORY "/orbit.gif",
                                     demo_animation_bytes,
                                     demo_animation_size);
    if (tkui_decode_image_memory(demo_picture_bytes, demo_picture_size, &pixels, &width, &height) !=
        TKUI_OK)
    {
        valid = 0;
    }
    valid = valid && width == 96 && height == 64;
    tkui_free(pixels);
    if (tkui_decode_gif_memory(demo_animation_bytes, demo_animation_size, &animation) != TKUI_OK)
    {
        valid = 0;
    }
    /* Check the whole GIF so that the generation could not leave unnoticed only the first frame. */
    valid =
        valid && animation && animation->count > 1 && animation->width > 0 && animation->height > 0;
    tkui_decoded_gif_destroy(animation);
    if (!valid)
    {
        fputs("Demo asset bytes or decoding differ from the original samples.\n", stderr);
    }
    return valid ? 0 : 1;
}
