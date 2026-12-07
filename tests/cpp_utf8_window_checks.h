/** @file @brief General check of the only owner of UTF-8 C++14 window on both backends. */
#ifndef TACTIK_CPP_UTF8_WINDOW_CHECKS_H
#define TACTIK_CPP_UTF8_WINDOW_CHECKS_H
#include "tactik/tkui_utf8.hpp"
#include <cstring>

/**
 * @brief Checks UTF-8 themes, window and dialog titles, move and end ownership.
 * @return Zero on success, one on failure; RAII releases the application and all windows.
 */
static int test_cpp_utf8_window(void)
{
    tactik::application app;
    if (!app)
    {
        return 1;
    }
    tkui_widget_id id = 0;
    auto theme = tactik::utf8::light_theme();
    if (tactik::utf8::theme_from_preset(theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK) != TKUI_OK ||
        tactik::utf8::set_theme(app, theme) != TKUI_OK ||
        tactik::utf8::get_theme(app).surface != theme.surface)
    {
        return 1;
    }
    {
        const char title[] = "Я 🚀";
        char text[32] = { 0 };
        auto window = app.create_window_utf8(title, 240, 160);
        if (!window ||
            tactik::utf8::get_text(window.as_widget(), text, sizeof(text)) != sizeof(title) ||
            std::strcmp(text, title))
        {
            return 1;
        }
        auto dialog = app.create_dialog_utf8(window, title, 220, 100);
        auto invalid_dialog = app.create_dialog_utf8("\xff", 220, 100);
        if (!dialog || invalid_dialog.status() != TKUI_ERROR_ARGUMENT ||
            tactik::utf8::get_text(dialog.as_widget(), text, sizeof(text)) != sizeof(title) ||
            std::strcmp(text, title))
        {
            return 1;
        }
        id = tkui_get_id(reinterpret_cast<tkui_widget *>(window.get()));
        auto moved = static_cast<tactik::window &&>(window);
        if (window.get() != nullptr || !moved ||
            tkui_app_find_widget(app.get(), id) != reinterpret_cast<tkui_widget *>(moved.get()))
        {
            return 1;
        }
    }
    /* Destroying the last owner removes the logical window from the application. */
    if (!id || tkui_app_find_widget(app.get(), id) != nullptr)
    {
        return 1;
    }
    auto invalid = app.create_window_utf8("\xff", 240, 160);
    auto missing = app.create_window_utf8(nullptr, 240, 160);
    return invalid || invalid.status() != TKUI_ERROR_ARGUMENT || missing ||
                   missing.status() != TKUI_ERROR_ARGUMENT
               ? 1
               : 0;
}
#endif
