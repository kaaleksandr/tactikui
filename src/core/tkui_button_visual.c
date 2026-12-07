/** @file tkui_button_visual.c @brief Common button palette from the previous Windows renderer. */
#include "tkui_button_visual.h"

/**
 * @brief Counts the fill from the same for all backend variants and transition rates.
 * @param appearance Borrowed valid image, theme/style not NULL.
 * @param hover_amount Share hover 0..255.
 * @param pressed_amount Share pressed 0..255.
 * @return RGB fill with the previous integer rounding blend.
 */
tkui_color tkui_core_button_fill(const tkui_button_appearance *appearance,
                                 int hover_amount,
                                 int pressed_amount)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_color normal, hover, pressed;
    if (!appearance->enabled)
    {
        return theme->disabled;
    }
    if (appearance->variant != TKUI_BUTTON_PRIMARY && !appearance->selected)
    {
        if (appearance->high_contrast)
        {
            normal = theme->surface;
            hover = theme->accent;
            pressed = theme->accent;
        }
        else if (appearance->variant == TKUI_BUTTON_SUBTLE)
        {
            normal = style->override_mask & TKUI_STYLE_BACKGROUND ? style->background
                                                                  : appearance->parent_background;
            hover = tkui_core_color_mix(normal, theme->text, 16);
            pressed = tkui_core_color_mix(normal, theme->text, 32);
        }
        else if (style->override_mask & TKUI_STYLE_BACKGROUND)
        {
            normal = style->background;
            hover = tkui_core_color_mix(normal, theme->control_border, 16);
            pressed = tkui_core_color_mix(normal, theme->control_border, 32);
        }
        else
        {
            normal = theme->surface;
            hover = theme->surface_raised;
            pressed = tkui_core_color_mix(hover, theme->control_border, 32);
        }
    }
    else
    {
        normal = theme->accent;
        hover = theme->hover;
        pressed = theme->pressed;
        if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_BACKGROUND))
        {
            normal = style->background;
            hover = style->background;
            pressed = style->background;
        }
    }
    return tkui_core_color_mix(tkui_core_color_mix(normal, hover, (unsigned)hover_amount),
                               pressed,
                               (unsigned)pressed_amount);
}

/**
 * @brief Selects text by variant, state, and actual interpolation.
 * @param appearance Borrowed valid image, theme/style not NULL.
 * @param fill The RGB fill on which the text is drawn.
 * @return RGB text; disabled uses muted, plain plain TEXT is not corrected.
 */
tkui_color tkui_core_button_text(const tkui_button_appearance *appearance, tkui_color fill)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_color text = theme->text;
    if (!appearance->enabled)
    {
        return theme->muted;
    }
    if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_TEXT))
    {
        return style->text;
    }
    if (appearance->variant == TKUI_BUTTON_PRIMARY || appearance->selected)
    {
        text = theme->accent_text;
        if (!appearance->high_contrast && !(style->override_mask & TKUI_STYLE_BACKGROUND) &&
            fill != theme->accent &&
            tkui_color_contrast(fill, theme->text) > tkui_color_contrast(fill, theme->accent_text))
        {
            text = theme->text;
        }
    }
    return tkui_core_contrast_color(theme, appearance->high_contrast, text, fill, 4.5);
}

/**
 * @brief Calculates the frame with the previous priority validation, HC and explicit BORDER.
 * @param appearance Borrowed valid image, theme/style not NULL.
 * @param fill RGB fill button.
 * @return RGB frame; Secondary preserves the distinctiveness, Primary/Subtle – decorative geometry.
 */
tkui_color tkui_core_button_border(const tkui_button_appearance *appearance, tkui_color fill)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_color border = theme->control_border;
    if (appearance->invalid && appearance->enabled)
    {
        tkui_color surface =
            style->override_mask & TKUI_STYLE_BACKGROUND ? style->background : theme->surface;
        return tkui_core_validation_border_color(theme->error, surface, appearance->high_contrast);
    }
    if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_BORDER))
    {
        return style->border;
    }
    if (!appearance->high_contrast && appearance->variant == TKUI_BUTTON_SUBTLE)
    {
        border = fill;
    }
    else if (!appearance->high_contrast && appearance->variant == TKUI_BUTTON_PRIMARY &&
             !appearance->selected)
    {
        border = fill;
        if (appearance->enabled && !(style->override_mask & TKUI_STYLE_BACKGROUND))
        {
            border = tkui_core_color_mix(fill, 0, 28);
            if (tkui_color_contrast(border, appearance->background) < 3.0)
            {
                border = theme->control_border;
            }
        }
    }
    else if (appearance->enabled)
    {
        border = tkui_core_contrast_color(theme, appearance->high_contrast, border, fill, 3.0);
    }
    return border;
}

/**
 * @brief Adds soft light from above, while maintaining the text and frame distinctiveness.
 * @param appearance Borrowed valid image, theme/style not NULL.
 * @param fill RGB fill after allowing state transitions.
 * @param pressed Pressure ratio 0..255; at 255 the surface becomes flat.
 * @return Upper RGB color at least as bright as fill. Returns fill for overrides, high contrast,
 * disabled and subtle buttons, and when blending cannot preserve contrast.
 */
tkui_color tkui_core_button_top(const tkui_button_appearance *appearance,
                                tkui_color fill,
                                int pressed)
{
    tkui_color text, border, light;
    double fill_brightness;
    unsigned amount = (unsigned)(20 * (255 - pressed) / 255);
    if (amount == 0 || !appearance->enabled || appearance->high_contrast ||
        appearance->variant == TKUI_BUTTON_SUBTLE ||
        (appearance->style->override_mask &
         (TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER)))
    {
        return fill;
    }
    text = tkui_core_button_text(appearance, fill);
    border = tkui_core_button_border(appearance, fill);
    fill_brightness = tkui_color_contrast(fill, 0);
    /* In the dark theme, the raised surface is darker than the accent: the brighter of the semantic
       colors serves as the light source, otherwise the top would become depressed. */
    light = tkui_color_contrast(appearance->theme->text, 0) >
                    tkui_color_contrast(appearance->theme->surface_raised, 0)
                ? appearance->theme->text
                : appearance->theme->surface_raised;
    while (amount > 0)
    {
        tkui_color top = tkui_core_color_mix(fill, light, amount);
        /* Rounding the RGB blend can darken saturated fills even with a brighter source. */
        if (tkui_color_contrast(top, 0) >= fill_brightness &&
            tkui_color_contrast(text, top) >= 4.5 &&
            (appearance->variant != TKUI_BUTTON_SECONDARY || appearance->invalid ||
             tkui_color_contrast(border, top) >= 3.0))
        {
            return top;
        }
        amount /= 2;
    }
    return fill;
}

/**
 * @brief Picks the semantic text of the reference on the actual surface.
 * @param appearance Borrowed valid image, theme/style not NULL.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return RGB text with previous rounding; plain TEXT and disabled are not adjusted.
 */
tkui_color tkui_core_hyperlink_text(const tkui_button_appearance *appearance,
                                    int hover,
                                    int pressed)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_color text;
    if (!appearance->enabled)
    {
        return theme->muted;
    }
    if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_TEXT))
    {
        return style->text;
    }
    text = tkui_core_color_mix(theme->accent, theme->hover, (unsigned)hover);
    text = tkui_core_color_mix(text, theme->pressed, (unsigned)pressed);
    return tkui_core_contrast_color(
        theme, appearance->high_contrast, text, appearance->background, 4.5);
}

/**
 * @brief Preserves the previous Hyperlink border and error priority.
 * @param appearance Borrowing a valid image with non-zero theme/style.
 * @return RGB borders; HC ignores explicit BORDER, validation uses system palette.
 */
tkui_color tkui_core_hyperlink_border(const tkui_button_appearance *appearance)
{
    if (appearance->invalid && appearance->enabled)
    {
        /* The error surface is the same as the old render_color for all components. */
        tkui_color surface = appearance->style->override_mask & TKUI_STYLE_BACKGROUND
                                 ? appearance->style->background
                                 : appearance->theme->surface;
        return tkui_core_validation_border_color(
            appearance->theme->error, surface, appearance->high_contrast);
    }
    return !appearance->high_contrast && (appearance->style->override_mask & TKUI_STYLE_BORDER)
               ? appearance->style->border
               : appearance->background;
}
