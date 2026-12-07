/** @file test_grapheme.c @brief Full official Unicode 17.0 compliance set and UTF-8 contract. */
#include "../../src/core/tkui_grapheme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Encodes a scalar for independently constructing input from the official test.
 * @param value A valid Unicode code point from a checked file.
 * @param output Output of at least four bytes; not NULL.
 * @return The number of UTF-8 bytes written.
 */
static size_t encode(unsigned long value, char *output)
{
    size_t count, index;
    unsigned long remaining = value;
    if (value < 0x80)
    {
        output[0] = (char)value;
        return 1;
    }
    count = value < 0x800 ? 2 : (value < 0x10000 ? 3 : 4);
    for (index = count - 1; index; --index)
    {
        output[index] = (char)(0x80 | (remaining & 63));
        remaining >>= 6;
    }
    output[0] = (char)((count == 2 ? 0xc0 : (count == 3 ? 0xe0 : 0xf0)) | remaining);
    return count;
}

/**
 * @brief Checks maps, navigation, atomicity and incorrect UTF-8.
 * @param argc Number of CRT arguments; 2 expected.
 * @param argv argv[1] specifies the path to the official GraphemeBreakTest.txt; not NULL.
 * @return 0 for all lines successful, 1 for incorrect contract or read error.
 */
int main(int argc, char **argv)
{
    char line[16384];
    FILE *file;
    size_t cases = 0;
    size_t output[1024], expected[1024];
    const char invalid[][5] = {
        "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\x80", "\xe2\x82"
    };
    size_t index;
    if (argc != 2 || !(file = fopen(argv[1], "rb")))
    {
        return 1;
    }
    while (fgets(line, sizeof(line), file))
    {
        char input[4096], *token, *comment = strchr(line, '#');
        size_t length = 0, count = 0, actual;
        if (comment)
        {
            *comment = 0;
        }
        token = strtok(line, " \t\r\n");
        while (token)
        {
            if ((unsigned char)token[0] == 0xc3)
            {
                if ((unsigned char)token[1] == 0xb7)
                {
                    if (count >= 1024)
                    {
                        fclose(file);
                        return 1;
                    }
                    expected[count++] = length;
                }
            }
            else
            {
                if (length > sizeof(input) - 4)
                {
                    fclose(file);
                    return 1;
                }
                length += encode(strtoul(token, NULL, 16), input + length);
            }
            token = strtok(NULL, " \t\r\n");
        }
        if (!count)
        {
            continue;
        }
        ++cases;
        actual = tkui_grapheme_boundaries(input, length, output, 1024);
        if (actual != count || tkui_grapheme_boundaries(input, length, NULL, 0) != count ||
            memcmp(output, expected, count * sizeof(size_t)))
        {
            fprintf(stderr,
                    "Unicode case %zu: expected %zu boundaries, got %zu\n",
                    cases,
                    count,
                    actual);
            fclose(file);
            return 1;
        }
        for (index = 0; index < count; ++index)
        {
            size_t next = index + 1 < count ? index + 1 : index;
            size_t previous = index ? index - 1 : 0;
            if (tkui_grapheme_next(output, count, output[index]) != output[next] ||
                tkui_grapheme_previous(output, count, output[index]) != output[previous])
            {
                fclose(file);
                return 1;
            }
        }
        for (index = 0; index <= length; ++index)
        {
            size_t next = 0, previous = count - 1;
            while (next + 1 < count && expected[next] <= index)
            {
                ++next;
            }
            while (previous && expected[previous] >= index)
            {
                --previous;
            }
            if (tkui_grapheme_next(output, count, index) != expected[next] ||
                tkui_grapheme_previous(output, count, index) != expected[previous])
            {
                fclose(file);
                return 1;
            }
        }
    }
    if (ferror(file) || cases != 766)
    {
        fclose(file);
        fprintf(stderr, "Unexpected conformance input: %zu cases\n", cases);
        return 1;
    }
    fclose(file);
    output[0] = 123;
    if (tkui_grapheme_boundaries("ab", 2, output, 1) != 3 || output[0] != 123 ||
        tkui_grapheme_boundaries(NULL, 0, output, 1) != 1 || output[0] != 0 ||
        tkui_grapheme_boundaries(NULL, 1, NULL, 0) ||
        tkui_grapheme_boundaries("", SIZE_MAX, NULL, 0) ||
        tkui_grapheme_next(NULL, 0, 0) != SIZE_MAX)
    {
        return 1;
    }
    output[0] = 123;
    output[1] = 456;
    if (tkui_grapheme_boundaries("abc\xff", 4, output, 1024) || output[0] != 123 ||
        output[1] != 456)
    {
        return 1;
    }
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        output[0] = 123;
        if (tkui_grapheme_boundaries(invalid[index], strlen(invalid[index]), output, 1024) ||
            output[0] != 123)
        {
            return 1;
        }
    }
    printf("Unicode 17.0: %zu conformance cases and UTF-8 contracts passed.\n", cases);
    return 0;
}
