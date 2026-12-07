"""Build the pinned static FreeType, HarfBuzz and FriBidi prefix using Meson and CMake."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import urllib.request

from windows_build import ROOT, TOOLS, Toolchain, architecture, build_directory, configuration


def verified_source(entry, directory, cmake):
    """Check the pinned SHA256 and extract entry into the shared cache, returning its source path."""
    archive = directory / "downloads" / entry["archive"]
    archive.parent.mkdir(parents=True, exist_ok=True)
    if not archive.exists():
        with tempfile.NamedTemporaryFile(dir=archive.parent, delete=False) as output:
            temporary = Path(output.name)
        try:
            print(f"Downloading {entry['archive']}", flush=True)
            urllib.request.urlretrieve(entry["url"], temporary)
            if hashlib.sha256(temporary.read_bytes()).hexdigest() != entry["sha256"]:
                raise ValueError(f"SHA256 mismatch for {entry['archive']}")
            os.replace(temporary, archive)
        finally:
            temporary.unlink(missing_ok=True)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != entry["sha256"]:
        raise ValueError(f"Cached archive SHA256 mismatch: {archive}")
    sources = directory / "sources"
    sources.mkdir(exist_ok=True)
    source = sources / entry["directory"]
    stamp = source / ".tactik-source-sha256"
    if source.exists():
        if not stamp.is_file() or stamp.read_text(encoding="ascii").strip() != entry["sha256"]:
            raise ValueError(f"Unverified source directory: {source}")
    else:
        with tempfile.TemporaryDirectory(dir=sources) as staging:
            subprocess.run([cmake, "-E", "tar", "xf", archive], cwd=staging, check=True)
            extracted = Path(staging) / entry["directory"]
            (extracted / stamp.name).write_text(entry["sha256"], encoding="ascii")
            try:
                extracted.rename(source)
            except FileExistsError:
                if stamp.read_text(encoding="ascii").strip() != entry["sha256"]:
                    raise
    return source


def main():
    """Build the selected configuration and write its license files and completion manifest."""
    parser = argparse.ArgumentParser(description=__doc__)
    architecture(parser, required=True)
    configuration(parser)
    build_directory(parser, Path("build/text-stack"))
    parser.add_argument("--python-path", "-PythonPath", default=sys.executable)
    parser.add_argument("--jobs", "-Jobs", type=int, choices=range(1, 65), metavar="1..64", default=4)
    args = parser.parse_args()
    directory = (ROOT / args.build_directory).resolve()
    stack = TOOLS / "text-stack"
    lock = json.loads((stack / "sources.json").read_text(encoding="utf-8"))
    mode = args.configuration.lower()
    variant = directory / f"{args.architecture}-{mode}"
    variant.mkdir(parents=True, exist_ok=True)
    prefix = variant / "install"
    tc = Toolchain(args.architecture)
    tc.env.update(PATH=os.pathsep.join([str(tc.llvm), str(tc.ninja.parent), tc.env["PATH"]]),
                  PYTHONUTF8="1", PYTHONIOENCODING="utf-8")
    sources = {key: verified_source(entry, directory, tc.cmake) for key, entry in lock.items()}
    meson = [args.python_path, sources["meson"] / "meson.py"]
    compiler = (tc.llvm / "clang-cl.exe").as_posix().replace("'", "\\'")
    crt = "mtd" if mode == "debug" else "mt"
    native = variant / "meson-native.ini"
    native.write_text(f"""[binaries]
c = ['{compiler}', '--target={tc.target}']
c_ld = 'lld-link'
[built-in options]
buildtype = '{mode}'
default_library = 'static'
b_vscrt = '{crt}'
c_args = ['/DWINVER=0x0601', '/D_WIN32_WINNT=0x0601', '/utf-8']
""", encoding="utf-8")
    metadata = prefix / "share/tactik/text-stack.json"
    metadata.unlink(missing_ok=True)
    fribidi = variant / "fribidi"
    setup = ["setup", fribidi, sources["fribidi"], "--native-file", native, "--prefix", prefix,
             "--libdir", "lib", "-Ddocs=false", "-Dbin=false", "-Dtests=false", "-Ddeprecated=true"]
    if (fribidi / "meson-private/coredata.dat").is_file():
        setup.append("--reconfigure")
    tc.run(*meson, *setup)
    tc.run(*meson, "compile", "-C", fribidi, "-j", str(args.jobs))
    tc.run(*meson, "install", "-C", fribidi, "--no-rebuild")
    build = variant / "freetype-harfbuzz"
    tc.run(tc.cmake, "-S", stack, "-B", build, *tc.arguments(args.configuration, clang_cl=True),
           f"-DCMAKE_INSTALL_PREFIX={prefix}", "-DCMAKE_INSTALL_LIBDIR=lib",
           f"-DTACTIK_FREETYPE_SOURCE={sources['freetype']}",
           f"-DTACTIK_HARFBUZZ_SOURCE={sources['harfbuzz']}")
    tc.run(tc.cmake, "--build", build, "--parallel", str(args.jobs))
    tc.run(tc.cmake, "--install", build)
    licenses = prefix / "share/licenses/tactik-text"
    licenses.mkdir(parents=True, exist_ok=True)
    for package, filename in [("freetype", "LICENSE.TXT"), ("freetype", "docs/FTL.TXT"),
                              ("freetype", "docs/GPLv2.TXT"), ("harfbuzz", "COPYING"),
                              ("fribidi", "COPYING")]:
        shutil.copyfile(sources[package] / filename, licenses / f"{package}-{Path(filename).stem}.txt")
    manifest = {key: value["version"] for key, value in lock.items()}
    manifest.update(architecture=args.architecture, configuration=args.configuration, sources=lock,
                    runtime="MultiThreadedDebug" if mode == "debug" else "MultiThreaded")
    metadata.parent.mkdir(parents=True, exist_ok=True)
    metadata.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(f"TACTIK_TEXT_PREFIX={prefix}")


if __name__ == "__main__":
    main()
