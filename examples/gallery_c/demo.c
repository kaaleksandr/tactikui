/**
 * @file
 * @brief Shows the library capabilities on C99 and saves the selected theme.
 */
#include "tactik/tui.h"
#include "tactik/tkui_system.h"
#include "demo_view.h"
#include "demo_api.h"
#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
#include "demo_sdl_smoke.h"
#endif

/**
 * @brief Updates the information for the selected demo tab.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void switch_page(tkui_event_utf8 *event, void *context)
{
    demo_api *api = (demo_api *)context;
    if (event->type == TKUI_CHANGE && event->source == api->view->pages_parent)
    {
        demo_api_refresh_page(api);
    }
}

/**
 * @brief Changes the mode of the entire demo by pressing the button.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void switch_theme(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        demo_select_mode((demo_view *)context, event->source);
    }
}

/**
 * @brief Updates the layout after manual or system theme changes.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void refresh_theme(tkui_event_utf8 *event, void *context)
{
    demo_api *api = (demo_api *)context;
#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
    demo_sdl_smoke_event(api->view, event);
#endif
    if (event->type == TKUI_THEME_CHANGE)
    {
        demo_refresh(api->view);
        if (api->view->sprite_skin == DEMO_SPRITE_CLASSIC)
        {
            demo_configure_sprite_theme(api->view, DEMO_SPRITE_CLASSIC);
        }
    }
    demo_api_event(api, event);
}

/**
 * @brief Selects the palette by the clicked button.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void switch_preset(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        demo_select_preset((demo_view *)context, event->source);
    }
}

/**
 * @brief Link the slider to the completion indicator.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void update_progress(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        demo_progress((demo_view *)context, event->value);
    }
}

/**
 * @brief Allows or denies editing of content.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void toggle_editing(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_enabled(view->input, event->value);
        tkui_set_enabled(view->slider, event->value);
        tkui_set_enabled(view->unit_type, event->value);
    }
}

/**
 * @brief Shows the selected priority after changing the radio button.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void change_priority(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE && event->value)
    {
        demo_select_priority((demo_view *)context, event->source);
    }
}

/**
 * @brief Displays the selected type after user or program modification.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void change_unit_type(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        demo_select_unit_type((demo_view *)context);
    }
}

/**
 * @brief Displays the text you typed without limiting its length.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void apply_text(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    size_t count;
    char *text;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    /* Capacity includes zero; two-pass reading does not limit the length of the input text. */
    count = tkui_get_text_utf8(view->input, NULL, 0);
    if (!count)
    {
        return;
    }
    text = (char *)tkui_alloc(count * sizeof(*text));
    if (!text)
    {
        tkui_set_text_utf8(view->status_label, "Not enough memory.");
        return;
    }
    if (tkui_get_text_utf8(view->input, text, count))
    {
        tkui_set_text_utf8(view->status_label, text[0] ? text : "Enter a unit name.");
    }
    tkui_free(text);
}

/**
 * @brief Restores the default values, keeping the selected theme.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void reset_controls(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    tkui_status update_result;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    /* The group is delaying the release, but the change handlers can work right here. */
    update_result = tkui_window_begin_update(view->window);
    demo_remember_status(view, update_result);
    if (update_result != TKUI_OK)
    {
        return;
    }
    tkui_set_text_utf8(view->input, "Alpha-1");
    tkui_set_enabled(view->input, 1);
    tkui_set_enabled(view->slider, 1);
    tkui_set_enabled(view->unit_type, 1);
    demo_remember_status(view, tkui_combo_box_set_current_index(view->unit_type, 0));
    tkui_set_checked(view->editable, 1);
    tkui_set_checked(view->priority_buttons[0], 1);
    tkui_set_value(view->slider, DEMO_INITIAL_VALUE);
    demo_progress(view, DEMO_INITIAL_VALUE);
    tkui_set_text_utf8(view->status_label, "Defaults restored.");
    demo_remember_status(view, tkui_window_end_update(view->window));
}

/**
 * @brief Creates a shared screen and processes messages until the window is closed.
 * @return Message loop code or demo application preparation error code.
 * @note With TACTIK_DEMO_SMOKE checks the veto of closing the companion and closes the main window.
 */
static int demo(void)
{
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    /* Data is stored permanently to avoid requiring local memory checks by the C library. */
    static demo_view view;
    static demo_api api;
    int result, index;
    if (!app)
    {
        return TKUI_ERROR_MEMORY;
    }
    window = tkui_window_create_utf8(
        app, "Tactik UI · API demo · C99", DEMO_WINDOW_WIDTH, DEMO_WINDOW_HEIGHT);
    if (!window)
    {
        result = (int)tkui_app_last_status(app);
        tkui_app_destroy(app);
        return result;
    }
    result = (int)demo_build(&view, app, window);
    memset(&api, 0, sizeof(api));
    if (result == TKUI_OK)
    {
        result = (int)demo_api_build(&api, &view, window, view.pages_parent);
    }
    if (result == TKUI_OK)
    {
        demo_remember_status(&view, tkui_set_text_align(view.theme_name, TKUI_TEXT_RIGHT));
        demo_remember_status(&view, tkui_set_text_align(view.status_label, TKUI_TEXT_CENTER));
        for (index = 0; index < TKUI_THEME_PRESET_COUNT; ++index)
        {
            demo_remember_status(
                &view, tkui_on_event_utf8(view.preset_buttons[index], switch_preset, &view, NULL));
        }
        for (index = TKUI_THEME_MODE_SYSTEM; index <= TKUI_THEME_MODE_DARK; ++index)
        {
            demo_remember_status(
                &view, tkui_on_event_utf8(view.mode_buttons[index], switch_theme, &view, NULL));
        }
        demo_remember_status(&view, tkui_on_event_utf8(view.pages_parent, switch_page, &api, NULL));
        demo_remember_status(&view,
                             tkui_on_event_utf8((tkui_widget *)window, refresh_theme, &api, NULL));
        demo_remember_status(&view, tkui_on_event_utf8(view.slider, update_progress, &view, NULL));
        demo_remember_status(&view, tkui_on_event_utf8(view.editable, toggle_editing, &view, NULL));
        demo_remember_status(&view,
                             tkui_on_event_utf8(view.unit_type, change_unit_type, &view, NULL));
        for (index = 0; index < DEMO_PRIORITY_COUNT; ++index)
        {
            demo_remember_status(
                &view,
                tkui_on_event_utf8(view.priority_buttons[index], change_priority, &view, NULL));
        }
        demo_remember_status(&view, tkui_on_event_utf8(view.apply, apply_text, &view, NULL));
        demo_remember_status(&view, tkui_on_event_utf8(view.reset, reset_controls, &view, NULL));
        result = (int)view.operation_status;
    }
    if (result == TKUI_OK)
    {
        demo_refresh(&view);
        tkui_window_show(window);
#ifdef TACTIK_EXAMPLE_SMOKE
        if (demo_smoke_requested())
        {
            demo_api_smoke_windows(&api);
#ifdef TACTIK_DEMO_SDL
            /* Select a gallery page before the smoke driver captures the presented surface. */
            const char *page = tkui_environment_utf8("TACTIK_DEMO_CAPTURE_PAGE");
            const char *mode = tkui_environment_utf8("TACTIK_DEMO_SMOKE");
            if (mode && (strcmp(mode, "sprites") == 0 || strcmp(mode, "sprites_classic") == 0 ||
                         strcmp(mode, "sprites_classic_dark") == 0))
            {
                const int classic = strcmp(mode, "sprites") != 0;
                const int dark = strcmp(mode, "sprites_classic_dark") == 0;
                const demo_sprite_skin skin = classic ? DEMO_SPRITE_CLASSIC : DEMO_SPRITE_SAMPLE;
                demo_remember_status(
                    &view, tkui_tab_view_set_current_index(view.pages_parent, DEMO_SPRITE_PAGE));
                demo_remember_status(&view,
                                     tkui_combo_box_set_current_index(view.sprite_selector, skin));
                if (classic)
                {
                    view.mode = dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT;
                    demo_remember_status(&view,
                                         tkui_app_set_preset(view.app, view.preset, view.mode));
                }
                if (view.sprite_skin != skin || view.sprite_dark != dark)
                {
                    demo_remember_status(&view, TKUI_ERROR_PLATFORM);
                }
                demo_remember_status(
                    &view,
                    tkui_set_text_utf8(
                        view.status_label,
                        "Choose System, Light or Dark. Tab navigates the controls."));
            }
            else if (page)
            {
                char *end;
                long index = strtol(page, &end, 10);
                if (end == page || *end || index < 0 || index >= DEMO_PAGE_COUNT)
                {
                    demo_remember_status(&view, TKUI_ERROR_ARGUMENT);
                }
                else
                {
                    demo_remember_status(
                        &view, tkui_tab_view_set_current_index(view.pages_parent, (int)index));
                }
            }
            tkui_status smoke_status = demo_sdl_smoke_start(window);
            demo_remember_status(&view, smoke_status);
            if (smoke_status != TKUI_OK)
            {
                demo_remember_status(&view, tkui_window_close(window));
            }
#else
            /* The complete builder and all captions are verified without closing the window manually. */
            demo_remember_status(&view, tkui_window_close(window));
#endif
        }
#endif
        result = tkui_app_run(app);
#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
        demo_sdl_smoke_finish(&view);
#endif
        if (view.operation_status != TKUI_OK)
        {
            /* Smoke and final update errors should be sent to CTest. */
            result = (int)view.operation_status;
        }
    }
    demo_api_dispose(&api);
    tkui_app_destroy(app);
    return result;
}

/**
 * @brief Runs the example through the standard runtime library.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    return (int)demo();
}
