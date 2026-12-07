/** @file consumer.h @brief General check only of installed C ABI from C99 and C++14. */
#ifndef TACTIK_TEST_SDL_CONSUMER_H
#define TACTIK_TEST_SDL_CONSUMER_H
#include <tactik/tkui_utf8.h>
#include <string.h>

/**
 * @brief Checks the tree, captions, frame, and owner of the window without accessing the internal headers.
 * @param app A live application that owns the window is not NULL; ownership is retained.
 * @param window Live window app, not NULL; gets child components.
 * @return Zero on success, one on API failure; child resources releases the window.
 */
static int check_window(tkui_app *app, tkui_window *window)
{
    tkui_widget *label, *list, *tree;
    tkui_window *dialog;
    char text[32];
    int width, height, failed;
    if (tkui_window_begin_update(window) != TKUI_OK)
    {
        return 1;
    }
    label = tkui_label_utf8(window, "\xD0\x96\xF0\x9F\x9A\x80");
    list = tkui_create_utf8(window, TKUI_LIST_VIEW, "No rows");
    tree = tkui_create(window, TKUI_TREE_VIEW, L"No nodes");
    if (!label || !list || !tree || tkui_window_end_update(window) != TKUI_OK)
    {
        return 1;
    }
    if (tkui_get_text_utf8(label, text, sizeof(text)) != 7 ||
        strcmp(text, "\xD0\x96\xF0\x9F\x9A\x80") ||
        tkui_set_text_utf8(list, "Empty list") != TKUI_OK ||
        tkui_get_text_utf8(list, text, sizeof(text)) != sizeof("Empty list") ||
        strcmp(text, "Empty list") || tkui_window_get_flags(window) != 7 ||
        tkui_window_set_flags(window, 7) != TKUI_OK ||
        tkui_window_get_client_size(window, &width, &height) != TKUI_OK || width != 360 ||
        height != 240)
    {
        return 1;
    }
    dialog = tkui_dialog_create_utf8(app, window, "Owned dialog", 180, 120);
    if (!dialog)
    {
        return 1;
    }
    failed = tkui_window_get_owner(dialog) != window;
    tkui_window_destroy(dialog);
    return failed;
}
#endif
