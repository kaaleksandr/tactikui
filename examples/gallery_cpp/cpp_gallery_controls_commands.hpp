/** @file cpp_gallery_controls_commands.hpp @brief Menu, navigation, check and font selection. */
#ifndef TACTIK_CPP_GALLERY_CONTROLS_COMMANDS_HPP
#define TACTIK_CPP_GALLERY_CONTROLS_COMMANDS_HPP
#include "cpp_gallery_controls_common.hpp"
#include "../shared/demo_assets.h"

namespace gallery
{
namespace controls
{
/**
 * @brief Creates a description of the command or submenu being copied.
 * @param caption A null-complete caption available until an item is added.
 * @param id The number returned by the menu event for the command.
 * @param shortcut Keyhint for shortcut, empty string allowed.
 * @param kind The menu node view.
 * @return Description without ownership of lines.
 */
inline tactik::menu_item menu_entry(
    const wchar_t *caption,
    int id = 0,
    const wchar_t *shortcut = L"",
    tactik::menu_item_kind kind = tactik::menu_item_kinds::command) noexcept
{
    auto item = tactik::make_menu_item();
    item.kind = kind;
    item.text = caption;
    item.command_id = id;
    item.shortcut_text = shortcut;
    return item;
}

/**
 * @brief Lists the documents with the nested submenu and the inactive command.
 * @tparam Menu A menu bar or a pop-up menu.
 * @param menu Borrowing model.
 * @param parent The submenu identifier or -1 for the root.
 * @return true if all nodes were added successfully.
 */
template <class Menu>
bool file_menu(Menu menu, int parent) noexcept
{
    auto create = menu_entry(L"New document", 101, L"Ctrl+N");
    create.icon_text = L"+";
    auto open = menu_entry(L"Open document", 102, L"Ctrl+O");
    open.icon_text = L"↗";
    if (menu.add_item(parent, create) < 0 || menu.add_item(parent, open) < 0)
    {
        return false;
    }
    const int recent = menu.add_item(
        parent, menu_entry(L"Recent documents", 0, L"", tactik::menu_item_kinds::submenu));
    auto save = menu_entry(L"Save (unavailable)", 105, L"Ctrl+S");
    save.enabled = 0;
    return recent >= 0 && menu.add_item(recent, menu_entry(L"Project notes", 103)) >= 0 &&
           menu.add_item(recent, menu_entry(L"Design review", 104)) >= 0 &&
           menu.add_item(parent, menu_entry(L"", 0, L"", tactik::menu_item_kinds::separator)) >=
               0 &&
           menu.add_item(parent, save) >= 0;
}

/**
 * @brief Adds editor commands, a flag, and a radio group.
 * @tparam Menu A menu bar or a pop-up menu.
 * @param menu Borrowing model.
 * @param edit The parent of the edit commands or -1 for the root.
 * @param view The parent of the display settings.
 * @return true if all nodes are successfully added.
 */
template <class Menu>
bool edit_menu(Menu menu, int edit, int view) noexcept
{
    auto check = menu_entry(L"Show details", 301, L"", tactik::menu_item_kinds::check);
    check.checked = 1;
    auto compact = menu_entry(L"Compact", 302, L"", tactik::menu_item_kinds::radio);
    compact.radio_group = 1;
    compact.checked = 1;
    auto comfortable = compact;
    comfortable.text = L"Comfortable";
    comfortable.command_id = 303;
    comfortable.checked = 0;
    return menu.add_item(edit, menu_entry(L"Cut", 201, L"Ctrl+X")) >= 0 &&
           menu.add_item(edit, menu_entry(L"Copy", 202, L"Ctrl+C")) >= 0 &&
           menu.add_item(edit, menu_entry(L"Paste", 203, L"Ctrl+V")) >= 0 &&
           menu.add_item(edit, menu_entry(L"Select all", 204, L"Ctrl+A")) >= 0 &&
           menu.add_item(view, check) >= 0 && menu.add_item(view, compact) >= 0 &&
           menu.add_item(view, comfortable) >= 0;
}

/**
 * @brief Performs the editor action and displays the caption of the command that called it.
 * @param input Borrowed context menu field.
 * @param status Borrowed status line.
 * @param id The numeric ID of the application command.
 * @param title Signature from the menu model for the time of call; nullptr leaves the previous status.
 * @return No return value.
 */
inline void apply_menu_command(tactik::edit_line input,
                               tactik::label status,
                               int id,
                               const wchar_t *title) noexcept
{
    switch (id)
    {
        case 201:
            input.cut();
            break;
        case 202:
            input.copy();
            break;
        case 203:
            input.paste();
            break;
        case 204:
            input.select_all();
            break;
    }
    if (title)
    {
        status.text(title);
    }
}

/**
 * @brief Displays the command of the panel button to which the menu belongs.
 * @param source Borrowed button in the overflow panel or menu.
 * @param index The command number of this button, starting from zero.
 * @param status Borrowed status line.
 * @return Returns nothing. If the caption is not available, the previous text is retained.
 */
inline void show_toolbar_command(tactik::widget source, int index, tactik::label status) noexcept
{
    const auto selected = source.button_command_text(index);
    if (selected)
    {
        status.text(selected.c_str());
    }
}

/**
 * @brief Apply the confirmed system dialog selection to the font sample.
 * @param preview Borrowing caption sample.
 * @param details Borrowing the caption of family, size and saturation.
 * @param options Accepted configuration with correct family and size in DIP.
 * @return Returns nothing. The sample height increases with the font.
 */
inline void apply_preview_font(tactik::label preview,
                               tactik::label details,
                               const tactik::font_dialog_options &options) noexcept
{
    tactik::style style{};
    style.override_mask = tactik::style_flags::font | tactik::style_flags::text;
    std::copy(std::begin(options.font_family),
              std::end(options.font_family),
              std::begin(style.font_family));
    style.font_size = options.font_size;
    style.font_weight = options.font_weight;
    style.font_italic = options.font_italic;
    style.font_underline = options.font_underline;
    style.font_strikeout = options.font_strikeout;
    style.text = options.color;
    preview.style(style).height(style.font_size * 2 + 24);
    wchar_t message[160]{};
    std::swprintf(message,
                  160,
                  L"%ls, %d DIP, weight %d",
                  options.font_family,
                  options.font_size,
                  options.font_weight);
    details.text(message);
}
}

/**
 * @brief Creates a menu bar, menu buttons, and contextual editing commands.
 * @param page Borrowing tab container in the UI thread.
 * @param checks Optional references to verify the compiled example; no ownership.
 * @return true if all page elements are created and configured.
 */
inline bool build_menus(tactik::widget page, control_checks *checks = nullptr) noexcept
{
    auto bar = page.menu_bar().fill_width();
    auto file =
        bar.add_item(controls::menu_entry(L"File", 0, L"", tactik::menu_item_kinds::submenu));
    auto edit =
        bar.add_item(controls::menu_entry(L"Edit", 0, L"", tactik::menu_item_kinds::submenu));
    auto view =
        bar.add_item(controls::menu_entry(L"View", 0, L"", tactik::menu_item_kinds::submenu));
    auto flyout = page.menu();
    auto context = page.menu();
    auto options = context.add_item(
        controls::menu_entry(L"Options", 0, L"", tactik::menu_item_kinds::submenu));
    if (file < 0 || edit < 0 || view < 0 || options < 0 || !controls::file_menu(bar, file) ||
        !controls::file_menu(flyout, -1) || !controls::edit_menu(bar, edit, view) ||
        !controls::edit_menu(context, -1, options))
    {
        return false;
    }
    auto row = page.row_layout().gap(12);
    auto show = row.button(L"Show menu").menu(flyout);
    auto unavailable = row.button(L"Unavailable").enabled(false);
    auto target = page.label(L"Right-click for context actions").context_menu(context);
    auto input =
        page.edit_line(L"Select text and open the context menu").context_menu(context).fill_width();
    auto status = page.label(L"Menu: choose a command");
#ifdef TACTIK_EXAMPLE_SMOKE
    if (checks)
    {
        checks->context = context;
        checks->menu_input = input;
        checks->menu_status = status;
    }
#else
    (void)checks;
#endif
    /**
     * @brief Executes a field command and displays the selected menu item.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto command = [input, status](tactik::event &event) noexcept
    {
        controls::apply_menu_command(input, status, event.value(), event.text());
    };
    return controls::ready({ row, show, unavailable, target, input, status }) &&
           controls::bind(bar, tactik::event_types::menu, command) &&
           controls::bind(flyout, tactik::event_types::menu, command) &&
           controls::bind(context, tactik::event_types::menu, command);
}

/**
 * @brief Creates a complete and compact path with a consistent transition to ancestors.
 * @param page Borrowing tab container in the UI thread.
 * @param checks Optional links to check transitions; no ownership.
 * @return true if all page elements are created and configured.
 */
inline bool build_breadcrumb(tactik::widget page, control_checks *checks = nullptr) noexcept
{
    static const tactik::breadcrumb_item path[] = {
        { L"Home", nullptr },      { L"Projects", nullptr },   { L"Windows", nullptr },
        { L"Tactik UI", nullptr }, { L"Components", nullptr }, { L"BreadcrumbBar", nullptr }
    };
    constexpr int count = sizeof(path) / sizeof(path[0]);
    auto full = page.breadcrumb_bar().fill_width().height(36).items(path, count);
    auto compact = page.breadcrumb_bar().width(260).height(36).items(path, count);
    auto disabled = page.breadcrumb_bar()
                        .items(path, count)
                        .height(40)
                        .style(controls::compact_style())
                        .enabled(false);
    auto status = page.label(path[count - 1].text);
    auto row = page.row_layout().gap(12);
    auto reset = row.button(L"Restore full path");
    auto enabled = row.checkbox(L"Navigation enabled").checked();
    const controls::breadcrumb_location location{ full, compact, status, path, count };
#ifdef TACTIK_EXAMPLE_SMOKE
    if (checks)
    {
        checks->location = location;
    }
#else
    (void)checks;
#endif
    /**
     * @brief Synchronizes paths after clicking on the parent or the restore command.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto navigate = [location](tactik::event &event) noexcept
    {
        location.show(event.type() == tactik::event_types::click ? location.total
                                                                 : event.index() + 1);
    };
    return controls::ready({ disabled, row, status }) &&
           controls::bind(full, tactik::event_types::breadcrumb_item_clicked, navigate) &&
           controls::bind(compact, tactik::event_types::breadcrumb_item_clicked, navigate) &&
           controls::bind(reset, tactik::event_types::click, navigate) &&
           controls::bind(enabled,
                          tactik::event_types::change,
                          /**
                           * @brief Changes the availability of both navigation bars.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [full, compact](tactik::event &event) noexcept
                          {
                              full.enabled(event.value() != 0);
                              compact.enabled(event.value() != 0);
                          });
}

/**
 * @brief Creates panels with hidden commands, separators, and various overflow policies.
 * @param page Borrowing tab container in the UI thread.
 * @param checks Optional links to test panel commands; no ownership.
 * @return true if all page elements are created and configured.
 */
inline bool build_toolbar(tactik::widget page, control_checks *checks = nullptr) noexcept
{
    auto main = page.tool_bar().fill_width().height(44).gap(4);
    auto compact = page.tool_bar().width(280).height(44).gap(4);
    auto status = page.label(L"Toolbar ready");
    tactik::toggle_button grids[2];
    const tactik::tool_bar bars[] = { main, compact };
    for (int i = 0; i < 2; ++i)
    {
        auto bar = bars[i];
        auto create = bar.button(L"New file")
                          .image_memory(demo_picture_bytes, demo_picture_size)
                          .image_extent(18, 12)
                          .overflow(tactik::tool_bar_overflows::never)
                          .width(106);
        auto open = bar.button(L"Open file").width(94);
        auto save = bar.button(L"Save file").width(94);
        auto separator = bar.add_separator();
        auto undo = bar.button(L"Undo").tooltip(L"Undo the last action");
        grids[i] = bar.toggle_button(L"Grid").checked(i == 1);
        auto view = bar.drop_down_button(L"View").width(86);
        auto export_button = bar.split_button(L"Export").width(104);
        auto settings =
            bar.button(L"Toolbar settings").overflow(tactik::tool_bar_overflows::always);
        if (!controls::ready({ separator, grids[i], view, export_button }) ||
            !controls::commands(view, { L"Compact", L"Comfortable", L"Details" }) ||
            !controls::commands(export_button, { L"PDF", L"PNG" }))
        {
            return false;
        }
        const tactik::widget actions[] = { create, open, save, undo, settings };
#ifdef TACTIK_EXAMPLE_SMOKE
        if (checks && i == 0)
        {
            checks->toolbar_view = view;
            checks->toolbar_status = status;
        }
#else
        (void)checks;
#endif
        for (auto action : actions)
        {
            if (!controls::report_click(action, status))
            {
                return false;
            }
        }
        /**
         * @brief Reads the source command when activated from the panel or its overflow menu.
         * @param event Borrowed event valid for the duration of the call.
         * @return No return value.
         */
        auto menu_action = [status](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::menu)
            {
                controls::show_toolbar_command(event.source(), event.value(), status);
            }
            else if (event.type() == tactik::event_types::click)
            {
                status.text(L"Export requested");
            }
        };
        if (!controls::ready({ view.on(menu_action), export_button.on(menu_action) }))
        {
            return false;
        }
    }
    auto styled = page.tool_bar().width(300);
    auto quick = styled.button(L"Quick action").height(26).style(controls::compact_style());
    auto unavailable = styled.button(L"Unavailable").enabled(false);
    auto row = page.row_layout().gap(12);
    auto enabled = row.checkbox(L"Commands enabled").checked();
    auto narrow = row.checkbox(L"Narrow toolbar");
    auto read = row.button(L"Read state");
    auto reset = row.button(L"Reset");
    return controls::ready({ main, compact, styled, unavailable, row, status }) &&
           controls::report_click(quick, status) &&
           controls::bind(enabled,
                          tactik::event_types::change,
                          /**
                           * @brief Changes the availability of commands in both panes.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [main, compact](tactik::event &event) noexcept
                          {
                              main.enabled(event.value() != 0);
                              compact.enabled(event.value() != 0);
                          }) &&
           controls::bind(narrow,
                          tactik::event_types::change,
                          /**
                           * @brief Changes the width of the work panel to check overflow.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [main](tactik::event &event) noexcept
                          {
                              main.width(event.value() ? 280 : tactik::sizes::fill);
                          }) &&
           controls::bind(read,
                          tactik::event_types::click,
                          /**
                           * @brief Displays the number of commands in both overflow menus.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [main, compact, status](tactik::event &event) noexcept
                          {
                              (void)event;
                              wchar_t message[96]{};
                              std::swprintf(message,
                                            96,
                                            L"Overflow: workspace %d, compact %d",
                                            main.overflow_count(),
                                            compact.overflow_count());
                              status.text(message);
                          }) &&
           controls::bind(reset,
                          tactik::event_types::click,
                          /**
                           * @brief Returns the default grid selection for each panel.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [grids, status](tactik::event &event) noexcept
                          {
                              (void)event;
                              grids[0].checked(false);
                              grids[1].checked();
                              status.text(L"Toolbar ready");
                          });
}

/**
 * @brief Creates a form with individual rules and font samples.
 * @param page Borrowed tab container.
 * @param window The owner of the system dialog that lives until the window handlers are removed.
 * @param checks Optional links to check fields and font; no ownership.
 * @return true if all items are successfully created and configured.
 */
inline bool build_validation(tactik::widget page,
                             tactik::window &window,
                             control_checks *checks = nullptr) noexcept
{
    auto choose = page.button(L"Choose font");
    auto preview = page.label(L"Typography: Project settings").fill_width().height(60);
    auto details = page.label(L"Font preview follows the accepted settings.").fill_width();
    auto form = page.column_layout().gap(6).fill_width();
    auto name = form.edit_line().placeholder(L"Your name").max_length(96);
    auto rules = name.text_validation_rules();
    rules.required = 1;
    rules.maximum_length = 96;
    name.text_validation_rules(rules);
    auto email = form.combo_box()
                     .editable(true)
                     .add_item(L"reader@example.com")
                     .placeholder(L"name@example.com");
    auto quantity =
        form.number_box(1).range(0, 999).tooltip(L"Quantity must be greater than zero.");
    auto submit = form.button(L"Submit form");
    auto status = page.label(L"Fill in the required fields.");
    const tactik::widget fields[] = { name, email, quantity };
#ifdef TACTIK_EXAMPLE_SMOKE
    if (checks)
    {
        checks->name = name;
        checks->email = email;
        checks->quantity = quantity;
        checks->form_status = status;
        checks->font_preview = preview;
        checks->font_details = details;
    }
#else
    (void)checks;
#endif
    for (auto field : fields)
    {
        /**
         * @brief Checks the field before confirming and explains why the editing is completed.
         * @param event Borrowed event valid for the duration of the call.
         * @return No return value.
         */
        auto validate = [status, name, email, quantity](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::validating)
            {
                const wchar_t *message = nullptr;
                auto source = event.source();
                if (source.id() == quantity.id())
                {
                    if (!(quantity.value() > 0))
                    {
                        message = L"Enter a quantity greater than zero.";
                    }
                }
                else
                {
                    const auto value = source.text();
                    const auto text = value.c_str();
                    if (source.id() == name.id() && (!value || !text[std::wcsspn(text, L" \t")]))
                    {
                        message = L"Enter your name.";
                    }
                    else if (source.id() == email.id())
                    {
                        const wchar_t *at = value ? std::wcschr(text, L'@') : nullptr;
                        if (!at || at == text || !at[1])
                        {
                            message = L"Enter an address with a name and a domain.";
                        }
                    }
                }
                source.set_validation_error(message);
                event.cancel(message != nullptr);
                if (message)
                {
                    status.text(message);
                }
            }
            else if (event.type() == tactik::event_types::editing_finished)
            {
                status.text(event.edit_finish_reason() == tactik::edit_finish_reasons::enter
                                ? L"Editing finished with Enter."
                                : L"Editing finished on focus change.");
            }
        };
        if (!controls::ready({ field.on(validate) }))
        {
            return false;
        }
    }
    const wchar_t *captions[] = { L"Regular: Typography",
                                  L"Bold: Typography",
                                  L"Italic: Typography",
                                  L"Underline: Typography",
                                  L"Strikeout (disabled): Typography" };
    for (int i = 0; i < 5; ++i)
    {
        auto style = controls::compact_style();
        style.override_mask |= tactik::style_flags::font;
        std::copy_n(L"Georgia", 8, style.font_family);
        style.font_weight = i == 1 ? 700 : 400;
        style.font_italic = i == 2;
        style.font_underline = i == 3;
        style.font_strikeout = i == 4;
        if (!controls::ready({ page.label(captions[i]).style(style).height(28).enabled(i != 4) }))
        {
            return false;
        }
    }
    /**
     * @brief Apply the selected font and remember it for the next call.
     * @param event Borrowed event valid for the duration of the call.
     * @return No return value.
     */
    auto choose_font = [&window, preview, details, options = tactik::font_dialog_options{}](
                           tactik::event &event) mutable noexcept
    {
        if (event.type() != tactik::event_types::click)
        {
            return;
        }
        const auto result = window.font_dialog(options);
        // A nested dialog loop can close a window with all borrowed elements.
        if (!window)
        {
            return;
        }
        if (result == tactik::dialog_results::ok)
        {
            controls::apply_preview_font(preview, details, options);
        }
        else
        {
            details.text(result == tactik::dialog_results::cancel ? L"Font selection cancelled."
                                                                  : L"Font dialog failed.");
        }
    };
    return controls::ready({ preview, details, form, status, choose.on(choose_font) }) &&
           controls::bind(
               submit,
               tactik::event_types::click,
               /**
                * @brief Checks the entire form and focuses on the first incorrect field.
                * @param event Borrowed event valid for the duration of the call.
                * @return No return value.
                */
               [form, status](tactik::event &event) noexcept
               {
                   (void)event;
                   tactik::widget first_invalid;
                   const auto result = form.validate_form(first_invalid);
                   if (result == tactik::status_codes::error_validation && first_invalid)
                   {
                       first_invalid.focus();
                       auto message = first_invalid.validation_error();
                       status.text(message && message.c_str()[0] ? message.c_str()
                                                                 : L"Check the highlighted field.");
                   }
                   else
                   {
                       status.text(result == tactik::status_codes::ok ? L"All fields are valid."
                                                                      : L"Validation failed.");
                   }
               });
}
}
#endif
