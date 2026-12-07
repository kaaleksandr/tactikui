#include "../shared/component_example.h"
#include "tactik/tkui_code_editor.h"

/**
 * @brief Embed an editable C document with syntax highlighting and indentation guides.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *editor = tkui_code_editor_utf8(
        root,
        "/* Enter a color as three channels. */\nint red = 128;\nint green = 64;\nint blue = 32;\n");
    return example_size(editor, TKUI_FILL, TKUI_FILL) &&
           tkui_code_editor_set_language(editor, TKUI_CODE_LANGUAGE_C) == TKUI_OK &&
           tkui_code_editor_set_guides(editor, 1, 0) == TKUI_OK;
}

/**
 * @brief Open the code_editor example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - code_editor", example_build, argc, argv);
}
