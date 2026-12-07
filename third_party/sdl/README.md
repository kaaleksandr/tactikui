# SDL3 integration

The default build uses SDL 3.2.30 at commit `f5e5f6588921eed3d7d048ce43d9eb1ff0da0ffc`. CMake pins the source URL and SHA-256 and applies platform-specific fixes under a file lock. The SDL source license is retained. Set `TACTIK_SDL_ARCHIVE` to use a local copy of the pinned archive. Set `TACTIK_USE_SYSTEM_SDL=ON` to supply an externally maintained SDL 3.2.10 or later. External builds need their own integration checks. [CMake configuration](../../cmake/TactikSDL.cmake)

## Windows clipboard

Creating a popup can deliver synchronous focus messages while the new SDL window record is already in the list and its platform data is still NULL. The patch looks for an initialized candidate before passing its HWND to OpenClipboard. If none exists it uses NULL. Retry count and delay follow upstream. The revision string includes `-tactik-clipboard1`. [Clipboard patch](../../cmake/PatchSDLClipboard.cmake)

## Wayland framebuffer

The Linux build backports CPU presentation through Wayland shared memory. SDL presents the software framebuffer without loading the Mesa texture path by default. An explicit `SDL_FRAMEBUFFER_ACCELERATION=1` selects the accelerated path for diagnostics. Test presentation, resizing and popup teardown with a Wayland compositor and the patched libdecor runtime. [Wayland patch](../../cmake/PatchSDLWayland.cmake) · [Runtime dependencies](../libdecor/README.md)

## X11 library lifetime

The pinned Linux build sets `SDL_X11_SHARED=OFF` so X11 libraries stay linked across SDL init/quit cycles. Unloading libX11 on Debian 13 lost references to global Xrm and locale caches. Keeping the libraries loaded also means that applications using this SDK need those X11 libraries at startup, including when running under Wayland. The installed SDL export carries these system link dependencies.

To exercise repeated initialization in a sanitizer build, run the CPU lifetime test on an isolated X server.

```sh
xvfb-run -a -s '-screen 0 1024x768x24 -nolisten tcp -noreset' \
    env SDL_VIDEO_DRIVER=x11 SDL_FRAMEBUFFER_ACCELERATION=0 \
    build/sdl/tests/portability/test_sdl_cpu_lifetime 100
```
