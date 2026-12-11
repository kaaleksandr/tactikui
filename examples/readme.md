# Tactik UI Examples

Each component runs in its own window. Its directory contains the C99 source and instructions that describe what to try and what to expect. The galleries and applications below show how to combine components.

## Build and Run

For an installed GUI package, use the [SDK example build](../docs/sdk.md#build-examples-against-the-sdk). The commands in the rest of this section are for a source checkout.

Each application has its own entry point, CMake project and two build scripts. Install the [dependencies for your platform](../README.md#build-and-run), then open the directory for the example you want to run. The script builds the application and its dependencies. Running the script again reuses that application's build cache.

For example, to run the slider on Linux, use the following commands.

```sh
cd examples/slider
./build.sh
../../build/examples/linux/slider/example_slider
```

On Windows x86, use the following commands.

```powershell
cd examples/slider
.\build.cmd
..\..\build\examples\x86\slider\example_slider.exe
```

The scripts use the library and shared files from this repository. Pass additional CMake configuration options as arguments to the script. To build all examples in one pass, use the [commands from the repository root](../README.md#build-and-run).

Each component application accepts `--smoke` to open and close its window automatically. To check all component examples, run `ctest --test-dir build/x86 -R "^example_.*_construction$" --output-on-failure`, substituting your build directory.

## Components

### Windows and Layout

- [Application Window](./window/readme.md) (`TKUI_WINDOW`)
- [Column Layout](./column_layout/readme.md) (`TKUI_COLUMN_LAYOUT`)
- [Row Layout](./row_layout/readme.md) (`TKUI_ROW_LAYOUT`)
- [Flexible Spacer](./spacer/readme.md) (`TKUI_SPACER`)
- [Grid Layout](./grid_layout/readme.md) (`TKUI_GRID_LAYOUT`)
- [Form Layout](./form_layout/readme.md) (`TKUI_FORM_LAYOUT`)
- [Scroll View](./scroll_view/readme.md) (`TKUI_SCROLL_VIEW`)
- [Splitter](./splitter/readme.md) (`TKUI_SPLITTER`)

### Actions and Commands

- [Action Button](./button/readme.md) (`TKUI_BUTTON`)
- [Repeat Button](./repeat_button/readme.md) (`TKUI_REPEAT_BUTTON`)
- [Hyperlink Button](./hyperlink_button/readme.md) (`TKUI_HYPERLINK_BUTTON`)
- [Drop-down Button](./drop_down_button/readme.md) (`TKUI_DROP_DOWN_BUTTON`)
- [Split Button](./split_button/readme.md) (`TKUI_SPLIT_BUTTON`)
- [Toggle Button](./toggle_button/readme.md) (`TKUI_TOGGLE_BUTTON`)
- [Toggle Split Button](./toggle_split_button/readme.md) (`TKUI_TOGGLE_SPLIT_BUTTON`)
- [Menu Bar](./menu_bar/readme.md) (`TKUI_MENU_BAR`)
- [Context Menu](./menu_flyout/readme.md) (`TKUI_MENU_FLYOUT`)
- [Toolbar](./tool_bar/readme.md) (`TKUI_TOOL_BAR`)

### Input and Selection

- [Text Input and Validation](./edit_line/readme.md) (`TKUI_EDIT_LINE`)
- [Checkbox](./checkbox/readme.md) (`TKUI_CHECKBOX`)
- [Radio Button Group](./radio_button/readme.md) (`TKUI_RADIO_BUTTON`)
- [Toggle Switch](./toggle_switch/readme.md) (`TKUI_TOGGLE_SWITCH`)
- [Number Box](./number_box/readme.md) (`TKUI_NUMBER_BOX`)
- [Slider](./slider/readme.md) (`TKUI_SLIDER`)
- [Star Rating](./rating_control/readme.md) (`TKUI_RATING_CONTROL`)

### Lists

- [Combo Box](./combo_box/readme.md) (`TKUI_COMBO_BOX`) opens a dropdown for choosing a value.
- [Multi-select List Box](./list_box/readme.md) (`TKUI_LIST_BOX`) keeps the choices visible for individual or range selection.
- [List View](./list_view/readme.md) (`TKUI_LIST_VIEW`) presents a task table with sortable, resizable columns. The galleries also demonstrate a [virtual ListView](../docs/components.md#virtual-data) with a million rows.

### Date and Time

- [Calendar](./calendar/readme.md) (`TKUI_CALENDAR`)
- [Calendar Date Picker](./calendar_date_picker/readme.md) (`TKUI_CALENDAR_DATE_PICKER`)
- [Date Picker](./date_picker/readme.md) (`TKUI_DATE_PICKER`)
- [Time Picker](./time_picker/readme.md) (`TKUI_TIME_PICKER`)

### Data and Navigation

- [Charts](./chart/readme.md) (`TKUI_CHART`)
- [Tree View](./tree_view/readme.md) (`TKUI_TREE_VIEW`)
- [Tab View](./tab_view/readme.md) (`TKUI_TAB_VIEW`)
- [Tab Page](./tab_view_item/readme.md) (`TKUI_TAB_VIEW_ITEM`)
- [Breadcrumb Bar](./breadcrumb_bar/readme.md) (`TKUI_BREADCRUMB_BAR`)
- [Embedded Code Editor](./code_editor/readme.md) (`TKUI_CODE_EDITOR`)

### Text, Status and Media

- [Selectable Label](./label/readme.md) (`TKUI_LABEL`)
- [Status Badge](./badge/readme.md) (`TKUI_BADGE`)
- [Progress Bar](./progress_bar/readme.md) (`TKUI_PROGRESS_BAR`)
- [Progress Spinner](./progress_spinner/readme.md) (`TKUI_PROGRESS_SPINNER`)
- [Picture Box](./picture_box/readme.md) (`TKUI_PICTURE_BOX`)
- [GIF Animation](./gif_animation/readme.md) (`TKUI_GIF_ANIMATION`)

## Galleries and Applications

| Example | Build Target |
| --- | --- |
| [C99 Gallery](gallery_c/readme.md) | `demo_c` |
| [C++14 Gallery](gallery_cpp/readme.md) | `demo_cpp` |
| [Neumorphic Components Demo](componentsdemo/readme.md) | `componentsdemo` |
| [Theme Designer](theme_designer/readme.md) | `theme_designer` |
| [Embedded Sprite Theme in C99](sprite_theme_c/readme.md) | `sprite_theme_c` |
| [Sprite Theme from Files in C++14](sprite_theme_cpp/readme.md) | `sprite_theme_cpp` |
| [First Form in C99](utf8_c/readme.md) | `demo_utf8` |
| [First Form in C++14](utf8_cpp/readme.md) | `demo_cpp_utf8` |
| [C++14 Object API](objects_cpp/readme.md) | `objects_cpp` |
| [Code Pad File Editor](code_view/readme.md) | `code_view` |
| [Public SDL API Application in C99](sdl_app_c/readme.md) | `sdl_public_c` |
| [Public SDL API Application in C++14](sdl_app_cpp/readme.md) | `sdl_public_cpp` |
| [Low-level SDL Text Input in C99](sdl_editor_c/readme.md) | `sdl_editor_c` |
| [Low-level SDL Text Input in C++14](sdl_editor_cpp/readme.md) | `sdl_editor_cpp` |

## End-to-End Scenarios

| Task | Where to Try It |
| --- | --- |
| Form input, validation and submission | [Field with validation](edit_line/readme.md), [UTF-8 form](utf8_c/readme.md), [validation rules and full form submission](gallery_c/demo_validation_view.h) |
| Clipboard, undoing edits, and opening and saving files | [Selectable text](label/readme.md), [Code Pad](code_view/readme.md) |
| Keyboard focus, screen reader labels and tooltips | [Labeled field and submission with Enter](utf8_c/readme.md), [command tooltips](objects_cpp/objects_cpp.cpp) |
| Modal and asynchronous dialogs, file and color pickers | [Dialogs page in the C99 gallery](gallery_c/readme.md) |
| Virtual table and dragging items between views | [Row source](gallery_c/demo_list_source_view.h), [handling drag and drop](gallery_c/demo_data_drag_view.h) |
| Switching themes and saving settings | [Theme selection in C++](objects_cpp/readme.md), [gallery settings](gallery_c/demo_settings.c) |

[Shared files and resources](shared/readme.md)
