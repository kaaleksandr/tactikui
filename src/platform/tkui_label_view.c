/** @file tkui_label_view.c @brief Cache of common text captions with single clip, selection and hit. */
#include "tkui_label_view.h"
#include "../core/tkui_label_model_internal.h"
#include "../core/tkui_raster_internal.h"
#include <limits.h>
#include <string.h>

#ifdef TACTIK_LABEL_METRICS_TEST
/** @brief Build a block for the Label drawing in the instrumented copy of the test. */
size_t tkui_test_label_blocks;
#endif

/** @brief Only the owner snapshots/cache; model/font remains with the owner of the component. */
struct tkui_label_view
{
    tkui_label_model *model;
    tkui_text_font *font;
    tkui_text_block *block;
    char *text;
    tkui_text_rect *rectangles;
    size_t rectangle_count, rectangle_capacity, anchor, caret;
    tkui_text_placement placement;
    tkui_text_alignment alignment;
    int prepared, font_dirty, width, wrap;
    uint64_t text_revision;
};

/**
 * @brief Converts the text status to the general status of the presentation.
 * @param status The result of the text API.
 * @return Common code; LIMIT/FORMAT corresponds to FORMAT.
 */
static tkui_status label_view_status(tkui_text_status status)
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
    return status == TKUI_TEXT_IO ? TKUI_ERROR_IO : TKUI_ERROR_FORMAT;
}

/**
 * @brief Creates an empty owner cache without changing the borrowed model.
 * @param model Borrowed model before destroy view; not NULL.
 * @param font Borrowing font before set_font/destroy view; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY.
 */
tkui_status tkui_label_view_create(tkui_label_model *model,
                                   tkui_text_font *font,
                                   tkui_label_view **result)
{
    tkui_label_view *view;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view = (tkui_label_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->model = model;
    view->font = font;
    view->font_dirty = 1;
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Releases only independent resources of the presentation.
 * @param view The passed representation is either NULL.
 * @return Returns nothing; model/font are preserved.
 */
void tkui_label_view_destroy(tkui_label_view *view)
{
    if (view)
    {
        tkui_text_block_destroy(view->block);
        tkui_free(view->text);
        tkui_free(view->rectangles);
        tkui_free(view);
    }
}

/**
 * @brief Disables the old cache when replacing font/fallback/color policy.
 * @param view A view that can be modified; not NULL.
 * @param font Borrowed new font; not NULL.
 * @return OK or ARGUMENT; the old independent block remains free.
 */
tkui_status tkui_label_view_set_font(tkui_label_view *view, tkui_text_font *font)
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
 * @brief Checks the text/font for the last successful training.
 * @param view Borrowed representation or NULL.
 * @return 1 for the active text cache; the selection is checked separately.
 */
static int label_view_current(const tkui_label_view *view)
{
    return view && view->prepared && !view->font_dirty &&
           (view->text_revision == tkui_label_model_revision(view->model) ||
            strcmp(view->text, tkui_label_model_text(view->model)) == 0);
}

/**
 * @brief Limits the 64-bit coordinate before passing it to the hit API.
 * @param value Coordinate of the surface relative to origin, difference of two int.
 * @return The nearest int value; direction outside the bounds is preserved.
 */
static int label_view_coordinate(int64_t value)
{
    return value < INT_MIN ? INT_MIN : (value > INT_MAX ? INT_MAX : (int)value);
}

/**
 * @brief Prepares a new snapshot, layout and selection before publishing the general geometry.
 * @param view A view that can be modified; not NULL.
 * @param bounds Ordered physical boundaries; non-NULL, sizes up to 64 million pixels.
 * @param padding_x Non-negative indentation; limited to half width.
 * @param padding_y Non-negative indent; decreases to fit full text.
 * @param alignment LEFT/CENTER/RIGHT of each row.
 * @param wrap NONE=0, GRAPHEME=1 or UNICODE=2 according to the available width.
 * @return OK or ARGUMENT/MEMORY/FORMAT/IO; the previous cache is saved in case of error.
 */
tkui_status tkui_label_view_prepare(tkui_label_view *view,
                                    const tkui_core_rect *bounds,
                                    int padding_x,
                                    int padding_y,
                                    tkui_text_alignment alignment,
                                    int wrap)
{
    const char *source;
    char *copy = NULL;
    tkui_text_block *block, *created = NULL;
    tkui_text_rect *rectangles = NULL;
    tkui_text_block_metrics metrics;
    tkui_text_placement placement;
    tkui_text_status text_status;
    tkui_status status = TKUI_OK;
    size_t anchor, caret, count = 0;
    uint64_t revision;
    int changed, width, height, horizontal, vertical;
    int64_t extent_x, extent_y, origin_y;
    if (!view || !bounds || padding_x < 0 || padding_y < 0 || bounds->right < bounds->left ||
        bounds->bottom < bounds->top || alignment < TKUI_TEXT_ALIGN_LEFT ||
        alignment > TKUI_TEXT_ALIGN_RIGHT || wrap < TKUI_LABEL_WRAP_NONE ||
        wrap > TKUI_LABEL_WRAP_UNICODE)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    extent_x = (int64_t)bounds->right - bounds->left;
    extent_y = (int64_t)bounds->bottom - bounds->top;
    if (extent_x > 64 * 1024 * 1024 || extent_y > 64 * 1024 * 1024)
    {
        return TKUI_ERROR_FORMAT;
    }
    width = (int)extent_x;
    height = (int)extent_y;
    horizontal = padding_x < width / 2 ? padding_x : width / 2;
    width -= horizontal * 2;
    source = tkui_label_model_text(view->model);
    revision = tkui_label_model_revision(view->model);
    changed = !view->text || (view->text_revision != revision && strcmp(view->text, source) != 0);
    tkui_label_model_selection(view->model, &anchor, &caret);
    if (changed)
    {
        size_t bytes = strlen(source) + 1;
        copy = (char *)tkui_alloc(bytes);
        if (!copy)
        {
            return TKUI_ERROR_MEMORY;
        }
        memcpy(copy, source, bytes);
    }
    block = view->block;
    if (changed || view->font_dirty || width != view->width || wrap != view->wrap ||
        alignment != view->alignment)
    {
        /* Resolver can call user code: shaping reads its own snapshot. */
        const char *snapshot = copy ? copy : view->text;
#ifdef TACTIK_LABEL_METRICS_TEST
        ++tkui_test_label_blocks;
#endif
        if (wrap == TKUI_LABEL_WRAP_UNICODE)
        {
            text_status = tkui_text_block_create_unicode_wrapped(
                view->font, snapshot, TKUI_TEXT_AUTO, 0, width, &created);
        }
        else if (wrap == TKUI_LABEL_WRAP_GRAPHEME)
        {
            text_status = tkui_text_block_create_wrapped(
                view->font, snapshot, TKUI_TEXT_AUTO, 0, width, &created);
        }
        else
        {
            text_status = tkui_text_block_create(view->font, snapshot, TKUI_TEXT_AUTO, 0, &created);
        }
        if (text_status != TKUI_TEXT_OK)
        {
            status = label_view_status(text_status);
            goto cleanup;
        }
        tkui_text_block_set_alignment(created, width, alignment);
        block = created;
    }
    tkui_text_block_measure(block, &metrics);
    vertical = padding_y < height / 2 ? padding_y : height / 2;
    if ((int64_t)vertical * 2 + metrics.height > height)
    {
        vertical = height > metrics.height ? (height - metrics.height) / 2 : 0;
    }
    origin_y =
        (int64_t)bounds->top + (metrics.line_count == 1 ? (height - metrics.height) / 2 : vertical);
    if (origin_y < INT_MIN || origin_y > INT_MAX)
    {
        status = TKUI_ERROR_FORMAT;
        goto cleanup;
    }
    placement.x = bounds->left + horizontal;
    placement.y = (int)origin_y;
    placement.clip = *bounds;
    placement.clip.left = placement.x;
    placement.clip.right = bounds->right - horizontal;
    text_status = tkui_text_block_selection_rects(block, anchor, caret, NULL, 0, &count);
    if (text_status != TKUI_TEXT_OK)
    {
        status = label_view_status(text_status);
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
    tkui_text_block_selection_rects(block,
                                    anchor,
                                    caret,
                                    rectangles ? rectangles : view->rectangles,
                                    rectangles ? count : view->rectangle_capacity,
                                    &count);
    if (created)
    {
        tkui_text_block_destroy(view->block);
        view->block = created;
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
    view->placement = placement;
    view->width = width;
    view->wrap = wrap;
    view->alignment = alignment;
    view->font_dirty = 0;
    view->prepared = 1;
    view->text_revision = revision;
cleanup:
    tkui_text_block_destroy(created);
    tkui_free(copy);
    tkui_free(rectangles);
    return status;
}

/**
 * @brief Intersects the relative rectangle of the selection with the available clip surface.
 * @param view Borrowing prepared presentation; not NULL.
 * @param rectangle The relative geometry of the block; not NULL.
 * @param clip Available clip in the surface coordinates; not NULL.
 * @param result Mandatory exit; maintained when intersection is empty.
 * @return 1 for non-empty intersection, otherwise 0; additions are performed in int64_t.
 */
static int label_view_clip(const tkui_label_view *view,
                           const tkui_text_rect *rectangle,
                           const tkui_core_rect *clip,
                           tkui_core_rect *result)
{
    int64_t left = (int64_t)view->placement.x + rectangle->x;
    int64_t top = (int64_t)view->placement.y + rectangle->y;
    int64_t right = left + rectangle->width, bottom = top + rectangle->height;
    left = left > clip->left ? left : clip->left;
    top = top > clip->top ? top : clip->top;
    right = right < clip->right ? right : clip->right;
    bottom = bottom < clip->bottom ? bottom : clip->bottom;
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
 * @brief Checks the readiness of the text and selection rectangles for the current model.
 * @param view Borrowed representation or NULL.
 * @return 1 if font, text and both ends of selection are current, otherwise 0.
 */
int tkui_label_view_ready(const tkui_label_view *view)
{
    size_t anchor, caret;
    if (!label_view_current(view))
    {
        return 0;
    }
    tkui_label_model_selection(view->model, &anchor, &caret);
    return anchor == view->anchor && caret == view->caret;
}

/**
 * @brief Draws the actual text and highlight within the component boundaries.
 * @param view Borrowing prepared presentation; not NULL.
 * @param surface A variable CPU framebuffer; not NULL.
 * @param colors Allowed semantic colors; not NULL.
 * @param show_selection A non-zero value indicates the allocation accounted for by the owner.
 * @return OK, ARGUMENT or VALIDATION for outdated cache; does not allocate memory.
 */
tkui_status tkui_label_view_draw(const tkui_label_view *view,
                                 tkui_raster_surface *surface,
                                 const tkui_label_view_colors *colors,
                                 int show_selection)
{
    tkui_core_rect clip;
    tkui_raster_surface clipped;
    size_t index;
    if (!view || !colors || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!tkui_label_view_ready(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    clipped = *surface;
    clipped.clip.left = tkui_raster_internal_max(clip.left, view->placement.clip.left);
    clipped.clip.top = tkui_raster_internal_max(clip.top, view->placement.clip.top);
    clipped.clip.right = tkui_raster_internal_min(clip.right, view->placement.clip.right);
    clipped.clip.bottom = tkui_raster_internal_min(clip.bottom, view->placement.clip.bottom);
    if (clipped.clip.right <= clipped.clip.left || clipped.clip.bottom <= clipped.clip.top)
    {
        return TKUI_OK;
    }
    tkui_text_block_draw(view->block, &clipped, view->placement.x, view->placement.y, colors->text);
    if (show_selection)
    {
        for (index = 0; index < view->rectangle_count; ++index)
        {
            tkui_raster_surface highlight = clipped;
            if (label_view_clip(view, &view->rectangles[index], &clipped.clip, &highlight.clip))
            {
                /* Clear normal text: smoothed cover blends with the background of the selection once. */
                tkui_raster_fill(&highlight, colors->selection_background);
                tkui_text_block_draw(view->block,
                                     &highlight,
                                     view->placement.x,
                                     view->placement.y,
                                     colors->selection_text);
            }
        }
    }
    return TKUI_OK;
}

/**
 * @brief Finds the initial graphem position by the same block as drawing.
 * @param view Borrowing prepared presentation; not NULL.
 * @param x The horizontal coordinate of the surface in physical pixels.
 * @param y The vertical coordinate of the surface in physical pixels.
 * @param result Required output line/byte_offset; saved on error.
 * @return OK or ARGUMENT/VALIDATION; change only selection does not prevent hit.
 */
tkui_status tkui_label_view_hit(const tkui_label_view *view,
                                int x,
                                int y,
                                tkui_text_block_caret *result)
{
    if (!view || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    return label_view_status(
        tkui_text_block_hit(view->block,
                            label_view_coordinate((int64_t)x - view->placement.x),
                            label_view_coordinate((int64_t)y - view->placement.y),
                            result));
}

/**
 * @brief Finds the visual grapheme of the current drawing with origin and alignment.
 * @param view Borrowed prepared view; not NULL.
 * @param x Physical x surface.
 * @param y Physical y surface.
 * @param first Mandatory start output, separate from last; saved on error.
 * @param last Mandatory end output; saved on error.
 * @return OK or ARGUMENT/VALIDATION; model and selection remain unchanged.
 */
tkui_status tkui_label_view_hit_range(
    const tkui_label_view *view, int x, int y, size_t *first, size_t *last)
{
    if (!view || !first || !last || first == last)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    return label_view_status(
        tkui_text_block_hit_range(view->block,
                                  label_view_coordinate((int64_t)x - view->placement.x),
                                  label_view_coordinate((int64_t)y - view->placement.y),
                                  first,
                                  last));
}

/**
 * @brief Reads the general origin/clip/metrics of the last successful training.
 * @param view Borrowing prepared presentation; not NULL.
 * @param placement Required output origin/clip; saved on error.
 * @param metrics Required output of block metric; saved on error.
 * @return OK or ARGUMENT/VALIDATION; change only selection does not affect geometry.
 */
tkui_status tkui_label_view_geometry(const tkui_label_view *view,
                                     tkui_text_placement *placement,
                                     tkui_text_block_metrics *metrics)
{
    if (!view || !placement || !metrics)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    tkui_text_block_measure(view->block, metrics);
    *placement = view->placement;
    return TKUI_OK;
}

/**
 * @brief Finds the source boundary string in the current label cache.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Borrowed global boundary/affinity; not NULL.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT/VALIDATION; model remains unchanged.
 */
tkui_status tkui_label_view_locate(const tkui_label_view *view,
                                   const tkui_text_caret *caret,
                                   tkui_text_block_caret *result)
{
    if (!view || !caret || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    return label_view_status(tkui_text_block_locate(view->block, caret, result));
}

/**
 * @brief Converts the block cart to the physical coordinates of the surface by safe addition.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Borrowed current cart; not NULL.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT/VALIDATION; no allocations.
 */
tkui_status tkui_label_view_caret_geometry(const tkui_label_view *view,
                                           const tkui_text_block_caret *caret,
                                           tkui_text_rect *result)
{
    tkui_text_rect geometry;
    tkui_text_status status;
    if (!view || !caret || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    status = tkui_text_block_caret_geometry(view->block, caret, &geometry);
    if (status == TKUI_TEXT_OK)
    {
        geometry.x = label_view_coordinate((int64_t)geometry.x + view->placement.x);
        geometry.y = label_view_coordinate((int64_t)geometry.y + view->placement.y);
        *result = geometry;
    }
    return label_view_status(status);
}

/**
 * @brief Moves the cart without changing the model and without revealing ownership of the cache.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Borrowed cart; not NULL.
 * @param motion Physical arrow or Home/End.
 * @param preferred_x The physical x of the surface stored for the vertical step.
 * @param result Required exit, allows alias; saved on error.
 * @return OK or ARGUMENT/VALIDATION; no allocations.
 */
tkui_status tkui_label_view_move(const tkui_label_view *view,
                                 const tkui_text_block_caret *caret,
                                 tkui_text_block_motion motion,
                                 int preferred_x,
                                 tkui_text_block_caret *result)
{
    if (!view || !caret || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    return label_view_status(
        tkui_text_block_move(view->block,
                             caret,
                             motion,
                             label_view_coordinate((int64_t)preferred_x - view->placement.x),
                             result));
}

/**
 * @brief Apply a common word map to visual stops without bypassing each grapheme.
 * @param view Borrowed prepared view; not NULL.
 * @param caret Current global cart; not NULL.
 * @param direction -1 left, +1 right physically.
 * @param result Required exit, allows alias; saved on error.
 * @return OK or ARGUMENT/VALIDATION/MEMORY; selection is not changed, first query prepares cache.
 */
tkui_status tkui_label_view_move_words(const tkui_label_view *view,
                                       const tkui_text_block_caret *caret,
                                       int direction,
                                       tkui_text_block_caret *result)
{
    const size_t *boundaries;
    size_t count;
    tkui_status status;
    if (!view || !caret || !result || (direction != -1 && direction != 1))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!label_view_current(view))
    {
        return TKUI_ERROR_VALIDATION;
    }
    status = tkui_label_model_word_map(view->model, &boundaries, &count);
    if (status != TKUI_OK)
    {
        return status;
    }
    return label_view_status(
        tkui_text_block_move_words(view->block, caret, boundaries, count, direction, result));
}
