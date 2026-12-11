/** @file cpp_gallery_sprite_theme.hpp @brief C++14 gallery page for sprite themes. */
#ifndef TACTIK_CPP_GALLERY_SPRITE_THEME_HPP
#define TACTIK_CPP_GALLERY_SPRITE_THEME_HPP

#include "cpp_gallery_workspace.hpp"
#include "../shared/demo_sprite_theme.h"

namespace gallery
{
/** @brief Component skins available in the sprite gallery. */
enum class sprite_skin
{
    default_theme,
    sample,
    classic
};

/** @brief Keeps borrowed handles to the controls that demonstrate the sprite theme. */
struct sprite_theme_page
{
    tactik::combo_box selector;
    tactik::picture_box atlas;
    std::array<tactik::widget, 3> buttons;
    sprite_skin skin = sprite_skin::default_theme;
    bool dark = false;

    /**
     * @brief Applies the selected skin and sizes its atlas preview.
     * @param ui Borrowed gallery workspace, which records any errors.
     * @param next_skin Component skin to apply.
     * @return No return value.
     */
    void apply(workspace &ui, sprite_skin next_skin) noexcept
    {
        const auto palette = ui.app.theme();
        const bool classic = next_skin == sprite_skin::classic;
        const bool next_dark = classic && tactik::color_contrast(palette.background, 0xFFFFFF) >
                                              tactik::color_contrast(palette.background, 0);
        if (next_skin == skin && next_dark == dark)
        {
            return;
        }
        const auto theme =
            classic ? tactik::classic_sprite_theme(next_dark) : tactik::sample_sprite_theme();
        const auto status =
            ui.app.sprite_theme(next_skin == sprite_skin::default_theme ? nullptr : &theme);
        ui.check(status);
        if (status != TKUI_OK)
        {
            ui.check(selector.current_index(static_cast<int>(skin)));
            return;
        }
        if (classic != (skin == sprite_skin::classic) || next_dark != dark)
        {
            ui.check(atlas.load_memory(theme.atlas, theme.atlas_size));
            ui.check(atlas.size_mode(classic ? TKUI_PICTURE_ZOOM : TKUI_PICTURE_CENTER));
        }
        skin = next_skin;
        dark = next_dark;
        const bool sample = skin == sprite_skin::sample;
        ui.check(buttons[0].style(demo_sprite_caption_style(sample, 2)));
        ui.check(buttons[1].style(demo_sprite_caption_style(sample, 6)));
        ui.check(buttons[2].style(demo_sprite_caption_style(sample, 6)));
        if (ui.classic_sprite_skin != classic)
        {
            ui.classic_sprite_skin = classic;
            ui.refresh_theme();
        }
    }

    /**
     * @brief Builds a native-size sample atlas preview and controls for the selected skin.
     * @param page Borrowed scroll view that owns the created controls.
     * @param ui Borrowed gallery workspace, which records initialization errors.
     * @return No return value.
     */
    void build(tactik::widget page, workspace &ui) noexcept
    {
        auto row = page.row_layout().fill_width().height(36).gap(8);
        ui.check(row);
        ui.check(row.label(L"Component skin").width(116).fill_height());
        selector = row.combo_box()
                       .fill_width()
                       .fill_height()
                       .add_item(L"Default")
                       .add_item(L"Sample sprites")
                       .add_item(L"Classic sprites")
                       .current_index(static_cast<int>(sprite_skin::default_theme));
        ui.check(selector);
        ui.listen(selector,
                  TKUI_CHANGE,
                  /**
                   * @brief Applies the skin when the user changes the selection.
                   * @param event Borrowed event from the skin selector.
                   * @return No return value.
                   */
                  [this, &ui](tactik::event &event) noexcept
                  {
                      (void)event;
                      const int index = selector.current_index();
                      if (index >= static_cast<int>(sprite_skin::default_theme) &&
                          index <= static_cast<int>(sprite_skin::classic))
                      {
                          apply(ui, static_cast<sprite_skin>(index));
                      }
                  });

        ui.heading(page, L"Sprite atlas", 22);
        const auto sample_theme = tactik::sample_sprite_theme();
        atlas = page.picture_box()
                    .fill_width()
                    .height(96)
                    .size_mode(TKUI_PICTURE_CENTER)
                    .load_memory(sample_theme.atlas, sample_theme.atlas_size);
        ui.check(atlas);

        ui.heading(page, L"Components", 22);
        row = page.row_layout().fill_width().height(42).gap(8);
        ui.check(row);
        buttons[0] = row.repeat_button(L"Preview typography")
                         .width(176)
                         .height(24)
                         .style(demo_sprite_caption_style(0, 2));
        buttons[1] = row.repeat_button(L"Preview typography").fill_width().height(42);

        row = page.row_layout().fill_width().height(42).gap(8);
        ui.check(row);
        buttons[2] = row.toggle_button(L"Checked").width(176).height(36).checked();
        ui.check(row.repeat_button(L"Disabled").width(176).height(36).enabled(false));
        for (auto button : buttons)
        {
            ui.check(button);
        }

        row = page.row_layout().fill_width().height(58).gap(8);
        ui.check(row);
        ui.check(row.checkbox(L"Checked option").fill_width().fill_height().checked());
        ui.check(row.radio_button(L"Selected option").fill_width().fill_height().checked());
        ui.check(row.toggle_switch(L"Toggle switch").fill_width().fill_height().checked());

        row = page.row_layout().fill_width().height(34).gap(8);
        ui.check(row);
        ui.check(row.edit_line(L"Editable text").fill_width().height(34));
        ui.check(row.combo_box()
                     .fill_width()
                     .height(34)
                     .add_item(L"Standard")
                     .add_item(L"Compact")
                     .current_index(0));
        ui.check(row.number_box(42).width(96).height(34));

        ui.heading(page, L"Progress", 20);
        const auto slider = page.slider(62).fill_width().height(28);
        const auto progress = page.progress_bar(62).fill_width().height(18);
        ui.check(slider);
        ui.check(progress);
        ui.listen(slider,
                  TKUI_CHANGE,
                  /**
                   * @brief Copies the slider value into the skinned progress bar.
                   * @param event Borrowed event from the range slider.
                   * @return No return value.
                   */
                  [progress](tactik::event &event) noexcept
                  {
                      progress.value(event.value());
                  });
    }
};
}

#endif
