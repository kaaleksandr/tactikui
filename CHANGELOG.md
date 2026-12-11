# Changelog

## Unreleased

- Release tags now set the SDK package version and generate the public `<tactik/version.h>` header.
- Added the Tactical preset with light, dark and system modes.
- Added the Neumorphic preset and `componentsdemo`. The new `surface_effect` field changes the ABI of `tkui_theme` and `tkui_theme_utf8` relative to the 0.2 SDK. Rebuild C and C++ consumers against the new SDK and review positional initializers of either structure.
- Added sprite themes for SDL components, including embedded Sample and light and dark Classic atlases. Applications can load custom PNG atlases and UTF-8 region maps. The C and C++ examples show how to apply embedded and file-backed themes. [Sprite themes](docs/integration.md#sprite-themes)
- The accessibility tree exposes visible virtual ListView rows, selectable TabView headers and CodeEditor document values. [Application integration](docs/integration.md#dialogs-and-accessible-forms)
- Updated the color picker and the focus indicator. High contrast still uses a solid focus indicator with system colors.
- Added Theme Designer, which previews and saves themes and exports C99 and C++14 source.
- Added 43 focused component examples, plus gallery and application examples with recorded demonstrations.
- Added an SDK guide and a CMake project for building public examples against an installed GUI package. Installed guides link to the SDK headers.

## 0.2 SDK baseline

- The Windows and Linux GUI uses SDL3 with a shared CPU renderer. The headless core remains separately installable.
- CMake exposes `tactik::ui`, `tactik::ui_cpp` and `tactik::core`, with `tactik::sdl_app` available for SDL consumers.
- The [SDL3 migration guide](docs/sdl3-migration.md) records changes to native handles, coordinate units, startup and the removed docking API.

See the [release guide](docs/releasing.md) for the actual package version matching and how to record tested configurations.
