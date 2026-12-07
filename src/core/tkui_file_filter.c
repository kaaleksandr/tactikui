/** @file tkui_file_filter.c @brief File masks without implicit overriding of unsupported templates. */
#include "tkui_file_filter.h"
#include "tactik/tkui_unicode.h"
#include <string.h>

/**
 * @brief Checks the extension character against the ASCII rules of SDL without dependence on locale.
 * @param value One byte of extension.
 * @return A non-zero value for ASCII letter/number, period, dash, or underscore.
 */
static int filter_extension_byte(unsigned char value)
{
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
           (value >= '0' && value <= '9') || value == '.' || value == '-' || value == '_';
}

/**
 * @brief Checks the entire template before allocation and prepares an independent list of extensions.
 * @param pattern A non-empty list of masks in strict UTF-8; not NULL.
 * @param result Mandatory exit of new possession, retained in case of error.
 * @return OK, ARGUMENT, UNSUPPORTED or MEMORY; the caller releases the result via tkui_free.
 */
tkui_status tkui_file_filter_extensions(const char *pattern, char **result)
{
    const char *cursor, *end;
    char *copy, *output;
    int all_files = 0, unsupported = 0;
    if (!result || !tkui_utf8_validate(pattern) || !pattern[0])
    {
        return TKUI_ERROR_ARGUMENT;
    }
    cursor = pattern;
    for (;;)
    {
        size_t length;
        end = strchr(cursor, ';');
        length = end ? (size_t)(end - cursor) : strlen(cursor);
        if (!length)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if ((length == 1 && cursor[0] == '*') || (length == 3 && !memcmp(cursor, "*.*", 3)))
        {
            all_files = 1;
        }
        else if (length > 2 && cursor[0] == '*' && cursor[1] == '.')
        {
            size_t index;
            for (index = 2; index < length; ++index)
            {
                if (!filter_extension_byte((unsigned char)cursor[index]))
                {
                    unsupported = 1;
                }
            }
        }
        else
        {
            unsupported = 1;
        }
        if (!end)
        {
            break;
        }
        cursor = end + 1;
    }
    /* All files absorb the remaining valid masks, but not empty parts/invalid UTF-8. */
    if (unsupported && !all_files)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    copy = (char *)tkui_alloc(all_files ? 2 : strlen(pattern) + 1);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (all_files)
    {
        memcpy(copy, "*", 2);
    }
    else
    {
        cursor = pattern;
        output = copy;
        for (;;)
        {
            size_t length;
            end = strchr(cursor, ';');
            length = end ? (size_t)(end - cursor) : strlen(cursor);
            memcpy(output, cursor + 2, length - 2);
            output += length - 2;
            if (!end)
            {
                *output = 0;
                break;
            }
            *output++ = ';';
            cursor = end + 1;
        }
    }
    *result = copy;
    return TKUI_OK;
}
