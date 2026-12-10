# Tactik UI

Tactik UI is a desktop widget library for C99 and C++14 applications on Windows (x86 and x64)
and Linux (X11 and Wayland). It renders widgets, images and shaped text on the CPU and uses SDL3 for
windows, input and presentation. The header-only C++ facade provides RAII ownership for
applications and windows and typed widget references over the C ABI.

[Build and run](#build-and-run) · [Use the SDK](#use-the-installed-sdk) ·
[Component gallery](docs/components.md) · [Documentation](docs/README.md)

![Tactik UI gallery showing controls, collections and the code editor in light and dark themes](docs/media/gallery.gif)

## What you can build

- Forms and tools with layout containers, menus, toolbars, dialogs and data-backed lists.
  [Components](docs/components.md) · [Application integration](docs/integration.md)
- Multilingual interfaces with UTF-8 input, text shaping, font fallback and bidirectional
  layout. [Text stack](docs/text-stack.md)
- Themed applications with light, dark and system modes, system high-contrast colors and
  accessibility through Windows UI Automation and Linux AT-SPI.
  [Theme Designer](examples/theme_designer/readme.md) · [Accessibility tests](docs/testing.md)
- Desktop editors with an embeddable multiline code editor. [Code editor API](docs/code-editor.md)

## Build and run

Run these commands from the repository root. The default GUI build includes the C and C++
galleries. The first dependency build needs network access to fetch pinned sources and Rust
dependencies. [Platform requirements and CI coverage](docs/platforms.md)

macOS (OS X) is currently unsupported because the maintainer does not have a Mac for
development and testing.

### Windows

Install Visual Studio Build Tools with the C++ x86/x64 tools, Windows SDK and Clang tools.
You also need CMake 3.20 or newer, Ninja, Git, Python 3 and rustup.

```powershell
python tools/build-x86.py
.\build\x86\demo_c.exe
```

For x64, run `python tools/build-x64.py` and launch `build/x64/demo_c.exe`. Both scripts default
to Release, select the static CRT, run CTest and audit PE imports. The executables target Windows 7
in their PE headers. Runtime compatibility with Windows 7 SP1 still requires testing on that OS.
[Windows runtime checks](docs/testing.md#windows) · [Windows text dependencies](docs/text-stack.md#build-on-windows)

### Linux

Install a C/C++ toolchain, CMake 3.20 or newer, Ninja, Git, pkg-config, Python 3 and rustup.
The GUI build uses FreeType, HarfBuzz, FriBidi and Fontconfig and needs development packages for
X11 and Wayland. [Debian 13 package list](docs/platforms.md#debian-13-setup)

```sh
cmake -S . -B build/sdl -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/sdl
ctest --test-dir build/sdl -LE gui --output-on-failure --no-tests=error
./build/sdl/demo_cpp
```

Launch the gallery from an X11 or Wayland desktop session. The CTest command above skips tests
labeled `gui`. Use the session runners for those checks. [Linux GUI testing](docs/testing.md#linux)

### Core only

Use the headless build for layout, widget models, Unicode and raster operations. It needs no SDL,
display server, system text libraries or Rust toolchain.

```sh
cmake -S . -B build/core -G Ninja -DTACTIK_BUILD_GUI=OFF
cmake --build build/core
ctest --test-dir build/core --output-on-failure --no-tests=error
```

## Use the installed SDK

Install the build you want to link against. Substitute `build/x86` or `build/x64` on Windows,
or `build/core` for the headless SDK.

```sh
cmake --install build/sdl --prefix build/sdk
```

Configure your application with `-DCMAKE_PREFIX_PATH=/absolute/path/to/sdk`, using the absolute
path to the install prefix. Enable both C and C++ in a GUI consumer so CMake can link the complete
stack. On Windows, match the SDK architecture, build configuration and CRT.
[SDK setup and troubleshooting](docs/sdk.md)

| Consumer | `find_package` component | Link target |
| --- | --- | --- |
| C99 desktop app | `ui` | `tactik::ui` |
| C++14 desktop app | `ui_cpp` | `tactik::ui_cpp` |
| Headless core | `core` | `tactik::core` |
| Existing SDL application | `sdl` | `tactik::sdl_app` |

For a first application, save the UTF-8 form source as `main.cpp` and add the following
`CMakeLists.txt` alongside it. [C++ form source](examples/utf8_cpp/demo_utf8.cpp) ·
[C++ tutorial](docs/tutorial-cpp.md) · [C tutorial](docs/tutorial-c.md)

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_app LANGUAGES C CXX)
find_package(TactikUI CONFIG REQUIRED COMPONENTS ui_cpp)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE tactik::ui_cpp)
if(MSVC)
    target_compile_options(my_app PRIVATE /utf-8)
endif()
```

From the application's directory, configure and build against the installed Release SDK.
On Windows, use a Visual Studio developer prompt for the SDK architecture and add
`-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` to the configure command.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk
cmake --build build
```

Run `build/my_app` on Linux or `build/my_app.exe` on Windows. Type into the field and press Enter
to display the submitted text.

![The C++14 example displaying the text submitted through its input field](examples/utf8_cpp/demo.gif)

## Examples

| Executable | What to try |
| --- | --- |
| `demo_c`, `demo_cpp` | Switch themes and explore the controls, collections and editor. [Component gallery](docs/components.md) |
| `componentsdemo` | Explore the Neumorphic preset in light and dark modes. [Neumorphic components demo](examples/componentsdemo/readme.md) |
| `theme_designer` | Preview and save themes, then export C99 or C++14 source. [Theme Designer](examples/theme_designer/readme.md) |
| `demo_utf8`, `demo_cpp_utf8` | Submit UTF-8 text with Enter and close a window from an event handler. [C tutorial](docs/tutorial-c.md) · [C++ tutorial](docs/tutorial-cpp.md) |
| `objects_cpp` | Build a scene with typed C++ component references. [Source](examples/objects_cpp/objects_cpp.cpp) |
| `code_view` | Edit files in tabs or pass `--showcase` to explore editor features. [Code Pad](docs/code-pad.md) |

Use the per-example launchers from a checkout. An installed GUI SDK also includes a CMake
project for examples that use the public API.
[Example catalog and launchers](examples/readme.md) · [SDK example builds](docs/sdk.md#build-examples-against-the-sdk)

## Contributing

- Review the coding, documentation and visual requirements. [Contributor guide](AGENTS.md)
- Find the relevant unit, integration and platform checks. [Testing](docs/testing.md)
- Review package changes and compatibility guidance. [Changelog](CHANGELOG.md) · [Release guide](docs/releasing.md)

## License

Tactik UI and its documentation are licensed under Apache-2.0. Third-party dependencies and
data carry their own licenses. [Project license](LICENSE) · [Third-party notices](third_party)
