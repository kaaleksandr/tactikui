/** @file tkui_system.h @brief A snapshot of the system policy without the window system types and requests. */
#ifndef TACTIK_CORE_TKUI_SYSTEM_H
#define TACTIK_CORE_TKUI_SYSTEM_H
#include <tactik/tui.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief The bits are actually read settings; the remaining values are defaults/override. */
enum
{
    TKUI_SYSTEM_THEME = 1,
    TKUI_SYSTEM_HIGH_CONTRAST = 2,
    TKUI_SYSTEM_ANIMATIONS = 4,
    TKUI_SYSTEM_CARET = 8,
    TKUI_SYSTEM_COLORS = 16,
    TKUI_SYSTEM_WHEEL_LINES = 32,
    TKUI_SYSTEM_WHEEL_CHARS = 64,
    TKUI_SYSTEM_DRAG_WIDTH = 128,
    TKUI_SYSTEM_DRAG_HEIGHT = 256,
    TKUI_SYSTEM_ALL = 511
};

/** @brief Full UI thread policy; colors are numeric 0xRRGGBB, flags are 0/1. */
typedef struct tkui_system_preferences
{
    unsigned known;
    int dark, high_contrast, animations;
    uint32_t caret_interval; /**< ms of each phase; 0 means constant carriage. */
    tkui_color window, text, disabled_text, highlight, highlight_text;
    uint32_t wheel_lines, wheel_chars; /**< On wheel step; 0 disables, UINT32_MAX means page. */
    uint32_t drag_width;               /**< Horizontal drag start threshold, physical pixels. */
    uint32_t drag_height; /**< Vertical threshold for starting drag, physical pixels. */
} tkui_system_preferences;

/**
 * @brief Sets portable defaults without declaring them by OS settings.
 * @param preferences The snapshot to be changed is either NULL.
 * @return Returns nothing; light, no HC, animations=1, 500ms, HC-palette, wheel pitch 3 and
 * independent drag thresholds on both axes of 4 physical pixels.
 */
void tkui_system_preferences_init(tkui_system_preferences *preferences);
/**
 * @brief Applies high contrast priority, preserving the metrics/font of the requested theme.
 * @param requested Borrowed valid topic; not NULL.
 * @param preferences Borrowed full image of defaults/OS/override; not NULL.
 * @param effective Required output; can be requested, saved on error.
 * @return OK or ARGUMENT for wrong image/theme; without HC copies requested without changes.
 * With HC system colors replace all roles, radius becomes 0; no memory is allocated.
 */
tkui_status tkui_system_effective_theme(const tkui_theme *requested,
                                        const tkui_system_preferences *preferences,
                                        tkui_theme *effective);
/**
 * @brief Allows flashing with HC and animation prohibition.
 * @param preferences The borrowed snapshot is either NULL.
 * @return Half-period ms or 0 for constant cart/NULL/disable animation/HC.
 */
uint32_t tkui_system_caret_interval(const tkui_system_preferences *preferences);
#ifdef __cplusplus
}
#endif
#endif
