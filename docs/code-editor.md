# Embed the code editor

CodeEditor is a multiline UTF-8 widget with syntax highlighting, multiple carets, folding, undo and search. Open **Code editor** in either component gallery, or run `code_view --showcase` for the standalone API example. The example's completion suggestions, diagnostics, hover text and CodeLens annotations come from its own application code. [Showcase source](../examples/code_view/code_view_demo.h) · [Light and dark screenshots](components.md#code-editing)

## Create an editor

In C99, include `<tactik/tkui_utf8.h>` and call `tkui_code_editor_utf8(parent, source)`. The widget copies the initial UTF-8 source and belongs to the parent window. On failure the factory returns NULL. Read the status with `tkui_app_last_status`. In C++14, `tactik::utf8::code_editor(parent, source)` returns a typed reference. Its `document_view()` borrows the document for the editor's lifetime. [C widget API](../include/tactik/tkui_code_editor.h) · [C++ methods](../include/tactik/tkui_components.hpp)

Use `tkui_get_text_utf8` to copy the entire document. A size query includes the terminating NUL. Setting the entire text replaces the document and resets undo history. For a portion of the text, use `tkui_code_editor_document` and `tkui_code_document_read`. Apply model edits to a live widget through `tkui_code_editor_apply` so it updates selections, highlight state and events after the transaction.

## Coordinates and history

Ranges use UTF-8 byte offsets with an exclusive end. Carets sit on extended grapheme boundaries. Logical lines and grapheme columns are zero-based. Use the document conversion functions when an external tool supplies UTF-16 offsets. For example, an emoji can occupy four UTF-8 bytes and two UTF-16 code units while moving the caret by one grapheme.

Keep the revision with asynchronously computed ranges. A batch of edits can validate the expected revision and produce one undo record. Use an owned snapshot when work outlives the callback. A document view borrows the original storage. [Document, edit and snapshot contracts](../include/tactik/tkui_code_document.h) · [C++ document interface](../include/tactik/tkui_code_document.hpp)

## Highlighting and annotations

The supplied language schemes cover C, C++, Python, JavaScript, TypeScript, Java, C#, Go, Rust, PHP, Swift, Kotlin, Ruby, SQL and Bash. Changing schemes preserves the text and edit history. **Load sample / reset** replaces the text. In the showcase, **Custom rules** supplies a token table, **Custom parser: TODO** installs a parser callback and **No highlighting** disables syntax coloring.

The theme assigns colors and font decorations to token categories. The host can supply custom categories, markers, diagnostics, fold ranges and commands. The editor copies annotation and keymap arrays. Recompute annotations when edits invalidate their source ranges. The gutter displays the resulting markers and folds. Choose a palette and inspect the same document in both themes and high contrast. [Syntax API](../include/tactik/tkui_code_syntax.h) · [View and annotations](../include/tactik/tkui_code_view.h)

## Find, edit and navigate

In C++, `editor.find(u8"file", 0)` returns 1 for a match, 0 when there is none and −1 on error. `editor.replace_all(u8"file", u8"path", 0, count)` reports the number of replacements on success. Find supports literal text, case-insensitive matching, whole words and regular expressions. In regex replacements, `$&` inserts the match and `$$` inserts a dollar sign. Replace-all is one undo operation.

| Interaction | Default binding |
| --- | --- |
| Move the caret or extend the selection | Arrow keys, Home, End, Page Up/Down. Hold Shift to extend. |
| Move by word or by identifier part | Ctrl+Left/Right or Ctrl+Alt+Left/Right |
| Add a caret or draw a rectangular selection | Ctrl+click or Alt+drag |
| Add the next match or select all occurrences | Ctrl+D or Ctrl+Shift+L |
| Expand or shrink the selection | Shift+Alt+Right/Left |
| Select whole lines | Ctrl+L |
| Insert a line below or above | Ctrl+Enter or Ctrl+Shift+Enter |
| Move or copy lines | Alt+Up/Down or Shift+Alt+Up/Down |
| Undo or redo | Ctrl+Z or Ctrl+Shift+Z. Ctrl+Y also redoes an edit. |
| Undo or redo caret movement | Ctrl+U or Ctrl+Shift+U |
| Fold or unfold a block | Ctrl+Shift+[ or Ctrl+Shift+] |
| Toggle a line comment | Ctrl+/ |
| Add or remove line comments | Ctrl+K followed by Ctrl+C or Ctrl+U |
| Indent or outdent | Tab or Shift+Tab. Ctrl+M switches Tab to focus navigation. |
| Request find, replace, save or completion from the host | Ctrl+F, Ctrl+H, Ctrl+S or Ctrl+Space |

When pasting into several selections, a matching number of clipboard lines distributes one line per selection. The operation can be undone as a unit. The command API also supports sorting and reversing lines, removing duplicates, converting indentation, trimming trailing whitespace and changing LF/CRLF endings. The standalone showcase exposes these commands through its action list.

## Read-only views and custom rendering

Use `tkui_code_editor_set_read_only(editor, 1)` or `editor.set_read_only(true)` to prevent user edits while preserving focus, selection, copying, search and diagnostics. The host can still update the document programmatically. View operations can reveal a range without moving the caret. For a custom renderer, use the public view API for visible lines, glyph positions, selections and annotations, and the document API for text storage and edits. [View contracts](../include/tactik/tkui_code_view.h) · [File editor built on the widget](code-pad.md)
