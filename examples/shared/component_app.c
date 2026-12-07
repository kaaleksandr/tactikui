/** @file @brief Window lifetime and event loop shared by the component examples. */
#include "component_example.h"
#include <string.h>

int example_size(tkui_widget *widget, int width, int height)
{
    tkui_layout layout;
    if (!widget)
    {
        return 0;
    }
    layout = tkui_get_layout(widget);
    layout.width = width;
    layout.height = height;
    return tkui_set_layout(widget, &layout) == TKUI_OK;
}

/**
 * @brief Run a component example, optionally closing its window after construction.
 * @param title Non-null UTF-8 window title, borrowed for the call.
 * @param build Non-null scene builder called once after window creation.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke for the construction test.
 * @return Event loop result, or 1 if setup or the smoke close fails.
 */
int example_run(const char *title, int (*build)(tkui_window *), int argc, char **argv)
{
    tkui_app *app = tkui_app_create();
    tkui_layout layout = tkui_layout_default();
    tkui_window *window;
    int result = 1;

    if (!app)
    {
        return 1;
    }
    window = tkui_window_create_utf8(app, title, 560, 360);
    layout.padding = 16;
    layout.gap = 8;
    if (window && tkui_set_layout(tkui_window_root(window), &layout) == TKUI_OK && build(window))
    {
        tkui_window_show(window);
        if (argc == 2 && strcmp(argv[1], "--smoke") == 0)
        {
            result = tkui_window_close(window) != TKUI_OK;
        }
        else
        {
            result = tkui_app_run(app);
        }
    }
    tkui_app_destroy(app);
    return result;
}
