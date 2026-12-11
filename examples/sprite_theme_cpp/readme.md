# Sprite Theme from Files in C++14

Pass a PNG atlas and a matching `.tksprites` region map to `application::load_sprite_theme`.
The commands below use the Classic light atlas with the preview's light palette.

Clear **Use atlas from files** to call `application::sprite_theme(nullptr)` and see the
palette's default drawing. Check the box again to reload both files and see any saved
changes to the atlas or map. If a reload fails, the checkbox stays clear and the
application reports the error in the terminal.

![The C++14 preview running with the Classic light atlas loaded from disk](preview.png)

Run these commands from this example's directory. Quote file paths that contain spaces.

**Linux**

```sh
sh ./build.sh
../../build/examples/linux/sprite_theme_cpp/sprite_theme_cpp \
    ../../assets/sprites/classic_sprite_light.png \
    ../../assets/sprites/classic_sprite_theme.tksprites
```

**Windows x86**

```powershell
.\build.cmd
..\..\build\examples\x86\sprite_theme_cpp\sprite_theme_cpp.exe `
    ..\..\assets\sprites\classic_sprite_light.png `
    ..\..\assets\sprites\classic_sprite_theme.tksprites
```

[C++14 source](sprite_theme_cpp.cpp) · [Light atlas](../../assets/sprites/classic_sprite_light.png) · [Region map](../../assets/sprites/classic_sprite_theme.tksprites) · [Sprite theme guide](../../docs/integration.md#sprite-themes) · [SDK builds](../../docs/sdk.md#build-examples-against-the-sdk)
