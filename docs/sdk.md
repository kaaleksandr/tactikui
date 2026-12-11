# Use the installed SDK

The install prefix contains public headers under `include/tactik`, the CMake package under the library directory and documentation under `share/doc/TactikUI` by default. Keep the directory layout when moving the SDK. If you have a source build, install it with the following command and substitute its build directory and your destination. [Source build](../README.md#build-and-run)

```sh
cmake --install build/sdl --prefix /absolute/path/to/sdk
```

In the consumer, enable C99 for C code or use the C++14 target for C++. Enable both C and C++ in a GUI consumer's CMake project so CMake can link the complete stack.

Include `<tactik/version.h>` to read the SDK version in C or C++. The numeric macros
`TKUI_VERSION_MAJOR`, `TKUI_VERSION_MINOR` and `TKUI_VERSION_PATCH` are available in
preprocessor conditions. For a release tagged `v0.2.1`, `TKUI_VERSION_STRING` is
`"0.2.1"` and `TKUI_VERSION_TAG` is `"v0.2.1"`.

| What the consumer needs | Package request | Link target |
| --- | --- | --- |
| Standard GUI in C | `find_package(TactikUI CONFIG REQUIRED COMPONENTS ui)` | `tactik::ui` |
| Standard GUI in C++ | `find_package(TactikUI CONFIG REQUIRED COMPONENTS ui_cpp)` | `tactik::ui_cpp` |
| Existing SDL consumer | `find_package(TactikUI CONFIG REQUIRED COMPONENTS sdl)` | `tactik::sdl_app` |
| Display-independent library | `find_package(TactikUI CONFIG REQUIRED COMPONENTS core)` | `tactik::core` |

A request without components selects the standard C GUI. Point `CMAKE_PREFIX_PATH` to the SDK prefix. On Windows use a Visual Studio developer prompt for the SDK architecture. Match the configuration and static CRT used by the standard wrapper. Set `CMAKE_MSVC_RUNTIME_LIBRARY` to `MultiThreaded` for Release and `MultiThreadedDebug` for Debug. On Linux the GUI consumer resolves system development libraries through pkg-config. [Platform requirements](platforms.md) · [First C form](tutorial-c.md) · [First C++ form](tutorial-cpp.md)

## Upgrade themes from SDK 0.2

SDK 0.3 adds `surface_effect` to `tkui_theme` and `tkui_theme_utf8`. Rebuild all C and C++
targets that use either structure against the 0.3 headers and libraries. Replace positional
initializers with a preset initializer and named field assignments. For example, initialize a
light theme before applying your application's corner radius.

```c
tkui_theme_utf8 theme;
tkui_theme_light_utf8(&theme);
theme.radius = 4;
```

For `tkui_theme`, use `tkui_theme_light(&theme)` and the same field assignment. This initializes
new fields from the preset when rebuilding against a newer SDK.
[Gallery theme preview](components.md) · [Compatibility policy](releasing.md)

## Build examples against the SDK

The GUI SDK includes a CMake project in its `examples` documentation directory. Build out of tree. The following example builds the C99 UTF-8 form on Linux. Use `demo_cpp_utf8` for the C++14 form or `code_view` for Code Pad.

```sh
cmake -S /absolute/path/to/sdk/share/doc/TactikUI/examples -B build/form -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk \
    -DTACTIK_EXAMPLE_TARGET=demo_utf8
cmake --build build/form
./build/form/demo_utf8
```

For a Windows Release SDK, use this equivalent in a developer prompt for its architecture.

```powershell
cmake -S C:/path/to/sdk/share/doc/TactikUI/examples -B build/form -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/path/to/sdk -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DTACTIK_EXAMPLE_TARGET=demo_utf8
cmake --build build/form
.\build\form\demo_utf8.exe
```

Omit `TACTIK_EXAMPLE_TARGET` on a fresh build directory to build all SDK examples. The C gallery and the two low-level SDL text input examples use internal headers and build from the checkout. Their source is included for reference. The installed core-only package also includes the examples for reference. [Example catalog](../examples/readme.md)

![The installed SDK's C99 example submitting text](../examples/utf8_c/demo.gif)

## Resolve configure and link errors

| Symptom | Check |
| --- | --- |
| CMake cannot find `TactikUIConfig.cmake` | Set `CMAKE_PREFIX_PATH` to the install prefix. Clear the consumer's CMake cache if it still points at a moved SDK. |
| CMake found Tactik UI but reports that GUI components are unavailable | Check that the library was installed with GUI support. Request `COMPONENTS core` for a headless installation. |
| A Windows linker error reports incompatible machine types or runtime libraries | Match x86 or x64, Debug or Release, and the CRT used to build the SDK. Configure in a fresh build directory after changing the toolchain. |
| A Linux package is missing during configuration | Install the development package identified by pkg-config, using the same dependency family as the SDK build. |
