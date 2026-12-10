/** @file tkui_theme_utf8.c @brief Strict font names and copying theme/style without Win32. */
#include "tkui_theme_utf8.h"
#include <tactik/tkui_unicode.h>
#include <tactik/tkui_utf8.h>
#include <string.h>

/**
 * @brief Converts a restricted UTF-8 name to wchar_t via independent UTF-16 units.
 * @param input Borrowing FONT_FAMILY_UTF8_CAPACITY array of bytes; not NULL.
 * @param output The output of FONT_FAMILY_CAPACITY wchar_t; is not NULL, the caller publishes it atomically.
 * @return 1 on success, otherwise 0; limit of 63 UTF-16 units is the same with wchar_t=2/4.
 */
static int family_from_utf8(const char *input, wchar_t *output)
{
    uint16_t units[TKUI_FONT_FAMILY_CAPACITY];
    size_t count, index, target = 0;
    if (!memchr(input, 0, TKUI_FONT_FAMILY_UTF8_CAPACITY))
    {
        return 0;
    }
    count = tkui_utf8_to_utf16(input, NULL, 0);
    if (!count || count > TKUI_FONT_FAMILY_CAPACITY)
    {
        return 0;
    }
    tkui_utf8_to_utf16(input, units, TKUI_FONT_FAMILY_CAPACITY);
    for (index = 0; index + 1 < count; ++index)
    {
        uint32_t value = units[index];
        if (sizeof(wchar_t) > 2 && value >= 0xd800 && value <= 0xdbff)
        {
            /* A strict decoder has already checked the pair; Linux stores one scalar on wchar_t. */
            ++index;
            value = 0x10000 + ((value - 0xd800) << 10) + (units[index] - 0xdc00);
        }
        output[target] = (wchar_t)value;
        ++target;
    }
    output[target] = 0;
    return 1;
}

/**
 * @brief Converts the platform wchar_t name to UTF-8 through a restricted UTF-16 buffer.
 * @param input Borrowing array FONT_FAMILY_CAPACITY wchar_t; not NULL.
 * @param output Output FONT_FAMILY_UTF8_CAPACITY bytes; not NULL, publication at the caller.
 * @return 1 if the completed name is correct up to 63 UTF-16 units, otherwise 0 without going beyond the array.
 */
static int family_to_utf8(const wchar_t *input, char *output)
{
    uint16_t units[TKUI_FONT_FAMILY_CAPACITY];
    size_t index, count = 0, required;
    for (index = 0; index < TKUI_FONT_FAMILY_CAPACITY && input[index]; ++index)
    {
        uint32_t value = (uint32_t)input[index];
        if (sizeof(wchar_t) > 2 && (value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)))
        {
            return 0;
        }
        if (value > 0xffff)
        {
            if (count + 2 >= TKUI_FONT_FAMILY_CAPACITY)
            {
                return 0;
            }
            value -= 0x10000;
            units[count] = (uint16_t)(0xd800 + (value >> 10));
            ++count;
            units[count] = (uint16_t)(0xdc00 + (value & 0x3ff));
            ++count;
        }
        else
        {
            if (count + 1 >= TKUI_FONT_FAMILY_CAPACITY)
            {
                return 0;
            }
            units[count] = (uint16_t)value;
            ++count;
        }
    }
    if (index == TKUI_FONT_FAMILY_CAPACITY)
    {
        return 0;
    }
    units[count] = 0;
    required = tkui_utf16_to_utf8(units, output, TKUI_FONT_FAMILY_UTF8_CAPACITY);
    return required && required <= TKUI_FONT_FAMILY_UTF8_CAPACITY;
}

/**
 * @brief Converts the font name, copying the other structure fields.
 * @param input A required borrowed structure; the name array ends with zero.
 * @param output Mandatory output; not changed on error.
 * @return TKUI_OK or TKUI_ERROR_ARGUMENT if the name is incorrect or too long.
 */
tkui_status tkui_core_theme_from_utf8(const tkui_theme_utf8 *input, tkui_theme *output)
{
    tkui_theme result = { 0 };
    if (!input || !output)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!family_from_utf8(input->font_family, result.font_family))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    result.background = input->background;
    result.surface = input->surface;
    result.text = input->text;
    result.muted = input->muted;
    result.border = input->border;
    result.accent = input->accent;
    result.accent_text = input->accent_text;
    result.hover = input->hover;
    result.pressed = input->pressed;
    result.disabled = input->disabled;
    result.focus = input->focus;
    result.font_size = input->font_size;
    result.spacing = input->spacing;
    result.control_height = input->control_height;
    result.radius = input->radius;
    result.surface_raised = input->surface_raised;
    result.control_border = input->control_border;
    result.font_weight = input->font_weight;
    result.font_italic = input->font_italic;
    result.font_underline = input->font_underline;
    result.font_strikeout = input->font_strikeout;
    result.error = input->error;
    result.success = input->success;
    result.panel_border = input->panel_border;
    result.shortcut_background = input->shortcut_background;
    result.surface_effect = input->surface_effect;
    *output = result;
    return TKUI_OK;
}

/**
 * @brief Converts the font name, copying the other structure fields.
 * @param input A required borrowed structure; the name array ends with zero.
 * @param output Mandatory output; not changed on error.
 * @return TKUI_OK or TKUI_ERROR_ARGUMENT if the name is incorrect or too long.
 */
tkui_status tkui_core_theme_to_utf8(const tkui_theme *input, tkui_theme_utf8 *output)
{
    tkui_theme_utf8 result = { 0 };
    if (!input || !output)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!family_to_utf8(input->font_family, result.font_family))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    result.background = input->background;
    result.surface = input->surface;
    result.text = input->text;
    result.muted = input->muted;
    result.border = input->border;
    result.accent = input->accent;
    result.accent_text = input->accent_text;
    result.hover = input->hover;
    result.pressed = input->pressed;
    result.disabled = input->disabled;
    result.focus = input->focus;
    result.font_size = input->font_size;
    result.spacing = input->spacing;
    result.control_height = input->control_height;
    result.radius = input->radius;
    result.surface_raised = input->surface_raised;
    result.control_border = input->control_border;
    result.font_weight = input->font_weight;
    result.font_italic = input->font_italic;
    result.font_underline = input->font_underline;
    result.font_strikeout = input->font_strikeout;
    result.error = input->error;
    result.success = input->success;
    result.panel_border = input->panel_border;
    result.shortcut_background = input->shortcut_background;
    result.surface_effect = input->surface_effect;
    *output = result;
    return TKUI_OK;
}

/**
 * @brief Converts the font name, copying the other structure fields.
 * @param input A required borrowed structure; the name array ends with zero.
 * @param output Mandatory output; not changed on error.
 * @return TKUI_OK or TKUI_ERROR_ARGUMENT if the name is incorrect or too long.
 */
tkui_status tkui_core_style_from_utf8(const tkui_style_utf8 *input, tkui_style *output)
{
    tkui_style result = { 0 };
    if (!input || !output)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((input->override_mask & TKUI_STYLE_FONT_FAMILY) &&
        !family_from_utf8(input->font_family, result.font_family))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    result.override_mask = input->override_mask;
    result.background = input->background;
    result.text = input->text;
    result.border = input->border;
    result.padding = input->padding;
    result.font_size = input->font_size;
    result.radius = input->radius;
    result.font_weight = input->font_weight;
    result.font_italic = input->font_italic;
    result.font_underline = input->font_underline;
    result.font_strikeout = input->font_strikeout;
    *output = result;
    return TKUI_OK;
}

/**
 * @brief Converts the font name, copying the other structure fields.
 * @param input A required borrowed structure; the name array ends with zero.
 * @param output Mandatory output; not changed on error.
 * @return TKUI_OK or TKUI_ERROR_ARGUMENT if the name is incorrect or too long.
 */
tkui_status tkui_core_style_to_utf8(const tkui_style *input, tkui_style_utf8 *output)
{
    tkui_style_utf8 result = { 0 };
    if (!input || !output)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((input->override_mask & TKUI_STYLE_FONT_FAMILY) &&
        !family_to_utf8(input->font_family, result.font_family))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    result.override_mask = input->override_mask;
    result.background = input->background;
    result.text = input->text;
    result.border = input->border;
    result.padding = input->padding;
    result.font_size = input->font_size;
    result.radius = input->radius;
    result.font_weight = input->font_weight;
    result.font_italic = input->font_italic;
    result.font_underline = input->font_underline;
    result.font_strikeout = input->font_strikeout;
    *output = result;
    return TKUI_OK;
}

/**
 * @brief Fills the UTF-8 theme with the standard layout.
 * @param theme Output structure; NULL is ignored.
 * @return Returns nothing; copies the colors, sizes and font name.
 */
void tkui_theme_light_utf8(tkui_theme_utf8 *theme)
{
    tkui_theme wide;
    if (theme)
    {
        tkui_theme_light(&wide);
        tkui_core_theme_to_utf8(&wide, theme);
    }
}

/**
 * @brief Fills the UTF-8 theme with the standard layout.
 * @param theme Output structure; NULL is ignored.
 * @return Returns nothing; copies the colors, sizes and font name.
 */
void tkui_theme_dark_utf8(tkui_theme_utf8 *theme)
{
    tkui_theme wide;
    if (theme)
    {
        tkui_theme_dark(&wide);
        tkui_core_theme_to_utf8(&wide, theme);
    }
}

/**
 * @brief Returns the persistent name of the ready palette in UTF-8 without memory allocation.
 * @param preset Palette from TKUI_THEME_GOLD to TKUI_THEME_PRESET_COUNT, excluding the last one.
 * @return Library lifetime string or NULL if preset incorrect; cannot be released.
 */
const char *tkui_theme_preset_name_utf8(tkui_theme_preset preset)
{
    static const char *const names[TKUI_THEME_PRESET_COUNT] = { "Gold",      "Blue", "Turquoise",
                                                                "Olive",     "Red",  "Tactical",
                                                                "Neumorphic" };
    if (preset < TKUI_THEME_GOLD || preset >= TKUI_THEME_PRESET_COUNT)
    {
        return NULL;
    }
    return names[preset];
}
