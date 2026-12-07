/** @file cpp_gallery_inspector.hpp @brief Input operations, placement and widget inspector. */
#ifndef TACTIK_CPP_GALLERY_INSPECTOR_HPP
#define TACTIK_CPP_GALLERY_INSPECTOR_HPP
#include "cpp_gallery_workspace.hpp"

namespace gallery
{
/**
 * @brief Shows the selection, input modes, and undo status in EditLine.
 * @param ui Borrowing scene with created entry page.
 * @return Does not return anything. Updates the line below the editor buttons.
 */
inline void refresh_edit(workspace &ui) noexcept
{
    wchar_t buffer[192]{};
    std::swprintf(buffer,
                  192,
                  L"Selection %d + %d   ·   Limit %d   ·   %ls   ·   %ls",
                  ui.edit.selection_start(),
                  ui.edit.selection_length(),
                  ui.edit.max_length(),
                  ui.edit.is_modified() ? L"Modified" : L"Saved",
                  ui.edit.can_undo() ? L"Undo available" : L"No undo");
    ui.check(ui.edit_status.text(buffer));
}

/**
 * @brief Synchronizes the band range and its caption with the slider.
 * @param ui Borrowing scene with both indicators.
 * @return Returns nothing. Reads the actual value applied after the constraint.
 */
inline void refresh_range(workspace &ui) noexcept
{
    auto slider = ui.range_slider;
    ui.check(ui.range_progress.range(slider.minimum(), slider.maximum()).value(slider.value()));
    wchar_t buffer[128]{};
    std::swprintf(buffer,
                  128,
                  L"Range %d … %d   ·   Value %d",
                  slider.minimum(),
                  slider.maximum(),
                  slider.value());
    ui.check(ui.range_status.text(buffer));
}

/**
 * @brief Builds the editor commands, ranges, and inherited state page.
 * @param page A scrollable window container without ownership transfer.
 * @param ui A borrowed scene that lives until all window handlers are removed.
 * @return Nothing returned. Preparation errors are stored in ui.result.
 */
inline void build_input(tactik::widget page, workspace &ui) noexcept
{
    ui.heading(page, L"Edit line options and commands");
    ui.edit = page.edit_line(L"Editable API text")
                  .placeholder(L"Empty field placeholder")
                  .max_length(64)
                  .fill_width();
    auto row = page.row_layout().fill_width().height(32).gap(8);
    auto read_only = row.checkbox(L"Read only");
    auto password = row.checkbox(L"Password display");
    auto limit = row.checkbox(L"Limit to 8 UTF-16 units");
    ui.listen(read_only,
              TKUI_CHANGE,
              /**
         * @brief Changes the editing mode.
         * @param event The flag event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  ui.check(ui.edit.read_only(event.source().is_checked()));
              });
    ui.listen(password,
              TKUI_CHANGE,
              /**
         * @brief Toggles the password mask.
         * @param event The flag event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  ui.check(ui.edit.password(event.source().is_checked()));
              });
    ui.listen(limit,
              TKUI_CHANGE,
              /**
         * @brief Changes the UTF-16 limit.
         * @param event The flag event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  ui.check(ui.edit.max_length(event.source().is_checked() ? 8 : 64));
                  refresh_edit(ui);
              });
    ui.actions(page,
               { L"Select all", L"Set text via API", L"Clear", L"Read getters" },
               /**
         * @brief Apply the text command.
         * @param index The number of the button in the row.
         * @return No return value.
         */
               [&ui](int index) noexcept
               {
                   switch (index)
                   {
                       case 0:
                           ui.check(ui.edit.select_all());
                           break;
                       case 1:
                           ui.check(ui.edit.text(L"Alpha · Я 🚀"));
                           break;
                       case 2:
                           ui.check(ui.edit.text(L""));
                           break;
                   }
                   refresh_edit(ui);
               });
    ui.actions(page,
               { L"Select 0..8", L"Replace", L"Copy", L"Cut", L"Paste", L"Undo", L"Mark saved" },
               /**
         * @brief Changes the selection.
         * @param index The editor command number.
         * @return No return value.
         */
               [&ui](int index) noexcept
               {
                   switch (index)
                   {
                       case 0:
                           ui.edit.select(0, 8);
                           break;
                       case 1:
                           ui.edit.replace_selection(L"Bravo");
                           break;
                       case 2:
                           ui.edit.copy();
                           break;
                       case 3:
                           ui.edit.cut();
                           break;
                       case 4:
                           ui.edit.paste();
                           break;
                       case 5:
                           if (ui.edit.can_undo())
                           {
                               ui.edit.undo();
                           }
                           break;
                       case 6:
                           ui.edit.modified(false);
                           break;
                   }
                   refresh_edit(ui);
               });
    ui.edit_status = page.label(L"").fill_width();
    ui.listen(ui.edit,
              TKUI_CHANGE,
              /**
         * @brief Rereads the field properties.
         * @param event Change event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  (void)event;
                  refresh_edit(ui);
              });
    refresh_edit(ui);
    ui.heading(page, L"Custom ranges, steps and clamping");
    row = page.row_layout().fill_width().height(32).gap(12);
    ui.range_slider = row.slider(0).fill_width().range(-50, 50).steps(1, 10);
    ui.range_progress = row.progress_bar().fill_width().height(20);
    ui.range_status = page.label(L"").fill_width();
    ui.actions(
        page,
        { L"−50 … 50", L"100 … 500", L"7 … 7", L"Set value 1000", L"Invalid range" },
        /**
         * @brief Changes the range of the slider.
         * @param index Example number.
         * @return No return value.
         */
        [&ui](int index) noexcept
        {
            auto slider = ui.range_slider;
            switch (index)
            {
                case 0:
                    slider.range(-50, 50).steps(1, 10);
                    break;
                case 1:
                    slider.range(100, 500).steps(10, 50);
                    break;
                case 2:
                    slider.range(7, 7);
                    break;
                case 3:
                    slider.value(1000);
                    break;
                case 4:
                    if (slider.range(50, -50).status() == TKUI_ERROR_ARGUMENT)
                    {
                        ui.check(ui.range_status.text(L"Rejected range: minimum exceeds maximum."));
                    }
                    return;
            }
            refresh_range(ui);
        });
    ui.listen(ui.range_slider,
              TKUI_CHANGE,
              /**
         * @brief Updates the value of the strip.
         * @param event Slider event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  (void)event;
                  refresh_range(ui);
              });
    refresh_range(ui);
    ui.heading(page, L"Ancestor state and keyboard focus");
    row = page.row_layout().fill_width().height(32).gap(8);
    auto enabled = row.checkbox(L"Enable ancestor").checked();
    auto visible = row.checkbox(L"Show ancestor").checked();
    ui.ancestor = page.row_layout().fill_width().height(36).gap(8);
    ui.nested = ui.ancestor.button(L"Nested child button");
    ui.check(ui.ancestor.label(L"Effective state includes all ancestors."));
    ui.listen(enabled,
              TKUI_CHANGE,
              /**
         * @brief Changes the availability of a row.
         * @param event The flag event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  ui.check(ui.ancestor.enabled(event.source().is_checked()));
              });
    ui.listen(visible,
              TKUI_CHANGE,
              /**
         * @brief Changes the visibility of the row.
         * @param event The flag event.
         * @return No return value.
         */
              [&ui](tactik::event &event) noexcept
              {
                  ui.check(ui.ancestor.visible(event.source().is_checked()));
              });
    row = page.row_layout().fill_width().height(36).gap(8);
    const wchar_t *names[] = { L"Focus NONE", L"Focus TAB", L"Focus CLICK", L"Focus STRONG" };
    const tactik::focus_policy policies[] = {
        TKUI_FOCUS_NONE, TKUI_FOCUS_TAB, TKUI_FOCUS_CLICK, TKUI_FOCUS_STRONG
    };
    for (size_t i = 0; i < 4; ++i)
    {
        ui.check(row.button(names[i]).fill_width().focus_policy(policies[i]));
    }
    ui.check(ui.nested);
    ui.check(ui.edit);
    ui.check(ui.range_slider);
}

/**
 * @brief Reads the text, size, layout, and state of the selected widget.
 * @param ui Borrowing scene. Empty link before page construction is allowed.
 * @return Does not return anything. Updates the inspector also when returning to its tab.
 */
inline void refresh_inspector(workspace &ui) noexcept
{
    if (!ui.inspected || !ui.inspector)
    {
        return;
    }
    const auto item = ui.inspected;
    const auto text = item.text();
    const auto bounds = item.bounds();
    const auto layout = item.layout();
    const auto style = item.style();
    wchar_t buffer[512]{};
    std::swprintf(buffer,
                  512,
                  L"%ls\nID %u   ·   Kind %d   ·   UTF-8 bytes with terminator %zu\n"
                  L"Position %d, %d   ·   Size %d × %d   ·   Grow %d   ·   Padding %d\n"
                  L"Style mask 0x%X   ·   %ls   ·   %ls",
                  text.c_str(),
                  static_cast<unsigned>(item.id()),
                  static_cast<int>(item.kind()),
                  tactik::utf8::get_text(item, nullptr, 0),
                  bounds.x,
                  bounds.y,
                  bounds.width,
                  bounds.height,
                  layout.grow,
                  layout.padding,
                  style.override_mask,
                  item.is_enabled() ? L"Enabled" : L"Disabled",
                  item.is_visible() ? L"Visible" : L"Hidden");
    ui.check(ui.inspector.text(buffer));
}

/**
 * @brief Builds a demonstration of weights, styles and property queries of C++ objects.
 * @param page Borrowed tab container.
 * @param ui The state of the main window before the handlers are destroyed.
 * @return Returns nothing. Enables the selection of the explored widget.
 */
inline void build_inspector(tactik::widget page, workspace &ui) noexcept
{
    ui.heading(page, L"Minimum sizes, grow weights and spacer");
    auto row = page.row_layout().fill_width().height(64).gap(8);
    ui.check(row.label(L"Minimum 140 × 64").minimum_size(140, 64));
    ui.grow_a = row.label(L"Grow A").fill_width().grow(1);
    ui.grow_b = row.label(L"Grow B").fill_width().grow(2);
    ui.check(row.spacer());
    ui.check(row.label(L"After spacer").width(110));
    ui.actions(page,
               { L"Swap grow weights" },
               /**
         * @brief Changes the weight of examples.
         * @param index The number of the only team.
         * @return No return value.
         */
               [&ui](int index) noexcept
               {
                   (void)index;
                   const int weight = ui.grow_a.layout().grow;
                   ui.check(ui.grow_a.grow(ui.grow_b.layout().grow));
                   ui.check(ui.grow_b.grow(weight));
                   ui.window.update_layout();
                   refresh_inspector(ui);
               });
    ui.heading(page, L"Generic factory and style overrides");
    ui.styled = page.create_utf8<tactik::button>("Created with create_utf8").fill_width();
    ui.inspected = ui.styled;
    ui.actions(page,
               { L"Apply custom style", L"Clear style mask", L"Reset layout" },
               /**
         * @brief Changes the style of the sample.
         * @param index The number of the checkout button.
         * @return No return value.
         */
               [&ui](int index) noexcept
               {
                   tactik::style style{};
                   if (index == 0)
                   {
                       auto theme = ui.app.theme();
                       style.override_mask =
                           TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_RADIUS;
                       style.background = theme.accent;
                       style.text = theme.accent_text;
                       style.radius = 12;
                   }
                   if (index == 2)
                   {
                       ui.check(ui.styled.layout(tactik::default_layout()));
                   }
                   else
                   {
                       ui.check(ui.styled.style(style));
                   }
                   refresh_inspector(ui);
               });
    ui.heading(page, L"Live widget inspector");
    ui.actions(page,
               { L"Inspect edit",
                 L"Inspect range",
                 L"Inspect child",
                 L"Inspect style",
                 L"Inspect window" },
               /**
         * @brief Selects the inspector object.
         * @param index The model number.
         * @return No return value.
         */
               [&ui](int index) noexcept
               {
                   const tactik::widget objects[] = {
                       ui.edit, ui.range_slider, ui.nested, ui.styled, ui.window.as_widget()
                   };
                   ui.inspected = objects[index];
                   refresh_inspector(ui);
               });
    ui.inspector = page.label(L"").fill_width().height(110).selectable(true);
    ui.actions(page,
               { L"Refresh inspector and window layout" },
               /**
         * @brief Rereads the placement.
         * @param index Team number.
         * @return No return value.
         */
               [&ui](int index) noexcept
               {
                   (void)index;
                   ui.window.update_layout();
                   refresh_inspector(ui);
               });
    ui.check(ui.grow_a);
    ui.check(ui.grow_b);
    ui.check(ui.styled);
    refresh_inspector(ui);
}
}
#endif
