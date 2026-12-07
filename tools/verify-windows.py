"""Verify C/C++ formatting, build and test Windows executables, and run PE audit regressions."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

from windows_build import ROOT, architecture, build_directory, configuration, script, visual_studio


def format_sources(apply=False):
    """Optionally format in place, then check all C/C++ sources with clang-format 16 or newer."""
    formatter = shutil.which("clang-format")
    if not formatter:
        candidate = Path(os.environ["ProgramFiles"]) / "LLVM/bin/clang-format.exe"
        if candidate.is_file():
            formatter = candidate
        else:
            llvm = visual_studio() / "VC/Tools/Llvm"
            formatter = next((path for path in (llvm / "x64/bin/clang-format.exe",
                                                llvm / "bin/clang-format.exe") if path.is_file()), None)
    if not formatter:
        raise RuntimeError("clang-format 16 or newer is required.")
    version = subprocess.check_output([formatter, "--version"], text=True).strip()
    match = re.search(r"clang-format version (\d+)", version)
    if not match or int(match[1]) < 16:
        raise ValueError(f"clang-format 16 or newer is required: {version}")
    print(version, flush=True)
    files = [path.relative_to(ROOT) for directory in ("include", "src", "examples", "tests")
             for path in sorted((ROOT / directory).rglob("*"))
             if path.suffix in (".c", ".cpp", ".h", ".hpp") and path.is_file()]
    if not files:
        raise ValueError("No C/C++ sources were found.")
    for start in range(0, len(files), 64):
        batch = files[start:start + 64]
        if apply:
            subprocess.run([formatter, "-i", "--style=file", *batch], cwd=ROOT, check=True)
        subprocess.run([formatter, "--dry-run", "--Werror", "--style=file", *batch],
                       cwd=ROOT, check=True)


def main():
    """Run the selected validation steps and propagate failures to the caller."""
    parser = argparse.ArgumentParser(description=__doc__)
    architecture(parser)
    configuration(parser)
    build_directory(parser)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--format-only", "-FormatOnly", action="store_true")
    group.add_argument("--format-in-place", action="store_true",
                       help="Apply and verify formatting, then exit.")
    group.add_argument("--skip-format", "-SkipFormat", action="store_true")
    parser.add_argument("--enable-font-locator", "-EnableFontLocator", action="store_true")
    args = parser.parse_args()
    if not args.skip_format:
        format_sources(apply=args.format_in_place)
    if not (args.format_only or args.format_in_place):
        build = ROOT / (args.build_directory or f"build/verify/{args.architecture}-{args.configuration}")
        options = ["--enable-font-locator"] if args.enable_font_locator else []
        script(f"build-{args.architecture}.py", "--configuration", args.configuration,
               "--build-directory", build, *options)
        subprocess.run([sys.executable, ROOT / "tests/test_audit_pe.py", "--build-directory",
                        build / "audit-pe-tests"], check=True)


if __name__ == "__main__":
    main()
