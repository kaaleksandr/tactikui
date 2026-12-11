# Embedded Sprite Theme in C99

The preview pairs a light or dark palette with the corresponding embedded Classic atlas.
`tkui_app_set_sprite_theme` applies the descriptor from `tkui_sprite_theme_classic` to
all windows. The application can run using the assets compiled into the library.

Hover over **Toggle me**, press it and release it to see the hover, pressed and checked
states. The disabled toggle and the progress bar show other regions from the same
atlas. Clear **Use Classic sprites** to return to the palette's default drawing.
Check it again to reapply the atlas.

![The C99 preview running with the dark Classic atlas](preview.png)

Run these commands from this example's directory. Omit `--dark` to preview the light atlas.

**Linux**

```sh
sh ./build.sh
../../build/examples/linux/sprite_theme_c/sprite_theme_c --dark
```

**Windows x86**

```powershell
.\build.cmd
..\..\build\examples\x86\sprite_theme_c\sprite_theme_c.exe --dark
```

[C99 source](sprite_theme_c.c) · [Sprite theme guide](../../docs/integration.md#sprite-themes) · [SDK builds](../../docs/sdk.md#build-examples-against-the-sdk)
