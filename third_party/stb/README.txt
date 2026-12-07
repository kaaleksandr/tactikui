stb_image v2.30
Repository: https://github.com/nothings/stb
Pinned commit: 4e9b368bfc071e97206ea5c6adba68dd0cbf8897
stb_image.h SHA-256: 594c2fe35d49488b4382dbfaec8f98366defca819d916ac95becf3e75f4200b3
License: public domain or MIT; see LICENSE and the header license text.

Tactik UI compiles the unmodified header once in src/tkui_image_decode.c.
Enabled formats: PNG, JPEG, BMP and GIF. ICO, TIFF and HD Photo/WDP return
TKUI_ERROR_UNSUPPORTED. Allocation hooks enforce decoder memory limits.
GIF container validation, repetition metadata and frame composition belong
to Tactik UI; stb_image decodes each frame's compressed pixel data.
