/** @file test_sdl_app_grid.c @brief Geometry and atomic changes of public SDL grids. */
#include "../../src/platform/tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#endif
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief A bug counter that also works in Release. */
static int failures;

/**
 * @brief Accepts the error and outputs the check number.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return Returns nothing; increases the error counter on failure.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "SDL grid: %d\n", line);
        ++failures;
    }
}

/** @brief Tests the condition once independently of NDEBUG. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks for both factory failures, size limits, and buffer release.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; all windows created are destroyed.
 */
static void factories(tkui_app *app)
{
    int form, attempt;
    for (form = 0; form < 2; ++form)
    {
        int success = 0;
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_window *window = tkui_window_create_utf8(app, "grid factory", 240, 180);
            tkui_widget *grid;
            size_t live = tkui_test_live_allocations();
            uint64_t id = app->state.last_widget_id;
            CHECK(!tkui_grid_layout(window, 0, 2));
            CHECK(!tkui_grid_layout(window, 1024, 1024));
            CHECK(!tkui_form_layout(window, -1));
            tkui_test_fail_allocations_after(attempt);
            grid = form ? tkui_form_layout(window, 2) : tkui_grid_layout(window, 2, 2);
            tkui_test_reset_allocations();
            if (grid)
            {
                CHECK(tkui_grid_get_rows(grid) == 2 && tkui_grid_get_columns(grid) == 2);
                CHECK(grid->grid->column_tracks[1].track.size == (form ? TKUI_FILL : TKUI_AUTO));
                success = 1;
            }
            else
            {
                CHECK(app->state.last_widget_id == id && tkui_test_live_allocations() == live);
                CHECK(!tkui_window_root(window)->state.first_child);
            }
            tkui_window_destroy(window);
        }
        CHECK(success);
    }
}

/**
 * @brief Checks for track weights, explicit joins, automatic slots, and borders.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; the window and all child resources are released.
 */
static void geometry(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "grid geometry", 400, 240);
    tkui_widget *grid = tkui_grid_layout(window, 2, 2);
    tkui_widget *children[4];
    tkui_layout layout = tkui_layout_default();
    tkui_grid_track track = tkui_grid_track_default();
    int index, row, column, rows, columns;
    layout.width = layout.height = TKUI_FILL;
    layout.padding = layout.gap = 0;
    CHECK(tkui_set_layout(tkui_window_root(window), &layout) == TKUI_OK);
    CHECK(tkui_set_layout(grid, &layout) == TKUI_OK);
    track.size = TKUI_FILL;
    track.weight = 1;
    CHECK(tkui_grid_set_column(grid, 0, &track) == TKUI_OK);
    track.weight = 3;
    CHECK(tkui_grid_set_column(grid, 1, &track) == TKUI_OK);
    track.size = 60;
    track.weight = 0;
    CHECK(tkui_grid_set_row(grid, 0, &track) == TKUI_OK);
    track.size = 180;
    CHECK(tkui_grid_set_row(grid, 1, &track) == TKUI_OK);
    for (index = 0; index < 4; ++index)
    {
        children[index] = tkui_spacer(grid);
        CHECK(children[index]);
        CHECK(tkui_set_layout(children[index], &layout) == TKUI_OK);
    }
    CHECK(children[0]->state.layout_bounds.left == 0);
    CHECK(children[0]->state.layout_bounds.right == 100);
    CHECK(children[0]->state.layout_bounds.bottom == 60);
    CHECK(children[1]->state.layout_bounds.left == 100);
    CHECK(children[1]->state.layout_bounds.right == 400);
    CHECK(children[2]->state.layout_bounds.top == 60);
    CHECK(children[3]->state.layout_bounds.bottom == 240);
    CHECK(!tkui_spacer(grid));
    CHECK(tkui_menu(grid));
    CHECK(tkui_grid_set_cell(children[0], 0, 0, 2, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_grid_set_dimensions(grid, 3, 2) == TKUI_OK);
    CHECK(tkui_grid_set_cell(children[0], 0, 0, 2, 1) == TKUI_OK);
    CHECK(children[0]->state.layout_bounds.bottom == 240);
    CHECK(children[1]->grid_cell.resolved_column == 1);
    CHECK(children[2]->grid_cell.resolved_row == 1);
    CHECK(children[3]->grid_cell.resolved_row == 2);
    CHECK(tkui_grid_set_cell(children[1], 0, 0, 1, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_grid_get_cell(children[1], &row, &column, &rows, &columns) == TKUI_OK);
    CHECK(row == -1 && column == -1 && rows == 1 && columns == 1);
    CHECK(tkui_grid_set_dimensions(grid, 2, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_grid_get_rows(grid) == 3);
    CHECK(tkui_grid_clear_cell(children[0]) == TKUI_OK);
    CHECK(tkui_grid_set_dimensions(grid, 2, 2) == TKUI_OK);
    tkui_set_visible(children[0], 0);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(children[1]->grid_cell.resolved_column == 1);
    tkui_set_visible(children[0], 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    track.size = TKUI_AUTO;
    track.weight = 1;
    CHECK(tkui_grid_set_column(grid, 0, &track) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_grid_set_column(grid, 0, NULL) == TKUI_ERROR_ARGUMENT);
    window->size.display_scale = 1.25f;
    CHECK(tkui_sdl_app_layout_window(window) == TKUI_OK);
    CHECK(children[0]->state.layout_bounds.bottom == 75);
    CHECK(children[2]->state.layout_bounds.top == 75);
    tkui_window_destroy(window);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Checks the total width of the form captions, real text, dirty frame and OOM tracks.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; the frames and all window resources are released.
 */
static void form_and_rollback(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "SDL form", 400, 240);
    tkui_widget *form = tkui_form_layout(window, 2);
    tkui_widget *label = tkui_label_utf8(form, "Agj / Имя");
    tkui_widget *field = tkui_edit_line_utf8(form, "Agj / Значение");
    tkui_widget *second_label = tkui_label_utf8(form, "Длинная подпись / Label");
    tkui_widget *second_field = tkui_edit_line_utf8(form, "Текст");
    tkui_layout layout = tkui_layout_default();
    tkui_grid_track track = tkui_grid_track_default(), previous;
    tkui_raster_surface surface = { 0 };
    tkui_core_rect dirty = { 0, 0, 200, 120 };
    uint32_t *pixels = (uint32_t *)calloc(400 * 240, sizeof(*pixels));
    uint32_t *reference = (uint32_t *)calloc(400 * 240, sizeof(*reference));
    int attempt, success = 0;
    layout.gap = 6;
    CHECK(tkui_set_layout(form, &layout) == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 28;
    CHECK(tkui_set_layout(field, &layout) == TKUI_OK);
    CHECK(tkui_set_layout(second_field, &layout) == TKUI_OK);
    CHECK(tkui_form_set_row(form, 0, label, field) == TKUI_OK);
    CHECK(tkui_form_set_row(form, 1, second_label, second_field) == TKUI_OK);
    CHECK(field->state.layout_bounds.left == second_field->state.layout_bounds.left);
    CHECK(field->state.layout_bounds.left > form->state.layout_bounds.left);
    CHECK(second_field->state.layout_bounds.top >= field->state.layout_bounds.bottom + 6);
    CHECK(tkui_grid_set_dimensions(form, 2, 3) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_grid_get_column(form, 0, &previous) == TKUI_OK);
    track.size = 80;
    for (attempt = 0; attempt < 2000 && !success; ++attempt)
    {
        tkui_core_rect bounds = field->state.layout_bounds;
        tkui_sdl_grid *saved = form->grid;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_grid_set_column(form, 0, &track);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            tkui_grid_track current;
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(form->grid == saved && tkui_test_live_allocations() == live);
            CHECK(!memcmp(&bounds, &field->state.layout_bounds, sizeof(bounds)));
            CHECK(tkui_grid_get_column(form, 0, &current) == TKUI_OK);
            CHECK(!memcmp(&current, &previous, sizeof(current)));
        }
    }
    CHECK(success && field->state.layout_bounds.left == form->state.layout_bounds.left + 86);
    /* The drawing uses the existing common Label/Edit path and intersects all ancestors. */
    CHECK(pixels && reference);
    if (pixels && reference)
    {
        surface.pixels = pixels;
        surface.width = 400;
        surface.height = 240;
        surface.stride_pixels = 400;
        surface.alpha = 0xff000000;
        surface.clip.right = 400;
        surface.clip.bottom = 240;
        CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        memcpy(reference, pixels, 400 * 240 * sizeof(*pixels));
        surface.clip = dirty;
        CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK(!memcmp(reference, pixels, 400 * 240 * sizeof(*pixels)));
    }
    free(reference);
    free(pixels);
    tkui_window_destroy(window);
}
#endif

/**
 * @brief Runs SDL public network checks and monitors resource release.
 * @return Zero on success, one on failure; the application is destroyed before leak testing.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factories(app);
        geometry(app);
#ifdef TACTIK_SDL_APP_TEXT
        form_and_rollback(app);
#endif
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
