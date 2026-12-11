# Low-level SDL Text Input in C++14

Enter and select text, press Tab to move to the next field and press F6 to switch themes. The C++14 entry point runs the shared scene using Tactik UI's low-level text, input and rendering APIs with the SDL backend. [Scene implementation](../shared/sdl_editor_view.h)

![Demo of Low-level SDL Text Input in C++14](demo.gif)

[Entry point](sdl_editor_cpp.cpp)

Run these commands from the example's directory.

**Linux**

```sh
./build.sh
../../build/examples/linux/sdl_editor_cpp/sdl_editor_cpp
```

**Windows x86**

```powershell
.\build.cmd
..\..\build\examples\x86\sdl_editor_cpp\sdl_editor_cpp.exe
```

[Dependencies and example catalog](../readme.md#build-and-run)
