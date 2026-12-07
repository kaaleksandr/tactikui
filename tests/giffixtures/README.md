# GIF fixtures

The generator creates synthetic animations using an eight-color palette of transparent black, red, green, blue, yellow, magenta, cyan and white. [Generator](generate.py) · [Project license](../../LICENSE)

| File | What it exercises |
| --- | --- |
| `infinite.gif` | Two full frames lasting 40 and 50 ms, looping indefinitely. |
| `finite.gif` | The same frames with a NETSCAPE repeat count of 1, giving two passes. |
| `once.gif` | One pass with no repeat extension. |
| `single.gif` | A single red frame with an infinite repeat extension. |
| `composition.gif` | Four offset frames with transparency, disposal methods 2 and 3, and delays of 0, 10, 20 and 70 ms. The first two delays normalize to 100 ms. |
| `opaque-local-palette.gif` | An opaque yellow canvas, a partial red frame using disposal 2, then a blue pixel using a local palette. The first delay is 655,350 ms. |
| `oversized.gif`, `empty-canvas.gif`, `too-many-frames.gif`, `too-many-pixels.gif`, `outside-canvas.gif` | Rejection of dimensions, frame counts and bounds outside the decoder's limits. |
| `broken-second-frame.gif` | Valid first frame followed by invalid LZW data. Decoding the complete animation must fail. |

The expected 4 × 3 canvas for each frame of `composition.gif` is shown below. Letters denote red, green, blue and yellow. A dot denotes transparency. [Decoder and widget checks](../portability)

```text
Frame 0   Frame 1   Frame 2   Frame 3
RRRR      RGRR      R..R      R..R
RRRR      RGGR      BB.R      R..R
RRRR      RRRR      BRRR      RRRY
```
