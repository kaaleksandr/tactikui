/** @file main.cpp @brief A standalone C++14 consumer of the installed UTF-8 SDL wrapper. */
#include <tactik/tkui_utf8.hpp>
#include "consumer.h"

/**
 * @brief Checks RAII application/window and C ABI through the set public headers.
 * @return Zero on success, one on failure; the destructors release the window and application.
 */
int main()
{
    tactik::application app;
    if (!app)
    {
        return 1;
    }
    tactik::window window(app, L"Installed C++14", 360, 240);
    return !window || check_window(app.get(), window.get());
}
