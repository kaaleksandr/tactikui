# Unicode 17.0.0 data

Tactik UI ships generated C tables for simple case folding, grapheme boundaries, word boundaries and line breaking. A normal build uses the checked-in headers. The Python generators verify each input against a pinned SHA-256 digest. The upstream data and conformance files are distributed under the Unicode License v3. Copyright © 1991–2026 Unicode, Inc. [License](LICENSE.txt)

| Feature | Inputs and behavior | Generator |
| --- | --- | --- |
| Menu mnemonics | Simple single-scalar mappings from `CaseFolding.txt` (statuses C and S). The test compares all Unicode scalar values with an independent parser. | [Case folding](../../tools/generate-case-fold.py) |
| Extended grapheme clusters | `GraphemeBreakProperty.txt`, `emoji-data.txt` and `DerivedCoreProperties.txt` supply the default grapheme rules and the default-ignorable property used for font fallback. The test corpus has 766 cases, including U+0000. | [Graphemes](../../tools/generate-grapheme.py) |
| Word boundaries | The strict UTF-8 decoder, extended pictographic data and `WordBreakProperty.txt` implement default logical word boundaries. The test corpus has 1,944 cases. Keyboard navigation and double-click selection apply their own policies. | [Words](../../tools/generate-word.py) |
| Line breaking | Line-break and general categories, East Asian width and emoji properties implement the default line-break rules. The conformance corpus has 19,338 cases. The text layout combines allowed break positions with grapheme boundaries and the selected wrap policy. | [Line breaks](../../tools/generate-line-break.py) |

Grapheme and word segmentation follow Unicode Standard Annex #29, revision 47. Line breaking follows Annex #14, revision 55. Dictionary segmentation, locale-specific tailoring and hyphenation are outside these default algorithms. [UAX #29](https://www.unicode.org/reports/tr29/tr29-47.html) · [UAX #14](https://www.unicode.org/reports/tr14/tr14-55.html)

## Regenerate and verify a table

Place the input files listed by the appropriate generator in `build/unicode-probe`. For example, regenerate the case-folding header and verify that it matches a fresh generation.

```sh
python tools/generate-case-fold.py --data-dir build/unicode-probe \
    --output src/core/tkui_case_fold_data_internal.h
python tools/generate-case-fold.py --data-dir build/unicode-probe \
    --output src/core/tkui_case_fold_data_internal.h --check
```

The other generators accept the same arguments. Their output headers are `tkui_grapheme_data_internal.h`, `tkui_word_data_internal.h` and `tkui_line_break_data_internal.h` under `src/core`.
