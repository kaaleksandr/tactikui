/** @file test_bitmap_resource.c @brief Portable DIB/BMP, limits and atomicity of errors. */
#include <tactik/core/tkui_image_decode.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Reports a condition breach independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Borrowed ASCII expression; not NULL.
 * @param line The test line number.
 * @return Returns nothing; updates failures and stderr on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once with the row number for diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Writes the DWORD of the test DIB without rendering to the unaligned pointer.
 * @param target A mandatory range of four modifiable bytes.
 * @param value The value for little-endian encoding.
 * @return Returns nothing; changes exactly four bytes.
 */
static void put(unsigned char *target, uint32_t value)
{
    unsigned index;
    for (index = 0; index < 4; ++index)
    {
        target[index] = (unsigned char)(value >> (8 * index));
    }
}

/**
 * @brief Compares the known BMP header and the decoded single red pixel.
 * @param dib Borrowed valid DIB; not NULL.
 * @param size The available size of the DIB in bytes.
 * @param offset The expected start of the pixel array in the resulting BMP.
 * @return Returns nothing; releases all of its own results.
 */
static void verify(const unsigned char *dib, size_t size, unsigned offset)
{
    unsigned char *encoded = NULL;
    size_t bytes = 0;
    uint32_t *pixels = NULL;
    int width = 0, height = 0;
    CHECK(tkui_image_wrap_dib(dib, size, &encoded, &bytes) == TKUI_OK);
    CHECK(encoded && bytes == size + 14);
    if (encoded)
    {
        const unsigned char expected[] = { 'B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        unsigned char header[14];
        memcpy(header, expected, sizeof(header));
        put(header + 2, (uint32_t)bytes);
        put(header + 10, offset);
        CHECK(!memcmp(encoded, header, sizeof(header)));
        CHECK(!memcmp(encoded + 14, dib, size));
        {
            tkui_status status = tkui_decode_image_memory(encoded, bytes, &pixels, &width, &height);
            if (status != TKUI_OK)
            {
                fprintf(stderr, "DIB size=%zu offset=%u decode=%d\n", size, offset, (int)status);
            }
            CHECK(status == TKUI_OK);
        }
        CHECK(pixels && width == 1 && height == 1 && pixels[0] == 0xffe02030u);
        tkui_free(pixels);
        tkui_free(encoded);
    }
}

/**
 * @brief Tests failure without changing outputs and without leakage of allocation.
 * @param dib Borrowed input or NULL to check the argument.
 * @param size The declared number of available bytes; oversized is rejected before reading.
 * @param expected Expected error code.
 * @return Returns nothing; the previous output values remain valid.
 */
static void reject(const void *dib, size_t size, tkui_status expected)
{
    unsigned char marker, *encoded = &marker;
    size_t bytes = 91, live = tkui_test_live_allocations();
    CHECK(tkui_image_wrap_dib(dib, size, &encoded, &bytes) == expected);
    CHECK(encoded == &marker && bytes == 91 && tkui_test_live_allocations() == live);
}

/**
 * @brief Checks CORE/INFO, palette, top-down, external masks, OOM and damaged dimensions.
 * @return 0 on success, otherwise 1; own buffers are released before return.
 */
int main(void)
{
    unsigned char info[64] = { 0 },
                  core[16] = { 12, 0, 0, 0, 1, 0, 1, 0, 1, 0, 24, 0, 0x30, 0x20, 0xe0, 0 };
    unsigned char *encoded = NULL;
    size_t bytes, live = tkui_test_live_allocations();
    verify(core, sizeof(core), 26);
    put(info, 40);
    put(info + 4, 1);
    put(info + 8, 1);
    info[12] = 1;
    info[14] = 24;
    memcpy(info + 40, core + 12, 4);
    verify(info, 44, 54);
    put(info + 8, 0xffffffffu);
    verify(info, 44, 54);
    {
        uint32_t *pixels = NULL;
        int width, height;
        /* Two different lines check the top-down order, not just the height module. */
        put(info + 8, 0xfffffffeu);
        info[44] = 0xe0;
        info[45] = 0x40;
        info[46] = 0x20;
        CHECK(tkui_image_wrap_dib(info, 48, &encoded, &bytes) == TKUI_OK);
        if (encoded)
        {
            CHECK(tkui_decode_image_memory(encoded, bytes, &pixels, &width, &height) == TKUI_OK);
            CHECK(pixels && width == 1 && height == 2 && pixels[0] == 0xffe02030u &&
                  pixels[1] == 0xff2040e0u);
            tkui_free(pixels);
            tkui_free(encoded);
            encoded = NULL;
        }
        put(info + 8, 0x80000000u);
        reject(info, 48, TKUI_ERROR_FORMAT);
    }
    put(info + 8, 1);
    tkui_test_fail_allocations_after(0);
    reject(info, 44, TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    reject(NULL, 44, TKUI_ERROR_ARGUMENT);
    CHECK(tkui_image_wrap_dib(info, 44, NULL, &bytes) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_image_wrap_dib(info, 44, &encoded, NULL) == TKUI_ERROR_ARGUMENT);
    reject(info, 11, TKUI_ERROR_FORMAT);
    reject(info, (size_t)INT_MAX, TKUI_ERROR_FORMAT);
    reject(info, 40, TKUI_ERROR_FORMAT);
    put(info, 41);
    reject(info, 40, TKUI_ERROR_FORMAT);
    put(info, 13);
    reject(info, 44, TKUI_ERROR_FORMAT);
    put(info, 40);
    put(info + 4, 16 * 1024 * 1024);
    put(info + 8, 2);
    reject(info, 44, TKUI_ERROR_FORMAT);
    put(info + 4, 1);
    put(info + 8, 1);
    info[12] = 2;
    reject(info, 44, TKUI_ERROR_FORMAT);
    info[12] = 1;
    info[14] = 1;
    reject(info, 44, TKUI_ERROR_FORMAT);
    memset(info + 40, 0, 12);
    memcpy(info + 44, core + 12, 3);
    info[48] = 0x80;
    verify(info, 52, 62);
    put(info + 32, 0xffffffffu);
    reject(info, 52, TKUI_ERROR_FORMAT);
    put(info + 32, 0);
    info[14] = 16;
    put(info + 16, 3);
    reject(info, 51, TKUI_ERROR_FORMAT);
    put(info + 40, 0x7c00);
    put(info + 44, 0x03e0);
    put(info + 48, 0x001f);
    info[52] = 0;
    info[53] = 0x7c;
    CHECK(tkui_image_wrap_dib(info, 56, &encoded, &bytes) == TKUI_OK);
    CHECK(encoded && encoded[10] == 66 && bytes == 70);
    tkui_free(encoded);
    put(info + 16, 6);
    reject(info, 55, TKUI_ERROR_FORMAT);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
