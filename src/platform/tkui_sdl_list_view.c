/** @file tkui_sdl_list_view.c @brief A snapshot of the table with common captions, geometry and CPU renderer. */
#include "tkui_sdl_list_view.h"
#include "tkui_sdl_app_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_menu_visual.h>
#include <tactik/core/tkui_raster_marks.h>
#include <string.h>
#include <limits.h>

/** @brief Custom text/caption and full borders before clipping; hidden is not drawn. */
typedef struct list_cell
{
    tkui_label_model *model;
    tkui_caption_view *caption;
    tkui_core_rect bounds, next_bounds;
    int visible, prepared, next_visible;
} list_cell;

/** @brief Mark, line transitions and the identity of a virtual row. */
typedef struct list_row
{
    tkui_list_view_item_id id;
    int selected;
    tkui_motion_channel hover, press;
} list_row;

/** @brief All resources belong to the snapshot; coordinates are physical in the framebuffer. */
struct tkui_sdl_list_view
{
    tkui_text_font *font;
    list_cell *cells, *headers;
    list_cell empty; /**< Independent caption only when there are no model/source strings. */
    list_row *rows, *header_motion;
    int *order, *widths;
    tkui_text_alignment *alignments;
    int first_row, stored_rows; /**< The range of own strings; count remains the model size. */
    int virtual_rows;           /**< The external source stores cells only for the current range. */
    int count, columns, cell_columns, width, height, padding, radius, x, y;
    int hovered, pressed, enabled, animate, high_contrast;
    int focused, current;
    int header_hover, header_pressed, sort_column;
    int reorder_source, reorder_target;
    tkui_list_view_sort_order sort_order;
    int64_t scroll_x, scroll_y;
    float scale;
    tkui_text_alignment alignment;
    tkui_theme theme;
    tkui_style style;
    tkui_list_layout layout;
};

/**
 * @brief Converts DIP to renderer physical sizes.
 * @param view Verified snapshot, not NULL.
 * @param dip Non-negative size.
 * @return Size 0..32767 rounded.
 */
static int pixels(const tkui_sdl_list_view *view, int dip)
{
    double value = (double)dip * view->scale;
    return value >= 32767 ? 32767 : (value <= 0 ? 0 : (int)(value + 0.5));
}

/**
 * @brief Releases the caption to its borrowed model.
 * @param cell Partially created cell, not NULL.
 * @return Returns nothing; font releases the snapshot.
 */
static void dispose_cell(list_cell *cell)
{
    tkui_caption_view_destroy(cell->caption);
    tkui_label_model_destroy(cell->model);
}

/**
 * @brief Releases a complete or partially created snapshot, including the blank list caption.
 * @param view Ownership to be transferred or NULL.
 * @return Returns nothing; the source model and data are not affected.
 */
void tkui_sdl_list_view_destroy(tkui_sdl_list_view *view)
{
    if (view)
    {
        size_t index, count = (size_t)view->stored_rows * view->cell_columns;
        for (index = 0; view->cells && index < count; ++index)
        {
            dispose_cell(&view->cells[index]);
        }
        for (index = 0; view->headers && index < (size_t)view->columns; ++index)
        {
            dispose_cell(&view->headers[index]);
        }
        tkui_free(view->cells);
        tkui_free(view->headers);
        tkui_free(view->rows);
        tkui_free(view->header_motion);
        tkui_free(view->order);
        tkui_free(view->widths);
        tkui_free(view->alignments);
        dispose_cell(&view->empty);
        tkui_text_font_destroy(view->font);
        tkui_free(view);
    }
}

/**
 * @brief Copy the caption and measure the full glyph height of the selected font.
 * @param view Live snapshot with font, not NULL.
 * @param cell Null output cell, not NULL.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param height Mandatory cumulative maximum physical height.
 * @return OK or model/font error; partial resources releases destroy image.
 */
static tkui_status create_cell(tkui_sdl_list_view *view,
                               list_cell *cell,
                               const char *text,
                               int *height)
{
    int width, measured;
    tkui_status status = tkui_label_model_create(text, &cell->model);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(cell->model, view->font, &cell->caption);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(cell->caption, &width, &measured);
        if (status == TKUI_OK && measured > *height)
        {
            *height = measured;
        }
    }
    return status;
}

/**
 * @brief Reads independent order and width columns of the snapshot.
 * @param context Live snapshot, not NULL.
 * @param position Visual position verified.
 * @param logical Required output of the logical index.
 * @param width Required output of physical width.
 * @return 1 on success; data checked at create.
 */
static int column_geometry(const void *context, int position, int *logical, int *width)
{
    const tkui_sdl_list_view *view = (const tkui_sdl_list_view *)context;
    *logical = view->order[position];
    *width = view->widths[*logical];
    return 1;
}

/**
 * @brief Crop the geometry of the snapshot and convert it to the client coordinates of the list.
 * @param view The borrowed snapshot is either NULL.
 * @param index Existing string; ignored for HEADER.
 * @param column Boolean column; for ROW ignored.
 * @param part ROW, CELL or HEADER.
 * @param bounds Required output; error and empty intersection return zeros.
 * @return OK or ARGUMENT; no allocations or state changes.
 */
tkui_status tkui_sdl_list_view_rect(const tkui_sdl_list_view *view,
                                    int index,
                                    int column,
                                    tkui_list_view_hit_part part,
                                    tkui_pixel_rect *bounds)
{
    tkui_core_rect clip, clipped;
    int64_t left, top;
    int width;
    if (bounds)
    {
        memset(bounds, 0, sizeof(*bounds));
    }
    if (!view || !bounds ||
        (part != TKUI_LIST_VIEW_HIT_ROW && part != TKUI_LIST_VIEW_HIT_CELL &&
         part != TKUI_LIST_VIEW_HIT_HEADER) ||
        (part != TKUI_LIST_VIEW_HIT_HEADER && (index < 0 || index >= view->count)) ||
        (part == TKUI_LIST_VIEW_HIT_HEADER && !view->columns))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    clip = view->layout.body;
    left = clip.left;
    width = clip.right - clip.left;
    if (part != TKUI_LIST_VIEW_HIT_ROW)
    {
        if (view->columns)
        {
            tkui_list_columns_geometry columns = { view->columns, column_geometry, view };
            if (!tkui_core_list_column_bounds(&columns, column, &left, &width))
            {
                return TKUI_ERROR_ARGUMENT;
            }
            left += (int64_t)clip.left - view->scroll_x;
        }
        else if (column != 0)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    top = (int64_t)clip.top + (int64_t)index * view->layout.row_height - view->scroll_y;
    if (part == TKUI_LIST_VIEW_HIT_HEADER)
    {
        clip.bottom = clip.top;
        clip.top = view->y + 1;
        top = clip.top;
    }
    /* We narrow the coordinates only after clipping, including very large scroll offsets. */
    if (tkui_core_list_clip(left,
                            top,
                            left + width,
                            part == TKUI_LIST_VIEW_HIT_HEADER ? clip.bottom
                                                              : top + view->layout.row_height,
                            &clip,
                            &clipped))
    {
        bounds->x = clipped.left - view->x;
        bounds->y = clipped.top - view->y;
        bounds->width = clipped.right - clipped.left;
        bounds->height = clipped.bottom - clipped.top;
    }
    return TKUI_OK;
}

/**
 * @brief Determines the row/heading with regard to independent column orders and the scroll of the snapshot.
 * @param view The finished snapshot is either NULL.
 * @param x The X coordinate of the framebuffer in physical pixels.
 * @param y The Y coordinate of the framebuffer in physical pixels.
 * @param result Required output; failure reset header and set indexes to -1.
 * @return 1 for line/header, 0 for missed or error; no allocations.
 */
int tkui_sdl_list_view_hit(const tkui_sdl_list_view *view, int x, int y, tkui_sdl_list_hit *result)
{
    tkui_list_columns_geometry columns;
    int column;
    if (!result)
    {
        return 0;
    }
    result->row = result->column = -1;
    result->header = 0;
    if (!view || x < view->layout.body.left || x >= view->layout.body.right || y <= view->y ||
        y >= view->y + view->height - 1)
    {
        return 0;
    }
    columns.count = view->columns;
    columns.read = column_geometry;
    columns.context = view;
    column = view->columns ? tkui_core_list_column_at(
                                 &columns, (int64_t)x - view->layout.body.left + view->scroll_x)
                           : 0;
    if (view->columns && y < view->layout.body.top)
    {
        if (column < 0)
        {
            return 0;
        }
        result->column = column;
        result->header = 1;
        return 1;
    }
    result->row = tkui_core_list_row_at(
        &view->layout.body, view->layout.row_height, view->count, view->scroll_y, x, y);
    if (result->row < 0)
    {
        return 0;
    }
    /* The empty space on the right is a full-width selection line, not a cell. */
    result->column = column;
    return 1;
}

/**
 * @brief Finds the closest visually orderable splitter with 4 DIP tolerance.
 * @param view The borrowed snapshot is either NULL.
 * @param x The physical X coordinate of the framebuffer.
 * @param y The physical Y coordinate of the framebuffer.
 * @return Logical column to the left of the separator or -1; no allocations.
 */
int tkui_sdl_list_view_separator(const tkui_sdl_list_view *view, int x, int y)
{
    int position, tolerance;
    int64_t edge;
    if (!view || !view->columns || x < view->layout.body.left || x >= view->layout.body.right ||
        y <= view->y || y >= view->layout.body.top)
    {
        return -1;
    }
    tolerance = pixels(view, 4);
    edge = (int64_t)view->layout.body.left - view->scroll_x;
    for (position = 0; position < view->columns; ++position)
    {
        int logical = view->order[position];
        int64_t distance;
        edge += view->widths[logical];
        distance = (int64_t)x - edge;
        if (distance >= -tolerance && distance <= tolerance)
        {
            return logical;
        }
    }
    return -1;
}

/**
 * @brief Calculates insertion for the full geometry, including scroll-hidden columns.
 * @param view The borrowed snapshot is either NULL.
 * @param column The logical index of the mobile column.
 * @param x The physical coordinate of the framebuffer, including points outside the viewport.
 * @return Final visual position or -1 if wrong column; no allocations.
 */
int tkui_sdl_list_view_reorder_target(const tkui_sdl_list_view *view, int column, int x)
{
    int position, target = 0;
    int64_t edge;
    if (!view || column < 0 || column >= view->columns)
    {
        return -1;
    }
    edge = (int64_t)view->layout.body.left - view->scroll_x;
    for (position = 0; position < view->columns; ++position)
    {
        int logical = view->order[position];
        if (logical != column && x >= edge + view->widths[logical] / 2)
        {
            ++target;
        }
        edge += view->widths[logical];
    }
    return target;
}

/**
 * @brief Remembers the insertion point; the model and caption remain unchanged until released.
 * @param view The snapshot to be changed is either NULL.
 * @param source The initial visual position, -1 hides the marker.
 * @param target Final visual position without the source column.
 * @return Returns nothing; incorrect positions hide the marker.
 */
void tkui_sdl_list_view_reorder(tkui_sdl_list_view *view, int source, int target)
{
    if (view)
    {
        int valid = source >= 0 && source < view->columns && target >= 0 && target < view->columns;
        view->reorder_source = valid ? source : -1;
        view->reorder_target = valid ? target : -1;
    }
}

/**
 * @brief Converts the client point to the framebuffer without overflowing the coordinates.
 * @param view The borrowed snapshot is either NULL.
 * @param x Client X coordinate in physical pixels; any int value.
 * @param y The client Y coordinate in physical pixels; any int value.
 * @param result Required output; fail sets indexes -1 and header=0.
 * @return 1 for hit, 0 for missed or error; no allocations.
 */
int tkui_sdl_list_view_client_hit(const tkui_sdl_list_view *view,
                                  int x,
                                  int y,
                                  tkui_sdl_list_hit *result)
{
    if (!result)
    {
        return 0;
    }
    result->row = result->column = -1;
    result->header = 0;
    if (!view || x < 0 || y < 0 || x >= view->width || y >= view->height)
    {
        return 0;
    }
    /* create has already checked both edges of the viewport; inside it, addition is safe. */
    return tkui_sdl_list_view_hit(view, view->x + x, view->y + y, result);
}

/**
 * @brief Limits bypass to actually visible strings, including the partially visible last one.
 * @param view The final geometry of the image, not NULL.
 * @param first The output of the first index is 0..count.
 * @param end Mandatory output of the excluding end 0..count.
 * @return Returns nothing; an empty area returns an empty range even when pixel scroll.
 */
static void visible_rows(const tkui_sdl_list_view *view, int *first, int *end)
{
    int64_t begin = view->scroll_y / view->layout.row_height;
    int64_t finish = (view->scroll_y + view->layout.body.bottom - view->layout.body.top +
                      view->layout.row_height - 1) /
                     view->layout.row_height;
    *first = begin > view->count ? view->count : (int)begin;
    *end = finish > view->count ? view->count : (int)finish;
    if (view->layout.body.bottom <= view->layout.body.top ||
        view->layout.body.right <= view->layout.body.left)
    {
        *end = *first;
    }
}

/**
 * @brief Opens the backend to the exact visible range without bypassing the virtual model.
 * @param view The borrowed snapshot is either NULL.
 * @param first Required first index output, not NULL.
 * @param end Required excluding boundary output, not NULL.
 * @return Returns nothing; writes an empty range if NULL.
 */
void tkui_sdl_list_view_visible_rows(const tkui_sdl_list_view *view, int *first, int *end)
{
    *first = 0;
    *end = 0;
    if (view)
    {
        visible_rows(view, first, end);
    }
}

/**
 * @brief Prepares the visible caption along full borders, without changing the alignment when clipping.
 * @param view Live snapshot, not NULL.
 * @param cell The cell created, not NULL.
 * @param left Left-hand coordinate of the scroll content.
 * @param top Top coordinate with scroll.
 * @param width Width 0..32767 px; zero hides the narrow header text.
 * @param height Positive height is no more than 32767 px.
 * @param clip The body or header area is not NULL.
 * @param alignment LEFT/CENTER/RIGHT.
 * @return OK or caption error; completely hidden cells are not prepared.
 */
static tkui_status prepare_cell(tkui_sdl_list_view *view,
                                list_cell *cell,
                                int64_t left,
                                int64_t top,
                                int width,
                                int height,
                                const tkui_core_rect *clip,
                                tkui_text_alignment alignment)
{
    tkui_core_rect visible;
    cell->next_visible = 0;
    if (!tkui_core_list_clip(left, top, left + width, top + height, clip, &visible))
    {
        return TKUI_OK;
    }
    /* A partially visible cell can represent an int even with a valid viewport. */
    if (left < INT_MIN || top < INT_MIN || left + width > INT_MAX || top + height > INT_MAX)
    {
        return TKUI_ERROR_FORMAT;
    }
    cell->next_bounds.left = (int)left;
    cell->next_bounds.top = (int)top;
    cell->next_bounds.right = (int)(left + width);
    cell->next_bounds.bottom = (int)(top + height);
    cell->next_visible = 1;
    if (cell->prepared)
    {
        tkui_text_placement placement;
        return tkui_caption_view_place(
            cell->caption, &cell->next_bounds, view->padding, view->padding, alignment, &placement);
    }
    return tkui_caption_view_prepare(
        cell->caption, &cell->next_bounds, view->padding, view->padding, alignment);
}

/**
 * @brief Publish the validated cell borders or cancel the first creation of the polygon.
 * @param cell Borrowed candidate cell, not NULL.
 * @param commit A non-zero value publishes the prepared placement.
 * @return Returns nothing; the measured full string remains in the cache.
 */
static void finish_cell(list_cell *cell, int commit)
{
    if (commit)
    {
        cell->visible = cell->next_visible;
        cell->bounds = cell->next_bounds;
        cell->prepared |= cell->next_visible;
    }
    else if (cell->next_visible && !cell->prepared)
    {
        tkui_caption_view_discard_display(cell->caption);
    }
    cell->next_visible = 0;
}

/**
 * @brief Prepares captions for headers and only visible lines before publishing coordinates.
 * @param view Candidate with new geometry and available visible range, not NULL.
 * @param before_commit Optional call after preparation of the range before publishing the boundaries.
 * @param context Borrowing before returning the context before_commit, NULL is allowed.
 * @return OK either geometry or text error; if error, the previous borders are retained.
 */
static tkui_status prepare_viewport(tkui_sdl_list_view *view,
                                    tkui_sdl_list_commit_fn before_commit,
                                    void *context)
{
    int row, first, end, position;
    int64_t left = view->layout.body.left;
    tkui_status status = TKUI_OK;
    visible_rows(view, &first, &end);
    if (view->columns)
    {
        left -= view->scroll_x;
    }
    for (position = 0; status == TKUI_OK && position < view->cell_columns; ++position)
    {
        int column = view->columns ? view->order[position] : 0;
        int width = view->layout.body.right - view->layout.body.left;
        tkui_text_alignment alignment = view->alignment;
        if (view->columns)
        {
            tkui_core_rect header = view->layout.body;
            int reserve = pixels(view, 14);
            width = view->widths[column];
            alignment = view->alignments[column];
            header.top = view->y + 1;
            header.bottom = view->layout.body.top;
            status = prepare_cell(view,
                                  &view->headers[column],
                                  left,
                                  header.top,
                                  width > reserve ? width - reserve : 0,
                                  view->layout.header_height,
                                  &header,
                                  alignment);
        }
        for (row = first; status == TKUI_OK && row < end; ++row)
        {
            int64_t top = (int64_t)view->layout.body.top + (int64_t)row * view->layout.row_height -
                          view->scroll_y;
            status = prepare_cell(
                view,
                &view->cells[(size_t)(row - view->first_row) * view->cell_columns + column],
                left,
                top,
                width,
                view->layout.row_height,
                &view->layout.body,
                alignment);
        }
        left += width;
    }
    if (status == TKUI_OK && before_commit)
    {
        status = before_commit(context);
    }
    /* Publishing ready borders does not allocate memory or call user code. */
    for (position = 0; position < view->columns; ++position)
    {
        finish_cell(&view->headers[position], status == TKUI_OK);
    }
    for (row = first; row < end; ++row)
    {
        for (position = 0; position < view->cell_columns; ++position)
        {
            finish_cell(
                &view->cells[(size_t)(row - view->first_row) * view->cell_columns + position],
                status == TKUI_OK);
        }
    }
    return status;
}

/**
 * @brief Reads new virtual strings, borrowing common cells from the previous range.
 * @param view Candidate with a fixed position and empty string arrays, not NULL.
 * @param source Borrowing source under backend protection, not NULL.
 * @param previous The previous snapshot of the same source, NULL at first boot.
 * @param model The header model to check the revision on initial build, or NULL.
 * @param revision The original revision of the model, ignored if NULL.
 * @return OK or error; the created arrays and cells are released by the caller.
 */
static tkui_status read_source_rows(tkui_sdl_list_view *view,
                                    const tkui_sdl_list_source *source,
                                    const tkui_sdl_list_view *previous,
                                    const tkui_list_model *model,
                                    uint64_t revision)
{
    int row, column, end;
    size_t count;
    visible_rows(view, &view->first_row, &end);
    view->stored_rows = end - view->first_row;
    if (!view->stored_rows)
    {
        return TKUI_OK;
    }
    if ((size_t)view->stored_rows > SIZE_MAX / sizeof(*view->cells) / view->cell_columns ||
        (size_t)view->stored_rows > SIZE_MAX / sizeof(*view->rows))
    {
        return TKUI_ERROR_MEMORY;
    }
    count = (size_t)view->stored_rows * view->cell_columns;
    view->cells = (list_cell *)tkui_alloc(count * sizeof(*view->cells));
    view->rows = (list_row *)tkui_alloc((size_t)view->stored_rows * sizeof(*view->rows));
    if (!view->cells || !view->rows)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (row = view->first_row; row < end; ++row)
    {
        int index = row - view->first_row;
        list_cell *cells = view->cells + (size_t)index * view->cell_columns;
        if (previous && row >= previous->first_row &&
            row - previous->first_row < previous->stored_rows)
        {
            int old = row - previous->first_row;
            /* Ownership of shared captions will only be transferred after the entire range is prepared. */
            memcpy(cells,
                   previous->cells + (size_t)old * view->cell_columns,
                   (size_t)view->cell_columns * sizeof(*cells));
            view->rows[index] = previous->rows[old];
            continue;
        }
        if (source->row_id)
        {
            tkui_status status = source->row_id(source->context, row, &view->rows[index].id);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        for (column = 0; column < view->cell_columns; ++column)
        {
            int selected = 0, measured = 0;
            const char *text = NULL;
            tkui_status status = source->cell(source->context, row, column, &text, &selected);
            if (status != TKUI_OK || !text)
            {
                return status == TKUI_OK ? TKUI_ERROR_ARGUMENT : status;
            }
            view->rows[index].selected = !!selected;
            status = create_cell(view, &cells[column], text, &measured);
            if (status != TKUI_OK)
            {
                return status;
            }
            if (model && model->revision != revision)
            {
                return TKUI_ERROR_VALIDATION;
            }
        }
    }
    return TKUI_OK;
}

/**
 * @brief Reads the first cell and selection of a cached virtual row.
 * @param view Borrowed list snapshot, or NULL.
 * @param row Zero-based absolute row index.
 * @param id Required stable source ID output, or zero when absent.
 * @param selected Required selection output, or zero when absent.
 * @return Borrowed UTF-8 until the view changes, or NULL outside the cached virtual range.
 */
const char *tkui_sdl_list_view_virtual_row(const tkui_sdl_list_view *view,
                                           int row,
                                           tkui_list_view_item_id *id,
                                           int *selected)
{
    *id = 0;
    *selected = 0;
    if (!view || !view->virtual_rows || row < view->first_row ||
        row - view->first_row >= view->stored_rows)
    {
        return NULL;
    }
    row -= view->first_row;
    *id = view->rows[row].id;
    *selected = view->rows[row].selected;
    return tkui_label_model_text(view->cells[(size_t)row * view->cell_columns].model);
}

/**
 * @brief Reads a virtual cell from the published viewport without calling its data source.
 * @param view Borrowed snapshot or NULL.
 * @param row Zero-based absolute row index.
 * @param column Zero-based logical column index.
 * @return Borrowed UTF-8 until the view changes, or NULL if the cell is outside the snapshot.
 */
const char *tkui_sdl_list_view_virtual_cell(const tkui_sdl_list_view *view, int row, int column)
{
    if (!view || !view->virtual_rows || row < view->first_row ||
        row - view->first_row >= view->stored_rows || column < 0 || column >= view->cell_columns)
    {
        return NULL;
    }
    return tkui_label_model_text(
        view->cells[(size_t)(row - view->first_row) * view->cell_columns + column].model);
}

/**
 * @brief Releases the range array and cells that are missing from the saved range.
 * @param range The borrowed owner of the released arrays, not NULL; suppose incomplete.
 * @param keep Snapshot with borrowed cells of common rows, not NULL; remains owner.
 * @return Returns nothing; font, headers, and geometry are preserved.
 */
static void release_source_rows(tkui_sdl_list_view *range, const tkui_sdl_list_view *keep)
{
    int index, column;
    for (index = 0; range->cells && index < range->stored_rows; ++index)
    {
        int row = range->first_row + index;
        if (row < keep->first_row || row - keep->first_row >= keep->stored_rows)
        {
            for (column = 0; column < range->cell_columns; ++column)
            {
                dispose_cell(&range->cells[(size_t)index * range->cell_columns + column]);
            }
        }
    }
    tkui_free(range->cells);
    tkui_free(range->rows);
}

/**
 * @brief Moves the ready list, re-using the measurements and captions of the common part of the screen.
 * @param view Borrowing published image, not NULL; geometry and model are previous.
 * @param top The top row allowed, pre-limited by the view area.
 * @param left The allowed horizontal offset in physical pixels.
 * @param source The source of the previous model borrowed before returning, or NULL for regular strings.
 * @param before_commit Optional call after preparation of the range before publishing the boundaries.
 * @param context Borrowing before returning the context before_commit, NULL is allowed.
 * @return OK either read, memory or placement error; failure saves both axes and drawing.
 */
tkui_status tkui_sdl_list_view_scroll(tkui_sdl_list_view *view,
                                      int top,
                                      int left,
                                      const tkui_sdl_list_source *source,
                                      tkui_sdl_list_commit_fn before_commit,
                                      void *context)
{
    tkui_sdl_list_view candidate;
    tkui_status status = TKUI_OK;
    int replace;
    if (!view || top < 0 || left < 0 || view->virtual_rows != (source != NULL) ||
        (source && (source->count != view->count || !source->cell)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    candidate = *view;
    candidate.scroll_x = left;
    candidate.scroll_y = (int64_t)top * candidate.layout.row_height;
    replace = source && candidate.scroll_y != view->scroll_y;
    if (replace)
    {
        candidate.cells = NULL;
        candidate.rows = NULL;
        status = read_source_rows(&candidate, source, view, NULL, 0);
    }
    if (status == TKUI_OK)
    {
        status = prepare_viewport(&candidate, before_commit, context);
    }
    if (replace)
    {
        if (status == TKUI_OK)
        {
            release_source_rows(view, &candidate);
        }
        else
        {
            release_source_rows(&candidate, view);
        }
    }
    if (status == TKUI_OK)
    {
        if (!source && candidate.scroll_y != view->scroll_y)
        {
            int row, first, end, next_first, next_end;
            tkui_motion_channel idle = { 0 };
            visible_rows(view, &first, &end);
            visible_rows(&candidate, &next_first, &next_end);
            /* The overflowing line has no left hover or click. */
            for (row = first; row < end; ++row)
            {
                if (row < next_first || row >= next_end)
                {
                    view->rows[row].hover = idle;
                    view->rows[row].press = idle;
                }
            }
        }
        *view = candidate;
    }
    return status;
}

/**
 * @brief Creates a snapshot of the UTF-8 model or visible strings of the external source.
 * @param model A valid model, not NULL; do not change or destroy until returned.
 * @param options Mandatory theme/style; scale (0.512), width/height 1..32767 px, row_height
 * 0..256 DIP. x/y and opposite edges are placed in int; scroll_x/y are non-negative, no more
 * than INT_MAX*32767; path/face as in SDL font. source reads only visible lines, and their
 * total height is determined by font/headers or explicit row_height. empty_text is copied for
 * empty content and placed in body without scrolling.
 * @param result Required possessive output, NULL on error; empty model draws empty_text.
 * @return OK or ARGUMENT/MEMORY/FORMAT/font error; the source model is not changed.
 */
tkui_status tkui_sdl_list_view_create(const tkui_list_model *model,
                                      const tkui_sdl_list_view_options *options,
                                      tkui_sdl_list_view **result)
{
    tkui_sdl_list_view *view;
    tkui_status status;
    int row, column, font_height = 0, total_width = 0;
    const tkui_sdl_list_source *source = options ? options->source : NULL;
    int count = source ? source->count : (model ? model->count : 0);
    size_t cell_count;
    uint64_t revision;
    tkui_core_rect client;
    list_cell probe = { 0 };
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model || !options || (source && (source->count < 0 || !source->cell)) ||
        !tkui_core_theme_valid(options->theme) || !options->style ||
        !tkui_core_style_valid(options->style) || !(options->scale > 0 && options->scale <= 512) ||
        options->width < 1 || options->width > 32767 || options->height < 1 ||
        options->height > 32767 || (int64_t)options->x + options->width > INT_MAX ||
        (int64_t)options->y + options->height > INT_MAX || options->row_height < 0 ||
        options->row_height > 256 || options->scroll_x < 0 || options->scroll_y < 0 ||
        options->scroll_x > (int64_t)INT_MAX * 32767 ||
        options->scroll_y > (int64_t)INT_MAX * 32767 || (options->use_top && options->top < 0) ||
        (options->reveal_active &&
         (!options->use_top || options->reveal_index < 0 || options->reveal_index >= count)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    revision = model->revision;
    view = (tkui_sdl_list_view *)tkui_alloc(sizeof(*view));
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
    view->width = options->width;
    view->x = options->x;
    view->y = options->y;
    view->height = options->height;
    view->scroll_x = options->scroll_x;
    view->scroll_y = options->scroll_y;
    view->hovered = view->pressed = -1;
    view->header_hover = view->header_pressed = view->sort_column = -1;
    view->reorder_source = view->reorder_target = -1;
    view->columns = options->details ? model->column_count : 0;
    view->cell_columns = view->columns ? view->columns : 1;
    view->count = count;
    view->virtual_rows = source != NULL;
    view->stored_rows = source ? 0 : count;
    view->padding =
        pixels(view, view->style.override_mask & TKUI_STYLE_PADDING ? view->style.padding : 4);
    view->radius = pixels(view,
                          view->style.override_mask & TKUI_STYLE_RADIUS ? view->style.radius
                                                                        : view->theme.radius);
    if ((size_t)view->stored_rows > SIZE_MAX / sizeof(*view->cells) / view->cell_columns ||
        (size_t)view->columns > SIZE_MAX / sizeof(*view->headers) ||
        (size_t)view->columns > SIZE_MAX / sizeof(*view->header_motion) ||
        (size_t)view->stored_rows > SIZE_MAX / sizeof(*view->rows))
    {
        tkui_sdl_list_view_destroy(view);
        return TKUI_ERROR_MEMORY;
    }
    cell_count = (size_t)view->stored_rows * view->cell_columns;
    status = tkui_sdl_app_font_open(NULL,
                                    options->theme,
                                    options->style,
                                    options->scale,
                                    options->high_contrast,
                                    options->path,
                                    options->face,
                                    &view->font);
    if (status == TKUI_OK)
    {
        status = create_cell(view, &probe, "AgЙру", &font_height);
    }
    dispose_cell(&probe);
    if (status == TKUI_OK && model->revision != revision)
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status == TKUI_OK && cell_count)
    {
        view->cells = (list_cell *)tkui_alloc(cell_count * sizeof(*view->cells));
        view->rows = (list_row *)tkui_alloc((size_t)view->stored_rows * sizeof(*view->rows));
        if (!view->cells || !view->rows)
        {
            status = TKUI_ERROR_MEMORY;
        }
    }
    if (status == TKUI_OK && view->columns)
    {
        view->headers = (list_cell *)tkui_alloc((size_t)view->columns * sizeof(*view->headers));
        view->header_motion =
            (list_row *)tkui_alloc((size_t)view->columns * sizeof(*view->header_motion));
        view->order = (int *)tkui_alloc((size_t)view->columns * sizeof(*view->order));
        view->widths = (int *)tkui_alloc((size_t)view->columns * sizeof(*view->widths));
        view->alignments =
            (tkui_text_alignment *)tkui_alloc((size_t)view->columns * sizeof(*view->alignments));
        if (!view->headers || !view->header_motion || !view->order || !view->widths ||
            !view->alignments)
        {
            status = TKUI_ERROR_MEMORY;
        }
    }
    for (column = 0; status == TKUI_OK && column < view->columns; ++column)
    {
        view->order[column] = model->columns[column].order;
        view->alignments[column] = (tkui_text_alignment)model->columns[column].alignment;
        view->widths[column] = pixels(view, model->columns[column].width);
        if (view->widths[column] < 1)
        {
            view->widths[column] = 1;
        }
        total_width = total_width > INT_MAX - view->widths[column]
                          ? INT_MAX
                          : total_width + view->widths[column];
        status =
            create_cell(view, &view->headers[column], model->columns[column].text, &font_height);
        if (status == TKUI_OK && model->revision != revision)
        {
            status = TKUI_ERROR_VALIDATION;
        }
    }
    for (row = 0; status == TKUI_OK && row < view->stored_rows; ++row)
    {
        view->rows[row - view->first_row].selected = model->rows[row].selected;
        for (column = 0; status == TKUI_OK && column < view->cell_columns; ++column)
        {
            status = create_cell(
                view,
                &view->cells[(size_t)(row - view->first_row) * view->cell_columns + column],
                tkui_core_list_model_cell(model, row, column),
                &font_height);
            if (status == TKUI_OK && model->revision != revision)
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
    }
    client.left = view->x;
    client.top = view->y;
    client.right = view->x + view->width;
    client.bottom = view->y + view->height;
    if (status == TKUI_OK)
    {
        int explicit_height = pixels(view, options->row_height);
        if (options->row_height && !explicit_height)
        {
            explicit_height = 1;
        }
        status = tkui_core_list_layout(&client,
                                       font_height,
                                       view->padding,
                                       pixels(view, view->theme.control_height),
                                       explicit_height,
                                       view->columns != 0,
                                       total_width,
                                       &view->layout);
        if (status == TKUI_OK &&
            (view->layout.row_height > 32767 || view->layout.header_height > 32767))
        {
            status = TKUI_ERROR_FORMAT;
        }
    }
    if (status == TKUI_OK && options->use_top)
    {
        int visible = (view->layout.body.bottom - view->layout.body.top) / view->layout.row_height;
        int top = options->top, maximum;
        if (visible < 1)
        {
            visible = 1;
        }
        maximum = view->count > visible ? view->count - visible : 0;
        if (options->reveal_active)
        {
            if (options->reveal_index < top)
            {
                top = options->reveal_index;
            }
            else if ((int64_t)options->reveal_index >= (int64_t)top + visible)
            {
                top = options->reveal_index - visible + 1;
            }
        }
        if (top > maximum)
        {
            top = maximum;
        }
        view->scroll_y = (int64_t)top * view->layout.row_height;
        /* Public list does not leave an empty field after shrink content or resize window. */
        maximum = view->layout.total_width - (view->layout.body.right - view->layout.body.left);
        if (maximum < 0)
        {
            maximum = 0;
        }
        if (view->scroll_x > maximum)
        {
            view->scroll_x = maximum;
        }
    }
    if (status == TKUI_OK && source)
    {
        status = read_source_rows(view, source, NULL, model, revision);
    }
    if (status == TKUI_OK)
    {
        status = prepare_viewport(view, NULL, NULL);
    }
    if (status == TKUI_OK && !view->count && options->empty_text && *options->empty_text)
    {
        int measured = 0;
        status = create_cell(view, &view->empty, options->empty_text, &measured);
        if (status == TKUI_OK)
        {
            const tkui_core_rect *body = &view->layout.body;
            status = prepare_cell(view,
                                  &view->empty,
                                  body->left,
                                  body->top,
                                  body->right - body->left,
                                  body->bottom - body->top,
                                  body,
                                  view->alignment);
            finish_cell(&view->empty, status == TKUI_OK);
        }
    }
    if (status == TKUI_OK && model->revision != revision)
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_list_view_destroy(view);
        return status;
    }
    *result = view;
    return TKUI_OK;
}

/**
 * @brief Continues two single-line or header channels from the current state.
 * @param view Borrowed snapshot, not NULL.
 * @param item Changeable channels of the element, not NULL.
 * @param hovered A non-zero value includes guidance.
 * @param pressed A non-zero value includes clicking on pointing.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1 if transition is active, otherwise 0; disabled transitions end immediately.
 */
static int tick_item(
    const tkui_sdl_list_view *view, list_row *item, int hovered, int pressed, uint32_t now)
{
    int hover = view->enabled && hovered ? 255 : 0;
    int press = hover && pressed ? 255 : 0;
    int active;
    if (!view->animate || view->high_contrast || !view->enabled)
    {
        item->hover.from = item->hover.target = hover;
        item->press.from = item->press.target = press;
        item->hover.duration = item->press.duration = 0;
        return 0;
    }
    active = tkui_motion_retarget(&item->hover, hover, TKUI_HOVER_DURATION_MS, now);
    active |= tkui_motion_retarget(&item->press, press, TKUI_PRESS_DURATION_MS, now);
    return active;
}

/**
 * @brief Redirects short transitions of visible lines and headers.
 * @param view Live snapshot, not NULL.
 * @param hovered The index of the referenced string is either -1.
 * @param pressed The index of the string pressed or -1.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return A non-zero value requires the next frame; HC/disabled/reduced motion are not animated.
 */
int tkui_sdl_list_view_tick(tkui_sdl_list_view *view, int hovered, int pressed, uint32_t now)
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
        active |= tick_item(
            view, &view->rows[row - view->first_row], row == hovered, row == pressed, now);
    }
    for (row = 0; row < view->columns; ++row)
    {
        active |= tick_item(view,
                            &view->header_motion[row],
                            row == view->header_hover,
                            row == view->header_pressed,
                            now);
    }
    return active;
}

/**
 * @brief Transfers the channels of headers and intersections of visible strings of one-dimensional models.
 * @param view New LiveSnap, not NULL.
 * @param previous The previous snapshot is either NULL; not changed or released.
 * @return Returns nothing; selection, geometry, and captions are preserved, no allocations.
 */
void tkui_sdl_list_view_copy_motion(tkui_sdl_list_view *view, const tkui_sdl_list_view *previous)
{
    int row, first, end;
    if (!previous)
    {
        return;
    }
    if (view->columns == previous->columns)
    {
        for (row = 0; row < view->columns; ++row)
        {
            view->header_motion[row] = previous->header_motion[row];
        }
    }
    if (view->count != previous->count)
    {
        return;
    }
    visible_rows(previous, &first, &end);
    if (first < view->first_row)
    {
        first = view->first_row;
    }
    if (end > view->first_row + view->stored_rows)
    {
        end = view->first_row + view->stored_rows;
    }
    for (row = first; row < end; ++row)
    {
        view->rows[row - view->first_row].hover = previous->rows[row - previous->first_row].hover;
        view->rows[row - view->first_row].press = previous->rows[row - previous->first_row].press;
    }
}

/**
 * @brief Updates the availability and system resolution of animation without allocations.
 * @param view Live snapshot or NULL.
 * @param enabled A non-zero value allows the active palette.
 * @param animate A non-zero value allows transitions outside high contrast.
 * @return Returns nothing; forbidden transitions are terminated immediately.
 */
void tkui_sdl_list_view_state(tkui_sdl_list_view *view, int enabled, int animate)
{
    if (view)
    {
        view->enabled = enabled != 0;
        view->animate = animate != 0;
        if (!view->enabled || !view->animate || view->high_contrast)
        {
            tkui_sdl_list_view_tick(view, view->hovered, view->pressed, 0);
        }
    }
}

/**
 * @brief Updates the keyboard focus without allocations and changes to check marks.
 * @param view Live snapshot or NULL.
 * @param focused A non-zero value indicates the active keyboard focus of the list.
 * @param current Index of current row; out of model loop is disabled.
 * @return Returns nothing; the next draw uses the new values.
 */
void tkui_sdl_list_view_focus(tkui_sdl_list_view *view, int focused, int current)
{
    if (view)
    {
        view->focused = focused != 0;
        view->current = current >= 0 && current < view->count ? current : -1;
    }
}

/**
 * @brief Updates the logical header targets and the sorting indicator.
 * @param view The borrowed snapshot is either NULL.
 * @param hovered The guided column is either -1.
 * @param pressed Pressed column either -1.
 * @param column Sort column either -1.
 * @param order ASCENDING/DESCENDING; other values hide the arrow.
 * @return Returns nothing; no allocations, tick continues transitions.
 */
void tkui_sdl_list_view_headers(
    tkui_sdl_list_view *view, int hovered, int pressed, int column, tkui_list_view_sort_order order)
{
    if (view)
    {
        view->header_hover = hovered;
        view->header_pressed = pressed;
        view->sort_column = column;
        view->sort_order = order;
    }
}

/**
 * @brief Updates only the live indicator, keeping the hover/pressed headers.
 * @param view The borrowed snapshot is either NULL.
 * @param column A logical column or -1.
 * @param order ASCENDING/DESCENDING; other values hide the arrow.
 * @return Returns nothing; no allocations.
 */
void tkui_sdl_list_view_sort(tkui_sdl_list_view *view, int column, tkui_list_view_sort_order order)
{
    if (view)
    {
        view->sort_column = column;
        view->sort_order = order;
    }
}

/**
 * @brief Draws the background and header arrow along the full column geometry.
 * @param view Borrowed snapshot, not NULL.
 * @param column A logical column within the snapshot.
 * @param surface Borrowed framebuffer from clip headers, not NULL.
 * @param colors The allowed current state palette, not NULL.
 * @return Returns nothing; a too small arrow is missed.
 */
static void draw_header(const tkui_sdl_list_view *view,
                        int column,
                        tkui_raster_surface *surface,
                        const tkui_menu_colors *colors)
{
    tkui_list_columns_geometry geometry = { view->columns, column_geometry, view };
    tkui_core_rect bounds;
    int64_t left;
    int width, reserve = pixels(view, 14), half = pixels(view, 4), rise = pixels(view, 2);
    tkui_core_list_column_bounds(&geometry, column, &left, &width);
    left += (int64_t)view->layout.body.left - view->scroll_x;
    if (left < INT_MIN || left + width > INT_MAX)
    {
        return;
    }
    bounds.left = (int)left;
    bounds.right = (int)(left + width);
    bounds.top = view->y + 1;
    bounds.bottom = view->layout.body.top;
    tkui_raster_box(surface, &bounds, colors->fill, colors->fill, view->radius);
    if (column == view->sort_column && half > 0 && rise > 0 && width >= reserve &&
        bounds.bottom - bounds.top >= 2 * half &&
        (view->sort_order == TKUI_LIST_VIEW_SORT_ASCENDING ||
         view->sort_order == TKUI_LIST_VIEW_SORT_DESCENDING))
    {
        tkui_raster_point points[3];
        int cx = bounds.right - reserve / 2;
        int cy = bounds.top + (bounds.bottom - bounds.top) / 2;
        int direction = view->sort_order == TKUI_LIST_VIEW_SORT_ASCENDING ? 1 : -1;
        points[0].x = cx - half;
        points[0].y = cy + direction * rise;
        points[1].x = cx;
        points[1].y = cy - direction * rise;
        points[2].x = cx + half;
        points[2].y = points[0].y;
        int thickness = pixels(view, 1);
        tkui_raster_stroke(surface, &bounds, points, thickness > 0 ? thickness : 1, colors->text);
    }
}

/**
 * @brief Draws a themed list frame and only the dirty rows, empty caption, focus glow and headers.
 * @param view Independent snapshot, not NULL.
 * @param surface Framebuffer, not NULL; viewport may be outside its boundaries.
 * @param now Monotonic time for sampling transitions.
 * @return OK or renderer/caption error; no source model read.
 */
tkui_status tkui_sdl_list_view_draw(const tkui_sdl_list_view *view,
                                    tkui_raster_surface *surface,
                                    uint32_t now)
{
    tkui_core_rect bounds;
    tkui_menu_colors colors;
    tkui_raster_surface clipped;
    int row, column, first, end;
    if (!view || !surface)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    bounds.left = view->x;
    bounds.top = view->y;
    bounds.right = view->x + view->width;
    bounds.bottom = view->y + view->height;
    colors = tkui_core_menu_colors(
        &view->theme, &view->style, view->high_contrast, 1, view->enabled, 0, 0, 0);
    if (!tkui_raster_theme_box(surface,
                               &bounds,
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
    tkui_core_list_clip(surface->clip.left,
                        surface->clip.top,
                        surface->clip.right,
                        surface->clip.bottom,
                        &view->layout.body,
                        &clipped.clip);
    /* The dirty clip range is calculated up to the palettes and captions, regardless of the number of viewport rows. */
    first = end = 0;
    if (clipped.clip.left < clipped.clip.right && clipped.clip.top < clipped.clip.bottom)
    {
        int64_t begin =
            (view->scroll_y + clipped.clip.top - view->layout.body.top) / view->layout.row_height;
        int64_t finish = (view->scroll_y + clipped.clip.bottom - view->layout.body.top +
                          view->layout.row_height - 1) /
                         view->layout.row_height;
        first = begin > view->count ? view->count : (int)begin;
        end = finish > view->count ? view->count : (int)finish;
    }
    if (view->empty.visible && clipped.clip.left < clipped.clip.right &&
        clipped.clip.top < clipped.clip.bottom)
    {
        tkui_status status = tkui_caption_view_draw(view->empty.caption, &clipped, colors.text);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    for (row = first; row < end; ++row)
    {
        int64_t top =
            view->layout.body.top + (int64_t)row * view->layout.row_height - view->scroll_y;
        if (!tkui_core_list_clip(view->layout.body.left,
                                 top,
                                 view->layout.body.right,
                                 top + view->layout.row_height,
                                 &view->layout.body,
                                 &bounds))
        {
            continue;
        }
        colors = tkui_core_menu_colors(
            &view->theme,
            &view->style,
            view->high_contrast,
            1,
            view->enabled,
            view->rows[row - view->first_row].selected,
            tkui_motion_sample(&view->rows[row - view->first_row].hover, now),
            tkui_motion_sample(&view->rows[row - view->first_row].press, now));
        bounds.top = (int)top;
        bounds.bottom = (int)(top + view->layout.row_height);
        tkui_raster_box(&clipped, &bounds, colors.fill, colors.fill, view->radius);
        if (view->enabled && view->focused && row == view->current)
        {
            int inset = tkui_raster_internal_max(1, pixels(view, 1));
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
        for (column = 0; column < view->cell_columns; ++column)
        {
            const list_cell *cell =
                &view->cells[(size_t)(row - view->first_row) * view->cell_columns + column];
            if (cell->visible && cell->bounds.left < clipped.clip.right &&
                cell->bounds.right > clipped.clip.left && cell->bounds.top < clipped.clip.bottom &&
                cell->bounds.bottom > clipped.clip.top)
            {
                tkui_status status = tkui_caption_view_draw_at(
                    cell->caption,
                    &clipped,
                    colors.text,
                    &cell->bounds,
                    view->padding,
                    view->padding,
                    view->columns ? view->alignments[column] : view->alignment);
                if (status != TKUI_OK)
                {
                    return status;
                }
            }
        }
    }
    if (view->columns)
    {
        bounds = view->layout.body;
        bounds.top = view->y + 1;
        bounds.bottom = view->layout.body.top;
        tkui_core_list_clip(surface->clip.left,
                            surface->clip.top,
                            surface->clip.right,
                            surface->clip.bottom,
                            &bounds,
                            &clipped.clip);
        /* When redrawing the body, headers do not require either a palette or text engine calls. */
        for (column = 0; column < view->columns && clipped.clip.left < clipped.clip.right &&
                         clipped.clip.top < clipped.clip.bottom;
             ++column)
        {
            colors =
                tkui_core_menu_colors(&view->theme,
                                      &view->style,
                                      view->high_contrast,
                                      1,
                                      view->enabled,
                                      0,
                                      tkui_motion_sample(&view->header_motion[column].hover, now),
                                      tkui_motion_sample(&view->header_motion[column].press, now));
            draw_header(view, column, &clipped, &colors);
            if (view->headers[column].visible)
            {
                const list_cell *cell = &view->headers[column];
                tkui_status status = tkui_caption_view_draw_at(cell->caption,
                                                               &clipped,
                                                               colors.text,
                                                               &cell->bounds,
                                                               view->padding,
                                                               view->padding,
                                                               view->alignments[column]);
                if (status != TKUI_OK)
                {
                    return status;
                }
            }
        }
    }
    if (view->enabled && view->reorder_source >= 0)
    {
        int position;
        int boundary = view->reorder_target + (view->reorder_target > view->reorder_source);
        int thickness = pixels(view, 2);
        int64_t edge = (int64_t)view->layout.body.left - view->scroll_x;
        for (position = 0; position < boundary; ++position)
        {
            edge += view->widths[view->order[position]];
        }
        /* First we cut the 64-bit border; long scroll does not overflow the raster. */
        if (thickness < 1)
        {
            thickness = 1;
        }
        if (tkui_core_list_clip(edge - thickness / 2,
                                view->y + 1,
                                edge + thickness - thickness / 2,
                                view->layout.body.top,
                                &clipped.clip,
                                &bounds))
        {
            tkui_raster_box(&clipped, &bounds, view->theme.focus, view->theme.focus, 0);
        }
    }
    return TKUI_OK;
}

/**
 * @brief Copy the physical geometry of the image without reading the source model.
 * @param view Live snapshot or NULL.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT; no allocations.
 */
tkui_status tkui_sdl_list_view_metrics(const tkui_sdl_list_view *view, tkui_list_layout *result)
{
    if (!view || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = view->layout;
    return TKUI_OK;
}

/**
 * @brief Returns the top row of the actual prepared viewport.
 * @param view Live snapshot or NULL.
 * @return Index with saturation INT_MAX, 0 on NULL; no allocations.
 */
int tkui_sdl_list_view_top(const tkui_sdl_list_view *view)
{
    int64_t top = view ? view->scroll_y / view->layout.row_height : 0;
    return top > INT_MAX ? INT_MAX : (int)top;
}

/**
 * @brief Returns the actual horizontal offset of the finished viewport.
 * @param view The borrowed snapshot is either NULL.
 * @return Physical pixels with saturation INT_MAX, 0 at NULL; no allocations.
 */
int tkui_sdl_list_view_left(const tkui_sdl_list_view *view)
{
    int64_t left = view ? view->scroll_x : 0;
    return left > INT_MAX ? INT_MAX : (int)left;
}
