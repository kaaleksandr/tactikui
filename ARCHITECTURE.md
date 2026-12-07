# Architecture

Tactik UI exposes a C99 ABI and a header-only C++14 facade. Both drive the same retained widget tree and CPU renderer. SDL3 creates the top-level windows, delivers input and presents the finished surfaces. [Public headers](include/tactik) · [Component gallery](docs/components.md)

| Layer | Responsibility |
| --- | --- |
| C API | Opaque application, window and widget handles, events, models, validation and status codes. [C API](include/tactik/tui.h) · [UTF-8 API](include/tactik/tkui_utf8.h) |
| C++ facade | RAII owners, typed borrowed references, callbacks and owning event snapshots. [C++ API](include/tactik/tui.hpp) · [Typed components](include/tactik/tkui_components.hpp) |
| Portable core | Tree structure, IDs, layout, focus, event routing, motion, collections, Unicode and raster primitives. [Core](src/core) |
| SDL backend | Window service, event loop, input routing, popup placement, clipboard, accessibility and framebuffer presentation. [Platform layer](src/platform) |
| Text engine | Font selection, bidirectional runs, shaping, rasterization, hit testing and caret geometry. [Text stack](docs/text-stack.md) |

## Ownership and the event loop

An application owns its windows. Each window owns its logical widget tree. Calls that inspect or mutate the UI run on the thread that created the application. Widget IDs are stable for the application's lifetime and scoped to that application. Destroying a window invalidates its child handles. The backend defers resource reclamation until active event dispatch can safely unwind.

A close request dispatches a cancellable event. Explicit destruction ends the window lifetime. A C++ window owner remains valid when a close request is vetoed. Event strings are borrowed for the callback duration. Take an owning snapshot to retain event data after the callback returns.

SDL key events invoke commands. Text input supplies committed Unicode text. IME composition is separate from the committed model, and the backend positions candidate windows from the current caret geometry. [IME acceptance](docs/ime-acceptance.md)

## Layout and painting

Layout operates in device-independent pixels. The renderer works with physical pixels, stride and a dirty clip. Window bounds refer to the client area. Logical children have parent-relative coordinates. The native handle of a top-level window is a borrowed `SDL_Window *`.

Controls share rounded geometry, marks, image composition and premultiplied BGRA raster operations. The theme resolves semantic colors and control metrics. High contrast gives system colors priority. Hover and press animations resume from their current state, while input and focus changes take effect immediately. [Raster primitives](src/core/tkui_raster.c) · [Themes](src/core/tkui_theme.c)

## Text and documents

Internal text uses UTF-8. The classic API converts platform `wchar_t` strings at its boundary. Byte offsets, UTF-16 code units, grapheme positions and pixel coordinates have distinct contracts. EditLine, NumberBox, editable ComboBox and collection cell editors share editing and selection logic. CodeEditor adds a multiline document model, independent views, highlighting and edit history. [Editor API](docs/code-editor.md)

## Collections, media and platform services

List and tree models own selection, search, ordering and editing state. Menus, date pickers and toolbar overflow anchor popups to an owner window. The application routes internal drag payloads between its own windows. Modal dialogs preserve owner and focus relationships. File and message dialogs use platform services. Font and color dialogs use shared widgets.

A single `stb_image` implementation decodes PNG, JPEG, BMP and GIF from memory or UTF-8 file paths. GIF composition handles disposal, frame timing and loop metadata. The decoder limits retained frames to 4,096 and their storage to 64 MiB. Demo images are embedded once for both galleries. [Image decoder](src/tkui_image_decode.c)

Windows adapters handle system preferences, DirectWrite font discovery, locale and PE resources. Linux uses Fontconfig and can read desktop preferences through GSettings. Its Wayland path supports CPU presentation without requiring global cursor coordinates. AccessKit publishes semantic information to UI Automation and AT-SPI. [AccessKit](third_party/accesskit/README.md) · [SDL integration](third_party/sdl/README.md)

## Package boundaries

Use `find_package(TactikUI COMPONENTS core CONFIG REQUIRED)` and `tactik::core` for the display-independent library. A full installation exports `tactik::ui` and `tactik::ui_cpp` with their link dependencies. Windows packages carry architecture- and CRT-specific static text libraries. Linux consumers resolve text and font libraries through system packages. [Installation](README.md#use-the-installed-sdk) · [Checks](docs/testing.md)
