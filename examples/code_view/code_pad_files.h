/** @file code_pad_files.h @brief Strict encoding and secure writing of editor files. */
#ifndef TACTIK_CODE_PAD_FILES_H
#define TACTIK_CODE_PAD_FILES_H
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#endif

/** @brief Supported formats on disk; inside the document always UTF-8 without BOM. */
typedef enum pad_encoding
{
    PAD_UTF8,
    PAD_UTF8_BOM,
    PAD_UTF16_LE,
    PAD_UTF16_BE
} pad_encoding;

/** @brief Restrict synchronous opening to avoid blocking the UI with unrestricted file. */
#define PAD_FILE_LIMIT (64u * 1024u * 1024u)

/**
 * @brief Creates a copy of the string.
 * @param text A borrowed string with zero, not NULL.
 * @return A custom copy for tkui_free or NULL on memory failure.
 */
static char *pad_copy(const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = (char *)tkui_alloc(size);
    if (copy)
    {
        memcpy(copy, text, size);
    }
    return copy;
}

#ifdef _WIN32
/**
 * @brief Converts the strict path to UTF-8 for Windows 7 without dependence on the ANSI code page.
 * @param path Borrowed UTF-8 with zero, not NULL.
 * @return Custom string for tkui_free or NULL on format/memory error.
 */
static wchar_t *pad_wide(const char *path)
{
    size_t size = tkui_utf8_to_wide(path, NULL, 0);
    wchar_t *wide = size && size <= SIZE_MAX / sizeof(*wide)
                        ? (wchar_t *)tkui_alloc(size * sizeof(*wide))
                        : NULL;
    if (wide)
    {
        tkui_utf8_to_wide(path, wide, size);
    }
    return wide;
}
#endif

/**
 * @brief Returns the path to the absolute name in Windows without requiring the file to exist.
 * @param path A borrowed non-empty UTF-8 path, not NULL.
 * @return Custom string for tkui_free or NULL on error.
 */
static char *pad_path(const char *path)
{
#ifdef _WIN32
    wchar_t *wide = pad_wide(path);
    wchar_t *full = NULL;
    char *result = NULL;
    DWORD size = wide ? GetFullPathNameW(wide, 0, NULL, NULL) : 0;
    DWORD copied;
    /* Check the size of the allocation and on x86, where the number of bytes may not fit. */
    if (size && SIZE_MAX / (size_t)size >= sizeof(*full))
    {
        full = (wchar_t *)tkui_alloc((size_t)size * sizeof(*full));
    }
    copied = full ? GetFullPathNameW(wide, size, full, NULL) : 0;
    if (copied && copied < size)
    {
        size_t bytes = tkui_wide_to_utf8(full, NULL, 0);
        result = bytes ? (char *)tkui_alloc(bytes) : NULL;
        if (result)
        {
            tkui_wide_to_utf8(full, result, bytes);
        }
    }
    tkui_free(full);
    tkui_free(wide);
    return result;
#else
    return pad_copy(path);
#endif
}

/**
 * @brief Compares normalized paths with the registry rules of the current platform.
 * @param a Borrowed UTF-8 path, not NULL.
 * @param b Borrowed UTF-8 path, not NULL.
 * @return 1 for identical names, otherwise 0; memory error is considered a mismatch.
 */
static int pad_same_path(const char *a, const char *b)
{
#ifdef _WIN32
    wchar_t *left = pad_wide(a), *right = pad_wide(b);
    int same = left && right && CompareStringOrdinal(left, -1, right, -1, TRUE) == CSTR_EQUAL;
    tkui_free(left);
    tkui_free(right);
    return same;
#else
    return strcmp(a, b) == 0;
#endif
}

/**
 * @brief Converts the bytes of the file into a document, rejecting binary zeros and corrupted Unicode.
 * @param bytes Borrowing bytes, not NULL, including an empty file.
 * @param size Size without a terminating NUL in bytes, not greater than PAD_FILE_LIMIT.
 * @param encoding Mandatory output of detected encoding, saved in case of error.
 * @return Custom UTF-8 for tkui_free or NULL on format/memory error.
 */
static char *pad_decode(const unsigned char *bytes, size_t size, pad_encoding *encoding)
{
    size_t skip = 0, i;
    pad_encoding format = PAD_UTF8;
    char *text = NULL;
    if (size >= 2 && ((bytes[0] == 255 && bytes[1] == 254) || (bytes[0] == 254 && bytes[1] == 255)))
    {
        size_t count = (size - 2) / 2, required;
        uint16_t *wide;
        if (size % 2)
        {
            return NULL;
        }
        format = bytes[0] == 255 ? PAD_UTF16_LE : PAD_UTF16_BE;
        wide = (uint16_t *)tkui_alloc((count + 1) * sizeof(*wide));
        if (!wide)
        {
            return NULL;
        }
        for (i = 0; i < count; ++i)
        {
            unsigned a = bytes[2 + i * 2], b = bytes[3 + i * 2];
            wide[i] = (uint16_t)(format == PAD_UTF16_LE ? a | (b << 8) : (a << 8) | b);
            if (!wide[i])
            {
                tkui_free(wide);
                return NULL;
            }
        }
        wide[count] = 0;
        required = tkui_utf16_to_utf8(wide, NULL, 0);
        text = required ? (char *)tkui_alloc(required) : NULL;
        if (text)
        {
            tkui_utf16_to_utf8(wide, text, required);
        }
        tkui_free(wide);
    }
    else
    {
        if (size >= 3 && !memcmp(bytes, "\xef\xbb\xbf", 3))
        {
            skip = 3;
            format = PAD_UTF8_BOM;
        }
        if (memchr(bytes + skip, 0, size - skip))
        {
            return NULL;
        }
        text = (char *)tkui_alloc(size - skip + 1);
        if (text)
        {
            memcpy(text, bytes + skip, size - skip);
            text[size - skip] = 0;
            if (!tkui_utf8_validate(text))
            {
                tkui_free(text);
                return NULL;
            }
        }
    }
    if (text)
    {
        *encoding = format;
    }
    return text;
}

/**
 * @brief Encodes a snapshot of the document for writing without changing the editor text.
 * @param text Borrowing strict UTF-8 with zero, not NULL.
 * @param encoding The format is PAD_UTF8..PAD_UTF16_BE.
 * @param size Mandatory output of the number of bytes without a terminating NUL, saved on failure.
 * @return Custom bytes for tkui_free or NULL on failure/invalid Unicode.
 */
static unsigned char *pad_encode(const char *text, pad_encoding encoding, size_t *size)
{
    size_t length = strlen(text), i, count;
    unsigned char *bytes;
    uint16_t *wide;
    if (length > PAD_FILE_LIMIT || encoding < PAD_UTF8 || encoding > PAD_UTF16_BE)
    {
        return NULL;
    }
    if (encoding <= PAD_UTF8_BOM)
    {
        size_t prefix = encoding == PAD_UTF8_BOM ? 3 : 0;
        if (length + prefix > PAD_FILE_LIMIT)
        {
            return NULL;
        }
        bytes = (unsigned char *)tkui_alloc(length + prefix + 1);
        if (bytes)
        {
            memcpy(bytes, "\xef\xbb\xbf", prefix);
            memcpy(bytes + prefix, text, length);
            *size = length + prefix;
        }
        return bytes;
    }
    count = tkui_utf8_to_utf16(text, NULL, 0);
    if (count > PAD_FILE_LIMIT / 2)
    {
        return NULL;
    }
    wide = count ? (uint16_t *)tkui_alloc(count * sizeof(*wide)) : NULL;
    bytes = wide ? (unsigned char *)tkui_alloc(count * 2) : NULL;
    if (!bytes)
    {
        tkui_free(wide);
        return NULL;
    }
    tkui_utf8_to_utf16(text, wide, count);
    bytes[0] = encoding == PAD_UTF16_LE ? 255 : 254;
    bytes[1] = encoding == PAD_UTF16_LE ? 254 : 255;
    for (i = 0; i + 1 < count; ++i)
    {
        bytes[2 + i * 2] = (unsigned char)(encoding == PAD_UTF16_LE ? wide[i] : wide[i] >> 8);
        bytes[3 + i * 2] = (unsigned char)(encoding == PAD_UTF16_LE ? wide[i] >> 8 : wide[i]);
    }
    tkui_free(wide);
    *size = count * 2;
    return bytes;
}

/**
 * @brief Reads a restricted file by UTF-8 path with full read and close checks.
 * @param path Borrowed path, not NULL.
 * @param size Mandatory size output; saved on error.
 * @return The own bytes for tkui_free or NULL on IO/memory/limit error.
 */
static unsigned char *pad_read(const char *path, size_t *size)
{
    FILE *file = NULL;
    long length;
    unsigned char *bytes;
    int failed;
#ifdef _WIN32
    wchar_t *wide = pad_wide(path);
    if (wide)
    {
        _wfopen_s(&file, wide, L"rb");
    }
    tkui_free(wide);
#else
    file = fopen(path, "rb");
#endif
    if (!file)
    {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) || (length = ftell(file)) < 0 ||
        (unsigned long)length > PAD_FILE_LIMIT || fseek(file, 0, SEEK_SET))
    {
        fclose(file);
        return NULL;
    }
    bytes = (unsigned char *)tkui_alloc((size_t)length + 1);
    failed = !bytes || fread(bytes, 1, (size_t)length, file) != (size_t)length || ferror(file);
    if (fclose(file))
    {
        failed = 1;
    }
    if (failed)
    {
        tkui_free(bytes);
        return NULL;
    }
    *size = (size_t)length;
    return bytes;
}

/**
 * @brief Checks the existence of the assignment to confirm Save As.
 * @param path Borrowed UTF-8 path, not NULL.
 * @return 1 for existing file/directory, otherwise 0.
 */
static int pad_exists(const char *path)
{
#ifdef _WIN32
    wchar_t *wide = pad_wide(path);
    int exists = wide && GetFileAttributesW(wide) != INVALID_FILE_ATTRIBUTES;
    tkui_free(wide);
    return exists;
#else
    struct stat information;
    return stat(path, &information) == 0;
#endif
}

/**
 * @brief Writes to the adjacent unique temporary file and overrides the assignment after flush.
 * @param path Borrowed UTF-8 destination path, not NULL; overwrite existing file.
 * @param bytes Borrowing bytes before returning, not NULL.
 * @param size The number of bytes not exceeding PAD_FILE_LIMIT with BOM.
 * @return 1 for complete replacement, 0 for failure; temporary file is deleted on failure.
 *     Windows tries to restore the previous name on partial ReplaceFile failure; if reversal is
 *     not possible, the original data remains in the neighboring .tmp.bak.
 */
static int pad_write(const char *path, const unsigned char *bytes, size_t size)
{
    static unsigned serial;
    unsigned attempt;
    int success = 0;
#ifdef _WIN32
    wchar_t *wide = pad_wide(path);
    size_t length = wide ? wcslen(wide) : 0;
    wchar_t *temporary = wide ? (wchar_t *)tkui_alloc((length + 64) * sizeof(*temporary)) : NULL;
    wchar_t *backup = wide ? (wchar_t *)tkui_alloc((length + 80) * sizeof(*backup)) : NULL;
    HANDLE file = INVALID_HANDLE_VALUE;
    if (!temporary || !backup)
    {
        tkui_free(temporary);
        tkui_free(backup);
        tkui_free(wide);
        return 0;
    }
    for (attempt = 0; attempt < 64; ++attempt)
    {
        swprintf(temporary,
                 length + 64,
                 L"%ls.tactik-%lu-%u.tmp",
                 wide,
                 (unsigned long)GetCurrentProcessId(),
                 ++serial);
        file =
            CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE || GetLastError() != ERROR_FILE_EXISTS)
        {
            break;
        }
    }
    if (file != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        success = size <= MAXDWORD && WriteFile(file, bytes, (DWORD)size, &written, NULL) &&
                  written == size && FlushFileBuffers(file);
        if (!CloseHandle(file))
        {
            success = 0;
        }
        if (success)
        {
            swprintf(backup, length + 80, L"%ls.bak", temporary);
            success = GetFileAttributesW(backup) == INVALID_FILE_ATTRIBUTES &&
                      GetLastError() == ERROR_FILE_NOT_FOUND;
            if (success)
            {
                DWORD error;
                /* Backup is needed when ReplaceFile fails partially, which may already remove the old name. */
                success = ReplaceFileW(wide, temporary, backup, 0, NULL, NULL) != 0;
                error = success ? ERROR_SUCCESS : GetLastError();
                if (!success && error == ERROR_FILE_NOT_FOUND)
                {
                    success = MoveFileExW(temporary, wide, MOVEFILE_WRITE_THROUGH) != 0;
                }
                if (success)
                {
                    DeleteFileW(backup);
                }
                else if (GetFileAttributesW(wide) == INVALID_FILE_ATTRIBUTES &&
                         GetLastError() == ERROR_FILE_NOT_FOUND)
                {
                    /* Do not overwrite the competitively created path; a failed rollback leaves a backup. */
                    MoveFileExW(backup, wide, MOVEFILE_WRITE_THROUGH);
                }
            }
        }
        if (!success)
        {
            DeleteFileW(temporary);
        }
    }
    tkui_free(temporary);
    tkui_free(backup);
    tkui_free(wide);
#else
    size_t length = strlen(path);
    char *temporary = (char *)tkui_alloc(length + 64);
    int file = -1;
    if (!temporary)
    {
        return 0;
    }
    for (attempt = 0; attempt < 64; ++attempt)
    {
        snprintf(temporary,
                 length + 64,
                 "%s.tactik-%lu-%u.tmp",
                 path,
                 (unsigned long)getpid(),
                 ++serial);
        file = open(temporary, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (file >= 0)
        {
            break;
        }
    }
    if (file >= 0)
    {
        struct stat original;
        size_t offset = 0;
        if (stat(path, &original) == 0)
        {
            chmod(temporary, original.st_mode & 0777);
        }
        while (offset < size)
        {
            ssize_t written = write(file, bytes + offset, size - offset);
            if (written <= 0)
            {
                break;
            }
            offset += (size_t)written;
        }
        success = offset == size && fsync(file) == 0;
        if (close(file))
        {
            success = 0;
        }
        success = success && rename(temporary, path) == 0;
        if (!success)
        {
            unlink(temporary);
        }
    }
    tkui_free(temporary);
#endif
    return success;
}
#endif
