/** @file test_sdl_app_strings.c @brief Classic SDL strings, atomic getters and lifetime after CHANGE. */
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief Checks are also active in Release. */
static int failures;

/**
 * @brief Considers a violation with the source expression and the row number.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line The test line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once independent of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

#ifdef TACTIK_SDL_APP_TEXT
/** @brief Counters and failed tombstone windows experience closure from callback. */
typedef struct event_state
{
    tkui_window *window;
    int changes, close;
} event_state;

/**
 * @brief Takes into account the actual CHANGE and if necessary closes the window until the classic setter returns.
 * @param event Borrowed event before return; source is live under dispatch guard.
 * @param context Borrowed event_state on the stack before returning the command; not NULL.
 * @return Returns nothing; source memory is released after the callback returns.
 */
static void changed(tkui_event_utf8 *event, void *context)
{
    event_state *state = (event_state *)context;
    CHECK(event->type == TKUI_CHANGE && !event->text);
    ++state->changes;
    if (state->close)
    {
        tkui_window_destroy(state->window);
        CHECK(state->window->state.dead && state->window->native && state->window->close_pending);
    }
}

/**
 * @brief Checks initial captions, blank choice prompt, and numeric input confirmation.
 * @param parent A live UI thread container inside the update package, not NULL.
 * @return Returns nothing; the created components are owned by the parent.
 */
static void test_factory_text(tkui_widget *parent)
{
    const char caption[] = "Шаг 1";
    const tkui_widget_kind kinds[] = {
        TKUI_PROGRESS_BAR, TKUI_PROGRESS_SPINNER, TKUI_RATING_CONTROL, TKUI_COMBO_BOX, TKUI_CHART
    };
    char text[sizeof(caption)] = { 0 };
    size_t index;
    tkui_widget *number;
    double value;

    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget *previous = parent->state.last_child;
        tkui_widget_id id = parent->state.app->state.last_widget_id;
        tkui_widget *widget = NULL;
        int attempt;

        /* Each revocation before publication leaves the tree and the next persistent ID as they are. */
        for (attempt = 0; attempt < 512 && !widget; ++attempt)
        {
            tkui_test_fail_allocations_after(attempt);
            widget = tkui_create_utf8(parent, kinds[index], caption);
            tkui_test_reset_allocations();
            if (!widget)
            {
                tkui_status status = tkui_app_last_status(parent->state.app);
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(parent->state.last_child == previous);
                CHECK(parent->state.app->state.last_widget_id == id);
                if (status != TKUI_ERROR_MEMORY)
                {
                    break;
                }
            }
        }
        CHECK(widget);
        if (!widget)
        {
            continue;
        }
        CHECK(tkui_get_id(widget) == id + 1);
        if (kinds[index] == TKUI_COMBO_BOX)
        {
            CHECK(tkui_combo_box_get_current_index(widget) == -1);
            CHECK(tkui_get_text_utf8(widget, text, sizeof(text)) == 1 && !text[0]);
            CHECK(tkui_combo_box_get_placeholder_utf8(widget, text, sizeof(text)) ==
                  sizeof(caption));
        }
        else
        {
            CHECK(tkui_get_text_utf8(widget, text, sizeof(text)) == sizeof(caption));
        }
        CHECK(!strcmp(text, caption));
    }

    /* The factory accepts the draft, and the first commit publishes the number and normalizes the record. */
    number = tkui_create_utf8(parent, TKUI_NUMBER_BOX, "042");
    CHECK(number);
    value = tkui_number_box_get_value(number);
    CHECK(value != value);
    CHECK(tkui_get_text_utf8(number, text, sizeof(text)) == 4 && !strcmp(text, "042"));
    CHECK(tkui_number_box_commit(number) == TKUI_OK);
    CHECK(tkui_number_box_get_value(number) == 42.0);
    CHECK(tkui_get_text_utf8(number, text, sizeof(text)) == 3 && !strcmp(text, "42"));
}
#endif

/**
 * @brief Checks types, text, special parents, and failures of the general classic/UTF-8 factory.
 * @return Returns nothing; the test application, window, and all child resources are deleted.
 */
static void test_generic_factory(void)
{
    tkui_app *app = tkui_app_create();
    tkui_window *window = tkui_window_create_utf8(app, "generic factories", 320, 240);
    tkui_widget *view = NULL;
    uint64_t before;
    int value;
    CHECK(window);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    for (value = TKUI_COLUMN_LAYOUT; value <= TKUI_TOOL_BAR; ++value)
    {
        tkui_widget_kind kind = (tkui_widget_kind)value;
        tkui_widget *widget;
        if (kind == TKUI_TAB_VIEW_ITEM && !view)
        {
            continue;
        }
        widget = tkui_create_utf8(kind == TKUI_TAB_VIEW_ITEM ? view : window, kind, "");
#ifdef TACTIK_SDL_APP_TEXT
        CHECK(widget && tkui_get_kind(widget) == kind);
        if (kind == TKUI_GRID_LAYOUT || kind == TKUI_FORM_LAYOUT)
        {
            CHECK(tkui_grid_get_rows(widget) == 1);
            CHECK(tkui_grid_get_columns(widget) == (kind == TKUI_FORM_LAYOUT ? 2 : 1));
        }
        if (kind == TKUI_SPLITTER)
        {
            CHECK(tkui_splitter_get_orientation(widget) == TKUI_HORIZONTAL);
        }
#else
        if (kind == TKUI_COLUMN_LAYOUT || kind == TKUI_ROW_LAYOUT || kind == TKUI_SPACER ||
            kind == TKUI_MENU_FLYOUT || kind == TKUI_GRID_LAYOUT || kind == TKUI_FORM_LAYOUT)
        {
            CHECK(widget && tkui_get_kind(widget) == kind);
        }
        else
        {
            CHECK(!widget && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
        }
#endif
        if (kind == TKUI_TAB_VIEW)
        {
            view = widget;
        }
    }
    CHECK(!tkui_create_utf8(window, TKUI_WINDOW, ""));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_create_utf8(window, TKUI_KIND_INVALID, ""));
    CHECK(!tkui_create_utf8(window, (tkui_widget_kind)(TKUI_CHART + 1), ""));
    CHECK(!tkui_create_utf8(window, TKUI_LABEL, NULL));
    CHECK(!tkui_create_utf8(window, TKUI_COLUMN_LAYOUT, "\xC0\x80"));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_create(window, TKUI_COLUMN_LAYOUT, L"\xD800"));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
#ifndef TACTIK_SDL_APP_TEXT
    CHECK(!tkui_create_utf8(window, TKUI_LIST_VIEW, "caption"));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
#endif
    CHECK(!tkui_create_utf8(window, TKUI_TAB_VIEW_ITEM, ""));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    before = app->state.last_widget_id;
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_create(window, TKUI_COLUMN_LAYOUT, L""));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(before == app->state.last_widget_id);
#ifdef TACTIK_SDL_APP_TEXT
    test_factory_text(tkui_window_root(window));
    {
        const char expected[] = "\xD0\x96\xF0\x9F\x9A\x80";
        char text[sizeof(expected)];
        tkui_widget *label = tkui_create(window, TKUI_LABEL, L"\u0416\U0001F680");
        CHECK(label);
        CHECK(tkui_get_text_utf8(label, text, sizeof(text)) == sizeof(text));
        CHECK(!strcmp(text, expected));
        CHECK(tkui_create(view, TKUI_TAB_VIEW_ITEM, L"\u0416\U0001F680"));
        CHECK(tkui_tab_view_get_count(view) == 2 && tkui_tab_view_get_current_index(view) == 0);
    }
#endif
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    tkui_window_destroy(window);
    tkui_app_destroy(app);
}

/**
 * @brief Checks classic strings and the common factory at wchar_t=2/4 from the normal CRT main.
 * @return 0 on success, otherwise 1; each TUI resource returns to the original baseline.
 */
int main(void)
{
    const wchar_t original[] = L"\u0416\U0001F680";
    const wchar_t invalid[] = { 0xd800, 0 };
    tkui_app *app;
    tkui_window *window;
    wchar_t wide[32], sentinel[32];
    char bytes[32];
    size_t baseline = tkui_test_live_allocations();
    app = tkui_app_create();
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    test_generic_factory();
    CHECK(!tkui_window_create(app, invalid, 160, 96));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT && !app->state.last_widget_id);
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_window_create(app, original, 160, 96));
    tkui_test_reset_allocations();
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY && !app->state.last_widget_id);
    window = tkui_window_create(app, original, 240, 160);
    CHECK(window);
    if (!window)
    {
        tkui_app_destroy(app);
        return 1;
    }
    CHECK(tkui_get_text_utf8(window, bytes, sizeof(bytes)) == 7);
    CHECK(!strcmp(bytes, "\xd0\x96\xf0\x9f\x9a\x80"));
    memset(wide, 0x5a, sizeof(wide));
    memcpy(sentinel, wide, sizeof(wide));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_get_text(window, wide, 1) == wcslen(original) + 1);
    CHECK(!memcmp(wide, sentinel, sizeof(wide)));
    CHECK(tkui_get_text(window, wide, 32) == wcslen(original) + 1 && !wcscmp(wide, original));
    CHECK(tkui_get_text(tkui_window_root(window), wide, 32) == 1 && !wide[0]);
    /* Container service captions are available without a renderer and do not require allocations when matching. */
    CHECK(tkui_set_text_utf8(tkui_window_root(window), "") == TKUI_OK);
    CHECK(tkui_set_text_utf8(tkui_window_root(window), "metadata") == TKUI_ERROR_MEMORY);
    CHECK(tkui_set_text(window, L"new") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_set_text_utf8(tkui_window_root(window), "container") == TKUI_OK);
    CHECK(tkui_get_text(tkui_window_root(window), wide, 32) == 10 && !wcscmp(wide, L"container"));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(tkui_window_root(window), "container") == TKUI_OK);
    CHECK(tkui_set_text_utf8(tkui_window_root(window), "replacement") == TKUI_ERROR_MEMORY);
    CHECK(tkui_get_text_utf8(tkui_window_root(window), bytes, sizeof(bytes)) == 10);
    CHECK(!strcmp(bytes, "container"));
    tkui_test_reset_allocations();
    CHECK(tkui_set_text_utf8(tkui_window_root(window),
                             tkui_sdl_app_widget_text(tkui_window_root(window)) + 3) == TKUI_OK);
    CHECK(tkui_get_text_utf8(tkui_window_root(window), bytes, sizeof(bytes)) == 7);
    CHECK(!strcmp(bytes, "tainer"));
    CHECK(tkui_set_text(window, invalid) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_get_text(window, wide, 32) == wcslen(original) + 1 && !wcscmp(wide, original));
    CHECK(tkui_set_text(window, L"changed") == TKUI_OK);
    CHECK(tkui_get_text_utf8(window, bytes, sizeof(bytes)) == 8 && !strcmp(bytes, "changed"));
    CHECK(tkui_set_validation_error(window, original) == TKUI_OK);
    CHECK(tkui_get_validation_error(window, wide, 32) == wcslen(original) + 1);
    CHECK(!wcscmp(wide, original));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_validation_error(window, NULL) == TKUI_OK);
    CHECK(tkui_set_validation_error(window, L"") == TKUI_OK);
    tkui_test_reset_allocations();
#ifdef TACTIK_SDL_APP_TEXT
    {
        /* The Classic factory should adopt the same Toolbar as its UTF-8 implementation. */
        tkui_widget *toolbar = tkui_tool_bar(window);
        CHECK(toolbar != NULL);
        if (toolbar)
        {
            CHECK(tkui_button(toolbar, original) != NULL);
            CHECK(tkui_toggle_button(toolbar, original) != NULL);
            CHECK(tkui_drop_down_button(toolbar, original) != NULL);
            CHECK(tkui_split_button(toolbar, original) != NULL);
        }
        tkui_widget *label = tkui_label(window, original);
        tkui_widget *edit = tkui_edit_line(window, original);
        event_state events = { window, 0, 0 };
        CHECK(label && edit);
        if (label && edit)
        {
            CHECK(tkui_get_text(label, wide, 32) == wcslen(original) + 1 &&
                  !wcscmp(wide, original));
            CHECK(tkui_on_event_utf8(edit, changed, &events, NULL) == TKUI_OK);
            CHECK(tkui_edit_line_set_placeholder(edit, original) == TKUI_OK);
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_edit_line_get_placeholder(edit, wide, 32) == wcslen(original) + 1);
            CHECK(!wcscmp(wide, original));
            CHECK(tkui_edit_line_set_placeholder(edit, L"new") == TKUI_ERROR_MEMORY);
            tkui_test_reset_allocations();
            CHECK(tkui_edit_line_set_placeholder(edit, invalid) == TKUI_ERROR_ARGUMENT);
            CHECK(tkui_edit_line_get_placeholder(edit, wide, 32) == wcslen(original) + 1);
            CHECK(!wcscmp(wide, original));
            CHECK(tkui_edit_line_set_selection(edit, 0, 1) == TKUI_OK);
            CHECK(tkui_edit_line_replace_selection(edit, L"A") == TKUI_OK);
            CHECK(events.changes == 1);
            CHECK(tkui_get_text_utf8(edit, bytes, sizeof(bytes)) == 6);
            CHECK(!strcmp(bytes, "A\xf0\x9f\x9a\x80"));
            CHECK(tkui_edit_line_undo(edit) == TKUI_OK && events.changes == 2);
            CHECK(tkui_edit_line_set_read_only(edit, 1) == TKUI_OK);
            CHECK(tkui_set_text(edit, L"program") == TKUI_OK && events.changes == 2);
            CHECK(tkui_edit_line_replace_selection(edit, L"X") == TKUI_OK && events.changes == 2);
            CHECK(tkui_edit_line_set_read_only(edit, 0) == TKUI_OK);
            CHECK(tkui_edit_line_set_max_length(edit, 1) == TKUI_OK);
            CHECK(tkui_set_text(edit, original + 1) == TKUI_OK);
            CHECK(tkui_get_text(edit, wide, 32) == 1 && !wide[0]);
            CHECK(tkui_edit_line_set_max_length(edit, 32767) == TKUI_OK);
            CHECK(tkui_edit_line_replace_selection(edit, invalid) == TKUI_ERROR_ARGUMENT);
            CHECK(!tkui_label(edit, original) && tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
            events.close = 1;
            CHECK(tkui_edit_line_replace_selection(edit, original) == TKUI_OK);
            CHECK(events.changes == 3 && window->state.dead && !window->native);
        }
    }
#else
    /* The new classic factories also retain the explicit refusal of the minimal C99 build without text. */
    CHECK(!tkui_list_view(window) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_list_box(window) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    /* The source is exported in the minimum ABI; incorrect handles are rejected before callbacks. */
    CHECK(tkui_list_view_set_data_source(NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_set_data_source_utf8(NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_refresh_data(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_list_view_invalidate_rows(NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_list_view_has_data_source(NULL));
    CHECK(!tkui_list_view_get_item_id(NULL, 0));
    CHECK(tkui_list_view_find_item_id(NULL, 1) == -1);
    CHECK(!tkui_menu_bar(window) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_toggle_switch(window, original) &&
          tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_checkbox(window, original) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_radio_button(window, original) &&
          tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_label(window, original) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_edit_line(window, original) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
#endif
    tkui_window_destroy(window);
    CHECK(tkui_app_run(app) == 0);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
