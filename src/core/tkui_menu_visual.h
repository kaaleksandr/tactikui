/** @file tkui_menu_visual.h @brief A common palette of expanded menu lines without a window framework. */
#ifndef TACTIK_CORE_MENU_VISUAL_H
#define TACTIK_CORE_MENU_VISUAL_H
#include "tkui_theme.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Allowed panel and single-row colors; all values are RGB without alpha. */
typedef struct tkui_menu_colors
{
    tkui_color background, border, fill, text;
} tkui_menu_colors;

/**
 * @brief Selects the same native/SDL popup colors with HC priority and explicit style.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowing the valid component style; not NULL.
 * @param high_contrast A non-zero value uses the system palette instead of overrides.
 * @param own_text A non-zero value allows TEXT for Menu/Combo; the button passes 0.
 * @param enabled The total availability of the string and its owner; 0 gives muted and a normal background.
 * @param selected A non-zero value of a keyboard selection or open submenu.
 * @param hover Smoothness ratio 0..255.
 * @param pressed The smooth press rate of 0..255, applied after hover.
 * @return Disabled color capture; semantic accessible text has a contrast of 4.5:1. Explicit
 * TEXT is kept outside HC regardless of its contrast, disabled uses muted.
 */
tkui_menu_colors tkui_core_menu_colors(const tkui_theme *theme,
                                       const tkui_style *style,
                                       int high_contrast,
                                       int own_text,
                                       int enabled,
                                       int selected,
                                       int hover,
                                       int pressed);

/**
 * @brief Selects the same MenuBar header colors for the native and SDL renderer.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param background Actual RGB background of the entire row, already resolved backend with HC accounting.
 * @param high_contrast A non-zero value preserves system colors over the explicit style.
 * @param enabled Total availability of header and ancestors; zero selects muted without highlighting.
 * @param opened A non-zero value locks the selection of the open submenu.
 * @param hover Guidance ratio 0..255.
 * @param pressed Click rate 0..255 after hover/opened.
 * @return RGB image; available semantic text has 4.5:1 on the current surface.
 */
tkui_menu_colors tkui_core_menu_bar_colors(const tkui_theme *theme,
                                           const tkui_style *style,
                                           tkui_color background,
                                           int high_contrast,
                                           int enabled,
                                           int opened,
                                           int hover,
                                           int pressed);

#ifdef __cplusplus
}
#endif
#endif
