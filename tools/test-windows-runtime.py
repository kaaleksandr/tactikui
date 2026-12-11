"""Verify and run a standalone SDL smoke bundle. Compatible with Python 3.8 on Windows 7 SP1."""

import argparse
from datetime import datetime, timezone
import hashlib
import os
from pathlib import Path
import platform
import re
import struct
import subprocess
import sys
import time

SMOKE_TESTS = {"test_sdl.exe": (), "test_sdl_input.exe": ()}
GUI_TESTS = {
    **SMOKE_TESTS,
    "test_font_locator.exe": (),
    "test_sdl_app_modal.exe": (),
    "test_sdl_app_file.exe": ("--native",),
    "sdl_consumer_c.exe": (),
    "sdl_consumer_cpp.exe": (),
}
PROFILES = {"SdlSmoke": SMOKE_TESTS, "SdlGui": GUI_TESTS}
GUI_FIXTURES = ("caret-fixture.ttf",)


def utc():
    """Return a UTC timestamp for the runtime report."""
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def verify_files(bundle, arch, tests, report):
    """Check all manifest names, hashes and executable machine types before starting any process."""
    fixtures = GUI_FIXTURES if tests is GUI_TESTS else ()
    required = (*tests, *fixtures, "LICENSE", "test-windows-runtime.py", "BUILD-INFO.txt", "LICENSE-SDL.txt")
    entries = {}
    for line in (bundle / "SHA256SUMS.txt").read_text(encoding="utf-8-sig").splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r"([a-fA-F0-9]{64}) \*([a-zA-Z0-9_.-]+)", line)
        if not match:
            raise ValueError("Invalid SHA256 manifest entry")
        name = match[2].lower()
        if name in entries:
            raise ValueError(f"Duplicate SHA256 entry for {name}")
        entries[name] = match[1].lower()
    if entries.keys() != {name.lower() for name in required}:
        raise ValueError("SHA256 manifest must contain exactly the required bundle files.")
    for name in required:
        digest = hashlib.sha256((bundle / name).read_bytes()).hexdigest()
        report(f"SHA256 {name} {digest}")
        if digest != entries[name.lower()]:
            raise ValueError(f"SHA256 mismatch for {name}")
    for name in tests:
        with (bundle / name).open("rb") as stream:
            header = stream.read(64)
            if len(header) != 64 or header[:2] != b"MZ":
                raise ValueError(f"Invalid DOS header in {name}")
            pe, = struct.unpack_from("<I", header, 60)
            if pe < 64:
                raise ValueError(f"Invalid PE offset in {name}")
            stream.seek(pe)
            signature, machine = struct.unpack("<4sH", stream.read(6))
        if signature != b"PE\0\0" or machine != {"x86": 0x14c, "x64": 0x8664}[arch]:
            raise ValueError(f"Invalid PE header or architecture in {name}")
        report(f"PE {name} 0x{machine:04X}")


def run_suite(args, bundle, directory, report):
    """Verify the host and files, run each window test with a timeout, and return a failure count."""
    version = sys.getwindowsversion()
    os_arch = os.environ.get("PROCESSOR_ARCHITEW6432") or os.environ.get("PROCESSOR_ARCHITECTURE")
    report(f"Started UTC: {utc()}")
    report(f"OS: {platform.platform()}\nOS build: {version.build}\nOS service pack: {version.service_pack}")
    report(f"OS architecture: {os_arch}\nPython: {platform.python_version()}")
    report(f"Expected executable architecture: {args.architecture}\nRuntime profile: {args.runtime_profile}")
    report(f"Require Windows 7 SP1: {args.require_windows7}")
    report(f"Timeout per test: {args.timeout_seconds} seconds")
    if args.require_windows7 and ((version.major, version.minor) != (6, 1)
                                 or version.product_type != 1 or version.service_pack_major < 1):
        raise ValueError("Windows 7 client with Service Pack 1 or later is required.")
    if args.architecture == "x64" and os_arch != "AMD64":
        raise ValueError("The x64 bundle requires x64 Windows.")
    tests = PROFILES[args.runtime_profile]
    verify_files(bundle, args.architecture, tests, report)
    report((bundle / "BUILD-INFO.txt").read_text(encoding="utf-8-sig").rstrip())
    failures = 0
    for name, arguments in tests.items():
        started = time.monotonic()
        prefix = directory / Path(name).stem
        try:
            with prefix.with_suffix(".stdout.txt").open("wb") as out, \
                    prefix.with_suffix(".stderr.txt").open("wb") as err:
                result = subprocess.run([bundle / name, *arguments], cwd=bundle, stdout=out, stderr=err,
                                        env=dict(os.environ, SDL_VIDEO_DRIVER="windows"),
                                        creationflags=subprocess.CREATE_NO_WINDOW,
                                        timeout=args.timeout_seconds)
            report(f"TEST {name} exit={result.returncode}")
            failures += int(result.returncode != 0)
        except subprocess.TimeoutExpired:
            failures += 1
            report(f"TEST {name} TIMEOUT")
        except OSError as error:
            failures += 1
            report(f"TEST {name} ERROR {error}")
        finally:
            report(f"TEST {name} elapsed_ms={int(1000 * (time.monotonic() - started))}")
    report(f"Failed tests: {failures}\nFinished UTC: {utc()}")
    return failures


def main():
    """List test names or write logs into a fresh report directory and return the suite exit code."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", "-Architecture", required=True, choices=("x86", "x64"))
    parser.add_argument("--bundle-directory", "-BundleDirectory", type=Path, default=Path(__file__).parent)
    parser.add_argument("--report-directory", "-ReportDirectory", type=Path)
    parser.add_argument("--timeout-seconds", "-TimeoutSeconds", type=int, default=45,
                        choices=range(1, 601), metavar="1..600")
    parser.add_argument("--require-windows7", "-RequireWindows7", action="store_true")
    parser.add_argument("--list-tests", "-ListTests", action="store_true")
    parser.add_argument("--runtime-profile", "-RuntimeProfile", choices=PROFILES, default="SdlSmoke")
    args = parser.parse_args()
    if args.list_tests:
        print(*PROFILES[args.runtime_profile], sep="\n")
        return 0
    bundle = args.bundle_directory.resolve()
    if not bundle.is_dir():
        parser.error(f"Bundle directory was not found: {bundle}")
    timestamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    directory = (args.report_directory or bundle / f"runtime-report-{timestamp}").resolve()
    directory.mkdir(parents=True, exist_ok=True)
    if any(directory.iterdir()):
        parser.error(f"Report directory is not empty: {directory}")
    with (directory / "runtime-report.txt").open("x", encoding="utf-8") as log:
        def report(line):
            """Print line and flush a copy into the UTF-8 report."""
            print(line)
            print(line, file=log, flush=True)

        try:
            if os.name != "nt":
                raise OSError("The runtime tests require Windows.")
            failures = run_suite(args, bundle, directory, report)
        except (ValueError, OSError, struct.error) as error:
            report(f"RESULT FAIL: {error}")
            return 1
        finally:
            report(f"Report directory: {directory}")
        report("RESULT FAIL" if failures else "RESULT PASS")
        return int(bool(failures))


if __name__ == "__main__":
    if not os.environ.get("PYTHONIOENCODING"):
        sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
