/**
 * @file
 * @brief Public API test pages in the C99 gallery.
 */
#ifndef TACTIK_DEMO_API_H
#define TACTIK_DEMO_API_H

#include "tactik/tkui_utf8.h"

/** @brief Actions of buttons and flags of additional pages. */
typedef enum demo_api_action
{
    DEMO_API_READ_ONLY,
    DEMO_API_PASSWORD,
    DEMO_API_LIMIT,
    DEMO_API_SELECT_ALL,
    DEMO_API_FILL_TEXT,
    DEMO_API_CLEAR_TEXT,
    DEMO_API_READ_EDIT,
    DEMO_API_SELECT_WORD,
    DEMO_API_REPLACE_SELECTION,
    DEMO_API_COPY,
    DEMO_API_CUT,
    DEMO_API_PASTE,
    DEMO_API_UNDO,
    DEMO_API_MARK_SAVED,
    DEMO_API_RANGE_CHANGE,
    DEMO_API_NEGATIVE_RANGE,
    DEMO_API_POSITIVE_RANGE,
    DEMO_API_SINGLE_RANGE,
    DEMO_API_CLAMP_VALUE,
    DEMO_API_INVALID_RANGE,
    DEMO_API_RATING_CHANGE,
    DEMO_API_RATING_CLEAR,
    DEMO_API_RATING_READ_ONLY,
    DEMO_API_RATING_CLEAR_ENABLED,
    DEMO_API_ANCESTOR_ENABLED,
    DEMO_API_ANCESTOR_VISIBLE,
    DEMO_API_FOCUS_NONE,
    DEMO_API_FOCUS_TAB,
    DEMO_API_FOCUS_CLICK,
    DEMO_API_FOCUS_STRONG,
    DEMO_API_EXPLICIT_FOCUS,
    DEMO_API_ALIGNMENT,
    DEMO_API_READ_STATE,
    DEMO_API_APPLY_STYLE,
    DEMO_API_CLEAR_STYLE,
    DEMO_API_DEFAULT_LAYOUT,
    DEMO_API_WEIGHTED_LAYOUT,
    DEMO_API_INSPECT_EDIT,
    DEMO_API_INSPECT_RANGE,
    DEMO_API_INSPECT_ANCESTOR,
    DEMO_API_INSPECT_STYLE,
    DEMO_API_INSPECT_WINDOW,
    DEMO_API_INSPECT_REFRESH,
    DEMO_API_BUILD_LIGHT,
    DEMO_API_BUILD_DARK,
    DEMO_API_BUILD_SYSTEM,
    DEMO_API_BUILD_CONTRAST,
    DEMO_API_APPLY_BUILT_THEME,
    DEMO_API_CUSTOM_THEME,
    DEMO_API_RESTORE_THEME,
    DEMO_API_WINDOW_CREATE,
    DEMO_API_WINDOW_SHOW,
    DEMO_API_WINDOW_HIDE,
    DEMO_API_WINDOW_DESTROY,
    DEMO_API_WINDOW_CLOSE,
    DEMO_API_WINDOW_RESIZABLE,
    DEMO_API_WINDOW_TOPMOST,
    DEMO_API_WINDOW_TITLE_BUTTONS,
    DEMO_API_WINDOW_CLIENT_SIZE,
    DEMO_API_WINDOW_LIMITS,
    DEMO_API_QUIT,
    DEMO_API_CANCEL_CLOSE,
    DEMO_API_HANDLER_INSTALL,
    DEMO_API_HANDLER_REPLACE,
    DEMO_API_HANDLER_REMOVE,
    DEMO_API_HANDLER_SELF_REPLACE,
    DEMO_API_OWNED_WINDOW_CREATE,
    DEMO_API_OWNED_WINDOW_DESTROY,
    DEMO_API_READ_COUNTERS,
    DEMO_API_PICTURE_MEMORY,
    DEMO_API_PICTURE_EMBEDDED,
    DEMO_API_PICTURE_FILE,
    DEMO_API_PICTURE_BROWSE,
    DEMO_API_PICTURE_CLEAR,
    DEMO_API_PICTURE_MODE,
    DEMO_API_PICTURE_ENABLED,
    DEMO_API_PICTURE_STYLE,
    DEMO_API_GIF_MEMORY,
    DEMO_API_GIF_EMBEDDED,
    DEMO_API_GIF_FILE,
    DEMO_API_GIF_CLEAR,
    DEMO_API_GIF_PLAY,
    DEMO_API_GIF_PAUSE,
    DEMO_API_GIF_STOP,
    DEMO_API_GIF_READ,
    DEMO_API_GIF_NEXT_FRAME,
    DEMO_API_GIF_SPEED,
    DEMO_API_GIF_FILL,
    DEMO_API_GIF_ENABLED,
    DEMO_API_GIF_VISIBLE,
    DEMO_API_DIALOG_MODAL,
    DEMO_API_DIALOG_ASYNC,
    DEMO_API_DIALOG_MODELESS,
    DEMO_API_DIALOG_CLOSE,
    DEMO_API_DIALOG_RESET,
    DEMO_API_CONTENT_ONE,
    DEMO_API_CONTENT_TWO,
    DEMO_API_CONTENT_THREE,
    DEMO_API_CONTENT_UNTITLED,
    DEMO_API_MESSAGE_INFO,
    DEMO_API_MESSAGE_OK_CANCEL,
    DEMO_API_MESSAGE_CONFIRM,
    DEMO_API_MESSAGE_WARNING,
    DEMO_API_MESSAGE_RETRY,
    DEMO_API_MESSAGE_ABORT,
    DEMO_API_FILE_OPEN,
    DEMO_API_FILE_MULTIPLE,
    DEMO_API_FILE_SAVE,
    DEMO_API_FILE_FOLDER,
    DEMO_API_DIALOG_COLOR,
    DEMO_API_ACTION_COUNT
} demo_api_action;

typedef struct demo_api demo_api;

/** @brief Out of memory data of the normal page handler. */
typedef struct demo_api_binding
{
    demo_api *api;
    demo_api_action action;
} demo_api_binding;

/** @brief Dedicated handler data released by the library. */
typedef struct demo_api_owned_context
{
    demo_api *api;
    int serial;
    int replace_self;
} demo_api_owned_context;

/** @brief The state of additional pages; lives until the application is deleted. */
struct demo_api
{
    demo_view *view;
    tkui_window *window;
    tkui_widget *edit, *edit_status, *read_only, *password, *limit;
    tkui_widget *range_slider, *range_progress, *range_status;
    tkui_widget *rating, *rating_status, *rating_read_only, *rating_clear_enabled;
    tkui_widget *ancestor, *nested_control, *enabled, *visible;
    tkui_widget *focus_samples[4], *focus_status;
    tkui_widget *layout_samples[3], *generic, *inspected, *inspector[7];
    tkui_widget *theme_sample, *theme_status, *lifecycle_status, *ownership_status;
    tkui_widget *window_status;
    tkui_widget *cancel_close, *owned_target;
    tkui_widget *picture, *picture_mode, *picture_enabled, *picture_style;
    tkui_widget *picture_path, *picture_status;
    tkui_widget *gif, *gif_path, *gif_status, *gif_enabled, *gif_visible;
    tkui_widget *dialog_status, *content_dialog_status, *modal_edit, *modeless_edit;
    tkui_widget *standard_dialog_status, *color_sample;
    tkui_window *companion, *owned_window, *modal_dialog, *modeless_dialog;
    tkui_theme_utf8 built_theme;
    demo_api_binding bindings[DEMO_API_ACTION_COUNT];
    int contexts_created, contexts_destroyed, handler_calls, last_serial, next_serial;
    tkui_status range_result;
    tkui_status range_app_result;
    tkui_status picture_result;
    const char *picture_source;
    tkui_status gif_result;
    const char *gif_source;
    int dialog_async_active;
    tkui_file_selection_utf8 file_selection;
    tkui_color_editor_options color_options;
};

/**
 * @brief Forwards the event to the API Demonstrator handler.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context An unused handler context; assume NULL.
 * @return No return value.
 */
static void demo_api_callback(tkui_event_utf8 *event, void *context);
/**
 * @brief Performs an API demonstrator action on the event data.
 * @param api Non-null, caller-owned state of the API demo.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @return No return value.
 */
static void demo_api_event(demo_api *api, tkui_event_utf8 *event);

/**
 * @brief Binds a common action to the data belonging to the demo state.
 * @param api Non-null, caller-owned state of the API demo.
 * @param widget The component to be tested or customised; not NULL, ownership remains with the application.
 * @param action A demonstration action associated with a component event.
 * @return No return value.
 */
static void demo_api_bind(demo_api *api, tkui_widget *widget, demo_api_action action)
{
    api->bindings[action].api = api;
    api->bindings[action].action = action;
    demo_remember_status(
        api->view, tkui_on_event_utf8(widget, demo_api_callback, &api->bindings[action], NULL));
}

/**
 * @brief Creates an action button without separately selecting the handler data.
 * @param api Non-null, caller-owned state of the API demo.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @param width Width in logical units 96 DPI or the special value layout.
 * @param action A demonstration action associated with a component event.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_api_button(
    demo_api *api, tkui_widget *parent, const char *text, int width, demo_api_action action)
{
    tkui_widget *button = demo_button_utf8(api->view, parent, text, width);
    demo_api_bind(api, button, action);
    return button;
}

/**
 * @brief Creates a title bar with the common application colors.
 * @param api Non-null, caller-owned state of the API demo.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param title Component header; non-NULL, null-ending string, ownership is not passed.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_api_panel(demo_api *api, tkui_widget *parent, const char *title)
{
    tkui_widget *panel = demo_appearance_add(
        api->view,
        demo_layout(api->view, tkui_column_layout(parent), TKUI_FILL, TKUI_AUTO, 5, 3),
        DEMO_PANEL);
    demo_font(api->view, demo_label_utf8(api->view, panel, title, TKUI_FILL, 22), 16);
    return panel;
}

/**
 * @brief Reads UTF-8 text without truncation into a fixed buffer.
 * @param widget The component to be tested or customised; not NULL, ownership remains with the application.
 * @param buffer The output buffer of the string with null ending; not NULL, belongs to the caller.
 * @param capacity The number of bytes available with NUL; zero prohibits writing.
 * @return No return value.
 */
static void demo_api_read_text(const tkui_widget *widget, char *buffer, size_t capacity)
{
    size_t required = tkui_get_text_utf8(widget, NULL, 0);
    if (!required || required > capacity || !tkui_get_text_utf8(widget, buffer, capacity))
    {
        static const char fallback[] = "<text does not fit>";
        size_t index = 0;
        while (index + 1 < capacity && fallback[index])
        {
            buffer[index] = fallback[index];
            ++index;
        }
        if (capacity)
        {
            buffer[index] = '\0';
        }
    }
}

/**
 * @brief Displays field settings read by public functions.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_edit(demo_api *api)
{
    char placeholder[4 * 96] = { 0 };
    char text[4 * 96] = { 0 };
    char selected[4 * 96] = { 0 };
    char message[4 * 768] = { 0 };
    int selection_start = 0;
    int selection_length = 0;
    memset(placeholder, 0, sizeof(placeholder));
    tkui_edit_line_get_placeholder_utf8(
        api->edit, placeholder, sizeof(placeholder) / sizeof(placeholder[0]));
    demo_api_read_text(api->edit, text, sizeof(text) / sizeof(text[0]));
    memset(selected, 0, sizeof(selected));
    tkui_edit_line_get_selected_text_utf8(
        api->edit, selected, sizeof(selected) / sizeof(selected[0]));
    tkui_edit_line_get_selection(api->edit, &selection_start, &selection_length);
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Read-only: %d   Password: %d   Maximum UTF-16 length: %d\n"
                     "Selection: %d + %d   Modified: %d   Can undo: %d   Selected: %s\n"
                     "Text (%u UTF-8 bytes including NUL): %s   Placeholder: %s",
                     tkui_edit_line_get_read_only(api->edit),
                     tkui_edit_line_get_password(api->edit),
                     tkui_edit_line_get_max_length(api->edit),
                     selection_start,
                     selection_length,
                     tkui_edit_line_get_modified(api->edit),
                     tkui_edit_line_can_undo(api->edit),
                     selected,
                     (unsigned)tkui_get_text_utf8(api->edit, NULL, 0),
                     text,
                     placeholder);
    demo_remember_status(api->view, tkui_set_text_utf8(api->edit_status, message));
}

/**
 * @brief Synchronizes two items with the same arbitrary range.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_range(demo_api *api)
{
    char message[256] = { 0 };
    tkui_set_value(api->range_progress, tkui_get_value(api->range_slider));
    demo_utf8_format(
        message,
        sizeof(message) / sizeof(message[0]),
        "Range: %d .. %d   Slider: %d   Progress: %d   Arrow step: %d   Page step: %d\n"
        "Range result=%d app_last_result=%d (OK=0, ARGUMENT=1); invalid ranges preserve values.",
        tkui_get_minimum(api->range_slider),
        tkui_get_maximum(api->range_slider),
        tkui_get_value(api->range_slider),
        tkui_get_value(api->range_progress),
        tkui_slider_get_single_step(api->range_slider),
        tkui_slider_get_page_step(api->range_slider),
        (int)api->range_result,
        (int)api->range_app_result);
    demo_remember_status(api->view, tkui_set_text_utf8(api->range_status, message));
}

/**
 * @brief Reads the evaluation after user selection or software change.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_rating(demo_api *api)
{
    char message[256] = { 0 };
    double value = tkui_rating_control_get_value(api->rating);
    if (value < 0.0)
    {
        demo_remember_status(
            api->view,
            tkui_set_text_utf8(api->rating_status,
                               "No user rating. The muted 3.5-star placeholder is shown."));
        return;
    }

    demo_utf8_format(
        message,
        sizeof(message) / sizeof(message[0]),
        "Your rating: %d / %d. Repeat a star or press Delete to clear; arrows/Home/End work.",
        (int)value,
        tkui_rating_control_get_max_rating(api->rating));
    demo_remember_status(api->view, tkui_set_text_utf8(api->rating_status, message));
}

/**
 * @brief Displays the state of the child and the rules for receiving keyboard input.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_state(demo_api *api)
{
    char message[256] = { 0 };
    demo_utf8_format(
        message,
        sizeof(message) / sizeof(message[0]),
        "Nested button: enabled=%d visible=%d   Text alignment=%d (left=0, center=1, right=2)\n"
        "Focused: NONE=%d TAB=%d CLICK=%d STRONG=%d   Policies: %d / %d / %d / %d",
        tkui_get_enabled(api->nested_control),
        tkui_get_visible(api->nested_control),
        (int)tkui_get_text_align(api->focus_samples[0]),
        tkui_has_focus(api->focus_samples[0]),
        tkui_has_focus(api->focus_samples[1]),
        tkui_has_focus(api->focus_samples[2]),
        tkui_has_focus(api->focus_samples[3]),
        (int)tkui_get_focus_policy(api->focus_samples[0]),
        (int)tkui_get_focus_policy(api->focus_samples[1]),
        (int)tkui_get_focus_policy(api->focus_samples[2]),
        (int)tkui_get_focus_policy(api->focus_samples[3]));
    demo_remember_status(api->view, tkui_set_text_utf8(api->focus_status, message));
}

/**
 * @brief Updates the inspector; the native handle is requested only for the top-level window.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_inspector(demo_api *api)
{
    static const char *kinds[] = { "Window",         "Column",       "Row",
                                   "Label",          "Button",       "Checkbox",
                                   "Edit line",      "Slider",       "Progress",
                                   "Spacer",         "Radio",        "ComboBox",
                                   "PictureBox",     "GIF",          "Badge",
                                   "ListView",       "TreeView",     "ProgressSpinner",
                                   "Calendar",       "RepeatButton", "HyperlinkButton",
                                   "DropDownButton", "SplitButton",  "ToggleSplitButton",
                                   "ToggleButton",   "ListBox",      "RatingControl",
                                   "ToggleSwitch",   "NumberBox",    "TabView",
                                   "TabViewItem" };
    tkui_widget *widget = api->inspected;
    tkui_widget_kind kind = tkui_get_kind(widget);
    tkui_layout layout = tkui_get_layout(widget);
    tkui_style_utf8 style = tkui_get_style_utf8(widget);
    tkui_rect bounds = tkui_get_bounds(widget);
    char text[4 * 256] = { 0 };
    char message[4 * 512] = { 0 };
    demo_api_read_text(widget, text, sizeof(text) / sizeof(text[0]));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Kind: %s (%d)   Text: %s   Required UTF-8 bytes: %u",
                     kind >= TKUI_WINDOW && kind <= TKUI_TAB_VIEW_ITEM ? kinds[kind] : "Invalid",
                     (int)kind,
                     text,
                     (unsigned)tkui_get_text_utf8(widget, NULL, 0));
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[0], message));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Layout: width=%d height=%d min=%d x %d grow=%d padding=%d gap=%d",
                     layout.width,
                     layout.height,
                     layout.min_width,
                     layout.min_height,
                     layout.grow,
                     layout.padding,
                     layout.gap);
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[1], message));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Style: mask=0x%02X background=#%06X text=#%06X border=#%06X",
                     style.override_mask,
                     (unsigned)style.background,
                     (unsigned)style.text,
                     (unsigned)style.border);
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[2], message));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Style sizes: padding=%d font=%d radius=%d   Alignment=%d   Checked=%d",
                     style.padding,
                     style.font_size,
                     style.radius,
                     (int)tkui_get_text_align(widget),
                     tkui_get_checked(widget));
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[3], message));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "States: enabled=%d visible=%d focus=%d focus policy=%d   Native window=%p",
                     tkui_get_enabled(widget),
                     tkui_get_visible(widget),
                     tkui_has_focus(widget),
                     (int)tkui_get_focus_policy(widget),
                     tkui_native_handle((tkui_widget *)api->window));
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[4], message));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Bounds (DIP): x=%d y=%d width=%d height=%d   App last result=%d",
                     bounds.x,
                     bounds.y,
                     bounds.width,
                     bounds.height,
                     (int)tkui_app_last_status(api->view->app));
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[5], message));
    demo_utf8_format(
        message,
        sizeof(message) / sizeof(message[0]),
        "Range=%d .. %d value=%d steps=%d / %d   Edit: read-only=%d password=%d max=%d",
        tkui_get_minimum(widget),
        tkui_get_maximum(widget),
        tkui_get_value(widget),
        tkui_slider_get_single_step(widget),
        tkui_slider_get_page_step(widget),
        tkui_edit_line_get_read_only(widget),
        tkui_edit_line_get_password(widget),
        tkui_edit_line_get_max_length(widget));
    demo_remember_status(api->view, tkui_set_text_utf8(api->inspector[6], message));
}

/**
 * @brief Displays the created palette without changing the entire application's layout.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_theme(demo_api *api)
{
    tkui_theme_utf8 current = tkui_app_theme_utf8(api->view->app);
    tkui_style_utf8 style;
    char message[4 * 384] = { 0 };
    unsigned contrast =
        (unsigned)(tkui_color_contrast(api->built_theme.background, api->built_theme.text) * 100.0);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_ALL;
    style.background = api->built_theme.background;
    style.text = api->built_theme.text;
    style.border = api->built_theme.accent;
    style.font_size = api->built_theme.font_size;
    style.padding = 8;
    style.radius = api->built_theme.radius;
    demo_remember_status(api->view, tkui_set_style_utf8(api->theme_sample, &style));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Built: background=#%06X accent=#%06X font=%s / %d contrast=%u.%02u:1\n"
                     "Application: background=#%06X accent=#%06X spacing=%d height=%d radius=%d",
                     (unsigned)api->built_theme.background,
                     (unsigned)api->built_theme.accent,
                     api->built_theme.font_family,
                     api->built_theme.font_size,
                     contrast / 100,
                     contrast % 100,
                     (unsigned)current.background,
                     (unsigned)current.accent,
                     current.spacing,
                     current.control_height,
                     current.radius);
    demo_remember_status(api->view, tkui_set_text_utf8(api->theme_status, message));
}

/**
 * @brief Refreshes counters only while the main window items exist.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_ownership(demo_api *api)
{
    char message[256] = { 0 };
    if (tkui_get_kind((tkui_widget *)api->window) != TKUI_WINDOW || !api->ownership_status)
    {
        return;
    }
    demo_utf8_format(
        message,
        sizeof(message) / sizeof(message[0]),
        "Owned contexts: allocated=%d destroyed=%d live=%d   Calls=%d last context=%d\n"
        "Replacement/removal releases old data. Self replacement releases after the callback.",
        api->contexts_created,
        api->contexts_destroyed,
        api->contexts_created - api->contexts_destroyed,
        api->handler_calls,
        api->last_serial);
    demo_remember_status(api->view, tkui_set_text_utf8(api->ownership_status, message));
}

/**
 * @brief Releases the context accepted by the library after active calls are completed.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_api_owned_destroy(void *context)
{
    demo_api_owned_context *owned = (demo_api_owned_context *)context;
    demo_api *api = owned->api;
    ++api->contexts_destroyed;
    tkui_free(owned);
    demo_api_refresh_ownership(api);
}

/**
 * @brief Assigns a handler with its own context.
 * @param api Non-null, caller-owned state of the API demo.
 * @param target Target component of the action; not NULL, ownership remains with the application.
 * @param replace_self A non-zero value overrides the handler during its own call.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_api_install_owned(demo_api *api, tkui_widget *target, int replace_self);

/**
 * @brief Demonstrates the replacement of a custom processor with a deferred release.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_api_owned_event(tkui_event_utf8 *event, void *context)
{
    demo_api_owned_context *owned = (demo_api_owned_context *)context;
    demo_api *api = owned->api;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    ++api->handler_calls;
    api->last_serial = owned->serial;
    if (owned->replace_self)
    {
        /* owned is still alive after the replacement: the library will release it when exiting this call. */
        demo_remember_status(api->view, demo_api_install_owned(api, event->source, 0));
    }
    demo_api_refresh_ownership(api);
}

/**
 * @brief Transfers ownership only after the new processor is successfully installed.
 * @param api Non-null, caller-owned state of the API demo.
 * @param target Target component of the action; not NULL, ownership remains with the application.
 * @param replace_self A non-zero value overrides the handler during its own call.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_api_install_owned(demo_api *api, tkui_widget *target, int replace_self)
{
    demo_api_owned_context *owned = (demo_api_owned_context *)tkui_alloc(sizeof(*owned));
    tkui_status result;
    if (!owned)
    {
        return TKUI_ERROR_MEMORY;
    }
    owned->api = api;
    owned->serial = ++api->next_serial;
    owned->replace_self = replace_self;
    result = tkui_on_event_utf8(target, demo_api_owned_event, owned, demo_api_owned_destroy);
    if (result != TKUI_OK)
    {
        tkui_free(owned);
        return result;
    }
    ++api->contexts_created;
    return TKUI_OK;
}

/**
 * @brief Passes events of the auxiliary windows to the general processing without changing the main processor.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_api_auxiliary_event(tkui_event_utf8 *event, void *context)
{
    demo_api_event((demo_api *)context, event);
}

/**
 * @brief Displays the pop-up window; isolated testing leaves it hidden.
 * @param window The script window is either NULL; ownership is not passed.
 * @return No return value.
 */
static void demo_api_show_window(tkui_window *window)
{
    if (window && demo_settings_enabled())
    {
        tkui_window_show(window);
    }
}

/**
 * @brief Creates a second window or displays the previously created one.
 * @param api Non-null, caller-owned state of the API demo.
 * @param owned_window A non-zero value gives the context responsibility for the window.
 * @return No return value.
 */
static void demo_api_create_window(demo_api *api, int owned_window)
{
    tkui_window **slot = owned_window ? &api->owned_window : &api->companion;
    tkui_widget *root, *button;
    tkui_status update_result;
    if (*slot)
    {
        demo_api_show_window(*slot);
        return;
    }
    *slot =
        tkui_window_create_utf8(api->view->app,
                                owned_window ? "API owned context window" : "API companion window",
                                440,
                                180);
    if (!*slot)
    {
        demo_remember_status(api->view, tkui_app_last_status(api->view->app));
        return;
    }
    update_result = tkui_window_begin_update(*slot);
    demo_remember_status(api->view, update_result);
    if (update_result != TKUI_OK)
    {
        return;
    }
    root = demo_layout(api->view, tkui_window_root(*slot), TKUI_FILL, TKUI_FILL, 16, 10);
    demo_label_utf8(api->view,
                    root,
                    owned_window ? "Closing this window releases its owned handler context."
                                 : "Hide, show, close or destroy this window from the main demo.",
                    TKUI_FILL,
                    56);
    demo_remember_status(
        api->view, tkui_on_event_utf8((tkui_widget *)*slot, demo_api_auxiliary_event, api, NULL));
    if (owned_window)
    {
        button = demo_button_utf8(api->view, root, "Run owned window handler", TKUI_FILL);
        demo_remember_status(api->view, demo_api_install_owned(api, button, 0));
    }
    demo_remember_status(api->view, tkui_window_end_update(*slot));
    demo_api_show_window(*slot);
}

/**
 * @brief Cleans the link before removing the window so that nested events do not use it.
 * @param slot Script window; active object, ownership is not transferred.
 * @return No return value.
 */
static void demo_api_destroy_window(tkui_window **slot)
{
    tkui_window *window = *slot;
    *slot = NULL;
    tkui_window_destroy(window);
}

/**
 * @brief Reads flags, client size, and limits of the help window.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_window(demo_api *api)
{
    char message[4 * 320] = { 0 };
    unsigned flags;
    int width = 0;
    int height = 0;
    int minimum_width = 0;
    int minimum_height = 0;
    int maximum_width = 0;
    int maximum_height = 0;
    if (!api->companion)
    {
        demo_remember_status(
            api->view,
            tkui_set_text_utf8(api->window_status,
                               "Create a companion to inspect its window properties."));
        return;
    }
    flags = tkui_window_get_flags(api->companion);
    tkui_window_get_client_size(api->companion, &width, &height);
    tkui_window_get_size_limits(
        api->companion, &minimum_width, &minimum_height, &maximum_width, &maximum_height);
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Client: %d x %d   Resizable: %d   Topmost: %d   Minimize: %d   Maximize: %d\n"
                     "Size limits: minimum %d x %d, maximum %d x %d (0 = unlimited).",
                     width,
                     height,
                     (flags & TKUI_WINDOW_RESIZABLE) != 0,
                     (flags & TKUI_WINDOW_TOPMOST) != 0,
                     (flags & TKUI_WINDOW_MINIMIZE_BUTTON) != 0,
                     (flags & TKUI_WINDOW_MAXIMIZE_BUTTON) != 0,
                     minimum_width,
                     minimum_height,
                     maximum_width,
                     maximum_height);
    demo_remember_status(api->view, tkui_set_text_utf8(api->window_status, message));
}

/**
 * @brief Returns the readable name of each standard output of the dialog.
 * @param result The API result or dialog exit code stored for demonstration.
 * @return Pointer to the static caption of the result; cannot be released.
 */
static const char *demo_api_dialog_result_name(tkui_dialog_result result)
{
    switch (result)
    {
        case TKUI_DIALOG_OK:
            return "OK";
        case TKUI_DIALOG_CANCEL:
            return "Cancel";
        case TKUI_DIALOG_ABORT:
            return "Abort";
        case TKUI_DIALOG_RETRY:
            return "Retry";
        case TKUI_DIALOG_IGNORE:
            return "Ignore";
        case TKUI_DIALOG_YES:
            return "Yes";
        case TKUI_DIALOG_NO:
            return "No";
        case TKUI_DIALOG_NONE:
        default:
            return "None";
    }
}

/**
 * @brief Returns the readable name of each standard output of the dialog.
 * @param result The API result or dialog exit code stored for demonstration.
 * @return Pointer to the static caption of the result; cannot be released.
 */
static const char *demo_api_dialog_result_name_utf8(tkui_dialog_result result)
{
    switch (result)
    {
        case TKUI_DIALOG_OK:
            return "OK";
        case TKUI_DIALOG_CANCEL:
            return "Cancel";
        case TKUI_DIALOG_ABORT:
            return "Abort";
        case TKUI_DIALOG_RETRY:
            return "Retry";
        case TKUI_DIALOG_IGNORE:
            return "Ignore";
        case TKUI_DIALOG_YES:
            return "Yes";
        case TKUI_DIALOG_NO:
            return "No";
        case TKUI_DIALOG_NONE:
        default:
            return "None";
    }
}

/**
 * @brief Shows the result and text of the saved or closing dialog.
 * @param api Non-null, caller-owned state of the API demo.
 * @param mode The name of the demo mode; non-NULL, string with null ending, ownership not
 *     passed.
 * @param result The API result or dialog exit code stored for demonstration.
 * @param edit Editor script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_api_dialog_status(demo_api *api,
                                   const char *mode,
                                   tkui_dialog_result result,
                                   const tkui_widget *edit)
{
    char text[4 * 128] = { 0 };
    char message[4 * 384] = { 0 };
    demo_api_read_text(edit, text, sizeof(text) / sizeof(text[0]));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "%s result: %s (%d)\nName: %s",
                     mode,
                     demo_api_dialog_result_name(result),
                     (int)result,
                     text);
    demo_remember_status(api->view, tkui_set_text_utf8(api->dialog_status, message));
}

/**
 * @brief Creates the same content of the modal and non-modal dialog.
 * @param api Non-null, caller-owned state of the API demo.
 * @param modal A non-zero value creates a modal version of the demonstration dialog.
 * @return Created application window; NULL on error; delete via tkui_window_destroy.
 */
static tkui_window *demo_api_create_dialog(demo_api *api, int modal)
{
    tkui_window **slot = modal ? &api->modal_dialog : &api->modeless_dialog;
    tkui_widget **edit = modal ? &api->modal_edit : &api->modeless_edit;
    tkui_widget *root, *row, *accept, *cancel;
    tkui_status update_result;
    if (*slot)
    {
        return *slot;
    }
    *slot = tkui_dialog_create_utf8(
        api->view->app, api->window, modal ? "API modal dialog" : "API modeless dialog", 520, 270);
    if (!*slot)
    {
        demo_remember_status(api->view, tkui_app_last_status(api->view->app));
        return NULL;
    }
    update_result = tkui_window_begin_update(*slot);
    demo_remember_status(api->view, update_result);
    if (update_result != TKUI_OK)
    {
        return NULL;
    }
    root = demo_layout(api->view, tkui_window_root(*slot), TKUI_FILL, TKUI_FILL, 18, 10);
    demo_label_utf8(api->view,
                    root,
                    modal ? "The owner waits for this dialog. OK accepts the name."
                          : "The owner remains usable while this dialog is open.",
                    TKUI_FILL,
                    40);
    *edit = demo_layout(api->view, tkui_edit_line_utf8(root, "Alpha-1"), TKUI_FILL, 38, 0, 0);
    demo_remember_status(api->view, tkui_edit_line_set_max_length(*edit, 96));
    demo_label_utf8(api->view,
                    root,
                    "Tab moves focus. Enter accepts; Escape or the title-bar X cancels.",
                    TKUI_FILL,
                    40);
    row = demo_layout(api->view, tkui_row_layout(root), TKUI_FILL, 38, 0, 8);
    demo_layout(api->view, tkui_spacer(row), TKUI_FILL, TKUI_FILL, 0, 0);
    accept = demo_button_utf8(api->view, row, "OK", 104);
    cancel = demo_button_utf8(api->view, row, "Cancel", 104);
    demo_remember_status(api->view, tkui_button_set_dialog_result(accept, TKUI_DIALOG_OK));
    demo_remember_status(api->view, tkui_button_set_dialog_result(cancel, TKUI_DIALOG_CANCEL));
    demo_remember_status(api->view, tkui_window_set_accept_button(*slot, accept));
    demo_remember_status(api->view, tkui_window_set_cancel_button(*slot, cancel));
    if (!modal)
    {
        demo_api_bind(api, accept, DEMO_API_DIALOG_CLOSE);
        demo_api_bind(api, cancel, DEMO_API_DIALOG_CLOSE);
    }
    demo_remember_status(
        api->view, tkui_on_event_utf8((tkui_widget *)*slot, demo_api_auxiliary_event, api, NULL));
    demo_remember_status(api->view, tkui_window_end_update(*slot));
    return *slot;
}

/**
 * @brief Returns after a result is selected, saving the dialog for re-display.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_show_modal_dialog(demo_api *api)
{
    tkui_window *dialog = demo_api_create_dialog(api, 1);
    tkui_dialog_result result;
    if (!dialog)
    {
        return;
    }
    result = tkui_window_show_dialog(dialog, api->window);
    demo_remember_status(api->view, tkui_app_last_status(api->view->app));
    /* A nested message loop could close the main window and destroy the child items. */
    if (tkui_get_kind((tkui_widget *)api->window) == TKUI_WINDOW && api->modal_dialog)
    {
        demo_api_dialog_status(api, "Modal", result, api->modal_edit);
    }
}

/**
 * @brief Launches a demo; the result comes in the demo_api persistent context.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_show_async_dialog(demo_api *api)
{
    tkui_window *dialog = demo_api_create_dialog(api, 1);
    tkui_status result;
    if (!dialog)
    {
        return;
    }
    /* The flag is set in advance: the completion can come before the return from show_dialog_async. */
    api->dialog_async_active = 1;
    result = tkui_window_show_dialog_async(dialog, api->window);
    demo_remember_status(api->view, result);
    if (result != TKUI_OK)
    {
        api->dialog_async_active = 0;
        return;
    }
    if (api->dialog_async_active && tkui_get_kind((tkui_widget *)api->window) == TKUI_WINDOW)
    {
        demo_remember_status(api->view,
                             tkui_set_text_utf8(api->dialog_status,
                                                "Async modal started: the call has returned.\n"
                                                "The result will arrive in TKUI_DIALOG_FINISHED."));
    }
}

/**
 * @brief Shows a short modal solution with UTF-8 captions and one to three buttons.
 * @param api Non-null, caller-owned state of the API demo.
 * @param action A demonstration action associated with a component event.
 * @return No return value.
 */
static void demo_api_show_content_dialog(demo_api *api, demo_api_action action)
{
    tkui_content_dialog_options_utf8 options;
    tkui_content_dialog_result result;
    const char *choice;
    char message[256] = { 0 };
    memset(&options, 0, sizeof(options));
    options.title = "All changes saved";
    options.content = "Your document is up to date. You can continue working.";
    options.close_button_text = "Close";
    options.default_button = TKUI_CONTENT_DIALOG_BUTTON_CLOSE;
    if (action == DEMO_API_CONTENT_TWO)
    {
        options.title = "Delete this document?";
        options.content = "The document will be moved to the recycle bin.";
        options.primary_button_text = "Delete";
        options.close_button_text = "Cancel";
    }
    else if (action == DEMO_API_CONTENT_THREE)
    {
        options.title = "Save your changes?";
        options.content = "Save the document before closing, or keep editing with Cancel.";
        options.primary_button_text = "Save";
        options.secondary_button_text = "Don't save";
        options.close_button_text = "Cancel";
        options.default_button = TKUI_CONTENT_DIALOG_BUTTON_PRIMARY;
    }
    else if (action == DEMO_API_CONTENT_UNTITLED)
    {
        options.title = NULL;
        options.content = "A short message can stand on its own without a title.";
    }
    result = tkui_content_dialog_show_utf8(api->view->app, api->window, &options);
    demo_remember_status(api->view, tkui_app_last_status(api->view->app));
    if (tkui_get_kind((tkui_widget *)api->window) != TKUI_WINDOW)
    {
        return;
    }
    choice = result == TKUI_CONTENT_DIALOG_PRIMARY     ? options.primary_button_text
             : result == TKUI_CONTENT_DIALOG_SECONDARY ? options.secondary_button_text
                                                       : options.close_button_text;
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Content dialog: %s (%d). %s",
                     choice,
                     (int)result,
                     options.title ? options.title : "No title");
    demo_remember_status(api->view, tkui_set_text_utf8(api->content_dialog_status, message));
}

/**
 * @brief Displays the default message and the selected result via the UTF-8 API.
 * @param api Non-null, caller-owned state of the API demo.
 * @param action A demonstration action associated with a component event.
 * @return No return value.
 */
static void demo_api_show_message(demo_api *api, demo_api_action action)
{
    tkui_message_box_buttons buttons = TKUI_MESSAGE_OK;
    tkui_message_box_icon icon = TKUI_MESSAGE_ICON_INFORMATION;
    const char *text = "The information dialog returns OK after acknowledgment.";
    const char *title = "Information";
    int default_button = 0;
    tkui_dialog_result result;
    char message[192] = { 0 };
    switch (action)
    {
        case DEMO_API_MESSAGE_OK_CANCEL:
            buttons = TKUI_MESSAGE_OK_CANCEL;
            icon = TKUI_MESSAGE_ICON_NONE;
            title = "Continue operation";
            text = "Continue with the operation? Cancel is the default button.";
            default_button = 1;
            break;
        case DEMO_API_MESSAGE_CONFIRM:
            buttons = TKUI_MESSAGE_YES_NO;
            icon = TKUI_MESSAGE_ICON_QUESTION;
            title = "Confirmation";
            text = "Accept the proposed change? No is the default button.";
            default_button = 1;
            break;
        case DEMO_API_MESSAGE_WARNING:
            buttons = TKUI_MESSAGE_YES_NO_CANCEL;
            icon = TKUI_MESSAGE_ICON_WARNING;
            title = "Unsaved changes";
            text =
                "Save the changes before closing?\nYes saves, No discards, Cancel keeps editing.";
            default_button = 2;
            break;
        case DEMO_API_MESSAGE_RETRY:
            buttons = TKUI_MESSAGE_RETRY_CANCEL;
            icon = TKUI_MESSAGE_ICON_ERROR;
            title = "Operation failed";
            text = "The operation could not complete. Retry it or cancel.";
            break;
        case DEMO_API_MESSAGE_ABORT:
            buttons = TKUI_MESSAGE_ABORT_RETRY_IGNORE;
            icon = TKUI_MESSAGE_ICON_ERROR;
            title = "Processing error";
            text = "Abort the operation, retry this step, or ignore the error.";
            break;
        default:
            break;
    }
    result = tkui_message_box_utf8(
        api->view->app, api->window, title, text, buttons, icon, default_button);
    demo_remember_status(api->view, tkui_app_last_status(api->view->app));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "%s: %s (%d). Keyboard focus returns to the owner after closing.",
                     title,
                     demo_api_dialog_result_name_utf8(result),
                     (int)result);
    demo_remember_status(api->view, tkui_set_text_utf8(api->standard_dialog_status, message));
}

/**
 * @brief Selects the UTF-8 path; Save does not save the contents of the file.
 * @param api Non-null, caller-owned state of the API demo.
 * @param action A demonstration action associated with a component event.
 * @return No return value.
 */
static void demo_api_show_file_dialog(demo_api *api, demo_api_action action)
{
    static const tkui_file_dialog_filter_utf8 filters[] = {
        { "Text documents (*.txt; *.md)", "*.txt;*.md" }, { "All files", "*.*" }
    };
    tkui_file_dialog_options_utf8 options;
    tkui_dialog_result result;
    const char *path;
    char *message;
    size_t capacity;
    memset(&options, 0, sizeof(options));
    options.mode = TKUI_FILE_DIALOG_OPEN;
    options.title = "Open a document";
    options.filters = filters;
    options.filter_count = sizeof(filters) / sizeof(filters[0]);
    options.filter_index = 0;
    switch (action)
    {
        case DEMO_API_FILE_MULTIPLE:
            options.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
            options.title = "Open multiple documents";
            break;
        case DEMO_API_FILE_SAVE:
            options.mode = TKUI_FILE_DIALOG_SAVE;
            options.title = "Choose a save destination";
            options.initial_file_name = "tactik-report.txt";
            options.default_extension = "txt";
            options.accept_label = "Choose destination";
            break;
        case DEMO_API_FILE_FOLDER:
            options.mode = TKUI_FILE_DIALOG_FOLDER;
            options.title = "Choose a working folder";
            options.filters = NULL;
            options.filter_count = 0;
            options.filter_index = 0;
            break;
        default:
            break;
    }
    result =
        tkui_file_dialog_show_utf8(api->view->app, api->window, &options, &api->file_selection);
    demo_remember_status(api->view, tkui_app_last_status(api->view->app));
    /* The path is preserved in its entirety; the reserve covers the number fields and the result captions. */
    path = api->file_selection.path_count ? api->file_selection.paths[0] : "";
    capacity = strlen(path);
    if (capacity > SIZE_MAX - 192)
    {
        demo_remember_status(api->view, TKUI_ERROR_MEMORY);
        return;
    }
    capacity += 192;
    message = (char *)tkui_alloc(capacity);
    if (!message)
    {
        demo_remember_status(api->view, TKUI_ERROR_MEMORY);
        return;
    }
    demo_utf8_format(message,
                     capacity,
                     "File dialog: %s   Paths: %u   Filter: %u\n%s%s",
                     demo_api_dialog_result_name_utf8(result),
                     (unsigned)api->file_selection.path_count,
                     api->file_selection.filter_index,
                     result == TKUI_DIALOG_CANCEL ? "Previous selection preserved. " : "",
                     path);
    demo_remember_status(api->view, tkui_set_text_utf8(api->standard_dialog_status, message));
    tkui_free(message);
}

/**
 * @brief Opens the shared editor and reports the confirmed color or gradient.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_show_color_dialog(demo_api *api)
{
    tkui_dialog_result result =
        tkui_color_editor_show(api->view->app, api->window, &api->color_options);
    tkui_style_utf8 style;
    char message[192] = { 0 };
    demo_remember_status(api->view, tkui_app_last_status(api->view->app));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_BACKGROUND;
    style.background = api->color_options.solid.color;
    demo_remember_status(api->view, tkui_set_style_utf8(api->color_sample, &style));
    if (api->color_options.edit_gradient)
    {
        demo_utf8_format(message,
                         sizeof(message),
                         "Color editor: %s   Gradient with %d stops",
                         demo_api_dialog_result_name_utf8(result),
                         api->color_options.stop_count);
    }
    else
    {
        demo_utf8_format(message,
                         sizeof(message),
                         "Color editor: %s   #%06X at %d%% opacity",
                         demo_api_dialog_result_name_utf8(result),
                         (unsigned)api->color_options.solid.color,
                         api->color_options.opacity);
    }
    demo_remember_status(api->view, tkui_set_text_utf8(api->standard_dialog_status, message));
}

/**
 * @brief Apply a built-in theme with a valid custom layout attribute.
 * @param api Non-null, caller-owned state of the API demo.
 * @param theme The theme's palette and metrics; not NULL, used without ownership transfer.
 * @return No return value.
 */
static void demo_api_apply_theme(demo_api *api, const tkui_theme_utf8 *theme)
{
    int previous_custom = api->view->custom_theme;
    tkui_status result;
    api->view->custom_theme = 1;
    result = tkui_app_set_theme_utf8(api->view->app, theme);
    if (result != TKUI_OK)
    {
        api->view->custom_theme = previous_custom;
    }
    demo_remember_status(api->view, result);
}

/**
 * @brief Changes both ranges and slider steps in one demonstration operation.
 * @param api Non-null, caller-owned state of the API demo.
 * @param minimum Lower limit of the range.
 * @param maximum Upper limit of the range.
 * @param step The step size of the demonstration value change.
 * @param page Index of the selected page, starting from zero.
 * @return No return value.
 */
static void demo_api_set_range(demo_api *api, int minimum, int maximum, int step, int page)
{
    api->range_result = tkui_set_range(api->range_slider, minimum, maximum);
    api->range_app_result = tkui_app_last_status(api->view->app);
    demo_remember_status(api->view, api->range_result);
    demo_remember_status(api->view, tkui_set_range(api->range_progress, minimum, maximum));
    demo_remember_status(api->view, tkui_slider_set_steps(api->range_slider, step, page));
    demo_api_refresh_range(api);
}

/**
 * @brief Shows the source, original sizes and the result of the last image operation.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_picture(demo_api *api)
{
    static const char *modes[] = { "Normal", "Stretch", "Auto size", "Center", "Zoom", "Fill" };
    int width = 0;
    int height = 0;
    tkui_picture_size_mode mode = tkui_picture_box_get_size_mode(api->picture);
    char message[256] = { 0 };
    tkui_picture_box_get_image_size(api->picture, &width, &height);
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Source: %s   Original pixels: %d x %d   Mode: %s   Last result: %d",
                     api->picture_source ? api->picture_source : "None",
                     width,
                     height,
                     modes[mode],
                     (int)api->picture_result);
    demo_remember_status(api->view, tkui_set_text_utf8(api->picture_status, message));
}

/**
 * @brief Passes the common native BMP bytes to the public loader from memory without the SDK.
 * @param api Non-null, caller-owned state of the API demo.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_api_picture_memory(demo_api *api)
{
    return tkui_picture_box_load_memory(api->picture, demo_picture_bytes, demo_picture_size);
}

/**
 * @brief Shows frame, speed and status of GIF without a separate demo timer.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_refresh_gif(demo_api *api)
{
    static const char *states[] = { "Stopped", "Playing", "Paused" };
    char message[256] = { 0 };
    int width = 0;
    int height = 0;
    tkui_animation_state state = tkui_gif_animation_get_requested_playback_state(api->gif);
    tkui_gif_animation_get_image_size(api->gif, &width, &height);
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "GIF source: %s   Canvas: %d x %d   Frames: %d   Frame: %d\n"
                     "State: %s   Running: %d   Speed: %d%%   Last result: %d",
                     api->gif_source ? api->gif_source : "None",
                     width,
                     height,
                     tkui_gif_animation_get_frame_count(api->gif),
                     tkui_gif_animation_get_frame_index(api->gif),
                     states[state],
                     tkui_gif_animation_is_playing(api->gif),
                     tkui_gif_animation_get_speed(api->gif),
                     (int)api->gif_result);
    demo_remember_status(api->view, tkui_set_text_utf8(api->gif_status, message));
}

/**
 * @brief Passes the common native bytes without system resources to the GIF loader.
 * @param api Non-null, caller-owned state of the API demo.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_api_gif_memory(demo_api *api)
{
    return tkui_gif_animation_load_memory(api->gif, demo_animation_bytes, demo_animation_size);
}

/**
 * @brief Loads GIF by UTF-8 path from a separate field; error saves animation.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_gif_file(demo_api *api)
{
    size_t count = tkui_get_text_utf8(api->gif_path, NULL, 0);
    char *path;
    if (!count || count > SIZE_MAX / sizeof(*path))
    {
        api->gif_result = TKUI_ERROR_ARGUMENT;
        return;
    }
    path = (char *)tkui_alloc(count * sizeof(*path));
    if (!path)
    {
        api->gif_result = TKUI_ERROR_MEMORY;
        return;
    }
    if (!tkui_get_text_utf8(api->gif_path, path, count))
    {
        api->gif_result = TKUI_ERROR_ARGUMENT;
        tkui_free(path);
        return;
    }
    api->gif_result = tkui_gif_animation_load_file_utf8(api->gif, path);
    tkui_free(path);
    if (api->gif_result == TKUI_OK)
    {
        api->gif_source = "File";
    }
}

/**
 * @brief Loads path from input field; error saves previous image.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_picture_file(demo_api *api)
{
    size_t count = tkui_get_text_utf8(api->picture_path, NULL, 0);
    char *path;
    if (!count || count > SIZE_MAX / sizeof(*path))
    {
        api->picture_result = TKUI_ERROR_ARGUMENT;
        return;
    }
    path = (char *)tkui_alloc(count * sizeof(*path));
    if (!path)
    {
        api->picture_result = TKUI_ERROR_MEMORY;
        return;
    }
    if (!tkui_get_text_utf8(api->picture_path, path, count))
    {
        api->picture_result = TKUI_ERROR_ARGUMENT;
        tkui_free(path);
        return;
    }
    api->picture_result = tkui_picture_box_load_file_utf8(api->picture, path);
    tkui_free(path);
    if (api->picture_result == TKUI_OK)
    {
        api->picture_source = "File";
    }
}

/**
 * @brief Selects the stb_image image by UTF-8 path without changing the current directory.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_picture_browse(demo_api *api)
{
    static const tkui_file_dialog_filter_utf8 filters[] = {
        { "All supported images", "*.bmp;*.png;*.jpg;*.jpeg;*.jpe;*.jfif;*.gif" },
        { "Bitmap (*.bmp)", "*.bmp" },
        { "PNG (*.png)", "*.png" },
        { "JPEG (*.jpg; *.jpeg; *.jpe; *.jfif)", "*.jpg;*.jpeg;*.jpe;*.jfif" },
        { "GIF (*.gif)", "*.gif" },
        { "All files", "*.*" }
    };
    tkui_file_dialog_options_utf8 options;
    tkui_file_selection_utf8 selection;
    tkui_dialog_result result;
    memset(&options, 0, sizeof(options));
    memset(&selection, 0, sizeof(selection));
    options.title = "Open an image";
    options.filters = filters;
    options.filter_count = sizeof(filters) / sizeof(filters[0]);
    result = tkui_file_dialog_show_utf8(api->view->app, api->window, &options, &selection);
    demo_remember_status(api->view, tkui_app_last_status(api->view->app));
    if (result == TKUI_DIALOG_OK && selection.path_count)
    {
        demo_remember_status(api->view, tkui_set_text_utf8(api->picture_path, selection.paths[0]));
        demo_api_picture_file(api);
    }
    tkui_file_selection_clear_utf8(&selection);
}

/**
 * @brief Rereads the information of the active tab after selecting or modifying its items.
 * @param api The built scene; not NULL, belongs to the calling code.
 * @return Returns nothing; writes update errors to the demo state.
 */
static void demo_api_refresh_page(demo_api *api)
{
    int page = tkui_tab_view_get_current_index(api->view->pages_parent);
    tkui_status status;
    if (page < DEMO_INPUT_PAGE || page > DEMO_PICTURES_PAGE)
    {
        return;
    }

    /* All tab captions are changed in one placement pass. */
    status = tkui_window_begin_update(api->window);
    demo_remember_status(api->view, status);
    if (status != TKUI_OK)
    {
        return;
    }
    switch (page)
    {
        case DEMO_INPUT_PAGE:
            demo_api_refresh_edit(api);
            demo_api_refresh_state(api);
            break;
        case DEMO_INSPECTOR_PAGE:
            demo_api_refresh_inspector(api);
            break;
        case DEMO_LIFECYCLE_PAGE:
            demo_api_refresh_theme(api);
            demo_api_refresh_ownership(api);
            demo_api_refresh_window(api);
            break;
        case DEMO_PICTURES_PAGE:
            demo_api_refresh_picture(api);
            demo_api_refresh_gif(api);
            break;
    }
    demo_remember_status(api->view, tkui_window_end_update(api->window));
}

/**
 * @brief Performs an action and updates the information on the active tab.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_api_callback(tkui_event_utf8 *event, void *context)
{
    demo_api_binding *binding = (demo_api_binding *)context;
    demo_api *api = binding->api;
    tkui_style_utf8 style;
    tkui_layout layout;
    tkui_status update_result;
    int updating;
    int index;
    if (event->type != TKUI_CLICK && event->type != TKUI_CHANGE)
    {
        return;
    }
    /* Dialogs handle a nested message loop outside the hosting package. */
    updating =
        binding->action != DEMO_API_DIALOG_MODAL && binding->action != DEMO_API_DIALOG_ASYNC &&
        binding->action != DEMO_API_WINDOW_CLOSE &&
        (binding->action < DEMO_API_CONTENT_ONE || binding->action > DEMO_API_CONTENT_UNTITLED) &&
        binding->action != DEMO_API_PICTURE_BROWSE &&
        (binding->action < DEMO_API_MESSAGE_INFO || binding->action > DEMO_API_DIALOG_COLOR);
    if (updating)
    {
        update_result = tkui_window_begin_update(api->window);
        demo_remember_status(api->view, update_result);
        if (update_result != TKUI_OK)
        {
            return;
        }
    }
    switch (binding->action)
    {
        case DEMO_API_READ_ONLY:
            demo_remember_status(
                api->view,
                tkui_edit_line_set_read_only(api->edit, tkui_get_checked(api->read_only)));
            break;
        case DEMO_API_PASSWORD:
            demo_remember_status(
                api->view, tkui_edit_line_set_password(api->edit, tkui_get_checked(api->password)));
            break;
        case DEMO_API_LIMIT:
            demo_remember_status(
                api->view,
                tkui_edit_line_set_max_length(api->edit, tkui_get_checked(api->limit) ? 8 : 64));
            break;
        case DEMO_API_SELECT_ALL:
            tkui_focus(api->edit);
            demo_remember_status(api->view, tkui_edit_line_select_all(api->edit));
            break;
        case DEMO_API_FILL_TEXT:
            demo_remember_status(api->view,
                                 tkui_set_text_utf8(api->edit, "Programmatic text: Hello!"));
            break;
        case DEMO_API_CLEAR_TEXT:
            demo_remember_status(api->view, tkui_set_text_utf8(api->edit, ""));
            break;
        case DEMO_API_READ_EDIT:
            break;
        case DEMO_API_SELECT_WORD:
            tkui_focus(api->edit);
            demo_remember_status(api->view, tkui_edit_line_set_selection(api->edit, 0, 8));
            break;
        case DEMO_API_REPLACE_SELECTION:
            demo_remember_status(api->view,
                                 tkui_edit_line_replace_selection_utf8(api->edit, "Updated text"));
            break;
        case DEMO_API_COPY:
            demo_remember_status(api->view, tkui_edit_line_copy(api->edit));
            break;
        case DEMO_API_CUT:
            demo_remember_status(api->view, tkui_edit_line_cut(api->edit));
            break;
        case DEMO_API_PASTE:
            demo_remember_status(api->view, tkui_edit_line_paste(api->edit));
            break;
        case DEMO_API_UNDO:
            demo_remember_status(api->view, tkui_edit_line_undo(api->edit));
            break;
        case DEMO_API_MARK_SAVED:
            demo_remember_status(api->view, tkui_edit_line_set_modified(api->edit, 0));
            break;
        case DEMO_API_RANGE_CHANGE:
            demo_api_refresh_range(api);
            break;
        case DEMO_API_NEGATIVE_RANGE:
            demo_api_set_range(api, -50, 50, 2, 10);
            break;
        case DEMO_API_POSITIVE_RANGE:
            demo_api_set_range(api, 100, 500, 25, 100);
            break;
        case DEMO_API_SINGLE_RANGE:
            demo_api_set_range(api, 7, 7, 1, 10);
            break;
        case DEMO_API_CLAMP_VALUE:
            tkui_set_value(api->range_slider, 1000);
            demo_api_refresh_range(api);
            break;
        case DEMO_API_INVALID_RANGE:
            api->range_result = tkui_set_range(api->range_slider, 50, -50);
            api->range_app_result = tkui_app_last_status(api->view->app);
            demo_api_refresh_range(api);
            break;
        case DEMO_API_RATING_CHANGE:
            demo_api_refresh_rating(api);
            break;
        case DEMO_API_RATING_CLEAR:
            demo_remember_status(api->view, tkui_rating_control_set_value(api->rating, -1.0));
            demo_api_refresh_rating(api);
            break;
        case DEMO_API_RATING_READ_ONLY:
            demo_remember_status(api->view,
                                 tkui_rating_control_set_read_only(
                                     api->rating, tkui_get_checked(api->rating_read_only)));
            break;
        case DEMO_API_RATING_CLEAR_ENABLED:
            demo_remember_status(api->view,
                                 tkui_rating_control_set_clear_enabled(
                                     api->rating, tkui_get_checked(api->rating_clear_enabled)));
            break;
        case DEMO_API_ANCESTOR_ENABLED:
            tkui_set_enabled(api->ancestor, tkui_get_checked(api->enabled));
            break;
        case DEMO_API_ANCESTOR_VISIBLE:
            tkui_set_visible(api->ancestor, tkui_get_checked(api->visible));
            break;
        case DEMO_API_FOCUS_NONE:
        case DEMO_API_FOCUS_TAB:
        case DEMO_API_FOCUS_CLICK:
        case DEMO_API_FOCUS_STRONG:
            break;
        case DEMO_API_EXPLICIT_FOCUS:
            tkui_focus(api->focus_samples[TKUI_FOCUS_NONE]);
            break;
        case DEMO_API_ALIGNMENT:
            demo_remember_status(
                api->view,
                tkui_set_text_align(
                    api->focus_samples[0],
                    (tkui_text_align)((tkui_get_text_align(api->focus_samples[0]) + 1) % 3)));
            break;
        case DEMO_API_READ_STATE:
            break;
        case DEMO_API_APPLY_STYLE:
            memset(&style, 0, sizeof(style));
            style.override_mask = TKUI_STYLE_ALL;
            style.background = 0x234263;
            style.text = 0xFFFFFF;
            style.border = 0x6EACDD;
            style.padding = 12;
            style.font_size = 21;
            style.radius = 14;
            demo_remember_status(api->view, tkui_set_style_utf8(api->generic, &style));
            api->inspected = api->generic;
            break;
        case DEMO_API_CLEAR_STYLE:
            memset(&style, 0, sizeof(style));
            demo_remember_status(api->view, tkui_set_style_utf8(api->generic, &style));
            api->inspected = api->generic;
            break;
        case DEMO_API_DEFAULT_LAYOUT:
            layout = tkui_layout_default();
            demo_remember_status(api->view, tkui_set_layout(api->generic, &layout));
            api->inspected = api->generic;
            break;
        case DEMO_API_WEIGHTED_LAYOUT:
            for (index = 1; index < 3; ++index)
            {
                layout = tkui_get_layout(api->layout_samples[index]);
                layout.grow = layout.grow == index ? 3 - index : index;
                demo_remember_status(api->view,
                                     tkui_set_layout(api->layout_samples[index], &layout));
            }
            api->inspected = api->layout_samples[1];
            tkui_window_update_layout(api->window);
            break;
        case DEMO_API_INSPECT_EDIT:
            api->inspected = api->edit;
            break;
        case DEMO_API_INSPECT_RANGE:
            api->inspected = api->range_slider;
            break;
        case DEMO_API_INSPECT_ANCESTOR:
            api->inspected = api->nested_control;
            break;
        case DEMO_API_INSPECT_STYLE:
            api->inspected = api->generic;
            break;
        case DEMO_API_INSPECT_WINDOW:
            api->inspected = (tkui_widget *)api->window;
            break;
        case DEMO_API_INSPECT_REFRESH:
            tkui_window_update_layout(api->window);
            break;
        case DEMO_API_BUILD_LIGHT:
            tkui_theme_light_utf8(&api->built_theme);
            break;
        case DEMO_API_BUILD_DARK:
            tkui_theme_dark_utf8(&api->built_theme);
            break;
        case DEMO_API_BUILD_SYSTEM:
            tkui_theme_system_utf8(&api->built_theme);
            break;
        case DEMO_API_BUILD_CONTRAST:
            tkui_theme_high_contrast_utf8(&api->built_theme);
            break;
        case DEMO_API_APPLY_BUILT_THEME:
            demo_api_apply_theme(api, &api->built_theme);
            break;
        case DEMO_API_CUSTOM_THEME:
            api->built_theme = tkui_app_theme_utf8(api->view->app);
            api->built_theme.accent = 0x7950D8;
            api->built_theme.accent_text = 0xFFFFFF;
            api->built_theme.hover = 0x8C64E8;
            api->built_theme.pressed = 0x6235B5;
            api->built_theme.focus = 0x7950D8;
            {
                static const char font_family[] = "Tahoma";
                unsigned character;
                for (character = 0; character < sizeof(font_family) / sizeof(font_family[0]);
                     ++character)
                {
                    api->built_theme.font_family[character] = font_family[character];
                }
            }
            api->built_theme.font_size = 15;
            api->built_theme.spacing = 10;
            api->built_theme.control_height = 36;
            api->built_theme.radius = 8;
            demo_api_apply_theme(api, &api->built_theme);
            break;
        case DEMO_API_RESTORE_THEME:
            demo_remember_status(api->view,
                                 demo_apply_preset(api->view, api->view->preset, api->view->mode));
            break;
        case DEMO_API_WINDOW_CREATE:
            demo_api_create_window(api, 0);
            demo_remember_status(
                api->view,
                tkui_set_text_utf8(api->lifecycle_status, "Companion created and shown."));
            break;
        case DEMO_API_WINDOW_SHOW:
            if (api->companion)
            {
                demo_api_show_window(api->companion);
            }
            break;
        case DEMO_API_WINDOW_HIDE:
            tkui_set_visible((tkui_widget *)api->companion, 0);
            break;
        case DEMO_API_WINDOW_DESTROY:
            demo_api_destroy_window(&api->companion);
            demo_remember_status(
                api->view,
                tkui_set_text_utf8(api->lifecycle_status,
                                   "Companion destroyed directly; no close event is emitted."));
            break;
        case DEMO_API_WINDOW_CLOSE:
            if (api->companion)
            {
                /* The general request immediately delivers TKUI_CLOSE and preserves the handler veto. */
                demo_remember_status(api->view, tkui_window_close(api->companion));
            }
            else
            {
                demo_remember_status(
                    api->view,
                    tkui_set_text_utf8(api->lifecycle_status, "Create a companion first."));
            }
            break;
        case DEMO_API_WINDOW_RESIZABLE:
        case DEMO_API_WINDOW_TOPMOST:
        case DEMO_API_WINDOW_TITLE_BUTTONS:
            if (api->companion)
            {
                unsigned flag = TKUI_WINDOW_TOPMOST;
                unsigned flags = tkui_window_get_flags(api->companion);
                if (binding->action == DEMO_API_WINDOW_RESIZABLE)
                {
                    flag = TKUI_WINDOW_RESIZABLE;
                }
                else if (binding->action == DEMO_API_WINDOW_TITLE_BUTTONS)
                {
                    flag = TKUI_WINDOW_MINIMIZE_BUTTON | TKUI_WINDOW_MAXIMIZE_BUTTON;
                }
                demo_remember_status(api->view,
                                     tkui_window_set_flags(api->companion, flags ^ flag));
            }
            break;
        case DEMO_API_WINDOW_CLIENT_SIZE:
            if (api->companion)
            {
                demo_remember_status(api->view,
                                     tkui_window_set_client_size(api->companion, 540, 240));
            }
            break;
        case DEMO_API_WINDOW_LIMITS:
            if (api->companion)
            {
                int minimum_width = 0;
                int minimum_height = 0;
                int maximum_width = 0;
                int maximum_height = 0;
                tkui_window_get_size_limits(api->companion,
                                            &minimum_width,
                                            &minimum_height,
                                            &maximum_width,
                                            &maximum_height);
                demo_remember_status(
                    api->view,
                    minimum_width
                        ? tkui_window_set_size_limits(api->companion, 0, 0, 0, 0)
                        : tkui_window_set_size_limits(api->companion, 400, 180, 700, 400));
            }
            break;
        case DEMO_API_DIALOG_MODAL:
            demo_api_show_modal_dialog(api);
            break;
        case DEMO_API_DIALOG_ASYNC:
            demo_api_show_async_dialog(api);
            break;
        case DEMO_API_DIALOG_MODELESS:
            demo_api_show_window(demo_api_create_dialog(api, 0));
            demo_remember_status(
                api->view,
                tkui_set_text_utf8(api->dialog_status,
                                   "Modeless dialog shown. You can continue using the owner."));
            break;
        case DEMO_API_DIALOG_CLOSE:
            if (api->modeless_dialog)
            {
                demo_remember_status(api->view, tkui_window_close(api->modeless_dialog));
            }
            break;
        case DEMO_API_DIALOG_RESET:
            demo_api_destroy_window(&api->modal_dialog);
            api->modal_edit = NULL;
            api->dialog_async_active = 0;
            demo_remember_status(
                api->view,
                tkui_set_text_utf8(api->dialog_status,
                                   "Modal dialog destroyed. The next show creates a new one."));
            break;
        case DEMO_API_CONTENT_ONE:
        case DEMO_API_CONTENT_TWO:
        case DEMO_API_CONTENT_THREE:
        case DEMO_API_CONTENT_UNTITLED:
            demo_api_show_content_dialog(api, binding->action);
            break;
        case DEMO_API_MESSAGE_INFO:
        case DEMO_API_MESSAGE_OK_CANCEL:
        case DEMO_API_MESSAGE_CONFIRM:
        case DEMO_API_MESSAGE_WARNING:
        case DEMO_API_MESSAGE_RETRY:
        case DEMO_API_MESSAGE_ABORT:
            demo_api_show_message(api, binding->action);
            break;
        case DEMO_API_FILE_OPEN:
        case DEMO_API_FILE_MULTIPLE:
        case DEMO_API_FILE_SAVE:
        case DEMO_API_FILE_FOLDER:
            demo_api_show_file_dialog(api, binding->action);
            break;
        case DEMO_API_DIALOG_COLOR:
            demo_api_show_color_dialog(api);
            break;
        case DEMO_API_QUIT:
            tkui_app_quit(api->view->app, 0);
            break;
        case DEMO_API_CANCEL_CLOSE:
            demo_remember_status(
                api->view,
                tkui_set_text_utf8(api->lifecycle_status,
                                   tkui_get_checked(api->cancel_close)
                                       ? "Close requests will be canceled for the companion window."
                                       : "Close requests will be accepted."));
            break;
        case DEMO_API_HANDLER_INSTALL:
        case DEMO_API_HANDLER_REPLACE:
            demo_remember_status(api->view, demo_api_install_owned(api, api->owned_target, 0));
            break;
        case DEMO_API_HANDLER_REMOVE:
            demo_remember_status(api->view,
                                 tkui_on_event_utf8(api->owned_target, NULL, NULL, NULL));
            break;
        case DEMO_API_HANDLER_SELF_REPLACE:
            demo_remember_status(api->view, demo_api_install_owned(api, api->owned_target, 1));
            break;
        case DEMO_API_OWNED_WINDOW_CREATE:
            demo_api_create_window(api, 1);
            break;
        case DEMO_API_OWNED_WINDOW_DESTROY:
            demo_api_destroy_window(&api->owned_window);
            break;
        case DEMO_API_READ_COUNTERS:
        case DEMO_API_ACTION_COUNT:
            break;
        case DEMO_API_PICTURE_MEMORY:
            api->picture_result = demo_api_picture_memory(api);
            if (api->picture_result == TKUI_OK)
            {
                api->picture_source = "Memory";
            }
            break;
        case DEMO_API_PICTURE_EMBEDDED:
            api->picture_result =
                tkui_picture_box_load_memory(api->picture, demo_picture_bytes, demo_picture_size);
            if (api->picture_result == TKUI_OK)
            {
                api->picture_source = "Embedded";
            }
            break;
        case DEMO_API_PICTURE_FILE:
            demo_api_picture_file(api);
            break;
        case DEMO_API_PICTURE_BROWSE:
            demo_api_picture_browse(api);
            break;
        case DEMO_API_PICTURE_CLEAR:
            api->picture_result = tkui_picture_box_clear(api->picture);
            if (api->picture_result == TKUI_OK)
            {
                api->picture_source = "None";
            }
            break;
        case DEMO_API_PICTURE_MODE:
            index = tkui_combo_box_get_current_index(api->picture_mode);
            if (index >= TKUI_PICTURE_NORMAL && index <= TKUI_PICTURE_FILL)
            {
                api->picture_result =
                    tkui_picture_box_set_size_mode(api->picture, (tkui_picture_size_mode)index);
            }
            break;
        case DEMO_API_PICTURE_ENABLED:
            tkui_set_enabled(api->picture, tkui_get_checked(api->picture_enabled));
            break;
        case DEMO_API_PICTURE_STYLE:
            memset(&style, 0, sizeof(style));
            if (tkui_get_checked(api->picture_style))
            {
                style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER |
                                      TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
                style.background = 0x243547;
                style.border = 0x7A8FA7;
                style.padding = 12;
                style.radius = 18;
            }
            api->picture_result = tkui_set_style_utf8(api->picture, &style);
            break;
        case DEMO_API_GIF_MEMORY:
            api->gif_result = demo_api_gif_memory(api);
            if (api->gif_result == TKUI_OK)
            {
                api->gif_source = "Memory";
            }
            break;
        case DEMO_API_GIF_EMBEDDED:
            api->gif_result =
                tkui_gif_animation_load_memory(api->gif, demo_animation_bytes, demo_animation_size);
            if (api->gif_result == TKUI_OK)
            {
                api->gif_source = "Embedded";
            }
            break;
        case DEMO_API_GIF_FILE:
            demo_api_gif_file(api);
            break;
        case DEMO_API_GIF_CLEAR:
            api->gif_result = tkui_gif_animation_clear(api->gif);
            if (api->gif_result == TKUI_OK)
            {
                api->gif_source = "None";
            }
            break;
        case DEMO_API_GIF_PLAY:
            api->gif_result = tkui_gif_animation_play(api->gif);
            break;
        case DEMO_API_GIF_PAUSE:
            api->gif_result = tkui_gif_animation_pause(api->gif);
            break;
        case DEMO_API_GIF_STOP:
            api->gif_result = tkui_gif_animation_stop(api->gif);
            break;
        case DEMO_API_GIF_READ:
            break;
        case DEMO_API_GIF_NEXT_FRAME:
            index = tkui_gif_animation_get_frame_count(api->gif);
            if (index > 0)
            {
                api->gif_result = tkui_gif_animation_set_frame_index(
                    api->gif, (tkui_gif_animation_get_frame_index(api->gif) + 1) % index);
            }
            break;
        case DEMO_API_GIF_SPEED:
            index = tkui_gif_animation_get_speed(api->gif);
            api->gif_result = tkui_gif_animation_set_speed(
                api->gif, index == 100 ? 200 : (index == 200 ? 50 : 100));
            break;
        case DEMO_API_GIF_FILL:
            api->gif_result = tkui_gif_animation_set_size_mode(
                api->gif,
                tkui_gif_animation_get_size_mode(api->gif) == TKUI_PICTURE_FILL
                    ? TKUI_PICTURE_ZOOM
                    : TKUI_PICTURE_FILL);
            break;
        case DEMO_API_GIF_ENABLED:
            tkui_set_enabled(api->gif, tkui_get_checked(api->gif_enabled));
            break;
        case DEMO_API_GIF_VISIBLE:
            tkui_set_visible(api->gif, tkui_get_checked(api->gif_visible));
            break;
    }
    if (updating)
    {
        demo_remember_status(api->view, tkui_window_end_update(api->window));
    }
    /* The inspector reads the already applied placement after the action is completed. */
    demo_api_refresh_page(api);
}

/**
 * @brief Handles theme, canceling the companion closure, and closing the main window.
 * @param api Non-null, caller-owned state of the API demo.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @return No return value.
 */
static void demo_api_event(demo_api *api, tkui_event_utf8 *event)
{
    if (event->type == TKUI_DIALOG_FINISHED && event->source == (tkui_widget *)api->modal_dialog)
    {
        api->dialog_async_active = 0;
        if (tkui_get_kind(event->source) != TKUI_WINDOW)
        {
            api->modal_dialog = NULL;
            api->modal_edit = NULL;
        }
        if (tkui_get_kind((tkui_widget *)api->window) == TKUI_WINDOW)
        {
            if (api->modal_dialog)
            {
                demo_api_dialog_status(
                    api, "Async modal finished", (tkui_dialog_result)event->value, api->modal_edit);
            }
            else
            {
                demo_remember_status(
                    api->view,
                    tkui_set_text_utf8(api->dialog_status, "Async modal canceled and destroyed."));
            }
        }
        return;
    }
    if (tkui_get_kind((tkui_widget *)api->window) != TKUI_WINDOW)
    {
        return;
    }
    if (event->type == TKUI_THEME_CHANGE)
    {
        demo_api_refresh_theme(api);
        return;
    }
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    if (event->source == (tkui_widget *)api->companion && tkui_get_checked(api->cancel_close))
    {
        event->cancel = 1;
        demo_remember_status(
            api->view,
            tkui_set_text_utf8(api->lifecycle_status, "Close request canceled by the handler."));
        return;
    }
    if (event->source == (tkui_widget *)api->companion)
    {
        api->companion = NULL;
        demo_remember_status(
            api->view,
            tkui_set_text_utf8(api->lifecycle_status, "Companion close request accepted."));
        demo_api_refresh_window(api);
    }
    if (event->source == (tkui_widget *)api->owned_window)
    {
        api->owned_window = NULL;
    }
    if (event->source == (tkui_widget *)api->modeless_dialog)
    {
        demo_api_dialog_status(api,
                               "Modeless",
                               tkui_window_get_dialog_result(api->modeless_dialog),
                               api->modeless_edit);
        api->modeless_dialog = NULL;
        api->modeless_edit = NULL;
    }
    if (event->source == (tkui_widget *)api->window)
    {
        demo_api_destroy_window(&api->companion);
        demo_api_destroy_window(&api->owned_window);
        demo_api_destroy_window(&api->modal_dialog);
        demo_api_destroy_window(&api->modeless_dialog);
        api->modal_edit = NULL;
        api->modeless_edit = NULL;
        api->dialog_async_active = 0;
    }
}

/**
 * @brief Removes the pop-up windows until the demo state lifetime ends.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_dispose(demo_api *api)
{
    demo_api_destroy_window(&api->companion);
    demo_api_destroy_window(&api->owned_window);
    demo_api_destroy_window(&api->modal_dialog);
    demo_api_destroy_window(&api->modeless_dialog);
    api->modal_edit = NULL;
    api->modeless_edit = NULL;
    api->dialog_async_active = 0;
    tkui_file_selection_clear_utf8(&api->file_selection);
}

#ifdef TACTIK_EXAMPLE_SMOKE
/**
 * @brief Exercises the ListBox selection menus and remove/reset commands on the second subtab.
 * @param view Borrowed non-null gallery state with both selection samples initialized.
 * @return No return value. Records errors and leaves the restored samples visible for page capture.
 */
static void demo_api_smoke_list_box(demo_view *view)
{
    tkui_widget *list = view->combo_lists[0];
    tkui_widget *mode = view->list_box_modes[0];
    tkui_event_utf8 event = { 0 };
    demo_remember_status(view, tkui_tab_view_set_current_index(view->combo_tabs, 0));
    if (tkui_tab_view_get_current_index(view->combo_tabs) != 0)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_tab_view_set_current_index(view->combo_tabs, 1));
    demo_remember_status(view, tkui_combo_box_set_current_index(mode, TKUI_LIST_VIEW_NO_SELECTION));
    if (tkui_tab_view_get_current_index(view->combo_tabs) != 1 ||
        tkui_list_box_get_selection_mode(list) != TKUI_LIST_VIEW_NO_SELECTION ||
        tkui_list_box_selected_count(list) != 0)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view,
                         tkui_combo_box_set_current_index(mode, TKUI_LIST_VIEW_MULTIPLE_SELECTION));
    demo_remember_status(view, tkui_list_view_select_all(list));
    if (tkui_list_box_get_selection_mode(list) != TKUI_LIST_VIEW_MULTIPLE_SELECTION ||
        tkui_list_box_selected_count(list) != 6 ||
        tkui_list_box_selected_count(view->combo_lists[1]) != 2)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    event.type = TKUI_CLICK;
    event.source = view->combo_remove[0];
    demo_list_box_event(&event, view);
    if (tkui_list_box_count(list) != 5)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view,
                         tkui_combo_box_set_current_index(mode, TKUI_LIST_VIEW_SINGLE_SELECTION));
    event.source = view->combo_reset[0];
    demo_list_box_event(&event, view);
    if (tkui_list_box_count(list) != 6 || tkui_list_box_get_current_index(list) != 0 ||
        tkui_list_box_selected_count(list) != 1)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
}

/**
 * @brief Checks the UTF-8 menu command, name rule, and page string pack to be copied.
 * @param view Borrowing a fully built scene from inside the update package; not NULL.
 * @return Does not return anything; saves errors and restores the strings and page model.
 */
static void demo_api_smoke_utf8_forms(demo_view *view)
{
    tkui_event_utf8 event;
    tkui_menu_item_utf8 item = demo_menu_command("Файл 🚀", 777, "Ctrl+F");
    tkui_drag_item_utf8 copies[] = { { "Я 🚀", 0, 0 }, { "é", 1, 0 } };
    char text[512] = { 0 };
    char original[512] = { 0 };
    int initial_count = tkui_list_box_count(view->data_drag_target);
    int id = demo_menu_add(view, view->menu_file, -1, item);
    memset(&event, 0, sizeof(event));
    if (id >= 0)
    {
        event.type = TKUI_MENU;
        event.source = view->menu_file;
        event.index = id;
        event.value = 777;
        event.text = item.text;
        demo_menu_page_event(&event, view);
        if (!tkui_get_text_utf8(view->menu_status, text, sizeof(text)) || !strstr(text, item.text))
        {
            demo_remember_status(view, TKUI_ERROR_FORMAT);
        }
        demo_remember_status(view, tkui_menu_remove_item(view->menu_file, id));
    }
    tkui_get_text_utf8(view->validation_fields[0], original, sizeof(original));
    demo_remember_status(view, tkui_set_text_utf8(view->validation_fields[0], ""));
    event.type = TKUI_VALIDATING;
    event.source = view->validation_fields[0];
    demo_validation_page_event(&event, view);
    if (!event.cancel)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_set_text_utf8(view->validation_fields[0], "Я 🚀"));
    demo_validation_page_event(&event, view);
    if (event.cancel)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_set_text_utf8(view->validation_fields[0], original));
    event.type = TKUI_DATA_DROP;
    event.source = view->data_drag_target;
    event.drag_items = copies;
    event.drag_item_count = 2;
    event.handled = 0;
    demo_data_drag_event(&event, view);
    if (!event.handled || tkui_list_box_count(view->data_drag_target) != initial_count + 2 ||
        !tkui_list_box_get_item_text_utf8(
            view->data_drag_target, initial_count, text, sizeof(text)) ||
        strcmp(text, copies[0].text))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    /* Each copy belongs to the recipient; deletion restores the model after smoke. */
    while (tkui_list_box_count(view->data_drag_target) > initial_count)
    {
        int last = tkui_list_box_count(view->data_drag_target) - 1;
        tkui_status status = tkui_list_box_remove_item(view->data_drag_target, last);
        demo_remember_status(view, status);
        if (status != TKUI_OK)
        {
            break;
        }
    }
}

/**
 * @brief Checks UTF-8 cells, long tree captions, and external writer limits.
 * @param view Borrowing a fully built scene from inside the update package; not NULL.
 * @return Returns nothing; the violation is stored in operation_status. Node and cell names are
 *     restored before return.
 */
static void demo_api_smoke_utf8_models(demo_view *view)
{
    char left[512] = { 0 };
    char right[512] = { 0 };
    char original[384] = { 0 };
    char details[2048] = { 0 };
    char long_text[193] = { 0 };
    tkui_event_utf8 event;
    int item = tkui_tree_view_get_first_child(view->tree, -1);
    int selected = tkui_tree_view_get_current_item(view->tree);
    tkui_list_view_item_id id = tkui_list_view_get_item_id(view->list_source, 0);
    size_t index;
    int saved_count = view->list_source_edit_count;
    memset(&event, 0, sizeof(event));
    tkui_list_view_get_item_text_utf8(view->units, 0, 0, left, sizeof(left));
    tkui_list_view_get_item_text_utf8(view->units, 1, 0, right, sizeof(right));
    demo_remember_status(view, tkui_list_view_set_item_text_utf8(view->units, 0, 0, "ЯБЛОКО 🚀"));
    demo_remember_status(view, tkui_list_view_set_item_text_utf8(view->units, 1, 0, "яблоко 🚀"));
    if (demo_list_page_compare(view->units, 0, 1, 0, NULL) != 0)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_list_view_set_item_text_utf8(view->units, 0, 0, left));
    demo_remember_status(view, tkui_list_view_set_item_text_utf8(view->units, 1, 0, right));
    /* The 95 Cyrillic letters take up 190 bytes and should enter the inspector in their entirety. */
    for (index = 0; index < 96; ++index)
    {
        long_text[index * 2] = (char)0xd0;
        long_text[index * 2 + 1] = (char)0xaf;
    }
    long_text[190] = '\0';
    event.type = TKUI_TREE_VALIDATING;
    event.source = view->tree;
    event.text = long_text;
    demo_tree_event(&event, view);
    if (event.cancel)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    tkui_tree_view_get_item_text_utf8(view->tree, item, original, sizeof(original));
    demo_remember_status(view, tkui_tree_view_set_item_text_utf8(view->tree, item, long_text));
    demo_remember_status(view, tkui_tree_view_set_current_item(view->tree, item));
    demo_tree_refresh_details(view);
    if (!tkui_get_text_utf8(view->tree_details, details, sizeof(details)) ||
        !strstr(details, long_text))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_tree_view_set_item_text_utf8(view->tree, item, original));
    demo_remember_status(view, tkui_tree_view_set_current_item(view->tree, selected));
    demo_tree_refresh_details(view);
    long_text[190] = (char)0xd0;
    long_text[192] = '\0';
    demo_tree_event(&event, view);
    if (!event.cancel)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    /* Writer saves 96 UTF-16 units instead of 96 bytes, and rejects space editing. */
    demo_remember_status(view, demo_list_source_write(id, 1, long_text, view));
    if (tkui_list_view_get_item_text_utf8(view->list_source, 0, 1, details, sizeof(details)) !=
            sizeof(long_text) ||
        strcmp(details, long_text) ||
        demo_list_source_write(id, 1, " \t", view) != TKUI_ERROR_VALIDATION)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    view->list_source_edit_count = saved_count;
    demo_remember_status(view, tkui_list_view_invalidate_rows(view->list_source, 0, 1));
    demo_remember_status(view, tkui_list_view_invalidate_rows(view->list_source_compact, 0, 1));
}

/**
 * @brief Checks the rows, selection, and fully expanded tree on the scroll page.
 * @param view Borrowed scene with filled page inside window package, not NULL.
 * @return Returns nothing. Remembers the error and restores the initial selection.
 */
static void demo_api_smoke_scroll(demo_view *view)
{
    int last = DEMO_SCROLL_ROWS - 1;
    char text[64];
    demo_scroll_page_select(view, 1);
    /* The end of the list is behind the first screen and should be available immediately after launch. */
    if (tkui_list_view_count(view->scroll_lists[0]) != DEMO_SCROLL_ROWS ||
        tkui_list_view_count(view->scroll_lists[1]) != DEMO_SCROLL_ROWS ||
        tkui_list_view_get_current_index(view->scroll_lists[0]) != last ||
        tkui_list_view_get_current_index(view->scroll_lists[1]) != last ||
        tkui_list_view_find_text_utf8(view->scroll_lists[0], 0, "Project 144") != last ||
        !tkui_list_view_get_item_text_utf8(view->scroll_lists[1], last, 2, text, sizeof(text)) ||
        strcmp(text, "North sector 144") ||
        tkui_tree_view_get_visible_count(view->scroll_tree) != DEMO_SCROLL_ROWS ||
        tkui_tree_view_get_visible_item(view->scroll_tree, last) != view->scroll_tree_last)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_scroll_page_select(view, 0);
}

/**
 * @brief Checks UTF-8 captions and handlers of the ported component pages.
 * @param api Borrowed fully built scene; not NULL, windows still alive.
 * @return Returns nothing; the violation is saved in operation_status, changes are rolled back.
 */
static void demo_api_smoke_utf8_pages(demo_api *api)
{
    demo_view *view = api->view;
    tkui_event_utf8 event;
    char text[512] = { 0 };
    tkui_style_utf8 style;
    int initial_toggle = tkui_toggle_switch_get_is_on(view->toggle_auto_save);
    tkui_status status = tkui_window_begin_update(api->window);
    demo_remember_status(view, status);
    if (status != TKUI_OK)
    {
        return;
    }
    memset(&event, 0, sizeof(event));
    /* The ComboBox software selection delivers a true registered UTF-8 CHANGE. */
    demo_remember_status(view, tkui_combo_box_set_current_index(view->calendar_week_start, 1));
    if (tkui_calendar_get_first_day_of_week(view->calendar) != 0)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_combo_box_set_current_index(view->calendar_week_start, 2));
    if (tkui_calendar_get_first_day_of_week(view->calendar) != 6)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_combo_box_set_current_index(view->calendar_week_start, 0));
    if (tkui_combo_box_get_item_text_utf8(view->calendar_locale, 2, text, sizeof(text)) !=
            sizeof("Russian") ||
        strcmp(text, "Russian"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    event.type = TKUI_BREADCRUMB_ITEM_CLICKED;
    event.source = view->breadcrumb_path;
    event.index = 1;
    demo_breadcrumb_page_event(&event, view);
    if (tkui_breadcrumb_bar_get_count(view->breadcrumb_path) != 2 ||
        tkui_breadcrumb_bar_get_count(view->breadcrumb_compact) != 2)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_breadcrumb_page_refresh(
        view, (int)(sizeof(demo_breadcrumb_items) / sizeof(demo_breadcrumb_items[0])));
    event.type = TKUI_CLICK;
    event.source = view->scroll_form_save;
    demo_scroll_page_event(&event, view);
    if (!tkui_get_text_utf8(view->scroll_status, text, sizeof(text)) ||
        strcmp(text, "Form action reached: fields stay accessible."))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_api_smoke_scroll(view);
    event.source = view->choice_reset;
    demo_choice_page_event(&event, view);
    if (tkui_checkbox_get_state(view->choice_checkbox) != TKUI_INDETERMINATE ||
        !tkui_get_checked(view->choice_radios[0]) || !tkui_get_checked(view->choice_radios[1]))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view,
                         tkui_toggle_switch_set_is_on(view->toggle_auto_save, !initial_toggle));
    event.type = TKUI_CHANGE;
    event.source = view->toggle_auto_save;
    demo_toggle_page_event(&event, view);
    if (view->toggle_changes != 1 || !tkui_get_text_utf8(view->toggle_result, text, sizeof(text)) ||
        strcmp(text,
               initial_toggle ? "Changes stay local until you save."
                              : "Changes are saved immediately."))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view,
                         tkui_toggle_switch_set_is_on(view->toggle_auto_save, initial_toggle));
    view->toggle_changes = 0;
    demo_toggle_refresh(view);
    event.source = view->number_samples[4];
    demo_number_page_event(&event, view);
    if (view->number_changes != 1 || !tkui_get_text_utf8(view->number_status, text, sizeof(text)) ||
        !strstr(text, "(empty)"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    view->number_changes = 0;
    demo_number_refresh_status(view, view->number_samples[0]);
    if (tkui_slider_get_tick_label_utf8(
            view->slider_samples[DEMO_SLIDER_MEMORY], 14, text, sizeof(text)) != sizeof("64 GB") ||
        strcmp(text, "64 GB"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    style = tkui_get_style_utf8(view->splitter_editor);
    if (!(style.override_mask & TKUI_STYLE_FONT_FAMILY) || strcmp(style.font_family, "Georgia"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    event.type = TKUI_CLICK;
    event.source = view->layout_read;
    demo_layout_page_event(&event, view);
    if (!tkui_get_text_utf8(view->layout_status, text, sizeof(text)) ||
        !strstr(text, "Fill widths:"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    event.source = view->splitter_read;
    demo_splitter_page_event(&event, view);
    if (!tkui_get_text_utf8(view->splitter_status, text, sizeof(text)) ||
        !strstr(text, "Current sizes"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_api_smoke_utf8_models(view);
    demo_api_smoke_utf8_forms(view);
    demo_api_smoke_list_box(view);
    /* UTF-8 processors store empty dates and static command data without a wide-adapter. */
    demo_date_time_refresh(view, "Проверка 🚀");
    if (!tkui_get_text_utf8(view->date_time_status, text, sizeof(text)) ||
        !strstr(text, "Проверка 🚀") || !strstr(text, "not selected"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_date_time_refresh(view, "Ready");
    event.type = TKUI_MENU;
    event.source = view->button_samples[DEMO_BUTTON_DROPDOWN];
    event.value = 2;
    demo_button_page_event(&event, view);
    if (tkui_get_text_align(view->button_alignment) != TKUI_TEXT_RIGHT)
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    event.value = 0;
    demo_button_page_event(&event, view);
    event.source = view->toolbar_commands[DEMO_TOOLBAR_VIEW];
    event.value = 1;
    demo_toolbar_page_event(&event, view);
    if (!tkui_get_text_utf8(view->toolbar_status, text, sizeof(text)) ||
        !strstr(text, "Large icons"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_set_text_utf8(view->toolbar_status, "Toolbar: ready."));
    /* A free entry refusal saves the processed event; the size list remains unchanged. */
    event.type = TKUI_TEXT_SUBMITTED;
    event.source = view->combo_samples[3];
    event.text = "Я 🚀";
    event.handled = 0;
    demo_combo_page_event(&event, view);
    if (!event.handled || demo_combo_font_size("+48") != 48 || demo_combo_font_size("49"))
    {
        demo_remember_status(view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(view, tkui_window_end_update(api->window));
}

/**
 * @brief Checks for inspector updates when selecting tabs, UTF-8 file paths and closing.
 * @param api A fully built scene without any help windows; not NULL, borrowed.
 * @return Returns nothing; error is stored in operation_status. Checks BMP/GIF loading, veto,
 *     accepted close and redo without window; restores the cancel checkbox.
 */
static void demo_api_smoke_windows(demo_api *api)
{
    tkui_event_utf8 event;
    char original[512] = { 0 };
    char inspected_text[512] = { 0 };
    tkui_widget *previous_inspected = api->inspected;
    int previous_page = tkui_tab_view_get_current_index(api->view->pages_parent);
    int previous_cancel = tkui_get_checked(api->cancel_close);
    int frame_count = tkui_gif_animation_get_frame_count(api->gif);
    int width = 0;
    int height = 0;
    demo_api_smoke_utf8_pages(api);
    /* The Inspector counts UTF-8 bytes, while the Editor limits and highlighting remain UTF-16. */
    demo_api_read_text(api->generic, original, sizeof(original));
    demo_remember_status(api->view, tkui_set_text_utf8(api->generic, "Я 🚀"));
    api->inspected = api->generic;
    /* Selecting a tab should reread the text changed in the hidden inspector. */
    demo_remember_status(
        api->view, tkui_tab_view_set_current_index(api->view->pages_parent, DEMO_INSPECTOR_PAGE));
    if (!tkui_get_text_utf8(api->inspector[0], inspected_text, sizeof(inspected_text)) ||
        !strstr(inspected_text, "Я 🚀") || !strstr(inspected_text, "Required UTF-8 bytes: 8"))
    {
        demo_remember_status(api->view, TKUI_ERROR_FORMAT);
    }
    demo_remember_status(api->view, tkui_set_text_utf8(api->generic, original));
    api->inspected = previous_inspected;
    demo_api_refresh_inspector(api);
    demo_remember_status(api->view,
                         tkui_tab_view_set_current_index(api->view->pages_parent, previous_page));
    /* First, we load the source files in the same paths that the user sees. */
    demo_api_picture_file(api);
    demo_api_gif_file(api);
    demo_remember_status(api->view, api->picture_result);
    demo_remember_status(api->view, api->gif_result);
    demo_remember_status(api->view, tkui_picture_box_get_image_size(api->picture, &width, &height));
    if (width != 96 || height != 64 || frame_count < 2 ||
        tkui_gif_animation_get_frame_count(api->gif) != frame_count)
    {
        demo_remember_status(api->view, TKUI_ERROR_FORMAT);
    }
    memset(&event, 0, sizeof(event));
    event.type = TKUI_CLICK;
    demo_api_create_window(api, 0);
    if (!api->companion)
    {
        demo_remember_status(api->view, TKUI_ERROR_PLATFORM);
        return;
    }
    tkui_set_checked(api->cancel_close, 1);
    demo_api_callback(&event, &api->bindings[DEMO_API_WINDOW_CLOSE]);
    if (!api->companion)
    {
        demo_remember_status(api->view, TKUI_ERROR_PLATFORM);
    }
    tkui_set_checked(api->cancel_close, 0);
    demo_api_callback(&event, &api->bindings[DEMO_API_WINDOW_CLOSE]);
    if (api->companion)
    {
        demo_remember_status(api->view, TKUI_ERROR_PLATFORM);
    }
    /* Repeating after the accepted closure should safely show a hint. */
    demo_api_callback(&event, &api->bindings[DEMO_API_WINDOW_CLOSE]);
    tkui_set_checked(api->cancel_close, previous_cancel);
}
#endif

/**
 * @brief Creates a page of fields, ranges, parent states, and keyboard input.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_controls(demo_api *api)
{
    static const char *focus_names[] = { "Focus NONE", "Focus TAB", "Focus CLICK", "Focus STRONG" };
    demo_view *view = api->view;
    tkui_widget *page = view->pages[DEMO_INPUT_PAGE];
    tkui_widget *panel, *row;
    int index;
    demo_font(
        view, demo_label_utf8(view, page, "Input, values and interaction", TKUI_FILL, 26), 20);
    demo_label_utf8(
        view,
        page,
        "All settings below use the public API. Tab, Shift+Tab, arrows and PageUp/PageDown work.",
        TKUI_FILL,
        24);
    panel = demo_api_panel(api, page, "Edit line options and getters");
    api->edit =
        demo_layout(view, tkui_edit_line_utf8(panel, "Editable API text"), TKUI_FILL, 36, 0, 0);
    demo_remember_status(view,
                         tkui_edit_line_set_placeholder_utf8(api->edit, "Empty field placeholder"));
    demo_remember_status(view, tkui_edit_line_set_max_length(api->edit, 64));
    demo_api_bind(api, api->edit, DEMO_API_READ_EDIT);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 28, 0, 12);
    api->read_only = demo_layout(view, tkui_checkbox_utf8(row, "Read only"), 150, TKUI_FILL, 0, 0);
    api->password =
        demo_layout(view, tkui_checkbox_utf8(row, "Password display"), 180, TKUI_FILL, 0, 0);
    api->limit =
        demo_layout(view, tkui_checkbox_utf8(row, "Limit to 8 UTF-16 units"), 250, TKUI_FILL, 0, 0);
    demo_api_bind(api, api->read_only, DEMO_API_READ_ONLY);
    demo_api_bind(api, api->password, DEMO_API_PASSWORD);
    demo_api_bind(api, api->limit, DEMO_API_LIMIT);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Select all text", 156, DEMO_API_SELECT_ALL);
    demo_api_button(api, row, "Set text via API", 164, DEMO_API_FILL_TEXT);
    demo_api_button(api, row, "Clear text", 124, DEMO_API_CLEAR_TEXT);
    demo_api_button(api, row, "Read edit getters", 172, DEMO_API_READ_EDIT);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 6);
    demo_api_button(api, row, "Select 0..8", 120, DEMO_API_SELECT_WORD);
    demo_api_button(api, row, "Replace", 104, DEMO_API_REPLACE_SELECTION);
    demo_api_button(api, row, "Copy", 76, DEMO_API_COPY);
    demo_api_button(api, row, "Cut", 68, DEMO_API_CUT);
    demo_api_button(api, row, "Paste", 78, DEMO_API_PASTE);
    demo_api_button(api, row, "Undo", 80, DEMO_API_UNDO);
    demo_api_button(api, row, "Mark saved", 126, DEMO_API_MARK_SAVED);
    api->edit_status = demo_label_utf8(view, panel, "", TKUI_FILL, 66);

    panel = demo_api_panel(api, page, "Custom ranges, keyboard steps and clamping");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 34, 0, 14);
    api->range_slider = demo_layout(view, tkui_slider(row, 0), TKUI_FILL, TKUI_FILL, 0, 0);
    api->range_progress = demo_layout(view, tkui_progress_bar(row, 0), TKUI_FILL, 22, 0, 0);
    demo_api_bind(api, api->range_slider, DEMO_API_RANGE_CHANGE);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Range -50 to 50", 170, DEMO_API_NEGATIVE_RANGE);
    demo_api_button(api, row, "Range 100 to 500", 178, DEMO_API_POSITIVE_RANGE);
    demo_api_button(api, row, "Range 7 to 7", 152, DEMO_API_SINGLE_RANGE);
    demo_api_button(api, row, "Set value 1000", 160, DEMO_API_CLAMP_VALUE);
    demo_api_button(api, row, "Invalid range", 120, DEMO_API_INVALID_RANGE);
    api->range_status = demo_label_utf8(view, panel, "", TKUI_FILL, 40);

    panel = demo_api_panel(api, page, "Ancestor states, focus policies and text alignment");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 28, 0, 12);
    api->enabled =
        demo_layout(view, tkui_checkbox_utf8(row, "Enable ancestor"), 180, TKUI_FILL, 0, 0);
    api->visible =
        demo_layout(view, tkui_checkbox_utf8(row, "Show ancestor"), 174, TKUI_FILL, 0, 0);
    tkui_set_checked(api->enabled, 1);
    tkui_set_checked(api->visible, 1);
    demo_api_bind(api, api->enabled, DEMO_API_ANCESTOR_ENABLED);
    demo_api_bind(api, api->visible, DEMO_API_ANCESTOR_VISIBLE);
    api->ancestor = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 10);
    api->nested_control = demo_button_utf8(view, api->ancestor, "Nested child button", 220);
    demo_label_utf8(
        view, api->ancestor, "Its effective state includes all ancestors.", TKUI_FILL, TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    for (index = 0; index < 4; ++index)
    {
        api->focus_samples[index] = demo_api_button(api,
                                                    row,
                                                    focus_names[index],
                                                    TKUI_FILL,
                                                    (demo_api_action)(DEMO_API_FOCUS_NONE + index));
        demo_remember_status(
            view, tkui_set_focus_policy(api->focus_samples[index], (tkui_focus_policy)index));
    }
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Explicit focus on NONE", 230, DEMO_API_EXPLICIT_FOCUS);
    demo_api_button(api, row, "Cycle text alignment", 210, DEMO_API_ALIGNMENT);
    demo_api_button(api, row, "Read control state", 196, DEMO_API_READ_STATE);
    api->focus_status = demo_label_utf8(view, panel, "", TKUI_FILL, 50);
}

/**
 * @brief Shows rating selection, pre-rating and viewing mode.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_rating(demo_api *api)
{
    demo_view *view = api->view;
    tkui_widget *page = view->pages[DEMO_RATING_PAGE];
    tkui_widget *panel, *row, *sample;
    tkui_style_utf8 style;
    demo_font(view, demo_label_utf8(view, page, "Rating control", TKUI_FILL, 26), 20);
    demo_label_utf8(
        view,
        page,
        "Choose whole stars with the mouse or keyboard. Fractional ratings show averages.",
        TKUI_FILL,
        24);
    panel = demo_api_panel(api, page, "Your rating and the community placeholder");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 40, 0, 16);
    api->rating = demo_layout(view, tkui_rating_control(row, -1.0), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_rating_control_set_placeholder_value(api->rating, 3.5));
    demo_remember_status(view, tkui_set_text_utf8(api->rating, "Your rating"));
    demo_api_bind(api, api->rating, DEMO_API_RATING_CHANGE);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 40, 0, 12);
    api->rating_read_only =
        demo_layout(view, tkui_checkbox_utf8(row, "Read only"), 150, TKUI_FILL, 0, 0);
    api->rating_clear_enabled =
        demo_layout(view, tkui_checkbox_utf8(row, "Allow clearing"), 180, TKUI_FILL, 0, 0);
    tkui_set_checked(api->rating_clear_enabled, 1);
    demo_api_bind(api, api->rating_read_only, DEMO_API_RATING_READ_ONLY);
    demo_api_bind(api, api->rating_clear_enabled, DEMO_API_RATING_CLEAR_ENABLED);
    demo_api_button(api, row, "Clear via API", 144, DEMO_API_RATING_CLEAR);
    api->rating_status = demo_label_utf8(view, panel, "", TKUI_FILL, 44);
    demo_api_refresh_rating(api);

    panel = demo_api_panel(api, page, "Read-only, disabled and custom scales");
    sample = demo_layout(view, tkui_rating_control(panel, 4.5), TKUI_FILL, 36, 0, 0);
    demo_remember_status(view, tkui_rating_control_set_read_only(sample, 1));
    demo_remember_status(view, tkui_set_text_utf8(sample, "Community average: 4.5 of 5"));
    sample = demo_layout(view, tkui_rating_control(panel, 2.0), TKUI_FILL, 36, 0, 0);
    demo_remember_status(view, tkui_set_text_utf8(sample, "Disabled rating"));
    tkui_set_enabled(sample, 0);
    sample = demo_layout(view, tkui_rating_control(panel, 5.0), TKUI_FILL, 36, 0, 0);
    demo_remember_status(view, tkui_rating_control_set_max_rating(sample, 10));
    demo_remember_status(view, tkui_rating_control_set_value(sample, 7.5));
    demo_remember_status(view, tkui_rating_control_set_read_only(sample, 1));
    demo_remember_status(view, tkui_rating_control_set_spacing(sample, 6));
    demo_remember_status(view, tkui_set_text_utf8(sample, "7.5 of 10; spacing 6 DIP"));

    panel = demo_api_panel(api, page, "Compact text, larger font and explicit styling");
    sample = demo_layout(view, tkui_rating_control(panel, 3.5), TKUI_FILL, 24, 0, 0);
    demo_remember_status(view, tkui_set_text_utf8(sample, "Compact rating"));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 18;
    style.padding = 12;
    demo_remember_status(view, tkui_set_style_utf8(sample, &style));
    sample = demo_layout(view, tkui_rating_control(panel, 4.0), TKUI_FILL, 34, 0, 0);
    demo_remember_status(view, tkui_set_text_utf8(sample, "Custom accent; clear disabled"));
    demo_remember_status(view, tkui_rating_control_set_clear_enabled(sample, 0));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_TEXT;
    style.text = 0xB24D84;
    demo_remember_status(view, tkui_set_style_utf8(sample, &style));
}

/**
 * @brief Builds patterns for placing, resetting layout, and reading properties.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_layout(demo_api *api)
{
    demo_view *view = api->view;
    tkui_widget *page = view->pages[DEMO_INSPECTOR_PAGE];
    tkui_widget *panel, *row, *spacer;
    tkui_layout layout;
    int index;
    demo_font(view,
              demo_label_utf8(view, page, "Layout, styling and widget inspector", TKUI_FILL, 26),
              20);
    demo_label_utf8(
        view,
        page,
        "AUTO sizes to content; FILL shares free space. Inspector values come from API getters.",
        TKUI_FILL,
        24);
    panel = demo_api_panel(api, page, "Minimum sizes, grow weights and spacer");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 64, 0, 8);
    api->layout_samples[0] = demo_label_utf8(view, row, "Minimum\n140 x 64", 40, 20);
    layout = tkui_layout_default();
    layout.width = 40;
    layout.height = 20;
    layout.min_width = 140;
    layout.min_height = 64;
    demo_remember_status(view, tkui_set_layout(api->layout_samples[0], &layout));
    for (index = 1; index < 3; ++index)
    {
        api->layout_samples[index] = demo_appearance_add(
            view,
            demo_label_utf8(
                view, row, index == 1 ? "Grow sample A" : "Grow sample B", TKUI_FILL, TKUI_FILL),
            DEMO_RAISED_PANEL);
        layout = tkui_get_layout(api->layout_samples[index]);
        layout.grow = index;
        layout.min_width = 110;
        demo_remember_status(view, tkui_set_layout(api->layout_samples[index], &layout));
        demo_remember_status(view,
                             tkui_set_text_align(api->layout_samples[index], TKUI_TEXT_CENTER));
    }
    spacer = tkui_spacer(row);
    if (!spacer)
    {
        demo_remember_status(view, TKUI_ERROR_MEMORY);
    }
    demo_label_utf8(view, row, "After spacer", 110, TKUI_FILL);
    demo_api_button(api, panel, "Swap grow weights and relayout", 300, DEMO_API_WEIGHTED_LAYOUT);

    panel = demo_api_panel(api, page, "Generic tkui_create and independent style overrides");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 60, 0, 8);
    api->generic = demo_layout(view,
                               tkui_create_utf8(row, TKUI_BUTTON, "Created with tkui_create"),
                               TKUI_FILL,
                               TKUI_FILL,
                               0,
                               0);
    demo_label_utf8(view, row, "Style overrides are replaced as a complete mask.", 390, TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Apply custom style", 210, DEMO_API_APPLY_STYLE);
    demo_api_button(api, row, "Clear style mask", 184, DEMO_API_CLEAR_STYLE);
    demo_api_button(api, row, "Reset default layout", 210, DEMO_API_DEFAULT_LAYOUT);

    panel = demo_api_panel(api, page, "Live widget inspector");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Inspect edit", 138, DEMO_API_INSPECT_EDIT);
    demo_api_button(api, row, "Inspect range", 146, DEMO_API_INSPECT_RANGE);
    demo_api_button(api, row, "Inspect child", 146, DEMO_API_INSPECT_ANCESTOR);
    demo_api_button(api, row, "Inspect style", 144, DEMO_API_INSPECT_STYLE);
    demo_api_button(api, row, "Inspect window", 156, DEMO_API_INSPECT_WINDOW);
    for (index = 0; index < 7; ++index)
    {
        api->inspector[index] = demo_label_utf8(view, panel, "", TKUI_FILL, index == 0 ? 32 : 24);
    }
    demo_api_button(
        api, panel, "Refresh inspector and window layout", 340, DEMO_API_INSPECT_REFRESH);
    api->inspected = api->generic;
}

/**
 * @brief Builds management of themes, windows, and lifetime of handlers.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_lifecycle(demo_api *api)
{
    demo_view *view = api->view;
    tkui_widget *page = view->pages[DEMO_LIFECYCLE_PAGE];
    tkui_widget *panel, *row;
    demo_font(
        view,
        demo_label_utf8(view, page, "Theme builders, events and window lifecycle", TKUI_FILL, 26),
        20);
    demo_label_utf8(
        view,
        page,
        "Builders only update the preview. Apply uses app_set_theme; restore returns to the preset.",
        TKUI_FILL,
        20);
    panel = demo_api_panel(api, page, "Theme builders, custom application theme and contrast");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Build light theme", 176, DEMO_API_BUILD_LIGHT);
    demo_api_button(api, row, "Build dark theme", 174, DEMO_API_BUILD_DARK);
    demo_api_button(api, row, "Build system theme", 188, DEMO_API_BUILD_SYSTEM);
    demo_api_button(api, row, "Build high contrast", 192, DEMO_API_BUILD_CONTRAST);
    api->theme_sample = demo_label_utf8(view, panel, "Built theme preview: Aa 0123", TKUI_FILL, 34);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Apply built theme", 194, DEMO_API_APPLY_BUILT_THEME);
    demo_api_button(api, row, "Apply custom theme", 220, DEMO_API_CUSTOM_THEME);
    demo_api_button(api, row, "Restore selected preset", 252, DEMO_API_RESTORE_THEME);
    api->theme_status = demo_label_utf8(view, panel, "", TKUI_FILL, 36);

    panel = demo_api_panel(api, page, "Multiple windows, close cancellation and application quit");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Create companion", 190, DEMO_API_WINDOW_CREATE);
    demo_api_button(api, row, "Show companion", 182, DEMO_API_WINDOW_SHOW);
    demo_api_button(api, row, "Hide companion", 180, DEMO_API_WINDOW_HIDE);
    demo_api_button(api, row, "Destroy companion", 208, DEMO_API_WINDOW_DESTROY);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Request companion close", 260, DEMO_API_WINDOW_CLOSE);
    demo_api_button(api, row, "Quit demo (exit code 0)", 244, DEMO_API_QUIT);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Resizable", 130, DEMO_API_WINDOW_RESIZABLE);
    demo_api_button(api, row, "Topmost", 122, DEMO_API_WINDOW_TOPMOST);
    demo_api_button(api, row, "Title buttons", 150, DEMO_API_WINDOW_TITLE_BUTTONS);
    demo_api_button(api, row, "Client 540 x 240", 180, DEMO_API_WINDOW_CLIENT_SIZE);
    demo_api_button(api, row, "Size limits", 150, DEMO_API_WINDOW_LIMITS);
    api->window_status = demo_label_utf8(view, panel, "", TKUI_FILL, 44);
    api->cancel_close = demo_layout(
        view, tkui_checkbox_utf8(panel, "Cancel companion close requests"), TKUI_FILL, 28, 0, 0);
    demo_api_bind(api, api->cancel_close, DEMO_API_CANCEL_CLOSE);
    api->lifecycle_status =
        demo_label_utf8(view,
                        panel,
                        "Companion windows start hidden, then Create shows them.\n"
                        "Direct destroy bypasses cancellation; Quit stops the message loop.",
                        TKUI_FILL,
                        36);

    panel = demo_api_panel(
        api, page, "Owned handler context: replace, remove, self replace and destroy");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    api->owned_target = demo_button_utf8(view, row, "Run owned handler", 196);
    demo_api_button(api, row, "Install handler", 160, DEMO_API_HANDLER_INSTALL);
    demo_api_button(api, row, "Replace handler", 174, DEMO_API_HANDLER_REPLACE);
    demo_api_button(api, row, "Remove handler", 174, DEMO_API_HANDLER_REMOVE);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Self replace on next run", 248, DEMO_API_HANDLER_SELF_REPLACE);
    demo_api_button(api, row, "Create owned window", 222, DEMO_API_OWNED_WINDOW_CREATE);
    demo_api_button(api, row, "Destroy owned window", 236, DEMO_API_OWNED_WINDOW_DESTROY);
    api->ownership_status = demo_label_utf8(view, panel, "", TKUI_FILL, 36);
    demo_api_button(api, panel, "Read event counters", 210, DEMO_API_READ_COUNTERS);
}

/**
 * @brief Shows the difference between Show and ShowDialog on the same set of theme elements.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_dialogs(demo_api *api)
{
    demo_view *view = api->view;
    tkui_widget *page = view->pages[DEMO_DIALOGS_PAGE];
    tkui_widget *panel, *row;
    demo_font(view, demo_label_utf8(view, page, "Modal and modeless dialogs", TKUI_FILL, 26), 20);
    demo_label_utf8(view,
                    page,
                    "Content dialogs ask for a decision; standard dialogs use Windows appearance.",
                    TKUI_FILL,
                    28);
    panel = demo_api_panel(api, page, "Content dialogs: one, two or three actions");
    demo_label_utf8(
        view,
        panel,
        "The default action is emphasized. Escape always chooses the safe close action.",
        TKUI_FILL,
        28);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "One action", 154, DEMO_API_CONTENT_ONE);
    demo_api_button(api, row, "Two actions", 154, DEMO_API_CONTENT_TWO);
    demo_api_button(api, row, "Three actions", 154, DEMO_API_CONTENT_THREE);
    demo_api_button(api, row, "No title", 154, DEMO_API_CONTENT_UNTITLED);
    api->content_dialog_status = demo_label_utf8(
        view, panel, "Choose an example. Cancel keeps your work unchanged.", TKUI_FILL, 28);
    panel = demo_api_panel(api, page, "Custom windows: modal and modeless lifetimes");
    demo_label_utf8(
        view,
        panel,
        "Modal and async modal preserve the name until Reset; async reports completion.\n"
        "Modeless keeps the owner usable; closing destroys it, and Show creates it again.",
        TKUI_FILL,
        36);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Show modal dialog", 210, DEMO_API_DIALOG_MODAL);
    demo_api_button(api, row, "Show async modal", 226, DEMO_API_DIALOG_ASYNC);
    demo_api_button(api, row, "Reset modal dialog", 216, DEMO_API_DIALOG_RESET);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Show modeless dialog", 236, DEMO_API_DIALOG_MODELESS);
    demo_api_button(api, row, "Close modeless dialog", 236, DEMO_API_DIALOG_CLOSE);
    api->dialog_status = demo_label_utf8(
        view, panel, "Open a dialog, edit the name, then choose OK or Cancel.", TKUI_FILL, 52);
    panel = demo_api_panel(api, page, "Standard messages: buttons, icons and default action");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Information", 156, DEMO_API_MESSAGE_INFO);
    demo_api_button(api, row, "OK / Cancel", 160, DEMO_API_MESSAGE_OK_CANCEL);
    demo_api_button(api, row, "Yes / No", 134, DEMO_API_MESSAGE_CONFIRM);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Yes / No / Cancel", 198, DEMO_API_MESSAGE_WARNING);
    demo_api_button(api, row, "Retry / Cancel", 176, DEMO_API_MESSAGE_RETRY);
    demo_api_button(api, row, "Abort / Retry / Ignore", 222, DEMO_API_MESSAGE_ABORT);

    panel = demo_api_panel(api, page, "File, folder and color dialogs");
    demo_label_utf8(
        view,
        panel,
        "Open supports filters and multiple selection. Save chooses a path without writing it.",
        TKUI_FILL,
        28);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Open file", 140, DEMO_API_FILE_OPEN);
    demo_api_button(api, row, "Open multiple", 154, DEMO_API_FILE_MULTIPLE);
    demo_api_button(api, row, "Save destination", 166, DEMO_API_FILE_SAVE);
    demo_api_button(api, row, "Choose folder", 150, DEMO_API_FILE_FOLDER);
    demo_api_button(api, row, "Choose color", 142, DEMO_API_DIALOG_COLOR);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 52, 0, 12);
    api->color_sample = demo_label_utf8(view, row, "", 52, TKUI_FILL);
    api->color_options.solid.color = tkui_app_theme_utf8(view->app).accent;
    api->color_options.opacity = 100;
    api->color_options.edit_gradient = 1;
    api->color_options.angle = 90;
    api->color_options.stop_count = 3;
    api->color_options.stops[0] = (tkui_gradient_stop){ 0x08d8d2, 100, 0 };
    api->color_options.stops[1] = (tkui_gradient_stop){ 0x0078ff, 100, 35 };
    api->color_options.stops[2] = (tkui_gradient_stop){ 0x8739f7, 100, 100 };
    api->standard_dialog_status = demo_label_utf8(
        view,
        row,
        "Choose a standard dialog. Cancel preserves the previous file selection or color.",
        TKUI_FILL,
        TKUI_FILL);
    {
        tkui_style_utf8 style;
        memset(&style, 0, sizeof(style));
        style.override_mask = TKUI_STYLE_BACKGROUND;
        style.background = api->color_options.solid.color;
        demo_remember_status(view, tkui_set_style_utf8(api->color_sample, &style));
    }
}

/**
 * @brief Displays GIF, UTF-8 sample path, frame rate, rate and fill control.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_gif(demo_api *api)
{
    demo_view *view = api->view;
    tkui_widget *panel =
        demo_api_panel(api, view->pages[DEMO_PICTURES_PAGE], "GIF animation: independent playback");
    tkui_widget *row;
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 6);
    demo_api_button(api, row, "GIF memory", 122, DEMO_API_GIF_MEMORY);
    demo_api_button(api, row, "Embedded GIF", 128, DEMO_API_GIF_EMBEDDED);
    demo_api_button(api, row, "GIF file", 108, DEMO_API_GIF_FILE);
    demo_api_button(api, row, "Clear GIF", 110, DEMO_API_GIF_CLEAR);
    api->gif_enabled =
        demo_layout(view, tkui_checkbox_utf8(row, "Enabled GIF"), 128, TKUI_FILL, 0, 0);
    api->gif_visible =
        demo_layout(view, tkui_checkbox_utf8(row, "Visible GIF"), TKUI_FILL, TKUI_FILL, 0, 0);
    tkui_set_checked(api->gif_enabled, 1);
    tkui_set_checked(api->gif_visible, 1);
    demo_api_bind(api, api->gif_enabled, DEMO_API_GIF_ENABLED);
    demo_api_bind(api, api->gif_visible, DEMO_API_GIF_VISIBLE);

    api->gif_path =
        demo_layout(view,
                    tkui_edit_line_utf8(panel, TACTIK_DEMO_ASSET_DIRECTORY "/orbit.gif"),
                    TKUI_FILL,
                    36,
                    0,
                    0);
    demo_remember_status(view, tkui_edit_line_set_placeholder_utf8(api->gif_path, "GIF file path"));
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Play GIF", 112, DEMO_API_GIF_PLAY);
    demo_api_button(api, row, "Pause GIF", 112, DEMO_API_GIF_PAUSE);
    demo_api_button(api, row, "Stop GIF", 112, DEMO_API_GIF_STOP);
    demo_api_button(api, row, "Read GIF state", 154, DEMO_API_GIF_READ);
    demo_api_button(api, row, "Next frame", 112, DEMO_API_GIF_NEXT_FRAME);
    demo_api_button(api, row, "Cycle speed", 118, DEMO_API_GIF_SPEED);
    demo_api_button(api, row, "Fill / fit GIF", TKUI_FILL, DEMO_API_GIF_FILL);
    api->gif = demo_layout(view, tkui_gif_animation(panel), TKUI_FILL, 70, 0, 0);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(api->gif,
                              "Animated GIF sample with playback controls. "
                              "Windows animation preferences and high contrast are respected."));
    api->gif_status = demo_label_utf8(view, panel, "", TKUI_FILL, 44);
    api->gif_result =
        tkui_gif_animation_load_memory(api->gif, demo_animation_bytes, demo_animation_size);
    demo_remember_status(view, api->gif_result);
    api->gif_source = "Embedded";
}

/**
 * @brief Displays image modes, UTF-8 sample path, highlightable caption and GIF.
 * @param api Non-null, caller-owned state of the API demo.
 * @return No return value.
 */
static void demo_api_build_pictures(demo_api *api)
{
    static const char *modes[] = { "Normal", "Stretch", "Auto size", "Center", "Zoom", "Fill" };
    demo_view *view = api->view;
    tkui_widget *page = view->pages[DEMO_PICTURES_PAGE];
    tkui_widget *panel, *row, *preview;
    int index;
    demo_font(view,
              demo_label_utf8(view, page, "PictureBox: images from three sources", TKUI_FILL, 26),
              20);
    preview = demo_label_utf8(
        view, page, "BMP, PNG, JPEG and GIF. Select this text; Ctrl+C copies it.", TKUI_FILL, 24);
    demo_remember_status(view, tkui_label_set_selectable(preview, 1));
    panel = demo_api_panel(api, page, "Image source");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    demo_api_button(api, row, "Load memory", 144, DEMO_API_PICTURE_MEMORY);
    demo_api_button(api, row, "Load embedded", 158, DEMO_API_PICTURE_EMBEDDED);
    demo_api_button(api, row, "Load file", 124, DEMO_API_PICTURE_FILE);
    demo_api_button(api, row, "Browse...", 128, DEMO_API_PICTURE_BROWSE);
    demo_api_button(api, row, "Clear image", 140, DEMO_API_PICTURE_CLEAR);
    api->picture_path =
        demo_layout(view,
                    tkui_edit_line_utf8(panel, TACTIK_DEMO_ASSET_DIRECTORY "/picture_sample.bmp"),
                    TKUI_FILL,
                    36,
                    0,
                    0);
    demo_remember_status(view,
                         tkui_edit_line_set_placeholder_utf8(api->picture_path, "Image file path"));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(api->picture_path,
                              "Enter a Unicode file path and choose Load file, or use Browse."));

    panel = demo_api_panel(api, page, "Display mode and appearance");
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 36, 0, 12);
    demo_label_utf8(view, row, "Size mode", 96, TKUI_FILL);
    api->picture_mode = demo_layout(view, tkui_combo_box(row), 210, TKUI_FILL, 0, 0);
    for (index = TKUI_PICTURE_NORMAL; index <= TKUI_PICTURE_FILL; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(api->picture_mode, modes[index], NULL));
    }
    demo_remember_status(view,
                         tkui_combo_box_set_current_index(api->picture_mode, TKUI_PICTURE_ZOOM));
    api->picture_enabled =
        demo_layout(view, tkui_checkbox_utf8(row, "Enabled picture"), 180, TKUI_FILL, 0, 0);
    tkui_set_checked(api->picture_enabled, 1);
    api->picture_style = demo_layout(
        view, tkui_checkbox_utf8(row, "Custom padding / border"), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_api_bind(api, api->picture_mode, DEMO_API_PICTURE_MODE);
    demo_api_bind(api, api->picture_enabled, DEMO_API_PICTURE_ENABLED);
    demo_api_bind(api, api->picture_style, DEMO_API_PICTURE_STYLE);
    demo_label_utf8(view,
                    panel,
                    "Zoom fits the whole image. Fill preserves proportions and crops the edges.",
                    TKUI_FILL,
                    24);
    preview = demo_layout(view, tkui_column_layout(panel), TKUI_FILL, 120, 0, 0);
    api->picture = demo_layout(view, tkui_picture_box(preview), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(api->picture,
                              "The 96 x 64 sample comes from the same encoded bytes in memory, "
                              "the embedded array or a BMP file."));
    api->picture_status = demo_label_utf8(view, panel, "", TKUI_FILL, 28);
    api->picture_result = demo_api_picture_memory(api);
    demo_remember_status(view, api->picture_result);
    api->picture_source = "Memory";
    demo_api_build_gif(api);
}

/**
 * @brief Creates API pages and fills in information for the active tab.
 * @param api Non-null, caller-owned state of the API demo.
 * @param view Non-null, caller-owned state of the demo window.
 * @param window Script window; active object, ownership is not transferred.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @return TKUI_OK on success; API error code on failure to perform the action.
 */
static tkui_status demo_api_build(demo_api *api,
                                  demo_view *view,
                                  tkui_window *window,
                                  tkui_widget *parent)
{
    tkui_status update_result;
    int index;
    memset(api, 0, sizeof(*api));
    api->view = view;
    api->window = window;
    api->built_theme = tkui_app_theme_utf8(view->app);
    update_result = tkui_window_begin_update(window);
    demo_remember_status(view, update_result);
    if (update_result != TKUI_OK)
    {
        return view->operation_status;
    }
    for (index = DEMO_INPUT_PAGE; index <= DEMO_RATING_PAGE; ++index)
    {
        view->pages[index] = demo_layout(view,
                                         tkui_column_layout(tkui_tab_view_get_item(parent, index)),
                                         TKUI_FILL,
                                         TKUI_FILL,
                                         0,
                                         8);
    }
    demo_api_build_controls(api);
    demo_api_build_rating(api);
    demo_api_build_layout(api);
    demo_api_build_lifecycle(api);
    demo_api_build_pictures(api);
    demo_api_build_dialogs(api);
    demo_api_set_range(api, -50, 50, 2, 10);
    demo_api_refresh_page(api);
    demo_remember_status(view, tkui_window_end_update(window));
    return view->operation_status;
}

#endif
