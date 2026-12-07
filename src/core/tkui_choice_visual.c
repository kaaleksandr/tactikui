/** @file tkui_choice_visual.c @brief General Checkbox/Radio rendering model without windows. */
#include "tkui_choice_visual.h"
#include <limits.h>

/**
 * @brief Calculates the semantic palette, keeping the explicit style outside of high contrast.
 * @param appearance Borrowed verified image from theme/style; not NULL.
 * @param hover Guidance ratio 0..255.
 * @param pressed Click rate 0..255; applied after hover.
 * @return RGB palette without memory allocation and state change.
 */
tkui_choice_colors tkui_core_choice_colors(const tkui_choice_appearance *appearance,
                                           int hover,
                                           int pressed)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_choice_colors colors;
    tkui_color surface, accent_border;
    colors.fill = appearance->checked ? theme->accent : theme->surface;
    colors.border = appearance->checked ? theme->accent : theme->control_border;
    colors.mark = colors.text = theme->muted;
    if (!appearance->enabled)
    {
        if (appearance->checked)
        {
            colors.fill = theme->disabled;
            colors.border = theme->muted;
        }
    }
    else
    {
        if (appearance->checked)
        {
            colors.fill =
                tkui_core_color_mix(tkui_core_color_mix(colors.fill, theme->hover, (unsigned)hover),
                                    theme->pressed,
                                    (unsigned)pressed);
        }
        surface = appearance->checked ? appearance->background : colors.fill;
        accent_border =
            tkui_core_contrast_color(theme, appearance->high_contrast, theme->accent, surface, 3.0);
        colors.border =
            tkui_core_contrast_color(theme, appearance->high_contrast, colors.border, surface, 3.0);
        colors.border =
            tkui_core_color_mix(tkui_core_color_mix(colors.border, accent_border, (unsigned)hover),
                                accent_border,
                                (unsigned)pressed);
        /* Even intermediate mixing of two distinguishable colors can lose contrast. */
        colors.border =
            tkui_core_contrast_color(theme, appearance->high_contrast, colors.border, surface, 3.0);
        colors.text = tkui_core_contrast_color(
            theme, appearance->high_contrast, theme->text, appearance->background, 4.5);
        colors.mark = tkui_core_contrast_color(
            theme, appearance->high_contrast, theme->accent_text, colors.fill, 4.5);
    }
    if (appearance->invalid && appearance->enabled)
    {
        surface = !appearance->high_contrast && (style->override_mask & TKUI_STYLE_BACKGROUND)
                      ? style->background
                      : theme->surface;
        colors.border =
            tkui_core_validation_border_color(theme->error, surface, appearance->high_contrast);
    }
    else if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_BORDER))
    {
        colors.border = style->border;
    }
    if (appearance->enabled && !appearance->high_contrast &&
        (style->override_mask & TKUI_STYLE_TEXT))
    {
        colors.text = style->text;
    }
    return colors;
}

/**
 * @brief Limits padding, indicator size and gap to safe string geometry.
 * @param bounds Borrowed rect; not NULL, coordinates int32_t.
 * @param padding The non-negative desired offset in physical pixels.
 * @param indicator_size The non-negative desired side of the indicator in pixels.
 * @param text_height The non-negative full font metric in pixels.
 * @param gap A non-negative space in pixels.
 * @param result A mandatory atomic output; bounds can be inside it.
 * @return 1 for success, 0 for incorrect input or sizes greater than INT_MAX.
 */
int tkui_core_choice_layout(const tkui_core_rect *bounds,
                            int padding,
                            int indicator_size,
                            int text_height,
                            int gap,
                            tkui_choice_placement *result)
{
    tkui_choice_placement placement;
    int64_t width, height, horizontal, vertical, needed, size;
    if (!bounds || !result || padding < 0 || indicator_size < 0 || text_height < 0 || gap < 0)
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    horizontal = padding < width / 2 ? padding : width / 2;
    needed = text_height > indicator_size ? text_height : indicator_size;
    if (needed > height)
    {
        needed = height;
    }
    vertical = padding < (height - needed) / 2 ? padding : (height - needed) / 2;
    placement.text.left = (int32_t)(bounds->left + horizontal);
    placement.text.right = (int32_t)(bounds->right - horizontal);
    placement.text.top = (int32_t)(bounds->top + vertical);
    placement.text.bottom = (int32_t)(bounds->bottom - vertical);
    size = width - 2 * horizontal;
    if (size > height - 2 * vertical)
    {
        size = height - 2 * vertical;
    }
    if (size > indicator_size)
    {
        size = indicator_size;
    }
    placement.indicator = placement.text;
    placement.indicator.right = (int32_t)(placement.indicator.left + size);
    placement.indicator.top = (int32_t)(placement.text.top + (height - 2 * vertical - size) / 2);
    placement.indicator.bottom = (int32_t)(placement.indicator.top + size);
    width = (int64_t)placement.text.right - placement.indicator.right;
    placement.text.left = (int32_t)(placement.indicator.right + (gap < width ? gap : width));
    *result = placement;
    return 1;
}
