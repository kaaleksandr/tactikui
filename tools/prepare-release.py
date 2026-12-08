"""Install a completed native Tactik UI Release build and archive the GUI SDK."""

import argparse
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]


def release_target(cache):
    """Return the native SDK platform label from CMake cache entries or raise ValueError."""
    compiler_target = cache.get("CMAKE_C_COMPILER_TARGET", "")
    if sys.platform == "win32":
        windows_targets = {
            "i686-pc-windows-msvc": "windows-x86",
            "x86_64-pc-windows-msvc": "windows-x64",
        }
        if compiler_target in windows_targets:
            return windows_targets[compiler_target]
    elif sys.platform == "linux" and platform.machine() == "x86_64":
        if not compiler_target and not cache.get("CMAKE_TOOLCHAIN_FILE"):
            return "linux-x86_64"
    raise ValueError("Use a native Linux x86_64 build or the project's Windows x86/x64 builder.")


def main():
    """Archive a build with a canonical numeric version. Exit on error and return nothing."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_directory", type=Path, help="Completed Release build directory")
    parser.add_argument("--tag", help="Require this vX.Y.Z tag to match the built SDK")
    parser.add_argument("--output-directory", type=Path, default=ROOT / "build/release")
    args = parser.parse_args()

    cache_file = args.build_directory / "CMakeCache.txt"
    if not cache_file.is_file():
        parser.error(f"Missing CMake build cache: {cache_file}")
    cache = dict(re.findall(
        r"^([\w-]+):\w+=(.*)$", cache_file.read_text(encoding="utf-8"), re.MULTILINE
    ))
    if (cache.get("CMAKE_PROJECT_NAME") != "TactikUI" or cache.get("CMAKE_BUILD_TYPE") != "Release"
            or cache.get("TACTIK_INSTALL_SDL") != "ON"):
        parser.error("Expected a complete TactikUI GUI build configured for Release.")
    version = cache.get("CMAKE_PROJECT_VERSION", "")
    if not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", version):
        parser.error(f"Invalid CMake project version: {version}")
    if args.tag is not None and args.tag != f"v{version}":
        parser.error(f"Tag {args.tag!r} does not match SDK version {version}.")
    try:
        target = release_target(cache)
    except ValueError as error:
        parser.error(str(error))

    name = f"tactikui-{version}-{target}"
    output = args.output_directory.resolve()
    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output) as temp:
        staging = Path(temp)
        prefix = staging / name
        subprocess.run(
            ["cmake", "--install", args.build_directory, "--config", "Release", "--prefix", prefix],
            check=True,
        )
        archive_format, extension = (
            ("zip", ".zip") if sys.platform == "win32" else ("gztar", ".tar.gz")
        )
        # Create the archive beside the private staging tree so it inherits the output ACL.
        archive = output / (staging.name + extension)
        destination = output / (name + extension)
        try:
            shutil.make_archive(temp, archive_format, staging, name)
            archive.replace(destination)
        finally:
            archive.unlink(missing_ok=True)
    print(f"Prepared {destination}")


if __name__ == "__main__":
    main()
