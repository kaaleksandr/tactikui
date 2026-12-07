/** @file main.c @brief A standalone C99 consumer of the installed SDL package. */
#include "consumer.h"

/**
 * @brief Creates a regular CRT application and checks the installed public SDL C ABI.
 * @return Zero on success, one on failure; all resources are released.
 */
int main(void)
{
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    int result;
    if (!app)
    {
        return 1;
    }
    window = tkui_window_create_utf8(app, "Installed C99", 360, 240);
    result = !window || check_window(app, window);
    tkui_app_destroy(app);
    return result;
}
