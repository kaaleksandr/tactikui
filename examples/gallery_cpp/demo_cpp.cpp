/**
 * @file demo_cpp.cpp
 * @brief A standalone gallery of the C++14 public object API.
 */
#include "cpp_gallery_controls.hpp"
#include "cpp_gallery_models.hpp"
#include "cpp_gallery_code.hpp"
#include "cpp_gallery_inspector.hpp"
#include "cpp_gallery_windows.hpp"
#ifdef TACTIK_EXAMPLE_SMOKE
#include "cpp_gallery_smoke.hpp"
#endif
#include "cpp_gallery_sprite_theme.hpp"
#include "../shared/demo_chart_data.h"
#include <cstdio>

namespace gallery
{
/**
 * @brief Shows guides and range bands on a mixed chart, a stack and an area series with a gap.
 * @param page Borrowed chart page owned by the gallery.
 * @return true if the labels and chart data were created successfully.
 */
static bool build_charts(tactik::widget page) noexcept
{
    auto instructions = page.label(L"Hover to inspect. Click to pin. "
                                   L"Ctrl + wheel zooms, Shift + wheel pans.")
                            .height(26)
                            .fill_width();
    tactik::style heading_style{};
    heading_style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_WEIGHT;
    heading_style.font_size = 22;
    heading_style.font_weight = 600;
    auto volume_heading =
        page.label(L"Monthly orders").height(32).fill_width().style(heading_style);
    auto volume = page.chart("Monthly orders with bands from 20 to 30 and 40 to 55")
                      .fill_width()
                      .height(238)
                      .data(demo_chart_months, DEMO_CHART_MONTHS, demo_chart_volume, 3)
                      .axis_highlight(TKUI_CHART_HIGHLIGHT_BAND)
                      .reference_line(40, "Benchmark")
                      .reference_bands(demo_chart_volume_bands, 2);
    heading_style.font_size = 20;
    auto balance_heading =
        page.label(L"Change by region").height(28).fill_width().style(heading_style);
    auto balance = page.chart("Stacked change by region. March has no data.")
                       .fill_width()
                       .height(178)
                       .data_with_stacks(demo_chart_months,
                                         DEMO_CHART_MONTHS,
                                         demo_chart_balance,
                                         2,
                                         demo_chart_balance_stacks);
    auto trend_heading = page.label(L"North trend").height(28).fill_width().style(heading_style);
    auto trend = page.chart("North trend filled to zero. March has no data.")
                     .fill_width()
                     .height(164)
                     .data(demo_chart_months, DEMO_CHART_MONTHS, demo_chart_north_trend, 1);
    return controls::ready(
        { instructions, volume_heading, volume, balance_heading, balance, trend_heading, trend });
}

/** @brief Owners of models announced earlier than the UI and experience the removal of its callbacks. */
struct demo
{
    int inspector_index = -1;
    int calendar_index = -1;
    int editor_index = -1;
    int charts_index = -1;
    int sprite_index = -1;
    record_source records;
    model_examples models;
    control_checks controls;
    code_page code;
    window_pages windows;
    sprite_theme_page sprites;
#ifdef TACTIK_EXAMPLE_SMOKE
    smoke_run smoke;
#endif
    workspace ui;

    /**
     * @brief Adds a gallery tab with a scrolling or height-filling container.
     * @param title The UTF-8 tab caption to be copied.
     * @param fill_height true when the page content provides its own scrolling.
     * @return Container owned by window. Creation errors are saved in ui.result.
     */
    tactik::widget page(const char *title, bool fill_height = false) noexcept
    {
        auto tab = ui.tabs.add_item_utf8(title).closable(false);
        ui.check(tab);
        tactik::widget content;
        if (fill_height)
        {
            content = tab.column_layout().fill().padding(8).gap(8);
        }
        else
        {
            content = tab.scroll_view().fill().padding(12).gap(8);
        }
        ui.check(content);
        return content;
    }

    /**
     * @brief Tests the result of the page builder.
     * @param ok true if all page components and handlers have been successfully created.
     * @return Returns nothing. Saves the cause and the tab name in case of error.
     */
    void built(bool ok) noexcept
    {
        if (!ok)
        {
            const auto status = ui.app.last_status();
            const auto title = ui.tabs.item(ui.tabs.count() - 1).as_widget().text();
            std::fwprintf(stderr, L"Gallery page failed: %ls\n", title.c_str());
            ui.check(status == TKUI_OK ? TKUI_ERROR_VALIDATION : status);
        }
    }

    /**
     * @brief Builds all tabs in the order of the main gallery and connects navigation.
     * @return Returns nothing. The first error is available in ui.result.
     */
    void build() noexcept
    {
        ui.build_header(ui.window.root());
        ui.build_overview(page("Overview"));
        build_input(page("Input & values"), ui);
        inspector_index = ui.tabs.count();
        build_inspector(page("Layout & style"), ui);
        built(windows.build_events(page("Events & windows"), ui));
        built(windows.build_pictures(page("Pictures"), ui));
        built(windows.build_dialogs(page("Dialogs"), ui));
        built(build_rating(page("Rating")));
        built(build_tree(page("TreeView"), ui.window, &models));
        built(build_list(page("ListView"), &models));
        built(build_scroll(page("Smooth scrolling")));
        calendar_index = ui.tabs.count();
        built(build_calendar(page("Calendar"), &models));
        built(build_dates(page("Date & time")));
        built(build_buttons(page("Buttons"), ui.tabs, calendar_index));
        built(build_combo(page("Combo & ListBox", true), &controls));
        built(build_sliders(page("Sliders")));
        built(build_toggles(page("Toggles")));
        built(build_numbers(page("NumberBox")));
        built(build_menus(page("Menus"), &controls));
        built(build_breadcrumb(page("BreadcrumbBar"), &controls));
        built(build_choices(page("Choices")));
        built(build_validation(page("Validation & fonts"), ui.window, &controls));
        built(build_layouts(page("Layouts")));
        built(build_splitter(page("Splitter")));
        built(build_source(page("ListView source"), records, &models));
        built(build_toolbar(page("Toolbar"), &controls));
        built(build_drag(page("Drag & drop")));
        editor_index = ui.tabs.count();
        built(build_code(page("Code editor", true), code));
        charts_index = ui.tabs.count();
        built(build_charts(page("Charts")));
        sprite_index = ui.tabs.count();
        sprites.build(page("Sprite theme"), ui);
        ui.check(ui.tabs.current_index(0));
        ui.listen(ui.tabs,
                  TKUI_CHANGE,
                  /**
             * @brief Rereads the inspector properties when selecting the inspector tab.
             * @param event Borrowed tab selection event.
             * @return Returns nothing. Uses the actual current index.
             */
                  [this](tactik::event &event) noexcept
                  {
                      (void)event;
                      if (ui.tabs.current_index() == inspector_index)
                      {
                          refresh_inspector(ui);
                      }
                  });
        ui.refresh_theme();
        ui.window.on(
            /**
             * @brief Updates the palette and closes the secondary windows with the main window.
             * @param event The borrowed event of the main window before returning from the handler.
             * @return Test mode can delay closing until the rendering is complete.
             */
            [this](tactik::event &event) noexcept
            {
                if (event.type() == TKUI_THEME_CHANGE)
                {
                    ui.refresh_theme();
                    if (sprites.skin == sprite_skin::classic)
                    {
                        sprites.apply(ui, sprite_skin::classic);
                    }
                }
                else if (event.type() == TKUI_CLOSE)
                {
#ifdef TACTIK_EXAMPLE_SMOKE
                    smoke.closing(ui, code, event);
#endif
                    if (!event.is_cancelled())
                    {
                        windows.close_auxiliary(ui);
                    }
                }
            });
        ui.check(ui.window.status());
    }

#ifdef TACTIK_EXAMPLE_SMOKE
    /**
     * @brief Checks gallery interactions and batches control changes that only need the final layout.
     * @return true if the actions changed the actual components as expected.
     */
    bool exercise() noexcept
    {
        const auto initial = ui.styled.text();
        ui.check(initial.status());
        ui.check(tactik::utf8::set_text(ui.styled, "Я 🚀"));
        ui.check(ui.tabs.current_index(inspector_index));
        auto text = ui.inspector.text();
        if (!std::wcsstr(text.c_str(), L"Я 🚀") || !std::wcsstr(text.c_str(), L"terminator 8"))
        {
            return false;
        }
        ui.check(ui.styled.text(initial.c_str()));
        ui.check(ui.tabs.current_index(0));
        ui.check(ui.unit_type.current_index(1));
        if (std::wcscmp(ui.status_line.text().c_str(), L"Recon") != 0)
        {
            return false;
        }
        ui.check(ui.unit_type.current_index(0));
        ui.check(ui.status_line.text(L"Unit is ready for deployment."));
        if (!models.exercise(ui.window, ui.tabs, records))
        {
            return false;
        }

        // The cell editor above needs current bounds. The control checks read properties and events.
        ui.window.clear_status();
        const auto batch = ui.window.begin_update().status();
        ui.check(batch);
        if (batch != TKUI_OK)
        {
            return false;
        }
        const bool controls_ok = controls.exercise();
        ui.check(ui.window.end_update().status());
        if (!controls_ok || ui.result != TKUI_OK || !windows.smoke(ui))
        {
            return false;
        }
        if (smoke.code_requested())
        {
            ui.check(ui.tabs.current_index(editor_index));
            return code.smoke(std::strcmp(smoke.mode, "code_custom") == 0) && ui.result == TKUI_OK;
        }
        if (std::strcmp(smoke.mode, "charts") == 0)
        {
            ui.check(ui.tabs.current_index(charts_index));
        }
        else if (std::strcmp(smoke.mode, "sprites") == 0 ||
                 std::strcmp(smoke.mode, "sprites_classic") == 0 ||
                 std::strcmp(smoke.mode, "sprites_classic_dark") == 0)
        {
            const bool classic = std::strcmp(smoke.mode, "sprites") != 0;
            const bool dark = std::strcmp(smoke.mode, "sprites_classic_dark") == 0;
            const auto skin = classic ? sprite_skin::classic : sprite_skin::sample;
            ui.check(ui.tabs.current_index(sprite_index));
            ui.check(sprites.selector.current_index(static_cast<int>(skin)));
            if (classic)
            {
                ui.mode = dark ? tactik::theme_modes::dark : tactik::theme_modes::light;
                ui.check(ui.app.preset(ui.preset, ui.mode));
            }
            if (sprites.skin != skin || sprites.dark != dark)
            {
                return false;
            }
        }
        return ui.result == TKUI_OK;
    }
#endif

    /**
     * @brief Loads the layout, creates the window, displays the gallery, and runs the event loop.
     * @return The application cycle code at normal termination or the first error code encountered.
     */
    int run() noexcept
    {
        if (!ui.app)
        {
            return ui.app.last_status();
        }
        settings::load(ui.preset, ui.mode);
        const auto applied = ui.app.preset(ui.preset, ui.mode);
        if (applied != TKUI_OK)
        {
            return applied;
        }
        ui.window = ui.app.create_window_utf8("Tactik UI · API demo · C++14", 900, 990);
        if (!ui.window)
        {
            return ui.window.status();
        }
        ui.check(ui.window.begin_update().status());
        if (ui.result == TKUI_OK)
        {
            build();
            ui.check(ui.window.end_update().status());
        }
        if (ui.result != TKUI_OK)
        {
            return ui.result;
        }
        ui.window.show();
#ifdef TACTIK_EXAMPLE_SMOKE
        if (smoke.requested() && (!exercise() || !smoke.start(ui.window)))
        {
            return ui.result == TKUI_OK ? TKUI_ERROR_VALIDATION : ui.result;
        }
#endif
        const int exit_code = ui.app.run();
#ifdef TACTIK_EXAMPLE_SMOKE
        if (smoke.requested() && !smoke.checked)
        {
            ui.check(TKUI_ERROR_PLATFORM);
        }
#endif
        ui.check(code.result);
        return ui.result == TKUI_OK ? exit_code : static_cast<int>(ui.result);
    }
};
}

/**
 * @brief Launches the object gallery and releases its windows until the process is complete.
 * @return Event loop code or non-zero error code.
 */
int main()
{
    gallery::demo application;
    return application.run();
}
