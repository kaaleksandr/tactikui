#!/usr/bin/env python3
"""@file test-linux-gui.py
@brief Run GUI tests on an isolated X11 or Wayland display."""
import argparse
from functools import partial
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import tempfile
import time


def wait_for_wayland(process, address):
    """@brief Wait until Weston accepts clients on its private socket.
    @param process Running Weston subprocess, borrowed by this function.
    @param address AF_UNIX socket path in the temporary runtime directory.
    @return None on success. Raises RuntimeError if Weston exits or times out after 15 seconds.
    """
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError("Weston stopped before accepting clients")
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as probe:
            try:
                probe.connect(str(address))
                return
            except OSError:
                time.sleep(0.05)
    raise RuntimeError("Weston did not accept clients within 15 seconds")


def run_wayland(command, environment, build_directory, scale=1):
    """@brief Run CTest under a nested Weston compositor with a virtual input seat.
    @param command Nonempty list of CTest command arguments.
    @param environment Private environment for the compositor and test processes.
    @param build_directory Existing CMake build directory used to store weston.log.
    @param scale Positive integer output scale, where 1 is 100 percent.
    @return CTest exit code. Raises an exception if the compositor fails to start.
    """
    with tempfile.TemporaryDirectory(prefix="tactik-wayland-") as runtime:
        # Keep the socket private regardless of the inherited umask.
        os.chmod(runtime, 0o700)
        environment["XDG_RUNTIME_DIR"] = runtime
        environment["WAYLAND_DISPLAY"] = "tactik-ci"
        # The X11 backend on Xvfb supplies a keyboard and pointer.
        # The headless backend lacks the input seat required by the native focus tests.
        environment.pop("WAYLAND_SOCKET", None)
        log_path = build_directory / "Testing" / "Temporary" / "weston.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        with log_path.open("w", encoding="utf-8") as log:
            with subprocess.Popen(
                [
                    "weston",
                    "--backend=x11-backend.so",
                    "--renderer=pixman",
                    "--width=1600",
                    "--height=1200",
                    f"--scale={scale}",
                    "--socket=tactik-ci",
                    "--idle-time=0",
                    "--no-config",
                ],
                env=environment,
                stdout=log,
                stderr=subprocess.STDOUT,
            ) as compositor:
                try:
                    wait_for_wayland(compositor, Path(runtime) / "tactik-ci")
                    return subprocess.run(command, env=environment, check=False).returncode
                finally:
                    # Shut down the compositor created for this test session.
                    compositor.terminate()
                    try:
                        compositor.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        compositor.kill()
                        compositor.wait()


def run_x11_session(command, environment, build_directory, wayland_runner=run_wayland):
    """@brief Run Openbox and, when requested, Weston on the private Xvfb display.
    @param command Nonempty list of CTest command arguments.
    @param environment Private environment containing DISPLAY and XAUTHORITY from xvfb-run.
    @param build_directory Existing CMake build directory used to store openbox.log.
    @param wayland_runner Callable that runs the command in a nested Wayland session.
    @return CTest exit code. Raises an exception if the window manager fails to start.
    """
    with tempfile.TemporaryDirectory(prefix="tactik-openbox-") as runtime:
        config = Path(runtime) / "rc.xml"
        # Use a private configuration to keep desktop settings out of the tests.
        config.write_text(
            '<openbox_config xmlns="http://openbox.org/3.4/rc">'
            '<focus><followMouse>no</followMouse></focus></openbox_config>',
            encoding="utf-8",
        )
        log_path = build_directory / "Testing" / "Temporary" / "openbox.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        with log_path.open("w", encoding="utf-8") as log:
            with subprocess.Popen(
                ["openbox", "--sm-disable", "--config-file", str(config)],
                env=environment,
                stdout=log,
                stderr=subprocess.STDOUT,
            ) as manager:
                try:
                    deadline = time.monotonic() + 15
                    while True:
                        if manager.poll() is not None:
                            raise RuntimeError("Openbox stopped before claiming the display")
                        probe = subprocess.run(
                            ["xprop", "-root", "_NET_SUPPORTING_WM_CHECK"],
                            env=environment,
                            capture_output=True,
                            text=True,
                            check=False,
                        )
                        if probe.returncode == 0 and "window id # 0x" in probe.stdout:
                            break
                        if time.monotonic() >= deadline:
                            raise RuntimeError(
                                "Openbox did not claim the display within 15 seconds"
                            )
                        time.sleep(0.05)
                    if environment["SDL_VIDEO_DRIVER"] == "wayland":
                        return wayland_runner(command, environment, build_directory)
                    return subprocess.run(command, env=environment, check=False).returncode
                finally:
                    manager.terminate()
                    try:
                        manager.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        manager.kill()
                        manager.wait()


def main():
    """@brief Select the display driver and forward the remaining arguments to CTest.
    @details Extra runtime libraries apply only to CTest and its child processes.
    @return CTest exit code, or 2 for invalid arguments or failure to start the display server.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", required=True, choices=("x11", "wayland"))
    parser.add_argument("--scale", type=int, default=1, help="Integer Weston output scale")
    parser.add_argument("--x11-session", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--library-directory", type=Path,
                        help="Private library directory for the test applications only")
    parser.add_argument("build_directory", type=Path)
    parser.add_argument("ctest_arguments", nargs=argparse.REMAINDER)
    arguments = parser.parse_args()
    if arguments.scale < 1 or (arguments.driver != "wayland" and arguments.scale != 1):
        parser.error("--scale requires a positive integer and the Wayland driver")
    build_directory = arguments.build_directory.resolve()
    library_arguments = []
    if arguments.library_directory is not None:
        arguments.library_directory = arguments.library_directory.resolve()
        if not arguments.library_directory.is_dir():
            parser.error("--library-directory must name an existing directory")
        library_arguments = ["--library-directory", str(arguments.library_directory)]
    required = ("ctest", "xvfb-run", "Xvfb", "xauth", "openbox", "xprop")
    if arguments.driver == "wayland":
        required += ("weston",)
    missing = [name for name in required if not shutil.which(name)]
    if missing or not (build_directory / "CTestTestfile.cmake").is_file():
        parser.error(
            "Missing tools or CTest build: " + ", ".join(missing or [str(build_directory)])
        )
    environment = os.environ.copy()
    environment["SDL_VIDEO_DRIVER"] = arguments.driver
    # Serialize tests that compete for native keyboard focus and pointer capture.
    environment["CTEST_PARALLEL_LEVEL"] = "1"
    command = [
        "ctest",
        "--test-dir",
        str(build_directory),
        "--output-on-failure",
        "--no-tests=error",
        "-L",
        "gui",
    ] + arguments.ctest_arguments
    if arguments.library_directory is not None:
        # Apply the library path only to CTest and the applications it launches.
        library_path = str(arguments.library_directory)
        if environment.get("LD_LIBRARY_PATH"):
            library_path += ":" + environment["LD_LIBRARY_PATH"]
        command = ["env", "LD_LIBRARY_PATH=" + library_path] + command
    try:
        if arguments.x11_session:
            return run_x11_session(
                command, environment, build_directory, partial(run_wayland, scale=arguments.scale)
            )
        # xvfb-run reserves the display and closes Xvfb using its own Xauthority cookie.
        environment.pop("WAYLAND_DISPLAY", None)
        environment.pop("WAYLAND_SOCKET", None)
        # Keep the server alive across SDL_Init/SDL_Quit cycles within a single test.
        return subprocess.run(
            [
                "xvfb-run",
                "-a",
                "-s",
                "-screen 0 1600x1200x24 -nolisten tcp -noreset",
                sys.executable,
                str(Path(__file__).resolve()),
                "--driver",
                arguments.driver,
                "--scale",
                str(arguments.scale),
                "--x11-session",
            ] + library_arguments + [str(build_directory)] + arguments.ctest_arguments,
            env=environment,
            check=False,
        ).returncode
    except (OSError, RuntimeError) as error:
        print(str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
