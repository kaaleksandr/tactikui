/** @file tkui_sdl_app_label.c @brief Ownership and preparation of public SDL Label resources. */
#include "tkui_sdl_app_text_internal.h"
#include "tkui_sdl_label.h"
#include <string.h>

#ifdef TACTIK_TESTING
/** @brief How many natural-width requests required a new text block. */
size_t tkui_test_label_widths;
#endif

/**
 * @brief Discards unconfirmed resources and clears the natural-width cache.
 * @param label A changeable owner Label or NULL.
 * @return Returns nothing; current font/view/model is preserved.
 */
void tkui_sdl_app_label_discard(tkui_sdl_app_label *label)
{
    if (label)
    {
        tkui_label_view_destroy(label->pending_view);
        tkui_text_font_destroy(label->pending_font);
        label->pending_view = NULL;
        label->pending_font = NULL;
        label->measured_font = NULL;
    }
}

/**
 * @brief Removes resources in the order view, font, model without borrowing the system window.
 * @param label The passed owner object is either NULL; no active calls.
 * @return Returns nothing; all resources, including pending and own path, are released.
 */
void tkui_sdl_app_label_destroy(tkui_sdl_app_label *label)
{
    if (label)
    {
        tkui_sdl_label_destroy(label->control);
        tkui_sdl_app_label_discard(label);
        tkui_label_view_destroy(label->view);
        tkui_text_font_destroy(label->font);
        tkui_label_model_destroy(label->model);
        tkui_free(label->path);
        tkui_free(label);
    }
}

/**
 * @brief Prepares the font/view pair outside of the active text model replacement.
 * @param label Borrowed Label without pending; not NULL.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale New positive content scale with em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or error; current resources and model remain the same.
 */
tkui_status tkui_sdl_app_label_stage(tkui_sdl_app_label *label,
                                     const tkui_theme *theme,
                                     const tkui_style *style,
                                     float scale,
                                     int high_contrast)
{
    tkui_status status;
    if (!label || label->changing_text || label->pending_font || label->pending_view)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_sdl_app_font_open(label->cache,
                                    theme,
                                    style,
                                    scale,
                                    high_contrast,
                                    label->path,
                                    label->face,
                                    &label->pending_font);
    if (status == TKUI_OK)
    {
        status = tkui_label_view_create(label->model, label->pending_font, &label->pending_view);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_label_discard(label);
    }
    return status;
}

/**
 * @brief Publishes a new font/view pair, preserving the UTF-8 model and its highlighting.
 * @param label A changeable Label; not NULL, no pending means no action.
 * @return Returns nothing; the operation does not allocate memory or call user code.
 */
void tkui_sdl_app_label_commit(tkui_sdl_app_label *label)
{
    if (label && label->pending_font && label->pending_view)
    {
        if (label->control)
        {
            /* UI guard guarantees no handle; the old view is released after bind. */
            tkui_sdl_label_bind(label->control, label->model, label->pending_view);
        }
        if (label->measured_font != label->pending_font)
        {
            label->measured_font = NULL;
        }
        tkui_label_view_destroy(label->view);
        tkui_text_font_destroy(label->font);
        label->view = label->pending_view;
        label->font = label->pending_font;
        label->pending_view = NULL;
        label->pending_font = NULL;
    }
}

/**
 * @brief Creates a possessive set of models and resources without OS window and external callbacks.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param text Borrowing valid UTF-8 up to 65536 bytes with zero; not NULL.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive content scale; em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowing UTF-8 file up to 131072 bytes or NULL for directory; is being copied.
 * @param face TTC index of explicit file 0..65535; without file 0.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or model/resource/memory error; intermediate state released.
 */
tkui_status tkui_sdl_app_label_create(tkui_text_font_cache *cache,
                                      const char *text,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast,
                                      const char *path,
                                      int face,
                                      tkui_sdl_app_label **result)
{
    tkui_sdl_app_label *label;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    label = (tkui_sdl_app_label *)tkui_alloc(sizeof(*label));
    if (!label)
    {
        return TKUI_ERROR_MEMORY;
    }
    label->cache = cache;
    status = tkui_label_model_create(text, &label->model);
    label->face = face;
    if (status == TKUI_OK && path)
    {
        size_t bytes = strlen(path);
        if (bytes > 131072)
        {
            status = TKUI_ERROR_FORMAT;
        }
        else
        {
            label->path = (char *)tkui_alloc(bytes + 1);
            if (!label->path)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                memcpy(label->path, path, bytes + 1);
            }
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_label_stage(label, theme, style, scale, high_contrast);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_app_label_destroy(label);
        return status;
    }
    tkui_sdl_app_label_commit(label);
    *result = label;
    return TKUI_OK;
}

/**
 * @brief Measures the unwrapped width or height through the same view that will be drawn.
 * @param label Borrowed variable Label; not NULL.
 * @param width Internal physical width at vertical=1; non-negative.
 * @param vertical Zero requests width, one requests height Unicode wrap.
 * @param alignment LEFT/CENTER/RIGHT for subsequent drawing.
 * @param extent Mandatory output size without padding, saved on failure.
 * @return OK or check/text/memory error; pending is used before commit/discard.
 */
tkui_status tkui_sdl_app_label_measure(
    tkui_sdl_app_label *label, int width, int vertical, tkui_text_alignment alignment, int *extent)
{
    tkui_text_font *font;
    tkui_text_block_metrics metrics;
    tkui_text_placement placement;
    tkui_status status;
    uint64_t revision;
    if (!label || !extent || (vertical && width < 0))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    font = label->pending_font ? label->pending_font : label->font;
    revision = tkui_label_model_revision(label->model);
    if (!vertical)
    {
        if (label->measured_font != font || label->measured_revision != revision)
        {
            tkui_text_block *block = NULL;
            tkui_text_status measured = tkui_text_block_create(
                font, tkui_label_model_text(label->model), TKUI_TEXT_AUTO, 0, &block);
#ifdef TACTIK_TESTING
            ++tkui_test_label_widths;
#endif
            if (measured != TKUI_TEXT_OK)
            {
                return tkui_sdl_app_text_status(measured);
            }
            measured = tkui_text_block_measure(block, &metrics);
            tkui_text_block_destroy(block);
            if (measured != TKUI_TEXT_OK)
            {
                return tkui_sdl_app_text_status(measured);
            }
            label->natural_width = metrics.width;
            label->measured_revision = revision;
            label->measured_font = font;
        }
        *extent = label->natural_width;
        return TKUI_OK;
    }
    {
        tkui_core_rect bounds = { 0, 0, width, 0 };
        tkui_label_view *view = label->pending_view ? label->pending_view : label->view;
        status = tkui_label_view_prepare(view, &bounds, 0, 0, alignment, TKUI_LABEL_WRAP_UNICODE);
        if (status == TKUI_OK)
        {
            status = tkui_label_view_geometry(view, &placement, &metrics);
        }
    }
    if (status == TKUI_OK)
    {
        *extent = metrics.height;
    }
    return status;
}
