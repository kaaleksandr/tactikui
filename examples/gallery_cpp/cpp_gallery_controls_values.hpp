/** @file cpp_gallery_controls_values.hpp @brief C++14 Gallery Values, Ranges, and Lists. */
#ifndef TACTIK_CPP_GALLERY_CONTROLS_VALUES_HPP
#define TACTIK_CPP_GALLERY_CONTROLS_VALUES_HPP
#include "cpp_gallery_controls_common.hpp"

namespace gallery
{
namespace controls
{
/**
 * @brief Restores the six colors and an initial selection suited to the active selection mode.
 * @param list Borrowing list of the current tab.
 * @return true if the model was successfully restored.
 */
inline bool reset_list(tactik::list_box list) noexcept
{
    list.clear_items();
    for (auto name : { L"Blue", L"Green", L"Red", L"Yellow", L"Orange", L"Purple" })
    {
        list.add_item(name);
    }
    list.current_index(0);
    const auto mode = list.selection_mode();
    if (mode == tactik::list_box_selection_modes::extended ||
        mode == tactik::list_box_selection_modes::multiple)
    {
        list.item_selected(2);
    }
    return ready({ list });
}

/**
 * @brief Creates a persistent list with selectable interaction and deletion policies.
 * @param parent Borrowed parent row for the sample.
 * @param initial Active selection mode when the page first opens.
 * @param checks Optional borrowed smoke-test state receiving the list and its mode selector.
 * @return true if the model and commands are successfully created.
 */
inline bool selection_list(tactik::widget parent,
                           tactik::list_box_selection_mode initial,
                           control_checks *checks = nullptr) noexcept
{
    auto panel = parent.column_layout().fill_width().gap(6);
    auto mode_row = panel.row_layout().fill_width().height(32).gap(4);
    auto mode_label = mode_row.label(L"Selection").width(84);
    // The menu order matches list_box_selection_mode.
    auto mode = mode_row.combo_box()
                    .fill_width()
                    .add_item(L"Single")
                    .add_item(L"Extended (Ctrl / Shift)")
                    .add_item(L"None (focus only)")
                    .add_item(L"Multiple (click to toggle)")
                    .current_index(initial);
    auto list = panel.list_box().fill_width().height(154).row_height(24).selection_mode(initial);
#ifdef TACTIK_EXAMPLE_SMOKE
    if (checks)
    {
        checks->list_sample = list;
        checks->list_mode = mode;
    }
#else
    (void)checks;
#endif
    auto policy_row = panel.row_layout().fill_width().height(32).gap(4);
    auto policy_label = policy_row.label(L"After removal").width(84);
    auto policy = policy_row.combo_box()
                      .fill_width()
                      .add_item(L"Default behavior")
                      .add_item(L"Clear selection")
                      .add_item(L"Select next")
                      .current_index(0);
    auto row = panel.row_layout().fill_width().height(32).gap(4);
    auto remove = row.button(L"Remove current").fill_width();
    auto reset = row.button(L"Reset list").fill_width();
    auto status = panel.label(L"").fill_width().height(28);
    /**
     * @brief Displays keyboard focus and the number of selected rows independently.
     * @return No return value.
     */
    const auto refresh = [status, list]() noexcept
    {
        wchar_t text[96]{};
        std::swprintf(text,
                      96,
                      L"Current index: %d   |   Selected rows: %d",
                      list.current_index(),
                      list.selected_count());
        status.text(text);
    };
    if (!reset_list(list))
    {
        return false;
    }
    refresh();
    return ready({ panel, mode_row, mode_label, policy_row, policy_label, row, status }) &&
           bind(mode,
                tactik::event_types::change,
                /**
                 * @brief Applies the selected interaction mode to the list.
                 * @param event Borrowed change event containing a valid menu index.
                 * @return No return value.
                 */
                [list](tactik::event &event) noexcept
                {
                    if (event.value() >= tactik::list_box_selection_modes::single &&
                        event.value() <= tactik::list_box_selection_modes::multiple)
                    {
                        list.selection_mode(
                            static_cast<tactik::list_box_selection_mode>(event.value()));
                    }
                }) &&
           bind(policy,
                tactik::event_types::change,
                /**
                 * @brief Changes the remaining string selection policy.
                 * @param event Borrowed event valid for the duration of the call.
                 * @return No return value.
                 */
                [list](tactik::event &event) noexcept
                {
                    list.selection_after_remove(
                        static_cast<tactik::selection_after_remove>(event.value()));
                }) &&
           bind(list,
                tactik::event_types::change,
                /**
                 * @brief Shows the number of selected rows after the user has changed them.
                 * @param event Borrowed event valid for the duration of the call.
                 * @return No return value.
                 */
                [refresh](tactik::event &event) noexcept
                {
                    (void)event;
                    refresh();
                }) &&
           bind(remove,
                tactik::event_types::click,
                /**
                 * @brief Removes the current item, passing further selection to the list.
                 * @param event Borrowed event valid for the duration of the call.
                 * @return No return value.
                 */
                [list](tactik::event &event) noexcept
                {
                    (void)event;
                    const int index = list.current_index();
                    if (index >= 0)
                    {
                        list.remove_item(index);
                    }
                }) &&
           bind(reset,
                tactik::event_types::click,
                /**
                 * @brief Restores the example after deleting rows.
                 * @param event Borrowed event valid for the duration of the call.
                 * @return No return value.
                 */
                [list](tactik::event &event) noexcept
                {
                    (void)event;
                    reset_list(list);
                });
}
}

/**
 * @brief Groups drop-down inputs and persistent selection into separate tabs.
 * @param parent Borrowed page container in the UI thread.
 * @param checks Optional borrowed smoke-test state receiving the interactive sample controls.
 * @return true if all page elements are created and configured.
 */
inline bool build_combo(tactik::widget parent, control_checks *checks = nullptr) noexcept
{
    auto tabs = parent.tab_view().fill().can_reorder(false).add_button_visible(false);
    auto combo_tab = tabs.add_item(L"ComboBox").closable(false);
    auto list_tab = tabs.add_item(L"ListBox").closable(false);
    auto page = combo_tab.scroll_view().fill().padding(8).gap(8);
    auto list_page = list_tab.scroll_view().fill().padding(8).gap(8);
    auto colors = page.combo_box()
                      .placeholder(L"Pick a color")
                      .text_search_enabled(true)
                      .max_visible_items(4);
    for (auto color : { L"Blue", L"Green", L"Red", L"Orange", L"Purple", L"Yellow" })
    {
        colors.add_item(color);
    }
    auto fonts = page.combo_box().max_visible_items(4);
    auto compact =
        page.combo_box().height(28).style(controls::compact_style()).text_search_enabled(false);
    for (auto family :
         { L"Segoe UI", L"Arial", L"Courier New", L"Times New Roman", L"Tahoma", L"Verdana" })
    {
        fonts.add_item(family);
        compact.add_item(family);
    }
    auto names = page.combo_box()
                     .placeholder(L"Enter or choose a name")
                     .editable(true)
                     .completion(tactik::combo_completions::inline_text)
                     .insert_policy(tactik::combo_insert_policies::bottom)
                     .add_item(L"Alpha")
                     .add_item(L"Bravo")
                     .add_item(L"Charlie");
    auto sizes = page.combo_box().editable(true);
    for (auto size : { L"8", L"12", L"14", L"18", L"24", L"36", L"48" })
    {
        sizes.add_item(size);
    }
    auto rules = sizes.text_validation_rules();
    rules.required = 1;
    rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
    rules.integer_minimum = 8;
    rules.integer_maximum = 48;
    sizes.text_validation_rules(rules).current_index(2);
    auto sample = page.label(L"Font preview: Typography").fill_width().height(68);
#ifdef TACTIK_EXAMPLE_SMOKE
    if (checks)
    {
        checks->sizes = sizes;
        checks->combo_preview = sample;
        checks->combo_tabs = tabs;
    }
#endif
    auto status = page.label(L"Select a color or type a new name.").fill_width();
    auto row = list_page.row_layout().fill_width().gap(14);
    auto unavailable = page.combo_box().add_item(L"Unavailable").current_index(0).enabled(false);
    /**
     * @brief Shows the selected or confirmed line in the status.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto report = [status](tactik::event &event) noexcept
    {
        if (event.type() == tactik::event_types::text_submitted && event.text())
        {
            status.text(event.text());
        }
        else if (event.type() == tactik::event_types::change)
        {
            auto value = event.source().text();
            if (value)
            {
                status.text(value.c_str());
            }
        }
    };
    /**
     * @brief Apply the size after selecting or confirming text.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto resize = [sample, status](tactik::event &event) noexcept
    {
        if (event.type() != tactik::event_types::change &&
            event.type() != tactik::event_types::text_submitted)
        {
            return;
        }
        const auto text = event.source().text();
        const wchar_t *input =
            event.type() == tactik::event_types::text_submitted ? event.text() : text.c_str();
        wchar_t *end = nullptr;
        const long size = input ? std::wcstol(input, &end, 10) : 0;
        if (size >= 8 && size <= 48 && end && !*end)
        {
            auto style = sample.style();
            style.override_mask |= tactik::style_flags::font_size;
            style.font_size = static_cast<int>(size);
            sample.style(style);
        }
        else if (event.type() == tactik::event_types::text_submitted)
        {
            event.handled();
            status.text(L"Enter a font size from 8 to 48.");
        }
    };
    return controls::ready({ tabs,
                             combo_tab,
                             list_tab,
                             page,
                             list_page,
                             sample,
                             status,
                             row,
                             unavailable,
                             compact.current_index(0),
                             colors.on(report),
                             names.on(report),
                             sizes.on(resize) }) &&
           controls::selection_list(row, tactik::list_box_selection_modes::single, checks) &&
           controls::selection_list(row, tactik::list_box_selection_modes::extended) &&
           controls::bind(fonts.current_index(0),
                          tactik::event_types::change,
                          /**
                           * @brief Copy the selected family from the model to the caption style.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [sample, fonts](tactik::event &event) noexcept
                          {
                              (void)event;
                              auto style = sample.style();
                              if (fonts.get_item_text(fonts.current_index(),
                                                      style.font_family,
                                                      sizeof(style.font_family) / sizeof(wchar_t)))
                              {
                                  style.override_mask |= tactik::style_flags::font_family;
                                  sample.style(style);
                              }
                          });
}

/**
 * @brief Shows editing decimals, constraints, and expressions.
 * @param page Borrowing tab container in the UI thread.
 * @return true if all page elements are created and configured.
 */
inline bool build_numbers(tactik::widget page) noexcept
{
    auto form = page.form_layout(8).fill_width();
    auto decimal =
        form.number_box(12.5)
            .range(-100, 100)
            .small_change(0.25)
            .large_change(5)
            .spin_button_placement(tactik::number_spin_button_placements::inline_buttons);
    auto expression = form.number_box(36).accepts_expression(true);
    auto hidden =
        form.number_box(10).spin_button_placement(tactik::number_spin_button_placements::hidden);
    auto compact =
        form.number_box(3).spin_button_placement(tactik::number_spin_button_placements::compact);
    auto empty = form.number_box()
                     .clear()
                     .placeholder(L"Enter an amount")
                     .height(26)
                     .style(controls::compact_style());
    auto fixed = form.number_box(15).read_only(true);
    auto unavailable = form.number_box(5).enabled(false);
    auto permissive = form.number_box(0).range(-10, 10).validation_mode(
        tactik::number_validation_modes::disabled);
    const tactik::number_box fields[] = { decimal, expression, hidden,      compact,
                                          empty,   fixed,      unavailable, permissive };
    const wchar_t *const captions[] = { L"Decimal: step 0.25", L"Expression: (10 + 2) * 3",
                                        L"Hidden buttons",     L"Compact buttons",
                                        L"Empty value",        L"Read only",
                                        L"Disabled",           L"Validation disabled" };
    auto status = page.label(L"Use Enter to commit, Up / Down to step.");
    for (int i = 0; i < 8; ++i)
    {
        auto label = form.label(captions[i]);
        const auto field = fields[i];
        if (!controls::ready({ field, label, form.row(i, label, field) }) ||
            !controls::bind(field,
                            tactik::event_types::change,
                            /**
                             * @brief Outputs the accepted numeric value after the change.
                             * @param event Borrowed event valid for the duration of the call.
                             * @return No return value.
                             */
                            [field, status](tactik::event &event) noexcept
                            {
                                (void)event;
                                wchar_t text[80]{};
                                std::swprintf(text, 80, L"Value: %.12g", field.value());
                                status.text(text);
                            }))
        {
            return false;
        }
    }
    return controls::ready({ form, status });
}

/**
 * @brief Displays signed scales, deferred confirmation, and indicator modes.
 * @param page Borrowing tab container in the UI thread.
 * @return true if all page elements are created and configured.
 */
inline bool build_sliders(tactik::widget page) noexcept
{
    const tactik::slider_tick memory_ticks[] = {
        { 0, L"4 MB" },   { 1, L"8 MB" },   { 2, L"16 MB" },  { 3, L"32 MB" },  { 4, L"64 MB" },
        { 5, L"128 MB" }, { 6, L"256 MB" }, { 7, L"512 MB" }, { 8, L"1 GB" },   { 9, L"2 GB" },
        { 10, L"4 GB" },  { 11, L"8 GB" },  { 12, L"16 GB" }, { 13, L"32 GB" }, { 14, L"64 GB" }
    };
    auto row = page.row_layout().fill_width().height(248).gap(16);
    auto memory = row.slider(10)
                      .range(0, 14)
                      .steps(1, 3)
                      .orientation(tactik::orientations::vertical)
                      .tick_placement(tactik::slider_tick_placements::before)
                      .ticks(memory_ticks)
                      .snap_to_ticks(true)
                      .width(138)
                      .fill_height();
    auto fields = row.column_layout().fill().gap(8);
    auto title = fields.label(L"Memory: 4 GB");
    for (auto placement : { tactik::slider_tick_placements::before,
                            tactik::slider_tick_placements::after,
                            tactik::slider_tick_placements::both })
    {
        if (!controls::ready(
                { fields.slider(40).fill_width().height(38).tick_placement(placement).tick_interval(
                    10) }))
        {
            return false;
        }
    }
    const tactik::slider_tick labels[] = {
        { 0, L"0" }, { 25, L"25" }, { 50, L"50" }, { 75, L"75" }, { 100, L"100" }
    };
    auto snapped =
        fields.slider(50).fill_width().height(48).ticks(labels).snap_to_ticks(true).tick_placement(
            tactik::slider_tick_placements::after);
    auto disabled =
        row.slider(25).orientation(tactik::orientations::vertical).fill_height().enabled(false);
    auto deferred = page.slider(35).fill_width().tracking(false).reversed(true);
    auto status = page.label(L"Accepted: 35   Preview: 35");
    auto progress = page.progress_bar(35).fill_width().show_text(true);
    auto upload = page.progress_bar(65).fill_width().text(L"Uploading report").show_text(true);
    auto busy = page.progress_bar().fill_width().mode(tactik::progress_modes::indeterminate);
    auto paused = page.progress_bar(40).fill_width().enabled(false);
    /**
     * @brief Separates the moving runner from the accepted value and synchronizes the indicator.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto track = [deferred, status, progress](tactik::event &event) noexcept
    {
        if (event.type() == tactik::event_types::change ||
            event.type() == tactik::event_types::slider_drag_started ||
            event.type() == tactik::event_types::slider_drag_delta ||
            event.type() == tactik::event_types::slider_drag_completed)
        {
            wchar_t message[96]{};
            std::swprintf(message,
                          96,
                          L"Accepted: %d   Preview: %d   %ls",
                          deferred.value(),
                          deferred.position(),
                          deferred.dragging() ? L"Dragging" : L"Idle");
            status.text(message);
            progress.value(deferred.value());
        }
    };
    return controls::ready({ row,
                             fields,
                             title,
                             snapped,
                             disabled,
                             status,
                             progress,
                             upload,
                             busy,
                             paused,
                             deferred.on(track) }) &&
           controls::bind(memory,
                          tactik::event_types::change,
                          /**
                           * @brief Gets the memory volume from the current stage caption.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [memory, title](tactik::event &event) noexcept
                          {
                              auto text = memory.tick_label(event.value());
                              if (text)
                              {
                                  title.text(text.c_str());
                              }
                          });
}

/**
 * @brief Displays user rating, average rating and a 10-point scale.
 * @param page Borrowing tab container in the UI thread.
 * @return true if all page elements are created and configured.
 */
inline bool build_rating(tactik::widget page) noexcept
{
    auto rating = page.rating_control().placeholder_value(3.5).text(L"Your rating").fill_width();
    auto row = page.row_layout().gap(12);
    auto read_only = row.checkbox(L"Read only");
    auto allow = row.checkbox(L"Allow clearing").checked();
    auto clear = row.button(L"Clear via API");
    auto status = page.label(L"No rating yet");
    auto average = page.rating_control(4.5).read_only(true).text(L"Community average: 4.5 of 5");
    auto disabled = page.rating_control(2.0).text(L"Disabled rating").enabled(false);
    auto ten = page.rating_control().max_rating(10).value(7.5).spacing(6).read_only(true).text(
        L"7.5 of 10");
    auto compact = page.rating_control(3.5)
                       .text(L"Compact rating")
                       .height(24)
                       .style(controls::compact_style());
    return controls::ready({ row, status, average, disabled, ten, compact }) &&
           controls::bind(rating,
                          tactik::event_types::change,
                          /**
                           * @brief Shows the selected grade or no choice.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [rating, status](tactik::event &event) noexcept
                          {
                              (void)event;
                              wchar_t text[64]{};
                              std::swprintf(text, 64, L"Your rating: %.1f", rating.value());
                              status.text(rating.value() >= 0 ? text : L"No rating yet");
                          }) &&
           controls::bind(read_only,
                          tactik::event_types::change,
                          /**
                           * @brief Toggles the rating view mode.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [rating](tactik::event &event) noexcept
                          {
                              rating.read_only(event.value() != 0);
                          }) &&
           controls::bind(allow,
                          tactik::event_types::change,
                          /**
                           * @brief Controls the ability to remove a rating by clicking again.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [rating](tactik::event &event) noexcept
                          {
                              rating.clear_enabled(event.value() != 0);
                          }) &&
           controls::bind(clear,
                          tactik::event_types::click,
                          /**
                           * @brief Explicit reset of the evaluation through the component object.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [rating, status](tactik::event &event) noexcept
                          {
                              (void)event;
                              rating.value(-1);
                              status.text(L"No rating yet");
                          });
}
}
#endif
