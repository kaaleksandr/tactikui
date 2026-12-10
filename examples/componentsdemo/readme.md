# Neumorphic Components Demo

`componentsdemo` is an interactive C99 showcase for Tactik UI's Neumorphic preset. The light
palette pairs warm cream surfaces with deep teal accents. The dark palette pairs charcoal
surfaces with brighter teal. Raised controls and recessed fields share the same directional
lighting. In high contrast, Tactik UI uses system colors and flat surfaces.

![Neumorphic components demo running in light mode](demo-light.png)

![Neumorphic components demo running in dark mode](demo-dark.png)

## Run

Build the GUI from the repository root, then run `build/x86/componentsdemo.exe` on Windows or
`build/sdl/componentsdemo` on Linux. For a standalone build, use `examples/componentsdemo/build.cmd`
on Windows or `sh examples/componentsdemo/build.sh` on Linux. [Platform build instructions](../../README.md#build-and-run)

The demo opens in light mode. Use its appearance controls or pass `--dark` or `--system` at
launch. Change a field or slider, explore the navigation and try the confirmation action.

## Use the preset in your application

After creating a `tkui_app`, apply the preset and check the returned `tkui_status`.

```c
tkui_status status = tkui_app_set_preset(app, TKUI_THEME_NEUMORPHIC, TKUI_THEME_MODE_SYSTEM);
```

Use `TKUI_THEME_MODE_LIGHT` or `TKUI_THEME_MODE_DARK` to select an explicit appearance.
C++14 exposes the preset as `tactik::theme_presets::neumorphic`. Both main galleries include
Neumorphic in their preset picker. [Demo source](componentsdemo.c) · [Component catalog](../../docs/components.md)
