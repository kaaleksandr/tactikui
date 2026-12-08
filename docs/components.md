# UI components

The public API defines 44 widget kinds. This guide groups them by task and also covers virtual list data, tooltips and dialog services. Each pair shows the same C gallery page rendered by Tactik UI with the Blue preset. Open a thumbnail for the full-size image. [Widget kinds and contracts](../include/tactik/tui.h) · [Run the gallery](../README.md#build-and-run)

## Window and layout

- **Window** — Owns a top-level SDL window and its widget tree. Client dimensions use device-independent pixels.
- **ColumnLayout** — Stacks its children vertically.
- **RowLayout** — Places children side by side.
- **Spacer** — Absorbs available space along the layout axis.
- **Label** — Displays text, with optional selection, alignment and ellipsis.
- **Badge** — Shows a short status such as Success or Warning.
- **ProgressBar** — Fills a track to show completion.
- **ProgressSpinner** — Shows circular progress or an indeterminate activity indicator.
- **TabView** — Hosts a tab strip and switches its visible page.
- **TabViewItem** — Pairs a tab header with a page of child widgets.

| Light | Dark |
| --- | --- |
| [![Window and layout, light theme](media/overview-light.png)](media/overview-light.png) | [![Window and layout, dark theme](media/overview-dark.png)](media/overview-dark.png) |

## Charts

**Chart** plots lines, areas, and grouped or stacked columns on a shared numeric scale. Every
series supplies one value per category, and `NaN` leaves a gap. Optional UTF-8 category labels and
series names appear along the horizontal axis and in the legend. The chart skips labels when they
would overlap. Line and area curves pass through the original samples and stay within the values
of each segment.

Choose `TKUI_CHART_AREA` to fill between the line and zero wherever two adjacent categories have
values. An isolated value still gets a marker. The chart includes zero in its numeric range and
draws the fills beneath the lines and columns, so area series can share the plot with either type.

Hover over the plot to see the available values for a category. Color markers connect each value
in the tooltip to its series in the plot. Click a category to pin its values, and click it again
to unpin. With the chart focused, Left and Right move between categories, Home and End jump to
the ends, Enter or Space toggles the pin, and Escape dismisses the details. The highlight
follows the system animation preference.

Use `tkui_chart_set_pinned_category` or `chart::pinned_category(index)` to pin details from another
control while keeping focus there. Read a pin with `tkui_chart_get_pinned_category` or
`chart::pinned_category()`. Indices start at zero, and `-1` represents no pin. Replacing the data
clears the selection.

Use `tkui_chart_set_visible_categories` or `chart::visible_categories(first, count)` to zoom or pan
by choosing a contiguous range on the category axis. The numeric scale and reference guides
keep their original values, and pinned indices keep referring to the full data set. Left, Right,
Home and End navigate the visible categories. Pass zero for both arguments to show the full data set.
With the chart focused, Shift+Left and Shift+Right pan by one category, Shift+Up and Shift+Down
zoom around the pinned category or the middle of the view, and Shift+Home shows all categories.
Hold Ctrl while scrolling inside the plot to zoom around the pointer. Hold Shift to pan within
the zoomed range. Regular wheel scrolling continues to scroll the enclosing page.

Use `tkui_chart_set_axis_highlight` or `chart::axis_highlight()` to show a center line, a band
across the whole category or no highlight. The selection and tooltip work in all three modes.
`tkui_chart_set_reference_line` and `chart::reference_line()` add a dashed horizontal guide,
optionally named, for a benchmark or threshold. The guide keeps its value when the data changes
and appears whenever that value is in the numeric range. Pass `NaN` with no label to clear it.

Use `tkui_chart_set_reference_bands` or `chart::reference_bands()` to shade up to eight numeric
ranges behind the data. A band has lower and upper bounds and can use a custom color. Bands are
clipped to the current range and remain configured when the data changes. Pass a null pointer
and a count of zero to clear them. High contrast uses a sparse pattern in the system colors.

Create a chart with `tkui_chart_utf8` or the C++ `chart()` factory. Replace the data with
`tkui_chart_set_data` or `chart::data()`. Pass an accessible name at creation to summarize the data
for screen readers.

Use `tkui_chart_set_data_with_stacks` or `chart::data_with_stacks()` to pass one stack ID per series.
Columns with the same nonzero ID share a slot. Use zero for standalone columns, lines and areas. Within
each category, positive and negative values accumulate separately from zero in series order.
The axis includes the stack totals, and the tooltip shows the individual values. The chart copies
the values and captions. [Standalone chart example](../examples/chart/readme.md) · [C gallery](../examples/gallery_c/demo_view.h) · [C++ gallery](../examples/gallery_cpp/demo_cpp.cpp)

| Light | Dark |
| --- | --- |
| [![Reference bands, columns and area series in the light theme](media/charts-light.png)](media/charts-light.png) | [![Reference bands, columns and area series in the dark theme](media/charts-dark.png)](media/charts-dark.png) |

## Buttons

- **Button** — Runs a command when activated.
- **RepeatButton** — Repeats a command while held.
- **HyperlinkButton** — Displays a navigation action as a link.
- **DropDownButton** — Opens a command menu.
- **SplitButton** — Offers a primary command and a separate menu arrow.
- **ToggleSplitButton** — Combines a persistent checked state with a menu.
- **ToggleButton** — Keeps its pressed state until the next activation.

| Light | Dark |
| --- | --- |
| [![Buttons, light theme](media/buttons-light.png)](media/buttons-light.png) | [![Buttons, dark theme](media/buttons-dark.png)](media/buttons-dark.png) |

## Text entry and validation

- **EditLine** — Edits one line of text with a caret, selection, clipboard, undo and IME composition. The validation page associates an error message with the field.

| Light | Dark |
| --- | --- |
| [![Text entry and validation, light theme](media/validation-light.png)](media/validation-light.png) | [![Text entry and validation, dark theme](media/validation-dark.png)](media/validation-dark.png) |

## Check boxes and radio groups

- **CheckBox** — Represents a checked, unchecked or mixed state.
- **RadioButton** — Selects one option within a group.

| Light | Dark |
| --- | --- |
| [![Check boxes and radio groups, light theme](media/choices-light.png)](media/choices-light.png) | [![Check boxes and radio groups, dark theme](media/choices-dark.png)](media/choices-dark.png) |

## Switches

- **ToggleSwitch** — Changes an on/off setting and displays the current state.

| Light | Dark |
| --- | --- |
| [![Switches, light theme](media/toggles-light.png)](media/toggles-light.png) | [![Switches, dark theme](media/toggles-dark.png)](media/toggles-dark.png) |

## Selecting from a list

| When the user needs to… | Component | Capabilities |
| --- | --- | --- |
| Pick one value in a compact field | ComboBox | A popup of choices, keyboard search and a placeholder. Editable mode also accepts typed text and supports inline completion. |
| See the choices and select rows directly | ListBox | One text column, keyboard search and four selection modes. |
| Compare or edit fields across rows | ListView | Switch between a one-column list and a table with headers. Enable sorting, column resizing, reordering and inline editing as needed. |
| Browse a large application-owned data set | ListView with a data source | Fetch visible cells on demand and track rows by stable ID across sorting and filtering. |

ListBox and ListView share the same selection modes. **Single** selects one row.
**Multiple** toggles rows with a click or Space. **Extended** uses Ctrl+click to toggle individual
rows, Shift to select a range and Ctrl+Shift to add a range. **None** allows keyboard navigation
without selecting rows. Open **Combo & ListBox → ListBox** in either gallery to compare two modes
side by side. [ListBox example](../examples/list_box/readme.md) · [ListView example](../examples/list_view/readme.md)

In C++, both list types provide `hit_test(x, y)`, `get_item_rect(index, bounds)` and
`get_cell_rect(index, column, bounds)`. Coordinates are physical pixels relative to the list's
top-left corner. Use column zero for a ListBox. The corresponding `tkui_list_view_hit_test`,
`tkui_list_view_get_item_rect` and `tkui_list_view_get_cell_rect` functions accept either
widget in C. [C API](../include/tactik/tui.h) · [Typed C++ API](../include/tactik/tkui_components.hpp)

| Light | Dark |
| --- | --- |
| [![Selecting from a list, light theme](media/combo-list-light.png)](media/combo-list-light.png) | [![Selecting from a list, dark theme](media/combo-list-dark.png)](media/combo-list-dark.png) |

## Numeric entry

- **NumberBox** — Edits a bounded number with step buttons and optional expression evaluation.

| Light | Dark |
| --- | --- |
| [![Numeric entry, light theme](media/number-light.png)](media/number-light.png) | [![Numeric entry, dark theme](media/number-dark.png)](media/number-dark.png) |

## Sliders

- **Slider** — Selects a value by moving a thumb. The gallery compares orientation, direction and commit behavior.

| Light | Dark |
| --- | --- |
| [![Sliders, light theme](media/sliders-light.png)](media/sliders-light.png) | [![Sliders, dark theme](media/sliders-dark.png)](media/sliders-dark.png) |

## Ratings

- **RatingControl** — Accepts a star rating and displays fractional values.

| Light | Dark |
| --- | --- |
| [![Ratings, light theme](media/rating-light.png)](media/rating-light.png) | [![Ratings, dark theme](media/rating-dark.png)](media/rating-dark.png) |

## Images and animation

- **PictureBox** — Displays a decoded image from memory or a file. The portable decoder accepts PNG, JPEG, BMP and GIF.
- **GifAnimation** — Advances GIF frames according to their delays and supports playback controls.

| Light | Dark |
| --- | --- |
| [![Images and animation, light theme](media/pictures-light.png)](media/pictures-light.png) | [![Images and animation, dark theme](media/pictures-dark.png)](media/pictures-dark.png) |

## Tables

In ListView details mode, each cell belongs to a logical column. Reordering headers changes
their display positions, so code that reads or edits a cell can keep using its original column
index. [C gallery](../examples/gallery_c/demo_list_view.h) · [C++ gallery](../examples/gallery_cpp/cpp_gallery_models_list.hpp)

| Light | Dark |
| --- | --- |
| [![Tables, light theme](media/list-light.png)](media/list-light.png) | [![Tables, dark theme](media/list-dark.png)](media/list-dark.png) |

## Virtual data

A virtual ListView gets its row count, stable IDs and cell text from application callbacks.
Supply a search callback for keyboard and exact-text searches, a sort callback for sorting,
and an edit writer to save inline edits. Refresh the source after rows move or the count changes.
Invalidate a range of rows when only their displayed values change. [Source integration](integration.md#virtual-listview-data) · [C++ gallery](../examples/gallery_cpp/cpp_gallery_models_source.hpp)

| Light | Dark |
| --- | --- |
| [![Virtual data, light theme](media/data-source-light.png)](media/data-source-light.png) | [![Virtual data, dark theme](media/data-source-dark.png)](media/data-source-dark.png) |

## Trees

- **TreeView** — Displays hierarchical nodes with stable IDs, expansion, selection and inline editing.

| Light | Dark |
| --- | --- |
| [![Trees, light theme](media/tree-light.png)](media/tree-light.png) | [![Trees, dark theme](media/tree-dark.png)](media/tree-dark.png) |

## Scrolling

- **ScrollView** — Clips oversized content and scrolls it on either axis. Scrollbars appear when needed.

| Light | Dark |
| --- | --- |
| [![Scrolling, light theme](media/scroll-light.png)](media/scroll-light.png) | [![Scrolling, dark theme](media/scroll-dark.png)](media/scroll-dark.png) |

## Calendars

- **Calendar** — Selects a Gregorian date in a month grid.

| Light | Dark |
| --- | --- |
| [![Calendars, light theme](media/calendar-light.png)](media/calendar-light.png) | [![Calendars, dark theme](media/calendar-dark.png)](media/calendar-dark.png) |

## Date and time fields

- **CalendarDatePicker** — Opens a calendar from a compact date field.
- **DatePicker** — Edits a date through separate fields.
- **TimePicker** — Edits a time of day to the nearest minute.

| Light | Dark |
| --- | --- |
| [![Date and time fields, light theme](media/date-time-light.png)](media/date-time-light.png) | [![Date and time fields, dark theme](media/date-time-dark.png)](media/date-time-dark.png) |

## Menus

- **MenuBar** — Presents top-level commands and submenus with keyboard navigation.
- **MenuFlyout** — Displays an anchored popup with commands, separators and checked or radio items. The Show menu button opens the flyout.

| Light | Dark |
| --- | --- |
| [![Menus, light theme](media/menus-light.png)](media/menus-light.png) | [![Menus, dark theme](media/menus-dark.png)](media/menus-dark.png) |

## Navigation paths

- **BreadcrumbBar** — Displays a path as selectable segments. An overflow menu exposes hidden ancestors.

| Light | Dark |
| --- | --- |
| [![Navigation paths, light theme](media/breadcrumbs-light.png)](media/breadcrumbs-light.png) | [![Navigation paths, dark theme](media/breadcrumbs-dark.png)](media/breadcrumbs-dark.png) |

## Grid and form layouts

- **GridLayout** — Arranges children in explicit rows and columns, including spanned cells.
- **FormLayout** — Aligns labels in a shared column beside their fields.

| Light | Dark |
| --- | --- |
| [![Grid and form layouts, light theme](media/layout-light.png)](media/layout-light.png) | [![Grid and form layouts, dark theme](media/layout-dark.png)](media/layout-dark.png) |

## Resizable panes

- **Splitter** — Separates two panes with a draggable, keyboard-adjustable divider.

| Light | Dark |
| --- | --- |
| [![Resizable panes, light theme](media/splitter-light.png)](media/splitter-light.png) | [![Resizable panes, dark theme](media/splitter-dark.png)](media/splitter-dark.png) |

## Command bars

- **ToolBar** — Groups buttons and separators and moves eligible commands into an overflow menu.

| Light | Dark |
| --- | --- |
| [![Command bars, light theme](media/toolbar-light.png)](media/toolbar-light.png) | [![Command bars, dark theme](media/toolbar-dark.png)](media/toolbar-dark.png) |

## Code editing

- **CodeEditor** — Edits a multiline UTF-8 document with syntax highlighting, multiple carets, folding, diagnostics and search.

| Light | Dark |
| --- | --- |
| [![Code editing, light theme](media/editor-light.png)](media/editor-light.png) | [![Code editing, dark theme](media/editor-dark.png)](media/editor-dark.png) |

## Dialog services

- **Window and content dialogs** — Present owned modal or asynchronous windows and receive the chosen action.
- **Message and file dialogs** — Use platform services to show messages and select files. The platform controls the appearance of native dialogs.
- **Color and font dialogs** — Use shared themed controls to choose a color or preview font settings.

| Light | Dark |
| --- | --- |
| [![Dialog services, light theme](media/dialogs-light.png)](media/dialogs-light.png) | [![Dialog services, dark theme](media/dialogs-dark.png)](media/dialogs-dark.png) |

## Interaction and tooltips

- **Tooltip** — Attaches help text to a widget and shows it on pointer hover.
- **Input events** — The gallery links editing, selection and activation to visible state changes.

| Light | Dark |
| --- | --- |
| [![Interaction and tooltips, light theme](media/input-light.png)](media/input-light.png) | [![Interaction and tooltips, dark theme](media/input-dark.png)](media/input-dark.png) |

Hovering over the overview slider shows its range and keyboard increments.

| Light | Dark |
| --- | --- |
| [![Slider tooltip, light theme](media/tooltip-light.png)](media/tooltip-light.png) | [![Slider tooltip, dark theme](media/tooltip-dark.png)](media/tooltip-dark.png) |

