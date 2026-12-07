"""Regenerate the deterministic GIF decoder fixtures alongside this script."""

from dataclasses import dataclass, replace
from pathlib import Path
from struct import pack

OUTPUT = Path(__file__).resolve().parent
PALETTE = bytes.fromhex("000000 e02030 20c040 2040e0 e0c020 e020e0 20e0e0 ffffff")
LOCAL = bytes.fromhex("000000 20e0e0 e020e0 2040e0 e0c020 e02030 20c040 ffffff")


@dataclass
class Frame:
    """Frame rectangle in pixels, delay in centiseconds, disposal method and row-major indices."""

    left: int
    top: int
    width: int
    height: int
    delay: int
    disposal: int
    pixels: tuple
    transparent: bool = True
    local_palette: bool = False


def write_gif(name, width, height, repeats, frames, background=0):
    """Write frames to name on a pixel canvas. Negative repeats omit the loop extension."""
    data = bytearray(b"GIF89a" + pack("<HHBBB", width, height, 0x82, background, 0) + PALETTE)
    if repeats >= 0:
        data.extend(b"\x21\xff\x0bNETSCAPE2.0\x03\x01" + pack("<H", repeats) + b"\0")
    for frame in frames:
        flags = (frame.disposal << 2) | frame.transparent
        data.extend(b"\x21\xf9\x04" + pack("<BH", flags, frame.delay) + b"\0\0\x2c")
        data.extend(pack("<HHHH", frame.left, frame.top, frame.width, frame.height))
        data.extend(b"\x82" + LOCAL if frame.local_palette else b"\0")
        data.append(3)
        # Clear before each index so both LZW codes always fit in four bits.
        encoded = bytes(8 | pixel << 4 for pixel in frame.pixels) + b"\x09"
        for offset in range(0, len(encoded), 255):
            block = encoded[offset:offset + 255]
            data.append(len(block))
            data.extend(block)
        data.append(0)
    data.append(0x3b)
    (OUTPUT / name).write_bytes(data)


def main():
    """Write the valid animations, boundary cases and deliberately truncated second frame."""
    red = Frame(0, 0, 4, 3, 4, 1, (1,) * 12)
    green = replace(red, delay=5, pixels=(2,) * 12)
    for name, repeats in [("infinite", 0), ("finite", 1), ("once", -1)]:
        write_gif(f"{name}.gif", 4, 3, repeats, [red, green])
    write_gif("single.gif", 4, 3, 0, [red])
    composition = [
        replace(red, delay=0),
        Frame(1, 0, 2, 2, 1, 2, (2, 0, 2, 2)),
        Frame(0, 1, 2, 2, 2, 3, (3, 3, 3, 0)),
        Frame(3, 2, 1, 1, 7, 1, (4,)),
    ]
    write_gif("composition.gif", 4, 3, 0, composition)
    write_gif("opaque-local-palette.gif", 4, 3, 0,
              [Frame(1, 1, 1, 1, 65535, 2, (1,), transparent=False),
               Frame(2, 1, 1, 1, 4, 1, (1,), local_palette=True)], background=4)
    write_gif("oversized.gif", 65535, 65535, 0, [red])
    write_gif("empty-canvas.gif", 0, 3, 0, [red])
    tiny = Frame(0, 0, 1, 1, 4, 1, (1,))
    write_gif("too-many-pixels.gif", 2048, 2048, 0, [tiny] * 5)
    write_gif("outside-canvas.gif", 4, 3, 0, [Frame(3, 0, 2, 1, 4, 1, (1, 1))])
    write_gif("too-many-frames.gif", 1, 1, 0, [tiny] * 4097)
    (OUTPUT / "broken-second-frame.gif").write_bytes((OUTPUT / "infinite.gif").read_bytes()[:114])


if __name__ == "__main__":
    main()
