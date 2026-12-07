/** @file tkui_slider_view.c @brief Independent caption snapshots and atomic geometry slider. */
#include "tkui_slider_view.h"
#include <limits.h>
#include <string.h>

/** @brief The own model of one visible caption and its physical dimensions. */
typedef struct slider_label
{
    tkui_label_model *model;
    int value, width, height;
} slider_label;

/** @brief One-sided prepared caption; font and model borrowed from the owner. */
typedef struct slider_caption
{
    tkui_caption_view *view;
    tkui_core_rect bounds, clip;
    tkui_text_alignment alignment;
} slider_caption;

/** @brief Key only the actual used geometry; zero padding bytes are comparable. */
typedef struct slider_geometry
{
    tkui_slider_placement placement;
    tkui_core_rect bounds;
    int sides, reversed, label_padding;
} slider_geometry;

/** @brief Owner of immutable patterns/captions; borrowed font lives longer view. */
struct tkui_slider_view
{
    tkui_text_font *font;
    slider_label *labels;
    slider_caption *captions;
    int count, minimum, maximum, width, height, prepared;
    slider_geometry geometry;
};

/**
 * @brief Limits the intermediate coordinate before writing to the int32 rectangle.
 * @param value An arbitrary int64_t coordinate in physical pixels.
 * @return Coordinate within INT_MIN..INT_MAX; input is unchanged.
 */
static int slider_coordinate(int64_t value)
{
    return value < INT_MIN ? INT_MIN : (value > INT_MAX ? INT_MAX : (int)value);
}

/**
 * @brief Intersects the clip with the specified area, keeping the empty borders neat.
 * @param clip A mandatory physically modifiable rectangle.
 * @param bounds Borrowed ordered range; not NULL.
 * @return Returns nothing; memory and geometry outside the clip are not changed.
 */
static void slider_clip(tkui_core_rect *clip, const tkui_core_rect *bounds)
{
    clip->left = clip->left > bounds->left ? clip->left : bounds->left;
    clip->top = clip->top > bounds->top ? clip->top : bounds->top;
    clip->right = clip->right < bounds->right ? clip->right : bounds->right;
    clip->bottom = clip->bottom < bounds->bottom ? clip->bottom : bounds->bottom;
    if (clip->right < clip->left)
    {
        clip->right = clip->left;
    }
    if (clip->bottom < clip->top)
    {
        clip->bottom = clip->top;
    }
}

/**
 * @brief Removes the array of prepared captions before releasing their models/fonts.
 * @param captions The transferable ownership of the array or NULL.
 * @param count Number of caption pairs, >=0; partially filled array is allowed.
 * @return Returns nothing; all view and array are released.
 */
static void slider_captions_destroy(slider_caption *captions, int count)
{
    int index;
    if (captions)
    {
        for (index = 0; index < count; ++index)
        {
            tkui_caption_view_destroy(captions[2 * (size_t)index].view);
            tkui_caption_view_destroy(captions[2 * (size_t)index + 1].view);
        }
        tkui_free(captions);
    }
}

/**
 * @brief Releases own captions and models; font remains borrowed.
 * @param view Ownership to be transferred or NULL.
 * @return It returns nothing; there are no callbacks or window operations.
 */
void tkui_slider_view_destroy(tkui_slider_view *view)
{
    if (view)
    {
        int index;
        slider_captions_destroy(view->captions, view->count);
        for (index = 0; index < view->count; ++index)
        {
            tkui_label_model_destroy(view->labels[index].model);
        }
        tkui_free(view->labels);
        tkui_free(view);
    }
}

/**
 * @brief Creates independent models of non-empty visible captions and measures the full string.
 * @param model Borrowing valid model or NULL; not retained after return.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusive limit int, not less than minimum.
 * @param font Borrowed physical font; not NULL and lives until destroy view.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or error without leakage of partially prepared captions.
 */
tkui_status tkui_slider_view_create(const tkui_slider_model *model,
                                    int minimum,
                                    int maximum,
                                    tkui_text_font *font,
                                    tkui_slider_view **result)
{
    tkui_slider_view *view;
    tkui_status status = TKUI_OK;
    int first, end, index, count = 0;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!font || minimum > maximum)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_core_slider_model_bounds(model, minimum, maximum, &first, &end);
    for (index = first; index < end; ++index)
    {
        if (model->ticks[index].label && model->ticks[index].label[0])
        {
            ++count;
        }
    }
    if ((size_t)count > SIZE_MAX / sizeof(slider_label))
    {
        return TKUI_ERROR_MEMORY;
    }
    view = (tkui_slider_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->font = font;
    /* Until the first model is created, the destructor should not bypass the caption array. */
    view->count = 0;
    view->minimum = minimum;
    view->maximum = maximum;
    if (count)
    {
        view->labels = (slider_label *)tkui_alloc((size_t)count * sizeof(*view->labels));
        if (!view->labels)
        {
            tkui_slider_view_destroy(view);
            return TKUI_ERROR_MEMORY;
        }
    }
    for (index = first; index < end && status == TKUI_OK; ++index)
    {
        const tkui_slider_tick_utf8 *tick = &model->ticks[index];
        if (tick->label && tick->label[0])
        {
            slider_label *label = &view->labels[view->count++];
            label->value = tick->value;
            status = tkui_label_model_create(tick->label, &label->model);
        }
    }
    /* All strings are copied to the first font resolver: it can change the source model. */
    for (index = 0; index < view->count && status == TKUI_OK; ++index)
    {
        slider_label *label = &view->labels[index];
        tkui_caption_view *caption = NULL;
        status = tkui_caption_view_create(label->model, font, &caption);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_measure(caption, &label->width, &label->height);
        }
        tkui_caption_view_destroy(caption);
        if (label->width > view->width)
        {
            view->width = label->width;
        }
        if (label->height > view->height)
        {
            view->height = label->height;
        }
    }
    if (status != TKUI_OK)
    {
        tkui_slider_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Returns the immutable physical metrics of the image without measurements and allocations.
 * @param view Borrowed cache or NULL for null outputs.
 * @param width Required maximum width output.
 * @param height Full height exit required.
 * @param count Mandatory output of the number of non-empty captions.
 * @return Returns nothing; font and model are not read.
 */
void tkui_slider_view_metrics(const tkui_slider_view *view, int *width, int *height, int *count)
{
    *width = view ? view->width : 0;
    *height = view ? view->height : 0;
    *count = view ? view->count : 0;
}

/**
 * @brief Calculates a physical rectangle and a one-sided caption clip.
 * @param geometry Borrowing validated common geometry; not NULL.
 * @param label Borrowing dimensions and value of visible caption; not NULL.
 * @param minimum Lower inclusion limit of the scale.
 * @param maximum Upper inclusion limit of the scale, not less than minimum.
 * @param after Zero selects BEFORE, one AFTER.
 * @param caption Required geometry output, view field is not changed.
 * @return Returns nothing; extreme coordinates are saturated to int.
 */
static void slider_caption_geometry(const slider_geometry *geometry,
                                    const slider_label *label,
                                    int minimum,
                                    int maximum,
                                    int after,
                                    slider_caption *caption)
{
    const tkui_slider_placement *metrics = &geometry->placement;
    int span = metrics->axis_end - metrics->axis_start;
    int offset = tkui_core_progress_value_pixels(minimum, maximum, label->value, span);
    int64_t position, edge, left, top, right, bottom;
    if (geometry->reversed)
    {
        offset = span - offset;
    }
    position = metrics->vertical ? (int64_t)metrics->axis_end - offset
                                 : (int64_t)metrics->axis_start + offset;
    caption->clip = geometry->bounds;
    if (metrics->vertical)
    {
        edge = after ? (int64_t)metrics->knob.right + metrics->tick_gap + metrics->tick_length
                     : (int64_t)metrics->knob.left - metrics->tick_gap - metrics->tick_length;
        left = after ? edge + metrics->label_gap : metrics->content.left;
        right = after ? metrics->content.right : edge - metrics->label_gap;
        top = position - metrics->font_height / 2;
        bottom = top + metrics->font_height;
        caption->alignment = after ? TKUI_TEXT_ALIGN_LEFT : TKUI_TEXT_ALIGN_RIGHT;
        if (after)
        {
            caption->clip.left = slider_coordinate(edge);
        }
        else
        {
            caption->clip.right = slider_coordinate(edge);
        }
    }
    else
    {
        int64_t width = (int64_t)label->width + geometry->label_padding;
        int available = metrics->content.right - metrics->content.left;
        if (width > available)
        {
            width = available;
        }
        edge = after ? (int64_t)metrics->knob.bottom + metrics->tick_gap + metrics->tick_length
                     : (int64_t)metrics->knob.top - metrics->tick_gap - metrics->tick_length;
        left = position - width / 2;
        right = left + width;
        top = after ? edge + metrics->label_gap : edge - metrics->label_gap - metrics->font_height;
        bottom = top + metrics->font_height;
        caption->alignment = TKUI_TEXT_ALIGN_CENTER;
        if (after)
        {
            caption->clip.top = slider_coordinate(edge + metrics->label_gap);
        }
        else
        {
            caption->clip.bottom = slider_coordinate(edge - metrics->label_gap);
        }
    }
    caption->bounds.left = slider_coordinate(left);
    caption->bounds.top = slider_coordinate(top);
    caption->bounds.right = slider_coordinate(right < left ? left : right);
    caption->bounds.bottom = slider_coordinate(bottom);
    slider_clip(&caption->clip, &geometry->bounds);
}

/**
 * @brief Prepares independent array of both sides before replacing the previous finished drawing.
 * @param view Borrowing owner of models and borrowing font; not NULL.
 * @param input Verified layout snapshot with create range; not NULL.
 * @param label_padding The additional width of the horizontal caption in pixels, >=0.
 * @return OK or error; failure preserves the previous view and geometry without re-layout.
 */
tkui_status tkui_slider_view_prepare(tkui_slider_view *view,
                                     const tkui_slider_layout_input *input,
                                     int label_padding)
{
    slider_geometry next;
    tkui_slider_layout_input layout;
    slider_caption *captions = NULL;
    tkui_status status = TKUI_OK;
    int index, side;
    if (!view || !input || label_padding < 0 || input->minimum != view->minimum ||
        input->maximum != view->maximum ||
        (input->label_count &&
         (input->label_count != view->count || input->font_height != view->height ||
          input->label_width < view->width)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    layout = *input;
    /* The position of the cursor along the axis does not change any caption area; the cache is not dependent on value. */
    layout.value = layout.minimum;
    memset(&next, 0, sizeof(next));
    if (!tkui_core_slider_layout(&layout, &next.placement))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next.bounds = input->bounds;
    next.sides = input->label_count && input->ticks_visible ? input->tick_placement : 0;
    next.reversed = !!input->reversed;
    next.label_padding = label_padding;
    if (view->prepared && !memcmp(&view->geometry, &next, sizeof(next)))
    {
        return TKUI_OK;
    }
    if (next.sides && view->count)
    {
        if ((size_t)view->count > SIZE_MAX / (2 * sizeof(*captions)))
        {
            return TKUI_ERROR_MEMORY;
        }
        captions = (slider_caption *)tkui_alloc(2 * (size_t)view->count * sizeof(*captions));
        if (!captions)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    for (index = 0; index < view->count && next.sides && status == TKUI_OK; ++index)
    {
        for (side = 0; side < 2 && status == TKUI_OK; ++side)
        {
            slider_caption *caption = &captions[2 * (size_t)index + side];
            if (!(next.sides & (side ? TKUI_SLIDER_TICKS_AFTER : TKUI_SLIDER_TICKS_BEFORE)))
            {
                continue;
            }
            slider_caption_geometry(
                &next, &view->labels[index], view->minimum, view->maximum, side, caption);
            if (caption->clip.right <= caption->clip.left ||
                caption->clip.bottom <= caption->clip.top ||
                caption->bounds.right <= caption->bounds.left)
            {
                continue;
            }
            status =
                tkui_caption_view_create(view->labels[index].model, view->font, &caption->view);
            if (status == TKUI_OK)
            {
                status = tkui_caption_view_prepare(
                    caption->view, &caption->bounds, 0, 0, caption->alignment);
            }
        }
    }
    if (status != TKUI_OK)
    {
        slider_captions_destroy(captions, view->count);
        return status;
    }
    slider_captions_destroy(view->captions, view->count);
    view->captions = captions;
    view->geometry = next;
    view->prepared = 1;
    return TKUI_OK;
}

/**
 * @brief It outputs prepared captions with individual colors and dirty clipping without allocations.
 * @param view Borrowed prepared cache; not NULL.
 * @param surface Borrowed framebuffer; not NULL, only visible pixels are changed.
 * @param appearance Permitted borrowed theme/style snapshot; not NULL.
 * @param value The value of the int caption to select, including the preposition.
 * @param selection_padding Extension of the background of the selection horizontally in pixels, >=0.
 * @param selection_radius Radius of selection in physical pixels, >=0.
 * @return OK or ARGUMENT/VALIDATION/FORMAT; view resources are preserved.
 */
tkui_status tkui_slider_view_draw(const tkui_slider_view *view,
                                  tkui_raster_surface *surface,
                                  const tkui_slider_appearance *appearance,
                                  int value,
                                  int selection_padding,
                                  int selection_radius)
{
    int index, side;
    if (!view || !surface || !appearance || !appearance->theme || !appearance->style ||
        selection_padding < 0 || selection_radius < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!view->prepared)
    {
        return TKUI_ERROR_VALIDATION;
    }
    for (index = 0; view->captions && index < view->count; ++index)
    {
        int selected = view->labels[index].value == value;
        tkui_slider_tick_colors colors = tkui_core_slider_tick_colors(appearance, selected);
        for (side = 0; side < 2; ++side)
        {
            const slider_caption *caption = &view->captions[2 * (size_t)index + side];
            tkui_raster_surface clipped = *surface;
            tkui_status status;
            if (!caption->view)
            {
                continue;
            }
            slider_clip(&clipped.clip, &caption->clip);
            if (clipped.clip.right <= clipped.clip.left || clipped.clip.bottom <= clipped.clip.top)
            {
                continue;
            }
            if (selected)
            {
                tkui_core_rect selection = caption->bounds;
                int width = view->labels[index].width;
                int available = selection.right - selection.left;
                if (width > available)
                {
                    width = available;
                }
                if (caption->alignment == TKUI_TEXT_ALIGN_RIGHT)
                {
                    selection.left = selection.right - width;
                }
                else
                {
                    if (caption->alignment == TKUI_TEXT_ALIGN_CENTER)
                    {
                        selection.left += (available - width) / 2;
                    }
                    selection.right = selection.left + width;
                }
                selection.left = slider_coordinate((int64_t)selection.left - selection_padding);
                selection.right = slider_coordinate((int64_t)selection.right + selection_padding);
                if (!tkui_raster_box(
                        &clipped, &selection, colors.selection, colors.selection, selection_radius))
                {
                    return TKUI_ERROR_FORMAT;
                }
            }
            status = tkui_caption_view_draw(caption->view, &clipped, colors.text);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    return TKUI_OK;
}
