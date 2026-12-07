# Text layout, shaping and fonts

The full GUI shapes and paints text through a shared CPU text engine. FreeType supplies glyph metrics and bitmaps, HarfBuzz shapes glyph runs and FriBidi resolves bidirectional ordering. The standalone `tactik::core` target builds without these dependencies. The text engine's internal headers are available in the source tree. Public applications normally work through the widget and style APIs. [Text engine](../src/platform/tkui_text.h) · [Architecture](../ARCHITECTURE.md)

## Build on Linux

The `SYSTEM` provider discovers `freetype2`, `harfbuzz` and `fribidi` through pkg-config. The full GUI also uses Fontconfig. On Debian install the corresponding development packages and fonts-dejavu-core. To build just the text checks, use a separate directory.

```sh
cmake -S . -B build/text-linux -DTACTIK_BUILD_GUI=OFF -DTACTIK_TEST_TEXT=ON \
    -DTACTIK_TEXT_PROVIDER=SYSTEM -DBUILD_TESTING=ON
cmake --build build/text-linux --parallel 4
ctest --test-dir build/text-linux -R '^text$' --output-on-failure --no-tests=error
```

## Build on Windows

Install CMake 3.20 or newer, Python 3, Ninja and Visual Studio with C++ and Clang. The standard Windows build wrapper prepares the matching text prefix if necessary. To prepare it separately, run the script for your target architecture.

```console
python tools/build-text-stack.py --architecture x86
python tools/build-text-stack.py --architecture x64
```

Release outputs go to `build/text-stack/x86-release/install` or `build/text-stack/x64-release/install`. Debug uses a separate directory and debug CRT. Meson and sources are pinned by URL and SHA-256. The script runs them locally and installs into the selected prefix. [Source manifest](../tools/text-stack/sources.json)

For direct CMake configuration, set `TACTIK_TEXT_PROVIDER=PREFIX` and point `TACTIK_TEXT_PREFIX` at the absolute install directory. Match x86/x64, Release/Debug and the runtime library. For Release use `CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded`; for Debug use `MultiThreadedDebug`. The manifest identifies the prefix configuration. The full SDK includes the static text libraries, manifest and licenses.

## Metrics, layout and clipping

A prepared line retains the glyph bitmaps needed for drawing. Placement uses font metrics for vertical centering, left/center/right alignment and clipping. Compact controls reduce vertical padding when the line itself fits. Rendering and hit testing share the same origin. Multiline layout handles explicit breaks, Unicode line-break opportunities, wrapping, ellipsis and a bounded bitmap budget. The dirty clip limits which pixels are touched during partial repaint. [Block layout](../src/platform/tkui_text_block.c)

The engine keeps shaping clusters, extended grapheme boundaries and visual caret affinity separate. This matters when an Arabic or Hebrew run meets Latin text, when a mark combines with a preceding character, or when several characters form a ligature. Moving the caret or placing it from a mouse hit uses the same resolved geometry. Word and line boundary data is pinned to Unicode 17.0. [Unicode data](../third_party/unicode/README.md)

## Font selection, fallback and appearance

Windows uses DirectWrite to locate system fonts. Linux uses Fontconfig. Explicit font files can also be opened with a face index, including collections. The fallback chain allows up to 16 files, up to 32 MiB per file and 64 MiB of source data in total. The renderer supports monochrome bitmaps and color BGRA glyphs, including COLR v0. COLR v1 and SVG color glyph rendering are outside the current implementation.

Underline and strikeout use the face metrics when available. The rasterizer clips decorations alongside glyphs and blends premultiplied colors onto the target surface. Font fallback, decoration, caret placement and partial repaint are exercised by the text tests and synthetic font fixtures. [Font fixtures](../tests/fonts/README.md) · [Test guide](testing.md)

## Editing and IME

EditLine, NumberBox, editable ComboBox and collection cell editors share editing and selection machinery. Composition is displayed independently until the input method commits. The backend supplies a caret rectangle for native candidate placement. A synthetic SDL text event checks routing. The IME protocol exercises the external candidate window, cancellation and undo. [IME acceptance](ime-acceptance.md) · [Multiline code editor](code-editor.md)
