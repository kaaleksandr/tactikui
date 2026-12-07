/**
 * @file tkui_limits.h
 * @brief General geometry and layout restrictions; not dependent on window system.
 */
#ifndef TACTIK_TKUI_LIMITS_H
#define TACTIK_TKUI_LIMITS_H

/**
 * @brief The upper limits of sizes and settings accepted by the library.
 * @note The dimensions with DIP ending are independent of the density of the screen dots.
 */
enum
{
    TKUI_MAX_DIMENSION_DIP = 16000,
    TKUI_MAX_FONT_SIZE_DIP = 96,
    TKUI_MAX_THEME_SPACING_DIP = 256,
    TKUI_MAX_CONTROL_HEIGHT_DIP = 256,
    TKUI_MAX_RADIUS_DIP = 64,
    TKUI_MAX_GROW_WEIGHT = 1024,
    TKUI_MAX_LAYOUT_PADDING_DIP = 1024,
    TKUI_MAX_LAYOUT_GAP_DIP = 1024
};

#endif
