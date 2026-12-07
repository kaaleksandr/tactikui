/**
 * @file main.cpp
 * @brief Checks UTF-16/UTF-8 from the installed package through regular CRT and C++14.
 */
#include "tactik/tui.hpp"
#include "tactik/tkui_utf8.hpp"
#include <cstdio>
#include <cstring>
#include <cwchar>

/**
 * @brief Checks the installed library without showing a window and without its own entry point.
 * @return 0 after creation, reading UTF-16/UTF-8 and deletion; 1..9 for contract violation.
 */
int main()
{
    {
        tactik::application app;
        if (!app)
        {
            return 1;
        }

        auto window = app.create_window(L"CRT consumer smoke", 360, 160);
        if (!window)
        {
            return 2;
        }

        auto button = tactik::utf8::button(window.root(), u8"Защита");
        if (!button || button.status() != TKUI_OK)
        {
            return 3;
        }

        const tactik::widget_id button_id = button.id();
        if (button_id == TKUI_WIDGET_ID_NONE || !app.find(button_id))
        {
            return 4;
        }

        /* The local array address is passed to the library: the function requires stack protection. */
        wchar_t caption[64] = { 0 };
        const std::size_t capacity = sizeof(caption) / sizeof(caption[0]);
        if (tkui_get_text(button.get(), caption, capacity) != 7 ||
            std::wcscmp(caption, L"Защита") != 0)
        {
            return 5;
        }

        /* The UTF-8 header should allow the characters of the installed package. */
        const char unicode_text[] = u8"Ж😀";
        char utf8_caption[64] = { 0 };
        if (tactik::utf8::set_text(button, unicode_text) != TKUI_OK)
        {
            return 8;
        }
        if (tactik::utf8::get_text(button, utf8_caption, sizeof(utf8_caption)) !=
                sizeof(unicode_text) ||
            std::strcmp(utf8_caption, unicode_text) != 0)
        {
            return 9;
        }

        window.destroy();
        if (window)
        {
            return 6;
        }
        if (app.find(button_id))
        {
            return 7;
        }
        /* A non-holding button after destroy is not read; the app is released after the window. */
    }

    std::puts("Installed TactikUI C++14 UTF-8 CRT consumer passed.");
    return 0;
}
