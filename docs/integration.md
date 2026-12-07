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

## Virtual ListView data

Attach a `tkui_list_view_data_source_utf8` with `tkui_list_view_set_data_source_utf8`. Implement `get_count`, `get_id`, `find_id` and `get_text`. Keep each nonzero row ID stable across reordering and filtering. `find_id` maps an ID back to its current index or returns `-1` for a missing row. Keep the borrowed context alive while the source is attached, and keep each borrowed cell string valid until the next source callback.

Update the backing model on the UI thread. Call `tkui_list_view_refresh_data` after a change to row count or ordering, or use `tkui_list_view_invalidate_rows` after changing the displayed text of existing rows. The C gallery's Data Source page demonstrates stable IDs, filtering and targeted invalidation with calculated rows. [Data Source example](../examples/gallery_c/demo_list_source_view.h) · [UTF-8 callback contracts](../include/tactik/tkui_utf8_types.h)

![The Data Source page displaying virtual rows and its model controls](media/data-source-light.png)

## Dialogs and accessible forms

Use the owner window when opening a dialog so modality and focus restoration follow the user's application. With a custom dialog, `tkui_window_show_dialog` returns the result after it closes. For an asynchronous dialog, register a `TKUI_DIALOG_FINISHED` handler before calling `tkui_window_show_dialog_async`. For native file selection use `tkui_file_dialog_show_utf8`, and distinguish cancellation from a failure using the dialog result and the application status. [Dialog contracts](../include/tactik/tkui_utf8_types.h) · [Dialogs page and examples](components.md#dialog-services)

Give each editable field a visible label and associate it with `tkui_set_labelled_by(input, label)`. Use `tkui_set_validation_error_utf8` to publish a validation message. Verify keyboard focus and the announced name and error on real target systems. The C and C++ form examples show a labelled EditLine and keyboard submission. [First C form](tutorial-c.md) · [First C++ form](tutorial-cpp.md) · [Accessibility tests](testing.md)

![The C gallery's dialog controls](media/dialogs-light.png)
