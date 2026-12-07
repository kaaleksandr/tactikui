"""Regression checks for the PE import auditor. Fixtures are inspected as data and never run."""

import argparse
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from pe_audit import audit


def put_string(image, offset, value):
    """Write a NUL-terminated ASCII string at a file offset in the test image."""
    data = value.encode("ascii") + b"\0"
    image[offset:offset + len(data)] = data


def fixture(arch, dll="kernel32.dll", symbol="ExitProcess", dll_offset=0x260, symbol_offset=0x282):
    """Build a PE32 or PE32+ image containing exactly one named import at the requested offsets."""
    image = bytearray(0x700)
    wide = arch == "x64"
    size = 240 if wide else 224
    optional = 0x98
    directories = optional + (112 if wide else 96)
    struct.pack_into("<H", image, 0, 0x5a4d)
    struct.pack_into("<I", image, 0x3c, 0x80)
    struct.pack_into("<IHH", image, 0x80, 0x4550, 0x8664 if wide else 0x14c, 1)
    struct.pack_into("<H", image, 0x94, size)
    struct.pack_into("<H", image, optional, 0x20b if wide else 0x10b)
    struct.pack_into("<HH", image, optional + 48, 6, 1)
    struct.pack_into("<I", image, optional + 60, 0x200)
    struct.pack_into("<H", image, optional + 68, 3)
    struct.pack_into("<I", image, directories - 4, 16)
    struct.pack_into("<II", image, directories + 8, 0x1000, 40)
    struct.pack_into("<IIII", image, optional + size + 8, 0x400, 0x1000, 0x400, 0x200)
    # The single section maps file offsets starting at 0x200 to RVA 0x1000.
    name = dll_offset + (0xe00 if dll_offset >= 0x200 else 0)
    hint = symbol_offset - 2 + (0xe00 if symbol_offset >= 0x200 else 0)
    struct.pack_into("<IIIII", image, 0x200, 0x1040, 0, 0, name, 0x1040)
    struct.pack_into("<Q" if wide else "<I", image, 0x240, hint)
    put_string(image, dll_offset, dll)
    put_string(image, symbol_offset, symbol)
    return image


def check_architecture(arch, directory):
    """Write each scenario into directory and return the number of expected outcomes verified."""
    count = 0

    def check(name, image, expected=None, profile="Windows7", skip=False):
        """Audit a fixture and require one import or the specified diagnostic substring."""
        nonlocal count
        path = directory / f"{arch}-{name}.exe"
        path.write_bytes(image)
        try:
            summary = audit(path, arch, profile, skip)
        except ValueError as error:
            if expected is None or expected not in str(error):
                raise AssertionError(f"{path.name}: expected {expected!r}, got {error}") from error
        else:
            if expected or ", 1 imports;" not in summary:
                raise AssertionError(f"{path.name}: expected {expected or 'one import'}, got {summary}")
        count += 1
        print(f"PASS {arch}/{name}")

    check("valid", fixture(arch))
    image = fixture(arch, "ucrtbase.dll", "malloc")
    struct.pack_into("<H", image, 0x98 + 70, 0x140)
    check("crt-runtime", image, profile="Crt")
    check("crt-denied-by-win7-profile", image, "prohibited DLL")
    for flag, name in [(0x40, "dep"), (0x100, "aslr")]:
        struct.pack_into("<H", image, 0x98 + 70, flag)
        check(f"crt-requires-{name}", image, "ASLR and DEP", "Crt")
    for dll in ("unknown.dll", "winmm.dll", "imm32.dll", "setupapi.dll", "version.dll"):
        image = fixture(arch, dll)
        struct.pack_into("<H", image, 0x98 + 70, 0x140)
        if dll == "unknown.dll":
            check("crt-unknown-dll", image, "prohibited DLL", "Crt")
        else:
            check(f"sdl-static-{dll}", image, profile="Crt")
            check(f"sdl-static-denied-{dll}", image, "prohibited DLL")
    for dll, symbols in [
        ("gdi32.dll", ["ExtSelectClipRgn"]),
        ("kernel32.dll", ["GetCalendarInfoEx", "GetLocaleInfoEx", "GetLocalTime", "IsValidLocaleName",
                          "TlsAlloc", "TlsFree", "TlsGetValue", "TlsSetValue"]),
        ("user32.dll", ["BeginDeferWindowPos", "DeferWindowPos", "EndDeferWindowPos",
                        "GetClassLongW", "GetClassLongPtrW"])]:
        for symbol in symbols:
            check(symbol, fixture(arch, dll, symbol))
    for dll, symbol in [("gdi32.dll", "ExtSelectClipRgn2"), ("kernel32.dll", "GetCalendarInfoEx2"),
                        ("user32.dll", "DeferWindowPos2"), ("kernel32.dll", "TlsGetValue2"),
                        ("kernel32.dll", "exitprocess"), ("kernel32.dll", "exitProcess")]:
        check("reject-" + ("mixed-case" if symbol == "exitProcess" else symbol),
              fixture(arch, dll, symbol), "unaudited function")
    check("dll-case-insensitive", fixture(arch, "KERNEL32.DLL"))
    check("skip-function-check", fixture(arch, symbol="exitprocess"), skip=True)
    for name, pos, is_dll, valid in [
        ("function-ends-in-section", 0x5f4, False, True), ("dll-ends-in-section", 0x5f3, True, True),
        ("function-ends-in-headers", 0x1f4, False, True), ("dll-ends-in-headers", 0x1f3, True, True),
        ("function-outside-section-1", 0x5f5, False, False),
        ("function-outside-section-2", 0x5fa, False, False),
        ("dll-outside-section-1", 0x5f4, True, False), ("dll-outside-section-2", 0x5fa, True, False),
        ("function-outside-headers", 0x1f5, False, False), ("dll-outside-headers", 0x1f4, True, False)]:
        image = fixture(arch, **{"dll_offset" if is_dll else "symbol_offset": pos})
        if pos < 0x200 and not valid:
            # Crossing the header boundary overwrites byte zero of OriginalFirstThunk.
            struct.pack_into("<I", image, 0x200, 0)
        check(name, image, None if valid else "Malformed PE:")
        if name.startswith("function-outside-section"):
            check(name + "-skip", image, "Malformed PE:", skip=True)
    directories = 0x98 + (112 if arch == "x64" else 96)
    for name, offset, value, error in [
        ("descriptor-outside-section", directories + 8, 0x13f8, "Malformed PE:"),
        ("thunk-outside-section", 0x200, 0x13fe, "Malformed PE:"),
        ("delay-load", directories + 13 * 8, 0x1100, "unaudited delay-load imports")]:
        image = fixture(arch)
        struct.pack_into("<I", image, offset, value)
        check(name, image, error)
    for ordinal in (7, 410, 411, 412, 413, 414, 0x10000 + 410):
        image = fixture(arch, "kernel32.dll" if ordinal == 7 else "comctl32.dll")
        wide = arch == "x64"
        struct.pack_into("<Q" if wide else "<I", image, 0x240, (1 << (63 if wide else 31)) | ordinal)
        check(f"ordinal-{ordinal}", image, None if 410 <= ordinal <= 413 else "unaudited ordinal")
        if ordinal == 7:
            check("ordinal-skip", image, "unaudited ordinal", skip=True)
    return count


def main():
    """Run the same policy and malformed-image checks against both PE architectures."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-directory", "-BuildDirectory", type=Path,
                        default=ROOT / "build/audit-pe-tests")
    directory = parser.parse_args().build_directory
    directory.mkdir(parents=True, exist_ok=True)
    count = sum(check_architecture(arch, directory) for arch in ("x86", "x64"))
    print(f"PE audit regression checks passed: {count}.")


if __name__ == "__main__":
    main()
