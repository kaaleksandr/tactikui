#include "../shared/component_example.h"

/**
 * @brief Show the submitted name after the field passes validation.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null output label owned by the window.
 * @return No return value.
 */
static void submit_name(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_EDITING_FINISHED && event->text)
    {
        tkui_set_text_utf8((tkui_widget *)context, event->text);
    }
}

/**
 * @brief Validate and publish a single-line name on submission.
 * @param window Non-null window that owns all widgets created here.
 * @return Nonzero on success, zero if scene setup fails.
 */
static int example_build(tkui_window *window)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *prompt = tkui_label_utf8(root, "Display name");
    tkui_widget *field = tkui_edit_line_utf8(root, "");
    tkui_widget *output = tkui_label_utf8(root, "");
    tkui_text_validation_rules rules;

    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    return prompt && field && output && tkui_set_labelled_by(field, prompt) == TKUI_OK &&
           tkui_set_text_validation_rules(field, &rules) == TKUI_OK &&
           tkui_edit_line_set_placeholder_utf8(field, "Enter a name") == TKUI_OK &&
           tkui_on_event_utf8(field, submit_name, output, NULL) == TKUI_OK;
}

/**
 * @brief Open the edit_line example window and run its event loop.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke to close after construction.
 * @return Event loop result, or 1 on setup or smoke-test failure.
 */
int main(int argc, char **argv)
{
    return example_run("Tactik UI - edit_line", example_build, argc, argv);
}
