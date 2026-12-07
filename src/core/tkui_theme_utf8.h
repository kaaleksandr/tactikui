/** @file tkui_theme_utf8.h @brief Theme/style conversion between UTF-8 and platform wchar_t. */
#ifndef TACTIK_CORE_TKUI_THEME_UTF8_H
#define TACTIK_CORE_TKUI_THEME_UTF8_H
#include <tactik/tkui_utf8_types.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Converts the UTF-8 theme to a regular theme without OS and allocations.
 * @param input Borrowed subject; not NULL, name ends with zero inside the array.
 * @param output Mandatory output; on failure is preserved, does not intersect with input.
 * @return OK or ARGUMENT; name is limited to 63 UTF-16 units on all platforms.
 */
tkui_status tkui_core_theme_from_utf8(const tkui_theme_utf8 *input, tkui_theme *output);
/**
 * @brief Converts the regular theme to UTF-8 without assuming sizeof(wchar_t)==2.
 * @param input Borrowed theme; non-NULL, UTF-16 at wchar_t=2, scalars at wchar_t=4.
 * @param output Mandatory output without intersection with input; on failure is retained.
 * @return OK or ARGUMENT for incorrect/long name; numeric fields are only copied.
 */
tkui_status tkui_core_theme_to_utf8(const tkui_theme *input, tkui_theme_utf8 *output);
/**
 * @brief Converts the style to UTF-8, considering the name only when FONT_FAMILY is overridden.
 * @param input Borrowed style; not NULL, the included name ends with a zero.
 * @param output Mandatory output without intersection with input; on failure is retained.
 * @return OK or ARGUMENT; name limit 63 UTF-16 units, numeric check separate.
 */
tkui_status tkui_core_style_from_utf8(const tkui_style_utf8 *input, tkui_style *output);
/**
 * @brief Converts the wchar_t style to UTF-8 without reading the disabled font name.
 * @param input Borrowed style; not NULL, name encoding is sizeof(wchar_t).
 * @param output Mandatory output without intersection with input; on failure is retained.
 * @return OK or ARGUMENT; the disabled name is returned empty, the other fields are copied.
 */
tkui_status tkui_core_style_to_utf8(const tkui_style *input, tkui_style_utf8 *output);
#ifdef __cplusplus
}
#endif
#endif
