#!/usr/bin/env python3
"""Create your own TTF/TTC check-up GSUB/GPOS/GDEF selection of the face of the collection."""

import argparse
from copy import deepcopy
from pathlib import Path

import fontTools
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTCollection


def make_glyph(empty):
    """Creates its own rectangular contour or empty space.

    Args:
        empty: A nonzero value requests an empty glyph.
    Returns:
        New glyph without borrowing existing fonts.
    """
    pen = TTGlyphPen(None)
    if not empty:
        pen.moveTo((100, 0))
        pen.lineTo((900, 0))
        pen.lineTo((900, 700))
        pen.lineTo((100, 700))
        pen.closePath()
    return pen.glyph()


def generate(path, collection=None, alternate=None, decorations=None):
    """Records the reproduced TTF optional TTC self-contour.

    Args:
        path: Output TTF path. Its parent directory must exist.
        collection: Optional TTC with two faces. Supply together with alternate.
        alternate: Optional TTF for the second reference face. Its parent directory must exist.
        decorations: Optional TTF with known post/OS2 decoration metrics. Its parent directory must exist.
    Returns:
        Nothing; a fontTools version or record error triggers an exception.
    """
    if fontTools.__version__ != "4.66.1":
        raise ValueError("Regeneration requires fontTools 4.66.1; normal builds use the committed TTF")
    if (collection is None) != (alternate is None):
        raise ValueError("--collection and --alternate must be supplied together")
    glyphs = [".notdef", "space", "f", "i", "l", "ffi", "ffl", "ff", "fi", "lam", "alef", "lam_alef"]
    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder(glyphs)
    builder.setupCharacterMap({32: "space", 102: "f", 105: "i", 108: "l", 0x644: "lam", 0x627: "alef"})
    builder.setupGlyf({name: make_glyph(name == "space") for name in glyphs})
    builder.setupHorizontalMetrics({name: (1000, 100) for name in glyphs})
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
    builder.setupNameTable({
        "familyName": "Tactik Caret Fixture",
        "styleName": "Regular",
        "uniqueFontIdentifier": "TactikCaretFixture-1",
        "fullName": "Tactik Caret Fixture Regular",
        "psName": "TactikCaretFixture-Regular",
        "version": "Version 1.0",
        "copyright": "Original test contours and layout data; licensed under the Tactik UI LICENSE.",
    })
    builder.setupPost()
    builder.setupMaxp()
    addOpenTypeFeaturesFromString(builder.font, """
        languagesystem DFLT dflt;
        languagesystem latn dflt;
        languagesystem arab dflt;
        feature liga
        {
            sub f f i by ffi;
            sub f f l by ffl;
            sub f f by ff;
            sub f i by fi;
        } liga;
        feature rlig
        {
            sub lam alef by lam_alef;
        } rlig;
        feature kern
        {
            pos ffi <50 0 -100 0>;
        } kern;
        table GDEF
        {
            LigatureCaretByPos ffi 200 700;
            LigatureCaretByPos ffl 200 1700;
            LigatureCaretByPos ff 200 700;
            LigatureCaretByPos lam_alef 250;
        } GDEF;
    """)
    builder.font.recalcTimestamp = False
    builder.font["head"].created = 2082844800
    builder.font["head"].modified = 2082844800
    builder.save(path)
    if decorations is not None:
        # At 100 px/em: underline top +22 px/thickness 8; strikeout top -33 px/thickness 6.
        decorated = deepcopy(builder.font)
        decorated["post"].underlinePosition = -220
        decorated["post"].underlineThickness = 80
        decorated["OS/2"].yStrikeoutPosition = 330
        decorated["OS/2"].yStrikeoutSize = 60
        decorated.save(decorations)
    if collection is not None:
        # The other person has a self-coating A and a distinctive advance l: 1500 units.
        second = deepcopy(builder.font)
        second["hmtx"].metrics["l"] = (1500, 100)
        for table in second["cmap"].tables:
            if table.isUnicode():
                table.cmap[65] = "l"
        for platform, encoding, language in ((3, 1, 0x409), (1, 0, 0)):
            for name_id, name in (
                (1, "Tactik Collection Alternate"),
                (3, "TactikCollectionAlternate-1"),
                (4, "Tactik Collection Alternate Regular"),
                (6, "TactikCollectionAlternate-Regular"),
            ):
                second["name"].setName(name, name_id, platform, encoding, language)
        second.save(alternate)
        combined = TTCollection()
        combined.fonts = [builder.font, second]
        combined.save(collection)


def main():
    """Reads the path and launches fixture generation.

    Args:
        No; --output and optional --collection/-alternate/-decorations are read from CLI.
    Returns:
        Zero on success. An exception produces a nonzero exit status.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--collection", type=Path)
    parser.add_argument("--alternate", type=Path)
    parser.add_argument("--decorations", type=Path)
    args = parser.parse_args()
    generate(args.output, args.collection, args.alternate, args.decorations)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
