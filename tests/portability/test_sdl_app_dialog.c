/** @file test_sdl_app_dialog.c @brief Undo gestures and remove ownership to the system SDL UI. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "../../src/platform/tkui_sdl_app_combo_internal.h"
#include "../../src/platform/tkui_sdl_app_number_internal.h"
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#endif

extern void(SDLCALL *tkui_sdl_app_test_file_dialog)(SDL_FileDialogType,
                                                    SDL_DialogFileCallback,
                                                    void *,
                                                    SDL_PropertiesID);
extern bool(SDLCALL *tkui_sdl_app_test_message_box)(const SDL_MessageBoxData *, int *);

static int failures, calls;
static tkui_window *current_owner;
#ifdef TACTIK_SDL_APP_TEXT
static tkui_window *popup_owner;
static int popup_kind, popup_kept;

/**
 * @brief Reads the presence of a test popup or waiting tooltip without a public reentry from the SDK.
 * @param window Live window of the test scene; not NULL, borrowed.
 * @param kind View: 0 menu, 1 combo, 2 number, 3 calendar, 4 date, 5 time, 6 tooltip.
 * @return A non-zero value when there is a published dashboard or a pending tooltip.
 */
static int popup_present(tkui_window *window, int kind)
{
    tkui_app *app = window->state.app;
    if (kind == 0)
    {
        return app->state.menu_active != NULL;
    }
    if (kind == 1)
    {
        return app->combo_popup != NULL;
    }
    if (kind == 2)
    {
        return app->number_popup != NULL;
    }
    if (kind < 6)
    {
        return app->picker_popup != NULL || app->picker_list_popup != NULL;
    }
    return window->tooltip_target != 0 || window->tooltip_popup != NULL;
}
#endif

/**
 * @brief Logs the violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Static expression; not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks for completed gesture undo directly at the SDK border.
 * @return Does not return anything; does not change the window or allocate memory.
 */
static void check_prepared(void)
{
    ++calls;
    CHECK(current_owner && !current_owner->state.dead);
    CHECK(!current_owner->input.captured && !current_owner->input.key_owner);
    CHECK(!current_owner->input.held_key && !current_owner->input.native_capture);
#ifdef TACTIK_SDL_APP_TEXT
    if (popup_owner)
    {
        CHECK(popup_present(popup_owner, popup_kind) == popup_kept);
    }
#endif
}

/**
 * @brief Simulates a file being overwritten after a gesture check.
 * @param type The type of file dialog; OPENFILE in this test.
 * @param callback Required SDK callback with temporary response.
 * @param context Borrowed callback context before return.
 * @param properties Live SDK properties; borrowed and not changed.
 * @return Does not return anything; undo does not create any possessive paths.
 */
static void SDLCALL show_file(SDL_FileDialogType type,
                              SDL_DialogFileCallback callback,
                              void *context,
                              SDL_PropertiesID properties)
{
    const char *paths[] = { NULL };
    (void)properties;
    CHECK(type == SDL_FILEDIALOG_OPENFILE);
    check_prepared();
    callback(context, paths, -1);
}

/**
 * @brief Simulates message confirmation after gesture verification.
 * @param data Borrowing SDL settings before returning; not NULL.
 * @param selected Required output of the SDK button.
 * @return true; the actual system UI is not opened.
 */
static bool SDLCALL show_message(const SDL_MessageBoxData *data, int *selected)
{
    CHECK(data->numbuttons == 1);
    check_prepared();
    *selected = TKUI_DIALOG_OK;
    return true;
}

#ifdef TACTIK_SDL_APP_TEXT
/** @brief The context lives longer than the undone slider and can be closed by its owner. */
typedef struct gesture_context
{
    tkui_window *owner;
    int action, completed;
} gesture_context;

/**
 * @brief Checks the Slider cancellation before SDK and changes the owner availability/lifetime.
 * @param event Borrowed UTF-8 snapshot under lifetime guard; not NULL.
 * @param context Borrowed gesture_context before window destruction; not NULL.
 * @return Returns nothing; action=1 disables, 2 closes owner, 3 starts update.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    gesture_context *value = (gesture_context *)context;
    if (event->type == TKUI_SLIDER_DRAG_COMPLETED)
    {
        ++value->completed;
        CHECK(event->cancel && !tkui_slider_get_dragging(event->source));
        CHECK(!value->owner->input.captured && !value->owner->input.key_owner);
        CHECK(!value->owner->input.held_key);
        if (value->action == 1)
        {
            tkui_set_enabled(value->owner, 0);
            CHECK(tkui_app_last_status(value->owner->state.app) == TKUI_OK);
        }
        else if (value->action == 2)
        {
            tkui_window_destroy(value->owner);
        }
        else if (value->action == 3)
        {
            CHECK(tkui_window_begin_update(value->owner) == TKUI_OK);
        }
    }
}

/**
 * @brief Checks both SDK paths and close/disable owner from undo drag.
 * @param app Live application UI thread; not NULL, borrowed.
 * @return Does not return anything; frees the windows and results, checks for TUI OOM.
 */
static void test_gestures(tkui_app *app)
{
    int file, action;
    for (file = 0; file < 2; ++file)
    {
        for (action = 0; action < 4; ++action)
        {
            gesture_context context = { 0 };
            tkui_file_dialog_options_utf8 options = { 0 };
            tkui_file_selection_utf8 selection = { 0 };
            tkui_dialog_result result;
            tkui_widget *slider, *button;
            int before = calls;
            current_owner = tkui_window_create_utf8(app, "dialog gesture", 200, 120);
            CHECK(current_owner);
            if (!current_owner)
            {
                continue;
            }
            slider = tkui_slider(current_owner, 25);
            button = tkui_button(current_owner, L"Button");
            CHECK(slider && button);
            if (!slider || !button)
            {
                tkui_window_destroy(current_owner);
                continue;
            }
            context.owner = current_owner;
            context.action = action;
            CHECK(tkui_on_event_utf8(slider, receive, &context, NULL) == TKUI_OK);
            current_owner->input.focused = button->state.id;
            current_owner->input.hovered = slider->state.id;
            current_owner->input.captured = slider->state.id;
            current_owner->input.key_owner = button->state.id;
            current_owner->input.held_key = TKUI_PRESS_KEY_SPACE;
            slider->state.pressed = 1;
            button->state.pressed = 1;
            slider->state.slider.dragging = 1;
            /* Cancellation and SDK response should not require new custom allocations. */
            tkui_test_fail_allocations_after(0);
            result = file ? tkui_file_dialog_show_utf8(app, current_owner, &options, &selection)
                          : tkui_message_box_utf8(app,
                                                  current_owner,
                                                  "Title",
                                                  "Text",
                                                  TKUI_MESSAGE_OK,
                                                  TKUI_MESSAGE_ICON_NONE,
                                                  0);
            tkui_test_reset_allocations();
            CHECK(context.completed == 1);
            CHECK(result == (action ? TKUI_DIALOG_NONE
                             : file ? TKUI_DIALOG_CANCEL
                                    : TKUI_DIALOG_OK));
            CHECK(calls == before + !action);
            CHECK(tkui_app_last_status(app) == (action ? TKUI_ERROR_ARGUMENT : TKUI_OK));
            if (!action)
            {
                CHECK(!slider->state.pressed && !button->state.pressed);
                CHECK(current_owner->input.focused == button->state.id);
                CHECK(current_owner->input.hovered == slider->state.id);
            }
            tkui_file_selection_clear_utf8(&selection);
            if (action == 3)
            {
                CHECK(tkui_window_end_update(current_owner) == TKUI_OK);
            }
            tkui_window_destroy(current_owner);
        }
    }
    current_owner = NULL;
}

/**
 * @brief Checks closing all popup before SDK and saving the panel of independent window.
 * @param app Live application UI thread; not NULL, borrowed.
 * @return Returns nothing; checks file/message without new TUI allocations on closing.
 */
static void test_popups(tkui_app *app)
{
    int file, keep, kind;
    for (file = 0; file < 2; ++file)
    {
        for (keep = 0; keep < 2; ++keep)
        {
            for (kind = 0; kind < 7; ++kind)
            {
                tkui_widget *node = NULL;
                tkui_status status = TKUI_OK;
                tkui_file_dialog_options_utf8 options = { 0 };
                tkui_file_selection_utf8 selection = { 0 };
                tkui_dialog_result result;
                current_owner = tkui_window_create_utf8(app, "system owner", 320, 200);
                popup_owner =
                    keep ? tkui_window_create_utf8(app, "popup owner", 320, 200) : current_owner;
                CHECK(current_owner && popup_owner);
                if (!current_owner || !popup_owner)
                {
                    if (keep)
                    {
                        tkui_window_destroy(popup_owner);
                    }
                    tkui_window_destroy(current_owner);
                    popup_owner = NULL;
                    continue;
                }
                if (kind == 0 || kind == 6)
                {
                    node = tkui_button(popup_owner, L"Anchor");
                }
                else if (kind == 1)
                {
                    node = tkui_combo_box(popup_owner);
                    CHECK(tkui_combo_box_add_item_utf8(node, "Item 🚀", NULL) == TKUI_OK);
                }
                else if (kind == 2)
                {
                    node = tkui_number_box(popup_owner, 25);
                    CHECK(tkui_number_box_set_spin_button_placement(
                              node, TKUI_NUMBER_SPIN_COMPACT) == TKUI_OK);
                }
                else if (kind == 3)
                {
                    node = tkui_calendar_date_picker(popup_owner);
                }
                else if (kind == 4)
                {
                    node = tkui_date_picker(popup_owner);
                }
                else
                {
                    node = tkui_time_picker(popup_owner);
                }
                CHECK(node);
                tkui_window_show(popup_owner);
                if (kind == 0)
                {
                    tkui_widget *menu = tkui_menu(popup_owner);
                    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
                    item.text = "Command";
                    CHECK(tkui_menu_add_item_utf8(menu, -1, &item) == 0);
                    status = tkui_menu_show(menu, node);
                }
                else if (kind == 6)
                {
                    /* The tooltip expectation should also disappear before the next modal prepare. */
                    CHECK(tkui_set_tooltip_utf8(node, "Tooltip") == TKUI_OK);
                    popup_owner->tooltip_target = node->state.id;
                    popup_owner->tooltip_ready = 1;
                    popup_owner->tooltip_since = tkui_sdl_ticks();
                }
                else
                {
                    tkui_sdl_app_sdk_guard guard;
                    tkui_sdl_app_dispatch_begin(app);
                    guard = tkui_sdl_app_sdk_enter(app);
                    status = kind == 1   ? tkui_sdl_app_combo_popup_open(node, 0)
                             : kind == 2 ? tkui_sdl_app_number_popup_open(node)
                                         : tkui_sdl_app_picker_popup_open(node);
                    tkui_sdl_app_sdk_leave(app, guard);
                    CHECK(tkui_sdl_app_dispatch_end(app, status) == TKUI_OK);
                }
                CHECK(status == TKUI_OK && popup_present(popup_owner, kind));
                popup_kind = kind;
                popup_kept = keep;
                tkui_test_fail_allocations_after(0);
                result = file ? tkui_file_dialog_show_utf8(app, current_owner, &options, &selection)
                              : tkui_message_box_utf8(app,
                                                      current_owner,
                                                      "Title",
                                                      "Text",
                                                      TKUI_MESSAGE_OK,
                                                      TKUI_MESSAGE_ICON_NONE,
                                                      0);
                tkui_test_reset_allocations();
                CHECK(result == (file ? TKUI_DIALOG_CANCEL : TKUI_DIALOG_OK));
                CHECK(tkui_app_last_status(app) == TKUI_OK);
                CHECK(popup_present(popup_owner, kind) == keep);
                tkui_file_selection_clear_utf8(&selection);
                if (keep)
                {
                    tkui_window_destroy(popup_owner);
                }
                tkui_window_destroy(current_owner);
                popup_owner = NULL;
            }
        }
    }
    current_owner = NULL;
}
#endif

/**
 * @brief Checks the SDK preparation and the release of resources after callbacks are cancelled.
 * @return Zero on success, one on failure; without text checks the basic SDK display.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (!app)
    {
        return 1;
    }
    tkui_sdl_app_test_file_dialog = show_file;
    tkui_sdl_app_test_message_box = show_message;
#ifdef TACTIK_SDL_APP_TEXT
    test_gestures(app);
    test_popups(app);
#else
    current_owner = tkui_window_create_utf8(app, "minimal dialog", 200, 120);
    CHECK(current_owner);
    if (current_owner)
    {
        CHECK(tkui_message_box_utf8(
                  app, current_owner, "", "", TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
              TKUI_DIALOG_OK);
    }
#endif
    tkui_sdl_app_test_file_dialog = NULL;
    tkui_sdl_app_test_message_box = NULL;
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
