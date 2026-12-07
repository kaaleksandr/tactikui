#include "../shared/component_example.h"
#include "../shared/demo_assets.h"

/**
 * @brief Switch the image sizing policy.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null picture widget owned by the window.
 * @return No return value.
 */
static void change_fit(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_picture_box_set_size_mode((tkui_widget *)context,
                                       event->value ? TKUI_PICTURE_FILL : TKUI_PICTURE_ZOOM);
    }
}

/**
 * @brief Load an embedded image and switch between fit and fill.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *image = tkui_picture_box(root);
    tkui_widget *fill = tkui_checkbox_utf8(root, "Fill area");
    return example_size(image, TKUI_FILL, 180) && fill &&
           tkui_picture_box_load_memory(image, demo_picture_bytes, demo_picture_size) == TKUI_OK &&
           tkui_picture_box_set_size_mode(image, TKUI_PICTURE_ZOOM) == TKUI_OK &&
           tkui_on_event_utf8(fill, change_fit, image, NULL) == TKUI_OK;
}

/**
 * @brief Open the picture_box example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - picture_box", example_build, argc, argv);
}
