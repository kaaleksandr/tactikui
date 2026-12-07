"""Shared command-line and Visual Studio configuration for Windows builds."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent

# Windows uses the ANSI code page for pipes by default. Keep paths readable in CI/build logs.
if hasattr(sys.stdout, "reconfigure") and not os.environ.get("PYTHONIOENCODING"):
    sys.stdout.reconfigure(encoding="utf-8")


def architecture(parser, required=False):
    """Add the x86/x64 target option to parser, defaulting to x86 unless required."""
    parser.add_argument("--architecture", "-Architecture", choices=("x86", "x64"),
                        required=required, default=None if required else "x86")


def configuration(parser):
    """Add the Release/Debug build configuration option to parser."""
    parser.add_argument("--configuration", "-Configuration", choices=("Release", "Debug"),
                        default="Release")


def build_directory(parser, default=None, required=False):
    """Accept an absolute or repository-relative build directory in parser."""
    parser.add_argument("--build-directory", "-BuildDirectory", type=Path,
                        default=default, required=required)


def script(name, *arguments):
    """Run a repository tool with this interpreter, raising on a nonzero exit."""
    subprocess.run([sys.executable, TOOLS / name, *arguments], check=True)


def visual_studio():
    """Return the Visual Studio installation with C++ tools or raise on discovery failure."""
    locator = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    installs = subprocess.check_output(
        [locator, "-latest", "-products", "*", "-requires",
         "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath",
         "-utf8"], encoding="utf-8-sig").splitlines()
    if not installs:
        raise RuntimeError("Visual Studio with the C++ build tools is required.")
    return Path(installs[0])


class Toolchain:
    """Clang, Ninja and the SDK environment for one MSVC target architecture."""

    def __init__(self, arch):
        """Locate the installed tools and capture vcvarsall output for arch in a private environment."""
        studio = visual_studio()
        self.llvm = studio / "VC/Tools/Llvm/x64/bin"
        if not (self.llvm / "clang.exe").is_file():
            self.llvm = studio / "VC/Tools/Llvm/bin"
        self.ninja = studio / "Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
        self.target = {"x86": "i686", "x64": "x86_64"}[arch] + "-pc-windows-msvc"
        batch = studio / "VC/Auxiliary/Build/vcvarsall.bat"
        # cmd parses the text following /c itself. /u keeps Unicode paths intact in set's output.
        command = f'"{os.environ["COMSPEC"]}" /d /u /c call "{batch}" {arch} >nul && set'
        environment = subprocess.check_output(command, encoding="utf-16-le")
        self.env = {line.partition("=")[0].upper(): line.partition("=")[2]
                    for line in environment.splitlines() if "=" in line and not line.startswith("=")}
        self.cmake = shutil.which("cmake", path=self.env["PATH"])
        if not self.cmake:
            raise RuntimeError("CMake was not found in the developer environment.")

    def arguments(self, config, clang_cl=False):
        """Return Ninja and compiler selection arguments for CMake and the requested configuration."""
        cc = self.llvm / ("clang-cl.exe" if clang_cl else "clang.exe")
        cxx = cc if clang_cl else self.llvm / "clang++.exe"
        return ["-G", "Ninja", f"-DCMAKE_BUILD_TYPE={config}", f"-DCMAKE_MAKE_PROGRAM={self.ninja}",
                f"-DCMAKE_C_COMPILER={cc}", f"-DCMAKE_CXX_COMPILER={cxx}",
                f"-DCMAKE_C_COMPILER_TARGET={self.target}", f"-DCMAKE_CXX_COMPILER_TARGET={self.target}"]

    def run(self, *args):
        """Execute a command with the selected SDK environment, raising on failure."""
        subprocess.run(args, env=self.env, check=True)


def text_prefix(arch, config):
    """Build missing pinned text libraries and return their architecture-specific install path."""
    prefix = ROOT / "build/text-stack" / f"{arch}-{config.lower()}" / "install"
    if not (prefix / "share/tactik/text-stack.json").is_file():
        script("build-text-stack.py", "--architecture", arch, "--configuration", config)
    return prefix


def build_main(fixed_arch=None):
    """Configure, build, optionally run CTest, and audit executables for the selected architecture."""
    parser = argparse.ArgumentParser(description=build_main.__doc__)
    if fixed_arch is None:
        architecture(parser, required=True)
    configuration(parser)
    build_directory(parser)
    parser.add_argument("--skip-tests", "-SkipTests", action="store_true")
    parser.add_argument("--enable-font-locator", "-EnableFontLocator", action="store_true")
    parser.add_argument("--source-directory", "-SourceDirectory", type=Path, default=ROOT)
    parser.add_argument("--cmake-arguments", "-CMakeArguments", nargs=argparse.REMAINDER, default=[],
                        help="Pass all remaining arguments verbatim to CMake.")
    args = parser.parse_args()
    arch = fixed_arch or args.architecture
    build = (ROOT / (args.build_directory or f"build/{arch}")).resolve()
    source = (ROOT / args.source_directory).resolve()
    tc = Toolchain(arch)
    options = tc.arguments(args.configuration) + [
        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>",
        "-DTACTIK_REQUIRE_X86=" + ("ON" if arch == "x86" else "OFF"), "-DBUILD_TESTING=ON"]
    if args.enable_font_locator:
        options.append("-DTACTIK_BUILD_FONT_LOCATOR=ON")
    if source == ROOT:
        overrides = {}
        for arg in args.cmake_arguments:
            match = re.fullmatch(r"-D(\w+)(?::\w+)?=(.*)", arg)
            if match:
                overrides[match[1]] = match[2]
        options.append("-DTACTIK_BUILD_NATIVE_UI=OFF")
        if overrides.get("TACTIK_BUILD_GUI", "ON").upper() not in ("OFF", "FALSE", "0"):
            options.extend(f"-DTACTIK_{name}=ON" for name in (
                "BUILD_GUI", "BUILD_SDL_PLATFORM", "BUILD_TEXT", "BUILD_SDL_APP",
                "BUILD_SDL_APP_TEXT", "BUILD_FONT_LOCATOR", "INSTALL_SDL", "TEST_SDL", "TEST_TEXT"))
            examples = overrides.get("TACTIK_BUILD_EXAMPLES", "ON")
            options.append(f"-DTACTIK_BUILD_SDL_EXAMPLES={examples}")
            if "TACTIK_TEXT_PREFIX" not in overrides:
                options.append(f"-DTACTIK_TEXT_PREFIX={text_prefix(arch, args.configuration)}")
    tc.run(tc.cmake, "-S", source, "-B", build, *options, *args.cmake_arguments)
    tc.run(tc.cmake, "--build", build, "--config", args.configuration)
    if not args.skip_tests:
        tc.run(Path(tc.cmake).with_name("ctest.exe"), "--test-dir", build, "-C",
               args.configuration, "--output-on-failure")
    executables = sorted(build.glob("*.exe"))
    if not executables:
        raise RuntimeError(f"No executables to audit in {build}")
    script("audit-pe.py", "--architecture", arch, "--dependency-profile", "Crt", "--path", *executables)
