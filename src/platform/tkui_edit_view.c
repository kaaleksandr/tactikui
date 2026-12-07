/** @file tkui_edit_view.c @brief General layout of the editor with line cache, highlighting and scrolling. */
#include "tkui_edit_view.h"
#include "../core/tkui_raster_internal.h"
#include "../core/tkui_word.h"
#include <limits.h>
#include <string.h>

/** @brief The state of the view; all system resources and timers remain with the owner. */
struct tkui_edit_view
{
    tkui_edit_model *model;
    tkui_text_font *font;
    tkui_text_layout *layout;
    char *text;
    tkui_text_rect *rectangles;
    size_t rectangle_count, rectangle_capacity;
    tkui_text_caret anchor, caret;
    tkui_text_caret override_caret;
    tkui_core_rect bounds;
    tkui_text_placement placement;
    tkui_text_alignment alignment;
    int padding_x, padding_y, prepared, font_dirty, caret_width, cursor_override, password;
    int64_t scroll;
};

/**
 * @brief Converts the state of the text module to the general state of the view.
 * @param status The result of the text API.
 * @return OK or the corresponding error code; LIMIT corresponds to FORMAT.
 */
static tkui_status edit_view_status(tkui_text_status status)
{
    if (status == TKUI_TEXT_OK)
    {
        return TKUI_OK;
    }
    if (status == TKUI_TEXT_ARGUMENT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (status == TKUI_TEXT_MEMORY)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (status == TKUI_TEXT_IO)
    {
        return TKUI_ERROR_IO;
    }
    return TKUI_ERROR_FORMAT;
}

/**
 * @brief Creates an empty cache with the borrowed model and font.
 * @param model Active model; not NULL, lives longer view.
 * @param font The current font; not NULL, lives until set_font/destroy.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_edit_view_create(tkui_edit_model *model,
                                  tkui_text_font *font,
                                  tkui_edit_view **result)
{
    tkui_edit_view *view;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view = (tkui_edit_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->model = model;
    view->font = font;
    view->font_dirty = 1;
    view->caret_width = 1;
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Releases only the data-owning views.
 * @param view The object to be passed is either NULL.
 * @return Returns nothing; model and font are preserved.
 */
void tkui_edit_view_destroy(tkui_edit_view *view)
{
    if (view)
    {
        tkui_text_layout_destroy(view->layout);
        tkui_free(view->text);
        tkui_free(view->rectangles);
        tkui_free(view);
    }
}

/**
 * @brief Disables a string when changing the font or its fallback string.
 * @param view A view that can be modified; not NULL.
 * @param font Borrowed new font; not NULL.
 * @return OK or ARGUMENT; the old layout remains independent of the old font.
 */
tkui_status tkui_edit_view_set_font(tkui_edit_view *view, tkui_text_font *font)
{
    if (!view || !font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view->font = font;
    view->font_dirty = 1;
    return TKUI_OK;
}

/**
 * @brief Changes the apparent width of the cart without interfering with the font and model.
 * @param view A view that can be modified; not NULL.
 * @param width Thickness from 1 to 32767 physical pixels, calculated by the owner.
 * @return OK or ARGUMENT with the previous value.
 */
tkui_status tkui_edit_view_set_caret_width(tkui_edit_view *view, int width)
{
    if (!view || width < 1 || width > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view->caret_width = width;
    return TKUI_OK;
}

/**
 * @brief Specifies a separate projection cart without changing the model selection.
 * @param view A view that can be modified; not NULL.
 * @param caret The current position in the prepared text to be copied or NULL to reset.
 * @return OK or ARGUMENT with the previous override.
 */
tkui_status tkui_edit_view_set_caret_override(tkui_edit_view *view, const tkui_text_caret *caret)
{
    int x;
    if (!view)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (caret)
    {
        if (!view->prepared || strcmp(view->text, tkui_edit_model_text(view->model)) != 0 ||
            tkui_text_grapheme_geometry(view->layout, caret, &x) != TKUI_TEXT_OK)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        view->override_caret = *caret;
        view->cursor_override = 1;
    }
    else
    {
        view->cursor_override = 0;
        view->caret.byte_offset = SIZE_MAX;
    }
    return TKUI_OK;
}

/**
 * @brief Prepares a new frame before changing the cache and any drawing.
 * @param view A view that can be modified; not NULL.
 * @param bounds Borrowing element boundaries; not NULL.
 * @param padding_x Non-negative horizontal indentation.
 * @param padding_y Non-negative vertical indentation.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param ensure_caret A non-zero value ensures visibility of the carriage.
 * @return OK or error; error saves the previous cache and model.
 */
tkui_status tkui_edit_view_prepare(tkui_edit_view *view,
                                   const tkui_core_rect *bounds,
                                   int padding_x,
                                   int padding_y,
                                   tkui_text_alignment alignment,
                                   int ensure_caret)
{
    const char *text;
    tkui_text_layout *layout, *created = NULL;
    tkui_text_rect *rectangles = NULL;
    tkui_text_placement placement;
    tkui_text_caret anchor, caret;
    tkui_text_metrics metrics;
    char *copy = NULL;
    size_t anchor_byte, caret_byte, count = 0;
    int changed, caret_x;
    int64_t available, scroll, minimum, maximum, screen_x, origin, caret_width;
    tkui_text_status text_status;
    tkui_status status = TKUI_OK;
    if (!view || !bounds || padding_x < 0 || padding_y < 0 || bounds->right < bounds->left ||
        bounds->bottom < bounds->top || alignment < TKUI_TEXT_ALIGN_LEFT ||
        alignment > TKUI_TEXT_ALIGN_RIGHT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    text = tkui_edit_model_text(view->model);
    tkui_edit_model_selection(view->model, &anchor_byte, &caret_byte);
    changed = !view->text || strcmp(view->text, text) != 0;
    layout = view->layout;
    if (changed)
    {
        size_t bytes = strlen(text) + 1;
        copy = (char *)tkui_alloc(bytes);
        if (!copy)
        {
            return TKUI_ERROR_MEMORY;
        }
        memcpy(copy, text, bytes);
    }
    if (changed || view->font_dirty || view->password != tkui_edit_model_is_password(view->model))
    {
        text_status = tkui_edit_model_is_password(view->model)
                          ? tkui_text_layout_create_password(view->font, text, &created)
                          : tkui_text_layout_create(view->font, text, TKUI_TEXT_AUTO, &created);
        if (text_status != TKUI_TEXT_OK)
        {
            status = edit_view_status(text_status);
            goto cleanup;
        }
        layout = created;
    }
    text_status = tkui_text_place_line(layout, bounds, padding_x, padding_y, alignment, &placement);
    if (text_status != TKUI_TEXT_OK)
    {
        status = edit_view_status(text_status);
        goto cleanup;
    }
    anchor = view->anchor;
    caret = view->caret;
    if (changed || anchor.byte_offset != anchor_byte)
    {
        anchor.byte_offset = anchor_byte;
        anchor.affinity = anchor_byte <= caret_byte ? TKUI_TEXT_DOWNSTREAM : TKUI_TEXT_UPSTREAM;
    }
    if (changed || caret.byte_offset != caret_byte)
    {
        caret.byte_offset = caret_byte;
        caret.affinity = anchor_byte < caret_byte ? TKUI_TEXT_UPSTREAM : TKUI_TEXT_DOWNSTREAM;
    }
    if (view->cursor_override)
    {
        caret = view->override_caret;
    }
    text_status = tkui_text_grapheme_geometry(layout, &caret, &caret_x);
    if (text_status != TKUI_TEXT_OK)
    {
        status = edit_view_status(text_status);
        goto cleanup;
    }
    tkui_text_layout_metrics(layout, &metrics);
    available = (int64_t)placement.clip.right - placement.clip.left;
    caret_width = view->caret_width < available ? view->caret_width : available;
    scroll = view->scroll;
    if (available <= 0 || metrics.width < available)
    {
        scroll = 0;
        if (ensure_caret && available > 0 &&
            (int64_t)placement.x + caret_x + caret_width > placement.clip.right)
        {
            /* For a right-aligned blank line, the explicit width of the cart is also reserved. */
            scroll = (int64_t)placement.x + caret_x - placement.clip.right + caret_width;
        }
    }
    else
    {
        minimum = (int64_t)placement.x - placement.clip.left;
        maximum = (int64_t)placement.x + metrics.width - placement.clip.right + caret_width;
        scroll = scroll < minimum ? minimum : (scroll > maximum ? maximum : scroll);
        if (ensure_caret)
        {
            screen_x = (int64_t)placement.x + caret_x - scroll;
            if (screen_x < placement.clip.left)
            {
                scroll -= placement.clip.left - screen_x;
            }
            else if (screen_x + caret_width > placement.clip.right)
            {
                scroll += screen_x - placement.clip.right + caret_width;
            }
            scroll = scroll < minimum ? minimum : (scroll > maximum ? maximum : scroll);
        }
    }
    origin = (int64_t)placement.x - scroll;
    if (origin < INT_MIN || origin > INT_MAX)
    {
        status = TKUI_ERROR_FORMAT;
        goto cleanup;
    }
    placement.x = (int)origin;
    text_status = tkui_text_selection_rects(layout, anchor_byte, caret_byte, NULL, 0, &count);
    if (text_status != TKUI_TEXT_OK)
    {
        status = edit_view_status(text_status);
        goto cleanup;
    }
    if (count > view->rectangle_capacity)
    {
        rectangles = (tkui_text_rect *)tkui_alloc(count * sizeof(*rectangles));
        if (!rectangles)
        {
            status = TKUI_ERROR_MEMORY;
            goto cleanup;
        }
    }
    /* All checks/allocations are completed: output can be written without subsequent revocation. */
    tkui_text_selection_rects(layout,
                              anchor_byte,
                              caret_byte,
                              rectangles ? rectangles : view->rectangles,
                              rectangles ? count : view->rectangle_capacity,
                              &count);
    if (created)
    {
        tkui_text_layout_destroy(view->layout);
        view->layout = created;
        created = NULL;
    }
    if (copy)
    {
        tkui_free(view->text);
        view->text = copy;
        copy = NULL;
    }
    if (rectangles)
    {
        tkui_free(view->rectangles);
        view->rectangles = rectangles;
        view->rectangle_capacity = count;
        rectangles = NULL;
    }
    view->rectangle_count = count;
    view->anchor = anchor;
    view->caret = caret;
    view->bounds = *bounds;
    view->placement = placement;
    view->padding_x = padding_x;
    view->padding_y = padding_y;
    view->alignment = alignment;
    view->scroll = scroll;
    view->prepared = 1;
    view->font_dirty = 0;
    view->password = tkui_edit_model_is_password(view->model);
cleanup:
    tkui_free(copy);
    tkui_free(rectangles);
    tkui_text_layout_destroy(created);
    return status;
}

/**
 * @brief Converts the relative geometry of the string to a safe intersection with the clip.
 * @param view Borrowing prepared presentation; not NULL.
 * @param rectangle Borrowed rectangle relative to the string bounds; not NULL.
 * @param clip Borrowing the allowed area in the framebuffer coordinates; not NULL.
 * @param result Mandatory exit; if empty intersection, remains.
 * @return 1 for non-empty intersection, otherwise 0; addition is performed in int64_t.
 */
static int edit_view_clip_rect(const tkui_edit_view *view,
                               const tkui_text_rect *rectangle,
                               const tkui_core_rect *clip,
                               tkui_core_rect *result)
{
    int64_t left = (int64_t)view->placement.x + rectangle->x;
    int64_t top = (int64_t)view->placement.y + rectangle->y;
    int64_t right = left + rectangle->width, bottom = top + rectangle->height;
    left = left < clip->left ? clip->left : left;
    top = top < clip->top ? clip->top : top;
    right = right > clip->right ? clip->right : right;
    bottom = bottom > clip->bottom ? clip->bottom : bottom;
    if (right <= left || bottom <= top)
    {
        return 0;
    }
    result->left = (int32_t)left;
    result->top = (int32_t)top;
    result->right = (int32_t)right;
    result->bottom = (int32_t)bottom;
    return 1;
}

/**
 * @brief Returns the prepared geometry and clipped rectangle of the cart.
 * @param view Borrowing prepared presentation; not NULL.
 * @param placement Required output origin/clip.
 * @param caret Mandatory visible carriage exit; may be empty.
 * @return OK or ARGUMENT; if error, the output is saved.
 */
tkui_status tkui_edit_view_geometry(const tkui_edit_view *view,
                                    tkui_text_placement *placement,
                                    tkui_core_rect *caret)
{
    tkui_text_metrics metrics;
    tkui_text_rect rectangle;
    tkui_core_rect clipped;
    int x;
    if (!view || !view->prepared || !placement || !caret ||
        tkui_text_grapheme_geometry(view->layout, &view->caret, &x) != TKUI_TEXT_OK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_text_layout_metrics(view->layout, &metrics);
    rectangle.x = x;
    rectangle.y = 0;
    rectangle.width = view->caret_width;
    rectangle.height = metrics.height;
    clipped.left = clipped.right = view->placement.clip.left;
    clipped.top = clipped.bottom = view->placement.clip.top;
    edit_view_clip_rect(view, &rectangle, &view->placement.clip, &clipped);
    *placement = view->placement;
    *caret = clipped;
    return TKUI_OK;
}

/**
 * @brief Refreshes the model data, then draws only inside the component and the dirty clip.
 * @param view Modifiable prepared view; not NULL.
 * @param surface Borrowed variable framebuffer; not NULL.
 * @param colors Borrowing the allowed RGB state colors; not NULL.
 * @param flags Known FOCUSED/CARET bits.
 * @return OK or error; preparation is done before the first pixel is written.
 */
tkui_status tkui_edit_view_draw(tkui_edit_view *view,
                                tkui_raster_surface *surface,
                                const tkui_edit_view_colors *colors,
                                unsigned flags)
{
    tkui_raster_surface clipped;
    tkui_core_rect frame_clip;
    tkui_core_rect caret;
    size_t index;
    tkui_status status;
    const unsigned caret_flags = TKUI_EDIT_VIEW_FOCUSED | TKUI_EDIT_VIEW_CARET;
    if (!view || !view->prepared || !colors || (flags & ~caret_flags) ||
        !tkui_raster_internal_surface_clip(surface, &frame_clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_edit_view_prepare(view,
                                    &view->bounds,
                                    view->padding_x,
                                    view->padding_y,
                                    view->alignment,
                                    (flags & TKUI_EDIT_VIEW_FOCUSED) != 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((flags & caret_flags) == caret_flags)
    {
        tkui_text_placement placement;
        status = tkui_edit_view_geometry(view, &placement, &caret);
        if (status != TKUI_OK)
        {
            /* The cart geometry must be ready before the first pixel write. */
            return status;
        }
    }
    clipped = *surface;
    clipped.clip.left = tkui_raster_internal_max(frame_clip.left, view->placement.clip.left);
    clipped.clip.top = tkui_raster_internal_max(frame_clip.top, view->placement.clip.top);
    clipped.clip.right = tkui_raster_internal_min(frame_clip.right, view->placement.clip.right);
    clipped.clip.bottom = tkui_raster_internal_min(frame_clip.bottom, view->placement.clip.bottom);
    tkui_text_draw_placed(view->layout, &clipped, &view->placement, colors->text);
    for (index = 0; index < view->rectangle_count; ++index)
    {
        tkui_raster_surface highlight = clipped;
        if (edit_view_clip_rect(view, &view->rectangles[index], &clipped.clip, &highlight.clip))
        {
            /* Otherwise the normal color is already involved in alpha, and the second pass gives the wrong edge. */
            tkui_raster_fill(&highlight, colors->selection_background);
            tkui_text_draw_surface(view->layout,
                                   &highlight,
                                   view->placement.x,
                                   view->placement.y,
                                   colors->selection_text);
        }
    }
    if ((flags & caret_flags) == caret_flags)
    {
        clipped.clip.left = tkui_raster_internal_max(clipped.clip.left, caret.left);
        clipped.clip.top = tkui_raster_internal_max(clipped.clip.top, caret.top);
        clipped.clip.right = tkui_raster_internal_min(clipped.clip.right, caret.right);
        clipped.clip.bottom = tkui_raster_internal_min(clipped.clip.bottom, caret.bottom);
        tkui_raster_fill(&clipped, colors->caret);
    }
    return TKUI_OK;
}

/**
 * @brief Highlights the range of the composition without changing the model and allocating memory.
 * @param view Borrowing prepared presentation; not NULL.
 * @param surface Borrowed variable framebuffer; not NULL.
 * @param first Byte graphem boundary.
 * @param last Second graphem boundary; order arbitrary.
 * @param thickness Thickness from 1 to 32767 physical pixels.
 * @param rgb The RGB line color, as allowed by the owner by theme and state.
 * @return OK or ARGUMENT without writing if the text is outdated or the input is incorrect.
 */
tkui_status tkui_edit_view_draw_preedit(const tkui_edit_view *view,
                                        tkui_raster_surface *surface,
                                        size_t first,
                                        size_t last,
                                        int thickness,
                                        uint32_t rgb)
{
    if (!view || !view->prepared || strcmp(view->text, tkui_edit_model_text(view->model)) != 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return edit_view_status(tkui_text_draw_underline(
        view->layout, surface, &view->placement, first, last, thickness, rgb));
}

/**
 * @brief Atomarly applies the new position and restores the selection when training fails.
 * @param view Modifiable prepared view; not NULL.
 * @param anchor New graphem boundary anchor with bidi-side.
 * @param caret New graphem border caret with bidi-side.
 * @return OK or error; the text history is not changed.
 */
static tkui_status edit_view_select(tkui_edit_view *view,
                                    tkui_text_caret anchor,
                                    tkui_text_caret caret)
{
    tkui_text_caret old_anchor = view->anchor, old_caret = view->caret;
    tkui_status status = tkui_edit_model_select(view->model, anchor.byte_offset, caret.byte_offset);
    if (status != TKUI_OK)
    {
        return status;
    }
    view->anchor = anchor;
    view->caret = caret;
    status = tkui_edit_view_prepare(
        view, &view->bounds, view->padding_x, view->padding_y, view->alignment, 1);
    if (status != TKUI_OK)
    {
        tkui_edit_model_select(view->model, old_anchor.byte_offset, old_caret.byte_offset);
        view->anchor = old_anchor;
        view->caret = old_caret;
    }
    return status;
}

/**
 * @brief Sets the pointer to the current scroll position of the string.
 * @param view Modifiable prepared view; not NULL.
 * @param x The framebuffer coordinate, including drag outside the component.
 * @param local_x Required output coordinate in physical pixels of the row.
 * @return OK or error in preparation, arguments, or IME mode. No selection changes.
 */
static tkui_status edit_view_pointer_x(tkui_edit_view *view, int x, int *local_x)
{
    int64_t local;
    tkui_status status;
    if (!view || !view->prepared)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (view->cursor_override)
    {
        return TKUI_ERROR_VALIDATION;
    }
    /* Until hit-test we keep the visible text, even if the old cart is beyond the edge. */
    status = tkui_edit_view_prepare(
        view, &view->bounds, view->padding_x, view->padding_y, view->alignment, 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    local = (int64_t)x - view->placement.x;
    *local_x = local < INT_MIN ? INT_MIN : (local > INT_MAX ? INT_MAX : (int)local);
    return TKUI_OK;
}

/**
 * @brief Places the cart on the grapheme's visual boundary closest to the pointer.
 * @param view Modifiable prepared view, not NULL.
 * @param x The framebuffer coordinate in physical pixels, including the area beyond the frame edge.
 * @param extend A non-zero value preserves the beginning of the selection.
 * @return OK or error with saving the previous model selection.
 */
tkui_status tkui_edit_view_hit(tkui_edit_view *view, int x, int extend)
{
    int local;
    tkui_text_caret caret;
    tkui_status status = edit_view_pointer_x(view, x, &local);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = edit_view_status(tkui_text_hit_grapheme(view->layout, local, &caret));
    return status == TKUI_OK ? edit_view_select(view, extend ? view->anchor : caret, caret)
                             : status;
}

/**
 * @brief Extends the selection by whole words, keeping the original word when changing direction.
 * @param view Modifiable prepared view, not NULL.
 * @param x The pointer coordinate in physical framebuffer pixels.
 * @param whole_line A non-zero value selects the entire single-line entry.
 * @param origin The borrowed range of the original word or NULL when pressed.
 * @return OK or error saving selection. The password is selected as a single word.
 */
tkui_status tkui_edit_view_hit_span(tkui_edit_view *view,
                                    int x,
                                    int whole_line,
                                    const tkui_edit_word_span *origin)
{
    tkui_text_caret first = { 0, TKUI_TEXT_DOWNSTREAM };
    tkui_text_caret last = { 0, TKUI_TEXT_UPSTREAM };
    int local;
    size_t length;
    tkui_status status = edit_view_pointer_x(view, x, &local);
    if (status != TKUI_OK)
    {
        return status;
    }
    length = strlen(view->text);
    last.byte_offset = length;
    if (!whole_line && !view->password)
    {
        tkui_edit_word_span hit;
        status = edit_view_status(
            tkui_text_hit_grapheme_range(view->layout, local, &hit.first, &hit.last));
        if (status != TKUI_OK)
        {
            return status;
        }
        if (!tkui_word_grapheme_range(
                view->text, length, hit.first, &first.byte_offset, &last.byte_offset))
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    if (origin)
    {
        if (first.byte_offset < origin->first)
        {
            last.byte_offset = origin->last;
            return edit_view_select(view, last, first);
        }
        first.byte_offset = origin->first;
    }
    return edit_view_select(view, first, last);
}

/**
 * @brief Moves the visual cart or collapses the selection to one of its ends.
 * @param view Modifiable prepared view; not NULL.
 * @param direction -1 or +1.
 * @param extend A non-zero value stores the anchor.
 * @return OK or error; failure saves the selection and its bidi-sides.
 */
tkui_status tkui_edit_view_move(tkui_edit_view *view, int direction, int extend)
{
    tkui_text_caret next;
    tkui_status status;
    if (!view || !view->prepared || (direction != -1 && direction != 1))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (view->cursor_override)
    {
        return TKUI_ERROR_VALIDATION;
    }
    status = tkui_edit_view_prepare(
        view, &view->bounds, view->padding_x, view->padding_y, view->alignment, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!extend && view->anchor.byte_offset != view->caret.byte_offset)
    {
        int anchor_x, caret_x;
        tkui_text_grapheme_geometry(view->layout, &view->anchor, &anchor_x);
        tkui_text_grapheme_geometry(view->layout, &view->caret, &caret_x);
        next =
            (direction < 0 ? anchor_x < caret_x : anchor_x > caret_x) ? view->anchor : view->caret;
    }
    else
    {
        status =
            edit_view_status(tkui_text_move_grapheme(view->layout, &view->caret, direction, &next));
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return edit_view_select(view, extend ? view->anchor : next, next);
}
