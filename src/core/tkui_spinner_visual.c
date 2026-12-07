/** @file tkui_spinner_visual.c @brief A circular scale geometry without windows and SDK timers. */
#include "tkui_spinner_visual.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Calculates the integer approximation of the sinus in a positive half wave.
 * @param angle 0..180 degrees whole angle.
 * @return Approximate sine at scale 16384 without int32 overflow.
 */
static int spinner_sine_degree(int angle)
{
    int product = angle * (180 - angle);
    return 4 * product * 16384 / (40500 - product);
}

/**
 * @brief Interpolates the direction in increments of one tenth of a degree.
 * @param angle An arbitrary int angle in tenths of degrees, including negative values.
 * @return Sine in 16384 scale with sign-aware; memory and CRT are not used.
 */
int tkui_core_spinner_sine(int angle)
{
    int negative, degree, fraction, first, second;
    angle %= 3600;
    if (angle < 0)
    {
        angle += 3600;
    }
    negative = angle > 1800;
    if (negative)
    {
        angle -= 1800;
    }
    degree = angle / 10;
    fraction = angle % 10;
    first = spinner_sine_degree(degree);
    second = spinner_sine_degree(degree < 180 ? degree + 1 : degree);
    first += (second - first) * fraction / 10;
    return negative ? -first : first;
}

/**
 * @brief Calculates the square, thickness and phase of the arc in safe intermediate coordinates.
 * @param input Borrowing physical size snapshot; not NULL.
 * @param result Atomic output required; overlay on input allowed.
 * @return 1 for success; 0 for incorrect size, indentation, thickness, or no-write range.
 */
int tkui_core_spinner_layout(const tkui_spinner_layout_input *input, tkui_spinner_placement *result)
{
    tkui_spinner_placement next;
    int64_t width, height, horizontal, vertical, diameter, stroke, maximum_stroke;
    if (!input || !result || input->padding < 0 || input->stroke < 0 ||
        input->minimum > input->maximum)
    {
        return 0;
    }
    width = (int64_t)input->bounds.right - input->bounds.left;
    height = (int64_t)input->bounds.bottom - input->bounds.top;
    if (width < 0 || width > INT_MAX || height < 0 || height > INT_MAX)
    {
        return 0;
    }
    horizontal = input->padding < width / 2 ? input->padding : width / 2;
    vertical = input->padding < height / 2 ? input->padding : height / 2;
    width -= 2 * horizontal;
    height -= 2 * vertical;
    diameter = width < height ? width : height;
    next.ring.left = (int)(input->bounds.left + horizontal + (width - diameter) / 2);
    next.ring.top = (int)(input->bounds.top + vertical + (height - diameter) / 2);
    next.ring.right = (int)(next.ring.left + diameter);
    next.ring.bottom = (int)(next.ring.top + diameter);
    stroke = input->stroke ? input->stroke : diameter / 10;
    maximum_stroke = diameter > 4 ? (diameter - 3) / 2 : 1;
    if (stroke < 1)
    {
        stroke = 1;
    }
    if (stroke > maximum_stroke)
    {
        stroke = maximum_stroke;
    }
    /* The central point remains free even with clearly excessive thickness. */
    next.stroke = diameter < 3 ? 0 : (int)stroke;
    next.start = 0;
    if (input->indeterminate)
    {
        next.start = (int)((input->phase % 1600) * 3600 / 1600);
        next.sweep = 1600 + tkui_core_spinner_sine(next.start) * 900 / 16384;
    }
    else
    {
        next.sweep =
            tkui_core_progress_value_pixels(input->minimum, input->maximum, input->value, 3600);
    }
    memcpy(result, &next, sizeof(next));
    return 1;
}

/**
 * @brief Conciliates active arc and track with accessibility and high contrast priority.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param background The actual surface color is RGB.
 * @param high_contrast A non-zero value disables custom colors.
 * @param enabled A non-zero value allows accent or custom TEXT.
 * @return Autonomous active/track colors without changing theme or style.
 */
tkui_spinner_colors tkui_core_spinner_colors(const tkui_theme *theme,
                                             const tkui_style *style,
                                             tkui_color background,
                                             int high_contrast,
                                             int enabled)
{
    tkui_spinner_colors colors;
    colors.active = enabled ? theme->accent : theme->muted;
    colors.track = theme->border;
    if (!high_contrast)
    {
        if (enabled && (style->override_mask & TKUI_STYLE_TEXT))
        {
            colors.active = style->text;
        }
        if (style->override_mask & TKUI_STYLE_BORDER)
        {
            colors.track = style->border;
        }
    }
    if (!enabled)
    {
        colors.track = tkui_core_color_mix(background, colors.track, 128);
    }
    if (high_contrast)
    {
        colors.track = theme->control_border;
    }
    return colors;
}
