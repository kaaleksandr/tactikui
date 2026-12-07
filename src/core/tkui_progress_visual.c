/** @file tkui_progress_visual.c @brief ProgressBar calculations without window and font resources. */
#include "tkui_progress_visual.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Selects the smaller intermediate size without intersecting the coordinates.
 * @param first The first size of int64_t.
 * @param second The second size is int64_t.
 * @return Reduces the value without changing the arguments.
 */
static int64_t progress_min(int64_t first, int64_t second)
{
    return first < second ? first : second;
}

/**
 * @brief Continues the overall cycle from the saved phase, considering short mark overflow.
 * @param phase Saved phase milliseconds; arbitrary uint32_t is normalized.
 * @param started The start time in milliseconds modulo 2^32.
 * @param active A non-zero value allows phase advancement.
 * @param now Current monotonous mark; active interval shorter than 2^32 milliseconds.
 * @return Phase within 1600ms; resources and inputs remain unchanged.
 */
uint32_t tkui_core_progress_phase(uint32_t phase, uint32_t started, int active, uint32_t now)
{
    return (phase % 1600 + (active ? (now - started) % 1600 : 0)) % 1600;
}

/**
 * @brief Converts an arbitrary int range to length with half rounding up.
 * @param minimum Lower inclusion limit.
 * @param maximum Upper inclusion limit; no greater than INT_MAX.
 * @param value A value that is limited by a range.
 * @param extent Physical length; negative returns zero.
 * @return Length 0..extent; empty and incorrect ranges return zero.
 */
int tkui_core_progress_value_pixels(int minimum, int maximum, int value, int extent)
{
    uint64_t position, span;
    if (maximum <= minimum || value <= minimum || extent <= 0)
    {
        return 0;
    }
    if (value >= maximum)
    {
        return extent;
    }
    position = (uint64_t)((int64_t)value - minimum);
    span = (uint64_t)((int64_t)maximum - minimum);
    /* (2^32-1)*(2^31-1) and the rounding product are placed in uint64_t. */
    return (int)((position * (unsigned)extent + span / 2) / span);
}

/**
 * @brief Calculates track/active in int64_t and publishes only the verified snapshot.
 * @param input Borrowing physical dimensions and values; not NULL.
 * @param result Required output, including alias input; error saves its bytes.
 * @return 1 for success; 0 for incorrect size/range or width/height above INT_MAX.
 */
int tkui_core_progress_layout(const tkui_progress_layout_input *input,
                              tkui_progress_placement *result)
{
    tkui_progress_placement next;
    int64_t width, height, horizontal, vertical, content_top, content_height, thickness;
    int active_width, offset = 0;
    if (!input || !result || input->padding < 0 || input->font_height < 0 ||
        input->track_thickness < 0 || input->radius < 0 || input->minimum > input->maximum)
    {
        return 0;
    }
    width = (int64_t)input->bounds.right - input->bounds.left;
    height = (int64_t)input->bounds.bottom - input->bounds.top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    horizontal = progress_min(input->padding, width / 2);
    vertical = progress_min(input->padding, height / 2);
    content_top = input->bounds.top + vertical;
    content_height = height - 2 * vertical;
    if (input->show_text && input->font_height > content_height)
    {
        /* The height of the component is given to the font by means of vertical padding, without reducing it. */
        content_height = progress_min(input->font_height, height);
        content_top = input->bounds.top + (height - content_height) / 2;
    }
    thickness =
        input->show_text ? content_height : progress_min(input->track_thickness, content_height);
    next.track.left = (int)(input->bounds.left + horizontal);
    next.track.right = (int)(input->bounds.right - horizontal);
    next.track.top = (int)(content_top + (content_height - thickness) / 2);
    next.track.bottom = (int)(next.track.top + thickness);
    next.radius = (int)progress_min(input->radius, thickness / 2);
    next.percentage =
        tkui_core_progress_value_pixels(input->minimum, input->maximum, input->value, 100);
    active_width = next.track.right - next.track.left;
    next.active = next.track;
    if (input->indeterminate && active_width > 0)
    {
        int segment = active_width / 3;
        unsigned phase = input->phase % 1600;
        if (segment < 1)
        {
            segment = 1;
        }
        if (phase > 800)
        {
            phase = 1600 - phase;
        }
        offset = (int)(((int64_t)(active_width - segment) * phase + 400) / 800);
        active_width = segment;
    }
    else
    {
        active_width = tkui_core_progress_value_pixels(
            input->minimum, input->maximum, input->value, active_width);
    }
    next.active.left += offset;
    next.active.right = next.active.left + active_width;
    /* Byte publishing stores the authorized alias of the different input and output types. */
    memcpy(result, &next, sizeof(next));
    return 1;
}

/**
 * @brief Enables normal/disabled colors and independent text contrast over track/fill.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param high_contrast A non-zero value excludes custom colors.
 * @param enabled A non-zero value allows accent and its explicit BACKGROUND override.
 * @return RGB palette; the normal explicit TEXT is preserved on both surfaces.
 */
tkui_progress_colors tkui_core_progress_colors(const tkui_theme *theme,
                                               const tkui_style *style,
                                               int high_contrast,
                                               int enabled)
{
    tkui_progress_colors colors;
    colors.track = theme->surface;
    colors.border = theme->control_border;
    colors.fill = enabled ? theme->accent : theme->muted;
    if (!high_contrast)
    {
        if (style->override_mask & TKUI_STYLE_BORDER)
        {
            colors.border = style->border;
        }
        if (enabled && (style->override_mask & TKUI_STYLE_BACKGROUND))
        {
            colors.fill = style->background;
        }
    }
    colors.on_track = tkui_core_contrast_color(
        theme, high_contrast, enabled ? theme->text : theme->muted, colors.track, 4.5);
    colors.on_fill =
        tkui_core_contrast_color(theme, high_contrast, theme->accent_text, colors.fill, 4.5);
    if (!high_contrast && (style->override_mask & TKUI_STYLE_TEXT))
    {
        colors.on_track = colors.on_fill = style->text;
    }
    return colors;
}
