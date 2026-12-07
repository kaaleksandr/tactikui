/**
 * @file
 * @brief A standalone example of working with library objects in C++14.
 */
#include "tactik/tui.hpp"
#include <cstdlib>

/**
 * @brief Creates the example window, assigns handlers, and processes messages until it closes.
 * @note In the test build, TACTIK_DEMO_SMOKE checks the creation and closure without manual input.
 * @return Message loop code or demo application preparation error code.
 */
static int demo() noexcept
{
    tactik::application app;
    if (!app)
    {
        return static_cast<int>(app.last_status());
    }
    if (app.preset(tactik::theme_presets::turquoise, tactik::theme_modes::system) !=
        tactik::status_codes::ok)
    {
        return static_cast<int>(app.last_status());
    }

    auto window = app.create_window(L"Tactik UI · C++14 objects", 440, 300);
    if (!window)
    {
        return static_cast<int>(window.status());
    }
    window.tooltip(L"Application settings with the object API");
    auto root = window.root().padding(20).gap(12);
    /* These local objects are links; leaving them out of sight does not remove the components. */
    auto heading = root.create(tactik::widget_kinds::label, L"Unit name");
    auto input = root.edit_line(L"Alpha").placeholder(L"Enter a name");
    auto mode = root.combo_box()
                    .add_item(L"System theme")
                    .add_item(L"Light theme")
                    .add_item(L"Dark theme")
                    .current_index(0);
    auto apply = root.button(L"Apply").tooltip(L"Read the value and update the label");
    auto status_label =
        root.label(L"Edit the name and click Apply.").text_align(tactik::text_alignments::center);
    if (!heading || !input || !mode || !apply || !status_label)
    {
        return static_cast<int>(app.last_status());
    }

    const tactik::widget_id input_id = input.id();
    const tactik::widget_id status_label_id = status_label.id();
    apply.on(
        /**
         * @brief Finds the field and the label by the identifiers and displays the entered name.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [&app, input_id, status_label_id](tactik::event &event) noexcept
        {
            if (event.type() != tactik::event_types::click)
            {
                return;
            }

            auto input = app.find<tactik::edit_line>(input_id);
            auto status_label = app.find<tactik::label>(status_label_id);
            if (!input || !status_label)
            {
                return;
            }

            // The snapshot owns a string: memory is released when exiting the processor.
            auto name = input.text();
            if (!name)
            {
                status_label.text(L"Could not read the name.");
                return;
            }
            status_label.text(name.empty() ? L"Enter a unit name." : name.c_str());
            event.source().as<tactik::button>().text(L"Apply again");
        });
    mode.on(
        /**
         * @brief Apply the theme mode selected in the list to the application.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [&app](tactik::event &event) noexcept
        {
            if (event.type() != tactik::event_types::change)
            {
                return;
            }

            const int index = event.source().as<tactik::combo_box>().current_index();
            const auto mode = index == 1   ? tactik::theme_modes::light
                              : index == 2 ? tactik::theme_modes::dark
                                           : tactik::theme_modes::system;
            app.preset(tactik::theme_presets::turquoise, mode);
        });

    if (window.status() != tactik::status_codes::ok || root.status() != tactik::status_codes::ok ||
        heading.status() != tactik::status_codes::ok ||
        input.status() != tactik::status_codes::ok || mode.status() != tactik::status_codes::ok ||
        apply.status() != tactik::status_codes::ok ||
        status_label.status() != tactik::status_codes::ok)
    {
        return 1;
    }
    window.show();
#ifdef TACTIK_EXAMPLE_SMOKE
    if (std::getenv("TACTIK_DEMO_SMOKE"))
    {
        /* The window wrap closes the general scene; the application completes the release via RAII. */
        return static_cast<int>(tkui_window_close(window.get()));
    }
#endif
    return app.run();
}

/**
 * @brief Releases the sample resources and finishes the process with the resulting code.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    return static_cast<int>(demo());
}
