"""Install the SDL SDK and verify C99/C++14 consumers, CRT startup and binary hardening."""

import argparse
import json
from pathlib import Path
import re
import subprocess

from pe_audit import audit
from windows_build import ROOT, Toolchain, architecture, build_directory, text_prefix


def check_commands(build, consumer):
    """Check strong stack protection for project sources and language modes for external consumers."""
    commands = json.loads((build / "compile_commands.json").read_text(encoding="utf-8"))
    if consumer:
        if sorted(Path(entry["file"]).suffix for entry in commands) != [".c", ".cpp"]:
            raise ValueError("Expected one C99 and one C++14 consumer.")
    else:
        commands = [entry for entry in commands if ROOT / "src" in Path(entry["file"]).parents]
        if not commands:
            raise ValueError("No Tactik library sources in the compilation database.")
    for entry in commands:
        flags = entry["command"].split()
        if "-fstack-protector-strong" not in flags or "-fno-stack-protector" in flags:
            raise ValueError(f"Strong stack protection is missing: {entry['file']}")
        if consumer:
            standard = "-std=c99" if entry["file"].endswith(".c") else "-std=c++14"
            if standard not in flags:
                raise ValueError(f"{standard} is missing: {entry['file']}")


def inspect_consumer(name, directory, tc, arch):
    """Verify one consumer's entry point, load config and imports, then run it for up to 30 seconds."""
    build = directory / "consumer"
    startup = "_mainCRTStartup" if arch == "x86" else "mainCRTStartup"
    mapping = (build / f"{name}.map").read_text(encoding="utf-8")
    address = r"([0-9a-f]+:[0-9a-f]+)"
    symbol = re.search(r"^\s*" + address + r"\s+" + startup + r"\s", mapping, re.I | re.M)
    entry = re.search(r"^\s*entry point at\s+" + address, mapping, re.I | re.M)
    if not symbol or not entry or symbol[1].lower() != entry[1].lower():
        raise ValueError(f"{name} entry point does not match {startup}.")
    executable = build / f"{name}.exe"
    info = subprocess.check_output([tc.llvm / "llvm-readobj.exe", "--file-headers",
                                    "--coff-load-config", "--coff-imports", executable], env=tc.env)
    (directory / f"{name}-pe.txt").write_bytes(info)
    machine = "I386" if arch == "x86" else "AMD64"
    for pattern in [rf"Machine:\s+IMAGE_FILE_MACHINE_{machine}\b",
                    r"SecurityCookie:\s+0x(?!0(?:\s|$))[0-9a-fA-F]+",
                    "IMAGE_DLL_CHARACTERISTICS_DYNAMIC_BASE", "IMAGE_DLL_CHARACTERISTICS_NX_COMPAT"]:
        if not re.search(pattern.encode("ascii"), info):
            raise ValueError(f"{name} failed load configuration check: {pattern}")
    print(audit(executable, arch, "Crt"))
    stdout = directory / f"{name}.stdout.txt"
    stderr = directory / f"{name}.stderr.txt"
    with stdout.open("wb") as out, stderr.open("wb") as err:
        result = subprocess.run([executable], cwd=build, env=tc.env, timeout=30, stdout=out,
                                stderr=err, creationflags=subprocess.CREATE_NO_WINDOW)
    for log in (stdout, stderr):
        print(log.read_text(encoding="utf-8", errors="replace"), end="")
    result.check_returncode()


def main():
    """Build the release package and its external consumers and save their inspection reports."""
    parser = argparse.ArgumentParser(description=__doc__)
    architecture(parser)
    build_directory(parser)
    args = parser.parse_args()
    arch = args.architecture
    directory = (ROOT / (args.build_directory or f"build/crt-consumer/{arch}")).resolve()
    library = directory / "library"
    install = directory / "install"
    tc = Toolchain(arch)
    common = tc.arguments("Release") + ["-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded",
                                        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]
    tc.run(tc.cmake, "-S", ROOT, "-B", library, *common,
           "-DTACTIK_REQUIRE_X86=" + ("ON" if arch == "x86" else "OFF"),
           "-DTACTIK_BUILD_GUI=ON", "-DTACTIK_BUILD_NATIVE_UI=OFF", "-DTACTIK_BUILD_SDL_PLATFORM=ON",
           "-DTACTIK_BUILD_TEXT=ON", "-DTACTIK_BUILD_SDL_APP=ON", "-DTACTIK_BUILD_SDL_APP_TEXT=ON",
           "-DTACTIK_BUILD_FONT_LOCATOR=ON", "-DTACTIK_INSTALL_SDL=ON", "-DTACTIK_BUILD_EXAMPLES=OFF",
           "-DTACTIK_BUILD_SDL_EXAMPLES=OFF", "-DBUILD_TESTING=OFF",
           f"-DTACTIK_TEXT_PREFIX={text_prefix(arch, 'Release')}", f"-DCMAKE_INSTALL_PREFIX={install}",
           "-DCMAKE_INSTALL_LIBDIR=lib")
    tc.run(tc.cmake, "--build", library, "--config", "Release")
    check_commands(library, consumer=False)
    tc.run(tc.cmake, "--install", library, "--config", "Release")
    consumer = directory / "consumer"
    tc.run(tc.cmake, "-S", ROOT / "tests/consumer", "-B", consumer, *common,
           f"-DTactikUI_DIR={install / 'lib/cmake/TactikUI'}", f"-DCMAKE_PREFIX_PATH={install}")
    tc.run(tc.cmake, "--build", consumer, "--config", "Release")
    check_commands(consumer, consumer=True)
    symbols = subprocess.check_output([tc.llvm / "llvm-nm.exe", "--undefined-only",
                                       install / "lib/tactik_sdl_app.lib"], env=tc.env)
    (directory / "library-symbols.txt").write_bytes(symbols)
    if not re.search(rb"__security_(cookie|check_cookie)", symbols):
        raise ValueError("No stack-cookie reference in the installed library.")
    for name in ("tactik_consumer", "tactik_consumer_c"):
        inspect_consumer(name, directory, tc, arch)
    print(f"{arch} installed C99 and C++14 consumer checks passed.")


if __name__ == "__main__":
    main()
