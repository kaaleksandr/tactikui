# Testing Tactik UI

CTest covers the independent core, the SDL widget API, C and C++ consumers, the demos and rendering. GUI cases use actual SDL windows and compare pixels or events. The test corpus includes non-English text, combining marks, emoji, bidirectional text and IME composition. [Tests](../tests/portability) · [IME acceptance](ime-acceptance.md)

## Windows

Run the build wrapper in a Windows desktop session. It configures the compiler, builds, runs the test suite and checks executable imports and PE headers. Use a separate directory for each architecture.

```console
python tools/build-windows.py --architecture x86 --build-directory build/sdl-x86
python tools/build-windows.py --architecture x64 --build-directory build/sdl-x64
```

Run `sdl_app_data_drag_interwindow` from an unlocked, interactive Windows desktop so SDL can
acquire keyboard focus and Win32 mouse capture. This test exercises native hit testing between
real windows in addition to the portable routing cases. If a sandboxed or unattended run
reports `SDL_CaptureMouse(true): No window has focus`, repeat the test from the interactive
session to distinguish desktop access from a drag regression.

```console
ctest --test-dir build/sdl-x86 --output-on-failure -R "^sdl_app_data_drag_interwindow$" --repeat until-fail:5
```

For system accessibility, install the Python COM bindings and run the external UI Automation client against the form and the UTF-8 example from the same build.

```console
python -m pip install comtypes
python tools/test-accessibility-windows.py --executable build/sdl-x86/demo_utf8.exe --form-executable build/sdl-x86/tests/portability/accessibility_form.exe
```

To test an installation on another Windows machine, create the runtime bundle in a new or empty directory. The target needs Python 3 (use Python 3.8 on Windows 7 SP1). The runner records the actual OS and results. PE inspection alone cannot establish Windows 7 runtime compatibility.

```console
python tools/prepare-runtime-bundle.py --architecture x86 --build-directory build/sdl-x86 --output-directory build/runtime-x86
python build/runtime-x86/test-windows-runtime.py --architecture x86 --bundle-directory build/runtime-x86
```

For a Windows 7 release check, install the candidate SDK and build `tests/sdl_consumer` against it
with `TACTIK_CONSUMER_COMPONENT=ui` and the matching x86 Release toolchain. Pass its CMake build
directory to `--consumer-build-directory` and select `--runtime-profile SdlGui` when preparing the
bundle. Build and package from the same clean candidate checkout. The report includes the packaging
revision. Run the same profile on Windows 7 SP1 with `--require-windows7`. It exercises the
clipboard, font discovery, native file selection, modal windows and the installed C and C++ SDK.
Run the external UI Automation and [TSF IME](ime-acceptance.md#windows-with-tsf) checks on that
desktop as well. Attach the reports to the candidate revision. [SDK setup](sdk.md)

![Dialog controls in the C gallery](media/dialogs-light.png)

## Linux

The GUI runners start disposable display servers. On X11 they use Xvfb, xauth, xprop and Openbox. The Wayland runner also starts Weston and uses the separately built libdecor runtime. The workflow provides the package list and sanitizer configurations. [Linux CI](../.github/workflows/linux.yml) · [Wayland runtime](../third_party/libdecor/README.md)

Calendar and picker integration tests request `en-US` explicitly. On Debian, install the `locales`
package and run `sudo localedef -i en_US -f UTF-8 en_US.UTF-8` before running the suite. The tests can
use this locale with any active system locale.

```sh
cmake -S . -B build/sdl -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/sdl --parallel 4
ctest --test-dir build/sdl -LE gui --output-on-failure --no-tests=error
python3 tools/test-linux-gui.py --driver x11 build/sdl
python3 tools/build-linux-wayland-deps.py
python3 tools/test-linux-gui.py --driver wayland \
    --library-directory build/wayland-deps/runtime-prefix/lib build/sdl
```

For the AT-SPI form, install python3-pyatspi and PyGObject, use the distribution's Python interpreter and run in a private D-Bus session.

```sh
GSETTINGS_BACKEND=memory dbus-run-session -- xvfb-run -a /usr/bin/python3 \
    tools/test-accessibility-linux.py --openbox build/sdl/demo_utf8 \
    build/sdl/tests/portability/accessibility_form
```

Run the same AT-SPI checks in nested Sway as a regular user to verify native Wayland focus and
modal restoration. Use the private libdecor build from the Wayland GUI tests.

```sh
GSETTINGS_BACKEND=memory dbus-run-session -- xvfb-run -a \
    -s '-screen 0 1600x1200x24 -nolisten tcp -noreset' \
    /usr/bin/python3 tools/test-accessibility-linux.py --sway \
    --library-directory build/wayland-deps/runtime-prefix/lib \
    build/sdl/demo_utf8 build/sdl/tests/portability/accessibility_form
```

<a id="known-x11-accessibility-issue"></a>

### X11 accessibility regression tests

The choice tests move radio buttons between accessible groups. The modal test publishes windows in a different order from their creation. Both sequences previously aborted with AT-SPI enabled. Run them with `at-spi2-core` installed and accessibility enabled on a private session bus.

```sh
GSETTINGS_BACKEND=memory dbus-run-session -- sh -ec '
    dbus-send --session --print-reply --dest=org.a11y.Bus /org/a11y/bus \
        org.freedesktop.DBus.Properties.Set string:org.a11y.Status string:IsEnabled variant:boolean:true
    exec python3 tools/test-linux-gui.py --driver x11 build/sdl \
        -R "^sdl_app_(choice|choice_color|choice_bitmap|modal)$"
'
```

## Capture a gallery page

The demo smoke tests capture the application's own presented CPU surface. With `BUILD_TESTING=ON`, this script writes `demo_c.bmp` and `demo_cpp.bmp`.

```console
python tools/preview-demos.py --build-directory build/sdl-x86 --output-directory build/previews
```

To select a page of the C gallery, set `TACTIK_DEMO_CAPTURE_PAGE` to its zero-based index.
For example, 12 selects Buttons. To capture a saved theme, run the C demo with
`TACTIK_DEMO_SMOKE=1`, set `TACTIK_SDL_SMOKE_CAPTURE` to an absolute BMP path and set
`TACTIK_DEMO_SETTINGS_PATH` to a settings file saved by the demo. CTest normally disables
user settings for repeatability. [Gallery](components.md)

To capture the **Sprite theme** tab, run either gallery with `TACTIK_DEMO_SMOKE=sprites`
and set `TACTIK_SDL_SMOKE_CAPTURE` to an absolute BMP path. Use `sprites_classic` or
`sprites_classic_dark` as the smoke mode to capture the Classic skin in light or dark mode.
CTest runs all three sprite modes in both galleries.
[Sprite theming guide](integration.md#sprite-themes)

Run the C and C++ gallery smoke tests at 200% in a nested Wayland session with the same
libdecor runtime as the other Wayland GUI tests.

```sh
dbus-run-session -- python3 tools/test-linux-gui.py --driver wayland --scale 2 \
    --library-directory build/wayland-deps/runtime-prefix/lib \
    build/sdl -R '^sdl_main_demo_(c|cpp)_smoke$'
```

## Measure widget performance

Build the opt-in `benchmark_ui` target and run each workload from a desktop session. On
Windows x86, use the same Visual Studio developer environment as the SDK build.

```console
cmake --build build/sdl --target benchmark_ui
build/sdl/tests/portability/benchmark_ui list
build/sdl/tests/portability/benchmark_ui editor
build/sdl/tests/portability/benchmark_ui editor-lines
build/sdl/tests/portability/benchmark_ui sprite-full
build/sdl/tests/portability/benchmark_ui sprite-partial
```

On Windows, substitute `build/x86` or `build/x64` and add `.exe` to the executable name.
Each invocation creates an 800 × 600 DIP window. `list` scrolls a virtual table of one
million rows. `editor` replaces a character in the middle of a 50,000-line document.
`editor-lines` alternates inserting and removing a blank line at the same position. The
sprite workloads paint the same Classic-styled grid with either the full window or one
button invalidated. The CSV includes the physical window size, median and 95th-percentile
update-and-present durations in milliseconds, and peak process resident memory in KiB.
For comparisons, keep the build configuration, backend, system font and display scale fixed.

Run `benchmark_ui editor-accessible` with Windows UI Automation or AT-SPI enabled. The program
waits up to 30 seconds for a client to inspect **Tactik UI benchmark**. Keep the client connected
for all samples. This workload includes the accessibility snapshot and event publication in each
measured update. Save separate CSV results for Windows x86, X11 and Wayland and compare them to the
`editor` workload on the same host and scale. The standard error summary reports the median and
95th-percentile time spent publishing accessibility, including snapshot construction and adapter
notification. Use `editor-lines-accessible` with the same client and compare it to `editor-lines`
to measure updates that change the document's line count. The CSV reports the duration of the
entire update. [Code editor in the gallery](components.md#code-editing)

[Classic sprite gallery preview](media/classic-sprites.png)

## Interpreting results

Headless core tests run without a display or the GUI dependencies. GUI smoke tests cover construction, input, rendering and shutdown. Test native dialogs, clipboard and focus in a desktop session. Exercise screen readers, mixed-DPI displays and real input methods on target systems before claiming support for those configurations. The Windows and Linux workflows also test installation into a separate prefix and build independent consumers. [Windows CI](../.github/workflows/windows.yml) · [Linux CI](../.github/workflows/linux.yml)
