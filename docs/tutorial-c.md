# Build your first C form

This exercise builds the small UTF-8 form from the repository as a separate CMake consumer. You will type a value, publish it with Enter and close the window with a button.

![The C99 form accepting text and displaying the submitted value](../examples/utf8_c/demo.gif)

## 1. Install the GUI library

Use an existing GUI SDK or build and install one for your platform. Keep the absolute path to its installation prefix. [Installed SDK guide](sdk.md)

## 2. Create the consumer

Create a directory named `first-form`. Copy the complete example to `first-form/main.c` and save the following as `first-form/CMakeLists.txt`. [Source for main.c](../examples/utf8_c/demo_utf8.c)

```cmake
cmake_minimum_required(VERSION 3.20)
project(first_form LANGUAGES C CXX)
find_package(TactikUI 0.2 CONFIG REQUIRED)
add_executable(first_form main.c)
set_target_properties(first_form PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES)
target_link_libraries(first_form PRIVATE tactik::ui)
if(MSVC)
    target_compile_options(first_form PRIVATE /utf-8)
endif()
```

The example is C99. Enable both compiler languages so CMake can link the complete static GUI stack. The MSVC option keeps the source file and its string literals in UTF-8.

From `first-form`, configure against your installed SDK. On Linux, replace `/absolute/path/to/sdk` with your prefix.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk
cmake --build build
./build/first_form
```

On Windows, use a Visual Studio developer prompt configured for the SDK architecture. For a Release SDK built with the project's static CRT, run the following in that prompt.

```console
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DCMAKE_PREFIX_PATH=C:/path/to/sdk
cmake --build build
.\build\first_form.exe
```

## 3. Follow the lifetime of the form

1. `tkui_app_create` creates the UI context. `tkui_window_create_utf8` creates a window with a title and client dimensions in device-independent pixels. Check each creation result before using it.
2. Get the root with `tkui_window_root`. Start from `tkui_layout_default()`, set padding and gap, then add a label, an edit line, an output label and a button. The window owns the child widgets.
3. Associate the label with the input using `tkui_set_labelled_by`, so assistive technology can identify the field. Register the handlers with `tkui_on_event_utf8` and check for `TKUI_OK`.
4. Show the window and call `tkui_app_run`. The stack-allocated `demo_context` stays alive until the loop returns. The edit handler reads `event->text` during the callback and passes it to `tkui_set_text_utf8`, which copies it into the output label.
5. The button handles `TKUI_CLICK` by destroying the window. After the loop exits, `tkui_app_destroy` releases the application.

## 4. Try it

Replace the initial value with `Hello 🌍` and press Enter. The output label should now contain the same text. Change the root gap from 12 to 20, rebuild the consumer and observe the spacing. The UTF-8 API measures buffer capacities in bytes, including room for the terminating zero. Keep user-supplied text in UTF-8 throughout the form. [UTF-8 API](../include/tactik/tkui_utf8.h) · [Component gallery](components.md)
