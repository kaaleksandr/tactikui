#include "../shared/component_example.h"

static const tkui_breadcrumb_item_utf8 path[] = { { "Home", NULL },
                                                  { "Projects", NULL },
                                                  { "Atlas", NULL } };

/**
 * @brief Retain the path prefix through the selected item.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Unused, may be NULL.
 * @return No return value.
 */
static void navigate(tkui_event_utf8 *event, void *context)
{
    (void)context;
    if (event->type == TKUI_BREADCRUMB_ITEM_CLICKED)
    {
        tkui_breadcrumb_bar_set_items_utf8(event->source, path, event->index + 1);
    }
}

/**
 * @brief Navigate to an ancestor by shortening the displayed path.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *bar = tkui_breadcrumb_bar(root);
    return bar && tkui_breadcrumb_bar_set_items_utf8(bar, path, 3) == TKUI_OK &&
           tkui_on_event_utf8(bar, navigate, NULL, NULL) == TKUI_OK;
}

/**
 * @brief Open the breadcrumb_bar example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - breadcrumb_bar", example_build, argc, argv);
}
