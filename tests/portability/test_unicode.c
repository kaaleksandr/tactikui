/**
 * @file test_unicode.c
 * @brief Checks encodings and atomicity of conversions without dependence on the window system.
 */
#include "tactik/tkui_unicode.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief The number of failed process checks. */
static int failures;

/**
 * @brief Writes the error of the tested invariant.
 * @param condition Nonzero on success.
 * @param message Borrowing explanation with zero; NULL is not allowed.
 * @return Returns nothing; on error increases failures.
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
 * @brief Checks the reference representation of the Cyrillic and the additional plane symbol.
 * @return Returns nothing; records encoding and size violations.
 */
static void test_round_trip(void)
{
    const char text[] = "A\xd0\x96\xf0\x9f\x98\x80";
    const uint16_t expected[] = { 0x0041, 0x0416, 0xd83d, 0xde00, 0 };
    uint16_t wide[5];
    char bytes[sizeof(text)];

    require(tkui_utf8_validate(text), "valid mixed UTF-8");
    require(tkui_utf8_to_utf16(text, NULL, 0) == 5, "UTF-16 capacity includes NUL");
    require(tkui_utf8_to_utf16(text, wide, 5) == 5, "convert to UTF-16");
    require(memcmp(wide, expected, sizeof(expected)) == 0, "known UTF-16 representation");
    require(tkui_utf16_to_utf8(wide, NULL, 0) == sizeof(text), "UTF-8 byte capacity");
    require(tkui_utf16_to_utf8(wide, bytes, sizeof(bytes)) == sizeof(text), "convert to UTF-8");
    require(memcmp(bytes, text, sizeof(text)) == 0, "round trip preserves scalar values");
}

/**
 * @brief Checks the limits of scalar values and encoding length changes.
 * @return Returns nothing; errors affect the overall completion code.
 */
static void test_boundaries(void)
{
    static const char *const samples[] = { "",
                                           "\x7f",
                                           "\xc2\x80",
                                           "\xdf\xbf",
                                           "\xe0\xa0\x80",
                                           "\xed\x9f\xbf",
                                           "\xee\x80\x80",
                                           "\xef\xbf\xbf",
                                           "\xf0\x90\x80\x80",
                                           "\xf4\x8f\xbf\xbf" };
    size_t index;

    for (index = 0; index < sizeof(samples) / sizeof(samples[0]); ++index)
    {
        uint16_t wide[3];
        wchar_t platform[3];
        char bytes[5];
        size_t size = tkui_utf8_to_utf16(samples[index], wide, 3);
        require(size > 0 && size <= 3, "boundary accepted");
        require(tkui_utf16_to_utf8(wide, bytes, sizeof(bytes)) == strlen(samples[index]) + 1,
                "boundary size");
        require(strcmp(bytes, samples[index]) == 0, "boundary round trip");
        require(tkui_utf8_to_wide(samples[index], platform, 3) > 0, "wchar boundary accepted");
        require(tkui_wide_to_utf8(platform, bytes, sizeof(bytes)) == strlen(samples[index]) + 1,
                "wchar boundary size");
        require(!strcmp(bytes, samples[index]), "wchar boundary round trip");
    }
}

/**
 * @brief Checks for rejection of incorrect strings and for the invariance of the destination.
 * @return Returns nothing; buffer corruption is considered an error.
 */
static void test_invalid(void)
{
    static const char *const invalid[] = { "\x80",         "\xc0\x80",         "\xc1\xbf",
                                           "\xc2",         "\xe0\x80\x80",     "\xe1\x80",
                                           "\xed\xa0\x80", "\xed\xbf\xbf",     "\xf0\x80\x80\x80",
                                           "\xf0\x90\x80", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80",
                                           "\xff",         "A\xe1\x7f" };
    const uint16_t invalid_wide[][4] = { { 0xd800, 0 }, { 0xdc00, 0 }, { 65, 0xd800, 66, 0 } };
    size_t index;

    require(!tkui_utf8_validate(NULL), "NULL rejected");
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        uint16_t output[8];
        uint16_t sentinel[8];
        wchar_t platform[8], platform_sentinel[8];
        memset(output, 0x5a, sizeof(output));
        memcpy(sentinel, output, sizeof(output));
        require(!tkui_utf8_validate(invalid[index]), "invalid UTF-8 rejected");
        require(tkui_utf8_to_utf16(invalid[index], output, 8) == 0, "invalid conversion rejected");
        require(memcmp(output, sentinel, sizeof(output)) == 0,
                "invalid input leaves output intact");
        memset(platform, 0x5a, sizeof(platform));
        memcpy(platform_sentinel, platform, sizeof(platform));
        require(tkui_utf8_to_wide(invalid[index], platform, 8) == 0,
                "invalid wchar conversion rejected");
        require(!memcmp(platform, platform_sentinel, sizeof(platform)),
                "invalid UTF-8 leaves wchar output intact");
    }
    for (index = 0; index < sizeof(invalid_wide) / sizeof(invalid_wide[0]); ++index)
    {
        char output[16] = "unchanged";
        require(tkui_utf16_to_utf8(invalid_wide[index], output, sizeof(output)) == 0,
                "unpaired surrogate rejected");
        require(strcmp(output, "unchanged") == 0, "UTF-16 failure leaves output intact");
    }
}

/**
 * @brief Checks that the shortage of space does not leave a truncated string.
 * @return Returns nothing; records atomicity errors.
 */
static void test_small_buffers(void)
{
    const uint16_t emoji[] = { 0xd83d, 0xde00, 0 };
    const char utf8[] = "\xf0\x9f\x98\x80";
    uint16_t wide[] = { 0x1111, 0x2222, 0x3333 };
    const uint16_t sentinel[] = { 0x1111, 0x2222, 0x3333 };
    char bytes[] = "keep";

    require(tkui_utf8_to_utf16(utf8, wide, 2) == 3, "small UTF-16 buffer reports size");
    require(memcmp(wide, sentinel, sizeof(wide)) == 0, "small UTF-16 buffer unchanged");
    require(tkui_utf16_to_utf8(emoji, bytes, 4) == 5, "small UTF-8 buffer reports size");
    require(strcmp(bytes, "keep") == 0, "small UTF-8 buffer unchanged");
    require(tkui_utf8_to_utf16(NULL, wide, 3) == 0, "NULL input conversion rejected");
    require(tkui_utf16_to_utf8(NULL, bytes, sizeof(bytes)) == 0, "NULL UTF-16 rejected");
}

/**
 * @brief Checks platform wchar_t, strict scalars/surrogates, and short buffer invariance.
 * @return Returns nothing; uses known bytes instead of guessing the size of wchar_t.
 */
static void test_platform_wide(void)
{
    const char text[] = "A\xd0\x96\xf0\x9f\x98\x80";
    const wchar_t expected[] = L"A\u0416\U0001F600";
    const wchar_t invalid[][4] = { { 0xd800, 0 }, { 0xdc00, 0 }, { L'A', 0xd800, L'B', 0 } };
    wchar_t output[8], sentinel[8];
    char bytes[sizeof(text)];
    size_t required = sizeof(wchar_t) == 2 ? 5 : 4, index;
    require(tkui_utf8_to_wide(text, NULL, SIZE_MAX) == required, "wchar query capacity");
    memset(output, 0x5a, sizeof(output));
    memcpy(sentinel, output, sizeof(output));
    require(tkui_utf8_to_wide(text, output, required - 1) == required, "small wchar reports size");
    require(!memcmp(output, sentinel, sizeof(output)), "small wchar buffer unchanged");
    require(tkui_utf8_to_wide(text, output, 8) == required, "known wchar conversion");
    require(!wcscmp(output, expected), "known platform wchar representation");
    memset(bytes, 'Z', sizeof(bytes));
    require(tkui_wide_to_utf8(expected, bytes, sizeof(bytes) - 1) == sizeof(text),
            "small UTF-8 destination reports size");
    for (index = 0; index < sizeof(bytes); ++index)
    {
        require(bytes[index] == 'Z', "small UTF-8 destination entirely unchanged");
    }
    require(tkui_wide_to_utf8(expected, bytes, sizeof(bytes)) == sizeof(text),
            "known wchar encoding");
    require(!memcmp(bytes, text, sizeof(text)), "known wchar round trip");
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        memcpy(bytes, "keep", 5);
        require(!tkui_wide_to_utf8(invalid[index], bytes, sizeof(bytes)),
                "wchar surrogate rejected");
        require(!strcmp(bytes, "keep"), "invalid wchar leaves UTF-8 intact");
    }
    if (sizeof(wchar_t) == 4)
    {
        wchar_t outside[] = { (wchar_t)0x110000, 0 };
        wchar_t pair[] = { 0xd83d, 0xde00, 0 };
        require(!tkui_wide_to_utf8(outside, bytes, sizeof(bytes)), "out-of-range wchar32 rejected");
        require(!tkui_wide_to_utf8(pair, bytes, sizeof(bytes)),
                "UTF-16 pair is not wchar32 scalars");
        outside[0] = (wchar_t)-1;
        require(!tkui_wide_to_utf8(outside, bytes, sizeof(bytes)), "negative wchar32 rejected");
    }
    require(!tkui_utf8_to_wide(NULL, output, 8), "NULL UTF-8 rejected for wchar");
    require(!tkui_wide_to_utf8(NULL, bytes, sizeof(bytes)), "NULL wchar rejected");
    require(tkui_utf8_to_wide("", output, 8) == 1 && !output[0], "empty UTF-8 to wchar");
    require(tkui_wide_to_utf8(L"", bytes, sizeof(bytes)) == 1 && !bytes[0], "empty wchar to UTF-8");
}

/**
 * @brief Runs portable UTF-8, UTF-16, and platform wchar_t checks.
 * @return 0 for all tests successful; 1 for contract breach.
 */
int main(void)
{
    int order = 17;
    test_round_trip();
    test_boundaries();
    test_invalid();
    test_small_buffers();
    test_platform_wide();
    require(!tkui_utf8_compare_folded(NULL, "", &order) &&
                !tkui_utf8_compare_folded("", "\xff", &order) && order == 17,
            "folded comparison rejects invalid input without changing the order");
    require(tkui_utf8_compare_folded("ЯБЛОКО 🚀", "яблоко 🚀", &order) && order == 0,
            "folded comparison handles Cyrillic independently of the current locale");
    require(tkui_utf8_compare_folded("A", "ab", &order) && order == -1,
            "a folded prefix sorts before the longer string");
    require(tkui_unicode_is_default_ignorable(0x200d), "ZWJ is default-ignorable");
    require(tkui_unicode_is_default_ignorable(0xfe0f), "variation selector is default-ignorable");
    require(!tkui_unicode_is_default_ignorable(0x600), "Arabic number sign is visible Format");
    require(!tkui_unicode_is_default_ignorable(0x41), "Latin letter is visible");
    require(!tkui_unicode_is_default_ignorable(0xd800), "surrogate is not a scalar");
    require(!tkui_unicode_is_default_ignorable(0x110000), "out-of-range scalar rejected");
    return failures ? 1 : 0;
}
