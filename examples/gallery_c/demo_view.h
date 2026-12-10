/**
 * @file
 * @brief Components screen and transitions between sections of the C99 gallery.
 */
#ifndef TACTIK_DEMO_VIEW_H
#define TACTIK_DEMO_VIEW_H

#include "tactik/tui.h"
#include "tactik/tkui_utf8.h"
#include "tactik/tkui_code_editor.h"
#include "demo_text.h"
#include "../shared/demo_assets.h"
#include "demo_settings.h"
#include <stdint.h>
#ifdef _WIN32
#include "../../src/platform/tkui_windows_preferences.h"
#else
#include "../../src/platform/tkui_sdl_preferences.h"
#endif

/** @brief Tree action indexes; set the size of the tree button array. */
typedef enum demo_tree_action
{
    DEMO_TREE_ADD_ROOT,
    DEMO_TREE_ADD_CHILD,
    DEMO_TREE_INSERT,
    DEMO_TREE_REMOVE,
    DEMO_TREE_RENAME,
    DEMO_TREE_CLEAR,
    DEMO_TREE_RESET,
    DEMO_TREE_SORT_ASCENDING,
    DEMO_TREE_SORT_DESCENDING,
    DEMO_TREE_EXPAND_ALL,
    DEMO_TREE_COLLAPSE_ALL,
    DEMO_TREE_TOGGLE_EXPANDED,
    DEMO_TREE_DESELECT,
    DEMO_TREE_UNCHECKED,
    DEMO_TREE_CHECKED,
    DEMO_TREE_MIXED,
    DEMO_TREE_FIND,
    DEMO_TREE_ENSURE_VISIBLE,
    DEMO_TREE_SET_DATA,
    DEMO_TREE_READ_STATE,
    DEMO_TREE_PARENT,
    DEMO_TREE_FIRST_CHILD,
    DEMO_TREE_NEXT_SIBLING,
    DEMO_TREE_SELECT_ALL,
    DEMO_TREE_CLEAR_CHOSEN,
    DEMO_TREE_MOVE_UP,
    DEMO_TREE_MOVE_DOWN,
    DEMO_TREE_OUTDENT,
    DEMO_TREE_EDIT_LABEL,
    DEMO_TREE_ACTION_COUNT
} demo_tree_action;

/** @brief Initial window sizes and number of pages and elements of the example. */
enum demo_dimensions
{
    DEMO_WINDOW_WIDTH = 900,
    DEMO_WINDOW_HEIGHT = 990,
    DEMO_INITIAL_VALUE = 60,
    DEMO_PRIORITY_COUNT = 2,
    /* The tab order corresponds to the headings in demo_build. */
    DEMO_INPUT_PAGE = 1,
    DEMO_INSPECTOR_PAGE,
    DEMO_LIFECYCLE_PAGE,
    DEMO_PICTURES_PAGE,
    DEMO_DIALOGS_PAGE,
    DEMO_RATING_PAGE,
    DEMO_TREE_PAGE,
    DEMO_LIST_PAGE,
    DEMO_SCROLL_PAGE,
    DEMO_CALENDAR_PAGE,
    DEMO_DATE_TIME_PAGE,
    DEMO_BUTTON_PAGE,
    DEMO_COMBO_PAGE,
    DEMO_SLIDER_PAGE,
    DEMO_TOGGLE_PAGE,
    DEMO_NUMBER_PAGE,
    DEMO_MENU_PAGE,
    DEMO_BREADCRUMB_PAGE,
    DEMO_CHOICE_PAGE,
    DEMO_VALIDATION_PAGE,
    DEMO_LAYOUT_PAGE,
    DEMO_SPLITTER_PAGE,
    DEMO_LIST_SOURCE_PAGE,
    DEMO_TOOLBAR_PAGE,
    DEMO_DATA_DRAG_PAGE,
    DEMO_CODE_PAGE,
    DEMO_CHART_PAGE,
    DEMO_SPRITE_PAGE,
    DEMO_PAGE_COUNT,
    DEMO_BUTTON_COUNT = 16,
    DEMO_SLIDER_COUNT = 7,
    DEMO_SLIDER_MEMORY = 4,
    /* A separate horizontal sample shows the signs of numerical divisions. */
    DEMO_SLIDER_LABELED = 6,
    DEMO_NUMBER_COUNT = 8,
    /* The reserve covers all pages, including additional surfaces of the attached panels. */
    DEMO_APPEARANCE_CAPACITY = 256
};

/** @brief Assigns colors to the configured demo element. */
typedef enum demo_role
{
    DEMO_PAGE_BACKGROUND,
    DEMO_PANEL,
    DEMO_RAISED_PANEL,
    DEMO_SECONDARY,
    DEMO_NAVIGATION,
    DEMO_SEGMENT_GROUP,
    DEMO_SELECTED,
    DEMO_TAB,
    DEMO_MUTED,
    DEMO_TABLE_HEADER,
    DEMO_SUCCESS,
    DEMO_WARNING,
    DEMO_ERROR,
    DEMO_INFO,
    DEMO_NEUTRAL,
    DEMO_HOVER,
    DEMO_PRESSED,
    DEMO_TOOLTIP,
    DEMO_MAP,
    DEMO_SPINNER,
    DEMO_BACKGROUND_SWATCH,
    DEMO_SURFACE_SWATCH,
    DEMO_BORDER_SWATCH,
    DEMO_TEXT_SWATCH,
    DEMO_ACCENT_SWATCH
} demo_role;

/** @brief Component skins available in the sprite gallery. */
typedef enum demo_sprite_skin
{
    DEMO_SPRITE_DEFAULT,
    DEMO_SPRITE_SAMPLE,
    DEMO_SPRITE_CLASSIC
} demo_sprite_skin;

/** @brief The element whose colors are updated when the theme is changed. */
typedef struct demo_appearance
{
    tkui_widget *widget;
    demo_role role;
} demo_appearance;

/** @brief Links to the common screen items and the result of its configuration. */
typedef struct demo_view
{
    /* References are borrowed from the window; the view state must survive all its handlers. */
    tkui_app *app;
    tkui_window *window;
    tkui_widget *pages_parent;
    tkui_widget *pages[DEMO_PAGE_COUNT], *page_items[DEMO_PAGE_COUNT];
    tkui_widget *theme_name, *input, *slider, *progress, *percent;
    tkui_widget *progress_spinner;
    tkui_widget *sprite_selector, *sprite_atlas, *sprite_buttons[3];
    demo_sprite_skin sprite_skin;
    int sprite_dark;
    tkui_widget *editable, *apply, *reset, *status_label;
    tkui_widget *unit_type;
    tkui_widget *units, *list_options[8], *list_actions[21];
    tkui_widget *list_column, *list_text, *list_width, *list_details, *list_status,
        *list_edit_status;
    /* The source calculates a million rows; parameters, three revisions, and cell edits are stored separately. */
    tkui_widget *list_source, *list_source_compact, *list_source_status, *list_source_edit_status;
    tkui_widget *list_source_actions[8], *list_source_enabled;
    /* The array size follows the enumeration: new actions do not affect the inspector fields. */
    tkui_widget *tree, *tree_options[8], *tree_actions[DEMO_TREE_ACTION_COUNT];
    tkui_widget *tree_text, *tree_details, *tree_status;
    /* The recipient records the image himself; the source models remain in the possession of the example. */
    tkui_widget *data_drag_sources[3], *data_drag_target, *data_drag_status;
    /* Search fields and positions live with the document when you change tabs. */
    tkui_widget *code_editor, *code_query, *code_replacement, *code_find, *code_replace;
    /* The current highlighting scheme of the document. */
    tkui_widget *code_language;
    tkui_widget *code_regex, *code_whitespace, *code_position, *code_message, *code_title;
    tkui_widget *code_read_only;
    tkui_widget *scroll_lists[2], *scroll_tree, *scroll_combos[3];
    char scroll_list_text[sizeof(
        "North sector 000")]; /**< The caption of the common calculated string. */
    tkui_widget *scroll_first, *scroll_last, *scroll_status;
    /* The form uses a common ScrollView; links are needed for external navigation buttons. */
    tkui_widget *scroll_form, *scroll_form_list, *scroll_form_last, *scroll_form_save;
    tkui_widget *scroll_form_top, *scroll_form_bottom, *scroll_form_focus;
    tkui_widget *calendar, *calendar_disabled, *calendar_options[3];
    tkui_widget *calendar_week_start, *calendar_locale, *calendar_today, *calendar_selected;
    tkui_widget *calendar_month, *calendar_year;
    tkui_widget *calendar_status;
    tkui_widget *date_time_pickers[3], *date_time_disabled[3];
    tkui_widget *date_time_clear, *date_time_today, *date_time_open;
    tkui_widget *date_time_options[3], *date_time_locale, *date_time_fields;
    tkui_widget *date_time_minutes, *date_time_status;
    tkui_widget *button_samples[DEMO_BUTTON_COUNT];
    tkui_widget *button_repeat_value, *button_alignment, *button_toggle_status, *button_status;
    /* Command links are preserved when switching between the panel and the overflow menu. */
    tkui_widget *toolbar_main, *toolbar_compact, *toolbar_compact_grid, *toolbar_commands[8];
    tkui_widget *toolbar_narrow, *toolbar_enabled, *toolbar_reset, *toolbar_read;
    tkui_widget *toolbar_status, *toolbar_state;
    tkui_widget *combo_tabs, *combo_samples[6], *combo_lists[2], *combo_preview, *combo_status;
    /* Each persistent list has independent selection and removal settings. */
    tkui_widget *list_box_modes[2], *list_box_status[2];
    tkui_widget *combo_removal_modes[2], *combo_remove[2], *combo_reset[2];
    tkui_widget *slider_samples[DEMO_SLIDER_COUNT], *slider_status;
    /* A separate sample retains the number when released and displays drag events. */
    tkui_widget *slider_deferred, *slider_deferred_status, *slider_progress;
    tkui_widget *toggle_auto_save, *toggle_result, *toggle_status;
    tkui_widget *number_samples[DEMO_NUMBER_COUNT], *number_status;
    tkui_widget *menu_bar, *menu_file;
    tkui_widget *menu_context, *menu_button, *menu_target, *menu_input, *menu_status;
    tkui_widget *breadcrumb_path, *breadcrumb_compact, *breadcrumb_disabled;
    tkui_widget *breadcrumb_reset, *breadcrumb_enabled, *breadcrumb_status;
    /* General samples of flags and radio groups live as long as the demo window. */
    tkui_widget *choice_checkbox, *choice_radios[6], *choice_status, *choice_reset;
    /* Fields and captions of the Input Validation page. */
    tkui_widget *validation_form, *validation_fields[3], *validation_errors[3];
    tkui_widget *validation_submit, *validation_status;
    /* Borrowing links allow you to change the grid weights and the accessibility of the general form. */
    tkui_widget *layout_grid, *layout_form, *layout_cells[4];
    tkui_widget *layout_weight_header;
    tkui_widget *layout_weights, *layout_disable, *layout_read, *layout_status;
    /* Nested separators and fields belong to the window and are preserved when the inspector is hidden. */
    tkui_widget *splitter_workspace, *splitter_details, *splitter_editor, *splitter_disabled;
    tkui_widget *splitter_reset, *splitter_read, *splitter_hide, *splitter_disable,
        *splitter_status;
    /* The font selection only updates the sample after confirmation of the system dialog. */
    tkui_widget *font_dialog_button, *font_dialog_preview, *font_dialog_details;
    tkui_widget *font_dialog_status;
    tkui_font_dialog_options_utf8 font_dialog_options;
    tkui_widget *priority_buttons[DEMO_PRIORITY_COUNT];
    tkui_widget *preset_buttons[TKUI_THEME_PRESET_COUNT];
    tkui_widget *mode_buttons[TKUI_THEME_MODE_DARK + 1];
    tkui_theme_preset preset;
    tkui_theme_mode mode;
    demo_appearance appearances[DEMO_APPEARANCE_CAPACITY];
    /* Scalar state and string buffers are assembled together without alignment gaps. */
    int list_serial;
    int list_source_first, list_source_stride, list_source_descending;
    unsigned list_source_revision, list_source_text_calls;
    tkui_list_view_item_id list_source_patched[3];
    /* Up to four UTF-8 bytes per previous unit; the limit of revisions remains in UTF-16 units. */
    char list_source_text[4 * 128];
    /* Committed changes belong to the model; the ID and the million-row order are unchanged. */
    tkui_list_view_item_id list_source_edit_ids[32];
    int list_source_edit_columns[32], list_source_edit_count;
    char list_source_edit_texts[32][4 * 97];
    int tree_archive, tree_serial;
    int scroll_tree_last;
    int button_counter, button_format, button_list_style;
    unsigned slider_drag_starts, slider_drag_deltas, slider_drag_completions;
    int slider_drag_cancelled;
    int toggle_changes;
    int number_changes;
    int choice_changes;
    int validation_finishes;
    int layout_weighted;
    int appearance_count;
    int custom_theme;
    tkui_status operation_status;
} demo_view;

/**
 * @brief Loads only the selected palette and mode; invalid data is ignored.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_load_settings(demo_view *view)
{
    char *path;
    /* The blue accent is used on the first run; the saved selection has priority. */
    view->preset = TKUI_THEME_BLUE;
    view->mode = TKUI_THEME_MODE_SYSTEM;
    if (!demo_settings_enabled())
    {
        return;
    }
    path = demo_settings_path();
    if (path)
    {
        /* An incomplete or foreign file retains both values by default. */
        (void)demo_settings_read(path, &view->preset, &view->mode);
        tkui_free(path);
    }
}

/**
 * @brief Saves the palette and mode to a shared file storage without the form contents.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_save_settings(const demo_view *view)
{
    char *path;
    if (!demo_settings_enabled())
    {
        return;
    }
    path = demo_settings_path();
    if (path)
    {
        /* Failure to save optional settings does not prevent you from closing the demo. */
        (void)demo_settings_write(path, view->preset, view->mode);
        tkui_free(path);
    }
}

/**
 * @brief Saves the first error when creating or designing an item.
 * @param view Non-null, caller-owned state of the demo window.
 * @param result The API result or dialog exit code stored for demonstration.
 * @return No return value.
 */
static void demo_remember_status(demo_view *view, tkui_status result)
{
    /* Successful subsequent configurations should not hide the reason for the incomplete page assembly. */
    if (view->operation_status == TKUI_OK)
    {
        view->operation_status = result;
    }
}

/**
 * @brief Tests the demo rules of a single-line cell name or value.
 * @param text Borrowed UTF-8 with null completion; NULL is considered an error.
 * @return 1 for text up to 96 UTF-16 units with non-space character, otherwise 0.
 */
static int demo_list_edit_text_valid(const char *text)
{
    size_t length = 0;
    int has_value = 0;

    if (!demo_utf8_text_fits(text, 96))
    {
        return 0;
    }
    while (text[length])
    {
        if (text[length] == '\r' || text[length] == '\n')
        {
            return 0;
        }
        if (text[length] != ' ' && text[length] != '\t')
        {
            has_value = 1;
        }
        ++length;
    }
    return has_value;
}

/**
 * @brief Sets the size and indentation, saving the result.
 * @param view Non-null, caller-owned state of the demo window.
 * @param widget A tested or customizable component; let NULL to pass a creation error,
 *     ownership remains with the application.
 * @param width Width in logical units 96 DPI or the special value layout.
 * @param height The height in logical units 96 DPI or the special value layout.
 * @param padding Internal indentation in logical units is 96 DPI.
 * @param gap The distance between the child components in LUNs is 96 DPI.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_layout(
    demo_view *view, tkui_widget *widget, int width, int height, int padding, int gap)
{
    tkui_layout layout;
    if (!widget)
    {
        /* Keep the real reason for the factory failure, including wrong parent and UNSUPPORTED. */
        tkui_status status = tkui_app_last_status(view->app);
        demo_remember_status(view, status == TKUI_OK ? TKUI_ERROR_MEMORY : status);
        return NULL;
    }
    layout = tkui_get_layout(widget);
    layout.width = width;
    layout.height = height;
    layout.padding = padding;
    layout.gap = gap;
    layout.grow = 0;
    demo_remember_status(view, tkui_set_layout(widget, &layout));
    return widget;
}

/**
 * @brief Creates a record of the specified size directly via the UTF-8 API.
 * @param view Borrowed window state; not NULL, retains first error.
 * @param parent Borrowed live container; not NULL, owns the result.
 * @param text Copyable strict UTF-8 with zero; not NULL.
 * @param width The width in DIP or the special value layout.
 * @param height Height in DIP or a special value layout.
 * @return Borrowed component or NULL with error in view; ownership is not passed.
 */
static tkui_widget *demo_label_utf8(
    demo_view *view, tkui_widget *parent, const char *text, int width, int height)
{
    return demo_layout(view, tkui_label_utf8(parent, text), width, height, 0, 0);
}

/**
 * @brief Creates an UTF-8 tag, preserving indentations and smoothed component geometry.
 * @param view Borrowed window state; not NULL, retains first error.
 * @param parent Borrowed container; not NULL, owns the result.
 * @param text Copyable strict UTF-8 with zero; not NULL.
 * @param width The width in DIP or the special value layout.
 * @param height Height in DIP or a special value layout.
 * @return Borrowed tag or NULL with the factory default error in the view.
 */
static tkui_widget *demo_badge_utf8(
    demo_view *view, tkui_widget *parent, const char *text, int width, int height)
{
    tkui_widget *badge = tkui_badge_utf8(parent, text);
    if (!badge)
    {
        return demo_layout(view, NULL, width, height, 0, 0);
    }
    return demo_layout(view, badge, width, height, tkui_get_layout(badge).padding, 0);
}

/**
 * @brief Creates a circular indicator and sets the thickness of the border.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param value The value used by the operation or action of the component being tested.
 * @param mode The mode of operation of the component or theme as specified by the corresponding enumeration.
 * @param diameter The indicator diameter in logical units is 96 DPI.
 * @param stroke_width The ring thickness in logical units is 96 DPI.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_spinner(demo_view *view,
                                 tkui_widget *parent,
                                 int value,
                                 tkui_progress_mode mode,
                                 int diameter,
                                 int stroke_width)
{
    tkui_widget *spinner;
    spinner = mode == TKUI_PROGRESS_INDETERMINATE ? tkui_spinner(parent)
                                                  : tkui_progress_spinner(parent, value);
    demo_remember_status(view, tkui_progress_spinner_set_stroke_width(spinner, stroke_width));
    return demo_layout(view, spinner, diameter, diameter, 0, 0);
}

/**
 * @brief Creates a button of specified width with an immediate UTF-8 caption.
 * @param view Borrowed window state; not NULL, retains first error.
 * @param parent Borrowed container; not NULL, owns the result.
 * @param text Copyable strict UTF-8 with zero; not NULL.
 * @param width The width in DIP or the special value layout.
 * @return Borrowed button with height 38 DIP or NULL with error in view.
 */
static tkui_widget *demo_button_utf8(demo_view *view,
                                     tkui_widget *parent,
                                     const char *text,
                                     int width)
{
    return demo_layout(view, tkui_button_utf8(parent, text), width, 38, 0, 0);
}

/**
 * @brief Registers the color of the item to be updated with the theme.
 * @param view Non-null, caller-owned state of the demo window.
 * @param widget A tested or customizable component; let NULL to pass a creation error,
 *     ownership remains with the application.
 * @param role The semantic role of the component layout in the demo theme.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_appearance_add(demo_view *view, tkui_widget *widget, demo_role role)
{
    if (!widget || view->appearance_count >= DEMO_APPEARANCE_CAPACITY)
    {
        demo_remember_status(view, TKUI_ERROR_MEMORY);
        return widget;
    }
    view->appearances[view->appearance_count].widget = widget;
    view->appearances[view->appearance_count].role = role;
    ++view->appearance_count;
    return widget;
}

/**
 * @brief Mix two colors at a specified ratio between 0 and 255.
 * @param base The base color in RGB format.
 * @param accent The accent color in RGB format.
 * @param amount The weight of the accent color from 0 to 255; 0 gives base, 255 gives accent.
 * @return An RGB color obtained by mixing the primary and accent colors.
 */
static tkui_color demo_blend(tkui_color base, tkui_color accent, unsigned amount)
{
    tkui_color result = 0;
    int shift;
    for (shift = 0; shift <= 16; shift += 8)
    {
        unsigned base_channel = (base >> shift) & 255;
        unsigned accent_channel = (accent >> shift) & 255;
        unsigned channel = (base_channel * (255 - amount) + accent_channel * amount) / 255;
        result |= (tkui_color)channel << shift;
    }
    return result;
}

/**
 * @brief Sets the selected segment with a raised neutral surface.
 * @param view Non-null, caller-owned state of the demo window.
 * @param widget The component to be tested or customised; not NULL, ownership remains with the application.
 * @param theme The theme's palette and metrics; not NULL, used without ownership transfer.
 * @param selected A non-zero value selects the current palette or mode.
 * @param high_contrast A non-zero value applies the system high-contrast palette.
 * @return No return value.
 */
static void demo_segment_button(demo_view *view,
                                tkui_widget *widget,
                                const tkui_theme_utf8 *theme,
                                int selected,
                                int high_contrast)
{
    tkui_style_utf8 style;
    tkui_color group_background = demo_blend(theme->background, theme->border, 48);

    memset(&style, 0, sizeof(style));
    style.override_mask =
        TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.background = selected ? theme->surface_raised : group_background;
    style.text = theme->text;
    style.border = selected ? demo_blend(style.background, theme->border, 128) : group_background;
    style.radius = 7;
    if (selected)
    {
        /* The drawing retains the segment difference even with close surface colors. */
        style.override_mask |= TKUI_STYLE_FONT_WEIGHT;
        style.font_weight = 600;
    }
    demo_remember_status(
        view,
        tkui_button_set_variant(
            widget, selected && high_contrast ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
}

/**
 * @brief Reads high contrast common platform adapter, without its own Win32 request.
 * @return Non-zero value when high contrast is enabled; default 0 if disabled.
 */
static int demo_high_contrast(void)
{
    tkui_system_preferences preferences;
    tkui_system_preferences_init(&preferences);
#ifdef _WIN32
    tkui_windows_preferences_read(&preferences);
#else
    (void)tkui_sdl_preferences_read(&preferences);
#endif
    return preferences.high_contrast;
}

/**
 * @brief Apply a palette and a general system policy to cards and state samples.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_refresh(demo_view *view)
{
    tkui_theme_utf8 theme = tkui_app_theme_utf8(view->app);
    tkui_theme_utf8 dark_theme;
    tkui_status update_result = tkui_window_begin_update(view->window);
    int dark, high_contrast, index;
    demo_remember_status(view, update_result);
    if (update_result != TKUI_OK)
    {
        return;
    }
    high_contrast = demo_high_contrast();
    demo_remember_status(
        view, tkui_theme_from_preset_utf8(&dark_theme, view->preset, TKUI_THEME_MODE_DARK));
    dark = view->custom_theme ? tkui_color_contrast(theme.background, 0xFFFFFF) >
                                    tkui_color_contrast(theme.background, 0x000000)
                              : theme.background == dark_theme.background;
    for (index = 0; index < view->appearance_count; ++index)
    {
        demo_appearance *appearance = &view->appearances[index];
        tkui_style_utf8 style;
        memset(&style, 0, sizeof(style));
        style.override_mask =
            TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
        style.background = theme.surface;
        style.text = theme.text;
        style.border = theme.border;
        style.radius = theme.radius;
        switch (appearance->role)
        {
            case DEMO_PAGE_BACKGROUND:
                /* Groups on the page get separate surfaces on top of the window background. */
                style.override_mask = TKUI_STYLE_BACKGROUND;
                style.background = theme.background;
                break;
            case DEMO_PANEL:
                /* A thin decorative border separates the group from the general background. */
                style.border = theme.panel_border ? theme.panel_border
                                                  : demo_blend(style.background, theme.border, 144);
                style.radius = 12;
                break;
            case DEMO_RAISED_PANEL:
                style.background = theme.surface_raised;
                style.border = demo_blend(style.background, theme.border, 160);
                style.radius = 10;
                break;
            case DEMO_SECONDARY:
                style.override_mask = 0;
                demo_remember_status(
                    view, tkui_button_set_variant(appearance->widget, TKUI_BUTTON_SECONDARY));
                break;
            case DEMO_NAVIGATION:
                style.border = style.background;
                style.text = theme.muted;
                style.radius = 8;
                demo_remember_status(
                    view, tkui_button_set_variant(appearance->widget, TKUI_BUTTON_SECONDARY));
                break;
            case DEMO_SEGMENT_GROUP:
                style.background = demo_blend(theme.background, theme.border, 48);
                style.border = demo_blend(style.background, theme.border, 96);
                style.radius = 10;
                break;
            case DEMO_SELECTED:
                style.background = demo_blend(theme.surface, theme.accent, dark ? 56 : 28);
                style.border = demo_blend(style.background, theme.accent, 40);
                style.radius = 8;
                break;
            case DEMO_TAB:
                style.border = style.background;
                style.radius = 8;
                break;
            case DEMO_MUTED:
                style.override_mask = TKUI_STYLE_TEXT;
                style.text = theme.muted;
                break;
            case DEMO_TABLE_HEADER:
                style.background = demo_blend(theme.surface_raised, theme.border, 16);
                style.border = style.background;
                style.radius = 0;
                break;
            case DEMO_SUCCESS:
                style.override_mask |= TKUI_STYLE_PADDING;
                style.padding = 4;
                style.background =
                    theme.success ? theme.surface_raised : (dark ? 0x31583D : 0xDCECD4);
                style.text = theme.success ? theme.success : (dark ? 0xF1F8EE : 0x24472B);
                style.border = theme.success ? theme.border : (dark ? 0x527C5D : 0xA5C494);
                break;
            case DEMO_WARNING:
                style.override_mask |= TKUI_STYLE_PADDING;
                style.padding = 4;
                style.background = dark ? 0x6B4F18 : 0xFBE7B4;
                style.text = dark ? 0xFFF3D6 : 0x59400F;
                style.border = dark ? 0xA48231 : 0xD3AF58;
                break;
            case DEMO_ERROR:
                style.override_mask |= TKUI_STYLE_PADDING;
                style.padding = 4;
                style.background = dark ? 0x71372F : 0xF7D4CD;
                style.text = dark ? 0xFFF0EC : 0x80291D;
                style.border = dark ? 0xA65D51 : 0xD79383;
                break;
            case DEMO_INFO:
                style.override_mask |= TKUI_STYLE_PADDING;
                style.padding = 4;
                style.background = dark ? 0x344D75 : 0xDCE8FB;
                style.text = dark ? 0xEFF5FF : 0x244C85;
                style.border = dark ? 0x5777A4 : 0x9CB7DD;
                break;
            case DEMO_NEUTRAL:
                style.override_mask |= TKUI_STYLE_PADDING;
                style.padding = 4;
                style.background = theme.disabled;
                break;
            case DEMO_HOVER:
                style.background = theme.hover;
                style.text = tkui_color_contrast(theme.hover, theme.text) >
                                     tkui_color_contrast(theme.hover, theme.accent_text)
                                 ? theme.text
                                 : theme.accent_text;
                style.border = theme.accent;
                break;
            case DEMO_PRESSED:
                style.background = theme.pressed;
                style.text = tkui_color_contrast(theme.pressed, theme.text) >
                                     tkui_color_contrast(theme.pressed, theme.accent_text)
                                 ? theme.text
                                 : theme.accent_text;
                if (!high_contrast && tkui_color_contrast(style.background, style.text) < 4.5)
                {
                    style.text = tkui_color_contrast(style.background, 0) >= 4.5 ? 0 : 0xffffff;
                }
                style.border = theme.pressed;
                break;
            case DEMO_TOOLTIP:
                style.override_mask |= TKUI_STYLE_PADDING;
                style.padding = 4;
                style.background =
                    dark ? demo_blend(theme.surface, theme.background, 180) : theme.text;
                style.text = dark ? theme.text : theme.background;
                style.border = style.background;
                break;
            case DEMO_MAP:
                style.background = demo_blend(theme.surface_raised, theme.accent, 24);
                style.border = demo_blend(style.background, theme.border, 144);
                style.text = theme.accent;
                style.override_mask |= TKUI_STYLE_FONT_SIZE;
                style.font_size = 22;
                break;
            case DEMO_SPINNER:
                style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
                style.background = theme.surface;
                style.text = theme.text;
                style.border = demo_blend(theme.surface, theme.accent, 80);
                break;
            case DEMO_BACKGROUND_SWATCH:
                style.background = theme.background;
                break;
            case DEMO_SURFACE_SWATCH:
                style.background = theme.surface;
                break;
            case DEMO_BORDER_SWATCH:
                style.background = theme.border;
                break;
            case DEMO_TEXT_SWATCH:
                style.background = theme.text;
                break;
            case DEMO_ACCENT_SWATCH:
                style.background = theme.accent;
                break;
        }
        if (appearance->role >= DEMO_SUCCESS && appearance->role <= DEMO_NEUTRAL)
        {
            if (appearance->role != DEMO_SUCCESS || !theme.success)
            {
                style.background = demo_blend(theme.surface, style.background, dark ? 176 : 192);
                style.border = demo_blend(style.background, style.border, 72);
            }
            style.radius = 8;
        }
        demo_remember_status(view, tkui_set_style_utf8(appearance->widget, &style));
    }
    for (index = 0; index < TKUI_THEME_PRESET_COUNT; ++index)
    {
        demo_segment_button(view,
                            view->preset_buttons[index],
                            &theme,
                            !view->custom_theme && index == (int)view->preset,
                            high_contrast);
    }
    for (index = TKUI_THEME_MODE_SYSTEM; index <= TKUI_THEME_MODE_DARK; ++index)
    {
        demo_segment_button(view,
                            view->mode_buttons[index],
                            &theme,
                            !view->custom_theme && index == (int)view->mode,
                            high_contrast);
    }
    if (view->custom_theme)
    {
        demo_remember_status(
            view, tkui_set_text_utf8(view->theme_name, dark ? "Custom · Dark" : "Custom · Light"));
    }
    else if (view->mode == TKUI_THEME_MODE_SYSTEM)
    {
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->theme_name,
                               dark ? "Appearance · System dark" : "Appearance · System light"));
    }
    else
    {
        demo_remember_status(view,
                             tkui_set_text_utf8(view->theme_name,
                                                dark ? "Appearance · Dark" : "Appearance · Light"));
    }
    demo_remember_status(view, tkui_window_end_update(view->window));
}

/**
 * @brief Changes the default palette and mode, keeping the contents of the items.
 * @param view Non-null, caller-owned state of the demo window.
 * @param preset Built-in color theme preset.
 * @param mode The mode of operation of the component or theme as specified by the corresponding enumeration.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_apply_preset(demo_view *view,
                                     tkui_theme_preset preset,
                                     tkui_theme_mode mode)
{
    tkui_theme_preset previous_preset = view->preset;
    tkui_theme_mode previous_mode = view->mode;
    int previous_custom = view->custom_theme;
    tkui_status result;
    view->preset = preset;
    view->mode = mode;
    view->custom_theme = 0;
    result = tkui_app_set_preset(view->app, preset, mode);
    if (result == TKUI_OK)
    {
        demo_save_settings(view);
    }
    else
    {
        view->preset = previous_preset;
        view->mode = previous_mode;
        view->custom_theme = previous_custom;
    }
    return result;
}

/**
 * @brief Apply the default palette of the button in the current light or dark mode.
 * @param view Non-null, caller-owned state of the demo window.
 * @param source The event or data source; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_select_preset(demo_view *view, tkui_widget *source)
{
    int index;
    for (index = 0; index < TKUI_THEME_PRESET_COUNT; ++index)
    {
        if (source == view->preset_buttons[index])
        {
            demo_remember_status(view,
                                 demo_apply_preset(view, (tkui_theme_preset)index, view->mode));
            return;
        }
    }
}

/**
 * @brief Selects system, light or dark mode without changing the contents of the form.
 * @param view Non-null, caller-owned state of the demo window.
 * @param source The event or data source; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_select_mode(demo_view *view, tkui_widget *source)
{
    int index;
    for (index = TKUI_THEME_MODE_SYSTEM; index <= TKUI_THEME_MODE_DARK; ++index)
    {
        if (source == view->mode_buttons[index])
        {
            demo_remember_status(view,
                                 demo_apply_preset(view, view->preset, (tkui_theme_mode)index));
            return;
        }
    }
}

/**
 * @brief Specifies the font size of the label.
 * @param view Non-null, caller-owned state of the demo window.
 * @param widget The component to be tested or customised; not NULL, ownership remains with the application.
 * @param size The font size in logical units is 96 DPI; 0 preserves the theme size.
 * @return No return value.
 */
static void demo_font(demo_view *view, tkui_widget *widget, int size)
{
    tkui_style_utf8 style;
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE;
    style.font_size = size;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
}

/**
 * @brief Adds a bold heading, while preserving the font family and color of the active theme.
 * @param view Borrowed window state, not NULL; saves first error.
 * @param parent A live container, not NULL; owns the label being created.
 * @param text The header to be copied is in UTF-8 with a null ending, not NULL.
 * @param size Positive font size in logical units is 96 DPI.
 * @param height Positive row height in the same units.
 * @return Returns nothing; creates a header with the full available width.
 */
static void demo_heading_utf8(
    demo_view *view, tkui_widget *parent, const char *text, int size, int height)
{
    tkui_style_utf8 style;
    tkui_widget *label = demo_label_utf8(view, parent, text, TKUI_FILL, height);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_WEIGHT;
    style.font_size = size;
    style.font_weight = 600;
    demo_remember_status(view, tkui_set_style_utf8(label, &style));
}

/**
 * @brief Creates a group with UTF-8 caption over the contents.
 * @param view Borrowed window state; not NULL, retains first error.
 * @param parent Borrowed live container; not NULL, owns the result.
 * @param title A copyable strict UTF-8 header with zero; not NULL.
 * @param width The width in DIP or the special value layout.
 * @return Borrowed container or NULL with error in view.
 */
static tkui_widget *demo_field_utf8(demo_view *view,
                                    tkui_widget *parent,
                                    const char *title,
                                    int width)
{
    tkui_widget *field = demo_layout(view, tkui_column_layout(parent), width, TKUI_AUTO, 0, 6);
    demo_label_utf8(view, field, title, TKUI_FILL, 20);
    return field;
}

/**
 * @brief Updates the completion indicator and percentage caption.
 * @param view Non-null, caller-owned state of the demo window.
 * @param value The value used by the operation or action of the component being tested.
 * @return No return value.
 */
static void demo_progress(demo_view *view, int value)
{
    char text[4 * 5] = { 0 };
    int length = 0;
    if (value >= 100)
    {
        text[length++] = '1';
    }
    if (value >= 10)
    {
        text[length++] = (char)('0' + (value / 10) % 10);
    }
    text[length++] = (char)('0' + value % 10);
    text[length++] = '%';
    text[length] = '\0';
    tkui_set_value(view->progress, value);
    tkui_set_value(view->progress_spinner, value);
    demo_remember_status(view, tkui_set_text_utf8(view->percent, text));
}

/**
 * @brief Shows the priority selected in the radio group.
 * @param view Non-null, caller-owned state of the demo window.
 * @param source The event or data source; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_select_priority(demo_view *view, tkui_widget *source)
{
    static const char *messages[DEMO_PRIORITY_COUNT] = { "Priority: normal.", "Priority: high." };
    int index;

    for (index = 0; index < DEMO_PRIORITY_COUNT; ++index)
    {
        if (source == view->priority_buttons[index])
        {
            demo_remember_status(view, tkui_set_text_utf8(view->status_label, messages[index]));
            return;
        }
    }
}

/**
 * @brief Displays the selected type of unit in the status bar.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_select_unit_type(demo_view *view)
{
    char text[4 * 64] = { 0 };
    char message[4 * 96] = { 0 };

    if (!tkui_get_text_utf8(view->unit_type, text, sizeof(text) / sizeof(text[0])))
    {
        return;
    }

    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Unit type: %s.",
                     text[0] ? text : "not selected");
    demo_remember_status(view, tkui_set_text_utf8(view->status_label, message));
}

#include "demo_tree_view.h"
#include "demo_list_view.h"
#include "demo_list_source_view.h"
#include "demo_scroll_view.h"
#include "demo_calendar_view.h"
#include "demo_date_time_view.h"
#include "demo_button_view.h"
#include "demo_toolbar_view.h"
#include "demo_combo_view.h"
#include "demo_slider_view.h"
#include "../shared/demo_chart_data.h"

/**
 * @brief Shows guides and range bands on a mixed chart, a stack and an area series with a gap.
 * @param view Borrowed gallery state recording the first error.
 * @param page Borrowed chart page owned by the gallery.
 * @return Nothing.
 */
static void demo_build_chart_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *chart;
    demo_label_utf8(view,
                    page,
                    "Hover to inspect. Click to pin. Ctrl + wheel zooms, Shift + wheel pans.",
                    TKUI_FILL,
                    26);
    demo_heading_utf8(view, page, "Monthly orders", 22, 32);
    chart =
        demo_layout(view,
                    tkui_chart_utf8(page, "Monthly orders with bands from 20 to 30 and 40 to 55"),
                    TKUI_FILL,
                    238,
                    0,
                    0);
    demo_remember_status(
        view,
        tkui_chart_set_data(chart, demo_chart_months, DEMO_CHART_MONTHS, demo_chart_volume, 3));
    demo_remember_status(view, tkui_chart_set_axis_highlight(chart, TKUI_CHART_HIGHLIGHT_BAND));
    demo_remember_status(view, tkui_chart_set_reference_line(chart, 40, "Benchmark"));
    demo_remember_status(view, tkui_chart_set_reference_bands(chart, demo_chart_volume_bands, 2));
    demo_heading_utf8(view, page, "Change by region", 20, 28);
    chart = demo_layout(view,
                        tkui_chart_utf8(page, "Stacked change by region. March has no data."),
                        TKUI_FILL,
                        178,
                        0,
                        0);
    demo_remember_status(view,
                         tkui_chart_set_data_with_stacks(chart,
                                                         demo_chart_months,
                                                         DEMO_CHART_MONTHS,
                                                         demo_chart_balance,
                                                         2,
                                                         demo_chart_balance_stacks));
    demo_heading_utf8(view, page, "North trend", 20, 28);
    chart = demo_layout(view,
                        tkui_chart_utf8(page, "North trend filled to zero. March has no data."),
                        TKUI_FILL,
                        164,
                        0,
                        0);
    demo_remember_status(
        view,
        tkui_chart_set_data(
            chart, demo_chart_months, DEMO_CHART_MONTHS, demo_chart_north_trend, 1));
}

#include "demo_toggle_view.h"
#include "demo_number_view.h"
#include "demo_menu_view.h"
#include "demo_breadcrumb_view.h"
#include "demo_choice_view.h"
#include "demo_validation_view.h"
#include "demo_layout_view.h"
#include "demo_splitter_view.h"
#include "demo_data_drag_view.h"
#include "demo_code_view.h"
#include "demo_sprite_view.h"

/**
 * @brief Creates the C99 theme picker and component pages in the given window.
 * @param view Non-null, caller-owned state of the demo window.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @param window Script window; active object, ownership is not transferred.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_build(demo_view *view, tkui_app *app, tkui_window *window)
{
    static const char *states[] = { "Default", "Hover", "Focus", "Pressed", "Disabled" };
    static const char *palette[] = { "Background", "Surface", "Border", "Text", "Accent" };
    static const demo_role badges[] = {
        DEMO_SUCCESS, DEMO_WARNING, DEMO_ERROR, DEMO_INFO, DEMO_NEUTRAL
    };
    static const char *badge_text[] = { "Success", "Warning", "Error", "Info", "Neutral" };
    static const char *page_names[DEMO_PAGE_COUNT] = {
        "Overview",         "Input & values",  "Layout & style",
        "Events & windows", "Pictures",        "Dialogs",
        "Rating",           "TreeView",        "ListView",
        "Smooth scrolling", "Calendar",        "Date & time",
        "Buttons",          "Combo & ListBox", "Sliders",
        "Toggles",          "NumberBox",       "Menus",
        "BreadcrumbBar",    "Choices",         "Validation & fonts",
        "Layouts",          "Splitter",        "ListView source",
        "Toolbar",          "Drag & drop",     "Code editor",
        "Charts",           "Sprite theme",
    };
    tkui_widget *root, *header, *branding, *presets, *appearance;
    tkui_widget *page;
    tkui_widget *components, *activity, *row, *field;
    tkui_widget *badge_row, *state_panel, *state_row, *palette_panel, *palette_row, *widget;
    tkui_status update_result;
    int index;
    memset(view, 0, sizeof(*view));
    view->app = app;
    view->window = window;
    update_result = tkui_window_begin_update(window);
    demo_remember_status(view, update_result);
    if (update_result != TKUI_OK)
    {
        return view->operation_status;
    }
    demo_load_settings(view);
    demo_remember_status(view, tkui_app_set_preset(app, view->preset, view->mode));
    root = demo_layout(view, tkui_window_root(window), TKUI_FILL, TKUI_FILL, 20, 12);
    header = demo_layout(view, tkui_row_layout(root), TKUI_FILL, 84, 0, 18);
    branding = demo_layout(view, tkui_column_layout(header), TKUI_FILL, TKUI_FILL, 0, 4);
    demo_heading_utf8(view, branding, "Component gallery", 30, 42);
    /* Segments divide the remaining width when the user shrinks the window. */
    presets = demo_appearance_add(view,
                                  demo_layout(view, tkui_row_layout(branding), TKUI_FILL, 38, 3, 2),
                                  DEMO_SEGMENT_GROUP);
    for (index = 0; index < TKUI_THEME_PRESET_COUNT; ++index)
    {
        view->preset_buttons[index] = demo_layout(
            view,
            tkui_button_utf8(presets, tkui_theme_preset_name_utf8((tkui_theme_preset)index)),
            index == TKUI_THEME_NEUMORPHIC ? 112 : TKUI_FILL,
            32,
            0,
            0);
    }
    appearance = demo_layout(view, tkui_column_layout(header), 190, TKUI_FILL, 0, 4);
    view->theme_name =
        demo_appearance_add(view, demo_label_utf8(view, appearance, "", TKUI_FILL, 42), DEMO_MUTED);
    row = demo_appearance_add(view,
                              demo_layout(view, tkui_row_layout(appearance), TKUI_FILL, 38, 3, 2),
                              DEMO_SEGMENT_GROUP);
    view->mode_buttons[TKUI_THEME_MODE_SYSTEM] =
        demo_layout(view, tkui_button_utf8(row, "System"), 68, 32, 0, 0);
    view->mode_buttons[TKUI_THEME_MODE_LIGHT] =
        demo_layout(view, tkui_button_utf8(row, "Light"), 56, 32, 0, 0);
    view->mode_buttons[TKUI_THEME_MODE_DARK] =
        demo_layout(view, tkui_button_utf8(row, "Dark"), 56, 32, 0, 0);

    view->pages_parent = demo_layout(view, tkui_tab_view(root), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->pages_parent, "Component pages"));
    demo_remember_status(
        view, tkui_tab_view_set_tab_width_mode(view->pages_parent, TKUI_TAB_WIDTH_SIZE_TO_CONTENT));
    demo_remember_status(view, tkui_tab_view_set_add_button_visible(view->pages_parent, 0));
    demo_remember_status(view, tkui_tab_view_set_can_reorder(view->pages_parent, 0));
    for (index = 0; index < DEMO_PAGE_COUNT; ++index)
    {
        view->page_items[index] =
            tkui_tab_view_add_item_utf8(view->pages_parent, page_names[index]);
        demo_remember_status(view, tkui_tab_view_item_set_closable(view->page_items[index], 0));
    }
    page = demo_appearance_add(
        view,
        demo_layout(view, tkui_scroll_view(view->page_items[0]), TKUI_FILL, TKUI_FILL, 10, 12),
        DEMO_PAGE_BACKGROUND);
    view->pages[0] = page;
    components = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 14, 8), DEMO_PANEL);
    demo_heading_utf8(view, components, "Controls", 18, 26);
    row = demo_layout(view, tkui_row_layout(components), TKUI_FILL, TKUI_AUTO, 0, 14);
    field = demo_field_utf8(view, row, "Buttons", TKUI_FILL);
    widget = demo_layout(view, tkui_row_layout(field), TKUI_FILL, 38, 0, 8);
    view->apply = demo_button_utf8(view, widget, "Primary", 96);
    view->reset =
        demo_appearance_add(view, demo_button_utf8(view, widget, "Secondary", 104), DEMO_SECONDARY);
    demo_remember_status(
        view, tkui_set_tooltip_utf8(view->apply, "Show the unit callsign in the status line."));
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(view->reset, "Restore the default unit settings."));
    tkui_set_enabled(demo_button_utf8(view, widget, "Disabled", 96), 0);
    field = demo_field_utf8(view, row, "Input", 216);
    view->input = demo_layout(view, tkui_edit_line_utf8(field, "Alpha-1"), TKUI_FILL, 36, 0, 0);
    demo_remember_status(view, tkui_edit_line_set_placeholder_utf8(view->input, "Unit callsign"));
    demo_remember_status(view, tkui_edit_line_set_max_length(view->input, 64));
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(view->input,
                                               "Enter a unit callsign.\n"
                                               "Use Primary to show it in the status line."));
    field = demo_field_utf8(view, row, "Empty", 170);
    widget = demo_layout(view, tkui_edit_line_utf8(field, ""), TKUI_FILL, 36, 0, 0);
    demo_remember_status(view, tkui_edit_line_set_placeholder_utf8(widget, "Search units"));
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(widget, "Type text in this empty input field."));
    row = demo_layout(view, tkui_row_layout(components), TKUI_FILL, TKUI_AUTO, 0, 18);
    field = demo_field_utf8(view, row, "Selection", 282);
    widget = demo_layout(view, tkui_row_layout(field), TKUI_FILL, 30, 0, 10);
    view->editable = demo_layout(view, tkui_checkbox_utf8(widget, "Checked"), 122, TKUI_FILL, 0, 0);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->editable,
                              "Allow editing the unit callsign, type and progress."));
    tkui_set_checked(view->editable, 1);
    demo_layout(view, tkui_checkbox_utf8(widget, "Unchecked"), 130, TKUI_FILL, 0, 0);
    field = demo_field_utf8(view, row, "Priority", TKUI_FILL);
    widget = demo_layout(view, tkui_row_layout(field), TKUI_FILL, 30, 0, 10);
    view->priority_buttons[0] =
        demo_layout(view, tkui_radio_button_utf8(widget, "Normal"), 104, TKUI_FILL, 0, 0);
    view->priority_buttons[1] =
        demo_layout(view, tkui_radio_button_utf8(widget, "High"), 90, TKUI_FILL, 0, 0);
    tkui_set_checked(view->priority_buttons[0], 1);
    demo_remember_status(
        view, tkui_set_tooltip_utf8(view->priority_buttons[0], "Use normal deployment priority."));
    demo_remember_status(
        view, tkui_set_tooltip_utf8(view->priority_buttons[1], "Use high deployment priority."));
    field = demo_field_utf8(view, row, "Tooltip", 268);
    widget = demo_appearance_add(
        view,
        demo_label_utf8(view, field, "Unit is ready for deployment.", TKUI_FILL, 28),
        DEMO_TOOLTIP);
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(widget,
                                               "Unit is ready for deployment.\n"
                                               "Hover over components to see their tooltips."));
    row = demo_layout(view, tkui_row_layout(components), TKUI_FILL, 38, 0, 12);
    demo_label_utf8(view, row, "ComboBox", 80, TKUI_FILL);
    view->unit_type = demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_combo_box_add_item_utf8(view->unit_type, "Infantry", NULL));
    demo_remember_status(view, tkui_combo_box_add_item_utf8(view->unit_type, "Recon", NULL));
    demo_remember_status(view, tkui_combo_box_add_item_utf8(view->unit_type, "Support", NULL));
    demo_remember_status(view, tkui_combo_box_add_item_utf8(view->unit_type, "Logistics", NULL));
    demo_remember_status(view,
                         tkui_combo_box_set_placeholder_utf8(view->unit_type, "Choose unit type"));
    demo_remember_status(view, tkui_combo_box_set_max_visible_items(view->unit_type, 3));
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(view->unit_type,
                                               "Choose a unit type.\n"
                                               "Alt+Down or F4 opens the list; Escape cancels."));
    demo_label_utf8(view, row, "Disabled", 64, TKUI_FILL);
    widget = demo_layout(view, tkui_combo_box(row), 180, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_combo_box_add_item_utf8(widget, "Unavailable", NULL));
    tkui_set_enabled(widget, 0);
    activity = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 14, 8), DEMO_PANEL);
    demo_heading_utf8(view, activity, "Progress", 18, 26);
    row = demo_layout(view, tkui_row_layout(activity), TKUI_FILL, 34, 0, 18);
    field = demo_layout(view, tkui_row_layout(row), TKUI_FILL, TKUI_FILL, 0, 10);
    demo_label_utf8(view, field, "Slider", 44, TKUI_FILL);
    view->slider =
        demo_layout(view, tkui_slider(field, DEMO_INITIAL_VALUE), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_set_range(view->slider, 0, 100));
    demo_remember_status(view, tkui_slider_set_steps(view->slider, 5, 20));
    demo_remember_status(view,
                         tkui_slider_set_tick_placement(view->slider, TKUI_SLIDER_TICKS_AFTER));
    demo_remember_status(view, tkui_slider_set_tick_interval(view->slider, 10));
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(view->slider,
                                               "Adjust deployment progress from 0 to 100.\n"
                                               "Arrow keys: 5. Page keys: 20."));
    field = demo_layout(view, tkui_row_layout(row), TKUI_FILL, TKUI_FILL, 0, 10);
    demo_label_utf8(view, field, "ProgressBar", 94, TKUI_FILL);
    view->progress =
        demo_layout(view, tkui_progress_bar(field, DEMO_INITIAL_VALUE), TKUI_FILL, 18, 0, 0);
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(view->progress, "Current deployment progress."));
    view->percent = demo_label_utf8(view, field, "60%", 36, TKUI_FILL);

    row = demo_layout(view, tkui_row_layout(activity), TKUI_FILL, 44, 0, 18);
    field = demo_layout(view, tkui_row_layout(row), TKUI_FILL, TKUI_FILL, 0, 8);
    demo_label_utf8(view, field, "ProgressSpinner", 124, TKUI_FILL);
    view->progress_spinner =
        demo_spinner(view, field, DEMO_INITIAL_VALUE, TKUI_PROGRESS_DETERMINATE, 40, 0);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->progress_spinner,
                              "Determinate circular progress.\n"
                              "Uses the same 0..100 value as the slider and ProgressBar."));
    field = demo_layout(view, tkui_row_layout(row), TKUI_FILL, TKUI_FILL, 0, 8);
    demo_label_utf8(view, field, "Busy", 36, TKUI_FILL);
    widget = demo_spinner(view, field, 0, TKUI_PROGRESS_INDETERMINATE, 40, 0);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(widget,
                              "Indeterminate activity; the total work is unknown.\n"
                              "Animation pauses while hidden, disabled or disallowed by Windows."));
    field = demo_layout(view, tkui_row_layout(row), TKUI_FILL, TKUI_FILL, 0, 8);
    demo_label_utf8(view, field, "Custom 24", 76, TKUI_FILL);
    widget = demo_appearance_add(
        view, demo_spinner(view, field, 75, TKUI_PROGRESS_DETERMINATE, 24, 2), DEMO_SPINNER);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(widget,
                              "Compact 24 DIP indicator with a 2 DIP stroke.\n"
                              "Its surface, arc and track use an explicit style."));
    field = demo_layout(view, tkui_row_layout(row), TKUI_FILL, TKUI_FILL, 0, 8);
    demo_label_utf8(view, field, "Disabled", 64, TKUI_FILL);
    widget = demo_spinner(view, field, 0, TKUI_PROGRESS_INDETERMINATE, 40, 0);
    tkui_set_enabled(widget, 0);

    badge_row = demo_appearance_add(
        view, demo_layout(view, tkui_row_layout(page), TKUI_FILL, 50, 12, 10), DEMO_PANEL);
    demo_label_utf8(view, badge_row, "Badges", 62, TKUI_FILL);
    for (index = 0; index < 5; ++index)
    {
        widget = demo_appearance_add(
            view,
            demo_badge_utf8(view, badge_row, badge_text[index], TKUI_FILL, TKUI_FILL),
            badges[index]);
        if (index == 0)
        {
            demo_remember_status(view, tkui_set_text_align(widget, TKUI_TEXT_LEFT));
            demo_remember_status(view, tkui_set_tooltip_utf8(widget, "Badge text aligned left."));
        }
        else if (index == 2)
        {
            demo_remember_status(view, tkui_set_text_align(widget, TKUI_TEXT_RIGHT));
            demo_remember_status(view, tkui_set_tooltip_utf8(widget, "Badge text aligned right."));
        }
        else
        {
            demo_remember_status(view,
                                 tkui_set_tooltip_utf8(widget, "Badge text centered by default."));
        }
    }
    demo_badge_utf8(view, badge_row, "Default", TKUI_FILL, TKUI_FILL);
    tkui_set_enabled(demo_badge_utf8(view, badge_row, "Disabled", TKUI_FILL, TKUI_FILL), 0);
    /* Autoheight holds the header, captions and the full row of buttons with both indentations. */
    state_panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 12, 6), DEMO_PANEL);
    demo_heading_utf8(view, state_panel, "Control states", 16, 22);
    state_row = demo_layout(view, tkui_row_layout(state_panel), TKUI_FILL, TKUI_AUTO, 0, 12);
    for (index = 0; index < 5; ++index)
    {
        field = demo_layout(view, tkui_column_layout(state_row), TKUI_FILL, TKUI_AUTO, 0, 2);
        demo_label_utf8(view, field, states[index], TKUI_FILL, 18);
        widget = demo_layout(view,
                             tkui_button_utf8(field, index == 2 ? "Tab to focus" : "Button"),
                             TKUI_FILL,
                             36,
                             0,
                             0);
        if (index == 1 || index == 3)
        {
            demo_appearance_add(view, widget, index == 1 ? DEMO_HOVER : DEMO_PRESSED);
        }
        if (index == 4)
        {
            tkui_set_enabled(widget, 0);
        }
    }
    palette_panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 70, 12, 6), DEMO_PANEL);
    demo_heading_utf8(view, palette_panel, "Color palette", 16, 22);
    palette_row = demo_layout(view, tkui_row_layout(palette_panel), TKUI_FILL, TKUI_FILL, 0, 10);
    for (index = 0; index < 5; ++index)
    {
        field = demo_layout(view, tkui_row_layout(palette_row), TKUI_FILL, TKUI_FILL, 0, 8);
        demo_appearance_add(view,
                            demo_label_utf8(view, field, "", 32, TKUI_FILL),
                            (demo_role)(DEMO_BACKGROUND_SWATCH + index));
        demo_label_utf8(view, field, palette[index], TKUI_FILL, TKUI_FILL);
    }
    view->status_label = demo_appearance_add(
        view,
        demo_label_utf8(
            view, root, "Choose System, Light or Dark. Tab navigates the controls.", TKUI_FILL, 22),
        DEMO_MUTED);
    view->pages[DEMO_TREE_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_TREE_PAGE]), TKUI_FILL, TKUI_FILL, 0, 6);
    view->pages[DEMO_LIST_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_LIST_PAGE]), TKUI_FILL, TKUI_FILL, 0, 6);
    view->pages[DEMO_SCROLL_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_SCROLL_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_CALENDAR_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_CALENDAR_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_DATE_TIME_PAGE] =
        demo_layout(view,
                    tkui_column_layout(view->page_items[DEMO_DATE_TIME_PAGE]),
                    TKUI_FILL,
                    TKUI_FILL,
                    0,
                    8);
    view->pages[DEMO_BUTTON_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_BUTTON_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_COMBO_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_COMBO_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_SLIDER_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_SLIDER_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_TOGGLE_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_TOGGLE_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_NUMBER_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_NUMBER_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_MENU_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_MENU_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_BREADCRUMB_PAGE] =
        demo_layout(view,
                    tkui_column_layout(view->page_items[DEMO_BREADCRUMB_PAGE]),
                    TKUI_FILL,
                    TKUI_FILL,
                    0,
                    8);
    view->pages[DEMO_CHOICE_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_CHOICE_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_VALIDATION_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_VALIDATION_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_LAYOUT_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_LAYOUT_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_SPLITTER_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_SPLITTER_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_LIST_SOURCE_PAGE] =
        demo_layout(view,
                    tkui_column_layout(view->page_items[DEMO_LIST_SOURCE_PAGE]),
                    TKUI_FILL,
                    TKUI_FILL,
                    0,
                    8);
    /* The page scrolls to keep the sample commands available in the compact window. */
    view->pages[DEMO_TOOLBAR_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_TOOLBAR_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_DATA_DRAG_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_DATA_DRAG_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_CODE_PAGE] = demo_layout(
        view, tkui_column_layout(view->page_items[DEMO_CODE_PAGE]), TKUI_FILL, TKUI_FILL, 0, 8);
    view->pages[DEMO_CHART_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_CHART_PAGE]), TKUI_FILL, TKUI_FILL, 12, 8);
    view->pages[DEMO_SPRITE_PAGE] = demo_layout(
        view, tkui_scroll_view(view->page_items[DEMO_SPRITE_PAGE]), TKUI_FILL, TKUI_FILL, 12, 8);
    /* The name of the range helps to verify intentional truncation of scroll content. */
    demo_remember_status(
        view, tkui_set_text_utf8(view->pages[DEMO_VALIDATION_PAGE], "Validation form content"));
    demo_build_tree_page(view, view->pages[DEMO_TREE_PAGE]);
    demo_build_list_page(view, view->pages[DEMO_LIST_PAGE]);
    demo_build_scroll_page(view, view->pages[DEMO_SCROLL_PAGE]);
    demo_build_calendar_page(view, view->pages[DEMO_CALENDAR_PAGE]);
    demo_build_date_time_page(view, view->pages[DEMO_DATE_TIME_PAGE]);
    demo_build_button_page(view, view->pages[DEMO_BUTTON_PAGE]);
    demo_build_combo_page(view, view->pages[DEMO_COMBO_PAGE]);
    demo_build_slider_page(view, view->pages[DEMO_SLIDER_PAGE]);
    demo_build_toggle_page(view, view->pages[DEMO_TOGGLE_PAGE]);
    demo_build_number_page(view, view->pages[DEMO_NUMBER_PAGE]);
    demo_build_menu_page(view, view->pages[DEMO_MENU_PAGE]);
    demo_build_breadcrumb_page(view, view->pages[DEMO_BREADCRUMB_PAGE]);
    demo_build_choice_page(view, view->pages[DEMO_CHOICE_PAGE]);
    demo_build_validation_page(view, view->pages[DEMO_VALIDATION_PAGE]);
    demo_build_layout_page(view, view->pages[DEMO_LAYOUT_PAGE]);
    demo_build_splitter_page(view, view->pages[DEMO_SPLITTER_PAGE]);
    demo_build_list_source_page(view, view->pages[DEMO_LIST_SOURCE_PAGE]);
    demo_build_toolbar_page(view, view->pages[DEMO_TOOLBAR_PAGE]);
    demo_build_data_drag_page(view, view->pages[DEMO_DATA_DRAG_PAGE]);
    demo_build_code_page(view, view->pages[DEMO_CODE_PAGE]);
    demo_build_chart_page(view, view->pages[DEMO_CHART_PAGE]);
    demo_build_sprite_page(view, view->pages[DEMO_SPRITE_PAGE]);
#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
    demo_code_smoke_page(view);
#endif
    demo_refresh(view);
    demo_remember_status(view, tkui_window_end_update(window));
    return view->operation_status;
}

#endif
