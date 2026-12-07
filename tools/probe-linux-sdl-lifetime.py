#!/usr/bin/env python3
"""@file probe-linux-sdl-lifetime.py
@brief Runs a minimal SDL-only lifecycle in a private Sway without Tactik and IME.
"""
import argparse
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile


def main():
    """@brief It has embedded Xvfb/Sway and passes SDL-only code without suppressions.
    The library directory and framebuffer selection apply only to the reproducer, not to the compositor.
    Native regime needs support CPU Framebuffer in the verifiable SDL backend.
    Own floating windows so that compositor accepts resize reproducer requests.
    @return Child process code; exception if the private server cannot be prepared.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--sway-prefix", type=Path, default=Path("/usr"))
    parser.add_argument("--cycles", type=int, choices=range(1, 101), default=1)
    parser.add_argument("--output", type=Path, default=Path("build/sdl-lifetime"))
    parser.add_argument("--library-directory", type=Path,
                        help="Prepend a private library directory for the SDL-only application")
    parser.add_argument("--framebuffer", choices=("native", "texture"),
                        help="Select native CPU presentation or SDL's accelerated texture path")
    parser.add_argument("--session", action="store_true", help=argparse.SUPPRESS)
    arguments = parser.parse_args()
    for name in ("executable", "sway_prefix", "output"):
        setattr(arguments, name, getattr(arguments, name).resolve())
    application_arguments = []
    if arguments.library_directory is not None:
        arguments.library_directory = arguments.library_directory.resolve()
        if not arguments.library_directory.is_dir():
            parser.error("--library-directory must name an existing directory")
        application_arguments = ["--library-directory", str(arguments.library_directory)]
    if arguments.framebuffer is not None:
        application_arguments += ["--framebuffer", arguments.framebuffer]
    if not arguments.session:
        return subprocess.run([
            "xvfb-run", "-a", "-s", "-screen 0 1024x768x24 -nolisten tcp -noreset",
            sys.executable, str(Path(__file__).resolve()), "--session",
            "--executable", str(arguments.executable), "--sway-prefix", str(arguments.sway_prefix),
            "--cycles", str(arguments.cycles), "--output", str(arguments.output)]
            + application_arguments,
            check=False).returncode
    # General preparation of your own compositor; Fcitx and IME application are not launched.
    helpers = runpy.run_path(str(Path(__file__).with_name("test-linux-ime.py")))
    arguments.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="tactik-sdl-only-") as temporary:
        session = Path(temporary)
        (session / "runtime").mkdir(mode=0o700)
        environment = dict(os.environ)
        for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "SDL_IM_MODULE", "SWAYSOCK"):
            environment.pop(name, None)
        environment.update({
            "LD_LIBRARY_PATH": str(arguments.sway_prefix / "lib" / "x86_64-linux-gnu"),
            "PATH": str(arguments.sway_prefix / "bin") + ":" + environment["PATH"],
            "XDG_RUNTIME_DIR": str(session / "runtime"),
            "XDG_CONFIG_HOME": str(session / "config"),
            "XDG_CACHE_HOME": str(session / "cache"), "SDL_VIDEO_DRIVER": "wayland"})
        with (arguments.output / "sway.log").open("w", encoding="utf-8") as log:
            compositor = helpers["start_sway"](environment, arguments.sway_prefix, session, log)
            try:
                # Only private compositor: tiled-size does not check real SDL resize.
                helpers["command"](environment, "swaymsg", "for_window [all] floating enable")
                # Compare the application dependencies, keeping the previous libraries of your own Sway.
                application_environment = dict(environment)
                if arguments.library_directory is not None:
                    application_environment["LD_LIBRARY_PATH"] = (
                        str(arguments.library_directory) + ":" + environment["LD_LIBRARY_PATH"])
                if arguments.framebuffer is not None:
                    # SDL chooses its own implementation; the lack of a native surface remains a bug.
                    application_environment["SDL_FRAMEBUFFER_ACCELERATION"] = (
                        "0" if arguments.framebuffer == "native" else "1")
                return subprocess.run([str(arguments.executable), str(arguments.cycles)],
                                      env=application_environment, check=False).returncode
            finally:
                helpers["stop_process"](compositor)


if __name__ == "__main__":
    raise SystemExit(main())
