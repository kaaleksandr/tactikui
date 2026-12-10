/** @file cpp_gallery_workspace.hpp @brief Form, theme and inspector of the main C++14 gallery. */
#ifndef TACTIK_CPP_GALLERY_WORKSPACE_HPP
#define TACTIK_CPP_GALLERY_WORKSPACE_HPP

#include <tactik/tkui_utf8.hpp>
#include "../shared/demo_assets.h"
#include "cpp_gallery_settings.hpp"
#include <array>
#include <cwchar>
#include <initializer_list>

namespace gallery
{
/** @brief Stores the state of interactive pages and the unique owners of their windows. */
struct workspace
{
    tactik::application app;
    tactik::status result = TKUI_OK;
    tactik::theme_preset preset = tactik::theme_presets::blue;
    tactik::theme_mode mode = tactik::theme_modes::system;
    tactik::theme preview{};
    std::array<tactik::button, tactik::theme_presets::count> presets;
    std::array<tactik::button, 3> modes;
    std::array<tactik::label, 5> palette;
    std::array<tactik::badge, 5> badges;
    std::array<tactik::column_layout, 5> sections;
    tactik::button hover_sample, pressed_sample;
    tactik::widget overview;
    bool custom_theme = false;
    bool classic_sprite_skin = false;
    tactik::label theme_name, status_line, percent, edit_status, range_status;
    tactik::edit_line callsign, edit;
    tactik::checkbox editable, veto;
    tactik::radio_button normal;
    tactik::combo_box unit_type;
    tactik::slider slider, range_slider;
    tactik::progress_bar progress, range_progress;
    tactik::progress_spinner spinner;
    tactik::widget ancestor, nested, inspected, styled;
    tactik::label grow_a, grow_b, inspector, sample_theme, events, dialog_status;
    tactik::button target;
    tactik::picture_box picture;
    tactik::gif_animation animation;
    tactik::label media_status;
    tactik::file_selection selection;
    tactik::color_editor_options color{};
    int installs = 0;
    int clicks = 0;
    tactik::tab_view tabs;
    /* Windows are destroyed to the application and state that the handlers refer to. */
    tactik::window window, companion, child, modal, modeless;

    /**
     * @brief Stores the first error in preparing or processing the event.
     * @param status The code of the completed operation; TKUI_OK means success.
     * @return Returns nothing. The first error is returned to the main caller.
     */
    void check(tactik::status status) noexcept
    {
        if (result == TKUI_OK)
        {
            result = status;
        }
    }

    /**
     * @brief Tests the result of creating and configuring the feature.
     * @param control A borrowed reference with a call chain result.
     * @return Returns nothing. Remembers the error in the window state.
     */
    void check(tactik::widget control) noexcept
    {
        check(control.status());
    }

    /**
     * @brief Attaches the operation to a component event with ownership of the lock in the SDK.
     * @tparam Action A copyable command without exceptions that receives event&.
     * @param control A component of the main window tree, the handler owner.
     * @param type The type of event that the command responds to.
     * @param action The UI thread handler copied before returning.
     * @return Returns nothing. The registration error is stored in the result.
     */
    template <class Action>
    void listen(tactik::widget control, tactik::event_type type, Action action) noexcept
    {
        check(control.on(
            /**
             * @brief Triggers the action only for the selected event.
             * @param event The borrowed event of the current call.
             * @return It does not return anything. The lock lives with the registration.
             */
            [type, action](tactik::event &event) noexcept
            {
                if (event.type() == type)
                {
                    action(event);
                }
            }));
    }

    /**
     * @brief Adds a series of equal-width commands with a common set of actions.
     * @tparam Action The serial number handler of the pressed button.
     * @param parent Page container, borrowed.
     * @param titles Persistent captions in order of appearance.
     * @param action The UI thread command to be copied to the registry of each button.
     * @return Returns nothing. All errors of the creation are collected in the result.
     */
    template <class Action>
    void actions(tactik::widget parent,
                 std::initializer_list<const wchar_t *> titles,
                 Action action) noexcept
    {
        auto row = parent.row_layout().fill_width().height(36).gap(8);
        check(row);
        int index = 0;
        for (const auto title : titles)
        {
            auto button = row.button(title).fill_width();
            listen(button,
                   TKUI_CLICK,
                   /**
                    * @brief Passes the number of the button pressed in the line to the command.
                    * @param event Borrowed click event; command data already captured.
                    * @return Returns nothing. Performs one action.
                    */
                   [action, index](tactik::event &event) noexcept
                   {
                       (void)event;
                       action(index);
                   });
            ++index;
        }
    }

    /**
     * @brief Adds a section title, preserving the font and color of the active theme.
     * @param parent Borrowed partition container.
     * @param title The wchar_t header to be copied with zero.
     * @param size The size of the text in DIP.
     * @return Sets the text size and checks the result.
     */
    void heading(tactik::widget parent, const wchar_t *title, int size = 18) noexcept
    {
        tactik::style style{};
        style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_WEIGHT;
        style.font_size = size;
        style.font_weight = 600;
        check(parent.label(title).fill_width().height(size + 10).style(style));
    }

    /**
     * @brief Selects readable text on a given surface.
     * @param background Sample background in the format 0xRRGGBB.
     * @param theme The current palette with standard text and accent text.
     * @return Contrast theme color. For a non-standard palette chooses black or white.
     */
    static tactik::color foreground(tactik::color background, const tactik::theme &theme) noexcept
    {
        if (tactik::color_contrast(background, theme.text) >= 4.5)
        {
            return theme.text;
        }
        if (tactik::color_contrast(background, theme.accent_text) >= 4.5)
        {
            return theme.accent_text;
        }
        return tactik::color_contrast(background, 0) >= 4.5 ? 0 : 0xffffff;
    }

    /**
     * @brief Reads semantic colors and highlights the current preset and mode.
     * @return Returns nothing. Also called when changing the system theme.
     */
    void refresh_theme() noexcept
    {
        bool high_contrast = false;
        const auto theme = app.effective_theme(high_contrast);
        const bool dark = tactik::color_contrast(theme.background, 0xffffff) >
                          tactik::color_contrast(theme.background, 0);
        // Each C++ reference retains its status; for the begin/end pair, the result of the begin is required.
        window.clear_status();
        const auto batch = window.begin_update().status();
        check(batch);
        if (batch != TKUI_OK)
        {
            return;
        }
        tactik::style panel{};
        panel.override_mask = TKUI_STYLE_BACKGROUND;
        panel.background = theme.background;
        check(overview.style(panel));
        panel.override_mask |= TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
        panel.background = theme.surface;
        panel.border = theme.panel_border ? theme.panel_border : theme.border;
        panel.radius = theme.radius;
        for (auto section : sections)
        {
            check(section.style(panel));
        }
        const tactik::color light_badges[] = {
            0xdcecd4, 0xfbe7b4, 0xf7d4cd, 0xdce8fb, theme.disabled
        };
        const tactik::color dark_badges[] = {
            0x31583d, 0x6b4f18, 0x71372f, 0x344d75, theme.disabled
        };
        panel.override_mask |= TKUI_STYLE_TEXT;
        for (size_t i = 0; i < badges.size(); ++i)
        {
            const bool themed_success = i == 0 && theme.success;
            panel.background =
                themed_success ? theme.surface_raised : (dark ? dark_badges[i] : light_badges[i]);
            panel.text = themed_success ? theme.success : foreground(panel.background, theme);
            panel.border = theme.border;
            check(badges[i].style(high_contrast ? tactik::style{} : panel));
        }
        panel.border = theme.panel_border ? theme.panel_border : theme.border;
        panel.background = theme.hover;
        panel.text = foreground(panel.background, theme);
        check(hover_sample.style(panel));
        panel.background = theme.pressed;
        panel.text = foreground(panel.background, theme);
        check(pressed_sample.style(panel));
        const tactik::color colors[] = {
            theme.background, theme.surface, theme.border, theme.text, theme.accent
        };
        for (size_t i = 0; i < palette.size(); ++i)
        {
            if (palette[i])
            {
                tactik::style style{};
                style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT;
                style.background = colors[i];
                style.text = foreground(colors[i], theme);
                check(palette[i].style(style));
            }
        }
        const tactik::style segment{};
        tactik::style selected_segment{};
        if (classic_sprite_skin)
        {
            // A plain button sprite has no selected state. Use the palette accent for selection.
            selected_segment.override_mask = TKUI_STYLE_BACKGROUND;
            selected_segment.background = theme.accent;
        }
        for (size_t i = 0; i < presets.size(); ++i)
        {
            const bool selected = !custom_theme && i == static_cast<size_t>(preset);
            check(presets[i]
                      .variant(selected ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY)
                      .style(selected ? selected_segment : segment));
        }
        for (size_t i = 0; i < modes.size(); ++i)
        {
            const bool selected = !custom_theme && i == static_cast<size_t>(mode);
            check(modes[i]
                      .variant(selected ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY)
                      .style(selected ? selected_segment : segment));
        }
        const wchar_t *appearance = dark ? L"Dark" : L"Light";
        if (custom_theme)
        {
            appearance = dark ? L"Custom · Dark" : L"Custom · Light";
        }
        else if (mode == tactik::theme_modes::system)
        {
            appearance = dark ? L"System · Dark" : L"System · Light";
        }
        check(theme_name.text(appearance));
        check(window.end_update().status());
    }

    /**
     * @brief Assigns the selected palette and mode and saves them in the common configuration file.
     * @param selected The valid preset to which the gallery will switch.
     * @param appearance System, light or dark mode of this preset.
     * @return Returns nothing. In case of error, the user selection and file settings are saved.
     */
    void apply_preset(tactik::theme_preset selected, tactik::theme_mode appearance) noexcept
    {
        const auto applied = app.preset(selected, appearance);
        check(applied);
        if (applied == TKUI_OK)
        {
            preset = selected;
            mode = appearance;
            custom_theme = false;
            refresh_theme();
            settings::save(preset, mode);
        }
    }

    /**
     * @brief Creates the window header, theme picker and tabs.
     * @param root Borrowing root container of an existing window.
     * @return Returns nothing. Fills in links to navigation items.
     */
    void build_header(tactik::widget root) noexcept
    {
        root = root.padding(16).gap(8);
        auto header = root.row_layout().fill_width().height(38).gap(10);
        heading(header, L"Component gallery", 25);
        theme_name = header.label(L"").width(150).text_align(TKUI_TEXT_RIGHT);
        auto row = root.row_layout().fill_width().height(34).gap(4);
        for (size_t i = 0; i < presets.size(); ++i)
        {
            const auto value = static_cast<tactik::theme_preset>(i);
            presets[i] = row.button(tactik::preset_name(value))
                             .width(value == tactik::theme_presets::neumorphic ? 112 : TKUI_FILL);
            listen(presets[i],
                   TKUI_CLICK,
                   /**
                    * @brief Selects the palette of the clicked segment.
                    * @param event The borrowed button event.
                    * @return Returns nothing. Apply the theme to the entire application.
                    */
                   [this, value](tactik::event &event) noexcept
                   {
                       (void)event;
                       apply_preset(value, mode);
                   });
        }
        const wchar_t *names[] = { L"System", L"Light", L"Dark" };
        for (size_t i = 0; i < modes.size(); ++i)
        {
            const auto value = static_cast<tactik::theme_mode>(i);
            modes[i] = row.button(names[i]).width(66);
            listen(modes[i],
                   TKUI_CLICK,
                   /**
                    * @brief Selects system, light or dark mode.
                    * @param event The borrowed button event.
                    * @return Returns nothing. Apply the mode to the current palette.
                    */
                   [this, value](tactik::event &event) noexcept
                   {
                       (void)event;
                       apply_preset(preset, value);
                   });
        }
        tabs = root.tab_view()
                   .fill_width()
                   .fill_height()
                   .tab_width_mode(TKUI_TAB_WIDTH_SIZE_TO_CONTENT)
                   .add_button_visible(false)
                   .can_reorder(false);
        check(tabs);
        check(theme_name);
    }

    /**
     * @brief Displays the current slider value in both indicators and captions.
     * @return Returns nothing. Only changes the components of the overview form.
     */
    void sync_progress() noexcept
    {
        const int value = slider.value();
        wchar_t buffer[20]{};
        std::swprintf(buffer, 20, L"%d%%", value);
        check(progress.value(value));
        check(spinner.value(value));
        check(percent.text(buffer));
    }

    /**
     * @brief Controls the availability of linked fields by the form checkbox.
     * @return Returns nothing. Focus and input are updated via the SDK.
     */
    void sync_enabled() noexcept
    {
        const bool enabled = editable.is_checked();
        check(callsign.enabled(enabled));
        check(slider.enabled(enabled));
        check(unit_type.enabled(enabled));
    }

    /**
     * @brief Creates an overview of buttons, fields, indicators, badges and theme colors.
     * @param page Borrowed scrollable page container.
     * @return Returns nothing. Form references are active until the window is destroyed.
     */
    void build_overview(tactik::widget page) noexcept
    {
        overview = page;
        for (auto &section : sections)
        {
            section = page.column_layout().fill_width().padding(12).gap(8);
            check(section);
        }
        auto controls = sections[0];
        heading(controls, L"Controls");
        auto row = controls.row_layout().fill_width().height(36).gap(8);
        callsign = row.edit_line(L"Alpha-1")
                       .placeholder(L"Unit callsign")
                       .max_length(64)
                       .fill_width()
                       .tooltip(L"Enter the unit callsign shown by Primary.");
        auto apply = row.button(L"Primary").width(100).variant(TKUI_BUTTON_PRIMARY);
        auto reset = row.button(L"Secondary").width(110).variant(TKUI_BUTTON_SECONDARY);
        check(row.button(L"Disabled").width(98).enabled(false));
        check(row.edit_line(L"").placeholder(L"Search units").fill_width());
        status_line = window.root()
                          .label(L"Choose System, Light or Dark. Tab navigates the controls.")
                          .fill_width()
                          .height(24)
                          .text_align(TKUI_TEXT_CENTER);
        row = controls.row_layout().fill_width().height(34).gap(14);
        editable = row.checkbox(L"Editable").checked();
        check(row.checkbox(L"Unchecked"));
        normal = row.radio_button(L"Normal").group(1).checked();
        auto high = row.radio_button(L"High").group(1);
        unit_type = row.combo_box()
                        .fill_width()
                        .add_item(L"Infantry")
                        .add_item(L"Recon")
                        .add_item(L"Support")
                        .add_item(L"Logistics")
                        .max_visible_items(3)
                        .current_index(0);
        check(row.combo_box().width(150).add_item(L"Unavailable").current_index(0).enabled(false));
        heading(sections[1], L"Progress");
        row = sections[1].row_layout().fill_width().height(44).gap(12);
        check(row.label(L"Slider"));
        slider = row.slider(60)
                     .fill_width()
                     .range(0, 100)
                     .steps(5, 20)
                     .tick_placement(TKUI_SLIDER_TICKS_AFTER)
                     .tick_interval(10);
        check(row.label(L"ProgressBar"));
        progress = row.progress_bar(60).fill_width().height(22);
        spinner = row.progress_spinner(60).width(40).height(40);
        percent = row.label(L"60%").width(54);
        row = sections[1].row_layout().fill_width().height(42).gap(10);
        check(row.label(L"Busy"));
        check(row.progress_spinner().width(38).height(38).mode(TKUI_PROGRESS_INDETERMINATE));
        check(row.label(L"Custom 24"));
        check(row.progress_spinner(75).width(24).height(24).stroke_width(2));
        check(row.label(L"Disabled"));
        check(row.progress_spinner()
                  .width(38)
                  .height(38)
                  .mode(TKUI_PROGRESS_INDETERMINATE)
                  .enabled(false));
        heading(sections[2], L"Badges");
        row = sections[2].row_layout().fill_width().height(32).gap(8);
        const wchar_t *badge_names[] = { L"Success", L"Warning", L"Error", L"Info", L"Neutral" };
        for (size_t i = 0; i < badges.size(); ++i)
        {
            badges[i] = row.badge(badge_names[i]).fill_width();
        }
        check(row.badge(L"Default").fill_width());
        check(row.badge(L"Disabled").fill_width().enabled(false));
        heading(sections[3], L"Control states");
        row = sections[3].row_layout().fill_width().height(38).gap(8);
        check(row.button(L"Default").fill_width());
        hover_sample = row.button(L"Hover").fill_width();
        check(row.button(L"Tab to focus").fill_width());
        pressed_sample = row.button(L"Pressed").fill_width();
        check(row.button(L"Disabled").fill_width().enabled(false));
        heading(sections[4], L"Theme palette");
        row = sections[4].row_layout().fill_width().height(34).gap(8);
        const wchar_t *names[] = { L"Background", L"Surface", L"Border", L"Text", L"Accent" };
        for (size_t i = 0; i < palette.size(); ++i)
        {
            palette[i] = row.label(names[i]).text_align(TKUI_TEXT_CENTER).fill_width();
        }
        listen(slider,
               TKUI_CHANGE,
               /**
                * @brief Updates progress.
                * @param event Slider event.
                * @return No return value.
                */
               [this](tactik::event &event) noexcept
               {
                   (void)event;
                   sync_progress();
               });
        listen(editable,
               TKUI_CHANGE,
               /**
                * @brief Changes the availability of fields.
                * @param event The flag event.
                * @return No return value.
                */
               [this](tactik::event &event) noexcept
               {
                   (void)event;
                   sync_enabled();
               });
        listen(unit_type,
               TKUI_CHANGE,
               /**
                * @brief Displays the type of unit.
                * @param event List event.
                * @return No return value.
                */
               [this](tactik::event &event) noexcept
               {
                   (void)event;
                   check(status_line.text(unit_type.item_text(unit_type.current_index()).c_str()));
               });
        for (auto item : { normal, high })
        {
            listen(item,
                   TKUI_CHANGE,
                   /**
                    * @brief Prints the priority.
                    * @param event A switch event.
                    * @return No return value.
                    */
                   [this](tactik::event &event) noexcept
                   {
                       check(status_line.text(event.source().text().c_str()));
                   });
        }
        listen(apply,
               TKUI_CLICK,
               /**
                * @brief Call sign.
                * @param event The button event.
                * @return No return value.
                */
               [this](tactik::event &event) noexcept
               {
                   (void)event;
                   const auto text = callsign.text();
                   check(text.status());
                   check(status_line.text(text.size() ? text.c_str() : L"Enter a unit name."));
               });
        listen(reset,
               TKUI_CLICK,
               /**
                * @brief Restores shape.
                * @param event The button event.
                * @return No return value.
                */
               [this](tactik::event &event) noexcept
               {
                   (void)event;
                   check(callsign.text(L"Alpha-1"));
                   check(normal.checked());
                   check(editable.checked());
                   check(slider.value(60));
                   check(unit_type.current_index(0));
                   sync_enabled();
                   sync_progress();
                   check(status_line.text(L"Defaults restored."));
               });
        check(callsign);
        sync_progress();
    }
};
}
#endif
