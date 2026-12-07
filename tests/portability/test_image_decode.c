/**
 * @file test_image_decode.c
 * @brief Checks stb_image and GIF without Win32, including memory limits and disposal methods.
 */
#include "../../src/tkui_image_decode.h"
#include <tactik/tkui_unicode.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Number of verification conditions breached. */
static int failures;

/**
 * @brief Accepts the error and outputs a diagnostic message.
 * @param condition Nonzero on success.
 * @param message Borrowing string with zero; NULL is not allowed.
 * @return Returns nothing; error increases failures.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Reads the sample through CRT, keeping the Unicode path of the directory on both platforms.
 * @param name Borrowing relative path of the sample in UTF-8; not NULL.
 * @param bytes Mandatory byte count acceptor; zero on error.
 * @return CRT buffer for free or NULL on read or select error.
 */
static unsigned char *read_fixture(const char *name, size_t *bytes)
{
    char path[1024];
    FILE *file;
    long length;
    unsigned char *data;
    int path_length = snprintf(path, sizeof(path), "%s/%s", TKUI_TEST_ASSET_DIR, name);

    *bytes = 0;
    if (path_length < 0 || (size_t)path_length >= sizeof(path))
    {
        return NULL;
    }
#ifdef _WIN32
    {
        uint16_t wide_path[1024];
        size_t required = tkui_utf8_to_utf16(path, wide_path, 1024);
        file = NULL;
        if (!required || required > 1024 || _wfopen_s(&file, (const wchar_t *)wide_path, L"rb"))
        {
            return NULL;
        }
    }
#else
    file = fopen(path, "rb");
#endif
    if (!file)
    {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (length = ftell(file)) <= 0 ||
        fseek(file, 0, SEEK_SET) != 0)
    {
        fclose(file);
        return NULL;
    }
    data = (unsigned char *)malloc((size_t)length);
    if (!data)
    {
        fclose(file);
        return NULL;
    }
    if (fread(data, 1, (size_t)length, file) != (size_t)length)
    {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *bytes = (size_t)length;
    return data;
}

/**
 * @brief Checks supported static formats and PNG color after decoding.
 * @return Returns nothing; releases all loaded data.
 */
static void test_static_images(void)
{
    static const char *const names[] = { "images/quadrants.png",
                                         "images/quadrants.bmp",
                                         "images/quadrants.jpg",
                                         "images/quadrants.gif" };
    size_t index;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
    {
        size_t bytes;
        unsigned char *data = read_fixture(names[index], &bytes);
        uint32_t *pixels = NULL;
        int width = 0;
        int height = 0;
        tkui_status status;
        require(data != NULL, names[index]);
        if (!data)
        {
            continue;
        }
        status = tkui_decode_image_memory(data, bytes, &pixels, &width, &height);
        require(status == TKUI_OK && pixels != NULL, "decode supported image");
        require(width == 16 && height == 8, "fixture dimensions");
        if (status == TKUI_OK && index == 0 && width == 16 && height == 8)
        {
            require(pixels[2 * width + 2] == 0xffe02030u, "PNG red quadrant PBGRA");
            require(pixels[2 * width + 13] == 0xff20c040u, "PNG green quadrant PBGRA");
            require(pixels[6 * width + 2] == 0xff2040e0u, "PNG blue quadrant PBGRA");
        }
        tkui_free(pixels);
        free(data);
    }
}

/**
 * @brief Checks for implicit dependencies on unsupported WIC codecs.
 * @return Returns nothing; checks for failure invariance.
 */
static void test_unsupported_images(void)
{
    static const char *const names[] = { "images/quadrants.ico",
                                         "images/quadrants.tiff",
                                         "images/quadrants.wdp" };
    size_t index;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
    {
        size_t bytes;
        unsigned char *data = read_fixture(names[index], &bytes);
        uint32_t sentinel = 0;
        uint32_t *pixels = &sentinel;
        int width = 123;
        int height = 456;
        require(data != NULL, names[index]);
        if (data)
        {
            require(tkui_decode_image_memory(data, bytes, &pixels, &width, &height) ==
                        TKUI_ERROR_UNSUPPORTED,
                    "unsupported codec has explicit result");
            require(pixels == &sentinel && width == 123 && height == 456,
                    "unsupported codec preserves output");
            free(data);
        }
    }
}

/**
 * @brief Checks the number of replays and the creation of four frames with disposal 2 and 3.
 * @return Returns nothing; matches pixels to an independent pattern description.
 */
static void test_gif_composition(void)
{
    static const char *const names[] = { "giffixtures/once.gif",
                                         "giffixtures/finite.gif",
                                         "giffixtures/infinite.gif",
                                         "giffixtures/composition.gif" };
    static const unsigned plays[] = { 1, 2, 0 };
    static const char *const frames[] = {
        "RRRRRRRRRRRR", "RGRRRGGRRRRR", "R..RBB.RBRRR", "R..RR..RRRRY"
    };
    size_t index;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
    {
        size_t bytes;
        unsigned char *data = read_fixture(names[index], &bytes);
        tkui_decoded_gif *image = NULL;
        tkui_status status;
        require(data != NULL, names[index]);
        if (!data)
        {
            continue;
        }
        status = tkui_decode_gif_memory(data, bytes, &image);
        require(status == TKUI_OK && image, "decode complete GIF");
        if (image && index < 3)
        {
            require(image->count == 2 && image->total_plays == plays[index], "GIF loop metadata");
            require(image->frames[0].delay == 40 && image->frames[1].delay == 50, "GIF delays");
        }
        if (image && index == 3)
        {
            unsigned frame;
            require(image->count == 4 && image->width == 4 && image->height == 3,
                    "composition frame dimensions");
            if (image->count == 4 && image->width == 4 && image->height == 3)
            {
                for (frame = 0; frame < 4; ++frame)
                {
                    size_t pixel;
                    for (pixel = 0; pixel < 12; ++pixel)
                    {
                        char expected = frames[frame][pixel];
                        uint32_t color = expected == 'R'   ? 0xffe02030u
                                         : expected == 'G' ? 0xff20c040u
                                         : expected == 'B' ? 0xff2040e0u
                                         : expected == 'Y' ? 0xffe0c020u
                                                           : 0u;
                        require(image->frames[frame].pixels[pixel] == color,
                                "GIF transparency and disposal");
                    }
                }
            }
        }
        tkui_decoded_gif_destroy(image);
        free(data);
    }
}

/**
 * @brief Checks for failures to large allocations and rollbacks each allocator failure.
 * @return Returns nothing; tracks decoder leaks on each path.
 */
static void test_gif_limits(void)
{
    static const char *const names[] = {
        "giffixtures/oversized.gif",       "giffixtures/empty-canvas.gif",
        "giffixtures/too-many-frames.gif", "giffixtures/too-many-pixels.gif",
        "giffixtures/outside-canvas.gif",  "giffixtures/broken-second-frame.gif"
    };
    size_t index;
    size_t baseline = tkui_test_live_allocations();

    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
    {
        size_t bytes;
        unsigned char *data = read_fixture(names[index], &bytes);
        tkui_decoded_gif *image = NULL;
        require(data != NULL, names[index]);
        if (data)
        {
            require(tkui_decode_gif_memory(data, bytes, &image) != TKUI_OK, names[index]);
            tkui_decoded_gif_destroy(image);
            free(data);
        }
        require(tkui_test_live_allocations() == baseline, "rejected GIF has no leaks");
    }
    {
        size_t bytes;
        unsigned char *data = read_fixture("giffixtures/composition.gif", &bytes);
        int succeeded = 0;
        require(data != NULL, "allocation fixture");
        for (index = 0; data && index < 128; ++index)
        {
            tkui_decoded_gif *image = NULL;
            tkui_status status;
            tkui_test_fail_allocations_after(index);
            status = tkui_decode_gif_memory(data, bytes, &image);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                succeeded = 1;
            }
            else
            {
                require(status == TKUI_ERROR_MEMORY && image == NULL,
                        "allocation failure is atomic");
            }
            tkui_decoded_gif_destroy(image);
            require(tkui_test_live_allocations() == baseline, "allocation failure has no leaks");
            if (succeeded)
            {
                break;
            }
        }
        free(data);
        require(succeeded, "allocation sweep reaches successful GIF decode");
    }
}

/**
 * @brief Runs portable decoding checks for static and animated images.
 * @return 0 for all tests successful; 1 for contract breach.
 */
int main(void)
{
    test_static_images();
    test_unsupported_images();
    test_gif_composition();
    test_gif_limits();
    require(tkui_test_live_allocations() == 0, "all decoder memory released");
    return failures ? 1 : 0;
}
