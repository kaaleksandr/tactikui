# Changelog

## Unreleased (0.3.0 candidate)

- Release tags now set the SDK package version and generate the public `<tactik/version.h>` header.
- Added the Tactical preset with light, dark and system modes.
- Added the Neumorphic preset and `componentsdemo`. The new `surface_effect` field changes the ABI of `tkui_theme` and `tkui_theme_utf8` relative to the 0.2 SDK. Rebuild C and C++ consumers against the new SDK and review positional initializers of either structure. [Theme migration](docs/sdk.md#upgrade-themes-from-sdk-02)
- Added sprite themes for SDL components, including embedded Sample and light and dark Classic atlases. Applications can load custom PNG atlases and UTF-8 region maps. The C and C++ examples show how to apply embedded and file-backed themes. [Sprite themes](docs/integration.md#sprite-themes)
- The accessibility tree exposes visible virtual ListView rows, selectable TabView headers and CodeEditor document values. [Application integration](docs/integration.md#dialogs-and-accessible-forms)
- CodeEditor refreshes only the affected accessibility text lines for consecutive edits that preserve the line count. AccessKit reuses the parent links when child IDs stay in the same order, and AT-SPI computes text notifications from the existing multiline value.
- AT-SPI skips child-object notifications for CodeEditor text runs and locates changed UTF-8 ranges without decoding both copies of the unchanged text. External clients check line insertion, undo and Unicode change offsets.
- Windows UI Automation converts large ASCII values to UTF-16 faster when publishing property changes from CodeEditor.
- Initialize OLE on bundled SDL's Windows dialog worker threads before calling the native file and folder pickers.
- Linux CI checks AT-SPI through native Wayland in Sway and verifies candidate placement in the scrolled CodeEditor after a fractional scale change. [Platform checks](docs/testing.md#linux)
- Compact single-line controls keep painted glyphs visible when they fit within the available height. Rendering checks compare Button, EditLine, editable ComboBox and NumberBox against tall references for every built-in light and dark palette at 100%, 125% and 150%. They also cover custom styling, disabled state, high contrast and partial repaint. Both galleries have a Wayland smoke check at 200%.
- Updated the color picker and the focus indicator. High contrast still uses a solid focus indicator with system colors.
- Added Theme Designer, which previews and saves themes and exports C99 and C++14 source.
- Added 43 focused component examples, plus gallery and application examples with recorded demonstrations.
- Added an SDK guide and a CMake project for building public examples against an installed GUI package. Installed guides link to the SDK headers.

### Candidate validation

The 0.3.0 SDKs built from revision `4f0ccd446279541e4e60a83afc5a1e73c9d56def99b2245b08fbd68b7b71d92b`
passed installation and independent C99 and C++14 consumer checks on Windows 11 x86 and x64
builds with Clang/MSVC, and on Debian 13 x86-64 with GCC in X11 and Wayland sessions. External
UI Automation and AT-SPI checks passed. The Windows x86 runtime bundle passed on Windows 11.
The Debian Wayland run also checked real Pinyin after a change to 125% scale and both galleries
at 200%.

On Windows 7 SP1 x86 in QEMU, the SDK built from revision
`9944809476886b55111db11dd31ad9cb85196582d8d21b0ef7aaa483c201df10` passed the SDL window,
input, font, and modal checks and ran both installed SDK consumers. A PowerShell UI Automation
client read and changed the UTF-8 demo's edit value and confirmed keyboard focus. The native
file-dialog test crashed twice in `explorerframe.dll` with exception `0xc0000005`. A later
manual run from an administrator command prompt in the same guest returned exit code 0
with and without `--native`. The executable's SHA-256 matched the candidate bundle.
The reason for the different outcomes remains unverified.
Complete Windows 7 runtime acceptance and Windows Pinyin on mixed-DPI displays remain pending.
[Platform test procedures](docs/testing.md) · [IME acceptance](docs/ime-acceptance.md)

## 0.2 SDK baseline

- The Windows and Linux GUI uses SDL3 with a shared CPU renderer. The headless core remains separately installable.
- CMake exposes `tactik::ui`, `tactik::ui_cpp` and `tactik::core`, with `tactik::sdl_app` available for SDL consumers.
- The [SDL3 migration guide](docs/sdl3-migration.md) records changes to native handles, coordinate units, startup and the removed docking API.

See the [release guide](docs/releasing.md) for the actual package version matching and how to record tested configurations.
