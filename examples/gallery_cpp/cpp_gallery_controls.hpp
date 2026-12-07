/** @file cpp_gallery_controls.hpp @brief Interactive examples of C++14 commands and input elements. */
#ifndef TACTIK_CPP_GALLERY_CONTROLS_HPP
#define TACTIK_CPP_GALLERY_CONTROLS_HPP

#include "cpp_gallery_controls_common.hpp"

namespace gallery
{
/**
 * @brief Creates button variants, auto-repeat counter, link and menu buttons.
 * @param page Borrowed tab container.
 * @param tabs Invalid window tab reference.
 * @param calendar_index The calendar tab index for the Open Calendar link.
 * @return true if the handlers are successfully created and registered.
 */
inline bool build_buttons(tactik::widget page, tactik::tab_view tabs, int calendar_index) noexcept
{
    auto status = page.label(L"Choose a button or a menu command.").fill_width();
    auto variants = page.row_layout().gap(8).fill_width();
    auto primary = variants.button(L"Primary");
    auto secondary = variants.button(L"Secondary").variant(tactik::button_variants::secondary);
    auto subtle = variants.button(L"Subtle").variant(tactik::button_variants::subtle);
    auto modes = page.row_layout().gap(8).fill_width();
    auto release = modes.button(L"On release");
    auto press = modes.button(L"On press").click_mode(tactik::click_modes::press);
    auto hover = modes.button(L"On hover").click_mode(tactik::click_modes::hover);
    auto repeat = page.row_layout().gap(8).fill_width();
    auto up =
        repeat.repeat_button(L"Increase +").initial_repeat_delay_ms(500).repeat_interval_ms(100);
    auto down =
        repeat.repeat_button(L"Decrease −").initial_repeat_delay_ms(500).repeat_interval_ms(100);
    auto counter = repeat.number_box(0)
                       .read_only(true)
                       .spin_button_placement(tactik::number_spin_button_placements::hidden)
                       .range(-999999999, 999999999);
    auto link = page.hyperlink_button(L"Open Calendar");
    auto menus = page.row_layout().gap(8).fill_width();
    auto alignment = menus.drop_down_button(L"Alignment");
    auto format = menus.split_button(L"Export PDF");
    auto bullets = menus.toggle_split_button(L"Bullets");
    auto preview = page.label(L"Try text alignment").fill_width();
    auto toggles = page.row_layout().gap(8).fill_width();
    auto binary = toggles.toggle_button(L"Two states");
    auto ternary = toggles.toggle_button(L"Three states")
                       .three_state(true)
                       .state(tactik::check_states::indeterminate);
    auto disabled = toggles.toggle_button(L"Disabled / On").checked().enabled(false);
    auto compact = page.button(L"Apply changes").height(26).style(controls::compact_style());

    if (!controls::ready(
            { status, variants, modes, repeat, counter, menus, preview, toggles, disabled }) ||
        !controls::commands(alignment, { L"Left", L"Center", L"Right" }) ||
        !controls::commands(format, { L"Export PDF", L"Export PNG", L"Export SVG" }) ||
        !controls::commands(bullets, { L"Bullets", L"Numbered", L"Checklist" }))
    {
        return false;
    }
    const tactik::widget samples[] = { primary, secondary, subtle, release, press, hover, compact };
    for (auto sample : samples)
    {
        if (!controls::report_click(sample, status))
        {
            return false;
        }
    }

    /**
     * @brief Changes the total counter by one step for each auto-repeat.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto step = [counter, up](tactik::event &event) noexcept
    {
        const int change = event.source().id() == up.id() ? 1 : -1;
        const double next = counter.value() + change;
        counter.value(std::max(counter.minimum(), std::min(next, counter.maximum())));
    };
    /**
     * @brief Apply the selected format while preserving the state of the switch.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto split_event = [status](tactik::event &event) noexcept
    {
        if (event.type() == tactik::event_types::menu)
        {
            const auto text = event.source().button_command_text(event.value());
            if (text)
            {
                event.source().text(text.c_str());
                status.text(text.c_str());
            }
        }
        else if (event.type() == tactik::event_types::click ||
                 event.type() == tactik::event_types::change)
        {
            const auto caption = event.source().text();
            if (caption)
            {
                status.text(caption.c_str());
            }
        }
    };
    /**
     * @brief Displays the three-position state of the saved button.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto toggle_event = [status](tactik::event &event) noexcept
    {
        const auto state = event.source().as<tactik::toggle_button>().state();
        status.text(state == tactik::check_states::indeterminate ? L"Partial"
                    : state == tactik::check_states::checked     ? L"Checked"
                                                                 : L"Unchecked");
    };
    return controls::bind(up, tactik::event_types::click, step) &&
           controls::bind(down, tactik::event_types::click, step) &&
           controls::bind(binary, tactik::event_types::change, toggle_event) &&
           controls::bind(ternary, tactik::event_types::change, toggle_event) &&
           controls::ready({ format.on(split_event), bullets.on(split_event) }) &&
           controls::bind(alignment,
                          tactik::event_types::menu,
                          /**
                           * @brief Aligns the sample according to the selected command.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [preview](tactik::event &event) noexcept
                          {
                              preview.text_align(static_cast<tactik::text_align>(event.value()));
                          }) &&
           controls::bind(link,
                          tactik::event_types::click,
                          /**
                           * @brief Opens a calendar tab in the current window.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [tabs, calendar_index](tactik::event &event) noexcept
                          {
                              (void)event;
                              tabs.current_index(calendar_index);
                          });
}

/**
 * @brief Displays user captions, compact and disabled switches.
 * @param page Borrowing tab container in the UI thread.
 * @return true if all page elements are created and configured.
 */
inline bool build_toggles(tactik::widget page) noexcept
{
    auto save = page.toggle_switch(L"Auto-save").is_on(true).tooltip(L"Apply changes immediately");
    auto state = page.label(L"Auto-save is on.");
    auto row = page.row_layout().fill_width().gap(12);
    auto wifi = row.toggle_switch(L"Wi-Fi").is_on(true);
    auto bluetooth = row.toggle_switch(L"Bluetooth");
    auto disabled_off = row.toggle_switch(L"Disabled / Off").enabled(false);
    auto disabled_on = row.toggle_switch(L"Disabled / On").is_on(true).enabled(false);
    auto night = page.toggle_switch(L"Night light")
                     .on_content(L"Warm colors")
                     .off_content(L"Natural colors")
                     .is_on(true);
    auto quiet = page.toggle_switch(L"Quiet mode").on_content(L"").off_content(L"");
    auto compact = page.toggle_switch()
                       .on_content(L"Custom On")
                       .off_content(L"Custom Off")
                       .height(26)
                       .style(controls::compact_style());
    return controls::ready(
               { state, row, wifi, bluetooth, disabled_off, disabled_on, night, quiet, compact }) &&
           controls::bind(save,
                          tactik::event_types::change,
                          /**
                           * @brief Displays the accepted state of the autosave configuration.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [state](tactik::event &event) noexcept
                          {
                              state.text(event.value() ? L"Auto-save is on."
                                                       : L"Auto-save is off.");
                          });
}

/**
 * @brief Creates a common three-position checkbox and two independent choice groups.
 * @param page Borrowing tab container in the UI thread.
 * @return true if all page elements are created and configured.
 */
inline bool build_choices(tactik::widget page) noexcept
{
    auto shared = page.checkbox(L"Shared setting")
                      .three_state(true)
                      .state(tactik::check_states::indeterminate);
    auto samples = page.row_layout().fill_width().gap(8);
    auto off = samples.checkbox(L"Disabled unchecked").enabled(false);
    auto on = samples.checkbox(L"Disabled checked").checked().enabled(false);
    auto partial = samples.checkbox(L"Disabled partial")
                       .three_state(true)
                       .state(tactik::check_states::indeterminate)
                       .enabled(false);
    auto status = page.label(L"Shared setting: partial");
    tactik::radio_button first_a, first_b;
    const wchar_t *names[] = { L"First", L"Second", L"Third" };
    for (int i = 0; i < 3; ++i)
    {
        auto row = page.row_layout().fill_width().gap(16);
        auto a = row.radio_button(names[i]).group(101).checked(i == 0).tooltip(L"Group A");
        auto b = row.radio_button(names[i]).group(202).checked(i == 0).tooltip(L"Group B");
        if (!controls::ready({ row, a, b }))
        {
            return false;
        }
        if (i == 0)
        {
            first_a = a;
            first_b = b;
        }
    }
    auto compact = page.checkbox(L"Compact / partial")
                       .three_state(true)
                       .state(tactik::check_states::indeterminate)
                       .height(26)
                       .style(controls::compact_style());
    auto reset = page.button(L"Reset choices");
    return controls::ready({ samples, off, on, partial, status, compact }) &&
           controls::bind(shared,
                          tactik::event_types::change,
                          /**
                           * @brief Distinguishes full and partial marks.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [shared, status](tactik::event &event) noexcept
                          {
                              (void)event;
                              const auto value = shared.state();
                              status.text(value == tactik::check_states::indeterminate
                                              ? L"Shared setting: partial"
                                          : value == tactik::check_states::checked
                                              ? L"Shared setting: on"
                                              : L"Shared setting: off");
                          }) &&
           controls::bind(reset,
                          tactik::event_types::click,
                          /**
                           * @brief Returns the base selection in both groups.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [shared, first_a, first_b, status](tactik::event &event) noexcept
                          {
                              (void)event;
                              shared.state(tactik::check_states::indeterminate);
                              first_a.checked();
                              first_b.checked();
                              status.text(L"Shared setting: partial");
                          });
}
}

#include "cpp_gallery_controls_values.hpp"
#include "cpp_gallery_controls_commands.hpp"
#include "cpp_gallery_controls_smoke.hpp"
#endif
