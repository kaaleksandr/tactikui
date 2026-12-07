#!/usr/bin/env python3
"""Creates Unicode 17.0 simple case-fold table for single-character menu search."""

import argparse
import hashlib
from pathlib import Path


SOURCES = {
    "CaseFolding.txt": (
        "ff8d8fefbf123574205085d6714c36149eb946d717a0c585c27f0f4ef58c4183",
        "https://www.unicode.org/Public/17.0.0/ucd/CaseFolding.txt",
    ),
    "LICENSE.txt": (
        "e7a93b009565cfce55919a381437ac4db883e9da2126fa28b91d12732bc53d96",
        "https://www.unicode.org/license.txt",
    ),
}


def generate(directory):
    """Checks the source and compresses C/S displays into non-intersecting ranges.

    Args:
        directory: Directory containing the unmodified upstream CaseFolding.txt and LICENSE.txt.
    Returns:
        Bytes UTF-8 headline LF; Incorrect data calls ValueError before recording.
    """
    sources = {}
    for name, (expected, url) in SOURCES.items():
        data = (directory / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError(f"Unexpected SHA-256: {name}; source {url}")
        sources[name] = data.decode("utf-8")
    pairs = []
    for line in sources["CaseFolding.txt"].splitlines():
        body = line.partition("#")[0].strip()
        if not body:
            continue
        source, status, mapping, unused = [field.strip() for field in body.split(";")]
        if status not in ("C", "S"):
            continue
        target = mapping.split()
        if len(target) != 1:
            raise ValueError(f"Invalid simple mapping: {body}")
        first, second = int(source, 16), int(target[0], 16)
        if first >= 0x110000 or second >= 0x110000 or first == second:
            raise ValueError(f"Invalid scalar mapping: {body}")
        pairs.append((first, second))
    pairs.sort()
    if len({source for source, target in pairs}) != len(pairs):
        raise ValueError("Repeated simple case-fold source")
    ranges = []
    index = 0
    while index < len(pairs):
        first, target = pairs[index]
        delta = target - first
        step = 1
        if index + 1 < len(pairs):
            next_source, next_target = pairs[index + 1]
            if next_target - next_source == delta and next_source - first in (1, 2):
                step = next_source - first
        end = index + 1
        while end < len(pairs):
            source, target = pairs[end]
            if source - pairs[end - 1][0] != step or target - source != delta:
                break
            end += 1
        ranges.append((first, pairs[end - 1][0], delta, step))
        index = end
    lines = [
        "/** @file tkui_case_fold_data_internal.h",
        " * @brief Unicode 17.0.0 simple case folding; tools/generate-case-fold.py.",
        " * Unicode data: Copyright © 2025 Unicode, Inc.; Unicode License V3.",
        " * License and sources: third_party/unicode/LICENSE.txt and README.md.",
        " * C/S mappings cover one scalar. F/T and normalization are omitted. Do not edit.",
        " */",
        "#ifndef TACTIK_CORE_CASE_FOLD_DATA_INTERNAL_H",
        "#define TACTIK_CORE_CASE_FOLD_DATA_INTERNAL_H",
        "// clang-format off",
        "static const menu_case_range menu_case_ranges[] =",
        "{",
    ]
    for first, last, delta, step in ranges:
        lines.extend([
            "    {",
            f"        0x{first:06X}u, 0x{last:06X}u, {delta}, {step}u",
            "    },",
        ])
    return ("\n".join(lines + ["};", "// clang-format on", "#endif", ""])).encode("utf-8")


def main():
    """Records or checks the reproduced table after verification SHA256.

    Args:
        No; CLI requires --data-dir and --output; --check prohibits recording.
    Returns:
        Zero on success. An exception stops the process before unverified data is written.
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
    print(f"Unicode simple case folding 17.0.0: {len(data)} bytes; SHA-256 inputs verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
