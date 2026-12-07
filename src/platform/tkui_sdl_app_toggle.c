/** @file tkui_sdl_app_toggle.c @brief Public status and Off/On SDL caption ToggleSwitch. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_button_internal.h"
#endif
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

/**
 * @brief Checks the flow, lifetime, and view before reading switch resources.
 * @param widget Live borrowed UI thread handle or NULL for failure check.
 * @return OK or ARGUMENT/THREAD with status saving in available app.
 */
static tkui_status toggle_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_TOGGLE_SWITCH)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Silently assigns a boolean state and continues the movement from the current portion.
 * @param widget Live ToggleSwitch UI thread; not NULL.
 * @param is_on Zero turns off, non-zero turns on.
 * @return OK or check error; font/layout is not changed, CHANGE is missing.
 */
tkui_status tkui_toggle_switch_set_is_on(tkui_widget *widget, int is_on)
{
    tkui_status status = toggle_check(widget);
    if (status == TKUI_OK)
    {
        tkui_set_checked(widget, is_on);
        status = tkui_app_last_status(widget->state.app);
    }
    return status;
}

/**
 * @brief Reads the logical state immediately, regardless of the position of the runner.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @return 1 for on, otherwise 0, including error; the cause is saved in the app.
 */
int tkui_toggle_switch_get_is_on(const tkui_widget *widget)
{
    if (toggle_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.checked != 0;
}

/**
 * @brief Overrides the selected caption through the common caption/layout transaction.
 * @param widget Live ToggleSwitch UI thread; not NULL.
 * @param content Copiable strict UTF-8 up to 65536 bytes with zero; empty hides the caption.
 * @param is_on 0 selects Off, 1 selects On.
 * @return OK or error; the previous text and geometry are retained on failure.
 */
static tkui_status toggle_set_content(tkui_widget *widget, const char *content, int is_on)
{
    tkui_status status = toggle_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!content || !tkui_utf8_validate(content))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (strlen(content) > 65536)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_FORMAT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_caption_set_text(widget, widget->button->toggle_content[is_on], content);
#else
    (void)is_on;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Assigns UTF-8 caption of the enabled state without CHANGE.
 * @param widget Live ToggleSwitch UI thread; not NULL.
 * @param content Copiable strict UTF-8 up to 65536 bytes; not NULL, empty hides caption.
 * @return OK or error; refuse preserves the previous text and layout.
 */
tkui_status tkui_toggle_switch_set_on_content_utf8(tkui_widget *widget, const char *content)
{
    return toggle_set_content(widget, content, 1);
}

/**
 * @brief Assigns UTF-8 disabled state caption without CHANGE.
 * @param widget Live ToggleSwitch UI thread; not NULL.
 * @param content Copiable strict UTF-8 up to 65536 bytes; not NULL, empty hides caption.
 * @return OK or error; refuse preserves the previous text and layout.
 */
tkui_status tkui_toggle_switch_set_off_content_utf8(tkui_widget *widget, const char *content)
{
    return toggle_set_content(widget, content, 0);
}

/**
 * @brief Borrows the selected committed UTF-8 text without allocations and state changes.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @param is_on 0 selects Off, 1 selects On.
 * @return Borrowing text until next write/delete or NULL on error.
 */
static const char *toggle_content(const tkui_widget *widget, int is_on)
{
    if (toggle_check(widget) != TKUI_OK)
    {
        return NULL;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return tkui_label_model_text(widget->button->toggle_content[is_on]->model);
#else
    (void)is_on;
    tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
    return NULL;
#endif
}

/**
 * @brief Copy selected UTF-8 text with the required contract capacity.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @param buffer Output without intersection with the inner string or NULL for the size query.
 * @param capacity Capacity in bytes with zero; ignored for NULL, small buffer is not changed.
 * @param is_on 0 selects Off, 1 selects On.
 * @return Required bytes with zero or 0 on error; no memory is allocated.
 */
static size_t toggle_get_content(const tkui_widget *widget,
                                 char *buffer,
                                 size_t capacity,
                                 int is_on)
{
    const char *content = toggle_content(widget, is_on);
    size_t required;
    if (!content)
    {
        return 0;
    }
    required = strlen(content) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, content, required);
    }
    return required;
}

/**
 * @brief Reads the included caption in UTF-8 without allocations.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @param buffer Output without intersection with the inner string or NULL for size.
 * @param capacity Capacity in bytes with zero; small buffer is retained, NULL ignores capacity.
 * @return Required bytes with zero or 0 on error.
 */
size_t tkui_toggle_switch_get_on_content_utf8(const tkui_widget *widget,
                                              char *buffer,
                                              size_t capacity)
{
    return toggle_get_content(widget, buffer, capacity, 1);
}

/**
 * @brief Reads the disabled caption in UTF-8 without allocations.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @param buffer Output without intersection with the inner string or NULL for size.
 * @param capacity Capacity in bytes with zero; small buffer is retained, NULL ignores capacity.
 * @return Required bytes with zero or 0 on error.
 */
size_t tkui_toggle_switch_get_off_content_utf8(const tkui_widget *widget,
                                               char *buffer,
                                               size_t capacity)
{
    return toggle_get_content(widget, buffer, capacity, 0);
}

/**
 * @brief Reads the included caption through a strict conversion wchar_t=2/4 without allocations.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @param buffer Output wchar_t or NULL for size; does not intersect with the inner string.
 * @param capacity A wchar_t number with zero; small buffer is saved, NULL ignores capacity.
 * @return Required wchar_t with zero or 0 on error.
 */
size_t tkui_toggle_switch_get_on_content(const tkui_widget *widget,
                                         wchar_t *buffer,
                                         size_t capacity)
{
    const char *content = toggle_content(widget, 1);
    return content ? tkui_utf8_to_wide(content, buffer, capacity) : 0;
}

/**
 * @brief Reads the disabled caption through strict conversion wchar_t=2/4 without allocations.
 * @param widget Live ToggleSwitch UI thread or NULL.
 * @param buffer Output wchar_t or NULL for size; does not intersect with the inner string.
 * @param capacity A wchar_t number with zero; small buffer is saved, NULL ignores capacity.
 * @return Required wchar_t with zero or 0 on error.
 */
size_t tkui_toggle_switch_get_off_content(const tkui_widget *widget,
                                          wchar_t *buffer,
                                          size_t capacity)
{
    const char *content = toggle_content(widget, 0);
    return content ? tkui_utf8_to_wide(content, buffer, capacity) : 0;
}
