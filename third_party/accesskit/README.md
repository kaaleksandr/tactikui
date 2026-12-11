# AccessKit

The Windows and Linux GUI builds use AccessKit C 0.13.0. CMake verifies the release archive against SHA-256 `539b309831378bd15c9d6535bb843aad74559369e3c1b36bc02390933e4c5f93`. The upstream Cargo.lock pins the Rust packages and checksums. [Upstream release](https://github.com/AccessKit/accesskit-c/releases/tag/0.13.0)

The source build requires CMake, Git, Python 3 and rustup. The first run downloads Rust 1.77.2 and Cargo dependencies. Windows builds use a static CRT for the selected target. Rust and Cargo caches default to the build tree. Set `RUSTUP_HOME` and `CARGO_HOME` to reuse local caches. Use `TACTIK_ACCESSKIT_ARCHIVE` for a verified local release archive or `TACTIK_ACCESSKIT_LIBRARY` for an already patched static library matching the target. The SDK installs the static library and exports its system link dependencies.

| Patch | Purpose |
| --- | --- |
| `accesskit_windows.patch` | Exposes label providers through LabeledBy, validation messages through HelpText, header and selection patterns for table items, ExpandCollapse for branches, and the removed row ID in ChildRemoved events. Speeds up conversion of large ASCII values for UI Automation property change events. |
| `accesskit_consumer.patch` | Preserves reparented nodes, reuses parent links when child IDs stay in the same order and exposes the branch expansion state to the Windows adapter. |
| `accesskit_atspi_common.patch` | Looks up windows in AT-SPI registration order, reads label IDs from the semantic tree, queues requests to set Unicode text and reuses the multiline editor value when computing text notifications. |
| `accesskit_unix.patch` | Publishes LABELLED_BY and EditableText.SetTextContents for editable fields over D-Bus. |

When using `TACTIK_ACCESSKIT_LIBRARY`, rebuild the supplied archive after a patch change. The SDK copies the upstream LICENSE-MIT, LICENSE-APACHE, LICENSE.chromium and AUTHORS to `share/licenses/accesskit`. [External client checks](../../docs/testing.md)
