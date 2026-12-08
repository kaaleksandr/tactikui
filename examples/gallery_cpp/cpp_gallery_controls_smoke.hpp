/** @file cpp_gallery_controls_smoke.hpp @brief Checks the related items of collected tabs. */
#ifndef TACTIK_CPP_GALLERY_CONTROLS_SMOKE_HPP
#define TACTIK_CPP_GALLERY_CONTROLS_SMOKE_HPP
#ifdef TACTIK_EXAMPLE_SMOKE
#include "cpp_gallery_controls_commands.hpp"
#include "cpp_gallery_controls_values.hpp"

namespace gallery
{
namespace controls
{
/**
 * @brief Compares the displayed text of the item with the expected result of the action.
 * @param widget Borrowing element of a built page.
 * @param expected Expected string with a terminating NUL, not nullptr.
 * @return true if the read is successful and the text is a complete match.
 */
inline bool displays(tactik::widget widget, const wchar_t *expected) noexcept
{
    const auto text = widget.text();
    return text && std::wcscmp(text.c_str(), expected) == 0;
}
}

/**
 * @brief Exercises selection subpages, menu commands, input validation and font previews.
 * @return true when each control updates the associated sample as expected.
 */
inline bool control_checks::exercise() noexcept
{
    if (!location.full || !context || !toolbar_view || !sizes || !name)
    {
        return false;
    }

    location.show(2);
    const bool shortened = location.full.count() == 2 && location.compact.count() == 2 &&
                           controls::displays(location.status, L"Projects");
    location.show(location.total);
    if (!shortened || location.full.count() != location.total ||
        location.compact.count() != location.total ||
        !controls::displays(location.status, L"BreadcrumbBar"))
    {
        return false;
    }

    // The command is read from the context menu of that field; the caption belongs to the model.
    const auto attached = menu_input.context_menu();
    const auto entry = controls::menu_entry(L"Выделить 🚀", 204);
    const int id = context.add_item(entry);
    tactik::menu_item item{};
    if (id < 0 || attached.id() != context.id() || attached.get_item(id, item) != TKUI_OK)
    {
        return false;
    }
    controls::apply_menu_command(menu_input, menu_status, item.command_id, item.text);
    const auto selected = menu_input.selected_text();
    const auto whole = menu_input.text();
    const bool menu_works = selected && whole && selected.size() > 0 &&
                            std::wcscmp(selected.c_str(), whole.c_str()) == 0 &&
                            controls::displays(menu_status, entry.text);
    context.remove_item(id);
    menu_input.select(0, 0);
    menu_status.text(L"Menu: choose a command");
    controls::show_toolbar_command(toolbar_view, 1, toolbar_status);
    if (!menu_works || !controls::displays(toolbar_status, L"Comfortable"))
    {
        return false;
    }
    toolbar_status.text(L"Toolbar ready");

    // The program selection delivers the registered CHANGE and changes the individual sample.
    if (combo_tabs.current_index(0).status() != tactik::status_codes::ok ||
        combo_tabs.current_index() != 0)
    {
        return false;
    }
    const int original = sizes.current_index();
    const auto original_style = combo_preview.style();
    sizes.current_index(4);
    if (combo_preview.style().font_size != 24 || sizes.validate() != TKUI_OK)
    {
        return false;
    }
    sizes.as_widget().text(L"49");
    if (sizes.validate() != TKUI_ERROR_VALIDATION)
    {
        return false;
    }
    sizes.current_index(original);
    if (sizes.validate() != TKUI_OK)
    {
        return false;
    }
    combo_preview.style(original_style);

    combo_tabs.current_index(1);
    list_mode.current_index(tactik::list_box_selection_modes::none);
    if (combo_tabs.current_index() != 1 ||
        list_sample.selection_mode() != tactik::list_box_selection_modes::none ||
        list_sample.selected_count() != 0)
    {
        return false;
    }
    list_mode.current_index(tactik::list_box_selection_modes::multiple);
    list_sample.select_all();
    if (list_sample.selected_count() != 6)
    {
        return false;
    }
    list_sample.remove_item(list_sample.current_index());
    if (list_sample.count() != 5)
    {
        return false;
    }
    list_mode.current_index(tactik::list_box_selection_modes::single);
    if (!controls::reset_list(list_sample) || list_sample.count() != 6 ||
        list_sample.selected_count() != 1 || list_sample.current_index() != 0)
    {
        return false;
    }

    // Spaces are omitted by the length rule, but rejected by the form application handler.
    name.text(L"  ");
    const bool rejects_name = name.validate() == TKUI_ERROR_VALIDATION &&
                              controls::displays(form_status, L"Enter your name.");
    name.text(L"Я 🚀");
    email.as_widget().text(L"reader@");
    const bool rejects_email =
        email.validate() == TKUI_ERROR_VALIDATION &&
        controls::displays(form_status, L"Enter an address with a name and a domain.");
    email.as_widget().text(L"reader@example.com");
    quantity.value(0);
    const bool rejects_zero =
        quantity.validate() == TKUI_ERROR_VALIDATION &&
        controls::displays(form_status, L"Enter a quantity greater than zero.");
    quantity.value(1);
    if (!rejects_name || !rejects_email || !rejects_zero || name.validate() != TKUI_OK ||
        email.validate() != TKUI_OK || quantity.validate() != TKUI_OK)
    {
        return false;
    }
    name.text(L"");
    email.as_widget().text(L"");
    form_status.text(L"Fill in the required fields.");

    // A confirmed selection changes the style, height of the sample, and the description in the neighboring caption.
    const auto old_font = font_preview.style();
    const auto old_layout = font_preview.layout();
    const auto old_details = font_details.text();
    tactik::font_dialog_options options{};
    std::copy_n(L"Georgia", 8, options.font_family);
    options.font_size = 22;
    options.font_weight = 700;
    options.font_italic = 1;
    controls::apply_preview_font(font_preview, font_details, options);
    const auto applied = font_preview.style();
    const bool font_works = applied.font_size == 22 && applied.font_italic &&
                            font_preview.layout().height == 68 &&
                            controls::displays(font_details, L"Georgia, 22 DIP, weight 700");
    font_preview.style(old_font).layout(old_layout);
    font_details.text(old_details.c_str());
    return font_works;
}
}
#endif
#endif
