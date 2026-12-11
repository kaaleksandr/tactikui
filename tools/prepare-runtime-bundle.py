"""Package audited static SDL tests and a standalone Python runner for Windows."""

import argparse
from contextlib import ExitStack
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED

from pe_audit import audit
from windows_build import ROOT, TOOLS, architecture, build_directory


def ctest_executables(build, pattern):
    """Return the executable paths of configured Windows tests matching the CTest pattern."""
    inventory = json.loads(subprocess.check_output(
        ["ctest", "--test-dir", build, "--show-only=json-v1", "-R", pattern]))
    executables = []
    for test in inventory["tests"]:
        command = test.get("command", [])
        if not command:
            raise ValueError(f"Missing executable for {test['name']}")
        executables.append(Path(command[0]))
    return executables


def main():
    """Collect configured CTest executables, verify the cache and publish a flat SHA256-checked ZIP."""
    parser = argparse.ArgumentParser(description=__doc__)
    architecture(parser, required=True)
    build_directory(parser, required=True)
    parser.add_argument("--output-directory", "-OutputDirectory", type=Path)
    parser.add_argument("--runtime-profile", "-RuntimeProfile", choices=("SdlSmoke", "SdlGui"),
                        default="SdlSmoke")
    parser.add_argument("--consumer-build-directory", type=Path,
                        help="Build of tests/sdl_consumer against the installed SDK for SdlGui.")
    args = parser.parse_args()
    if (args.runtime_profile == "SdlGui") != bool(args.consumer_build_directory):
        parser.error("--consumer-build-directory is required for SdlGui only.")
    build = (ROOT / args.build_directory).resolve(strict=True)
    output = (ROOT / (args.output_directory or f"build/runtime-{args.architecture}-sdl")).resolve()
    archive = Path(str(output) + ".zip")
    if output == output.parent or archive.exists() or (output.exists() and any(output.iterdir())):
        parser.error(f"Choose a new or empty output directory with no existing ZIP: {output}")
    runner = TOOLS / "test-windows-runtime.py"
    names = subprocess.check_output([sys.executable, runner, "--architecture", args.architecture,
                                     "--runtime-profile", args.runtime_profile, "--list-tests"],
                                    text=True).splitlines()
    executables = ctest_executables(build, "^sdl_(window|input)$")
    if args.consumer_build_directory:
        executables.extend(ctest_executables(build, "^(font_locator|sdl_app_modal|sdl_app_file_native)$"))
        consumer = (ROOT / args.consumer_build_directory).resolve(strict=True)
        executables.extend(ctest_executables(consumer, "^sdl_consumer_(c|cpp)$"))
    if not names or sorted(names) != sorted(path.name for path in executables):
        raise ValueError("CTest inventory does not match the runtime runner.")
    for path in executables:
        print(audit(path, args.architecture, "Crt"))
    cache = dict(re.findall(r"^([^#/:\n][^:\n]*):[^=\n]+=(.*)$",
                            (build / "CMakeCache.txt").read_text(encoding="utf-8"), re.MULTILINE))
    if cache.get("SDL_STATIC") != "ON" or cache.get("SDL_SHARED") != "OFF":
        raise ValueError("The runtime bundle requires SDL_STATIC=ON and SDL_SHARED=OFF.")
    source = cache.get("FETCHCONTENT_SOURCE_DIR_TACTIK_SDL")
    if not source:
        source = Path(cache["FETCHCONTENT_BASE_DIR"]) / "tactik_sdl-src"
    info = [f"Target architecture: {args.architecture}",
            "Build configuration: " + cache.get("CMAKE_BUILD_TYPE", "not recorded"),
            f"Runtime profile: {args.runtime_profile}",
            "Prepared UTC: " + datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")]
    if (ROOT / ".git").exists() and shutil.which("git"):
        revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
        changes = subprocess.check_output(["git", "status", "--porcelain", "--untracked-files=no"],
                                          cwd=ROOT, text=True)
        info.append(f"Packaging checkout: {revision}" + (" (tracked files modified)" if changes else ""))
    for key in ("CMAKE_PROJECT_VERSION", "CMAKE_C_COMPILER", "CMAKE_C_COMPILER_TARGET",
                "CMAKE_MSVC_RUNTIME_LIBRARY", "TACTIK_SDL_ARCHIVE", "SDL_REVISION"):
        if key in cache:
            info.append(f"{key}: {cache[key]}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent) as temp:
        staging = Path(temp)
        for file in [*executables, ROOT / "LICENSE", runner]:
            shutil.copyfile(file, staging / file.name)
        if args.runtime_profile == "SdlGui":
            shutil.copyfile(ROOT / "tests/fonts/caret-fixture.ttf", staging / "caret-fixture.ttf")
        shutil.copyfile(Path(source) / "LICENSE.txt", staging / "LICENSE-SDL.txt")
        (staging / "BUILD-INFO.txt").write_text("\n".join(info) + "\n", encoding="utf-8")
        manifest = [f"{hashlib.sha256(file.read_bytes()).hexdigest()} *{file.name}\n"
                    for file in sorted(staging.iterdir())]
        (staging / "SHA256SUMS.txt").write_text("".join(manifest), encoding="utf-8")
        files = sorted(staging.iterdir())
        with ZipFile(staging / "bundle.zip", "x", ZIP_DEFLATED) as zipped:
            for file in files:
                zipped.write(file, file.name)
        # Roll back only files created by this invocation, including an incomplete ZIP.
        with ExitStack() as rollback:
            output.mkdir(exist_ok=True)
            destinations = [(file, output / file.name) for file in files]
            destinations.append((staging / "bundle.zip", archive))
            for source, destination in destinations:
                with source.open("rb") as content, destination.open("xb") as target:
                    rollback.callback(destination.unlink)
                    shutil.copyfileobj(content, target)
            rollback.pop_all()
    print(f"Runtime bundle: {output}\nRuntime archive: {archive}")
    print(f"Run python test-windows-runtime.py --architecture {args.architecture} "
          f"--runtime-profile {args.runtime_profile} on the target.")


if __name__ == "__main__":
    main()
