/** @file tkui_code_theme.c @brief The semantic palette of the multiline editor. */
#include "tkui_theme.h"
#include <tactik/tkui_code_view.h>

/**
 * @brief Selects the readable tone separately on the normal and active lines.
 * @param theme A valid topic, not NULL.
 * @param color The desired color.
 * @param background Editor background.
 * @param current Background of active row.
 * @param hc High contrast activity.
 * @return Color with contrast text on both surfaces of built-in themes.
 */
static tkui_color code_ink(
    const tkui_theme *theme, tkui_color color, tkui_color background, tkui_color current, int hc)
{
    color = tkui_core_contrast_color(theme, hc, color, background, 4.5);
    return tkui_core_contrast_color(theme, hc, color, current, 4.5);
}

/**
 * @brief Initializes the editor colors from the light, dark or system theme of the application.
 * @param result Mandatory full palette output; belongs to the calling party.
 * @param theme Borrowed valid topic; not NULL.
 * @param high_contrast A non-zero value limits colors to system semantic roles.
 * @return OK or ARGUMENT without changing the result.
 */
tkui_status tkui_code_theme_init(tkui_code_theme *result,
                                 const tkui_theme *theme,
                                 int high_contrast)
{
    /* The pairs are matched for dark and light surfaces; the general function checks contrast. */
    static const tkui_color light[TKUI_CODE_TOKEN_COUNT] = {
        0, 0x7139a0, 0x00685f, 0x8d4f00, 0x256528, 0x546373, 0x85531b, 0x225880
    };
    static const tkui_color dark[TKUI_CODE_TOKEN_COUNT] = {
        0, 0xd5a8ff, 0x78dbce, 0xffbd7c, 0xa7df94, 0xa5b5c3, 0xf2cf88, 0xa5cdff
    };
    unsigned index;
    const tkui_color *accents;
    tkui_code_theme color = { 0 };
    if (!result || !tkui_core_theme_valid(theme))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    accents = ((theme->surface >> 8) & 255) < 128 ? dark : light;
    color.background = theme->surface;
    color.gutter = high_contrast ? theme->surface : theme->background;
    color.current_line =
        high_contrast ? theme->surface : tkui_core_color_mix(theme->surface, theme->accent, 14);
    color.gutter_text =
        tkui_core_contrast_color(theme, high_contrast, theme->muted, color.gutter, 4.5);
    color.border =
        tkui_core_contrast_color(theme, high_contrast, theme->control_border, color.background, 3);
    color.guide = high_contrast ? theme->muted : theme->border;
    color.selection = theme->accent;
    color.selection_text =
        tkui_core_contrast_color(theme, high_contrast, theme->accent_text, color.selection, 4.5);
    color.caret = code_ink(theme, theme->text, color.background, color.current_line, high_contrast);
    color.bracket =
        high_contrast ? theme->focus : tkui_core_color_mix(color.background, theme->accent, 64);
    color.error = tkui_core_validation_border_color(theme->error, color.background, high_contrast);
    color.warning = high_contrast
                        ? theme->text
                        : tkui_core_contrast_color(
                              theme, 0, accents[TKUI_CODE_TOKEN_NUMBER], color.background, 3);
    color.diff =
        high_contrast
            ? theme->text
            : tkui_core_contrast_color(theme, 0, accents[TKUI_CODE_TOKEN_TYPE], color.gutter, 3);
    color.hint = code_ink(theme, theme->muted, color.background, color.current_line, high_contrast);
    for (index = 0; index < TKUI_CODE_TOKEN_COUNT; ++index)
    {
        tkui_color requested = index && !high_contrast ? accents[index] : theme->text;
        color.tokens[index].color =
            code_ink(theme, requested, color.background, color.current_line, high_contrast);
    }
    color.tokens[TKUI_CODE_TOKEN_KEYWORD].bold = 1;
    color.tokens[TKUI_CODE_TOKEN_COMMENT].italic = 1;
    *result = color;
    return TKUI_OK;
}
