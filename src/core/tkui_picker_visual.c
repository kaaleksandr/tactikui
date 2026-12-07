/** @file tkui_picker_visual.c @brief Semantic colors of DatePicker/TimePicker and ComboBox. */
#include "tkui_picker_visual.h"

/**
 * @brief Preserves a calm frame of the theme before choosing a more contrasting backup color.
 * @param theme Borrowed resolved topic, not NULL.
 * @param high_contrast A non-zero value preserves the system requested color.
 * @param requested Pre-RGB color of the frame or accent.
 * @param background Actual area under the frame.
 * @return Requested at 3:1 or HC contrast; then control_border, then general fallback.
 */
static tkui_color picker_border(const tkui_theme *theme,
                                int high_contrast,
                                tkui_color requested,
                                tkui_color background)
{
    if (high_contrast || tkui_color_contrast(requested, background) >= 3.0)
    {
        return requested;
    }
    if (tkui_color_contrast(theme->control_border, background) >= 3.0)
    {
        return theme->control_border;
    }
    return tkui_core_contrast_color(theme, 0, requested, background, 3.0);
}

tkui_picker_colors tkui_core_picker_colors(const tkui_picker_appearance *appearance,
                                           int hover,
                                           int pressed)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    unsigned mask = appearance->high_contrast ? 0 : style->override_mask;
    tkui_picker_colors colors;
    tkui_color accent_background =
        mask & TKUI_STYLE_BACKGROUND ? style->background : theme->surface_raised;
    tkui_color accent =
        picker_border(theme, appearance->high_contrast, theme->accent, accent_background);
    colors.fill = theme->disabled;
    colors.text = colors.arrow = theme->muted;
    colors.border = theme->control_border;
    if (appearance->enabled)
    {
        colors.fill =
            appearance->open
                ? theme->surface_raised
                : tkui_core_color_mix(
                      tkui_core_color_mix(theme->surface, theme->surface_raised, (unsigned)hover),
                      theme->surface_raised,
                      (unsigned)pressed);
        if (mask & TKUI_STYLE_BACKGROUND)
        {
            colors.fill = style->background;
        }
        colors.text = tkui_core_contrast_color(theme,
                                               appearance->high_contrast,
                                               appearance->has_value ? theme->text : theme->muted,
                                               colors.fill,
                                               4.5);
        colors.arrow = tkui_core_contrast_color(
            theme, appearance->high_contrast, theme->text, colors.fill, 4.5);
        if (mask & TKUI_STYLE_TEXT)
        {
            colors.text = colors.arrow = style->text;
        }
        colors.border =
            appearance->open
                ? accent
                : tkui_core_color_mix(
                      tkui_core_color_mix(theme->control_border, accent, (unsigned)hover),
                      accent,
                      (unsigned)pressed);
        colors.border = picker_border(theme, appearance->high_contrast, colors.border, colors.fill);
    }
    if (mask & TKUI_STYLE_BORDER)
    {
        colors.border = style->border;
    }
    if (appearance->enabled && appearance->invalid)
    {
        colors.border =
            tkui_core_validation_border_color(theme->error, colors.fill, appearance->high_contrast);
    }
    return colors;
}
