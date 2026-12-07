/**
 * @file tkui_unicode.c
 * @brief Strict Unicode conversion without dependence on Windows, locale and CRT.
 */
#include "tactik/tkui_unicode.h"

/**
 * @brief Reads one scalar UTF-8 value and moves the pointer on success.
 * @param cursor A mandatory pointer address to a non-zero byte of a string with a terminating NUL.
 * @param value A required result address; if not specified, no value is given.
 * @return 1 for success; 0 for interrupted, redundant or inadmissible sequence.
 */
static int unicode_read_utf8(const unsigned char **cursor, uint32_t *value)
{
    const unsigned char *position = *cursor;
    uint32_t minimum;
    unsigned count;
    unsigned index;
    unsigned first = *position++;

    if (first < 0x80)
    {
        *value = first;
        *cursor = position;
        return 1;
    }
    if (first >= 0xc2 && first <= 0xdf)
    {
        *value = first & 0x1f;
        minimum = 0x80;
        count = 1;
    }
    else if (first >= 0xe0 && first <= 0xef)
    {
        *value = first & 0x0f;
        minimum = 0x800;
        count = 2;
    }
    else if (first >= 0xf0 && first <= 0xf4)
    {
        *value = first & 0x07;
        minimum = 0x10000;
        count = 3;
    }
    else
    {
        return 0;
    }
    for (index = 0; index < count; ++index)
    {
        unsigned next = *position;
        /* Check every byte before moving: zero prohibits reading beyond the end of the line. */
        if ((next & 0xc0) != 0x80)
        {
            return 0;
        }
        ++position;
        *value = (*value << 6) | (next & 0x3f);
    }
    if (*value < minimum || *value > 0x10ffff || (*value >= 0xd800 && *value <= 0xdfff))
    {
        return 0;
    }
    *cursor = position;
    return 1;
}

/**
 * @brief Reads one scalar UTF-16 value, checking the surrogate pair.
 * @param cursor A mandatory pointer address to a non-zero element of a string with zero.
 * @param value A mandatory result address; ownership is not transferred.
 * @return 1 for success; 0 for odd surrogate without cursor advancement.
 */
static int unicode_read_utf16(const uint16_t **cursor, uint32_t *value)
{
    const uint16_t *position = *cursor;
    uint32_t first = *position++;

    if (first >= 0xd800 && first <= 0xdbff)
    {
        uint32_t second = *position;
        if (second < 0xdc00 || second > 0xdfff)
        {
            return 0;
        }
        ++position;
        *value = 0x10000 + ((first - 0xd800) << 10) + second - 0xdc00;
    }
    else if (first >= 0xdc00 && first <= 0xdfff)
    {
        return 0;
    }
    else
    {
        *value = first;
    }
    *cursor = position;
    return 1;
}

/**
 * @brief Returns the size of the UTF-8 record of a scalar value.
 * @param value The validated Unicode value from 0 to 0x10ffff without surrogates.
 * @return The number of bytes from 1 to 4 without a terminating NUL.
 */
static size_t unicode_utf8_size(uint32_t value)
{
    if (value < 0x80)
    {
        return 1;
    }
    if (value < 0x800)
    {
        return 2;
    }
    if (value < 0x10000)
    {
        return 3;
    }
    return 4;
}

/**
 * @brief Writes one scalar value into a pre-tested UTF-8 range.
 * @param buffer A required buffer of unicode_utf8_size(value) bytes; zero is not added.
 * @param value A validated Unicode scalar value.
 * @return The number of bytes written from 1 to 4.
 */
static size_t unicode_write_utf8(char *buffer, uint32_t value)
{
    size_t count = unicode_utf8_size(value);
    size_t index;
    static const unsigned prefixes[] = { 0, 0, 0xc0, 0xe0, 0xf0 };

    if (count == 1)
    {
        buffer[0] = (char)value;
        return 1;
    }
    for (index = count - 1; index > 0; --index)
    {
        buffer[index] = (char)(0x80 | (value & 0x3f));
        value >>= 6;
    }
    buffer[0] = (char)(prefixes[count] | value);
    return count;
}

/**
 * @brief Checks all scalar values of the UTF-8 string without allocating memory.
 * @param text Borrowing string with zero; NULL returns an error.
 * @return 1 if encoding is correct; otherwise 0.
 */
int tkui_utf8_validate(const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;
    uint32_t value;

    if (!text)
    {
        return 0;
    }
    while (*cursor)
    {
        if (!unicode_read_utf8(&cursor, &value))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Checks UTF-8, calculates the capacity, and writes UTF-16 atomically.
 * @param text Borrowing UTF-8 string with zero; NULL is not allowed.
 * @param buffer Output non-intersecting buffer; NULL requests size.
 * @param capacity The number of available uint16_t with a place for zero.
 * @return Required capacity with zero or 0 on error; small buffer is not changed.
 */
size_t tkui_utf8_to_utf16(const char *text, uint16_t *buffer, size_t capacity)
{
    const unsigned char *cursor = (const unsigned char *)text;
    size_t required = 1;
    size_t position = 0;
    uint32_t value;

    if (!text)
    {
        return 0;
    }
    while (*cursor)
    {
        size_t count;
        if (!unicode_read_utf8(&cursor, &value))
        {
            return 0;
        }
        count = value >= 0x10000 ? 2 : 1;
        if (required > SIZE_MAX - count)
        {
            return 0;
        }
        required += count;
    }
    if (!buffer || capacity < required)
    {
        return required;
    }
    /* The second pass writes only after full verification of the input and the size of the destination. */
    cursor = (const unsigned char *)text;
    while (*cursor)
    {
        if (!unicode_read_utf8(&cursor, &value))
        {
            return 0;
        }
        if (value >= 0x10000)
        {
            value -= 0x10000;
            buffer[position++] = (uint16_t)(0xd800 + (value >> 10));
            buffer[position++] = (uint16_t)(0xdc00 + (value & 0x3ff));
        }
        else
        {
            buffer[position++] = (uint16_t)value;
        }
    }
    buffer[position] = 0;
    return required;
}

/**
 * @brief Checks UTF-16, calculates the capacity, and writes UTF-8 atomically.
 * @param text Borrowing UTF-16 string with zero; NULL is not allowed.
 * @param buffer Output non-intersecting buffer; NULL requests size.
 * @param capacity The number of available bytes with a zero space.
 * @return Required capacity with zero or 0 on error; small buffer is not changed.
 */
size_t tkui_utf16_to_utf8(const uint16_t *text, char *buffer, size_t capacity)
{
    const uint16_t *cursor = text;
    size_t required = 1;
    size_t position = 0;
    uint32_t value;

    if (!text)
    {
        return 0;
    }
    while (*cursor)
    {
        size_t count;
        if (!unicode_read_utf16(&cursor, &value))
        {
            return 0;
        }
        count = unicode_utf8_size(value);
        if (required > SIZE_MAX - count)
        {
            return 0;
        }
        required += count;
    }
    if (!buffer || capacity < required)
    {
        return required;
    }
    cursor = text;
    while (*cursor)
    {
        if (!unicode_read_utf16(&cursor, &value))
        {
            return 0;
        }
        position += unicode_write_utf8(buffer + position, value);
    }
    buffer[position] = '\0';
    return required;
}

/**
 * @brief Reads one scalar of the platform string wchar_t without giving pointer types.
 * @param cursor The address of the borrowed pointer to a non-null element; not NULL.
 * @param value Required output scalar; not specified in case of error.
 * @return 1 for success with cursor advancement, 0 for surrogate/invalid scalar.
 */
static int unicode_read_wide(const wchar_t **cursor, uint32_t *value)
{
    const wchar_t *position = *cursor;
    uint32_t first = (uint32_t)*position++;
    if (sizeof(wchar_t) == 2 && first >= 0xd800 && first <= 0xdbff)
    {
        uint32_t second = (uint32_t)*position;
        if (second < 0xdc00 || second > 0xdfff)
        {
            return 0;
        }
        ++position;
        *value = 0x10000 + ((first - 0xd800) << 10) + second - 0xdc00;
    }
    else if (first > 0x10ffff || (first >= 0xd800 && first <= 0xdfff))
    {
        return 0;
    }
    else
    {
        *value = first;
    }
    *cursor = position;
    return 1;
}

/**
 * @brief Strictly converts UTF-8 to UTF-16 or scalars according to sizeof(wchar_t).
 * @param text Borrowed UTF-8 with zero; not NULL.
 * @param buffer Non-intersecting output or NULL for counting.
 * @param capacity Capacity wchar_t with zero; ignored with NULL.
 * @return Required capacity is either 0 on error; incorrect input/small buffer does not change the assignment.
 */
size_t tkui_utf8_to_wide(const char *text, wchar_t *buffer, size_t capacity)
{
    const unsigned char *cursor = (const unsigned char *)text;
    size_t required = 1, position = 0;
    uint32_t value;
    if (!text || (sizeof(wchar_t) != 2 && sizeof(wchar_t) != 4))
    {
        return 0;
    }
    while (*cursor)
    {
        size_t count;
        if (!unicode_read_utf8(&cursor, &value))
        {
            return 0;
        }
        count = sizeof(wchar_t) == 2 && value >= 0x10000 ? 2 : 1;
        if (required > SIZE_MAX - count)
        {
            return 0;
        }
        required += count;
    }
    if (!buffer || capacity < required)
    {
        return required;
    }
    /* Full check precedes writing; output does not intersect with the source string. */
    cursor = (const unsigned char *)text;
    while (*cursor)
    {
        if (!unicode_read_utf8(&cursor, &value))
        {
            return 0;
        }
        if (sizeof(wchar_t) == 2 && value >= 0x10000)
        {
            value -= 0x10000;
            buffer[position] = (wchar_t)(0xd800 + (value >> 10));
            ++position;
            buffer[position] = (wchar_t)(0xdc00 + (value & 0x3ff));
            ++position;
        }
        else
        {
            buffer[position] = (wchar_t)value;
            ++position;
        }
    }
    buffer[position] = 0;
    return required;
}

/**
 * @brief Strictly converts platform wchar_t to UTF-8 without allocating and locale.
 * @param text Borrowing UTF-16 string with wchar_t=2 or scalars with wchar_t=4; not NULL.
 * @param buffer Non-intersecting output or NULL for counting.
 * @param capacity Byte capacity with zero; ignored with NULL.
 * @return Required capacity is either 0 on error; incorrect input/small buffer does not change the assignment.
 */
size_t tkui_wide_to_utf8(const wchar_t *text, char *buffer, size_t capacity)
{
    const wchar_t *cursor = text;
    size_t required = 1, position = 0;
    uint32_t value;
    if (!text || (sizeof(wchar_t) != 2 && sizeof(wchar_t) != 4))
    {
        return 0;
    }
    while (*cursor)
    {
        size_t count;
        if (!unicode_read_wide(&cursor, &value))
        {
            return 0;
        }
        count = unicode_utf8_size(value);
        if (required > SIZE_MAX - count)
        {
            return 0;
        }
        required += count;
    }
    if (!buffer || capacity < required)
    {
        return required;
    }
    cursor = text;
    while (*cursor)
    {
        if (!unicode_read_wide(&cursor, &value))
        {
            return 0;
        }
        position += unicode_write_utf8(buffer + position, value);
    }
    buffer[position] = 0;
    return required;
}
