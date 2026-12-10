/** @file tkui_toggle_visual.c @brief General visual model of ToggleSwitch on C99. */
#include "tkui_toggle_visual.h"
#include <limits.h>

/**
 * @brief Selects the smaller of two safe intermediate sizes.
 * @param first The first size or coordinate in the int64_t range.
 * @param second The second size or coordinate in the int64_t range.
 * @return A smaller value without arithmetic overflow.
 */
static int64_t toggle_min(int64_t first, int64_t second)
{
    return first < second ? first : second;
}

/**
 * @brief Mix the state of hover, then pressed the general RGB function.
 * @param normal The base RGB color.
 * @param hover_color RGB color guidance.
 * @param pressed_color RGB color of the button.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return Mixed RGB without changing the original colors.
 */
static tkui_color toggle_state(
    tkui_color normal, tkui_color hover_color, tkui_color pressed_color, int hover, int pressed)
{
    return tkui_core_color_mix(tkui_core_color_mix(normal, hover_color, (unsigned)hover),
                               pressed_color,
                               (unsigned)pressed);
}

/**
 * @brief Resolves the ToggleSwitch colors, including a neutral thumb for neumorphic tracks.
 * @param appearance Borrowed verified image; theme/style is not NULL.
 * @param on_amount Inclusion ratio 0..255.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return RGB palette without allocations and OS references.
 */
tkui_toggle_colors tkui_core_toggle_colors(const tkui_toggle_appearance *appearance,
                                           int on_amount,
                                           int hover,
                                           int pressed)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_toggle_colors colors;
    int custom_background =
        !appearance->high_contrast && (style->override_mask & TKUI_STYLE_BACKGROUND);
    if (appearance->enabled)
    {
        tkui_color off_fill = toggle_state(theme->surface,
                                           tkui_core_color_mix(theme->surface, theme->accent, 16),
                                           tkui_core_color_mix(theme->surface, theme->accent, 32),
                                           hover,
                                           pressed);
        tkui_color on_fill =
            toggle_state(theme->accent, theme->hover, theme->pressed, hover, pressed);
        tkui_color off_thumb =
            tkui_core_contrast_color(theme,
                                     appearance->high_contrast,
                                     theme->text,
                                     custom_background ? style->background : off_fill,
                                     3.0);
        tkui_color on_thumb =
            tkui_core_contrast_color(theme,
                                     appearance->high_contrast,
                                     theme->accent_text,
                                     custom_background ? style->background : on_fill,
                                     3.0);
        int neutral_thumb = !appearance->high_contrast && !custom_background &&
                            theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC;
        tkui_color hover_border = tkui_core_contrast_color(
            theme, appearance->high_contrast, theme->accent, appearance->background, 3.0);
        colors.fill = custom_background
                          ? style->background
                          : tkui_core_color_mix(off_fill, on_fill, (unsigned)on_amount);
        colors.border =
            toggle_state(theme->control_border, hover_border, hover_border, hover, pressed);
        colors.border = tkui_core_contrast_color(
            theme, appearance->high_contrast, colors.border, appearance->background, 3.0);
        colors.text = tkui_core_contrast_color(
            theme, appearance->high_contrast, theme->text, appearance->background, 4.5);
        if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_TEXT))
        {
            colors.text = style->text;
        }
        colors.thumb = neutral_thumb
                           ? theme->surface_raised
                           : tkui_core_color_mix(off_thumb, on_thumb, (unsigned)on_amount);
        /* The contour remains distinct even with close brightness of the mixed runner and track. */
        colors.thumb_border = tkui_core_contrast_color(
            theme,
            appearance->high_contrast,
            neutral_thumb && tkui_color_contrast(colors.thumb, colors.fill) < 3.0
                ? theme->control_border
                : colors.thumb,
            colors.fill,
            3.0);
    }
    else
    {
        colors.fill = theme->disabled;
        colors.border = colors.thumb = colors.thumb_border = colors.text = theme->muted;
    }
    if (appearance->invalid && appearance->enabled)
    {
        colors.border = tkui_core_validation_border_color(theme->error,
                                                          custom_background ? style->background
                                                                            : theme->surface,
                                                          appearance->high_contrast);
    }
    else if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_BORDER))
    {
        colors.border = style->border;
    }
    return colors;
}

/**
 * @brief Calculates all geometry in int64_t and publishes only the fully validated result.
 * @param input Borrowing physical settings; not NULL.
 * @param result Required atomic output, including the source snapshot alias.
 * @return 1 for success; 0 for negative sizes, incorrect fraction or too large bounds.
 */
int tkui_core_toggle_layout(const tkui_toggle_layout_input *input, tkui_toggle_placement *result)
{
    tkui_toggle_placement placement;
    int64_t width, height, row_height, header_height, header_gap, horizontal, vertical;
    int64_t available_width, horizontal_margin, vertical_margin, body_top, body_height;
    int64_t track_width, track_height, thumb_inset, thumb_size, thumb_travel, available_height;
    if (!input || !result || input->padding < 0 || input->font_height < 0 ||
        input->track_width < 0 || input->track_height < 0 || input->thumb_inset < 0 ||
        input->focus_margin < 0 || input->content_gap < 0 || input->header_gap < 0 ||
        input->on_amount < 0 || input->on_amount > 255)
    {
        return 0;
    }
    width = (int64_t)input->bounds.right - input->bounds.left;
    height = (int64_t)input->bounds.bottom - input->bounds.top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    row_height = (int64_t)input->track_height + 2 * (int64_t)input->focus_margin;
    if (row_height < input->font_height)
    {
        row_height = input->font_height;
    }
    header_height = input->has_header ? input->font_height : 0;
    header_gap = header_height ? input->header_gap : 0;
    available_height = height - row_height - header_height - header_gap;
    vertical = toggle_min(input->padding, available_height > 0 ? available_height / 2 : 0);
    horizontal = toggle_min(input->padding, width / 2);
    placement.header.left = (int32_t)(input->bounds.left + horizontal);
    placement.header.right = (int32_t)(input->bounds.right - horizontal);
    placement.header.top = (int32_t)(input->bounds.top + vertical);
    placement.header.bottom =
        (int32_t)toggle_min(input->bounds.bottom - vertical, placement.header.top + header_height);
    body_top = toggle_min(input->bounds.bottom - vertical, placement.header.bottom + header_gap);
    body_height = input->bounds.bottom - vertical - body_top;
    available_width = width - 2 * horizontal;
    horizontal_margin = toggle_min(input->focus_margin, available_width / 2);
    vertical_margin = toggle_min(input->focus_margin, body_height / 2);
    track_width = toggle_min(input->track_width, available_width - 2 * horizontal_margin);
    track_height = toggle_min(input->track_height, body_height - 2 * vertical_margin);
    track_height = toggle_min(track_height, track_width / 2);
    placement.track.left = (int32_t)(input->bounds.left + horizontal + horizontal_margin);
    placement.track.right = (int32_t)(placement.track.left + track_width);
    placement.track.top = (int32_t)(body_top + (body_height - track_height) / 2);
    placement.track.bottom = (int32_t)(placement.track.top + track_height);
    placement.focus.left = (int32_t)(placement.track.left - horizontal_margin);
    placement.focus.right = (int32_t)(placement.track.right + horizontal_margin);
    placement.focus.top = (int32_t)(placement.track.top - vertical_margin);
    placement.focus.bottom = (int32_t)(placement.track.bottom + vertical_margin);
    thumb_inset = toggle_min(input->thumb_inset, track_height / 4);
    thumb_size = track_height - 2 * thumb_inset;
    thumb_travel = track_width - 2 * thumb_inset - thumb_size;
    placement.thumb.left = (int32_t)(placement.track.left + thumb_inset +
                                     (thumb_travel * input->on_amount + 127) / 255);
    placement.thumb.right = (int32_t)(placement.thumb.left + thumb_size);
    placement.thumb.top = (int32_t)(placement.track.top + (track_height - thumb_size) / 2);
    placement.thumb.bottom = (int32_t)(placement.thumb.top + thumb_size);
    placement.content.left = (int32_t)toggle_min(input->bounds.right - horizontal,
                                                 (int64_t)placement.focus.right +
                                                     (input->has_content ? input->content_gap : 0));
    placement.content.right = (int32_t)(input->bounds.right - horizontal);
    placement.content.top = (int32_t)body_top;
    placement.content.bottom = (int32_t)(input->bounds.bottom - vertical);
    *result = placement;
    return 1;
}
