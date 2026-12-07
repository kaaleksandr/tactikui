/** @file tkui_file.c @brief Single atomic CRT read for images and portable services. */
#include "tkui_file.h"
#include <tactik/tkui_unicode.h>
#include <stdint.h>
#include <stdio.h>

/**
 * @brief Reads the open file with a size check before extracting, then closes the thread.
 * @param file Ownership of the open binary CRT stream to be transferred; not NULL.
 * @param limit Maximum number of bytes; 0 is acceptable and always returns FORMAT.
 * @param data Required custom buffer output for tkui_free, changes only when OK.
 * @param bytes Mandatory output size in bytes, changes only when OK.
 * @return OK or IO/FORMAT/MEMORY; any failure frees the stream and the temporary buffer.
 */
static tkui_status file_read(FILE *file, size_t limit, unsigned char **data, size_t *bytes)
{
    int64_t length;
    unsigned char *buffer;
#ifdef _WIN32
    if (_fseeki64(file, 0, SEEK_END) || (length = _ftelli64(file)) < 0 ||
        _fseeki64(file, 0, SEEK_SET))
#else
    if (fseek(file, 0, SEEK_END) || (length = ftell(file)) < 0 || fseek(file, 0, SEEK_SET))
#endif
    {
        fclose(file);
        return TKUI_ERROR_IO;
    }
    if (!length || (uint64_t)length > limit)
    {
        fclose(file);
        return TKUI_ERROR_FORMAT;
    }
    buffer = (unsigned char *)tkui_alloc((size_t)length);
    if (!buffer)
    {
        fclose(file);
        return TKUI_ERROR_MEMORY;
    }
    if (fread(buffer, 1, (size_t)length, file) != (size_t)length)
    {
        tkui_free(buffer);
        fclose(file);
        return TKUI_ERROR_IO;
    }
    if (fclose(file))
    {
        tkui_free(buffer);
        return TKUI_ERROR_IO;
    }
    /* The output is published only after the file is successfully read and closed. */
    *data = buffer;
    *bytes = (size_t)length;
    return TKUI_OK;
}

/**
 * @brief Opens the UTF-8 path without dependency on the ANSI code page of Windows.
 * @param path A borrowed non-empty strict UTF-8 path; not NULL.
 * @param limit The maximum file size in bytes.
 * @param data Requires the exit of the own buffer; saved on failure.
 * @param bytes Mandatory size output; saved on failure.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY; all time strings and threads are released.
 */
tkui_status tkui_core_read_file_utf8(const char *path,
                                     size_t limit,
                                     unsigned char **data,
                                     size_t *bytes)
{
    FILE *file = NULL;
    if (!path || !*path || !data || !bytes || !tkui_utf8_validate(path))
    {
        return TKUI_ERROR_ARGUMENT;
    }
#ifdef _WIN32
    {
        size_t required = tkui_utf8_to_wide(path, NULL, 0);
        wchar_t *wide;
        if (!required || required > SIZE_MAX / sizeof(*wide))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        wide = (wchar_t *)tkui_alloc(required * sizeof(*wide));
        if (!wide)
        {
            return TKUI_ERROR_MEMORY;
        }
        tkui_utf8_to_wide(path, wide, required);
        _wfopen_s(&file, wide, L"rb");
        tkui_free(wide);
    }
#else
    file = fopen(path, "rb");
#endif
    return file ? file_read(file, limit, data, bytes) : TKUI_ERROR_IO;
}

/**
 * @brief Preserves the classic Windows path and strictly converts wchar_t scalars from Linux to UTF-8.
 * @param path Borrowed non-empty valid wchar_t path; not NULL.
 * @param limit The maximum file size in bytes.
 * @param data Requires the exit of the own buffer; saved on failure.
 * @param bytes Mandatory size output; saved on failure.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY; locale and window functions are not called.
 */
tkui_status tkui_core_read_file_wide(const wchar_t *path,
                                     size_t limit,
                                     unsigned char **data,
                                     size_t *bytes)
{
    FILE *file = NULL;
    size_t required;
    if (!path || !*path || !data || !bytes)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    required = tkui_wide_to_utf8(path, NULL, 0);
    if (!required)
    {
        return TKUI_ERROR_ARGUMENT;
    }
#ifdef _WIN32
    _wfopen_s(&file, path, L"rb");
#else
    {
        char *utf8 = (char *)tkui_alloc(required);
        if (!utf8)
        {
            return TKUI_ERROR_MEMORY;
        }
        tkui_wide_to_utf8(path, utf8, required);
        file = fopen(utf8, "rb");
        tkui_free(utf8);
    }
#endif
    return file ? file_read(file, limit, data, bytes) : TKUI_ERROR_IO;
}
