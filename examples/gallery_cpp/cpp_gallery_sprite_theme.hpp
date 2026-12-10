/** @file cpp_gallery_sprite_theme.hpp @brief C++14 gallery page for sprite themes. */
#ifndef TACTIK_CPP_GALLERY_SPRITE_THEME_HPP
#define TACTIK_CPP_GALLERY_SPRITE_THEME_HPP

#include "cpp_gallery_workspace.hpp"
#include "../shared/demo_sprite_theme.h"

namespace gallery
{
/** @brief Keeps borrowed handles to the controls that demonstrate the sprite theme. */
struct sprite_theme_page
{
    tactik::toggle_switch toggle;
    std::array<tactik::widget, 3> buttons;

    /**
     * @brief Applies the embedded atlas or restores the current code theme's component surfaces.
     * @param ui Borrowed gallery workspace, which records any errors.
     * @param enabled Whether to apply the atlas.
     * @return No return value.
     */
    void apply(workspace &ui, bool enabled) noexcept
    {
        const auto theme = demo_sprite_theme();
        const auto status = ui.app.sprite_theme(enabled ? &theme : nullptr);
        ui.check(status);
        if (status != TKUI_OK)
        {
            ui.check(toggle.checked(!enabled));
            return;
        }

        ui.check(toggle.checked(enabled));
        ui.check(buttons[0].style(demo_sprite_caption_style(enabled, 2)));
        ui.check(buttons[1].style(demo_sprite_caption_style(enabled, 6)));
        ui.check(buttons[2].style(demo_sprite_caption_style(enabled, 6)));
    }

    /**
     * @brief Builds the image atlas preview and a set of controls that use it.
     * @param page Borrowed scroll view that owns the created controls.
     * @param ui Borrowed gallery workspace, which records initialization errors.
     * @return No return value.
     */
    void build(tactik::widget page, workspace &ui) noexcept
    {
        toggle = page.toggle_switch(L"Use sprite theme").fill_width().height(58);
        ui.check(toggle);
        ui.listen(toggle,
                  TKUI_CHANGE,
                  /**
                   * @brief Applies the atlas when the user changes the theme switch.
                   * @param event Borrowed event from the sprite theme switch.
                   * @return No return value.
                   */
                  [this, &ui](tactik::event &event) noexcept
                  {
                      apply(ui, event.value() != 0);
                  });

        ui.heading(page, L"Sprite atlas", 22);
        ui.check(page.picture_box()
                     .fill_width()
                     .height(96)
                     .size_mode(TKUI_PICTURE_ZOOM)
                     .load_memory(demo_sprite_atlas_bytes, demo_sprite_atlas_size));
        ui.check(page.label(L"Normal / Hover / Pressed / Checked / Disabled / Track / Fill")
                     .fill_width()
                     .height(26));

        ui.heading(page, L"Components", 22);
        auto row = page.row_layout().fill_width().height(42).gap(8);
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
