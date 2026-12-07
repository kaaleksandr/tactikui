/** @file tkui_menu_visual.c @brief Uniform semantic popup colors with smooth states. */
#include "tkui_menu_visual.h"

/**
 * @brief Preserves the previous soft highlighting of the MenuBar, distinguishing the row background and the highlight surface.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param background RGB background of the entire line after the backend/HC resolution.
 * @param high_contrast A non-zero value excludes custom colors.
 * @param enabled Total availability of the header and ancestors.
 * @param opened A non-zero value locks the selection of the open submenu.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return RGB palette without allocations; disabled uses muted and default background.
 */
tkui_menu_colors tkui_core_menu_bar_colors(const tkui_theme *theme,
                                           const tkui_style *style,
                                           tkui_color background,
                                           int high_contrast,
                                           int enabled,
                                           int opened,
                                           int hover,
                                           int pressed)
{
    tkui_menu_colors colors;
    tkui_color highlight_surface, highlight;
    colors.background = colors.border = colors.fill = background;
    colors.text = theme->muted;
    if (!enabled)
    {
        return colors;
    }
    highlight_surface = !high_contrast && (style->override_mask & TKUI_STYLE_BACKGROUND)
                            ? style->background
                            : theme->surface;
    highlight =
        high_contrast ? theme->accent : tkui_core_color_mix(highlight_surface, theme->accent, 40);
    colors.fill = opened ? highlight : tkui_core_color_mix(background, highlight, (unsigned)hover);
    colors.fill = tkui_core_color_mix(
        colors.fill, high_contrast ? highlight : theme->pressed, (unsigned)pressed);
    if (high_contrast && (opened || hover || pressed))
    {
        colors.text = theme->accent_text;
    }
    else
    {
        colors.text = tkui_core_contrast_color(theme, high_contrast, theme->text, colors.fill, 4.5);
        if (!high_contrast && (style->override_mask & TKUI_STYLE_TEXT))
        {
            colors.text = style->text;
        }
    }
    return colors;
}

/**
 * @brief Calculates the palette of the string with the old Windows renderer formulas.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param high_contrast A non-zero value excludes custom colors.
 * @param own_text A non-zero value allows TEXT owner on panel rows.
 * @param enabled The total availability of the row and ancestors, 0 or 1.
 * @param selected A non-zero value locks the selection independently of hover.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return RGB snapshot of the panel/row; no memory allocated, no inputs changed.
 */
tkui_menu_colors tkui_core_menu_colors(const tkui_theme *theme,
                                       const tkui_style *style,
                                       int high_contrast,
                                       int own_text,
                                       int enabled,
                                       int selected,
                                       int hover,
                                       int pressed)
{
    tkui_menu_colors colors;
    tkui_color highlight, down;
    colors.background = !high_contrast && (style->override_mask & TKUI_STYLE_BACKGROUND)
                            ? style->background
                            : theme->surface;
    colors.border = !high_contrast && (style->override_mask & TKUI_STYLE_BORDER) ? style->border
                                                                                 : theme->border;
    colors.fill = colors.background;
    if (!enabled)
    {
        colors.text = theme->muted;
        return colors;
    }
    highlight =
        high_contrast ? theme->accent : tkui_core_color_mix(colors.background, theme->accent, 40);
    down =
        high_contrast ? theme->accent : tkui_core_color_mix(highlight, theme->control_border, 24);
    colors.fill =
        selected ? highlight : tkui_core_color_mix(colors.background, highlight, (unsigned)hover);
    colors.fill = tkui_core_color_mix(colors.fill, down, (unsigned)pressed);
    if (high_contrast && (selected || hover || pressed))
    {
        colors.text = theme->accent_text;
    }
    else
    {
        colors.text = tkui_core_contrast_color(theme, high_contrast, theme->text, colors.fill, 4.5);
        if (!high_contrast && own_text && (style->override_mask & TKUI_STYLE_TEXT))
        {
            colors.text = style->text;
        }
    }
    return colors;
}
