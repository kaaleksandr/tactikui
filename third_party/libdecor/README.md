# Wayland client-side decorations

SDL uses libdecor when the compositor needs client-side window decorations. Tactik builds a private libdecor 0.2.2 runtime with fixes for GTK3 initialization and frame lifetime. Source archives and SHA-256 digests are recorded in the dependency manifest. The build reuses the text stack's pinned Meson. [Pinned sources](../../tools/wayland-deps/sources.json) · [Build script](../../tools/build-linux-wayland-deps.py)

## Runtime prefix

Install the Linux build dependencies, including GTK3 and D-Bus development headers, gperf and Python 3.12 or later. These commands create a private prefix and point the test applications at it.

```sh
python3 tools/build-linux-wayland-deps.py
python3 tools/test-linux-gui.py --driver wayland \
    --library-directory build/wayland-deps/runtime-prefix/lib build/sdl
```

Repeated calls to GTK's `gdk_set_allowed_backends` can leak its previous string. The plugin skips one-time setup when GTK already has a display. During frame destruction it also clears seat references to that frame's headerbar and shadow surfaces and removes their Wayland proxy data before freeing them. This avoids delivering a queued input event through a freed frame. Other windows retain their input state.

## Sanitizer prefix

The diagnostic build instruments libdecor and uses a Fontconfig build that exposes heap-owned pattern elements to LeakSanitizer. On-disk caches keep their relative offsets. This makes ownership visible to the leak checker without suppressing reports.

```sh
python3 tools/build-linux-wayland-deps.py --sanitizers
python3 tools/test-linux-gui.py --driver wayland \
    --library-directory build/wayland-deps/sanitizer-prefix/lib build/sdl
```

The SDL-only X11 init/quit test exercises a different library lifetime. [X11 configuration](../sdl/README.md#x11-library-lifetime)
