/** @file @brief Real IME scene: compose, undo, make and undo. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <tactik/tkui_utf8.h>
#include <stdio.h>

/** @brief The field belongs to the application; the SDL watch counter is accessible from a foreign stream. */
static tkui_widget *ime_field;
static SDL_AtomicInt ime_preedits;

/**
 * @brief Writes current OS notifications without generating events and changing the model.
 * @param context Unused borrowed context; NULL is allowed.
 * @param event Borrowing SDL event before return; not NULL.
 * @return true; the result of watch does not change the delivery of the event to the application.
 */
static bool SDLCALL ime_watch(void *context, SDL_Event *event)
{
    (void)context;
    if (event->type == SDL_EVENT_TEXT_EDITING)
    {
        if (event->edit.text && event->edit.text[0])
        {
            SDL_AddAtomicInt(&ime_preedits, 1);
        }
        printf("PREEDIT\t%s\t%d\t%d\n",
               event->edit.text ? event->edit.text : "",
               event->edit.start,
               event->edit.length);
        fflush(stdout);
    }
    if (event->type == SDL_EVENT_TEXT_INPUT)
    {
        printf("INPUT\t%s\n", event->text.text ? event->text.text : "");
        fflush(stdout);
    }
    return true;
}

/**
 * @brief Prints the committed field model and state before the window is deleted.
 * @param event Borrowing event from public UTF-8 API; not NULL.
 * @param context Unused context; NULL is allowed.
 * @return Nothing; no strings are saved outside the call.
 */
static void ime_event(tkui_event_utf8 *event, void *context)
{
    char text[512] = { 0 };
    (void)context;
    if (event->type == TKUI_CHANGE || event->type == TKUI_CLOSE)
    {
        tkui_get_text_utf8(ime_field, text, sizeof(text));
        printf("%s\t%s\t%d\n",
               event->type == TKUI_CLOSE ? "CLOSE" : "CHANGE",
               text,
               SDL_GetAtomicInt(&ime_preedits));
        fflush(stdout);
    }
}

/**
 * @brief Creates a scene via the public API, preserving the default IME settings of the library.
 * @param app Borrowed live application, not NULL; owns created objects.
 * @return Window either NULL on failure; partial scene is released along with the app.
 */
static tkui_window *ime_create(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Tactik real IME", 800, 500);
    tkui_widget *root;
    tkui_layout layout = tkui_layout_default();
    tkui_rect bounds;
    if (!window)
    {
        return NULL;
    }
    tkui_app_set_preset(app, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT);
    root = tkui_window_root(window);
    layout.width = TKUI_FILL;
    layout.height = TKUI_FILL;
    layout.padding = 24;
    layout.gap = 18;
    if (tkui_set_layout(root, &layout) != TKUI_OK ||
        !tkui_label_utf8(root, "IME: композиция, отмена, подтверждение и кандидаты"))
    {
        return NULL;
    }
    ime_field = tkui_edit_line_utf8(root, "seed");
    layout.height = 36;
    layout.padding = 6;
    if (!ime_field || tkui_set_layout(ime_field, &layout) != TKUI_OK ||
        !tkui_label_utf8(root, "Окно кандидатов должно следовать за кареткой.") ||
        tkui_on_event_utf8(ime_field, ime_event, NULL, NULL) != TKUI_OK ||
        tkui_on_event_utf8((tkui_widget *)window, ime_event, NULL, NULL) != TKUI_OK)
    {
        return NULL;
    }
    tkui_window_show(window);
    tkui_window_update_layout(window);
    tkui_focus(ime_field);
    if (tkui_edit_line_set_selection(ime_field, 0, 4) != TKUI_OK)
    {
        return NULL;
    }
    bounds = tkui_get_bounds(ime_field);
    printf("READY\t%d\t%d\t%d\t%d\n", bounds.x, bounds.y, bounds.width, bounds.height);
    fflush(stdout);
    return window;
}

/**
 * @brief Launches the OS entry window; the window manager specifies when to close.
 * @return The UI code of the cycle or the unit when the preparation fails; all resources are released.
 */
int main(void)
{
    tkui_app *app = tkui_app_create();
    int result = 1;
    if (!app)
    {
        return 1;
    }
    /* We intentionally do not set the SDL IME hint: we check the contract of the backend itself. */
    if (SDL_AddEventWatch(ime_watch, NULL))
    {
        if (ime_create(app))
        {
            result = tkui_app_run(app);
        }
        SDL_RemoveEventWatch(ime_watch, NULL);
    }
    tkui_app_destroy(app);
    return result;
}
