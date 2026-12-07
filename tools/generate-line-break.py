#!/usr/bin/env python3
"""Creates fixed properties UAX #14 Unicode 17.0; Python is only needed when upgrading."""

import argparse
from array import array
import hashlib
from pathlib import Path


SOURCES = {
    "LineBreak.txt": (
        "e6a18fa91f8f6a6f8e534b1d3f128c21ada45bfe152eb6b1bcc5e15fd8ac92e6",
        "https://www.unicode.org/Public/17.0.0/ucd/LineBreak.txt",
    ),
    "DerivedGeneralCategory.txt": (
        "d62e5bab70ca74f099343f71224fa051cb1fdd61a1ab45c0488c44cfc0b6102e",
        "https://www.unicode.org/Public/17.0.0/ucd/extracted/DerivedGeneralCategory.txt",
    ),
    "EastAsianWidth.txt": (
        "ea7ce50f3444a050333448dffef1cadd9325af55cbb764b4a2280faf52170a33",
        "https://www.unicode.org/Public/17.0.0/ucd/EastAsianWidth.txt",
    ),
    "emoji-data.txt": (
        "2cb2bb9455cda83e8481541ecf5b6dfda66a3bb89efa3fa7c5297eccf607b72b",
        "https://www.unicode.org/Public/17.0.0/ucd/emoji/emoji-data.txt",
    ),
    "LineBreakTest.txt": (
        "e69884e0dde6a8724873f885d68c52dc14518abf9ae4ca9e2283b8773db3b752",
        "https://www.unicode.org/Public/17.0.0/ucd/auxiliary/LineBreakTest.txt",
    ),
    "LICENSE.txt": (
        "e7a93b009565cfce55919a381437ac4db883e9da2126fa28b91d12732bc53d96",
        "https://www.unicode.org/license.txt",
    ),
}
EAST_ASIAN = 64
INITIAL = 128
FINAL = 256
POTENTIAL_EMOJI = 512
DOTTED_CIRCLE = 1024
# Temporary category flags are not included in the C99 table.
MARK = 4096
UNASSIGNED = 8192


def records(source):
    """Read explicit ranges of properties without comment and @missing.

    Args:
        source: Full text of an upstream file verified by SHA-256.
    Returns:
        Iterator threes (first, last inclusive, property name)).
    """
    for line in source.splitlines():
        body = line.partition("#")[0].strip()
        if not body:
            continue
        span, property_name = [field.strip() for field in body.split(";")]
        ends = span.split("..")
        first, last = int(ends[0], 16), int(ends[-1], 16)
        if first > last or last > 0x10FFFF:
            raise ValueError(f"Invalid range: {span}")
        yield first, last, property_name


def generate(directory):
    """Check all sources and combine classes LB1 with the necessary additional properties.

    Args:
        directory: Borrowed directory containing the six upstream files listed in SOURCES.
    Returns:
        Bytes of reproducible UTF-8 C99 header; error SHA256/properties of ValueError.
    """
    sources = {}
    for name, (digest, url) in SOURCES.items():
        data = (directory / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"Unexpected SHA-256: {name}; source {url}")
        sources[name] = data.decode("utf-8")
    raw_classes = {entry[2] for entry in records(sources["LineBreak.txt"])}
    classes = ["AL"] + sorted(raw_classes - {"AL", "AI", "SG", "XX", "SA", "CJ"})
    if len(classes) > 64:
        raise ValueError("Line_Break classes exceed six bits")
    indexes = {name: index for index, name in enumerate(classes)}
    values = array("H", [0]) * 0x110000
    category_flags = {"Pi": INITIAL, "Pf": FINAL, "Mn": MARK, "Mc": MARK, "Cn": UNASSIGNED}
    for first, last, category in records(sources["DerivedGeneralCategory.txt"]):
        flag = category_flags.get(category, 0)
        if flag:
            for codepoint in range(first, last + 1):
                values[codepoint] |= flag
    for first, last, width in records(sources["EastAsianWidth.txt"]):
        if width in {"F", "W", "H"}:
            for codepoint in range(first, last + 1):
                values[codepoint] |= EAST_ASIAN
    for first, last, property_name in records(sources["emoji-data.txt"]):
        if property_name == "Extended_Pictographic":
            for codepoint in range(first, last + 1):
                if values[codepoint] & UNASSIGNED:
                    values[codepoint] |= POTENTIAL_EMOJI
    for first, last, property_name in records(sources["LineBreak.txt"]):
        for codepoint in range(first, last + 1):
            resolved = property_name
            if resolved in {"AI", "SG", "XX"}:
                resolved = "AL"
            elif resolved == "SA":
                resolved = "CM" if values[codepoint] & MARK else "AL"
            elif resolved == "CJ":
                resolved = "NS"
            values[codepoint] |= indexes[resolved]
    for codepoint in range(len(values)):
        values[codepoint] &= ~(MARK | UNASSIGNED)
    values[0x25CC] |= DOTTED_CIRCLE
    # Independent checkpoints LB1 supplementary conditions LB19/LB28a/LB30.
    expected = {0x0E31: "CM", 0x0E01: "AL", 0x3041: "NS", 0x00A0: "GL", 0xFF08: "OP"}
    for codepoint, class_name in expected.items():
        if values[codepoint] & 63 != indexes[class_name]:
            raise ValueError(f"Unexpected resolved LB1 class: {codepoint:04X}")
    if not (values[0xFF08] & EAST_ASIAN and values[0x2018] & INITIAL and values[0x2019] & FINAL):
        raise ValueError("Unexpected EastAsian/Pi/Pf properties")
    lines = [
        "/** @file tkui_line_break_data_internal.h",
        " * @brief UAX #14 rev. 55, Unicode 17.0.0; Create tools/generate-line-break.py.",
        " * Unicode data: Copyright © 1991-2026 Unicode, Inc.; Unicode License V3.",
        " * License and sources: third_party/unicode/LICENSE.txt and README.md.",
        " * Do not edit. LB1 is resolved. Bits 0..5 encode the class, bit 6 EastAsian,",
        " * 7 Pi, 8 Pf, 9 Extended_Pictographic & Cn, 10 Dotted_Circle.",
        " */",
        "#ifndef TACTIK_CORE_INTERNAL_TKUI_LINE_BREAK_DATA_H",
        "#define TACTIK_CORE_INTERNAL_TKUI_LINE_BREAK_DATA_H",
        "",
        "/** @brief Resolved LB1 classes. AL=0 is also the default. */",
        "enum line_break_class",
        "{",
    ]
    lines += [f"    LB_{name}," for name in classes]
    lines += ["};", "", "// clang-format off", "static const line_break_range line_break_ranges[] =", "{"]
    first = 0
    while first < len(values):
        end = first + 1
        while end < len(values) and values[end] == values[first]:
            end += 1
        if values[first]:
            lines += ["    {", f"        0x{first:06X}u, 0x{end - 1:06X}u, {values[first]}u", "    },"]
        first = end
    return ("\n".join(lines + ["};", "// clang-format on", "#endif", ""])).encode("utf-8")


def main():
    """Creates or checks a table after checking all the sources.

    Args:
        No; CLI requires --data-dir and --output, accepts --check.
    Returns:
        Zero on success. An exception exits with a nonzero status and no partial output.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    data = generate(args.data_dir)
    if args.check:
        if args.output.read_bytes() != data:
            raise ValueError(f"Generated file differs: {args.output}")
    else:
        args.output.write_bytes(data)
    print(f"Unicode Line_Break 17.0.0: {len(data)} bytes; SHA-256 inputs verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
