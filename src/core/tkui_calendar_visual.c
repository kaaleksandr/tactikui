/** @file tkui_calendar_visual.c @brief Common Calendar colors with custom style. */
#include "tkui_calendar_visual.h"

tkui_calendar_palette tkui_core_calendar_palette(const tkui_theme *theme,
                                                 const tkui_style *style,
                                                 int high_contrast,
                                                 int enabled)
{
    tkui_calendar_palette palette;
    unsigned mask = high_contrast ? 0 : style->override_mask;
    palette.enabled = enabled != 0;
    palette.high_contrast = high_contrast != 0;
    palette.custom_text = (mask & TKUI_STYLE_TEXT) != 0;
    palette.background = !enabled                       ? theme->disabled
                         : mask & TKUI_STYLE_BACKGROUND ? style->background
                                                        : theme->surface;
    palette.raised = mask & TKUI_STYLE_BACKGROUND ? style->background : theme->surface_raised;
    palette.border = mask & TKUI_STYLE_BORDER ? style->border : theme->control_border;
    palette.text = !enabled ? theme->muted : palette.custom_text ? style->text : theme->text;
    palette.muted = theme->muted;
    if (enabled && !(mask & TKUI_STYLE_BORDER))
    {
        palette.border =
            tkui_core_contrast_color(theme, high_contrast, palette.border, palette.background, 3.0);
    }
    if (enabled && !palette.custom_text)
    {
        palette.text =
            tkui_core_contrast_color(theme, high_contrast, palette.text, palette.background, 4.5);
    }
    /* The same soft accent portion as the previous native string and date highlighting. */
    palette.selection =
        high_contrast ? theme->accent : tkui_core_color_mix(palette.background, theme->accent, 40);
    palette.selection_text = high_contrast ? theme->accent_text : palette.text;
    return palette;
}

tkui_color tkui_core_calendar_fill(const tkui_calendar_palette *palette,
                                   int available,
                                   int hover,
                                   int pressed)
{
    if (!palette->enabled || !available)
    {
        return palette->background;
    }
    return tkui_core_color_mix(
        tkui_core_color_mix(palette->background, palette->raised, (unsigned)hover),
        palette->raised,
        (unsigned)pressed);
}

tkui_calendar_cell_colors tkui_core_calendar_cell_colors(const tkui_theme *theme,
                                                         const tkui_calendar_palette *palette,
                                                         const tkui_calendar_cell_visual *visual)
{
    tkui_calendar_cell_colors colors;
    int available = palette->enabled && visual->available;
    colors.fill = tkui_core_calendar_fill(palette, available, visual->hover, visual->pressed);
    colors.text = available ? palette->text : palette->muted;
    if (available && visual->adjacent && !palette->custom_text)
    {
        colors.text = palette->muted;
    }
    colors.border = colors.fill;
    if (visual->selected)
    {
        if (available)
        {
            colors.fill = palette->selection;
            colors.text = palette->selection_text;
        }
        colors.border = palette->border;
    }
    else if (visual->marked)
    {
        colors.border = palette->border;
    }
    if (available && visual->focused)
    {
        colors.border = colors.fill;
    }
    if (available && !palette->custom_text)
    {
        colors.text =
            tkui_core_contrast_color(theme, palette->high_contrast, colors.text, colors.fill, 4.5);
    }
    return colors;
}
