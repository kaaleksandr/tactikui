#include "../shared/component_example.h"
#include "../shared/demo_assets.h"

/**
 * @brief Pause or resume the animation.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null animation widget owned by the window.
 * @return No return value.
 */
static void change_playback(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        if (tkui_get_checked(event->source))
        {
            tkui_gif_animation_play((tkui_widget *)context);
        }
        else
        {
            tkui_gif_animation_pause((tkui_widget *)context);
        }
    }
}

/**
 * @brief Load an embedded GIF and bind its playback to a checkbox.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *animation = tkui_gif_animation(root);
    tkui_widget *play = tkui_checkbox_utf8(root, "Playing");
    if (!example_size(animation, TKUI_FILL, 180) || !play ||
        tkui_gif_animation_load_memory(animation, demo_animation_bytes, demo_animation_size) !=
            TKUI_OK)
    {
        return 0;
    }
    tkui_set_checked(play, 1);
    return tkui_gif_animation_play(animation) == TKUI_OK &&
           tkui_on_event_utf8(play, change_playback, animation, NULL) == TKUI_OK;
}

/**
 * @brief Open the gif_animation example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - gif_animation", example_build, argc, argv);
}
