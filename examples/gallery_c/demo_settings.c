/** @file demo_settings.c @brief Demo settings with UTF-8 paths and atomic file replacement. */
#include "demo_settings.h"
#include "tactik/tkui_unicode.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

/** @brief The version tag and the order of the fields are independent of the platform sizeof(enum) and endian. */
static const unsigned char settings_magic[8] = { 'T', 'U', 'I', 'D', 'E', 'M', 'O', '1' };

/**
 * @brief Copy the CRT variable to UTF-8, keeping the Unicode path of Windows.
 * @param name Borrowed ASCII name without zero inside; not NULL.
 * @return Custom string for tkui_free or NULL if missing/error/empty.
 */
static char *settings_environment(const char *name)
{
    char *result;
    size_t size;
#ifdef _WIN32
    wchar_t wide_name[64];
    wchar_t *value = NULL;
    size_t wide_size;
    if (!tkui_utf8_to_wide(name, wide_name, sizeof(wide_name) / sizeof(wide_name[0])))
    {
        return NULL;
    }
    if (_wdupenv_s(&value, &wide_size, wide_name) || !value || !*value)
    {
        free(value);
        return NULL;
    }
    size = tkui_wide_to_utf8(value, NULL, 0);
#else
    const char *value = getenv(name);
    if (!value || !*value || !tkui_utf8_validate(value))
    {
        return NULL;
    }
    size = strlen(value) + 1;
#endif
    if (!size)
    {
#ifdef _WIN32
        free(value);
#endif
        return NULL;
    }
    result = (char *)tkui_alloc(size);
    if (result)
    {
#ifdef _WIN32
        tkui_wide_to_utf8(value, result, size);
#else
        memcpy(result, value, size);
#endif
    }
#ifdef _WIN32
    free(value);
#endif
    return result;
}

/**
 * @brief Checks the exact ASCII value of the disable configuration without allocating memory.
 * @return Zero for 1, one for absent or other CRT variable.
 */
int demo_settings_enabled(void)
{
#ifdef _WIN32
    char *value = NULL;
    size_t size;
    int enabled;
    if (_dupenv_s(&value, &size, "TACTIK_DEMO_DISABLE_SETTINGS"))
    {
        return 1;
    }
    enabled = !value || strcmp(value, "1") != 0;
    free(value);
    return enabled;
#else
    const char *value = getenv("TACTIK_DEMO_DISABLE_SETTINGS");
    return !value || strcmp(value, "1") != 0;
#endif
}

/**
 * @brief Builds a path in an existing user directory without using the working directory.
 * @return Custom UTF-8 string for tkui_free or NULL; OS settings are not changed.
 */
char *demo_settings_path(void)
{
    char *directory;
    char *result = settings_environment("TACTIK_DEMO_SETTINGS_PATH");
    const char *suffix = "/tactik-ui-demo.conf";
    size_t length, suffix_length;
    if (result)
    {
        return result;
    }
#ifdef _WIN32
    directory = settings_environment("APPDATA");
#else
    directory = settings_environment("XDG_CONFIG_HOME");
    if (!directory)
    {
        directory = settings_environment("HOME");
        suffix = "/.tactik-ui-demo.conf";
    }
#endif
    if (!directory)
    {
        return NULL;
    }
    length = strlen(directory);
    suffix_length = strlen(suffix);
    if (length > SIZE_MAX - suffix_length - 1)
    {
        tkui_free(directory);
        return NULL;
    }
    result = (char *)tkui_alloc(length + suffix_length + 1);
    if (result)
    {
        memcpy(result, directory, length);
        memcpy(result + length, suffix, suffix_length + 1);
    }
    tkui_free(directory);
    return result;
}

/**
 * @brief Opens the binary stream on a validated UTF-8 path through the platform CRT.
 * @param path Borrowing a valid UTF-8 path; not NULL.
 * @param writing A non-zero value selects write, a zero value selects read.
 * @param file Required custom thread output for fclose; saved on error.
 * @return OK or IO/MEMORY; the temporary UTF-16 Windows path is released before return.
 */
static tkui_status settings_open(const char *path, int writing, FILE **file)
{
    FILE *opened = NULL;
#ifdef _WIN32
    size_t size = tkui_utf8_to_wide(path, NULL, 0);
    wchar_t *wide;
    if (!size || size > SIZE_MAX / sizeof(*wide))
    {
        return TKUI_ERROR_MEMORY;
    }
    wide = (wchar_t *)tkui_alloc(size * sizeof(*wide));
    if (!wide)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_utf8_to_wide(path, wide, size);
    _wfopen_s(&opened, wide, writing ? L"wb" : L"rb");
    tkui_free(wide);
#else
    opened = fopen(path, writing ? "wb" : "rb");
#endif
    if (!opened)
    {
        return TKUI_ERROR_IO;
    }
    *file = opened;
    return TKUI_OK;
}

/**
 * @brief Reads exactly one configuration record, without accepting a tail or unknown version.
 * @param path Borrowing UTF-8 path or NULL for error checking.
 * @param preset Required output of the preset; published only after the file is closed.
 * @param mode Mandatory mode exit; published at the same time as the preset.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY; if failed, the outputs are not changed.
 */
tkui_status demo_settings_read(const char *path, tkui_theme_preset *preset, tkui_theme_mode *mode)
{
    FILE *file;
    unsigned char bytes[17];
    size_t count;
    int failed;
    tkui_status status;
    if (!path || !*path || !preset || !mode || !tkui_utf8_validate(path))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = settings_open(path, 0, &file);
    if (status != TKUI_OK)
    {
        return status;
    }
    count = fread(bytes, 1, sizeof(bytes), file);
    failed = ferror(file);
    if (fclose(file) || failed)
    {
        return TKUI_ERROR_IO;
    }
    /* The older bytes of the array must be zero: the damage is not reduced to the allowed enum. */
    if (count != 16 || memcmp(bytes, settings_magic, sizeof(settings_magic)) ||
        bytes[8] >= TKUI_THEME_PRESET_COUNT || bytes[12] > TKUI_THEME_MODE_DARK || bytes[9] ||
        bytes[10] || bytes[11] || bytes[13] || bytes[14] || bytes[15])
    {
        return TKUI_ERROR_FORMAT;
    }
    *preset = (tkui_theme_preset)bytes[8];
    *mode = (tkui_theme_mode)bytes[12];
    return TKUI_OK;
}

/**
 * @brief Overwrites the destination with a ready-made temporary file or deletes the temporary file on failure.
 * @param temporary Borrowed valid UTF-8 path of temporary file; not NULL.
 * @param path Borrowed valid UTF-8 path of destination or NULL for temporary deletion.
 * @return OK or MEMORY/IO; for deletion, the result indicates success.
 */
static tkui_status settings_replace(const char *temporary, const char *path)
{
#ifdef _WIN32
    size_t from_size = tkui_utf8_to_wide(temporary, NULL, 0);
    size_t to_size = path ? tkui_utf8_to_wide(path, NULL, 0) : 0;
    wchar_t *wide;
    int succeeded;
    if (to_size > SIZE_MAX / sizeof(*wide) || from_size > SIZE_MAX / sizeof(*wide) - to_size)
    {
        return TKUI_ERROR_MEMORY;
    }
    wide = (wchar_t *)tkui_alloc((from_size + to_size) * sizeof(*wide));
    if (!wide)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_utf8_to_wide(temporary, wide, from_size);
    if (path)
    {
        tkui_utf8_to_wide(path, wide + from_size, to_size);
        succeeded = MoveFileExW(wide, wide + from_size, MOVEFILE_REPLACE_EXISTING) != 0;
    }
    else
    {
        succeeded = _wremove(wide) == 0;
    }
    tkui_free(wide);
    return succeeded ? TKUI_OK : TKUI_ERROR_IO;
#else
    return (path ? rename(temporary, path) : remove(temporary)) == 0 ? TKUI_OK : TKUI_ERROR_IO;
#endif
}

/**
 * @brief Prepares the complete record before replacing the file, without changing it if the parameters are incorrect.
 * @param path Borrowed UTF-8 path of destination or NULL for error checking.
 * @param preset Preset within the allowed range of the library.
 * @param mode SYSTEM/LIGHT/DARK mode.
 * @return OK or ARGUMENT/IO/MEMORY; the temporary file is closed at each path.
 */
tkui_status demo_settings_write(const char *path, tkui_theme_preset preset, tkui_theme_mode mode)
{
    static unsigned long sequence;
    unsigned long process;
    char suffix[64];
    char *temporary;
    size_t length;
    unsigned char bytes[16] = { 0 };
    FILE *file;
    int failed;
    tkui_status status;
    if (!path || !*path || !tkui_utf8_validate(path) ||
        (unsigned)preset >= TKUI_THEME_PRESET_COUNT || (unsigned)mode > TKUI_THEME_MODE_DARK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
#ifdef _WIN32
    process = (unsigned long)GetCurrentProcessId();
#else
    process = (unsigned long)getpid();
#endif
    snprintf(suffix, sizeof(suffix), ".%lu-%lu.tmp", process, ++sequence);
    length = strlen(path);
    if (length > SIZE_MAX - sizeof(suffix))
    {
        return TKUI_ERROR_MEMORY;
    }
    temporary = (char *)tkui_alloc(length + sizeof(suffix));
    if (!temporary)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(temporary, path, length);
    memcpy(temporary + length, suffix, strlen(suffix) + 1);
    status = settings_open(temporary, 1, &file);
    if (status == TKUI_OK)
    {
        memcpy(bytes, settings_magic, sizeof(settings_magic));
        bytes[8] = (unsigned char)preset;
        bytes[12] = (unsigned char)mode;
        failed = fwrite(bytes, 1, sizeof(bytes), file) != sizeof(bytes);
        if (fclose(file) || failed)
        {
            status = TKUI_ERROR_IO;
        }
        else
        {
            status = settings_replace(temporary, path);
        }
        if (status != TKUI_OK)
        {
            (void)settings_replace(temporary, NULL);
        }
    }
    tkui_free(temporary);
    return status;
}
