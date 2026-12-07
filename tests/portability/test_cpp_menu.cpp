/** @file @brief Checks of C++14 typed menus, assignment and error saving. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

/** @brief Type equality without dependence on the standard execution library. */
template <class First, class Second>
struct same_type
{
    static constexpr bool value = false;
};

template <class Type>
struct same_type<Type, Type>
{
    static constexpr bool value = true;
};

static_assert(same_type<decltype(tactik::widget().menu()), tactik::menu>::value,
              "The menu factory returns a typed view");
static_assert(same_type<decltype(tactik::column_layout().menu_bar()), tactik::menu_bar>::value,
              "Container factories return a typed menu bar");
static_assert(same_type<decltype(tactik::button().menu(tactik::widget())), tactik::button>::value,
              "Attaching a menu preserves the button type");
static_assert(same_type<decltype(tactik::edit_line().context_menu(tactik::widget())),
                        tactik::edit_line>::value,
              "Attaching a context menu preserves the edit type");
static_assert(noexcept(tactik::menu().show_at(tactik::widget(), 0, 0)),
              "Menu operations remain usable without exceptions");

static int failures;

/**
 * @brief Determines the cause of the condition failure and accounts for the error.
 * @param condition Condition to be tested; false records an error with the passed explanation.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No return value.
 */
static void require(bool condition, const char *message) noexcept
{
    if (!condition)
    {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
}

/**
 * @brief Checks the copying of settings, typing, and general menu assignments.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_menu_views(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ menus", 400, 240);
    auto root = window.root().column_layout();
    auto menu = root.menu();
    auto bar = root.menu_bar();
    auto button = root.button(L"Actions");
    auto edit = root.edit_line(L"Context");
    require(window && root && menu && bar && button && edit, "Create typed menu components");
    if (!window || !root || !menu || !bar || !button || !edit)
    {
        return;
    }
    require(menu.kind() == tactik::widget_kinds::menu &&
                bar.kind() == tactik::widget_kinds::menu_bar,
            "Typed views retain the new component kinds");
    require(!tactik::menu(bar.as_widget()) && !tactik::menu_bar(menu.as_widget()),
            "Flyout and bar wrappers reject one another");
    require(menu.text_align() == TKUI_TEXT_LEFT && bar.text_align() == TKUI_TEXT_LEFT,
            "Flyouts and menu bars default to left-aligned text");
    for (int alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
    {
        const auto value = static_cast<tkui_text_align>(alignment);
        menu.text_align(value);
        bar.text_align(value);
        require(menu.text_align() == value && bar.text_align() == value &&
                    menu.status() == tactik::status_codes::ok &&
                    bar.status() == tactik::status_codes::ok,
                "Typed menu views configure and report each text alignment");
    }

    wchar_t title[] = L"Open";
    int payload = 42;
    auto item = tactik::make_menu_item();
    item.text = title;
    item.command_id = 7;
    item.shortcut_text = L"Ctrl+O";
    item.data = &payload;
    const int command = menu.add_item(item);
    /* Modifying the source array will reveal that a foreign pointer is being saved instead of a copy of the caption. */
    title[0] = L'X';
    tkui_menu_item read = {};
    require(command >= 0 && menu.get_item(command, read) == tactik::status_codes::ok &&
                std::wcscmp(read.text, L"Open") == 0 && read.data == &payload && read.enabled == 1,
            "Menu add copies strings while get exposes borrowed fields and data");
    item.text = L"Open revised";
    item.enabled = 0;
    menu.set_item(command, item);
    require(menu.get_item(command, read) == tactik::status_codes::ok && !read.enabled &&
                std::wcscmp(read.text, L"Open revised") == 0,
            "Typed menu setters update stored command properties");

    auto submenu = tactik::make_menu_item();
    submenu.kind = tactik::menu_item_kinds::submenu;
    submenu.text = L"File";
    const int file = bar.add_item(submenu);
    const int nested = bar.add_item(file, item);
    require(file >= 0 && nested >= 0 && bar.parent_item_id(nested) == file && bar.item_count() == 2,
            "Menu bar exposes nested stable identifiers");
    require(root.find<tactik::menu>(menu.id()).get() == menu.get() &&
                root.find<tactik::menu_bar>(bar.id()).get() == bar.get(),
            "Typed lookup discovers menus owned by the container");

    button.menu(menu);
    edit.context_menu(menu);
    require(button.menu().get() == menu.get() && edit.context_menu().get() == menu.get() &&
                button.status() == tactik::status_codes::ok &&
                edit.status() == tactik::status_codes::ok,
            "Buttons and native edits accept typed borrowed menu references");
    button.menu(tactik::widget());
    edit.context_menu(tactik::widget());
    require(!button.menu() && !edit.context_menu(), "Empty references detach assigned menus");
    require(!menu.is_open() && !bar.is_open(), "Creating and attaching menus does not open them");

    /* The old number should not start to denote the new command even after full clear. */
    menu.remove_item(command).clear();
    const int replacement = menu.add_item(item);
    require(replacement > command && menu.item_count() == 1,
            "Typed operations preserve non-reusable command identifiers");
    menu.set_item(-1, item).hide();
    require(menu.status() == tactik::status_codes::error_argument,
            "A later successful operation does not erase a menu error");
    menu.clear_status();
    menu.clear();
    require(menu.status() == tactik::status_codes::ok && menu.item_count() == 0,
            "Clearing the remembered result permits subsequent menu configuration");
    bar.remove_item(file);
    require(bar.item_count() == 0, "Removing a submenu removes its descendants");
}

/**
 * @brief Opens the assigned menu through the specific button type and checks the result.
 * @param button A typified button of the class being tested; the component remains with the application.
 * @param menu A component borrowing object; its native resources belong to the application.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
template <class Button>
static void check_button_menu(Button button, tactik::menu menu, const char *message) noexcept
{
    static_assert(same_type<decltype(button.show_menu()), Button>::value,
                  "Opening a menu preserves the concrete button type");
    static_assert(noexcept(button.show_menu()), "Opening a button menu does not throw");

    const auto opened = button.menu(menu).show_menu();
    require(opened && opened.get() == button.get() && opened.status() == tactik::status_codes::ok &&
                menu.is_open() && menu.as_widget().menu_is_open(),
            message);
    menu.hide();
    require(!menu.is_open() && !menu.as_widget().menu_is_open() &&
                menu.status() == tactik::status_codes::ok,
            "Closing the assigned flyout permits the next typed button to open it");
}

/**
 * @brief Tests the opening of the external MenuFlyout by all seven button types.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_button_menu_views(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ button menus", 400, 360);
    auto root = window.root().column_layout().padding(8).gap(4);
    auto menu = root.menu();
    auto button = root.button(L"Button").height(32);
    auto repeat = root.repeat_button(L"Repeat").height(32);
    auto hyperlink = root.hyperlink_button(L"Hyperlink").height(32);
    auto drop_down = root.drop_down_button(L"Drop down").height(32);
    auto split = root.split_button(L"Split").height(32);
    auto toggle_split = root.toggle_split_button(L"Toggle split").height(32);
    auto toggle = root.toggle_button(L"Toggle").height(32);
    require(window && root && menu && button && repeat && hyperlink && drop_down && split &&
                toggle_split && toggle,
            "Create all typed buttons and their shared external flyout");
    if (!window || !root || !menu || !button || !repeat || !hyperlink || !drop_down || !split ||
        !toggle_split || !toggle)
    {
        return;
    }

    auto item = tactik::make_menu_item();
    item.text = L"Action";
    item.command_id = 1;
    const int command = menu.add_item(item);
    require(command >= 0, "Create an enabled command for the assigned button flyout");
    if (command < 0)
    {
        return;
    }

    window.update_layout();
    /* The Popup belongs to the common window; virtual components do not have their own HWND. */
    window.show();
    check_button_menu(button, menu, "Button opens its assigned flyout through its typed view");
    check_button_menu(
        repeat, menu, "RepeatButton opens its assigned flyout through its typed view");
    check_button_menu(
        hyperlink, menu, "HyperlinkButton opens its assigned flyout through its typed view");
    check_button_menu(
        drop_down, menu, "DropDownButton opens its assigned flyout through its typed view");
    check_button_menu(split, menu, "SplitButton opens its assigned flyout through its typed view");
    check_button_menu(
        toggle_split, menu, "ToggleSplitButton opens its assigned flyout through its typed view");
    check_button_menu(
        toggle, menu, "ToggleButton opens its assigned flyout through its typed view");
}

/**
 * @brief Verifies that the object event provides the command data without copying.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_menu_event() noexcept
{
    int payload = 17;
    tkui_event native = {};
    native.type = TKUI_MENU;
    native.value = 25;
    native.index = 8;
    native.text = L"Copy";
    native.data = &payload;
    tactik::event event(native);
    require(event.type() == tactik::event_types::menu && event.value() == 25 &&
                event.index() == 8 && event.data() == &payload &&
                std::wcscmp(event.text(), L"Copy") == 0,
            "Object events expose command, stable item ID, text and application data");
}

/**
 * @brief Performs checks and terminates the process through the standard execution library.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    {
        tactik::application app;
        require(static_cast<bool>(app), "Create application");
        if (app)
        {
            test_menu_views(app);
            test_button_menu_views(app);
            test_menu_event();
        }
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "Typed non-owning menu views preserve heap integrity");
#endif
    return failures ? 1 : 0;
}
