/** @file test_demo_settings_cpp.cpp @brief Compatibility of C99 and C++14 gallery settings. */
#include "../../examples/gallery_cpp/cpp_gallery_settings.hpp"
#include "../../examples/gallery_c/demo_settings.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <algorithm>

namespace
{
/**
 * @brief Tests reading the settings of another language, replacing a file and failing without losing values.
 * @param path The borrowed path of a single UTF-8 test file in the CTest working directory.
 * @return true with format-preserving, atomic-replacement, and strict content validation.
 */
bool check_format(const char *path)
{
    namespace settings = gallery::settings;
    for (int p = 0; p < TKUI_THEME_PRESET_COUNT; ++p)
    {
        for (int m = TKUI_THEME_MODE_SYSTEM; m <= TKUI_THEME_MODE_DARK; ++m)
        {
            const auto preset = static_cast<tactik::theme_preset>(p);
            const auto mode = static_cast<tactik::theme_mode>(m);
            auto stored_preset = TKUI_THEME_BLUE;
            auto stored_mode = TKUI_THEME_MODE_SYSTEM;
            if (demo_settings_write(path, preset, mode) != TKUI_OK ||
                !settings::read(path, stored_preset, stored_mode) || stored_preset != preset ||
                stored_mode != mode || !settings::write(path, preset, mode) ||
                demo_settings_read(path, &stored_preset, &stored_mode) != TKUI_OK ||
                stored_preset != preset || stored_mode != mode)
            {
                return false;
            }
        }
    }

    auto preset = TKUI_THEME_BLUE;
    auto mode = TKUI_THEME_MODE_DARK;
    const auto bytes = settings::encode(TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT);
    for (size_t index = 0; index < bytes.size(); ++index)
    {
        auto corrupt = bytes;
        corrupt[index] = 255;
        if (!SDL_SaveFile(path, corrupt.data(), corrupt.size()) ||
            settings::read(path, preset, mode) || preset != TKUI_THEME_BLUE ||
            mode != TKUI_THEME_MODE_DARK)
        {
            return false;
        }
    }
    std::array<unsigned char, 17> trailing{};
    std::copy(bytes.begin(), bytes.end(), trailing.begin());
    return SDL_SaveFile(path, trailing.data(), trailing.size()) &&
           !settings::read(path, preset, mode) &&
           SDL_SaveFile(path, bytes.data(), bytes.size() - 1) &&
           !settings::read(path, preset, mode) && !settings::read("\xff", preset, mode) &&
           !settings::write("", preset, mode) &&
           !settings::write(path, TKUI_THEME_PRESET_COUNT, mode);
}
}

/**
 * @brief Starts the exchange via UTF-8 path and checks the save ban in the SDL environment.
 * @return 0 for success, 1 for failure. After verification deletes the created test file.
 */
int main()
{
    const char *path = u8"demo-настройки-cpp.bin";
    const auto resolved = gallery::settings::user_path();
    if (!resolved || std::strcmp(resolved.get(), path) != 0)
    {
        return 1;
    }
    const bool success = check_format(path);
    const bool removed = SDL_RemovePath(path);
    if (!SDL_SetEnvironmentVariable(
            SDL_GetEnvironment(), "TACTIK_DEMO_DISABLE_SETTINGS", "1", true))
    {
        return 1;
    }
    gallery::settings::save(TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK);
    return success && removed && !gallery::settings::user_path() && !SDL_GetPathInfo(path, nullptr)
               ? 0
               : 1;
}
