"""Compare the C ABI and installed CMake targets of two Tactik UI SDKs."""

import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory

from windows_build import Toolchain


TAG = re.compile(r"v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")
PLATFORMS = ("windows-x86", "windows-x64", "linux-x86_64")
LAYOUT = re.compile(
    r"^Type: ((?:struct|union) tkui_\w+)\n\s*Layout: <ASTRecordLayout"
    r"\s+Size:(\d+)(?:\s+DataSize:\d+)?\s+Alignment:(\d+)\s+FieldOffsets: \[([^\]]*)\]>",
    re.MULTILINE,
)


def version(tag):
    """Return a numeric version tuple for a canonical tag, otherwise raise ValueError."""
    match = TAG.fullmatch(tag)
    if not match:
        raise ValueError(f"Expected a canonical release tag, got {tag!r}.")
    return tuple(map(int, match.groups()))


def previous_tag(tag):
    """Find the latest earlier reachable tag in the patch series, or raise if none exists."""
    current = version(tag)
    tags = subprocess.check_output(["git", "tag", "--merged", tag], text=True).splitlines()
    versions = [version(name) for name in tags if TAG.fullmatch(name)]
    earlier = [item for item in versions if item[:2] == current[:2] and item < current]
    if not earlier:
        raise ValueError(f"No reachable SDK tag in the {current[0]}.{current[1]} series.")
    return "v{}.{}.{}".format(*max(earlier))


@contextmanager
def sdk_prefix(path):
    """Yield an installed prefix or unpack a release archive for the duration of the comparison."""
    if path.is_dir():
        yield path.resolve()
        return
    with TemporaryDirectory() as temp:
        options = {"filter": "data"} if path.name.endswith(".tar.gz") else {}
        shutil.unpack_archive(path, temp, **options)
        roots = list(Path(temp).iterdir())
        if len(roots) != 1 or not roots[0].is_dir():
            raise ValueError(f"Expected one SDK directory inside {path}.")
        yield roots[0]


def run_tool(command, **options):
    """Capture a tool's UTF-8 output and include compiler diagnostics if it fails."""
    return subprocess.check_output(command, encoding="utf-8", **options)


def read_headers(prefix, clang, target, env):
    """Read C signatures, record layouts in bits, and declared symbols for one architecture."""
    include = prefix / "include"
    headers = sorted((include / "tactik").rglob("*.h"))
    if not headers:
        raise ValueError(f"No Tactik UI headers under {include}.")
    source = "".join(f'#include "{header.relative_to(include).as_posix()}"\n' for header in headers)
    command = [clang, f"--target={target}", "-std=c99", "-I", include, "-fsyntax-only", "-x", "c"]
    ast = json.loads(run_tool([*command, "-Xclang", "-ast-dump=json", "-"], input=source, env=env))
    signatures, fields = {}, {}
    for declaration in ast["inner"]:
        name = declaration.get("name", "")
        if not name.startswith("tkui_"):
            continue
        if declaration["kind"] == "FunctionDecl" and declaration.get("storageClass") != "static":
            signatures[name] = declaration["type"]["qualType"]
        if declaration["kind"] == "RecordDecl" and declaration.get("completeDefinition"):
            fields[f'{declaration["tagUsed"]} {name}'] = [
                (child.get("name", ""), child["type"]["qualType"])
                for child in declaration.get("inner", [])
                if child["kind"] == "FieldDecl"
            ]
    output = run_tool(
        [*command, "-Xclang", "-fdump-record-layouts-simple",
         "-Xclang", "-fdump-record-layouts-complete", "-"],
        input=source,
        env=env,
    )
    records = {}
    for name, size, alignment, offsets in LAYOUT.findall(output):
        bits = [int(offset) for offset in offsets.split(",") if offset.strip()]
        if len(bits) != len(fields[name]):
            raise ValueError(f"Could not read all field offsets for {name}.")
        records[name] = (int(size), int(alignment), tuple(zip(fields[name], bits)))
    if not signatures or not records or records.keys() != fields.keys():
        raise ValueError(f"Could not read all public C declarations and layouts in {prefix}.")
    return signatures, records


def read_exports(prefix, nm, signatures, env):
    """Return defined public C symbols from the SDK's own libraries, including symbol type."""
    libraries = sorted((prefix / "lib").glob("tactik_*.lib"))
    libraries.extend(sorted((prefix / "lib").glob("libtactik_*.a")))
    if not libraries:
        raise ValueError(f"No Tactik UI archives under {prefix / 'lib'}.")
    output = run_tool([nm, "--defined-only", "--extern-only", "--format=posix", *libraries], env=env)
    exports = {}
    for raw, kind in re.findall(r"^([^\s]+) ([A-Za-z]) ", output, re.MULTILINE):
        # COFF x86 decorates C symbols. Retain the decoration in the comparison.
        name = raw.lstrip("_@").split("@", 1)[0]
        if name in signatures:
            exports[raw] = kind.upper()
    if not exports:
        raise ValueError(f"No public C exports found in {prefix}.")
    return exports


def read_targets(prefix):
    """Return imported names and library kinds from the installed CMake export files."""
    targets = {}
    for path in prefix.glob("lib*/cmake/TactikUI/*Targets.cmake"):
        targets.update(re.findall(
            r"^add_library\((tactik::\w+) (\w+) IMPORTED\)",
            path.read_text(encoding="utf-8"),
            re.MULTILINE,
        ))
    if not targets:
        raise ValueError(f"No exported CMake targets found in {prefix}.")
    return targets


def read_sdk(prefix, platform):
    """Return comparable ABI data from an installed SDK on its native platform."""
    if platform.startswith("windows-"):
        toolchain = Toolchain(platform.removeprefix("windows-"))
        clang = toolchain.llvm / "clang.exe"
        nm = toolchain.llvm / "llvm-nm.exe"
        target, env = toolchain.target, toolchain.env
    else:
        clang, nm, target, env = "clang", "nm", "x86_64-pc-linux-gnu", None
    signatures, records = read_headers(prefix, clang, target, env)
    return {
        "C declaration": signatures,
        "record layout (size, alignment and field offsets in bits)": records,
        "C symbol": read_exports(prefix, nm, signatures, env),
        "CMake target": read_targets(prefix),
    }


def compare(baseline, candidate, platform):
    """Print each incompatible difference and return 1, or return 0 for an equal ABI."""
    with sdk_prefix(baseline) as old_prefix, sdk_prefix(candidate) as new_prefix:
        old = read_sdk(old_prefix, platform)
        new = read_sdk(new_prefix, platform)
    changed = False
    for category, before in old.items():
        after = new[category]
        for name in sorted(before.keys() | after.keys()):
            if name not in before:
                print(f"Added {category}: {name}")
            elif name not in after:
                print(f"Removed {category}: {name}")
            elif before[name] != after[name]:
                print(f"Changed {category}: {name}\n  Previous: {before[name]}\n  Current:  {after[name]}")
            else:
                continue
            changed = True
    if not changed:
        print(f"Patch ABI matches for {platform}.")
    return int(changed)


def main():
    """Check two local SDKs or fetch the preceding SDK for a tagged patch release."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path, help="Installed SDK prefix or release archive")
    parser.add_argument("--platform", required=True, choices=PLATFORMS)
    baseline = parser.add_mutually_exclusive_group(required=True)
    baseline.add_argument("--baseline", type=Path, help="Installed SDK prefix or release archive")
    baseline.add_argument("--release", help="Current vMAJOR.MINOR.PATCH tag in GitHub Actions")
    args = parser.parse_args()
    try:
        if args.baseline:
            return compare(args.baseline, args.candidate, args.platform)
        if version(args.release)[2] == 0:
            print(f"{args.release} establishes a new SDK ABI baseline.")
            return 0
        previous = previous_tag(args.release)
        suffix = ".zip" if args.platform.startswith("windows-") else ".tar.gz"
        name = f"tactikui-{previous[1:]}-{args.platform}{suffix}"
        with TemporaryDirectory() as temp:
            print(f"Comparing {args.release} with {name}.", flush=True)
            subprocess.run(
                ["gh", "release", "download", previous, "--repo", os.environ["GITHUB_REPOSITORY"],
                 "--pattern", name, "--dir", temp],
                check=True,
            )
            return compare(Path(temp) / name, args.candidate, args.platform)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"SDK ABI check failed: {error}\n")


if __name__ == "__main__":
    raise SystemExit(main())
