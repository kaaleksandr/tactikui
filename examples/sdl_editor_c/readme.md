# Low-level SDL Text Input in C99

Edit text in the two fields, press Tab to move between them and press F6 to switch themes. The C99 entry point uses Tactik UI's low-level text, input and rendering APIs with the SDL backend. [Scene implementation](../shared/sdl_editor_view.h)

![Demo of Low-level SDL Text Input in C99](demo.gif)

[Entry point](sdl_editor_c.c)

Run these commands from the example's directory.

**Linux**

```sh
./build.sh
../../build/examples/linux/sdl_editor_c/sdl_editor_c
```

**Windows x86**

```powershell
.\build.cmd
..\..\build\examples\x86\sdl_editor_c\sdl_editor_c.exe
```

[Dependencies and example catalog](../readme.md#build-and-run)
