/** @file tkui_sdl_preferences.c @brief SDL system theme and available Win32/GNOME settings. */
#include "tkui_sdl_preferences.h"
#include <SDL3/SDL.h>
#ifdef TACTIK_SDL_GSETTINGS
#include "tkui_gsettings_preferences.h"
#include <stdlib.h>
#endif
#ifdef _WIN32
#include "tkui_windows_preferences.h"
#endif

/**
 * @brief Fills the local snapshot before publishing without changing the OS and event queue.
 * @param preferences Requires exit; old content is saved in case of error.
 * @return OK or thread/initialization/argument error; unavailable fields are marked known=0.
 */
tkui_sdl_status tkui_sdl_preferences_read(tkui_system_preferences *preferences)
{
    tkui_system_preferences result;
    SDL_SystemTheme theme;
    tkui_sdl_status status = tkui_sdl_check_thread();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!preferences)
    {
        return TKUI_SDL_ARGUMENT;
    }
    tkui_system_preferences_init(&result);
    theme = SDL_GetSystemTheme();
    if (theme == SDL_SYSTEM_THEME_LIGHT || theme == SDL_SYSTEM_THEME_DARK)
    {
        result.known |= TKUI_SYSTEM_THEME;
        result.dark = theme == SDL_SYSTEM_THEME_DARK;
    }
#ifdef _WIN32
    tkui_windows_preferences_read(&result);
#endif
#ifdef TACTIK_SDL_GSETTINGS
    /* The installed GNOME schemes are not a policy of the KDE desktop or an unknown WM. */
    if (tkui_gsettings_desktop_supported(getenv("XDG_CURRENT_DESKTOP")))
    {
        tkui_gsettings_preferences_read(g_settings_schema_source_get_default(), &result);
    }
#endif
    *preferences = result;
    return TKUI_SDL_OK;
}

/**
 * @brief Preserves Windows hover policy and provides a portable default without timers.
 * @return Delay in milliseconds; 0 allows immediate hint, 400 is a fallback.
 */
uint32_t tkui_sdl_preferences_hover_delay(void)
{
#ifdef _WIN32
    DWORD delay;
    if (SystemParametersInfoW(SPI_GETMOUSEHOVERTIME, 0, &delay, 0))
    {
        return (uint32_t)delay;
    }
#endif
    return 400;
}
