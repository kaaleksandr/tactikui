/** @file test_cpp_utf8.cpp @brief Checks the useful C++14 functions and the unique UTF-8 property. */
#include "tactik/tkui_utf8.hpp"
#include "../cpp_utf8_window_checks.h"
#include "../tkui_test_hooks.h"
extern "C"
{
#include "../../src/platform/tkui_sdl_app_internal.h"
}
#include <cstdio>
#include <cstring>

/** @brief Number of conditions breached. */
static int failures;

/**
 * @brief Tests the output of a C++ script.
 * @param condition Success condition.
 * @param description Required ASCII borrowed description.
 * @return No return value. Increments failures on error.
 */
static void require(bool condition, const char *description)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", description);
        ++failures;
    }
}

/**
 * @brief Checks the type of the created component and the transmission of the first error to the child references.
 * @param parent Borrowed live UI thread container with a known application.
 * @return Does not return anything; records violations and restores the test allocator.
 */
static void test_factories(tactik::widget parent)
{
    auto column = parent.create_utf8<tactik::column_layout>();
    auto checkbox = column.create_utf8<tactik::checkbox>("Выбор");
    require(column && checkbox && checkbox.checked(true).is_checked(),
            "typed UTF-8 factories create a container and a working checkbox");

    /* Unlike incorrect UTF-8, the memory failure should go to the caller as MEMORY. */
    tkui_test_fail_allocations_after(0);
    auto button = tactik::utf8::button(parent, "OK");
    auto label = tactik::utf8::label(parent, "Label");
    auto input = tactik::utf8::edit_line(parent, "");
    auto editor = tactik::utf8::code_editor(parent, "");
    tkui_test_reset_allocations();
    require(!button && button.status() == TKUI_ERROR_MEMORY, "button reports allocation failure");
    require(!label && label.status() == TKUI_ERROR_MEMORY, "label reports allocation failure");
    require(!input && input.status() == TKUI_ERROR_MEMORY, "edit line reports allocation failure");
    require(!editor && editor.status() == TKUI_ERROR_MEMORY, "editor reports allocation failure");
    require(parent.status() == TKUI_OK, "child creation leaves the parent status intact");

    /* An empty reference preserves the original failure on the next call in the factory chain. */
    auto child = tactik::utf8::label(button, "");
    require(!child && child.status() == TKUI_ERROR_MEMORY, "child keeps the first factory error");

    /* The error of a separate copy of the parent is also preserved when a child is successfully created. */
    auto invalid_setting = parent.read_only();
    auto created = tactik::utf8::edit_line(invalid_setting, "value");
    require(invalid_setting.status() == TKUI_ERROR_ARGUMENT && created &&
                created.status() == TKUI_ERROR_ARGUMENT,
            "a live child inherits the parent's first configuration error");
}

/**
 * @brief Checks UTF-8 captions, overloads typed lists, and snapshots of menus.
 * @param parent The UI thread container, owns the elements being created.
 * @return Returns nothing, records discrepancies and automatically releases the menu snapshot.
 */
static void test_components(tactik::widget parent)
{
    namespace u8 = tactik::utf8;
    const char name[] = "Шаг 🚀";
    char buffer[32]{};
    auto combo = parent.combo_box();
    auto list = parent.list_box();
    auto table = parent.list_view();
    require(u8::add_item(combo, name) == TKUI_OK && u8::find_text(combo, name) == 0 &&
                u8::add_item(list, name) == TKUI_OK &&
                u8::get_item_text(list, 0, buffer, sizeof(buffer)) == sizeof(name) &&
                std::strcmp(buffer, name) == 0,
            "UTF-8 combo and list overloads preserve Unicode");
    require(u8::add_column(table, name, 80, TKUI_TEXT_LEFT) == TKUI_OK &&
                u8::add_item(table, name) == TKUI_OK && u8::find_text(table, 0, name) == 0 &&
                u8::set_item_text(table, 0, 0, "\xff") == TKUI_ERROR_ARGUMENT &&
                u8::get_item_text(table, 0, 0, buffer, sizeof(buffer)) == sizeof(name) &&
                std::strcmp(buffer, name) == 0,
            "invalid UTF-8 leaves the table cell intact");

    auto item = parent.tab_view().add_item_utf8(name);
    auto input = item.edit_line(L"");
    require(item && u8::set_icon_text(item, name) == TKUI_OK &&
                u8::get_icon_text(item, buffer, sizeof(buffer)) == sizeof(name) &&
                u8::set_placeholder(input, name) == TKUI_OK &&
                u8::get_placeholder(input, buffer, sizeof(buffer)) == sizeof(name) &&
                std::strcmp(buffer, name) == 0,
            "UTF-8 tab factories, icons and edit placeholders");
    auto slider = parent.slider();
    const u8::slider_tick tick{ 5, name };
    auto crumbs = parent.breadcrumb_bar();
    const u8::breadcrumb_item path{ name, nullptr };
    require(u8::set_ticks(slider, &tick, 1) == TKUI_OK &&
                u8::get_tick_label(slider, 0, buffer, sizeof(buffer)) == sizeof(name) &&
                u8::set_items(crumbs, &path, 1) == TKUI_OK &&
                u8::get_item_text(crumbs, 0, buffer, sizeof(buffer)) == sizeof(name) &&
                std::strcmp(buffer, name) == 0,
            "UTF-8 tick and breadcrumb descriptions");
    const auto calendar_picker = parent.calendar_date_picker();
    const auto time_picker = parent.time_picker();
    require(u8::set_locale(calendar_picker, "en-US") == TKUI_OK &&
                u8::get_locale(calendar_picker, buffer, sizeof(buffer)) == sizeof("en-US") &&
                u8::set_placeholder(time_picker, name) == TKUI_OK &&
                u8::get_placeholder(time_picker, buffer, sizeof(buffer)) == sizeof(name) &&
                std::strcmp(buffer, name) == 0,
            "UTF-8 operations work across the date and time picker families");
    auto menu = parent.menu();
    auto command = u8::make_menu_item();
    command.text = name;
    const int id = u8::add_item(menu, -1, command);
    u8::menu_snapshot snapshot;
    require(id >= 0 && u8::get_item(menu, id, snapshot) == TKUI_OK,
            "UTF-8 menu returns an owned snapshot");
    command.text = "other";
    require(u8::set_item(menu, id, command) == TKUI_OK && snapshot.get()->item.text &&
                std::strcmp(snapshot.get()->item.text, name) == 0,
            "UTF-8 menu snapshot outlives item mutation");
    require(u8::load_file(parent.picture_box(), nullptr) == TKUI_ERROR_ARGUMENT &&
                u8::load_file(parent.gif_animation(), nullptr) == TKUI_ERROR_ARGUMENT,
            "typed image and animation overloads reject missing paths");
}

/**
 * @brief Checks RAII objects, C++ callback and the preservation of the old wchar_t API.
 * @param app Live application of the current thread; borrowed.
 * @param root A live container; owns the components it creates.
 * @return Returns nothing; independent snapshots are released on exit.
 */
static void test_cpp(tkui_app *app, tkui_widget *root)
{
    const char text[] = "\xd0\x96\xf0\x9f\x98\x80";
    tactik::widget parent(root, app);
    tactik::widget button = tactik::utf8::button(parent, text);
    char buffer[64];
    int calls = 0;
    require(button.get() != nullptr, "C++ UTF-8 button");
    require(tactik::utf8::get_text(button, buffer, sizeof(buffer)) == sizeof(text) &&
                std::strcmp(buffer, text) == 0,
            "C++ UTF-8 text");
    require(tactik::utf8::set_text(button, "new") == TKUI_OK, "C++ UTF-8 setter");
    require(tkui_set_text(button.get(), L"legacy") == TKUI_OK, "legacy wchar_t API remains usable");
    require(tactik::utf8::on_event(button,
                                   /**
                                  * @brief Accepts the call and passes the cancellation to the source event.
                                  * @param event The borrowed snapshot before the callback returns.
                                  * @return Returns nothing; increases the call counter.
                                  */
                                   [&calls](tactik::utf8::event &event) noexcept
                                   {
                                       ++calls;
                                       event.cancel = 1;
                                   }) == TKUI_OK,
            "C++ UTF-8 lambda ownership");
    int cancel = 0;
    /* A common callback guard holds the source until the C++ handler is finished. */
    tkui_sdl_app_dispatch_begin(app);
    cancel = tkui_sdl_app_value_event(button.get(), TKUI_CLICK, 3);
    require(tkui_sdl_app_dispatch_end(app, TKUI_OK) == TKUI_OK, "C++ dispatch cleanup");
    require(calls == 1 && cancel == 1, "C++ UTF-8 callback dispatch");
    require(tkui_on_event_utf8(button.get(), nullptr, nullptr, nullptr) == TKUI_OK,
            "C++ lambda unbind");

    tkui_event_utf8 event = {};
    event.text = text;
    tactik::utf8::event_snapshot snapshot;
    tkui_event classic{};
    classic.text = L"Привет";
    require(tactik::utf8::copy_event(tactik::event(classic, app), snapshot) == TKUI_OK &&
                snapshot.get()->event.text &&
                std::strcmp(snapshot.get()->event.text, "Привет") == 0,
            "C++ classic event converts to an independent UTF-8 snapshot");
    require(tactik::utf8::copy_event(event, snapshot) == TKUI_OK, "C++ snapshot copy");
    tactik::utf8::event_snapshot moved(static_cast<tactik::utf8::event_snapshot &&>(snapshot));
    require(snapshot.get()->storage == nullptr && std::strcmp(moved.get()->event.text, text) == 0,
            "C++ snapshot move transfers ownership");
    snapshot = static_cast<tactik::utf8::event_snapshot &&>(moved);
    require(moved.get()->storage == nullptr && std::strcmp(snapshot.get()->event.text, text) == 0,
            "C++ snapshot move assignment");
    tactik::utf8::menu_snapshot menu_snapshot;
    tactik::utf8::file_selection selection;
    require(menu_snapshot.get()->storage == nullptr && selection.get()->path_count == 0,
            "C++ menu and file results begin empty");
}

/**
 * @brief Runs C++ checks with the entire memory allocation of the library.
 * @return 0 for success, 1 for failure.
 */
int main()
{
    const size_t before = tkui_test_live_allocations();
    require(test_cpp_utf8_window() == 0, "C++ UTF-8 window ownership and arguments");
    tkui_app *app = tkui_app_create();
    require(app != nullptr, "app creation");
    if (!app)
    {
        return 1;
    }
    tkui_window *window = tkui_window_create_utf8(app, "C++ UTF-8", 320, 240);
    require(window != nullptr, "window creation");
    if (window)
    {
        test_factories(tactik::widget(tkui_window_root(window), app));
        test_components(tactik::widget(tkui_window_root(window), app));
        test_cpp(app, tkui_window_root(window));
    }
    tkui_app_destroy(app);
    require(tkui_test_live_allocations() == before, "C++ UTF-8 RAII and callbacks release memory");
    return failures ? 1 : 0;
}
