"""Build, relocate and exercise the SDL SDK in the Windows CI architecture matrix."""

import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from windows_build import Toolchain


def main():
    """Build and relocate the Release SDK, then check its documentation and consumers."""
    arch = os.environ["CI_ARCHITECTURE"]
    directory = Path("build/ci").resolve()
    stack = directory / "text-stack"
    build = directory / f"sdl-{arch}"
    subprocess.run([sys.executable, "tools/build-text-stack.py", "--architecture", arch,
                    "--configuration", "Release", "--build-directory", stack, "--jobs", "2"], check=True)
    windows = [sys.executable, "tools/build-windows.py", "--architecture", arch, "--configuration", "Release"]
    subprocess.run([*windows, "--build-directory", build, "--enable-font-locator", "--cmake-arguments",
                    "-DTACTIK_BUILD_NATIVE_UI=OFF", "-DTACTIK_BUILD_SDL_APP_TEXT=ON",
                    "-DTACTIK_BUILD_SDL_EXAMPLES=ON", "-DTACTIK_BUILD_IME_ACCEPTANCE=ON",
                    "-DTACTIK_INSTALL_SDL=ON", "-DTACTIK_TEST_SDL=ON", "-DTACTIK_TEST_TEXT=ON",
                    "-DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON",
                    f"-DTACTIK_TEXT_PREFIX={stack / (arch + '-release') / 'install'}"], check=True)
    install = directory / f"sdl-install-{arch}"
    relocated = directory / f"sdl-relocated-{arch}"
    subprocess.run(["cmake", "--install", build, "--prefix", install], check=True)
    install.rename(relocated)
    documentation = relocated / "share/doc/TactikUI"
    subprocess.run([sys.executable, "tools/check-doc-links.py", documentation], check=True)
    toolchain = Toolchain(arch)
    examples = directory / f"sdk-examples-{arch}"
    toolchain.run(toolchain.cmake, "-S", documentation / "examples", "-B", examples,
                  *toolchain.arguments("Release"), f"-DCMAKE_PREFIX_PATH={relocated}",
                  "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded")
    toolchain.run(toolchain.cmake, "--build", examples, "--parallel", "2", "--target",
                  "demo_utf8", "demo_cpp_utf8", "example_gif_animation")

    for component in ("sdl", "ui", "ui_cpp", "default"):
        subprocess.run([*windows, "--source-directory", "tests/sdl_consumer", "--build-directory",
                        directory / f"sdl-consumer-{arch}-{component}", "--cmake-arguments",
                        f"-DCMAKE_PREFIX_PATH={relocated}",
                        "-DTACTIK_CONSUMER_FONT=C:/Windows/Fonts/segoeui.ttf",
                        f"-DTACTIK_CONSUMER_COMPONENT={component}"], check=True)


if __name__ == "__main__":
    main()
