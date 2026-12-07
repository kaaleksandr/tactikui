# Build your first C++ form

Build the same edit-and-submit interaction with the C++14 facade. The application and window are RAII owners. Typed widget references let handlers update controls created earlier in the form.

![The C++14 form accepting text and displaying the submitted value](../examples/utf8_cpp/demo.gif)

## 1. Set up a consumer

Use an existing GUI SDK or build and install one for your platform. Create a new `first-form-cpp` directory and copy the linked example into it as `main.cpp`. [Installed SDK guide](sdk.md) · [Complete C++ example](../examples/utf8_cpp/demo_utf8.cpp)

Save this `CMakeLists.txt` alongside `main.cpp`.

```cmake
cmake_minimum_required(VERSION 3.20)
project(first_form_cpp LANGUAGES C CXX)
find_package(TactikUI 0.2 CONFIG REQUIRED)
add_executable(first_form_cpp main.cpp)
target_link_libraries(first_form_cpp PRIVATE tactik::ui_cpp)
if(MSVC)
    target_compile_options(first_form_cpp PRIVATE /utf-8)
endif()
```

The exported C++ target carries the C++14 requirement. Configure in the new directory, substituting your SDK prefix.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk
cmake --build build
./build/first_form_cpp
```

On Windows, use a developer prompt for the SDK architecture, add `-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` for the Release SDK, and launch `build/first_form_cpp.exe`. Use `MultiThreadedDebug` with a Debug SDK.

## 2. Trace the component references

1. Construct `tactik::application app` and check it before calling `app.create_window_utf8`. The application outlives the window.
2. Call `window.root().padding(20).gap(12)` to configure the root. `root.create_utf8<tactik::edit_line>(...)` returns a typed reference to a child owned by the window. Check each reference, then call `tkui_set_labelled_by(input.get(), prompt.get())` so screen readers can announce the field's label. The borrowed handles from `get()` remain owned by the form.
3. The edit handler captures the output reference by value. On `TKUI_EDITING_FINISHED`, it copies the borrowed event text to the output label with `tactik::utf8::set_text`. Capturing a reference to a widget this way does not extend the widget's lifetime.
4. The close handler captures the window owner by reference. In the example the owner stays in scope throughout `app.run()`. Check both `on_event` results before showing the window.
5. Call `window.show()` and return `app.run()`. The stack owners release their resources when control leaves `main`.

## 3. Try it

Type a different value and press Enter. Check the output label, then close the form using the button. To extend the scene, use the same parent to create a second label before showing the window. For a larger example, follow the C++ gallery from its window owner to the controls that each page constructs. [C++ gallery](../examples/gallery_cpp/demo_cpp.cpp) · [Typed components](../include/tactik/tkui_components.hpp) · [Component gallery](components.md)
