/**
 * @file tkui_theme.h
 * @brief Common logic of themes and styles without referring to OS state and window objects.
 */
#ifndef TACTIK_TKUI_THEME_H
#define TACTIK_TKUI_THEME_H

#include "tactik/tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Builds a theme from the selected palette and explicitly passed system mode.
 * @param theme Mandatory receiver; changes only on success, possession is not transferred.
 * @param preset Built-in palette from GOLD to PRESET_COUNT, excluding the last value.
 * @param mode SYSTEM, LIGHT or DARK; other values are ignored.
 * @param system_dark A non-zero value indicates a dark system theme; read for SYSTEM.
 * @return TKUI_OK or TKUI_ERROR_ARGUMENT; does not read OS settings and does not allocate memory.
 */
tkui_status tkui_theme_resolve_preset(tkui_theme *theme,
                                      tkui_theme_preset preset,
                                      tkui_theme_mode mode,
                                      int system_dark);

/**
 * @brief Checks the structural and numerical limits of the theme settings.
 * @param theme Borrowed settings or NULL; font name is limited by array size.
 * @return 1 for the allowed structure, otherwise 0; does not change OS theme and state.
 * @note Encoding verification remains the responsibility of the UTF-8 border; the legacy wide API is retained.
 */
int tkui_core_theme_valid(const tkui_theme *theme);

/**
 * @brief Selects a calm, distinguishable focus contour for the actual surface.
 * @param theme Borrowed resolved topic, not NULL.
 * @param background RGB surface under the outline.
 * @param high_contrast A non-zero value preserves the system color without dimming.
 * @return RGB outline with contrast not less than 3:1; outside HC selects the minimum desired saturation.
 */
tkui_color tkui_core_focus_color(const tkui_theme *theme, tkui_color background, int high_contrast);

/**
 * @brief Compares the values of the theme without padding the structure and tail after the zero of the font name.
 * @param first The first valid topic; not NULL, borrowed unchanged.
 * @param second Second valid topic; not NULL, borrowed unchanged.
 * @return 1 if all meaningful fields are equal, otherwise 0; no allocations and calls to the OS.
 */
int tkui_core_themes_equal(const tkui_theme *first, const tkui_theme *second);

/**
 * @brief Compares all font settings of two themes.
 * @param first Borrowed valid topic, not NULL.
 * @param second Borrowed valid topic, not NULL.
 * @return 1 if the font parameters are the same, otherwise 0.
 */
int tkui_core_theme_fonts_equal(const tkui_theme *first, const tkui_theme *second);

/**
 * @brief Checks only the style overrides enabled by the mask.
 * @param style Borrowed style or NULL; disabled fields are not read.
 * @return 1 for permitted style, otherwise 0; does not change the source structure.
 */
int tkui_core_style_valid(const tkui_style *style);

/**
 * @brief Only compares font settings enabled by style masks.
 * @param left The first allowed style; not NULL, ownership is not passed.
 * @param right Second allowed style; not NULL, ownership is not passed.
 * @return 1 if masks and font values are equal, otherwise 0.
 */
int tkui_core_style_fonts_equal(const tkui_style *left, const tkui_style *right);

/**
 * @brief Compares only layout fields selected with the same mask.
 * @param left The first allowed style; not NULL, ownership is not passed.
 * @param right Second allowed style; not NULL, ownership is not passed.
 * @return 1 if masks and their values are equal, otherwise 0.
 */
int tkui_core_styles_equal(const tkui_style *left, const tkui_style *right);
/**
 * @brief Selects a different color for the error border on the normal or custom surface.
 * @param error The semantic RGB error color of the effective theme.
 * @param surface RGB color of the surface under the frame.
 * @param high_contrast A non-zero value preserves the system error regardless of contrast.
 * @return Error if contrast is not less than 3:1 or high contrast, otherwise black/white with high contrast.
 */
tkui_color tkui_core_validation_border_color(tkui_color error,
                                             tkui_color surface,
                                             int high_contrast);

/**
 * @brief Blend RGB channels with the previous integer rounding down renderer.
 * @param base Base color 0xRRGGBB; senior byte ignored.
 * @param overlay Adding color 0xRRGGBB; senior byte is ignored.
 * @param amount Overlay share 0..255, checked by the calling code.
 * @return RGB result; 0 preserves base, 255 gives overlay, alpha is not used.
 */
tkui_color tkui_core_color_mix(tkui_color base, tkui_color overlay, unsigned amount);

/**
 * @brief Preserves the semantic color readability on the HC priority palette surface.
 * @param theme Borrowed resolved topic; not NULL.
 * @param high_contrast A non-zero value allows fallback only to system text/accent_text.
 * @param requested The requested RGB color.
 * @param background RGB surface for contrast calculation.
 * @param minimum Positive end required ratio, usually 3 or 4.5.
 * @return Requested with sufficient contrast, otherwise text, black/white; in HC – the best system color.
 */
tkui_color tkui_core_contrast_color(const tkui_theme *theme,
                                    int high_contrast,
                                    tkui_color requested,
                                    tkui_color background,
                                    double minimum);

#ifdef __cplusplus
}
#endif
#endif
