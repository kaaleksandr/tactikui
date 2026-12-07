/**
 * @file main.c
 * @brief Checks installed headers and UTF-8 characters from a single C99 user.
 */
#include "tactik/tkui_unicode.h"
#include "tactik/tkui_utf8.h"
#include "tactik/tkui_utf8_types.h"
#include <stdio.h>
#include <string.h>

/**
 * @brief Creates a hidden window and checks the strings and the UTF-8 theme structure from the installed package.
 * @return 0 on success; 1..6 on creation, subject, string or incorrect encoding rejection errors.
 */
int main(void)
{
    const char text[] = "\xd0\x96\xf0\x9f\x98\x80";
    char buffer[64] = { 0 };
    tkui_theme_utf8 theme;
    tkui_app *app;
    tkui_window *window;
    tkui_widget *button;
    int result = 0;

    if (!tkui_utf8_validate(text))
    {
        return 1;
    }
    app = tkui_app_create();
    if (!app)
    {
        return 2;
    }
    tkui_theme_light_utf8(&theme);
    if (tkui_app_set_theme_utf8(app, &theme) != TKUI_OK)
    {
        tkui_app_destroy(app);
        return 3;
    }
    window = tkui_window_create_utf8(app, "C99 UTF-8 consumer", 360, 160);
    if (!window)
    {
        tkui_app_destroy(app);
        return 4;
    }
    button = tkui_button_utf8(tkui_window_root(window), text);
    if (!button || tkui_get_text_utf8(button, buffer, sizeof(buffer)) != sizeof(text) ||
        strcmp(buffer, text) != 0)
    {
        result = 5;
    }
    else if (tkui_set_text_utf8(button, "\xed\xa0\x80") != TKUI_ERROR_ARGUMENT ||
             tkui_get_text_utf8(button, buffer, sizeof(buffer)) != sizeof(text) ||
             strcmp(buffer, text) != 0)
    {
        /* The incorrect encoding should not change the text of the existing component. */
        result = 6;
    }
    tkui_app_destroy(app);
    if (result == 0)
    {
        puts("Installed TactikUI C99 UTF-8 CRT consumer passed.");
    }
    return result;
}
