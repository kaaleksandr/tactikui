/** @file demo_utf8.c @brief A standalone UTF-8 form using the C99 API. */
#include "tactik/tkui_utf8.h"
#include <stdlib.h>

/** @brief Borrowed widget handles used by the callbacks while the form is open. */
typedef struct demo_context
{
    tkui_window *window;
    tkui_widget *output;
} demo_context;

/**
 * @brief Copy the submitted edit-line text into the output label.
 * @param event Non-null UTF-8 event snapshot, borrowed for this call.
 * @param context Non-null form state, owned by main and borrowed for this call.
 * @return No return value. The label retains a copy of the submitted text.
 */
static void input_changed(tkui_event_utf8 *event, void *context)
{
    demo_context *demo = (demo_context *)context;
    if (event->type == TKUI_EDITING_FINISHED && event->text)
    {
        tkui_set_text_utf8(demo->output, event->text);
    }
}

/**
 * @brief Destroy the form in response to a button click.
 * @param event Non-null event snapshot borrowed for this call.
 * @param context Non-null form state containing the borrowed window handle.
 * @return No return value. Destroying the window invalidates its child handles.
 */
static void close_clicked(tkui_event_utf8 *event, void *context)
{
    demo_context *demo = (demo_context *)context;
    if (event->type == TKUI_CLICK)
    {
        tkui_window_destroy(demo->window);
        demo->window = NULL;
    }
}

/**
 * @brief Creates the application, displays the window, and releases all resources after closing.
 * @note In the test build, TACTIK_DEMO_SMOKE checks the creation and closure without manual input.
 * @return Event loop code or 1 for a preparation error.
 */
int main(void)
{
    tkui_app *app = tkui_app_create();
    demo_context demo = { 0 };
    tkui_theme_utf8 theme;
    tkui_widget *root;
    tkui_widget *prompt;
    tkui_widget *input;
    tkui_widget *close;
    tkui_layout layout;
    int result;
    if (!app)
    {
        return 1;
    }
    tkui_theme_from_preset_utf8(&theme, TKUI_THEME_TURQUOISE, TKUI_THEME_MODE_SYSTEM);
    tkui_app_set_theme_utf8(app, &theme);
    demo.window = tkui_window_create_utf8(app, "Tactik UI · UTF-8 C99", 440, 240);
    if (!demo.window)
    {
        tkui_app_destroy(app);
        return 1;
    }
    root = tkui_window_root(demo.window);
    layout = tkui_layout_default();
    layout.padding = 20;
    layout.gap = 12;
    tkui_set_layout(root, &layout);
    prompt = tkui_label_utf8(root, "Type a value and press Enter:");
    input = tkui_edit_line_utf8(root, "Hello, world 🌍");
    demo.output = tkui_label_utf8(root, "Your submitted text will appear here.");
    close = tkui_button_utf8(root, "Close");
    /* Associate the prompt with the input so assistive technology can announce its label. */
    if (!prompt || !input || !demo.output || !close ||
        tkui_set_labelled_by(input, prompt) != TKUI_OK ||
        tkui_on_event_utf8(input, input_changed, &demo, NULL) != TKUI_OK ||
        tkui_on_event_utf8(close, close_clicked, &demo, NULL) != TKUI_OK)
    {
        tkui_app_destroy(app);
        return 1;
    }
    tkui_window_show(demo.window);
#ifdef TACTIK_EXAMPLE_SMOKE
    if (getenv("TACTIK_DEMO_SMOKE"))
    {
        /* Exercise window creation and teardown in unattended tests. */
        result = (int)tkui_window_close(demo.window);
        tkui_app_destroy(app);
        return result;
    }
#endif
    result = tkui_app_run(app);
    tkui_app_destroy(app);
    return result;
}
