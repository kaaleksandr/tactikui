/** @file tkui_sdl_app_content.c @brief Thematic ContentDialog on common SDL components. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

/**
 * @brief Checks for required strings and roles before creating a scene and modality.
 * @param options Borrowing parameters are either NULL; strings with NULL are valid until returned by the API.
 * @return OK, ARGUMENT for incorrect roles/Unicode or FORMAT over 65536 bytes per string.
 */
static tkui_status content_validate(const tkui_content_dialog_options_utf8 *options)
{
    const char *texts[5];
    int index;
    if (!options || !options->content || !*options->content || !options->close_button_text ||
        !*options->close_button_text || options->default_button < TKUI_CONTENT_DIALOG_BUTTON_NONE ||
        options->default_button > TKUI_CONTENT_DIALOG_BUTTON_CLOSE ||
        (options->default_button == TKUI_CONTENT_DIALOG_BUTTON_PRIMARY &&
         (!options->primary_button_text || !*options->primary_button_text)) ||
        (options->default_button == TKUI_CONTENT_DIALOG_BUTTON_SECONDARY &&
         (!options->secondary_button_text || !*options->secondary_button_text)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    texts[0] = options->title;
    texts[1] = options->content;
    texts[2] = options->primary_button_text;
    texts[3] = options->secondary_button_text;
    texts[4] = options->close_button_text;
    for (index = 0; index < 5; ++index)
    {
        if (texts[index] && !tkui_utf8_validate(texts[index]))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if (texts[index] && strlen(texts[index]) > 65536)
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    return TKUI_OK;
}

#ifdef TACTIK_SDL_APP_TEXT
/** @brief The context is borrowed by buttons/keyboard hooks until the own window is deleted. */
typedef struct content_dialog
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *scroll, *buttons[3];
    tkui_content_dialog_button default_button;
    tkui_dialog_result result;
    tkui_status status;
} content_dialog;

/**
 * @brief Holds the first build/scroll error until the API returns.
 * @param dialog Live borrowed context, not NULL.
 * @param status The status of the next action; OK does not change the previous error.
 * @return Returns nothing; error terminates the runner with a safe undo without action.
 */
static void content_remember(content_dialog *dialog, tkui_status status)
{
    if (status != TKUI_OK && dialog->status == TKUI_OK)
    {
        dialog->status = status;
        dialog->result = TKUI_DIALOG_CANCEL;
    }
}

/**
 * @brief Finalizes the selection by comparing the internal result to the public roles.
 * @param dialog Borrowed live context, not NULL.
 * @param index Index 0..2: primary, secondary, close; missing/unavailable button is ignored.
 * @return Returns nothing; the state of the caller options is not changed.
 */
static void content_choose(content_dialog *dialog, int index)
{
    if (dialog->buttons[index] &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, dialog->buttons[index]) &&
        tkui_core_tree_visible(&tkui_sdl_app_tree, dialog->buttons[index], NULL, NULL))
    {
        dialog->result = index == 0   ? TKUI_DIALOG_OK
                         : index == 1 ? TKUI_DIALOG_NO
                                      : TKUI_DIALOG_CANCEL;
    }
}

/**
 * @brief Accepts only the action of its own button after a common keyboard/mouse delivery.
 * @param event Borrowing UTF-8 snapshot, not NULL; other events are ignored.
 * @param context Borrowed content_dialog before window removal, not NULL.
 * @return Returns nothing; stops the selected role from syncing.
 */
static void content_receive(tkui_event_utf8 *event, void *context)
{
    content_dialog *dialog = (content_dialog *)context;
    int index;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    for (index = 0; index < 3; ++index)
    {
        if (event->source == dialog->buttons[index])
        {
            content_choose(dialog, index);
            return;
        }
    }
}

/**
 * @brief Performs Escape/default Enter and scroll, keeping Enter on the selected button.
 * @param window The window under the modal host guard, not NULL.
 * @param event Borrowed KEY_DOWN, not NULL.
 * @param context Borrowed content_dialog before window removal, not NULL.
 * @return 1 for processed command, otherwise 0; scroll error is retained until API exit.
 */
static int content_key(tkui_window *window, const tkui_sdl_event *event, void *context)
{
    content_dialog *dialog = (content_dialog *)context;
    if (event->key == TKUI_SDL_KEY_ESCAPE)
    {
        dialog->result = TKUI_DIALOG_CANCEL;
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_ENTER &&
        !(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        int index;
        for (index = 0; index < 3; ++index)
        {
            if (dialog->buttons[index] && window->input.focused == dialog->buttons[index]->state.id)
            {
                /* The common router supports down/up and pressed selected button. */
                return 0;
            }
        }
        if (dialog->default_button && !event->repeat)
        {
            content_choose(dialog, dialog->default_button - 1);
        }
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_PAGE_UP || event->key == TKUI_SDL_KEY_PAGE_DOWN ||
        event->key == TKUI_SDL_KEY_HOME || event->key == TKUI_SDL_KEY_END)
    {
        int y = 0, height = 0;
        int page = (int)((dialog->scroll->scroll.page.bottom - dialog->scroll->scroll.page.top) /
                         window->size.display_scale);
        content_remember(dialog, tkui_scroll_view_get_offset(dialog->scroll, NULL, &y));
        content_remember(dialog, tkui_scroll_view_get_content_size(dialog->scroll, NULL, &height));
        if (event->key == TKUI_SDL_KEY_HOME)
        {
            y = 0;
        }
        else if (event->key == TKUI_SDL_KEY_END)
        {
            y = height;
        }
        else if (event->key == TKUI_SDL_KEY_PAGE_DOWN)
        {
            y += page;
        }
        else
        {
            y = y > page ? y - page : 0;
        }
        content_remember(dialog, tkui_scroll_view_set_offset(dialog->scroll, 0, y));
        return 1;
    }
    return 0;
}

/**
 * @brief Builds the common ScrollView/action in one package and sets the height by real metrics.
 * @param dialog Null context with app/default_button, not NULL; window releases caller.
 * @param options Checked borrowing UTF-8 parameters, not NULL; strings are copied to widgets.
 * @return OK or factory/style/layout error; partial scene remains in window's possession.
 */
static tkui_status content_build(content_dialog *dialog,
                                 const tkui_content_dialog_options_utf8 *options)
{
    const char *labels[3] = { options->primary_button_text,
                              options->secondary_button_text,
                              options->close_button_text };
    tkui_widget *root, *content, *body, *actions;
    tkui_layout layout = tkui_layout_default();
    tkui_grid_track track = tkui_grid_track_default();
    int index, pass, first = dialog->default_button ? dialog->default_button - 1 : 2;
    dialog->window =
        tkui_window_create_utf8(dialog->app, options->title ? options->title : "", 560, 480);
    if (!dialog->window)
    {
        return tkui_app_last_status(dialog->app);
    }
    content_remember(dialog, tkui_window_begin_update(dialog->window));
    root = tkui_window_root(dialog->window);
    layout = tkui_get_layout(root);
    layout.padding = layout.gap = dialog->app->state.effective_theme.spacing;
    content_remember(dialog, tkui_set_layout(root, &layout));
    dialog->scroll = tkui_scroll_view(root);
    content = dialog->scroll ? tkui_column_layout(dialog->scroll) : NULL;
    if (!content)
    {
        return tkui_app_last_status(dialog->app);
    }
    layout.width = layout.height = TKUI_FILL;
    layout.grow = 1;
    layout.padding = 0;
    content_remember(dialog, tkui_set_layout(dialog->scroll, &layout));
    content_remember(dialog, tkui_scroll_view_set_axes(dialog->scroll, 0, 1));
    layout.height = TKUI_AUTO;
    layout.grow = 0;
    content_remember(dialog, tkui_set_layout(content, &layout));
    if (options->title && *options->title)
    {
        tkui_widget *title = tkui_label_utf8(content, options->title);
        tkui_style style = { 0 };
        if (!title)
        {
            return tkui_app_last_status(dialog->app);
        }
        style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_WEIGHT;
        style.font_size = dialog->app->state.effective_theme.font_size + 6;
        if (style.font_size > 96)
        {
            style.font_size = 96;
        }
        style.font_weight = 600;
        content_remember(dialog, tkui_set_style(title, &style));
    }
    body = tkui_label_utf8(content, options->content);
    actions = tkui_grid_layout(root, 1, 3);
    if (!body || !actions)
    {
        return tkui_app_last_status(dialog->app);
    }
    layout = tkui_layout_default();
    layout.width = TKUI_FILL;
    layout.gap = dialog->app->state.effective_theme.spacing;
    content_remember(dialog, tkui_set_layout(actions, &layout));
    track.size = TKUI_FILL;
    for (index = 0; index < 3; ++index)
    {
        content_remember(dialog, tkui_grid_set_column(actions, index, &track));
    }
    /* The first tab stop is the assigned action or safe closure; the grid positions are not changed. */
    for (pass = 0; pass < 3 && dialog->status == TKUI_OK; ++pass)
    {
        index = (first + pass) % 3;
        if (!labels[index] || !*labels[index])
        {
            continue;
        }
        dialog->buttons[index] = tkui_button_utf8(actions, labels[index]);
        if (!dialog->buttons[index])
        {
            return tkui_app_last_status(dialog->app);
        }
        layout = tkui_layout_default();
        layout.width = TKUI_FILL;
        content_remember(dialog, tkui_set_layout(dialog->buttons[index], &layout));
        content_remember(dialog, tkui_grid_set_cell(dialog->buttons[index], 0, index, 1, 1));
        content_remember(dialog,
                         tkui_on_event_utf8(dialog->buttons[index], content_receive, dialog, NULL));
        content_remember(dialog,
                         tkui_button_set_variant(dialog->buttons[index],
                                                 dialog->default_button ==
                                                         (tkui_content_dialog_button)(index + 1)
                                                     ? TKUI_BUTTON_PRIMARY
                                                     : TKUI_BUTTON_SECONDARY));
    }
    if (dialog->status == TKUI_OK)
    {
        dialog->window->modal_key = content_key;
        dialog->window->modal_context = dialog;
        content_remember(dialog, tkui_window_end_update(dialog->window));
        if (dialog->status == TKUI_OK)
        {
            int text_height = 0;
            int actions_height =
                actions->state.layout_bounds.bottom - actions->state.layout_bounds.top;
            int height;
            content_remember(dialog,
                             tkui_scroll_view_get_content_size(dialog->scroll, NULL, &text_height));
            /* The height is taken from the prepared captions, including the selected font and DPI. */
            height = text_height +
                     (int)(actions_height / (double)dialog->window->size.display_scale + 0.999) +
                     root->state.layout.padding * 2 + root->state.layout.gap;
            if (height < 240)
            {
                height = 240;
            }
            if (height > 640)
            {
                height = 640;
            }
            content_remember(dialog, tkui_window_set_client_size(dialog->window, 560, height));
        }
    }
    return dialog->status;
}
#endif

/**
 * @brief Shows the general thematic dialogue with the transactional lifetime of the own scene.
 * @param app Borrowed UI thread application, not NULL.
 * @param owner Requires accessible window of the same app outside update; borrowed until return.
 * @param options Required UTF-8 parameters; strings are borrowed before return, not changed.
 * @return PRIMARY/SECONDARY or NONE on safe shutdown/error; caused by last_status.
 */
tkui_content_dialog_result tkui_content_dialog_show_utf8(
    tkui_app *app, tkui_window *owner, const tkui_content_dialog_options_utf8 *options)
{
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_CONTENT_DIALOG_NONE;
    }
    if (tkui_sdl_app_widget_check(owner) != TKUI_OK || owner->state.kind != TKUI_WINDOW ||
        owner->state.app != app || owner->state.update_depth || app->state.quit_requested ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, owner))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_CONTENT_DIALOG_NONE;
    }
    status = content_validate(options);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_dialog_prepare(NULL);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_CONTENT_DIALOG_NONE;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        content_dialog dialog = { 0 };
        dialog.app = app;
        dialog.default_button = options->default_button;
        status = content_build(&dialog, options);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_modal_run(dialog.window, owner, &dialog.result);
        }
        if (status == TKUI_OK)
        {
            status = dialog.status;
        }
        tkui_window_destroy(dialog.window);
        tkui_sdl_app_remember(app, status);
        return status != TKUI_OK                 ? TKUI_CONTENT_DIALOG_NONE
               : dialog.result == TKUI_DIALOG_OK ? TKUI_CONTENT_DIALOG_PRIMARY
               : dialog.result == TKUI_DIALOG_NO ? TKUI_CONTENT_DIALOG_SECONDARY
                                                 : TKUI_CONTENT_DIALOG_NONE;
    }
#else
    tkui_sdl_app_remember(app, TKUI_ERROR_UNSUPPORTED);
    return TKUI_CONTENT_DIALOG_NONE;
#endif
}
