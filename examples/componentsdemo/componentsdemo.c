/** @file @brief Interactive Neumorphic component gallery using the public C99 API. */
#include "tactik/tkui_utf8.h"
#include "tactik/tkui_utf8_types.h"
#include <stdio.h>
#include <string.h>

#ifdef TACTIK_EXAMPLE_SMOKE
#define SDL_MAIN_HANDLED
#include "../shared/sdl_smoke_surface.h"
#endif

enum
{
    DEMO_COLUMNS = 4,
    DEMO_STYLED_WIDGETS = 32,
    DEMO_SPACING = 12,
    DEMO_CONTROL_HEIGHT = 34,
    DEMO_WINDOW_WIDTH = 990,
    DEMO_WINDOW_HEIGHT = 1000
};

/** @brief Semantic palette roles for the gallery's composite examples. */
typedef enum demo_surface
{
    DEMO_RULE,
    DEMO_BASE,
    DEMO_RAISED,
    DEMO_PRESSED,
    DEMO_ACCENT,
    DEMO_SKELETON,
    DEMO_MUTED_TEXT,
    DEMO_ERROR_TEXT
} demo_surface;

/** @brief Borrowed widget and style recipe reapplied when the appearance changes. */
typedef struct demo_sample
{
    tkui_widget *widget;
    demo_surface surface;
    int radius;
} demo_sample;

/** @brief Scene handles borrowed from the app. The context outlives all event handlers. */
typedef struct components_demo
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *scroll, *status, *email, *error_email, *error_text;
    tkui_widget *slider, *percentage, *progress, *ring;
    tkui_widget *tabs, *breadcrumb, *path_status, *step_status;
    tkui_widget *pages[DEMO_COLUMNS], *steps[DEMO_COLUMNS], *previous, *next;
    tkui_widget *empty_title, *empty_description, *notice, *activity, *spinner, *inventory;
    tkui_widget *clear_filters, *confirm, *toggle_loading;
    demo_sample samples[DEMO_STYLED_WIDGETS];
    int sample_count, current_page, current_step, loading;
#ifdef TACTIK_EXAMPLE_SMOKE
    int smoke, compact, captured;
#endif
} components_demo;

/** @brief The checkout captions match the four independent step buttons. */
static const char *const step_names[DEMO_COLUMNS] = { "Account", "Details", "Review", "Payment" };

/** @brief Human-readable status displayed below the selected checkout step. */
static const char *const step_details[DEMO_COLUMNS] = { "Account: select an account",
                                                        "Details: enter your information",
                                                        "Review: confirm the order",
                                                        "Payment: choose a payment method" };

/**
 * @brief Apply layout dimensions, padding and spacing without changing other layout settings.
 * @param widget Borrowed widget, or NULL after failed creation.
 * @param width Width in DIP or a TKUI_FILL or TKUI_AUTO sizing rule.
 * @param height Height in DIP or a TKUI_FILL or TKUI_AUTO sizing rule.
 * @param padding Inner inset in DIP.
 * @param gap Distance between child widgets in DIP.
 * @param grow Relative share when the parent allocates extra space, or zero for the default.
 * @return The same widget on success or NULL on an invalid widget or layout.
 */
static tkui_widget *demo_place(
    tkui_widget *widget, int width, int height, int padding, int gap, int grow)
{
    tkui_layout layout = tkui_get_layout(widget);
    layout.width = width;
    layout.height = height;
    layout.padding = padding;
    layout.gap = gap;
    layout.grow = grow;
    return widget && tkui_set_layout(widget, &layout) == TKUI_OK ? widget : NULL;
}

/**
 * @brief Create a vertically arranged group with a flexible width.
 * @param parent Borrowed parent that owns the group.
 * @param height Height in DIP or a TKUI_FILL or TKUI_AUTO sizing rule.
 * @param padding Inner inset in DIP.
 * @param gap Distance between children in DIP.
 * @param grow Relative share of a horizontal parent, or zero for the default.
 * @return Borrowed group or NULL on allocation or layout failure.
 */
static tkui_widget *demo_column(tkui_widget *parent, int height, int padding, int gap, int grow)
{
    return demo_place(tkui_column_layout(parent), TKUI_FILL, height, padding, gap, grow);
}

/**
 * @brief Create a horizontally arranged group with a flexible width.
 * @param parent Borrowed parent that owns the group.
 * @param height Height in DIP or a TKUI_FILL or TKUI_AUTO sizing rule.
 * @param gap Distance between children in DIP.
 * @return Borrowed group or NULL on allocation or layout failure.
 */
static tkui_widget *demo_row(tkui_widget *parent, int height, int gap)
{
    return demo_place(tkui_row_layout(parent), TKUI_FILL, height, 0, gap, 0);
}

/**
 * @brief Add a text label using the theme's font family and the requested typographic role.
 * @param parent Borrowed parent that owns the label.
 * @param text Non-null UTF-8 content, copied by the widget.
 * @param height Height in DIP or TKUI_AUTO.
 * @param size Font size in DIP or zero to use the theme.
 * @param weight Font weight from 1 to 1000 or zero to use the theme.
 * @return Borrowed label or NULL on allocation or styling failure.
 */
static tkui_widget *demo_label(
    tkui_widget *parent, const char *text, int height, int size, int weight)
{
    tkui_widget *widget = demo_place(tkui_label_utf8(parent, text), TKUI_FILL, height, 0, 0, 0);
    tkui_style style = { 0 };
    if (size)
    {
        style.override_mask |= TKUI_STYLE_FONT_SIZE;
        style.font_size = size;
    }
    if (weight)
    {
        style.override_mask |= TKUI_STYLE_FONT_WEIGHT;
        style.font_weight = weight;
    }
    return widget && tkui_set_style(widget, &style) == TKUI_OK ? widget : NULL;
}

/**
 * @brief Record a composite surface or status label for palette updates.
 * @param demo Non-null scene owning the list of styled widgets.
 * @param widget Borrowed widget, or NULL after failed creation.
 * @param surface Palette role to reapply.
 * @param radius Optional roundness in DIP, zero for square corners.
 * @return Nonzero on success, zero on allocation or capacity error.
 */
static int demo_remember_sample(components_demo *demo,
                                tkui_widget *widget,
                                demo_surface surface,
                                int radius)
{
    if (!widget || demo->sample_count == DEMO_STYLED_WIDGETS)
    {
        return 0;
    }
    demo->samples[demo->sample_count++] = (demo_sample){ widget, surface, radius };
    return 1;
}

/**
 * @brief Recolor a sample from the current theme and preserve its typography.
 * @param sample Borrowed styling entry whose widget remains alive.
 * @param theme Borrowed palette returned by the library.
 * @return TKUI_OK or the widget styling error.
 */
static tkui_status demo_apply_sample(const demo_sample *sample, const tkui_theme *theme)
{
    tkui_style style = tkui_get_style(sample->widget);
    style.override_mask |= TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.radius = sample->radius;
    style.border = theme->border;
    switch (sample->surface)
    {
        case DEMO_RULE:
        case DEMO_SKELETON:
            style.background = theme->border;
            break;
        case DEMO_BASE:
            style.background = theme->background;
            break;
        case DEMO_RAISED:
            style.background = theme->surface_raised;
            break;
        case DEMO_PRESSED:
            style.background = theme->disabled;
            style.border = theme->control_border;
            break;
        case DEMO_ACCENT:
            style.override_mask |= TKUI_STYLE_TEXT;
            style.background = theme->accent;
            style.border = theme->accent;
            style.text = theme->accent_text;
            break;
        case DEMO_MUTED_TEXT:
        case DEMO_ERROR_TEXT:
            style.override_mask =
                (style.override_mask | TKUI_STYLE_TEXT) &
                ~(unsigned)(TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS);
            style.text = sample->surface == DEMO_ERROR_TEXT ? theme->error : theme->muted;
            break;
    }
    return tkui_set_style(sample->widget, &style);
}

/**
 * @brief Apply palette changes in one layout batch.
 * @param demo Non-null initialized scene.
 * @return Nonzero when every sample and the update batch succeed.
 */
static int demo_refresh(components_demo *demo)
{
    tkui_theme theme = tkui_app_theme(demo->app);
    int success = tkui_window_begin_update(demo->window) == TKUI_OK;
    if (!success)
    {
        return 0;
    }
    for (int index = 0; index < demo->sample_count; ++index)
    {
        success = demo_apply_sample(&demo->samples[index], &theme) == TKUI_OK && success;
    }
    return tkui_window_end_update(demo->window) == TKUI_OK && success;
}

/**
 * @brief Create a named gallery section with a thin thematic divider.
 * @param demo Non-null scene used to remember the divider's palette role.
 * @param parent Borrowed column that owns the section.
 * @param title Non-null UTF-8 heading, copied by the label.
 * @return Borrowed section or NULL on allocation or layout failure.
 */
static tkui_widget *demo_section(components_demo *demo, tkui_widget *parent, const char *title)
{
    tkui_widget *section = demo_column(parent, TKUI_AUTO, 0, 5, 0);
    tkui_widget *heading = demo_label(section, title, 22, 16, 700);
    tkui_widget *rule = demo_place(tkui_spacer(section), TKUI_FILL, 1, 0, 0, 0);
    tkui_widget *body = demo_column(section, TKUI_AUTO, 0, 6, 0);
    return heading && body && demo_remember_sample(demo, rule, DEMO_RULE, 0) ? body : NULL;
}

/**
 * @brief Create a button with the requested size and semantic treatment.
 * @param parent Borrowed parent that owns the button.
 * @param text Non-null UTF-8 caption, copied by the widget.
 * @param width Width in DIP, TKUI_FILL or TKUI_AUTO.
 * @param variant Primary, secondary or subtle appearance.
 * @return Borrowed button or NULL on allocation, layout or styling failure.
 */
static tkui_widget *demo_button(tkui_widget *parent,
                                const char *text,
                                int width,
                                tkui_button_variant variant)
{
    tkui_widget *button =
        demo_place(tkui_button_utf8(parent, text), width, DEMO_CONTROL_HEIGHT, 0, 0, 0);
    return button && tkui_button_set_variant(button, variant) == TKUI_OK ? button : NULL;
}

/**
 * @brief Switch the app-wide Neumorphic theme to the selected appearance.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_change_theme(tkui_event_utf8 *event, void *context)
{
    components_demo *demo = (components_demo *)context;
    const tkui_theme_mode modes[] = { TKUI_THEME_MODE_LIGHT,
                                      TKUI_THEME_MODE_DARK,
                                      TKUI_THEME_MODE_SYSTEM };
    if (event->type == TKUI_CHANGE && event->value >= 0 && event->value < 3)
    {
        tkui_app_set_preset(demo->app, TKUI_THEME_NEUMORPHIC, modes[event->value]);
    }
}

/**
 * @brief Compose the gallery title and the appearance dropdown.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed gallery column that owns the header.
 * @param mode Initial appearance mode.
 * @return Nonzero on successful construction, zero on widget or initialization error.
 */
static int demo_header(components_demo *demo, tkui_widget *parent, tkui_theme_mode mode)
{
    tkui_widget *header = demo_row(parent, 58, DEMO_SPACING);
    tkui_widget *title_group = demo_column(header, 58, 0, 1, 1);
    tkui_widget *title = demo_label(title_group, "Neumorphic", 36, 30, 700);
    tkui_widget *subtitle = demo_label(title_group, "Tactik UI component gallery", 20, 13, 500);
    tkui_widget *choices = demo_place(tkui_column_layout(header), 118, 58, 0, 2, 0);
    tkui_widget *appearance = demo_label(choices, "Appearance", 18, 12, 600);
    tkui_widget *mode_select =
        demo_place(tkui_combo_box(choices), TKUI_FILL, DEMO_CONTROL_HEIGHT, 0, 0, 0);
    int current = mode == TKUI_THEME_MODE_SYSTEM ? 2 : mode == TKUI_THEME_MODE_DARK ? 1 : 0;
    return title && demo_remember_sample(demo, subtitle, DEMO_MUTED_TEXT, 0) && appearance &&
           mode_select && tkui_combo_box_add_item_utf8(mode_select, "Light", NULL) == TKUI_OK &&
           tkui_combo_box_add_item_utf8(mode_select, "Dark", NULL) == TKUI_OK &&
           tkui_combo_box_add_item_utf8(mode_select, "System", NULL) == TKUI_OK &&
           tkui_combo_box_set_current_index(mode_select, current) == TKUI_OK &&
           tkui_on_event_utf8(mode_select, demo_change_theme, demo, NULL) == TKUI_OK;
}

/**
 * @brief Add the neutral layers and rounded corner samples.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed gallery column that owns the section.
 * @return Nonzero on successful construction, zero on widget or style errors.
 */
static int demo_foundations(components_demo *demo, tkui_widget *parent)
{
    const char *const layers[] = { "Base", "Raised", "Inset", "Pressed" };
    const int radii[] = { 4, 8, 12, 16, 24 };
    tkui_widget *body = demo_section(demo, parent, "Foundations");
    tkui_widget *row = demo_row(body, 95, 24);
    tkui_widget *materials = demo_row(row, 95, DEMO_SPACING);
    tkui_widget *tokens = demo_column(row, 95, 0, 5, 0);
    tkui_widget *radius_row;
    if (!demo_place(materials, TKUI_FILL, 95, 0, DEMO_SPACING, 6) ||
        !demo_place(tokens, TKUI_FILL, 95, 0, 5, 4) ||
        !demo_label(tokens, "Corner radius", 20, 12, 650))
    {
        return 0;
    }
    radius_row = demo_row(tokens, 45, 7);
    for (int index = 0; index < 4; ++index)
    {
        tkui_widget *layer = demo_column(materials, 95, 0, 5, 1);
        tkui_widget *caption = demo_label(layer, layers[index], 20, 12, 650);
        if (!caption)
        {
            return 0;
        }
        if (index >= 2)
        {
            tkui_widget *inset = demo_place(tkui_edit_line_utf8(layer, ""), TKUI_FILL, 56, 0, 0, 0);
            if (!inset || tkui_edit_line_set_read_only(inset, 1) != TKUI_OK ||
                (index == 3 && !demo_remember_sample(demo, inset, DEMO_PRESSED, 12)))
            {
                return 0;
            }
        }
        else
        {
            tkui_widget *tile = index == 0 ? demo_place(tkui_spacer(layer), TKUI_FILL, 56, 0, 0, 0)
                                           : demo_column(layer, 56, 10, 0, 0);
            if (!demo_remember_sample(demo, tile, index == 0 ? DEMO_BASE : DEMO_RAISED, 12))
            {
                return 0;
            }
        }
    }
    for (int index = 0; index < 5; ++index)
    {
        char caption[8];
        tkui_widget *tile = demo_column(radius_row, 45, 5, 0, 1);
        tkui_widget *sample;
        snprintf(caption, sizeof(caption), "%d", radii[index]);
        sample = demo_label(tile, caption, 35, 13, 650);
        if (!sample || !demo_remember_sample(demo, tile, DEMO_RAISED, radii[index]) ||
            tkui_set_text_align(sample, TKUI_TEXT_CENTER) != TKUI_OK)
        {
            return 0;
        }
    }
    return demo_remember_sample(demo,
                                demo_label(tokens, "Sizes in device-independent pixels", 18, 11, 0),
                                DEMO_MUTED_TEXT,
                                0);
}

/**
 * @brief Check the demo's address format for an account name and a dotted host.
 * @param field Borrowed EditLine containing the address.
 * @return Nonzero when the field contains a plausible address for the demo.
 */
static int demo_valid_email(tkui_widget *field)
{
    char buffer[256] = "";
    const char *at, *dot;
    if (!tkui_get_text_utf8(field, buffer, sizeof(buffer)) || strpbrk(buffer, " \t\r\n"))
    {
        return 0;
    }
    at = strchr(buffer, '@');
    dot = at ? strchr(at + 1, '.') : NULL;
    return at && at != buffer && dot && dot > at + 1 && dot[1] && !strchr(at + 1, '@');
}

/**
 * @brief Update the validation example while typing and report the submit result.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_form_action(tkui_event_utf8 *event, void *context)
{
    components_demo *demo = (components_demo *)context;
    if (event->type == TKUI_CHANGE && event->source == demo->error_email)
    {
        int valid = demo_valid_email(demo->error_email);
        tkui_set_validation_error_utf8(demo->error_email, valid ? "" : "Invalid email format");
        tkui_set_text_utf8(demo->error_text, valid ? "" : "Invalid email format");
    }
    else if (event->type == TKUI_CLICK)
    {
        int valid = demo_valid_email(demo->email);
        tkui_set_validation_error_utf8(demo->email, valid ? "" : "Enter a valid email address");
        tkui_set_text_utf8(demo->status, valid ? "Email accepted" : "Enter a valid email address");
    }
}

/**
 * @brief Display the slider value in the gallery's progress widgets.
 * @param demo Non-null scene with initialized progress widgets.
 * @param value Slider value as an integer percentage.
 * @return No return value.
 */
static void demo_progress_value(components_demo *demo, int value)
{
    char text[16];
    snprintf(text, sizeof(text), "%d%%", value);
    tkui_set_text_utf8(demo->percentage, text);
    tkui_set_value(demo->progress, value);
    tkui_set_value(demo->ring, value);
}

/**
 * @brief Update the progress examples immediately when the slider moves.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_move_slider(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        demo_progress_value((components_demo *)context, event->value);
    }
}

/**
 * @brief Compose primary, held and disabled buttons and two field states.
 * @param demo Non-null scene where form handles and callbacks are stored.
 * @param parent Borrowed form column that owns the controls.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_form(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *heading = demo_label(parent, "Buttons and text fields", 19, 12, 650);
    tkui_widget *buttons = demo_row(parent, DEMO_CONTROL_HEIGHT, 8);
    tkui_widget *submit = demo_button(buttons, "Submit now", TKUI_FILL, TKUI_BUTTON_PRIMARY);
    tkui_widget *held = demo_place(
        tkui_toggle_button_utf8(buttons, "Held"), TKUI_FILL, DEMO_CONTROL_HEIGHT, 0, 0, 0);
    tkui_widget *disabled = demo_button(buttons, "Unavailable", TKUI_FILL, TKUI_BUTTON_SECONDARY);
    tkui_widget *fields = demo_row(parent, 70, 8);
    tkui_widget *normal = demo_column(fields, 70, 0, 1, 1);
    tkui_widget *invalid = demo_column(fields, 70, 0, 1, 1);
    tkui_widget *email_caption = demo_label(normal, "Email address", 17, 12, 600);
    tkui_widget *invalid_caption = demo_label(invalid, "Validation example", 17, 12, 600);
    demo->email =
        demo_place(tkui_edit_line_utf8(normal, ""), TKUI_FILL, DEMO_CONTROL_HEIGHT, 0, 0, 0);
    demo->status = demo_label(normal, "Enter a work email address", 17, 11, 0);
    demo->error_email =
        demo_place(tkui_edit_line_utf8(invalid, "hello@"), TKUI_FILL, DEMO_CONTROL_HEIGHT, 0, 0, 0);
    demo->error_text = demo_label(invalid, "Invalid email format", 17, 11, 0);
    if (!heading || !submit || !held || !disabled || !email_caption || !invalid_caption ||
        !demo->email || !demo->error_email ||
        !demo_remember_sample(demo, demo->status, DEMO_MUTED_TEXT, 0) ||
        !demo_remember_sample(demo, demo->error_text, DEMO_ERROR_TEXT, 0))
    {
        return 0;
    }
    tkui_set_enabled(disabled, 0);
    tkui_set_checked(held, 1);
    return tkui_edit_line_set_placeholder_utf8(demo->email, "name@example.com") == TKUI_OK &&
           tkui_set_tooltip_utf8(held, "A toggle button in its pressed state") == TKUI_OK &&
           tkui_set_validation_error_utf8(demo->error_email, "Invalid email format") == TKUI_OK &&
           tkui_on_event_utf8(demo->error_email, demo_form_action, demo, NULL) == TKUI_OK &&
           tkui_on_event_utf8(submit, demo_form_action, demo, NULL) == TKUI_OK;
}

/**
 * @brief Add CheckBox, RadioButton, ToggleSwitch and slider examples.
 * @param demo Non-null scene where the slider and its caption are stored.
 * @param parent Borrowed inputs column that owns the controls.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_choices(components_demo *demo, tkui_widget *parent)
{
    const tkui_slider_tick_utf8 ticks[] = {
        { 0, "0" }, { 25, "25" }, { 50, "50" }, { 75, "75" }, { 100, "100" }
    };
    tkui_widget *choices = demo_row(parent, 73, 7);
    tkui_widget *checks = demo_column(choices, 73, 0, 1, 1);
    tkui_widget *radios = demo_column(choices, 73, 0, 1, 1);
    tkui_widget *switches = demo_column(choices, 73, 0, 1, 1);
    tkui_widget *check_title = demo_label(checks, "Checkbox", 19, 12, 650);
    tkui_widget *radio_title = demo_label(radios, "Radio", 19, 12, 650);
    tkui_widget *switch_title = demo_label(switches, "Switch", 19, 12, 650);
    tkui_widget *options = demo_place(tkui_checkbox_utf8(checks, "Email"), TKUI_FILL, 24, 0, 0, 0);
    tkui_widget *digest = demo_place(tkui_checkbox_utf8(checks, "Digest"), TKUI_FILL, 24, 0, 0, 0);
    tkui_widget *daily =
        demo_place(tkui_radio_button_utf8(radios, "Daily"), TKUI_FILL, 24, 0, 0, 0);
    tkui_widget *weekly =
        demo_place(tkui_radio_button_utf8(radios, "Weekly"), TKUI_FILL, 24, 0, 0, 0);
    tkui_widget *on = demo_place(tkui_toggle_switch_utf8(switches, ""), TKUI_FILL, 24, 0, 0, 0);
    tkui_widget *off = demo_place(tkui_toggle_switch_utf8(switches, ""), TKUI_FILL, 24, 0, 0, 0);
    tkui_widget *slider_header = demo_row(parent, 18, 0);
    tkui_widget *slider_title = demo_label(slider_header, "Slider", 18, 12, 650);
    demo->percentage = demo_label(slider_header, "75%", 18, 12, 650);
    demo->slider = demo_place(tkui_slider(parent, 75), TKUI_FILL, 51, 0, 0, 0);
    if (!check_title || !radio_title || !switch_title || !options || !digest || !daily || !weekly ||
        !on || !off || !slider_title || !demo->percentage || !demo->slider)
    {
        return 0;
    }
    tkui_set_checked(options, 1);
    tkui_set_checked(daily, 1);
    return tkui_toggle_switch_set_is_on(on, 1) == TKUI_OK &&
           tkui_set_tooltip_utf8(on, "Enable the live feed") == TKUI_OK &&
           tkui_set_tooltip_utf8(off, "Enable sound notifications") == TKUI_OK &&
           tkui_set_text_align(demo->percentage, TKUI_TEXT_RIGHT) == TKUI_OK &&
           tkui_slider_set_ticks_utf8(demo->slider, ticks, 5) == TKUI_OK &&
           tkui_slider_set_tick_placement(demo->slider, TKUI_SLIDER_TICKS_AFTER) == TKUI_OK &&
           tkui_on_event_utf8(demo->slider, demo_move_slider, demo, NULL) == TKUI_OK;
}

/**
 * @brief Assemble both groups of controls in the gallery.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed gallery column that owns the section.
 * @return Nonzero when both control groups were created.
 */
static int demo_controls(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *body = demo_section(demo, parent, "Controls");
    tkui_widget *row = demo_row(body, 150, 24);
    tkui_widget *left = demo_column(row, 150, 0, 5, 5);
    tkui_widget *right = demo_column(row, 150, 0, 3, 5);
    return left && right && demo_form(demo, left) && demo_choices(demo, right);
}

/**
 * @brief Reflect the current page and step in their button variants and edge states.
 * @param demo Non-null scene with initialized navigation widgets.
 * @return No return value.
 */
static void demo_update_navigation(components_demo *demo)
{
    for (int index = 0; index < DEMO_COLUMNS; ++index)
    {
        tkui_button_set_variant(demo->pages[index],
                                index == demo->current_page ? TKUI_BUTTON_PRIMARY
                                                            : TKUI_BUTTON_SUBTLE);
        tkui_button_set_variant(demo->steps[index],
                                index == demo->current_step ? TKUI_BUTTON_PRIMARY
                                                            : TKUI_BUTTON_SECONDARY);
    }
    tkui_set_enabled(demo->previous, demo->current_page > 0);
    tkui_set_enabled(demo->next, demo->current_page < DEMO_COLUMNS - 1);
    tkui_set_text_utf8(demo->step_status, step_details[demo->current_step]);
}

/**
 * @brief Update the breadcrumb caption, page index or checkout step in response to interaction.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_navigate(tkui_event_utf8 *event, void *context)
{
    components_demo *demo = (components_demo *)context;
    if (event->type == TKUI_BREADCRUMB_ITEM_CLICKED)
    {
        tkui_set_text_utf8(demo->path_status, event->text);
        return;
    }
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    if (event->source == demo->previous && demo->current_page > 0)
    {
        --demo->current_page;
    }
    else if (event->source == demo->next && demo->current_page < DEMO_COLUMNS - 1)
    {
        ++demo->current_page;
    }
    for (int index = 0; index < DEMO_COLUMNS; ++index)
    {
        if (event->source == demo->pages[index])
        {
            demo->current_page = index;
        }
        else if (event->source == demo->steps[index])
        {
            demo->current_step = index;
        }
    }
    demo_update_navigation(demo);
}

/**
 * @brief Add a TabView and an independently interactive pagination sample.
 * @param demo Non-null scene that stores the tab and pagination widget references.
 * @param parent Borrowed navigation column that owns the widgets.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_tab_and_pages(components_demo *demo, tkui_widget *parent)
{
    const char *const tabs[] = { "Overview", "Details", "Settings" };
    const char *const details[] = { "Studio Kit overview",
                                    "Three reusable desk accessories",
                                    "Notifications and preferences" };
    tkui_widget *pagination_title, *pages;
    if (!demo_label(parent, "Tabs", 18, 12, 650))
    {
        return 0;
    }
    demo->tabs = demo_place(tkui_tab_view(parent), TKUI_FILL, 74, 0, 0, 0);
    if (!demo->tabs || tkui_tab_view_set_add_button_visible(demo->tabs, 0) != TKUI_OK)
    {
        return 0;
    }
    for (int index = 0; index < 3; ++index)
    {
        tkui_widget *panel = tkui_tab_view_add_item_utf8(demo->tabs, tabs[index]);
        if (!demo_place(panel, TKUI_FILL, TKUI_FILL, 4, 0, 0) ||
            tkui_tab_view_item_set_closable(panel, 0) != TKUI_OK ||
            !demo_label(panel, details[index], 19, 12, 0))
        {
            return 0;
        }
    }
    pagination_title = demo_label(parent, "Pagination", 17, 12, 650);
    pages = demo_row(parent, DEMO_CONTROL_HEIGHT, 4);
    demo->previous = demo_button(pages, "Prev", 55, TKUI_BUTTON_SUBTLE);
    for (int index = 0; index < DEMO_COLUMNS; ++index)
    {
        char number[] = { (char)('1' + index), '\0' };
        demo->pages[index] = demo_button(pages, number, 37, TKUI_BUTTON_SUBTLE);
        if (!demo->pages[index] ||
            tkui_on_event_utf8(demo->pages[index], demo_navigate, demo, NULL) != TKUI_OK)
        {
            return 0;
        }
    }
    demo->next = demo_button(pages, "Next", 55, TKUI_BUTTON_SUBTLE);
    return pagination_title && demo->previous && demo->next &&
           tkui_on_event_utf8(demo->previous, demo_navigate, demo, NULL) == TKUI_OK &&
           tkui_on_event_utf8(demo->next, demo_navigate, demo, NULL) == TKUI_OK;
}

/**
 * @brief Add a breadcrumb and a four-button checkout workflow sample.
 * @param demo Non-null scene where navigation controls and captions are stored.
 * @param parent Borrowed navigation column that owns the path and workflow.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_path_and_steps(components_demo *demo, tkui_widget *parent)
{
    const tkui_breadcrumb_item_utf8 items[] = {
        { "Home", NULL }, { "Catalog", NULL }, { "Studio Kit", NULL }, { "Edit", NULL }
    };
    tkui_widget *heading = demo_row(parent, 18, 8);
    tkui_widget *caption = demo_label(heading, "Breadcrumbs", 18, 12, 650);
    tkui_widget *process_caption, *steps;
    demo->breadcrumb =
        demo_place(tkui_breadcrumb_bar(parent), TKUI_FILL, DEMO_CONTROL_HEIGHT, 0, 0, 0);
    demo->path_status = demo_label(heading, "Edit", 18, 11, 0);
    process_caption = demo_label(parent, "Four-step checkout", 17, 12, 650);
    steps = demo_row(parent, DEMO_CONTROL_HEIGHT, 5);
    for (int index = 0; index < DEMO_COLUMNS; ++index)
    {
        demo->steps[index] =
            demo_button(steps, step_names[index], TKUI_FILL, TKUI_BUTTON_SECONDARY);
        if (!demo->steps[index] ||
            tkui_set_tooltip_utf8(demo->steps[index], step_details[index]) != TKUI_OK ||
            tkui_on_event_utf8(demo->steps[index], demo_navigate, demo, NULL) != TKUI_OK)
        {
            return 0;
        }
    }
    demo->step_status = demo_label(parent, step_details[demo->current_step], 17, 11, 0);
    return caption && demo->breadcrumb && process_caption &&
           demo_remember_sample(demo, demo->path_status, DEMO_MUTED_TEXT, 0) &&
           demo_remember_sample(demo, demo->step_status, DEMO_MUTED_TEXT, 0) &&
           tkui_set_text_align(demo->path_status, TKUI_TEXT_RIGHT) == TKUI_OK &&
           tkui_breadcrumb_bar_set_items_utf8(demo->breadcrumb, items, 4) == TKUI_OK &&
           tkui_on_event_utf8(demo->breadcrumb, demo_navigate, demo, NULL) == TKUI_OK;
}

/**
 * @brief Assemble grouped navigation controls and initialize their active states.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed gallery column that owns the section.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_navigation(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *body = demo_section(demo, parent, "Navigation");
    tkui_widget *row = demo_row(body, 156, 24);
    tkui_widget *left = demo_column(row, 156, 0, 4, 5);
    tkui_widget *right = demo_column(row, 156, 0, 4, 5);
    if (!left || !right || !demo_tab_and_pages(demo, left) || !demo_path_and_steps(demo, right))
    {
        return 0;
    }
    demo_update_navigation(demo);
    return 1;
}

/**
 * @brief Open the sample product information as a real themed ContentDialog.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_view_product(tkui_event_utf8 *event, void *context)
{
    components_demo *demo = (components_demo *)context;
    const tkui_content_dialog_options_utf8 options = {
        "Studio Kit", "Includes a lamp, tray and cable organizer.",
        NULL,         NULL,
        "Close",      TKUI_CONTENT_DIALOG_BUTTON_CLOSE
    };
    if (event->type == TKUI_CLICK)
    {
        tkui_content_dialog_show_utf8(demo->app, demo->window, &options);
    }
}

/**
 * @brief Compose a raised product card with a badge and an interactive details action.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed display column that owns the card.
 * @return Nonzero on successful construction, zero on widget or styling errors.
 */
static int demo_product_card(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *card = demo_column(parent, 119, 10, 3, 0);
    tkui_widget *badge = demo_place(tkui_badge_utf8(card, "New"), 48, 20, 0, 0, 0);
    tkui_widget *title = demo_label(card, "Studio Kit", 20, 16, 700);
    tkui_widget *description = demo_label(card, "Desk essentials collection", 17, 12, 0);
    tkui_widget *details = demo_button(card, "View details", 106, TKUI_BUTTON_PRIMARY);
    return demo_remember_sample(demo, card, DEMO_RAISED, 12) && badge && title && description &&
           details && tkui_on_event_utf8(details, demo_view_product, demo, NULL) == TKUI_OK;
}

/**
 * @brief Add a compact ListBox and a group of labelled, circular avatar badges.
 * @param parent Borrowed display column that owns the widgets.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_people(tkui_widget *parent)
{
    const char *const people[] = { "Ada Chen", "Mateo Diaz", "Nadia Singh" };
    const char *const initials[] = { "AC", "MD", "NS" };
    tkui_widget *team = demo_place(tkui_list_box(parent), TKUI_FILL, 80, 0, 0, 0);
    tkui_widget *avatars = demo_row(parent, 33, 6);
    tkui_style style = { 0 };
    style.override_mask = TKUI_STYLE_RADIUS | TKUI_STYLE_FONT_WEIGHT;
    style.radius = 18;
    style.font_weight = 650;
    if (!team || !avatars || tkui_list_box_set_row_height(team, 25) != TKUI_OK)
    {
        return 0;
    }
    for (int index = 0; index < 3; ++index)
    {
        tkui_widget *avatar =
            demo_place(tkui_badge_utf8(avatars, initials[index]), 33, 33, 0, 0, 0);
        if (!avatar || tkui_list_box_add_item_utf8(team, people[index], NULL) != TKUI_OK ||
            tkui_set_tooltip_utf8(avatar, people[index]) != TKUI_OK ||
            tkui_set_style(avatar, &style) != TKUI_OK)
        {
            return 0;
        }
    }
    return tkui_list_box_set_current_index(team, 0) == TKUI_OK;
}

/**
 * @brief Add a sortable table with inventory names, dates, and status values.
 * @param demo Non-null scene where the table is stored for the confirmation sample.
 * @param parent Borrowed display column that owns the table.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_inventory(components_demo *demo, tkui_widget *parent)
{
    const char *const rows[][3] = { { "Desk lamp", "May 10", "Ready" },
                                    { "Cable tray", "May 15", "Review" },
                                    { "Felt mat", "May 24", "Ready" } };
    tkui_widget *table = demo_place(tkui_list_view(parent), TKUI_FILL, 119, 0, 0, 0);
    if (!table || tkui_list_view_set_view(table, TKUI_LIST_VIEW_DETAILS) != TKUI_OK ||
        tkui_list_view_add_column_utf8(table, "Name", 104, TKUI_TEXT_LEFT) != TKUI_OK ||
        tkui_list_view_add_column_utf8(table, "Date", 70, TKUI_TEXT_LEFT) != TKUI_OK ||
        tkui_list_view_add_column_utf8(table, "Status", 75, TKUI_TEXT_LEFT) != TKUI_OK ||
        tkui_list_view_set_row_height(table, 28) != TKUI_OK ||
        tkui_list_view_set_sortable(table, 1) != TKUI_OK)
    {
        return 0;
    }
    for (int index = 0; index < 3; ++index)
    {
        if (tkui_list_view_add_item_utf8(table, rows[index][0], NULL) != TKUI_OK ||
            tkui_list_view_set_item_text_utf8(table, index, 1, rows[index][1]) != TKUI_OK ||
            tkui_list_view_set_item_text_utf8(table, index, 2, rows[index][2]) != TKUI_OK)
        {
            return 0;
        }
    }
    demo->inventory = table;
    return tkui_list_view_set_item_selected(table, 0, 1) == TKUI_OK &&
           tkui_set_tooltip_utf8(table, "Click a column header to sort") == TKUI_OK;
}

/**
 * @brief Compose product, people and inventory data display examples.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed gallery column that owns the section.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_data(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *body = demo_section(demo, parent, "Data display");
    tkui_widget *row = demo_row(body, 144, 16);
    tkui_widget *product = demo_column(row, 144, 0, 4, 3);
    tkui_widget *team = demo_column(row, 144, 0, 4, 3);
    tkui_widget *table = demo_column(row, 144, 0, 4, 5);
    return demo_label(product, "Card and badge", 18, 12, 650) &&
           demo_label(team, "List and avatars", 18, 12, 650) &&
           demo_label(table, "Inventory table", 18, 12, 650) && demo_product_card(demo, product) &&
           demo_people(team) && demo_inventory(demo, table);
}

/**
 * @brief Run the confirmation dialog, clear the sample filter or pause background activity.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_feedback_action(tkui_event_utf8 *event, void *context)
{
    components_demo *demo = (components_demo *)context;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    if (event->source == demo->confirm)
    {
        const tkui_content_dialog_options_utf8 options = {
            "Remove Felt mat?", "Remove Felt mat from the sample inventory?",
            "Remove",           NULL,
            "Cancel",           TKUI_CONTENT_DIALOG_BUTTON_CLOSE
        };
        tkui_content_dialog_result result =
            tkui_content_dialog_show_utf8(demo->app, demo->window, &options);
        if (result == TKUI_CONTENT_DIALOG_PRIMARY)
        {
            int row = tkui_list_view_find_text_utf8(demo->inventory, 0, "Felt mat");
            if (row >= 0 && tkui_list_view_remove_item(demo->inventory, row) == TKUI_OK)
            {
                tkui_set_text_utf8(demo->notice, "Felt mat removed");
                tkui_set_enabled(demo->confirm, 0);
            }
        }
    }
    else if (event->source == demo->clear_filters)
    {
        tkui_set_text_utf8(demo->empty_title, "Filters cleared");
        tkui_set_text_utf8(demo->empty_description, "Showing the sample inventory");
        tkui_set_text_utf8(demo->notice, "Inventory filters cleared");
        tkui_set_enabled(demo->clear_filters, 0);
        tkui_focus(demo->inventory);
    }
    else if (event->source == demo->toggle_loading)
    {
        demo->loading = !demo->loading;
        tkui_set_visible(demo->spinner, demo->loading);
        tkui_set_text_utf8(demo->toggle_loading, demo->loading ? "Pause" : "Resume");
        tkui_set_text_utf8(demo->activity, demo->loading ? "Loading" : "Paused");
    }
}

/**
 * @brief Create inline notices and a button that opens the real confirmation dialog.
 * @param demo Non-null initialized scene that owns references to notices and callbacks.
 * @param parent Borrowed feedback column that owns the widgets.
 * @return Nonzero on successful construction, zero on widget or styling errors.
 */
static int demo_notices(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *banner, *information;
    if (!demo_label(parent, "Notices and dialog", 19, 12, 650))
    {
        return 0;
    }
    banner = demo_label(parent, "Maintenance scheduled", 28, 12, 650);
    demo->notice = demo_label(parent, "Success: file uploaded", 24, 12, 0);
    information = demo_label(parent, "Info: updates available", 24, 12, 0);
    demo->confirm = demo_button(parent, "Show confirmation", TKUI_FILL, TKUI_BUTTON_SECONDARY);
    return demo_remember_sample(demo, banner, DEMO_ACCENT, 8) &&
           demo_remember_sample(demo, demo->notice, DEMO_RAISED, 8) &&
           demo_remember_sample(demo, information, DEMO_RAISED, 8) && demo->confirm &&
           tkui_set_text_align(banner, TKUI_TEXT_CENTER) == TKUI_OK &&
           tkui_set_text_align(demo->notice, TKUI_TEXT_CENTER) == TKUI_OK &&
           tkui_set_text_align(information, TKUI_TEXT_CENTER) == TKUI_OK &&
           tkui_on_event_utf8(demo->confirm, demo_feedback_action, demo, NULL) == TKUI_OK;
}

/**
 * @brief Create linked progress, a pausable activity indicator and a placeholder skeleton.
 * @param demo Non-null scene storing the progress widgets and the pause button.
 * @param parent Borrowed feedback column that owns the widgets.
 * @return Nonzero on successful construction, zero on widget or styling errors.
 */
static int demo_loading(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *indicators;
    if (!demo_label(parent, "Progress and loading", 19, 12, 650))
    {
        return 0;
    }
    demo->progress = demo_place(tkui_progress_bar(parent, 75), TKUI_FILL, 22, 0, 0, 0);
    indicators = demo_row(parent, DEMO_CONTROL_HEIGHT, 8);
    demo->ring = demo_place(tkui_progress_spinner(indicators, 75), 33, 33, 0, 0, 0);
    demo->spinner = demo_place(tkui_spinner(indicators), 31, 31, 0, 0, 0);
    demo->activity = demo_label(indicators, "Loading", 33, 12, 0);
    demo->toggle_loading = demo_button(indicators, "Pause", 66, TKUI_BUTTON_SUBTLE);
    if (!demo->progress || !demo->ring || !demo->spinner || !demo->activity ||
        !demo->toggle_loading || tkui_progress_bar_set_show_text(demo->progress, 1) != TKUI_OK ||
        tkui_on_event_utf8(demo->toggle_loading, demo_feedback_action, demo, NULL) != TKUI_OK)
    {
        return 0;
    }
    for (int index = 0; index < 3; ++index)
    {
        tkui_widget *skeleton =
            demo_place(tkui_spacer(parent), index < 2 ? TKUI_FILL : 108, 8, 0, 0, 0);
        if (!demo_remember_sample(demo, skeleton, DEMO_SKELETON, 4))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Create a bordered empty state with a functional clear-filter action.
 * @param demo Non-null scene storing the empty state captions and action.
 * @param parent Borrowed feedback column that owns the widgets.
 * @return Nonzero on successful construction, zero on widget or styling errors.
 */
static int demo_empty_state(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *card, *icon;
    if (!demo_label(parent, "Empty state", 19, 12, 650))
    {
        return 0;
    }
    card = demo_column(parent, 128, 9, 3, 0);
    icon = demo_label(card, "\xE2\x97\x8E", 27, 24, 650);
    demo->empty_title = demo_label(card, "No results found", 20, 14, 700);
    demo->empty_description = demo_label(card, "Try clearing the active filter", 17, 11, 0);
    demo->clear_filters = demo_button(card, "Clear filters", TKUI_FILL, TKUI_BUTTON_PRIMARY);
    return demo_remember_sample(demo, card, DEMO_BASE, 12) &&
           demo_remember_sample(demo, icon, DEMO_MUTED_TEXT, 0) && demo->empty_title &&
           demo_remember_sample(demo, demo->empty_description, DEMO_MUTED_TEXT, 0) &&
           demo->clear_filters && tkui_set_text_align(icon, TKUI_TEXT_CENTER) == TKUI_OK &&
           tkui_set_text_align(demo->empty_title, TKUI_TEXT_CENTER) == TKUI_OK &&
           tkui_set_text_align(demo->empty_description, TKUI_TEXT_CENTER) == TKUI_OK &&
           tkui_on_event_utf8(demo->clear_filters, demo_feedback_action, demo, NULL) == TKUI_OK;
}

/**
 * @brief Compose notices, progress and empty state examples.
 * @param demo Non-null initialized scene.
 * @param parent Borrowed gallery column that owns the section.
 * @return Nonzero on successful construction, zero on widget or model errors.
 */
static int demo_feedback(components_demo *demo, tkui_widget *parent)
{
    tkui_widget *body = demo_section(demo, parent, "Feedback");
    tkui_widget *row = demo_row(body, 153, 16);
    tkui_widget *notices = demo_column(row, 153, 0, 4, 4);
    tkui_widget *loading = demo_column(row, 153, 0, 4, 5);
    tkui_widget *empty = demo_column(row, 153, 0, 4, 4);
    return notices && loading && empty && demo_notices(demo, notices) &&
           demo_loading(demo, loading) && demo_empty_state(demo, empty);
}

/**
 * @brief Build the complete gallery inside a scrollable window and apply the initial palette.
 * @param demo Non-null scene with a live application and window.
 * @param mode Requested starting appearance.
 * @return Nonzero on success, zero on widget, layout or palette errors.
 */
static int demo_build(components_demo *demo, tkui_theme_mode mode)
{
    tkui_widget *root = tkui_window_root(demo->window);
    tkui_widget *board;
    int success;
    demo->current_page = 1;
    demo->current_step = 1;
    demo->loading = 1;
    if (tkui_window_begin_update(demo->window) != TKUI_OK)
    {
        return 0;
    }
    demo_place(root, TKUI_FILL, TKUI_FILL, 0, 0, 0);
    demo->scroll = demo_place(tkui_scroll_view(root), TKUI_FILL, TKUI_FILL, 0, 0, 0);
    board = demo_column(demo->scroll, TKUI_AUTO, 24, 5, 0);
    success = board && tkui_scroll_view_set_axes(demo->scroll, 0, 1) == TKUI_OK &&
              demo_header(demo, board, mode) && demo_foundations(demo, board) &&
              demo_controls(demo, board) && demo_navigation(demo, board) &&
              demo_data(demo, board) && demo_feedback(demo, board) && demo_refresh(demo);
    return tkui_window_end_update(demo->window) == TKUI_OK && success;
}

#ifdef TACTIK_EXAMPLE_SMOKE
/**
 * @brief Validate the presented gallery and optionally capture its first frame as a BMP.
 * @param demo Non-null running scene, with valid handles before the close request completes.
 * @return Nonzero for a rendered gallery with linked progress and a working compact scroll range.
 */
static int demo_capture(components_demo *demo)
{
    SDL_Window *native = (SDL_Window *)tkui_native_handle((tkui_widget *)demo->window);
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_SMOKE_CAPTURE");
    int width, height, x, y;
    if (!native || !sdl_app_smoke_surface(SDL_GetWindowSurface(native), path) ||
        tkui_get_value(demo->slider) != 75 || tkui_get_value(demo->progress) != 75 ||
        tkui_tab_view_get_current_index(demo->tabs) != 0)
    {
        return 0;
    }
    if (demo->compact &&
        (tkui_scroll_view_get_content_size(demo->scroll, &width, &height) != TKUI_OK ||
         tkui_scroll_view_set_offset(demo->scroll, 0, height) != TKUI_OK ||
         tkui_scroll_view_get_offset(demo->scroll, &x, &y) != TKUI_OK || x != 0 || y <= 0))
    {
        return 0;
    }
    demo_progress_value(demo, 50);
    return tkui_get_value(demo->progress) == 50 && tkui_get_value(demo->ring) == 50;
}

/**
 * @brief Queue window closure so the normal event loop first presents the gallery.
 * @param window Borrowed shown window with an SDL native handle.
 * @return Nonzero if the close request was queued or zero on platform error.
 */
static int demo_queue_close(tkui_window *window)
{
    SDL_Window *native = (SDL_Window *)tkui_native_handle((tkui_widget *)window);
    SDL_Event event = { 0 };
    if (!native)
    {
        return 0;
    }
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID(native);
    return SDL_PushEvent(&event);
}
#endif

/**
 * @brief Refresh composite styles after mode changes and handle the optional smoke capture.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Borrowed non-null scene initialized before interaction.
 * @return No return value.
 */
static void demo_window_event(tkui_event_utf8 *event, void *context)
{
    components_demo *demo = (components_demo *)context;
    if (event->type == TKUI_THEME_CHANGE)
    {
        demo_refresh(demo);
    }
#ifdef TACTIK_EXAMPLE_SMOKE
    if (demo->smoke && event->type == TKUI_CLOSE && event->source == (tkui_widget *)demo->window)
    {
        demo->captured = demo_capture(demo);
    }
#endif
}

/**
 * @brief Open the interactive Neumorphic gallery and release the app after the event loop.
 * @param argc Number of command-line arguments including the executable.
 * @param argv Borrowed arguments: --light, --dark, --system or a smoke variant are optional.
 * @return Event loop result, or 1 on invalid arguments, setup failure or smoke failure.
 */
int main(int argc, char **argv)
{
    components_demo demo = { 0 };
    tkui_theme_mode mode = TKUI_THEME_MODE_LIGHT;
    const char *option = argc == 2 ? argv[1] : "";
    int result = 1;
    int smoke = !strcmp(option, "--smoke") || !strcmp(option, "--smoke-dark") ||
                !strcmp(option, "--smoke-compact") || !strcmp(option, "--smoke-dark-compact");
    int compact = !strcmp(option, "--smoke-compact") || !strcmp(option, "--smoke-dark-compact");
    if (!strcmp(option, "--dark") || !strcmp(option, "--smoke-dark") ||
        !strcmp(option, "--smoke-dark-compact"))
    {
        mode = TKUI_THEME_MODE_DARK;
    }
    else if (!strcmp(option, "--system"))
    {
        mode = TKUI_THEME_MODE_SYSTEM;
    }
    else if (argc != 1 && (argc != 2 || (!smoke && strcmp(option, "--light"))))
    {
        fprintf(stderr,
                "Usage: %s [--light|--dark|--system|--smoke|--smoke-dark|--smoke-compact|"
                "--smoke-dark-compact]\n",
                argv[0]);
        return 1;
    }
    demo.app = tkui_app_create();
    if (!demo.app)
    {
        return 1;
    }
    if (tkui_app_set_preset(demo.app, TKUI_THEME_NEUMORPHIC, mode) == TKUI_OK)
    {
        demo.window = tkui_window_create_utf8(demo.app,
                                              "Tactik UI - Neumorphic Components",
                                              compact ? 725 : DEMO_WINDOW_WIDTH,
                                              compact ? 610 : DEMO_WINDOW_HEIGHT);
    }
    if (demo.window && tkui_window_set_size_limits(demo.window, 700, 420, 0, 0) == TKUI_OK &&
        demo_build(&demo, mode) &&
        tkui_on_event_utf8((tkui_widget *)demo.window, demo_window_event, &demo, NULL) == TKUI_OK)
    {
        tkui_window_show(demo.window);
        if (smoke)
        {
#ifdef TACTIK_EXAMPLE_SMOKE
            demo.smoke = 1;
            demo.compact = compact;
            if (demo_queue_close(demo.window))
            {
                result = tkui_app_run(demo.app);
                if (!demo.captured)
                {
                    result = 1;
                }
            }
#else
            result = tkui_window_close(demo.window) != TKUI_OK;
#endif
        }
        else
        {
            result = tkui_app_run(demo.app);
        }
    }
    if (result)
    {
        fprintf(stderr,
                "Component gallery exited with code %d (Tactik UI status %d).\n",
                result,
                (int)tkui_app_last_status(demo.app));
    }
    tkui_app_destroy(demo.app);
    return result;
}
