/** @file test_sdl_app_popup_replacement.c @brief Atomic replacement of working picker by foreign popup. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_picker_internal.h"
#include "../../src/platform/tkui_sdl_datetime_panel.h"
#include "../../src/platform/tkui_sdl_app_number_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief The new owners use different production ways of preparation and publication. */
typedef enum replacement_kind
{
    REPLACE_MENU,
    REPLACE_COMBO,
    REPLACE_NUMBER
} replacement_kind;

/** @brief The scene has all handles before window destruction and a user event counter. */
typedef struct replacement_scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *picker, *anchor, *menu, *combo, *number;
    int events;
} replacement_scene;

/** @brief Independent expectations of the old working panel before the start of the unsuccessful replacement. */
typedef struct replacement_snapshot
{
    tkui_sdl_datetime_panel *panel;
    tkui_sdl_combo_panel *nested;
    tkui_sdl_datetime_lists *lists;
    tkui_sdl_datetime_view *view;
    tkui_sdl_picker_view *anchor_view;
    tkui_calendar_state calendar;
    tkui_datetime_state datetime;
    tkui_date date;
    tkui_time time;
    tkui_core_rect bounds;
    int nested_selected;
    uint64_t serial, input_serial;
    size_t live;
} replacement_snapshot;

/**
 * @brief Addresses a line number violation and SDL diagnostics.
 * @param valid Nonzero on success.
 * @param line The number of the source line to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Popup replacement %d: %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Considers user changes and activations of the source or new owner.
 * @param event Borrowed UTF-8 snapshot at callback time, not NULL.
 * @param context Borrowed live scene, not NULL.
 * @return Returns nothing; preparing, canceling and replacing a popup should not change the counter.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    replacement_scene *scene = (replacement_scene *)context;
    if (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE || event->type == TKUI_MENU)
    {
        ++scene->events;
    }
}

/**
 * @brief Deliver the command to the picker worker by the same production handler that serves the runner.
 * @param scene Live scene with main list bar, not NULL.
 * @param code The TKUI_SDL_KEY_* semantic key or space.
 * @return Processing status; the helper reads the current panel every time, without holding the old pointer.
 */
static tkui_status picker_key(replacement_scene *scene, uint32_t code)
{
    tkui_sdl_datetime_panel *panel = scene->app->picker_list_popup;
    tkui_sdl_event event = { 0 };
    tkui_status status;
    int handled = 0;
    CHECK(panel);
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    event.window = panel->native;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = code;
    status = tkui_sdl_app_picker_popup_event(scene->app, &event, &handled);
    CHECK(handled);
    return status;
}

/**
 * @brief Prepares the present form and all new owners before the opening of the working session.
 * @param scene Mandatory output of handles and event counter; lives until the destroy window.
 * @param kind The source DATE_PICKER or TIME_PICKER.
 * @param replacement The type of new popup that defines the preselected logical focus.
 * @return One for successful preparation, zero for failure to create; partial app should be deleted.
 */
static int create_scene(replacement_scene *scene,
                        tkui_widget_kind kind,
                        replacement_kind replacement)
{
    tkui_widget *column;
    tkui_layout layout = tkui_layout_default();
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    tkui_date minimum = { 2023, 1, 1 }, maximum = { 2025, 12, 31 };
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 23, 45 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    memset(scene, 0, sizeof(*scene));
    scene->app = tkui_app_create();
    CHECK(scene->app);
    if (!scene->app)
    {
        return 0;
    }
    scene->window = tkui_window_create_utf8(scene->app, "Atomic mixed popup", 480, 300);
    CHECK(scene->window);
    if (!scene->window)
    {
        return 0;
    }
    column = tkui_column_layout(scene->window);
    layout.width = TKUI_FILL;
    layout.height = TKUI_FILL;
    layout.padding = 12;
    layout.gap = 8;
    CHECK(column && tkui_set_layout(column, &layout) == TKUI_OK);
    scene->picker = kind == TKUI_DATE_PICKER ? tkui_date_picker(column) : tkui_time_picker(column);
    scene->anchor = tkui_button_utf8(column, "Commands");
    scene->combo = tkui_combo_box(column);
    scene->number = tkui_number_box(column, 5);
    scene->menu = tkui_menu(column);
    CHECK(scene->picker && scene->anchor && scene->combo && scene->number && scene->menu);
    if (!scene->picker || !scene->anchor || !scene->combo || !scene->number || !scene->menu)
    {
        return 0;
    }
    if (kind == TKUI_DATE_PICKER)
    {
        CHECK(tkui_date_picker_set_range(scene->picker, &minimum, &maximum) == TKUI_OK);
        CHECK(tkui_date_picker_set_date(scene->picker, &date) == TKUI_OK);
        CHECK(tkui_date_picker_set_locale_utf8(scene->picker, "en-US") == TKUI_OK);
    }
    else
    {
        CHECK(tkui_time_picker_set_clock_format(scene->picker, TKUI_CLOCK_12_HOUR) == TKUI_OK);
        CHECK(tkui_time_picker_set_minute_increment(scene->picker, 15) == TKUI_OK);
        CHECK(tkui_time_picker_set_time(scene->picker, &time) == TKUI_OK);
    }
    CHECK(tkui_combo_box_add_item_utf8(scene->combo, "First", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_add_item_utf8(scene->combo, "Second", NULL) == TKUI_OK);
    CHECK(tkui_combo_box_set_current_index(scene->combo, 0) == TKUI_OK);
    CHECK(tkui_number_box_set_spin_button_placement(scene->number, TKUI_NUMBER_SPIN_COMPACT) ==
          TKUI_OK);
    item.text = "Command";
    item.command_id = 10;
    CHECK(tkui_menu_add_item_utf8(scene->menu, -1, &item) == 0);
    CHECK(tkui_on_event_utf8(scene->picker, receive, scene, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(scene->combo, receive, scene, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(scene->number, receive, scene, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(scene->menu, receive, scene, NULL) == TKUI_OK);
    tkui_window_show(scene->window);
    /* The new NumberBox does not have a public show; its production open should already have an owner focus. */
    tkui_focus(replacement == REPLACE_NUMBER  ? scene->number
               : replacement == REPLACE_COMBO ? scene->combo
                                              : scene->anchor);
    tkui_sdl_app_dispatch_begin(scene->app);
    guard = tkui_sdl_app_sdk_enter(scene->app);
    status = tkui_sdl_app_menu_prepare_owner(scene->window);
    tkui_sdl_app_sdk_leave(scene->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(scene->app, status) == TKUI_OK);
    CHECK(tkui_picker_set_open(scene->picker, 1) == TKUI_OK);
    if (!scene->app->picker_list_popup)
    {
        return 0;
    }
    /* The working value is different from the accepted one, and the next list holds another preview. */
    CHECK(picker_key(scene, ' ') == TKUI_OK);
    CHECK(picker_key(scene, TKUI_SDL_KEY_HOME) == TKUI_OK);
    CHECK(picker_key(scene, TKUI_SDL_KEY_ENTER) == TKUI_OK);
    CHECK(picker_key(scene, ' ') == TKUI_OK);
    CHECK(picker_key(scene, TKUI_SDL_KEY_DOWN) == TKUI_OK);
    CHECK(scene->app->picker_list_popup && scene->app->picker_list_popup->combo);
    return scene->app->picker_list_popup && scene->app->picker_list_popup->combo;
}

/**
 * @brief Copy all observed invariants of the live old picker before attempting to replace.
 * @param scene A live scene with the main and nested panels unfolded, not NULL.
 * @param snapshot Required independent exit without ownership of resources.
 * @return Nothing is returned; real models and resources are not changed.
 */
static void save_snapshot(const replacement_scene *scene, replacement_snapshot *snapshot)
{
    tkui_sdl_datetime_panel *panel = scene->app->picker_list_popup;
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->panel = panel;
    snapshot->nested = panel->combo;
    snapshot->lists = panel->lists;
    snapshot->view = panel->view;
    snapshot->anchor_view = scene->picker->picker->view;
    snapshot->calendar = scene->picker->state.calendar;
    snapshot->datetime = scene->picker->state.datetime;
    snapshot->date = panel->lists->date;
    snapshot->time = panel->lists->time;
    snapshot->bounds = scene->picker->state.layout_bounds;
    snapshot->nested_selected = panel->combo->view->selected;
    snapshot->serial = scene->app->picker_serial;
    snapshot->input_serial = scene->picker->picker->input_serial;
    snapshot->live = tkui_test_live_allocations();
}

/**
 * @brief Checks to save the old popup after failure, without renaming the outdated pointers.
 * @param scene Live scene after failed to open new popup, not NULL.
 * @param snapshot Borrowing independent expectations before attempt, not NULL.
 * @return Does not return anything; checks do not allocate memory or change the work session.
 */
static void check_preserved(const replacement_scene *scene, const replacement_snapshot *snapshot)
{
    tkui_app *app = scene->app;
    tkui_sdl_datetime_panel *panel = app->picker_list_popup;
    CHECK(panel == snapshot->panel && app->picker_active == scene->picker);
    CHECK(!app->picker_popup && !app->combo_popup && !app->number_popup && !app->state.menu_active);
    CHECK(!tkui_menu_is_open(scene->menu) && tkui_picker_get_open(scene->picker));
    CHECK(scene->picker->picker->view == snapshot->anchor_view);
    CHECK(!memcmp(&scene->picker->state.calendar, &snapshot->calendar, sizeof(snapshot->calendar)));
    CHECK(!memcmp(&scene->picker->state.datetime, &snapshot->datetime, sizeof(snapshot->datetime)));
    CHECK(
        !memcmp(&scene->picker->state.layout_bounds, &snapshot->bounds, sizeof(snapshot->bounds)));
    CHECK(app->picker_serial == snapshot->serial && !scene->events);
    CHECK(scene->picker->picker->input_serial == snapshot->input_serial);
    CHECK(tkui_test_live_allocations() == snapshot->live);
    if (panel == snapshot->panel)
    {
        CHECK(panel->combo == snapshot->nested && panel->lists == snapshot->lists);
        CHECK(panel->view == snapshot->view);
        CHECK(!memcmp(&panel->lists->date, &snapshot->date, sizeof(snapshot->date)));
        CHECK(!memcmp(&panel->lists->time, &snapshot->time, sizeof(snapshot->time)));
        if (panel->combo == snapshot->nested)
        {
            CHECK(panel->combo->view->selected == snapshot->nested_selected);
        }
    }
}

/**
 * @brief Calls public Menu/Combo show or production COMPACT open under lifetime guard.
 * @param scene A live scene with a pre-created new owner, not NULL.
 * @param replacement The appearance of the new popup.
 * @return Preparation/show/publication status; NumberBox is not yet providing public show.
 */
static tkui_status open_replacement(replacement_scene *scene, replacement_kind replacement)
{
    tkui_status status;
    if (replacement == REPLACE_MENU)
    {
        return tkui_menu_show(scene->menu, scene->anchor);
    }
    if (replacement == REPLACE_COMBO)
    {
        return tkui_combo_box_show_popup(scene->combo);
    }
    tkui_sdl_app_dispatch_begin(scene->app);
    status = tkui_sdl_app_number_popup_open(scene->number);
    return tkui_sdl_app_dispatch_end(scene->app, status);
}

/**
 * @brief Checks the failure of the menu_show_at coordinates before canceling the already opened working picker.
 * @param scene A live scene with a positive anchor indentation and two non-NULL popup windows.
 * @return Returns nothing; INT_MAX plus positive indentation is not represented in SDL int.
 */
static void coordinate_case(replacement_scene *scene)
{
    replacement_snapshot snapshot;
    double scale = scene->window->size.display_scale;
    double x = ((double)scene->anchor->state.layout_bounds.left + INT_MAX * scale) *
               scene->window->size.width / scene->window->size.pixel_width;
    double y = ((double)scene->anchor->state.layout_bounds.top + INT_MAX * scale) *
               scene->window->size.height / scene->window->size.pixel_height;
    save_snapshot(scene, &snapshot);
    /* Positive padding checks the border already at 100% and at normal high DPI. */
    CHECK(x > INT_MAX || y > INT_MAX);
    CHECK(tkui_menu_show_at(scene->menu, scene->anchor, INT_MAX, INT_MAX) == TKUI_ERROR_ARGUMENT);
    check_preserved(scene, &snapshot);
}

/**
 * @brief Selects each own OOM preparation and displays a new popup type.
 * @param kind Old DATE_PICKER or TIME_PICKER with independent working model.
 * @param replacement New MenuFlyout, ComboBox or COMPACT NumberBox.
 * @return Returns nothing; the first success closes both old SDK childs without events.
 */
static void replacement_case(tkui_widget_kind kind, replacement_kind replacement)
{
    replacement_scene scene;
    replacement_snapshot snapshot;
    size_t budget;
    int succeeded = 0;
    if (!create_scene(&scene, kind, replacement))
    {
        tkui_app_destroy(scene.app);
        return;
    }
    if (replacement == REPLACE_MENU)
    {
        coordinate_case(&scene);
        if (!scene.app->picker_list_popup || !scene.app->picker_list_popup->combo)
        {
            tkui_window_destroy(scene.window);
            tkui_app_destroy(scene.app);
            return;
        }
    }
    save_snapshot(&scene, &snapshot);
    for (budget = 0; budget < 2048; ++budget)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(budget);
        status = open_replacement(&scene, replacement);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        check_preserved(&scene, &snapshot);
        if (scene.app->picker_list_popup != snapshot.panel)
        {
            /* After the atomicity is broken, the old pointer is no longer used. */
            break;
        }
    }
    CHECK(succeeded && budget > 0 && budget < 2048);
    CHECK(!scene.app->picker_active && !scene.app->picker_popup && !scene.app->picker_list_popup);
    CHECK(!tkui_picker_get_open(scene.picker) && !scene.events);
    CHECK(!memcmp(&scene.picker->state.calendar, &snapshot.calendar, sizeof(snapshot.calendar)));
    CHECK(!memcmp(&scene.picker->state.datetime, &snapshot.datetime, sizeof(snapshot.datetime)));
    if (replacement == REPLACE_MENU)
    {
        CHECK(tkui_menu_is_open(scene.menu) && scene.app->state.menu_active == scene.menu);
        CHECK(!scene.app->combo_popup && !scene.app->number_popup);
    }
    else if (replacement == REPLACE_COMBO)
    {
        CHECK(scene.app->combo_popup && scene.app->combo_active == scene.combo);
        CHECK(!scene.app->state.menu_active && !scene.app->number_popup);
    }
    else
    {
        CHECK(scene.app->number_popup && scene.app->number_active == scene.number);
        CHECK(!scene.app->state.menu_active && !scene.app->combo_popup);
    }
    tkui_window_destroy(scene.window);
    CHECK(!scene.app->picker_active && !scene.app->picker_list_popup);
    CHECK(!scene.app->combo_popup && !scene.app->number_popup && !scene.app->state.menu_active);
    tkui_app_destroy(scene.app);
}

/**
 * @brief Launches two default variants for the selected path of the new popup.
 * @param argc The number of arguments; without a group, all three paths are tested.
 * @param argv argv[1] can be menu, combo, or number; other groups are ignored.
 * @return Zero for success, one for breach/leak, two for unknown group.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    int group;
    SDL_SetMainReady();
    if (argc > 1 && strcmp(argv[1], "menu") && strcmp(argv[1], "combo") &&
        strcmp(argv[1], "number"))
    {
        return 2;
    }
    for (group = REPLACE_MENU; group <= REPLACE_NUMBER; ++group)
    {
        static const char *names[] = { "menu", "combo", "number" };
        if (argc == 1 || !strcmp(argv[1], names[group]))
        {
            replacement_case(TKUI_DATE_PICKER, (replacement_kind)group);
            replacement_case(TKUI_TIME_PICKER, (replacement_kind)group);
            CHECK(tkui_test_live_allocations() == baseline);
        }
    }
    return failures ? 1 : 0;
}
