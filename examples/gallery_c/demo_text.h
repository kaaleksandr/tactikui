/** @file demo_text.h @brief Limited CRT operations for common strings of both large demos. */
#ifndef TACTIK_DEMO_TEXT_H
#define TACTIK_DEMO_TEXT_H
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "tactik/tkui_unicode.h"

/**
 * @brief Formats classic text with standard C99 specifiers without going out of buffer.
 * @param buffer Buffer is either changeable or NULL when checking for error; ownership does not change.
 * @param capacity Capacity in wchar_t with NUL, not bytes; zero prohibits writing.
 * @param format Borrowed NUL format or NULL when checking for errors; strings are specified as %ls.
 * @param ... The arguments of the standard wide printf; string and format do not overlap the buffer.
 * @return Length without NUL or -1 for invalid arguments/reject/out of space. If formatting is
 *     wrong, the active buffer is cleared; the short result is not published.
 */
static inline int demo_wide_format(wchar_t *buffer, size_t capacity, const wchar_t *format, ...)
{
    int result;
    va_list arguments;
    if (!buffer || !capacity || !format)
    {
        return -1;
    }
    va_start(arguments, format);
    result = vswprintf(buffer, capacity, format, arguments);
    va_end(arguments);
    if (result < 0 || (size_t)result >= capacity)
    {
        /* Windows/Linux CRT leaves truncated text differently; the common contract is an empty string. */
        buffer[0] = L'\0';
        return -1;
    }
    return result;
}

/**
 * @brief Copy a classic string with a constraint and a required NUL to the current buffer.
 * @param buffer The buffer is either NULL or changeable; overlapping with text is allowed.
 * @param capacity Capacity in wchar_t with NUL, not bytes; zero prohibits writing.
 * @param text Borrowing a NULL string or NULL for empty text; ownership does not change.
 * @return Number of wchar_t copied without NUL; zero for empty string/unavailable output. Long
 *     string is limited to capacity-1, like the old lstrcpynW.
 */
static inline size_t demo_wide_copy(wchar_t *buffer, size_t capacity, const wchar_t *text)
{
    size_t length = 0;
    if (!buffer || !capacity)
    {
        return 0;
    }
    if (text)
    {
        while (length < capacity - 1 && text[length])
        {
            ++length;
        }
        wmemmove(buffer, text, length);
    }
    buffer[length] = L'\0';
    return length;
}

/**
 * @brief Formats UTF-8 text without publishing a truncated multibyte string.
 * @param buffer Buffer is either changeable or NULL when checking for error; ownership does not change.
 * @param capacity Capacity in bytes with NUL; zero prohibits writing.
 * @param format Borrowing NUL format or NULL; UTF-8 strings are specified through %s.
 * @param ... The printf; arguments are valid strings in UTF-8 and do not overflow the buffer.
 * @return Length in bytes without NUL or -1 in case of error/out of space. If the buffer is
 *     short, it is cleared, so the incomplete UTF-8 string is not published.
 */
static int demo_utf8_format(char *buffer, size_t capacity, const char *format, ...)
{
    int result;
    va_list arguments;
    if (!buffer || !capacity || !format)
    {
        return -1;
    }
    va_start(arguments, format);
    result = vsnprintf(buffer, capacity, format, arguments);
    va_end(arguments);
    if (result < 0 || (size_t)result >= capacity)
    {
        /* Even a break inside an emoji becomes a correct blank string. */
        buffer[0] = '\0';
        return -1;
    }
    return result;
}

/**
 * @brief Copy a byte-limited UTF-8 string without splitting a multibyte character.
 * @param buffer A changeable array or NULL to skip a record; ownership does not change.
 * @param capacity The number of bytes available with NUL; zero prohibits writing.
 * @param text A valid UTF-8 borrowed string with NUL or NULL for an empty string. Overlapping
 *     with a buffer is allowed; a grapheme break is allowed, the scalar remains intact.
 * @return The number of bytes written without NUL or zero without buffer/capacity; incorrect UTF-8 is prohibited.
 */
static size_t demo_utf8_copy(char *buffer, size_t capacity, const char *text)
{
    size_t length, count;
    if (!buffer || !capacity)
    {
        return 0;
    }
    if (!text)
    {
        buffer[0] = '\0';
        return 0;
    }
    length = strlen(text);
    count = length < capacity ? length : capacity - 1;
    /* text[count] — the beginning of the excluded character or NUL; continuation cannot be left in the tail. */
    while (count && ((unsigned char)text[count] & 0xc0) == 0x80)
    {
        --count;
    }
    memmove(buffer, text, count);
    buffer[count] = '\0';
    return count;
}

/**
 * @brief Checks for a non-empty UTF-8 string, keeping the edit limit in UTF-16 units.
 * @param text Borrowing text with NUL; NULL, empty string, and invalid UTF-8 are rejected.
 * @param maximum_units The maximum number of UTF-16 code units without NUL; zero prohibits any text.
 * @return Unit for allowed length, otherwise zero; memory and locale are not used.
 */
static int demo_utf8_text_fits(const char *text, size_t maximum_units)
{
    size_t required = tkui_utf8_to_utf16(text, NULL, 0);
    return required > 1 && required - 1 <= maximum_units;
}

#ifdef TACTIK_EXAMPLE_SMOKE
/**
 * @brief Reads the request to close the test build automatically via CRT without OS types.
 * @return Non-zero value for non-empty TACTIK_DEMO_SMOKE; environment does not change.
 */
static int demo_smoke_requested(void)
{
#ifdef _MSC_VER
    size_t required = 0;
    /* The size request does not copy the environment and is independent of the length of the test value. */
    return !getenv_s(&required, NULL, 0, "TACTIK_DEMO_SMOKE") && required > 1;
#else
    const char *value = getenv("TACTIK_DEMO_SMOKE");
    return value && *value;
#endif
}
#endif
#endif
