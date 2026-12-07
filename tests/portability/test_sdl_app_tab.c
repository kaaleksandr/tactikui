/** @file test_sdl_app_tab.c @brief Factories, pages and atomic selection of public SDL TabView. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_tab_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL public tab: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/** @brief Borrowed window and callbacks counters, live until the collector is completed. */
typedef struct events
{
    tkui_window *window;
    int changes, destroyed, close;
} events;

/**
 * @brief Checks the numerical payload of the selection and closes the window when reentry is injected.
 * @param event The borrowed UTF-8 event before returning is not NULL.
 * @param context Borrowing events on the test stack are not NULL.
 * @return Returns nothing; the source is held until the external operation is complete.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    events *value = (events *)context;
    if (event->type == TKUI_CHANGE)
    {
        CHECK(event->index == event->value);
        CHECK(tkui_tab_view_get_current_index(event->source) == event->value);
        ++value->changes;
        if (value->close)
        {
            tkui_window_destroy(value->window);
            CHECK(!value->destroyed);
        }
    }
}

/**
 * @brief Accepts context release after the end of an external operation.
 * @param context Borrowing events on the test stack are not NULL.
 * @return Returns nothing; increases destroyed exactly once.
 */
static void dispose(void *context)
{
    ++((events *)context)->destroyed;
}

/**
 * @brief Checks the joint layout and input of the active page with the raw visible.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window closes until returned.
 */
static void model_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tabs", 480, 300);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *first, *second, *editor, *label;
    tkui_layout layout = tkui_layout_default();
    tkui_tab_layout metrics;
    tkui_style style = { 0 };
    int scroll;
    char text[64] = "preserve";
    events value = { window, 0, 0, 0 };
    CHECK(view && !tkui_tab_view_get_count(view) && tkui_tab_view_get_current_index(view) == -1);
    CHECK(tkui_on_event_utf8(view, receive, &value, dispose) == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 200;
    CHECK(tkui_set_layout(view, &layout) == TKUI_OK);
    first = tkui_tab_view_add_item_utf8(view, "Ágy & first");
    second = tkui_tab_view_add_item(view, L"Вторая");
    CHECK(first && second && value.changes == 1 && tkui_tab_view_get_count(view) == 2);
    CHECK(tkui_tab_view_get_item(view, 0) == first && tkui_tab_view_get_item(view, 1) == second);
    CHECK(!tkui_tab_view_get_item(view, -1) && !tkui_tab_view_get_item(view, 2));
    CHECK(tkui_get_text_utf8(first, text, sizeof(text)) == strlen("Ágy & first") + 1);
    CHECK(!strcmp(text, "Ágy & first"));
    CHECK(tkui_get_text(second, NULL, 0) == 7);
    CHECK(!tkui_label_utf8(view, "Invalid direct child"));
    editor = tkui_edit_line_utf8(first, "Page one");
    label = tkui_label_utf8(second, "Ágy second content");
    CHECK(editor && label && first->state.visible && second->state.visible);
    CHECK(first->state.layout_placed && !second->state.layout_placed &&
          !label->state.layout_placed);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(!memcmp(&first->state.layout_bounds, &metrics.content, sizeof(metrics.content)));
    window->state.visible = window->input.visible = 1;
    window->input.keyboard_active = 1;
    tkui_focus(editor);
    CHECK(tkui_has_focus(editor));
    CHECK(tkui_tab_view_set_current_index(view, 1) == TKUI_OK);
    CHECK(value.changes == 2 && tkui_has_focus(view));
    CHECK(!first->state.layout_placed && second->state.layout_placed && label->state.layout_placed);
    CHECK(!tkui_core_tree_visible(&tkui_sdl_app_tree, editor, NULL, NULL));
    CHECK(first->state.visible && second->state.visible);
    CHECK(tkui_tab_view_set_current_index(view, 1) == TKUI_OK && value.changes == 2);
    CHECK(tkui_tab_view_set_current_index(view, -1) == TKUI_OK && value.changes == 3);
    CHECK(!first->state.layout_placed && !second->state.layout_placed);
    CHECK(tkui_tab_view_set_current_index(view, 5) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_set_current_index(view, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(first, "Changed заголовок") == TKUI_OK);
    CHECK(tkui_get_text_utf8(first, text, sizeof(text)) == strlen("Changed заголовок") + 1);
    CHECK(!strcmp(text, "Changed заголовок"));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 27;
    style.padding = 20;
    CHECK(tkui_set_style(first, &style) == TKUI_OK);
    CHECK(tkui_set_text_align(first, TKUI_TEXT_RIGHT) == TKUI_OK);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(!memcmp(&first->state.layout_bounds, &metrics.content, sizeof(metrics.content)));
    CHECK(tkui_sdl_canvas_render(window->canvas, 0xffffffffu, tkui_sdl_app_text_draw, window) ==
          TKUI_SDL_OK);
    value.close = 1;
    CHECK(tkui_tab_view_set_current_index(view, 1) == TKUI_OK);
    CHECK(value.destroyed == 1 && window->state.dead && !window->native);
}

/**
 * @brief Checks every custom factory failure and adds without spending ID/geometry.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; successful attempts end the corresponding loop.
 */
static void allocation_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Failures", 320, 220);
    tkui_widget *view = NULL, *page = NULL;
    tkui_core_rect bounds = window->state.first_child->state.layout_bounds;
    size_t baseline = tkui_test_live_allocations();
    tkui_widget_id id = app->state.last_widget_id;
    int attempt, success = 0;
    for (attempt = 0; attempt < 256; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        view = tkui_tab_view(window);
        tkui_test_reset_allocations();
        if (view)
        {
            success = 1;
            break;
        }
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        CHECK(app->state.last_widget_id == id && tkui_test_live_allocations() == baseline);
        CHECK(!memcmp(&bounds, &window->state.first_child->state.layout_bounds, sizeof(bounds)));
    }
    CHECK(success && view);
    if (!view)
    {
        tkui_window_destroy(window);
        return;
    }
    success = 0;
    id = app->state.last_widget_id;
    baseline = tkui_test_live_allocations();
    bounds = view->state.layout_bounds;
    for (attempt = 0; attempt < 256; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        page = tkui_tab_view_add_item_utf8(view, "First");
        tkui_test_reset_allocations();
        if (page)
        {
            success = 1;
            break;
        }
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        CHECK(app->state.last_widget_id == id && tkui_test_live_allocations() == baseline);
        CHECK(!tkui_tab_view_get_count(view) && tkui_tab_view_get_current_index(view) == -1);
        CHECK(!view->state.first_child && !view->state.last_child);
        CHECK(!memcmp(&bounds, &view->state.layout_bounds, sizeof(bounds)));
    }
    CHECK(success && page);
    tkui_window_destroy(window);
}

/**
 * @brief Checks the closure of the window from the first CHANGE before returning the generated handle.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; factory returns NULL without dangling handle.
 */
static void first_add_close(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "First close", 300, 200);
    tkui_widget *view = tkui_tab_view(window);
    events value = { window, 0, 0, 1 };
    CHECK(tkui_on_event_utf8(view, receive, &value, dispose) == TKUI_OK);
    CHECK(!tkui_tab_view_add_item_utf8(view, "Close"));
    CHECK(value.changes == 1 && value.destroyed == 1 && !window->native);
}

/**
 * @brief Checks the model, current frame and geometry are preserved on each mutation failure.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; after the first success of each type, the window closes.
 */
static void mutation_failures(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 6; ++operation)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Mutation failures", 320, 220);
        tkui_widget *view = tkui_tab_view(window);
        tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
        tkui_widget *second = tkui_tab_view_add_item_utf8(view, "Second");
        tkui_widget *label = tkui_label_utf8(first, "Keep geometry Ágy");
        tkui_sdl_tab_view *snapshot = view->tab->view;
        tkui_core_rect bounds = label->state.layout_bounds;
        tkui_style style = { 0 };
        size_t baseline = tkui_test_live_allocations();
        int attempt, success = 0;
        events value = { window, 0, 0, 0 };
        CHECK(second && label);
        CHECK(tkui_on_event_utf8(view, receive, &value, NULL) == TKUI_OK);
        baseline = tkui_test_live_allocations();
        style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
        style.font_size = 30;
        style.padding = 16;
        for (attempt = 0; attempt < 512; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            if (operation == 0)
            {
                status = tkui_tab_view_set_current_index(view, 1);
            }
            else if (operation == 1)
            {
                status = tkui_set_text_utf8(first, "Replacement / Заголовок");
            }
            else if (operation == 2)
            {
                status = tkui_set_style(first, &style);
            }
            else if (operation == 3)
            {
                status = tkui_tab_view_set_tab_width_mode(view, TKUI_TAB_WIDTH_COMPACT);
            }
            else if (operation == 4)
            {
                status = tkui_tab_view_set_add_button_visible(view, 0);
            }
            else
            {
                status = tkui_tab_view_item_set_closable(first, 0);
            }
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(view->tab->view == snapshot && !view->tab->pending && !view->tab->staged);
            CHECK(tkui_tab_view_get_current_index(view) == 0 && !value.changes);
            CHECK(!strcmp(first->text, "First") && !first->state.style.override_mask);
            CHECK(tkui_tab_view_get_tab_width_mode(view) == TKUI_TAB_WIDTH_EQUAL);
            CHECK(tkui_tab_view_get_add_button_visible(view));
            CHECK(tkui_tab_view_item_get_closable(first));
            CHECK(!memcmp(&bounds, &label->state.layout_bounds, sizeof(bounds)));
            CHECK(tkui_test_live_allocations() == baseline);
        }
        CHECK(success);
        CHECK(value.changes == (operation == 0));
        tkui_window_destroy(window);
    }
}

/**
 * @brief Checks the lane settings, handle types, recalls, and batch publishing.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window closes, no selection events are sent.
 */
static void settings_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Settings", 400, 260);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *page = tkui_tab_view_add_item_utf8(view, "First");
    tkui_sdl_tab_view *snapshot;
    tkui_tab_layout metrics;
    int scroll, mode;
    events value = { window, 0, 0, 0 };
    CHECK(page && tkui_on_event_utf8(view, receive, &value, NULL) == TKUI_OK);
    CHECK(tkui_tab_view_set_tab_width_mode(view, (tkui_tab_width_mode)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_set_tab_width_mode(view, (tkui_tab_width_mode)3) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_set_add_button_visible(page, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_item_set_closable(view, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_set_can_reorder(NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_tab_view_item_get_closable(NULL));
    for (mode = TKUI_TAB_WIDTH_EQUAL; mode <= TKUI_TAB_WIDTH_COMPACT; ++mode)
    {
        CHECK(tkui_tab_view_set_tab_width_mode(view, (tkui_tab_width_mode)mode) == TKUI_OK);
        CHECK(tkui_tab_view_get_tab_width_mode(view) == (tkui_tab_width_mode)mode);
    }
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_tab_view_set_add_button_visible(view, -7) == TKUI_OK);
    CHECK(tkui_tab_view_get_add_button_visible(view) == 1);
    CHECK(tkui_tab_view_item_set_closable(page, 0) == TKUI_OK);
    CHECK(!tkui_tab_view_item_get_closable(page));
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(metrics.add.right > metrics.add.left);
    snapshot = view->tab->view;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_tab_view_set_add_button_visible(view, 1) == TKUI_OK);
    CHECK(tkui_tab_view_item_set_closable(page, 0) == TKUI_OK);
    CHECK(tkui_tab_view_set_can_reorder(view, -1) == TKUI_OK);
    CHECK(tkui_tab_view_get_can_reorder(view) == 1);
    CHECK(tkui_tab_view_set_can_reorder(view, 0) == TKUI_OK);
    CHECK(!tkui_tab_view_get_can_reorder(view));
    tkui_test_reset_allocations();
    CHECK(view->tab->view == snapshot && !value.changes);
    CHECK(tkui_tab_view_item_set_closable(page, 9) == TKUI_OK);
    CHECK(tkui_tab_view_item_get_closable(page) == 1);
    CHECK(tkui_tab_view_set_add_button_visible(view, 0) == TKUI_OK);
    CHECK(!tkui_tab_view_get_add_button_visible(view));
    tkui_window_destroy(window);
}

/**
 * @brief Checks the package, hides the high tab and resizes its font before arrange.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; frame and content retain the agreed bounds.
 */
static void batch_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Batch", 400, 260);
    tkui_widget *view, *first, *second;
    tkui_style style = { 0 };
    tkui_tab_layout metrics;
    int scroll;
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    view = tkui_tab_view(window);
    first = tkui_tab_view_add_item_utf8(view, "First");
    second = tkui_tab_view_add_item_utf8(view, "Second");
    CHECK(first && second && tkui_label_utf8(second, "Ágy page"));
    CHECK(tkui_tab_view_set_current_index(view, 1) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE;
    style.font_size = 34;
    CHECK(tkui_set_style(second, &style) == TKUI_OK);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(second->state.layout_placed && !first->state.layout_placed);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(!memcmp(&metrics.content, &second->state.layout_bounds, sizeof(metrics.content)));
    tkui_set_visible(second, 0);
    CHECK(!second->state.layout_placed);
    tkui_set_visible(second, 1);
    CHECK(second->state.layout_placed);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(!memcmp(&metrics.content, &second->state.layout_bounds, sizeof(metrics.content)));
    CHECK(!view->tab->pending && !view->tab->staged && !view->tab->layout_staged);
    tkui_window_destroy(window);
}

/** @brief The state of the order check; the callback can delete the page or close the window. */
typedef struct page_events
{
    tkui_window *window;
    int reordered, changes, from, to, action;
} page_events;

/**
 * @brief Checks committed order and re-entry from delete/replace events.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowed page_events on the test stack, not NULL.
 * @return Returns nothing; on action deletes the page or closes the window.
 */
static void receive_pages(tkui_event_utf8 *event, void *context)
{
    page_events *value = (page_events *)context;
    if (event->type == TKUI_TAB_REORDERED)
    {
        ++value->reordered;
        CHECK(event->value == value->from && event->index == value->to);
    }
    else if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
        CHECK(event->value == event->index);
        CHECK(tkui_tab_view_get_current_index(event->source) == event->index);
    }
    else
    {
        return;
    }
    if (value->action == 1)
    {
        value->action = 0;
        CHECK(tkui_tab_view_remove_item(event->source, 0) == TKUI_OK);
    }
    else if (value->action == 2)
    {
        tkui_window_destroy(value->window);
    }
}

/**
 * @brief Checks the order, document selection, borders, package and active editor when deleted.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window and all child resources are released.
 */
static void page_operations(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Page operations", 480, 300);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
    tkui_widget *second = tkui_tab_view_add_item_utf8(view, "Second");
    tkui_widget *third = tkui_tab_view_add_item_utf8(view, "Third");
    tkui_widget *editor = tkui_edit_line_utf8(second, "Active IME editor");
    page_events value = { window, 0, 0, 0, 2, 0 };
    CHECK(first && second && third && editor);
    CHECK(tkui_on_event_utf8(view, receive_pages, &value, NULL) == TKUI_OK);
    CHECK(tkui_tab_view_move_item(view, -1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_move_item(view, 0, 3) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_remove_item(view, 3) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_remove_item(first, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_set_current_index(view, 1) == TKUI_OK);
    window->state.visible = window->input.visible = 1;
    window->input.keyboard_active = 1;
    tkui_focus(editor);
    CHECK(tkui_has_focus(editor));
    CHECK(tkui_tab_view_set_can_reorder(view, 0) == TKUI_OK);
    CHECK(tkui_tab_view_move_item(view, 0, 2) == TKUI_OK);
    CHECK(value.reordered == 1 && value.changes == 1);
    CHECK(tkui_tab_view_get_item(view, 0) == second && tkui_tab_view_get_item(view, 2) == first);
    CHECK(view->state.last_child == first && !first->state.next);
    CHECK(tkui_tab_view_get_current_index(view) == 0 && tkui_has_focus(editor));
    value.from = 2;
    value.to = 0;
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_tab_view_move_item(view, 2, 0) == TKUI_OK);
    CHECK(tkui_tab_view_get_current_index(view) == 1);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(tkui_tab_view_get_item(view, 0) == first && view->state.last_child == third);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_tab_view_move_item(view, 1, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(value.reordered == 2);
    CHECK(tkui_tab_view_item_set_closable(second, 0) == TKUI_OK);
    CHECK(tkui_tab_view_remove_item(view, 1) == TKUI_OK);
    CHECK(tkui_tab_view_get_count(view) == 2 && tkui_has_focus(view));
    CHECK(tkui_tab_view_get_current_index(view) == 1 && value.changes == 2);
    CHECK(tkui_tab_view_get_item(view, 1) == third);
    CHECK(tkui_tab_view_remove_item(view, 0) == TKUI_OK);
    CHECK(tkui_tab_view_get_current_index(view) == 0 && value.changes == 3);
    CHECK(view->state.first_child == third && view->state.last_child == third);
    CHECK(tkui_tab_view_set_current_index(view, -1) == TKUI_OK);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_tab_view_remove_item(view, 0) == TKUI_OK);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(!view->state.first_child && !view->state.last_child);
    CHECK(!tkui_tab_view_get_count(view) && tkui_tab_view_get_current_index(view) == -1);
    CHECK(value.changes == 4);
    CHECK(tkui_tab_view_add_item_utf8(view, "Recreated"));
    CHECK(tkui_tab_view_get_current_index(view) == 0 && value.changes == 5);
    tkui_window_destroy(window);
}

/**
 * @brief Retrieves all delete/replace failures while preserving the tree, frame, and editor.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; a successful attempt completes each cycle, leaks are checked.
 */
static void page_failures(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 4; ++operation)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Page rollback", 400, 300);
        tkui_widget *view = tkui_tab_view(window);
        tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
        tkui_widget *second = tkui_tab_view_add_item_utf8(view, "Second");
        tkui_widget *editor = tkui_edit_line_utf8(first, "Keep editor");
        tkui_sdl_tab_view *snapshot = view->tab->view;
        tkui_core_rect bounds = editor->state.layout_bounds;
        tkui_tab_view_state state = view->state.tab_view;
        size_t baseline;
        int attempt, success = 0;
        page_events value = { window, 0, 0, 0, 1, 0 };
        char text[32];
        CHECK(second && tkui_on_event_utf8(view, receive_pages, &value, NULL) == TKUI_OK);
        if (operation >= 2)
        {
            CHECK(tkui_window_begin_update(window) == TKUI_OK);
        }
        baseline = tkui_test_live_allocations();
        for (attempt = 0; attempt < 512; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = operation % 2 ? tkui_tab_view_remove_item(view, 0)
                                   : tkui_tab_view_move_item(view, 0, 1);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(view->tab->view == snapshot && !view->tab->pending && !view->tab->staged);
            CHECK(!memcmp(&state, &view->state.tab_view, sizeof(state)));
            CHECK(!memcmp(&bounds, &editor->state.layout_bounds, sizeof(bounds)));
            CHECK(view->state.first_child == first && first->state.next == second);
            CHECK(view->state.last_child == second && !second->state.next);
            CHECK(!first->state.dead);
            CHECK(tkui_get_text_utf8(editor, text, sizeof(text)) == sizeof("Keep editor"));
            CHECK(!strcmp(text, "Keep editor"));
            CHECK(!value.changes && !value.reordered);
        }
        CHECK(success);
        CHECK(value.changes == operation % 2 && value.reordered == !(operation % 2));
        if (operation >= 2)
        {
            CHECK(tkui_window_end_update(window) == TKUI_OK);
        }
        tkui_window_destroy(window);
    }
}

/**
 * @brief Checks for deletion from REORDERED and closure from CHANGE after a document is changed.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; holding the external operation prevents use-after-free.
 */
static void page_reentry(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Reentrant pages", 400, 300);
    tkui_widget *view = tkui_tab_view(window);
    page_events value = { window, 0, 0, 0, 1, 1 };
    CHECK(tkui_tab_view_add_item_utf8(view, "First"));
    CHECK(tkui_tab_view_add_item_utf8(view, "Second"));
    CHECK(tkui_on_event_utf8(view, receive_pages, &value, NULL) == TKUI_OK);
    CHECK(tkui_tab_view_move_item(view, 0, 1) == TKUI_OK);
    CHECK(tkui_tab_view_get_count(view) == 1 && value.reordered == 1 && value.changes == 1);
    value.action = 2;
    CHECK(tkui_tab_view_remove_item(view, 0) == TKUI_OK);
    CHECK(window->state.dead && !window->native && value.changes == 2);
}

/**
 * @brief Checks for strict encoding, icon ownership, and short buffers.
 * @param app A non-null, live application on its UI thread.
 * @return Does not return anything; window, icons, and screenshots are released before returning.
 */
static void icon_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Icons", 400, 260);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *page = tkui_tab_view_add_item_utf8(view, "Ágy page");
    char source[] = "Ж😀";
    char buffer[32] = "preserve";
    wchar_t wide[32] = L"preserve";
    wchar_t invalid[] = { (wchar_t)0xd800, 0 };
    tkui_sdl_tab_view *snapshot;
    events value = { window, 0, 0, 0 };
    CHECK(tkui_on_event_utf8(view, receive, &value, NULL) == TKUI_OK);
    CHECK(tkui_tab_view_item_get_icon_text_utf8(page, NULL, 0) == 1);
    CHECK(tkui_tab_view_item_get_icon_text(page, NULL, 0) == 1);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(NULL, "A") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(view, "A") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(page, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(page, "\xc0\x80") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_item_set_icon_text(page, invalid) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(page, source) == TKUI_OK);
    source[0] = 'X';
    CHECK(tkui_tab_view_item_get_icon_text_utf8(page, buffer, 1) == sizeof("Ж😀"));
    CHECK(!strcmp(buffer, "preserve"));
    CHECK(tkui_tab_view_item_get_icon_text_utf8(page, buffer, sizeof(buffer)) == sizeof("Ж😀"));
    CHECK(!strcmp(buffer, "Ж😀"));
    CHECK(tkui_tab_view_item_get_icon_text(page, wide, 1) == (sizeof(wchar_t) == 2 ? 4u : 3u));
    CHECK(!wcscmp(wide, L"preserve"));
    CHECK(tkui_tab_view_item_get_icon_text(page, wide, 32) == (sizeof(wchar_t) == 2 ? 4u : 3u));
    CHECK(!wcscmp(wide, L"Ж😀"));
    snapshot = view->tab->view;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(page, "Ж😀") == TKUI_OK);
    CHECK(tkui_tab_view_item_get_icon_text_utf8(page, NULL, 0) == sizeof("Ж😀"));
    tkui_test_reset_allocations();
    CHECK(view->tab->view == snapshot);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_tab_view_item_set_icon_text(page, L"Ágy") == TKUI_OK);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(tkui_tab_view_item_get_icon_text_utf8(page, buffer, sizeof(buffer)) == sizeof("Ágy"));
    CHECK(!strcmp(buffer, "Ágy"));
    CHECK(tkui_tab_view_item_set_icon_text_utf8(page, "") == TKUI_OK);
    CHECK(tkui_tab_view_item_get_icon_text_utf8(page, buffer, sizeof(buffer)) == 1 && !buffer[0]);
    CHECK(!value.changes);
    CHECK(tkui_tab_view_item_set_icon_text_utf8(page, "Ж") == TKUI_OK);
    CHECK(tkui_tab_view_remove_item(view, 0) == TKUI_OK);
    tkui_window_destroy(window);
}

/**
 * @brief Retrieves UTF-8/classic icon failures in normal mode and in window package.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; failed attempts save the icon, frame, and foreign geometry.
 */
static void icon_failures(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 4; ++operation)
    {
        tkui_window *window = tkui_window_create_utf8(app, "Icon rollback", 400, 260);
        tkui_widget *view = tkui_tab_view(window);
        tkui_widget *page = tkui_tab_view_add_item_utf8(view, "Page");
        tkui_widget *label = tkui_label_utf8(page, "Keep geometry Ágy");
        tkui_sdl_tab_view *snapshot;
        tkui_core_rect bounds = label->state.layout_bounds;
        size_t baseline;
        int attempt, success = 0;
        char *previous;
        CHECK(tkui_tab_view_item_set_icon_text_utf8(page, "Ж") == TKUI_OK);
        previous = page->tab_icon;
        snapshot = view->tab->view;
        if (operation >= 2)
        {
            CHECK(tkui_window_begin_update(window) == TKUI_OK);
        }
        baseline = tkui_test_live_allocations();
        for (attempt = 0; attempt < 512; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = operation % 2 ? tkui_tab_view_item_set_icon_text(page, L"Ágy😀")
                                   : tkui_tab_view_item_set_icon_text_utf8(page, "Ágy😀");
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(page->tab_icon == previous && !strcmp(page->tab_icon, "Ж"));
            CHECK(view->tab->view == snapshot && !view->tab->pending && !view->tab->staged);
            CHECK(!memcmp(&bounds, &label->state.layout_bounds, sizeof(bounds)));
        }
        CHECK(success);
        if (operation >= 2)
        {
            CHECK(tkui_window_end_update(window) == TKUI_OK);
        }
        tkui_window_destroy(window);
    }
}

/**
 * @brief Passes the key to the real router with SDK guard and callback resource retention.
 * @param window A live UI thread window, not NULL; callback can close it.
 * @param key The semantic SDL key code.
 * @param modifiers The CONTROL/SHIFT/ALT/SUPER mask.
 * @param up A non-zero value means KEY_UP.
 * @param repeat A non-zero value means autorepeat.
 * @return The result of the handler; the router and collector are checked before returning.
 */
static tkui_status send_key(
    tkui_window *window, uint32_t key, unsigned modifiers, int up, int repeat)
{
    tkui_app *app = window->state.app;
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event.type = up ? TKUI_SDL_EVENT_KEY_UP : TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.modifiers = modifiers;
    event.repeat = repeat;
    event.window = window->native;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/** @brief Command counters; action specifies the tree change from the request handler. */
typedef struct keyboard_events
{
    tkui_window *window;
    int changes, adds, closes, action;
} keyboard_events;

/**
 * @brief Checks add/close requests and allows the source to be removed from the callback.
 * @param event The borrowed UTF-8 event before returning is not NULL.
 * @param context Borrowing keyboard_events until the end of external dispatch, not NULL.
 * @return It returns nothing; requests themselves do not change the page model.
 */
static void receive_keyboard(tkui_event_utf8 *event, void *context)
{
    keyboard_events *value = (keyboard_events *)context;
    if (event->type == TKUI_TAB_ADD_REQUESTED)
    {
        CHECK(!event->value && event->index == -1);
        ++value->adds;
        if (value->action == 1)
        {
            CHECK(tkui_tab_view_add_item_utf8(event->source, "Added from request"));
        }
    }
    else if (event->type == TKUI_TAB_CLOSE_REQUESTED)
    {
        CHECK(event->value == event->index && event->index >= 0);
        ++value->closes;
        if (value->action == 1)
        {
            CHECK(tkui_tab_view_remove_item(event->source, event->index) == TKUI_OK);
        }
    }
    else if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
    }
    else
    {
        return;
    }
    if (value->action == 2)
    {
        tkui_window_destroy(value->window);
    }
}

/**
 * @brief Checks navigation bars, shortcuts of children, autorepeat, cancel and callbacks of requests.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; all commands are sent through the real SDL router.
 */
static void keyboard_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Keyboard tabs", 400, 300);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
    tkui_widget *second = tkui_tab_view_add_item_utf8(view, "Disabled");
    tkui_widget *third = tkui_tab_view_add_item_utf8(view, "Third");
    tkui_widget *editor = tkui_edit_line_utf8(first, "Shortcut owner");
    keyboard_events value = { window, 0, 0, 0, 0 };
    CHECK(third && tkui_on_event_utf8(view, receive_keyboard, &value, NULL) == TKUI_OK);
    tkui_set_enabled(second, 0);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    tkui_focus(view);
    CHECK(tkui_has_focus(view));
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, 0, 0, 0) == TKUI_OK);
    CHECK(view->state.tab_view.focus == 2 && tkui_tab_view_get_current_index(view) == 0);
    CHECK(!value.changes);
    CHECK(send_key(window, TKUI_SDL_KEY_ENTER, 0, 0, 0) == TKUI_OK);
    CHECK(tkui_tab_view_get_current_index(view) == 2 && value.changes == 1);
    CHECK(send_key(window, TKUI_SDL_KEY_ENTER, 0, 0, 1) == TKUI_OK && value.changes == 1);
    CHECK(send_key(window, ' ', 0, 1, 0) == TKUI_OK && view->state.tab_view.key_pressed);
    CHECK(send_key(window, TKUI_SDL_KEY_ENTER, 0, 1, 0) == TKUI_OK);
    CHECK(!view->state.pressed && !view->state.tab_view.key_pressed);
    CHECK(send_key(window, TKUI_SDL_KEY_END, 0, 0, 0) == TKUI_OK);
    CHECK(view->state.tab_view.focus == TKUI_CORE_TAB_ADD);
    CHECK(send_key(window, ' ', 0, 0, 0) == TKUI_OK && value.adds == 1);
    CHECK(send_key(window, ' ', 0, 0, 1) == TKUI_OK && value.adds == 1);
    CHECK(send_key(window, TKUI_SDL_KEY_ESCAPE, 0, 0, 0) == TKUI_OK);
    CHECK(!view->state.pressed && !view->state.tab_view.key_pressed);
    CHECK(send_key(window, TKUI_SDL_KEY_HOME, 0, 0, 0) == TKUI_OK);
    CHECK(view->state.tab_view.focus == 0 && tkui_tab_view_get_current_index(view) == 2);
    CHECK(send_key(window, ' ', 0, 0, 0) == TKUI_OK);
    CHECK(tkui_tab_view_get_current_index(view) == 0 && value.changes == 2);
    tkui_focus(editor);
    CHECK(!view->state.tab_view.key_pressed && !view->state.pressed);
    CHECK(send_key(window, TKUI_SDL_KEY_TAB, TKUI_SDL_MOD_CONTROL, 0, 0) == TKUI_OK);
    CHECK(tkui_tab_view_get_current_index(view) == 2 && tkui_has_focus(view));
    CHECK(send_key(window, TKUI_SDL_KEY_TAB, TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SHIFT, 0, 0) ==
          TKUI_OK);
    CHECK(tkui_tab_view_get_current_index(view) == 0);
    CHECK(tkui_tab_view_item_set_closable(first, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_F4, TKUI_SDL_MOD_CONTROL, 0, 0) == TKUI_OK);
    CHECK(!value.closes);
    CHECK(tkui_tab_view_item_set_closable(first, 1) == TKUI_OK);
    value.action = 1;
    CHECK(send_key(window, TKUI_SDL_KEY_F4, TKUI_SDL_MOD_CONTROL, 0, 0) == TKUI_OK);
    CHECK(value.closes == 1 && tkui_tab_view_get_count(view) == 2);
    tkui_set_visible(third, 0);
    CHECK(send_key(window, TKUI_SDL_KEY_HOME, 0, 0, 0) == TKUI_OK);
    CHECK(view->state.tab_view.focus == TKUI_CORE_TAB_ADD);
    CHECK(send_key(window, ' ', 0, 0, 0) == TKUI_OK);
    CHECK(value.adds == 2 && tkui_tab_view_get_count(view) == 3);
    CHECK(send_key(window, ' ', 0, 1, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_END, 0, 0, 0) == TKUI_OK);
    value.action = 2;
    CHECK(send_key(window, TKUI_SDL_KEY_ENTER, 0, 0, 0) == TKUI_OK);
    CHECK(window->state.dead && !window->native && value.adds == 3);
}

/**
 * @brief Switches OOM navigation and activation with preserving focus, selection and CPU frame.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; a successful transition completes each cycle.
 */
static void keyboard_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Keyboard rollback", 260, 220);
    tkui_widget *view = tkui_tab_view(window);
    tkui_sdl_tab_view *snapshot;
    int operation;
    CHECK(tkui_tab_view_add_item_utf8(view, "First long header"));
    CHECK(tkui_tab_view_add_item_utf8(view, "Second long header"));
    CHECK(tkui_tab_view_add_item_utf8(view, "Third long header"));
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    tkui_focus(view);
    for (operation = 0; operation < 2; ++operation)
    {
        tkui_tab_view_state previous = view->state.tab_view;
        size_t baseline = tkui_test_live_allocations();
        int attempt, success = 0;
        snapshot = view->tab->view;
        for (attempt = 0; attempt < 512; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = send_key(window, operation ? TKUI_SDL_KEY_ENTER : TKUI_SDL_KEY_RIGHT, 0, 0, 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&previous, &view->state.tab_view, sizeof(previous)));
            CHECK(view->tab->view == snapshot && !view->tab->pending);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(!view->state.pressed && tkui_has_focus(view));
        }
        CHECK(success && view->state.tab_view.focus == 1);
        CHECK(tkui_tab_view_get_current_index(view) == operation);
    }
    CHECK(send_key(window, TKUI_SDL_KEY_ENTER, 0, 1, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_END, 0, 0, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_LEFT, 0, 0, 0) == TKUI_OK);
    CHECK(view->state.tab_view.focus == 2 && view->state.tab_view.current == 1);
    {
        tkui_tab_layout metrics;
        int scroll, x, found = 0;
        CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
        CHECK(metrics.overflow && scroll > 0);
        for (x = metrics.viewport.left; x < metrics.viewport.right; ++x)
        {
            int close;
            if (tkui_sdl_tab_view_hit(view->tab->view, x, metrics.strip.top + 2, &close) == 2)
            {
                found = 1;
                break;
            }
        }
        CHECK(found);
    }
    tkui_window_destroy(window);
}

/**
 * @brief Passes the mouse to the real router with the tree retention and collector check.
 * @param window A live UI thread window, not NULL; callback can close it.
 * @param type MOVE/DOWN/UP or window cancel event.
 * @param x The horizontal coordinate of the framebuffer in pixels.
 * @param y The vertical coordinate of the framebuffer in pixels.
 * @return The handler output; the left button is used.
 */
static tkui_status send_pointer(tkui_window *window, tkui_sdl_event_type type, int x, int y)
{
    tkui_app *app = window->state.app;
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = (float)x * window->size.width / window->size.pixel_width;
    event.y = (float)y * window->size.height / window->size.pixel_height;
    event.window = window->native;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Finds the visible part of the target by the real hit test CPU-snapshot.
 * @param view A live TabView with a placed bar, not NULL.
 * @param target Index or service objective.
 * @param close Required closure attribute.
 * @param x Required output of horizontal coordinate in pixels.
 * @param y Required output of vertical coordinate in pixels.
 * @return 1 if target found, otherwise 0; no memory is allocated.
 */
static int pointer_target(tkui_widget *view, int target, int close, int *x, int *y)
{
    tkui_tab_layout metrics;
    int scroll;
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    *y = (metrics.strip.top + metrics.strip.bottom) / 2;
    for (*x = metrics.strip.left; *x < metrics.strip.right; ++*x)
    {
        int actual;
        if (tkui_sdl_tab_view_hit(view->tab->view, *x, *y, &actual) == target && actual == close)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Checks selection for DOWN, release requests, capture, undo and change tree from events.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the test uses the real router and the common runner transitions.
 */
static void pointer_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Pointer tabs", 600, 300);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
    tkui_widget *second = tkui_tab_view_add_item_utf8(view, "Second");
    keyboard_events value = { window, 0, 0, 0, 0 };
    uint64_t now = tkui_sdl_ticks(), deadline;
    int x, y;
    CHECK(second && tkui_on_event_utf8(view, receive_keyboard, &value, NULL) == TKUI_OK);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    CHECK(pointer_target(view, 1, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(value.changes == 1 && tkui_tab_view_get_current_index(view) == 1);
    CHECK(tkui_has_focus(view) && window->input.captured == view->state.id);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(!view->state.pressed && !window->input.captured && !value.closes && !value.adds);
    CHECK(pointer_target(view, 1, 1, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x + 50, y + 100) == TKUI_OK);
    CHECK(!value.closes && !window->input.captured);
    CHECK(pointer_target(view, 1, 1, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(tkui_tab_view_move_item(view, 1, 0) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(!value.closes && !window->input.captured);
    CHECK(pointer_target(view, 0, 1, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    tkui_set_enabled(view, 0);
    CHECK(!view->state.pressed && !window->input.captured);
    tkui_set_enabled(view, 1);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(!value.closes);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    tkui_set_visible(view, 0);
    CHECK(!view->state.pressed && !window->input.captured);
    tkui_set_visible(view, 1);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(!value.closes);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_ESCAPE, 0, 0, 0) == TKUI_OK);
    CHECK(!view->state.pressed && !window->input.captured);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(!value.closes);
    value.action = 1;
    CHECK(pointer_target(view, 0, 1, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(value.closes == 1 && tkui_tab_view_get_count(view) == 1);
    CHECK(tkui_tab_view_get_item(view, 0) == first);
    CHECK(pointer_target(view, TKUI_CORE_TAB_ADD, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK && !value.adds);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(value.adds == 1 && tkui_tab_view_get_count(view) == 2);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, -1, -1) == TKUI_OK);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, now + 1000, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !view->tab->motion_active);
    value.action = 2;
    CHECK(pointer_target(view, TKUI_CORE_TAB_ADD, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(window->state.dead && !window->native && value.adds == 2);
}

/**
 * @brief Selects the mouse selection failures and checks the closure from CHANGE on click.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; each failure saves the document, frame, and memory balance.
 */
static void pointer_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Pointer rollback", 600, 300);
    tkui_widget *view = tkui_tab_view(window);
    keyboard_events value = { window, 0, 0, 0, 0 };
    tkui_sdl_tab_view *snapshot;
    size_t baseline;
    int x, y, attempt, success = 0;
    CHECK(tkui_tab_view_add_item_utf8(view, "First"));
    CHECK(tkui_tab_view_add_item_utf8(view, "Second"));
    CHECK(tkui_on_event_utf8(view, receive_keyboard, &value, NULL) == TKUI_OK);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    tkui_focus(view);
    CHECK(pointer_target(view, 1, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x, y) == TKUI_OK);
    snapshot = view->tab->view;
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 512; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_tab_view_get_current_index(view) == 0 && !value.changes);
        CHECK(view->tab->view == snapshot && !view->tab->pending);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(!view->state.pressed && !window->input.captured);
    }
    CHECK(success && value.changes == 1);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    value.action = 2;
    CHECK(pointer_target(view, 0, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(window->state.dead && !window->native && value.changes == 2);
}

/**
 * @brief Passes the fractional wheel steps to the real router with the tree retention.
 * @param window Live UI thread window, not NULL.
 * @param x The horizontal coordinate of the framebuffer in pixels.
 * @param y The vertical coordinate of the framebuffer in pixels.
 * @param dx Steps to the right; infinite values are ignored by the component.
 * @param dy Steps up; negative values scroll the bar to the right.
 * @return Frame preparation result or OK when ignoring the wheel.
 */
static tkui_status send_wheel(tkui_window *window, int x, int y, float dx, float dy)
{
    tkui_app *app = window->state.app;
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.x = (float)x * window->size.width / window->size.pixel_width;
    event.y = (float)y * window->size.height / window->size.pixel_height;
    event.delta_x = dx;
    event.delta_y = dy;
    event.window = window->native;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks the track steps, their repetition and the saving of the resources of the open page.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; scrolling does not change the selected document.
 */
static void scroll_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Scrolling tabs", 300, 240);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *label;
    tkui_label_view *page_text;
    tkui_tab_layout metrics;
    uint64_t now, deadline;
    int index, scroll, x, y;
    for (index = 0; index < 8; ++index)
    {
        CHECK(tkui_tab_view_add_item_utf8(view, "Long document header"));
    }
    CHECK(tkui_tab_view_set_tab_width_mode(view, TKUI_TAB_WIDTH_SIZE_TO_CONTENT) == TKUI_OK);
    label = tkui_label(view->state.first_child, L"Agjp");
    CHECK(label);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    tkui_focus(view);
    page_text = label->label->view;
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(metrics.overflow);
    x = metrics.viewport.left + 2;
    y = (metrics.strip.top + metrics.strip.bottom) / 2;
    /* The header of the wider viewport could be expanded to the right when changing the width mode. */
    CHECK(send_wheel(window, x, y, -1000000, 0) == TKUI_OK);
    CHECK(!view->state.tab_view.scroll);
    CHECK(send_wheel(window, x, y, 0, -0.5f) == TKUI_OK);
    CHECK(!view->state.tab_view.scroll && view->tab->wheel_y == 0.5);
    CHECK(send_wheel(window, x, y, 0, -0.5f) == TKUI_OK);
    CHECK(view->state.tab_view.scroll == tkui_sdl_app_px(window, 120));
    CHECK(label->label->view == page_text);
    scroll = view->state.tab_view.scroll;
    CHECK(send_wheel(window, x, metrics.content.top + 1, 0, -1) == TKUI_OK);
    CHECK(view->state.tab_view.scroll == scroll);
    CHECK(send_wheel(window, x, y, -1, 0) == TKUI_OK);
    CHECK(!view->state.tab_view.scroll);
    CHECK(pointer_target(view, TKUI_CORE_TAB_NEXT, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    scroll = view->state.tab_view.scroll;
    CHECK(scroll > 0 && view->tab->repeat_at);
    now = view->tab->repeat_at;
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, now, &deadline) == TKUI_OK);
    CHECK(view->state.tab_view.scroll > scroll && view->tab->repeat_at == now + 100);
    CHECK(deadline <= now + 100);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x, y + 100) == TKUI_OK);
    CHECK(!view->tab->repeat_at);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x, y) == TKUI_OK);
    CHECK(view->tab->repeat_at);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    CHECK(!view->tab->repeat_at && !window->input.captured);
    CHECK(send_wheel(window, x, y, 1000000, 0) == TKUI_OK);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    CHECK(scroll == metrics.total_width - (metrics.viewport.right - metrics.viewport.left));
    CHECK(send_wheel(window, x, y, -1000000, 0) == TKUI_OK);
    CHECK(!view->state.tab_view.scroll && tkui_tab_view_get_current_index(view) == 0);
    CHECK(pointer_target(view, TKUI_CORE_TAB_NEXT, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    tkui_set_enabled(view, 0);
    CHECK(!view->tab->repeat_at && !window->input.captured);
    tkui_set_enabled(view, 1);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, -1, -1) == TKUI_OK);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, tkui_sdl_ticks() + 1000, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    tkui_window_destroy(window);
}

/**
 * @brief Tests independent drag thresholds, tab rearrangement, and gesture undo.
 * @param app A non-null, live application on its UI thread.
 * @return It returns nothing; the hit test and the gesture go through the real router.
 */
static void drag_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Dragging tabs", 640, 240);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
    tkui_widget *second = tkui_tab_view_add_item_utf8(view, "Second");
    uint32_t saved_width = app->preferences.drag_width;
    uint32_t saved_height = app->preferences.drag_height;
    int x, y, target_x, target_y;
    CHECK(second && tkui_tab_view_set_can_reorder(view, 1) == TKUI_OK);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    CHECK(pointer_target(view, 0, 0, &x, &y));
    CHECK(pointer_target(view, 1, 0, &target_x, &target_y));
    /* The permissible vertical shake shall not cause the transfer to begin prematurely. */
    app->preferences.drag_width = 4;
    app->preferences.drag_height = 12;
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x + 3, y + 11) == TKUI_OK);
    CHECK(!view->state.tab_view.dragging);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x + 4, y) == TKUI_OK);
    CHECK(view->state.tab_view.dragging);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, target_x, target_y) == TKUI_OK);
    CHECK(view->state.tab_view.dragging);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, target_x, target_y) == TKUI_OK);
    CHECK(tkui_tab_view_get_item(view, 1) == first && tkui_tab_view_get_item(view, 0) == second);
    CHECK(tkui_tab_view_get_current_index(view) == 1 && !window->input.captured);
    CHECK(tkui_tab_view_set_can_reorder(view, 0) == TKUI_OK);
    CHECK(pointer_target(view, 1, 0, &x, &y));
    CHECK(pointer_target(view, 0, 0, &target_x, &target_y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, target_x, target_y) == TKUI_OK);
    CHECK(!view->state.tab_view.dragging);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, target_x, target_y) == TKUI_OK);
    CHECK(tkui_tab_view_get_item(view, 1) == first);
    CHECK(tkui_tab_view_set_can_reorder(view, 1) == TKUI_OK);
    /* Reaching the upper limit of the threshold triggers the gesture even with a high threshold on X. */
    app->preferences.drag_width = 12;
    app->preferences.drag_height = 4;
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x - 11, y - 3) == TKUI_OK);
    CHECK(!view->state.tab_view.dragging);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, x, y - 4) == TKUI_OK);
    CHECK(view->state.tab_view.dragging);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, target_x, target_y) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_ESCAPE, 0, 0, 0) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, target_x, target_y) == TKUI_OK);
    CHECK(tkui_tab_view_get_item(view, 1) == first && !window->input.captured);
    app->preferences.drag_width = saved_width;
    app->preferences.drag_height = saved_height;
    tkui_window_destroy(window);
}

/**
 * @brief Retrieves scroll failures and checks for replay stops when memory is low.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; failures preserve offset, remains, frame, and memory balance.
 */
static void scroll_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Scroll rollback", 300, 240);
    tkui_widget *view = tkui_tab_view(window);
    tkui_sdl_tab_view *snapshot;
    tkui_tab_layout metrics;
    size_t baseline;
    int index, x, y, scroll, attempt, success = 0;
    for (index = 0; index < 6; ++index)
    {
        CHECK(tkui_tab_view_add_item_utf8(view, "Long header"));
    }
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    tkui_focus(view);
    CHECK(tkui_sdl_tab_view_metrics(view->tab->view, &metrics, &scroll) == TKUI_OK);
    x = metrics.viewport.left + 2;
    y = (metrics.strip.top + metrics.strip.bottom) / 2;
    CHECK(send_wheel(window, x, y, -1000000, 0) == TKUI_OK);
    CHECK(send_wheel(window, x, y, 0, -0.5f) == TKUI_OK);
    snapshot = view->tab->view;
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 1024; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = send_wheel(window, x, y, 0, -0.5f);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(!view->state.tab_view.scroll && view->tab->wheel_y == 0.5);
        CHECK(view->tab->view == snapshot && !view->tab->pending);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(success);
    CHECK(pointer_target(view, TKUI_CORE_TAB_NEXT, 0, &x, &y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(view->tab->repeat_at);
    snapshot = view->tab->view;
    scroll = view->state.tab_view.scroll;
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_app_motion_frame(window, view->tab->repeat_at, NULL) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(view->state.tab_view.scroll == scroll && view->tab->view == snapshot);
    CHECK(!view->tab->repeat_at && tkui_test_live_allocations() == baseline);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, x, y) == TKUI_OK);
    tkui_window_destroy(window);
}

/**
 * @brief Checks drag failure and window destruction from the successful repositioning event.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; with OOM, order and frame are preserved, capture is removed.
 */
static void drag_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Drag rollback", 640, 240);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *first = tkui_tab_view_add_item_utf8(view, "First");
    tkui_sdl_tab_view *snapshot;
    page_events value = { window, 0, 0, 0, 1, 0 };
    size_t baseline;
    int x, y, target_x, target_y;
    CHECK(tkui_tab_view_add_item_utf8(view, "Second"));
    CHECK(tkui_tab_view_set_can_reorder(view, 1) == TKUI_OK);
    CHECK(tkui_on_event_utf8(view, receive_pages, &value, NULL) == TKUI_OK);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    CHECK(pointer_target(view, 0, 0, &x, &y));
    CHECK(pointer_target(view, 1, 0, &target_x, &target_y));
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, target_x, target_y) == TKUI_OK);
    snapshot = view->tab->view;
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, target_x, target_y) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_tab_view_get_item(view, 0) == first && !value.reordered);
    CHECK(view->tab->view == snapshot && tkui_test_live_allocations() == baseline);
    CHECK(!window->input.captured && !view->state.tab_view.dragging);
    value.action = 2;
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_DOWN, x, y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_MOVE, target_x, target_y) == TKUI_OK);
    CHECK(send_pointer(window, TKUI_SDL_EVENT_POINTER_UP, target_x, target_y) == TKUI_OK);
    CHECK(window->state.dead && !window->native && value.reordered == 1);
}

/**
 * @brief Checks for only palette changes in the finished tab snapshot and atomic failure.
 * @param app Borrowed UI thread application, not NULL; theme restored after test.
 * @return Returns nothing, checks for snapshot updates without changing page and selection.
 */
static void palette_change(tkui_app *app)
{
    tkui_theme saved = tkui_app_theme(app), light, dark;
    tkui_window *window;
    tkui_widget *tabs, *page;
    tkui_sdl_tab_view *snapshot;
    CHECK(tkui_theme_from_preset(&light, TKUI_THEME_TURQUOISE, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
    CHECK(tkui_theme_from_preset(&dark, TKUI_THEME_TURQUOISE, TKUI_THEME_MODE_DARK) == TKUI_OK);
    CHECK(tkui_app_set_theme(app, &light) == TKUI_OK);
    if (app->state.high_contrast)
    {
        /* In HC, the system palette intentionally suppresses the usual light/dark preset switch. */
        CHECK(tkui_app_set_theme(app, &saved) == TKUI_OK);
        return;
    }
    window = tkui_window_create_utf8(app, "Tab palette", 420, 220);
    tabs = window ? tkui_tab_view(window) : NULL;
    page = tabs ? tkui_tab_view_add_item_utf8(tabs, "Document") : NULL;
    CHECK(window && tabs && page);
    if (page)
    {
        snapshot = tabs->tab->view;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_app_set_theme(app, &dark) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(tabs->tab->view == snapshot);
        CHECK(tabs->tab->theme.background == light.background);
        CHECK(tkui_app_set_theme(app, &dark) == TKUI_OK);
        CHECK(tabs->tab->view != snapshot);
        CHECK(tabs->tab->theme.background == dark.background);
        CHECK(tkui_tab_view_get_current_index(tabs) == 0);
        CHECK(tkui_tab_view_get_item(tabs, 0) == page);
    }
    if (window)
    {
        tkui_window_destroy(window);
    }
    CHECK(tkui_app_set_theme(app, &saved) == TKUI_OK);
}

/**
 * @brief Runs public checks with a real SDL window and a self-memory check.
 * @return 0 on success, otherwise 1; the attachment is destroyed before leak testing.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        model_cases(app);
        allocation_cases(app);
        first_add_close(app);
        mutation_failures(app);
        settings_cases(app);
        batch_cases(app);
        page_operations(app);
        page_failures(app);
        page_reentry(app);
        icon_cases(app);
        icon_failures(app);
        keyboard_cases(app);
        keyboard_failures(app);
        pointer_cases(app);
        pointer_failures(app);
        scroll_cases(app);
        drag_cases(app);
        scroll_failures(app);
        drag_failures(app);
        palette_change(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
