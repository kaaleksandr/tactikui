/** @file tkui_sdl_app_menu_bar_view.c @brief Hold, horizontal layout and hit SDL MenuBar. */
#include "tkui_sdl_app_menu_bar_view_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_unicode.h>
#include <string.h>
#include <limits.h>

/**
 * @brief Rounds the physical size to the overall layout limit without float->int overflow.
 * @param scale Verified positive final content scale.
 * @param value Non-negative DIP size.
 * @return Physical pixels 0..TKUI_LAYOUT_MAX_EXTENT.
 */
static int bar_pixels(float scale, int value)
{
    double pixels = scale * (double)value;
    return pixels >= TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : (int)(pixels + 0.5);
}

/**
 * @brief Releases independent caption and font in order of ownership.
 * @param view A custom or partially created snapshot; NULL is allowed.
 * @return Returns nothing; the source Menu model is not used or changed.
 */
void tkui_sdl_menu_bar_view_destroy(tkui_sdl_menu_bar_view *view)
{
    if (view)
    {
        int index;
        for (index = 0; view->items && index < view->count; ++index)
        {
            tkui_sdl_menu_caption_dispose(&view->items[index].text);
        }
        tkui_free(view->items);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief The snapshot copies the root captions, measures the real glyph and the common horizontal prefix.
 * @param model Borrowed valid Menu model before return; not NULL.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive final content scale up to 512.
 * @param high_contrast A non-zero value excludes glyph color and style overrides.
 * @param path Borrowed UTF-8 font path or NULL for the directory; not needed after return.
 * @param face TTC index 0..65535, without path equals zero.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or error; an empty model creates a view with the actual font height without items.
 */
tkui_status tkui_sdl_menu_bar_view_create(const tkui_menu_model *model,
                                          const tkui_theme *theme,
                                          const tkui_style *style,
                                          float scale,
                                          int high_contrast,
                                          const char *path,
                                          int face,
                                          tkui_sdl_menu_bar_view **result)
{
    tkui_sdl_menu_bar_view *view;
    tkui_sdl_menu_caption probe = { 0 };
    tkui_status status;
    int id, index = 0, count = 0, font_height = 0;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !tkui_core_theme_valid(theme) || (style && !tkui_core_style_valid(style)) ||
        !(scale > 0 && scale <= 512) || face < 0 || face > 65535 || (!path && face) ||
        (path && (!*path || !tkui_utf8_validate(path))))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (id = model->first_root; id >= 0; id = tkui_core_menu_node_at(model, id)->next_sibling)
    {
        if ((size_t)count >= SIZE_MAX / sizeof(tkui_sdl_menu_bar_item) || count == INT_MAX)
        {
            return TKUI_ERROR_MEMORY;
        }
        ++count;
    }
    view = (tkui_sdl_menu_bar_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->count = count;
    status =
        tkui_sdl_app_font_open(NULL, theme, style, scale, high_contrast, path, face, &view->font);
    if (status == TKUI_OK && count)
    {
        view->items = (tkui_sdl_menu_bar_item *)tkui_alloc((size_t)count * sizeof(*view->items));
        status = view->items ? TKUI_OK : TKUI_ERROR_MEMORY;
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_menu_caption_create(L"", view->font, &probe);
        font_height = probe.height;
        tkui_sdl_menu_caption_dispose(&probe);
    }
    for (id = model->first_root; status == TKUI_OK && id >= 0;
         id = tkui_core_menu_node_at(model, id)->next_sibling)
    {
        const tkui_menu_node *node = tkui_core_menu_node_at(model, id);
        tkui_sdl_menu_bar_item *item = &view->items[index++];
        item->id = id;
        item->enabled = node->item.enabled;
        item->kind = node->item.kind;
        status = tkui_sdl_menu_caption_create(node->item.text, view->font, &item->text);
        if (item->text.height > font_height)
        {
            font_height = item->text.height;
        }
    }
    if (status == TKUI_OK &&
        !tkui_core_menu_bar_metrics_begin(
            font_height,
            bar_pixels(scale,
                       !high_contrast && style && (style->override_mask & TKUI_STYLE_PADDING)
                           ? style->padding
                           : 8),
            bar_pixels(scale, 4),
            &view->metrics))
    {
        status = TKUI_ERROR_FORMAT;
    }
    for (index = 0; status == TKUI_OK && index < count; ++index)
    {
        tkui_sdl_menu_bar_item *item = &view->items[index];
        if (!tkui_core_menu_bar_metrics_add(
                &view->metrics, item->text.width, &item->left, &item->right))
        {
            status = TKUI_ERROR_FORMAT;
        }
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_menu_bar_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Prepares new caption views before atomic publishing all horizontal areas.
 * @param view Borrowed own snapshot; not NULL.
 * @param bounds Borrowed physical bounds width/height 0..INT_MAX; not NULL.
 * @param alignment Allowed LEFT/CENTER/RIGHT alignment of all headers.
 * @return OK or error without changing the current layout; identical arguments do not allocate memory.
 */
tkui_status tkui_sdl_menu_bar_view_arrange(tkui_sdl_menu_bar_view *view,
                                           const tkui_core_rect *bounds,
                                           tkui_text_alignment alignment)
{
    tkui_caption_view **pending;
    tkui_core_rect row;
    tkui_status status = TKUI_OK;
    int index;
    if (!view || !bounds || alignment < TKUI_TEXT_ALIGN_LEFT || alignment > TKUI_TEXT_ALIGN_RIGHT ||
        !tkui_core_menu_bar_project_item(bounds, 0, 0, &row))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (view->prepared && view->alignment == alignment &&
        !memcmp(bounds, &view->bounds, sizeof(*bounds)))
    {
        return TKUI_OK;
    }
    pending = view->count ? (tkui_caption_view **)tkui_alloc((size_t)view->count * sizeof(*pending))
                          : NULL;
    if (view->count && !pending)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (index = 0; status == TKUI_OK && index < view->count; ++index)
    {
        tkui_sdl_menu_bar_item *item = &view->items[index];
        int64_t inset, available;
        if (!tkui_core_menu_bar_project_item(bounds, item->left, item->right, &row))
        {
            status = TKUI_ERROR_FORMAT;
            break;
        }
        inset = (int64_t)view->metrics.padding + view->metrics.extra_width / 2;
        available = (int64_t)row.right - row.left;
        if (inset > available / 2)
        {
            inset = available / 2;
        }
        row.left = (int32_t)(row.left + inset);
        row.right = (int32_t)(row.right - inset);
        status = tkui_caption_view_create(item->text.model, view->font, &pending[index]);
        if (status == TKUI_OK)
        {
            /* Vertical padding does not reduce the font in the compact MenuBar. */
            status = tkui_caption_view_prepare(pending[index], &row, 0, 0, alignment);
        }
    }
    for (index = 0; index < view->count; ++index)
    {
        if (status == TKUI_OK)
        {
            tkui_caption_view_destroy(view->items[index].text.view);
            view->items[index].text.view = pending[index];
        }
        else
        {
            tkui_caption_view_destroy(pending[index]);
        }
    }
    tkui_free(pending);
    if (status == TKUI_OK)
    {
        view->bounds = *bounds;
        view->alignment = alignment;
        view->prepared = 1;
    }
    return status;
}

/**
 * @brief Determines the accessible header by an absolute point inside the viewport.
 * @param view Borrowed prepared snapshot or NULL.
 * @param x The physical absolute x coordinate of the framebuffer.
 * @param y The physical absolute y coordinate of the framebuffer.
 * @return The available root ID is either -1; snapshot and channels are not changed.
 */
int tkui_sdl_menu_bar_view_hit(const tkui_sdl_menu_bar_view *view, int32_t x, int32_t y)
{
    int index;
    if (!view || !view->prepared || x < view->bounds.left || x >= view->bounds.right ||
        y < view->bounds.top || y >= view->bounds.bottom)
    {
        return -1;
    }
    for (index = 0; index < view->count; ++index)
    {
        const tkui_sdl_menu_bar_item *item = &view->items[index];
        tkui_core_rect row;
        if (item->enabled && item->kind != TKUI_MENU_SEPARATOR &&
            tkui_core_menu_bar_project_item(&view->bounds, item->left, item->right, &row) &&
            x >= row.left && x < row.right)
        {
            return item->id;
        }
    }
    return -1;
}
