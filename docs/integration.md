# Application integration

## Themes and component styles

Call `tkui_app_set_preset` after creating the application to use a built-in palette. Pass `TKUI_THEME_MODE_SYSTEM` to select the platform's light or dark preference, or use an explicit mode for a fixed preview. A custom application theme uses `tkui_app_set_theme` or `tkui_app_set_theme_utf8`. Copy a preset before modifying its values so the other colors, metrics and font options stay populated.

The following statements apply the Tactical preset and round one existing widget. Place them inside an application function with live `app` and `button` handles on the UI thread.

```c
tkui_status status = tkui_app_set_preset(app, TKUI_THEME_TACTICAL, TKUI_THEME_MODE_SYSTEM);
if (status == TKUI_OK)
{
    tkui_style style = tkui_get_style(button);
    style.override_mask |= TKUI_STYLE_RADIUS;
    style.radius = 8;
    status = tkui_set_style(button, &style);
}
```

Handle the returned status before showing the window. Clear a flag from `override_mask` and reapply the style to return that property to the theme. Use the semantic `control_border` color for input boundaries. System high-contrast colors take priority. The Theme Designer can preview both light and dark palettes and export C99 or C++14 source. [Theme Designer](../examples/theme_designer/readme.md) · [Theme and style contracts](../include/tactik/tui.h)

![Theme Designer updating the live preview and selecting a source export language](../examples/theme_designer/demo.gif)

### Sprite themes

The current palette, font and layout come from the code theme. Sprite regions replace
individual parts of the drawing, such as a button body, a checkbox indicator or a
progress bar track.

The C99 example applies the embedded Classic atlas with a matching light or dark palette.
The C++14 example loads a PNG atlas and a region map from disk. Both let you switch
between the atlas and the palette's default drawing while the preview is open.
[Embedded atlas example](../examples/sprite_theme_c/readme.md) ·
[File-backed atlas example](../examples/sprite_theme_cpp/readme.md)

The library embeds Sample and both appearances of Classic. Get a descriptor with
`tkui_sprite_theme_sample` or `tkui_sprite_theme_classic` and pass it to
`tkui_app_set_sprite_theme`. For Classic, pass zero for a light palette and nonzero
for a dark palette. Apply the matching atlas when the application changes appearance.

```c
const tkui_sprite_theme sprites = tkui_sprite_theme_classic(0);
tkui_status status = tkui_app_set_sprite_theme(app, &sprites);
```

In C++14, use `tactik::sample_sprite_theme()` or `tactik::classic_sprite_theme(dark)`
with `application::sprite_theme`. The built-in descriptors borrow immutable PNG bytes
and region tables that remain valid for the lifetime of the program.

Sample uses dark button sprites. The galleries set a light caption color on the enabled
preview buttons with `TKUI_STYLE_TEXT`.

To author a theme independently of the application code, draw the component states in an
atlas and write their regions in a UTF-8 text map. Start the map with `TactikUI Sprites 1`.
Optionally set the source DPI with `dpi 96`. Each subsequent row contains the widget kind,
drawing part, state, source rectangle as `x y width height`, and nine-slice insets as
`left top right bottom`. Use lowercase names with underscores, such as `repeat_button`.
Combine state flags with `+`, as in `checked+hover`. Blank lines and comments starting
with `#` are accepted. [Sample atlas](../assets/sprites/sprite_theme_atlas.png) ·
[Sample map](../assets/sprites/sprite_theme_atlas.tksprites)

```c
tkui_status status = tkui_app_load_sprite_theme_file_utf8(
    app, "sprite_theme_atlas.png", "sprite_theme_atlas.tksprites");
```

C++ applications can use `application::load_sprite_theme` with the same two UTF-8 paths.
To embed an atlas instead, pass your encoded image bytes and region table to
`tkui_app_set_sprite_theme` in C or `application::sprite_theme` in C++. This example uses
the first three 16 × 16 pixel cells from the sample atlas for a Button. Here `atlas` and
`atlas_size` are the bytes and byte count, and `app` is the live application on its UI thread.

```c
const tkui_sprite_region regions[] = {
    { TKUI_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_NORMAL, { 0, 0, 16, 16 }, 5, 5, 5, 5 },
    { TKUI_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_HOVER, { 16, 0, 16, 16 }, 5, 5, 5, 5 },
    { TKUI_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_PRESSED, { 32, 0, 16, 16 }, 5, 5, 5, 5 }
};
const tkui_sprite_theme sprites = { atlas,
                                   atlas_size,
                                   regions,
                                   sizeof(regions) / sizeof(regions[0]),
                                   96 };
tkui_status status = tkui_app_set_sprite_theme(app, &sprites);
```

Each region identifies a widget kind, drawing part and state. Coordinates and the four
left, top, right and bottom insets use pixels in the source image. Nine-slice rendering
preserves the corners, stretches the edges along one axis and scales the center to fill
the space. The atlas DPI controls how large the insets appear at the window's DPI. Set
it to 96 for a standard-resolution asset or 192 for its double-resolution version.

Use an ordinary state as the base for its hover and pressed sprites. Checked, mixed and
disabled appearances can have their own regions. Missing regions use the available
base appearance or the code-defined drawing. The code theme also supplies captions,
focus cues and high-contrast rendering. Choose sprite colors that contrast with the
active palette's text. An explicit widget background, border or radius switches that
widget to code-defined drawing.

| Drawing part | Widgets |
| --- | --- |
| `body` | Button family, Badge, EditLine, ComboBox, NumberBox, Label, Window, ColumnLayout, RowLayout, GridLayout and FormLayout |
| `track` | Slider, ProgressBar and ToggleSwitch |
| `thumb` | Slider and ToggleSwitch |
| `fill` | Slider and ProgressBar |
| `indicator` | Checkbox and RadioButton |

The application decodes the atlas and copies the region table before the call returns.
Check the result and pass `NULL` to clear the sprite atlas at runtime. The **Sprite theme**
tab in both galleries shows the atlas alongside the rendered controls. Select
**Sample sprites** to try the eight-region example.
[Public API](../include/tactik/tui.h)

![C++14 gallery rendering the sprite atlas, compact and wide buttons, and a progress bar](media/sprite-theme.png)

#### Classic sprites

Select **Classic sprites** in the gallery's **Component skin** list. The theme uses raised
button faces and recessed fields inspired by classic Windows controls. Its 192-DPI atlases
give corners, check marks and radio indicators smooth edges. Sliders and progress bars
retain their track outlines as the fill grows. The gallery applies the skin across the
application and switches atlases with the light and dark appearance.
[Dark gallery preview](media/classic-sprites-dark.png)

![C99 gallery displaying the Classic sprite theme on buttons, fields and progress controls](media/classic-sprites.png)

The source atlases and shared region map can be used as starting points for custom skins.
[Light atlas](../assets/sprites/classic_sprite_light.png) ·
[Dark atlas](../assets/sprites/classic_sprite_dark.png) ·
[Region map](../assets/sprites/classic_sprite_theme.tksprites)

## Virtual ListView data

Attach a `tkui_list_view_data_source_utf8` with `tkui_list_view_set_data_source_utf8`. Implement `get_count`, `get_id`, `find_id` and `get_text`. Keep each nonzero row ID stable across reordering and filtering. `find_id` maps an ID back to its current index or returns `-1` for a missing row. Keep the borrowed context alive while the source is attached, and keep each borrowed cell string valid until the next source callback.

Update the backing model on the UI thread. Call `tkui_list_view_refresh_data` after a change to row count or ordering, or use `tkui_list_view_invalidate_rows` after changing the displayed text of existing rows. The C gallery's Data Source page demonstrates stable IDs, filtering and targeted invalidation with calculated rows. [Data Source example](../examples/gallery_c/demo_list_source_view.h) · [UTF-8 callback contracts](../include/tactik/tkui_utf8_types.h)

The accessibility provider reports the total row count and exposes the visible rows. Each row
uses the first logical cell as its name. Within a row, clients can read the cells in visual
column order. Each cell reports its text and column heading. Rows that remain visible retain
their accessible identity and their cell identities across row and column reordering.
Screen readers can select a visible row through its source ID. The **Show next rows** and
**Show previous rows** actions page the viewport and preserve selection.

![The Data Source page displaying virtual rows and its model controls](media/data-source-light.png)

## Dialogs and accessible forms

Use the owner window when opening a dialog so modality and focus restoration follow the user's application. With a custom dialog, `tkui_window_show_dialog` returns the result after it closes. For an asynchronous dialog, register a `TKUI_DIALOG_FINISHED` handler before calling `tkui_window_show_dialog_async`. For native file selection use `tkui_file_dialog_show_utf8`, and distinguish cancellation from a failure using the dialog result and the application status. [Dialog contracts](../include/tactik/tkui_utf8_types.h) · [Dialogs page and examples](components.md#dialog-services)

Give each editable field a visible label and associate it with `tkui_set_labelled_by(input, label)`. Use `tkui_set_validation_error_utf8` to publish a validation message. Verify keyboard focus and the announced name and error on real target systems. The C and C++ form examples show a labelled EditLine and keyboard submission. [First C form](tutorial-c.md) · [First C++ form](tutorial-cpp.md) · [Accessibility tests](testing.md)

TreeView publishes the expanded hierarchy with item names, levels, selection and branch
actions. TabView publishes selectable tab headers and the active content panel. CodeEditor
exposes its multiline value, logical text lines, the primary selection and read-only state.
Accessibility clients can navigate the text and change the primary selection. Replacing the
document through an accessibility client uses the editor's undo history.

![The C gallery's dialog controls](media/dialogs-light.png)
