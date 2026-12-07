# Font test fixtures

These fonts use original glyph outlines and are distributed under the project license. Tests use them to compare measured positions and rendered pixels against known values. The test fonts are excluded from the installed library. [Project license](../../LICENSE)

## Carets and font collections

`caret-fixture.ttf` uses rectangular outlines and explicit GSUB, GPOS and GDEF tables. At 100 px/em, the expected positions inside ligatures are as follows.

| Text | Condition | Carets in pixels |
| --- | --- | --- |
| `ffi` | GDEF positions 200 and 700, GPOS x-offset 50, advance reduced to 900 units | 25, 75 |
| `ffl` | A GDEF caret lies beyond the advance. Fall back to equal divisions. | 33, 67 |
| `ff` | GDEF caret count differs from the number required for the graphemes. | 50 |
| `fi` | No GDEF carets. | 50 |
| Arabic lam/alef | One right-to-left ligature with asymmetric GDEF data. | 25 |

The first face in `collection-fixture.ttc` matches the caret fixture. The second maps U+0041 to glyph `l` and changes its advance from 1,000 to 1,500 units. `collection-alternate.ttf` contains that second face on its own for comparison. An invalid face index of 2 must report an error and preserve the fallback configuration.

## Decorations, color and bitmaps

- `decoration-fixture.ttf` sets explicit `post` and `OS/2` metrics. At 100 px/em the underline starts 22 px below the baseline and is 8 px thick. The strikethrough starts 33 px above the baseline and is 6 px thick. The tests compare the complete painted stripes, including pixels below the descender.
- `color-fixture.ttf` gives U+1F680 opaque red and translucent green COLR v0/CPAL layers. They overlap in part, and the green layer has alpha 128/255. U+0041 exercises the monochrome path. Pixel checks cover clipping, alpha handling, fallback and the high-contrast mask.
- `bitmap-fixture.bdf` contains a space, U+0041 and U+0416 at 8 px/em. Its descending pixels exercise clipping. Tests compare complete rows at 1, 4, 8, 13, 16, 21, 37, 100 and 512 px, and exercise fallback, caret positions, advances and incremental redraw in both galleries.

## Reproduce the fonts

Python and `fontTools==4.66.1` are needed only to regenerate the TTF and TTC fixtures. The BDF is maintained directly. The generators fix the outlines, tables and timestamps.

```sh
python tools/generate-text-fixture.py --output tests/fonts/caret-fixture.ttf \
    --decorations tests/fonts/decoration-fixture.ttf \
    --collection tests/fonts/collection-fixture.ttc \
    --alternate tests/fonts/collection-alternate.ttf
python tools/generate-color-fixture.py --output tests/fonts/color-fixture.ttf
```

| File | SHA-256 |
| --- | --- |
| `caret-fixture.ttf` | `94caa473d595a7248cd60fd975312c6b3c4fe71fcca0aafe6efe36915547eef4` |
| `decoration-fixture.ttf` | `4fc8c7a3aa7412604d211f16d557badff3cfb6b795fb8ad7135a7f5b24ee2c36` |
| `collection-fixture.ttc` | `8f1e43392510790e436e8580eee57c13c2dc09e8e634debc2542825ec6d94386` |
| `collection-alternate.ttf` | `e0952cb7233d9d9d6819ffe8d79641b82c731b3a200244de26f0e42bae0ed201` |
| `color-fixture.ttf` | `7c5139f78ef59788443c901ae32575cef6d177871456530d56d0e482b859fc5c` |
