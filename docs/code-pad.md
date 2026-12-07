# Code Pad

Run `code_view` from a GUI build to open the tabbed file editor. On Windows x86 the default path is `build/x86/code_view.exe`. To inspect the editor component and its callbacks separately, run `code_view --showcase`. [Embedding the editor](code-editor.md) · [Code Pad implementation](../examples/code_view/code_pad.h)

![Code Pad opening and editing a file in its tabbed editor](../examples/code_view/demo.gif)

## Open, save and close a document

Use **File → Open…** or Ctrl+O. Each tab keeps its text, caret positions, undo history, language and encoding. Reopening a file already in a tab activates that tab. A new tab has no path until its first save. Closing a modified document prompts for a decision. Closing the last tab opens an empty document.

Ctrl+S saves to the current path. Ctrl+Shift+S chooses a new path. Code Pad checks the file size and hash against the last disk snapshot so that an external edit can trigger a confirmation. Saving writes and flushes a temporary file beside the destination before replacing it. A failure keeps the tab marked as modified. Reloading from disk also asks before discarding unsaved edits.

| File action | Shortcut |
| --- | --- |
| New file / open file | Ctrl+N / Ctrl+O |
| Save / save as | Ctrl+S / Ctrl+Shift+S |
| Close tab / reopen last closed file | Ctrl+W / Ctrl+Shift+T |
| Next tab / previous tab | Ctrl+Tab / Ctrl+Shift+Tab |
| Open the command palette | F1 |
| Adjust / reset the active editor's font size | Ctrl+=, Ctrl+− / Ctrl+0 |

## Find and replace

Press Ctrl+F to open search or Ctrl+H to include the replacement field. Enter a query and press Enter to move to the next match. F3 and Shift+F3 search forward and backward. The search panel supports case, regular expressions, whole words and the current selection. Alt+C, Alt+R and Alt+W toggle the first three options. To restrict the scope, select a single nonempty range in the editor and enable **In selection**. Set a new scope after editing invalidates the old range.

**Select all search results** creates one selection per match. Literal replacements insert exactly the supplied string. Regex replacements accept `$&` for the matched text and `$$` for a literal dollar sign. Replace-all can be undone with Ctrl+Z. The Search menu also recalls the last 16 executed queries.

## Navigate and format

Ctrl+G opens **Line:column**. Enter a line, a position such as `12:4`, or a grapheme number prefixed with `::`. The status bar reports the current position, line count, UTF-8 bytes, caret count and indentation settings. Ctrl+K followed by Ctrl+Q returns to the last text edit in the active tab.

The Format menu can detect indentation, select spaces or tabs, and change tab width from one to eight columns. Converting existing indentation is a separate edit. Other commands trim trailing spaces, insert the final newline and convert line endings. The Edit menu exposes line sorting, duplication, transposition and selection commands. **Tab moves focus** changes keyboard navigation for the active tab.

Folding uses indentation and supplied fold annotations. Ctrl+Shift+[ and Ctrl+Shift+] collapse or expand the current block. Ctrl+K followed by Ctrl+0 or Ctrl+J folds or unfolds all blocks. The View menu also provides recursive folds, fold levels, indent guides and visible whitespace.

## File formats

The editor opens strict UTF-8 with or without a BOM and UTF-16 LE/BE with a BOM. Text is stored internally as UTF-8. Invalid Unicode, embedded NUL and files larger than 64 MiB are rejected. The output size limit includes any BOM and transcoding. Up to 64 tabs can be open at once. The tests exercise editing, save/reload, encodings, close confirmation and both themes. [File I/O](../examples/code_view/code_pad_files.h) · [Smoke scenarios](../examples/code_view/code_pad_smoke.h)
