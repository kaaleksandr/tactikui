/** @file test_sdl_app_list.c @brief Public factories, layout and SDL list transactions. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_list_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL list: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks all factory failures and subsequent release of windows.
 * @param app A non-null, live application on its UI thread.
 * @return Nothing is returned; failure does not waste ID and does not publish node.
 */
static void factory(tkui_app *app)
{
    int kind, attempt;
    for (kind = 0; kind < 2; ++kind)
    {
        int success = 0;
        for (attempt = 0; attempt < 256 && !success; ++attempt)
        {
            tkui_window *window = tkui_window_create_utf8(app, "list factory", 240, 180);
            tkui_widget *node;
            tkui_widget_id id = app->state.last_widget_id;
            size_t live = tkui_test_live_allocations();
            CHECK(window);
            tkui_test_fail_allocations_after(attempt);
            node = kind ? tkui_list_box(window) : tkui_list_view(window);
            tkui_test_reset_allocations();
            if (node)
            {
                CHECK(node->list && node->list->view && !node->list->pending);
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
 * @brief Checks the mixed window, real CPU composition, and style change rollback.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; rows, columns, and mode are specified by the public API.
 */
static void lifecycle(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "SDL lists", 480, 400);
    tkui_widget *label = tkui_label_utf8(window, "Neighbor Agy");
    tkui_widget *list = tkui_list_view(window), *box = tkui_list_box(window);
    tkui_style style = { 0 };
    tkui_raster_surface surface = { 0 };
    uint32_t *pixels = (uint32_t *)calloc(480 * 400, sizeof(*pixels));
    int attempt, success = 0;
    CHECK(label && list && box && pixels);
    if (list && box && pixels)
    {
        CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
        CHECK(tkui_list_view_add_column_utf8(list, "Header", 160, TKUI_TEXT_LEFT) == TKUI_OK);
        CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
        CHECK(tkui_list_box_add_item(box, L"Жук", NULL) == TKUI_OK);
        CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
        surface.pixels = pixels;
        surface.width = 480;
        surface.height = 400;
        surface.stride_pixels = 480;
        surface.clip.right = 480;
        surface.clip.bottom = 400;
        surface.alpha = 0xff000000u;
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
        style.font_size = 24;
        style.padding = 15;
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_sdl_list_view *previous = list->list->view;
            tkui_sdl_list_view *neighbor = box->list->view;
            tkui_core_rect bounds = list->state.layout_bounds;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_set_style(list, &style);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(list->list->view == previous && box->list->view == neighbor);
                CHECK(list->state.layout_bounds.top == bounds.top &&
                      list->state.layout_bounds.bottom == bounds.bottom);
                CHECK(!list->list->pending && !box->list->pending);
                CHECK(tkui_test_live_allocations() == live);
                CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
            }
        }
        CHECK(success);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        /* Accessibility is applied to the drawing immediately, even when the text cannot be rearranged. */
        tkui_set_enabled(list, 0);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        tkui_test_reset_allocations();
        tkui_set_enabled(list, 1);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
        CHECK(tkui_sdl_canvas_render(window->canvas,
                                     app->state.effective_theme.background,
                                     tkui_sdl_app_text_draw,
                                     window) == TKUI_SDL_OK);
        tkui_set_visible(list, 0);
        tkui_set_visible(list, 1);
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
    }
    free(pixels);
    tkui_window_destroy(window);
}

/**
 * @brief Considers CHANGE only after publishing a successful insertion.
 * @param event The borrowed event at the time of callback, not NULL.
 * @param context Borrowed int counter, live until window is removed.
 * @return Returns nothing; other events are ignored.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        ++*(int *)context;
    }
}

/**
 * @brief Checks public strings, classic conversion, and undoes all insert/replace failures.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; data remains borrowed, failed operations without CHANGE.
 */
static void items(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "list items", 360, 240);
    tkui_widget *list = tkui_list_box(window);
    int data = 42, events = 0, operation, attempt;
    char buffer[64];
    wchar_t wide[64];
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_box_add_item(list, L"Жук", &data) == TKUI_OK);
    CHECK(tkui_list_box_count(list) == 1 && tkui_list_box_get_item_data(list, 0) == &data);
    CHECK(tkui_list_box_get_item_text_utf8(list, 0, buffer, sizeof(buffer)) == strlen("Жук") + 1);
    CHECK(!strcmp(buffer, "Жук"));
    CHECK(tkui_list_box_get_item_text(list, 0, wide, 64) == 4 && !wcscmp(wide, L"Жук"));
    buffer[0] = 'x';
    CHECK(tkui_list_box_get_item_text_utf8(list, 0, buffer, 1) == strlen("Жук") + 1);
    CHECK(buffer[0] == 'x');
    CHECK(tkui_list_box_add_item_utf8(list, "\xc0\xaf", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_box_set_item_text_utf8(list, 3, "bad") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_item_text_utf8(list, 0, 1, "bad") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    list->state.list.current = list->state.list.anchor = 0;
    list->list->model.rows[0].selected = 1;
    for (operation = 0; operation < 2; ++operation)
    {
        int success = 0, previous_events = events;
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_list_model previous = list->list->model;
            tkui_sdl_list_view *view = list->list->view;
            int current = list->state.list.current;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = operation == 0 ? tkui_list_box_insert_item_utf8(list, 0, "First", NULL)
                                    : tkui_list_box_set_item_text(list, 1, L"Changed Жук");
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(events == previous_events);
                CHECK(list->list->model.rows == previous.rows &&
                      list->list->model.revision == previous.revision &&
                      list->list->model.count == previous.count);
                CHECK(list->list->view == view && list->state.list.current == current);
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success);
        CHECK(events == previous_events + (operation == 0 ? 1 : 0));
    }
    CHECK(tkui_list_box_count(list) == 2 && list->state.list.current == 1);
    CHECK(tkui_list_box_get_item_data(list, 1) == &data);
    CHECK(tkui_list_box_get_item_text_utf8(list, 1, buffer, sizeof(buffer)) > 0);
    CHECK(!strcmp(buffer, "Changed Жук"));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_list_box_set_item_data(list, 1, NULL) == TKUI_OK);
    CHECK(!tkui_list_box_get_item_data(list, 1));
    tkui_test_reset_allocations();
    CHECK(events == 1);
    tkui_window_destroy(window);
}

/**
 * @brief Checks removal policies, remove/clear atomic failures, and column integrity.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; CHANGE only returns after a confirmed change of choice.
 */
static void removal(tkui_app *app)
{
    int policy;
    for (policy = TKUI_SELECTION_AFTER_REMOVE_DEFAULT; policy <= TKUI_SELECTION_AFTER_REMOVE_NEXT;
         ++policy)
    {
        tkui_window *window = tkui_window_create_utf8(app, "remove rows", 360, 240);
        tkui_widget *list = tkui_list_view(window);
        int row, operation, events = 0;
        CHECK(list);
        if (!list)
        {
            tkui_window_destroy(window);
            continue;
        }
        CHECK(tkui_get_selection_after_remove(list) == TKUI_SELECTION_AFTER_REMOVE_DEFAULT);
        CHECK(tkui_set_selection_after_remove(list, (tkui_selection_after_remove)policy) ==
              TKUI_OK);
        CHECK(tkui_set_selection_after_remove(list, (tkui_selection_after_remove)99) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(tkui_get_selection_after_remove(list) == (tkui_selection_after_remove)policy);
        CHECK(tkui_list_view_add_column_utf8(list, "Keep", 100, TKUI_TEXT_LEFT) == TKUI_OK);
        for (row = 0; row < 3; ++row)
        {
            CHECK(tkui_list_view_add_item_utf8(list, "row", NULL) == TKUI_OK);
        }
        list->state.list.current = list->state.list.anchor = 1;
        list->list->model.rows[1].selected = 1;
        CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
        CHECK(tkui_list_view_remove_item(list, -1) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_remove_item(list, 3) == TKUI_ERROR_ARGUMENT);
        for (operation = 0; operation < 2; ++operation)
        {
            int attempt, success = 0, previous_events = events;
            if (operation)
            {
                /* CLEAR should also report unchecks without the current row. */
                list->list->model.rows[0].selected = 1;
            }
            for (attempt = 0; attempt < 512 && !success; ++attempt)
            {
                tkui_list_model previous = list->list->model;
                tkui_sdl_list_view *view = list->list->view;
                int current = list->state.list.current;
                size_t live = tkui_test_live_allocations();
                tkui_status status;
                tkui_test_fail_allocations_after(attempt);
                status = operation ? tkui_list_box_clear(list) : tkui_list_box_remove_item(list, 1);
                tkui_test_reset_allocations();
                if (status == TKUI_OK)
                {
                    success = 1;
                }
                else
                {
                    CHECK(events == previous_events && list->list->view == view);
                    CHECK(list->list->model.rows == previous.rows &&
                          list->list->model.revision == previous.revision &&
                          list->list->model.count == previous.count);
                    CHECK(list->state.list.current == current &&
                          tkui_test_live_allocations() == live);
                }
            }
            CHECK(success && events == previous_events + 1);
            CHECK(list->list->model.column_count == 1);
            if (!operation)
            {
                CHECK(tkui_list_view_count(list) == 2);
                CHECK(list->state.list.current ==
                      (policy == TKUI_SELECTION_AFTER_REMOVE_NEXT ? 1 : -1));
                CHECK(list->list->model.rows[1].selected ==
                      (policy == TKUI_SELECTION_AFTER_REMOVE_NEXT));
            }
            else
            {
                CHECK(!tkui_list_view_count(list) && list->state.list.current == -1 &&
                      list->state.list.anchor == -1 && !list->state.list.top);
                CHECK(list->state.list.sort_column == -1 &&
                      list->state.list.sort_order == TKUI_LIST_VIEW_SORT_NONE);
            }
        }
        CHECK(tkui_list_view_clear(list) == TKUI_OK && events == 2);
        tkui_window_destroy(window);
    }
}

/**
 * @brief Checks headers, widths, alignment, and mode on each memory failure.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; rows, selection, and sorting are preserved, CHANGE is not delivered.
 */
static void columns(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "columns", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    int events = 0, operation;
    char text[64];
    wchar_t wide[64];
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_item_utf8(list, "Row", NULL) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "First", 100, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    list->state.list.current = list->state.list.anchor = 0;
    list->state.list.sort_column = 0;
    list->state.list.sort_order = TKUI_LIST_VIEW_SORT_ASCENDING;
    list->list->model.rows[0].selected = 1;
    CHECK(tkui_list_view_add_column_utf8(list, "bad", 0, TKUI_TEXT_LEFT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_add_column_utf8(list, "\xc0\xaf", 80, TKUI_TEXT_LEFT) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_column_text(list, -1, L"bad") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_column_text_utf8(list, 1, "bad") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_view(list, (tkui_list_view_mode)99) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_column_width(list, -1, 80) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_column_width(list, 0, 16001) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_column_width(list, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_column_alignment(list, 0, (tkui_text_align)99) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_get_column_width(list, -1) == 0);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_get_column_alignment(list, -1) == TKUI_TEXT_LEFT);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    for (operation = 0; operation < 6; ++operation)
    {
        int attempt, success = 0;
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_list_model previous = list->list->model;
            tkui_sdl_list_view *view = list->list->view;
            tkui_list_view_mode mode = list->state.list.view;
            tkui_core_list_column previous_column = previous.columns[0];
            tkui_list_layout geometry;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            /* The unfinished pointer target is dropped only after the snapshot is published. */
            list->state.list.hover = list->state.list.pressed = 0;
            list->state.list.pressed_header = 0;
            CHECK(tkui_sdl_list_view_metrics(view, &geometry) == TKUI_OK);
            tkui_test_fail_allocations_after(attempt);
            if (operation == 0)
            {
                status = tkui_list_view_add_column(list, L"Жук", 80, TKUI_TEXT_RIGHT);
            }
            else if (operation == 1)
            {
                status = tkui_list_view_set_column_text_utf8(list, 0, "Changed Agy");
            }
            else if (operation == 2)
            {
                status = tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS);
            }
            else if (operation == 3)
            {
                status = tkui_list_view_set_column_width(list, 0, 140);
            }
            else if (operation == 4)
            {
                status = tkui_list_view_set_column_alignment(list, 0, TKUI_TEXT_CENTER);
            }
            else
            {
                const int order[] = { 1, 0 };
                status = tkui_list_view_set_column_order(list, order, 2);
            }
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                CHECK(list->state.list.hover == -1 && list->state.list.pressed == -1 &&
                      list->state.list.pressed_header == -1);
            }
            else
            {
                tkui_list_layout retained;
                CHECK(list->list->model.columns == previous.columns &&
                      list->list->model.rows == previous.rows &&
                      list->list->model.column_count == previous.column_count &&
                      list->list->model.revision == previous.revision);
                CHECK(list->list->view == view && list->state.list.view == mode);
                CHECK(list->list->model.columns[0].width == previous_column.width &&
                      list->list->model.columns[0].alignment == previous_column.alignment);
                CHECK(list->state.list.hover == 0 && list->state.list.pressed == 0 &&
                      list->state.list.pressed_header == 0);
                CHECK(tkui_sdl_list_view_metrics(list->list->view, &retained) == TKUI_OK);
                CHECK(retained.total_width == geometry.total_width &&
                      retained.header_height == geometry.header_height);
                CHECK(tkui_test_live_allocations() == live);
            }
            CHECK(!events && list->state.list.current == 0 && list->list->model.rows[0].selected);
            CHECK(list->state.list.sort_column == 0 &&
                  list->state.list.sort_order == TKUI_LIST_VIEW_SORT_ASCENDING);
        }
        CHECK(success);
    }
    CHECK(tkui_list_view_column_count(list) == 2);
    {
        int order[] = { -7, -7 }, invalid[] = { 0, 0 };
        tkui_list_layout layout;
        tkui_sdl_list_hit hit;
        CHECK(tkui_list_view_get_column_order(list, order, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(order[0] == -7 && order[1] == -7);
        CHECK(tkui_list_view_set_column_order(list, invalid, 2) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_set_column_order(list, NULL, 2) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_get_column_order(list, order, 2) == TKUI_OK);
        CHECK(order[0] == 1 && order[1] == 0);
        CHECK(tkui_list_view_get_column_at(list, 0) == 1);
        CHECK(tkui_list_view_get_column_position(list, 0) == 1);
        CHECK(tkui_list_view_get_column_at(list, -1) == -1);
        CHECK(tkui_list_view_get_column_position(list, 2) == -1);
        CHECK(tkui_sdl_list_view_metrics(list->list->view, &layout) == TKUI_OK);
        CHECK(tkui_sdl_list_view_hit(
            list->list->view, layout.body.left + 1, layout.body.top - 1, &hit));
        CHECK(hit.header && hit.column == 1);
    }
    CHECK(tkui_list_view_get_view(list) == TKUI_LIST_VIEW_DETAILS);
    CHECK(tkui_list_view_get_column_width(list, 0) == 140);
    CHECK(tkui_list_view_get_column_alignment(list, 0) == TKUI_TEXT_CENTER);
    CHECK(tkui_list_view_get_column_width(list, 1) == 80);
    CHECK(tkui_list_view_get_column_alignment(list, 1) == TKUI_TEXT_RIGHT);
    {
        tkui_list_layout geometry;
        /* The public width should be in the same snapshot as the window. */
        CHECK(tkui_sdl_list_view_metrics(list->list->view, &geometry) == TKUI_OK);
        CHECK(geometry.total_width == (int)(140 * window->size.display_scale + 0.5f) +
                                          (int)(80 * window->size.display_scale + 0.5f));
        CHECK(geometry.header_height > 0);
    }
    CHECK(tkui_list_view_get_column_text_utf8(list, 0, text, sizeof(text)) == 12);
    CHECK(!strcmp(text, "Changed Agy"));
    CHECK(tkui_list_view_get_column_text(list, 1, wide, 64) == 4 && !wcscmp(wide, L"Жук"));
    text[0] = 'x';
    CHECK(tkui_list_view_get_column_text_utf8(list, 1, text, 1) == strlen("Жук") + 1);
    CHECK(text[0] == 'x');
    CHECK(tkui_list_view_set_item_text_utf8(list, 0, 1, "Cell") == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_LIST) == TKUI_OK);
    CHECK(tkui_list_view_column_count(list) == 2 && !events);
    CHECK(tkui_list_view_get_item_text_utf8(list, 0, 1, text, sizeof(text)) == 5);
    CHECK(!strcmp(text, "Cell"));
    /* The header alias remains alive until the copying and publishing of the candidate is complete. */
    CHECK(tkui_list_view_set_column_text_utf8(list, 0, list->list->model.columns[0].text) ==
          TKUI_OK);
    CHECK(tkui_list_view_set_column_text(list, 1, L"Заголовок Agy") == TKUI_OK);
    CHECK(tkui_list_view_get_column_text(list, 1, wide, 64) == 14);
    CHECK(!wcscmp(wide, L"Заголовок Agy"));
    {
        int attempt, success = 0;
        list->state.list.focus_column = 1;
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_list_model previous = list->list->model;
            tkui_sdl_list_view *view = list->list->view;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_clear_columns(list);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(list->list->model.columns == previous.columns &&
                      list->list->model.rows == previous.rows &&
                      list->list->model.revision == previous.revision);
                CHECK(list->list->view == view && tkui_test_live_allocations() == live);
                CHECK(list->state.list.focus_column == 1 && list->state.list.sort_column == 0);
            }
        }
        CHECK(success && !tkui_list_view_column_count(list));
        CHECK(tkui_list_view_count(list) == 1 && list->state.list.current == 0);
        CHECK(list->list->model.rows[0].selected && list->list->model.rows[0].cell_count == 1);
        CHECK(!strcmp(list->list->model.rows[0].cells[0], "Row") && !events);
        CHECK(!list->state.list.focus_column && list->state.list.sort_column == -1);
        CHECK(tkui_list_view_get_column_order(list, NULL, 0) == TKUI_OK);
        CHECK(tkui_list_view_set_column_order(list, NULL, 0) == TKUI_OK);
    }
    tkui_window_destroy(window);
}

/**
 * @brief Checks autosize on full caption, modes, fractional DPI and every memory failure.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the width is only published with the new snapshot.
 */
static void autosize(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "autosize", 500, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_style style = { 0 };
    int widths[3], mode, events = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    /* The fractional scale checks the rounding of the width back to the DIP. */
    window->size.display_scale = 1.25f;
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
    style.padding = 11;
    style.font_size = 24;
    CHECK(tkui_set_style(list, &style) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Agy", 20, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Agy Agy Agy Agy Agy Agy", NULL) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_list_view_autosize_column(list, -1, TKUI_LIST_VIEW_AUTOSIZE_HEADER) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_autosize_column(list, 0, (tkui_list_view_column_autosize)99) ==
          TKUI_ERROR_ARGUMENT);
    for (mode = 0; mode < 3; ++mode)
    {
        int attempt, success = 0;
        CHECK(tkui_list_view_set_column_width(list, 0, 20) == TKUI_OK);
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_list_model previous = list->list->model;
            tkui_sdl_list_view *view = list->list->view;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_autosize_column(list, 0, (tkui_list_view_column_autosize)mode);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(tkui_list_view_get_column_width(list, 0) == 20);
                CHECK(list->list->model.rows == previous.rows &&
                      list->list->model.columns == previous.columns &&
                      list->list->model.revision == previous.revision);
                CHECK(list->list->view == view && tkui_test_live_allocations() == live);
            }
        }
        CHECK(success && !events);
        widths[mode] = tkui_list_view_get_column_width(list, 0);
    }
    CHECK(widths[1] > widths[0] && widths[2] == widths[1]);
    {
        const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
        tkui_text_font *font = NULL;
        tkui_label_model *model = NULL;
        tkui_caption_view *caption = NULL;
        int measured, height, physical = tkui_sdl_app_px(window, widths[1]);
        CHECK(tkui_sdl_app_font_open(NULL,
                                     &app->state.effective_theme,
                                     &style,
                                     window->size.display_scale,
                                     app->state.high_contrast,
                                     path,
                                     0,
                                     &font) == TKUI_OK);
        CHECK(tkui_label_model_create("Agy Agy Agy Agy Agy Agy", &model) == TKUI_OK);
        CHECK(tkui_caption_view_create(model, font, &caption) == TKUI_OK);
        CHECK(tkui_caption_view_measure(caption, &measured, &height) == TKUI_OK);
        CHECK(physical >= measured + 2 * tkui_sdl_app_px(window, style.padding));
        CHECK(tkui_sdl_app_px(window, widths[1] - 1) <=
              measured + 2 * tkui_sdl_app_px(window, style.padding));
        CHECK(tkui_label_model_set_text(model, "Agy") == TKUI_OK);
        CHECK(tkui_caption_view_measure(caption, &measured, &height) == TKUI_OK);
        CHECK(tkui_sdl_app_px(window, widths[0]) >=
              measured + 2 * tkui_sdl_app_px(window, style.padding) + tkui_sdl_app_px(window, 14));
        tkui_caption_view_destroy(caption);
        tkui_label_model_destroy(model);
        tkui_text_font_destroy(font);
    }
    CHECK(tkui_list_view_clear(list) == TKUI_OK);
    CHECK(tkui_list_view_autosize_column(list, 0, TKUI_LIST_VIEW_AUTOSIZE_CONTENT) == TKUI_OK);
    CHECK(tkui_list_view_get_column_width(list, 0) == 1);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_LIST) == TKUI_OK);
    CHECK(tkui_list_view_autosize_column(list, 0, TKUI_LIST_VIEW_AUTOSIZE_HEADER) == TKUI_OK);
    CHECK(tkui_list_view_get_column_width(list, 0) == widths[0]);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the public selection and atomic scroll to the current line.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; checks modes, no redundant events and OOM recall.
 */
static void selection(tkui_app *app)
{
    /* The compact window requires scrolling even with the lowest test font. */
    tkui_window *window = tkui_window_create_utf8(app, "selection", 360, 80);
    tkui_widget *list = tkui_list_box(window);
    tkui_layout compact = tkui_layout_default();
    int row, events = 0, attempt, success = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    compact.height = 50;
    CHECK(tkui_set_layout(list, &compact) == TKUI_OK);
    for (row = 0; row < 8; ++row)
    {
        CHECK(tkui_list_box_add_item_utf8(list, "Agy row", NULL) == TKUI_OK);
    }
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_list_box_get_current_index(list) == -1 && !tkui_list_box_selected_count(list));
    CHECK(tkui_list_box_get_selection_mode(list) == TKUI_LIST_VIEW_SINGLE_SELECTION);
    CHECK(tkui_list_box_set_current_index(list, 8) == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_list_model previous = list->list->model;
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_list_box_set_current_index(list, 7);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(!events && tkui_list_box_get_current_index(list) == -1);
            CHECK(!list->state.list.top && !list->list->reveal_active);
            CHECK(list->list->view == view && list->list->model.rows == previous.rows &&
                  list->list->model.revision == previous.revision);
            CHECK(tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && events == 1 && tkui_list_box_get_current_index(list) == 7);
    CHECK(tkui_list_box_selected_count(list) == 1 && tkui_list_box_is_item_selected(list, 7));
    CHECK(list->state.list.top > 0);
    {
        tkui_list_layout layout;
        tkui_sdl_list_hit hit;
        CHECK(tkui_sdl_list_view_metrics(list->list->view, &layout) == TKUI_OK);
        CHECK(
            tkui_sdl_list_view_hit(list->list->view,
                                   layout.body.left,
                                   layout.body.top + (7 - list->state.list.top) * layout.row_height,
                                   &hit));
        CHECK(hit.row == 7);
    }
    CHECK(tkui_list_box_set_current_index(list, 7) == TKUI_OK && events == 1);
    CHECK(tkui_list_box_ensure_visible(list, 0) == TKUI_OK && events == 1);
    CHECK(!list->state.list.top && tkui_list_box_get_current_index(list) == 7);
    CHECK(tkui_list_box_set_selection_mode(list, TKUI_LIST_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(tkui_list_box_set_item_selected(list, 1, 1) == TKUI_OK);
    CHECK(tkui_list_box_selected_count(list) == 2);
    CHECK(tkui_list_box_set_selection_mode(list, TKUI_LIST_VIEW_EXTENDED_SELECTION) == TKUI_OK);
    CHECK(tkui_list_box_set_item_selected(list, 2, 1) == TKUI_OK);
    CHECK(tkui_list_box_selected_count(list) == 3);
    CHECK(tkui_list_box_get_current_index(list) == 2);
    CHECK(tkui_list_box_set_selection_mode(list, TKUI_LIST_VIEW_SINGLE_SELECTION) == TKUI_OK);
    CHECK(tkui_list_box_selected_count(list) == 1 && tkui_list_box_is_item_selected(list, 2));
    CHECK(tkui_list_box_set_selection_mode(list, TKUI_LIST_VIEW_NO_SELECTION) == TKUI_OK);
    CHECK(!tkui_list_box_selected_count(list) && tkui_list_box_get_current_index(list) == 2);
    CHECK(tkui_list_box_set_item_selected(list, 0, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_box_set_current_index(list, 2) == TKUI_OK);
    CHECK(!tkui_list_box_selected_count(list) && tkui_list_box_get_current_index(list) == 2);
    CHECK(tkui_list_box_set_current_index(list, -1) == TKUI_OK);
    CHECK(tkui_list_box_get_current_index(list) == -1);
    CHECK(tkui_list_box_set_selection_mode(list, (tkui_list_view_selection_mode)99) ==
          TKUI_ERROR_ARGUMENT);
    tkui_window_destroy(window);
}

/**
 * @brief Checks for exact Unicode search, empty cells, and failure-resistant selection.
 * @param app Live application UI thread, not NULL; ownership is not transferred.
 * @return Returns nothing; the window is released, the search does not create CHANGE and snapshots.
 */
static void search(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "list search", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_widget *box = tkui_list_box(window);
    const wchar_t invalid[] = { 0xd800, 0 };
    int events = 0;
    CHECK(list && box);
    if (list && box)
    {
        tkui_sdl_list_view *view;
        tkui_core_list_row *rows;
        size_t live;
        CHECK(tkui_list_view_find_text_utf8(list, 0, "") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        CHECK(tkui_list_view_add_item_utf8(list, "Жук", NULL) == TKUI_OK);
        CHECK(tkui_list_view_add_item_utf8(list, "жук", NULL) == TKUI_OK);
        CHECK(tkui_list_view_add_item_utf8(list, "Жук", NULL) == TKUI_OK);
        CHECK(tkui_list_view_add_column_utf8(list, "Name", 100, TKUI_TEXT_LEFT) == TKUI_OK);
        CHECK(tkui_list_view_add_column_utf8(list, "Value", 100, TKUI_TEXT_LEFT) == TKUI_OK);
        CHECK(tkui_list_view_set_item_text_utf8(list, 1, 1, "é😀") == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(list, 2) == TKUI_OK);
        CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
        view = list->list->view;
        rows = list->list->model.rows;
        live = tkui_test_live_allocations();
        /* UTF-8 search works with full selections prohibited and returns the first duplicate. */
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_find_text_utf8(list, 0, "Жук") == 0);
        CHECK(tkui_list_view_find_text_utf8(list, 0, "жук") == 1);
        CHECK(tkui_list_view_find_text_utf8(list, 1, "") == 0);
        CHECK(tkui_list_view_find_text_utf8(list, 1, "é😀") == 1);
        CHECK(tkui_list_view_find_text_utf8(list, 1, "e\xcc\x81😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        CHECK(tkui_list_view_find_text(list, 0, L"Жук") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(tkui_list_view_find_text(list, 0, L"Жук") == 0);
        CHECK(tkui_list_view_find_text(list, 1, L"é😀") == 1);
        CHECK(tkui_list_view_find_text_utf8(list, 2, "") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_find_text_utf8(list, -1, "") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_find_text_utf8(list, 0, "\xc0\xaf") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_find_text_utf8(list, 0, NULL) == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_find_text(list, 0, invalid) == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_find_text(list, 0, NULL) == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_test_live_allocations() == live && list->list->view == view &&
              list->list->model.rows == rows);
        CHECK(!events && tkui_list_view_get_current_index(list) == 2 &&
              tkui_list_view_is_item_selected(list, 2));
        CHECK(tkui_list_box_add_item_utf8(box, "😀", NULL) == TKUI_OK);
        CHECK(tkui_list_box_find_text_utf8(box, "😀") == 0);
        CHECK(tkui_list_box_find_text(box, L"😀") == 0);
        CHECK(tkui_list_box_find_text_utf8(box, "missing") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
    }
    tkui_window_destroy(window);
}

/**
 * @brief Tests bulk selection, partial index queries, and focused rows with no selection.
 * @param app Borrowed, non-NULL application on its UI thread.
 * @return No value. Destroys the test window after checking results and events.
 */
static void batch_selection(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "batch selection", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    int operation, row, events = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    for (row = 0; row < 4; ++row)
    {
        CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    }
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_list_view_select_all(list) == TKUI_OK);
    CHECK(!events && !tkui_list_view_selected_count(list));
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_EXTENDED_SELECTION) == TKUI_OK);
    for (operation = 0; operation < 2; ++operation)
    {
        int attempt, success = 0;
        for (attempt = 0; attempt < 1024 && !success; ++attempt)
        {
            tkui_list_model previous = list->list->model;
            tkui_list_state state = list->state.list;
            tkui_sdl_list_view *view = list->list->view;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status =
                operation ? tkui_list_view_clear_selection(list) : tkui_list_view_select_all(list);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(events == operation && tkui_test_live_allocations() == live);
                CHECK(list->list->model.rows == previous.rows && list->list->view == view);
                CHECK(list->list->model.revision == previous.revision);
                CHECK(list->state.list.current == state.current &&
                      list->state.list.anchor == state.anchor && list->state.list.top == state.top);
                CHECK(!list->list->reveal_active);
            }
        }
        CHECK(success && events == operation + 1);
        CHECK(tkui_list_view_get_current_index(list) == 0);
        CHECK(tkui_list_view_selected_count(list) == (operation ? 0 : 4));
        if (!operation)
        {
            int indices[3] = { -1, -1, -1 };
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_list_view_get_selected_indices(list, NULL, 0) == 4);
            CHECK(tkui_list_view_get_selected_indices(list, indices, 2) == 4);
            CHECK(indices[0] == 0 && indices[1] == 1 && indices[2] == -1);
            CHECK(tkui_list_view_get_selected_indices(list, NULL, 1) == -1);
            CHECK(tkui_list_view_get_selected_indices(list, indices, -1) == -1);
            tkui_test_reset_allocations();
            CHECK(tkui_list_view_select_all(list) == TKUI_OK && events == 1);
        }
    }
    CHECK(tkui_list_view_clear_selection(list) == TKUI_OK && events == 2);
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_NO_SELECTION) == TKUI_OK);
    CHECK(tkui_list_view_select_all(list) == TKUI_OK && events == 2);
    CHECK(!tkui_list_view_selected_count(list));
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(tkui_list_view_select_all(list) == TKUI_OK && events == 3);
    CHECK(tkui_list_view_selected_count(list) == 4);

    {
        int indices[2] = { -1, -1 };
        CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_SINGLE_SELECTION) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(list, 3) == TKUI_OK);
        CHECK(tkui_list_view_get_selected_indices(list, indices, 0) == 1 && indices[0] == -1);
        CHECK(tkui_list_view_get_selected_indices(list, indices, 2) == 1);
        CHECK(indices[0] == 3 && indices[1] == -1);
        CHECK(tkui_list_view_clear_selection(list) == TKUI_OK);
        CHECK(tkui_list_view_get_current_index(list) == 3);
        CHECK(tkui_list_view_get_selected_indices(list, indices, 2) == 0 && indices[0] == 3);
    }
    tkui_window_destroy(window);
}

/**
 * @brief Checks public row height, DPI, and atomic rebound of geometry.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; releases the window after metric comparison and hit testing.
 */
static void row_height(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "row height", 360, 240);
    tkui_widget *list = tkui_list_box(window);
    int attempt, success = 0, events = 0;
    tkui_list_layout original, changed;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_box_add_item_utf8(list, "AgЙру", NULL) == TKUI_OK);
    CHECK(tkui_list_box_add_item_utf8(list, "AgЙру", NULL) == TKUI_OK);
    CHECK(tkui_list_box_get_row_height(list) == 0);
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &original) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_list_box_set_row_height(list, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_box_set_row_height(list, 257) == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_list_box_set_row_height(list, 48);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_list_box_get_row_height(list) == 0 && list->list->view == view);
            CHECK(tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && !events && tkui_list_box_get_row_height(list) == 48);
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &changed) == TKUI_OK);
    CHECK(changed.row_height == tkui_sdl_app_px(window, 48));
    {
        tkui_sdl_list_hit hit;
        CHECK(tkui_sdl_list_view_hit(
            list->list->view, changed.body.left, changed.body.top + changed.row_height, &hit));
        CHECK(hit.row == 1);
    }
    CHECK(tkui_list_box_set_row_height(list, 0) == TKUI_OK);
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &changed) == TKUI_OK);
    CHECK(changed.row_height == original.row_height);
    window->size.display_scale = 1.25f;
    CHECK(tkui_list_box_set_row_height(list, 48) == TKUI_OK);
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &changed) == TKUI_OK);
    CHECK(changed.row_height == 60 && tkui_list_box_get_row_height(list) == 48);
    CHECK(tkui_list_box_set_row_height(list, 1) == TKUI_OK);
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &changed) == TKUI_OK);
    CHECK(changed.row_height == tkui_sdl_app_px(window, 1));
    CHECK(!events && tkui_list_box_get_current_index(list) == -1);
    tkui_window_destroy(window);
}

/**
 * @brief Deliveres the key to the real router of the hidden test window under the guards of the application.
 * @param window A live window with a logical focus assigned, not NULL; callback can remove it.
 * @param key The key code of the special key or Unicode.
 * @param modifiers Ctrl/Shift/Alt bits of the common SDL snapshot.
 * @return The status of the controller operation after the router is completed and the deferred nodes are released.
 */
static tkui_status list_key(tkui_window *window, uint32_t key, unsigned modifiers)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.modifiers = modifiers;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Delivered confirmed text or preedit via router under lifetime/SDK guard.
 * @param window The borrowed window with the active focus is not NULL; callback can close it.
 * @param type TEXT or COMPOSITION.
 * @param text Borrowing text before return, NULL is allowed for empty composition.
 * @return The status of the operation; the assembly of the reserved resources is performed after exiting the callback.
 */
static tkui_status list_text_event(tkui_window *window, tkui_sdl_event_type type, const char *text)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = type;
    event.text = (char *)text;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Accepts search changes and prevents text/IME keys from activating strings.
 * @param event The borrowed event of the list, not NULL.
 * @param context Borrowed counter CHANGE, not NULL.
 * @return Returns nothing; ACTIVATE is logged as a test error.
 */
static void search_receive(tkui_event_utf8 *event, void *context)
{
    CHECK(event->type != TKUI_ACTIVATE);
    receive(event, context);
}

/**
 * @brief Closes the window from CHANGE search, checking the retention of resources by external dispatch.
 * @param event Borrowed event, not NULL.
 * @param context Window to be destroyed on CHANGE; not NULL.
 * @return Returns nothing; after a callback the window may be marked as deleted.
 */
static void search_close(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_window_destroy((tkui_window *)context);
    }
}

/**
 * @brief Checks UTF-8 encoding, IME, selection rollover, and input transmission between list and field.
 * @param app Borrowed UI thread application, not NULL.
 * @return Returns nothing; the window and the search session are released.
 */
static void typed_search(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "typed search", 360, 240);
    tkui_widget *list = tkui_list_box(window);
    tkui_widget *edit = tkui_edit_line_utf8(window, "unchanged");
    int events = 0, attempt, success = 0;
    uint64_t deadline = UINT64_MAX;
    CHECK(list && edit);
    if (!list || !edit)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_item_utf8(list, "Alpha", NULL) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Alpine", NULL) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Жук", NULL) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "жара", NULL) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "𐐀test", NULL) == TKUI_OK);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&window->input, list->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_active(list->list->search_session));
    CHECK(tkui_on_event_utf8(list, search_receive, &events, NULL) == TKUI_OK);
    CHECK(list_key(window, 'a', 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == -1 && !list->list->search.length);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "Alpi") == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 1 && events == 1);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "ж") == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 2 && events == 2);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "Ж") == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 3 && events == 3);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_COMPOSITION, "𐐨") == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 3 && events == 3 && list->list->composing);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "\xff") == TKUI_ERROR_FORMAT);
    CHECK(list->list->composing && tkui_list_view_get_current_index(list) == 3);
    CHECK(list_key(window, TKUI_SDL_KEY_ESCAPE, 0) == TKUI_OK && !list->list->composing);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "𐐨") == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 4 && events == 4);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_prefix_search before = list->list->search;
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = list_text_event(window, TKUI_SDL_EVENT_TEXT, "Alpi");
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&before, &list->list->search, sizeof(before)));
            CHECK(list->list->view == view && tkui_list_view_get_current_index(list) == 4);
            CHECK(events == 4 && tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && tkui_list_view_get_current_index(list) == 1 && events == 5);
    CHECK(tkui_sdl_input_focus(&window->input, edit->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(!tkui_sdl_edit_session_active(list->list->search_session) && !list->list->search.length);
    CHECK(tkui_sdl_input_focus(&window->input, list->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_sdl_edit_session_active(list->list->search_session));
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "a") == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 0 && events == 6);
    tkui_set_enabled(list, 0);
    CHECK(!tkui_sdl_edit_session_active(list->list->search_session));
    CHECK(!list->list->search.length && !list->list->composing);
    tkui_set_enabled(list, 1);
    CHECK(tkui_sdl_input_focus(&window->input, list->state.id) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, search_close, window, NULL) == TKUI_OK);
    CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "ж") == TKUI_OK);
}

/**
 * @brief Removes the window from the string activation event to check the lifetime guard.
 * @param event Borrowed event, not NULL.
 * @param context The live window before ACTIVATE is not NULL; the callback passes it to destruction.
 * @return Returns nothing; after ACTIVATE the window is no longer used by the test.
 */
static void destroy_on_activate(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_ACTIVATE)
    {
        CHECK(event->value == 3);
        tkui_window_destroy((tkui_window *)context);
    }
}

/**
 * @brief Checks the transmission of the active window focus to the common renderer of the current row.
 * @param window A 360x240 live window with the current row and list focus, not NULL.
 * @return Returns nothing; restores keyboard activity after pixel comparison.
 */
static void focus_pixels(tkui_window *window)
{
    size_t count = 360u * 240u;
    uint32_t *active = (uint32_t *)calloc(count, sizeof(*active));
    uint32_t *inactive = (uint32_t *)calloc(count, sizeof(*inactive));
    tkui_raster_surface surface = { 0 };
    CHECK(active && inactive);
    if (active && inactive)
    {
        surface.width = 360;
        surface.height = 240;
        surface.stride_pixels = 360;
        surface.clip.right = 360;
        surface.clip.bottom = 240;
        surface.alpha = 0xff000000u;
        surface.pixels = active;
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        window->input.keyboard_active = 0;
        surface.pixels = inactive;
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK(memcmp(active, inactive, count * sizeof(*active)) != 0);
        window->input.keyboard_active = 1;
    }
    free(active);
    free(inactive);
}

/**
 * @brief Checks keyboard selection via router, OOM, scrolling and removal from callback.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; the test uses a synthetic focus without activating the desktop.
 */
static void keyboard(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "list keyboard", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_layout compact = tkui_layout_default();
    int row, events = 0, attempt, success = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    compact.height = 70;
    CHECK(tkui_set_layout(list, &compact) == TKUI_OK);
    CHECK(tkui_list_view_set_row_height(list, 20) == TKUI_OK);
    for (row = 0; row < 8; ++row)
    {
        CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    }
    /* The router focus does not require the system to display the window; the geometry is already prepared. */
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&window->input, list->state.id) == TKUI_SDL_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 0 && events == 1);
    focus_pixels(window);
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_EXTENDED_SELECTION) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_DOWN, TKUI_SDL_MOD_SHIFT) == TKUI_OK);
    CHECK(tkui_list_view_selected_count(list) == 2);
    CHECK(list_key(window, TKUI_SDL_KEY_DOWN, TKUI_SDL_MOD_CONTROL) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 2 && tkui_list_view_selected_count(list) == 2);
    CHECK(list_key(window, ' ', TKUI_SDL_MOD_CONTROL) == TKUI_OK);
    CHECK(tkui_list_view_selected_count(list) == 3);
    CHECK(list_key(window, 'a', TKUI_SDL_MOD_CONTROL) == TKUI_OK);
    CHECK(tkui_list_view_selected_count(list) == 8);
    CHECK(list_key(window, TKUI_SDL_KEY_HOME, 0) == TKUI_OK);
    events = 0;
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = list_key(window, TKUI_SDL_KEY_END, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(!events && tkui_list_view_get_current_index(list) == 0);
            CHECK(list->list->view == view && tkui_test_live_allocations() == live);
            CHECK(!list->state.list.top && !list->list->reveal_active);
        }
    }
    CHECK(success && events == 1 && tkui_list_view_get_current_index(list) == 7);
    CHECK(list->state.list.top > 0);
    CHECK(list_key(window, TKUI_SDL_KEY_PAGE_UP, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 4);
    CHECK(list_key(window, TKUI_SDL_KEY_PAGE_DOWN, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 7);
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_UP, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 6 && tkui_list_view_selected_count(list) == 1);
    CHECK(list_key(window, ' ', 0) == TKUI_OK);
    CHECK(tkui_list_view_is_item_selected(list, 6) && tkui_list_view_selected_count(list) == 2);
    CHECK(list_key(window, ' ', 0) == TKUI_OK);
    CHECK(!tkui_list_view_is_item_selected(list, 6) && tkui_list_view_selected_count(list) == 1);
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_NO_SELECTION) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_UP, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 5 && !tkui_list_view_selected_count(list));
    CHECK(tkui_list_view_add_column_utf8(list, "wide", 1000, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_RIGHT, 0) == TKUI_OK);
    CHECK(list->state.list.left == tkui_sdl_app_px(window, 16));
    CHECK(list_key(window, TKUI_SDL_KEY_LEFT, 0) == TKUI_OK && !list->state.list.left);
    {
        tkui_widget *button = tkui_button_utf8(window, "next");
        CHECK(button);
        CHECK(list_key(window, TKUI_SDL_KEY_TAB, 0) == TKUI_OK);
        CHECK(window->input.focused == button->state.id);
        CHECK(list_key(window, TKUI_SDL_KEY_TAB, TKUI_SDL_MOD_SHIFT) == TKUI_OK);
        CHECK(window->input.focused == list->state.id);
    }
    tkui_set_enabled(list, 0);
    CHECK(list_key(window, TKUI_SDL_KEY_HOME, 0) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 5);
    tkui_set_enabled(list, 1);
    CHECK(tkui_sdl_input_focus(&window->input, list->state.id) == TKUI_SDL_OK);
    CHECK(tkui_list_view_set_current_index(list, 3) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, destroy_on_activate, window, NULL) == TKUI_OK);
    CHECK(list_key(window, TKUI_SDL_KEY_ENTER, 0) == TKUI_OK);
}

/** @brief Input counters and re-entry scripts; handles borrowed before window destruction. */
typedef struct pointer_events
{
    tkui_window *window;
    tkui_widget *list;
    int changes, activations, replace, destroy;
} pointer_events;

/**
 * @brief Checks the string's validity when re-entering from CHANGE and deleting from ACTIVATE.
 * @param event Borrowed event, not NULL.
 * @param context Live pointer_events, not NULL; the owner keeps them until the end of the routing.
 * @return Returns nothing; on destroy passes the window to destruction.
 */
static void pointer_receive(tkui_event_utf8 *event, void *context)
{
    pointer_events *state = (pointer_events *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++state->changes;
        if (state->replace)
        {
            int index = event->value;
            state->replace = 0;
            CHECK(tkui_list_view_remove_item(state->list, index) == TKUI_OK);
            CHECK(tkui_list_view_insert_item_utf8(state->list, index, "replacement", NULL) ==
                  TKUI_OK);
            CHECK(tkui_list_view_set_current_index(state->list, index) == TKUI_OK);
        }
    }
    if (event->type == TKUI_ACTIVATE)
    {
        ++state->activations;
        if (state->destroy)
        {
            tkui_window_destroy(state->window);
        }
    }
}

/**
 * @brief Passes the physical pointer-event to the router with the translation into logical coordinates.
 * @param window A live window, not NULL; callback can remove it.
 * @param x The physical X coordinate of the framebuffer.
 * @param y The physical Y coordinate of the framebuffer.
 * @param modifiers Ctrl/Shift bits of the common SDL snapshot.
 * @param clicks The number of consecutive clicks, 1 or 2.
 * @param button The common SDL snapshot pointer button.
 * @param type DOWN, UP or MOVE the general SDL snapshot.
 * @return Controller status after router; assembly of deferred nodes completed.
 */
static tkui_status list_pointer_event(tkui_window *window,
                                      int x,
                                      int y,
                                      unsigned modifiers,
                                      unsigned clicks,
                                      unsigned button,
                                      tkui_sdl_event_type type)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.window = window->native;
    event.type = type;
    event.x = (float)x * window->size.width / window->size.pixel_width;
    event.y = (float)y * window->size.height / window->size.pixel_height;
    event.modifiers = modifiers;
    event.clicks = clicks;
    event.button = button;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Passes the physical click point to the router.
 * @param window A live borrowed window, not NULL; callback can remove it.
 * @param x The physical X coordinate of the framebuffer.
 * @param y The physical Y coordinate of the framebuffer.
 * @param modifiers Ctrl/Shift bits.
 * @param clicks The number of successive pressings is 1 or 2.
 * @param button The SDL snapshot share button.
 * @return Controller status; deferred nodes are assembled after callback.
 */
static tkui_status list_pointer(
    tkui_window *window, int x, int y, unsigned modifiers, unsigned clicks, unsigned button)
{
    return list_pointer_event(window, x, y, modifiers, clicks, button, TKUI_SDL_EVENT_POINTER_DOWN);
}

/**
 * @brief Checks pointer selection, atomic failure and double-click protection from reentry.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; the last ACTIVATE removes the window under the lifetime guard.
 */
static void pointer(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "list pointer", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    pointer_events events = { 0 };
    tkui_list_layout layout;
    int row, attempt, success = 0, x, y;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_column_utf8(list, "First", 70, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Second", 70, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(tkui_list_view_set_row_height(list, 20) == TKUI_OK);
    for (row = 0; row < 3; ++row)
    {
        CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    }
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    events.window = window;
    events.list = list;
    CHECK(tkui_on_event_utf8(list, pointer_receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &layout) == TKUI_OK);
    x = layout.body.left + tkui_sdl_app_px(window, 80);
    y = layout.body.top + layout.row_height + 3;
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!events.changes && tkui_list_view_get_current_index(list) == -1);
            CHECK(list->list->view == view && tkui_test_live_allocations() == live);
            CHECK(list->state.list.focus_column == 0);
        }
    }
    CHECK(success && events.changes == 1 && tkui_list_view_get_current_index(list) == 1);
    CHECK(window->input.focused == list->state.id && list->state.list.focus_column == 1);
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_EXTENDED_SELECTION) == TKUI_OK);
    CHECK(list_pointer(
              window, x, y + layout.row_height, TKUI_SDL_MOD_CONTROL, 1, TKUI_SDL_BUTTON_LEFT) ==
          TKUI_OK);
    CHECK(tkui_list_view_selected_count(list) == 2);
    CHECK(list_pointer(
              window, x, y - layout.row_height, TKUI_SDL_MOD_SHIFT, 1, TKUI_SDL_BUTTON_LEFT) ==
          TKUI_OK);
    CHECK(tkui_list_view_selected_count(list) == 3);
    CHECK(list_pointer(
              window, x, layout.body.bottom - 2, TKUI_SDL_MOD_CONTROL, 1, TKUI_SDL_BUTTON_LEFT) ==
          TKUI_OK);
    CHECK(tkui_list_view_selected_count(list) == 3);
    CHECK(list_pointer(window, x, layout.body.bottom - 2, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(!tkui_list_view_selected_count(list) && tkui_list_view_get_current_index(list) == -1);
    CHECK(list_pointer(window, x, layout.body.top - 2, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == -1);
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_RIGHT) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == -1);
    events.replace = 1;
    CHECK(list_pointer(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(!events.activations && tkui_list_view_get_current_index(list) == 1);
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_MULTIPLE_SELECTION) == TKUI_OK);
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(!tkui_list_view_is_item_selected(list, 1));
    CHECK(tkui_list_view_set_selection_mode(list, TKUI_LIST_VIEW_NO_SELECTION) == TKUI_OK);
    CHECK(list_pointer(window, x, y - layout.row_height, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 0 && !tkui_list_view_selected_count(list));
    tkui_set_enabled(list, 0);
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_get_current_index(list) == 0);
    tkui_set_enabled(list, 1);
    events.destroy = 1;
    CHECK(list_pointer(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(events.activations == 1);
}

/**
 * @brief Deliveres the wheel to the list via the router under the application guards.
 * @param window A live window, not NULL.
 * @param list Live placed window list, not NULL.
 * @param dx Steps to the right; fractional values are allowed.
 * @param dy Steps up; fractional values are allowed.
 * @return The status of the controller; the selection and callbacks are not changed.
 */
static tkui_status wheel_event(tkui_window *window, tkui_widget *list, float dx, float dy)
{
    tkui_sdl_event event = { 0 };
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.window = window->native;
    event.x =
        (float)(list->state.layout_bounds.left + 4) * window->size.width / window->size.pixel_width;
    event.y = (float)(list->state.layout_bounds.top + 4) * window->size.height /
              window->size.pixel_height;
    event.delta_x = dx;
    event.delta_y = dy;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks for reuse of the image, fractional steps, edges, and atomicity of both axes.
 * @param app Live UI thread application, not NULL; wheel settings are reset.
 * @return Returns nothing; the window is released after OOM checks and no CHANGE.
 */
static void wheel(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "list wheel", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_system_preferences saved = app->preferences;
    tkui_layout compact = tkui_layout_default();
    int row, attempt, success = 0, events = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    compact.height = 90;
    CHECK(tkui_set_layout(list, &compact) == TKUI_OK);
    CHECK(tkui_list_view_set_row_height(list, 20) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Wide", 1000, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    for (row = 0; row < 8; ++row)
    {
        CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    }
    CHECK(tkui_list_view_set_current_index(list, 0) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    window->state.visible = window->input.visible = 1;
    app->preferences.wheel_lines = app->preferences.wheel_chars = 3;
    CHECK(wheel_event(window, list, 0.5f, -0.5f) == TKUI_OK);
    CHECK(!list->state.list.top && !list->state.list.left);
    CHECK(list->list->wheel_x == 0.5 && list->list->wheel_y == 0.5);
    {
        uint32_t bits = 0x7fc00000u;
        float invalid;
        memcpy(&invalid, &bits, sizeof(invalid));
        CHECK(wheel_event(window, list, invalid, -1) == TKUI_OK);
        CHECK(!list->state.list.top && !list->state.list.left);
        CHECK(list->list->wheel_x == 0.5 && list->list->wheel_y == 0.5);
    }
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = wheel_event(window, list, 0.5f, -0.5f);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            /* Even a successful move moves the previous snapshot without reassemble the list model. */
            CHECK(list->list->view == view);
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!list->state.list.top && !list->state.list.left);
            CHECK(list->list->wheel_x == 0.5 && list->list->wheel_y == 0.5);
            CHECK(list->list->view == view && tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && list->state.list.top == 3);
    CHECK(list->state.list.left == 3 * tkui_sdl_app_px(window, 8));
    CHECK(!events && tkui_list_view_get_current_index(list) == 0 &&
          tkui_list_view_is_item_selected(list, 0));
    CHECK(wheel_event(window, list, -1.0e30f, 1.0e30f) == TKUI_OK);
    CHECK(!list->state.list.top && !list->state.list.left);
    CHECK(wheel_event(window, list, -0.5f, 0.5f) == TKUI_OK);
    CHECK(!list->list->wheel_x && !list->list->wheel_y);
    app->preferences.wheel_lines = app->preferences.wheel_chars = 0;
    CHECK(wheel_event(window, list, 2, -2) == TKUI_OK);
    CHECK(!list->state.list.top && !list->state.list.left);
    app->preferences.wheel_lines = app->preferences.wheel_chars = UINT32_MAX;
    {
        tkui_list_layout metrics;
        CHECK(tkui_sdl_list_view_metrics(list->list->view, &metrics) == TKUI_OK);
        CHECK(wheel_event(window, list, 1, -1) == TKUI_OK);
        CHECK(list->state.list.top ==
              (metrics.body.bottom - metrics.body.top) / metrics.row_height);
        CHECK(list->state.list.left == metrics.body.right - metrics.body.left);
    }
    CHECK(!events);
    app->preferences = saved;
    tkui_window_destroy(window);
}

/**
 * @brief Deliver MOVE/UP/FOCUS_LOST via the actual router with the guard application.
 * @param window A live window, not NULL.
 * @param list Live list window, not NULL.
 * @param type The type of the SDL common event.
 * @return Returns nothing; the pointer is directed inside the first row of the list.
 */
static void motion_event(tkui_window *window, tkui_widget *list, tkui_sdl_event_type type)
{
    tkui_sdl_event event = { 0 };
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    event.window = window->native;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x =
        (float)(list->state.layout_bounds.left + 4) * window->size.width / window->size.pixel_width;
    event.y = (float)(list->state.layout_bounds.top + 4) * window->size.height /
              window->size.pixel_height;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    tkui_sdl_app_sdk_leave(app, guard);
    CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
}

/**
 * @brief Checks the hover/press, capture and stop transitions when unavailable time.
 * @param app Live UI thread application, not NULL; animation policy is reset.
 * @return Returns nothing; destroys the window after checking for idle deadline.
 */
static void motion(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "list motion", 360, 240);
    tkui_widget *list = tkui_list_box(window);
    int animate = app->state.animate_controls;
    uint64_t now, deadline;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_box_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    app->state.animate_controls = 1;
    motion_event(window, list, TKUI_SDL_EVENT_POINTER_MOVE);
    CHECK(list->state.list.hover == 0 && list->list->motion_active);
    now = tkui_sdl_ticks();
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, now, &deadline) == TKUI_OK);
    CHECK(deadline > now && deadline <= now + 15);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, now + 200, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !list->list->motion_active);
    CHECK(list_pointer(window,
                       list->state.layout_bounds.left + 4,
                       list->state.layout_bounds.top + 4,
                       0,
                       1,
                       TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(window->input.captured == list->state.id && list->state.list.pressed == 0);
    CHECK(list->list->motion_active);
    motion_event(window, list, TKUI_SDL_EVENT_POINTER_UP);
    CHECK(!window->input.captured && list->state.list.pressed == -1);
    CHECK(list_pointer(window,
                       list->state.layout_bounds.left + 4,
                       list->state.layout_bounds.top + 4,
                       0,
                       1,
                       TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    motion_event(window, list, TKUI_SDL_EVENT_FOCUS_LOST);
    CHECK(!window->input.captured && list->state.list.pressed == -1);
    CHECK(list_pointer(window,
                       list->state.layout_bounds.left + 4,
                       list->state.layout_bounds.top + 4,
                       0,
                       1,
                       TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    tkui_set_visible(list, 0);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !list->list->motion_active);
    CHECK(!window->input.captured && list->state.list.pressed == -1);
    tkui_set_visible(list, 1);
    motion_event(window, list, TKUI_SDL_EVENT_POINTER_MOVE);
    CHECK(list_pointer(window,
                       list->state.layout_bounds.left + 4,
                       list->state.layout_bounds.top + 4,
                       0,
                       1,
                       TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    tkui_set_enabled(list, 0);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !list->list->motion_active);
    CHECK(!window->input.captured && list->state.list.pressed == -1);
    tkui_set_enabled(list, 1);
    app->state.animate_controls = 0;
    motion_event(window, list, TKUI_SDL_EVENT_POINTER_MOVE);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !list->list->motion_active);
    app->state.animate_controls = animate;
    tkui_window_destroy(window);
}

/**
 * @brief Conciliates public boundaries and hit testing with order and visibility of the image.
 * @param app Live application of the current thread, not NULL.
 * @return Returns nothing; window is released, errors are checked.
 */
static void geometry(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "geometry", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_pixel_rect row, cell, header;
    tkui_sdl_list_hit hit;
    tkui_list_view_hit_result public_hit;
    tkui_list_layout metrics;
    int order[2] = { 1, 0 }, index;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_column_utf8(list, "First", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Second", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(tkui_list_view_set_column_order(list, order, 2) == TKUI_OK);
    for (index = 0; index < 20; ++index)
    {
        CHECK(tkui_list_view_add_item_utf8(list, "Row", NULL) == TKUI_OK);
    }
    CHECK(tkui_sdl_list_view_metrics(list->list->view, &metrics) == TKUI_OK);
    /* Geometric readings should work even if the allocator fails completely. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_list_view_get_item_rect(list, 0, &row) == TKUI_OK);
    CHECK(tkui_list_view_get_cell_rect(list, 0, 1, &cell) == TKUI_OK);
    CHECK(tkui_list_view_get_header_rect(list, 1, &header) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(row.x == 1 && row.width == metrics.body.right - metrics.body.left);
    CHECK(cell.x == row.x && cell.y == row.y && cell.width <= row.width);
    CHECK(header.x == cell.x && header.width == cell.width && header.y == 1);
    CHECK(header.height + header.y == row.y);
    CHECK(tkui_sdl_list_view_hit(list->list->view,
                                 list->state.layout_bounds.left + cell.x,
                                 list->state.layout_bounds.top + cell.y,
                                 &hit));
    CHECK(hit.row == 0 && hit.column == 1 && !hit.header);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_list_view_hit_test(list, cell.x, cell.y, &public_hit) == TKUI_OK);
    CHECK(public_hit.index == 0 && public_hit.column == 1 &&
          public_hit.part == TKUI_LIST_VIEW_HIT_CELL);
    CHECK(tkui_list_view_hit_test(list, header.x, header.y, &public_hit) == TKUI_OK);
    CHECK(public_hit.index == -1 && public_hit.column == 1 &&
          public_hit.part == TKUI_LIST_VIEW_HIT_HEADER);
    tkui_test_reset_allocations();
    CHECK(tkui_list_view_hit_test(list, INT_MAX, INT_MIN, &public_hit) == TKUI_OK);
    CHECK(public_hit.index == -1 && public_hit.column == -1 &&
          public_hit.part == TKUI_LIST_VIEW_HIT_NONE);
    CHECK(tkui_list_view_hit_test(list, 0, cell.y, &public_hit) == TKUI_OK);
    CHECK(public_hit.part == TKUI_LIST_VIEW_HIT_NONE);
    CHECK(tkui_list_view_hit_test(list, cell.x, cell.y, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_hit_test(tkui_window_root(window), 1, 1, &public_hit) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(public_hit.index == -1 && public_hit.column == -1 &&
          public_hit.part == TKUI_LIST_VIEW_HIT_NONE);
    CHECK(tkui_list_view_set_column_width(list, 0, 1) == TKUI_OK);
    CHECK(tkui_list_view_set_column_width(list, 1, 1) == TKUI_OK);
    CHECK(tkui_list_view_hit_test(list, row.x + row.width - 1, row.y, &public_hit) == TKUI_OK);
    CHECK(public_hit.index == 0 && public_hit.column == -1 &&
          public_hit.part == TKUI_LIST_VIEW_HIT_ROW);
    CHECK(tkui_list_view_hit_test(list, row.x + row.width - 1, header.y, &public_hit) == TKUI_OK);
    CHECK(public_hit.part == TKUI_LIST_VIEW_HIT_NONE);
    CHECK(tkui_list_view_get_item_rect(list, 19, &row) == TKUI_OK && !row.width);
    CHECK(tkui_list_view_ensure_visible(list, 19) == TKUI_OK);
    CHECK(tkui_list_view_get_item_rect(list, 0, &row) == TKUI_OK && !row.width);
    CHECK(tkui_list_view_get_item_rect(list, 19, &row) == TKUI_OK && row.height > 0);
    CHECK(tkui_list_view_get_cell_rect(list, 19, 2, &cell) == TKUI_ERROR_ARGUMENT);
    CHECK(!cell.x && !cell.y && !cell.width && !cell.height);
    CHECK(tkui_list_view_get_item_rect(list, -1, &row) == TKUI_ERROR_ARGUMENT);
    CHECK(!row.x && !row.y && !row.width && !row.height);
    CHECK(tkui_list_view_get_item_rect(list, 0, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_LIST) == TKUI_OK);
    CHECK(tkui_list_view_get_header_rect(list, 0, &header) == TKUI_ERROR_ARGUMENT);
    CHECK(!header.width && !header.height);
    CHECK(tkui_list_view_get_cell_rect(list, 19, 1, &cell) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_get_cell_rect(list, 19, 0, &cell) == TKUI_OK);
    CHECK(tkui_list_view_get_item_rect(list, 19, &row) == TKUI_OK);
    CHECK(memcmp(&row, &cell, sizeof(row)) == 0);
    CHECK(tkui_list_view_hit_test(list, cell.x, cell.y, &public_hit) == TKUI_OK);
    CHECK(public_hit.index == 19 && public_hit.column == 0 &&
          public_hit.part == TKUI_LIST_VIEW_HIT_CELL);
    {
        tkui_layout tall = tkui_layout_default();
        int page, expected;
        tall.height = 180;
        CHECK(tkui_set_layout(list, &tall) == TKUI_OK);
        CHECK(tkui_list_view_set_row_height(list, 20) == TKUI_OK);
        CHECK(tkui_list_view_ensure_visible(list, 0) == TKUI_OK);
        CHECK(tkui_sdl_list_view_metrics(list->list->view, &metrics) == TKUI_OK);
        CHECK(metrics.body.bottom - metrics.body.top > 118);
        tkui_set_visible(list, 0);
        CHECK(!list->state.layout_placed);
        /* The unaligned list has a 120 px image height with two pixels of border. */
        CHECK(tkui_list_view_ensure_visible(list, 10) == TKUI_OK);
        CHECK(tkui_sdl_list_view_metrics(list->list->view, &metrics) == TKUI_OK);
        CHECK(metrics.body.bottom - metrics.body.top == 118);
        page = 118 / metrics.row_height;
        expected = 10 - (page > 0 ? page : 1) + 1;
        CHECK(list->state.list.top == expected);
        tkui_set_visible(list, 1);
        CHECK(list->state.layout_placed && list->state.list.top == expected);
        CHECK(tkui_list_view_get_item_rect(list, 10, &row) == TKUI_OK && row.height > 0);
    }
    {
        tkui_widget *box = tkui_list_box(window);
        CHECK(box);
        CHECK(tkui_list_box_add_item_utf8(box, "Row", NULL) == TKUI_OK);
        CHECK(tkui_list_view_get_item_rect(box, 0, &row) == TKUI_OK);
        CHECK(tkui_list_view_hit_test(box, row.x, row.y, &public_hit) == TKUI_OK);
        CHECK(public_hit.index == 0 && public_hit.column == 0 &&
              public_hit.part == TKUI_LIST_VIEW_HIT_CELL);
    }
    tkui_window_destroy(window);
}

/** @brief Borrowed window and counter calls comparison; close closes the window in the callback. */
typedef struct sort_context
{
    tkui_window *window;
    int calls, close;
} sort_context;

/**
 * @brief Compares the source data and checks read/write restrictions.
 * @param widget A held sortable list, not NULL.
 * @param left The first row source index.
 * @param right The second line index.
 * @param column Boolean column, zero expected.
 * @param context Borrowed sort_context, not NULL.
 * @return The comparison sign int data; close closes the window after reading.
 */
static int sort_compare(const tkui_widget *widget, int left, int right, int column, void *context)
{
    sort_context *state = (sort_context *)context;
    tkui_widget *list = (tkui_widget *)widget;
    const int *a = (const int *)tkui_list_view_get_item_data(widget, left);
    const int *b = (const int *)tkui_list_view_get_item_data(widget, right);
    char text[32];
    int result = a && b ? (*a > *b) - (*a < *b) : 0;
    CHECK(a && b && column == 0);
    CHECK(tkui_list_view_count(widget) == 4);
    CHECK(tkui_list_view_get_item_text_utf8(widget, left, 0, text, sizeof(text)) > 0);
    CHECK(tkui_list_view_clear(list) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_item_data(list, left, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_current_index(list, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_select_all(list) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_LIST) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_sort_compare(list, NULL, NULL) == TKUI_ERROR_ARGUMENT);
    ++state->calls;
    if (state->close)
    {
        tkui_window_destroy(state->window);
    }
    return result;
}

/**
 * @brief Tests stability, portability of choice, full OOM rollback and lifetime callback.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; errors are taken into account by CHECK, windows are released.
 */
static void sorting(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "sorting", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    const char *labels[] = { "beta", "Alpha", "alpha", "Zulu" };
    int data[] = { 4, 3, 2, 1 }, index, attempt, success = 0, events = 0;
    sort_context context = { window, 0, 0 };
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    for (index = 0; index < 4; ++index)
    {
        CHECK(tkui_list_view_add_item_utf8(list, labels[index], &data[index]) == TKUI_OK);
    }
    CHECK(tkui_list_view_set_current_index(list, 0) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    CHECK(tkui_list_view_get_sort_column(list) == -1);
    CHECK(tkui_list_view_sort(list, 1, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_NONE) == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        tkui_core_list_row *rows = list->list->model.rows;
        uint64_t revision = list->list->model.revision;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_ASCENDING);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(list->list->view == view && list->list->model.rows == rows);
            CHECK(list->list->model.revision == revision && !list->state.list.sorting);
            CHECK(tkui_list_view_get_current_index(list) == 0 && events == 0);
            CHECK(tkui_list_view_get_sort_column(list) == -1);
            CHECK(tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && events == 1);
    CHECK(tkui_list_view_get_item_data(list, 0) == &data[1]);
    CHECK(tkui_list_view_get_item_data(list, 1) == &data[2]);
    CHECK(tkui_list_view_get_item_data(list, 2) == &data[0]);
    CHECK(tkui_list_view_get_current_index(list) == 2 && tkui_list_view_is_item_selected(list, 2));
    CHECK(list->state.list.anchor == 2);
    CHECK(tkui_list_view_get_sort_column(list) == 0);
    CHECK(tkui_list_view_get_sort_order(list) == TKUI_LIST_VIEW_SORT_ASCENDING);
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_DESCENDING) == TKUI_OK);
    CHECK(tkui_list_view_get_item_data(list, 2) == &data[1]);
    CHECK(tkui_list_view_get_item_data(list, 3) == &data[2]);
    CHECK(tkui_list_view_set_item_text_utf8(list, 0, 0, "Changed") == TKUI_OK);
    CHECK(tkui_list_view_get_sort_order(list) == TKUI_LIST_VIEW_SORT_NONE);
    CHECK(tkui_list_view_set_sort_compare(list, NULL, &context) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_sort_compare(list, sort_compare, &context) == TKUI_OK);
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
    CHECK(context.calls > 0 && tkui_list_view_get_item_data(list, 0) == &data[3]);
    CHECK(tkui_list_view_get_current_index(list) == 3);
    CHECK(tkui_list_view_set_item_data(list, 0, &data[3]) == TKUI_OK);
    CHECK(tkui_list_view_get_sort_column(list) == -1);
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
    CHECK(tkui_list_view_set_item_data(list, 0, &data[0]) == TKUI_OK);
    CHECK(tkui_list_view_get_sort_column(list) == -1);
    context.close = 1;
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_DESCENDING) == TKUI_ERROR_ARGUMENT);
    /* The window is already released after exiting the callback and external lifetime guard. */
    window = tkui_window_create_utf8(app, "empty sort", 240, 180);
    list = tkui_list_box(window);
    CHECK(tkui_list_view_sort(list, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
    CHECK(tkui_list_view_get_sort_column(list) == 0);
    CHECK(tkui_list_view_get_sort_order(list) == TKUI_LIST_VIEW_SORT_ASCENDING);
    list = tkui_list_view(window);
    CHECK(tkui_list_view_add_column_utf8(list, "Name", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Key", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "First", &data[0]) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Second", &data[1]) == TKUI_OK);
    CHECK(tkui_list_view_set_item_text_utf8(list, 0, 1, "Я") == TKUI_OK);
    CHECK(tkui_list_view_set_item_text_utf8(list, 1, 1, "ж") == TKUI_OK);
    {
        int order[] = { 1, 0 };
        CHECK(tkui_list_view_set_column_order(list, order, 2) == TKUI_OK);
    }
    CHECK(tkui_list_view_sort(list, 1, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
    CHECK(tkui_list_view_get_item_data(list, 0) == &data[1]);
    CHECK(tkui_list_view_get_sort_column(list) == 1);
    CHECK(tkui_list_view_set_item_text_utf8(list, 0, 0, "New name") == TKUI_OK);
    CHECK(tkui_list_view_get_sort_column(list) == 1);
    CHECK(tkui_list_view_set_item_text_utf8(list, 0, 1, "а") == TKUI_OK);
    CHECK(tkui_list_view_get_sort_column(list) == -1);
    tkui_window_destroy(window);
}

/** @brief Event sequence counters and a window to check removal from click. */
typedef struct header_events
{
    tkui_window *window;
    int sequence, changes, clicks, column, close;
} header_events;

/**
 * @brief Writes the CHANGE/COLUMN_CLICK order and closes the window if necessary.
 * @param event Borrowed public event, not NULL.
 * @param context Borrowed header_events, not NULL.
 * @return Returns nothing; close only removes the window from COLUMN_CLICK.
 */
static void header_receive(tkui_event_utf8 *event, void *context)
{
    header_events *state = (header_events *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++state->changes;
        state->sequence = state->sequence * 10 + 1;
    }
    else if (event->type == TKUI_COLUMN_CLICK)
    {
        ++state->clicks;
        state->column = event->value;
        state->sequence = state->sequence * 10 + 2;
        if (state->close)
        {
            tkui_window_destroy(state->window);
        }
    }
}

/**
 * @brief Checks for release sorting, events, deadline transitions, capture cancellation and OOM.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the last click event releases the window.
 */
static void headers(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "headers", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_pixel_rect header;
    header_events events = { window, 0, 0, 0, -1, 0 };
    int x, y, clicks, attempt, animate = app->state.animate_controls;
    uint64_t deadline = UINT64_MAX;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_column_utf8(list, "Name", 100, TKUI_TEXT_LEFT) == TKUI_OK);
    app->state.animate_controls = 1;
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "B", NULL) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "A", NULL) == TKUI_OK);
    CHECK(tkui_list_view_set_current_index(list, 0) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, header_receive, &events, NULL) == TKUI_OK);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_list_view_get_header_rect(list, 0, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + 2;
    y = list->state.layout_bounds.top + header.y + 2;
    CHECK(!tkui_list_view_is_sortable(list));
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(!events.clicks && list->state.list.pressed_header == 0);
    CHECK(window->input.captured == list->state.id);
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(deadline != UINT64_MAX && list->list->motion_active);
    CHECK(list_pointer_event(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    CHECK(events.sequence == 2 && events.column == 0 && !events.changes);
    CHECK(tkui_list_view_get_sort_column(list) == -1 && !window->input.captured);
    CHECK(tkui_list_view_set_sortable(list, 1) == TKUI_OK && tkui_list_view_is_sortable(list));
    events.sequence = 0;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    CHECK(events.sequence == 12 && tkui_list_view_get_current_index(list) == 1);
    CHECK(tkui_list_view_get_sort_order(list) == TKUI_LIST_VIEW_SORT_ASCENDING);
    events.sequence = 0;
    CHECK(list_pointer(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    CHECK(events.sequence == 12 &&
          tkui_list_view_get_sort_order(list) == TKUI_LIST_VIEW_SORT_DESCENDING);
    clicks = events.clicks;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(window,
                             x,
                             y + header.height + 8,
                             0,
                             1,
                             TKUI_SDL_BUTTON_LEFT,
                             TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(events.clicks == clicks && !window->input.captured);
    for (attempt = 0; attempt < 3; ++attempt)
    {
        CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
        if (attempt == 0)
        {
            tkui_set_enabled(list, 0);
            tkui_set_enabled(list, 1);
        }
        else if (attempt == 1)
        {
            tkui_set_visible(list, 0);
            tkui_set_visible(list, 1);
        }
        else
        {
            motion_event(window, list, TKUI_SDL_EVENT_FOCUS_LOST);
            window->input.keyboard_active = 1;
        }
        CHECK(list->state.list.pressed_header == -1 && !window->input.captured);
        CHECK(list_pointer_event(
                  window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
        CHECK(events.clicks == clicks);
    }
    events.sequence = 0;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(list_pointer_event(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(events.sequence == 2 && !window->input.captured);
    CHECK(tkui_list_view_get_sort_order(list) == TKUI_LIST_VIEW_SORT_DESCENDING);
    events.close = 1;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    app->state.animate_controls = animate;
}

/**
 * @brief Tests resize with capture, OOM rollback, constraints and double click.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is released after all gestures.
 */
static void column_resize(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "resize", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_pixel_rect header;
    header_events events = { window, 0, 0, 0, -1, 0 };
    tkui_sdl_cursor_kind cursor;
    int x, y, delta, attempt, success = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_column_utf8(list, "First", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Second", 100, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    {
        int order[] = { 1, 0 };
        CHECK(tkui_list_view_set_column_order(list, order, 2) == TKUI_OK);
    }
    CHECK(tkui_on_event_utf8(list, header_receive, &events, NULL) == TKUI_OK);
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(!tkui_list_view_is_columns_resizable(list));
    CHECK(tkui_list_view_set_columns_resizable(list, 1) == TKUI_OK);
    CHECK(tkui_list_view_is_columns_resizable(list));
    CHECK(tkui_list_view_get_header_rect(list, 1, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + header.width;
    y = list->state.layout_bounds.top + header.y + 2;
    delta = tkui_sdl_app_px(window, 32);
    CHECK(list_pointer_event(
              window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(tkui_sdl_app_refresh_cursor(window) == TKUI_OK);
    CHECK(tkui_sdl_window_get_cursor(window->native, &cursor) == TKUI_SDL_OK &&
          cursor == TKUI_SDL_CURSOR_RESIZE_HORIZONTAL);
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list->state.list.pressed_header == 1 && window->input.captured == list->state.id);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        uint64_t revision = list->list->model.revision;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = list_pointer_event(
            window, x + delta, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_list_view_get_column_width(list, 1) == 100);
            CHECK(list->list->view == view && list->list->model.revision == revision);
            CHECK(tkui_test_live_allocations() == live);
        }
        CHECK(window->input.captured == list->state.id);
        CHECK(list->state.list.header_mode == TKUI_SDL_LIST_HEADER_RESIZING);
    }
    CHECK(success && tkui_list_view_get_column_width(list, 1) ==
                         (int)(100 + delta / window->size.display_scale));
    CHECK(tkui_list_view_get_column_width(list, 0) == 80);
    CHECK(list_pointer_event(
              window, x + delta, -20, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(tkui_sdl_app_refresh_cursor(window) == TKUI_OK);
    CHECK(tkui_sdl_window_get_cursor(window->native, &cursor) == TKUI_SDL_OK &&
          cursor == TKUI_SDL_CURSOR_RESIZE_HORIZONTAL);
    CHECK(list_pointer_event(
              window, x + delta, -20, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    CHECK(!events.clicks && !events.changes);
    CHECK(tkui_list_view_get_header_rect(list, 1, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + header.width;
    CHECK(list_pointer(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(!events.clicks && !events.changes);
    CHECK(tkui_list_view_get_column_width(list, 1) != 132);
    CHECK(tkui_list_view_get_header_rect(list, 1, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + header.width;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    motion_event(window, list, TKUI_SDL_EVENT_FOCUS_LOST);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    window->input.keyboard_active = 1;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    tkui_set_enabled(list, 0);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    tkui_set_enabled(list, 1);
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(
              window, -10000, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(tkui_list_view_get_column_width(list, 1) == 1);
    CHECK(list_pointer_event(
              window, 1000000, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(tkui_list_view_get_column_width(list, 1) == 16000);
    CHECK(tkui_list_view_set_columns_resizable(list, 0) == TKUI_OK);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    CHECK(!tkui_list_view_is_columns_resizable(list));
    CHECK(list_pointer_event(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    CHECK(!events.clicks && !events.changes);
    /* Forced DPI checks the conversion of 30 physical pixels into 20 DIP. */
    CHECK(tkui_list_view_set_column_width(list, 1, 100) == TKUI_OK);
    window->size.display_scale = 1.5f;
    CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
    CHECK(tkui_list_view_set_columns_resizable(list, 1) == TKUI_OK);
    CHECK(tkui_list_view_get_header_rect(list, 1, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + header.width;
    y = list->state.layout_bounds.top + header.y + 2;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(
              window, x + 30, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(tkui_list_view_get_column_width(list, 1) == 120);
    CHECK(list_pointer_event(
              window, x + 30, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the horizontal scroll limit and the failed narrowing rollback.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is released, no selection events are created.
 */
static void horizontal_limits(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "scroll limits", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    tkui_system_preferences saved = app->preferences;
    tkui_layout layout = tkui_layout_default();
    tkui_pixel_rect cell;
    int attempt, success = 0, left, events = 0;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(tkui_list_view_add_column_utf8(list, "Wide", 1000, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    CHECK(tkui_list_view_set_current_index(list, 0) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, receive, &events, NULL) == TKUI_OK);
    window->state.visible = window->input.visible = 1;
    app->preferences.wheel_chars = 3;
    CHECK(wheel_event(window, list, 1.0e30f, 0) == TKUI_OK);
    left = list->state.list.left;
    CHECK(left > 0 && tkui_sdl_list_view_left(list->list->view) == left);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_list_view_set_column_width(list, 0, 100);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(list->state.list.left == left && list->list->view == view);
            CHECK(tkui_sdl_list_view_left(view) == left);
            CHECK(tkui_list_view_get_column_width(list, 0) == 1000);
            CHECK(tkui_test_live_allocations() == live);
        }
    }
    CHECK(success && list->state.list.left == 0 && !events);
    CHECK(tkui_list_view_get_cell_rect(list, 0, 0, &cell) == TKUI_OK);
    CHECK(cell.x == 1 && cell.width == tkui_sdl_app_px(window, 100));
    CHECK(tkui_list_view_get_current_index(list) == 0 && tkui_list_view_is_item_selected(list, 0));
    layout.width = 120;
    CHECK(tkui_set_layout(list, &layout) == TKUI_OK);
    CHECK(tkui_list_view_set_column_width(list, 0, 240) == TKUI_OK);
    CHECK(wheel_event(window, list, 1.0e30f, 0) == TKUI_OK && list->state.list.left > 0);
    layout.width = 300;
    CHECK(tkui_set_layout(list, &layout) == TKUI_OK);
    CHECK(!list->state.list.left && !tkui_sdl_list_view_left(list->list->view));
    CHECK(tkui_list_view_set_column_width(list, 0, 1000) == TKUI_OK);
    CHECK(wheel_event(window, list, 1.0e30f, 0) == TKUI_OK && list->state.list.left > 0);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_LIST) == TKUI_OK);
    CHECK(!list->state.list.left);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(wheel_event(window, list, 1.0e30f, 0) == TKUI_OK && list->state.list.left > 0);
    CHECK(tkui_list_view_clear_columns(list) == TKUI_OK);
    CHECK(!list->state.list.left && !events);
    app->preferences = saved;
    tkui_window_destroy(window);
}

/**
 * @brief Checks for drag threshold, atomicity of repositions, undoes and no click/CHANGE.
 * @param app Borrowed UI thread application, not NULL.
 * @return Returns nothing; the window is destroyed, the system override is restored.
 */
static void column_reorder(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "reorder", 360, 240);
    tkui_widget *list = tkui_list_view(window);
    header_events events = { window, 0, 0, 0, -1, 0 };
    tkui_pixel_rect header;
    uint32_t threshold = app->preferences.drag_width;
    int x, y, attempt, success = 0;
    tkui_sdl_cursor_kind cursor;
    CHECK(list);
    if (!list)
    {
        tkui_window_destroy(window);
        return;
    }
    app->preferences.drag_width = 12;
    CHECK(tkui_list_view_add_column_utf8(list, "First", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Second", 80, TKUI_TEXT_CENTER) == TKUI_OK);
    CHECK(tkui_list_view_add_column_utf8(list, "Third", 80, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(tkui_list_view_add_item_utf8(list, "Agy", NULL) == TKUI_OK);
    CHECK(tkui_list_view_set_current_index(list, 0) == TKUI_OK);
    CHECK(tkui_list_view_set_view(list, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
    CHECK(tkui_on_event_utf8(list, header_receive, &events, NULL) == TKUI_OK);
    CHECK(!tkui_list_view_is_columns_reorderable(list));
    CHECK(tkui_list_view_set_columns_reorderable(list, 1) == TKUI_OK);
    CHECK(tkui_list_view_is_columns_reorderable(list));
    window->state.visible = 1;
    window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_list_view_get_header_rect(list, 0, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + 20;
    y = list->state.layout_bounds.top + header.y + 2;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(
              window, x + 11, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(list->state.list.header_mode == TKUI_SDL_LIST_HEADER_PENDING);
    CHECK(list_pointer_event(
              window, x + 12, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(list->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING);
    CHECK(list_key(window, TKUI_SDL_KEY_ESCAPE, 0) == TKUI_OK);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    /* Re-check every failure of publication: UP releases capture even at OOM. */
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_sdl_list_view *view = list->list->view;
        uint64_t revision = list->list->model.revision;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
        CHECK(list_pointer_event(
                  window, 10000, -20, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
              TKUI_OK);
        CHECK(tkui_list_view_get_column_at(list, 0) == 0);
        CHECK(list->state.list.header_target_position == 2);
        CHECK(tkui_sdl_app_refresh_cursor(window) == TKUI_OK);
        CHECK(tkui_sdl_window_get_cursor(window->native, &cursor) == TKUI_SDL_OK &&
              cursor == TKUI_SDL_CURSOR_MOVE);
        tkui_test_fail_allocations_after(attempt);
        status = list_pointer_event(
            window, 10000, -20, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_list_view_get_column_at(list, 0) == 0);
            CHECK(list->list->view == view && list->list->model.revision == revision);
            CHECK(tkui_test_live_allocations() == live);
        }
        CHECK(!window->input.captured && !list->state.list.header_mode);
        CHECK(tkui_list_view_get_current_index(list) == 0);
        CHECK(!events.clicks && !events.changes);
    }
    CHECK(success && tkui_list_view_get_column_at(list, 2) == 0);
    CHECK(tkui_list_view_get_column_at(list, 0) == 1);
    CHECK(tkui_list_view_get_header_rect(list, 0, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + 20;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(
              window, -10000, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    CHECK(list_pointer_event(
              window, -10000, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(tkui_list_view_get_column_at(list, 0) == 0);
    CHECK(tkui_list_view_get_header_rect(list, 0, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + 20;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    motion_event(window, list, TKUI_SDL_EVENT_FOCUS_LOST);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    window->input.keyboard_active = 1;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(tkui_list_view_set_columns_reorderable(list, 0) == TKUI_OK);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    CHECK(!events.clicks && !events.changes);
    app->preferences.drag_width = threshold;
    /* At 150% DPI, the threshold remains physical; resize retains priority on the border. */
    window->size.display_scale = 1.5f;
    CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
    CHECK(tkui_list_view_set_columns_reorderable(list, 1) == TKUI_OK);
    CHECK(tkui_list_view_set_columns_resizable(list, 1) == TKUI_OK);
    CHECK(tkui_list_view_get_header_rect(list, 0, &header) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + header.width;
    y = list->state.layout_bounds.top + header.y + 2;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list->state.list.header_mode == TKUI_SDL_LIST_HEADER_RESIZING);
    CHECK(list_key(window, TKUI_SDL_KEY_ESCAPE, 0) == TKUI_OK);
    x = list->state.layout_bounds.left + header.x + 20;
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) ==
          TKUI_OK);
    CHECK(events.clicks == 1 && !events.changes);
    CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
    CHECK(list_pointer_event(
              window, 10000, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_MOVE) ==
          TKUI_OK);
    tkui_set_enabled(list, 0);
    CHECK(!window->input.captured && !list->state.list.header_mode);
    CHECK(tkui_list_view_get_column_at(list, 0) == 0);
    tkui_window_destroy(window);
}

/** @brief SDL source context checks: snapshot, attach, select, search and sort. */
typedef struct source_fixture
{
    tkui_widget *node;
    tkui_window *window;
    int calls, first, last, close_owner, invalid, empty;
    int count, count_calls, reverse, bad_id, bad_find, close_count;
    int refresh_on_change, activations;
    int blank_row, blank_index;
    int find_calls, find_result, close_find;
    int sort_calls, close_sort;
    tkui_status sort_status;
    tkui_widget *updating_label, *outside_label;
    const char *expected_label_text;
} source_fixture;

/**
 * @brief Checks for re-entry when reading the list and returns borrowed UTF-8.
 * @param index Absolute string of a large virtual model.
 * @param column A logical column; only 0 in the test.
 * @param context Borrowed source_fixture, not NULL.
 * @return UTF-8, NULL for empty cell/blank_index or invalid pointer after close.
 */
static const char *source_text(int index, int column, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    CHECK(column == 0);
    if (!fixture->calls)
    {
        fixture->first = index;
    }
    fixture->last = index;
    ++fixture->calls;
    CHECK(fixture->node->state.list.source_busy);
    CHECK(tkui_list_view_add_item_utf8(fixture->node, "reentrant", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_invalidate_rows(fixture->node, 0, 0) == TKUI_ERROR_ARGUMENT);
    if (fixture->updating_label)
    {
        tkui_widget *label = fixture->updating_label;
        fixture->updating_label = NULL;
        /* The model is needed by the external window transaction or the unfinished setter of the caption itself. */
        CHECK(label->label->pending_view || label->label->changing_text);
        CHECK(!fixture->outside_label->label->pending_view);
        CHECK(tkui_set_text_utf8(label, fixture->expected_label_text) == TKUI_OK);
        CHECK(tkui_set_text_utf8(label, "Changed") == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_set_text_utf8(fixture->outside_label, "Updated") == TKUI_OK);
    }
    if (fixture->close_owner)
    {
        tkui_window_destroy(fixture->window);
        return (const char *)(uintptr_t)1;
    }
    return fixture->empty || (fixture->blank_row && fixture->blank_index == index)
               ? NULL
               : (fixture->invalid ? "\xff" : "Ag");
}

/**
 * @brief Returns classic text, including a check to close the owner from the callback.
 * @param index The absolute index of the virtual string.
 * @param column Bool column 0.
 * @param context Borrowed source_fixture, not NULL.
 * @return Borrowing text or invalid address after close; NULL for empty string.
 */
static const wchar_t *source_text_wide(int index, int column, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    source_text(index, column, context);
    if (fixture->close_owner)
    {
        return (const wchar_t *)(uintptr_t)1;
    }
    return fixture->empty || (fixture->blank_row && fixture->blank_index == index)
               ? NULL
               : (fixture->invalid ? L"\xd800" : L"Ag");
}

/**
 * @brief Checks external source bridge, classic text ownership, OOM and window closure.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; all windows and snapshots are released.
 */
static void source_snapshot(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "source snapshot", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        tkui_sdl_list_view_options options = { 0 };
        tkui_sdl_list_view *view = NULL;
        tkui_sdl_app_sdk_guard guard;
        source_fixture fixture = { 0 };
        size_t baseline;
        int attempt, success = 0;
        CHECK(node);
        if (!node)
        {
            tkui_window_destroy(window);
            continue;
        }
        fixture.node = node;
        fixture.window = window;
        node->list->source.context = &fixture;
        node->list->source.get_text = source_text;
        node->list->source_wide.context = &fixture;
        node->list->source_wide.get_text = source_text_wide;
        node->list->source_count = INT_MAX;
        node->list->source_is_wide = wide;
        node->list->source_selected =
            (tkui_list_source_selection *)tkui_alloc(sizeof(*node->list->source_selected));
        CHECK(node->list->source_selected);
        if (node->list->source_selected)
        {
            node->list->source_selected[0].id = 42;
            node->list->source_selected[0].index = INT_MAX - 10;
            node->list->source_selected_count = 1;
        }
        node->state.list.source_active = 1;
        options.theme = &app->state.effective_theme;
        options.style = &node->state.style;
        options.path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
        options.scale = 1;
        options.width = 160;
        options.height = 120;
        options.row_height = 24;
        options.use_top = 1;
        options.top = INT_MAX - 10;
        options.enabled = 1;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        CHECK(tkui_sdl_app_list_source_view(node, &options, &view) == TKUI_OK);
        CHECK(fixture.calls > 0 && fixture.calls <= 6 && fixture.first == INT_MAX - 10);
        CHECK(!node->state.list.source_busy && node->list->model.count == 0);
        tkui_sdl_list_view_destroy(view);
        /* Check the connection of the adapter to the usual snapshot preparation of the widget. */
        fixture.calls = 0;
        node->state.list.top = INT_MAX - 10;
        CHECK(tkui_sdl_app_list_stage(node, options.theme, 1, 0) == TKUI_OK);
        tkui_sdl_app_list_finish(node, 1);
        CHECK(fixture.calls > 0 && tkui_sdl_list_view_top(node->list->view) == INT_MAX - 10);
        baseline = tkui_test_live_allocations();
        fixture.invalid = 1;
        CHECK(tkui_sdl_app_list_source_view(node, &options, &view) ==
              (wide ? TKUI_ERROR_FORMAT : TKUI_ERROR_ARGUMENT));
        CHECK(!view && !node->state.list.source_busy && tkui_test_live_allocations() == baseline);
        fixture.invalid = 0;
        fixture.empty = 1;
        CHECK(tkui_sdl_app_list_source_view(node, &options, &view) == TKUI_OK);
        tkui_sdl_list_view_destroy(view);
        fixture.empty = 0;
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_sdl_app_list_source_view(node, &options, &view);
            tkui_test_reset_allocations();
            CHECK(!node->state.list.source_busy);
            if (status == TKUI_OK)
            {
                success = 1;
                tkui_sdl_list_view_destroy(view);
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY && !view);
            }
            CHECK(tkui_test_live_allocations() == baseline);
        }
        CHECK(success);
        fixture.close_owner = 1;
        CHECK(tkui_sdl_app_list_source_view(node, &options, &view) == TKUI_ERROR_ARGUMENT);
        CHECK(!view && node->state.dead && !node->state.list.source_busy);
        tkui_sdl_app_sdk_leave(app, guard);
        CHECK(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK);
    }
}

/**
 * @brief Returns the number of outer rows or closes the window during attach/refresh.
 * @param context Borrowed source_fixture, not NULL.
 * @return Cached number of rows, including a negative value for failure check.
 */
static int source_count(void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    ++fixture->count_calls;
    if (fixture->close_count)
    {
        tkui_window_destroy(fixture->window);
    }
    return fixture->count;
}

/**
 * @brief Reads arithmetic ID without string array.
 * @param index Checked index 0..count-1.
 * @param context Borrowed source_fixture, not NULL.
 * @return ID 1..count or 0 to check for contract violation.
 */
static tkui_list_view_item_id source_id(int index, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    CHECK(index >= 0 && index < fixture->count);
    return fixture->bad_id
               ? 0
               : (tkui_list_view_item_id)(fixture->reverse ? fixture->count - index : index + 1);
}

/**
 * @brief Finds the index of the arithmetic ID without bypassing the model.
 * @param id Non-zero ID.
 * @param context Borrowed source_fixture, not NULL.
 * @return Index/-1 or incorrect count to check for failure.
 */
static int source_find(tkui_list_view_item_id id, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    if (fixture->bad_find)
    {
        return fixture->count;
    }
    if (id < 1 || id > (unsigned)fixture->count)
    {
        return -1;
    }
    return fixture->reverse ? fixture->count - (int)id : (int)id - 1;
}

/**
 * @brief Returns the borrowed context as the outer string data.
 * @param index Verified index.
 * @param context Borrowed source_fixture, not NULL.
 * @return Borrowed context; ownership is retained by the test.
 */
static void *source_data(int index, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    CHECK(index >= 0 && index < fixture->count);
    return context;
}

/**
 * @brief Checks public attach/detach/refresh, read and rollback failures.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; releases the windows and test selected snapshots.
 */
static void source_attach(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "attach source", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_sdl_list_view *old_view;
        char text[8];
        wchar_t wide_text[8];
        int attempt, success = 0, count_calls;
        size_t baseline;
        CHECK(node);
        if (!node)
        {
            tkui_window_destroy(window);
            continue;
        }
        fixture.node = node;
        fixture.window = window;
        fixture.count = 3;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_data = classic.get_data = source_data;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        CHECK(tkui_list_view_add_column_utf8(node, "Column", 120, TKUI_TEXT_LEFT) == TKUI_OK);
        CHECK(tkui_list_view_add_item_utf8(node, "owned", NULL) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, 0) == TKUI_OK);
        baseline = tkui_test_live_allocations();
        old_view = node->list->view;
        fixture.count = -1;
        CHECK(tkui_list_view_set_data_source_utf8(node, &source) == TKUI_ERROR_ARGUMENT);
        fixture.count = 3;
        fixture.bad_id = 1;
        CHECK(tkui_list_view_set_data_source_utf8(node, &source) == TKUI_ERROR_ARGUMENT);
        fixture.bad_id = 0;
        fixture.bad_find = 1;
        CHECK(tkui_list_view_set_data_source_utf8(node, &source) == TKUI_ERROR_ARGUMENT);
        fixture.bad_find = 0;
        source.get_text = NULL;
        CHECK(tkui_list_view_set_data_source_utf8(node, &source) == TKUI_ERROR_ARGUMENT);
        source.get_text = source_text;
        CHECK(node->list->view == old_view && tkui_test_live_allocations() == baseline);
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = wide ? tkui_list_view_set_data_source(node, &classic)
                          : tkui_list_view_set_data_source_utf8(node, &source);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(!tkui_list_view_has_data_source(node) && tkui_list_view_count(node) == 1);
                CHECK(tkui_list_view_get_current_index(node) == 0 && node->list->view == old_view);
                CHECK(tkui_test_live_allocations() == baseline);
            }
        }
        CHECK(success && tkui_list_view_has_data_source(node));
        count_calls = fixture.count_calls;
        CHECK(tkui_list_view_count(node) == 3 && fixture.count_calls == count_calls);
        CHECK(tkui_list_view_column_count(node) == 1 &&
              tkui_list_view_get_current_index(node) == -1);
        CHECK(tkui_list_view_get_item_id(node, 2) == 3);
        CHECK(tkui_list_view_find_item_id(node, 2) == 1);
        CHECK(tkui_list_view_find_item_id(node, 99) == -1);
        CHECK(tkui_list_view_get_item_data(node, 2) == &fixture);
        CHECK(tkui_list_view_get_item_text_utf8(node, 1, 0, text, sizeof(text)) == 3);
        CHECK(!strcmp(text, "Ag"));
        CHECK(tkui_list_view_get_item_text(node, 1, 0, wide_text, 8) == 3);
        CHECK(wide_text[0] == L'A' && wide_text[1] == L'g' && !wide_text[2]);
        CHECK(tkui_list_view_add_item_utf8(node, "forbidden", NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_set_current_index(node, 1) == TKUI_OK);
        fixture.count = 4;
        fixture.reverse = 1;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        CHECK(tkui_list_view_count(node) == 4 && tkui_list_view_get_current_index(node) == 2);
        CHECK(tkui_list_view_selected_count(node) == 1 && tkui_list_view_is_item_selected(node, 2));
        old_view = node->list->view;
        baseline = tkui_test_live_allocations();
        fixture.bad_find = 1;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_ERROR_ARGUMENT);
        CHECK(node->list->view == old_view && tkui_list_view_get_current_index(node) == 2);
        CHECK(tkui_test_live_allocations() == baseline);
        fixture.bad_find = 0;
        fixture.count = 5;
        success = 0;
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_refresh_data(node);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(node->list->view == old_view && tkui_list_view_count(node) == 4);
                CHECK(tkui_list_view_get_current_index(node) == 2);
                CHECK(tkui_list_view_is_item_selected(node, 2));
                CHECK(tkui_test_live_allocations() == baseline);
            }
        }
        CHECK(success && tkui_list_view_count(node) == 5 &&
              tkui_list_view_get_current_index(node) == 3);
        CHECK(tkui_list_view_set_data_source_utf8(node, NULL) == TKUI_OK);
        CHECK(!tkui_list_view_has_data_source(node) && !tkui_list_view_count(node));
        CHECK(tkui_list_view_column_count(node) == 1 && !tkui_list_view_selected_count(node));
        fixture.count = INT_MAX;
        fixture.reverse = 0;
        CHECK(tkui_list_view_set_data_source_utf8(node, &source) == TKUI_OK);
        CHECK(tkui_list_view_count(node) == INT_MAX);
        CHECK(tkui_list_view_get_item_id(node, INT_MAX - 1) == INT_MAX);
        CHECK(tkui_list_view_find_item_id(node, INT_MAX) == INT_MAX - 1);
        fixture.close_count = 1;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_ERROR_ARGUMENT);
        /* Closure from text is checked both before publishing attach and in the public getter. */
        window = tkui_window_create_utf8(app, "close from source text", 240, 180);
        node = tkui_list_view(window);
        CHECK(node);
        fixture.node = node;
        fixture.window = window;
        fixture.close_count = 0;
        fixture.close_owner = 1;
        fixture.count = 3;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_ERROR_ARGUMENT);
        window = tkui_window_create_utf8(app, "close from source getter", 240, 180);
        node = tkui_list_view(window);
        CHECK(node);
        fixture.node = node;
        fixture.window = window;
        fixture.close_owner = 0;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        fixture.close_owner = 1;
        CHECK(!tkui_list_view_get_item_text_utf8(node, 0, 0, text, sizeof(text)));
    }
}

/**
 * @brief Changes the captions from the ListView source when repositioning panels.
 * @param app Borrowed live application UI thread, not NULL.
 * @return Returns nothing. The window is released after both captions are verified.
 */
static void source_label_update(tkui_app *app)
{
    tkui_window *window =
        tkui_window_create_utf8(app, "List source during splitter resize", 320, 240);
    tkui_widget *splitter = tkui_splitter(window, TKUI_HORIZONTAL);
    tkui_widget *inside = tkui_label_utf8(splitter, "Inside");
    tkui_widget *list = tkui_list_view(splitter);
    tkui_widget *outside = tkui_label_utf8(window, "Outside");
    tkui_layout layout = tkui_layout_default();
    source_fixture fixture = { 0 };
    tkui_list_view_data_source_utf8 source = { 0 };
    char text[16];
    CHECK(inside && list && outside);
    if (inside && list && outside)
    {
        layout.width = TKUI_FILL;
        layout.height = 120;
        CHECK(tkui_set_layout(splitter, &layout) == TKUI_OK);
        layout.height = 28;
        CHECK(tkui_set_layout(inside, &layout) == TKUI_OK);
        CHECK(tkui_set_layout(outside, &layout) == TKUI_OK);
        fixture.node = list;
        fixture.window = window;
        fixture.count = 1;
        source.context = &fixture;
        source.get_count = source_count;
        source.get_id = source_id;
        source.find_id = source_find;
        source.get_text = source_text;
        CHECK(tkui_list_view_set_data_source_utf8(list, &source) == TKUI_OK);
        fixture.updating_label = inside;
        fixture.expected_label_text = "Inside";
        fixture.outside_label = outside;
        CHECK(tkui_splitter_set_position(splitter, 100) == TKUI_OK);
        CHECK(!fixture.updating_label);
        CHECK(tkui_get_text_utf8(inside, text, sizeof(text)) && !strcmp(text, "Inside"));
        CHECK(tkui_get_text_utf8(outside, text, sizeof(text)) && !strcmp(text, "Updated"));
        /* Changing the natural width itself calls the list during the external setter. */
        layout.width = TKUI_AUTO;
        CHECK(tkui_set_layout(inside, &layout) == TKUI_OK);
        fixture.updating_label = inside;
        fixture.expected_label_text = "Wider than before";
        CHECK(tkui_set_text_utf8(inside, fixture.expected_label_text) == TKUI_OK);
        CHECK(!fixture.updating_label);
    }
    tkui_window_destroy(window);
}

/**
 * @brief Updates the source from CHANGE and takes into account any outdated activation.
 * @param event The borrowed event of the list, not NULL.
 * @param context Borrowed source_fixture with a live node, not NULL.
 * @return Returns nothing; refresh is executed once, without changing the current index.
 */
static void source_refresh_change(tkui_event_utf8 *event, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    if (event->type == TKUI_CHANGE && fixture->refresh_on_change)
    {
        fixture->refresh_on_change = 0;
        CHECK(tkui_list_view_refresh_data(fixture->node) == TKUI_OK);
    }
    if (event->type == TKUI_ACTIVATE)
    {
        ++fixture->activations;
    }
}

/**
 * @brief Checks for external markup, input, large indexes, and transactional snapshot rollback.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; windows are closed also from CHANGE and ACTIVATE.
 */
static void source_selection(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "source selection", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_layout compact = tkui_layout_default();
        tkui_pixel_rect bounds;
        pointer_events pointer_state = { 0 };
        tkui_sdl_list_view *view;
        int events = 0, before, attempt, success = 0, selected[2], x, y, count_calls;
        size_t live;
        CHECK(node);
        if (!node)
        {
            tkui_window_destroy(window);
            continue;
        }
        fixture.node = node;
        fixture.window = window;
        fixture.count = 8;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        compact.height = 70;
        CHECK(tkui_set_layout(node, &compact) == TKUI_OK);
        CHECK(tkui_list_view_set_row_height(node, 20) == TKUI_OK);
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        CHECK(tkui_on_event_utf8(node, receive, &events, NULL) == TKUI_OK);
        view = node->list->view;
        live = tkui_test_live_allocations();
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_set_current_index(node, 7);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY && !events);
                CHECK(tkui_list_view_get_current_index(node) == -1 && !node->state.list.top);
                CHECK(!tkui_list_view_selected_count(node) && node->list->view == view);
                CHECK(!node->list->source_selected && !node->list->reveal_active);
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success && events == 1 && tkui_list_view_is_item_selected(node, 7));
        CHECK(node->state.list.top > 0 && node->state.list.source_current_id == 8);
        CHECK(tkui_list_view_set_current_index(node, 7) == TKUI_OK && events == 1);
        CHECK(tkui_list_view_ensure_visible(node, 0) == TKUI_OK && events == 1);
        CHECK(!node->state.list.top && node->state.list.source_top_id == 1);
        view = node->list->view;
        fixture.bad_id = 1;
        CHECK(tkui_list_view_set_current_index(node, 4) == TKUI_ERROR_ARGUMENT);
        CHECK(node->list->view == view && tkui_list_view_get_current_index(node) == 7);
        fixture.bad_id = 0;
        count_calls = fixture.count_calls;
        window->state.visible = 1;
        window->input.visible = window->input.keyboard_active = 1;
        CHECK(tkui_sdl_input_focus(&window->input, node->state.id) == TKUI_SDL_OK);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_EXTENDED_SELECTION) ==
              TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, 0) == TKUI_OK);
        CHECK(list_key(window, TKUI_SDL_KEY_DOWN, TKUI_SDL_MOD_SHIFT) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 2 && node->state.list.anchor == 0);
        CHECK(list_key(window, TKUI_SDL_KEY_DOWN, TKUI_SDL_MOD_CONTROL) == TKUI_OK);
        CHECK(tkui_list_view_get_current_index(node) == 2 &&
              tkui_list_view_selected_count(node) == 2);
        CHECK(node->state.list.anchor == 0);
        CHECK(list_key(window, ' ', TKUI_SDL_MOD_CONTROL) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 3 && node->state.list.anchor == 2);
        CHECK(tkui_list_view_set_item_selected(node, 6, 1) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 4 && node->state.list.anchor == 6);
        CHECK(tkui_list_view_clear_selection(node) == TKUI_OK);
        CHECK(!tkui_list_view_selected_count(node) && tkui_list_view_get_current_index(node) == 6);
        CHECK(tkui_list_view_select_all(node) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 8 && node->state.list.current == 6);
        CHECK(list_key(window, TKUI_SDL_KEY_HOME, TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT) ==
              TKUI_OK);
        CHECK(node->state.list.current == 0 && node->state.list.anchor == 6);
        CHECK(tkui_list_view_selected_count(node) == 8);
        CHECK(tkui_list_view_set_item_selected(node, 6, 1) == TKUI_OK);
        CHECK(node->state.list.current == 6 && node->state.list.anchor == 6);
        CHECK(tkui_list_view_get_selected_indices(node, selected, 2) == 8);
        CHECK(selected[0] == 0 && selected[1] == 1);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_SINGLE_SELECTION) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 1 && tkui_list_view_is_item_selected(node, 6));
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_MULTIPLE_SELECTION) ==
              TKUI_OK);
        CHECK(tkui_list_view_set_item_selected(node, 1, 1) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 2);
        CHECK(tkui_list_view_set_current_index(node, 6) == TKUI_OK);
        CHECK(tkui_list_view_selected_count(node) == 1);
        CHECK(list_key(window, TKUI_SDL_KEY_UP, 0) == TKUI_OK);
        CHECK(node->state.list.current == 5 && node->state.list.anchor == 5);
        CHECK(tkui_list_view_is_item_selected(node, 6) &&
              !tkui_list_view_is_item_selected(node, 5));
        CHECK(list_key(window, ' ', 0) == TKUI_OK && tkui_list_view_selected_count(node) == 2);
        CHECK(list_key(window, ' ', 0) == TKUI_OK && tkui_list_view_selected_count(node) == 1);
        before = events;
        CHECK(tkui_list_view_set_item_selected(node, 5, 0) == TKUI_OK && events == before);
        CHECK(tkui_list_view_set_item_selected(node, 6, 0) == TKUI_OK);
        CHECK(!tkui_list_view_selected_count(node) && node->state.list.current == 5);
        CHECK(tkui_list_view_set_item_selected(node, 6, 1) == TKUI_OK);
        CHECK(list_key(window, TKUI_SDL_KEY_UP, 0) == TKUI_OK);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_SINGLE_SELECTION) ==
              TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(tkui_list_view_get_selection_mode(node) == TKUI_LIST_VIEW_MULTIPLE_SELECTION);
        CHECK(node->state.list.current == 5 && tkui_list_view_is_item_selected(node, 6));
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_SINGLE_SELECTION) == TKUI_OK);
        CHECK(node->state.list.current == 6);
        CHECK(tkui_list_view_set_item_selected(node, 5, 0) == TKUI_OK);
        CHECK(node->state.list.current == 6);
        CHECK(tkui_list_view_set_item_selected(node, 6, 0) == TKUI_OK);
        CHECK(node->state.list.current == -1 && !node->state.list.source_current_id);
        CHECK(tkui_list_view_set_current_index(node, 6) == TKUI_OK);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_NO_SELECTION) == TKUI_OK);
        CHECK(!tkui_list_view_selected_count(node) && node->state.list.current == 6);
        CHECK(tkui_list_view_set_current_index(node, 4) == TKUI_OK);
        CHECK(!tkui_list_view_selected_count(node) && node->state.list.source_current_id == 5);
        CHECK(tkui_list_view_set_item_selected(node, 4, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(fixture.count_calls == count_calls);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_EXTENDED_SELECTION) ==
              TKUI_OK);
        CHECK(tkui_list_view_ensure_visible(node, 0) == TKUI_OK);
        CHECK(tkui_list_view_get_item_rect(node, 1, &bounds) == TKUI_OK && bounds.height > 0);
        x = node->state.layout_bounds.left + bounds.x + 3;
        y = node->state.layout_bounds.top + bounds.y + 3;
        CHECK(list_pointer(window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
        CHECK(node->state.list.current == 1 && tkui_list_view_is_item_selected(node, 1));
        CHECK(list_pointer_event(
                  window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
        CHECK(tkui_list_view_get_item_rect(node, 2, &bounds) == TKUI_OK && bounds.height > 0);
        y = node->state.layout_bounds.top + bounds.y + 3;
        fixture.refresh_on_change = 1;
        CHECK(tkui_on_event_utf8(node, source_refresh_change, &fixture, NULL) == TKUI_OK);
        CHECK(list_pointer(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
        CHECK(!fixture.refresh_on_change && !fixture.activations && node->state.list.current == 2);
        CHECK(list_pointer_event(
                  window, x, y, 0, 1, TKUI_SDL_BUTTON_LEFT, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
        pointer_state.window = window;
        pointer_state.list = node;
        pointer_state.destroy = 1;
        CHECK(tkui_on_event_utf8(node, pointer_receive, &pointer_state, NULL) == TKUI_OK);
        CHECK(list_pointer(window, x, y, 0, 2, TKUI_SDL_BUTTON_LEFT) == TKUI_OK);
        CHECK(pointer_state.activations == 1 && window->state.dead);

        /* The large model stores only two checks; ensure does not change the current string. */
        window = tkui_window_create_utf8(app, "large source selection", 240, 180);
        node = tkui_list_view(window);
        fixture.node = node;
        fixture.window = window;
        fixture.count = INT_MAX;
        CHECK(tkui_set_layout(node, &compact) == TKUI_OK);
        CHECK(tkui_list_view_set_row_height(node, 20) == TKUI_OK);
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        events = 0;
        CHECK(tkui_on_event_utf8(node, receive, &events, NULL) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, INT_MAX - 1) == TKUI_OK);
        CHECK(node->state.list.source_current_id == INT_MAX);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_EXTENDED_SELECTION) ==
              TKUI_OK);
        CHECK(tkui_list_view_set_item_selected(node, 0, 1) == TKUI_OK);
        CHECK(tkui_list_view_get_selected_indices(node, selected, 2) == 2);
        CHECK(selected[0] == 0 && selected[1] == INT_MAX - 1);
        before = events;
        CHECK(tkui_list_view_ensure_visible(node, INT_MAX - 1) == TKUI_OK);
        CHECK(events == before && node->state.list.current == 0);
        CHECK(tkui_list_view_get_item_rect(node, INT_MAX - 1, &bounds) == TKUI_OK &&
              bounds.height > 0);
        CHECK(node->state.list.source_top_id == (tkui_list_view_item_id)node->state.list.top + 1);
        CHECK(!node->list->model.rows && !node->list->model.count);
        view = node->list->view;
        live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_select_all(node) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(node->list->view == view && tkui_list_view_selected_count(node) == 2);
        CHECK(tkui_test_live_allocations() == live);
        fixture.reverse = 1;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        CHECK(node->state.list.current == INT_MAX - 1 && tkui_list_view_selected_count(node) == 2);
        CHECK(tkui_on_event_utf8(node, search_close, window, NULL) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, 1) == TKUI_OK);
        CHECK(window->state.dead);

        /* Closing from get_text after preparing the selection checks for cancellation of the new array. */
        window = tkui_window_create_utf8(app, "source choice callback close", 240, 180);
        node = tkui_list_view(window);
        fixture.node = node;
        fixture.window = window;
        fixture.count = 8;
        fixture.reverse = 0;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        fixture.close_owner = 1;
        CHECK(tkui_list_view_set_current_index(node, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(window->state.dead);
    }
}

/**
 * @brief Tests for external string updates, partial drawing, OOM, and closure from callback.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; windows and independent buffers are released.
 */
static void source_invalidate(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "invalidate source", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_layout layout = tkui_layout_default();
        tkui_sdl_list_view *view;
        tkui_list_state state;
        tkui_list_source_selection *selected;
        tkui_pixel_rect row;
        tkui_raster_surface surface = { 0 };
        size_t bytes = 240 * 180 * sizeof(uint32_t);
        uint32_t *before = (uint32_t *)calloc(1, bytes);
        uint32_t *after = (uint32_t *)calloc(1, bytes);
        int attempt, success = 0, events = 0, calls;
        CHECK(node && before && after);
        if (!node || !before || !after)
        {
            free(before);
            free(after);
            tkui_window_destroy(window);
            continue;
        }
        CHECK(tkui_list_view_invalidate_rows(node, 0, 0) == TKUI_ERROR_ARGUMENT);
        fixture.node = node;
        fixture.window = window;
        fixture.count = INT_MAX;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        layout.height = 70;
        CHECK(tkui_set_layout(node, &layout) == TKUI_OK);
        CHECK(tkui_list_view_set_row_height(node, 20) == TKUI_OK);
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, 0) == TKUI_OK);
        CHECK(tkui_on_event_utf8(node, receive, &events, NULL) == TKUI_OK);
        state = node->state.list;
        selected = node->list->source_selected;
        view = node->list->view;
        calls = fixture.calls;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_invalidate_rows(node, INT_MAX, 0) == TKUI_OK);
        CHECK(tkui_list_view_invalidate_rows(node, INT_MAX - 1, 1) == TKUI_OK);
        CHECK(tkui_list_view_invalidate_rows(node, -1, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_invalidate_rows(node, INT_MAX, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_invalidate_rows(node, 1, INT_MAX) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_list_view_invalidate_rows(node, 0, -1) == TKUI_ERROR_ARGUMENT);
        tkui_test_reset_allocations();
        CHECK(fixture.calls == calls && node->list->view == view);
        surface.width = surface.stride_pixels = surface.clip.right = 240;
        surface.height = surface.clip.bottom = 180;
        surface.alpha = 0xff000000u;
        surface.pixels = before;
        CHECK(tkui_sdl_list_view_draw(view, &surface, 0) == TKUI_OK);
        fixture.blank_row = 1;
        fixture.blank_index = 0;
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_invalidate_rows(node, 0, 1);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(node->list->view == view && !node->list->pending);
                CHECK(tkui_test_live_allocations() == live);
            }
            CHECK(!memcmp(&state, &node->state.list, sizeof(state)));
            CHECK(node->list->source_selected == selected && !events);
            CHECK(fixture.count_calls == 1);
        }
        CHECK(success && node->list->view != view);
        CHECK(tkui_list_view_get_item_rect(node, 0, &row) == TKUI_OK);
        surface.pixels = after;
        CHECK(tkui_sdl_list_view_draw(node->list->view, &surface, 0) == TKUI_OK);
        CHECK(memcmp(before, after, bytes) != 0);
        /* The redrawing of only the changed line should match the entire new frame. */
        surface.pixels = before;
        surface.clip.left = node->state.layout_bounds.left + row.x;
        surface.clip.top = node->state.layout_bounds.top + row.y;
        surface.clip.right = surface.clip.left + row.width;
        surface.clip.bottom = surface.clip.top + row.height;
        /* The canvas cleans dirty before drawing so that smoothed edges are not overlapped twice. */
        for (attempt = surface.clip.top; attempt < surface.clip.bottom; ++attempt)
        {
            memset(before + attempt * 240 + surface.clip.left, 0, row.width * sizeof(*before));
        }
        CHECK(tkui_sdl_list_view_draw(node->list->view, &surface, 0) == TKUI_OK);
        CHECK(!memcmp(before, after, bytes));
        free(before);
        free(after);
        fixture.blank_row = 0;
        fixture.invalid = 1;
        view = node->list->view;
        CHECK(tkui_list_view_invalidate_rows(node, 0, 1) ==
              (wide ? TKUI_ERROR_FORMAT : TKUI_ERROR_ARGUMENT));
        CHECK(node->list->view == view && !events);
        fixture.invalid = 0;
        CHECK(tkui_list_view_ensure_visible(node, INT_MAX - 1) == TKUI_OK);
        state = node->state.list;
        fixture.calls = 0;
        CHECK(tkui_list_view_invalidate_rows(node, INT_MAX - 1, 1) == TKUI_OK);
        CHECK(fixture.calls > 0 && fixture.calls < 10 && fixture.last == INT_MAX - 1);
        CHECK(!memcmp(&state, &node->state.list, sizeof(state)));
        CHECK(fixture.count_calls == 1 && !events);
        fixture.close_owner = 1;
        CHECK(tkui_list_view_invalidate_rows(node, INT_MAX - 1, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(window->state.dead);
    }
}

/**
 * @brief Checks the exact search parameters and prevents re-entry from callback.
 * @param column A logical column; zero in the test.
 * @param text Borrowed UTF-8; expected string with Cyrillic and supplementary scalar.
 * @param start Start search; test zero.
 * @param prefix Prefix sign; test zero.
 * @param context Borrowed source_fixture, not NULL.
 * @return The index specified by the test, including incorrect values; may close the owner.
 */
static int source_find_text(int column, const char *text, int start, int prefix, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    ++fixture->find_calls;
    CHECK(column == 0 && start == 0 && !prefix && !strcmp(text, "Ж😀"));
    CHECK(fixture->node->state.list.source_busy);
    CHECK(tkui_list_view_refresh_data(fixture->node) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_find_text_utf8(fixture->node, 0, text) == -1);
    CHECK(tkui_app_last_status(fixture->node->state.app) == TKUI_ERROR_ARGUMENT);
    if (fixture->close_find)
    {
        tkui_window_destroy(fixture->window);
    }
    return fixture->find_result;
}

/**
 * @brief Checks the classic search adapter and uses the general callback check.
 * @param column Logical column, zero.
 * @param text Borrowing wchar_t text, not NULL.
 * @param start Starting index, zero.
 * @param prefix Prefix sign, zero.
 * @param context Borrowed source_fixture, not NULL.
 * @return Test index; ownership of the text is not transferred, possible close.
 */
static int source_find_text_wide(
    int column, const wchar_t *text, int start, int prefix, void *context)
{
    CHECK(!wcscmp(text, L"Ж😀"));
    return source_find_text(column, "Ж😀", start, prefix, context);
}

/**
 * @brief Tests the exact search of the external INT_MAX model without scanning its strings.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; windows and temporary conversions are released.
 */
static void source_exact_search(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "source search", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_sdl_list_view *view;
        tkui_list_state state;
        size_t live;
        int calls, count_calls, events = 0, attempt, success = 0;
        CHECK(node);
        if (!node)
        {
            tkui_window_destroy(window);
            continue;
        }
        fixture.node = node;
        fixture.window = window;
        fixture.count = INT_MAX;
        fixture.find_result = INT_MAX - 1;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        calls = fixture.calls;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(fixture.calls == calls && !fixture.find_calls);
        source.find_text = source_find_text;
        classic.find_text = source_find_text_wide;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, 1) == TKUI_OK);
        CHECK(tkui_on_event_utf8(node, receive, &events, NULL) == TKUI_OK);
        view = node->list->view;
        state = node->state.list;
        calls = fixture.calls;
        count_calls = fixture.count_calls;
        live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == (wide ? -1 : INT_MAX - 1));
        CHECK(tkui_app_last_status(app) == (wide ? TKUI_ERROR_MEMORY : TKUI_OK));
        tkui_test_reset_allocations();
        CHECK(fixture.find_calls == (wide ? 0 : 1));
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == INT_MAX - 1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        for (attempt = 0; attempt < 4 && !success; ++attempt)
        {
            int found;
            tkui_test_fail_allocations_after(attempt);
            found = tkui_list_view_find_text(node, 0, L"Ж😀");
            tkui_test_reset_allocations();
            if (found == INT_MAX - 1)
            {
                success = 1;
                CHECK(tkui_app_last_status(app) == TKUI_OK);
            }
            else
            {
                CHECK(found == -1 && tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
            }
            CHECK(tkui_test_live_allocations() == live);
        }
        CHECK(success);
        fixture.find_result = -1;
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        fixture.find_result = -2;
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        fixture.find_result = INT_MAX;
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(!memcmp(&state, &node->state.list, sizeof(state)) && view == node->list->view);
        CHECK(fixture.calls == calls && fixture.count_calls == count_calls && !events);
        CHECK(tkui_test_live_allocations() == live);
        fixture.count = 0;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        calls = fixture.find_calls;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_list_view_find_text_utf8(node, 0, "Ж😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(fixture.find_calls == calls);
        fixture.count = 3;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        fixture.find_result = 1;
        fixture.close_find = 1;
        CHECK(tkui_list_view_find_text(node, 0, L"Ж😀") == -1);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT && window->state.dead);
    }
}

/**
 * @brief Simultaneously searches for multiple captions of a large external model.
 * @param column Logical column, zero.
 * @param text Borrowing UTF-8 prefix after simple fold, not NULL.
 * @param start Starts a cyclic search in the cached count.
 * @param prefix The prefix sign must be non-zero.
 * @param context Borrowed source_fixture, not NULL.
 * @return Matching index/-1; invalid returns -2, close_find closes the window.
 */
static int source_prefix_find(int column, const char *text, int start, int prefix, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    ++fixture->find_calls;
    CHECK(column == 0 && prefix && start >= 0 && start < fixture->count);
    CHECK(tkui_list_view_refresh_data(fixture->node) == TKUI_ERROR_ARGUMENT);
    if (fixture->close_find)
    {
        tkui_window_destroy(fixture->window);
        return 0;
    }
    if (fixture->invalid)
    {
        return -2;
    }
    if (!strcmp(text, "a") || !strcmp(text, "al") || !strcmp(text, "alp"))
    {
        return start == 1 ? 1 : 0;
    }
    if (!strcmp(text, "alpi"))
    {
        return 1;
    }
    if (!strcmp(text, "ж"))
    {
        return start == 3 ? 3 : 2;
    }
    if (!strcmp(text, "жа"))
    {
        CHECK(start == 3);
        return 3;
    }
    if (!strcmp(text, "𐐨"))
    {
        return fixture->count - 1;
    }
    return -1;
}

/**
 * @brief Checks the classic prefix through the common test search callback.
 * @param column Logical column, zero.
 * @param text Borrowing wchar_t prefix up to 63 scalars, not NULL.
 * @param start Checked the search start index.
 * @param prefix Non-zero prefix character.
 * @param context Borrowed source_fixture, not NULL.
 * @return Index/-1 or test error; can close the window.
 */
static int source_prefix_find_wide(
    int column, const wchar_t *text, int start, int prefix, void *context)
{
    char utf8[253];
    CHECK(tkui_wide_to_utf8(text, utf8, sizeof(utf8)) > 0);
    return source_prefix_find(column, utf8, start, prefix, context);
}

/**
 * @brief Checks the text input of the external list, prefix, IME, and transaction rollback errors.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; search windows and resources are released.
 */
static void source_typed_search(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "source typed search", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_prefix_search previous;
        uint64_t deadline = UINT64_MAX, revision;
        int events = 0, attempt, success = 0, calls;
        CHECK(node);
        if (!node)
        {
            tkui_window_destroy(window);
            continue;
        }
        fixture.node = node;
        fixture.window = window;
        fixture.count = INT_MAX;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        source.find_text = source_prefix_find;
        classic.find_text = source_prefix_find_wide;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        window->state.visible = window->input.visible = window->input.keyboard_active = 1;
        CHECK(tkui_sdl_input_focus(&window->input, node->state.id) == TKUI_SDL_OK);
        CHECK(tkui_sdl_app_text_update(window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
        CHECK(tkui_on_event_utf8(node, search_receive, &events, NULL) == TKUI_OK);
        revision = node->list->model.revision;
        previous = node->list->search;
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            size_t live = tkui_test_live_allocations();
            tkui_sdl_list_view *view = node->list->view;
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = list_text_event(window, TKUI_SDL_EVENT_TEXT, "Alpi");
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(!memcmp(&previous, &node->list->search, sizeof(previous)));
                CHECK(node->state.list.current == -1 && node->list->view == view && !events);
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success && node->state.list.current == 1 && events == 1);
        CHECK(node->list->search.length == 4 && node->list->model.revision == revision);
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "ж") == TKUI_OK);
        CHECK(node->state.list.current == 2 && events == 2);
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "Ж") == TKUI_OK);
        CHECK(node->state.list.current == 3 && events == 3);
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "а") == TKUI_OK);
        CHECK(node->list->search.length == 2 && node->state.list.current == 3 && events == 3);
        calls = fixture.find_calls;
        CHECK(list_text_event(window, TKUI_SDL_EVENT_COMPOSITION, "𐐀") == TKUI_OK);
        CHECK(list_key(window, TKUI_SDL_KEY_DOWN, 0) == TKUI_OK);
        CHECK(fixture.find_calls == calls && node->state.list.current == 3);
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "𐐀") == TKUI_OK);
        CHECK(node->state.list.current == INT_MAX - 1 && events == 4);
        CHECK(node->list->search.length == 1 && !node->list->composing);
        previous = node->list->search;
        fixture.invalid = 1;
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "x") == TKUI_ERROR_ARGUMENT);
        CHECK(!memcmp(&previous, &node->list->search, sizeof(previous)) && events == 4);
        fixture.invalid = 0;
        CHECK(fixture.count_calls == 1);
        /* Refresh from CHANGE saves its own prefix reset after publishing the choice. */
        fixture.refresh_on_change = 1;
        CHECK(tkui_on_event_utf8(node, source_refresh_change, &fixture, NULL) == TKUI_OK);
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "A") == TKUI_OK);
        CHECK(node->state.list.current == 0 && !node->list->search.length);
        CHECK(node->list->model.revision != revision && fixture.count_calls == 2);
        source.find_text = NULL;
        classic.find_text = NULL;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        calls = fixture.calls;
        tkui_test_fail_allocations_after(0);
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "Alpi") == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(node->state.list.current == -1 && fixture.calls == calls);
        source.find_text = source_prefix_find;
        classic.find_text = source_prefix_find_wide;
        fixture.count = 0;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        calls = fixture.find_calls;
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "A") == TKUI_OK);
        CHECK(fixture.find_calls == calls && node->state.list.current == -1);
        fixture.count = INT_MAX;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        fixture.close_find = 1;
        CHECK(list_text_event(window, TKUI_SDL_EVENT_TEXT, "A") == TKUI_ERROR_ARGUMENT);
        CHECK(window->state.dead);
    }
}

/**
 * @brief Changes the arithmetic order of the source and checks the re-entry protection.
 * @param column Bool column 0.
 * @param order ASCENDING or DESCENDING.
 * @param context Borrowed source_fixture, not NULL; ownership is not passed.
 * @return The state set; on error, order is retained, close_sort destroys the window.
 */
static tkui_status source_sort(int column, tkui_list_view_sort_order order, void *context)
{
    source_fixture *fixture = (source_fixture *)context;
    CHECK(column == 0 && fixture->node->state.list.source_busy);
    CHECK(tkui_list_view_sort(fixture->node, 0, order) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_refresh_data(fixture->node) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_current_index(fixture->node, 0) == TKUI_ERROR_ARGUMENT);
    ++fixture->sort_calls;
    if (fixture->close_sort)
    {
        tkui_window_destroy(fixture->window);
    }
    if (fixture->sort_status == TKUI_OK)
    {
        fixture->reverse = order == TKUI_LIST_VIEW_SORT_DESCENDING;
    }
    return fixture->sort_status;
}

/**
 * @brief Checks the sorting of both sources, recovery ID, OOM and lifetime.
 * @param app Live application of the current UI thread, not NULL; ownership is not transferred.
 * @return Returns nothing; releases the created windows and checks the snapshots on failures.
 */
static void source_sorting(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "source sorting", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        int attempt, success = 0, calls;
        fixture.node = node;
        fixture.window = window;
        fixture.count = INT_MAX;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_ERROR_ARGUMENT);
        source.sort = classic.sort = source_sort;
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, 2) == TKUI_OK);
        CHECK(tkui_list_view_set_selection_mode(node, TKUI_LIST_VIEW_MULTIPLE_SELECTION) ==
              TKUI_OK);
        CHECK(tkui_list_view_set_item_selected(node, 4, 1) == TKUI_OK);
        fixture.sort_status = TKUI_ERROR_VALIDATION;
        calls = fixture.count_calls;
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_DESCENDING) ==
              TKUI_ERROR_VALIDATION);
        CHECK(fixture.count_calls == calls && !fixture.reverse);
        fixture.sort_status = (tkui_status)999;
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_DESCENDING) == TKUI_ERROR_ARGUMENT);
        fixture.sort_status = TKUI_OK;
        /* After a late OOM, the owner returns the original outer order before repeating. */
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_sdl_list_view *view = node->list->view;
            uint64_t revision = node->list->model.revision;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            fixture.reverse = 0;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_DESCENDING);
            tkui_test_reset_allocations();
            CHECK(!node->state.list.source_busy);
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(node->list->view == view && node->list->model.revision == revision);
                CHECK(node->state.list.current == 4 && tkui_list_view_is_item_selected(node, 4));
                CHECK(tkui_list_view_get_sort_column(node) == -1);
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success && node->state.list.current == INT_MAX - 5);
        CHECK(node->state.list.source_current_id == 5);
        CHECK(tkui_list_view_is_item_selected(node, INT_MAX - 5));
        CHECK(tkui_list_view_get_sort_column(node) == 0);
        CHECK(tkui_list_view_get_sort_order(node) == TKUI_LIST_VIEW_SORT_DESCENDING);
        /* The ID negotiation error preserves the published state and indicator. */
        fixture.bad_find = 1;
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_ERROR_ARGUMENT);
        CHECK(node->state.list.current == INT_MAX - 5);
        CHECK(tkui_list_view_get_sort_order(node) == TKUI_LIST_VIEW_SORT_DESCENDING);
        fixture.bad_find = 0;
        fixture.reverse = 1;
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
        CHECK(node->state.list.current == 4 && tkui_list_view_is_item_selected(node, 4));
        /* Refresh drops the sorting indicator along with the search prefix. */
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        CHECK(tkui_list_view_get_sort_column(node) == -1);
        fixture.count = 0;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        calls = fixture.sort_calls;
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
        CHECK(fixture.sort_calls == calls + 1 && tkui_list_view_count(node) == 0);
        fixture.close_sort = 1;
        CHECK(tkui_list_view_sort(node, 0, TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_ERROR_ARGUMENT);
    }
}

/**
 * @brief Checks both external sources autosize, visible range, OOM and lifetime.
 * @param app Live application UI thread, not NULL; ownership is not transferred.
 * @return Returns nothing; errors preserve width, snapshot, and selection.
 */
static void source_autosize(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        tkui_window *window = tkui_window_create_utf8(app, "source autosize", 240, 180);
        tkui_widget *node = tkui_list_view(window);
        source_fixture fixture = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_style style = { 0 };
        int first, end, attempt, success = 0, width, mode;
        fixture.node = node;
        fixture.window = window;
        fixture.count = INT_MAX;
        source.context = classic.context = &fixture;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        window->size.display_scale = 1.25f;
        style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
        style.padding = 11;
        style.font_size = 24;
        CHECK(tkui_set_style(node, &style) == TKUI_OK);
        CHECK(tkui_list_view_add_column_utf8(node, "Agy Agy Agy", 20, TKUI_TEXT_LEFT) == TKUI_OK);
        CHECK(tkui_list_view_set_view(node, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
        CHECK((wide ? tkui_list_view_set_data_source(node, &classic)
                    : tkui_list_view_set_data_source_utf8(node, &source)) == TKUI_OK);
        CHECK(tkui_list_view_set_current_index(node, INT_MAX - 1) == TKUI_OK);
        tkui_sdl_list_view_visible_rows(node->list->view, &first, &end);
        CHECK(first > INT_MAX - 20 && end == INT_MAX);
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_sdl_list_view *view = node->list->view;
            uint64_t revision = node->list->model.revision;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            fixture.calls = 0;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_autosize_column(node, 0, TKUI_LIST_VIEW_AUTOSIZE_CONTENT);
            tkui_test_reset_allocations();
            CHECK(!node->state.list.source_busy);
            /* Relayout can repeat the shot when changing lanes and rollback after OOM. */
            CHECK(fixture.calls <= 4 * (end - first + 1));
            CHECK(node->state.list.current == INT_MAX - 1);
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(tkui_list_view_get_column_width(node, 0) == 20);
                CHECK(node->list->model.revision == revision && node->list->view == view);
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success && fixture.first == first && fixture.last == end - 1);
        CHECK(fixture.count_calls == 1);
        width = tkui_list_view_get_column_width(node, 0);
        CHECK(width > 1);
        CHECK(tkui_list_view_autosize_column(node, 0, TKUI_LIST_VIEW_AUTOSIZE_HEADER) == TKUI_OK);
        CHECK(tkui_list_view_get_column_width(node, 0) > width);
        width = tkui_list_view_get_column_width(node, 0);
        CHECK(tkui_list_view_autosize_column(node, 0, TKUI_LIST_VIEW_AUTOSIZE_HEADER_AND_CONTENT) ==
              TKUI_OK);
        CHECK(tkui_list_view_get_column_width(node, 0) == width);
        fixture.invalid = 1;
        CHECK(tkui_list_view_autosize_column(node, 0, TKUI_LIST_VIEW_AUTOSIZE_CONTENT) ==
              TKUI_ERROR_FORMAT);
        CHECK(tkui_list_view_get_column_width(node, 0) == width);
        fixture.invalid = 0;
        fixture.count = 0;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        for (mode = 0; mode < 3; ++mode)
        {
            fixture.calls = 0;
            CHECK(tkui_list_view_autosize_column(node, 0, (tkui_list_view_column_autosize)mode) ==
                  TKUI_OK);
            CHECK(!fixture.calls);
            if (mode == TKUI_LIST_VIEW_AUTOSIZE_CONTENT)
            {
                CHECK(tkui_list_view_get_column_width(node, 0) == 1);
            }
        }
        fixture.count = INT_MAX;
        CHECK(tkui_list_view_refresh_data(node) == TKUI_OK);
        fixture.close_owner = 1;
        CHECK(tkui_list_view_autosize_column(node, 0, TKUI_LIST_VIEW_AUTOSIZE_CONTENT) ==
              TKUI_ERROR_ARGUMENT);
    }
}

/**
 * @brief Tests one step of the SDL system queue against two already hosted external lists.
 * @param app Borrowed UI thread application without open windows, not NULL.
 * @return Returns nothing; the wheel reads only the entered rows of the target list.
 */
static void source_wheel_loop(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "scroll sources", 360, 240);
    source_fixture fixtures[2] = { 0 };
    tkui_list_view_data_source_utf8 source = { 0 };
    tkui_layout compact = tkui_layout_default();
    tkui_list_layout metrics;
    SDL_Event wheel = { 0 }, quit = { 0 };
    void *native = NULL;
    int index, first, end, next_first, next_end, page, maximum, expected;
    CHECK(window);
    if (!window)
    {
        return;
    }
    compact.height = 90;
    source.get_count = source_count;
    source.get_id = source_id;
    source.find_id = source_find;
    source.get_text = source_text;
    for (index = 0; index < 2; ++index)
    {
        source_fixture *fixture = &fixtures[index];
        fixture->window = window;
        fixture->node = tkui_list_view(window);
        fixture->count = 80;
        source.context = fixture;
        CHECK(tkui_set_layout(fixture->node, &compact) == TKUI_OK);
        CHECK(tkui_list_view_set_row_height(fixture->node, 20) == TKUI_OK);
        CHECK(tkui_list_view_set_data_source_utf8(fixture->node, &source) == TKUI_OK);
    }
    tkui_window_show(window);
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK && native);
    tkui_sdl_list_view_visible_rows(fixtures[0].node->list->view, &first, &end);
    CHECK(tkui_sdl_list_view_metrics(fixtures[0].node->list->view, &metrics) == TKUI_OK);
    CHECK(first == 0 && end > 1 && !window->state.layout_pending);
    /* First-view service events do not relate to the measured user step. */
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    fixtures[0].calls = fixtures[1].calls = 0;
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.windowID = SDL_GetWindowID((SDL_Window *)native);
    wheel.wheel.y = -1;
    wheel.wheel.mouse_x = (float)(fixtures[0].node->state.layout_bounds.left + 4) *
                          window->size.width / window->size.pixel_width;
    wheel.wheel.mouse_y = (float)(fixtures[0].node->state.layout_bounds.top + 4) *
                          window->size.height / window->size.pixel_height;
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&wheel));
    CHECK(SDL_PushEvent(&quit));
    CHECK(tkui_app_run(app) == 0);
    /* On entry, run rereads the system step size; custom scroll is taken into account. */
    page = (metrics.body.bottom - metrics.body.top) / metrics.row_height;
    maximum = fixtures[0].count - page;
    expected = app->preferences.wheel_lines == UINT32_MAX ? page
               : app->preferences.wheel_lines > (unsigned)maximum
                   ? maximum
                   : (int)app->preferences.wheel_lines;
    tkui_sdl_list_view_visible_rows(fixtures[0].node->list->view, &next_first, &next_end);
    CHECK(next_first == expected);
    first = next_first > end ? next_first : end;
    CHECK(fixtures[0].calls == next_end - first);
    CHECK(!fixtures[0].calls || fixtures[0].first == first);
    CHECK(!fixtures[1].calls);
    tkui_window_destroy(window);
}

/**
 * @brief Performs checks on factories, geometry, source operations, and resources.
 * @return Zero on success; the application and windows are released until leak check.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factory(app);
        lifecycle(app);
        items(app);
        removal(app);
        columns(app);
        autosize(app);
        selection(app);
        search(app);
        batch_selection(app);
        row_height(app);
        keyboard(app);
        pointer(app);
        wheel(app);
        motion(app);
        geometry(app);
        sorting(app);
        headers(app);
        column_resize(app);
        horizontal_limits(app);
        column_reorder(app);
        typed_search(app);
        source_snapshot(app);
        source_attach(app);
        source_label_update(app);
        source_selection(app);
        source_invalidate(app);
        source_exact_search(app);
        source_typed_search(app);
        source_sorting(app);
        source_autosize(app);
        source_wheel_loop(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
