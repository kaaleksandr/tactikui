/** @file tkui_sdl_preferences.h @brief A snapshot of the available SDL/platform settings without OS types. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_PREFERENCES_H
#define TACTIK_PLATFORM_TKUI_SDL_PREFERENCES_H
#include "tkui_sdl.h"
#include <tactik/core/tkui_system.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Reads the current system UI thread policy over the portable defaults.
 * @param preferences Mandatory full snapshot output; saved in case of error.
 * @return OK or ARGUMENT/THREAD/NOT_INITIALIZED. known indicates available data: theme — SDL,
 * HC/animations/cart/colors/wheel — Windows. In GNOME/Unity the optional GIO reads
 * HC/animations/cart; without GIO, schemes or supported desktops defaults are retained. Linux
 * colors and other parameters remain defaults or an explicit override of the application.
 * @note Read does not trigger the timer and does not track changes itself; the owner repeats it
 * on SETTINGS_CHANGED, focus receipt and other notifications from its platform. The service's
 * own HWND automatically translates Windows settings/colors/theme changes to SETTINGS_CHANGED;
 * read and processing remain in the UI thread. GSettings is reread when the snapshot is
 * updated; there is no separate GLib subscription yet.
 */
tkui_sdl_status tkui_sdl_preferences_read(tkui_system_preferences *preferences);
/**
 * @brief Reads the fixed pointer delay for hints without creating a timer.
 * @return Milliseconds Windows hover policy or 400 if unavailable setting/on Linux.
 */
uint32_t tkui_sdl_preferences_hover_delay(void);
#ifdef __cplusplus
}
#endif
#endif
