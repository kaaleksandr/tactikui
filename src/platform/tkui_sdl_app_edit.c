/** @file tkui_sdl_app_edit.c @brief Ownership and measurement of public SDL EditLine. */
#include "tkui_sdl_app_edit_internal.h"
#include <string.h>

/**
 * @brief Checks the UI thread before reading EditLine resources.
 * @return OK or THREAD/PLATFORM; set state is not affected.
 */
static tkui_status edit_thread_status(void)
{
    tkui_sdl_status status = tkui_sdl_check_thread();
    return status == TKUI_SDL_OK       ? TKUI_OK
           : status == TKUI_SDL_THREAD ? TKUI_ERROR_THREAD
                                       : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Discards the pending view before releasing the new font they borrowed.
 * @param edit A changeable UI thread set or NULL; no active operations.
 * @return Returns nothing; a foreign stream and NULL do not change anything.
 */
void tkui_sdl_app_edit_discard(tkui_sdl_app_edit *edit)
{
    if (edit_thread_status() != TKUI_OK || !edit)
    {
        return;
    }
    tkui_sdl_edit_control_discard_font(edit->control);
    if (edit->measured_font == edit->pending_font)
    {
        edit->measured_font = NULL;
    }
    tkui_text_font_destroy(edit->pending_font);
    edit->pending_font = NULL;
}

/**
 * @brief Removes controller/session to font/model and saves the set if stop fails.
 * @param edit The UI thread set to pass or NULL; no active operations.
 * @return OK or thread/session error; pending is removed before attempting to stop.
 */
tkui_status tkui_sdl_app_edit_destroy(tkui_sdl_app_edit *edit)
{
    tkui_status status;
    if (!edit)
    {
        return TKUI_OK;
    }
    status = edit_thread_status();
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_app_edit_discard(edit);
    status = tkui_sdl_edit_control_destroy(edit->control);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_text_font_destroy(edit->font);
    tkui_edit_model_destroy(edit->model);
    tkui_free(edit->path);
    tkui_free(edit->combo_committed);
    tkui_free(edit->command_keys);
    tkui_free(edit);
    return TKUI_OK;
}

/**
 * @brief Creates a possessive single-line editor with its own path and an inactive session.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param window Borrowed live SDL UI thread window before destroy result; not NULL.
 * @param text Copyable single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive content scale; total em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowing UTF-8 file up to 131072 bytes or NULL for directory; is being copied.
 * @param face TTC index 0..65535; without path equals 0.
 * @param result Mandatory possessive output, NULL on failure.
 * @return OK or error; partial model/font/controller are released, SDL input is not enabled.
 */
tkui_status tkui_sdl_app_edit_create(tkui_text_font_cache *cache,
                                     tkui_sdl_window *window,
                                     const char *text,
                                     const tkui_theme *theme,
                                     const tkui_style *style,
                                     float scale,
                                     int high_contrast,
                                     const char *path,
                                     int face,
                                     tkui_sdl_app_edit **result)
{
    tkui_sdl_app_edit *edit;
    tkui_sdl_size size;
    tkui_status status = edit_thread_status();
    const tkui_core_rect empty = { 0, 0, 0, 0 };
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (tkui_sdl_window_size(window, &size) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    edit = (tkui_sdl_app_edit *)tkui_alloc(sizeof(*edit));
    if (!edit)
    {
        return TKUI_ERROR_MEMORY;
    }
    edit->cache = cache;
    edit->face = face;
    status = tkui_edit_model_create(65536, &edit->model);
    if (status == TKUI_OK)
    {
        /* The public EditLine maintains the previous limit in UTF-16 units on both platforms. */
        status = tkui_edit_model_set_maximum_utf16(edit->model, 32767);
    }
    if (status == TKUI_OK)
    {
        status = tkui_edit_model_set(edit->model, text);
    }
    if (status == TKUI_OK && path)
    {
        size_t bytes = strlen(path);
        if (bytes > 131072)
        {
            status = TKUI_ERROR_FORMAT;
        }
        else
        {
            edit->path = (char *)tkui_alloc(bytes + 1);
            if (!edit->path)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                memcpy(edit->path, path, bytes + 1);
            }
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_font_open(
            edit->cache, theme, style, scale, high_contrast, path, face, &edit->font);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_edit_control_create(window, edit->model, edit->font, &edit->control);
    }
    if (status == TKUI_OK)
    {
        /* Zero geometry prepares the model, but inactive session does not change the SDK area window. */
        status =
            tkui_sdl_edit_control_prepare(edit->control, &empty, 0, 0, TKUI_TEXT_ALIGN_LEFT, 1);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_edit_destroy(edit);
        return status;
    }
    *result = edit;
    return TKUI_OK;
}

/**
 * @brief Opens a new font and prepares a controller snapshot without replacing the current font.
 * @param edit Prepared UI thread set without pending; not NULL, dirty projection is negotiated.
 * @param theme Borrowed new valid topic; not NULL.
 * @param style Borrowed new valid style or NULL.
 * @param scale Positive content scale; total em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or font/controller error; current resources and model are saved.
 * @note Before stage, the old SDK area is negotiated; the new font does not change it until commit/prepare.
 */
tkui_status tkui_sdl_app_edit_stage(tkui_sdl_app_edit *edit,
                                    const tkui_theme *theme,
                                    const tkui_style *style,
                                    float scale,
                                    int high_contrast)
{
    tkui_status status = edit_thread_status();
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!edit || edit->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_sdl_edit_control_prepare_current(edit->control);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_sdl_app_font_open(edit->cache,
                                    theme,
                                    style,
                                    scale,
                                    high_contrast,
                                    edit->path,
                                    edit->face,
                                    &edit->pending_font);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_edit_control_stage_font(edit->control, edit->pending_font);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_edit_discard(edit);
    }
    return status;
}

/**
 * @brief Prepares a regular or pending view with the final component geometry.
 * @param edit Borrowed live set of UI thread; not NULL.
 * @param bounds Borrowing ordered physical bounds; not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The width of the cart is 1..32767 physical pixels.
 * @return OK or error in preparation/SDK; pending does not change the SDK area.
 */
tkui_status tkui_sdl_app_edit_prepare(tkui_sdl_app_edit *edit,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment,
                                      int caret_width)
{
    tkui_status status = edit_thread_status();
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!edit)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return edit->pending_font
               ? tkui_sdl_edit_control_prepare_staged(
                     edit->control, bounds, padding_x, padding_y, alignment, caret_width)
               : tkui_sdl_edit_control_prepare(
                     edit->control, bounds, padding_x, padding_y, alignment, caret_width);
}

/**
 * @brief Publishes the controller view until the old font is released without allocations.
 * @param edit A changeable UI thread set or NULL; no active operations.
 * @return It returns nothing; a foreign stream and the absence of a pending change nothing.
 */
void tkui_sdl_app_edit_commit(tkui_sdl_app_edit *edit)
{
    if (edit_thread_status() == TKUI_OK && edit && edit->pending_font)
    {
        tkui_sdl_edit_control_commit_font(edit->control);
        if (edit->measured_font != edit->pending_font)
        {
            edit->measured_font = NULL;
        }
        tkui_text_font_destroy(edit->font);
        edit->font = edit->pending_font;
        edit->pending_font = NULL;
    }
}

/**
 * @brief Measures the baseline or password mask without affecting the IME projection/selection.
 * @param edit A live UI thread set that can be changed; not NULL.
 * @param result Required output metric without padding; saved on error.
 * @return OK or text/memory/stream error; re-generate request uses ready cache.
 */
tkui_status tkui_sdl_app_edit_measure(tkui_sdl_app_edit *edit, tkui_text_metrics *result)
{
    tkui_status status = edit_thread_status();
    tkui_text_font *font;
    uint64_t revision;
    int password;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!edit || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    font = edit->pending_font ? edit->pending_font : edit->font;
    revision = tkui_edit_model_revision(edit->model);
    password = tkui_edit_model_is_password(edit->model);
    if (edit->measured_font != font || edit->measured_revision != revision ||
        edit->measured_password != password)
    {
        tkui_text_layout *layout = NULL;
        tkui_text_metrics metrics;
        tkui_text_status measured =
            password
                ? tkui_text_layout_create_password(font, tkui_edit_model_text(edit->model), &layout)
                : tkui_text_layout_create(
                      font, tkui_edit_model_text(edit->model), TKUI_TEXT_AUTO, &layout);
        if (measured == TKUI_TEXT_OK)
        {
            measured = tkui_text_layout_metrics(layout, &metrics);
        }
        tkui_text_layout_destroy(layout);
        if (measured != TKUI_TEXT_OK)
        {
            return tkui_sdl_app_text_status(measured);
        }
        edit->metrics = metrics;
        edit->measured_font = font;
        edit->measured_revision = revision;
        edit->measured_password = password;
    }
    *result = edit->metrics;
    return TKUI_OK;
}
