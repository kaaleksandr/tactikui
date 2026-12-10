/** @file tkui_slider_visual.c @brief Slider geometry without windows and font backend. */
#include "tkui_slider_visual.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Checks the neutral boundary on the three surfaces of the runner.
 * @param border The RGB contour to be checked.
 * @param fill A plain RGB runner fill.
 * @param pressed RGB fill of the pressed runner.
 * @param background Actual RGB background of the slider.
 * @return 1 if the contrast is not less than 3:1 on all surfaces, otherwise 0.
 */
static int slider_border_visible(tkui_color border,
                                 tkui_color fill,
                                 tkui_color pressed,
                                 tkui_color background)
{
    return tkui_color_contrast(border, fill) >= 3.0 &&
           tkui_color_contrast(border, pressed) >= 3.0 &&
           tkui_color_contrast(border, background) >= 3.0;
}

/**
 * @brief Picks the previous neutral border of the light runner on a dark surface.
 * @param appearance Valid snapshot; not NULL.
 * @param fill RGB plain fill runner.
 * @return The first distinguishable mixed color or control_border of the theme in the absence of a solution.
 */
static tkui_color slider_neutral_border(const tkui_slider_appearance *appearance, tkui_color fill)
{
    unsigned amount;
    for (amount = 0; amount <= 255; ++amount)
    {
        tkui_color candidate = tkui_core_color_mix(
            appearance->theme->control_border, appearance->theme->surface, amount);
        tkui_color pressed = tkui_core_color_mix(fill, candidate, 16);
        if (slider_border_visible(candidate, fill, pressed, appearance->background))
        {
            return candidate;
        }
    }
    return appearance->theme->control_border;
}

/**
 * @brief Apply an explicit or false border over the selected state color.
 * @param appearance Valid snapshot; not NULL.
 * @param fallback RGB border of theme/state.
 * @return RGB error limit, explicit style or fallback with system color priority in HC.
 */
static tkui_color slider_border(const tkui_slider_appearance *appearance, tkui_color fallback)
{
    if (appearance->invalid && appearance->enabled)
    {
        tkui_color surface = appearance->style->override_mask & TKUI_STYLE_BACKGROUND
                                 ? appearance->style->background
                                 : appearance->theme->surface;
        return tkui_core_validation_border_color(
            appearance->theme->error, surface, appearance->high_contrast);
    }
    return !appearance->high_contrast && (appearance->style->override_mask & TKUI_STYLE_BORDER)
               ? appearance->style->border
               : fallback;
}

/**
 * @brief Mixes the track and runner states and uses a neutral fill for recessed tracks.
 * @param appearance Valid borrowed image; not NULL, theme/style not NULL.
 * @param hover_amount Guidance ratio 0..255.
 * @param pressed_amount Pressure ratio 0..255.
 * @return RGB palette without ownership and modification of input data.
 */
tkui_slider_colors tkui_core_slider_colors(const tkui_slider_appearance *appearance,
                                           int hover_amount,
                                           int pressed_amount)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_slider_colors colors;
    int own_background =
        !appearance->high_contrast && (style->override_mask & TKUI_STYLE_BACKGROUND);
    colors.track =
        !appearance->high_contrast && theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC
            ? theme->surface
            : theme->control_border;
    colors.track_border = slider_border(appearance, theme->control_border);
    colors.active =
        appearance->enabled ? (own_background ? style->background : theme->accent) : theme->muted;
    colors.knob = theme->disabled;
    colors.knob_border = colors.track_border;
    if (appearance->enabled)
    {
        if (appearance->high_contrast || own_background)
        {
            colors.knob =
                own_background
                    ? style->background
                    : tkui_core_color_mix(
                          tkui_core_color_mix(theme->accent, theme->hover, (unsigned)hover_amount),
                          theme->pressed,
                          (unsigned)pressed_amount);
        }
        else
        {
            int dark = tkui_color_contrast(theme->background, 0xffffff) >
                       tkui_color_contrast(theme->background, 0);
            tkui_color normal = dark ? theme->text : theme->surface_raised;
            tkui_color neutral = slider_neutral_border(appearance, normal);
            tkui_color pressed = tkui_core_color_mix(normal, neutral, 16);
            tkui_color accent = theme->accent;
            if (!slider_border_visible(accent, normal, pressed, appearance->background))
            {
                accent = neutral;
            }
            colors.knob = tkui_core_color_mix(normal, pressed, (unsigned)pressed_amount);
            colors.knob_border = slider_border(
                appearance,
                tkui_core_color_mix(tkui_core_color_mix(neutral, accent, (unsigned)hover_amount),
                                    accent,
                                    (unsigned)pressed_amount));
        }
    }
    return colors;
}

/**
 * @brief Selects a crosshair palette without expensive border selection.
 * @param appearance Valid borrowed image; not NULL, theme/style not NULL.
 * @param selected A non-zero value sets the current/preliminary mark.
 * @return RGB caption, interpolation and highlighting colors without changing the model and allocations.
 */
tkui_slider_tick_colors tkui_core_slider_tick_colors(const tkui_slider_appearance *appearance,
                                                     int selected)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_slider_tick_colors colors;
    int own_text = !appearance->high_contrast && (style->override_mask & TKUI_STYLE_TEXT);
    colors.tick =
        appearance->enabled ? slider_border(appearance, theme->control_border) : theme->muted;
    colors.text = appearance->enabled ? (own_text ? style->text : theme->text) : theme->muted;
    colors.selection = theme->disabled;
    if (selected && appearance->enabled)
    {
        if (appearance->high_contrast)
        {
            colors.selection = theme->accent;
            colors.text = theme->accent_text;
        }
        else
        {
            tkui_color surface =
                style->override_mask & TKUI_STYLE_BACKGROUND ? style->background : theme->surface;
            colors.selection = tkui_core_color_mix(surface, theme->accent, 40);
            if (!own_text)
            {
                colors.text =
                    tkui_core_contrast_color(theme, 0, colors.text, colors.selection, 4.5);
            }
        }
    }
    return colors;
}

/**
 * @brief Limits the non-negative size above.
 * @param value A non-negative size in pixels.
 * @param limit The non-negative limit in pixels.
 * @return The smallest value represented in int when limit<=INT_MAX.
 */
static int slider_limit(int64_t value, int limit)
{
    return value < limit ? (int)value : limit;
}

/**
 * @brief Checks the general size and range settings.
 * @param input The borrowed snapshot is either NULL.
 * @return 1 for permissible settings; 0 for NULL, negative sizes, or incorrect scale.
 */
static int slider_valid(const tkui_slider_layout_input *input)
{
    return input && input->minimum <= input->maximum && input->tick_placement >= 0 &&
           input->tick_placement <= 3 && input->label_width >= 0 && input->font_height >= 0 &&
           input->label_count >= 0 && input->padding >= 0 && input->diameter >= 0 &&
           input->thickness >= 0 && input->tick_gap >= 0 && input->tick_length >= 0 &&
           input->label_gap >= 0 && input->preferred_axis >= 0 && input->preferred_lane >= 0 &&
           input->preferred_tick_reserve >= 0 && input->label_spacing >= 0;
}

/**
 * @brief Counts sides with visible intersections.
 * @param input Valid snapshot; not NULL.
 * @return Zero to two sides; hidden intersections do not reserve space.
 */
static int slider_sides(const tkui_slider_layout_input *input)
{
    return input->ticks_visible ? !!(input->tick_placement & TKUI_SLIDER_TICKS_BEFORE) +
                                      !!(input->tick_placement & TKUI_SLIDER_TICKS_AFTER)
                                : 0;
}

/**
 * @brief Calculates natural dimensions in extended arithmetic.
 * @param input A valid snapshot of physical size; not NULL.
 * @param width Required output width, no overlap between input and height.
 * @param height Required output height, without overlapping input and width.
 * @return 1 on success; 0 preserves outputs on false arguments.
 */
int tkui_core_slider_measure(const tkui_slider_layout_input *input, int *width, int *height)
{
    int sides;
    int64_t axis, lane, reserve = 0;
    if (!slider_valid(input) || !width || !height || width == height)
    {
        return 0;
    }
    sides = slider_sides(input);
    axis = input->preferred_axis;
    lane = input->preferred_lane;
    if (sides)
    {
        reserve = input->preferred_tick_reserve;
        if (input->label_count)
        {
            reserve += (int64_t)input->label_gap +
                       (input->vertical ? input->label_width : input->font_height);
        }
    }
    if (input->vertical && input->label_count > 1)
    {
        int64_t label_axis =
            (input->label_count - 1) * ((int64_t)input->font_height + input->label_spacing) +
            input->font_height;
        if (label_axis > axis)
        {
            axis = label_axis;
        }
    }
    if (!input->vertical && input->label_width > axis)
    {
        axis = input->label_width;
    }
    /* Saturate before adding padding: the number of captions can give almost INT64_MAX. */
    axis = slider_limit(axis, INT_MAX);
    lane = slider_limit(lane + sides * reserve, INT_MAX);
    *width = slider_limit((input->vertical ? lane : axis) + 2LL * input->padding, INT_MAX);
    *height = slider_limit((input->vertical ? axis : lane) + 2LL * input->padding, INT_MAX);
    return 1;
}

/**
 * @brief Calculates geometry within bounds with safe intermediate dimensions.
 * @param input Not NULL; physical size, font metrics, and position without ownership.
 * @param result Non-NULL, atomic output; input overlap allowed.
 * @return 1 on success; 0 leaves the output unchanged on incorrect input.
 */
int tkui_core_slider_layout(const tkui_slider_layout_input *input, tkui_slider_placement *result)
{
    tkui_slider_placement next;
    tkui_core_rect lane;
    int width, height, horizontal_padding, vertical_padding, sides;
    int cross_extent, axis_extent, minimum_lane, margin, half, thickness, position;
    int64_t wide_width, wide_height, reserve;
    if (!slider_valid(input) || !result)
    {
        return 0;
    }
    wide_width = (int64_t)input->bounds.right - input->bounds.left;
    wide_height = (int64_t)input->bounds.bottom - input->bounds.top;
    if (wide_width < 0 || wide_width > INT_MAX || wide_height < 0 || wide_height > INT_MAX)
    {
        return 0;
    }
    width = (int)wide_width;
    height = (int)wide_height;
    sides = slider_sides(input);
    horizontal_padding = slider_limit(input->padding, width / 2);
    vertical_padding = slider_limit(input->padding, height / 2);
    memset(&next, 0, sizeof(next));
    next.vertical = !!input->vertical;
    next.font_height = input->font_height;
    if (input->label_count && height > 0)
    {
        int64_t label_space =
            input->vertical ? input->font_height : (int64_t)sides * input->font_height;
        int available = height > label_space ? (int)((height - label_space) / 2) : 0;
        vertical_padding = slider_limit(vertical_padding, available);
    }
    next.content = input->bounds;
    next.content.left += horizontal_padding;
    next.content.right -= horizontal_padding;
    next.content.top += vertical_padding;
    next.content.bottom -= vertical_padding;
    lane = next.content;
    next.label_extent =
        input->label_count ? (input->vertical ? input->label_width : input->font_height) : 0;
    next.tick_gap = input->tick_gap;
    next.tick_length = input->tick_length;
    next.label_gap = input->label_gap;
    reserve = sides ? (int64_t)next.tick_gap + next.tick_length : 0;
    if (sides && next.label_extent)
    {
        reserve += (int64_t)next.label_gap + next.label_extent;
    }
    cross_extent = input->vertical ? lane.right - lane.left : lane.bottom - lane.top;
    minimum_lane = slider_limit(input->diameter, cross_extent);
    if (sides && input->label_count && !input->vertical)
    {
        int available_spacing;
        minimum_lane = cross_extent >= (int64_t)sides * input->font_height + input->thickness
                           ? input->thickness
                           : 0;
        available_spacing = (cross_extent - minimum_lane) / sides - input->font_height;
        if (available_spacing < 0)
        {
            available_spacing = 0;
        }
        if (available_spacing < (int64_t)next.tick_gap + next.tick_length + next.label_gap)
        {
            next.tick_length = slider_limit(next.tick_length, available_spacing);
            available_spacing -= next.tick_length;
            next.label_gap = slider_limit(next.label_gap, available_spacing);
            available_spacing -= next.label_gap;
            next.tick_gap = slider_limit(next.tick_gap, available_spacing);
            reserve = (int64_t)next.font_height + next.tick_length + next.label_gap + next.tick_gap;
        }
    }
    if (sides)
    {
        reserve = slider_limit(reserve, (cross_extent - minimum_lane) / sides);
    }
    if (input->vertical)
    {
        if (input->tick_placement & TKUI_SLIDER_TICKS_BEFORE)
        {
            lane.left += (int)reserve;
        }
        if (input->tick_placement & TKUI_SLIDER_TICKS_AFTER)
        {
            lane.right -= (int)reserve;
        }
    }
    else
    {
        if (input->tick_placement & TKUI_SLIDER_TICKS_BEFORE)
        {
            lane.top += (int)reserve;
        }
        if (input->tick_placement & TKUI_SLIDER_TICKS_AFTER)
        {
            lane.bottom -= (int)reserve;
        }
    }
    cross_extent = input->vertical ? lane.right - lane.left : lane.bottom - lane.top;
    axis_extent = input->vertical ? lane.bottom - lane.top : lane.right - lane.left;
    next.diameter =
        slider_limit(input->diameter, cross_extent < axis_extent ? cross_extent : axis_extent);
    margin = next.diameter;
    if (input->label_count)
    {
        int label_margin = input->vertical ? input->font_height : input->label_width;
        if (label_margin > margin)
        {
            margin = label_margin;
        }
    }
    margin = slider_limit(margin, axis_extent);
    next.axis_start = (input->vertical ? lane.top : lane.left) + margin / 2;
    next.axis_end = (input->vertical ? lane.bottom : lane.right) - (margin - margin / 2);
    thickness = slider_limit(input->thickness, cross_extent);
    half = next.diameter / 2;
    position = tkui_core_progress_value_pixels(
        input->minimum, input->maximum, input->value, next.axis_end - next.axis_start);
    if (input->reversed)
    {
        position = next.axis_end - next.axis_start - position;
    }
    if (input->vertical)
    {
        next.center = next.axis_end - position;
        next.track.left = lane.left + (cross_extent - thickness) / 2;
        next.track.right = next.track.left + thickness;
        next.track.top = next.axis_start;
        next.track.bottom = next.axis_end;
        next.knob.left = lane.left + (cross_extent - next.diameter) / 2;
        next.knob.right = next.knob.left + next.diameter;
        next.knob.top = next.center - half;
        next.knob.bottom = next.knob.top + next.diameter;
    }
    else
    {
        next.center = next.axis_start + position;
        next.track.left = next.axis_start;
        next.track.right = next.axis_end;
        next.track.top = lane.top + (cross_extent - thickness) / 2;
        next.track.bottom = next.track.top + thickness;
        next.knob.left = next.center - half;
        next.knob.right = next.knob.left + next.diameter;
        next.knob.top = lane.top + (cross_extent - next.diameter) / 2;
        next.knob.bottom = next.knob.top + next.diameter;
    }
    memcpy(result, &next, sizeof(next));
    return 1;
}
