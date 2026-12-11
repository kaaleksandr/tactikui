/** @file cpp_gallery_settings.hpp @brief Design of C++ gallery in portable format TUIDEMO1. */
#ifndef TACTIK_CPP_GALLERY_SETTINGS_HPP
#define TACTIK_CPP_GALLERY_SETTINGS_HPP

#include <tactik/tkui_utf8.hpp>
#include <tactik/tkui_system.h>
#include <array>
#include <cstring>
#include <memory>

namespace gallery
{
namespace settings
{
/** @brief Owns a UTF-8 path allocated by Tactik UI. */
using path_string = std::unique_ptr<char, decltype(&tkui_free)>;

/**
 * @brief Reads the environment variable in UTF-8.
 * @param name The ASCII constant name of the variable with zero, not nullptr.
 * @return Borrowed non-empty value or nullptr when missing or invalid.
 */
inline const char *environment(const char *name) noexcept
{
    const char *value = tkui_environment_utf8(name);
    return value && *value ? value : nullptr;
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
        return { nullptr, &tkui_free };
    }
    if (const char *path = environment("TACTIK_DEMO_SETTINGS_PATH"))
    {
        const auto bytes = std::strlen(path) + 1;
        auto *copy = static_cast<char *>(tkui_alloc(bytes));
        if (copy)
        {
            std::memcpy(copy, path, bytes);
        }
        return { copy, &tkui_free };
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
        const auto prefix = std::strlen(directory);
        const auto tail = std::strlen(suffix) + 1;
        if (prefix <= SIZE_MAX - tail)
        {
            result = static_cast<char *>(tkui_alloc(prefix + tail));
        }
        if (result)
        {
            std::memcpy(result, directory, prefix);
            std::memcpy(result + prefix, suffix, tail);
        }
    }
    return { result, &tkui_free };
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
    unsigned char *data = nullptr;
    size_t size = 0;
    std::array<unsigned char, 16> bytes{};
    if (tkui_file_read_utf8(path, bytes.size(), &data, &size) != TKUI_OK)
    {
        return false;
    }
    if (size == bytes.size())
    {
        std::memcpy(bytes.data(), data, size);
    }
    tkui_free(data);
    if (size != bytes.size() || bytes[8] >= TKUI_THEME_PRESET_COUNT ||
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
    const auto bytes = encode(preset, mode);
    return tkui_file_replace_utf8(path, bytes.data(), bytes.size()) == TKUI_OK;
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
