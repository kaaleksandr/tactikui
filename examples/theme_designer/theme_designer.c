/** @file theme_designer.c @brief Native Tactik UI theme editor and interactive preview. */
#define SDL_MAIN_HANDLED
#include "theme_document.h"
#include <SDL3/SDL_main.h>

/** @brief Two applications share the SDL loop so preview styles cannot obscure editor controls. */
typedef struct designer
{
    tkui_app *app, *preview_app;
    tkui_window *window, *preview;
    tkui_widget *sample_content, *sample_buttons;
    tkui_widget *open, *save, *preset, *apply_preset, *show_preview, *font, *language, *copy;
    tkui_widget *code, *status, *contrast, *surface_effect;
    tkui_widget *colors[THEME_COLOR_COUNT], *numbers[THEME_INT_COUNT];
    tkui_theme_utf8 theme;
    tkui_color_dialog_options picker;
    char source[THEME_OUTPUT_CAPACITY];
    int dirty, syncing, active_color;
} designer;

/**
 * @brief Sets layout options on a borrowed widget if construction succeeded.
 * @param widget Borrowed widget, possibly NULL during construction failure.
 * @param width Width in DIP or TKUI_AUTO/TKUI_FILL.
 * @param height Height in DIP or TKUI_AUTO/TKUI_FILL.
 * @param grow Weight of the extra space.
 * @param padding Inner padding in DIP.
 * @param gap Gap between children in DIP.
 * @return No return value. Sets layout on the widget.
 */
static void place(tkui_widget *widget, int width, int height, int grow, int padding, int gap)
{
    if (widget)
    {
        tkui_layout layout = tkui_layout_default();
        layout.width = width;
        layout.height = height;
        layout.grow = grow;
        layout.padding = padding;
        layout.gap = gap;
        tkui_set_layout(widget, &layout);
    }
}

/**
 * @brief Creates a scrollable column with room for wider accessibility fonts.
 * @param parent Borrowed parent widget, not NULL.
 * @param padding Inner padding in DIP.
 * @param gap Vertical gap in DIP.
 * @return Borrowed content column, or NULL when construction fails.
 */
static tkui_widget *scroll_column(tkui_widget *parent, int padding, int gap)
{
    tkui_widget *scroll = tkui_scroll_view(parent);
    tkui_widget *column = scroll ? tkui_column_layout(scroll) : NULL;
    if (column)
    {
        place(scroll, TKUI_FILL, TKUI_FILL, 1, 0, 0);
        tkui_scroll_view_set_axes(scroll, 1, 1);
        place(column, TKUI_FILL, TKUI_AUTO, 0, padding, gap);
    }
    return column;
}

/**
 * @brief Rebuilds the selected source export and updates the read-only editor.
 * @param view Borrowed live designer, not NULL.
 * @return No return value. The same source text is used for display and copy.
 */
static void refresh_source(designer *view)
{
    int cpp = tkui_combo_box_get_current_index(view->language) == 1;
    theme_format(&view->theme, cpp ? 2 : 1, view->source);
    tkui_code_editor_set_language(view->code, cpp ? TKUI_CODE_LANGUAGE_CPP : TKUI_CODE_LANGUAGE_C);
    tkui_set_text_utf8(view->code, view->source);
}

/**
 * @brief Updates the palette, metrics, surface effect and contrast in the editor.
 * @param view Borrowed live designer, not NULL.
 * @return No return value. Programmatic changes do not feed back into the theme.
 */
static void refresh(designer *view)
{
    char caption[160];
    char font_caption[sizeof("Font: ") - 1 + sizeof(view->theme.font_family)];
    int index;
    view->syncing = 1;
    for (index = 0; index < THEME_COLOR_COUNT; ++index)
    {
        tkui_style style = { 0 };
        tkui_color rgb = *theme_color_at(&view->theme, index);
        style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
        style.background = rgb;
        style.text = tkui_color_contrast(rgb, 0) >= 4.5 ? 0 : 0xffffffu;
        style.border = style.text;
        snprintf(caption, sizeof(caption), "#%06X", (unsigned)rgb);
        tkui_set_style(view->colors[index], &style);
        tkui_set_text_utf8(view->colors[index], caption);
    }
    for (index = 0; index < THEME_INT_COUNT; ++index)
    {
        int value = *theme_int_at(&view->theme, index);
        if (theme_integers[index].maximum == 1)
        {
            tkui_set_checked(view->numbers[index], value);
        }
        else
        {
            tkui_number_box_set_value(view->numbers[index], value);
        }
    }
    tkui_set_checked(view->surface_effect,
                     view->theme.surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC);
    snprintf(font_caption, sizeof(font_caption), "Font: %s", view->theme.font_family);
    tkui_set_text_utf8(view->font, font_caption);
    snprintf(caption,
             sizeof(caption),
             "Contrast  %.1f text  /  %.1f accent text  /  %.1f input edge",
             tkui_color_contrast(view->theme.text, view->theme.surface),
             tkui_color_contrast(view->theme.accent_text, view->theme.accent),
             tkui_color_contrast(view->theme.control_border, view->theme.surface));
    tkui_set_text_utf8(view->contrast, caption);
    refresh_source(view);
    view->syncing = 0;
}

/**
 * @brief Publishes the theme and updates gaps in the sample scene to match.
 * @param view Borrowed live designer, not NULL.
 * @param theme Borrowed candidate settings, not NULL.
 * @return Status of the theme change. The previous preview is retained on theme error.
 */
static tkui_status apply_preview(designer *view, const tkui_theme_utf8 *theme)
{
    tkui_status status = tkui_app_set_theme_utf8(view->preview_app, theme);
    if (status == TKUI_OK && view->sample_content)
    {
        tkui_theme actual = tkui_app_effective_theme(view->preview_app, NULL);
        tkui_layout layout = tkui_get_layout(view->sample_content);
        if (layout.gap != actual.spacing)
        {
            place(view->sample_content, TKUI_FILL, TKUI_AUTO, 0, 16, actual.spacing);
            place(view->sample_buttons, TKUI_FILL, TKUI_AUTO, 0, 0, actual.spacing);
        }
    }
    return status;
}

/**
 * @brief Commits new settings only after the actual preview application accepts them.
 * @param view Borrowed live designer, not NULL.
 * @param theme Borrowed candidate settings, not NULL.
 * @param dirty Nonzero for an unsaved change.
 * @param message Borrowed status caption on success, not NULL.
 * @return Nonzero on success. On failure the previous theme is still editable.
 */
static int publish(designer *view, const tkui_theme_utf8 *theme, int dirty, const char *message)
{
    if (apply_preview(view, theme) != TKUI_OK)
    {
        refresh(view);
        tkui_set_text_utf8(view->status, "The preview could not apply these theme settings.");
        return 0;
    }
    view->theme = *theme;
    view->dirty = dirty;
    refresh(view);
    tkui_set_text_utf8(view->status, message);
    return 1;
}

/**
 * @brief Applies a temporary draft while the spectrum or color fields are manipulated.
 * @param color Working RGB color in 0x00RRGGBB format.
 * @param context Borrowed live designer, not NULL.
 * @return No return value. The document remains unchanged until confirmation.
 */
static void preview_color(tkui_color color, void *context)
{
    designer *view = (designer *)context;
    tkui_theme_utf8 draft = view->theme;
    *theme_color_at(&draft, view->active_color) = color;
    apply_preview(view, &draft);
}

/**
 * @brief Opens the shared color dialog for one palette property.
 * @param view Borrowed live designer, not NULL.
 * @param index Index in theme_colors.
 * @return No return value. Cancel restores the original preview.
 */
static void edit_color(designer *view, int index)
{
    tkui_theme_utf8 next = view->theme;
    tkui_color *field = theme_color_at(&next, index);
    tkui_dialog_result result;
    view->active_color = index;
    view->picker.color = *field;
    result =
        tkui_color_dialog_show_preview(view->app, view->window, &view->picker, preview_color, view);
    if (result == TKUI_DIALOG_OK)
    {
        if (*field != view->picker.color)
        {
            *field = view->picker.color;
            if (publish(view, &next, 1, "Unsaved changes"))
            {
                return;
            }
        }
    }
    apply_preview(view, &view->theme);
    if (result == TKUI_DIALOG_NONE)
    {
        tkui_set_text_utf8(view->status, "Could not open the color dialog.");
    }
}

/**
 * @brief Opens the font chooser and applies the selected typography, keeping palette roles.
 * @param view Borrowed live designer, not NULL.
 * @return No return value. The document changes only when the font dialog is confirmed.
 */
static void edit_font(designer *view)
{
    tkui_font_dialog_options_utf8 font = { 0 };
    tkui_theme_utf8 next = view->theme;
    tkui_dialog_result result;
    memcpy(font.font_family, next.font_family, sizeof(font.font_family));
    font.font_size = next.font_size;
    font.font_weight = next.font_weight;
    font.font_italic = next.font_italic;
    font.font_underline = next.font_underline;
    font.font_strikeout = next.font_strikeout;
    font.color = next.text;
    result = tkui_font_dialog_show_utf8(view->app, view->window, &font);
    if (result == TKUI_DIALOG_OK)
    {
        memcpy(next.font_family, font.font_family, sizeof(next.font_family));
        next.font_size = font.font_size;
        next.font_weight = font.font_weight;
        next.font_italic = font.font_italic;
        next.font_underline = font.font_underline;
        next.font_strikeout = font.font_strikeout;
        next.text = font.color;
        publish(view, &next, 1, "Unsaved changes");
    }
    else if (result == TKUI_DIALOG_NONE)
    {
        tkui_set_text_utf8(view->status, "Could not open the font dialog.");
    }
}

/**
 * @brief Confirms an action that would replace the current unsaved document.
 * @param view Borrowed live designer, not NULL.
 * @return Nonzero when there are no unsaved changes or the user confirms.
 */
static int confirm_discard(designer *view)
{
    return !view->dirty || tkui_message_box_utf8(view->app,
                                                 view->window,
                                                 "Discard edits?",
                                                 "The current theme contains unsaved changes.",
                                                 TKUI_MESSAGE_YES_NO,
                                                 TKUI_MESSAGE_ICON_WARNING,
                                                 1) == TKUI_DIALOG_YES;
}

/**
 * @brief Saves the document to a selected path, adding the theme suffix if needed.
 * @param view Borrowed live designer, not NULL.
 * @param path Borrowed UTF-8 path returned by the file dialog, not NULL.
 * @return No return value. A successful write clears the unsaved state.
 */
static void save_document(designer *view, const char *path)
{
    static const char extension[] = ".tktheme";
    size_t size = strlen(path), suffix_size = sizeof(extension) - 1;
    char *expanded = NULL;
    if (size < suffix_size || SDL_strcasecmp(path + size - suffix_size, extension))
    {
        if (SDL_asprintf(&expanded, "%s%s", path, extension) < 0)
        {
            tkui_set_text_utf8(view->status, "Could not prepare the theme file path.");
            return;
        }
        path = expanded;
        /* The native overwrite prompt only covers the path returned by the picker. */
        if (SDL_GetPathInfo(path, NULL) && tkui_message_box_utf8(view->app,
                                                                 view->window,
                                                                 "Replace theme?",
                                                                 path,
                                                                 TKUI_MESSAGE_YES_NO,
                                                                 TKUI_MESSAGE_ICON_WARNING,
                                                                 1) != TKUI_DIALOG_YES)
        {
            SDL_free(expanded);
            return;
        }
    }
    if (theme_save(path, &view->theme))
    {
        view->dirty = 0;
        tkui_set_text_utf8(view->status, "Theme saved.");
    }
    else
    {
        tkui_set_text_utf8(view->status, "Could not write the theme file.");
    }
    SDL_free(expanded);
}

/**
 * @brief Opens or saves a versioned theme using the platform file dialog.
 * @param view Borrowed live designer, not NULL.
 * @param saving Nonzero for save, zero for open.
 * @return No return value. Cancel leaves the document intact.
 */
static void choose_file(designer *view, int saving)
{
    const tkui_file_dialog_filter_utf8 filter = { "Tactik UI themes", "*.tktheme" };
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selection = { 0 };
    tkui_dialog_result result;
    if (!saving && !confirm_discard(view))
    {
        return;
    }
    options.mode = saving ? TKUI_FILE_DIALOG_SAVE : TKUI_FILE_DIALOG_OPEN;
    options.title = saving ? "Save theme" : "Open theme";
    options.initial_file_name = saving ? "theme.tktheme" : NULL;
    options.filters = &filter;
    options.filter_count = 1;
    result = tkui_file_dialog_show_utf8(view->app, view->window, &options, &selection);
    if (result == TKUI_DIALOG_OK && selection.path_count == 1)
    {
        const char *path = selection.paths[0];
        if (saving)
        {
            save_document(view, path);
        }
        else
        {
            tkui_theme_utf8 next;
            if (theme_load(path, &next))
            {
                publish(view, &next, 0, "Theme opened.");
            }
            else
            {
                tkui_set_text_utf8(view->status,
                                   "Could not read a version 1 theme from this file.");
            }
        }
    }
    else if (result == TKUI_DIALOG_NONE)
    {
        tkui_set_text_utf8(view->status, "Could not open the file dialog.");
    }
    tkui_file_selection_clear_utf8(&selection);
}

/**
 * @brief Handles theme fields, surface effect changes and document actions.
 * @param event Borrowed event snapshot, not NULL.
 * @param context Borrowed live designer, not NULL.
 * @return No return value. May open a modal window.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    designer *view = (designer *)context;
    int index;
    if (view->syncing)
    {
        return;
    }
    if (event->type == TKUI_CLOSE)
    {
        event->cancel = !confirm_discard(view);
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        if (event->source == view->language)
        {
            refresh_source(view);
            return;
        }
        if (event->source == view->surface_effect)
        {
            tkui_theme_utf8 next = view->theme;
            next.surface_effect = tkui_get_checked(event->source) ? TKUI_SURFACE_EFFECT_NEUMORPHIC
                                                                  : TKUI_SURFACE_EFFECT_NONE;
            if (next.surface_effect != view->theme.surface_effect)
            {
                publish(view, &next, 1, "Unsaved changes");
            }
            return;
        }
        for (index = 0; index < THEME_INT_COUNT; ++index)
        {
            if (event->source == view->numbers[index])
            {
                tkui_theme_utf8 next = view->theme;
                const theme_int_field *field = &theme_integers[index];
                double input = field->maximum == 1 ? tkui_get_checked(event->source)
                                                   : tkui_number_box_get_value(event->source);
                int value;
                if (!(input >= field->minimum && input <= field->maximum))
                {
                    return;
                }
                value = (int)(input + 0.5);
                if (*theme_int_at(&next, index) != value)
                {
                    *theme_int_at(&next, index) = value;
                    publish(view, &next, 1, "Unsaved changes");
                }
                return;
            }
        }
    }
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    if (event->source == view->open || event->source == view->save)
    {
        choose_file(view, event->source == view->save);
    }
    else if (event->source == view->show_preview)
    {
        SDL_Window *native = (SDL_Window *)tkui_native_handle(view->preview);
        tkui_window_show(view->preview);
        if (native)
        {
            SDL_RaiseWindow(native);
        }
    }
    else if (event->source == view->apply_preset)
    {
        int item = tkui_combo_box_get_current_index(view->preset);
        tkui_theme_utf8 next;
        if (item >= 0 && confirm_discard(view) &&
            tkui_theme_from_preset_utf8(&next,
                                        (tkui_theme_preset)(item / 2),
                                        item % 2 ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                TKUI_OK)
        {
            publish(view, &next, 1, "Preset applied. Unsaved changes.");
        }
    }
    else if (event->source == view->copy)
    {
        tkui_set_text_utf8(view->status,
                           SDL_SetClipboardText(view->source) ? "Source copied."
                                                              : "Could not copy source.");
    }
    else if (event->source == view->font)
    {
        edit_font(view);
    }
    else
    {
        for (index = 0; index < THEME_COLOR_COUNT; ++index)
        {
            if (event->source == view->colors[index])
            {
                edit_color(view, index);
                return;
            }
        }
    }
}

/**
 * @brief Creates and binds a designer command button.
 * @param view Borrowed live designer, not NULL.
 * @param parent Borrowed parent, not NULL.
 * @param caption Borrowed UTF-8 button caption, not NULL.
 * @param variant Semantic button variant.
 * @return Borrowed button or NULL on error.
 */
static tkui_widget *command(designer *view,
                            tkui_widget *parent,
                            const char *caption,
                            tkui_button_variant variant)
{
    tkui_widget *button = tkui_button_utf8(parent, caption);
    if (!button || tkui_button_set_variant(button, variant) != TKUI_OK ||
        tkui_on_event_utf8(button, receive, view, NULL) != TKUI_OK)
    {
        return NULL;
    }
    return button;
}

/**
 * @brief Builds the palette, type and surface controls in the editor's property pane.
 * @param view Borrowed live designer, not NULL.
 * @param tabs Borrowed tab view, not NULL.
 * @return Nonzero when all required editors were created.
 */
static int build_properties(designer *view, tkui_widget *tabs)
{
    tkui_widget *palette = tkui_tab_view_add_item_utf8(tabs, "Palette");
    tkui_widget *type = tkui_tab_view_add_item_utf8(tabs, "Type & Layout");
    tkui_widget *colors = palette ? scroll_column(palette, 12, 4) : NULL;
    tkui_widget *numbers = type ? scroll_column(type, 12, 8) : NULL;
    int index;
    if (!colors || !numbers || tkui_tab_view_item_set_closable(palette, 0) != TKUI_OK ||
        tkui_tab_view_item_set_closable(type, 0) != TKUI_OK ||
        tkui_tab_view_set_add_button_visible(tabs, 0) != TKUI_OK)
    {
        return 0;
    }
    for (index = 0; index < THEME_COLOR_COUNT; ++index)
    {
        tkui_widget *row = tkui_row_layout(colors);
        tkui_widget *label = tkui_label_utf8(row, theme_colors[index].label);
        tkui_widget *button = command(view, row, "", TKUI_BUTTON_PRIMARY);
        if (!row || !label || !button || tkui_set_labelled_by(button, label) != TKUI_OK)
        {
            return 0;
        }
        place(row, TKUI_FILL, TKUI_AUTO, 0, 0, 8);
        place(label, TKUI_FILL, TKUI_AUTO, 1, 0, 0);
        place(button, 100, TKUI_AUTO, 0, 0, 0);
        view->colors[index] = button;
    }
    view->font = command(view, numbers, "Choose font", TKUI_BUTTON_SECONDARY);
    if (!view->font)
    {
        return 0;
    }
    for (index = 0; index < THEME_INT_COUNT; ++index)
    {
        const theme_int_field *field = &theme_integers[index];
        tkui_widget *input;
        if (field->maximum == 1)
        {
            input = tkui_toggle_switch_utf8(numbers, field->label);
        }
        else
        {
            tkui_widget *row = tkui_row_layout(numbers);
            tkui_widget *label = tkui_label_utf8(row, field->label);
            input = tkui_number_box(row, *theme_int_at(&view->theme, index));
            if (!row || !label || !input || tkui_set_labelled_by(input, label) != TKUI_OK ||
                tkui_number_box_set_range(input, field->minimum, field->maximum) != TKUI_OK)
            {
                return 0;
            }
            place(row, TKUI_FILL, TKUI_AUTO, 0, 0, 8);
            place(label, TKUI_FILL, TKUI_AUTO, 1, 0, 0);
            place(input, 100, TKUI_AUTO, 0, 0, 0);
        }
        if (!input || tkui_on_event_utf8(input, receive, view, NULL) != TKUI_OK)
        {
            return 0;
        }
        view->numbers[index] = input;
    }
    view->surface_effect = tkui_toggle_switch_utf8(numbers, "Neumorphic surfaces");
    return view->surface_effect &&
           tkui_on_event_utf8(view->surface_effect, receive, view, NULL) == TKUI_OK;
}

/**
 * @brief Builds and populates the native editor window.
 * @param view Borrowed designer holding the initial theme, not NULL.
 * @return Nonzero on successful widget construction and layout.
 */
static int build_editor(designer *view)
{
    tkui_widget *root, *page, *toolbar, *presets, *body, *tabs, *export_panel, *export_bar;
    int index;
    view->window = tkui_window_create_utf8(view->app, "Tactik UI Theme Designer", 790, 640);
    if (!view->window || tkui_window_begin_update(view->window) != TKUI_OK)
    {
        return 0;
    }
    root = tkui_window_root(view->window);
    page = tkui_column_layout(root);
    toolbar = tkui_row_layout(page);
    presets = tkui_row_layout(page);
    body = tkui_row_layout(page);
    tabs = tkui_tab_view(body);
    export_panel = tkui_column_layout(body);
    export_bar = tkui_row_layout(export_panel);
    view->open = command(view, toolbar, "Open theme", TKUI_BUTTON_SECONDARY);
    view->save = command(view, toolbar, "Save theme", TKUI_BUTTON_SECONDARY);
    view->show_preview = command(view, toolbar, "Show preview", TKUI_BUTTON_SECONDARY);
    view->preset = tkui_combo_box(presets);
    view->apply_preset = command(view, presets, "Apply preset", TKUI_BUTTON_SECONDARY);
    view->language = tkui_combo_box(export_bar);
    view->copy = command(view, export_bar, "Copy source", TKUI_BUTTON_PRIMARY);
    view->code = tkui_code_editor_utf8(export_panel, "");
    view->contrast = tkui_label_utf8(page, "");
    view->status = tkui_label_utf8(page, "Edit a palette or start from a preset.");
    if (!view->open || !view->save || !view->show_preview || !view->preset || !view->apply_preset ||
        !view->language || !view->copy || !view->code || !view->contrast || !view->status ||
        !tabs || !build_properties(view, tabs))
    {
        return 0;
    }
    place(page, TKUI_FILL, TKUI_FILL, 1, 14, 8);
    place(toolbar, TKUI_FILL, TKUI_AUTO, 0, 0, 6);
    place(presets, TKUI_FILL, TKUI_AUTO, 0, 0, 6);
    place(body, TKUI_FILL, TKUI_FILL, 1, 0, 10);
    place(tabs, 315, TKUI_FILL, 0, 0, 0);
    place(export_panel, TKUI_FILL, TKUI_FILL, 1, 0, 6);
    place(export_bar, TKUI_FILL, TKUI_AUTO, 0, 0, 6);
    place(view->code, TKUI_FILL, TKUI_FILL, 1, 0, 0);
    place(view->preset, 200, TKUI_AUTO, 0, 0, 0);
    place(view->language, 105, TKUI_AUTO, 0, 0, 0);
    for (index = 0; index < TKUI_THEME_PRESET_COUNT; ++index)
    {
        char caption[96];
        const char *name = tkui_theme_preset_name_utf8((tkui_theme_preset)index);
        snprintf(caption, sizeof(caption), "%s / Light", name);
        tkui_combo_box_add_item_utf8(view->preset, caption, NULL);
        snprintf(caption, sizeof(caption), "%s / Dark", name);
        tkui_combo_box_add_item_utf8(view->preset, caption, NULL);
    }
    tkui_combo_box_set_current_index(view->preset, TKUI_THEME_BLUE * 2);
    tkui_combo_box_add_item_utf8(view->language, "C99", NULL);
    tkui_combo_box_add_item_utf8(view->language, "C++14", NULL);
    tkui_combo_box_set_current_index(view->language, 0);
    tkui_code_editor_set_read_only(view->code, 1);
    tkui_window_set_size_limits(view->window, 670, 400, 0, 0);
    refresh(view);
    return tkui_on_event_utf8(view->window, receive, view, NULL) == TKUI_OK &&
           tkui_on_event_utf8(view->language, receive, view, NULL) == TKUI_OK &&
           tkui_window_end_update(view->window) == TKUI_OK;
}

/**
 * @brief Hides the preview on close so the toolbar can reopen the same interactive scene.
 * @param event Borrowed window event, not NULL.
 * @param context Borrowed designer, not NULL.
 * @return No return value. The preview window remains owned by its application.
 */
static void preview_event(tkui_event_utf8 *event, void *context)
{
    designer *view = (designer *)context;
    if (event->type == TKUI_CLOSE)
    {
        event->cancel = 1;
        tkui_set_visible(view->preview, 0);
    }
}

/**
 * @brief Builds the native sample scene using the same rendering paths as Tactik UI apps.
 * @param view Borrowed designer with a separate preview app, not NULL.
 * @return Nonzero on successful construction and layout.
 */
static int build_preview(designer *view)
{
    tkui_widget *content, *header, *buttons, *primary, *secondary, *disabled, *edit, *invalid;
    tkui_widget *check, *toggle, *combo, *slider, *progress, *badge;
    view->preview = tkui_window_create_utf8(view->preview_app, "Theme Preview", 410, 600);
    if (!view->preview || tkui_window_begin_update(view->preview) != TKUI_OK)
    {
        return 0;
    }
    content = scroll_column(tkui_window_root(view->preview), 16, view->theme.spacing);
    header = tkui_label_utf8(content, "The quick brown fox jumps over the lazy dog.");
    buttons = tkui_row_layout(content);
    primary = tkui_button_utf8(buttons, "Primary");
    secondary = tkui_button_utf8(buttons, "Secondary");
    disabled = tkui_button_utf8(buttons, "Disabled");
    edit = tkui_edit_line_utf8(content, "Sample input");
    invalid = tkui_edit_line_utf8(content, "Invalid value");
    check = tkui_checkbox_utf8(content, "Checkbox");
    toggle = tkui_toggle_switch_utf8(content, "Toggle switch");
    combo = tkui_combo_box(content);
    slider = tkui_slider(content, 62);
    progress = tkui_progress_bar(content, 48);
    badge = tkui_badge_utf8(content, "Badge");
    if (!content || !header || !buttons || !primary || !secondary || !disabled || !edit ||
        !invalid || !check || !toggle || !combo || !slider || !progress || !badge)
    {
        return 0;
    }
    view->sample_content = content;
    view->sample_buttons = buttons;
    place(buttons, TKUI_FILL, TKUI_AUTO, 0, 0, view->theme.spacing);
    tkui_button_set_variant(secondary, TKUI_BUTTON_SECONDARY);
    tkui_set_enabled(disabled, 0);
    tkui_set_checked(check, 1);
    tkui_set_checked(toggle, 1);
    tkui_set_validation_error_utf8(invalid, "Example validation error");
    tkui_combo_box_add_item_utf8(combo, "First option", NULL);
    tkui_combo_box_add_item_utf8(combo, "Second option", NULL);
    tkui_combo_box_add_item_utf8(combo, "Third option", NULL);
    tkui_combo_box_set_current_index(combo, 0);
    return tkui_on_event_utf8(view->preview, preview_event, view, NULL) == TKUI_OK &&
           tkui_window_end_update(view->preview) == TKUI_OK;
}

/**
 * @brief Positions the editor and preview next to each other when the desktop has room.
 * @param view Borrowed designer with both windows, not NULL.
 * @return No return value. Falls back to platform-managed placement when necessary.
 */
static void arrange_windows(designer *view)
{
    SDL_Window *editor = (SDL_Window *)tkui_native_handle(view->window);
    SDL_Window *preview = (SDL_Window *)tkui_native_handle(view->preview);
    SDL_Rect desktop;
    int editor_width, preview_width;
    if (editor && preview && SDL_GetWindowSize(editor, &editor_width, NULL) &&
        SDL_GetWindowSize(preview, &preview_width, NULL) &&
        SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(editor), &desktop) &&
        desktop.w >= editor_width + preview_width + 40)
    {
        int left = desktop.x + (desktop.w - editor_width - preview_width - 20) / 2;
        SDL_SetWindowPosition(editor, left, desktop.y + 48);
        SDL_SetWindowPosition(preview, left + editor_width + 20, desktop.y + 48);
    }
}

/**
 * @brief Starts the native theme designer and releases both widget trees on exit.
 * @return Zero on normal exit, one if initialization or construction fails.
 */
int main(void)
{
    static const tkui_color initial_colors[16] = { 0xffffff, 0xf1f5f9, 0x94a3b8, 0x475569,
                                                   0x1e293b, 0x0f172a, 0x18181b, 0,
                                                   0xef4444, 0xf97316, 0xeab308, 0x22c55e,
                                                   0x06b6d4, 0x3b82f6, 0x8b5cf6, 0xec4899 };
    designer view = { 0 };
    int result = 1;
    SDL_SetMainReady();
    view.app = tkui_app_create();
    view.preview_app = view.app ? tkui_app_create() : NULL;
    if (view.preview_app)
    {
        tkui_theme_light_utf8(&view.theme);
        memcpy(view.picker.custom_colors, initial_colors, sizeof(initial_colors));
        if (tkui_app_set_theme_utf8(view.preview_app, &view.theme) == TKUI_OK &&
            build_preview(&view) && build_editor(&view))
        {
            arrange_windows(&view);
            tkui_window_show(view.preview);
            tkui_window_show(view.window);
            result = tkui_app_run(view.app);
        }
        tkui_app_destroy(view.preview_app);
    }
    if (view.app)
    {
        tkui_app_destroy(view.app);
    }
    return result;
}
