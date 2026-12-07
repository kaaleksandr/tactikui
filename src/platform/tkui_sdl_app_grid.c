/** @file tkui_sdl_app_grid.c @brief SDL grids with atomic publishing of tracks and cells. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#endif
#include <string.h>

/**
 * @brief Checks the size before multiplying and allocating memory on a 32-bit platform.
 * @param rows The number of rows requested.
 * @param columns The number of columns requested.
 * @return 1 for a valid grid up to 65536 cells, otherwise 0.
 */
int tkui_sdl_app_grid_dimensions_valid(int rows, int columns)
{
    return rows > 0 && rows <= 1024 && columns > 0 && columns <= 1024 && rows <= 65536 / columns;
}

/**
 * @brief Returns the AUTO track without minimum and extra weight.
 * @return Initial track description; no memory is allocated.
 */
tkui_grid_track tkui_grid_track_default(void)
{
    tkui_grid_track track = { TKUI_AUTO, 0, 0 };
    return track;
}

/**
 * @brief Allocates a single grid buffer with initial track descriptions.
 * @param rows The number of rows from 1 to 1024.
 * @param columns Number of columns from 1 to 1024; maximum of 65536 cells.
 * @param form A non-zero value includes the starting column of the FILL field.
 * @return The owner buffer for tkui_free or NULL on size or memory error.
 */
tkui_sdl_grid *tkui_sdl_app_grid_allocate(int rows, int columns, int form)
{
    tkui_sdl_grid *state;
    size_t bytes;
    int index;
    if (!tkui_sdl_app_grid_dimensions_valid(rows, columns) || (form && columns != 2))
    {
        return NULL;
    }
    /* The tested limits limit the buffer to about 100 KiB and on Windows x86. */
    bytes = sizeof(*state) + (size_t)(rows + columns) * sizeof(tkui_grid_axis) +
            (size_t)rows * (size_t)columns;
    state = (tkui_sdl_grid *)tkui_alloc(bytes);
    if (!state)
    {
        return NULL;
    }
    memset(state, 0, bytes);
    state->rows = rows;
    state->columns = columns;
    state->row_tracks = (tkui_grid_axis *)(state + 1);
    state->column_tracks = state->row_tracks + rows;
    state->occupied = (unsigned char *)(state->column_tracks + columns);
    for (index = 0; index < rows; ++index)
    {
        state->row_tracks[index].track = tkui_grid_track_default();
    }
    for (index = 0; index < columns; ++index)
    {
        state->column_tracks[index].track = tkui_grid_track_default();
    }
    if (form)
    {
        state->column_tracks[1].track.size = TKUI_FILL;
    }
    return state;
}

/**
 * @brief Resolves cells without memory allocations, checking for intersections and capacity.
 * @param grid Active component with grid buffer; not NULL.
 * @param extra A non-zero value requires space for another automatic child.
 * @return 1 on success, otherwise 0; only changes the time map and allowed positions.
 */
int tkui_sdl_app_grid_resolve(tkui_widget *grid, int extra)
{
    tkui_sdl_grid *state = grid->grid;
    tkui_widget *child;
    int cursor = 0, cells = state->rows * state->columns;
    memset(state->occupied, 0, (size_t)cells);
    for (child = grid->state.first_child; child; child = child->state.next)
    {
        int row, column;
        child->grid_cell.resolved_row = child->grid_cell.resolved_column = -1;
        if (child->state.kind == TKUI_MENU_FLYOUT || !child->grid_cell.explicit_cell)
        {
            continue;
        }
        if (child->grid_cell.row < 0 || child->grid_cell.column < 0 ||
            child->grid_cell.row_span <= 0 || child->grid_cell.column_span <= 0 ||
            child->grid_cell.row_span > state->rows ||
            child->grid_cell.column_span > state->columns ||
            child->grid_cell.row > state->rows - child->grid_cell.row_span ||
            child->grid_cell.column > state->columns - child->grid_cell.column_span)
        {
            return 0;
        }
        for (row = child->grid_cell.row; row < child->grid_cell.row + child->grid_cell.row_span;
             ++row)
        {
            for (column = child->grid_cell.column;
                 column < child->grid_cell.column + child->grid_cell.column_span;
                 ++column)
            {
                int cell = row * state->columns + column;
                if (state->occupied[cell])
                {
                    return 0;
                }
                state->occupied[cell] = 1;
            }
        }
        child->grid_cell.resolved_row = child->grid_cell.row;
        child->grid_cell.resolved_column = child->grid_cell.column;
    }
    for (child = grid->state.first_child; child; child = child->state.next)
    {
        if (child->state.kind == TKUI_MENU_FLYOUT || child->grid_cell.explicit_cell)
        {
            continue;
        }
        while (cursor < cells && state->occupied[cursor])
        {
            ++cursor;
        }
        if (cursor == cells)
        {
            return 0;
        }
        state->occupied[cursor] = 1;
        child->grid_cell.resolved_row = cursor / state->columns;
        child->grid_cell.resolved_column = cursor % state->columns;
        ++cursor;
    }
    if (extra)
    {
        while (cursor < cells && state->occupied[cursor])
        {
            ++cursor;
        }
        return cursor < cells;
    }
    return 1;
}

/** @brief Replaces the assignment of one child; the node is borrowed until the transaction is complete. */
typedef struct grid_assignment
{
    tkui_widget *node;
    tkui_sdl_grid_cell cell;
} grid_assignment;

/**
 * @brief Checks the flow, lifetime, and grid membership.
 * @param node Borrowed handle or NULL.
 * @param child A non-zero value checks the immediate child of the grid.
 * @return OK or error; the menu does not occupy a cell and does not have an explicit assignment.
 */
static tkui_status grid_check(const tkui_widget *node, int child)
{
    const tkui_widget *grid;
    /* NULL is rejected until the external handle check is called and its owner is read. */
    if (!node)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    grid = child ? node->state.parent : node;
    if (!grid || !grid->grid || (child && node->state.kind == TKUI_MENU_FLYOUT))
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    return TKUI_OK;
}

/**
 * @brief Copy the track descriptions to an independent buffer without saving the temporary geometry.
 * @param grid A live grid with resources, not NULL.
 * @param rows New number of rows tested.
 * @param columns New number of columns tested.
 * @return The dominant candidate for tkui_free or NULL when memory is out.
 */
static tkui_sdl_grid *grid_clone(const tkui_widget *grid, int rows, int columns)
{
    tkui_sdl_grid *result =
        tkui_sdl_app_grid_allocate(rows, columns, grid->state.kind == TKUI_FORM_LAYOUT);
    int index;
    if (!result)
    {
        return NULL;
    }
    for (index = 0; index < rows && index < grid->grid->rows; ++index)
    {
        result->row_tracks[index].track = grid->grid->row_tracks[index].track;
    }
    for (index = 0; index < columns && index < grid->grid->columns; ++index)
    {
        result->column_tracks[index].track = grid->grid->column_tracks[index].track;
    }
    return result;
}

/**
 * @brief Publishes the grid and up to two assignments only with the new tree snapshot.
 * @param grid Live validated UI thread grid, not NULL.
 * @param candidate The own buffer to pass; NULL means memory error.
 * @param changes Borrowing assignments either NULL at count=0.
 * @param count Number of appointments 0..2.
 * @return OK or error; previous tracks, assignments and drawing are saved on failure.
 */
static tkui_status grid_commit(tkui_widget *grid,
                               tkui_sdl_grid *candidate,
                               const grid_assignment *changes,
                               int count)
{
    tkui_app *app = grid->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, grid);
    tkui_sdl_grid *previous = grid->grid;
    tkui_sdl_grid_cell saved[2];
    tkui_sdl_app_sdk_guard guard;
    tkui_status status = TKUI_OK;
    int index;
    if (!candidate)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    for (index = 0; index < count; ++index)
    {
        saved[index] = changes[index].node->grid_cell;
        changes[index].node->grid_cell = changes[index].cell;
    }
    grid->grid = candidate;
    if (!tkui_sdl_app_grid_resolve(grid, 0))
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    else if (window->state.update_depth)
    {
        window->state.layout_pending = 1;
    }
    else
    {
#ifdef TACTIK_SDL_APP_TEXT
        status = tkui_sdl_app_text_relayout_atomic(window);
#else
        status = tkui_sdl_app_layout_window(window);
#endif
    }
    if (grid->state.dead)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    if (status != TKUI_OK)
    {
        grid->grid = previous;
        for (index = 0; index < count; ++index)
        {
            changes[index].node->grid_cell = saved[index];
        }
        /* Restoring allowed slots does not allocate memory even after OOM. */
        tkui_sdl_app_grid_resolve(grid, 0);
        tkui_free(candidate);
    }
    else
    {
        tkui_free(previous);
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Atomically resizes the grid while keeping the overall track descriptions.
 * @param grid A live grid or UI thread form, not NULL.
 * @param rows Number of lines 1..1024.
 * @param columns Number of columns 1..1024; form requires 2, up to 65536 cells.
 * @return OK or error; incompatible assignments do not change the previous grid.
 */
tkui_status tkui_grid_set_dimensions(tkui_widget *grid, int rows, int columns)
{
    tkui_status status = grid_check(grid, 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_sdl_app_grid_dimensions_valid(rows, columns) ||
        (grid->state.kind == TKUI_FORM_LAYOUT && columns != 2))
    {
        return tkui_sdl_app_remember(grid->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (grid->grid->rows == rows && grid->grid->columns == columns)
    {
        return tkui_sdl_app_remember(grid->state.app, TKUI_OK);
    }
    return grid_commit(grid, grid_clone(grid, rows, columns), NULL, 0);
}

/**
 * @brief Returns the number of grid rows without reading the other thread.
 * @param grid Borrowed grid or NULL.
 * @return Number of rows 1..1024 or 0 in case of error.
 */
int tkui_grid_get_rows(const tkui_widget *grid)
{
    return grid_check(grid, 0) == TKUI_OK ? grid->grid->rows : 0;
}

/**
 * @brief Returns the number of columns in the grid without reading the other thread.
 * @param grid Borrowed grid or NULL.
 * @return Number of columns 1..1024 or 0 in case of error.
 */
int tkui_grid_get_columns(const tkui_widget *grid)
{
    return grid_check(grid, 0) == TKUI_OK ? grid->grid->columns : 0;
}

/**
 * @brief Checks the index and reads or atomically replaces the track.
 * @param grid Live UI thread grid or NULL.
 * @param index Track index from zero.
 * @param input Borrowed description for replacement or NULL for reading.
 * @param output Required output if input=NULL; saved on error.
 * @param horizontal A non-zero value selects a column, a zero value selects a row.
 * @return OK or argument/memory/snapshot error; descriptions are copied.
 */
static tkui_status grid_track(tkui_widget *grid,
                              int index,
                              const tkui_grid_track *input,
                              tkui_grid_track *output,
                              int horizontal)
{
    tkui_sdl_grid *candidate;
    tkui_status status = grid_check(grid, 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < 0 || index >= (horizontal ? grid->grid->columns : grid->grid->rows) ||
        (!input && !output) ||
        (input && (input->size < TKUI_FILL || input->size > 16000 || input->min_size < 0 ||
                   input->min_size > 16000 || input->weight < 0 || input->weight > 1024 ||
                   (input->size != TKUI_FILL && input->weight))))
    {
        return tkui_sdl_app_remember(grid->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (!input)
    {
        *output = (horizontal ? grid->grid->column_tracks : grid->grid->row_tracks)[index].track;
        return tkui_sdl_app_remember(grid->state.app, TKUI_OK);
    }
    candidate = grid_clone(grid, grid->grid->rows, grid->grid->columns);
    if (candidate)
    {
        (horizontal ? candidate->column_tracks : candidate->row_tracks)[index].track = *input;
    }
    return grid_commit(grid, candidate, NULL, 0);
}

/**
 * @brief Replaces the string description with the new tree location.
 * @param grid Live UI thread grid, not NULL.
 * @param row The string index from zero.
 * @param track The copyable description in DIP, not NULL; weight only in FILL.
 * @return OK or error; the previous track is saved on failure.
 */
tkui_status tkui_grid_set_row(tkui_widget *grid, int row, const tkui_grid_track *track)
{
    return grid_track(grid, row, track, NULL, 0);
}

/**
 * @brief Replaces the column description with the new tree location.
 * @param grid Live UI thread grid, not NULL.
 * @param column Column index from zero.
 * @param track The copyable description in DIP, not NULL; weight only in FILL.
 * @return OK or error; the previous track is saved on failure.
 */
tkui_status tkui_grid_set_column(tkui_widget *grid, int column, const tkui_grid_track *track)
{
    return grid_track(grid, column, track, NULL, 1);
}

/**
 * @brief Copy the grid string description.
 * @param grid Live UI thread grid or NULL.
 * @param row The string index from zero.
 * @param track Mandatory exit, saved in case of error.
 * @return OK or argument/stream error; no memory allocated.
 */
tkui_status tkui_grid_get_row(const tkui_widget *grid, int row, tkui_grid_track *track)
{
    return grid_track((tkui_widget *)grid, row, NULL, track, 0);
}

/**
 * @brief Copy the description of the grid column.
 * @param grid Live UI thread grid or NULL.
 * @param column Column index from zero.
 * @param track Mandatory exit, saved in case of error.
 * @return OK or argument/stream error; no memory allocated.
 */
tkui_status tkui_grid_get_column(const tkui_widget *grid, int column, tkui_grid_track *track)
{
    return grid_track((tkui_widget *)grid, column, NULL, track, 1);
}

/**
 * @brief Atomarly assigns an explicit cell to the immediate child of the grid.
 * @param child A live immediate child of the UI thread grid, not NULL.
 * @param row The first row index from zero.
 * @param column The index of the first column from zero.
 * @param row_span A positive number of rows within the grid.
 * @param column_span A positive number of columns within the grid.
 * @return OK or error; intersections, memory shortage and snapshot error cancel the assignment.
 */
tkui_status tkui_grid_set_cell(
    tkui_widget *child, int row, int column, int row_span, int column_span)
{
    grid_assignment change = { child, { 1, row, column, row_span, column_span, -1, -1 } };
    tkui_widget *grid;
    tkui_status status = grid_check(child, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
    grid = child->state.parent;
    return grid_commit(grid, grid_clone(grid, grid->grid->rows, grid->grid->columns), &change, 1);
}

/**
 * @brief Returns the child to the automatic grid filling order.
 * @param child A live immediate child of the UI thread grid, not NULL.
 * @return OK or error; previous assignment is retained on failure.
 */
tkui_status tkui_grid_clear_cell(tkui_widget *child)
{
    grid_assignment change = { child, { 0, 0, 0, 1, 1, -1, -1 } };
    tkui_widget *grid;
    tkui_status status = grid_check(child, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!child->grid_cell.explicit_cell)
    {
        return tkui_sdl_app_remember(child->state.app, TKUI_OK);
    }
    grid = child->state.parent;
    return grid_commit(grid, grid_clone(grid, grid->grid->rows, grid->grid->columns), &change, 1);
}

/**
 * @brief Returns the explicit child assignment without changing the automatic slots.
 * @param child A live immediate child of the UI thread grid, not NULL.
 * @param row Mandatory string output; -1 for automatic cell.
 * @param column Mandatory column output; -1 for automatic cell.
 * @param row_span Mandatory row number output; 1 for automatic cell.
 * @param column_span Required output of number of columns; 1 for automatic cell.
 * @return OK or error; if failed, all outputs are saved.
 */
tkui_status tkui_grid_get_cell(
    const tkui_widget *child, int *row, int *column, int *row_span, int *column_span)
{
    tkui_status status = grid_check(child, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!row || !column || !row_span || !column_span)
    {
        return tkui_sdl_app_remember(child->state.app, TKUI_ERROR_ARGUMENT);
    }
    *row = child->grid_cell.explicit_cell ? child->grid_cell.row : -1;
    *column = child->grid_cell.explicit_cell ? child->grid_cell.column : -1;
    *row_span = child->grid_cell.explicit_cell ? child->grid_cell.row_span : 1;
    *column_span = child->grid_cell.explicit_cell ? child->grid_cell.column_span : 1;
    return tkui_sdl_app_remember(child->state.app, TKUI_OK);
}

/**
 * @brief Simultaneously links the caption and field to the form string.
 * @param form Live FormLayout UI thread, not NULL.
 * @param row The string index from zero.
 * @param label A live caption, the direct child of form, is not NULL.
 * @param field A live field, the immediate child of form, not NULL, is different from label.
 * @return OK or error; both the assignment and the drawing are saved on failure.
 */
tkui_status tkui_form_set_row(tkui_widget *form, int row, tkui_widget *label, tkui_widget *field)
{
    grid_assignment changes[2] = { { label, { 1, row, 0, 1, 1, -1, -1 } },
                                   { field, { 1, row, 1, 1, 1, -1, -1 } } };
    tkui_status status = grid_check(form, 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (form->state.kind != TKUI_FORM_LAYOUT || label == field || grid_check(label, 1) != TKUI_OK ||
        grid_check(field, 1) != TKUI_OK || label->state.parent != form ||
        field->state.parent != form)
    {
        return tkui_sdl_app_remember(form->state.app, TKUI_ERROR_ARGUMENT);
    }
    return grid_commit(form, grid_clone(form, form->grid->rows, 2), changes, 2);
}
