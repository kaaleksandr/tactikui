/** @file tkui_sdl_app_font_dialog.c @brief General UTF-8 choice of font family, style and color. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <stdio.h>
#include <string.h>
#if defined(TACTIK_SDL_APP_TEXT) && defined(TACTIK_SDL_APP_SYSTEM_FONTS)
#include "tkui_font_locator.h"
#include "../core/tkui_theme_utf8.h"
#include "../core/tkui_unicode_internal.h"
#include "../core/tkui_case_fold_internal.h"
#endif

/**
 * @brief Checks the limitation of the previous dialog to 31 UTF-16 units without guessing about wchar_t.
 * @param family Borrowed UTF-8 string with zero; not NULL, length is pre-limited by array.
 * @return 1 for a valid name, including empty; 0 for Unicode or length error.
 */
static int font_family_valid(const char *family)
{
    size_t units = tkui_utf8_to_utf16(family, NULL, 0);
    return units && units <= 32;
}

/**
 * @brief Checks parameters before creating directory, window, and interface conversions.
 * @param options Borrowing UTF-8 parameters or NULL; the name array may be corrupted.
 * @return 1 for acceptable defaults, 0 for error; no memory is allocated.
 */
static int font_options_valid(const tkui_font_dialog_options_utf8 *options)
{
    size_t length = 0;
    if (!options || options->font_size < 0 || options->font_size > 96 || options->font_weight < 0 ||
        options->font_weight > 1000 || options->font_italic < 0 || options->font_italic > 1 ||
        options->font_underline < 0 || options->font_underline > 1 || options->font_strikeout < 0 ||
        options->font_strikeout > 1 || options->color > 0xffffff)
    {
        return 0;
    }
    while (length < sizeof(options->font_family) && options->font_family[length])
    {
        ++length;
    }
    return length < sizeof(options->font_family) && font_family_valid(options->font_family);
}

#if defined(TACTIK_SDL_APP_TEXT) && defined(TACTIK_SDL_APP_SYSTEM_FONTS)
/** @brief The context owns the directory names and working parameters; the widgets belong to the window. */
typedef struct font_dialog
{
    tkui_app *app;
    tkui_window *window;
    tkui_font_family_list *families;
    tkui_font_dialog_options_utf8 options;
    tkui_widget *family, *size, *weight, *color, *italic, *underline, *strikeout;
    tkui_widget *preview, *error, *accept, *cancel;
    tkui_status status;
    tkui_dialog_result result;
    int updating;
} font_dialog;

/**
 * @brief Compares names by common Unicode simple fold without locals and highlights.
 * @param first A valid UTF-8 string with a zero, not NULL.
 * @param second A valid UTF-8 string with a zero, not NULL.
 * @return 1 on equality case-insensitive, otherwise 0; Unicode normalization is not performed.
 */
static int font_name_equal(const char *first, const char *second)
{
    size_t left = strlen(first), right = strlen(second);
    while (left && right)
    {
        uint32_t a, b;
        size_t first_bytes = tkui_utf8_decode_scalar((const unsigned char *)first, left, &a);
        size_t second_bytes = tkui_utf8_decode_scalar((const unsigned char *)second, right, &b);
        if (!first_bytes || !second_bytes || tkui_core_case_fold(a) != tkui_core_case_fold(b))
        {
            return 0;
        }
        first += first_bytes;
        second += second_bytes;
        left -= first_bytes;
        right -= second_bytes;
    }
    return !left && !right;
}

/**
 * @brief Preserves the first technical error, separating it from the corrected input.
 * @param dialog The borrowed context before removing bindings is not NULL.
 * @param status OK/VALIDATION continues the display; other statuses end it with an error.
 * @return Returns nothing; working settings are not published on error.
 */
static void font_remember(font_dialog *dialog, tkui_status status)
{
    if (status != TKUI_OK && status != TKUI_ERROR_VALIDATION && dialog->status == TKUI_OK)
    {
        dialog->status = status;
        dialog->result = TKUI_DIALOG_CANCEL;
    }
}

/**
 * @brief Finds the canonical accessible name represented in the previous contract of the dialog.
 * @param dialog Borrowing context with independent directory, not NULL.
 * @param name Valid UTF-8 with zero, not NULL; not saved.
 * @return Borrowed families or NULL for unknown/long name.
 */
static const char *font_known_family(const font_dialog *dialog, const char *name)
{
    size_t index;
    for (index = 0; index < dialog->families->count; ++index)
    {
        const char *family = dialog->families->names[index];
        if (font_family_valid(family) && font_name_equal(family, name))
        {
            return family;
        }
    }
    return NULL;
}

/**
 * @brief Reads explicit RGB #RRGGBB without locals, characters, alpha and implicit cutoff.
 * @param text Borrowing ASCII/UTF-8 string with zero, not NULL.
 * @param color Mandatory RGB output; saved on error.
 * @return 1 for exactly six hex digits after #, otherwise 0; no memory allocations.
 */
static int font_parse_color(const char *text, tkui_color *color)
{
    tkui_color value = 0;
    int index;
    if (strlen(text) != 7 || text[0] != '#')
    {
        return 0;
    }
    for (index = 1; index < 7; ++index)
    {
        unsigned digit;
        if (text[index] >= '0' && text[index] <= '9')
        {
            digit = (unsigned)(text[index] - '0');
        }
        else if (text[index] >= 'a' && text[index] <= 'f')
        {
            digit = (unsigned)(text[index] - 'a' + 10);
        }
        else if (text[index] >= 'A' && text[index] <= 'F')
        {
            digit = (unsigned)(text[index] - 'A' + 10);
        }
        else
        {
            return 0;
        }
        value = (value << 4) | digit;
    }
    *color = value;
    return 1;
}

/**
 * @brief Displays the correctable field error without closing the general dialog.
 * @param dialog Borrowed live context, not NULL.
 * @return VALIDATION on successful message or memory/component error.
 */
static tkui_status font_invalid(font_dialog *dialog)
{
    tkui_status status = tkui_set_text_utf8(
        dialog->error, "Choose an installed family, size 1..96, weight 1..1000 and color #RRGGBB.");
    return status == TKUI_OK ? TKUI_ERROR_VALIDATION : status;
}

/**
 * @brief Reads the committed field model and atomically assigns the font of the own pattern.
 * @param dialog A live context with all fields not NULL.
 * @return OK, VALIDATION for corrected input or technical error; caller options saved.
 */
static tkui_status font_update(font_dialog *dialog)
{
    tkui_font_dialog_options_utf8 candidate = dialog->options;
    tkui_style style = { 0 };
    char family[TKUI_FONT_FAMILY_UTF8_CAPACITY], color[16];
    const char *known;
    size_t length = tkui_get_text_utf8(dialog->family, family, sizeof(family));
    double size = tkui_number_box_get_value(dialog->size);
    double weight = tkui_number_box_get_value(dialog->weight);
    tkui_status status;
    if (!length || length > sizeof(family) || !tkui_utf8_validate(family))
    {
        return font_invalid(dialog);
    }
    known = font_known_family(dialog, family);
    length = tkui_get_text_utf8(dialog->color, color, sizeof(color));
    if (!known || !length || length > sizeof(color) || !font_parse_color(color, &candidate.color) ||
        !(size >= 1 && size <= 96) || !(weight >= 1 && weight <= 1000))
    {
        return font_invalid(dialog);
    }
    memset(candidate.font_family, 0, sizeof(candidate.font_family));
    memcpy(candidate.font_family, known, strlen(known) + 1);
    candidate.font_size = (int)(size + 0.5);
    candidate.font_weight = (int)(weight + 0.5);
    candidate.font_italic = !!tkui_get_checked(dialog->italic);
    candidate.font_underline = !!tkui_get_checked(dialog->underline);
    candidate.font_strikeout = !!tkui_get_checked(dialog->strikeout);
    style.override_mask =
        TKUI_STYLE_FONT | TKUI_STYLE_TEXT | TKUI_STYLE_BACKGROUND | TKUI_STYLE_PADDING;
    if (!tkui_utf8_to_wide(known, style.font_family, TKUI_FONT_FAMILY_CAPACITY))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    style.font_size = candidate.font_size;
    style.font_weight = candidate.font_weight;
    style.font_italic = candidate.font_italic;
    style.font_underline = candidate.font_underline;
    style.font_strikeout = candidate.font_strikeout;
    style.text = candidate.color;
    /* The color of the selected text is not corrected: the background of the sample is changed with a contrast of at least 4.5:1. */
    style.background = tkui_color_contrast(candidate.color, 0) >= 4.5 ? 0 : 0xffffff;
    style.padding = dialog->app->state.effective_theme.spacing;
    status = tkui_set_style(dialog->preview, &style);
    if (status == TKUI_OK)
    {
        status = tkui_set_text_utf8(dialog->error, "");
    }
    if (status == TKUI_OK)
    {
        dialog->options = candidate;
    }
    return status;
}

/**
 * @brief Confirms the numerical draft and updates the working parameters before OK/Enter.
 * @param dialog Borrowed live context, not NULL.
 * @return 1 for valid input, 0 for error or incomplete input.
 */
static int font_commit(font_dialog *dialog)
{
    tkui_status status;
    dialog->updating = 1;
    status = tkui_number_box_commit(dialog->size);
    if (status == TKUI_OK)
    {
        status = tkui_number_box_commit(dialog->weight);
    }
    dialog->updating = 0;
    if (status == TKUI_OK)
    {
        status = font_update(dialog);
    }
    else if (status == TKUI_ERROR_ARGUMENT || status == TKUI_ERROR_FORMAT ||
             status == TKUI_ERROR_VALIDATION)
    {
        status = font_invalid(dialog);
    }
    font_remember(dialog, status);
    return status == TKUI_OK;
}

/**
 * @brief Supports custom fields, drawings and buttons after the common validation/IME protocol.
 * @param event Borrowed UTF-8 snapshot of the window component, not NULL.
 * @param context Borrowed font_dialog before bindings are removed, not NULL.
 * @return Returns nothing; the source parameters are published only by the external API after OK.
 */
static void font_receive(tkui_event_utf8 *event, void *context)
{
    font_dialog *dialog = (font_dialog *)context;
    if (dialog->updating || dialog->status != TKUI_OK)
    {
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        font_remember(dialog, font_update(dialog));
    }
    else if ((event->type == TKUI_CLICK && event->source == dialog->accept) ||
             (event->type == TKUI_EDITING_FINISHED && event->value == TKUI_EDIT_FINISH_ENTER))
    {
        if (font_commit(dialog))
        {
            dialog->result = TKUI_DIALOG_OK;
        }
    }
    else if (event->type == TKUI_CLICK && event->source == dialog->cancel)
    {
        dialog->result = TKUI_DIALOG_CANCEL;
    }
}

/**
 * @brief Prepares a catalog and resolves an empty family against the actual theme file.
 * @param dialog The context with the app and the source options, not NULL; families are initially NULL.
 * @return OK or directory/Unicode/memory error; resources families releases external API.
 */
static tkui_status font_catalog(font_dialog *dialog)
{
    tkui_font_locator *locator = NULL;
    tkui_font_match *preferred = NULL;
    tkui_font_request request = { 0 };
    tkui_theme_utf8 theme;
    tkui_status status = tkui_core_theme_to_utf8(&dialog->app->state.effective_theme, &theme);
    int default_family = !dialog->options.font_family[0];
    size_t index;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (default_family)
    {
        if (!font_family_valid(theme.font_family))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        memcpy(dialog->options.font_family, theme.font_family, strlen(theme.font_family) + 1);
    }
    if (!dialog->options.font_size)
    {
        dialog->options.font_size = theme.font_size;
    }
    if (!dialog->options.font_weight)
    {
        dialog->options.font_weight = 400;
    }
    status = tkui_font_locator_create(&locator);
    if (status == TKUI_OK)
    {
        status = tkui_font_locator_list_families(locator, &dialog->families);
    }
    if (status == TKUI_OK)
    {
        int available = 0;
        for (index = 0; index < dialog->families->count; ++index)
        {
            available |= font_family_valid(dialog->families->names[index]);
        }
        if (!available)
        {
            status = TKUI_ERROR_UNSUPPORTED;
        }
    }
    if (status == TKUI_OK && default_family &&
        !font_known_family(dialog, dialog->options.font_family))
    {
        /* On Linux Windows-theme name can be substituted by a directory. UI shows the real family. */
        request.family = dialog->options.font_family;
        request.weight = dialog->options.font_weight;
        request.italic = dialog->options.font_italic;
        status = tkui_font_locator_match(locator, &request, &preferred);
        for (index = 0; status == TKUI_OK && index < dialog->families->count; ++index)
        {
            tkui_font_match *matched = NULL;
            const char *name = dialog->families->names[index];
            if (!font_family_valid(name))
            {
                continue;
            }
            request.family = name;
            status = tkui_font_locator_match(locator, &request, &matched);
            if (status == TKUI_OK && matched->face_index == preferred->face_index &&
                !strcmp(matched->path, preferred->path))
            {
                memcpy(dialog->options.font_family, name, strlen(name) + 1);
                tkui_font_match_destroy(matched);
                break;
            }
            tkui_font_match_destroy(matched);
        }
    }
    tkui_font_match_destroy(preferred);
    tkui_font_locator_destroy(locator);
    return status;
}

/**
 * @brief Binds a custom scene field to the handler without passing ownership of the context.
 * @param dialog Borrowing context, not NULL.
 * @param widget The created component is either NULL when the factory fails.
 * @return OK or first error; caller stops building on dialog.status.
 */
static tkui_status font_bind(font_dialog *dialog, tkui_widget *widget)
{
    tkui_status status = widget ? tkui_on_event_utf8(widget, font_receive, dialog, NULL)
                                : tkui_app_last_status(dialog->app);
    font_remember(dialog, status);
    return status;
}

/**
 * @brief Builds a scrollable scene of the general font selection with one update package.
 * @param dialog Context with directory and allowed defaults, not NULL.
 * @return OK or error; window and bindings always release the external API.
 */
static tkui_status font_build(font_dialog *dialog)
{
    static const char *const labels[4] = {
        "Font family", "Size (DIP)", "Weight", "Color (#RRGGBB)"
    };
    tkui_widget *scroll, *content, *grid, *effects, *actions, *fields[4];
    tkui_layout layout = tkui_layout_default();
    tkui_grid_track track = tkui_grid_track_default();
    char color[16];
    size_t index;
    /* ComboBox factories can communicate the first choice before the other fields appear. */
    dialog->updating = 1;
    dialog->window = tkui_window_create_utf8(dialog->app, "Choose font", 720, 640);
    if (!dialog->window)
    {
        return tkui_app_last_status(dialog->app);
    }
    font_remember(dialog, tkui_window_begin_update(dialog->window));
    scroll = tkui_scroll_view(tkui_window_root(dialog->window));
    content = scroll ? tkui_column_layout(scroll) : NULL;
    if (!content)
    {
        return tkui_app_last_status(dialog->app);
    }
    layout.width = layout.height = TKUI_FILL;
    layout.grow = 1;
    font_remember(dialog, tkui_set_layout(scroll, &layout));
    font_remember(dialog, tkui_scroll_view_set_axes(scroll, 1, 1));
    layout.height = TKUI_AUTO;
    layout.grow = 0;
    layout.gap = dialog->app->state.effective_theme.spacing;
    layout.min_width = 480;
    font_remember(dialog, tkui_set_layout(content, &layout));
    grid = tkui_grid_layout(content, 4, 2);
    if (!grid)
    {
        return tkui_app_last_status(dialog->app);
    }
    layout = tkui_get_layout(grid);
    layout.gap = dialog->app->state.effective_theme.spacing;
    font_remember(dialog, tkui_set_layout(grid, &layout));
    track.size = TKUI_FILL;
    font_remember(dialog, tkui_grid_set_column(grid, 1, &track));
    dialog->family = tkui_combo_box(grid);
    if (font_bind(dialog, dialog->family) != TKUI_OK)
    {
        return dialog->status;
    }
    font_remember(dialog, tkui_combo_box_set_editable(dialog->family, 1));
    font_remember(dialog,
                  tkui_combo_box_set_completion(dialog->family, TKUI_COMBO_COMPLETION_INLINE));
    for (index = 0; index < dialog->families->count && dialog->status == TKUI_OK; ++index)
    {
        if (font_family_valid(dialog->families->names[index]) &&
            tkui_combo_box_add_item_utf8(dialog->family, dialog->families->names[index], NULL) < 0)
        {
            font_remember(dialog, tkui_app_last_status(dialog->app));
        }
    }
    font_remember(dialog, tkui_set_text_utf8(dialog->family, dialog->options.font_family));
    dialog->size = tkui_number_box(grid, dialog->options.font_size);
    if (font_bind(dialog, dialog->size) != TKUI_OK)
    {
        return dialog->status;
    }
    font_remember(dialog, tkui_number_box_set_range(dialog->size, 1, 96));
    dialog->weight = tkui_number_box(grid, dialog->options.font_weight);
    if (font_bind(dialog, dialog->weight) != TKUI_OK)
    {
        return dialog->status;
    }
    font_remember(dialog, tkui_number_box_set_range(dialog->weight, 1, 1000));
    font_remember(dialog, tkui_number_box_set_small_change(dialog->weight, 100));
    snprintf(color, sizeof(color), "#%06X", (unsigned)dialog->options.color);
    dialog->color = tkui_edit_line_utf8(grid, color);
    if (font_bind(dialog, dialog->color) != TKUI_OK)
    {
        return dialog->status;
    }
    fields[0] = dialog->family;
    fields[1] = dialog->size;
    fields[2] = dialog->weight;
    fields[3] = dialog->color;
    for (index = 0; index < 4 && dialog->status == TKUI_OK; ++index)
    {
        tkui_widget *label = tkui_label_utf8(grid, labels[index]);
        if (!label)
        {
            return tkui_app_last_status(dialog->app);
        }
        font_remember(dialog, tkui_grid_set_cell(label, (int)index, 0, 1, 1));
        font_remember(dialog, tkui_grid_set_cell(fields[index], (int)index, 1, 1, 1));
    }
    effects = tkui_row_layout(content);
    if (!effects)
    {
        return tkui_app_last_status(dialog->app);
    }
    dialog->italic = tkui_checkbox_utf8(effects, "Italic");
    if (font_bind(dialog, dialog->italic) != TKUI_OK)
    {
        return dialog->status;
    }
    dialog->underline = tkui_checkbox_utf8(effects, "Underline");
    if (font_bind(dialog, dialog->underline) != TKUI_OK)
    {
        return dialog->status;
    }
    dialog->strikeout = tkui_checkbox_utf8(effects, "Strikeout");
    if (font_bind(dialog, dialog->strikeout) != TKUI_OK)
    {
        return dialog->status;
    }
    tkui_set_checked(dialog->italic, dialog->options.font_italic);
    tkui_set_checked(dialog->underline, dialog->options.font_underline);
    tkui_set_checked(dialog->strikeout, dialog->options.font_strikeout);
    dialog->preview = tkui_label_utf8(content, "Aa Жж gyp 0123 — sample");
    if (!dialog->preview)
    {
        return tkui_app_last_status(dialog->app);
    }
    dialog->error = tkui_label_utf8(content, "");
    if (!dialog->error)
    {
        return tkui_app_last_status(dialog->app);
    }
    actions = tkui_row_layout(content);
    if (!actions)
    {
        return tkui_app_last_status(dialog->app);
    }
    dialog->accept = tkui_button_utf8(actions, "OK");
    if (font_bind(dialog, dialog->accept) != TKUI_OK)
    {
        return dialog->status;
    }
    dialog->cancel = tkui_button_utf8(actions, "Cancel");
    if (font_bind(dialog, dialog->cancel) != TKUI_OK)
    {
        return dialog->status;
    }
    font_remember(dialog, tkui_button_set_variant(dialog->cancel, TKUI_BUTTON_SECONDARY));
    layout = tkui_get_layout(actions);
    layout.gap = dialog->app->state.effective_theme.spacing;
    font_remember(dialog, tkui_set_layout(actions, &layout));
    dialog->updating = 0;
    if (dialog->status == TKUI_OK)
    {
        font_remember(dialog, font_update(dialog));
    }
    if (dialog->status == TKUI_OK)
    {
        font_remember(dialog, tkui_window_end_update(dialog->window));
    }
    return dialog->status;
}
#endif

/**
 * @brief Displays a general font selection with independent UTF-8 parameters.
 * @param app Borrowed UI thread application, not NULL.
 * @param owner Available window of the same application outside update or NULL; borrowed until returned.
 * @param options Required structure; name with zero up to 31 UTF-16 units, other restrictions
 *     described in type. Undo/error preserves all fields, OK publishes only confirmed values.
 * @return OK/CANCEL or NONE with last_status; without text/system directory returns UNSUPPORTED.
 */
tkui_dialog_result tkui_font_dialog_show_utf8(tkui_app *app,
                                              tkui_window *owner,
                                              tkui_font_dialog_options_utf8 *options)
{
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
    if (!font_options_valid(options) || app->state.quit_requested ||
        (owner && (tkui_sdl_app_widget_check(owner) != TKUI_OK || owner->state.app != app ||
                   owner->state.kind != TKUI_WINDOW || owner->state.update_depth ||
                   !tkui_core_tree_enabled(&tkui_sdl_app_tree, owner))))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    status = tkui_sdl_app_dialog_prepare(NULL);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
#if defined(TACTIK_SDL_APP_TEXT) && defined(TACTIK_SDL_APP_SYSTEM_FONTS)
    {
        font_dialog dialog = { 0 };
        tkui_sdl_app_sdk_guard guard;
        dialog.app = app;
        dialog.options = *options;
        /* DirectWrite/Fontconfig are not allowed to reentry through SDK event watchers. */
        guard = tkui_sdl_app_sdk_enter(app);
        status = font_catalog(&dialog);
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK)
        {
            status = font_build(&dialog);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_modal_run(dialog.window, owner, &dialog.result);
        }
        if (status == TKUI_OK)
        {
            status = dialog.status;
        }
        tkui_window_destroy(dialog.window);
        tkui_font_family_list_destroy(dialog.families);
        if (status == TKUI_OK && dialog.result == TKUI_DIALOG_OK)
        {
            *options = dialog.options;
        }
        tkui_sdl_app_remember(app, status);
        return status == TKUI_OK ? dialog.result : TKUI_DIALOG_NONE;
    }
#else
    tkui_sdl_app_remember(app, TKUI_ERROR_UNSUPPORTED);
    return TKUI_DIALOG_NONE;
#endif
}

/**
 * @brief Adapts the classic family through the strict platform boundary wchar_t.
 * @param app Borrowed UI thread application, not NULL.
 * @param owner Available window of the same application or NULL, borrowed before return.
 * @param options Required structure; wchar_t=2 is treated as UTF-16, wchar_t=4 as scalars.
 * @return OK/CANCEL or NONE with last_status; undo/error preserves the original parameters entirely.
 */
tkui_dialog_result tkui_font_dialog_show(tkui_app *app,
                                         tkui_window *owner,
                                         tkui_font_dialog_options *options)
{
    tkui_font_dialog_options_utf8 converted = { 0 };
    tkui_font_dialog_options selected = { 0 };
    tkui_dialog_result result;
    tkui_status status = tkui_sdl_app_check(app);
    size_t length = 0;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
    if (options)
    {
        while (length < TKUI_FONT_FAMILY_CAPACITY && options->font_family[length])
        {
            ++length;
        }
    }
    if (!options || length == TKUI_FONT_FAMILY_CAPACITY ||
        !tkui_wide_to_utf8(
            options->font_family, converted.font_family, sizeof(converted.font_family)))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    converted.font_size = options->font_size;
    converted.font_weight = options->font_weight;
    converted.font_italic = options->font_italic;
    converted.font_underline = options->font_underline;
    converted.font_strikeout = options->font_strikeout;
    converted.color = options->color;
    result = tkui_font_dialog_show_utf8(app, owner, &converted);
    if (result == TKUI_DIALOG_OK)
    {
        if (!tkui_utf8_to_wide(
                converted.font_family, selected.font_family, TKUI_FONT_FAMILY_CAPACITY))
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return TKUI_DIALOG_NONE;
        }
        selected.font_size = converted.font_size;
        selected.font_weight = converted.font_weight;
        selected.font_italic = converted.font_italic;
        selected.font_underline = converted.font_underline;
        selected.font_strikeout = converted.font_strikeout;
        selected.color = converted.color;
        *options = selected;
    }
    return result;
}
