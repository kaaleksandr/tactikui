/** @file @brief Checks C++14/C++17 public types without creating windows. */
#ifdef _WIN32
/* NOMINMAX is not specified: the header should retain normal Windows macros. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "tactik/tui.hpp"

#ifdef _WIN32
#ifndef min
#error "The C++ header must preserve the Windows min macro."
#endif
static_assert(min(9, 4) == 4, "The Windows min macro survives inclusion of tui.hpp");
#endif

/** @brief Checking the equality of two types during assembly; the normal option means difference. */
template <class First, class Second>
struct same_type
{
    static constexpr bool value = false;
};

/** @brief Matching types select this option and give the true test result. */
template <class Type>
struct same_type<Type, Type>
{
    static constexpr bool value = true;
};

/**
 * @brief Checks for the range method.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_range(int) -> decltype(static_cast<Type *>(nullptr)->range(0, 100), char());

/**
 * @brief Represents the absence of a range method.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_range(...);

/**
 * @brief Checks the method of the selected state.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_checked(int) -> decltype(static_cast<Type *>(nullptr)->checked(true), char());

/**
 * @brief Represents the absence of a method of the selected state.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_checked(...);

/**
 * @brief Checks for a tooltip in an empty field.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_placeholder(int)
    -> decltype(static_cast<Type *>(nullptr)->placeholder(L""), char());

/**
 * @brief Represents the absence of a hint in an empty field.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_placeholder(...);

/**
 * @brief Checks for a column add method.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_columns(int)
    -> decltype(static_cast<Type *>(nullptr)->add_column(L"", 100), char());

/**
 * @brief Introduces the lack of a column add method.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_columns(...);

/**
 * @brief Checks for a node discovery method.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_expansion(int) -> decltype(static_cast<Type *>(nullptr)->expand_all(), char());

/**
 * @brief Introduces the lack of a node uncovering method.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_expansion(...);

/**
 * @brief Checks for configuration of user input steps.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_steps(int)
    -> decltype(static_cast<Type *>(nullptr)->slider_steps(1, 10), char());

/**
 * @brief Represents no input step configuration.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_steps(...);

/**
 * @brief Checks for a playback initiation method.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_playback(int) -> decltype(static_cast<Type *>(nullptr)->play(), char());

/**
 * @brief Introduces the absence of a reproduction method.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_playback(...);

/**
 * @brief Checks for image loading from memory.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_image_loading(int)
    -> decltype(static_cast<Type *>(nullptr)->load_memory(nullptr, 0), char());

/**
 * @brief Represents the failure to load the image from memory.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_image_loading(...);

/**
 * @brief Checks for child component creation.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_children(int) -> decltype(static_cast<Type *>(nullptr)->button(L""), char());

/**
 * @brief Presents no creation of child components.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_children(...);

/**
 * @brief Checks for a focus transfer method.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_focus(int) -> decltype(static_cast<Type *>(nullptr)->focus(), char());

/**
 * @brief Presents the absence of a focus transfer method.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_focus(...);

/**
 * @brief Checks for focus rules settings.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_focus_policy(int)
    -> decltype(static_cast<Type *>(nullptr)->focus_policy(TKUI_FOCUS_TAB), char());

/**
 * @brief Represents no focus rules configured.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_focus_policy(...);

/** @brief A general component view to verify the exact types of creation results. */
using factory_view = tactik::widget;

/* The types of factories and scroll chains are tested without creating system windows. */
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->scroll_view()),
              tactik::scroll_view>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->scroll_view()),
                  tactik::scroll_view>::value &&
        same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->scroll_view()),
                  tactik::scroll_view>::value &&
        same_type<decltype(static_cast<tactik::tab_view_item *>(nullptr)->scroll_view()),
                  tactik::scroll_view>::value &&
        same_type<decltype(static_cast<tactik::scroll_view *>(nullptr)
                               ->padding(6)
                               .gap(4)
                               .fill()
                               .axes(true, true)
                               .offset(10, 20)
                               .scroll_into_view(tactik::widget())),
                  tactik::scroll_view>::value &&
        same_type<
            decltype(static_cast<tactik::scroll_view *>(nullptr)->column_layout().scroll_view()),
            tactik::scroll_view>::value &&
        sizeof(supports_children<tactik::scroll_view>(0)) == sizeof(char),
    "Scroll view factories, nested content and fluent settings preserve concrete types");

/* nullptr is only found in decltype: long strings check types without creating components. */
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->tab_view()),
              tactik::tab_view>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->tab_view()),
                  tactik::tab_view>::value &&
        same_type<decltype(static_cast<tactik::tab_view *>(nullptr)->add_item(L"Document")),
                  tactik::tab_view_item>::value &&
        same_type<decltype(static_cast<tactik::tab_view_item *>(nullptr)
                               ->padding(8)
                               .text(L"Document")
                               .text_align(TKUI_TEXT_RIGHT)
                               .closable(false)
                               .icon_text(L"D")),
                  tactik::tab_view_item>::value &&
        same_type<decltype(static_cast<tactik::tab_view *>(nullptr)
                               ->fill()
                               .tab_width_mode(tactik::tab_width_modes::compact)
                               .add_button_visible(false)
                               .can_reorder(false)
                               .current_index(0)
                               .move_item(0, 0)),
                  tactik::tab_view>::value,
    "Tab factories, item containers and settings preserve their concrete types");
static_assert(sizeof(supports_children<tactik::tab_view_item>(0)) == sizeof(char) &&
                  sizeof(supports_children<tactik::tab_view>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::tab_view>(0)) == sizeof(char),
              "Tab items own content while the tab view owns keyboard navigation");

static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->number_box()),
              tactik::number_box>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->number_box(1.5)),
                  tactik::number_box>::value &&
        same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->number_box()),
                  tactik::number_box>::value,
    "Generic and typed containers return the number box component type");
static_assert(
    same_type<decltype(static_cast<tactik::number_box *>(nullptr)
                           ->width(180)
                           .range(-20.5, 80.5)
                           .value(1.25)
                           .small_change(0.25)
                           .large_change(2.5)
                           .accepts_expression(true)
                           .validation_mode(tactik::number_validation_modes::overwrite)
                           .spin_button_placement(tactik::number_spin_button_placements::compact)
                           .placeholder(L"Amount")
                           .read_only(false)
                           .text_align(TKUI_TEXT_RIGHT)
                           .commit()),
              tactik::number_box>::value &&
        same_type<decltype(static_cast<tactik::number_box *>(nullptr)->value()), double>::value &&
        same_type<decltype(static_cast<tactik::number_box *>(nullptr)->read_only()), bool>::value,
    "Number box fluent settings preserve their type and use double values");

static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->repeat_button(L"")),
                        tactik::repeat_button>::value,
              "repeat_button factory preserves its component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->hyperlink_button(L"")),
                        tactik::hyperlink_button>::value,
              "hyperlink_button factory preserves its component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->drop_down_button(L"")),
                        tactik::drop_down_button>::value,
              "drop_down_button factory preserves its component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->split_button(L"")),
                        tactik::split_button>::value,
              "split_button factory preserves its component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->toggle_split_button(L"")),
                        tactik::toggle_split_button>::value,
              "toggle_split_button factory preserves its component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->toggle_button(L"")),
                        tactik::toggle_button>::value,
              "toggle_button factory preserves its component type");
/* Partial check and independent group settings preserve the wrapping type and noexcept. */
static_assert(
    same_type<decltype(tactik::checkbox().three_state(true)), tactik::checkbox>::value &&
        same_type<decltype(tactik::checkbox().state(TKUI_INDETERMINATE)),
                  tactik::checkbox>::value &&
        same_type<decltype(tactik::checkbox().state()), tkui_check_state>::value &&
        same_type<decltype(tactik::checkbox().three_state()), bool>::value &&
        same_type<decltype(tactik::radio_button().group(4)), tactik::radio_button>::value &&
        same_type<decltype(tactik::radio_button().group()), int>::value &&
        same_type<decltype(tactik::widget().radio_group(4)), tactik::widget>::value &&
        same_type<decltype(tactik::widget().radio_group()), int>::value &&
        noexcept(tactik::checkbox().three_state(true)) &&
        noexcept(tactik::checkbox().state(TKUI_INDETERMINATE)) &&
        noexcept(tactik::checkbox().three_state()) && noexcept(tactik::checkbox().state()) &&
        noexcept(tactik::radio_button().group(4)) && noexcept(tactik::radio_button().group()) &&
        noexcept(tactik::widget().radio_group(4)) && noexcept(tactik::widget().radio_group()),
    "Checkbox and radio settings preserve their component type without exceptions");
static_assert(same_type<decltype(tactik::widget().initial_repeat_delay_ms()), int>::value &&
                  same_type<decltype(tactik::widget().repeat_interval_ms()), int>::value &&
                  same_type<decltype(tactik::widget().three_state()), bool>::value &&
                  same_type<decltype(tactik::widget().check_state()), tkui_check_state>::value &&
                  same_type<decltype(tactik::widget().button_command_count()), int>::value &&
                  same_type<decltype(tactik::widget().get_button_command_text(0)), size_t>::value &&
                  same_type<decltype(tactik::widget().button_command_text(0)),
                            tactik::text_snapshot>::value &&
                  same_type<decltype(tactik::widget().button_command_data(0)), void *>::value &&
                  same_type<decltype(tactik::widget().menu_parent_item_id(0)), int>::value &&
                  same_type<decltype(tactik::widget().menu_item_count()), int>::value &&
                  same_type<decltype(tactik::widget().menu_is_open()), bool>::value,
              "Generic button and menu readers retain the types of the C API");
static_assert(
    same_type<decltype(tactik::drop_down_button().get_command_text(0)), size_t>::value &&
        same_type<decltype(tactik::drop_down_button().command_text(0)),
                  tactik::text_snapshot>::value &&
        same_type<decltype(tactik::split_button().command_text(0)), tactik::text_snapshot>::value &&
        same_type<decltype(tactik::toggle_split_button().command_text(0)),
                  tactik::text_snapshot>::value &&
        same_type<decltype(tactik::drop_down_button().get_command_text(0, nullptr, 0)),
                  size_t>::value &&
        same_type<decltype(tactik::button().button_variant()), tkui_button_variant>::value &&
        same_type<decltype(tactik::repeat_button().button_variant()), tkui_button_variant>::value,
    "Typed menu buttons provide named snapshot and buffer readers");
static_assert(noexcept(tactik::widget().initial_repeat_delay_ms()) &&
                  noexcept(tactik::widget().repeat_interval_ms()) &&
                  noexcept(tactik::widget().three_state()) &&
                  noexcept(tactik::widget().check_state()) &&
                  noexcept(tactik::widget().button_command_count()) &&
                  noexcept(tactik::widget().get_button_command_text(0)) &&
                  noexcept(tactik::widget().button_command_text(0)) &&
                  noexcept(tactik::widget().button_command_data(0)) &&
                  noexcept(tactik::widget().menu_parent_item_id(0)) &&
                  noexcept(tactik::widget().menu_item_count()) &&
                  noexcept(tactik::widget().menu_is_open()) &&
                  noexcept(tactik::drop_down_button().get_command_text(0)) &&
                  noexcept(tactik::drop_down_button().command_text(0)),
              "Button and menu parity operations remain available without exceptions");

/* Creating each component returns its own wrapper. */
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->column_layout()),
                        tactik::column_layout>::value,
              "Column factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->row_layout()),
                        tactik::row_layout>::value,
              "Row factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->label(L"")), tactik::label>::value,
    "Label factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->badge(L"")), tactik::badge>::value,
    "Badge factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->button(L"")), tactik::button>::value,
    "Button factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->checkbox(L"")),
                        tactik::checkbox>::value,
              "Checkbox factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->toggle_switch()),
              tactik::toggle_switch>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->toggle_switch()),
                  tactik::toggle_switch>::value &&
        same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->toggle_switch()),
                  tactik::toggle_switch>::value,
    "Generic and typed containers return the toggle switch component type");
static_assert(
    same_type<decltype(static_cast<tactik::toggle_switch *>(nullptr)
                           ->height(32)
                           .header(L"Wi-Fi")
                           .text_align(TKUI_TEXT_LEFT)
                           .is_on(true)
                           .checked(false)
                           .on_content(L"Connected")
                           .off_content(L"Disconnected")
                           .focus_policy(TKUI_FOCUS_STRONG)),
              tactik::toggle_switch>::value &&
        same_type<decltype(static_cast<tactik::toggle_switch *>(nullptr)->is_on()), bool>::value,
    "Toggle switch settings preserve their type and its no-argument getter reads state");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->radio_button(L"")),
                        tactik::radio_button>::value,
              "Radio factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->edit_line()),
                        tactik::edit_line>::value,
              "Edit factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->combo_box()),
                        tactik::combo_box>::value,
              "Combo factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->list_view()),
                        tactik::list_view>::value,
              "List factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->list_box()), tactik::list_box>::value,
    "ListBox factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->tree_view()),
                        tactik::tree_view>::value,
              "Tree factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->calendar()), tactik::calendar>::value,
    "Calendar factories return their component type");
static_assert(same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->calendar()),
                        tactik::calendar>::value &&
                  same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->calendar()),
                            tactik::calendar>::value,
              "Typed containers return the calendar component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->slider()), tactik::slider>::value,
    "Slider factories return their component type");
static_assert(same_type<decltype(static_cast<tactik::slider *>(nullptr)
                                     ->width(120)
                                     .orientation(tactik::orientations::vertical)
                                     .tick_placement(tactik::slider_tick_placements::before)
                                     .tick_interval(5)
                                     .ticks(nullptr, 0)
                                     .snap_to_ticks(true)),
                        tactik::slider>::value,
              "Slider scale setters preserve the specialized type after layout properties");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->rating_control()),
              tactik::rating_control>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->rating_control()),
                  tactik::rating_control>::value &&
        same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->rating_control()),
                  tactik::rating_control>::value,
    "Generic and typed containers return the rating component type");
static_assert(same_type<decltype(static_cast<tactik::rating_control *>(nullptr)
                                     ->height(28)
                                     .text(L"Your rating")
                                     .text_align(TKUI_TEXT_RIGHT)
                                     .max_rating(10)
                                     .placeholder_value(7.5)
                                     .value(8.5)
                                     .spacing(4)
                                     .read_only(false)
                                     .clear_enabled(true)),
                        tactik::rating_control>::value,
              "Rating setters preserve their specialized type after common properties");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->progress_bar()),
                        tactik::progress_bar>::value,
              "Progress factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->progress_spinner()),
                        tactik::progress_spinner>::value,
              "Circular progress factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->spinner()),
                        tactik::progress_spinner>::value,
              "Busy spinner factories return the circular progress component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->picture_box()),
                        tactik::picture_box>::value,
              "Picture factories return their component type");
static_assert(same_type<decltype(static_cast<factory_view *>(nullptr)->gif_animation()),
                        tactik::gif_animation>::value,
              "GIF factories return their component type");
static_assert(
    same_type<decltype(static_cast<factory_view *>(nullptr)->spacer()), tactik::spacer>::value,
    "Spacer factories return their component type");
static_assert(same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->create(TKUI_LABEL)),
                        tactik::widget>::value,
              "Generic column factories return the created widget view");
static_assert(same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->create(TKUI_BUTTON)),
                        tactik::widget>::value,
              "Generic row factories return the created widget view");

/* The general settings preserve the type for subsequent calls to the desired component's methods. */
static_assert(
    same_type<decltype(static_cast<tactik::edit_line *>(nullptr)->width(120).placeholder(L"")),
              tactik::edit_line>::value,
    "Common and edit setters preserve the edit component type");
static_assert(same_type<decltype(static_cast<tactik::slider *>(nullptr)->tooltip(L"").steps(2, 10)),
                        tactik::slider>::value,
              "Common setters preserve slider-specific methods");
static_assert(same_type<decltype(static_cast<tactik::progress_spinner *>(nullptr)
                                     ->width(40)
                                     .mode(TKUI_PROGRESS_INDETERMINATE)
                                     .stroke_width(3)
                                     .range(0, 200)
                                     .value(70)),
                        tactik::progress_spinner>::value,
              "Common, numeric and spinner setters preserve the circular progress type");
static_assert(
    same_type<decltype(static_cast<tactik::combo_box *>(nullptr)->height(32).add_item(L"")),
              tactik::combo_box>::value,
    "Common setters preserve combo-specific methods");
static_assert(same_type<decltype(static_cast<tactik::combo_box *>(nullptr)
                                     ->editable(true)
                                     .text_search_enabled(false)
                                     .text(L"Custom")),
                        tactik::combo_box>::value,
              "Editable ComboBox setters preserve the component type");
static_assert(same_type<decltype(static_cast<tactik::list_box *>(nullptr)
                                     ->height(100)
                                     .add_item(L"")
                                     .selection_mode(TKUI_LIST_VIEW_EXTENDED_SELECTION)
                                     .item_selected(0)),
                        tactik::list_box>::value,
              "ListBox common and selection setters preserve the component type");
static_assert(
    same_type<decltype(static_cast<tactik::list_view *>(nullptr)->fill().add_column(L"", 80)),
              tactik::list_view>::value,
    "Common setters preserve list-specific methods");
static_assert(same_type<decltype(static_cast<tactik::tree_view *>(nullptr)->enabled().expand_all()),
                        tactik::tree_view>::value,
              "Common setters preserve tree-specific methods");
static_assert(same_type<decltype(static_cast<tactik::tree_view *>(nullptr)
                                     ->width(200)
                                     .selection_mode(tactik::tree_view_selection_modes::multiple)
                                     .item_selected(0)
                                     .select_all()
                                     .clear_selection()),
                        tactik::tree_view>::value,
              "TreeView selection setters preserve the component type");
/* Editing captions preserves the tree type, and the field remains typed by the borrowed reference. */
static_assert(
    same_type<decltype(tactik::tree_view().editable(true).begin_edit(0).cancel_edit()),
              tactik::tree_view>::value &&
        same_type<decltype(tactik::tree_view().edit_control()), tactik::edit_line>::value &&
        noexcept(tactik::tree_view().commit_edit()),
    "TreeView label editing preserves typed fluent views without exceptions");
/* The deletion configuration preserves the exact list and tree types and does not throw away exceptions. */
static_assert(same_type<decltype(tactik::list_box().selection_after_remove(
                            tactik::selection_after_remove_modes::clear)),
                        tactik::list_box>::value &&
                  same_type<decltype(tactik::list_view().selection_after_remove(
                                tactik::selection_after_remove_modes::next)),
                            tactik::list_view>::value &&
                  same_type<decltype(tactik::tree_view().selection_after_remove(
                                tactik::selection_after_remove_modes::component_default)),
                            tactik::tree_view>::value &&
                  same_type<decltype(tactik::widget().selection_after_remove(
                                tactik::selection_after_remove_modes::clear)),
                            tactik::widget>::value &&
                  same_type<decltype(tactik::list_box().selection_after_remove()),
                            tactik::selection_after_remove>::value &&
                  same_type<decltype(tactik::list_view().selection_after_remove()),
                            tactik::selection_after_remove>::value &&
                  same_type<decltype(tactik::tree_view().selection_after_remove()),
                            tactik::selection_after_remove>::value &&
                  noexcept(tactik::list_box().selection_after_remove(
                      tactik::selection_after_remove_modes::clear)) &&
                  noexcept(tactik::list_view().selection_after_remove(
                      tactik::selection_after_remove_modes::next)) &&
                  noexcept(tactik::tree_view().selection_after_remove()),
              "Selection after removal preserves concrete component types without exceptions");
static_assert(same_type<decltype(static_cast<tactik::calendar *>(nullptr)
                                     ->width(280)
                                     .text_align(TKUI_TEXT_CENTER)
                                     .date(tactik::date{ 2024, 2, 29 })
                                     .view(tactik::calendar_views::months)
                                     .first_day_of_week(0)
                                     .today_visible(false)
                                     .locale(L"en-US")),
                        tactik::calendar>::value,
              "Common, date and view setters preserve the calendar component type");
static_assert(same_type<decltype(static_cast<tactik::button *>(nullptr)->visible().variant(
                            TKUI_BUTTON_SECONDARY)),
                        tactik::button>::value,
              "Common setters preserve button-specific methods");
/* Transform and Lookup check the component type and return the requested type. */
static_assert(same_type<decltype(static_cast<tactik::widget *>(nullptr)->as<tactik::edit_line>()),
                        tactik::edit_line>::value,
              "Checked conversion returns the requested component type");
static_assert(
    same_type<decltype(static_cast<tactik::application *>(nullptr)->find<tactik::button>(0)),
              tactik::button>::value,
    "Application lookup supports component types");
static_assert(same_type<decltype(static_cast<tactik::window *>(nullptr)->find<tactik::button>(0)),
                        tactik::button>::value,
              "Window lookup supports component types");
static_assert(
    same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->find<tactik::button>(0)),
              tactik::button>::value,
    "Container lookup supports component types");

/* The presence of a method gives the size char, the absence of a method gives the size long; the methods themselves are not called. */
static_assert(sizeof(supports_range<tactik::slider>(0)) == sizeof(char) &&
                  sizeof(supports_range<tactik::progress_bar>(0)) == sizeof(char) &&
                  sizeof(supports_range<tactik::progress_spinner>(0)) == sizeof(char) &&
                  sizeof(supports_range<tactik::label>(0)) == sizeof(long),
              "Only numeric components expose range setters");
static_assert(sizeof(supports_checked<tactik::checkbox>(0)) == sizeof(char) &&
                  sizeof(supports_checked<tactik::radio_button>(0)) == sizeof(char) &&
                  sizeof(supports_checked<tactik::toggle_switch>(0)) == sizeof(char) &&
                  sizeof(supports_checked<tactik::button>(0)) == sizeof(long),
              "Check state belongs to checkable components");
static_assert(sizeof(supports_placeholder<tactik::edit_line>(0)) == sizeof(char) &&
                  sizeof(supports_placeholder<tactik::combo_box>(0)) == sizeof(char) &&
                  sizeof(supports_placeholder<tactik::label>(0)) == sizeof(long),
              "Only input components expose placeholder setters");
static_assert(sizeof(supports_columns<tactik::list_view>(0)) == sizeof(char) &&
                  sizeof(supports_columns<tactik::list_box>(0)) == sizeof(long) &&
                  sizeof(supports_columns<tactik::combo_box>(0)) == sizeof(long) &&
                  sizeof(supports_columns<tactik::tree_view>(0)) == sizeof(long),
              "Table columns belong to ListView");
static_assert(sizeof(supports_expansion<tactik::tree_view>(0)) == sizeof(char) &&
                  sizeof(supports_expansion<tactik::list_view>(0)) == sizeof(long),
              "Node expansion belongs to TreeView");
static_assert(sizeof(supports_steps<tactik::slider>(0)) == sizeof(char) &&
                  sizeof(supports_steps<tactik::progress_bar>(0)) == sizeof(long),
              "Numeric progress components do not expose input steps");
static_assert(sizeof(supports_playback<tactik::gif_animation>(0)) == sizeof(char) &&
                  sizeof(supports_playback<tactik::picture_box>(0)) == sizeof(long),
              "Playback belongs to GIF animations");
static_assert(sizeof(supports_image_loading<tactik::picture_box>(0)) == sizeof(char) &&
                  sizeof(supports_image_loading<tactik::gif_animation>(0)) == sizeof(char) &&
                  sizeof(supports_image_loading<tactik::label>(0)) == sizeof(long),
              "Image loading belongs to image components");
static_assert(sizeof(supports_children<tactik::column_layout>(0)) == sizeof(char) &&
                  sizeof(supports_children<tactik::row_layout>(0)) == sizeof(char) &&
                  sizeof(supports_children<tactik::button>(0)) == sizeof(long) &&
                  sizeof(supports_children<tactik::spacer>(0)) == sizeof(long),
              "Typed leaf components do not expose child factories");
/* Focus is available to input and caption components with explicitly allowed text highlighting. */
static_assert(sizeof(supports_focus<tactik::button>(0)) == sizeof(char) &&
                  sizeof(supports_focus<tactik::toggle_switch>(0)) == sizeof(char) &&
                  sizeof(supports_focus<tactik::edit_line>(0)) == sizeof(char) &&
                  sizeof(supports_focus<tactik::slider>(0)) == sizeof(char) &&
                  sizeof(supports_focus<tactik::label>(0)) == sizeof(char) &&
                  sizeof(supports_focus<tactik::badge>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::progress_bar>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::progress_spinner>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::picture_box>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::gif_animation>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::spacer>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::column_layout>(0)) == sizeof(long) &&
                  sizeof(supports_focus<tactik::row_layout>(0)) == sizeof(long),
              "Keyboard focus belongs to interactive components");
static_assert(sizeof(supports_focus_policy<tactik::button>(0)) == sizeof(char) &&
                  sizeof(supports_focus_policy<tactik::toggle_switch>(0)) == sizeof(char) &&
                  sizeof(supports_focus_policy<tactik::edit_line>(0)) == sizeof(char) &&
                  sizeof(supports_focus_policy<tactik::badge>(0)) == sizeof(long) &&
                  sizeof(supports_focus_policy<tactik::progress_spinner>(0)) == sizeof(long) &&
                  sizeof(supports_focus_policy<tactik::progress_bar>(0)) == sizeof(long),
              "Noninteractive components do not expose focus policies");

/**
 * @brief Completes public type checking; all conditions are checked by the compiler without display.
 * @return Always 0; an incompatible C++ API surface results in a build error.
 */
int main()
{
    return 0;
}
