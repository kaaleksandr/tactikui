/** @file tkui_breadcrumb_visual.c @brief Uniform contrast palette of the navigation path. */
#include "tkui_breadcrumb_visual.h"

tkui_breadcrumb_colors tkui_core_breadcrumb_colors(const tkui_theme *theme,
                                                   const tkui_style *style,
                                                   tkui_color background,
                                                   int high_contrast,
                                                   int enabled,
                                                   int hover,
                                                   int pressed)
{
    tkui_breadcrumb_colors colors;
    colors.fill = background;
    colors.text = theme->muted;
    if (enabled)
    {
        tkui_color over =
            high_contrast ? theme->accent : tkui_core_color_mix(background, theme->text, 16);
        tkui_color down =
            high_contrast ? theme->accent : tkui_core_color_mix(background, theme->text, 32);
        colors.fill = tkui_core_color_mix(
            tkui_core_color_mix(background, over, (unsigned)hover), down, (unsigned)pressed);
        colors.text =
            high_contrast && (hover || pressed)
                ? theme->accent_text
                : tkui_core_contrast_color(theme, high_contrast, theme->text, colors.fill, 4.5);
        if (!high_contrast && (style->override_mask & TKUI_STYLE_TEXT))
        {
            colors.text = style->text;
        }
    }
    colors.border =
        !high_contrast && (style->override_mask & TKUI_STYLE_BORDER) ? style->border : colors.fill;
    return colors;
}
