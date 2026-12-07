/** @file test_sdl_app_list_edit.c @brief Sessions, input and external writing of the SDL inline editor. */
#include "../../src/platform/tkui_sdl_app_list_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief An error counter that works independently of NDEBUG. */
static int failures;

/**
 * @brief Reports the violation and outputs the check line number.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return Returns nothing; increases the error counter on failure.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        ++failures;
        fprintf(stderr, "SDL list edit: %d\n", line);
    }
}

/** @brief Checks the expression once again in Release. */
#define CHECK(value) check((value) != 0, __LINE__)

/** @brief Borrowing handles and counters/callback injections for window lifetime. */
typedef struct fixture
{
    tkui_window *window;
    tkui_widget *node;
    int starting, validating, finished, cancelled;
    int reject_start, reject_value, close_type, alter_text;
    int writes, count, bad_id, writer_close;
    tkui_status write_status;
    char value[128];
    wchar_t wide_value[128];
} fixture;

/**
 * @brief Checks the cell payload and disables nested mutations, injects refusal/closure.
 * @param event The borrowed UTF-8 snapshot of the event before returning is not NULL.
 * @param context Borrowed fixture, not NULL; ownership is retained.
 * @return Returns nothing; may refuse start/write or close the window.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    fixture *value = (fixture *)context;
    if (event->type != TKUI_CELL_EDIT_STARTING && event->type != TKUI_CELL_VALIDATING &&
        event->type != TKUI_CELL_EDIT_FINISHED)
    {
        return;
    }
    CHECK(event->source == value->node && event->index == 0 && event->column == 0);
    CHECK(event->value == 0 && event->text);
    CHECK(tkui_list_view_clear(value->node) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_begin_edit(value->node, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_editable(value->node, 0) == TKUI_ERROR_ARGUMENT);
    if (event->type == TKUI_CELL_EDIT_STARTING)
    {
        ++value->starting;
        event->cancel = value->reject_start;
    }
    else if (event->type == TKUI_CELL_VALIDATING)
    {
        ++value->validating;
        event->cancel = value->reject_value;
        if (value->alter_text)
        {
            CHECK(tkui_set_text_utf8(tkui_list_view_get_edit_control(value->node), "changed") ==
                  TKUI_OK);
        }
    }
    else
    {
        ++value->finished;
        value->cancelled += !!event->cancel;
        CHECK(!tkui_list_view_get_edit_cell(value->node, NULL, NULL));
        CHECK(!tkui_list_view_get_edit_control(value->node)->state.visible);
    }
    if (value->close_type == (int)event->type)
    {
        tkui_window_destroy(value->window);
    }
}

/**
 * @brief Compares the classic payload with the same UTF-8 rules of the cell events.
 * @param event Borrowed classic event, not NULL.
 * @param context Borrowed fixture, not NULL.
 * @return Returns nothing; transfers cancel back to the source event.
 */
static void receive_wide(tkui_event *event, void *context)
{
    tkui_event_utf8 converted = { 0 };
    char text[256];
    if (event->type != TKUI_CELL_EDIT_STARTING && event->type != TKUI_CELL_VALIDATING &&
        event->type != TKUI_CELL_EDIT_FINISHED)
    {
        return;
    }
    CHECK(tkui_wide_to_utf8(event->text, text, sizeof(text)));
    converted.type = event->type;
    converted.source = event->source;
    converted.text = text;
    converted.value = event->value;
    converted.index = event->index;
    converted.column = event->column;
    converted.item_id = event->item_id;
    converted.cancel = event->cancel;
    receive(&converted, context);
    event->cancel = converted.cancel;
}

/**
 * @brief Creates a single list box and enables the hidden test window router.
 * @param app A non-null, live application on its UI thread.
 * @param value A reset fixture, not NULL; gets borrowed handles.
 * @return Returns nothing; the window is owned by the application, value lives until it is destroyed.
 */
static void setup(tkui_app *app, fixture *value)
{
    value->window = tkui_window_create_utf8(app, "inline SDL", 300, 180);
    value->node = tkui_list_view(value->window);
    value->count = 1;
    memcpy(value->value, "Agj / исходное", sizeof("Agj / исходное"));
    CHECK(value->node);
    CHECK(tkui_list_view_add_item_utf8(value->node, value->value, NULL) == TKUI_OK);
    CHECK(tkui_list_view_set_editable(value->node, 1) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->node, receive, value, NULL) == TKUI_OK);
    value->window->state.visible = value->window->input.visible = 1;
    value->window->input.keyboard_active = 1;
}

/**
 * @brief Deliver a key or text to a real router with external lifetime/SDK guards.
 * @param window A live borrowed window, not NULL.
 * @param key Key code, zero for TEXT or UINT32_MAX for COMPOSITION.
 * @param text UTF-8 before return for TEXT/COMPOSITION; NULL for key.
 * @return Controller status; callback can close the window.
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
    event.type = key == UINT32_MAX ? TKUI_SDL_EVENT_COMPOSITION
                 : key             ? TKUI_SDL_EVENT_KEY_DOWN
                                   : TKUI_SDL_EVENT_TEXT;
    event.key = key == UINT32_MAX ? 0 : key;
    /* Snapshot borrows text; helper does not cause SDL event destruction. */
    event.text = (char *)text;
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks software/keyboard sessions, fail validation and snapshot protection.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; the window and all child resources are released.
 */
static void owned(tkui_app *app)
{
    fixture value = { 0 };
    tkui_widget *editor;
    char text[128];
    int row = -1, column = -1;
    setup(app, &value);
    CHECK(tkui_list_view_is_editable(value.node));
    CHECK(tkui_list_view_begin_edit(value.node, -1, 0) == TKUI_ERROR_ARGUMENT);
    value.reject_start = 1;
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_ERROR_VALIDATION);
    CHECK(!tkui_list_view_get_edit_control(value.node));
    value.reject_start = 0;
    CHECK(tkui_list_view_set_current_index(value.node, 0) == TKUI_OK);
    CHECK(tkui_sdl_input_focus(&value.window->input, value.node->state.id) == TKUI_SDL_OK);
    CHECK(input(value.window, TKUI_SDL_KEY_F2, NULL) == TKUI_OK);
    editor = tkui_list_view_get_edit_control(value.node);
    CHECK(editor && tkui_get_kind(editor) == TKUI_EDIT_LINE);
    if (!editor)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(tkui_list_view_get_edit_cell(value.node, &row, &column) && row == 0 && column == 0);
    CHECK(value.window->input.focused == editor->state.id);
    CHECK(editor->state.layout_bounds.bottom <= value.node->state.layout_bounds.bottom);
    CHECK(input(value.window, 0, "Новое Agj") == TKUI_OK);
    value.reject_value = 1;
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_list_view_get_edit_control(value.node) == editor && !value.finished);
    value.reject_value = 0;
    value.alter_text = 1;
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_ARGUMENT);
    value.alter_text = 0;
    CHECK(tkui_set_text_utf8(editor, "Сохранено Agj") == TKUI_OK);
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_OK);
    CHECK(value.finished == 1 && !value.cancelled &&
          !tkui_list_view_get_edit_cell(value.node, NULL, NULL));
    CHECK(tkui_list_view_get_item_text_utf8(value.node, 0, 0, text, sizeof(text)));
    CHECK(!strcmp(text, "Сохранено Agj"));
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(input(value.window, 0, "отмена") == TKUI_OK);
    CHECK(input(value.window, TKUI_SDL_KEY_ESCAPE, NULL) == TKUI_OK);
    CHECK(value.finished == 2 && value.cancelled == 1);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(tkui_list_view_remove_item(value.node, 0) == TKUI_OK);
    CHECK(value.finished == 3 && value.cancelled == 2 &&
          !tkui_list_view_get_edit_cell(value.node, NULL, NULL));
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks for each memory failure on a commit with cell, snapshot, and session saved.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; successful writing closes the editor, the window is released.
 */
static void allocation_failures(tkui_app *app)
{
    fixture value = { 0 };
    tkui_widget *editor;
    int attempt, success = 0;
    setup(app, &value);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    editor = tkui_list_view_get_edit_control(value.node);
    CHECK(editor);
    if (editor)
    {
        CHECK(tkui_set_text_utf8(editor, "Новый текст") == TKUI_OK);
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            tkui_sdl_list_view *view = value.node->list->view;
            uint64_t revision = value.node->list->model.revision;
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_commit_edit(value.node);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(value.node->list->view == view &&
                      value.node->list->model.revision == revision);
                CHECK(tkui_list_view_get_edit_control(value.node) == editor && !value.finished);
                CHECK(!strcmp(tkui_core_list_model_cell(&value.node->list->model, 0, 0),
                              value.value));
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success && value.finished == 1);
    }
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks the rollback of each begin failure after creating a reusable field.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; on failure the field is hidden, the source cell is preserved.
 */
static void begin_failures(tkui_app *app)
{
    fixture value = { 0 };
    int attempt, success = 0;
    setup(app, &value);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(tkui_list_view_cancel_edit(value.node) == TKUI_OK);
    for (attempt = 0; attempt < 2000 && !success; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_list_view_begin_edit(value.node, 0, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!tkui_list_view_get_edit_cell(value.node, NULL, NULL));
            CHECK(!value.node->state.list.edit_busy && !value.node->state.list.edit_starting);
            CHECK(!tkui_list_view_get_edit_control(value.node)->state.visible);
        }
    }
    CHECK(success);
    CHECK(tkui_list_view_cancel_edit(value.node) == TKUI_OK);
    tkui_window_destroy(value.window);
}

/**
 * @brief Tests Enter, IME/session cancellation, and disconnect with cell save on cancellation.
 * @param app A non-null, live application on its UI thread.
 * @return Nothing is returned; all created resources are released.
 */
static void input_lifecycle(tkui_app *app)
{
    fixture value = { 0 };
    uint64_t deadline = UINT64_MAX;
    setup(app, &value);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(input(value.window, 0, "Enter Agj") == TKUI_OK);
    CHECK(input(value.window, TKUI_SDL_KEY_ENTER, NULL) == TKUI_OK);
    CHECK(value.finished == 1 && !value.cancelled);
    CHECK(!strcmp(tkui_core_list_model_cell(&value.node->list->model, 0, 0), "Enter Agj"));
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(input(value.window, UINT32_MAX, "未") == TKUI_OK);
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_VALIDATION);
    CHECK(input(value.window, TKUI_SDL_KEY_ESCAPE, NULL) == TKUI_OK);
    CHECK(tkui_list_view_get_edit_cell(value.node, NULL, NULL));
    CHECK(input(value.window, TKUI_SDL_KEY_ESCAPE, NULL) == TKUI_OK);
    CHECK(value.finished == 2 && value.cancelled == 1);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(input(value.window, 0, "discard") == TKUI_OK);
    tkui_set_enabled(value.node, 0);
    CHECK(tkui_sdl_app_text_update(value.window, tkui_sdl_ticks(), &deadline) == TKUI_OK);
    CHECK(!tkui_list_view_get_edit_cell(value.node, NULL, NULL));
    CHECK(value.finished == 3 && value.cancelled == 2);
    tkui_set_enabled(value.node, 1);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(tkui_list_view_set_editable(value.node, 0) == TKUI_OK);
    CHECK(value.finished == 4 && value.cancelled == 3);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks the validation and user max_length of a reusable EditLine.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; rejected entry saves the cell, window is released.
 */
static void editor_rules(tkui_app *app)
{
    fixture value = { 0 };
    tkui_text_validation_rules rules = { 0 };
    tkui_widget *editor;
    setup(app, &value);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    editor = tkui_list_view_get_edit_control(value.node);
    CHECK(tkui_set_validation_error_utf8(editor, "blocked") == TKUI_OK);
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_VALIDATION);
    CHECK(!value.finished);
    CHECK(tkui_set_validation_error_utf8(editor, NULL) == TKUI_OK);
    rules.required = 1;
    CHECK(tkui_set_text_validation_rules(editor, &rules) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "") == TKUI_OK);
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_list_view_cancel_edit(value.node) == TKUI_OK);
    CHECK(tkui_edit_line_set_max_length(editor, 1) == TKUI_OK);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_list_view_get_edit_cell(value.node, NULL, NULL));
    CHECK(tkui_edit_line_set_max_length(editor, 32767) == TKUI_OK);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(editor, "accepted") == TKUI_OK);
    CHECK(tkui_list_view_commit_edit(value.node) == TKUI_OK);
    CHECK(!strcmp(tkui_core_list_model_cell(&value.node->list->model, 0, 0), "accepted"));
    tkui_window_destroy(value.window);
}

/**
 * @brief Compares full/dirty frames of compact overlay in all presets, DPI and HC.
 * @param app Live application UI thread, not NULL; OS system settings are not changed.
 * @return Returns nothing; framebuffer and window are released, HC is restored.
 */
static void rendering(tkui_app *app)
{
    fixture value = { 0 };
    tkui_style style = { 0 };
    tkui_raster_surface surface = { 0 };
    uint32_t *pixels = (uint32_t *)calloc(300 * 180, sizeof(*pixels));
    uint32_t *reference = (uint32_t *)calloc(300 * 180, sizeof(*reference));
    int preset, mode;
    setup(app, &value);
    CHECK(tkui_list_view_set_row_height(value.node, 28) == TKUI_OK);
    CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_BACKGROUND |
                          TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.padding = 12;
    style.font_size = 24;
    style.background = 0x234567;
    style.text = 0xffffff;
    style.border = 0xabcdef;
    CHECK(tkui_set_style(tkui_list_view_get_edit_control(value.node), &style) == TKUI_OK);
    CHECK(pixels && reference);
    surface.pixels = pixels;
    surface.width = surface.stride_pixels = surface.clip.right = 300;
    surface.height = surface.clip.bottom = 180;
    surface.alpha = 0xff000000;
    value.window->size.display_scale = 1.25f;
    for (preset = TKUI_THEME_GOLD; pixels && reference && preset < TKUI_THEME_PRESET_COUNT;
         ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            tkui_widget *editor = tkui_list_view_get_edit_control(value.node);
            CHECK(tkui_app_set_preset(app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) ==
                  TKUI_OK);
            CHECK(editor->state.layout_bounds.bottom <= value.node->state.layout_bounds.bottom);
            CHECK(editor->state.layout_bounds.right <= value.node->state.layout_bounds.right);
            surface.clip.left = surface.clip.top = 0;
            surface.clip.right = 300;
            surface.clip.bottom = 180;
            CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
            CHECK(tkui_sdl_app_text_draw(&surface, value.window) == TKUI_SDL_OK);
            memcpy(reference, pixels, 300 * 180 * sizeof(*pixels));
            surface.clip.right = 157;
            surface.clip.bottom = 57;
            CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
            CHECK(tkui_sdl_app_text_draw(&surface, value.window) == TKUI_SDL_OK);
            CHECK(!memcmp(reference, pixels, 300 * 180 * sizeof(*pixels)));
        }
    }
    {
        tkui_system_preferences preferences;
        tkui_system_preferences_init(&preferences);
        preferences.high_contrast = 1;
        preferences.window = 0;
        preferences.text = 0xffffff;
        CHECK(tkui_system_effective_theme(
                  &app->state.theme, &preferences, &app->state.effective_theme) == TKUI_OK);
        app->state.high_contrast = 1;
        CHECK(tkui_sdl_app_text_stage(value.window, &app->state.effective_theme, 1) == TKUI_OK);
        CHECK(tkui_sdl_app_text_layout(value.window) == TKUI_OK);
        tkui_sdl_app_text_finish(value.window, 1);
        if (pixels)
        {
            surface.clip.right = 300;
            surface.clip.bottom = 180;
            CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
            CHECK(tkui_sdl_app_text_draw(&surface, value.window) == TKUI_SDL_OK);
        }
    }
    CHECK(tkui_list_view_cancel_edit(value.node) == TKUI_OK);
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
    free(reference);
    free(pixels);
    tkui_window_destroy(value.window);
}

/**
 * @brief Checks the closure of the window from each event without continuing the outdated record.
 * @param app A non-null, live application on its UI thread.
 * @return Nothing is returned; all windows are closed either explicitly or by callbacks.
 */
static void lifetime(tkui_app *app)
{
    const tkui_event_type types[] = { TKUI_CELL_EDIT_STARTING,
                                      TKUI_CELL_VALIDATING,
                                      TKUI_CELL_EDIT_FINISHED };
    int index;
    for (index = 0; index < 3; ++index)
    {
        fixture value = { 0 };
        setup(app, &value);
        if (!index)
        {
            value.close_type = types[index];
            CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_ERROR_ARGUMENT);
        }
        else
        {
            CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
            value.close_type = types[index];
            CHECK(tkui_list_view_commit_edit(value.node) ==
                  (index == 1 ? TKUI_ERROR_ARGUMENT : TKUI_OK));
        }
        CHECK(value.window->state.dead);
    }
}

/**
 * @brief Returns the current number of records in the external test model.
 * @param context Borrowed fixture, not NULL.
 * @return A non-negative number of records; ownership does not change.
 */
static int source_count(void *context)
{
    return ((fixture *)context)->count;
}

/**
 * @brief Returns a stable ID with the ability to inject source violation.
 * @param index The index is checked from zero.
 * @param context Borrowed fixture, not NULL.
 * @return ID 11+index or incorrect ID for rebound check.
 */
static tkui_list_view_item_id source_id(int index, void *context)
{
    return (tkui_list_view_item_id)index + (((fixture *)context)->bad_id ? 100 : 11);
}

/**
 * @brief Finds an index by arithmetically stable ID without bypassing strings.
 * @param id The non-zero ID to check.
 * @param context Borrowed fixture, not NULL.
 * @return The index of an existing record or -1.
 */
static int source_find(tkui_list_view_item_id id, void *context)
{
    fixture *value = (fixture *)context;
    return id >= 11 && id - 11 < (unsigned)value->count ? (int)(id - 11) : -1;
}

/**
 * @brief Reads the UTF-8 cell of the test model and checks the source guard.
 * @param index The string index checked, in the test 0.
 * @param column The checked column, in the test 0.
 * @param context Borrowed fixture, not NULL.
 * @return Borrowing text until the next callback; ownership is retained.
 */
static const char *source_text(int index, int column, void *context)
{
    fixture *value = (fixture *)context;
    CHECK(index == 0 && column == 0 && value->node->state.list.source_busy);
    return value->value;
}

/**
 * @brief Reads the same cell as the classic string without allocating memory.
 * @param index The string index checked, in the test 0.
 * @param column The checked column, in the test 0.
 * @param context Borrowed fixture, not NULL.
 * @return The borrowed wchar_t buffer until next read is not NULL.
 */
static const wchar_t *source_text_wide(int index, int column, void *context)
{
    fixture *value = (fixture *)context;
    const char *text = source_text(index, column, context);
    CHECK(tkui_utf8_to_wide(text, value->wide_value, 128));
    return value->wide_value;
}

/**
 * @brief Writes the UTF-8 value by ID, injecting a failure or closing the window.
 * @param id Stable source record ID, expected to be 11.
 * @param column Bool column, expected to be 0.
 * @param text The borrowed UTF-8 snapshot before returning is not NULL.
 * @param context Borrowed fixture, not NULL.
 * @return Configure status; default value is retained if failed.
 */
static tkui_status source_write(tkui_list_view_item_id id,
                                int column,
                                const char *text,
                                void *context)
{
    fixture *value = (fixture *)context;
    CHECK(id == 11 && column == 0 && value->node->state.list.source_busy);
    CHECK(tkui_list_view_refresh_data(value->node) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_cancel_edit(value->node) == TKUI_ERROR_ARGUMENT);
    ++value->writes;
    if (value->writer_close)
    {
        tkui_window_destroy(value->window);
        return TKUI_OK;
    }
    if (value->write_status == TKUI_OK)
    {
        CHECK(strlen(text) < sizeof(value->value));
        memcpy(value->value, text, strlen(text) + 1);
    }
    return value->write_status;
}

/**
 * @brief Adapts classic write to the same test model without memory allocation.
 * @param id Stable ID, expected 11.
 * @param column Bool column, expected to be 0.
 * @param text The borrowed wchar_t snapshot before returning is not NULL.
 * @param context Borrowed fixture, not NULL.
 * @return A source_write status is set or a conversion error occurred.
 */
static tkui_status source_write_wide(tkui_list_view_item_id id,
                                     int column,
                                     const wchar_t *text,
                                     void *context)
{
    char utf8[128];
    if (!tkui_wide_to_utf8(text, utf8, sizeof(utf8)))
    {
        return TKUI_ERROR_FORMAT;
    }
    return source_write(id, column, utf8, context);
}

/**
 * @brief Checks both source/record encodings and preparation of all resources before writer.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; source/contexts are borrowed before window is destroyed.
 */
static void external(tkui_app *app)
{
    int wide;
    for (wide = 0; wide < 2; ++wide)
    {
        fixture value = { 0 };
        tkui_list_view_data_source_utf8 source = { 0 };
        tkui_list_view_data_source classic = { 0 };
        tkui_widget *editor;
        int attempt, success = 0;
        setup(app, &value);
        if (wide)
        {
            CHECK(tkui_on_event(value.node, receive_wide, &value, NULL) == TKUI_OK);
        }
        source.context = classic.context = &value;
        source.get_count = classic.get_count = source_count;
        source.get_id = classic.get_id = source_id;
        source.find_id = classic.find_id = source_find;
        source.get_text = source_text;
        classic.get_text = source_text_wide;
        CHECK((wide ? tkui_list_view_set_data_source(value.node, &classic)
                    : tkui_list_view_set_data_source_utf8(value.node, &source)) == TKUI_OK);
        CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_ERROR_ARGUMENT);
        CHECK((wide ? tkui_list_view_set_edit_writer(value.node, source_write_wide, &value)
                    : tkui_list_view_set_edit_writer_utf8(value.node, source_write, &value)) ==
              TKUI_OK);
        CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
        editor = tkui_list_view_get_edit_control(value.node);
        CHECK(editor);
        if (!editor)
        {
            tkui_window_destroy(value.window);
            continue;
        }
        CHECK(tkui_set_text_utf8(editor, "Новый Agj") == TKUI_OK);
        value.write_status = TKUI_ERROR_VALIDATION;
        CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_VALIDATION);
        CHECK(value.writes == 1 && !value.finished);
        value.bad_id = 1;
        CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_ARGUMENT);
        CHECK(value.writes == 1);
        value.bad_id = 0;
        value.count = 0;
        CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_ARGUMENT);
        CHECK(value.writes == 1);
        value.count = 1;
        value.write_status = (tkui_status)999;
        CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_ARGUMENT);
        value.write_status = TKUI_OK;
        value.writes = 0;
        for (attempt = 0; attempt < 2000 && !success; ++attempt)
        {
            size_t live = tkui_test_live_allocations();
            tkui_sdl_list_view *view = value.node->list->view;
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = tkui_list_view_commit_edit(value.node);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY && !value.writes && !value.finished);
                CHECK(value.node->list->view == view && tkui_test_live_allocations() == live);
                CHECK(tkui_list_view_get_edit_cell(value.node, NULL, NULL));
                CHECK(!strcmp(value.value, "Agj / исходное"));
            }
        }
        CHECK(success && value.writes == 1 && value.finished == 1);
        CHECK(!strcmp(value.value, "Новый Agj"));
        CHECK(tkui_list_view_begin_edit(value.node, 0, 0) == TKUI_OK);
        value.writer_close = 1;
        CHECK(tkui_list_view_commit_edit(value.node) == TKUI_ERROR_ARGUMENT);
        CHECK(value.window->state.dead);
    }
}

/**
 * @brief Runs public inline editor checks and monitors resource release.
 * @return Zero on success, one on breach; the application is released until leak check.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        owned(app);
        allocation_failures(app);
        begin_failures(app);
        input_lifecycle(app);
        editor_rules(app);
        rendering(app);
        lifetime(app);
        external(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
