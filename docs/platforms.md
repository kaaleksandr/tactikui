# Platforms and build configurations

Tactik UI requires CMake 3.20 or newer. The public C interface uses C99 and the C++ facade uses C++14. A core-only build needs no SDL, display server, text libraries or Rust toolchain.

| Target | Repository checks | What to verify on a deployment |
| --- | --- | --- |
| Windows x86 and x64 | Windows Server 2022 CI builds Debug and Release with the Clang/MSVC toolchain and static CRT. It audits PE imports and builds independent consumers of the Release SDK. | The target Windows version, native dialogs, clipboard, UI Automation and actual IME. |
| Windows 7 SP1 | The standard Windows build selects Windows 7 PE headers and audits imports. | Run the runtime bundle on Windows 7 before claiming runtime support. |
| Linux X11 and Wayland | Debian 13 CI uses isolated X11 and Wayland sessions, checks relocated SDKs and exercises real Pinyin composition. The Wayland jobs also run sanitizer checks. | Your distribution, compositor, system fonts, screen reader and input method. |
| Headless core | The Linux workflow builds and tests the core and its independent consumers without SDL. | Your compiler, architecture and any core facilities used by the application. |

[Windows CI](../.github/workflows/windows.yml) · [Linux CI](../.github/workflows/linux.yml) · [Test procedures](testing.md)

## Windows setup

Install Visual Studio Build Tools with the C++ x86/x64 tools, Windows SDK and Clang tools, plus CMake, Ninja, Git, Python 3 and rustup. The Windows wrapper locates Visual Studio, prepares a matching text stack and configures the architecture and CRT. Use separate build directories for x86 and x64 and for Debug and Release. The first dependency build needs the pinned archives and Rust dependencies. The Windows runtime bundle's Python requirement is separate from build prerequisites. [Windows builds](../README.md#windows) · [Text dependencies](text-stack.md#build-on-windows) · [AccessKit](../third_party/accesskit/README.md)

## Debian 13 setup

The following package set is based on the Debian 13 GUI CI environment. It builds the default SDL GUI for both window systems. A desktop session and its fonts are needed to run the galleries.

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends -y \
    ca-certificates git build-essential cmake ninja-build pkg-config python3 rustup \
    libfreetype-dev libharfbuzz-dev libfribidi-dev libfontconfig-dev fonts-dejavu-core \
    libwayland-dev libxkbcommon-dev wayland-protocols libdecor-0-dev \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev \
    libxss-dev libxtst-dev libxcb1-dev libx11-xcb1 \
    libegl1-mesa-dev libgl-dev libgles-dev libglib2.0-dev
```

The default build fetches pinned SDL and AccessKit sources. Install your distribution's SDL development package only if supplying system SDL. The isolated test sessions and private Wayland runtime need additional packages. [Linux builds](../README.md#linux) · [SDL dependency options](../third_party/sdl/README.md) · [Wayland runtime](../third_party/libdecor/README.md) · [Linux test tools](testing.md#linux)

## Common CMake configurations

Use a fresh build directory when changing the toolchain or switching between GUI, core and text-only configurations. Some defaults are stored in the CMake cache when the directory is first configured.

| Configuration | Settings |
| --- | --- |
| Full GUI with examples and tests | GUI, examples and testing are enabled by default. |
| GUI SDK without examples or tests in the build tree | Set `TACTIK_BUILD_EXAMPLES=OFF` and `BUILD_TESTING=OFF`. Leave `TACTIK_INSTALL_SDL` enabled. |
| Core-only SDK | Set `TACTIK_BUILD_GUI=OFF`. Request `COMPONENTS core` in the consumer. |
| Linux text tests only | Set `TACTIK_BUILD_GUI=OFF`, `TACTIK_TEST_TEXT=ON` and `TACTIK_TEXT_PROVIDER=SYSTEM`. |
| Real IME acceptance program | Set `TACTIK_BUILD_IME_ACCEPTANCE=ON` in a full GUI build. |

[CMake options](../CMakeLists.txt) · [Installed package configurations](sdk.md)
