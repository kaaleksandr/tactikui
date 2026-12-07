"""Build and test the Linux core and optional SDL integration through WSL."""

import argparse
import subprocess

from windows_build import ROOT


def main():
    """Run the configured headless tests and, when selected, GUI tests on X11 and/or Wayland."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--distribution", "-Distribution", default="Debian")
    parser.add_argument("--configuration", "-Configuration", choices=("Release", "Debug"), default="Debug")
    parser.add_argument("--video-driver", "-VideoDriver", choices=("x11", "wayland", "both"), default="both")
    parser.add_argument("--core-only", "-CoreOnly", action="store_true")
    parser.add_argument("--skip-gui", "-SkipGui", action="store_true")
    args = parser.parse_args()
    build = f"build/linux-{args.configuration.lower()}"
    wsl = ["wsl.exe", "-d", args.distribution, "--cd", ROOT, "--"]
    enabled = "OFF" if args.core_only else "ON"
    options = [f"-DTACTIK_{name}={enabled}" for name in (
        "BUILD_GUI", "TEST_SDL", "TEST_TEXT", "BUILD_SDL_PLATFORM", "BUILD_TEXT", "BUILD_SDL_APP",
        "BUILD_SDL_APP_TEXT", "BUILD_FONT_LOCATOR", "INSTALL_SDL", "BUILD_SDL_EXAMPLES")]
    subprocess.run([*wsl, "cmake", "-S", ".", "-B", build, "-G", "Ninja",
                    f"-DCMAKE_BUILD_TYPE={args.configuration}", "-DBUILD_TESTING=ON",
                    "-DTACTIK_BUILD_NATIVE_UI=OFF", *options], check=True)
    subprocess.run([*wsl, "cmake", "--build", build], check=True)
    subprocess.run([*wsl, "ctest", "--test-dir", build, "--output-on-failure", "-LE", "gui",
                    "--no-tests=error"], check=True)
    if not args.core_only and not args.skip_gui:
        drivers = ("x11", "wayland") if args.video_driver == "both" else (args.video_driver,)
        for driver in drivers:
            subprocess.run([*wsl, "python3", "tools/test-linux-gui.py", "--driver", driver,
                            build, "--output-on-failure", "--no-tests=error"], check=True)


if __name__ == "__main__":
    main()
