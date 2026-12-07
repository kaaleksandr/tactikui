/** @file cpp_gallery_settings.hpp @brief Design of C++ gallery in portable format TUIDEMO1. */
#ifndef TACTIK_CPP_GALLERY_SETTINGS_HPP
#define TACTIK_CPP_GALLERY_SETTINGS_HPP

#include <tactik/tkui_utf8.hpp>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace gallery
{
namespace settings
{
/** @brief The path of arbitrary length belongs to the SDL allocator, the file is the standard CRT. */
using path_string = std::unique_ptr<char, decltype(&SDL_free)>;
// The explicit signature separates the function pointer from the service attributes of the glibc headers.
using file_stream = std::unique_ptr<std::FILE, int (*)(std::FILE *)>;

/**
 * @brief Reads the environment variable in UTF-8. On Windows SDL gets the default UTF-16.
 * @param name The ASCII constant name of the variable with zero, not nullptr.
 * @return Borrowing a non-empty SDL string or nullptr when encoding is missing or incorrect.
 */
inline const char *environment(const char *name) noexcept
{
    const char *value = SDL_getenv(name);
    return value && *value && tactik::utf8::valid(value) ? value : nullptr;
}

/**
 * @brief Selects an existing configuration directory and takes into account the explicit path and the write-only state.
 * @return A custom path or an empty pointer if prohibited, no directory, or no memory.
 */
inline path_string user_path() noexcept
{
    const char *disabled = environment("TACTIK_DEMO_DISABLE_SETTINGS");
    if (disabled && std::strcmp(disabled, "1") == 0)
    {
        return { nullptr, &SDL_free };
    }
    if (const char *path = environment("TACTIK_DEMO_SETTINGS_PATH"))
    {
        return { SDL_strdup(path), &SDL_free };
    }
    const char *suffix = "/tactik-ui-demo.conf";
#ifdef _WIN32
    const char *directory = environment("APPDATA");
#else
    const char *directory = environment("XDG_CONFIG_HOME");
    if (!directory)
    {
        directory = environment("HOME");
        suffix = "/.tactik-ui-demo.conf";
    }
#endif
    char *result = nullptr;
    if (directory)
    {
        SDL_asprintf(&result, "%s%s", directory, suffix);
    }
    return { result, &SDL_free };
}

/**
 * @brief Opens the UTF-8 path for reading or for exclusive creation of a temporary file.
 * @param path A valid non-empty UTF-8 path with a zero, not a nullptr.
 * @param create true creates a new file, false reads an existing one.
 * @return The only owner of the stream, empty on failure. EEXIST reports a busy name.
 */
inline file_stream open_file(const char *path, bool create) noexcept
{
    std::FILE *stream = nullptr;
#ifdef _WIN32
    const size_t count = tactik::utf8::to_wide(path, nullptr, 0);
    if (count && count <= SIZE_MAX / sizeof(wchar_t))
    {
        std::unique_ptr<wchar_t[]> wide(new (std::nothrow) wchar_t[count]);
        if (wide && tactik::utf8::to_wide(path, wide.get(), count))
        {
            _wfopen_s(&stream, wide.get(), create ? L"wbx" : L"rb");
        }
    }
#else
    stream = std::fopen(path, create ? "wbx" : "rb");
#endif
    return { stream, &std::fclose };
}

/**
 * @brief Encodes the preset and mode as two 32-bit little-endian fields after the format tag.
 * @param preset Permitted built-in theme preset.
 * @param mode Allowed mode from SYSTEM to DARK.
 * @return Full 16-byte entry, compatible with C99 gallery.
 */
inline std::array<unsigned char, 16> encode(tactik::theme_preset preset,
                                            tactik::theme_mode mode) noexcept
{
    return { { 'T',
               'U',
               'I',
               'D',
               'E',
               'M',
               'O',
               '1',
               static_cast<unsigned char>(preset),
               0,
               0,
               0,
               static_cast<unsigned char>(mode),
               0,
               0,
               0 } };
}

/**
 * @brief Checks the complete configuration record and excludes corrupt or unknown versions.
 * @param path Borrowed UTF-8 path with zero or nullptr if no configuration.
 * @param preset Output preset, saved on error.
 * @param mode Default mode, saved in case of error.
 * @return true if both fields are read, otherwise false.
 */
inline bool read(const char *path, tactik::theme_preset &preset, tactik::theme_mode &mode) noexcept
{
    if (!path || !*path || !tactik::utf8::valid(path))
    {
        return false;
    }
    auto file = open_file(path, false);
    if (!file)
    {
        return false;
    }
    std::array<unsigned char, 16> bytes{};
    const bool complete = std::fread(bytes.data(), 1, bytes.size(), file.get()) == bytes.size() &&
                          std::fgetc(file.get()) == EOF && std::feof(file.get()) &&
                          !std::ferror(file.get());
    if (std::fclose(file.release()) != 0 || !complete || bytes[8] >= TKUI_THEME_PRESET_COUNT ||
        bytes[12] > TKUI_THEME_MODE_DARK)
    {
        return false;
    }
    const auto candidate = static_cast<tactik::theme_preset>(bytes[8]);
    const auto appearance = static_cast<tactik::theme_mode>(bytes[12]);
    if (bytes != encode(candidate, appearance))
    {
        return false;
    }
    preset = candidate;
    mode = appearance;
    return true;
}

/**
 * @brief Writes the configuration to a separate file in the same directory and atomically overrides the assignment.
 * @param path A non-empty UTF-8 path with a null or nullptr when saving is disabled.
 * @param preset Allow built-in preset.
 * @param mode Mode from SYSTEM to DARK inclusive.
 * @return true on override. If failed, the previous settings are retained.
 */
inline bool write(const char *path, tactik::theme_preset preset, tactik::theme_mode mode) noexcept
{
    if (!path || !*path || !tactik::utf8::valid(path) ||
        static_cast<unsigned>(preset) >= TKUI_THEME_PRESET_COUNT ||
        static_cast<unsigned>(mode) > TKUI_THEME_MODE_DARK)
    {
        return false;
    }
#ifdef _WIN32
    const int process = _getpid();
#else
    const int process = getpid();
#endif
    static std::atomic<unsigned long> sequence{ 0 };
    const auto bytes = encode(preset, mode);
    // The previous process may have ended between writing and renaming. Mode x
    // keeps the old temporary file until the new query picks a free name.
    for (;;)
    {
        char *name = nullptr;
        SDL_asprintf(&name, "%s.cpp-%d-%lu.tmp", path, process, ++sequence);
        path_string temporary(name, &SDL_free);
        if (!temporary)
        {
            return false;
        }
        errno = 0;
        auto file = open_file(temporary.get(), true);
        if (!file)
        {
            if (errno == EEXIST)
            {
                continue;
            }
            return false;
        }
        const bool complete =
            std::fwrite(bytes.data(), 1, bytes.size(), file.get()) == bytes.size();
        if (std::fclose(file.release()) == 0 && complete && SDL_RenamePath(temporary.get(), path))
        {
            return true;
        }
        SDL_RemovePath(temporary.get());
        return false;
    }
}

/**
 * @brief Restores the gallery layout, keeping the original values when the file is not available.
 * @param preset Initial preset, replaced when correct recording.
 * @param mode The initial mode, replaced at the same time as the preset.
 * @return Returns nothing, no settings allowed.
 */
inline void load(tactik::theme_preset &preset, tactik::theme_mode &mode) noexcept
{
    read(user_path().get(), preset, mode);
}

/**
 * @brief Saves the user's choice when settings are enabled by the environment.
 * @param preset The application preset applied.
 * @param mode The applied application mode.
 * @return Does not return anything, a write failure does not interrupt the gallery.
 */
inline void save(tactik::theme_preset preset, tactik::theme_mode mode) noexcept
{
    write(user_path().get(), preset, mode);
}
}
}
#endif
