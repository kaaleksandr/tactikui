/** @file tkui_number_visual.c @brief The common palette of NumberBox fields and spin buttons. */
#include "tkui_number_visual.h"
#include "tkui_raster_marks.h"
#include "tkui_raster_internal.h"

/**
 * @brief Draws one arrow in the tested area of the button with the previous native geometry.
 * @param surface Verified borrowed surface with button clip, not NULL.
 * @param bounds The verified area up to 32767 pixels on each axis is not NULL.
 * @param metrics Verified arrow and thickness dimensions, not NULL.
 * @param direction A positive value selects up, otherwise down.
 * @param color RGB color of the arrows.
 * @return 1 for success or insufficient size, 0 for renderer error.
 */
static int number_arrow(tkui_raster_surface *surface,
                        const tkui_core_rect *bounds,
                        const tkui_number_button_metrics *metrics,
                        int direction,
                        tkui_color color)
{
    tkui_core_rect arrow;
    tkui_raster_point points[3];
    int size = tkui_raster_internal_min(
        metrics->arrow_size,
        tkui_raster_internal_min(bounds->right - bounds->left, bounds->bottom - bounds->top));
    int thickness;
    if (size < 4)
    {
        return 1;
    }
    thickness = tkui_raster_internal_clamp(metrics->thickness, 1, size / 2);
    arrow.left = (int32_t)(((int64_t)bounds->left + bounds->right - size) / 2);
    arrow.top = (int32_t)(((int64_t)bounds->top + bounds->bottom - size) / 2);
    arrow.right = arrow.left + size;
    arrow.bottom = arrow.top + size;
    points[0].x = arrow.left + 1;
    points[1].x = arrow.left + size / 2;
    points[2].x = arrow.right - 1;
    points[0].y = points[2].y = arrow.top + (direction > 0 ? size * 2 / 3 : size / 3);
    points[1].y = arrow.top + (direction > 0 ? size / 3 : size * 2 / 3);
    return tkui_raster_stroke(surface, &arrow, points, thickness, color);
}

/**
 * @brief Draws a spin knob with the same inset, radius and arrows on native/SDL surfaces.
 * @param surface Borrowed framebuffer with valid clip, not NULL.
 * @param bounds Ordered physical boundaries up to 32767 pixels on each axis, not NULL.
 * @param colors Allowed fill/text colors, not NULL.
 * @param metrics Dimensions 0..32767, thickness 1..32767; not NULL.
 * @param direction A positive value draws up, otherwise down.
 * @param compact A non-zero value divides the button in half for the pair of arrows.
 * @return 1 for success/empty field, 0 for incorrect inputs without writing.
 */
int tkui_core_number_draw_button(tkui_raster_surface *surface,
                                 const tkui_core_rect *bounds,
                                 const tkui_number_colors *colors,
                                 const tkui_number_button_metrics *metrics,
                                 int direction,
                                 int compact)
{
    tkui_core_rect button, clip;
    tkui_raster_surface target;
    int inset;
    int64_t width, height;
    if (!bounds || !colors || !metrics || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return 0;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    if (width < 0 || height < 0 || width > 32767 || height > 32767 || metrics->inset < 0 ||
        metrics->inset > 32767 || metrics->radius < 0 || metrics->radius > 32767 ||
        metrics->arrow_size < 0 || metrics->arrow_size > 32767 || metrics->thickness < 1 ||
        metrics->thickness > 32767)
    {
        return 0;
    }
    target = *surface;
    target.clip.left = tkui_raster_internal_max(clip.left, bounds->left);
    target.clip.top = tkui_raster_internal_max(clip.top, bounds->top);
    target.clip.right = tkui_raster_internal_min(clip.right, bounds->right);
    target.clip.bottom = tkui_raster_internal_min(clip.bottom, bounds->bottom);
    if (target.clip.left >= target.clip.right || target.clip.top >= target.clip.bottom)
    {
        return 1;
    }
    inset = tkui_raster_internal_min(metrics->inset,
                                     tkui_raster_internal_min((int)width, (int)height) / 2);
    button = *bounds;
    button.left += inset;
    button.top += inset;
    button.right -= inset;
    button.bottom -= inset;
    if (button.left >= button.right || button.top >= button.bottom)
    {
        /* In extremely narrow button inset can occupy the entire available area. */
        return 1;
    }
    if (!tkui_raster_box(&target, &button, colors->fill, colors->fill, metrics->radius))
    {
        return 0;
    }
    if (compact)
    {
        tkui_core_rect upper = button, lower = button;
        upper.bottom = lower.top = (int32_t)(((int64_t)button.top + button.bottom) / 2);
        return number_arrow(&target, &upper, metrics, 1, colors->text) &&
               number_arrow(&target, &lower, metrics, -1, colors->text);
    }
    return number_arrow(&target, &button, metrics, direction, colors->text);
}

/**
 * @brief Allows custom text or readable semantic color.
 * @param appearance Borrowed valid image; theme/style not NULL.
 * @param fill Actual RGB fill.
 * @param enabled A non-zero value selects available text, otherwise muted.
 * @return RGB text with a contrast of 4.5:1 for semantic color access outside HC.
 */
static tkui_color number_text_color(const tkui_number_appearance *appearance,
                                    tkui_color fill,
                                    int enabled)
{
    if (!enabled)
    {
        return appearance->theme->muted;
    }
    if (!appearance->high_contrast && (appearance->style->override_mask & TKUI_STYLE_TEXT))
    {
        return appearance->style->text;
    }
    return tkui_core_contrast_color(
        appearance->theme, appearance->high_contrast, appearance->theme->text, fill, 4.5);
}

/**
 * @brief Calculates the colors of the fields with the previous priorities disabled, validation and HC.
 * @param appearance Borrowing allowed theme/style and flags, not NULL.
 * @return Independent RGB palette without reading SDK and memory allocation.
 */
tkui_number_colors tkui_core_number_colors(const tkui_number_appearance *appearance)
{
    const tkui_theme *theme = appearance->theme;
    const tkui_style *style = appearance->style;
    tkui_number_colors colors;
    colors.fill = appearance->enabled ? theme->surface : theme->disabled;
    if (appearance->enabled && !appearance->high_contrast &&
        (style->override_mask & TKUI_STYLE_BACKGROUND))
    {
        colors.fill = style->background;
    }
    colors.text = number_text_color(appearance, colors.fill, appearance->enabled);
    colors.border = theme->control_border;
    if (appearance->enabled && appearance->invalid)
    {
        colors.border =
            tkui_core_validation_border_color(theme->error, colors.fill, appearance->high_contrast);
    }
    else if (!appearance->high_contrast && (style->override_mask & TKUI_STYLE_BORDER))
    {
        colors.border = style->border;
    }
    return colors;
}

/**
 * @brief Continues the semantic blending of hover/pressed on the field background.
 * @param appearance Borrowed valid image; theme/style not NULL.
 * @param background The actual RGB background of the field or popup.
 * @param available Availability of the button after read_only and range; zero suppresses states.
 * @param hover Guidance ratio 0..255.
 * @param pressed Pressure ratio 0..255.
 * @return RGB palette; frame matches the fill, inaccessible arrow gets muted.
 */
tkui_number_colors tkui_core_number_button_colors(const tkui_number_appearance *appearance,
                                                  tkui_color background,
                                                  int available,
                                                  int hover,
                                                  int pressed)
{
    tkui_number_colors colors;
    int enabled = appearance->enabled && available;
    colors.fill = background;
    if (enabled)
    {
        colors.fill =
            tkui_core_color_mix(colors.fill, appearance->theme->surface_raised, (unsigned)hover);
        colors.fill = tkui_core_color_mix(
            colors.fill, appearance->theme->control_border, (unsigned)pressed / 5);
    }
    colors.text = number_text_color(appearance, colors.fill, enabled);
    colors.border = colors.fill;
    return colors;
}
