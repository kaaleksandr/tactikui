/** @file sdl_app_scene.h @brief General configuration of public SDL scene without own backend. */
#ifndef TACTIK_EXAMPLES_SDL_APP_SCENE_H
#define TACTIK_EXAMPLES_SDL_APP_SCENE_H
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <string.h>
#include <stdio.h>
#include <locale.h>
#include "sdl_app_icon.h"
#include "sdl_app_animation.h"

/** @brief Scene borrowings live until the window is destroyed; the application owns all components. */
typedef struct sdl_app_scene
{
    tkui_app *app;
    tkui_window *window;      /**< Borrowed owner of common dialogs of both SDL demos. */
    tkui_window *dialog;      /**< A reusable async dialog owned by app or NULL. */
    unsigned dialog_finished; /**< The number of completed shows for smoke of both demos. */
    /** @brief The color confirmed and the user palette saved. */
    tkui_color_dialog_options colors;
    /** @brief The validated UTF-8 font of the general dialog, which is kept between displays. */
    tkui_font_dialog_options_utf8 fonts;
    tkui_widget *status;
    tkui_widget *name;
    tkui_widget *progress;      /**< Borrowed band; repeat shows the percentage change. */
    tkui_widget *progress_ring; /**< A borrowed ring of the same numerical progression. */
    tkui_widget *rating;        /**< Borrowing image rating; change reflected in status. */
    tkui_widget *slider, *delayed_slider; /**< Sliders for immediate and deferred acceptance. */
    tkui_widget *list, *list_box;         /**< EXTENDED table and MULTIPLE independent list. */
    tkui_widget_id picker_ids[2];         /**< Custom date/time field IDs for smoke both demos. */
    unsigned list_activated; /**< ACTIVATE: 1/2=ListView/ListBox, 4/8=search sixth row. */
    int dark;
    unsigned repeats;
    unsigned menu_commands; /**< Number of MENU callbacks to check the real input of the demo. */
} sdl_app_scene;

/**
 * @brief Consolidates the entire migration package into a single custom status label line.
 * @param event The borrowed DROP event with the unchangeable UTF-8 packet before returning, not NULL.
 * @return String for tkui_free or NULL in case of incomplete packet, overflow or memory failure.
 */
static char *sdl_app_scene_drop_text(const tkui_event_utf8 *event)
{
    const char separator[] = " | ";
    size_t capacity = 1;
    int index;
    char *text, *output;
    if (event->drag_item_count < 1 || !event->drag_items)
    {
        return NULL;
    }
    for (index = 0; index < event->drag_item_count; ++index)
    {
        size_t length;
        if (!event->drag_items[index].text)
        {
            return NULL;
        }
        length = strlen(event->drag_items[index].text);
        if (length > SIZE_MAX - capacity)
        {
            return NULL;
        }
        capacity += length;
        if (index)
        {
            if (sizeof(separator) - 1 > SIZE_MAX - capacity)
            {
                return NULL;
            }
            capacity += sizeof(separator) - 1;
        }
    }
    text = (char *)tkui_alloc(capacity);
    if (!text)
    {
        return NULL;
    }
    output = text;
    for (index = 0; index < event->drag_item_count; ++index)
    {
        size_t length = strlen(event->drag_items[index].text);
        if (index)
        {
            memcpy(output, separator, sizeof(separator) - 1);
            output += sizeof(separator) - 1;
        }
        memcpy(output, event->drag_items[index].text, length);
        output += length;
    }
    *output = 0;
    return text;
}

/**
 * @brief Takes snapshots of strings and nodes on a state tag without changing the source models.
 * @param event Borrowed UTF-8 event before return; payload belongs to the transfer session.
 * @param context Live sdl_app_scene with status tag, not NULL; ownership is not passed.
 * @return Returns nothing; DROP is confirmed only after successful copying of text.
 */
static void sdl_app_scene_dragged(tkui_event_utf8 *event, void *context)
{
    sdl_app_scene *scene = (sdl_app_scene *)context;
    if (event->source != scene->status)
    {
        return;
    }
    if (event->type == TKUI_DATA_DRAG_ENTER || event->type == TKUI_DATA_DRAG_OVER)
    {
        event->handled = 1;
    }
    else if (event->type == TKUI_DATA_DROP)
    {
        char *text = sdl_app_scene_drop_text(event);
        if (text)
        {
            /* One setter atomically accepts the entire packet, including long UTF-8 captions. */
            event->handled = tkui_set_text_utf8(scene->status, text) == TKUI_OK;
            tkui_free(text);
        }
    }
}

/**
 * @brief Adds a compact path with literal ampersands and Unicode to both demos.
 * @param root Live layout inside the update package window, not NULL; owns the new path.
 * @return OK or factory/model/location error; partial resources release window.
 */
static tkui_status sdl_app_scene_breadcrumb(tkui_widget *root)
{
    tkui_widget *path = tkui_breadcrumb_bar(root);
    tkui_breadcrumb_item_utf8 items[] = { { "Tactik UI", NULL },
                                          { "Sources & resources", NULL },
                                          { "UI", NULL } };
    tkui_layout layout = tkui_layout_default();
    tkui_status status;
    if (!path)
    {
        return TKUI_ERROR_MEMORY;
    }
    layout.width = TKUI_FILL;
    layout.height = 30;
    status = tkui_breadcrumb_bar_set_items_utf8(path, items, 3);
    if (status == TKUI_OK)
    {
        status = tkui_set_layout(path, &layout);
    }
    return status;
}

/**
 * @brief Adds to both SDL demo pages with Unicode headers, icons and a compact Toolbar.
 * @param root A live layout inside the update package window, not NULL; owns the new TabView.
 * @return OK or creation/composition error; partial resources release window.
 */
static tkui_status sdl_app_scene_tabs(tkui_widget *root)
{
    tkui_widget *view = tkui_tab_view(root);
    tkui_widget *first, *second, *toolbar, *more;
    tkui_layout layout = tkui_layout_default();
    tkui_status status;
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    first = tkui_tab_view_add_item_utf8(view, "Project");
    second = tkui_tab_view_add_item_utf8(view, "Resources & data");
    if (!first || !second || !tkui_edit_line_utf8(second, "Second page text"))
    {
        return TKUI_ERROR_MEMORY;
    }
    /* One compact panel shows the common path of buttons and a separator in both demos. */
    toolbar = tkui_tool_bar(first);
    if (!toolbar || !tkui_button_utf8(toolbar, "Open") || !tkui_tool_bar_add_separator(toolbar) ||
        !tkui_button_utf8(toolbar, "Save"))
    {
        return TKUI_ERROR_MEMORY;
    }
    more = tkui_drop_down_button_utf8(toolbar, "More");
    if (!more || tkui_button_add_command_utf8(more, "Refresh", NULL) < 0 ||
        tkui_button_add_command_utf8(more, "Settings", NULL) < 0)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = tkui_tool_bar_set_item_overflow(more, TKUI_TOOL_BAR_OVERFLOW_ALWAYS);
    if (status != TKUI_OK)
    {
        return status;
    }
    /* The first page is fixed; no tabs are needed for a fixed scene. */
    status = tkui_tab_view_set_tab_width_mode(view, TKUI_TAB_WIDTH_SIZE_TO_CONTENT);
    if (status == TKUI_OK)
    {
        status = tkui_tab_view_set_add_button_visible(view, 0);
    }
    if (status == TKUI_OK)
    {
        status = tkui_tab_view_item_set_closable(first, 0);
    }
    if (status == TKUI_OK)
    {
        status = tkui_tab_view_set_can_reorder(view, 0);
    }
    if (status == TKUI_OK)
    {
        status = tkui_tab_view_item_set_icon_text_utf8(first, "P");
    }
    if (status == TKUI_OK)
    {
        status = tkui_tab_view_item_set_icon_text_utf8(second, "D");
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    layout.width = TKUI_FILL;
    layout.height = 86;
    return tkui_set_layout(view, &layout);
}

/**
 * @brief Fills both demo tree with empty caption, Calendar and working date/time popup.
 * @param root Live layout inside the update-package window, not NULL; owns new components.
 * @param scene The live context of this scene, not NULL; stores the IDs of its fields without global records.
 * @return OK or factory/model/location error; partial resources release window.
 */
static tkui_status sdl_app_scene_tree(tkui_widget *root, sdl_app_scene *scene)
{
    tkui_widget *tree;
    tkui_layout layout = tkui_layout_default();
    int source;
    tkui_status status = sdl_app_scene_breadcrumb(root);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = sdl_app_scene_tabs(root);
    if (status != TKUI_OK)
    {
        return status;
    }
    tree = tkui_create_utf8(root, TKUI_TREE_VIEW, "No nodes");
    if (!tree)
    {
        return TKUI_ERROR_MEMORY;
    }
    layout.width = TKUI_FILL;
    layout.height = 104;
    if (tkui_tree_view_begin_update(tree) != TKUI_OK)
    {
        return TKUI_ERROR_MEMORY;
    }
    source = tkui_tree_view_add_item_utf8(tree, -1, "Sources", NULL);
    if (source < 0 || tkui_tree_view_add_item_utf8(tree, source, "UI", NULL) < 0 ||
        tkui_tree_view_add_item_utf8(tree, -1, "Resources", NULL) < 0 ||
        tkui_tree_view_add_item_utf8(tree, -1, "Tests", NULL) < 0 ||
        tkui_tree_view_set_expanded(tree, source, 1) != TKUI_OK ||
        tkui_tree_view_set_current_item(tree, source) != TKUI_OK ||
        tkui_tree_view_set_checkboxes(tree, 1) != TKUI_OK ||
        tkui_tree_view_set_check_state(tree, source, TKUI_TREE_MIXED) != TKUI_OK ||
        tkui_tree_view_set_editable(tree, 1) != TKUI_OK ||
        tkui_tree_view_end_update(tree) != TKUI_OK || tkui_set_drag_enabled(tree, 1) != TKUI_OK ||
        tkui_set_drag_selection_enabled(tree, 1) != TKUI_OK ||
        tkui_on_event_utf8(tree, sdl_app_scene_dragged, scene, NULL) != TKUI_OK)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = tkui_set_layout(tree, &layout);
    if (status == TKUI_OK)
    {
        tkui_widget *calendar;
        /* The general scene uses a public factory and its own Calendar localization. */
        if (!tkui_label_utf8(root, "Calendar"))
        {
            return TKUI_ERROR_MEMORY;
        }
        calendar = tkui_calendar(root);
        layout.height = 280;
        if (!calendar)
        {
            return TKUI_ERROR_MEMORY;
        }
        status = tkui_set_layout(calendar, &layout);
        if (status == TKUI_OK)
        {
            /* Both demos use the UTF-8 path of the system locale and an explicit start of the week. */
            status = tkui_calendar_set_locale_utf8(calendar, NULL);
        }
        if (status == TKUI_OK)
        {
            status = tkui_calendar_set_first_day_of_week(calendar, 0);
        }
    }
    if (status == TKUI_OK)
    {
        tkui_date date = { 2024, 2, 29 };
        tkui_time time = { 13, 37 };
        tkui_widget *date_picker = tkui_date_picker(root);
        tkui_widget *calendar_picker = tkui_calendar_date_picker(root);
        tkui_widget *time_picker = tkui_time_picker(root);
        if (!date_picker || !calendar_picker || !time_picker)
        {
            return TKUI_ERROR_MEMORY;
        }
        /* Both standalone popups use the same confirmed values and field format. */
        status = tkui_date_picker_set_date(date_picker, &date);
        if (status == TKUI_OK)
        {
            status = tkui_picker_set_placeholder_utf8(calendar_picker, "Date");
        }
        if (status == TKUI_OK)
        {
            status = tkui_time_picker_set_clock_format(time_picker, TKUI_CLOCK_24_HOUR);
        }
        if (status == TKUI_OK)
        {
            status = tkui_time_picker_set_time(time_picker, &time);
        }
        if (status == TKUI_OK)
        {
            scene->picker_ids[0] = tkui_get_id(date_picker);
            scene->picker_ids[1] = tkui_get_id(time_picker);
        }
    }
    return status;
}

/**
 * @brief Creates a common scrollable form root to shrink the window of both demos.
 * @param window A live window inside the update package, not NULL; takes ownership of the domain.
 * @return Borrowed ScrollView or NULL with the application failure reason.
 */
static tkui_widget *sdl_app_scene_viewport(tkui_window *window)
{
    tkui_widget *view = tkui_scroll_view(window);
    tkui_layout layout = tkui_layout_default();
    layout.width = TKUI_FILL;
    layout.height = TKUI_FILL;
    layout.grow = 1;
    layout.gap = 6;
    if (!view || tkui_set_layout(view, &layout) != TKUI_OK ||
        tkui_scroll_view_set_axes(view, 0, 1) != TKUI_OK)
    {
        return NULL;
    }
    return view;
}

/**
 * @brief Adds both demo numeric fields and editable ComboBox in a grid of equal columns.
 * @param root The live window container inside the update package, not NULL; owns the new nodes.
 * @return OK or factory error/setup; already created nodes releases the window.
 */
static tkui_status sdl_app_scene_numbers(tkui_widget *root)
{
    tkui_widget *row = tkui_grid_layout(root, 1, 3);
    tkui_widget *number = row ? tkui_number_box(row, 12.5) : NULL;
    tkui_widget *empty = row ? tkui_number_box(row, 0) : NULL;
    tkui_widget *combo = row ? tkui_combo_box(row) : NULL;
    tkui_layout layout = tkui_layout_default();
    tkui_grid_track track = tkui_grid_track_default();
    tkui_style style;
    memset(&style, 0, sizeof(style));
    if (!number || !empty || !combo)
    {
        return TKUI_ERROR_MEMORY;
    }
    layout.width = TKUI_FILL;
    layout.height = 28;
    layout.gap = 8;
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 12;
    track.size = TKUI_FILL;
    if (tkui_grid_set_column(row, 0, &track) != TKUI_OK ||
        tkui_grid_set_column(row, 1, &track) != TKUI_OK ||
        tkui_grid_set_column(row, 2, &track) != TKUI_OK ||
        tkui_set_layout(row, &layout) != TKUI_OK || tkui_set_layout(number, &layout) != TKUI_OK ||
        tkui_set_layout(empty, &layout) != TKUI_OK || tkui_set_layout(combo, &layout) != TKUI_OK ||
        tkui_combo_box_add_item_utf8(combo, "Choice", NULL) != TKUI_OK ||
        tkui_combo_box_add_item_utf8(combo, "Other", NULL) != TKUI_OK ||
        tkui_combo_box_set_editable(combo, 1) != TKUI_OK ||
        tkui_combo_box_set_completion(combo, TKUI_COMBO_COMPLETION_INLINE) != TKUI_OK ||
        tkui_combo_box_set_insert_policy(combo, TKUI_COMBO_INSERT_BOTTOM) != TKUI_OK ||
        tkui_number_box_set_range(number, -100, 100) != TKUI_OK ||
        tkui_number_box_set_small_change(number, 0.25) != TKUI_OK ||
        tkui_number_box_set_accepts_expression(number, 1) != TKUI_OK ||
        tkui_number_box_set_spin_button_placement(number, TKUI_NUMBER_SPIN_INLINE) != TKUI_OK ||
        tkui_number_box_clear(empty) != TKUI_OK || tkui_set_style(empty, &style) != TKUI_OK ||
        tkui_number_box_set_spin_button_placement(empty, TKUI_NUMBER_SPIN_COMPACT) != TKUI_OK ||
        tkui_number_box_set_placeholder_utf8(empty, "Amount") != TKUI_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    return TKUI_OK;
}

/**
 * @brief Shows the window response after the main scene is restored.
 * @param event Dialog event borrowed before return, not NULL; FINISHED is processed.
 * @param context Borrowing sdl_app_scene before app_destroy, not NULL.
 * @return Returns nothing; saves the window for reopening via the menu.
 */
static void sdl_app_scene_dialog_finished(tkui_event_utf8 *event, void *context)
{
    sdl_app_scene *scene = (sdl_app_scene *)context;
    if (event->type == TKUI_DIALOG_FINISHED)
    {
        ++scene->dialog_finished;
        if (tkui_window_root(scene->window))
        {
            tkui_set_text_utf8(scene->status,
                               event->value == TKUI_DIALOG_OK ? "Changes accepted"
                                                              : "Dialog cancelled");
        }
    }
}

/**
 * @brief Creates on first call and asynchronously displays a window with accept/cancel buttons.
 * @param scene A live UI thread scene with a created status line, not NULL; the app owns the window.
 * @return OK after display starts or API error; incomplete new window is removed.
 */
static tkui_status sdl_app_scene_show_dialog(sdl_app_scene *scene)
{
    if (!scene->dialog || !tkui_window_root(scene->dialog))
    {
        tkui_window *dialog =
            tkui_dialog_create_utf8(scene->app, scene->window, "Confirmation", 420, 200);
        tkui_widget *label, *row, *accept, *cancel;
        tkui_layout layout = tkui_layout_default();
        tkui_status status;
        if (!dialog)
        {
            return tkui_app_last_status(scene->app);
        }
        label = tkui_label_utf8(dialog,
                                "Apply the changes or close the window.\n"
                                "The result appears in the status bar.");
        row = label ? tkui_row_layout(dialog) : NULL;
        accept = row ? tkui_button_utf8(row, "Apply") : NULL;
        cancel = accept ? tkui_button_utf8(row, "Cancel") : NULL;
        if (!label || !row || !accept || !cancel)
        {
            status = tkui_app_last_status(scene->app);
            tkui_window_destroy(dialog);
            return status;
        }
        layout.padding = 14;
        layout.gap = 10;
        status = tkui_set_layout(tkui_window_root(dialog), &layout);
        layout = tkui_layout_default();
        layout.width = TKUI_FILL;
        layout.height = TKUI_FILL;
        if (status == TKUI_OK)
        {
            status = tkui_set_layout(label, &layout);
        }
        layout.height = 38;
        layout.gap = 10;
        if (status == TKUI_OK)
        {
            status = tkui_set_layout(row, &layout);
        }
        layout.height = TKUI_FILL;
        layout.gap = 0;
        if (status == TKUI_OK)
        {
            status = tkui_set_layout(accept, &layout);
        }
        if (status == TKUI_OK)
        {
            status = tkui_set_layout(cancel, &layout);
        }
        if (status != TKUI_OK || tkui_button_set_dialog_result(accept, TKUI_DIALOG_OK) != TKUI_OK ||
            tkui_window_set_accept_button(dialog, accept) != TKUI_OK ||
            tkui_window_set_cancel_button(dialog, cancel) != TKUI_OK ||
            tkui_on_event_utf8(dialog, sdl_app_scene_dialog_finished, scene, NULL) != TKUI_OK)
        {
            status = status != TKUI_OK ? status : tkui_app_last_status(scene->app);
            tkui_window_destroy(dialog);
            return status;
        }
        scene->dialog = dialog;
    }
    return tkui_window_show_dialog_async(scene->dialog, scene->window);
}

/**
 * @brief Accepts string selection, switches theme, opens general and async dialogs, and moves focus.
 * @param event Borrowed UTF-8 snapshot before return; not NULL, FINISHED text not NULL.
 * @param context Borrowed sdl_app_scene before window destruction; not NULL.
 * @return Returns nothing; the password is not signed to this handler and is not exported.
 */
static void sdl_app_scene_changed(tkui_event_utf8 *event, void *context)
{
    sdl_app_scene *scene = (sdl_app_scene *)context;
    if (event->type >= TKUI_DATA_DRAG_STARTING && event->type <= TKUI_DATA_DRAG_COMPLETED)
    {
        sdl_app_scene_dragged(event, context);
        return;
    }
    if ((event->source == scene->list || event->source == scene->list_box) &&
        (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE))
    {
        char text[128];
        if (event->type == TKUI_ACTIVATE)
        {
            scene->list_activated |= event->source == scene->list ? 1u : 2u;
            /* Sorting changes the row index. Verify the item reached by type-ahead by name. */
            size_t length;
            if (event->source == scene->list)
            {
                length = tkui_list_view_get_item_text_utf8(
                    scene->list, event->value, 0, text, sizeof(text));
            }
            else
            {
                length = tkui_list_box_get_item_text_utf8(
                    scene->list_box, event->value, text, sizeof(text));
            }
            if (length == sizeof("Sixth") && strcmp(text, "Sixth") == 0)
            {
                scene->list_activated |= event->source == scene->list ? 4u : 8u;
            }
        }
        snprintf(text,
                 sizeof(text),
                 "%s: %d; selected: %d",
                 event->type == TKUI_ACTIVATE ? "Open row" : "Row",
                 event->value + 1,
                 tkui_list_view_selected_count(event->source));
        tkui_set_text_utf8(scene->status, text);
        return;
    }
    if (event->type == TKUI_CHANGE && event->source == scene->rating)
    {
        char text[96];
        snprintf(text, sizeof(text), "Rating: %d", event->value);
        tkui_set_text_utf8(scene->status, text);
        return;
    }
    if (event->type == TKUI_CHANGE &&
        (event->source == scene->slider || event->source == scene->delayed_slider))
    {
        tkui_set_value(scene->progress, event->value);
        tkui_set_value(scene->progress_ring, event->value);
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_text_utf8(scene->status,
                           event->value == TKUI_INDETERMINATE ? "Mixed"
                           : event->value                     ? "Selected"
                                                              : "Unselected");
        return;
    }
    if (event->type == TKUI_MENU)
    {
        ++scene->menu_commands;
        if (tkui_get_kind(event->source) == TKUI_MENU_FLYOUT && event->value == 8)
        {
            if (sdl_app_scene_show_dialog(scene) != TKUI_OK)
            {
                tkui_set_text_utf8(scene->status, "Cannot open dialog");
            }
            return;
        }
        if (tkui_get_kind(event->source) == TKUI_MENU_FLYOUT && event->value == 5)
        {
            if (tkui_color_dialog_show(scene->app, scene->window, &scene->colors) == TKUI_DIALOG_OK)
            {
                char text[64];
                snprintf(text, sizeof(text), "Color: #%06X", (unsigned)scene->colors.color);
                tkui_set_text_utf8(scene->status, text);
            }
            return;
        }
        if (tkui_get_kind(event->source) == TKUI_MENU_FLYOUT && event->value == 6)
        {
            if (tkui_font_dialog_show_utf8(scene->app, scene->window, &scene->fonts) ==
                TKUI_DIALOG_OK)
            {
                char text[TKUI_FONT_FAMILY_UTF8_CAPACITY + 48];
                snprintf(text,
                         sizeof(text),
                         "Font: %s, %d DIP",
                         scene->fonts.font_family,
                         scene->fonts.font_size);
                tkui_set_text_utf8(scene->status, text);
            }
            return;
        }
        if (tkui_get_kind(event->source) == TKUI_MENU_FLYOUT && event->value == 7)
        {
            tkui_content_dialog_options_utf8 options;
            tkui_content_dialog_result result;
            memset(&options, 0, sizeof(options));
            options.title = "Content dialog";
            options.content =
                "Shared controls provide text, buttons and scrolling.\n"
                "Choose an action or press Escape to close.\n"
                "Shared text, buttons and scrolling work on Windows, X11 and Wayland.";
            options.primary_button_text = "Apply";
            options.secondary_button_text = "Later";
            options.close_button_text = "Close";
            options.default_button = TKUI_CONTENT_DIALOG_BUTTON_PRIMARY;
            result = tkui_content_dialog_show_utf8(scene->app, scene->window, &options);
            tkui_set_text_utf8(scene->status,
                               result == TKUI_CONTENT_DIALOG_PRIMARY     ? "Applied"
                               : result == TKUI_CONTENT_DIALOG_SECONDARY ? "Deferred"
                                                                         : "Closed");
            return;
        }
        if (tkui_get_kind(event->source) == TKUI_MENU_BAR && event->value == 4)
        {
            tkui_focus(scene->list);
            return;
        }
        if (tkui_get_kind(event->source) != TKUI_MENU_FLYOUT &&
            tkui_get_kind(event->source) != TKUI_MENU_BAR)
        {
            /* The button's own list provides the index, and the attached Flyout provides the command_id. */
            tkui_set_text_utf8(scene->status, event->value == 0 ? "Command 1" : "Command 2");
            return;
        }
        if (event->value == 3)
        {
            tkui_set_text_utf8(scene->status, "Menu check changed");
            return;
        }
    }
    if ((event->type == TKUI_CLICK && tkui_get_kind(event->source) == TKUI_HYPERLINK_BUTTON) ||
        (event->type == TKUI_MENU && event->value == 2))
    {
        /* Navigation inside the scene does not require opening a browser or platform shell. */
        tkui_focus(scene->name);
        tkui_set_text_utf8(scene->status, "First field focused");
        return;
    }
    if (event->type == TKUI_CLICK && tkui_get_kind(event->source) == TKUI_REPEAT_BUTTON)
    {
        char text[64];
        /* The counter shows the repeat without additional user code timer. */
        snprintf(text, sizeof(text), "Repeat: %u", ++scene->repeats);
        tkui_set_text_utf8(scene->status, text);
        tkui_set_value(scene->progress, (int)(scene->repeats % 101));
        tkui_set_value(scene->progress_ring, (int)(scene->repeats % 101));
        return;
    }
    if (event->type == TKUI_CLICK || event->type == TKUI_EDITING_FINISHED ||
        (event->type == TKUI_MENU && event->value == 1))
    {
        tkui_status status = TKUI_OK;
        int requested = scene->dark;
        if (event->type == TKUI_CLICK || event->type == TKUI_MENU)
        {
            /* The button and menu command use the same action after completing their input. */
            requested = !requested;
        }
        else if (!strcmp(event->text, "dark") || !strcmp(event->text, "light"))
        {
            requested = !strcmp(event->text, "dark");
        }
        if (requested != scene->dark)
        {
            /* Both modes show a single blue accent. */
            status = tkui_app_set_preset(scene->app,
                                         TKUI_THEME_BLUE,
                                         requested ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT);
            if (status == TKUI_OK)
            {
                scene->dark = requested;
            }
        }
        if (status == TKUI_OK)
        {
            tkui_set_text_utf8(scene->status,
                               event->type == TKUI_EDITING_FINISHED ? "Editing finished"
                                                                    : "Theme changed");
        }
    }
}

/**
 * @brief Sets PictureBox Zoom/Fill and slow GIF composition in both SDL demos.
 * @param row The live row of the current thread; not NULL, owns three images.
 * @param zoom A live PictureBox of the same window; not NULL, displays the entire image.
 * @param fill Live PictureBox of the same window; not NULL, crops edges with proportions.
 * @param animated A live GifAnimation of the same window; not NULL, shows the composition at 25% speed.
 * @return OK or first error; components get their own decoded models.
 */
static tkui_status sdl_app_scene_pictures(tkui_widget *row,
                                          tkui_widget *zoom,
                                          tkui_widget *fill,
                                          tkui_widget *animated)
{
    tkui_layout row_layout = tkui_layout_default(), layout = tkui_layout_default();
    tkui_widget *pictures[2] = { zoom, fill };
    int index;
    row_layout.gap = 12;
    layout.width = TKUI_FILL;
    layout.height = 60;
    layout.grow = 1;
    layout.padding = 3;
    if (!row || !zoom || !fill || !animated || tkui_set_layout(row, &row_layout) != TKUI_OK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = 0; index < 2; ++index)
    {
        tkui_status status = tkui_set_layout(pictures[index], &layout);
        if (status == TKUI_OK)
        {
            status =
                tkui_picture_box_load_memory(pictures[index], sdl_app_icon, sizeof(sdl_app_icon));
        }
        if (status == TKUI_OK)
        {
            status = tkui_picture_box_set_size_mode(pictures[index],
                                                    index ? TKUI_PICTURE_FILL : TKUI_PICTURE_ZOOM);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    {
        tkui_status status = tkui_set_layout(animated, &layout);
        if (status == TKUI_OK)
        {
            status = tkui_gif_animation_load_memory(
                animated, sdl_app_animation, sizeof(sdl_app_animation));
        }
        if (status == TKUI_OK)
        {
            status = tkui_gif_animation_set_speed(animated, 25);
        }
        return status;
    }
}

/**
 * @brief Configures the common UTF-8 captions and the behavior of the two Sliders in both SDL demos.
 * @param scene Borrowed live scene from progress/ring; not NULL, preserves failed handles.
 * @param row Live common Row parent of two Sliders; not NULL, preserves other layout settings.
 * @param live A live Slider of the same window; not NULL, takes a value during movement.
 * @param delayed A live Slider of the same window; not NULL, returned and accepted on release.
 * @return OK or first error; numeric input callbacks update the strip and ring.
 */
static tkui_status sdl_app_scene_sliders(sdl_app_scene *scene,
                                         tkui_widget *row,
                                         tkui_widget *live,
                                         tkui_widget *delayed)
{
    const tkui_slider_tick_utf8 ticks[] = { { 0, "0" }, { 50, "50" }, { 100, "100" } };
    tkui_widget *sliders[] = { live, delayed };
    tkui_layout layout = tkui_layout_default();
    tkui_layout row_layout;
    int index;
    tkui_status status = TKUI_OK;
    if (!row || !live || !delayed || tkui_get_value(live) != 35 || tkui_get_value(delayed) != 35)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    scene->slider = live;
    scene->delayed_slider = delayed;
    /* The captions of the end marks of adjacent scales remain visually separate. */
    row_layout = tkui_get_layout(row);
    row_layout.gap = 12;
    status = tkui_set_layout(row, &row_layout);
    layout.width = TKUI_FILL;
    layout.height = 56;
    layout.grow = 1;
    for (index = 0; index < 2 && status == TKUI_OK; ++index)
    {
        status = tkui_set_layout(sliders[index], &layout);
        if (status == TKUI_OK)
        {
            status = tkui_slider_set_ticks_utf8(sliders[index], ticks, 3);
        }
        if (status == TKUI_OK)
        {
            status = tkui_slider_set_tick_placement(sliders[index], TKUI_SLIDER_TICKS_AFTER);
        }
        if (status == TKUI_OK)
        {
            status = tkui_on_event_utf8(sliders[index], sdl_app_scene_changed, scene, NULL);
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_slider_set_tracking(delayed, 0);
    }
    if (status == TKUI_OK)
    {
        status = tkui_slider_set_reversed(delayed, 1);
    }
    return status;
}

/**
 * @brief Sets the fractional evaluation of images and the tooltip in both SDL demos.
 * @param scene Live scene before app removal, not NULL; preserves borrowed handle.
 * @param rating Live RatingControl string of images, not NULL; baseline rating 3.5.
 * @return OK or first layout/binding error; ownership is retained by the tree.
 */
static tkui_status sdl_app_scene_rating(sdl_app_scene *scene, tkui_widget *rating)
{
    tkui_layout layout = tkui_layout_default();
    tkui_status status;
    if (!rating)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    scene->rating = rating;
    layout.width = TKUI_AUTO;
    layout.height = 60;
    status = tkui_set_layout(rating, &layout);
    if (status == TKUI_OK)
    {
        status = tkui_rating_control_set_spacing(rating, 2);
    }
    if (status == TKUI_OK)
    {
        status = tkui_on_event_utf8(rating, sdl_app_scene_changed, scene, NULL);
    }
    if (status == TKUI_OK)
    {
        status = tkui_set_tooltip_utf8(
            rating,
            "Choose a star rating.\nClick again to clear it or use the arrow keys to change it.");
    }
    return status;
}

/**
 * @brief Configures the bars and rings of numerical progress/waiting in both SDL demos.
 * @param scene Borrowed live scene; not NULL, preserves failed progress.
 * @param progress Percentage bar of the same window; non-NULL, default 35.
 * @param busy The queue of the same window; not NULL, custom text is copied.
 * @param ring Circular scale of the same window; non-NULL, default 35.
 * @param spinner Waiting ring of the same window; non-NULL, created by the Spinner factory.
 * @return OK or first error; caller releases window on failure.
 */
static tkui_status sdl_app_scene_progress(sdl_app_scene *scene,
                                          tkui_widget *progress,
                                          tkui_widget *busy,
                                          tkui_widget *ring,
                                          tkui_widget *spinner)
{
    tkui_layout layout = tkui_layout_default();
    tkui_status status;
    if (!progress || !busy || !ring || !spinner || tkui_get_value(progress) != 35 ||
        tkui_get_value(ring) != 35 ||
        tkui_progress_spinner_get_mode(spinner) != TKUI_PROGRESS_INDETERMINATE)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    scene->progress = progress;
    scene->progress_ring = ring;
    layout.width = TKUI_FILL;
    layout.height = 30;
    layout.grow = 1;
    status = tkui_set_layout(progress, &layout);
    if (status == TKUI_OK)
    {
        status = tkui_set_layout(busy, &layout);
    }
    if (status == TKUI_OK)
    {
        status = tkui_progress_bar_set_show_text(progress, 1);
    }
    if (status == TKUI_OK)
    {
        status = tkui_progress_bar_set_show_text(busy, 1);
    }
    if (status == TKUI_OK)
    {
        status = tkui_set_text_utf8(busy, "Loading");
    }
    if (status == TKUI_OK)
    {
        status = tkui_progress_bar_set_mode(busy, TKUI_PROGRESS_INDETERMINATE);
    }
    layout.width = 40;
    layout.height = 40;
    layout.grow = 0;
    if (status == TKUI_OK)
    {
        status = tkui_set_layout(ring, &layout);
    }
    if (status == TKUI_OK)
    {
        status = tkui_set_layout(spinner, &layout);
    }
    return status;
}

/**
 * @brief Fills the horizontal MenuBar of both demo commands and the nested transition.
 * @param scene Borrowed scene before owner removal; not NULL, status already created.
 * @param bar Live empty MenuBar of the same window; not NULL, owns copied strings.
 * @return OK or first model/layout/binding error; caller deletes tree on failure.
 */
static tkui_status sdl_app_scene_bar(sdl_app_scene *scene, tkui_widget *bar)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_layout layout = tkui_layout_default();
    int parent;
    if (!bar)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    item.text = "Theme";
    item.command_id = 1;
    if (tkui_menu_add_item_utf8(bar, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_SUBMENU;
    item.text = "Go to";
    parent = tkui_menu_add_item_utf8(bar, -1, &item);
    if (parent < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_COMMAND;
    item.text = "First field";
    item.command_id = 2;
    if (tkui_menu_add_item_utf8(bar, parent, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_CHECK;
    item.text = "Check";
    item.command_id = 3;
    if (tkui_menu_add_item_utf8(bar, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_COMMAND;
    item.text = "Lists";
    item.command_id = 4;
    if (tkui_menu_add_item_utf8(bar, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    layout.width = TKUI_FILL;
    layout.height = 36;
    if (tkui_set_layout(bar, &layout) != TKUI_OK)
    {
        return tkui_app_last_status(scene->app);
    }
    return tkui_on_event_utf8(bar, sdl_app_scene_changed, scene, NULL);
}

/**
 * @brief Configures table, blank captions, markups and transfer highlights in both SDL demos.
 * @param scene Live scene with created status bar, not NULL; preserves borrowings.
 * @param row A live string inside the update-package window, not NULL.
 * @param list The live ListView of this row, not NULL; gets copies of rows/columns.
 * @param box The live ListBox of this row, not NULL; gets copies of the rows.
 * @return OK or error of configuration; already created resources are released from the window.
 */
static tkui_status sdl_app_scene_lists(sdl_app_scene *scene,
                                       tkui_widget *row,
                                       tkui_widget *list,
                                       tkui_widget *box)
{
    const char *names[] = { "First", "Second", "Third", "Yellow", "Fifth", "Sixth" };
    tkui_layout layout = tkui_layout_default();
    size_t index;
    if (!row || !list || !box)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    scene->list = list;
    scene->list_box = box;
    layout.width = TKUI_FILL;
    layout.height = 108;
    layout.gap = 12;
    if (tkui_set_text_utf8(list, "No rows") != TKUI_OK ||
        tkui_set_text_utf8(box, "No items") != TKUI_OK ||
        tkui_set_layout(row, &layout) != TKUI_OK ||
        tkui_set_tooltip_utf8(row,
                              "Drag the splitter to resize the lists.\n"
                              "Use the arrow keys to move by 1, or Shift+arrow to move by 10.\n"
                              "Drag rows onto the status label below the lists.") != TKUI_OK ||
        tkui_set_layout(list, &layout) != TKUI_OK || tkui_set_layout(box, &layout) != TKUI_OK ||
        tkui_list_view_add_column_utf8(list, "Name", 128, TKUI_TEXT_LEFT) != TKUI_OK ||
        tkui_list_view_add_column_utf8(list, "Status", 92, TKUI_TEXT_CENTER) != TKUI_OK ||
        tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) != TKUI_OK ||
        tkui_list_view_set_editable(list, 1) != TKUI_OK ||
        tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_EXTENDED_SELECTION) != TKUI_OK ||
        tkui_list_box_set_selection_mode(box, TKUI_LIST_VIEW_MULTIPLE_SELECTION) != TKUI_OK ||
        tkui_list_view_set_row_height(list, 24) != TKUI_OK ||
        tkui_list_box_set_row_height(box, 24) != TKUI_OK)
    {
        return tkui_app_last_status(scene->app);
    }
    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
    {
        if (tkui_list_view_add_item_utf8(list, names[index], NULL) != TKUI_OK ||
            tkui_list_view_set_item_text_utf8(
                list, (int)index, 1, index % 2 ? "In progress" : "Ready") != TKUI_OK ||
            tkui_list_box_add_item_utf8(box, names[index], NULL) != TKUI_OK)
        {
            return tkui_app_last_status(scene->app);
        }
    }
    if (tkui_list_view_set_sortable(list, 1) != TKUI_OK ||
        tkui_list_view_set_columns_resizable(list, 1) != TKUI_OK ||
        tkui_list_view_set_columns_reorderable(list, 1) != TKUI_OK ||
        tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_ASCENDING) != TKUI_OK ||
        tkui_list_view_set_current_index(list, 0) != TKUI_OK ||
        tkui_list_box_set_item_selected(box, 1, 1) != TKUI_OK ||
        tkui_list_box_set_item_selected(box, 3, 1) != TKUI_OK ||
        tkui_set_drag_enabled(list, 1) != TKUI_OK || tkui_set_drag_enabled(box, 1) != TKUI_OK ||
        tkui_set_drag_selection_enabled(list, 1) != TKUI_OK ||
        tkui_set_drag_selection_enabled(box, 1) != TKUI_OK ||
        tkui_set_drop_enabled(scene->status, 1) != TKUI_OK ||
        tkui_set_tooltip_utf8(scene->status, "Drop list rows or tree nodes here.") != TKUI_OK ||
        tkui_on_event_utf8(scene->status, sdl_app_scene_dragged, scene, NULL) != TKUI_OK ||
        tkui_on_event_utf8(list, sdl_app_scene_changed, scene, NULL) != TKUI_OK ||
        tkui_on_event_utf8(box, sdl_app_scene_changed, scene, NULL) != TKUI_OK)
    {
        return tkui_app_last_status(scene->app);
    }
    return TKUI_OK;
}

/**
 * @brief Configures the Checkbox, RadioGroup and ToggleSwitch of both SDL demos.
 * @param scene Borrowed scene before window destruction; not NULL, status already created.
 * @param check A live Checkbox; not NULL, displays a full three-state loop.
 * @param first The first Radio of one parent with the second; not NULL.
 * @param second Second Radio of the same parent; not NULL.
 * @param toggle A live ToggleSwitch with a header; not NULL, has On/Off captions.
 * @return OK or first error; the caller releases the tree on failure.
 */
static tkui_status sdl_app_scene_choices(sdl_app_scene *scene,
                                         tkui_widget *check,
                                         tkui_widget *first,
                                         tkui_widget *second,
                                         tkui_widget *toggle)
{
    tkui_widget *widgets[] = { check, first, second, toggle };
    tkui_layout layout = tkui_layout_default();
    size_t index;
    tkui_status status = tkui_checkbox_set_three_state(check, 1);
    if (status == TKUI_OK)
    {
        status = tkui_checkbox_set_state(check, TKUI_INDETERMINATE);
    }
    if (status == TKUI_OK)
    {
        status = tkui_toggle_switch_set_on_content_utf8(toggle, "On");
    }
    if (status == TKUI_OK)
    {
        status = tkui_toggle_switch_set_off_content_utf8(toggle, "Off");
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_set_checked(first, 1);
    layout.width = TKUI_FILL;
    layout.height = 32;
    for (index = 0; index < sizeof(widgets) / sizeof(widgets[0]); ++index)
    {
        layout.height = index == 3 ? 58 : 32;
        status = tkui_set_layout(widgets[index], &layout);
        if (status == TKUI_OK)
        {
            status = tkui_on_event_utf8(widgets[index], sdl_app_scene_changed, scene, NULL);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Customizes the three composed buttons of both demos with their own command lists.
 * @param scene Borrowed scene before window destruction; not NULL, status already created.
 * @param dropdown A live DropDownButton of the same window; not NULL, the model belongs to the window.
 * @param split A live SplitButton of the same window; not NULL.
 * @param toggle A live ToggleSplitButton of the same window; not NULL, the main action is to change the checkbox.
 * @return OK or first error of command/binding/layout; caller releases tree on failure.
 */
static tkui_status sdl_app_scene_command_buttons(sdl_app_scene *scene,
                                                 tkui_widget *dropdown,
                                                 tkui_widget *split,
                                                 tkui_widget *toggle)
{
    tkui_widget *buttons[] = { dropdown, split, toggle };
    tkui_layout layout = tkui_layout_default();
    size_t index;
    layout.width = TKUI_FILL;
    layout.height = 38;
    layout.grow = 1;
    for (index = 0; index < sizeof(buttons) / sizeof(buttons[0]); ++index)
    {
        tkui_status status;
        if (!buttons[index])
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if (tkui_button_add_command_utf8(buttons[index], "First command", NULL) != 0 ||
            tkui_button_add_command_utf8(buttons[index], "Second command", NULL) != 1)
        {
            return tkui_app_last_status(scene->app);
        }
        status = tkui_set_layout(buttons[index], &layout);
        if (status == TKUI_OK)
        {
            status = tkui_on_event_utf8(buttons[index], sdl_app_scene_changed, scene, NULL);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Creates UTF-8 menus with CHECK, system and general dialogs for both demos.
 * @param window A live UI thread window with an open update package; not NULL, has a menu model.
 * @param scene Borrowed scene before window destruction; not NULL, name/status already created.
 * @return OK or first creation/binding error; caller releases window on failure.
 */
static tkui_status sdl_app_scene_menu(tkui_window *window, sdl_app_scene *scene)
{
    tkui_widget *menu = tkui_menu(window);
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    int parent;
    scene->window = window;
    scene->colors.color = 0x4488cc;
    scene->colors.show_full_palette = 1;
    if (!menu)
    {
        return tkui_app_last_status(scene->app);
    }
    item.text = "Switch theme";
    item.command_id = 1;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_SUBMENU;
    item.text = "Go to";
    item.command_id = 0;
    parent = tkui_menu_add_item_utf8(menu, -1, &item);
    if (parent < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_COMMAND;
    item.text = "First field";
    item.command_id = 2;
    if (tkui_menu_add_item_utf8(menu, parent, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_SEPARATOR;
    item.text = NULL;
    item.command_id = 0;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_CHECK;
    item.text = "Check";
    item.command_id = 3;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.kind = TKUI_MENU_COMMAND;
    item.text = "Choose color";
    item.command_id = 5;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.text = "Choose font";
    item.command_id = 6;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.text = "Content dialog";
    item.command_id = 7;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0)
    {
        return tkui_app_last_status(scene->app);
    }
    item.text = "Window dialog";
    item.command_id = 8;
    if (tkui_menu_add_item_utf8(menu, -1, &item) < 0 ||
        tkui_on_event_utf8(menu, sdl_app_scene_changed, scene, NULL) != TKUI_OK)
    {
        return tkui_app_last_status(scene->app);
    }
    /* The window binding is inherited by all components, including input fields and containers. */
    return tkui_set_context_menu(window, menu);
}

/**
 * @brief Configures the created fields and overall sizes within the open update package.
 * @param window Borrowed live window of UI thread; not NULL, packet opened by caller code.
 * @param form A borrowed two-line form of name/password of the same window, not NULL.
 * @param name Borrowed first EditLine field of the same window; not NULL.
 * @param password Borrowed second EditLine field of the same window; not NULL.
 * @param footer Borrowing Label with the same window statement; not NULL.
 * @return OK or first configuration error; the caller terminates the packet or destroys the window.
 */
static tkui_status sdl_app_scene_configure(tkui_window *window,
                                           tkui_widget *form,
                                           tkui_widget *name,
                                           tkui_widget *password,
                                           tkui_widget *footer)
{
    tkui_layout layout = tkui_layout_default();
    tkui_text_validation_rules rules;
    tkui_status status;
    if (!window || !form || !name || !password || !footer)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    layout.padding = 14;
    /* Both the list and the status bar are placed in the source window with a height of 980 DIP. */
    layout.gap = 6;
    status = tkui_set_layout(tkui_window_root(window), &layout);
    if (status != TKUI_OK)
    {
        return status;
    }
    layout = tkui_layout_default();
    layout.gap = 6;
    status = tkui_set_layout(form, &layout);
    if (status != TKUI_OK)
    {
        return status;
    }
    layout.width = TKUI_FILL;
    layout.height = 38;
    status = tkui_set_layout(name, &layout);
    if (status == TKUI_OK)
    {
        status = tkui_set_layout(password, &layout);
    }
    if (status == TKUI_OK)
    {
        status = tkui_edit_line_set_placeholder_utf8(name, "Name or dark / light");
    }
    if (status == TKUI_OK)
    {
        status = tkui_edit_line_set_placeholder_utf8(password, "Password");
    }
    if (status == TKUI_OK)
    {
        status = tkui_edit_line_set_password(password, 1);
    }
    /* memset preserves the common C99/C++14 build without incomplete aggregate initialization. */
    memset(&rules, 0, sizeof(rules));
    rules.required = 1;
    rules.maximum_length = 128;
    rules.kind = TKUI_TEXT_VALIDATION_TEXT;
    if (status == TKUI_OK)
    {
        status = tkui_set_text_validation_rules(name, &rules);
    }
    if (status == TKUI_OK)
    {
        status = tkui_edit_line_set_max_length(name, 128);
    }
    if (status == TKUI_OK)
    {
        status = tkui_label_set_selectable(footer, 1);
    }
    if (status == TKUI_OK)
    {
        status = tkui_window_set_size_limits(window, 320, 260, 0, 0);
    }
    return status;
}
#endif
