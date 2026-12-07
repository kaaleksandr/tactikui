/** @file tkui_sdl_app_button.c @brief Transactions caption/font resources SDL buttons. */
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <string.h>

/**
 * @brief Releases uncommitted view/font, including Off/On switch captions.
 * @param button Borrowing owner or NULL.
 * @return Returns nothing; committed resources and UTF-8 model are preserved.
 */
void tkui_sdl_app_button_discard(tkui_sdl_app_button *button)
{
    if (button)
    {
        tkui_caption_view_destroy(button->pending_view);
        tkui_text_font_destroy(button->pending_font);
        button->pending_view = NULL;
        button->pending_font = NULL;
        tkui_sdl_app_button_discard(button->toggle_content[0]);
        tkui_sdl_app_button_discard(button->toggle_content[1]);
    }
}

/**
 * @brief Removes text and Off/On captions without callbacks; pixels are owned by the state.picture node.
 * @param button The transferred ownership is either NULL; the pointer is invalid after the call.
 * @return Returns nothing; model/font live until all view using them are deleted.
 */
void tkui_sdl_app_button_destroy(tkui_sdl_app_button *button)
{
    if (button)
    {
        tkui_sdl_app_button_discard(button);
        tkui_caption_view_destroy(button->view);
        tkui_text_font_destroy(button->font);
        tkui_label_model_destroy(button->model);
        tkui_free(button->path);
        tkui_sdl_app_button_destroy(button->toggle_content[0]);
        tkui_sdl_app_button_destroy(button->toggle_content[1]);
        tkui_free(button);
    }
}

/**
 * @brief Prepares the physical font and caption cache, including Off/On, for the tree transaction.
 * @param button Borrowed owner without pending resources; not NULL.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive final content scale; em is limited to 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or error; if failed, partial pending is released, committed pair is previous.
 */
tkui_status tkui_sdl_app_button_stage(tkui_sdl_app_button *button,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast)
{
    tkui_status status;
    tkui_style effective = { 0 };
    if (!button || button->pending_font || button->pending_view)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (style)
    {
        effective = *style;
    }
    if (button->hyperlink && !(effective.override_mask & TKUI_STYLE_FONT_UNDERLINE))
    {
        /* Default belongs to the component type and does not change the style requested by the user. */
        effective.override_mask |= TKUI_STYLE_FONT_UNDERLINE;
        effective.font_underline = 1;
    }
    status = tkui_sdl_app_font_open(button->cache,
                                    theme,
                                    &effective,
                                    scale,
                                    high_contrast,
                                    button->path,
                                    button->face,
                                    &button->pending_font);
    if (status == TKUI_OK)
    {
        status =
            tkui_caption_view_create(button->model, button->pending_font, &button->pending_view);
    }
    if (status == TKUI_OK && button->toggle_content[0])
    {
        status = tkui_sdl_app_button_stage(
            button->toggle_content[0], theme, style, scale, high_contrast);
    }
    if (status == TKUI_OK && button->toggle_content[1])
    {
        status = tkui_sdl_app_button_stage(
            button->toggle_content[1], theme, style, scale, high_contrast);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_button_discard(button);
    }
    return status;
}

/**
 * @brief Publishes the caption/font and geometry of buttons, selections, RatingControl and Off/On along with the tree.
 * @param button Borrowing owner or NULL; no pending is allowed.
 * @return Returns nothing; the UTF-8 model and the logical state of the button are not changed.
 */
void tkui_sdl_app_button_commit(tkui_sdl_app_button *button)
{
    if (button && button->pending_font && button->pending_view)
    {
        tkui_caption_view_destroy(button->view);
        tkui_text_font_destroy(button->font);
        button->font = button->pending_font;
        button->view = button->pending_view;
        button->image_layout = button->pending_image_layout;
        button->choice_layout = button->pending_choice_layout;
        button->rating_layout = button->pending_rating_layout;
        button->toggle_input = button->pending_toggle_input;
        tkui_sdl_app_button_commit(button->toggle_content[0]);
        tkui_sdl_app_button_commit(button->toggle_content[1]);
        button->pending_font = NULL;
        button->pending_view = NULL;
    }
}

/**
 * @brief Creates a model and committed pair, postponing actual shaping until layout.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param text Copyable UTF-8 up to 65536 bytes; not NULL, transfers are preserved in the model.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive final content scale window; em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path The copyable UTF-8 path to 131072 bytes or NULL for the directory.
 * @param face TTC index 0..65535; if path=NULL equals 0.
 * @param hyperlink A non-zero value sets default underline without changing the explicit style.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or error; no partially created button is published.
 */
tkui_status tkui_sdl_app_button_create(tkui_text_font_cache *cache,
                                       const char *text,
                                       const tkui_theme *theme,
                                       const tkui_style *style,
                                       float scale,
                                       int high_contrast,
                                       const char *path,
                                       int face,
                                       int hyperlink,
                                       tkui_sdl_app_button **result)
{
    tkui_sdl_app_button *button;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    button = (tkui_sdl_app_button *)tkui_alloc(sizeof(*button));
    if (!button)
    {
        return TKUI_ERROR_MEMORY;
    }
    button->cache = cache;
    status = tkui_label_model_create(text, &button->model);
    button->face = face;
    button->hyperlink = hyperlink != 0;
    if (status == TKUI_OK && path)
    {
        size_t bytes = strlen(path);
        if (bytes > 131072)
        {
            status = TKUI_ERROR_FORMAT;
        }
        else
        {
            button->path = (char *)tkui_alloc(bytes + 1);
            if (!button->path)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                memcpy(button->path, path, bytes + 1);
            }
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_button_stage(button, theme, style, scale, high_contrast);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_button_destroy(button);
        return status;
    }
    tkui_sdl_app_button_commit(button);
    *result = button;
    return TKUI_OK;
}
