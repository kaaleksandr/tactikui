/** @file test_sdl_app_tree_edit.c @brief Sessions, failures and input of the SDL TreeView inline editor. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Logs a contract violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The row number of the baseline condition.
 * @return Returns nothing; increases failures and prints diagnostics on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL tree edit: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/** @brief Borrowing handles and injecting callbacks before destroying the window. */
typedef struct fixture
{
    tkui_window *window;
    tkui_widget *tree;
    int root, item, other;
    int starting, validating, finished, cancelled, changes;
    int reject_start, reject_value, alter_text, alter_tree, close_type;
} fixture;

/**
 * @brief Checks ID/snapshot events and injects veto, text/model change or closure.
 * @param event The borrowed event before returning, not NULL.
 * @param context The borrowed fixture before the window is destroyed is not NULL.
 * @return Returns nothing; callbacks cannot re-enter session operations.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    fixture *value = (fixture *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
        return;
    }
    if (event->type != TKUI_TREE_EDIT_STARTING && event->type != TKUI_TREE_VALIDATING &&
        event->type != TKUI_TREE_EDIT_FINISHED)
    {
        return;
    }
    CHECK(event->value == value->item && event->index == value->item && event->text);
    CHECK(tkui_tree_view_begin_edit(value->tree, value->item) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_commit_edit(value->tree) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_cancel_edit(value->tree) == TKUI_ERROR_ARGUMENT);
    if (event->type == TKUI_TREE_EDIT_STARTING)
    {
        ++value->starting;
        event->cancel = value->reject_start;
    }
    else if (event->type == TKUI_TREE_VALIDATING)
    {
        ++value->validating;
        event->cancel = value->reject_value;
        if (value->alter_text)
        {
            CHECK(tkui_set_text_utf8(tkui_tree_view_get_edit_control(value->tree), "changed") ==
                  TKUI_OK);
        }
    }
    else
    {
        ++value->finished;
        value->cancelled += !!event->cancel;
        CHECK(tkui_tree_view_get_edit_item(value->tree) == -1);
        CHECK(!tkui_tree_view_get_edit_control(value->tree)->state.visible);
    }
    if (value->alter_tree)
    {
        CHECK(tkui_tree_view_set_item_text_utf8(value->tree, value->item, "external") == TKUI_OK);
    }
    if (value->close_type == (int)event->type)
    {
        tkui_window_destroy(value->window);
    }
}

/**
 * @brief Checks the classic wchar_t payload against the same UTF-8 event rules.
 * @param event Borrowing classic event before returning, not NULL.
 * @param context Borrowed fixture, not NULL.
 * @return Returns nothing; brings cancel back after checking.
 */
static void receive_wide(tkui_event *event, void *context)
{
    tkui_event_utf8 converted = { 0 };
    char text[256];
    if (event->type != TKUI_TREE_EDIT_STARTING && event->type != TKUI_TREE_VALIDATING &&
        event->type != TKUI_TREE_EDIT_FINISHED)
    {
        return;
    }
    CHECK(tkui_wide_to_utf8(event->text, text, sizeof(text)));
    converted.type = event->type;
    converted.source = event->source;
    converted.value = event->value;
    converted.index = event->index;
    converted.text = text;
    converted.cancel = event->cancel;
    receive(&converted, context);
    event->cancel = converted.cancel;
}

/**
 * @brief Creates a hidden branch and includes the real router test window.
 * @param app A non-null, live application on its UI thread.
 * @param value A reset fixture, not NULL; gets borrowed handles.
 * @return Returns nothing; the window is owned by the app, the data node borrows the value.
 */
static void setup(tkui_app *app, fixture *value)
{
    value->window = tkui_window_create_utf8(app, "Tree inline", 320, 180);
    value->tree = tkui_tree_view(value->window);
    value->root = tkui_tree_view_add_item_utf8(value->tree, -1, "root", NULL);
    value->item = tkui_tree_view_add_item_utf8(value->tree, value->root, "Ágy / исходное", value);
    value->other = tkui_tree_view_add_item_utf8(value->tree, -1, "other", NULL);
    CHECK(value->item >= 0 && value->other >= 0);
    CHECK(tkui_tree_view_set_editable(value->tree, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_checkboxes(value->tree, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_check_state(value->tree, value->item, TKUI_TREE_MIXED) == TKUI_OK);
    CHECK(tkui_tree_view_set_current_item(value->tree, value->other) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->tree, receive, value, NULL) == TKUI_OK);
    value->window->state.visible = value->window->input.visible = 1;
    value->window->input.keyboard_active = 1;
}

/**
 * @brief Reads the model caption entirely and compares it to the expected UTF-8.
 * @param value Borrowed live fixture, not NULL.
 * @param expected Strict UTF-8 with zero, not NULL.
 * @return Returns nothing; the read does not change the editor.
 */
static void caption(fixture *value, const char *expected)
{
    char text[256];
    CHECK(tkui_tree_view_get_item_text_utf8(value->tree, value->item, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, expected));
}

/**
 * @brief Checks STARTING/veto, geometry, validation, commit/cancel and node independence.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is destroyed when the session closes.
 */
static void lifecycle(tkui_app *app)
{
    fixture value = { 0 };
    tkui_widget *editor;
    tkui_core_rect text;
    setup(app, &value);
    CHECK(tkui_tree_view_is_editable(value.tree));
    text.left = 1;
    text.top = 2;
    text.right = 3;
    text.bottom = 4;
    CHECK(tkui_sdl_tree_view_text_rect(value.tree->tree->view, value.item, &text) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(text.left == 1 && text.top == 2 && text.right == 3 && text.bottom == 4);
    CHECK(!tkui_tree_view_get_edit_control(value.tree));
    value.reject_start = 1;
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_ERROR_VALIDATION);
    CHECK(!tkui_tree_view_get_edit_control(value.tree));
    value.reject_start = 0;
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    editor = tkui_tree_view_get_edit_control(value.tree);
    CHECK(editor && editor->state.visible && editor->state.layout_placed);
    CHECK(tkui_tree_view_is_expanded(value.tree, value.root));
    CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item);
    CHECK(tkui_tree_view_get_current_item(value.tree) == value.other && value.changes == 0);
    CHECK(tkui_sdl_tree_view_text_rect(value.tree->tree->view, value.item, &text) == TKUI_OK);
    CHECK(!memcmp(&text, &editor->state.layout_bounds, sizeof(text)));
    CHECK(value.window->input.focused == editor->state.id);
    CHECK(tkui_set_text_utf8(editor, "Обновлено 🚀") == TKUI_OK);
    value.reject_value = 1;
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item && editor->state.visible);
    caption(&value, "Ágy / исходное");
    value.reject_value = 0;
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_OK);
    caption(&value, "Обновлено 🚀");
    CHECK(value.finished == 1 && !value.cancelled && !value.changes);
    CHECK(tkui_tree_view_get_item_data(value.tree, value.item) == &value);
    CHECK(tkui_tree_view_get_check_state(value.tree, value.item) == TKUI_TREE_MIXED);
    CHECK(tkui_tree_view_get_current_item(value.tree) == value.other);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "discard") == TKUI_OK);
    CHECK(tkui_tree_view_cancel_edit(value.tree) == TKUI_OK);
    caption(&value, "Обновлено 🚀");
    CHECK(value.finished == 2 && value.cancelled == 1);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_tree_view_set_editable(value.tree, 0) == TKUI_OK);
    CHECK(value.finished == 3 && value.cancelled == 2);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_set_editable(value.tree, 1) == TKUI_OK);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_text_utf8(value.tree, value.item, "programmatic") == TKUI_OK);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1 && value.finished == 3);
    caption(&value, "programmatic");
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_tree_view_begin_update(value.tree) == TKUI_OK);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1 && value.finished == 3);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_end_update(value.tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_text(value.tree, value.item, L"Classic 🚀") == TKUI_OK);
    CHECK(tkui_on_event(value.tree, receive_wide, &value, NULL) == TKUI_OK);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_tree_view_cancel_edit(value.tree) == TKUI_OK);
    CHECK(value.finished == 4);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks for changes in text/model from events, session generation and window closure.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; each script frees its own window.
 */
static void callbacks(tkui_app *app)
{
    fixture value = { 0 };
    int phase;
    setup(app, &value);
    value.alter_tree = 1;
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1);
    caption(&value, "external");
    value.alter_tree = 0;
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    value.alter_text = 1;
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item);
    caption(&value, "external");
    value.alter_text = 0;
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_OK);
    caption(&value, "changed");
    tkui_window_destroy(value.window);
    for (phase = 0; phase < 3; ++phase)
    {
        fixture closing = { 0 };
        setup(app, &closing);
        closing.close_type = phase == 0   ? TKUI_TREE_EDIT_STARTING
                             : phase == 1 ? TKUI_TREE_VALIDATING
                                          : TKUI_TREE_EDIT_FINISHED;
        if (!phase)
        {
            CHECK(tkui_tree_view_begin_edit(closing.tree, closing.item) == TKUI_ERROR_ARGUMENT);
        }
        else
        {
            CHECK(tkui_tree_view_begin_edit(closing.tree, closing.item) == TKUI_OK);
            CHECK(tkui_tree_view_commit_edit(closing.tree) ==
                  (phase == 1 ? TKUI_ERROR_ARGUMENT : TKUI_OK));
        }
    }
}

/**
 * @brief Checks the opening of the deep branch caption beyond the horizontal edge of the viewport.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; reveal stores current, data, and independent markers.
 */
static void horizontal_reveal(tkui_app *app)
{
    fixture value = { 0 };
    int first, second, previous;
    setup(app, &value);
    first = tkui_tree_view_add_item_utf8(value.tree, value.root, "level 1", NULL);
    second = tkui_tree_view_add_item_utf8(value.tree, first, "level 2", NULL);
    CHECK(tkui_tree_view_move_item(value.tree, value.item, second, -1) == TKUI_OK);
    CHECK(tkui_tree_view_set_indentation(value.tree, 200) == TKUI_OK);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(value.tree->state.tree_view.left > 0);
    CHECK(tkui_tree_view_get_edit_control(value.tree)->state.layout_placed);
    CHECK(tkui_tree_view_get_current_item(value.tree) == value.other);
    previous = value.tree->state.tree_view.left;
    CHECK(tkui_tree_view_cancel_edit(value.tree) == TKUI_OK);
    CHECK(tkui_tree_view_set_current_item(value.tree, value.root) == TKUI_OK);
    CHECK(value.tree->state.tree_view.left < previous);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks all begin/commit failures, caption savings, and recommits.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the allocator is restored before the window is released.
 */
static void allocation_failures(tkui_app *app)
{
    int attempt, success = 0;
    fixture value = { 0 };
    for (attempt = 0; attempt < 512 && !success; ++attempt)
    {
        fixture opening = { 0 };
        tkui_status status;
        setup(app, &opening);
        CHECK(tkui_tree_view_ensure_visible(opening.tree, opening.item) == TKUI_OK);
        tkui_test_fail_allocations_after(attempt);
        status = tkui_tree_view_begin_edit(opening.tree, opening.item);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_tree_view_get_edit_item(opening.tree) == -1);
            caption(&opening, "Ágy / исходное");
            CHECK(!opening.finished && !opening.changes);
        }
        tkui_window_destroy(opening.window);
    }
    CHECK(success);
    setup(app, &value);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_set_text_utf8(tkui_tree_view_get_edit_control(value.tree), "committed") == TKUI_OK);
    success = 0;
    for (attempt = 0; attempt < 512 && !success; ++attempt)
    {
        tkui_sdl_tree_view *view = value.tree->tree->view;
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_tree_view_commit_edit(value.tree);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            caption(&value, "Ágy / исходное");
            CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item && !value.finished);
            CHECK(value.tree->tree->view == view);
            CHECK(tkui_tree_view_get_edit_control(value.tree)->edit->focused);
        }
    }
    CHECK(success && value.finished == 1 && !value.cancelled && !value.changes);
    caption(&value, "committed");
    tkui_window_destroy(value.window);
}

/**
 * @brief Passes F2/Enter/Escape, text or preedit to the real router under the application guards.
 * @param window Live test window, not NULL.
 * @param key Command key; 0 for TEXT, UINT32_MAX for COMPOSITION, UINT32_MAX-1 for wheel.
 * @param text Borrowed UTF-8 before returning either NULL for the command.
 * @return Controller status; borrowed text is not released.
 */
static tkui_status input(tkui_window *window, uint32_t key, const char *text)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    event.window = window->native;
    event.type = text ? (key == UINT32_MAX ? TKUI_SDL_EVENT_COMPOSITION : TKUI_SDL_EVENT_TEXT)
                      : TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.text = (char *)text;
    if (key == UINT32_MAX - 1)
    {
        tkui_widget *editor =
            (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
        event.type = TKUI_SDL_EVENT_WHEEL;
        event.delta_y = -1;
        event.x = (float)((double)(editor->state.layout_bounds.left + 2) * window->size.width /
                          window->size.pixel_width);
        event.y = (float)((double)(editor->state.layout_bounds.top + 2) * window->size.height /
                          window->size.pixel_height);
    }
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks F2/Enter/Escape/IME, focus loss with veto and silent shutdown/hide.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is destroyed when accessibility is restored.
 */
static void input_lifecycle(tkui_app *app)
{
    fixture value = { 0 };
    tkui_widget *editor, *other;
    uint64_t deadline = UINT64_MAX;
    setup(app, &value);
    other = tkui_edit_line_utf8(value.window, "outside");
    CHECK(tkui_tree_view_set_current_item(value.tree, value.item) == TKUI_OK);
    value.changes = 0;
    CHECK(tkui_sdl_input_focus(&value.window->input, value.tree->state.id) == TKUI_SDL_OK);
    CHECK(input(value.window, TKUI_SDL_KEY_F2, NULL) == TKUI_OK);
    editor = tkui_tree_view_get_edit_control(value.tree);
    CHECK(editor && tkui_tree_view_get_edit_item(value.tree) == value.item);
    CHECK(input(value.window, 0, "Enter Ágy") == TKUI_OK);
    CHECK(input(value.window, TKUI_SDL_KEY_ENTER, NULL) == TKUI_OK);
    caption(&value, "Enter Ágy");
    CHECK(value.finished == 1 && !value.cancelled && !value.changes);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(input(value.window, UINT32_MAX, "未") == TKUI_OK);
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_ERROR_VALIDATION);
    CHECK(input(value.window, TKUI_SDL_KEY_ESCAPE, NULL) == TKUI_OK);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item);
    CHECK(input(value.window, TKUI_SDL_KEY_ESCAPE, NULL) == TKUI_OK);
    CHECK(value.finished == 2 && value.cancelled == 1);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "veto") == TKUI_OK);
    value.reject_value = 1;
    CHECK(tkui_sdl_input_focus(&value.window->input, other->state.id) == TKUI_SDL_OK);
    CHECK(value.window->input.focused == other->state.id);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item && value.finished == 2);
    caption(&value, "Enter Ágy");
    value.reject_value = 0;
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_OK);
    caption(&value, "veto");
    CHECK(value.window->input.focused == other->state.id && value.finished == 3);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(input(value.window, UINT32_MAX - 1, NULL) == TKUI_OK);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1 && value.finished == 3);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    tkui_set_enabled(value.tree, 0);
    CHECK(tkui_sdl_app_text_update(value.window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1 && value.finished == 3);
    tkui_set_enabled(value.tree, 1);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    tkui_set_visible(value.tree, 0);
    CHECK(tkui_sdl_app_text_update(value.window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1 && value.finished == 3);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks the validation of the EditLine itself and the saving of the user max_length.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the field rules are preserved between sessions.
 */
static void editor_rules(tkui_app *app)
{
    fixture value = { 0 };
    tkui_widget *editor;
    tkui_text_validation_rules rules = { 0 };
    setup(app, &value);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    editor = tkui_tree_view_get_edit_control(value.tree);
    CHECK(tkui_set_validation_error_utf8(editor, "blocked") == TKUI_OK);
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_ERROR_VALIDATION && !value.validating);
    CHECK(tkui_set_validation_error_utf8(editor, NULL) == TKUI_OK);
    rules.required = 1;
    CHECK(tkui_set_text_validation_rules(editor, &rules) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "") == TKUI_OK);
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_ERROR_VALIDATION && !value.validating);
    CHECK(tkui_tree_view_cancel_edit(value.tree) == TKUI_OK);
    CHECK(tkui_edit_line_set_max_length(editor, 1) == TKUI_OK);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tree_view_get_edit_item(value.tree) == -1);
    CHECK(tkui_edit_line_set_max_length(editor, 32767) == TKUI_OK);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "accepted") == TKUI_OK);
    CHECK(tkui_tree_view_commit_edit(value.tree) == TKUI_OK);
    caption(&value, "accepted");
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks overlay placement and full/dirty CPU frame matching in all themes.
 * @param app Live application UI thread, not NULL; OS system settings are not changed.
 * @return Returns nothing; EditLine glyph checks are not duplicated.
 */
static void rendering(tkui_app *app)
{
    fixture value = { 0 };
    tkui_style style = { 0 };
    tkui_raster_surface surface = { 0 };
    uint32_t *full = (uint32_t *)calloc(320 * 180, sizeof(*full));
    uint32_t *partial = (uint32_t *)calloc(320 * 180, sizeof(*partial));
    int preset, mode, animate = app->state.animate_controls;
    setup(app, &value);
    CHECK(full && partial);
    CHECK(tkui_tree_view_set_row_height(value.tree, 28) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 12;
    style.padding = 20;
    CHECK(tkui_set_style(value.tree, &style) == TKUI_OK);
    CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
    app->state.animate_controls = 0;
    surface.width = surface.stride_pixels = surface.clip.right = 320;
    surface.height = surface.clip.bottom = 180;
    surface.alpha = 0xff000000;
    for (preset = TKUI_THEME_GOLD; full && partial && preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            tkui_core_rect bounds;
            tkui_widget *editor = tkui_tree_view_get_edit_control(value.tree);
            uint64_t revision = tkui_edit_model_revision(editor->edit->model);
            value.window->size.display_scale = mode == TKUI_THEME_MODE_LIGHT ? 1.25f : 2.0f;
            style.font_size = mode == TKUI_THEME_MODE_LIGHT ? 12 : 16;
            style.padding = mode == TKUI_THEME_MODE_LIGHT ? 20 : 0;
            CHECK(tkui_set_style(value.tree, &style) == TKUI_OK);
            CHECK(editor->state.style.font_size == style.font_size &&
                  editor->state.style.padding == style.padding);
            CHECK(tkui_set_text_align(value.tree,
                                      mode == TKUI_THEME_MODE_LIGHT ? TKUI_TEXT_CENTER
                                                                    : TKUI_TEXT_RIGHT) == TKUI_OK);
            CHECK(editor->state.text_align == value.tree->state.text_align);
            CHECK(tkui_edit_model_revision(editor->edit->model) == revision);
            CHECK(tkui_app_set_preset(app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) ==
                  TKUI_OK);
            CHECK(tkui_sdl_tree_view_text_rect(value.tree->tree->view, value.item, &bounds) ==
                  TKUI_OK);
            CHECK(!memcmp(&bounds, &editor->state.layout_bounds, sizeof(bounds)));
            CHECK(bounds.left > value.tree->state.layout_bounds.left);
            memset(full, 0, 320 * 180 * sizeof(*full));
            surface.pixels = full;
            surface.clip.left = surface.clip.top = 0;
            surface.clip.right = 320;
            surface.clip.bottom = 180;
            CHECK(tkui_sdl_app_text_draw(&surface, value.window) == TKUI_SDL_OK);
            memcpy(partial, full, 320 * 180 * sizeof(*partial));
            surface.pixels = partial;
            surface.clip = editor->state.layout_bounds;
            {
                int x, y;
                for (y = surface.clip.top; y < surface.clip.bottom; ++y)
                {
                    for (x = surface.clip.left; x < surface.clip.right; ++x)
                    {
                        partial[y * 320 + x] = 0;
                    }
                }
            }
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_sdl_app_text_draw(&surface, value.window) == TKUI_SDL_OK);
            tkui_test_reset_allocations();
            CHECK(!memcmp(full, partial, 320 * 180 * sizeof(*full)));
        }
    }
    if (full)
    {
        int contrast = app->state.high_contrast;
        style.override_mask |= TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
        style.background = 0x234567;
        style.text = 0xffffff;
        style.border = 0xabcdef;
        CHECK(tkui_set_style(value.tree, &style) == TKUI_OK);
        app->state.high_contrast = 1;
        CHECK(tkui_sdl_app_text_relayout_atomic(value.window) == TKUI_OK);
        surface.pixels = full;
        surface.clip.left = surface.clip.top = 0;
        surface.clip.right = 320;
        surface.clip.bottom = 180;
        CHECK(tkui_sdl_app_text_draw(&surface, value.window) == TKUI_SDL_OK);
        app->state.high_contrast = contrast;
        CHECK(tkui_sdl_app_text_relayout_atomic(value.window) == TKUI_OK);
    }
    CHECK(tkui_tree_view_cancel_edit(value.tree) == TKUI_OK);
    app->state.animate_controls = animate;
    free(partial);
    free(full);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks the general rollback of the style/alignment tree and the open editor.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the field retains the model and focus after each failure.
 */
static void style_failures(tkui_app *app)
{
    int operation;
    for (operation = 0; operation < 3; ++operation)
    {
        fixture value = { 0 };
        tkui_widget *editor;
        tkui_style style = { 0 };
        int attempt, success = 0;
        setup(app, &value);
        CHECK(tkui_tree_view_begin_edit(value.tree, value.item) == TKUI_OK);
        editor = tkui_tree_view_get_edit_control(value.tree);
        style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
        style.font_size = 20;
        style.padding = 8;
        if (operation == 2)
        {
            CHECK(tkui_window_begin_update(value.window) == TKUI_OK);
        }
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_sdl_tree_view *view = value.tree->tree->view;
            tkui_text_font *font = editor->edit->font;
            tkui_core_rect bounds = editor->state.layout_bounds;
            uint64_t revision = tkui_edit_model_revision(editor->edit->model);
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = operation == 1 ? tkui_set_text_align(value.tree, TKUI_TEXT_RIGHT)
                                    : tkui_set_style(value.tree, &style);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(value.tree->tree->view == view && editor->edit->font == font);
                CHECK(value.tree->state.style.override_mask == 0 &&
                      editor->state.style.override_mask == 0);
                CHECK(value.tree->state.text_align == TKUI_TEXT_LEFT &&
                      editor->state.text_align == TKUI_TEXT_LEFT);
                CHECK(!memcmp(&bounds, &editor->state.layout_bounds, sizeof(bounds)));
                CHECK(tkui_edit_model_revision(editor->edit->model) == revision);
                CHECK(tkui_tree_view_get_edit_item(value.tree) == value.item);
            }
        }
        CHECK(success);
        if (operation == 2)
        {
            CHECK(tkui_window_end_update(value.window) == TKUI_OK);
        }
        CHECK(tkui_tree_view_cancel_edit(value.tree) == TKUI_OK);
        tkui_window_destroy(value.window);
    }
}

/**
 * @brief Checks public editor sessions and the full release of application resources.
 * @return 0 on success, otherwise 1; the app is destroyed before leak check.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        lifecycle(app);
        callbacks(app);
        horizontal_reveal(app);
        input_lifecycle(app);
        editor_rules(app);
        rendering(app);
        style_failures(app);
        allocation_failures(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
