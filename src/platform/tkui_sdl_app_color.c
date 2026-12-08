/** @file tkui_sdl_app_color.c @brief SDL color spectrum, exact RGB input and custom colors. */
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_utf8.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef TACTIK_SDL_APP_TEXT
#include <SDL3/SDL.h>

enum
{
    COLOR_PLANE_SIZE = 288,
    COLOR_TRACK_WIDTH = 160,
    COLOR_TRACK_HEIGHT = 24,
    COLOR_GRADIENT_WIDTH = 1000,
    COLOR_GRADIENT_HEIGHT = 52,
    COLOR_STOP_INSET = 12
};

/** @brief The working copy is not passed to the application until OK; widgets belong to dialog. */
typedef struct color_dialog
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *preview, *original, *details, *save, *accept, *cancel, *error;
    tkui_widget *custom_palette, *toggle_custom;
    tkui_widget *channels[3], *channel_labels[3], *swatches[16], *palette[3][10];
    tkui_widget *plane, *hue_track, *opacity_track, *hue_box, *opacity, *hex, *copy_hex, *pick;
    tkui_widget *heading, *mode[2], *format_buttons[4], *opacity_value, *position, *position_label;
    tkui_widget *contrast_sample, *contrast_text, *contrast_rating;
    tkui_widget *gradient_panel, *gradient, *gradient_kind, *angle, *angle_label;
    tkui_widget *stops[TKUI_GRADIENT_MAX_STOPS], *add_stop, *remove_stop, *copy_css;
    tkui_widget *stop_gaps[TKUI_GRADIENT_MAX_STOPS + 1];
    tkui_color_dialog_options options;
    tkui_color_editor_options *editor;
    tkui_color original_color, original_stops[TKUI_GRADIENT_MAX_STOPS];
    tkui_color recent_colors[10];
    int recent_color_count;
    int original_opacity, original_stop_opacities[TKUI_GRADIENT_MAX_STOPS];
    tkui_color_preview_fn live_preview;
    void *preview_context;
    tkui_dialog_result result;
    tkui_status status;
    double hue, saturation, value;
    double channel_values[3];
    int selected, updating, invalid_hex, invalid_rgb, format, active_stop, alpha, picking;
    tkui_widget *dragging;
} color_dialog;

enum
{
    COLOR_HEX,
    COLOR_RGB,
    COLOR_HSL,
    COLOR_OKLCH
};

static const tkui_color color_palettes[2][10] = { { 0xff3838,
                                                    0xff9500,
                                                    0xffcc00,
                                                    0x9bdc23,
                                                    0x08d33d,
                                                    0x12d4eb,
                                                    0x1298ee,
                                                    0x2045f6,
                                                    0x8739f7,
                                                    0xd429ef },
                                                  { 0x507aa5,
                                                    0x2483f4,
                                                    0x06b9cf,
                                                    0x20b750,
                                                    0x91ca28,
                                                    0xf3a915,
                                                    0xfa7234,
                                                    0xf75656,
                                                    0xeb5194,
                                                    0x8e32cf } };

/**
 * @brief Specifies a sample color with contrasting text and a distinguishable border.
 * @param widget A live sample or palette button; not NULL, borrowed.
 * @param color RGB 0x00RRGGBB, no alpha.
 * @param index Custom slot 0..15, -1 for a sample, or -2 for a compact palette swatch.
 * @return OK or text/style error; high contrast handles the general renderer.
 */
static tkui_status color_paint(tkui_widget *widget, tkui_color color, int index)
{
    char text[48];
    tkui_style style = { 0 };
    tkui_status status;
    if (index == -2)
    {
        snprintf(text, sizeof(text), "#%06X", (unsigned)color);
        status = tkui_set_tooltip_utf8(widget, text);
        if (status != TKUI_OK)
        {
            return status;
        }
        text[0] = 0;
    }
    else if (index < 0)
    {
        snprintf(text, sizeof(text), "Color #%06X", (unsigned)color);
    }
    else
    {
        snprintf(text, sizeof(text), "%d: #%06X", index + 1, (unsigned)color);
    }
    status = tkui_set_text_utf8(widget, text);
    if (status != TKUI_OK)
    {
        return status;
    }
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = color;
    /* For any RGB at least one of the black/white provides a contrast of 4.5:1. */
    style.text = tkui_color_contrast(color, 0) >= 4.5 ? 0 : 0xffffff;
    style.border = style.text;
    return tkui_set_style(widget, &style);
}

/**
 * @brief Saves the first error of the operation and ends the waiting without committing the working copy.
 * @param dialog Borrowing context of the current dialog; not NULL.
 * @param status The result of the last operation; OK does not change the error and the result.
 * @return Returns nothing; error turns the external response to NONE after cleanup.
 */
static void color_remember(color_dialog *dialog, tkui_status status)
{
    if (status != TKUI_OK && dialog->status == TKUI_OK)
    {
        dialog->status = status;
        dialog->result = TKUI_DIALOG_CANCEL;
    }
}

/**
 * @brief Converts HSV to packed RGB, rounding to the nearest byte.
 * @param hue Angle in degrees from 0 to 360, inclusive.
 * @param saturation Chroma relative to value, from zero to one.
 * @param value Maximum channel intensity, from zero to one.
 * @return Packed 0x00RRGGBB color.
 */
static tkui_color color_from_hsv(double hue, double saturation, double value)
{
    double turn = hue / 60;
    int sector = (int)turn;
    double fraction = turn - sector;
    double values[] = { value,
                        value * (1 - saturation),
                        value * (1 - saturation * fraction),
                        value * (1 - saturation * (1 - fraction)) };
    static const int channels[6][3] = { { 0, 3, 1 }, { 2, 0, 1 }, { 1, 0, 3 },
                                        { 1, 2, 0 }, { 3, 1, 0 }, { 0, 1, 2 } };
    tkui_color result = 0;
    int index;
    for (index = 0; index < 3; ++index)
    {
        result = (result << 8) | (unsigned)(values[channels[sector % 6][index]] * 255 + 0.5);
    }
    return result;
}

/**
 * @brief Synchronizes HSV from an exact RGB color, retaining hue for grays.
 * @param dialog Borrowed dialog with a previously valid hue, not NULL.
 * @param rgb Packed 0x00RRGGBB color.
 * @return No return value. Updates the spectrum coordinates.
 */
static void color_to_hsv(color_dialog *dialog, tkui_color rgb)
{
    int r = (int)((rgb >> 16) & 255), g = (int)((rgb >> 8) & 255), b = (int)(rgb & 255);
    int maximum = r > g ? r : g, minimum = r < g ? r : g;
    int delta;
    maximum = maximum > b ? maximum : b;
    minimum = minimum < b ? minimum : b;
    delta = maximum - minimum;
    dialog->value = maximum / 255.0;
    dialog->saturation = maximum ? (double)delta / maximum : 0;
    if (delta)
    {
        dialog->hue = 60 * (maximum == r   ? (double)(g - b) / delta
                            : maximum == g ? 2 + (double)(b - r) / delta
                                           : 4 + (double)(r - g) / delta);
        if (dialog->hue < 0)
        {
            dialog->hue += 360;
        }
    }
}

/**
 * @brief Converts one color component between encoded sRGB and linear light.
 * @param value Component in normalized units. Linear input may be outside the sRGB gamut.
 * @param encode Nonzero to encode sRGB, zero to decode.
 * @return Converted component before gamut clipping.
 */
static double color_transfer(double value, int encode)
{
    if (encode)
    {
        return value <= 0.0031308 ? 12.92 * value : 1.055 * SDL_pow(value, 1.0 / 2.4) - 0.055;
    }
    return value <= 0.04045 ? value / 12.92 : SDL_pow((value + 0.055) / 1.055, 2.4);
}

/**
 * @brief Computes the numeric fields in the current color format.
 * @param dialog Borrowed dialog with synchronized HSV coordinates.
 * @return Nothing. Sets the values used to preserve exact RGB when switching formats.
 */
static void color_channels(color_dialog *dialog)
{
    double *values = dialog->channel_values;
    tkui_color color = dialog->options.color;
    double r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    if (dialog->format == COLOR_HSL)
    {
        double chroma = dialog->value * dialog->saturation;
        double lightness = dialog->value - chroma / 2;
        double scale = 1 - SDL_fabs(2 * lightness - 1);
        values[0] = SDL_floor(dialog->hue + 0.5);
        values[1] = scale > 0 ? SDL_floor(100 * chroma / scale + 0.5) : 0;
        values[2] = SDL_floor(100 * lightness + 0.5);
    }
    else if (dialog->format == COLOR_OKLCH)
    {
        double l, m, s, a, yellow, hue, chroma;
        r = color_transfer(r / 255, 0);
        g = color_transfer(g / 255, 0);
        b = color_transfer(b / 255, 0);
        l = SDL_pow(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b, 1.0 / 3);
        m = SDL_pow(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b, 1.0 / 3);
        s = SDL_pow(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b, 1.0 / 3);
        a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
        yellow = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
        chroma = SDL_sqrt(a * a + yellow * yellow);
        hue = SDL_atan2(yellow, a) * (180 / 3.141592653589793);
        values[0] =
            SDL_floor(1000 * (0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s) + 0.5) / 10;
        values[1] = SDL_floor(1000 * chroma + 0.5) / 1000;
        values[2] = chroma < 0.0005 ? 0 : SDL_floor((hue < 0 ? hue + 360 : hue) + 0.5);
    }
    else
    {
        values[0] = r;
        values[1] = g;
        values[2] = b;
    }
}

/**
 * @brief Converts numeric fields in RGB, HSL, or OKLCH to packed sRGB.
 * @param format Active numeric format.
 * @param values Borrowed array of three validated channels in the units shown by the editor.
 * @return Packed 0x00RRGGBB, with out-of-gamut channels clipped.
 */
static tkui_color color_from_channels(int format, const double values[3])
{
    double rgb[3] = { values[0], values[1], values[2] };
    tkui_color color = 0;
    int index;
    if (format == COLOR_HSL)
    {
        double lightness = values[2] / 100;
        double value = lightness + values[1] / 100 * (lightness < 0.5 ? lightness : 1 - lightness);
        return color_from_hsv(values[0], value ? 2 * (1 - lightness / value) : 0, value);
    }
    if (format == COLOR_OKLCH)
    {
        double lightness = values[0] / 100;
        double radians = values[2] * (3.141592653589793 / 180);
        double a = values[1] * SDL_cos(radians), b = values[1] * SDL_sin(radians);
        double l = lightness + 0.3963377774 * a + 0.2158037573 * b;
        double m = lightness - 0.1055613458 * a - 0.0638541728 * b;
        double s = lightness - 0.0894841775 * a - 1.2914855480 * b;
        l = l * l * l;
        m = m * m * m;
        s = s * s * s;
        rgb[0] = 255 * color_transfer(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, 1);
        rgb[1] = 255 * color_transfer(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s, 1);
        rgb[2] = 255 * color_transfer(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s, 1);
    }
    for (index = 0; index < 3; ++index)
    {
        double value = rgb[index] < 0 ? 0 : rgb[index] > 255 ? 255 : rgb[index];
        color = (color << 8) | (unsigned)(value + 0.5);
    }
    return color;
}

/**
 * @brief Checks whether the editor is changing a gradient stop.
 * @param dialog Borrowed dialog state.
 * @return Nonzero in the extended editor's gradient mode.
 */
static int color_is_gradient(const color_dialog *dialog)
{
    return dialog->editor && dialog->editor->edit_gradient;
}

/**
 * @brief Samples sorted stops in premultiplied sRGB.
 * @param editor Borrowed working editor options with at least two valid stops.
 * @param position Position in percent, from 0 to 100.
 * @return Interpolated RGB, opacity percent and requested position.
 */
static tkui_gradient_stop color_gradient_sample(const tkui_color_editor_options *editor,
                                                double position)
{
    const tkui_gradient_stop *left = editor->stops, *right;
    double amount, alpha;
    tkui_gradient_stop sample = { 0, 0, (int)position };
    int index, shift;
    if (position < left->position)
    {
        return *left;
    }
    for (index = 1; index < editor->stop_count && editor->stops[index].position <= position;
         ++index)
    {
        ++left;
    }
    if (index == editor->stop_count)
    {
        return *left;
    }
    right = editor->stops + index;
    amount = (position - left->position) / (right->position - left->position);
    alpha = left->opacity * (1 - amount) + right->opacity * amount;
    sample.opacity = (int)(alpha + 0.5);
    if (alpha)
    {
        for (shift = 16; shift >= 0; shift -= 8)
        {
            double first = ((left->color >> shift) & 255) * left->opacity;
            double second = ((right->color >> shift) & 255) * right->opacity;
            sample.color |= (unsigned)((first * (1 - amount) + second * amount) / alpha + 0.5)
                            << shift;
        }
    }
    return sample;
}

/**
 * @brief Paints the HSV plane and its two-tone locator in the existing PictureBox image.
 * @param dialog Borrowed live dialog with a persistent pixel buffer, not NULL.
 * @return No return value. Invalidates only the spectrum widget.
 */
static void color_plane_draw(color_dialog *dialog)
{
    enum
    {
        LAST = COLOR_PLANE_SIZE - 1
    };

    uint32_t *pixels = dialog->plane->state.picture.pixels;
    int x, y;
    int marker_x = 7 + (int)(dialog->saturation * (LAST - 14) + 0.5);
    int marker_y = 7 + (int)((1 - dialog->value) * (LAST - 14) + 0.5);
    tkui_core_rect outer = { marker_x - 7, marker_y - 7, marker_x + 8, marker_y + 8 };
    tkui_core_rect inner = { marker_x - 5, marker_y - 5, marker_x + 6, marker_y + 6 };
    tkui_raster_surface surface = { pixels,
                                    COLOR_PLANE_SIZE,
                                    COLOR_PLANE_SIZE,
                                    COLOR_PLANE_SIZE,
                                    { 0, 0, COLOR_PLANE_SIZE, COLOR_PLANE_SIZE },
                                    0xff000000u };
    for (x = 0; x < COLOR_PLANE_SIZE; ++x)
    {
        tkui_color top = color_from_hsv(dialog->hue, (double)x / LAST, 1);
        unsigned r = (top >> 16) & 255, g = (top >> 8) & 255, b = top & 255;
        for (y = 0; y < COLOR_PLANE_SIZE; ++y)
        {
            unsigned level = (unsigned)(LAST - y);
            pixels[y * COLOR_PLANE_SIZE + x] = 0xff000000u | ((r * level / LAST) << 16) |
                                               ((g * level / LAST) << 8) | (b * level / LAST);
        }
    }
    tkui_raster_circle(&surface, &outer, 0xffffff, 0x101010);
    tkui_raster_circle(&surface, &inner, dialog->options.color, 0xffffff);
    tkui_sdl_canvas_invalidate(dialog->window->canvas, &dialog->plane->state.layout_bounds);
}

/**
 * @brief Paints the hue, opacity, or gradient track and its position markers.
 * @param dialog Borrowed dialog with a live sample and theme.
 * @param track Borrowed picture with a published buffer, or NULL for an unavailable track.
 * @return Nothing. Queues a repaint of the changed track.
 */
static void color_track_draw(color_dialog *dialog, tkui_widget *track)
{
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_picture_state *image;
    tkui_raster_surface surface;
    int x, y, index, marker_count, marker_y, inset, span;
    int gradient = track == dialog->gradient, hue = track == dialog->hue_track;
    if (!track)
    {
        return;
    }
    image = &track->state.picture;
    surface = (tkui_raster_surface){ image->pixels,
                                     image->width,
                                     image->height,
                                     image->width,
                                     { 0, 0, image->width, image->height },
                                     0xff000000u };
    inset = gradient ? COLOR_STOP_INSET : 10;
    span = image->width - 1 - 2 * inset;
    marker_y = gradient ? image->height - 12 : image->height / 2;
    for (x = 0; x < image->width; ++x)
    {
        double position = (x - inset) * 100.0 / span;
        tkui_gradient_stop sample = { dialog->options.color, 100, 0 };
        position = position < 0 ? 0 : position > 100 ? 100 : position;
        if (gradient)
        {
            sample = color_gradient_sample(dialog->editor, position);
        }
        else if (hue)
        {
            sample.color = color_from_hsv(position * 3.6, 1, 1);
        }
        else
        {
            sample.opacity = (int)(position + 0.5);
        }
        for (y = 0; y < image->height; ++y)
        {
            tkui_color check = (x / 8 + y / 8) % 2 ? 0xb5bfcc : 0xf2f5f8;
            tkui_color fill =
                gradient && y >= marker_y
                    ? theme->surface
                    : tkui_core_color_mix(
                          check, sample.color, (unsigned)(sample.opacity * 255 + 50) / 100);
            image->pixels[y * image->width + x] = 0xff000000u | fill;
        }
    }
    marker_count = gradient ? dialog->editor->stop_count : 1;
    for (index = 1; index <= marker_count; ++index)
    {
        int stop_index = (dialog->active_stop + index) % marker_count;
        const tkui_gradient_stop *stop = gradient ? dialog->editor->stops + stop_index : NULL;
        double position = stop ? stop->position : hue ? dialog->hue / 3.6 : dialog->alpha;
        int center = inset + (int)(span * position / 100 + 0.5);
        int radius = stop && stop_index != dialog->active_stop ? 7 : 9;
        tkui_core_rect outer = {
            center - radius, marker_y - radius, center + radius + 1, marker_y + radius + 1
        };
        tkui_core_rect inner = { outer.left + 2, outer.top + 2, outer.right - 2, outer.bottom - 2 };
        tkui_color fill = stop  ? stop->color
                          : hue ? color_from_hsv(dialog->hue, 1, 1)
                                : dialog->options.color;
        tkui_color outline = 0xffffff, shadow = 0x101010;
        if (dialog->app->state.high_contrast)
        {
            fill = theme->accent;
            outline = theme->text;
            shadow = theme->surface;
        }
        if (gradient)
        {
            tkui_raster_box(&surface, &outer, outline, shadow, 4);
            tkui_raster_box(&surface, &inner, fill, outline, 2);
        }
        else
        {
            tkui_raster_circle(&surface, &outer, outline, shadow);
            tkui_raster_circle(&surface, &inner, fill, outline);
        }
    }
    tkui_sdl_canvas_invalidate(dialog->window->canvas, &track->state.layout_bounds);
}

/**
 * @brief Updates the rendered before/after colors and contrast for text on the shown background.
 * @param dialog Borrowed editor whose fields and selected color are synchronized.
 * @return Nothing. Records control update errors.
 */
static void color_samples(color_dialog *dialog)
{
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    int gradient = color_is_gradient(dialog), index = dialog->active_stop;
    tkui_color original = gradient ? dialog->original_stops[index] : dialog->original_color;
    int alpha = gradient ? dialog->original_stop_opacities[index] : dialog->original_opacity;
    tkui_color background = dialog->app->state.high_contrast ? theme->surface : 0xffffff;
    tkui_color text = dialog->app->state.high_contrast
                          ? theme->text
                          : tkui_core_color_mix(background,
                                                dialog->options.color,
                                                (unsigned)(dialog->alpha * 255 + 50) / 100);
    double ratio = tkui_color_contrast(text, background);
    int hundredths = (int)(ratio * 100);
    char caption[96];
    tkui_style style = tkui_get_style(dialog->contrast_sample);
    tkui_color before =
        tkui_core_color_mix(theme->surface, original, (unsigned)(alpha * 255 + 50) / 100);
    tkui_color after = tkui_core_color_mix(
        theme->surface, dialog->options.color, (unsigned)(dialog->alpha * 255 + 50) / 100);
    color_remember(dialog, color_paint(dialog->original, before, -1));
    color_remember(dialog, color_paint(dialog->preview, after, -1));
    style.background = background;
    style.text = text;
    style.border = theme->border;
    color_remember(dialog, tkui_set_style(dialog->contrast_sample, &style));
    snprintf(caption,
             sizeof(caption),
             "Text  #%06X\nBackground  #%06X\nContrast  %d.%02d:1",
             (unsigned)text,
             (unsigned)background,
             hundredths / 100,
             hundredths % 100);
    color_remember(dialog, tkui_set_text_utf8(dialog->contrast_text, caption));
    color_remember(dialog,
                   tkui_set_text_utf8(dialog->contrast_rating,
                                      ratio >= 7     ? "WCAG AAA"
                                      : ratio >= 4.5 ? "WCAG AA"
                                      : ratio >= 3   ? "AA large text"
                                                     : "Below WCAG AA"));
}

/**
 * @brief Refreshes stop selection buttons and the strip from the sorted working gradient.
 * @param dialog Borrowed extended editor, currently in gradient mode.
 * @return Nothing. Each stop can be selected using the keyboard as well as by dragging.
 */
static void color_gradient_update(color_dialog *dialog)
{
    tkui_color_editor_options *editor = dialog->editor;
    int index, previous = 0;
    char text[32];
    color_remember(
        dialog,
        tkui_number_box_set_value(dialog->position, editor->stops[dialog->active_stop].position));
    for (index = 0; index <= TKUI_GRADIENT_MAX_STOPS; ++index)
    {
        int visible = index < editor->stop_count;
        if (index <= editor->stop_count)
        {
            int position = visible ? editor->stops[index].position : 100;
            tkui_layout gap = tkui_get_layout(dialog->stop_gaps[index]);
            gap.grow = position - previous;
            previous = position;
            color_remember(dialog, tkui_set_layout(dialog->stop_gaps[index], &gap));
        }
        tkui_set_visible(dialog->stop_gaps[index], index <= editor->stop_count);
        color_remember(dialog, tkui_app_last_status(dialog->app));
        if (index == TKUI_GRADIENT_MAX_STOPS)
        {
            break;
        }
        tkui_set_visible(dialog->stops[index], visible);
        color_remember(dialog, tkui_app_last_status(dialog->app));
        if (visible)
        {
            snprintf(text, sizeof(text), "%d%%", editor->stops[index].position);
            color_remember(dialog, tkui_set_text_utf8(dialog->stops[index], text));
            color_remember(dialog,
                           tkui_button_set_variant(dialog->stops[index],
                                                   index == dialog->active_stop
                                                       ? TKUI_BUTTON_PRIMARY
                                                       : TKUI_BUTTON_SECONDARY));
        }
    }
    tkui_set_enabled(dialog->add_stop, editor->stop_count < TKUI_GRADIENT_MAX_STOPS);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    tkui_set_enabled(dialog->remove_stop, editor->stop_count > 2);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    color_track_draw(dialog, dialog->gradient);
}

/**
 * @brief Updates the working color, related editors and caller's temporary preview.
 * @param dialog Borrowed live color scene, not NULL.
 * @param color Packed RGB in 0x00RRGGBB format.
 * @param sync_rgb Nonzero to replace the number box values in the active format.
 * @param sync_hex Nonzero to replace the hex draft.
 * @return Status of the dialog update. A failed operation cancels the shared dialog.
 */
static tkui_status color_update(color_dialog *dialog, tkui_color color, int sync_rgb, int sync_hex)
{
    tkui_color previous = dialog->options.color;
    int index;
    char caption[8];
    tkui_status status = tkui_window_begin_update(dialog->window);
    if (status != TKUI_OK)
    {
        color_remember(dialog, status);
        return dialog->status;
    }
    dialog->options.color = color;
    dialog->updating = 1;
    if (color_is_gradient(dialog))
    {
        tkui_gradient_stop *stop = dialog->editor->stops + dialog->active_stop;
        stop->color = color;
        stop->opacity = dialog->alpha;
    }
    else if (dialog->editor)
    {
        dialog->editor->solid.color = color;
        dialog->editor->opacity = dialog->alpha;
    }
    if (sync_rgb)
    {
        color_channels(dialog);
        for (index = 0; index < 3 && dialog->status == TKUI_OK; ++index)
        {
            color_remember(
                dialog,
                tkui_number_box_set_value(dialog->channels[index], dialog->channel_values[index]));
        }
    }
    if (sync_hex)
    {
        snprintf(caption, sizeof(caption), "#%06X", (unsigned)color);
        color_remember(dialog, tkui_set_text_utf8(dialog->hex, caption));
        if (dialog->invalid_hex)
        {
            color_remember(dialog, tkui_set_text_utf8(dialog->error, ""));
            dialog->invalid_hex = 0;
        }
    }
    if (dialog->invalid_rgb && !dialog->invalid_hex)
    {
        color_remember(dialog, tkui_set_text_utf8(dialog->error, ""));
        dialog->invalid_rgb = 0;
    }
    color_remember(dialog,
                   tkui_number_box_set_value(dialog->hue_box, SDL_floor(dialog->hue + 0.5)));
    if (dialog->opacity)
    {
        color_remember(dialog, tkui_number_box_set_value(dialog->opacity, dialog->alpha));
        color_remember(dialog, tkui_number_box_set_value(dialog->opacity_value, dialog->alpha));
    }
    if (color_is_gradient(dialog))
    {
        color_gradient_update(dialog);
    }
    color_samples(dialog);
    color_remember(dialog, tkui_window_end_update(dialog->window));
    dialog->updating = 0;
    if (dialog->status == TKUI_OK)
    {
        color_plane_draw(dialog);
        color_track_draw(dialog, dialog->hue_track);
        color_track_draw(dialog, dialog->opacity_track);
        if (previous != color && dialog->live_preview)
        {
            dialog->live_preview(color, dialog->preview_context);
        }
    }
    return dialog->status;
}

/**
 * @brief Loads a gradient stop into the shared spectrum and channel controls.
 * @param dialog Borrowed extended editor in gradient mode.
 * @param index Zero-based index of an existing stop.
 * @return Nothing.
 */
static void color_select_stop(color_dialog *dialog, int index)
{
    const tkui_gradient_stop *stop = dialog->editor->stops + index;
    dialog->active_stop = index;
    dialog->alpha = stop->opacity;
    color_to_hsv(dialog, stop->color);
    color_update(dialog, stop->color, 1, 1);
}

/**
 * @brief Inserts a stop with the interpolated color and opacity at the given position.
 * @param dialog Borrowed extended editor in gradient mode.
 * @param position Position in whole percent, from 0 to 100.
 * @return Nothing. Preserves the gradient if its stop count is invalid or at capacity.
 */
static void color_insert_stop(color_dialog *dialog, int position)
{
    tkui_color_editor_options *editor = dialog->editor;
    int index = editor->stop_count;
    tkui_gradient_stop stop;
    if (index < 2 || index >= TKUI_GRADIENT_MAX_STOPS)
    {
        return;
    }
    stop = color_gradient_sample(editor, position);
    stop.position = position;
    for (; index && editor->stops[index - 1].position > position; --index)
    {
        editor->stops[index] = editor->stops[index - 1];
        dialog->original_stops[index] = dialog->original_stops[index - 1];
        dialog->original_stop_opacities[index] = dialog->original_stop_opacities[index - 1];
    }
    editor->stops[index] = stop;
    dialog->original_stops[index] = stop.color;
    dialog->original_stop_opacities[index] = stop.opacity;
    ++editor->stop_count;
    color_select_stop(dialog, index);
}

/**
 * @brief Changes the active stop position while maintaining sorted order.
 * @param dialog Borrowed extended editor in gradient mode.
 * @param position Requested position in whole percent.
 * @return Nothing.
 */
static void color_position(color_dialog *dialog, int position)
{
    int index = dialog->active_stop;
    tkui_gradient_stop *stops = dialog->editor->stops;
    int minimum = index ? stops[index - 1].position : 0;
    int maximum = index + 1 < dialog->editor->stop_count ? stops[index + 1].position : 100;
    stops[index].position = position < minimum ? minimum : position > maximum ? maximum : position;
    color_update(dialog, dialog->options.color, 0, 0);
}

/**
 * @brief Picks a rendered pixel from the editor window.
 * @param dialog Borrowed editor with the eyedropper armed.
 * @param event Borrowed pointer event in window coordinates.
 * @return Nothing. If the surface cannot be read, preserves the working color.
 */
static void color_pick(color_dialog *dialog, const tkui_sdl_event *event)
{
    tkui_window *window = dialog->window;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(dialog->app);
    SDL_Surface *surface = NULL;
    void *native = NULL;
    Uint8 r = 0, g = 0, b = 0, a = 0;
    int sampled = 0;
    if (tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK)
    {
        surface = SDL_GetWindowSurface((SDL_Window *)native);
    }
    if (surface && window->size.width > 0 && window->size.height > 0 && event->x >= 0 &&
        event->x < window->size.width && event->y >= 0 && event->y < window->size.height)
    {
        int x = (int)((double)event->x * surface->w / window->size.width);
        int y = (int)((double)event->y * surface->h / window->size.height);
        sampled = SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &a);
    }
    tkui_sdl_app_sdk_leave(dialog->app, guard);
    dialog->picking = 0;
    if (sampled)
    {
        tkui_color rgb = ((tkui_color)r << 16) | ((tkui_color)g << 8) | b;
        color_to_hsv(dialog, rgb);
        color_update(dialog, rgb, 1, 1);
        color_remember(dialog, tkui_set_text_utf8(dialog->error, ""));
    }
    else
    {
        color_remember(dialog,
                       tkui_set_text_utf8(dialog->error, "Could not read the selected pixel."));
    }
}

/**
 * @brief Starts or releases an image-track drag, retaining motion outside the track if supported.
 * @param dialog Borrowed editor whose window is alive.
 * @param track Borrowed track receiving the drag, or NULL to release capture.
 * @return Nothing. Drivers without pointer capture still deliver gestures inside the editor.
 */
static void color_drag(color_dialog *dialog, tkui_widget *track)
{
    if (!!dialog->dragging != !!track)
    {
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(dialog->app);
        tkui_sdl_window_capture_pointer(dialog->window->native, track != NULL);
        tkui_sdl_app_sdk_leave(dialog->app, guard);
    }
    dialog->dragging = track;
}

/**
 * @brief Maps pointer gestures to spectrum coordinates, tracks and gradient stops.
 * @param window Borrowed editor window, not NULL.
 * @param event Borrowed SDL event in window coordinates, not NULL.
 * @param context Borrowed color_dialog owned by the modal call.
 * @return Nonzero when a visible track or the eyedropper consumes the event.
 */
static int color_pointer(tkui_window *window, const tkui_sdl_event *event, void *context)
{
    color_dialog *dialog = (color_dialog *)context;
    tkui_widget *tracks[] = { dialog->plane,
                              dialog->hue_track,
                              dialog->opacity_track,
                              color_is_gradient(dialog) ? dialog->gradient : NULL };
    int down = event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT;
    int up = event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT;
    int move = event->type == TKUI_SDL_EVENT_POINTER_MOVE;
    double x, y;
    int index, edge;
    if (event->type == TKUI_SDL_EVENT_FOCUS_LOST ||
        (move && !(event->buttons & TKUI_SDL_BUTTON_LEFT)))
    {
        color_drag(dialog, NULL);
    }
    if (dialog->picking && down)
    {
        color_pick(dialog, event);
        return 1;
    }
    if (dialog->app->combo_popup || dialog->app->number_popup)
    {
        return 0;
    }
    if (up && dialog->dragging)
    {
        color_drag(dialog, NULL);
        return 1;
    }
    if ((!down && !(dialog->dragging && move)) || window->size.width <= 0 ||
        window->size.height <= 0)
    {
        return 0;
    }
    x = (double)event->x * window->size.pixel_width / window->size.width;
    y = (double)event->y * window->size.pixel_height / window->size.height;
    edge = tkui_sdl_app_px(window, 1);
    for (index = 0; index < (int)(sizeof(tracks) / sizeof(tracks[0])); ++index)
    {
        tkui_widget *track = tracks[index];
        tkui_sdl_input_target target;
        tkui_core_rect bounds, clip;
        double horizontal, vertical;
        if (!track || (!down && track != dialog->dragging))
        {
            continue;
        }
        tkui_sdl_app_input_read(track, &target, NULL);
        bounds = target.hit.bounds;
        clip = target.hit.clip;
        if (!target.hit.visible || !target.hit.enabled || bounds.right - bounds.left <= 2 * edge ||
            bounds.bottom - bounds.top <= 2 * edge ||
            (down && (x < clip.left || x >= clip.right || y < clip.top || y >= clip.bottom)))
        {
            continue;
        }
        horizontal = (x - bounds.left - edge) / (bounds.right - bounds.left - 2 * edge);
        vertical = (y - bounds.top - edge) / (bounds.bottom - bounds.top - 2 * edge);
        if (track == dialog->gradient && color_is_gradient(dialog))
        {
            int stop, nearest = dialog->active_stop;
            int position, distance;
            horizontal = (horizontal * (COLOR_GRADIENT_WIDTH - 1) - COLOR_STOP_INSET) /
                         (COLOR_GRADIENT_WIDTH - 1 - 2 * COLOR_STOP_INSET);
            horizontal = horizontal < 0 ? 0 : horizontal > 1 ? 1 : horizontal;
            position = (int)(100 * horizontal + 0.5);
            color_drag(dialog, track);
            if (down && event->clicks >= 2 && vertical < 0.65)
            {
                color_insert_stop(dialog, position);
            }
            else if (down)
            {
                distance = abs(dialog->editor->stops[nearest].position - position);
                for (stop = 0; stop < dialog->editor->stop_count; ++stop)
                {
                    int gap = abs(dialog->editor->stops[stop].position - position);
                    if (gap < distance)
                    {
                        nearest = stop;
                        distance = gap;
                    }
                }
                color_select_stop(dialog, nearest);
            }
            else
            {
                color_position(dialog, position);
            }
            return 1;
        }
        color_drag(dialog, track);
        if (track != dialog->plane)
        {
            horizontal = (horizontal * (COLOR_TRACK_WIDTH - 1) - 10) / (COLOR_TRACK_WIDTH - 21);
        }
        horizontal = horizontal < 0 ? 0 : horizontal > 1 ? 1 : horizontal;
        if (track == dialog->opacity_track)
        {
            dialog->alpha = (int)(100 * horizontal + 0.5);
            color_update(dialog, dialog->options.color, 0, 0);
            return 1;
        }
        if (track == dialog->plane)
        {
            dialog->saturation = horizontal;
            dialog->value = vertical < 0 ? 1 : vertical > 1 ? 0 : 1 - vertical;
        }
        else
        {
            dialog->hue = 360 * horizontal;
        }
        color_update(dialog, color_from_hsv(dialog->hue, dialog->saturation, dialog->value), 1, 1);
        return 1;
    }
    return 0;
}

/**
 * @brief Lets Escape exit the eyedropper before applying modal cancellation.
 * @param window Borrowed editor window.
 * @param event Borrowed SDL key-down event.
 * @param context Borrowed dialog state.
 * @return Nonzero when Escape cancels the armed eyedropper.
 */
static int color_key(tkui_window *window, const tkui_sdl_event *event, void *context)
{
    color_dialog *dialog = (color_dialog *)context;
    (void)window;
    if (dialog->picking && event->key == TKUI_SDL_KEY_ESCAPE)
    {
        dialog->picking = 0;
        color_remember(dialog, tkui_set_text_utf8(dialog->error, ""));
        return 1;
    }
    return 0;
}

/**
 * @brief Applies an exact hexadecimal draft when all six digits are available.
 * @param dialog Borrowed live dialog, not NULL.
 * @return No return value. An invalid draft blocks confirmation until corrected.
 */
static void color_read_hex(color_dialog *dialog)
{
    char text[8];
    const char *digit;
    tkui_color color = 0;
    size_t bytes = tkui_get_text_utf8(dialog->hex, text, sizeof(text));
    if (bytes && bytes <= sizeof(text))
    {
        digit = text + (text[0] == '#');
        if (strlen(digit) == 6 && strspn(digit, "0123456789ABCDEFabcdef") == 6)
        {
            for (; *digit; ++digit)
            {
                unsigned nibble = (unsigned)(*digit <= '9' ? *digit - '0' : (*digit & 15) + 9);
                color = (color << 4) | nibble;
            }
            color_to_hsv(dialog, color);
            if (dialog->invalid_hex)
            {
                color_remember(dialog, tkui_set_text_utf8(dialog->error, ""));
                dialog->invalid_hex = 0;
            }
            color_update(dialog, color, 1, 0);
            return;
        }
    }
    dialog->invalid_hex = 1;
    color_remember(dialog, tkui_set_text_utf8(dialog->error, "Enter six hexadecimal digits."));
}

/**
 * @brief Reads the active numeric format and updates the independent sample.
 * @param dialog A live context with three fields; not NULL.
 * @return OK, FORMAT for empty field or text/style update error.
 */
static tkui_status color_read(color_dialog *dialog)
{
    tkui_color color;
    double values[3];
    int index, changed = 0;
    if (dialog->format == COLOR_HEX)
    {
        return TKUI_OK;
    }
    for (index = 0; index < 3; ++index)
    {
        double value = tkui_number_box_get_value(dialog->channels[index]);
        if (!(value >= 0))
        {
            return TKUI_ERROR_FORMAT;
        }
        values[index] = value;
        changed |= value != dialog->channel_values[index];
    }
    if (!changed)
    {
        return TKUI_OK;
    }
    memcpy(dialog->channel_values, values, sizeof(values));
    color = color_from_channels(dialog->format, values);
    if (color != dialog->options.color)
    {
        color_to_hsv(dialog, color);
    }
    if (dialog->invalid_hex && color == dialog->options.color)
    {
        return TKUI_OK;
    }
    return color_update(dialog, color, 0, 1);
}

/**
 * @brief Checks and confirms the displayed fields before applying or exporting the sample.
 * @param dialog Borrowing live context; not NULL.
 * @return 1 for allowed number, 0 for error/incomplete input; the original options are preserved.
 */
static int color_commit(color_dialog *dialog)
{
    tkui_widget *stop_position = color_is_gradient(dialog) ? dialog->position : NULL;
    tkui_widget *gradient_angle = stop_position ? dialog->angle : NULL;
    tkui_widget *fields[] = { dialog->channels[0], dialog->channels[1], dialog->channels[2],
                              dialog->hue_box,     dialog->opacity,     dialog->opacity_value,
                              stop_position,       gradient_angle };
    double hue, opacity, position, angle;
    int index, hue_changed;
    tkui_status status = TKUI_OK;
    if (dialog->invalid_hex)
    {
        return 0;
    }
    dialog->updating = 1;
    for (index = 0; index < (int)(sizeof(fields) / sizeof(fields[0])) && status == TKUI_OK; ++index)
    {
        if (fields[index] && tkui_get_visible(fields[index]))
        {
            status = tkui_number_box_commit(fields[index]);
            if (status == TKUI_OK && !(tkui_number_box_get_value(fields[index]) >= 0))
            {
                status = TKUI_ERROR_FORMAT;
            }
        }
    }
    dialog->updating = 0;
    hue = tkui_number_box_get_value(dialog->hue_box);
    opacity = dialog->opacity ? tkui_number_box_get_value(dialog->opacity) : 100;
    if (dialog->opacity_value && opacity == dialog->alpha)
    {
        opacity = tkui_number_box_get_value(dialog->opacity_value);
    }
    position = stop_position ? tkui_number_box_get_value(stop_position) : 0;
    angle = gradient_angle ? tkui_number_box_get_value(gradient_angle) : 0;
    hue_changed = hue != SDL_floor(dialog->hue + 0.5);
    if (status == TKUI_OK)
    {
        status = color_read(dialog);
    }
    if (status == TKUI_ERROR_FORMAT || status == TKUI_ERROR_ARGUMENT ||
        status == TKUI_ERROR_VALIDATION)
    {
        /* The wrong draft remains editable; confirmation does not close the window. */
        dialog->invalid_rgb = 1;
        color_remember(dialog,
                       tkui_set_text_utf8(dialog->error, "Check the numeric color values."));
        return 0;
    }
    color_remember(dialog, status);
    if (dialog->status == TKUI_OK)
    {
        dialog->alpha = (int)(opacity + 0.5);
        if (hue_changed)
        {
            dialog->hue = SDL_floor(hue + 0.5);
            color_update(
                dialog, color_from_hsv(dialog->hue, dialog->saturation, dialog->value), 1, 1);
        }
        if (stop_position)
        {
            if (tkui_get_visible(gradient_angle))
            {
                dialog->editor->angle = (int)(angle + 0.5);
            }
            color_position(dialog, (int)(position + 0.5));
        }
        else
        {
            color_update(dialog, dialog->options.color, 0, 0);
        }
    }
    return status == TKUI_OK && dialog->status == TKUI_OK;
}

/**
 * @brief Selects a custom color and updates all RGB fields synchronously.
 * @param dialog Borrowing live context; not NULL.
 * @param index The zero index of the existing cell is 0..15.
 * @return Returns nothing; the error stops displaying and saves the original options.
 */
static void color_select(color_dialog *dialog, int index)
{
    char caption[48];
    tkui_color color = dialog->options.custom_colors[index];
    dialog->selected = index;
    color_to_hsv(dialog, color);
    if (color_update(dialog, color, 1, 1) == TKUI_OK)
    {
        snprintf(caption, sizeof(caption), "Save to custom color %d", index + 1);
        color_remember(dialog, tkui_set_text_utf8(dialog->save, caption));
    }
}

/**
 * @brief Selects the displayed color format while retaining the exact current sRGB color.
 * @param dialog Borrowed editor whose channel controls are available.
 * @param format One of COLOR_HEX, COLOR_RGB, COLOR_HSL and COLOR_OKLCH.
 * @return Nothing.
 */
static void color_format_set(color_dialog *dialog, int format)
{
    static const char *const labels[4][3] = { { "R", "G", "B" },
                                              { "R", "G", "B" },
                                              { "Hue (deg)", "Saturation (%)", "Lightness (%)" },
                                              { "Lightness (%)", "Chroma", "Hue (deg)" } };
    static const double maximum[4][3] = {
        { 255, 255, 255 }, { 255, 255, 255 }, { 360, 100, 100 }, { 100, 0.4, 360 }
    };
    int index;
    dialog->updating = 1;
    dialog->format = format;
    color_channels(dialog);
    for (index = 0; index < 3; ++index)
    {
        tkui_set_visible(dialog->channels[index], format != COLOR_HEX);
        color_remember(dialog, tkui_app_last_status(dialog->app));
        tkui_set_visible(dialog->channel_labels[index], format != COLOR_HEX);
        color_remember(dialog, tkui_app_last_status(dialog->app));
        color_remember(dialog,
                       tkui_set_text_utf8(dialog->channel_labels[index], labels[format][index]));
        color_remember(
            dialog, tkui_number_box_set_range(dialog->channels[index], 0, maximum[format][index]));
        color_remember(
            dialog,
            tkui_number_box_set_small_change(dialog->channels[index],
                                             format == COLOR_OKLCH && index == 1 ? 0.001 : 1));
        color_remember(
            dialog,
            tkui_number_box_set_large_change(dialog->channels[index],
                                             format == COLOR_OKLCH && index == 1 ? 0.01 : 10));
        color_remember(
            dialog,
            tkui_number_box_set_value(dialog->channels[index], dialog->channel_values[index]));
    }
    for (index = 0; index < 4; ++index)
    {
        color_remember(
            dialog,
            tkui_button_set_variant(dialog->format_buttons[index],
                                    format == index ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY));
    }
    dialog->updating = 0;
}

/**
 * @brief Shows either the solid color or the selected stop and its gradient tools.
 * @param dialog Borrowed extended editor, with both modes constructed.
 * @param gradient Nonzero for gradient mode.
 * @return Nothing.
 */
static void color_mode_set(color_dialog *dialog, int gradient)
{
    int has_angle = dialog->editor->gradient_kind != TKUI_GRADIENT_RADIAL;
    dialog->editor->edit_gradient = gradient;
    tkui_set_visible(dialog->gradient_panel, gradient);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    tkui_set_visible(dialog->position, gradient);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    tkui_set_visible(dialog->position_label, gradient);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    tkui_set_visible(dialog->angle, has_angle);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    tkui_set_visible(dialog->angle_label, has_angle);
    color_remember(dialog, tkui_app_last_status(dialog->app));
    color_remember(dialog,
                   tkui_set_text_utf8(dialog->heading,
                                      gradient ? "Selected gradient stop" : "Selected color"));
    color_remember(dialog,
                   tkui_button_set_variant(dialog->mode[0],
                                           gradient ? TKUI_BUTTON_SECONDARY : TKUI_BUTTON_PRIMARY));
    color_remember(dialog,
                   tkui_button_set_variant(dialog->mode[1],
                                           gradient ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY));
    if (gradient)
    {
        color_select_stop(dialog, dialog->active_stop);
    }
    else
    {
        tkui_color rgb = dialog->editor->solid.color;
        dialog->alpha = dialog->editor->opacity;
        color_to_hsv(dialog, rgb);
        color_update(dialog, rgb, 1, 1);
    }
}

/**
 * @brief Copies an exact hex value or CSS for the active solid color or gradient.
 * @param dialog Borrowed live editor.
 * @param hex_only Nonzero to copy six-digit sRGB without opacity.
 * @return Nothing. Reports clipboard errors in the dialog.
 */
static void color_copy(color_dialog *dialog, int hex_only)
{
    char text[320];
    if (hex_only || !color_is_gradient(dialog))
    {
        int alpha = (dialog->alpha * 255 + 50) / 100;
        if (hex_only || alpha == 255)
        {
            snprintf(text, sizeof(text), "#%06X", (unsigned)dialog->options.color);
        }
        else
        {
            snprintf(
                text, sizeof(text), "#%06X%02X", (unsigned)dialog->options.color, (unsigned)alpha);
        }
    }
    else
    {
        const tkui_color_editor_options *editor = dialog->editor;
        int index;
        size_t used;
        if (editor->gradient_kind == TKUI_GRADIENT_RADIAL)
        {
            used = (size_t)snprintf(text, sizeof(text), "radial-gradient(in srgb");
        }
        else
        {
            const char *prefix = editor->gradient_kind == TKUI_GRADIENT_CONIC
                                     ? "conic-gradient(from "
                                     : "linear-gradient(";
            used = (size_t)snprintf(text, sizeof(text), "%s%ddeg in srgb", prefix, editor->angle);
        }
        for (index = 0; index < editor->stop_count; ++index)
        {
            const tkui_gradient_stop *stop = editor->stops + index;
            used += (size_t)snprintf(text + used,
                                     sizeof(text) - used,
                                     ", #%06X%02X %d%%",
                                     (unsigned)stop->color,
                                     (unsigned)(stop->opacity * 255 + 50) / 100,
                                     stop->position);
        }
        snprintf(text + used, sizeof(text) - used, ")");
    }
    color_remember(dialog,
                   tkui_set_text_utf8(dialog->error,
                                      tkui_sdl_clipboard_set(text) == TKUI_SDL_OK
                                          ? "Copied to clipboard."
                                          : "Could not copy to the clipboard."));
}

/**
 * @brief Adds a stop at the midpoint of the widest gap, or removes the selected stop.
 * @param dialog Borrowed extended editor in gradient mode.
 * @param add Nonzero to add a stop, zero to remove.
 * @return Nothing. Keeps between two and TKUI_GRADIENT_MAX_STOPS stops.
 */
static void color_edit_stops(color_dialog *dialog, int add)
{
    tkui_color_editor_options *editor = dialog->editor;
    int index;
    if (add)
    {
        int left = 0, gap = 0, position = 50;
        for (index = 0; index <= editor->stop_count; ++index)
        {
            int right = index == editor->stop_count ? 100 : editor->stops[index].position;
            if (right - left > gap)
            {
                gap = right - left;
                position = left + gap / 2;
            }
            left = right;
        }
        color_insert_stop(dialog, position);
    }
    else if (editor->stop_count > 2)
    {
        for (index = dialog->active_stop; index + 1 < editor->stop_count; ++index)
        {
            editor->stops[index] = editor->stops[index + 1];
            dialog->original_stops[index] = dialog->original_stops[index + 1];
            dialog->original_stop_opacities[index] = dialog->original_stop_opacities[index + 1];
        }
        --editor->stop_count;
        color_select_stop(dialog, dialog->active_stop < index ? dialog->active_stop : index - 1);
    }
}

/**
 * @brief Supports custom buttons and committed RGB changes via common input.
 * @param event Borrowed UTF-8 snapshot of the dialog component; not NULL.
 * @param context Borrowed color_dialog before removing all bindings; not NULL.
 * @return Returns nothing; options are published only by the external API after OK.
 */
static void color_receive(tkui_event_utf8 *event, void *context)
{
    color_dialog *dialog = (color_dialog *)context;
    int index;
    if (dialog->updating || dialog->status != TKUI_OK)
    {
        return;
    }
    if (event->type == TKUI_EDITING_FINISHED && event->value == TKUI_EDIT_FINISH_ENTER)
    {
        /* The general editor delivers FINISHED only after validation and completion of the IME. */
        if (color_commit(dialog))
        {
            dialog->result = TKUI_DIALOG_OK;
        }
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        tkui_status status;
        if (event->source == dialog->hex)
        {
            color_read_hex(dialog);
            return;
        }
        if (event->source == dialog->hue_box)
        {
            double hue = tkui_number_box_get_value(dialog->hue_box);
            if (hue >= 0)
            {
                dialog->hue = SDL_floor(hue + 0.5);
                color_update(
                    dialog, color_from_hsv(dialog->hue, dialog->saturation, dialog->value), 1, 1);
            }
            return;
        }
        if (event->source == dialog->opacity || event->source == dialog->opacity_value ||
            event->source == dialog->position || event->source == dialog->angle)
        {
            double value = tkui_number_box_get_value(event->source);
            if (value >= 0)
            {
                if (event->source == dialog->position)
                {
                    color_position(dialog, (int)(value + 0.5));
                }
                else if (event->source == dialog->angle)
                {
                    dialog->editor->angle = (int)(value + 0.5);
                }
                else
                {
                    dialog->alpha = (int)(value + 0.5);
                    color_update(dialog, dialog->options.color, 0, 0);
                }
            }
            return;
        }
        if (event->source == dialog->gradient_kind)
        {
            int selection = tkui_combo_box_get_current_index(dialog->gradient_kind);
            if (selection >= 0)
            {
                dialog->editor->gradient_kind = (tkui_gradient_kind)selection;
                tkui_set_visible(dialog->angle_label, selection != TKUI_GRADIENT_RADIAL);
                color_remember(dialog, tkui_app_last_status(dialog->app));
                tkui_set_visible(dialog->angle, selection != TKUI_GRADIENT_RADIAL);
                color_remember(dialog, tkui_app_last_status(dialog->app));
            }
            return;
        }
        status = color_read(dialog);
        if (status != TKUI_ERROR_FORMAT)
        {
            color_remember(dialog, status);
        }
        return;
    }
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    if (event->source == dialog->cancel)
    {
        dialog->result = TKUI_DIALOG_CANCEL;
    }
    else if (event->source == dialog->accept)
    {
        if (color_commit(dialog))
        {
            dialog->result = TKUI_DIALOG_OK;
        }
    }
    else if (event->source == dialog->copy_hex || event->source == dialog->copy_css)
    {
        if (color_commit(dialog))
        {
            color_copy(dialog, event->source == dialog->copy_hex);
        }
    }
    else if (event->source == dialog->pick)
    {
        dialog->picking = 1;
        color_remember(
            dialog,
            tkui_set_text_utf8(dialog->error, "Select a pixel in the editor. Escape cancels."));
    }
    else if (event->source == dialog->mode[0] || event->source == dialog->mode[1])
    {
        color_mode_set(dialog, event->source == dialog->mode[1]);
    }
    else if (event->source == dialog->add_stop || event->source == dialog->remove_stop)
    {
        color_edit_stops(dialog, event->source == dialog->add_stop);
    }
    else if (event->source == dialog->toggle_custom)
    {
        int visible = !tkui_get_visible(dialog->custom_palette);
        tkui_set_visible(dialog->custom_palette, visible);
        color_remember(dialog, tkui_app_last_status(dialog->app));
        color_remember(dialog,
                       tkui_set_text_utf8(dialog->toggle_custom,
                                          visible ? "Hide custom colors" : "Show custom colors"));
    }
    else if (event->source == dialog->save)
    {
        if (color_commit(dialog))
        {
            dialog->options.custom_colors[dialog->selected] = dialog->options.color;
            color_remember(dialog,
                           color_paint(dialog->swatches[dialog->selected],
                                       dialog->options.color,
                                       dialog->editor ? -2 : dialog->selected));
        }
    }
    else
    {
        int row;
        for (index = 0; index < 4; ++index)
        {
            if (event->source == dialog->format_buttons[index])
            {
                color_format_set(dialog, index);
                return;
            }
        }
        if (color_is_gradient(dialog))
        {
            for (index = 0; index < dialog->editor->stop_count; ++index)
            {
                if (event->source == dialog->stops[index])
                {
                    color_select_stop(dialog, index);
                    return;
                }
            }
        }
        for (row = 0; row < 3; ++row)
        {
            for (index = 0; index < 10; ++index)
            {
                if (event->source == dialog->palette[row][index])
                {
                    tkui_color rgb =
                        row < 2 ? color_palettes[row][index] : dialog->recent_colors[index];
                    color_to_hsv(dialog, rgb);
                    color_update(dialog, rgb, 1, 1);
                    return;
                }
            }
        }
        for (index = 0; index < 16; ++index)
        {
            if (event->source == dialog->swatches[index])
            {
                color_select(dialog, index);
                break;
            }
        }
    }
}

/**
 * @brief Creates a button with borrowed context and a single selection handler.
 * @param dialog Borrowing context that lives longer than the button being created; not NULL.
 * @param parent The live container of the own window; not NULL.
 * @param text Copyable UTF-8 caption with zero; not NULL.
 * @return The borrowed button is either NULL; the first error is saved in the dialog.
 */
static tkui_widget *color_button(color_dialog *dialog, tkui_widget *parent, const char *text)
{
    tkui_widget *button = tkui_button_utf8(parent, text);
    if (!button)
    {
        color_remember(dialog, tkui_app_last_status(dialog->app));
    }
    else
    {
        color_remember(dialog, tkui_on_event_utf8(button, color_receive, dialog, NULL));
        color_remember(dialog, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    }
    return button;
}

/**
 * @brief Configures the size and spacing of a borrowed widget.
 * @param dialog Borrowed editor tracking construction errors.
 * @param widget Borrowed widget or NULL for a failed creation.
 * @param width Width in DIP or TKUI_AUTO/TKUI_FILL.
 * @param height Height in DIP or TKUI_AUTO/TKUI_FILL.
 * @param padding Inner padding in DIP.
 * @param gap Child spacing in DIP.
 * @param grow Share of available space in a stack layout.
 * @return Nothing.
 */
static void color_layout(color_dialog *dialog,
                         tkui_widget *widget,
                         int width,
                         int height,
                         int padding,
                         int gap,
                         int grow)
{
    tkui_layout layout = tkui_layout_default();
    if (!widget)
    {
        color_remember(dialog, tkui_app_last_status(dialog->app));
        return;
    }
    layout.width = width;
    layout.height = height;
    layout.padding = padding;
    layout.gap = gap;
    layout.grow = grow;
    color_remember(dialog, tkui_set_layout(widget, &layout));
}

/**
 * @brief Creates a weighted fill column in an editor grid.
 * @param dialog Borrowed editor tracking construction errors.
 * @param grid Borrowed grid.
 * @param index Zero-based column index.
 * @param minimum Minimum width in DIP.
 * @param weight Relative share of remaining width.
 * @return Nothing.
 */
static void color_column(
    color_dialog *dialog, tkui_widget *grid, int index, int minimum, int weight)
{
    tkui_grid_track track = { TKUI_FILL, minimum, weight };
    color_remember(dialog, tkui_grid_set_column(grid, index, &track));
}

/**
 * @brief Creates a semantic panel using the active theme's surface and decorative border.
 * @param dialog Borrowed editor tracking construction errors.
 * @param parent Borrowed parent container.
 * @return Borrowed column or NULL on creation failure.
 */
static tkui_widget *color_panel(color_dialog *dialog, tkui_widget *parent)
{
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_widget *panel = tkui_column_layout(parent);
    tkui_style style = { 0 };
    if (panel)
    {
        style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER;
        style.background = theme->surface;
        style.border = theme->panel_border ? theme->panel_border : theme->border;
        color_remember(dialog, tkui_set_style(panel, &style));
        color_layout(dialog,
                     panel,
                     TKUI_FILL,
                     TKUI_FILL,
                     theme->spacing * 2 / 3,
                     (theme->spacing + 2) / 3,
                     0);
    }
    return panel;
}

/**
 * @brief Creates a semibold section heading with the theme's font.
 * @param dialog Borrowed editor tracking construction errors.
 * @param parent Borrowed heading container.
 * @param text Borrowed null-terminated UTF-8 title.
 * @return Borrowed heading or NULL on failure.
 */
static tkui_widget *color_heading(color_dialog *dialog, tkui_widget *parent, const char *text)
{
    tkui_widget *label = tkui_label_utf8(parent, text);
    tkui_style style = { 0 };
    if (label)
    {
        int size = dialog->app->state.effective_theme.font_size;
        style.override_mask = TKUI_STYLE_FONT_WEIGHT | TKUI_STYLE_FONT_SIZE;
        style.font_weight = 650;
        style.font_size = size < 94 ? size + 2 : 96;
        color_remember(dialog, tkui_set_style(label, &style));
    }
    else
    {
        color_remember(dialog, tkui_app_last_status(dialog->app));
    }
    return label;
}

/**
 * @brief Creates an input picture with an editor-owned drawing buffer transferred to PictureBox.
 * @param dialog Borrowed editor tracking construction errors.
 * @param parent Borrowed container.
 * @param width Width of the source image in pixels.
 * @param height Height of the source image in pixels.
 * @param display_height Widget height in DIP.
 * @return Borrowed picture or NULL on failure. The widget owns the buffer after publish.
 */
static tkui_widget *color_picture(
    color_dialog *dialog, tkui_widget *parent, int width, int height, int display_height)
{
    tkui_widget *widget = tkui_picture_box(parent);
    tkui_picture_state picture = { TKUI_PICTURE_STRETCH, NULL, width, height };
    tkui_style style = { 0 };
    if (!widget)
    {
        color_remember(dialog, tkui_app_last_status(dialog->app));
        return NULL;
    }
    color_layout(dialog, widget, TKUI_FILL, display_height, 0, 0, 1);
    style.override_mask = TKUI_STYLE_BORDER;
    style.border = dialog->app->state.effective_theme.control_border;
    color_remember(dialog, tkui_set_style(widget, &style));
    if (dialog->status != TKUI_OK)
    {
        return NULL;
    }
    picture.pixels = (uint32_t *)tkui_alloc((size_t)width * height * sizeof(uint32_t));
    if (!picture.pixels)
    {
        color_remember(dialog, TKUI_ERROR_MEMORY);
        return NULL;
    }
    color_remember(dialog, tkui_sdl_app_image_publish(widget, picture, NULL));
    return dialog->status == TKUI_OK ? widget : NULL;
}

/**
 * @brief Creates a labelled number box with a bounded nonnegative domain.
 * @param dialog Borrowed editor tracking construction errors.
 * @param parent Borrowed input container.
 * @param label Borrowed accessible label, not NULL.
 * @param value Initial numeric value in the units of the label.
 * @param maximum Inclusive maximum in those units.
 * @return Borrowed number box or NULL on creation failure.
 */
static tkui_widget *color_number(
    color_dialog *dialog, tkui_widget *parent, tkui_widget *label, double value, double maximum)
{
    tkui_widget *box = tkui_number_box(parent, value);
    if (!box || !label)
    {
        color_remember(dialog, box ? TKUI_ERROR_MEMORY : tkui_app_last_status(dialog->app));
        return NULL;
    }
    color_remember(dialog, tkui_set_labelled_by(box, label));
    color_remember(dialog, tkui_number_box_set_range(box, 0, maximum));
    color_remember(dialog, tkui_on_event_utf8(box, color_receive, dialog, NULL));
    return box;
}

/**
 * @brief Builds the picker and its hue and optional opacity controls.
 * @param dialog Borrowed dialog with a live window.
 * @param panel Borrowed spectrum card.
 * @return Nothing. Construction errors are latched in the dialog.
 */
static void color_build_spectrum(color_dialog *dialog, tkui_widget *panel)
{
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_widget *row = tkui_row_layout(panel);
    tkui_widget *tracks;
    int gap = theme->spacing * 2 / 3;
    int index, count = dialog->editor ? 2 : 1;
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, gap, 0);
    dialog->plane = color_picture(dialog, row, COLOR_PLANE_SIZE, COLOR_PLANE_SIZE, 258);
    dialog->pick = color_button(dialog, row, "Pick");
    color_layout(dialog, dialog->pick, 52, theme->control_height, 2, 0, 0);
    color_remember(dialog,
                   tkui_set_tooltip_utf8(dialog->pick, "Pick a color from the editor window"));
    tracks = tkui_grid_layout(panel, count, 3);
    color_layout(dialog, tracks, TKUI_FILL, TKUI_AUTO, 0, (theme->spacing + 2) / 3, 0);
    for (index = 0; index < count && dialog->status == TKUI_OK; ++index)
    {
        tkui_widget *label, *track, *number;
        label = tkui_label_utf8(tracks, index ? "Opacity (%)" : "Hue (deg)");
        track = color_picture(
            dialog, tracks, COLOR_TRACK_WIDTH, COLOR_TRACK_HEIGHT, COLOR_TRACK_HEIGHT);
        color_layout(dialog, track, COLOR_TRACK_WIDTH, COLOR_TRACK_HEIGHT, 0, 0, 0);
        number = color_number(dialog, tracks, label, index ? dialog->alpha : 0, index ? 100 : 360);
        color_layout(dialog, number, 66, TKUI_AUTO, 0, 0, 0);
        color_remember(dialog, tkui_grid_set_cell(label, index, 0, 1, 1));
        color_remember(dialog, tkui_grid_set_cell(track, index, 1, 1, 1));
        color_remember(dialog, tkui_grid_set_cell(number, index, 2, 1, 1));
        if (index)
        {
            dialog->opacity_track = track;
            dialog->opacity = number;
        }
        else
        {
            dialog->hue_track = track;
            dialog->hue_box = number;
        }
    }
}

/**
 * @brief Builds the numeric and hex editors and the original and selected samples.
 * @param dialog Borrowed working editor.
 * @param panel Borrowed values card.
 * @return Nothing. Construction errors are latched in the dialog.
 */
static void color_build_values(color_dialog *dialog, tkui_widget *panel)
{
    static const char *const formats[] = { "HEX", "RGB", "HSL", "OKLCH" };
    static const char *const names[] = { "R", "G", "B" };
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_widget *row, *hex_label, *sample_panel, *label;
    int gap = theme->spacing * 2 / 3;
    int index;
    dialog->heading = color_heading(dialog, panel, "Selected color");
    row = tkui_grid_layout(panel, 1, 4);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, 2, 0);
    for (index = 0; index < 4; ++index)
    {
        color_column(dialog, row, index, 0, 1);
        dialog->format_buttons[index] = color_button(dialog, row, formats[index]);
        color_layout(dialog, dialog->format_buttons[index], 59, theme->control_height, 3, 0, 0);
        color_remember(dialog, tkui_grid_set_cell(dialog->format_buttons[index], 0, index, 1, 1));
    }
    row = tkui_row_layout(panel);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, gap, 0);
    hex_label = tkui_label_utf8(row, "HEX");
    color_layout(dialog, hex_label, 58, TKUI_FILL, 0, 0, 0);
    dialog->hex = tkui_edit_line_utf8(row, "");
    if (!dialog->hex)
    {
        color_remember(dialog, tkui_app_last_status(dialog->app));
        return;
    }
    color_layout(dialog, dialog->hex, 122, TKUI_AUTO, 0, 0, 1);
    dialog->copy_hex = color_button(dialog, row, "Copy");
    color_layout(dialog, dialog->copy_hex, 56, theme->control_height, 2, 0, 0);
    color_remember(dialog, tkui_set_tooltip_utf8(dialog->copy_hex, "Copy hexadecimal color"));
    color_remember(dialog, tkui_set_labelled_by(dialog->hex, hex_label));
    color_remember(dialog, tkui_edit_line_set_max_length(dialog->hex, 7));
    color_remember(dialog, tkui_on_event_utf8(dialog->hex, color_receive, dialog, NULL));
    dialog->details = tkui_grid_layout(panel, dialog->editor ? 5 : 3, 2);
    color_layout(dialog, dialog->details, TKUI_FILL, TKUI_AUTO, 0, (theme->spacing + 2) / 3, 0);
    color_column(dialog, dialog->details, 1, 0, 1);
    for (index = 0; index < 3 && dialog->status == TKUI_OK; ++index)
    {
        label = tkui_label_utf8(dialog->details, names[index]);
        dialog->channel_labels[index] = label;
        dialog->channels[index] = color_number(dialog, dialog->details, label, 0, 255);
        color_layout(dialog, label, 116, TKUI_FILL, 0, 0, 0);
        color_layout(dialog, dialog->channels[index], TKUI_FILL, TKUI_AUTO, 0, 0, 0);
        color_remember(dialog,
                       tkui_number_box_set_spin_button_placement(dialog->channels[index],
                                                                 TKUI_NUMBER_SPIN_INLINE));
        color_remember(dialog, tkui_grid_set_cell(label, index, 0, 1, 1));
        color_remember(dialog, tkui_grid_set_cell(dialog->channels[index], index, 1, 1, 1));
    }
    if (dialog->editor)
    {
        label = tkui_label_utf8(dialog->details, "Opacity (%)");
        dialog->opacity_value = color_number(dialog, dialog->details, label, dialog->alpha, 100);
        color_layout(dialog, dialog->opacity_value, TKUI_FILL, TKUI_AUTO, 0, 0, 0);
        color_remember(dialog, tkui_grid_set_cell(label, 3, 0, 1, 1));
        color_remember(dialog, tkui_grid_set_cell(dialog->opacity_value, 3, 1, 1, 1));
        color_remember(dialog,
                       tkui_number_box_set_spin_button_placement(dialog->opacity_value,
                                                                 TKUI_NUMBER_SPIN_INLINE));
        dialog->position_label = tkui_label_utf8(dialog->details, "Position (%)");
        dialog->position = color_number(dialog, dialog->details, dialog->position_label, 0, 100);
        color_remember(dialog, tkui_grid_set_cell(dialog->position_label, 4, 0, 1, 1));
        color_remember(dialog, tkui_grid_set_cell(dialog->position, 4, 1, 1, 1));
        color_layout(dialog, dialog->position, TKUI_FILL, TKUI_AUTO, 0, 0, 0);
        color_remember(
            dialog,
            tkui_number_box_set_spin_button_placement(dialog->position, TKUI_NUMBER_SPIN_INLINE));
    }
    row = tkui_row_layout(panel);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, gap, 0);
    for (index = 0; index < 2; ++index)
    {
        tkui_widget *sample;
        sample_panel = tkui_column_layout(row);
        color_layout(dialog, sample_panel, TKUI_FILL, TKUI_AUTO, 0, (theme->spacing + 2) / 3, 1);
        label = tkui_label_utf8(sample_panel, index ? "After" : "Before");
        color_remember(dialog, tkui_set_text_align(label, TKUI_TEXT_CENTER));
        sample = tkui_label_utf8(sample_panel, "");
        color_layout(dialog, sample, TKUI_FILL, theme->control_height, 2, 0, 0);
        color_remember(dialog, tkui_set_text_align(sample, TKUI_TEXT_CENTER));
        if (index)
        {
            dialog->preview = sample;
        }
        else
        {
            dialog->original = sample;
        }
    }
}

/**
 * @brief Builds the palette groups and the contrast preview.
 * @param dialog Borrowed working editor.
 * @param panel Borrowed palettes card.
 * @return Nothing. Construction errors are latched in the dialog.
 */
static void color_build_palettes(color_dialog *dialog, tkui_widget *panel)
{
    static const char *const labels[] = { "Basic", "Material", "Recent" };
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_widget *grid, *row;
    tkui_style style = { 0 };
    int group, index;
    int custom_columns = dialog->editor ? 8 : 4;
    color_heading(dialog, panel, "Palettes");
    for (group = 0; group < 3 && dialog->status == TKUI_OK; ++group)
    {
        int count = group < 2 ? 10 : dialog->recent_color_count;
        color_layout(dialog, tkui_label_utf8(panel, labels[group]), TKUI_FILL, TKUI_AUTO, 0, 0, 0);
        if (!count)
        {
            color_layout(
                dialog, tkui_label_utf8(panel, "No recent colors"), TKUI_FILL, TKUI_AUTO, 0, 0, 0);
            continue;
        }
        grid = tkui_grid_layout(panel, 1, 10);
        color_layout(dialog, grid, TKUI_FILL, TKUI_AUTO, 0, (theme->spacing + 2) / 3, 0);
        for (index = 0; index < 10; ++index)
        {
            color_column(dialog, grid, index, 0, 1);
        }
        for (index = 0; index < count && dialog->status == TKUI_OK; ++index)
        {
            tkui_widget *swatch = color_button(dialog, grid, "");
            tkui_color rgb =
                group < 2 ? color_palettes[group][index] : dialog->recent_colors[index];
            dialog->palette[group][index] = swatch;
            color_layout(dialog, swatch, 24, 24, 0, 0, 0);
            color_remember(dialog, tkui_grid_set_cell(swatch, 0, index, 1, 1));
            color_remember(dialog, tkui_button_set_variant(swatch, TKUI_BUTTON_PRIMARY));
            color_remember(dialog, color_paint(swatch, rgb, -2));
        }
    }

    color_heading(dialog, panel, "Contrast");
    row = tkui_row_layout(panel);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, theme->spacing * 2 / 3, 0);
    dialog->contrast_sample = tkui_label_utf8(row, "Aa");
    color_layout(dialog, dialog->contrast_sample, 60, theme->control_height * 3 / 2, 0, 0, 0);
    color_remember(dialog, tkui_set_text_align(dialog->contrast_sample, TKUI_TEXT_CENTER));
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT |
                          TKUI_STYLE_FONT_WEIGHT | TKUI_STYLE_FONT_SIZE;
    style.font_weight = 700;
    style.font_size = theme->font_size > 64 ? 96 : theme->font_size * 3 / 2;
    color_remember(dialog, tkui_set_style(dialog->contrast_sample, &style));
    dialog->contrast_text = tkui_label_utf8(row, "");
    color_layout(dialog, dialog->contrast_text, TKUI_FILL, TKUI_AUTO, 0, 0, 1);
    dialog->contrast_rating = tkui_badge_utf8(panel, "");
    color_layout(dialog, dialog->contrast_rating, TKUI_AUTO, TKUI_AUTO, 0, 0, 0);

    dialog->toggle_custom = color_button(dialog,
                                         panel,
                                         dialog->options.show_full_palette ? "Hide custom colors"
                                                                           : "Show custom colors");
    dialog->custom_palette = tkui_column_layout(panel);
    panel = dialog->custom_palette;
    color_layout(dialog, panel, TKUI_FILL, TKUI_AUTO, 0, theme->spacing / 2, 0);
    if (panel)
    {
        color_heading(dialog, panel, "Custom colors");
        grid = tkui_grid_layout(panel, 16 / custom_columns, custom_columns);
        color_layout(dialog, grid, TKUI_FILL, TKUI_AUTO, 0, (theme->spacing + 2) / 3, 0);
        for (index = 0; index < custom_columns; ++index)
        {
            color_column(dialog, grid, index, 0, 1);
        }
        for (index = 0; index < 16 && dialog->status == TKUI_OK; ++index)
        {
            tkui_widget *swatch = color_button(dialog, grid, "");
            dialog->swatches[index] = swatch;
            color_layout(dialog, swatch, dialog->editor ? 26 : 76, theme->control_height, 2, 0, 0);
            color_remember(
                dialog,
                tkui_grid_set_cell(swatch, index / custom_columns, index % custom_columns, 1, 1));
            color_remember(dialog, tkui_button_set_variant(swatch, TKUI_BUTTON_PRIMARY));
            color_remember(dialog,
                           color_paint(swatch,
                                       dialog->options.custom_colors[index],
                                       dialog->editor ? -2 : index));
        }
        dialog->save = color_button(dialog, panel, "Save to custom color 1");
        tkui_set_visible(panel, !!dialog->options.show_full_palette);
        color_remember(dialog, tkui_app_last_status(dialog->app));
    }
}

/**
 * @brief Builds the gradient geometry controls, draggable ramp and keyboard stop selectors.
 * @param dialog Borrowed extended editor with valid working gradient options.
 * @param content Borrowed scrollable editor body.
 * @return Nothing. Construction errors are latched in the dialog.
 */
static void color_build_gradient(color_dialog *dialog, tkui_widget *content)
{
    static const char *const kinds[] = { "Linear gradient", "Radial gradient", "Conic gradient" };
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_widget *row, *space;
    int index;
    dialog->gradient_panel = color_panel(dialog, content);
    color_layout(dialog,
                 dialog->gradient_panel,
                 TKUI_FILL,
                 TKUI_AUTO,
                 theme->spacing * 2 / 3,
                 (theme->spacing + 2) / 3,
                 0);
    row = tkui_row_layout(dialog->gradient_panel);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, theme->spacing * 2 / 3, 0);
    dialog->gradient_kind = tkui_combo_box(row);
    color_layout(dialog, dialog->gradient_kind, 174, TKUI_AUTO, 0, 0, 0);
    if (!dialog->gradient_kind)
    {
        return;
    }
    for (index = 0; index < 3; ++index)
    {
        color_remember(dialog,
                       tkui_combo_box_add_item_utf8(dialog->gradient_kind, kinds[index], NULL));
    }
    color_remember(
        dialog,
        tkui_combo_box_set_current_index(dialog->gradient_kind, dialog->editor->gradient_kind));
    color_remember(dialog, tkui_on_event_utf8(dialog->gradient_kind, color_receive, dialog, NULL));
    space = tkui_spacer(row);
    color_layout(dialog, space, TKUI_FILL, TKUI_AUTO, 0, 0, 1);
    dialog->add_stop = color_button(dialog, row, "Add stop");
    dialog->remove_stop = color_button(dialog, row, "Remove stop");
    dialog->angle_label = tkui_label_utf8(row, "Angle (deg)");
    color_layout(dialog, dialog->angle_label, TKUI_AUTO, TKUI_FILL, 0, 0, 0);
    dialog->angle = color_number(dialog, row, dialog->angle_label, dialog->editor->angle, 360);
    color_layout(dialog, dialog->angle, 90, TKUI_AUTO, 0, 0, 0);
    color_remember(
        dialog, tkui_number_box_set_spin_button_placement(dialog->angle, TKUI_NUMBER_SPIN_INLINE));

    dialog->gradient = color_picture(dialog,
                                     dialog->gradient_panel,
                                     COLOR_GRADIENT_WIDTH,
                                     COLOR_GRADIENT_HEIGHT,
                                     COLOR_GRADIENT_HEIGHT);
    color_remember(
        dialog,
        tkui_set_tooltip_utf8(dialog->gradient,
                              "Drag a stop to move it. Double-click the gradient to add one."));
    row = tkui_row_layout(dialog->gradient_panel);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, 0, 0);
    for (index = 0; index < TKUI_GRADIENT_MAX_STOPS; ++index)
    {
        dialog->stop_gaps[index] = tkui_spacer(row);
        color_layout(dialog, dialog->stop_gaps[index], 0, 0, 0, 0, 0);
        dialog->stops[index] = color_button(dialog, row, "");
        color_layout(dialog, dialog->stops[index], 52, TKUI_AUTO, 0, 0, 0);
    }
    dialog->stop_gaps[index] = tkui_spacer(row);
    color_layout(dialog, dialog->stop_gaps[index], 0, 0, 0, 0, 0);
}

/**
 * @brief Composes the modal editor with three adjacent cards and a persistent action row.
 * @param dialog Borrowed working editor with copied and validated settings.
 * @return OK or construction error. The caller destroys partial windows.
 */
static tkui_status color_build(color_dialog *dialog)
{
    const tkui_theme *theme = &dialog->app->state.effective_theme;
    tkui_widget *root, *scroll, *content, *row, *grid, *panels[3];
    int index;
    int gap = theme->spacing * 2 / 3;
    int width = dialog->editor ? 1040 : 1060;
    int height = dialog->editor ? 680 : 580;
    const char *title = dialog->editor ? "Color editor" : "Choose color";
    dialog->window = tkui_window_create_utf8(dialog->app, title, width, height);
    if (!dialog->window)
    {
        return tkui_app_last_status(dialog->app);
    }
    dialog->window->modal_pointer = color_pointer;
    dialog->window->modal_key = color_key;
    dialog->window->modal_context = dialog;
    color_remember(dialog, tkui_window_begin_update(dialog->window));
    root = tkui_window_root(dialog->window);
    color_layout(dialog, root, TKUI_FILL, TKUI_FILL, gap, gap, 0);
    scroll = tkui_scroll_view(root);
    color_layout(dialog, scroll, TKUI_FILL, TKUI_FILL, 0, 0, 1);
    color_remember(dialog, tkui_scroll_view_set_axes(scroll, 1, 1));
    content = tkui_column_layout(scroll);
    color_layout(dialog, content, TKUI_FILL, TKUI_AUTO, 0, gap, 0);
    if (dialog->editor)
    {
        row = tkui_row_layout(content);
        color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, 2, 0);
        dialog->mode[0] = color_button(dialog, row, "Color");
        dialog->mode[1] = color_button(dialog, row, "Gradient");
        color_layout(dialog, dialog->mode[0], 128, TKUI_AUTO, 0, 0, 0);
        color_layout(dialog, dialog->mode[1], 128, TKUI_AUTO, 0, 0, 0);
    }
    grid = tkui_grid_layout(content, 1, 3);
    color_layout(dialog, grid, TKUI_FILL, TKUI_AUTO, 0, gap, 0);
    for (index = 0; index < 3 && dialog->status == TKUI_OK; ++index)
    {
        int minimum = index == 1 ? 250 : 292;
        color_column(dialog, grid, index, minimum, index == 0 ? 2 : 1);
        panels[index] = color_panel(dialog, grid);
        color_remember(dialog, tkui_grid_set_cell(panels[index], 0, index, 1, 1));
    }
    if (dialog->status != TKUI_OK)
    {
        return dialog->status;
    }
    color_build_spectrum(dialog, panels[0]);
    color_build_values(dialog, panels[1]);
    color_build_palettes(dialog, panels[2]);
    if (dialog->editor && dialog->status == TKUI_OK)
    {
        color_build_gradient(dialog, content);
    }

    row = tkui_row_layout(root);
    color_layout(dialog, row, TKUI_FILL, TKUI_AUTO, 0, gap, 0);
    dialog->copy_css = color_button(dialog, row, "Copy CSS");
    dialog->error = tkui_label_utf8(row, "");
    color_layout(dialog, dialog->error, TKUI_FILL, TKUI_FILL, 0, 0, 1);
    dialog->cancel = color_button(dialog, row, "Cancel");
    dialog->accept = color_button(dialog, row, "Apply");
    color_remember(dialog, tkui_button_set_variant(dialog->accept, TKUI_BUTTON_PRIMARY));
    if (dialog->status != TKUI_OK)
    {
        return dialog->status;
    }
    color_to_hsv(dialog, dialog->options.color);
    color_format_set(dialog, COLOR_RGB);
    if (dialog->editor)
    {
        color_mode_set(dialog, !!dialog->editor->edit_gradient);
    }
    else
    {
        color_update(dialog, dialog->options.color, 1, 1);
    }
    if (dialog->status == TKUI_OK)
    {
        color_remember(dialog, tkui_window_end_update(dialog->window));
    }
    return dialog->status;
}
#endif

/**
 * @brief Runs the shared color scene with atomic output.
 * @param app Live application UI thread; not NULL, borrowed until returned.
 * @param owner Available window of the same application outside update or NULL; borrowed.
 * @param options Mandatory RGB 0x00RRGGBB and 16 colors; copied before creating widgets. Undo
 *     and error save the structure entirely, OK updates the color and working palette.
 * @param editor Optional validated local extended settings, owned by the caller of this helper.
 * @param preview Optional working-color callback on the UI thread.
 * @param context Borrowed data passed to the preview callback, potentially NULL.
 * @return OK/CANCEL or NONE with last_status; without text returns UNSUPPORTED after validation.
 */
static tkui_dialog_result color_show(tkui_app *app,
                                     tkui_window *owner,
                                     tkui_color_dialog_options *options,
                                     tkui_color_editor_options *editor,
                                     tkui_color_preview_fn preview,
                                     void *context)
{
    tkui_status status = tkui_sdl_app_check(app);
    int index;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
    if (!options || options->color > 0xffffff || app->state.quit_requested ||
        (owner && (tkui_sdl_app_widget_check(owner) != TKUI_OK || owner->state.app != app ||
                   owner->state.kind != TKUI_WINDOW || owner->state.update_depth ||
                   !tkui_core_tree_enabled(&tkui_sdl_app_tree, owner))))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    for (index = 0; index < 16; ++index)
    {
        if (options->custom_colors[index] > 0xffffff)
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return TKUI_DIALOG_NONE;
        }
    }
    status = tkui_sdl_app_dialog_prepare(NULL);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        color_dialog dialog = { 0 };
        dialog.app = app;
        dialog.options = *options;
        dialog.editor = editor;
        dialog.recent_color_count = app->recent_color_count;
        memcpy(dialog.recent_colors, app->recent_colors, sizeof(dialog.recent_colors));
        dialog.original_color = options->color;
        dialog.original_opacity = dialog.alpha = editor ? editor->opacity : 100;
        if (editor)
        {
            for (index = 0; index < editor->stop_count; ++index)
            {
                dialog.original_stops[index] = editor->stops[index].color;
                dialog.original_stop_opacities[index] = editor->stops[index].opacity;
            }
            dialog.active_stop = editor->stop_count > 2 ? 1 : 0;
        }
        dialog.live_preview = preview;
        dialog.preview_context = context;
        status = color_build(&dialog);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_modal_run(dialog.window, owner, &dialog.result);
            color_drag(&dialog, NULL);
        }
        if (status == TKUI_OK)
        {
            status = dialog.status;
        }
        /* After destroy, dead bindings are no longer called, even with a deferred collector. */
        tkui_window_destroy(dialog.window);
        if (status == TKUI_OK && dialog.result == TKUI_DIALOG_OK)
        {
            int count = app->recent_color_count;
            for (index = 0; index < count && app->recent_colors[index] != dialog.options.color;
                 ++index)
            {
            }
            if (index == count &&
                count < (int)(sizeof(app->recent_colors) / sizeof(app->recent_colors[0])))
            {
                ++app->recent_color_count;
            }
            else if (index == count)
            {
                --index;
            }
            for (; index > 0; --index)
            {
                app->recent_colors[index] = app->recent_colors[index - 1];
            }
            app->recent_colors[0] = dialog.options.color;
            if (editor)
            {
                memcpy(editor->solid.custom_colors,
                       dialog.options.custom_colors,
                       sizeof(editor->solid.custom_colors));
            }
            else
            {
                *options = dialog.options;
            }
        }
        tkui_sdl_app_remember(app, status);
        return status == TKUI_OK ? dialog.result : TKUI_DIALOG_NONE;
    }
#else
    (void)editor;
    (void)preview;
    (void)context;
    tkui_sdl_app_remember(app, TKUI_ERROR_UNSUPPORTED);
    return TKUI_DIALOG_NONE;
#endif
}

/**
 * @brief Displays the shared solid color dialog and reports live sRGB changes.
 * @param app Borrowed application on the UI thread, not NULL.
 * @param owner Borrowed window of the same application, or NULL.
 * @param options Initial and confirmed packed RGB color and palette, not NULL.
 * @param preview Optional callback for changes to the working sRGB color.
 * @param context Borrowed callback context, possibly NULL.
 * @return OK, CANCEL, or NONE on error with details in tkui_app_last_status.
 */
tkui_dialog_result tkui_color_dialog_show_preview(tkui_app *app,
                                                  tkui_window *owner,
                                                  tkui_color_dialog_options *options,
                                                  tkui_color_preview_fn preview,
                                                  void *context)
{
    return color_show(app, owner, options, NULL, preview, context);
}

/**
 * @brief Opens the shared editor with solid color, opacity and gradient modes.
 * @param app Borrowed application on its UI thread, not NULL.
 * @param owner Borrowed window of the same application, or NULL.
 * @param options Initial and confirmed options, not NULL. Cancel and errors preserve them.
 * @return OK on Apply, CANCEL on dismissal, or NONE with details in tkui_app_last_status.
 */
tkui_dialog_result tkui_color_editor_show(tkui_app *app,
                                          tkui_window *owner,
                                          tkui_color_editor_options *options)
{
    tkui_status status = tkui_sdl_app_check(app);
    tkui_color_editor_options working;
    tkui_dialog_result result;
    int index;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
    if (!options || options->opacity < 0 || options->opacity > 100 || options->stop_count < 0 ||
        options->stop_count == 1 || options->stop_count > TKUI_GRADIENT_MAX_STOPS ||
        options->angle < 0 || options->angle > 360 ||
        options->gradient_kind < TKUI_GRADIENT_LINEAR ||
        options->gradient_kind > TKUI_GRADIENT_CONIC)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    for (index = 0; index < options->stop_count; ++index)
    {
        const tkui_gradient_stop *stop = options->stops + index;
        if (stop->color > 0xffffff || stop->opacity < 0 || stop->opacity > 100 ||
            stop->position < 0 || stop->position > 100 ||
            (index && stop->position < options->stops[index - 1].position))
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return TKUI_DIALOG_NONE;
        }
    }
    working = *options;
    if (!working.stop_count)
    {
        working.stop_count = 2;
        working.stops[0] = (tkui_gradient_stop){ working.solid.color, working.opacity, 0 };
        working.stops[1] = (tkui_gradient_stop){ working.solid.color, working.opacity, 100 };
    }
    result = color_show(app, owner, &working.solid, &working, NULL, NULL);
    if (result == TKUI_DIALOG_OK)
    {
        *options = working;
    }
    return result;
}

/**
 * @brief Displays the color dialog and commits the color and palette on confirmation.
 * @param app Borrowed application on the UI thread, not NULL.
 * @param owner Borrowed window of the same application, or NULL.
 * @param options Borrowed initial and confirmed color and custom palette, not NULL.
 * @return OK, CANCEL, or NONE on error with details in tkui_app_last_status.
 */
tkui_dialog_result tkui_color_dialog_show(tkui_app *app,
                                          tkui_window *owner,
                                          tkui_color_dialog_options *options)
{
    return tkui_color_dialog_show_preview(app, owner, options, NULL, NULL);
}
