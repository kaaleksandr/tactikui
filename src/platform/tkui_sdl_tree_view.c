/** @file tkui_sdl_tree_view.c @brief Independent tree snapshot with common captions, AA and transitions. */
#include "tkui_sdl_tree_view.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_choice_visual.h>
#include <tactik/core/tkui_menu_visual.h>
#include <tactik/core/tkui_raster_marks.h>
#include <limits.h>

/** @brief Custom text/caption and snapshot of the row state; source model data is not retained. */
typedef struct tree_row
{
    tkui_label_model *model;
    tkui_caption_view *caption;
    tkui_core_rect text;
    int can_expand, expanded, selected, text_width, prepared;
    tkui_tree_check_state check;
    tkui_motion_channel hover, press;
} tree_row;

/** @brief The boundaries of the visible caption and the possible replacement of its layout before publishing the scroll. */
typedef struct tree_row_update
{
    tkui_core_rect text;
    tkui_caption_view *replacement;
} tree_row_update;

/** @brief Full independent image, coordinates physical; projection preserves ID and depth. */
struct tkui_sdl_tree_view
{
    tkui_text_font *font;
    tkui_tree_projection projection;
    tree_row *rows;
    tree_row_update *updates; /**< Buffer only for strings that fit in the view area. */
    tkui_label_model *empty_model;
    tkui_caption_view
        *empty_caption; /**< The caption of an empty model; does not depend on the source string. */
    tkui_theme theme;
    tkui_style style;
    tkui_list_layout layout;
    tkui_core_rect bounds;
    float scale;
    tkui_text_alignment alignment;
    int enabled, animate, high_contrast, checkboxes, current, focused, single_selection;
    int hovered, pressed, padding, radius, indentation, check_width;
    int64_t scroll_x, scroll_y;
    int64_t next_x, next_y;
    int first_update, end_update, ready_updates;
};

/**
 * @brief Converts non-negative DIPs to the renderer's allowed physical sizes.
 * @param view A mandatory image with a checked scale.
 * @param dip A non-negative DIP.
 * @return Size 0..32767 px rounded; no allocations.
 */
static int pixels(const tkui_sdl_tree_view *view, int dip)
{
    double value = (double)dip * view->scale;
    return value >= 32767 ? 32767 : (value <= 0 ? 0 : (int)(value + 0.5));
}

/**
 * @brief Releases a full or partial snapshot and an empty caption without reading the source model.
 * @param view Ownership to be transferred or NULL.
 * @return Returns nothing; also frees the visible string preparation buffer.
 */
void tkui_sdl_tree_view_destroy(tkui_sdl_tree_view *view)
{
    if (view)
    {
        int row;
        tkui_sdl_tree_view_finish_scroll(view, 0);
        for (row = 0; view->rows && row < view->projection.count; ++row)
        {
            tkui_caption_view_destroy(view->rows[row].caption);
            tkui_label_model_destroy(view->rows[row].model);
        }
        tkui_free(view->rows);
        tkui_free(view->updates);
        tkui_caption_view_destroy(view->empty_caption);
        tkui_label_model_destroy(view->empty_model);
        tkui_core_tree_projection_dispose(&view->projection);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Specifies a non-empty visible range of strings, including partially visible borders.
 * @param view The snapshot is finished, not NULL; scroll_y is already geometry-bound.
 * @param first Required first index output.
 * @param end Mandatory exit of the excluding end.
 * @return Returns nothing; an empty body returns an empty range.
 */
static void visible_rows(const tkui_sdl_tree_view *view, int *first, int *end)
{
    int64_t begin = view->scroll_y / view->layout.row_height;
    int64_t finish = (view->scroll_y + view->layout.body.bottom - view->layout.body.top +
                      view->layout.row_height - 1) /
                     view->layout.row_height;
    *first = begin > view->projection.count ? view->projection.count : (int)begin;
    *end = finish > view->projection.count ? view->projection.count : (int)finish;
    if (view->layout.body.right <= view->layout.body.left ||
        view->layout.body.bottom <= view->layout.body.top)
    {
        *end = *first;
    }
}

/**
 * @brief Calculates the beginning of the arrow slot by full depth and visual scroll.
 * @param view A non-null, initialized snapshot.
 * @param row Index 0..projection.count-1.
 * @return Horizontal coordinate in extended byte; before clipping does not narrow to int.
 */
static int64_t row_start(const tkui_sdl_tree_view *view, int row)
{
    return (int64_t)view->layout.body.left + view->padding +
           (int64_t)view->projection.rows[row].depth * view->indentation - view->scroll_x;
}

/**
 * @brief Prepares the visible captions by re-using the text layout at the previous width.
 * @param view A snapshot with measured captions and a suggested scroll position, not NULL.
 * @return OK or FORMAT/caption error; the reserved resources are released by finish_scroll.
 */
static tkui_status prepare_rows(tkui_sdl_tree_view *view)
{
    int first, end, row;
    tkui_status status = TKUI_OK;
    visible_rows(view, &first, &end);
    view->first_update = first;
    view->end_update = end;
    for (row = first; row < end; ++row)
    {
        tree_row *item = &view->rows[row];
        tree_row_update *update = &view->updates[row - first];
        tkui_core_rect visible;
        int64_t left = row_start(view, row) + view->indentation + view->check_width;
        int64_t right = (int64_t)view->layout.body.left + view->layout.total_width - view->scroll_x;
        int64_t top = (int64_t)view->layout.body.top + (int64_t)row * view->layout.row_height -
                      view->scroll_y;
        update->text = (tkui_core_rect){ 0 };
        if (right < view->layout.body.right)
        {
            right = view->layout.body.right;
        }
        if (right > INT_MAX)
        {
            /* Deep branches saturate the total width; the full right edge should not turn. */
            right = INT_MAX;
        }
        if (left >= right ||
            !tkui_core_list_clip(
                left, top, right, top + view->layout.row_height, &view->layout.body, &visible))
        {
            continue;
        }
        if (left < INT_MIN || right > INT_MAX || right - left > INT_MAX || top < INT_MIN ||
            top + view->layout.row_height > INT_MAX)
        {
            status = TKUI_ERROR_FORMAT;
            break;
        }
        update->text.left = (int)left;
        update->text.top = (int)top;
        update->text.right = (int)right;
        update->text.bottom = (int)(top + view->layout.row_height);
        if (item->prepared && item->text.right - item->text.left == right - left)
        {
            tkui_text_placement placement;
            status = tkui_caption_view_place(item->caption,
                                             &update->text,
                                             view->padding,
                                             view->padding,
                                             view->alignment,
                                             &placement);
        }
        else
        {
            tkui_caption_view *caption = item->caption;
            if (item->prepared)
            {
                /* The width may change when the coordinates are saturated. The old frame is needed for the rebound. */
                status = tkui_caption_view_create(item->model, view->font, &update->replacement);
                caption = update->replacement;
            }
            if (status == TKUI_OK)
            {
                status = tkui_caption_view_prepare(
                    caption, &update->text, view->padding, view->padding, view->alignment);
            }
        }
        if (status != TKUI_OK)
        {
            break;
        }
    }
    view->ready_updates = row;
    return status;
}

/**
 * @brief Completes the preparation of the strings after verifying the geometry and closing the pop-up windows.
 * @param view Live snapshot, not NULL; allowing to cancel an unfinished creation.
 * @param commit A non-zero value publishes a ready item; zero cancels the preparation.
 * @return Returns nothing; geometry and channels change only when published.
 */
void tkui_sdl_tree_view_finish_scroll(tkui_sdl_tree_view *view, int commit)
{
    int first = view->first_update, end = view->end_update, row;
    for (row = first; row < end; ++row)
    {
        tree_row *item = &view->rows[row];
        tree_row_update *update = &view->updates[row - first];
        if (commit)
        {
            item->text = update->text;
            item->prepared = item->text.right > item->text.left;
            if (update->replacement)
            {
                tkui_caption_view_destroy(item->caption);
                item->caption = update->replacement;
            }
        }
        else
        {
            if (row < view->ready_updates && !item->prepared &&
                update->text.right > update->text.left)
            {
                /* Canceling a later line cancels the first layouts of that scroll step. */
                tkui_caption_view_discard_display(item->caption);
            }
            tkui_caption_view_destroy(update->replacement);
        }
        update->replacement = NULL;
    }
    if (commit)
    {
        int old_first, old_end;
        visible_rows(view, &old_first, &old_end);
        /* Invisible strings are not serviced by the timer and start with the normal background when returned. */
        for (row = old_first; row < old_end; ++row)
        {
            if (row < first || row >= end)
            {
                view->rows[row].hover = (tkui_motion_channel){ 0 };
                view->rows[row].press = (tkui_motion_channel){ 0 };
            }
        }
        view->scroll_x = view->next_x;
        view->scroll_y = view->next_y;
    }
    view->first_update = view->end_update = view->ready_updates = 0;
}

/**
 * @brief Limits both axes and prepares captions for the new frame without bypassing the entire tree.
 * @param view The finished snapshot with the calculated row height, not NULL.
 * @param x Non-negative horizontal shift in physical pixels.
 * @param y Non-negative vertical shift in physical pixels.
 * @return OK requires finish_scroll; if failed, the position and previous drawing are retained.
 */
tkui_status tkui_sdl_tree_view_prepare_scroll(tkui_sdl_tree_view *view, int64_t x, int64_t y)
{
    int page, maximum_x;
    int64_t maximum_y, old_x, old_y;
    tkui_status status;
    if (!view || x < 0 || y < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    page = (view->layout.body.bottom - view->layout.body.top) / view->layout.row_height;
    page = page > 0 ? page : 1;
    maximum_y = view->projection.count > page
                    ? (int64_t)(view->projection.count - page) * view->layout.row_height
                    : 0;
    maximum_x = view->layout.total_width - (view->layout.body.right - view->layout.body.left);
    maximum_x = maximum_x > 0 ? maximum_x : 0;
    old_x = view->scroll_x;
    old_y = view->scroll_y;
    view->next_x = view->scroll_x = x > maximum_x ? maximum_x : x;
    view->next_y = view->scroll_y = y > maximum_y ? maximum_y : y;
    status = prepare_rows(view);
    view->scroll_x = old_x;
    view->scroll_y = old_y;
    if (status != TKUI_OK)
    {
        tkui_sdl_tree_view_finish_scroll(view, 0);
    }
    return status;
}

/**
 * @brief Measures the total probe and all independent captions before calculating the layout.
 * @param view A snapshot of the font and its own label models, not NULL.
 * @param font_height Required output of full height of selected glyphs.
 * @param total_width Mandatory output of content width with saturation up to INT_MAX.
 * @return OK or model/caption error; does not read the TreeView source model.
 */
static tkui_status measure_rows(tkui_sdl_tree_view *view, int *font_height, int *total_width)
{
    tkui_label_model *probe_model = NULL;
    tkui_caption_view *probe = NULL;
    int row, width, height;
    tkui_status status = tkui_label_model_create("AgЙру", &probe_model);
    *font_height = 0;
    *total_width = 0;
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(probe_model, view->font, &probe);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(probe, &width, font_height);
    }
    tkui_caption_view_destroy(probe);
    tkui_label_model_destroy(probe_model);
    for (row = 0; status == TKUI_OK && row < view->projection.count; ++row)
    {
        tree_row *item = &view->rows[row];
        int64_t extent;
        status = tkui_caption_view_create(item->model, view->font, &item->caption);
        if (status != TKUI_OK)
        {
            break;
        }
        status = tkui_caption_view_measure(item->caption, &item->text_width, &height);
        if (status != TKUI_OK)
        {
            break;
        }
        if (height > *font_height)
        {
            *font_height = height;
        }
        extent = ((int64_t)view->projection.rows[row].depth + 1) * view->indentation +
                 view->check_width + item->text_width + (int64_t)view->padding * 3;
        if (extent > *total_width)
        {
            *total_width = extent > INT_MAX ? INT_MAX : (int)extent;
        }
    }
    return status;
}

/**
 * @brief Removes UTF-8 strings and states before creating the font, then prepares the geometry of the captions.
 * @param model Initialized model, not NULL; valid until returned without external changes.
 * @param options Borrowing parameters to check; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/FORMAT/error font/caption; model and data remain unchanged.
 */
tkui_status tkui_sdl_tree_view_create(const tkui_tree_model *model,
                                      const tkui_sdl_tree_view_options *options,
                                      tkui_sdl_tree_view **result)
{
    tkui_sdl_tree_view *view;
    tkui_status status;
    int row, font_height, total_width;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !options || !tkui_core_theme_valid(options->theme) || !options->style ||
        !tkui_core_style_valid(options->style) || !(options->scale > 0 && options->scale <= 512) ||
        options->alignment < TKUI_TEXT_ALIGN_LEFT || options->alignment > TKUI_TEXT_ALIGN_RIGHT ||
        options->selection_mode < TKUI_TREE_VIEW_SINGLE_SELECTION ||
        options->selection_mode > TKUI_TREE_VIEW_MULTIPLE_SELECTION ||
        (options->current != -1 && !tkui_core_tree_model_item(model, options->current)) ||
        options->width < 1 || options->width > 32767 || options->height < 1 ||
        options->height > 32767 || (int64_t)options->x + options->width > INT_MAX ||
        (int64_t)options->y + options->height > INT_MAX || options->row_height < 0 ||
        options->row_height > 256 || options->indentation < 1 || options->indentation > 256 ||
        options->scroll_x < 0 || options->scroll_y < 0 ||
        options->scroll_x > (int64_t)INT_MAX * 32767 ||
        options->scroll_y > (int64_t)INT_MAX * 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    view = (tkui_sdl_tree_view *)tkui_alloc(sizeof(*view));
    if (!view)
    {
        return TKUI_ERROR_MEMORY;
    }
    view->theme = *options->theme;
    view->style = *options->style;
    view->scale = options->scale;
    view->alignment = options->alignment;
    view->enabled = !!options->enabled;
    view->animate = !!options->animate;
    view->high_contrast = !!options->high_contrast;
    view->checkboxes =
        options->checkboxes || options->selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION;
    view->current = options->current;
    view->single_selection =
        options->selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION ? options->current : -1;
    view->hovered = -1;
    view->pressed = -1;
    view->bounds.left = options->x;
    view->bounds.top = options->y;
    view->bounds.right = options->x + options->width;
    view->bounds.bottom = options->y + options->height;
    view->padding =
        pixels(view, view->style.override_mask & TKUI_STYLE_PADDING ? view->style.padding : 4);
    view->radius = pixels(view,
                          view->style.override_mask & TKUI_STYLE_RADIUS ? view->style.radius
                                                                        : view->theme.radius);
    view->indentation = pixels(view, options->indentation);
    if (view->indentation < 1)
    {
        view->indentation = 1;
    }
    view->check_width = view->checkboxes ? pixels(view, 26) : 0;
    status = tkui_core_tree_projection_build(model, &view->projection);
    if (status == TKUI_OK && (size_t)view->projection.count > SIZE_MAX / sizeof(*view->rows))
    {
        status = TKUI_ERROR_MEMORY;
    }
    if (status == TKUI_OK && view->projection.count)
    {
        view->rows = (tree_row *)tkui_alloc((size_t)view->projection.count * sizeof(*view->rows));
        if (!view->rows)
        {
            status = TKUI_ERROR_MEMORY;
        }
    }
    for (row = 0; status == TKUI_OK && row < view->projection.count; ++row)
    {
        int id = view->projection.rows[row].item;
        const tkui_core_tree_item *source = &model->items[id];
        tree_row *item = &view->rows[row];
        item->can_expand = source->first_child >= 0 || source->has_children_hint;
        item->expanded = source->expanded;
        item->selected = options->selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION &&
                         source->selection_state == TKUI_TREE_CHECKED;
        item->check = options->selection_mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION
                          ? source->selection_state
                          : source->check_state;
        status = tkui_label_model_create(source->text, &item->model);
    }
    /* After copying your own captions, font callbacks do not read the source model. */
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_font_open(NULL,
                                        options->theme,
                                        options->style,
                                        options->scale,
                                        options->high_contrast,
                                        options->path,
                                        options->face,
                                        &view->font);
    }
    if (status == TKUI_OK)
    {
        status = measure_rows(view, &font_height, &total_width);
    }
    if (status == TKUI_OK)
    {
        int explicit_height = pixels(view, options->row_height);
        if (options->row_height && explicit_height < 1)
        {
            explicit_height = 1;
        }
        status = tkui_core_list_layout(&view->bounds,
                                       font_height,
                                       view->padding,
                                       pixels(view, view->theme.control_height),
                                       explicit_height,
                                       0,
                                       0,
                                       &view->layout);
        view->layout.total_width = total_width;
        if (status == TKUI_OK && view->layout.row_height > 32767)
        {
            status = TKUI_ERROR_FORMAT;
        }
    }
    if (status == TKUI_OK)
    {
        /* In fractional offset, incomplete lines are possible on both edges. */
        int capacity =
            (view->layout.body.bottom - view->layout.body.top) / view->layout.row_height + 2;
        if (capacity > view->projection.count)
        {
            capacity = view->projection.count;
        }
        if (capacity)
        {
            view->updates =
                (tree_row_update *)tkui_alloc((size_t)capacity * sizeof(*view->updates));
            if (!view->updates)
            {
                status = TKUI_ERROR_MEMORY;
            }
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_tree_view_prepare_scroll(view, options->scroll_x, options->scroll_y);
            if (status == TKUI_OK)
            {
                tkui_sdl_tree_view_finish_scroll(view, 1);
            }
        }
    }
    if (status == TKUI_OK && !model->count && options->empty_text && *options->empty_text)
    {
        status = tkui_label_model_create(options->empty_text, &view->empty_model);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_create(view->empty_model, view->font, &view->empty_caption);
        }
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_prepare(view->empty_caption,
                                               &view->layout.body,
                                               view->padding,
                                               view->padding,
                                               view->alignment);
        }
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_tree_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Finds the ID and part of the string by the invariant geometry of the image.
 * @param view The finished snapshot is either NULL.
 * @param x The horizontal coordinate of the framebuffer in pixels.
 * @param y The vertical coordinate of the framebuffer in pixels.
 * @param part Required output NONE/ROW/EXPANDER/CHECKBOX.
 * @return Permanent ID or -1 on failure; no allocations.
 */
int tkui_sdl_tree_view_hit(const tkui_sdl_tree_view *view, int x, int y, tkui_tree_hit_part *part)
{
    int row;
    int64_t offset;
    if (!part)
    {
        return -1;
    }
    *part = TKUI_TREE_HIT_NONE;
    if (!view)
    {
        return -1;
    }
    row = tkui_core_list_row_at(
        &view->layout.body, view->layout.row_height, view->projection.count, view->scroll_y, x, y);
    if (row < 0)
    {
        return -1;
    }
    *part = TKUI_TREE_HIT_ROW;
    offset = (int64_t)x - row_start(view, row);
    if (offset >= 0 && offset < view->indentation && view->rows[row].can_expand)
    {
        *part = TKUI_TREE_HIT_EXPANDER;
    }
    else if (view->checkboxes && offset >= view->indentation &&
             offset < (int64_t)view->indentation + view->check_width)
    {
        *part = TKUI_TREE_HIT_CHECKBOX;
    }
    return view->projection.rows[row].item;
}

/**
 * @brief Reads the physical metrics of the prepared snapshot without system resources.
 * @param view A non-null, initialized snapshot.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT; no allocations.
 */
tkui_status tkui_sdl_tree_view_metrics(const tkui_sdl_tree_view *view, tkui_list_layout *result)
{
    if (!view || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = view->layout;
    return TKUI_OK;
}

/**
 * @brief Returns the limited scroll coordinates from the finished snapshot.
 * @param view The finished snapshot is not NULL; the source model is not needed.
 * @param top Mandatory output of the string index; saved on error.
 * @param left Required output of horizontal offset in px; saved on error.
 * @return OK or ARGUMENT; the snapshot and its resources remain unchanged.
 */
tkui_status tkui_sdl_tree_view_position(const tkui_sdl_tree_view *view, int *top, int *left)
{
    if (!view || !top || !left)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *top = (int)(view->scroll_y / view->layout.row_height);
    *left = (int)view->scroll_x;
    return TKUI_OK;
}

/**
 * @brief Reads the visible caption rectangle from the prepared general string geometry.
 * @param view A non-null, initialized snapshot.
 * @param item The permanent ID of the visible prepared string.
 * @param result Required exit in physical px window; error saves it.
 * @return OK or ARGUMENT; no allocations and reference to the source model.
 */
tkui_status tkui_sdl_tree_view_text_rect(const tkui_sdl_tree_view *view,
                                         int item,
                                         tkui_core_rect *result)
{
    int row, first, end;
    const tkui_core_rect *text;
    if (!view || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    row = tkui_core_tree_projection_index(&view->projection, item);
    visible_rows(view, &first, &end);
    if (row < first || row >= end || !view->rows[row].prepared)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    text = &view->rows[row].text;
    return tkui_core_list_clip(
               text->left, text->top, text->right, text->bottom, &view->layout.body, result)
               ? TKUI_OK
               : TKUI_ERROR_ARGUMENT;
}

/**
 * @brief Calculates the display of the line by the measured text and slots without changing the image.
 * @param view The finished snapshot is not NULL; no source model is required.
 * @param item A permanent ID of the visible projection, including strings outside the viewport.
 * @param top Requires the top row output; error saves it.
 * @param left Required output of horizontal position in px; error saves it.
 * @return OK or ARGUMENT; no allocations, results are limited to the snapshot range.
 */
tkui_status tkui_sdl_tree_view_reveal_position(const tkui_sdl_tree_view *view,
                                               int item,
                                               int *top,
                                               int *left)
{
    int row, page, width, y, maximum;
    int64_t x, start, target;
    if (!view || !top || !left)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    row = tkui_core_tree_projection_index(&view->projection, item);
    if (row < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    page = (view->layout.body.bottom - view->layout.body.top) / view->layout.row_height;
    page = page > 0 ? page : 1;
    y = (int)(view->scroll_y / view->layout.row_height);
    if (row < y)
    {
        y = row;
    }
    else if (row - y >= page)
    {
        y = row - page + 1;
    }
    width = view->layout.body.right - view->layout.body.left;
    width = width > 0 ? width : 0;
    start = view->padding + (int64_t)view->projection.rows[row].depth * view->indentation;
    target = (int64_t)view->indentation + view->check_width + 2 * view->padding +
             view->rows[row].text_width;
    target = target > width ? width : target;
    x = view->scroll_x;
    if (start < x)
    {
        x = start;
    }
    else if (start + target > x + width)
    {
        x = start + target - width;
    }
    maximum = view->layout.total_width > width ? view->layout.total_width - width : 0;
    *top = y;
    *left = x > maximum ? maximum : (int)x;
    return TKUI_OK;
}

/**
 * @brief Only changes the focus contour of the image.
 * @param view The finished snapshot is either NULL.
 * @param focused A non-zero value allows the loop.
 * @param current Persistent ID or -1; unknown ID is not drawn.
 * @return Returns nothing; the selection, strings, and geometry are unchanged.
 */
void tkui_sdl_tree_view_focus(tkui_sdl_tree_view *view, int focused, int current)
{
    if (view)
    {
        view->focused = !!focused;
        view->current = current;
    }
}

/**
 * @brief Moves the fill of a single choice without changing the markers of a multiple choice.
 * @param view A non-null, initialized snapshot.
 * @param item The permanent ID of the selected node or -1 to remove the fill.
 * @return Returns nothing; the new value is applied on the next drawing.
 */
void tkui_sdl_tree_view_select(tkui_sdl_tree_view *view, int item)
{
    view->single_selection = item;
}

/**
 * @brief Negotiates hover/pressed through a common transition mechanism without SDK timers.
 * @param view The finished snapshot is either NULL.
 * @param hovered The constant ID of the referenced string or -1.
 * @param pressed The permanent ID of the string pressed or -1.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return Non-zero value when transition is active; disabled/HC/reduced motion terminate it.
 */
int tkui_sdl_tree_view_tick(tkui_sdl_tree_view *view, int hovered, int pressed, uint32_t now)
{
    int row, first, end, active = 0;
    if (!view)
    {
        return 0;
    }
    view->hovered = hovered;
    view->pressed = pressed;
    visible_rows(view, &first, &end);
    for (row = first; row < end; ++row)
    {
        tree_row *item = &view->rows[row];
        int hover = view->enabled && view->projection.rows[row].item == hovered ? 255 : 0;
        int press = hover && view->projection.rows[row].item == pressed ? 255 : 0;
        if (!view->animate || view->high_contrast || !view->enabled)
        {
            item->hover.from = hover;
            item->hover.target = hover;
            item->hover.duration = 0;
            item->press.from = press;
            item->press.target = press;
            item->press.duration = 0;
        }
        else
        {
            active |= tkui_motion_retarget(&item->hover, hover, TKUI_HOVER_DURATION_MS, now);
            active |= tkui_motion_retarget(&item->press, press, TKUI_PRESS_DURATION_MS, now);
        }
    }
    return active;
}

/**
 * @brief Enforces accessibility policy and immediately completes prohibited transitions.
 * @param view The finished snapshot is either NULL.
 * @param enabled A non-zero value allows the active palette.
 * @param animate A non-zero value allows animation outside HC.
 * @return Returns nothing; prohibited visible string crossings are completed without allocations.
 */
void tkui_sdl_tree_view_state(tkui_sdl_tree_view *view, int enabled, int animate)
{
    if (view)
    {
        view->enabled = !!enabled;
        view->animate = !!animate;
        if (!view->enabled || !view->animate || view->high_contrast)
        {
            /* Lines beyond the view area have already reset channels when scrolling. */
            tkui_sdl_tree_view_tick(view, view->hovered, view->pressed, 0);
        }
    }
}

/**
 * @brief Transfers transitions by permanent IDs, keeping them after rearranging the strings.
 * @param view New finished snapshot, not NULL.
 * @param previous The previous snapshot of the same model or NULL; no change.
 * @return Returns nothing; the new geometry and selection are not changed.
 */
void tkui_sdl_tree_view_copy_motion(tkui_sdl_tree_view *view, const tkui_sdl_tree_view *previous)
{
    int first, end, row;
    if (!previous)
    {
        return;
    }
    /* The geometry of the new image may hide some of the previously visible rows. */
    visible_rows(view, &first, &end);
    for (row = first; row < end; ++row)
    {
        int index =
            tkui_core_tree_projection_index(&previous->projection, view->projection.rows[row].item);
        if (index >= 0)
        {
            view->rows[row].hover = previous->rows[index].hover;
            view->rows[row].press = previous->rows[index].press;
        }
    }
}

/**
 * @brief Draws the general arrow only after clipping the extended slot coordinates.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed surface from body/dirty clip, not NULL.
 * @param row The index of the visible string.
 * @param top Full top of the line in physical pixels, already checked for int.
 * @param text The semantic color of the arrow.
 * @return OK or renderer error; completely hidden arrow does not save pixels.
 */
static tkui_status draw_chevron(
    const tkui_sdl_tree_view *view, tkui_raster_surface *surface, int row, int top, tkui_color text)
{
    int64_t left = row_start(view, row);
    tkui_core_rect visible, slot, arrow;
    tkui_raster_point points[3];
    int thickness = pixels(view, 2);
    if (!view->rows[row].can_expand || !tkui_core_list_clip(left,
                                                            top,
                                                            left + view->indentation,
                                                            (int64_t)top + view->layout.row_height,
                                                            &surface->clip,
                                                            &visible))
    {
        return TKUI_OK;
    }
    if (left < INT_MIN || left + view->indentation > INT_MAX)
    {
        return TKUI_ERROR_FORMAT;
    }
    slot.left = (int)left;
    slot.right = (int)(left + view->indentation);
    slot.top = top;
    slot.bottom = top + view->layout.row_height;
    if (!tkui_raster_chevron_geometry(
            &slot, pixels(view, 10), view->rows[row].expanded, &arrow, points))
    {
        return TKUI_OK;
    }
    if (thickness < 1)
    {
        thickness = 1;
    }
    if (thickness > (arrow.right - arrow.left) / 4)
    {
        thickness = (arrow.right - arrow.left) / 4;
    }
    return tkui_raster_stroke(surface, &arrow, points, thickness, text) ? TKUI_OK
                                                                        : TKUI_ERROR_ARGUMENT;
}

/**
 * @brief Draws independent/branch mark with common colors, rounding and tick/mixed AA.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed surface from body/dirty clip, not NULL.
 * @param row The index of the visible string.
 * @param top Full top of the line in physical pixels, checked to int.
 * @param background The actual color of the line below the indicator.
 * @return OK or renderer error; fully hidden indicator does not write pixels.
 */
static tkui_status draw_check(const tkui_sdl_tree_view *view,
                              tkui_raster_surface *surface,
                              int row,
                              int top,
                              tkui_color background)
{
    tkui_core_rect visible, box;
    tkui_choice_appearance appearance;
    tkui_choice_colors colors;
    int size = pixels(view, 16), thickness = pixels(view, 2);
    int radius = view->style.override_mask & TKUI_STYLE_RADIUS ? view->radius : pixels(view, 3);
    int64_t left = row_start(view, row) + view->indentation;
    int64_t y;
    if (size > view->layout.row_height)
    {
        size = view->layout.row_height;
    }
    y = (int64_t)top + (view->layout.row_height - size) / 2;
    if (!view->checkboxes || size < 1 ||
        !tkui_core_list_clip(left, y, left + size, y + size, &surface->clip, &visible))
    {
        return TKUI_OK;
    }
    if (left < INT_MIN || left + size > INT_MAX)
    {
        return TKUI_ERROR_FORMAT;
    }
    box.left = (int)left;
    box.top = (int)y;
    box.right = (int)(left + size);
    box.bottom = (int)(y + size);
    appearance.theme = &view->theme;
    appearance.style = &view->style;
    appearance.background = background;
    appearance.enabled = view->enabled;
    appearance.checked = view->rows[row].check != TKUI_TREE_UNCHECKED;
    appearance.high_contrast = view->high_contrast;
    appearance.invalid = 0;
    colors = tkui_core_choice_colors(&appearance, 0, 0);
    if (!tkui_raster_box(surface, &box, colors.fill, colors.border, radius))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (view->rows[row].check == TKUI_TREE_CHECKED)
    {
        return tkui_raster_tick(surface, &box, thickness, colors.mark) ? TKUI_OK
                                                                       : TKUI_ERROR_ARGUMENT;
    }
    if (view->rows[row].check == TKUI_TREE_MIXED)
    {
        return tkui_raster_indeterminate(surface, &box, thickness, colors.mark)
                   ? TKUI_OK
                   : TKUI_ERROR_ARGUMENT;
    }
    return TKUI_OK;
}

/**
 * @brief Draws the tree frame, immutable row snapshot or empty caption with common shapes.
 * @param view The finished snapshot is not NULL; the source model is not needed.
 * @param surface Borrowed framebuffer, not NULL; preserves body/dirty clipping.
 * @param now Monotonic milliseconds modulo 2^32 for sampling transitions.
 * @return OK or argument/geometry/caption/renderer error; no allocations.
 */
tkui_status tkui_sdl_tree_view_draw(const tkui_sdl_tree_view *view,
                                    tkui_raster_surface *surface,
                                    uint32_t now)
{
    tkui_raster_surface clipped;
    tkui_menu_colors colors;
    int row, first, end;
    if (!view || !surface)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    colors = tkui_core_menu_colors(
        &view->theme, &view->style, view->high_contrast, 1, view->enabled, 0, 0, 0);
    if (view->high_contrast || !(view->style.override_mask & TKUI_STYLE_BORDER))
    {
        /* The tree is an input element; the decorative menu frame is not enough. */
        colors.border = tkui_core_contrast_color(
            &view->theme, view->high_contrast, view->theme.control_border, colors.background, 3.0);
    }
    if (!tkui_raster_theme_box(surface,
                               &view->bounds,
                               colors.background,
                               colors.border,
                               view->radius,
                               view->enabled && !view->high_contrast ? &view->theme : NULL,
                               pixels(view, 5),
                               TKUI_RELIEF_INSET))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    clipped = *surface;
    if (!tkui_core_list_clip(surface->clip.left,
                             surface->clip.top,
                             surface->clip.right,
                             surface->clip.bottom,
                             &view->layout.body,
                             &clipped.clip))
    {
        return TKUI_OK;
    }
    visible_rows(view, &first, &end);
    if (view->empty_caption)
    {
        tkui_status status = tkui_caption_view_draw(view->empty_caption, &clipped, colors.text);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    for (row = first; row < end; ++row)
    {
        const tree_row *item = &view->rows[row];
        tkui_core_rect bounds;
        int64_t top = (int64_t)view->layout.body.top + (int64_t)row * view->layout.row_height -
                      view->scroll_y;
        tkui_status status;
        if (top < INT_MIN || top + view->layout.row_height > INT_MAX)
        {
            return TKUI_ERROR_FORMAT;
        }
        colors = tkui_core_menu_colors(&view->theme,
                                       &view->style,
                                       view->high_contrast,
                                       1,
                                       view->enabled,
                                       item->selected || view->projection.rows[row].item ==
                                                             view->single_selection,
                                       tkui_motion_sample(&item->hover, now),
                                       tkui_motion_sample(&item->press, now));
        bounds = view->layout.body;
        bounds.top = (int)top;
        bounds.bottom = (int)(top + view->layout.row_height);
        if (!tkui_raster_box(&clipped, &bounds, colors.fill, colors.fill, view->radius))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if (view->enabled && view->focused && view->projection.rows[row].item == view->current)
        {
            int inset = pixels(view, 1);
            if (inset < 1)
            {
                inset = 1;
            }
            if ((int64_t)bounds.right - bounds.left > 2 * inset &&
                (int64_t)bounds.bottom - bounds.top > 2 * inset)
            {
                tkui_core_rect indicator = { bounds.left + inset,
                                             bounds.top + inset,
                                             bounds.right - inset,
                                             bounds.bottom - inset };
                if (!tkui_raster_focus(&clipped,
                                       &indicator,
                                       view->radius > inset ? view->radius - inset : 0,
                                       view->scale,
                                       &view->theme,
                                       colors.fill,
                                       view->high_contrast))
                {
                    return TKUI_ERROR_ARGUMENT;
                }
            }
        }
        status = draw_chevron(view, &clipped, row, bounds.top, colors.text);
        if (status == TKUI_OK)
        {
            status = draw_check(view, &clipped, row, bounds.top, colors.fill);
        }
        if (status == TKUI_OK && item->prepared)
        {
            status = tkui_caption_view_draw_at(item->caption,
                                               &clipped,
                                               colors.text,
                                               &item->text,
                                               view->padding,
                                               view->padding,
                                               view->alignment);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}
