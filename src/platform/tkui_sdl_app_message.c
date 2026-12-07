/** @file tkui_sdl_app_message.c @brief SDL system messages with common classic/UTF-8 contract. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#include <string.h>

#ifdef TACTIK_TESTING
/** @brief Replaces only the test build; NULL selects the actual system dialog. */
bool(SDLCALL *tkui_sdl_app_test_message_box)(const SDL_MessageBoxData *, int *);
#endif

/**
 * @brief Validates the application and the available owner before reading strings and entering the SDK.
 * @param app Borrowed UI thread application; NULL is rejected.
 * @param owner Borrowing live window of the same application or NULL.
 * @return OK or argument/stream error; the other stream does not change the application state.
 */
static tkui_status message_check(tkui_app *app, tkui_window *owner)
{
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(app, status);
    }
    if (app->state.quit_requested ||
        (owner &&
         (tkui_sdl_app_widget_check(owner) != TKUI_OK || owner->state.app != app ||
          owner->state.kind != TKUI_WINDOW || !owner->state.enabled || owner->state.update_depth)))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    return TKUI_OK;
}

/**
 * @brief Displays the SDL synchronous message regardless of the library's text stack.
 * @param app Borrowed UI thread application; not NULL.
 * @param owner Available live app window outside of update package or NULL; does not transfer ownership.
 * @param title Borrowed valid UTF-8 header before return; not NULL.
 * @param text Borrowing valid UTF-8 text before returning; not NULL.
 * @param buttons One of the six public button sets.
 * @param icon Message icon; QUESTION uses the SDL information icon.
 * @param default_button The zero index of the button in the public enumeration order.
 * @return Selected TKUI_DIALOG_*, CANCEL when closed without response, NONE when error in the app.
 * @note Owner input accumulated during the SDK display is eliminated before return.
 */
tkui_dialog_result tkui_message_box_utf8(tkui_app *app,
                                         tkui_window *owner,
                                         const char *title,
                                         const char *text,
                                         tkui_message_box_buttons buttons,
                                         tkui_message_box_icon icon,
                                         int default_button)
{
    static const int counts[] = { 1, 2, 2, 3, 2, 3 };
    static const int answers[][3] = {
        { TKUI_DIALOG_OK, 0, 0 },
        { TKUI_DIALOG_OK, TKUI_DIALOG_CANCEL, 0 },
        { TKUI_DIALOG_YES, TKUI_DIALOG_NO, 0 },
        { TKUI_DIALOG_YES, TKUI_DIALOG_NO, TKUI_DIALOG_CANCEL },
        { TKUI_DIALOG_RETRY, TKUI_DIALOG_CANCEL, 0 },
        { TKUI_DIALOG_ABORT, TKUI_DIALOG_RETRY, TKUI_DIALOG_IGNORE }
    };
    static const char *labels[] = { "", "OK", "Cancel", "Abort", "Retry", "Ignore", "Yes", "No" };
    static const SDL_MessageBoxFlags icons[] = { 0,
                                                 SDL_MESSAGEBOX_INFORMATION,
                                                 SDL_MESSAGEBOX_WARNING,
                                                 SDL_MESSAGEBOX_ERROR,
                                                 SDL_MESSAGEBOX_INFORMATION };
    SDL_MessageBoxData data;
    SDL_MessageBoxButtonData choices[3];
    tkui_sdl_app_sdk_guard guard;
    tkui_status status = message_check(app, owner);
    int index, selected = -1, found = 0;
    void *native = NULL;
    bool shown;
    uint64_t started;
    if (status != TKUI_OK)
    {
        return TKUI_DIALOG_NONE;
    }
    if (!tkui_utf8_validate(title) || !tkui_utf8_validate(text) || buttons < TKUI_MESSAGE_OK ||
        buttons > TKUI_MESSAGE_ABORT_RETRY_IGNORE || icon < TKUI_MESSAGE_ICON_NONE ||
        icon > TKUI_MESSAGE_ICON_QUESTION || default_button < 0 ||
        default_button >= counts[buttons])
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    memset(&data, 0, sizeof(data));
    memset(choices, 0, sizeof(choices));
    data.flags = icons[icon] | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    data.title = title;
    data.message = text;
    data.numbuttons = counts[buttons];
    data.buttons = choices;
    for (index = 0; index < data.numbuttons; ++index)
    {
        choices[index].buttonID = answers[buttons][index];
        choices[index].text = labels[choices[index].buttonID];
        if (index == default_button)
        {
            choices[index].flags |= SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
        }
        /* Escape only cancels sets with Cancel; single OK is also closed with the key. */
        if (choices[index].buttonID == TKUI_DIALOG_CANCEL || buttons == TKUI_MESSAGE_OK)
        {
            choices[index].flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
        }
    }
    status = tkui_sdl_app_dialog_prepare(owner);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return TKUI_DIALOG_NONE;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    if (owner && tkui_sdl_window_native_handle(owner->native, &native) != TKUI_SDL_OK)
    {
        tkui_sdl_app_sdk_leave(app, guard);
        tkui_sdl_app_remember(app, TKUI_ERROR_PLATFORM);
        return TKUI_DIALOG_NONE;
    }
    data.window = (SDL_Window *)native;
    started = SDL_GetTicksNS();
    /* The SDK can call system event watchers; public reentry is prohibited by the guard. */
#ifdef TACTIK_TESTING
    shown = tkui_sdl_app_test_message_box ? tkui_sdl_app_test_message_box(&data, &selected)
                                          : SDL_ShowMessageBox(&data, &selected);
#else
    shown = SDL_ShowMessageBox(&data, &selected);
#endif
    tkui_sdl_app_dialog_discard_input(native, started);
    tkui_sdl_app_sdk_leave(app, guard);
    for (index = 0; index < data.numbuttons; ++index)
    {
        found |= selected == choices[index].buttonID;
    }
    status = shown && (selected == -1 || found) ? TKUI_OK : TKUI_ERROR_PLATFORM;
    tkui_sdl_app_remember(app, status);
    return status != TKUI_OK ? TKUI_DIALOG_NONE
           : selected == -1  ? TKUI_DIALOG_CANCEL
                             : (tkui_dialog_result)selected;
}

/**
 * @brief Converts classic strings and calls the unique UTF-8 path of the SDL message.
 * @param app Borrowed UI thread application; not NULL.
 * @param owner Available live window app or NULL; borrowed until returned.
 * @param title Valid UTF-16 with wchar_t=2 or Unicode scalars with wchar_t=4; not NULL.
 * @param text Text with the same encoding and ownership rules as title; not NULL.
 * @param buttons A public set of buttons.
 * @param icon A public system icon.
 * @param default_button The zero index of the dial button.
 * @return Answer either NONE on error; temporary copies are always released.
 */
tkui_dialog_result tkui_message_box(tkui_app *app,
                                    tkui_window *owner,
                                    const wchar_t *title,
                                    const wchar_t *text,
                                    tkui_message_box_buttons buttons,
                                    tkui_message_box_icon icon,
                                    int default_button)
{
    size_t title_size, text_size;
    char *title_copy, *text_copy;
    tkui_dialog_result result;
    if (message_check(app, owner) != TKUI_OK)
    {
        return TKUI_DIALOG_NONE;
    }
    title_size = tkui_wide_to_utf8(title, NULL, 0);
    text_size = tkui_wide_to_utf8(text, NULL, 0);
    if (!title_size || !text_size)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    title_copy = (char *)tkui_alloc(title_size);
    text_copy = (char *)tkui_alloc(text_size);
    if (!title_copy || !text_copy)
    {
        tkui_free(title_copy);
        tkui_free(text_copy);
        tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        return TKUI_DIALOG_NONE;
    }
    tkui_wide_to_utf8(title, title_copy, title_size);
    tkui_wide_to_utf8(text, text_copy, text_size);
    result =
        tkui_message_box_utf8(app, owner, title_copy, text_copy, buttons, icon, default_button);
    tkui_free(title_copy);
    tkui_free(text_copy);
    return result;
}
