# Image decoder fixtures

The synthetic fixtures exercise successful decoding, alpha handling and rejection of unsupported formats. They contain original images distributed with the project. [Project license](../../LICENSE)

| Fixture | Expected behavior |
| --- | --- |
| `quadrants.*` in supported formats | A 16 × 8 image with red, green, blue and yellow quadrants. JPEG is lossy and the GIF palette uses dithering. |
| `alpha.png` | Vertical transparent, translucent, blue and yellow stripes. |
| `animated.gif` | Two frames, red followed by green. |
| ICO, TIFF and HD Photo/WDP files | The portable decoder reports an unsupported format. The ICO contains a 32-bit DIB with an opaque mask. The second TIFF page in `multipage.tiff` is solid purple. |

For the quantized GIF, the expected RGB values at (2, 2), (13, 2), (2, 6) and (13, 6) are `CC2B33`, `33D533`, `332BCC` and `CCD533` respectively. The TIFF and WDP fixtures were generated with Windows Imaging Component v1 from 24-bit BGR input.

PNG, JPEG, BMP and GIF are covered by the decoder and widget integration tests. Separate GIF fixtures exercise frame composition, repeat counts and size limits. [Decoder tests](../portability/test_image_decode.c) · [Widget integration tests](../portability) · [GIF fixtures](../giffixtures/README.md)
