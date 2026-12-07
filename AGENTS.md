# Working on Tactik UI

These conventions apply to source files, headers, tests, examples, scripts and code in documentation.

## Style

- Use Allman braces for functions, methods, constructors, classes, structs, namespaces, conditions, loops, switches and lambdas. Put each brace on its own line, including empty bodies.
- Enclose every conditional and loop body in braces. Start `else`, `catch` and the trailing `while` of a `do` loop on a new line. Put each statement on its own line.
- Indent with four spaces. Separate independent steps with blank lines. Aim for 100 columns and put arguments on separate lines when wrapping a long call.
- Use descriptive names. Use four-space indentation in Python as well. Preserve continuation backslashes in multiline C/C++ macros.
- Formatting changes must preserve behavior, include order and compatibility with C99, C++14 and the Windows 7 x86 target.

## Documentation

Write project documentation in English, including README files, guides and example instructions.
When documenting a user-facing application, component, or workflow, include a screenshot or
animated GIF of it running.

## Comments

Write new and updated comments in English. Document each new or modified function or method, including internal helpers, handlers, tests, examples and scripts. In C and C++, use Doxygen with `@brief`, one `@param` per argument and `@return`. Use equivalent docstrings for Python. Document units, nullability, ownership, errors and special results. For void functions and constructors, state the main effect and absence of a return value. Keep the text current when changing signatures. Explain non-obvious decisions and invariants near the implementation.

## Components and rendering

- Follow the library and demo style, including soft corners, short transitions and visible borders. Use semantic theme sizes and colors. Use `border` for decoration and `control_border` for input boundaries. Respect theme or component radii, geometry, DPI and explicit `tkui_style` overrides in normal mode.
- Reuse the raster code in `src/core/tkui_raster*`, theme logic in `src/core/tkui_theme*` and text engine in `src/platform/tkui_text*`. Apply shared fixes to all affected controls and both galleries.
- Size text using the actual font metrics, DPI and style. Reduce vertical padding when a compact control can fit the line. Preserve vertical centering, horizontal alignment and ellipsis. Clip to the component bounds when necessary. Shrink the font only when explicitly configured.
- Check every preset in light and dark mode, custom styles, disabled controls and high contrast. Built-in themes require at least 4.5:1 contrast for enabled text and 3:1 for input boundaries. Decorative borders may be softer. System colors take precedence in high contrast.
- For hover and pressed states, use the shared 120 ms and 85 ms transitions. Resume from the current state when an action interrupts a transition. Respect Windows animation preferences and high contrast. Run timers only during transitions and clear them on completion, hide, disable and destruction. Deliver input, events and keyboard focus immediately.
- When changing a drawing path, exercise both demos. Check actual rendering at compact sizes, different fonts and padding, ascenders and descenders, alignment and partial repaint. Compare a full line against a tall reference to detect clipping. Test the shared implementation once for wrappers using the same path. Preserve the system caret, selection and text region in native controls.

## Formatting and validation

Use the repository's `.clang-format` with clang-format 16 or newer. Editor defaults live in `.editorconfig`. From the repository root, format and verify the C and C++ sources.

```console
python tools/verify-windows.py --format-in-place
```

After a bulk formatting change, run the existing x86 build and tests.

```console
python tools/build-x86.py
```
