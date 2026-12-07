/** @file demo_utf8.cpp @brief A standalone UTF-8 form using C++14 callbacks and RAII. */
#include "tactik/tkui_utf8.hpp"
#include <cstdlib>

/**
 * @brief Run a UTF-8 form with a labelled input field and handlers owned by its window.
 * @note TACTIK_DEMO_SMOKE exercises window creation and teardown in test builds.
 * @return The event loop exit code, or 1 if form setup fails.
 */
int main()
{
    tactik::application app;
    if (!app)
    {
        return 1;
    }
    auto window = app.create_window_utf8("Tactik UI · UTF-8 C++14", 440, 240);
    if (!window)
    {
        return 1;
    }
    auto root = window.root().padding(20).gap(12);
    auto prompt = root.create_utf8<tactik::label>("Type a value and press Enter:");
    auto input = root.create_utf8<tactik::edit_line>("Hello, world 🌍");
    auto output = root.create_utf8<tactik::label>("Your submitted text will appear here.");
    auto close = root.create_utf8<tactik::button>("Close");
    /* Associate the visible prompt with the edit field for assistive technology. */
    if (root.status() != TKUI_OK || !prompt || !input || !output || !close ||
        tkui_set_labelled_by(input.get(), prompt.get()) != TKUI_OK)
    {
        return 1;
    }
    /**
     * @brief Copy the submitted text into the output label.
     * @param event UTF-8 input event borrowed for this call.
     * @return No return value. Updates the output label after submission.
     */
    auto show_input = [output](tactik::utf8::event &event) noexcept
    {
        if (event.type == TKUI_EDITING_FINISHED && event.text)
        {
            tactik::utf8::set_text(output, event.text);
        }
    };

    /**
     * @brief Close the window through its RAII owner.
     * @param event UTF-8 button event borrowed for this call.
     * @return No return value. Closing the last window ends the event loop.
     */
    auto close_window = [&window](tactik::utf8::event &event) noexcept
    {
        if (event.type == TKUI_CLICK)
        {
            window.destroy();
        }
    };

    tkui_status input_status = tactik::utf8::on_event(input, show_input);
    tkui_status close_status = tactik::utf8::on_event(close, close_window);
    if (input_status != TKUI_OK || close_status != TKUI_OK)
    {
        return 1;
    }
    window.show();
#ifdef TACTIK_EXAMPLE_SMOKE
    if (std::getenv("TACTIK_DEMO_SMOKE"))
    {
        /* Check the same shutdown request that can come from the window system. */
        window.close();
        return static_cast<int>(window.status());
    }
#endif
    return app.run();
}
