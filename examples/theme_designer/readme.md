# Tactik UI Theme Designer

Edit a Tactik UI theme and see it applied to interactive controls in the Theme Preview
window. The editor keeps its own system theme so it stays readable while you experiment.

![Theme Designer changing the accent color in the live preview and switching the source export from C99 to C++14](demo.gif)

## Run

Install the [platform build dependencies](../../README.md#build-and-run), then run these
commands from the repository root on Windows.

```powershell
python tools/build-x86.py --skip-tests
.\build\x86\theme_designer.exe
```

For a standalone build, run `examples/theme_designer/build.cmd` on Windows or
`sh examples/theme_designer/build.sh` on Linux. The executable is
`build/examples/x86/theme_designer/theme_designer.exe` on Windows and
`build/examples/linux/theme_designer/theme_designer` on Linux.

## Edit, save and export

1. Select any light or dark preset and click **Apply preset**, or use **Open theme** to load
   an existing `.tktheme` document.
2. Edit all semantic colors under **Palette**, or open **Type & Layout** to change
   fonts, spacing, control height and corner radius. Select **Neumorphic surfaces** to
   preview soft highlights and inset shadows. The contrast readout shows text on the
   surface, text on the accent and the control border against the surface.
3. Use the spectrum, hue slider, HEX input, RGB fields or custom swatches to pick a color.
   The controls in **Theme Preview** follow the draft. **Cancel** or Escape restores the
   original color. **OK** confirms the change.
4. Click **Save theme** to keep an editable copy. A `.tktheme` file is UTF-8 text with a
   `TactikUI Theme 1` header and one `key=value` line per property. Colors use `#RRGGBB`.
   The optional `surface_effect=neumorphic` property enables the surface effect when loaded.
5. Select **C99** or **C++14**, then click **Copy source**. Paste the generated function into
   a translation unit linked against Tactik UI. Call `apply_custom_theme(app)` after creating
   your application and check its return status.

When system high contrast is enabled, Tactik UI uses the system colors in the preview.
The exported theme contains the values you edited.
