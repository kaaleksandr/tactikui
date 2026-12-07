/** @file tkui_button_visual.h @brief Uniform semantic colors of the button family. */
#ifndef TACTIK_CORE_TKUI_BUTTON_VISUAL_H
#define TACTIK_CORE_TKUI_BUTTON_VISUAL_H
#include "tkui_theme.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Unmanaged snapshot layout after resolution of theme, ancestors and backend availability. */
typedef struct tkui_button_appearance
{
    const tkui_theme *theme;
    const tkui_style *style;
    /* The background of the node and the immediate parent are already allowed in the ancestor chain. */
    tkui_color background, parent_background;
    tkui_button_variant variant;
    int enabled, selected, high_contrast, invalid;
} tkui_button_appearance;

/**
 * @brief Calculates the fill of a variant with smooth hover/pressed and explicit style preservation.
 * @param appearance Borrowing a valid image with non-zero theme/style.
 * @param hover Guidance ratio 0..255.
 * @param pressed Click rate 0..255, overlaid after hover.
 * @return RGB fill; disabled and HC have priority over the user background.
 */
tkui_color tkui_core_button_fill(const tkui_button_appearance *appearance, int hover, int pressed);

/**
 * @brief Selects the readable text of the button, keeping the plain text in normal mode.
 * @param appearance Borrowing a valid image with non-zero theme/style.
 * @param fill The active RGB fill, including the intermediate.
 * @return RGB text; semantic available text is adjusted to 4.5:1, HC uses the system.
 */
tkui_color tkui_core_button_text(const tkui_button_appearance *appearance, tkui_color fill);

/**
 * @brief Selects the semantic framework, including decorative Primary/Subtle and error validation.
 * @param appearance Borrowing a valid image with non-zero theme/style.
 * @param fill The active RGB fill.
 * @return RGB frame; explicit frame is saved outside HC, active error validation has priority.
 */
tkui_color tkui_core_button_border(const tkui_button_appearance *appearance, tkui_color fill);

/**
 * @brief Selects soft toplighting of the volume button with contrast preservation.
 * @param appearance Borrowed image with non-zero theme/style.
 * @param fill The active RGB fill of the bottom edge after hover/pressed.
 * @param pressed Pressure ratio 0..255; gradually removes surface rise.
 * @return RGB top edge; HC, disabled, Subtle and clear colors keep the flat fill.
 */
tkui_color tkui_core_button_top(const tkui_button_appearance *appearance,
                                tkui_color fill,
                                int pressed);

/**
 * @brief Calculates the color of a link with smooth states on a fixed background of the component.
 * @param appearance Borrowing a valid image with non-zero theme/style.
 * @param hover Guidance ratio 0..255.
 * @param pressed Click rate 0..255; has priority over pointing.
 * @return RGB text with contrast 4.5:1; explicit TEXT is kept outside HC, disabled gives muted.
 */
tkui_color tkui_core_hyperlink_text(const tkui_button_appearance *appearance,
                                    int hover,
                                    int pressed);

/**
 * @brief Selects a decorative frame of the link with the same validation and HC priority.
 * @param appearance A borrowed valid snapshot with background allowed; not NULL.
 * @return RGB border; usually coincides with the background, explicit BORDER only works outside HC.
 */
tkui_color tkui_core_hyperlink_border(const tkui_button_appearance *appearance);
#ifdef __cplusplus
}
#endif
#endif
