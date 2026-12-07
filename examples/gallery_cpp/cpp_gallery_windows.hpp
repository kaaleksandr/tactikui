/** @file cpp_gallery_windows.hpp @brief Object gallery windows, dialogs and multimedia. */
#ifndef TACTIK_CPP_GALLERY_WINDOWS_HPP
#define TACTIK_CPP_GALLERY_WINDOWS_HPP
#include "cpp_gallery_workspace.hpp"
#include <utility>

namespace gallery
{
/** @brief The state of the tabs before all window handlers are destroyed. */
struct window_pages
{
    tactik::edit_line picture_path, gif_path, modal_edit, modeless_edit;
    unsigned releases = 0;

    /** @brief After the transfer, only the valid copy shall mark the release of the registration. */
    class registration
    {
        unsigned *releases_;

    public:
        /**
         * @brief Starts monitoring the shutdown lifetime.
         * @param releases The counter of the gallery owner, existing longer than registration.
         * @return Returns nothing. The counter will change when destroyed.
         */
        explicit registration(unsigned &releases) noexcept
            : releases_(&releases)
        {
        }

        /**
         * @brief Transfers the responsibility to count the release to the displaced processor.
         * @param previous The old instance that stops changing the counter.
         * @return No return value.
         */
        registration(registration &&previous) noexcept
            : releases_(std::exchange(previous.releases_, nullptr))
        {
        }

        /**
         * @brief Marks the one-time destruction of the installed handler.
         * @return Returns nothing. The moved instance does not change the counter.
         */
        ~registration() noexcept
        {
            if (releases_)
            {
                ++*releases_;
            }
        }
    };

    /**
     * @brief Updates the ownership and call metrics of the handler.
     * @param ui Borrowed scene with created event string.
     * @return Returns nothing. Remembers errors in updating the text.
     */
    void counters(workspace &ui) const noexcept
    {
        wchar_t message[128]{};
        std::swprintf(message,
                      128,
                      L"Installed: %d    Invoked: %d    Released: %u",
                      ui.installs,
                      ui.clicks,
                      releases);
        ui.check(ui.events.text(message));
    }

    /**
     * @brief Sets the moving processor that considers the release of its registration.
     * @param ui Borrowed scene for the life of the button.
     * @param target A borrowed button that owns the installed handler.
     * @param replace true to replace the handler on its next call.
     * @return Returns nothing. Successful registration increases the counter.
     */
    void install(workspace &ui, tactik::button target, bool replace = false) noexcept
    {
        const auto handler = target.on(
            /**
             * @brief Counts the call and, if necessary, replaces its own registration.
             * @param event Borrowed event valid for the duration of the call.
             * @return No return value.
             */
            [this, &ui, target, replace, lifetime = registration(releases)](
                tactik::event &event) noexcept
            {
                if (event.type() == TKUI_CLICK)
                {
                    (void)lifetime;
                    ++ui.clicks;
                    if (replace)
                    {
                        install(ui, target);
                    }
                    counters(ui);
                }
            });
        ui.check(handler);
        if (handler.status() == TKUI_OK)
        {
            ++ui.installs;
        }
        counters(ui);
    }

    /**
     * @brief Creates a separate window or re-displays an existing one.
     * @param ui Borrowed scene that owns the window and the undo state.
     * @param with_handler true for the additional window whose button owns the handler.
     * @return Returns nothing. Creation errors are retained in the scene.
     */
    void open_companion(workspace &ui, bool with_handler) noexcept
    {
        auto &slot = with_handler ? ui.child : ui.companion;
        if (!slot)
        {
            slot = ui.app.create_window(with_handler ? L"Owned handler" : L"Companion", 440, 180);
            ui.check(slot.status());
            if (!slot)
            {
                return;
            }
            auto root = slot.root().padding(16).gap(10);
            if (with_handler)
            {
                ui.check(root.label(L"Closing this window releases its button handler."));
                install(ui, root.button(L"Run owned window handler"));
            }
            else
            {
                ui.check(root.label(L"Manage this window from Events & windows."));
                ui.listen(slot.as_widget(),
                          TKUI_CLOSE,
                          /**
                           * @brief Allow or deny a request to close the companion window.
                           * @param event Borrowed event valid for the duration of the call.
                           * @return No return value.
                           */
                          [&ui](tactik::event &event) noexcept
                          {
                              if (ui.window)
                              {
                                  const bool cancel = ui.veto.is_checked();
                                  event.cancel(cancel);
                                  ui.check(ui.events.text(cancel ? L"Close request cancelled."
                                                                 : L"Close request accepted."));
                              }
                          });
            }
        }
        slot.show();
    }

    /**
     * @brief Closes all additional windows before exiting the main loop.
     * @param ui The window owner that is available until the main shutdown event is completed.
     * @return Returns nothing. Recall is safe.
     */
    void close_auxiliary(workspace &ui) noexcept
    {
        ui.modeless.destroy();
        ui.modal.destroy();
        ui.child.destroy();
        ui.companion.destroy();
    }

    /**
     * @brief Creates theme builders, window commands, and examples of handler ownership.
     * @param page Borrowed tab container.
     * @param ui A stage state that lives until all handlers are complete.
     * @return true on successful construction.
     */
    bool build_events(tactik::widget page, workspace &ui) noexcept
    {
        ui.heading(page, L"Theme builders");
        ui.preview = ui.app.theme();
        ui.sample_theme = page.label(L"Built theme preview: Aa 0123").fill_width().height(36);
        ui.actions(page,
                   { L"Light", L"Dark", L"System", L"High contrast" },
                   /**
                    * @brief Shows a sample of the selected theme builder.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [&ui](int index) noexcept
                   {
                       switch (index)
                       {
                           case 0:
                               ui.preview = tactik::light_theme();
                               break;
                           case 1:
                               ui.preview = tactik::dark_theme();
                               break;
                           case 2:
                               ui.preview = tactik::system_theme();
                               break;
                           case 3:
                               ui.preview = tactik::high_contrast_theme();
                               break;
                       }
                       tactik::style style{};
                       style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT;
                       style.background = ui.preview.surface;
                       style.text = ui.preview.text;
                       ui.check(ui.sample_theme.style(style));
                   });
        ui.actions(page,
                   { L"Apply built theme", L"Apply custom theme", L"Restore preset" },
                   /**
                    * @brief Apply the selected sample or return a saved preset.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [&ui](int index) noexcept
                   {
                       if (index == 2)
                       {
                           ui.apply_preset(ui.preset, ui.mode);
                           return;
                       }
                       auto theme = ui.preview;
                       if (index == 1)
                       {
                           theme.accent = 0x6844ad;
                           theme.accent_text = 0xffffff;
                           theme.hover = 0x7754b7;
                           theme.pressed = 0x55338f;
                           theme.focus = theme.accent;
                           theme.radius = 8;
                       }
                       const auto applied = ui.app.theme(theme);
                       ui.check(applied);
                       if (applied == TKUI_OK)
                       {
                           ui.custom_theme = true;
                           ui.refresh_theme();
                       }
                   });
        ui.heading(page, L"Companion window");
        ui.veto = page.checkbox(L"Cancel companion close requests");
        ui.events = page.label(L"Create a companion or install a handler.").fill_width();
        ui.actions(page,
                   { L"Create", L"Show", L"Hide", L"Request close", L"Destroy" },
                   /**
                    * @brief Controls the lifetime of a single window.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [this, &ui](int index) noexcept
                   {
                       if (index == 0)
                       {
                           open_companion(ui, false);
                       }
                       else if (!ui.companion)
                       {
                           ui.check(ui.events.text(L"Create a companion first."));
                       }
                       else if (index == 3)
                       {
                           ui.companion.close();
                       }
                       else if (index == 4)
                       {
                           ui.companion.destroy();
                       }
                       else
                       {
                           ui.check(ui.companion.visible(index == 1).status());
                       }
                   });
        ui.actions(page,
                   { L"Resizable", L"Topmost", L"Title buttons", L"540 × 240", L"Size limits" },
                   /**
                    * @brief Changes flags, client area size, or window limits.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [&ui](int index) noexcept
                   {
                       auto &window = ui.companion;
                       if (!window)
                       {
                           ui.check(ui.events.text(L"Create a companion first."));
                           return;
                       }
                       if (index < 3)
                       {
                           const unsigned flags[] = { TKUI_WINDOW_RESIZABLE,
                                                      TKUI_WINDOW_TOPMOST,
                                                      TKUI_WINDOW_MINIMIZE_BUTTON |
                                                          TKUI_WINDOW_MAXIMIZE_BUTTON };
                           window.flags(window.flags() ^ flags[index]);
                       }
                       else if (index == 3)
                       {
                           window.client_size(540, 240);
                       }
                       else
                       {
                           int x, y, max_x, max_y;
                           ui.check(window.get_size_limits(x, y, max_x, max_y));
                           if (x != 0)
                           {
                               window.size_limits(0, 0, 0, 0);
                           }
                           else
                           {
                               window.size_limits(400, 180, 700, 400);
                           }
                       }
                       ui.check(window.status());
                   });
        ui.heading(page, L"Owned event handlers");
        ui.target = page.button(L"Run owned handler");
        install(ui, ui.target);
        ui.actions(page,
                   { L"Install / replace", L"Remove", L"Self replace", L"Read counters" },
                   /**
                    * @brief Shows the installation, removal and replacement of the active circuit.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [this, &ui](int index) noexcept
                   {
                       if (index == 1)
                       {
                           ui.check(ui.target.off());
                       }
                       else if (index != 3)
                       {
                           install(ui, ui.target, index == 2);
                       }
                       counters(ui);
                   });
        ui.actions(page,
                   { L"Create owned window", L"Destroy owned window", L"Quit" },
                   /**
                    * @brief Demonstrates the destruction of the context and the exit of the application loop.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [this, &ui](int index) noexcept
                   {
                       if (index == 0)
                       {
                           open_companion(ui, true);
                       }
                       else if (index == 1)
                       {
                           ui.child.destroy();
                           counters(ui);
                       }
                       else
                       {
                           ui.app.quit();
                       }
                   });
        ui.check(ui.veto);
        ui.check(ui.sample_theme);
        return ui.result == TKUI_OK;
    }

    /**
     * @brief Creates the contents of a modal or independent dialog on first display.
     * @param ui A borrowed scene, possessing both dialogues.
     * @param modal true for a reusable modal dialog.
     * @return Link to the owner slot, if it is empty when created.
     */
    tactik::window &dialog(workspace &ui, bool modal) noexcept
    {
        auto &slot = modal ? ui.modal : ui.modeless;
        if (slot)
        {
            return slot;
        }
        slot =
            ui.app.create_dialog(ui.window, modal ? L"Modal dialog" : L"Modeless dialog", 520, 230);
        ui.check(slot.status());
        if (!slot)
        {
            return slot;
        }
        auto root = slot.root().padding(16).gap(10);
        ui.check(root.label(L"Name"));
        auto &edit = modal ? modal_edit : modeless_edit;
        edit = root.edit_line(L"Alpha-1").max_length(96).fill_width();
        auto row = root.row_layout().gap(8);
        auto accept = row.button(L"OK").dialog_result(TKUI_DIALOG_OK);
        auto cancel = row.button(L"Cancel").dialog_result(TKUI_DIALOG_CANCEL);
        ui.check(slot.accept_button(accept).cancel_button(cancel).status());
        ui.check(edit);
        ui.check(row);
        ui.check(accept);
        ui.check(cancel);
        ui.listen(slot.as_widget(),
                  modal ? TKUI_DIALOG_FINISHED : TKUI_CLOSE,
                  /**
                   * @brief Displays the solution and the entered name when the dialog is closed.
                   * @param event Borrowed event valid for the duration of the call.
                   * @return No return value.
                   */
                  [&ui, edit, modal](tactik::event &event) noexcept
                  {
                      if (!ui.window)
                      {
                          return;
                      }
                      // With the program close(), the owner of modeless has already passed the window to the handler.
                      auto decision = TKUI_DIALOG_CANCEL;
                      if (modal)
                      {
                          decision = event.dialog_result();
                      }
                      else if (ui.modeless)
                      {
                          decision = ui.modeless.dialog_result();
                      }
                      if (decision == TKUI_DIALOG_OK)
                      {
                          auto name = edit.text();
                          if (name)
                          {
                              ui.check(ui.dialog_status.text(name.c_str()));
                          }
                      }
                      else
                      {
                          ui.check(ui.dialog_status.text(L"Dialog cancelled."));
                      }
                  });
        return slot;
    }

    /**
     * @brief Creates standard, theme and custom application dialogs.
     * @param page Borrowed tab container.
     * @param ui The state of the scene, including the window owner and the saved result.
     * @return true if all tab items are created.
     */
    bool build_dialogs(tactik::widget page, workspace &ui) noexcept
    {
        ui.dialog_status = page.label(L"Choose a dialog.").fill_width();
        ui.heading(page, L"Content dialogs");
        ui.actions(page,
                   { L"One action", L"Two actions", L"Three actions", L"No title" },
                   /**
                    * @brief Offers one to three actions with safe closure.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [&ui](int index) noexcept
                   {
                       tactik::content_dialog_options options{};
                       options.title = index == 3 ? nullptr : L"Project changes";
                       options.content = index == 0 ? L"All changes are saved."
                                                    : L"Save changes to this project?";
                       options.close_button_text = index == 0 ? L"OK" : L"Cancel";
                       options.primary_button_text = index ? L"Save" : nullptr;
                       options.secondary_button_text = index == 2 ? L"Discard" : nullptr;
                       options.default_button = index ? TKUI_CONTENT_DIALOG_BUTTON_PRIMARY
                                                      : TKUI_CONTENT_DIALOG_BUTTON_CLOSE;
                       auto result = ui.window.content_dialog(options);
                       if (ui.window)
                       {
                           ui.check(ui.dialog_status.text(
                               result == TKUI_CONTENT_DIALOG_PRIMARY     ? L"Saved"
                               : result == TKUI_CONTENT_DIALOG_SECONDARY ? L"Discarded"
                                                                         : L"Closed"));
                       }
                   });
        ui.heading(page, L"Custom dialog windows");
        ui.actions(page,
                   { L"Show modal",
                     L"Show async modal",
                     L"Reset modal",
                     L"Show modeless",
                     L"Close modeless" },
                   /**
                    * @brief Selects a display mode or closes an existing dialog.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [this, &ui](int index) noexcept
                   {
                       if (index == 2)
                       {
                           ui.modal.destroy();
                           return;
                       }
                       if (index == 4)
                       {
                           ui.modeless.close();
                           return;
                       }
                       auto &slot = dialog(ui, index < 2);
                       if (!slot)
                       {
                           return;
                       }
                       if (index == 1)
                       {
                           ui.check(slot.show_dialog_async(ui.window).status());
                       }
                       else if (index == 3)
                       {
                           slot.show(ui.window);
                       }
                       else
                       {
                           auto result = slot.show_dialog(ui.window);
                           if (ui.window && slot)
                           {
                               auto text = modal_edit.text();
                               ui.check(ui.dialog_status.text(result == TKUI_DIALOG_OK && text
                                                                  ? text.c_str()
                                                                  : L"Dialog cancelled."));
                           }
                       }
                   });
        ui.heading(page, L"Standard messages");
        ui.actions(page,
                   { L"Information",
                     L"OK / Cancel",
                     L"Yes / No",
                     L"Yes / No / Cancel",
                     L"Retry / Cancel",
                     L"Abort / Retry / Ignore" },
                   /**
                    * @brief Displays a message with the selected buttons and icon.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [&ui](int index) noexcept
                   {
                       const tactik::message_box_buttons buttons[] = {
                           TKUI_MESSAGE_OK,           TKUI_MESSAGE_OK_CANCEL,
                           TKUI_MESSAGE_YES_NO,       TKUI_MESSAGE_YES_NO_CANCEL,
                           TKUI_MESSAGE_RETRY_CANCEL, TKUI_MESSAGE_ABORT_RETRY_IGNORE
                       };
                       const tactik::message_box_icon icons[] = {
                           TKUI_MESSAGE_ICON_INFORMATION, TKUI_MESSAGE_ICON_INFORMATION,
                           TKUI_MESSAGE_ICON_QUESTION,    TKUI_MESSAGE_ICON_WARNING,
                           TKUI_MESSAGE_ICON_WARNING,     TKUI_MESSAGE_ICON_ERROR
                       };
                       const auto result = ui.window.message_box(L"Standard message",
                                                                 L"Choose a response.",
                                                                 buttons[index],
                                                                 icons[index]);
                       if (ui.window)
                       {
                           const wchar_t *names[] = { L"No result", L"OK",     L"Cancel", L"Abort",
                                                      L"Retry",     L"Ignore", L"Yes",    L"No" };
                           ui.check(ui.dialog_status.text(names[static_cast<unsigned>(result)]));
                       }
                   });
        ui.heading(page, L"Files, folders and color");
        ui.color.solid.color = ui.app.theme().accent;
        ui.color.opacity = 100;
        ui.color.edit_gradient = 1;
        ui.color.angle = 90;
        ui.color.stop_count = 3;
        ui.color.stops[0] = { 0x08d8d2, 100, 0 };
        ui.color.stops[1] = { 0x0078ff, 100, 35 };
        ui.color.stops[2] = { 0x8739f7, 100, 100 };
        ui.actions(
            page,
            { L"Open file",
              L"Open multiple",
              L"Save destination",
              L"Choose folder",
              L"Choose color" },
            /**
             * @brief Saves the confirmed color or selected paths in the RAII result.
             * @param index The command number in the button row, starting from zero.
             * @return No return value.
             */
            [&ui](int index) noexcept
            {
                if (index == 4)
                {
                    const auto result = ui.window.color_editor(ui.color);
                    if (ui.window && result == TKUI_DIALOG_OK)
                    {
                        wchar_t text[64]{};
                        if (ui.color.edit_gradient)
                        {
                            std::swprintf(text, 64, L"Gradient with %d stops", ui.color.stop_count);
                        }
                        else
                        {
                            std::swprintf(text,
                                          64,
                                          L"Color #%06X at %d%% opacity",
                                          static_cast<unsigned>(ui.color.solid.color),
                                          ui.color.opacity);
                        }
                        ui.check(ui.dialog_status.text(text));
                    }
                    return;
                }
                const tactik::file_dialog_filter filters[] = { { L"Text files", L"*.txt;*.md" },
                                                               { L"All files", L"*.*" } };
                tactik::file_dialog_options options{};
                options.mode = index == 3   ? TKUI_FILE_DIALOG_FOLDER
                               : index == 2 ? TKUI_FILE_DIALOG_SAVE
                                            : TKUI_FILE_DIALOG_OPEN;
                if (index != 3)
                {
                    options.filters = filters;
                    options.filter_count = 2;
                    options.flags = index == 1 ? TKUI_FILE_DIALOG_MULTI_SELECT : 0;
                    options.default_extension = index == 2 ? L"txt" : nullptr;
                }
                const auto result = ui.window.file_dialog(options, ui.selection);
                if (ui.window && result == TKUI_DIALOG_OK && ui.selection.path_count())
                {
                    ui.check(ui.dialog_status.text(ui.selection.path()));
                }
                else if (ui.window)
                {
                    ui.check(ui.dialog_status.text(result == TKUI_DIALOG_CANCEL
                                                       ? L"File selection cancelled."
                                                       : L"File dialog failed."));
                }
            });
        ui.check(ui.dialog_status);
        return ui.result == TKUI_OK;
    }

    /**
     * @brief Loads the path specified in the appropriate field and saves the old image on failure.
     * @param ui A scene with a pair of media components created.
     * @param gif true for animation, false for static image.
     * @return The code to load a file or retrieve its path.
     */
    tactik::status load_file(workspace &ui, bool gif) noexcept
    {
        const auto text = (gif ? gif_path : picture_path).text();
        if (!text)
        {
            return text.status();
        }
        // The copy of the link separates the error of the previous attempt from the result of the new upload.
        auto image = ui.picture;
        auto animation = ui.animation;
        return gif ? animation.load_file(text.c_str()).status()
                   : image.load_file(text.c_str()).status();
    }

    /**
     * @brief Displays the image size and playback status after the action.
     * @param ui A stage with media components.
     * @param result The result of the last loading or management operation.
     * @return Nothing returned. User path errors are displayed in the interface.
     */
    void media_state(workspace &ui, tactik::status result = TKUI_OK) noexcept
    {
        int width = 0, height = 0, gif_width = 0, gif_height = 0;
        ui.check(ui.picture.image_size(width, height));
        ui.check(ui.animation.image_size(gif_width, gif_height));
        const wchar_t *playback[] = { L"Stopped", L"Playing", L"Paused" };
        wchar_t text[192]{};
        std::swprintf(text,
                      192,
                      L"Image: %d × %d   GIF: %d × %d   Frame: %d / %d\n"
                      L"%ls   Running: %ls   Speed: %d%%   Result: %d",
                      width,
                      height,
                      gif_width,
                      gif_height,
                      ui.animation.frame_index() + 1,
                      ui.animation.frame_count(),
                      playback[ui.animation.requested_playback_state()],
                      ui.animation.is_playing() ? L"yes" : L"no",
                      ui.animation.speed(),
                      static_cast<int>(result));
        ui.check(ui.media_status.text(text));
    }

    /**
     * @brief Creates image viewer, Unicode path loading, and GIF handling.
     * @param page Borrowed tab container.
     * @param ui The state of the scene with image and animation components.
     * @return true if successfully reading built-in samples and creating commands.
     */
    bool build_pictures(tactik::widget page, workspace &ui) noexcept
    {
        ui.heading(page, L"PictureBox");
        picture_path =
            page.create_utf8<tactik::edit_line>(TACTIK_DEMO_ASSET_DIRECTORY "/picture_sample.bmp")
                .fill_width();
        ui.picture = page.picture_box()
                         .fill_width()
                         .height(150)
                         .size_mode(TKUI_PICTURE_ZOOM)
                         .load_memory(demo_picture_bytes, demo_picture_size);
        ui.media_status = page.label(L"").fill_width().height(52);
        ui.actions(
            page,
            { L"Load memory", L"Load file", L"Browse", L"Clear" },
            /**
             * @brief Loads a static image from memory or file or clears the field.
             * @param index The command number in the button row, starting from zero.
             * @return No return value.
             */
            [this, &ui](int index) noexcept
            {
                auto image = ui.picture;
                tactik::status result = TKUI_OK;
                if (index == 2)
                {
                    const tactik::file_dialog_filter filter{ L"Images",
                                                             L"*.bmp;*.png;*.gif;*.jpg;*.jpeg" };
                    tactik::file_dialog_options options{};
                    options.filters = &filter;
                    options.filter_count = 1;
                    tactik::file_selection chosen;
                    const auto decision = ui.window.file_dialog(options, chosen);
                    if (!ui.window || decision != TKUI_DIALOG_OK || !chosen.path_count())
                    {
                        return;
                    }
                    ui.check(picture_path.text(chosen.path()));
                }
                if (index == 1 || index == 2)
                {
                    result = load_file(ui, false);
                }
                else if (index == 0)
                {
                    result = image.load_memory(demo_picture_bytes, demo_picture_size).status();
                }
                else
                {
                    result = image.clear_image().status();
                }
                media_state(ui, result);
            });
        auto row = page.row_layout().fill_width().height(36).gap(8);
        auto mode = row.combo_box().fill_width();
        for (auto name : { L"Normal", L"Stretch", L"Auto size", L"Center", L"Zoom", L"Fill" })
        {
            mode.add_item(name);
        }
        mode.current_index(TKUI_PICTURE_ZOOM);
        ui.listen(mode,
                  TKUI_CHANGE,
                  /**
                   * @brief Sets the scaling mode of the static image.
                   * @param event Borrowed event valid for the duration of the call.
                   * @return No return value.
                   */
                  [&ui](tactik::event &event) noexcept
                  {
                      ui.check(ui.picture.size_mode(
                          static_cast<tactik::picture_size_mode>(event.value())));
                  });
        ui.listen(row.checkbox(L"Enabled picture").checked(),
                  TKUI_CHANGE,
                  /**
                   * @brief Toggles the image availability.
                   * @param event Borrowed event valid for the duration of the call.
                   * @return No return value.
                   */
                  [&ui](tactik::event &event) noexcept
                  {
                      ui.check(ui.picture.enabled(event.value() != 0));
                  });
        ui.listen(row.checkbox(L"Padding / border"),
                  TKUI_CHANGE,
                  /**
                   * @brief Displays clear indentations and a frame of the image area.
                   * @param event Borrowed event valid for the duration of the call.
                   * @return No return value.
                   */
                  [&ui](tactik::event &event) noexcept
                  {
                      tactik::style style{};
                      if (event.value())
                      {
                          style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_BORDER;
                          style.padding = 12;
                          style.border = ui.app.theme().border;
                      }
                      ui.check(ui.picture.style(style));
                  });
        ui.heading(page, L"GIF animation");
        gif_path = page.create_utf8<tactik::edit_line>(TACTIK_DEMO_ASSET_DIRECTORY "/orbit.gif")
                       .fill_width();
        ui.animation = page.gif_animation()
                           .fill_width()
                           .height(160)
                           .size_mode(TKUI_PICTURE_ZOOM)
                           .load_memory(demo_animation_bytes, demo_animation_size);
        ui.actions(
            page,
            { L"Load GIF memory", L"Load GIF file", L"Clear GIF" },
            /**
             * @brief Replaces or releases a staff source.
             * @param index The command number in the button row, starting from zero.
             * @return No return value.
             */
            [this, &ui](int index) noexcept
            {
                auto image = ui.animation;
                const auto result =
                    index == 1 ? load_file(ui, true)
                    : index == 0
                        ? image.load_memory(demo_animation_bytes, demo_animation_size).status()
                        : image.clear_image().status();
                media_state(ui, result);
            });
        ui.actions(page,
                   { L"Play",
                     L"Pause",
                     L"Stop",
                     L"Next frame",
                     L"Cycle speed",
                     L"Fill / fit",
                     L"Read state" },
                   /**
                    * @brief Controls frame, speed, display mode and playback status.
                    * @param index The command number in the button row, starting from zero.
                    * @return No return value.
                    */
                   [this, &ui](int index) noexcept
                   {
                       auto gif = ui.animation;
                       switch (index)
                       {
                           case 0:
                               gif.play();
                               break;
                           case 1:
                               gif.pause();
                               break;
                           case 2:
                               gif.stop();
                               break;
                           case 3:
                               if (gif.frame_count() > 0)
                               {
                                   gif.frame_index((gif.frame_index() + 1) % gif.frame_count());
                               }
                               break;
                           case 4:
                               gif.speed(gif.speed() >= 200 ? 50 : gif.speed() * 2);
                               break;
                           case 5:
                               gif.size_mode(gif.size_mode() == TKUI_PICTURE_FILL
                                                 ? TKUI_PICTURE_ZOOM
                                                 : TKUI_PICTURE_FILL);
                               break;
                       }
                       media_state(ui, gif.status());
                   });
        row = page.row_layout().gap(8);
        ui.listen(row.checkbox(L"Enabled GIF").checked(),
                  TKUI_CHANGE,
                  /**
                   * @brief Toggles the availability of the GIF area.
                   * @param event Borrowed event valid for the duration of the call.
                   * @return No return value.
                   */
                  [&ui](tactik::event &event) noexcept
                  {
                      ui.check(ui.animation.enabled(event.value() != 0));
                  });
        ui.listen(row.checkbox(L"Visible GIF").checked(),
                  TKUI_CHANGE,
                  /**
                   * @brief Stops showing the hidden animation via the visibility property.
                   * @param event Borrowed event valid for the duration of the call.
                   * @return No return value.
                   */
                  [&ui](tactik::event &event) noexcept
                  {
                      ui.check(ui.animation.visible(event.value() != 0));
                  });
        ui.check(picture_path);
        ui.check(gif_path);
        ui.check(ui.picture);
        ui.check(ui.animation);
        media_state(ui);
        return ui.result == TKUI_OK;
    }

    /**
     * @brief Tests sample loading on user paths and actual shutdown unloading.
     * @param ui Fully built stage with main window.
     * @return true if size and number of frames match and closing sequence is correct.
     */
    bool smoke(workspace &ui) noexcept
    {
        const int frames = ui.animation.frame_count();
        int width = 0, height = 0;
        int memory_width = 0, memory_height = 0, file_width = 0, file_height = 0;
        ui.check(ui.animation.image_size(memory_width, memory_height));
        ui.check(load_file(ui, false));
        ui.check(load_file(ui, true));
        ui.check(ui.picture.image_size(width, height));
        ui.check(ui.animation.image_size(file_width, file_height));
        if (width != 96 || height != 64 || frames < 2 || ui.animation.frame_count() != frames ||
            memory_width <= 0 || memory_height <= 0 || file_width != memory_width ||
            file_height != memory_height)
        {
            ui.check(TKUI_ERROR_FORMAT);
        }
        open_companion(ui, false);
        if (!ui.companion)
        {
            return false;
        }
        const bool previous = ui.veto.is_checked();
        ui.check(ui.veto.checked());
        ui.companion.close();
        if (!ui.companion)
        {
            ui.check(TKUI_ERROR_PLATFORM);
        }
        ui.check(ui.veto.checked(false));
        ui.companion.close();
        if (ui.companion)
        {
            ui.check(TKUI_ERROR_PLATFORM);
            ui.companion.destroy();
        }
        ui.companion.close();
        ui.check(ui.veto.checked(previous));
        return ui.result == TKUI_OK;
    }
};
}
#endif
