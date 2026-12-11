/** @file tkui_sdl_system.c @brief Implement desktop services for the SDL backend. */
#define SDL_MAIN_HANDLED
#include "tkui_sdl.h"
#include "tactik/tkui_system.h"
#include "tactik/tkui_unicode.h"
#include <tactik/core/tkui_file.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Call the supplied entry point with platform UTF-8 arguments.
 * @param argc Native argument count.
 * @param argv Borrowed native argument vector.
 * @param entry Required callback that borrows the converted arguments.
 * @return Callback or startup exit code.
 */
int tkui_run_main_utf8(int argc, char **argv, tkui_utf8_main entry)
{
    return entry ? SDL_RunApp(argc, argv, entry, NULL) : 1;
}

/**
 * @brief Borrow a validated UTF-8 process environment value.
 * @param name Borrowed UTF-8 variable name.
 * @return Borrowed value or NULL for invalid input, encoding or a missing variable.
 */
const char *tkui_environment_utf8(const char *name)
{
    const char *value;
    if (!name || !*name || !tkui_utf8_validate(name))
    {
        return NULL;
    }
    value = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), name);
    return value && tkui_utf8_validate(value) ? value : NULL;
}

/**
 * @brief Copy the absolute working directory into library-owned storage.
 * @return UTF-8 directory string for tkui_free or NULL on failure.
 */
char *tkui_working_directory_utf8(void)
{
    char *directory = SDL_GetCurrentDirectory();
    char *copy = NULL;
    if (directory && tkui_utf8_validate(directory))
    {
        size_t bytes = strlen(directory) + 1;
        copy = (char *)tkui_alloc(bytes);
        if (copy)
        {
            memcpy(copy, directory, bytes);
        }
    }
    SDL_free(directory);
    return copy;
}

/**
 * @brief Submit a URL to the desktop.
 * @param url Borrowed non-empty UTF-8 URL.
 * @return OK, ARGUMENT for invalid input or PLATFORM on failure.
 */
tkui_status tkui_open_url_utf8(const char *url)
{
    if (!url || !*url || !tkui_utf8_validate(url))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return SDL_OpenURL(url) ? TKUI_OK : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Set text on the native clipboard from the UI thread.
 * @param text Borrowed UTF-8 text, including an empty string to clear it.
 * @return OK, ARGUMENT, THREAD or PLATFORM on failure.
 */
tkui_status tkui_clipboard_set_text_utf8(const char *text)
{
    switch (tkui_sdl_clipboard_set(text))
    {
        case TKUI_SDL_OK:
            return TKUI_OK;
        case TKUI_SDL_ARGUMENT:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_SDL_THREAD:
            return TKUI_ERROR_THREAD;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Compare UTF-8 strings using Unicode case folding.
 * @param left Non-null borrowed UTF-8 string.
 * @param right Non-null borrowed UTF-8 string.
 * @param bytes Maximum bytes of each input.
 * @return Negative, zero or positive according to order.
 */
int tkui_utf8_case_compare_n(const char *left, const char *right, size_t bytes)
{
    return SDL_strncasecmp(left, right, bytes);
}

/**
 * @brief Find a case-folded substring in UTF-8 text.
 * @param text Non-null borrowed UTF-8 string to search.
 * @param query Non-null borrowed UTF-8 substring.
 * @return A borrowed match within text, or NULL if absent.
 */
const char *tkui_utf8_case_find(const char *text, const char *query)
{
    return SDL_strcasestr(text, query);
}

/**
 * @brief Query whether an entry exists on a UTF-8 path.
 * @param path Borrowed UTF-8 path or NULL.
 * @return Nonzero for an accessible entry, zero on failure.
 */
int tkui_path_exists_utf8(const char *path)
{
    return path && *path && tkui_utf8_validate(path) && SDL_GetPathInfo(path, NULL);
}

/**
 * @brief Load a bounded non-empty file on a UTF-8 path.
 * @param path Borrowed non-empty UTF-8 path.
 * @param limit Maximum file size in bytes.
 * @param data Required output for an allocated buffer for tkui_free.
 * @param bytes Required output for its size in bytes.
 * @return OK, ARGUMENT, IO, FORMAT or MEMORY. Outputs are assigned only on success.
 */
tkui_status tkui_file_read_utf8(const char *path, size_t limit, unsigned char **data, size_t *bytes)
{
    return tkui_core_read_file_utf8(path, limit, data, bytes);
}

/**
 * @brief Open a temporary file exclusively through the native CRT.
 * @param path Borrowed, valid UTF-8 temporary path.
 * @param file Required stream output, owned by the caller on success.
 * @param occupied Required output, set to one if a file already occupies the name.
 * @return OK, IO or MEMORY.
 */
static tkui_status open_temporary_file(const char *path, FILE **file, int *occupied)
{
    int error;
#ifdef _WIN32
    size_t units = tkui_utf8_to_wide(path, NULL, 0);
    wchar_t *wide = NULL;
    if (units && units <= SIZE_MAX / sizeof(*wide))
    {
        wide = (wchar_t *)tkui_alloc(units * sizeof(*wide));
    }
    if (!wide)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_utf8_to_wide(path, wide, units);
    error = _wfopen_s(file, wide, L"wbx");
    tkui_free(wide);
#else
    *file = fopen(path, "wbx");
    error = *file ? 0 : errno;
#endif
    *occupied = error == EEXIST;
    return error ? TKUI_ERROR_IO : TKUI_OK;
}

/**
 * @brief Replace the destination using an exclusively created sibling file.
 * @param path Borrowed non-empty UTF-8 destination.
 * @param data Borrowed byte buffer or NULL for a zero-byte write.
 * @param bytes Length of the buffer in bytes.
 * @return OK, ARGUMENT, IO or MEMORY. The old file survives a failed write or rename.
 */
tkui_status tkui_file_replace_utf8(const char *path, const void *data, size_t bytes)
{
    const size_t suffix_capacity = 48;
    size_t length;
    char *temporary;
    unsigned long long nonce;
    tkui_status status = TKUI_ERROR_IO;
    if (!path || !*path || !tkui_utf8_validate(path) || (!data && bytes))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    length = strlen(path);
    if (length > SIZE_MAX - suffix_capacity)
    {
        return TKUI_ERROR_MEMORY;
    }
    temporary = (char *)tkui_alloc(length + suffix_capacity);
    if (!temporary)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(temporary, path, length);
    nonce = (unsigned long long)SDL_GetPerformanceCounter();
    for (unsigned attempt = 0; attempt < 64; ++attempt)
    {
        int occupied = 0;
        int complete;
        FILE *file = NULL;
        snprintf(temporary + length, suffix_capacity, ".%llu-%u.tmp", nonce, attempt);
        status = open_temporary_file(temporary, &file, &occupied);
        if (occupied)
        {
            continue;
        }
        if (status != TKUI_OK)
        {
            break;
        }
        complete = !bytes || fwrite(data, 1, bytes, file) == bytes;
        if (fclose(file) != 0 || !complete || !SDL_RenamePath(temporary, path))
        {
            SDL_RemovePath(temporary);
            status = TKUI_ERROR_IO;
        }
        break;
    }
    tkui_free(temporary);
    return status;
}
