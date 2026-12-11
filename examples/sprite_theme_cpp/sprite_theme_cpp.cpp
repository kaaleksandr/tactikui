/** @file sprite_theme_cpp.cpp @brief Preview a PNG atlas and sprite region map in C++14. */
#define SDL_MAIN_HANDLED
#include "tactik/tui.hpp"
#include <SDL3/SDL_main.h>
#include <cstdio>

/**
 * @brief Open a preview with a file-backed sprite theme and a matching light palette.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed UTF-8 arguments containing the atlas and map paths.
 * @return Event loop result, or 1 if arguments or application setup fail.
 */
static int SDLCALL run_preview(int argc, char **argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "Usage: sprite_theme_cpp <atlas.png> <theme.tksprites>\n");
        return 1;
    }
    const char *atlas_path = argv[1];
    const char *map_path = argv[2];

    tactik::application app;
    if (!app || app.preset(tactik::theme_presets::blue, tactik::theme_modes::light) != TKUI_OK)
    {
        return 1;
    }
    const auto status = app.load_sprite_theme(atlas_path, map_path);
    if (status != TKUI_OK)
    {
        std::fprintf(stderr,
                     "Could not load '%s' with map '%s' (%d).\n",
                     atlas_path,
                     map_path,
                     static_cast<int>(status));
        return 1;
    }

    auto window = app.create_window(L"Sprite files in C++14", 400, 220);
    if (!window)
    {
        return 1;
    }
    auto root = window.root().padding(20).gap(10);
    auto use_sprites = root.checkbox(L"Use atlas from files").checked(true);
    auto toggle = root.toggle_button(L"Toggle me");
    auto disabled = root.toggle_button(L"Disabled toggle").enabled(false);
    auto progress = root.progress_bar(65).show_text(true);
    if (!use_sprites || !toggle || !disabled || !progress)
    {
        return 1;
    }

    use_sprites.on(
        /**
         * @brief Reload the files when checked and clear the atlas when unchecked.
         * @param event Non-null event borrowed for this call.
         * @return No return value. A failed change restores the previous checkbox state.
         */
        [&app, atlas_path, map_path](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::change)
            {
                auto checkbox = event.source().as<tactik::checkbox>();
                const bool checked = checkbox.is_checked();
                const auto status = checked ? app.load_sprite_theme(atlas_path, map_path)
                                            : app.sprite_theme(nullptr);
                if (status != TKUI_OK)
                {
                    std::fprintf(stderr,
                                 "Could not change the sprite theme (%d).\n",
                                 static_cast<int>(status));
                    checkbox.checked(!checked);
                }
            }
        });
    if (use_sprites.status() != TKUI_OK || progress.status() != TKUI_OK)
    {
        return 1;
    }

    window.show();
    return app.run();
}

/**
 * @brief Run the preview with SDL's UTF-8 command-line handling on Windows.
 * @param argc Number of native command-line arguments, including the executable.
 * @param argv Borrowed native command-line arguments.
 * @return Preview exit code, or a startup error from SDL.
 */
int main(int argc, char **argv)
{
    return SDL_RunApp(argc, argv, run_preview, nullptr);
}
