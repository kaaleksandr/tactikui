/** @file test_line_break.c @brief Full UAX #14 corpus Unicode 17.0, mandatory, UTF-8 and OOM. */
#include <tactik/core/tkui_line_break.h>
#include "../tkui_test_hooks.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Encodes the valid scalar of the official corpus independently of the decoder implementation.
 * @param value A valid code point from the checked file.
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
 * @brief Checks the full official list of allowed source breaks without tailoring.
 * @param path Borrowing ASCII path to the tested LineBreakTest.txt; not NULL.
 * @return 1 if all 19338 lines are successful, otherwise 0 with diagnostics; the file is always closed.
 */
static int conformance(const char *path)
{
    FILE *file = fopen(path, "rb");
    char line[32768];
    size_t cases = 0;
    if (!file)
    {
        return 0;
    }
    while (fgets(line, sizeof(line), file))
    {
        char input[4096], *token, *comment = strchr(line, '#');
        size_t expected[1024], length = 0, count = 0, actual = 0, index;
        tkui_line_break output[1024];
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
                        return 0;
                    }
                    expected[count++] = length;
                }
            }
            else
            {
                if (length > sizeof(input) - 4)
                {
                    fclose(file);
                    return 0;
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
        if (tkui_line_breaks(input, length, output, 1024, &actual) != TKUI_OK || actual != count)
        {
            fprintf(stderr, "LineBreak case %zu: expected %zu, got %zu\n", cases, count, actual);
            fclose(file);
            return 0;
        }
        for (index = 0; index < count; ++index)
        {
            if (output[index].byte_offset != expected[index] ||
                output[index].kind == TKUI_LINE_BREAK_NONE)
            {
                fprintf(stderr,
                        "LineBreak case %zu boundary %zu: expected %zu, got %zu\n",
                        cases,
                        index,
                        expected[index],
                        output[index].byte_offset);
                fclose(file);
                return 0;
            }
        }
        if (output[count - 1].kind != TKUI_LINE_BREAK_MANDATORY)
        {
            fclose(file);
            return 0;
        }
    }
    if (ferror(file) || cases != 19338)
    {
        fprintf(stderr, "Unexpected LineBreak corpus: %zu cases\n", cases);
        fclose(file);
        return 0;
    }
    fclose(file);
    printf("Unicode 17.0: %zu LineBreak conformance cases passed.\n", cases);
    return 1;
}

/**
 * @brief Checks mandatory, short-out, NUL, UTF-8 errors and OOM atomicity.
 * @return 1 on success, otherwise 0; no own retained resources.
 */
static int contracts(void)
{
    const char invalid[][5] = { "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe2\x82" };
    const char text[] = "A\r\nB\vC\fD\xc2\x85"
                        "E\xe2\x80\xa8"
                        "F\xe2\x80\xa9";
    const size_t expected[] = { 3, 5, 7, 10, 14, 18 };
    tkui_line_break output[16], saved[16];
    size_t index, required = 99, baseline = tkui_test_live_allocations();
    memset(output, 0x5a, sizeof(output));
    memcpy(saved, output, sizeof(output));
    if (tkui_line_breaks("A A", 3, output, 1, &required) != TKUI_OK || required != 2 ||
        memcmp(output, saved, sizeof(output)))
    {
        return 0;
    }
    required = 99;
    tkui_test_fail_allocations_after(0);
    if (tkui_line_breaks("A A", 3, output, 16, &required) != TKUI_ERROR_MEMORY || required != 99 ||
        memcmp(output, saved, sizeof(output)))
    {
        tkui_test_reset_allocations();
        return 0;
    }
    tkui_test_reset_allocations();
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        if (tkui_line_breaks(invalid[index], strlen(invalid[index]), output, 16, &required) !=
                TKUI_ERROR_ARGUMENT ||
            required != 99 || memcmp(output, saved, sizeof(output)))
        {
            return 0;
        }
    }
    if (tkui_line_breaks(NULL, 1, output, 16, &required) != TKUI_ERROR_ARGUMENT ||
        tkui_line_breaks("", SIZE_MAX, output, 16, &required) != TKUI_ERROR_FORMAT ||
        tkui_line_breaks("", 0, output, 16, NULL) != TKUI_ERROR_ARGUMENT || required != 99)
    {
        return 0;
    }
    if (tkui_line_breaks(NULL, 0, output, 16, &required) != TKUI_OK || required != 1 ||
        output[0].byte_offset != 0 || output[0].kind != TKUI_LINE_BREAK_MANDATORY)
    {
        return 0;
    }
    if (tkui_line_breaks(text, sizeof(text) - 1, output, 16, &required) != TKUI_OK || required != 6)
    {
        return 0;
    }
    for (index = 0; index < required; ++index)
    {
        if (output[index].byte_offset != expected[index] ||
            output[index].kind != TKUI_LINE_BREAK_MANDATORY)
        {
            return 0;
        }
    }
    if (tkui_line_breaks("A\0B", 3, NULL, 0, &required) != TKUI_OK || required != 1)
    {
        return 0;
    }
    return tkui_test_live_allocations() == baseline;
}

/**
 * @brief Checks the 65536 byte limit, long context, and multiple portability options.
 * @return 1 on success, otherwise 0; the implementation's temporary workspace does not remain selected.
 */
static int limits(void)
{
    char text[65536];
    tkui_line_break output = { 99, TKUI_LINE_BREAK_NONE };
    size_t index, required = 99, baseline = tkui_test_live_allocations();
    memset(text, 'A', sizeof(text));
    if (tkui_line_breaks(text, sizeof(text), &output, 1, &required) != TKUI_OK || required != 1 ||
        output.byte_offset != sizeof(text) || output.kind != TKUI_LINE_BREAK_MANDATORY)
    {
        return 0;
    }
    for (index = 0; index < sizeof(text); ++index)
    {
        text[index] = index % 2 ? ' ' : 'A';
    }
    if (tkui_line_breaks(text, sizeof(text), NULL, 0, &required) != TKUI_OK || required != 32768)
    {
        return 0;
    }
    memset(text, '/', sizeof(text));
    text[0] = '1';
    if (tkui_line_breaks(text, sizeof(text), &output, 1, &required) != TKUI_OK || required != 1 ||
        output.byte_offset != sizeof(text))
    {
        return 0;
    }
    return tkui_test_live_allocations() == baseline;
}

/**
 * @brief Checks the official corpus and contracts of the portable C99 algorithm without display.
 * @param argc The number of CRT arguments, expected to be 2.
 * @param argv argv[1] specifies the ASCII path to the official LineBreakTest.txt; not NULL.
 * @return 0 on success, otherwise 1; callbacks/system settings are not used.
 */
int main(int argc, char **argv)
{
    if (argc != 2 || !conformance(argv[1]) || !contracts() || !limits())
    {
        return 1;
    }
    return 0;
}
