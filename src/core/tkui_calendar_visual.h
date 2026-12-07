/** @file tkui_calendar_visual.h @brief A single Calendar palette and its cells without window resources. */
#ifndef TACTIK_CORE_CALENDAR_VISUAL_H
#define TACTIK_CORE_CALENDAR_VISUAL_H
#include "tkui_theme.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Allowed RGB colors and style features; no borrowed pointers. */
typedef struct tkui_calendar_palette
{
    tkui_color background, raised, border, text, muted, selection, selection_text;
    int enabled, high_contrast, custom_text;
} tkui_calendar_palette;

/** @brief Semantic attributes of a single cell and share of total hover/pressed channels 0..255. */
typedef struct tkui_calendar_cell_visual
{
    int available, selected, marked, adjacent, focused;
    int hover, pressed;
} tkui_calendar_cell_visual;

/** @brief Fill colors, borders and text of a single cell without ownership of resources. */
typedef struct tkui_calendar_cell_colors
{
    tkui_color fill, border, text;
} tkui_calendar_cell_colors;

/**
 * @brief Allows Calendar surface, text, frame and soft fill of selected date.
 * @param theme Borrowed valid effective theme, not NULL.
 * @param style Borrowed valid component style, not NULL.
 * @param high_contrast A non-zero value gives priority to the system theme over the style.
 * @param enabled The total availability of the component and ancestors.
 * @return Independent RGB palette; available semantic text/frames have a contrast of 4.5:1/3:1,
 *     clear colors are preserved outside HC, disabled uses disabled/muted themes.
 */
tkui_calendar_palette tkui_core_calendar_palette(const tkui_theme *theme,
                                                 const tkui_style *style,
                                                 int high_contrast,
                                                 int enabled);

/**
 * @brief Blends the background of the available Calendar part with the common gradient fractions.
 * @param palette Borrowed allowed palette, not NULL.
 * @param available The total availability of a particular part; palette.enabled has priority.
 * @param hover Guidance ratio 0..255; user background is kept outside HC.
 * @param pressed Pressure ratio 0..255 applied after guidance.
 * @return RGB background; inaccessible part is not highlighted, memory is not allocated.
 */
tkui_color tkui_core_calendar_fill(const tkui_calendar_palette *palette,
                                   int available,
                                   int hover,
                                   int pressed);

/**
 * @brief Calculates the colors of the day, month, or year with the same selected/focus/adjacent rules.
 * @param theme The borrowed effective theme corresponding to the palette is not NULL.
 * @param palette Borrowed component's allowed palette, not NULL.
 * @param visual Borrowing cell characters and transition fractions 0..255, not NULL.
 * @return Independent RGB colors; the focus frame is drawn by the general renderer separately
 *     on the fill. Available semantic text has a contrast of 4.5:1 to the final fill;
 *     inaccessible cells are kept muted, explicit TEXT has priority outside HC.
 */
tkui_calendar_cell_colors tkui_core_calendar_cell_colors(const tkui_theme *theme,
                                                         const tkui_calendar_palette *palette,
                                                         const tkui_calendar_cell_visual *visual);
#ifdef __cplusplus
}
#endif
#endif
