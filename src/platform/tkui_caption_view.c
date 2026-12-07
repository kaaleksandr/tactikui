/** @file tkui_caption_view.c @brief Cache captions over common ellipsis/placement/draw text paths. */
#include "tkui_caption_view.h"
#include <limits.h>
#include <string.h>

/** @brief Ownership of snapshots and layouts is separated from borrowed models/fonts. */
struct tkui_caption_view
{
    tkui_label_model *model;
    tkui_text_font *font;
    char *text;
    tkui_text_layout *full, *display; /**< display only has a separate multipoint layout. */
    tkui_text_metrics metrics;
    tkui_text_placement placement;
    uint64_t revision, display_revision;
    int display_width, prepared;
};

/**
 * @brief Converts the output of the common text API to the status of the presentation.
 * @param status The result is shaping/placement/draw.
 * @return OK or ARGUMENT/MEMORY/IO/FORMAT; LIMIT corresponds to FORMAT.
 */
static tkui_status caption_status(tkui_text_status status)
{
    switch (status)
    {
        case TKUI_TEXT_OK:
            return TKUI_OK;
        case TKUI_TEXT_ARGUMENT:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_TEXT_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_TEXT_IO:
            return TKUI_ERROR_IO;
        default:
            return TKUI_ERROR_FORMAT;
    }
}

/**
 * @brief Creates a single-line snapshot, preserving the original model bytes for getters and events.
 * @param text Borrowing valid UTF-8 with zero up to 65536 bytes; not NULL.
 * @return The owner copy for tkui_free or NULL at OOM; CRLF returns one space.
 */
static char *caption_copy(const char *text)
{
    size_t bytes = strlen(text), source, target = 0;
    char *copy = (char *)tkui_alloc(bytes + 1);
    if (!copy)
    {
        return NULL;
    }
    for (source = 0; source < bytes; ++source)
    {
        unsigned char current = (unsigned char)text[source];
        if (current == '\r' || current == '\n' || current == '\t')
        {
            copy[target++] = ' ';
            if (current == '\r' && source + 1 < bytes && text[source + 1] == '\n')
            {
                ++source;
            }
        }
        else if (current == 0xe2 && source + 2 < bytes && (unsigned char)text[source + 1] == 0x80 &&
                 ((unsigned char)text[source + 2] == 0xa8 ||
                  (unsigned char)text[source + 2] == 0xa9))
        {
            copy[target++] = ' ';
            source += 2;
        }
        else
        {
            copy[target++] = text[source];
        }
    }
    copy[target] = 0;
    return copy;
}

/**
 * @brief Restores the full natural layout only after successful shaping of the image.
 * @param view Borrowed cache with live model and unchangeable font; not NULL.
 * @return OK or memory error/shaping; resolver mutation gives VALIDATION, old cache is kept.
 */
static tkui_status caption_full(tkui_caption_view *view)
{
    uint64_t revision = tkui_label_model_revision(view->model);
    tkui_text_layout *created = NULL;
    tkui_text_metrics metrics;
    tkui_status status;
    char *copy;
    if (view->full && view->revision == revision)
    {
        return TKUI_OK;
    }
    copy = caption_copy(tkui_label_model_text(view->model));
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = caption_status(tkui_text_layout_create(view->font, copy, TKUI_TEXT_AUTO, &created));
    if (status == TKUI_OK)
    {
        status = caption_status(tkui_text_layout_metrics(created, &metrics));
    }
    if (status == TKUI_OK && tkui_label_model_revision(view->model) != revision)
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status != TKUI_OK)
    {
        tkui_text_layout_destroy(created);
        tkui_free(copy);
        return status;
    }
    tkui_text_layout_destroy(view->full);
    tkui_free(view->text);
    view->full = created;
    view->text = copy;
    view->metrics = metrics;
    view->revision = revision;
    return TKUI_OK;
}

/**
 * @brief Creates an empty cache without changing the borrowed model/font.
 * @param model Borrowed active model before destroy view; not NULL.
 * @param font Borrowed unchangeable font until destroy view; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY; neither argument transfers ownership.
 */
tkui_status tkui_caption_view_create(tkui_label_model *model,
                                     tkui_text_font *font,
                                     tkui_caption_view **result)
{
    tkui_caption_view *view;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view = (tkui_caption_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    memset(view, 0, sizeof(*view));
    view->model = model;
    view->font = font;
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Releases its own snapshots/layouts before the font/model is released by the calling code.
 * @param view The transferred ownership is either NULL; after returning the pointer is invalid.
 * @return Returns nothing; borrowed model/fonts are not changed.
 */
void tkui_caption_view_destroy(tkui_caption_view *view)
{
    if (view)
    {
        tkui_text_layout_destroy(view->display);
        tkui_text_layout_destroy(view->full);
        tkui_free(view->text);
        tkui_free(view);
    }
}

/**
 * @brief Measures the source caption after converting the line separators to spaces.
 * @param view Borrowed cache with live model/font; not NULL.
 * @param width Required output of natural physical width without padding.
 * @param height Required output of full physical height without padding.
 * @return OK or argument/cache error; output changes only on success.
 */
tkui_status tkui_caption_view_measure(tkui_caption_view *view, int *width, int *height)
{
    tkui_status status;
    if (!view || !width || !height)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = caption_full(view);
    if (status == TKUI_OK)
    {
        *width = view->metrics.width;
        *height = view->metrics.height;
    }
    return status;
}

/**
 * @brief Prepares the polygon and the general geometry of the line before publishing a new drawing.
 * @param view Borrowed cache with live model/font; not NULL.
 * @param bounds Borrowed ordered physical boundaries; not NULL, extent to INT_MAX.
 * @param padding_x Non-negative horizontal indentation limited to half the width.
 * @param padding_y Non-negative vertical offset, reduced by the overall placement.
 * @param alignment LEFT/CENTER/RIGHT; center the line vertically.
 * @return OK or error; the previous display/placement is retained on failure.
 */
tkui_status tkui_caption_view_prepare(tkui_caption_view *view,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment)
{
    tkui_text_layout *created = NULL, *display = NULL;
    tkui_text_placement placement;
    tkui_status status;
    int width, horizontal, truncated;
    if (!view || !bounds || padding_x < 0 || padding_y < 0 || bounds->right < bounds->left ||
        bounds->bottom < bounds->top || alignment < TKUI_TEXT_ALIGN_LEFT ||
        alignment > TKUI_TEXT_ALIGN_RIGHT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((int64_t)bounds->right - bounds->left > INT_MAX ||
        (int64_t)bounds->bottom - bounds->top > INT_MAX)
    {
        return TKUI_ERROR_FORMAT;
    }
    status = caption_full(view);
    if (status != TKUI_OK)
    {
        return status;
    }
    width = bounds->right - bounds->left;
    horizontal = padding_x < width / 2 ? padding_x : width / 2;
    width -= 2 * horizontal;
    /* The line is already measured: its full layout is also suitable for drawing without a multi-dot. */
    if (view->metrics.width > width)
    {
        display = view->display;
        if (!display || view->display_revision != view->revision || view->display_width != width)
        {
            status = caption_status(tkui_text_layout_create_ellipsized(
                view->font, view->text, TKUI_TEXT_AUTO, width, &created, &truncated));
            if (status != TKUI_OK)
            {
                return status;
            }
            display = created;
        }
    }
    status = caption_status(tkui_text_place_line(
        display ? display : view->full, bounds, padding_x, padding_y, alignment, &placement));
    if (status == TKUI_OK && tkui_label_model_revision(view->model) != view->revision)
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status != TKUI_OK)
    {
        tkui_text_layout_destroy(created);
        return status;
    }
    if (display != view->display)
    {
        tkui_text_layout_destroy(view->display);
        view->display = display;
    }
    view->placement = placement;
    view->display_width = width;
    view->display_revision = view->revision;
    view->prepared = 1;
    return TKUI_OK;
}

/**
 * @brief Draws the only prepared snapshot through the common text draw with the dirty clip.
 * @param view Borrowed prepared cache with live model/font; not NULL.
 * @param surface Borrowed variable surface; not NULL, not retained.
 * @param rgb Text color 0xRRGGBB; alpha specifies the surface.
 * @return OK or ARGUMENT/VALIDATION/renderer error; if cache is not prepared, pixels are previous.
 */
tkui_status tkui_caption_view_draw(const tkui_caption_view *view,
                                   tkui_raster_surface *surface,
                                   uint32_t rgb)
{
    if (!view || !surface)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!view->prepared || view->display_revision != tkui_label_model_revision(view->model))
    {
        return TKUI_ERROR_VALIDATION;
    }
    return caption_status(tkui_text_draw_placed(
        view->display ? view->display : view->full, surface, &view->placement, rgb));
}

/**
 * @brief Checks the new placement of the prepared caption without reshaping.
 * @param view Borrowing ready cache, not NULL; model should remain the same.
 * @param bounds New borders in pixels with the previous width after indentation, not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment Alignment LEFT/CENTER/RIGHT.
 * @param placement Mandatory output of the placement, saved in case of error.
 * @return OK or geometry error or outdated caption; no memory allocated.
 */
tkui_status tkui_caption_view_place(const tkui_caption_view *view,
                                    const tkui_core_rect *bounds,
                                    int padding_x,
                                    int padding_y,
                                    tkui_text_alignment alignment,
                                    tkui_text_placement *placement)
{
    int64_t width;
    if (!view || !bounds || !placement || padding_x < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    width = (int64_t)bounds->right - bounds->left;
    if (width < 0 || width > INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    width -= 2 * (padding_x < width / 2 ? padding_x : width / 2);
    if (!view->prepared || view->display_width != width ||
        view->display_revision != tkui_label_model_revision(view->model))
    {
        return TKUI_ERROR_VALIDATION;
    }
    return caption_status(tkui_text_place_line(view->display ? view->display : view->full,
                                               bounds,
                                               padding_x,
                                               padding_y,
                                               alignment,
                                               placement));
}

/**
 * @brief Draws the prepared text along the new borders without reshaping.
 * @param view Borrowing ready cache, not NULL; model should remain the same.
 * @param surface Borrowed framebuffer with render area, not NULL.
 * @param rgb Text color 0xRRGGBB.
 * @param bounds New borders in pixels with the previous width after indentation, not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment Alignment LEFT/CENTER/RIGHT.
 * @return OK or caption, geometry, or drawing error; no memory allocated.
 */
tkui_status tkui_caption_view_draw_at(const tkui_caption_view *view,
                                      tkui_raster_surface *surface,
                                      uint32_t rgb,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment)
{
    tkui_text_placement placement;
    tkui_status status =
        tkui_caption_view_place(view, bounds, padding_x, padding_y, alignment, &placement);
    if (status != TKUI_OK)
    {
        return status;
    }
    return caption_status(tkui_text_draw_placed(
        view->display ? view->display : view->full, surface, &placement, rgb));
}

/**
 * @brief Cancels the first multipoint preparation, keeping the measured full string.
 * @param view Borrowed live caption cache, not NULL.
 * @return Returns nothing; the next prepare will re-select the displayed text.
 */
void tkui_caption_view_discard_display(tkui_caption_view *view)
{
    tkui_text_layout_destroy(view->display);
    view->display = NULL;
    view->prepared = 0;
}
