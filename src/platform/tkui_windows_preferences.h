/** @file tkui_windows_preferences.h @brief Common Win32-reader for native and SDL backend. */
#ifndef TACTIK_PLATFORM_TKUI_WINDOWS_PREFERENCES_H
#define TACTIK_PLATFORM_TKUI_WINDOWS_PREFERENCES_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tactik/core/tkui_system.h>
#include <string.h>

/**
 * @brief Converts the numeric COLORREF to independent RGB without changing the OS settings.
 * @param color System color COLORREF.
 * @return Color 0xRRGGBB, no older bits.
 */
static tkui_color tkui_windows_system_rgb(COLORREF color)
{
    return ((tkui_color)GetRValue(color) << 16) | ((tkui_color)GetGValue(color) << 8) |
           GetBValue(color);
}

/**
 * @brief Reads HC, animations, cart, wheel, both drag thresholds and colors without changing OS policies.
 * @param preferences A required customizable snapshot of the UI thread, already populated by defaults.
 * @return Returns nothing; known only marks the received data, the topic is not read. When SPI
 * fails animations are disabled conservatively; INFINITE of the cart is converted to 0.
 */
static void tkui_windows_preferences_read(tkui_system_preferences *preferences)
{
    HIGHCONTRASTW contrast;
    BOOL animations = FALSE;
    UINT interval;
    UINT wheel;
    int drag_width, drag_height;
    memset(&contrast, 0, sizeof(contrast));
    contrast.cbSize = sizeof(contrast);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0))
    {
        preferences->known |= TKUI_SYSTEM_HIGH_CONTRAST;
        preferences->high_contrast = (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    }
    preferences->animations = 0;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0))
    {
        preferences->known |= TKUI_SYSTEM_ANIMATIONS;
        preferences->animations = animations != FALSE;
    }
    interval = GetCaretBlinkTime();
    if (interval)
    {
        preferences->known |= TKUI_SYSTEM_CARET;
        preferences->caret_interval = interval == INFINITE ? 0 : interval;
    }
    preferences->known |= TKUI_SYSTEM_COLORS;
    if (SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &wheel, 0))
    {
        preferences->known |= TKUI_SYSTEM_WHEEL_LINES;
        preferences->wheel_lines = wheel;
    }
    if (SystemParametersInfoW(SPI_GETWHEELSCROLLCHARS, 0, &wheel, 0))
    {
        preferences->known |= TKUI_SYSTEM_WHEEL_CHARS;
        preferences->wheel_chars = wheel;
    }
    /* Save the SM_CXDRAG pixels without re-scaling, as in the native ListView. */
    drag_width = GetSystemMetrics(SM_CXDRAG);
    if (drag_width > 0)
    {
        preferences->known |= TKUI_SYSTEM_DRAG_WIDTH;
        preferences->drag_width = (uint32_t)drag_width;
    }
    /* Thresholds are independent: Windows customization can be asymmetrical. */
    drag_height = GetSystemMetrics(SM_CYDRAG);
    if (drag_height > 0)
    {
        preferences->known |= TKUI_SYSTEM_DRAG_HEIGHT;
        preferences->drag_height = (uint32_t)drag_height;
    }
    preferences->window = tkui_windows_system_rgb(GetSysColor(COLOR_WINDOW));
    preferences->text = tkui_windows_system_rgb(GetSysColor(COLOR_WINDOWTEXT));
    preferences->disabled_text = tkui_windows_system_rgb(GetSysColor(COLOR_GRAYTEXT));
    preferences->highlight = tkui_windows_system_rgb(GetSysColor(COLOR_HIGHLIGHT));
    preferences->highlight_text = tkui_windows_system_rgb(GetSysColor(COLOR_HIGHLIGHTTEXT));
}
#endif
