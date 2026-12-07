# Moving an application to SDL3

The current GUI uses SDL3 on Windows and Linux. Start from a fresh build directory. Use the standard C runtime entry point, remove the old custom startup and CRT exclusion flags, and link to the installed GUI target. [Build and install](../README.md#build-and-run)

| Previous assumption | Current contract |
| --- | --- |
| A child control has its own HWND | Children belong to a logical widget tree and are drawn on the parent surface. Only the top-level window exposes a borrowed `SDL_Window *` through `tkui_native_handle`. |
| Widget rectangles are in screen pixels | Public layout and bounds use device-independent pixels relative to the parent. Top-level bounds describe the client area. Wayland may withhold global coordinates. |
| Text uses Windows wide strings | Prefer `<tactik/tkui_utf8.h>` or `<tactik/tkui_utf8.hpp>`. Capacities are in bytes including the NUL. The classic interface still uses the platform's `wchar_t`, which is commonly 16 bits on Windows and 32 bits on Linux. |
| Edit selection offsets count characters | Check each function's units. A UTF-8 byte offset, a UTF-16 code unit and a grapheme index can refer to different positions. |
| The application can keep event strings | Treat callback strings as borrowed until the handler returns. Take an owning snapshot for later use. |
| A C++ widget reference owns a window | Keep the RAII window owner alive. A cancellable close request and explicit destruction have different effects. |
| Each image format installed through WIC is available | The portable decoder accepts PNG, JPEG, BMP and GIF. Convert ICO, TIFF and HD Photo assets before embedding them. Windows PE resources remain available through platform-specific APIs. |

## CMake and entry points

`find_package(TactikUI 0.2 CONFIG REQUIRED)` provides `tactik::ui` for C and `tactik::ui_cpp` for C++14. Existing consumers can request `COMPONENTS sdl` and link `tactik::sdl_app`. Use `COMPONENTS core` for the display-independent library. The old `TACTIK_BUILD_NATIVE_UI=ON` setting produces a configuration error. On Windows, match the SDK architecture, CRT and build configuration.

Use `tkui_window_create_utf8`, create child controls, register callbacks, show the window and enter `tkui_app_run`. Keep calls on the UI thread. Window/input handling, the clipboard and native dialog services are provided by the backend. [C tutorial](tutorial-c.md) · [C++ tutorial](tutorial-cpp.md)

## Removed docking API

Port docking layouts to RowLayout, ColumnLayout, GridLayout, Splitter, TabView, ScrollView or separate windows. Old serialized docking workspaces cannot be restored. The removed types include `TKUI_DOCK_LAYOUT`, `tkui_dock_side`, `tkui_dock_workspace_binding` and their C++ counterparts. The docking drag and pane-moved events and the following functions were removed.

| Area | Removed C functions |
| --- | --- |
| Container | `tkui_dock_layout`, `tkui_dock_set_thickness`, `tkui_dock_get_thickness` |
| Panes | `tkui_dock_set_pane`, `tkui_dock_get_side`, `tkui_dock_get_size`, `tkui_dock_get_actual_size`, `tkui_dock_set_resizable`, `tkui_dock_get_resizable`, `tkui_dock_get_container` |
| Auto-hide | `tkui_dock_set_auto_hide`, `tkui_dock_get_auto_hide`, `tkui_dock_set_auto_hide_open`, `tkui_dock_get_auto_hide_open` |
| Floating | `tkui_dock_float_pane`, `tkui_dock_restore_pane`, `tkui_dock_is_floating`, `tkui_dock_get_floating_window` |
| Moving | `tkui_dock_move_pane`, `tkui_dock_set_drag_handle`, `tkui_dock_get_drag_handle` |
| Workspace | `tkui_dock_workspace_save`, `tkui_dock_workspace_restore` |

For rendering checks, capture SDL surfaces. For system integration, exercise native focus, IME and accessibility through the platform test runners. [Testing](testing.md) · [IME acceptance](ime-acceptance.md)
