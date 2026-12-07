#!/usr/bin/env python3
"""Creates its own reproducible COLR v0/CPAL fontless."""
import argparse
from pathlib import Path

import fontTools
from fontTools.colorLib.builder import buildCOLR, buildCPAL
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen


def rectangle(left, bottom, right, top):
    """Creates its own rectangular glyph.

    Args:
        left: Left coordinate in font units.
        bottom: Bottom coordinate in font units.
        right: Right coordinate, greater than left.
        top: Top coordinate, greater than bottom.
    Returns:
        New TrueType glyph with one closed loop.
    """
    pen = TTGlyphPen(None)
    pen.moveTo((left, bottom))
    pen.lineTo((right, bottom))
    pen.lineTo((right, top))
    pen.lineTo((left, top))
    pen.closePath()
    return pen.glyph()


def generate(path):
    """Records two colored overlapping areas and a regular letter.

    Args:
        path: Output TTF path. Its parent directory must exist.
    Returns:
        Nothing; version/record error triggers exception.
    """
    if fontTools.__version__ != "4.66.1":
        raise ValueError("Regeneration requires fontTools 4.66.1")
    glyphs = [".notdef", "space", "rocket", "red", "green", "letter"]
    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder(glyphs)
    builder.setupCharacterMap({32: "space", 65: "letter", 0x1F680: "rocket"})
    builder.setupGlyf({
        ".notdef": rectangle(100, 0, 900, 700),
        "space": TTGlyphPen(None).glyph(),
        "rocket": rectangle(100, -200, 900, 700),
        "red": rectangle(100, 0, 600, 700),
        "green": rectangle(400, -200, 900, 500),
        "letter": rectangle(100, 0, 900, 700),
    })
    builder.setupHorizontalMetrics({name: (1000, 100) for name in glyphs})
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
    builder.setupNameTable({
        "familyName": "Tactik Color Fixture",
        "styleName": "Regular",
        "uniqueFontIdentifier": "TactikColorFixture-1",
        "fullName": "Tactik Color Fixture Regular",
        "psName": "TactikColorFixture-Regular",
        "version": "Version 1.0",
        "copyright": "Original test contours and color data; licensed under the Tactik UI LICENSE.",
    })
    builder.setupPost()
    builder.setupMaxp()
    builder.font["COLR"] = buildCOLR({"rocket": [("red", 0), ("green", 1)]}, version=0)
    # The second layer has alpha exactly 128/255, which detects repeated premultiply.
    builder.font["CPAL"] = buildCPAL([[(1.0, 0.0, 0.0, 1.0), (0.0, 1.0, 0.0, 128 / 255)]])
    builder.font.recalcTimestamp = False
    builder.font["head"].created = 2082844800
    builder.font["head"].modified = 2082844800
    builder.save(path)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    arguments = parser.parse_args()
    generate(arguments.output)
