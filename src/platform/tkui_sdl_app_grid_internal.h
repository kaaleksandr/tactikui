/** @file tkui_sdl_app_grid_internal.h @brief SDL grid resources without OS window types. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_GRID_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_GRID_INTERNAL_H
#include <tactik/core/tkui_layout.h>

/** @brief Owner of the buffer of tracks and temporary map of occupation, released by tkui_free. */
typedef struct tkui_sdl_grid
{
    int rows, columns;
    tkui_grid_axis *row_tracks, *column_tracks;
    unsigned char *occupied;
} tkui_sdl_grid;

/** @brief A visible cell or automatic slot; the allowed coordinates belong to the layout. */
typedef struct tkui_sdl_grid_cell
{
    int explicit_cell, row, column, row_span, column_span;
    int resolved_row, resolved_column;
} tkui_sdl_grid_cell;

/**
 * @brief Checks the size before allocating the buffer and multiplying by x86.
 * @param rows Number of lines 1..1024.
 * @param columns Number of columns 1..1024; total not more than 65536 cells.
 * @return 1 for permissible sizes, otherwise 0.
 */
int tkui_sdl_app_grid_dimensions_valid(int rows, int columns);

/**
 * @brief Selects the AUTO tracks and the map; the second column of the form gets FILL.
 * @param rows Number of checked lines 1..1024.
 * @param columns Number of columns checked, 2 for form.
 * @param form A non-zero value includes the form settings.
 * @return The owner buffer for tkui_free or NULL on size/memory error.
 */
tkui_sdl_grid *tkui_sdl_app_grid_allocate(int rows, int columns, int form);

struct tkui_widget;
/**
 * @brief Allows explicit and automatic slots without user calls and allocations.
 * @param grid A live grid with its own buffer, not NULL.
 * @param extra A non-zero value additionally requires space for a new child.
 * @return 1 on success, otherwise 0; only changes the map and the calculated children.
 */
int tkui_sdl_app_grid_resolve(struct tkui_widget *grid, int extra);
#endif
