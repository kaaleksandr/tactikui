/** @file code_view.c @brief A standalone code editor showcase on the public C99 API. */
#include "code_view_demo.h"
#include "code_pad.h"
#ifdef TACTIK_EXAMPLE_SMOKE
#include "code_view_smoke.h"
#include "code_pad_smoke.h"
#endif

/**
 * @brief Launches Code Pad with independent tabs and releases its state.
 * @param argc The number of arguments of the process, not less than one.
 * @param argv Borrowing command line filenames; Windows reads Unicode OS.
 * @return Event loop code or 1 for preparation/validation error.
 */
static int code_pad_main(int argc, char **argv)
{
    pad_view view = { 0 };
    int result = 1;
    view.app = tkui_app_create();
    view.window = view.app ? tkui_window_create_utf8(view.app, "Code Pad", 1180, 780) : NULL;
    if (view.window && pad_build(&view))
    {
        pad_open_arguments(&view, argc, argv);
        tkui_window_show(view.window);
        tkui_focus(pad_current(&view)->editor);
#ifdef TACTIK_EXAMPLE_SMOKE
        if (getenv("TACTIK_DEMO_SMOKE"))
        {
            result = pad_smoke_run(&view);
        }
        else
#endif
        {
            result = tkui_app_run(view.app);
        }
    }
    tkui_app_destroy(view.app);
    pad_release(&view);
    return result;
}

/**
 * @brief Launches the editor or the old API showcase with --showcase.
 * @param argc The number of arguments of the process, not less than one.
 * @param argv Borrowing argument strings; --showcase selects the previous showcase.
 * @return The event loop code is either 1 for a preparation error or an automatic check.
 */
int main(int argc, char **argv)
{
    code_view_context view = { 0 };
    int result;
    const char *smoke = getenv("TACTIK_DEMO_SMOKE");
    if (!(argc > 1 && strcmp(argv[1], "--showcase") == 0) && (!smoke || strcmp(smoke, "pad") == 0))
    {
        return code_pad_main(argc, argv);
    }
    view.app = tkui_app_create();
    if (!view.app)
    {
        return 1;
    }
    view.window = tkui_window_create_utf8(view.app, "Tactik UI · Code view", 1120, 940);
    if (!view.window)
    {
        tkui_app_destroy(view.app);
        return 1;
    }
    code_view_build(&view);
    if (view.status != TKUI_OK)
    {
        tkui_app_destroy(view.app);
        return 1;
    }
    tkui_window_show(view.window);
    tkui_focus(view.controls[CODE_EDITOR]);
#ifdef TACTIK_EXAMPLE_SMOKE
    if (getenv("TACTIK_DEMO_SMOKE"))
    {
        result = code_view_smoke_run(&view);
        tkui_app_destroy(view.app);
        tkui_free(view.saved);
        return result;
    }
#endif
    result = tkui_app_run(view.app);
    tkui_app_destroy(view.app);
    tkui_free(view.saved);
    return result;
}
