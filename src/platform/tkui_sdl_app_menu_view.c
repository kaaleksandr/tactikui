/** @file tkui_sdl_app_menu_view.c @brief Atomic caption/font resources of the SDL menu level. */
#include "tkui_sdl_app_menu_view_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_unicode.h>
#include <string.h>

/**
 * @brief Releases the view of the previously borrowed model, resetting the record.
 * @param caption Requires a self-record or a null record.
 * @return Returns nothing; the overall level font is not released.
 */
void tkui_sdl_menu_caption_dispose(tkui_sdl_menu_caption *caption)
{
    tkui_caption_view_destroy(caption->view);
    tkui_label_model_destroy(caption->model);
    memset(caption, 0, sizeof(*caption));
}

/**
 * @brief Converts the wchar_t caption to its own UTF-8 model and measures the overall caption.
 * @param text A borrowed strict wchar_t string or NULL for empty.
 * @param font Borrowed invariant font until destroy caption; not NULL.
 * @param result Requires exit without resources; is preserved on failure.
 * @return OK or ARGUMENT/MEMORY/FORMAT/text error; caption limited to 65536 UTF-8 bytes.
 */
tkui_status tkui_sdl_menu_caption_create(const wchar_t *text,
                                         tkui_text_font *font,
                                         tkui_sdl_menu_caption *result)
{
    tkui_sdl_menu_caption next = { 0 };
    size_t bytes;
    char *utf8;
    tkui_status status;
    text = text ? text : L"";
    bytes = tkui_wide_to_utf8(text, NULL, 0);
    if (!bytes)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (bytes > 65537)
    {
        return TKUI_ERROR_FORMAT;
    }
    utf8 = (char *)tkui_alloc(bytes);
    if (!utf8)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_wide_to_utf8(text, utf8, bytes);
    status = tkui_label_model_create(utf8, &next.model);
    tkui_free(utf8);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(next.model, font, &next.view);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(next.view, &next.width, &next.height);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_menu_caption_dispose(&next);
        return status;
    }
    *result = next;
    return TKUI_OK;
}

/**
 * @brief Converts a non-negative DIP size to a physical layout range.
 * @param scale Verified positive final content scale.
 * @param value Non-negative DIP size.
 * @return Rounded size 0..TKUI_LAYOUT_MAX_EXTENT without overflow conversion.
 */
static int menu_pixels(float scale, int value)
{
    double pixels = value * (double)scale;
    return pixels >= TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : (int)(pixels + 0.5);
}

/**
 * @brief Releases an independent snapshot of the layer in the order of borrowing.
 * @param view A custom or partially created object; NULL is allowed.
 * @return Returns nothing; the original menu model is not affected.
 */
void tkui_sdl_menu_view_destroy(tkui_sdl_menu_view *view)
{
    if (view)
    {
        int index;
        for (index = 0; view->rows && index < view->count; ++index)
        {
            tkui_sdl_menu_caption_dispose(&view->rows[index].text);
            tkui_sdl_menu_caption_dispose(&view->rows[index].icon);
            tkui_sdl_menu_caption_dispose(&view->rows[index].shortcut);
        }
        tkui_free(view->rows);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Snapshot copies the row/level flags and measures the overall geometry without the SDK window.
 * @param model The borrowed valid model before return; not NULL.
 * @param parent SUBMENU ID or -1 for root; empty level is successful without allocations.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive final content scale, physical em 1..512.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowing UTF-8 font path or NULL for directory; not retained after return.
 * @param face TTC index 0..65535; without path must be 0.
 * @param result Mandatory possessive output; NULL on failure or empty level.
 * @return OK or argument/memory/font/encoding/bounds error, source is not changed.
 */
tkui_status tkui_sdl_menu_view_create(const tkui_menu_model *model,
                                      int parent,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast,
                                      const char *path,
                                      int face,
                                      tkui_sdl_menu_view **result)
{
    tkui_sdl_menu_view *view;
    tkui_sdl_menu_caption probe = { 0 };
    tkui_menu_metrics_input input = { 0 };
    tkui_status status;
    int first, id, count = 0, index = 0;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || parent < -1 || !tkui_core_theme_valid(theme) ||
        (style && !tkui_core_style_valid(style)) || !(scale > 0 && scale <= 512) || face < 0 ||
        face > 65535 || (!path && face) || (path && (!*path || !tkui_utf8_validate(path))) ||
        (parent >= 0 && (!tkui_core_menu_has_item(model, parent) ||
                         tkui_core_menu_node_at(model, parent)->item.kind != TKUI_MENU_SUBMENU)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    first = parent < 0 ? model->first_root : tkui_core_menu_node_at(model, parent)->first_child;
    for (id = first; id >= 0; id = tkui_core_menu_node_at(model, id)->next_sibling)
    {
        if (tkui_core_menu_has_item(model, id) &&
            tkui_core_menu_node_at(model, id)->parent == parent)
        {
            if ((size_t)count >= SIZE_MAX / sizeof(tkui_sdl_menu_row))
            {
                return TKUI_ERROR_MEMORY;
            }
            ++count;
        }
    }
    if (!count)
    {
        return TKUI_OK;
    }
    view = (tkui_sdl_menu_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->prepared_width = -1;
    view->count = count;
    status =
        tkui_sdl_app_font_open(NULL, theme, style, scale, high_contrast, path, face, &view->font);
    if (status == TKUI_OK)
    {
        view->rows = (tkui_sdl_menu_row *)tkui_alloc((size_t)count * sizeof(*view->rows));
        status = view->rows ? TKUI_OK : TKUI_ERROR_MEMORY;
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_menu_caption_create(L"", view->font, &probe);
        input.font_height = probe.height;
        tkui_sdl_menu_caption_dispose(&probe);
    }
    for (id = first; status == TKUI_OK && id >= 0;
         id = tkui_core_menu_node_at(model, id)->next_sibling)
    {
        const tkui_menu_node *node = tkui_core_menu_node_at(model, id);
        tkui_sdl_menu_row *row;
        if (!node->alive || node->parent != parent)
        {
            continue;
        }
        row = &view->rows[index++];
        row->id = id;
        row->kind = node->item.kind;
        row->enabled = node->item.enabled;
        row->checked = node->item.checked;
        if (row->kind != TKUI_MENU_SEPARATOR)
        {
            status = tkui_sdl_menu_caption_create(node->item.text, view->font, &row->text);
            if (status == TKUI_OK && node->item.icon_text && node->item.icon_text[0])
            {
                status = tkui_sdl_menu_caption_create(node->item.icon_text, view->font, &row->icon);
            }
            if (status == TKUI_OK && node->item.shortcut_text && node->item.shortcut_text[0])
            {
                status = tkui_sdl_menu_caption_create(
                    node->item.shortcut_text, view->font, &row->shortcut);
            }
            if (row->text.height > input.font_height)
            {
                input.font_height = row->text.height;
            }
            if (row->icon.height > input.font_height)
            {
                input.font_height = row->icon.height;
            }
            if (row->shortcut.height > input.font_height)
            {
                input.font_height = row->shortcut.height;
            }
        }
    }
    input.padding = menu_pixels(
        scale,
        !high_contrast && style && (style->override_mask & TKUI_STYLE_PADDING) ? style->padding
                                                                               : 8);
    input.inset = menu_pixels(scale, 4);
    if (input.inset < 1)
    {
        input.inset = 1;
    }
    input.separator_height = menu_pixels(scale, 9);
    input.icon_gap = menu_pixels(scale, 8);
    input.shortcut_gap = input.arrow_width = menu_pixels(scale, 20);
    input.minimum_width = menu_pixels(scale, 160);
    if (status == TKUI_OK && !tkui_core_menu_metrics_begin(&input, &view->natural))
    {
        status = TKUI_ERROR_FORMAT;
    }
    for (index = 0; status == TKUI_OK && index < count; ++index)
    {
        tkui_sdl_menu_row *row = &view->rows[index];
        if (!tkui_core_menu_metrics_add(&view->natural,
                                        row->kind,
                                        row->text.width,
                                        row->shortcut.width,
                                        row->icon.width,
                                        &row->offset))
        {
            status = TKUI_ERROR_FORMAT;
        }
    }
    if (status == TKUI_OK && !tkui_core_menu_metrics_finish(&view->natural))
    {
        status = TKUI_ERROR_FORMAT;
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_menu_view_destroy(view);
        return status;
    }
    view->metrics = view->natural;
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Prepares one field in the old cache or in the new temporary view.
 * @param caption Borrowed immutable own caption; not NULL, model can be NULL.
 * @param font Borrowed fixed common font; not NULL.
 * @param bounds Validated ordered field boundaries; not NULL.
 * @param alignment Permitted horizontal alignment.
 * @param pending Required output of new view when replace, otherwise it does not change.
 * @param replace A non-zero value creates a new view without changing the current caption.
 * @return OK or caption error; partial pending belongs to the caller before destroy.
 */
static tkui_status menu_caption_prepare(tkui_sdl_menu_caption *caption,
                                        tkui_text_font *font,
                                        const tkui_core_rect *bounds,
                                        tkui_text_alignment alignment,
                                        tkui_caption_view **pending,
                                        int replace)
{
    tkui_status status = TKUI_OK;
    if (!caption->model)
    {
        return TKUI_OK;
    }
    if (replace)
    {
        status = tkui_caption_view_create(caption->model, font, pending);
    }
    if (status == TKUI_OK)
    {
        status =
            tkui_caption_view_prepare(replace ? *pending : caption->view, bounds, 0, 0, alignment);
    }
    return status;
}

/**
 * @brief Finds the string by offset relative to the beginning of the menu content.
 * @param view A borrowed snapshot with ordered line offsets, not NULL.
 * @param offset The pixel between zero and the content height, including the bottom border.
 * @return The index of the first row at the bottom after the pixel or the number of rows at the end.
 */
static int menu_row_at(const tkui_sdl_menu_view *view, int offset)
{
    int first = 0, end = view->count;
    while (first < end)
    {
        int middle = first + (end - first) / 2;
        int bottom =
            middle + 1 < view->count ? view->rows[middle + 1].offset : view->natural.content_height;
        if (bottom <= offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return first;
}

/**
 * @brief Publishes visible strings and completes transitions of items that have gone outside the panel.
 * @param view Borrowed independent menu snapshot, not NULL.
 * @param first The index of the first visible row, or zero for an empty range.
 * @param end Index immediately after the last visible row, no more than the number of rows.
 * @return Returns nothing; the channels of the remaining lines on the screen are preserved.
 */
static void menu_visible_rows(tkui_sdl_menu_view *view, int first, int end)
{
    int index;
    for (index = view->first; index < view->end; ++index)
    {
        if (index < first || index >= end)
        {
            tkui_sdl_menu_row *row = &view->rows[index];
            memset(&row->hover_motion, 0, sizeof(row->hover_motion));
            memset(&row->press_motion, 0, sizeof(row->press_motion));
        }
    }
    view->first = first;
    view->end = end;
}

/**
 * @brief Atomically places menu captions, only handling visible lines when scrolling.
 * @param view Own independent snapshot of the layer; not NULL, models/fonts are not changed from outside.
 * @param width Positive actual framebuffer width.
 * @param height Positive actual framebuffer height.
 * @param top Non-negative desired scroll; limited to content.
 * @param alignment Permitted LEFT/CENTER/RIGHT of the main caption.
 * @return OK or ARGUMENT/MEMORY/FORMAT; rejecting preserves the previously published layout.
 */
tkui_status tkui_sdl_menu_view_arrange(
    tkui_sdl_menu_view *view, int width, int height, int top, tkui_text_alignment alignment)
{
    tkui_menu_metrics metrics;
    tkui_caption_view **pending = NULL;
    int index, replace, first, end, prepare_first, prepare_end;
    int64_t available, maximum;
    tkui_status status = TKUI_OK;
    if (!view || width <= 0 || height <= 0 || top < 0 || alignment < TKUI_TEXT_ALIGN_LEFT ||
        alignment > TKUI_TEXT_ALIGN_RIGHT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    metrics = view->natural;
    metrics.width = width;
    metrics.height = height;
    available = (int64_t)height - 2 * (int64_t)metrics.inset;
    maximum = metrics.content_height > available ? metrics.content_height - available : 0;
    if (available <= 0)
    {
        maximum = metrics.content_height;
    }
    if (top > maximum)
    {
        top = (int)maximum;
    }
    if (view->prepared && view->metrics.width == width && view->metrics.height == height &&
        view->top == top && view->alignment == alignment)
    {
        return TKUI_OK;
    }
    if (width <= 2 * (int64_t)metrics.inset || available <= 0)
    {
        /* An empty body only publishes the viewport; unprepared captions cannot be drawn. */
        menu_visible_rows(view, 0, 0);
        view->metrics = metrics;
        view->top = top;
        view->alignment = alignment;
        view->prepared = 1;
        return TKUI_OK;
    }
    first = menu_row_at(view, top);
    end = top + available >= metrics.content_height
              ? view->count
              : menu_row_at(view, top + (int)available - 1) + 1;
    /* After changing the width, you need new options for the whole image. When moving, leave the
       invisible captions in the cache until they appear. */
    prepare_first = view->prepared_width == width ? first : 0;
    prepare_end = view->prepared_width == width ? end : view->count;
    for (index = prepare_first; index < prepare_end; ++index)
    {
        tkui_core_rect row;
        tkui_menu_columns columns;
        if (!tkui_core_menu_project_row(
                &metrics, view->rows[index].kind, view->rows[index].offset, top, &row) ||
            !tkui_core_menu_columns_rect(&metrics, &row, &columns))
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    replace = view->prepared_width >= 0 && view->prepared_width != width;
    if (replace)
    {
        pending = (tkui_caption_view **)tkui_alloc((size_t)view->count * 3 * sizeof(*pending));
        if (!pending)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    for (index = prepare_first; status == TKUI_OK && index < prepare_end; ++index)
    {
        tkui_sdl_menu_row *item = &view->rows[index];
        tkui_core_rect row;
        tkui_menu_columns columns;
        tkui_caption_view *unused = NULL;
        if (item->kind == TKUI_MENU_SEPARATOR)
        {
            continue;
        }
        tkui_core_menu_project_row(&metrics, item->kind, item->offset, top, &row);
        tkui_core_menu_columns_rect(&metrics, &row, &columns);
        /* The same width and immutable model guarantee ready display cache without allocation. */
        status = menu_caption_prepare(&item->text,
                                      view->font,
                                      &columns.text,
                                      alignment,
                                      replace ? &pending[(size_t)index * 3] : &unused,
                                      replace);
        if (status == TKUI_OK)
        {
            status = menu_caption_prepare(&item->icon,
                                          view->font,
                                          &columns.icon,
                                          TKUI_TEXT_ALIGN_CENTER,
                                          replace ? &pending[(size_t)index * 3 + 1] : &unused,
                                          replace);
        }
        if (status == TKUI_OK)
        {
            status = menu_caption_prepare(&item->shortcut,
                                          view->font,
                                          &columns.shortcut,
                                          TKUI_TEXT_ALIGN_RIGHT,
                                          replace ? &pending[(size_t)index * 3 + 2] : &unused,
                                          replace);
        }
    }
    if (pending)
    {
        for (index = 0; index < view->count; ++index)
        {
            tkui_sdl_menu_caption *captions[3] = { &view->rows[index].text,
                                                   &view->rows[index].icon,
                                                   &view->rows[index].shortcut };
            int column;
            for (column = 0; column < 3; ++column)
            {
                tkui_caption_view *next = pending[(size_t)index * 3 + column];
                if (next && status == TKUI_OK)
                {
                    tkui_caption_view_destroy(captions[column]->view);
                    captions[column]->view = next;
                }
                else
                {
                    tkui_caption_view_destroy(next);
                }
            }
        }
        tkui_free(pending);
    }
    if (status == TKUI_OK)
    {
        menu_visible_rows(view, first, end);
        view->metrics = metrics;
        view->top = top;
        view->alignment = alignment;
        view->prepared_width = width;
        view->prepared = 1;
    }
    return status;
}
