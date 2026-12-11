#!/usr/bin/env python3
"""@file test-linux-ime.py
@brief Real X11/Wayland Pinyin reception on own servers and Fcitx5 profile.
"""
import argparse
import ctypes
import json
import os
from pathlib import Path
import queue
import re
import struct
import subprocess
import sys
import tempfile
import threading
import time
from xml.sax.saxutils import escape


def stop_process(process):
    """@brief Completes only its own child process.
    @param process A custom Popen or None; may be already completed.
    @return Nothing; waits no more than five seconds before killing.
    """
    if process is not None and process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)


def collect_output(process, messages):
    """@brief Passes application strings from the pipe to the queue of the testing thread.
    @param process Custom Popen with UTF-8 stdout PIPE.
    @param messages A stream-safe row queue until the application is completed.
    @return Nothing; ends reading at EOF.
    """
    for line in process.stdout:
        messages.put(line.rstrip("\r\n"))
        print(line.rstrip("\r\n"), flush=True)


def expect(messages, records, prefix):
    """@brief Waits for the log to be written, keeping all intermediate events for auditing.
    @param messages Application row queue; not None.
    @param records Change log of current session lines.
    @param prefix Non-empty expected record prefix.
    @return String found; RuntimeError at timeout 15 seconds.
    """
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        try:
            line = messages.get(timeout=0.1)
            records.append(line)
            if line.startswith(prefix):
                return line
        except queue.Empty:
            continue
    raise RuntimeError("Missing IME record: " + repr(prefix))


def command(environment, *arguments):
    """@brief Executes a time-limited command without a shell.
    @param environment A copy of the private session environment.
    @param arguments Separate arguments to the program; the first one specifies the executable.
    @return UTF-8 stdout; exceptions for non-zero result or timeout.
    """
    return subprocess.check_output(arguments, env=environment, text=True, timeout=10).strip()


def geometry(environment, window):
    """@brief Reads the actual coordinates of the X11 client window in pixels of the private screen.
    @param environment The environment of the Xvfb itself.
    @param window The string XID of the existing window.
    @return Dictionary of X/Y/WIDTH/HEIGHT numbers; exception on xdotool failure.
    """
    lines = command(environment, "xdotool", "getwindowgeometry", "--shell", window)
    result = dict((key, int(value)) for key, value in
                  (line.split("=", 1) for line in lines.splitlines()))
    x11 = x11_library()
    display = x11.XOpenDisplay(None)
    if not display:
        raise RuntimeError("Cannot open private display")
    try:
        x = ctypes.c_int()
        y = ctypes.c_int()
        child = ctypes.c_ulong()
        # libxdo adds reparent offset twice; XTranslateCoordinates starts the client.
        if not x11.XTranslateCoordinates(display, int(window, 0), x11.XDefaultRootWindow(display),
                                          0, 0, ctypes.byref(x), ctypes.byref(y), ctypes.byref(child)):
            raise RuntimeError("Cannot translate window coordinates")
        result.update(X=x.value, Y=y.value)
        return result
    finally:
        x11.XCloseDisplay(display)


class XImage(ctypes.Structure):
    """@brief Primary ABI piece XImage, necessary to copy your own Xvfb."""
    _fields_ = [("width", ctypes.c_int), ("height", ctypes.c_int),
                ("xoffset", ctypes.c_int), ("format", ctypes.c_int), ("data", ctypes.c_void_p),
                ("byte_order", ctypes.c_int), ("bitmap_unit", ctypes.c_int),
                ("bitmap_bit_order", ctypes.c_int), ("bitmap_pad", ctypes.c_int),
                ("depth", ctypes.c_int), ("bytes_per_line", ctypes.c_int),
                ("bits_per_pixel", ctypes.c_int), ("red_mask", ctypes.c_ulong),
                ("green_mask", ctypes.c_ulong), ("blue_mask", ctypes.c_ulong)]


def x11_library():
    """@brief Describes the ABI of Xlib functions without third-party Python modules.
    @return The own CDLL object; the caller owns the Display opened through it.
    """
    x11 = ctypes.CDLL("libX11.so.6")
    x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
    x11.XOpenDisplay.restype = ctypes.c_void_p
    x11.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
    x11.XDefaultRootWindow.restype = ctypes.c_ulong
    x11.XTranslateCoordinates.argtypes = [
        ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
        ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_ulong)]
    x11.XGetImage.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
                             ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_int]
    x11.XGetImage.restype = ctypes.POINTER(XImage)
    x11.XDestroyImage.argtypes = [ctypes.POINTER(XImage)]
    x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
    return x11


def capture_screen(path):
    """@brief Saves the BMP of only the Xvfb own screen along with the native candidates.
    @param path Path of artifact; parent folder must exist.
    @return BGRX own bytes; frees XImage/Display even if write fails.
    """
    x11 = x11_library()
    display = x11.XOpenDisplay(None)
    if not display:
        raise RuntimeError("Cannot capture private display")
    image = None
    try:
        image = x11.XGetImage(display, x11.XDefaultRootWindow(display), 0, 0,
                             1024, 768, ctypes.c_ulong(-1).value, 2)
        if not image:
            raise RuntimeError("Cannot obtain private Xvfb surface")
        pixels = image.contents
        if (pixels.bits_per_pixel != 32 or pixels.bytes_per_line != 4096 or
                pixels.byte_order != 0 or pixels.red_mask != 0xff0000 or
                pixels.green_mask != 0xff00 or pixels.blue_mask != 0xff):
            raise RuntimeError("Unexpected Xvfb pixel format")
        data = ctypes.string_at(pixels.data, 4096 * 768)
        header = struct.pack("<2sIHHI", b"BM", 54 + len(data), 0, 0, 54)
        info = struct.pack("<IiiHHIIIIII", 40, 1024, -768, 1, 32, 0, len(data), 2835, 2835, 0, 0)
        path.write_bytes(header + info + data)
        return data
    finally:
        if image:
            x11.XDestroyImage(image)
        x11.XCloseDisplay(display)


def sway_client(environment):
    """@brief Expects a mapped scene and returns its client rectangle in Sway.
    @param environment Enclose your own Sway with SWAYSOCK.
    @return Dictionary X/Y/WIDTH/HEIGHT; RuntimeError after 10 seconds without mapped scene.
    """
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        nodes = [json.loads(command(environment, "swaymsg", "-t", "get_tree", "-r"))]
        while nodes:
            node = nodes.pop()
            if node.get("name") == "Tactik real IME" and node.get("shell") == "xdg_shell":
                rect = node["rect"]
                client = node["window_rect"]
                return {"X": rect["x"] + client["x"], "Y": rect["y"] + client["y"],
                        "WIDTH": client["width"], "HEIGHT": client["height"]}
            nodes.extend(node.get("nodes", []) + node.get("floating_nodes", []))
        time.sleep(0.05)
    raise RuntimeError("Wayland scene did not map")


def sway_host(environment):
    """@brief Wait for Openbox to manage the single nested Sway output before starting Fcitx.
    @param environment Private Xvfb environment shared by Openbox and Sway.
    @return Host XID as a string. Raises RuntimeError after ten seconds without a unique client.
    """
    deadline = time.monotonic() + 10
    while True:
        windows = command(environment, "xprop", "-root", "_NET_CLIENT_LIST")
        clients = re.findall(r"0x[0-9a-fA-F]+", windows)
        if len(clients) == 1:
            return clients[0]
        if time.monotonic() >= deadline:
            raise RuntimeError("Expected one managed Sway host window. Last reply: " + windows)
        time.sleep(0.05)


def wayland_candidates(environment, host, field, baseline, output, expected_scale=1.0):
    """@brief Finds a native pixel change popup at the field in a separate Sway.
    @param environment Custom Xvfb/Sway environment.
    @param host The XID of the unique X11 host-window compositor.
    @param field The rectangle of the field in logical client coordinates.
    @param baseline Screenshot before composition, BGRX 1024×768; borrowed bytes.
    @param output The path of the BMP composition; the popup geometry is preserved next to it.
    @param expected_scale Required compositor scale for these coordinates.
    @return Pair of field anchor and popup in Xvfb pixels, or raises when candidates are missing.
    """
    app = sway_client(environment)
    outer = geometry(environment, host)
    outputs = json.loads(command(environment, "swaymsg", "-t", "get_outputs", "-r"))
    scale = next(item["scale"] for item in outputs if item["active"])
    if abs(scale - expected_scale) > 0.01:
        raise RuntimeError(f"Wayland output scale is {scale}, expected {expected_scale}")
    left = outer["X"] + round((app["X"] + field[0]) * scale)
    bottom = outer["Y"] + round((app["Y"] + field[1] + field[3]) * scale)
    anchor = {"X": left, "Y": bottom}
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        pixels = capture_screen(output)
        rows = []
        for y in range(max(0, bottom - 6), min(768, bottom + round(46 * scale))):
            changed = []
            for x in range(max(0, left - 4), min(1024, left + round(400 * scale))):
                offset = (y * 1024 + x) * 4
                if pixels[offset:offset + 3] != baseline[offset:offset + 3]:
                    changed.append(x)
            # Preedit and caret pixels may overlap the search band. The native popup
            # spans many more columns than the two inline composition characters.
            if changed and changed[-1] - changed[0] + 1 >= 150 * scale:
                rows.append((y, changed[0], changed[-1]))
        if rows:
            x0 = min(row[1] for row in rows)
            y0 = rows[0][0]
            width = max(row[2] for row in rows) - x0 + 1
            height = rows[-1][0] - y0 + 1
            if (left <= x0 <= left + 40 * scale and 150 <= width / scale <= 395 and
                    20 <= height / scale <= 40):
                popup = {"X": x0, "Y": y0, "WIDTH": width, "HEIGHT": height}
                output.with_suffix(".txt").write_text(repr((scale, app, anchor, popup)) + "\n",
                                                      encoding="utf-8")
                return anchor, popup
        time.sleep(0.05)
    raise RuntimeError("Native Wayland candidate popup missing beside the field")


def start_sway(environment, prefix, session, log, window_rules=""):
    """@brief Start a private Sway compositor at the X11 backend's default output size.
    @param environment Private X11 environment updated with SWAYSOCK and WAYLAND_DISPLAY.
    @param prefix Installation prefix containing bin/sway.
    @param session Temporary directory containing the private runtime directory.
    @param log Open file for compositor output, owned by the caller.
    @param window_rules Additional Sway configuration directives, empty for default placement.
    @return Running Popen owned by the caller. Stops Sway and raises on startup failure.
    """
    environment.update(WLR_BACKENDS="x11", WLR_RENDERER="pixman", WLR_X11_OUTPUTS="1")
    environment.pop("SDL_IM_MODULE", None)
    config = session / "sway.conf"
    # Setting a custom mode at startup can leave the wlroots X11 window unmapped.
    config.write_text("xwayland disable\n" + window_rules, encoding="utf-8")
    process = subprocess.Popen([str(prefix / "bin" / "sway"), "-c", str(config)],
                               env=environment, stdout=log, stderr=subprocess.STDOUT)
    try:
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            sockets = list((session / "runtime").glob("sway-ipc*.sock"))
            displays = [path for path in (session / "runtime").glob("wayland-*") if path.is_socket()]
            if sockets and displays:
                environment.update(SWAYSOCK=str(sockets[0]), WAYLAND_DISPLAY=displays[0].name)
                return process
            if process.poll() is not None:
                break
            time.sleep(0.05)
        raise RuntimeError("Private Sway did not become ready")
    except BaseException:
        stop_process(process)
        raise


def candidates(environment, client, field, output):
    """@brief Checks the binding of the current candidate window to the public scene field.
    @param environment The environment of the own Xvfb and Fcitx.
    @param client The string XID of the application.
    @param field The rectangle of the field in the client coordinates at scale 1.
    @param output The path of the text artifact of geometry.
    @return A pair of client and candidate geometry dictionaries; RuntimeError on offset.
    """
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        try:
            windows = command(environment, "xdotool", "search", "--onlyvisible",
                              "--name", "^Fcitx5 Input Window$").splitlines()
            candidate = geometry(environment, windows[0])
            app = geometry(environment, client)
            left = app["X"] + field[0]
            bottom = app["Y"] + field[1] + field[3]
            if (left <= candidate["X"] <= left + 40 and
                    bottom - 4 <= candidate["Y"] <= bottom + 20):
                output.write_text(repr((app, candidate)) + "\n", encoding="utf-8")
                return app, candidate
        except (subprocess.CalledProcessError, IndexError):
            pass
        time.sleep(0.05)
    raise RuntimeError("IME candidates do not follow the field: " +
                       repr((locals().get("app"), locals().get("candidate"), field)))


def run_session(arguments):
    """@brief Check real Pinyin composition and candidate placement on a private display.
    @param arguments Parsed driver, executable, IME prefix, scale option and artifact directory.
    @return Zero on success. Raises an exception if session setup or an acceptance check fails.
    """
    prefix = arguments.ime_prefix
    output = arguments.output
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="tactik-real-ime-") as temporary:
        session = Path(temporary)
        config = session / "config"
        (config / "fcitx5" / "conf").mkdir(parents=True)
        (config / "fcitx5" / "conf" / "xim.conf").write_text(
            "UseOnTheSpot=True\n", encoding="utf-8")
        (session / "runtime").mkdir(mode=0o700)
        (config / "fcitx5" / "profile").write_text(
            "[Groups/0]\nName=Default\nDefault Layout=us\nDefaultIM=pinyin\n\n"
            "[Groups/0/Items/0]\nName=keyboard-us\nLayout=\n\n"
            "[Groups/0/Items/1]\nName=pinyin\nLayout=\n\n[GroupOrder]\n0=Default\n",
            encoding="utf-8")
        fonts = session / "fonts.conf"
        fonts.write_text(
            '<?xml version="1.0"?><!DOCTYPE fontconfig SYSTEM "fonts.dtd">'
            '<fontconfig><dir>/usr/share/fonts</dir><dir>' +
            escape(str(prefix / "share" / "fonts")) + '</dir><cachedir>' +
            escape(str(session / "font-cache")) + '</cachedir></fontconfig>', encoding="utf-8")
        environment = dict(os.environ)
        # Do not inherit IME overrides: checks the default backend setting.
        environment.pop("SDL_IME_IMPLEMENTED_UI", None)
        environment.pop("WAYLAND_DISPLAY", None)
        environment.pop("WAYLAND_SOCKET", None)
        environment.pop("SWAYSOCK", None)
        libraries = prefix / "lib" / "x86_64-linux-gnu"
        environment.update({
            "LIBIME_MODEL_DIRS": str(libraries / "libime"),
            "LD_LIBRARY_PATH": str(libraries),
            "PATH": str(prefix / "bin") + ":" + os.environ["PATH"],
            "FCITX_ADDON_DIRS": str(libraries / "fcitx5"),
            "XDG_DATA_DIRS": str(prefix / "share") + ":/usr/local/share:/usr/share",
            "XDG_CONFIG_HOME": str(config), "XDG_DATA_HOME": str(session / "data"),
            "XDG_CACHE_HOME": str(session / "cache"),
            "XDG_RUNTIME_DIR": str(session / "runtime"), "FONTCONFIG_FILE": str(fonts),
            "SDL_VIDEO_DRIVER": arguments.driver, "SDL_IM_MODULE": "fcitx", "XMODIFIERS": "@im=fcitx",
            "TACTIK_SDL_FONT": "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"})
        application = engine = wm = compositor = None
        with (output / "openbox.log").open("w") as wm_log, \
                (output / "fcitx.log").open("w") as engine_log, \
                (output / "sway.log").open("w") as compositor_log:
            try:
                wm_config = session / "openbox.xml"
                wm_config.write_text(
                    '<openbox_config xmlns="http://openbox.org/3.4/rc">'
                    '<focus><followMouse>no</followMouse></focus></openbox_config>', encoding="utf-8")
                wm = subprocess.Popen(["openbox", "--sm-disable", "--config-file", str(wm_config)], env=environment,
                                      stdout=wm_log, stderr=subprocess.STDOUT)
                deadline = time.monotonic() + 10
                while True:
                    claimed = command(environment, "xprop", "-root", "_NET_SUPPORTING_WM_CHECK")
                    if "window id # 0x" in claimed:
                        break
                    if time.monotonic() >= deadline or wm.poll() is not None:
                        raise RuntimeError("Private Openbox did not become ready")
                    time.sleep(0.05)
                engine_arguments = [str(prefix / "bin" / "fcitx5"), "-D"]
                if arguments.driver == "wayland":
                    compositor = start_sway(
                        environment, prefix, session, compositor_log,
                        'for_window [title="Tactik real IME"] floating enable\n'
                        'for_window [title="Tactik real IME"] resize set 800 500\n'
                        'for_window [title="Tactik real IME"] move position 40 60\n',
                    )
                    window = sway_host(environment)
                else:
                    engine_arguments.append("--disable=wayland")
                engine = subprocess.Popen(engine_arguments, env=environment,
                                          stdout=engine_log, stderr=subprocess.STDOUT)
                # XIM readiness is checked before creating SDL, otherwise SDL will choose another IM.
                deadline = time.monotonic() + 10
                while True:
                    ready = subprocess.run(["fcitx5-remote"], env=environment,
                                           stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                           text=True, timeout=3, check=False)
                    if ready.returncode == 0 and ready.stdout.strip() in ("0", "1", "2"):
                        break
                    if time.monotonic() >= deadline or engine.poll() is not None:
                        raise RuntimeError("Fcitx did not become ready")
                    time.sleep(0.1)
                application = subprocess.Popen([str(arguments.executable),
                                                *(["--editor"] if arguments.editor else [])], env=environment,
                                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                               text=True, encoding="utf-8")
                messages = queue.Queue()
                records = []
                reader = threading.Thread(target=collect_output,
                                          args=(application, messages), daemon=True)
                reader.start()
                ready = expect(messages, records, "READY\t")
                field = [int(value) for value in ready.split("\t")[1:]]
                if arguments.driver == "wayland":
                    sway_client(environment)
                    command(environment, "swaymsg", '[title="Tactik real IME"] focus')
                else:
                    window = command(environment, "xdotool", "search", "--sync", "--onlyvisible",
                                     "--name", "^Tactik real IME$").splitlines()[0]
                command(environment, "xdotool", "windowactivate", "--sync", window)
                deadline = time.monotonic() + 10
                while command(environment, "fcitx5-remote") == "0":
                    if time.monotonic() >= deadline:
                        raise RuntimeError("IME context did not gain focus")
                    time.sleep(0.05)
                # remote -s has an internal D-Bus timeout of 1 sec; the first model load takes longer.
                command(environment, "dbus-send", "--session", "--print-reply", "--reply-timeout=8000",
                        "--dest=org.fcitx.Fcitx5", "/controller",
                        "org.fcitx.Fcitx.Controller1.SetCurrentIM", "string:pinyin")
                command(environment, "fcitx5-remote", "-o")
                baseline = capture_screen(output / "idle-before.bmp")
                command(environment, "xdotool", "type", "--delay", "150", "ni")
                expect(messages, records, "PREEDIT\tni\t")
                if arguments.driver == "wayland":
                    before = wayland_candidates(environment, window, field, baseline,
                                                output / "preedit-before.bmp")
                else:
                    before = candidates(environment, window, field, output / "candidates-before.txt")
                capture_screen(output / "preedit-before.bmp")
                command(environment, "xdotool", "key", "Escape")
                expect(messages, records, "PREEDIT\t\t")
                # The move is done after the undo, then the new composition begins.
                if arguments.driver == "wayland":
                    command(environment, "swaymsg", '[title="Tactik real IME"] move position 100 120')
                    if arguments.fractional_scale:
                        command(environment, "swaymsg", "output * scale 1.25")
                    # Wait for the IPC transaction and frame before the reference image to be applied.
                    time.sleep(0.2)
                else:
                    command(environment, "xdotool", "windowmove", "--sync", window, "30", "30")
                baseline = capture_screen(output / "idle-after.bmp")
                command(environment, "xdotool", "type", "--delay", "150", "ni")
                expect(messages, records, "PREEDIT\tni\t")
                if arguments.driver == "wayland":
                    after = wayland_candidates(environment, window, field, baseline,
                                               output / "preedit-after.bmp",
                                               1.25 if arguments.fractional_scale else 1.0)
                else:
                    after = candidates(environment, window, field, output / "candidates-after.txt")
                capture_screen(output / "preedit-after.bmp")
                for axis in ("X", "Y"):
                    delta = after[0][axis] - before[0][axis]
                    moved = after[1][axis] - before[1][axis]
                    if abs(delta) < 20 or abs(moved - delta) > 4:
                        raise RuntimeError("Candidate position did not track window " + axis)
                command(environment, "xdotool", "key", "space")
                expect(messages, records, "CHANGE\t你\t")
                command(environment, "xdotool", "key", "ctrl+z")
                expect(messages, records, "CHANGE\tseed\t")
                # SDL unloads the drivers to LSan; the map allows to parse the unknown module.
                (output / "application-maps.txt").write_text(
                    Path("/proc", str(application.pid), "maps").read_text(encoding="utf-8"),
                    encoding="utf-8")
                if arguments.driver == "wayland":
                    command(environment, "swaymsg", '[title="Tactik real IME"] kill')
                else:
                    command(environment, "xdotool", "key", "alt+F4")
                closed = expect(messages, records, "CLOSE\tseed\t")
                application.wait(timeout=10)
                reader.join(timeout=2)
                while not messages.empty():
                    records.append(messages.get_nowait())
                (output / "events.log").write_text("\n".join(records) + "\n", encoding="utf-8")
                changes = [line.split("\t")[1] for line in records if line.startswith("CHANGE\t")]
                if (application.returncode or changes != ["你", "seed"] or
                        int(closed.split("\t")[2]) < 4 or "INPUT\t你" not in records):
                    raise RuntimeError("IME commit/cancel/undo contract failed: " + repr(records))
                print("PASS: real " + arguments.driver +
                      " Pinyin preedit, cancel, candidates, commit and undo", flush=True)
                return 0
            finally:
                stop_process(application)
                stop_process(engine)
                stop_process(compositor)
                stop_process(wm)


def main():
    """@brief Decomposes the CLI and creates its own D-Bus/Xvfb without desktop services.
    @return Script code; exclude if dependencies are missing or the check failed.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--driver", choices=("x11", "wayland"), default="x11")
    parser.add_argument("--ime-prefix", type=Path, default=Path("/usr"))
    parser.add_argument("--output", type=Path)
    parser.add_argument("--editor", action="store_true", help="Test the scrolled multiline CodeEditor")
    parser.add_argument("--fractional-scale", action="store_true",
                        help="Change the nested Wayland output from 100%% to 125%% between compositions")
    parser.add_argument("--session", action="store_true", help=argparse.SUPPRESS)
    arguments = parser.parse_args()
    if arguments.fractional_scale and arguments.driver != "wayland":
        parser.error("--fractional-scale requires --driver wayland")
    if arguments.output is None:
        arguments.output = Path("build/ime-acceptance-" + arguments.driver)
    for name in ("executable", "ime_prefix", "output"):
        setattr(arguments, name, getattr(arguments, name).resolve())
    if arguments.session:
        return run_session(arguments)
    with tempfile.TemporaryDirectory(prefix="tactik-ime-bus-") as temporary:
        config = Path(temporary) / "session.conf"
        # The absence of servicedir excludes the automatic activation of desktop portals and other services.
        config.write_text('<busconfig><type>session</type><listen>unix:tmpdir=' +
                          escape(temporary) + '</listen><policy context="default">'
                          '<allow send_destination="*"/><allow receive_sender="*"/>'
                          '<allow own="*"/></policy></busconfig>', encoding="utf-8")
        return subprocess.run([
            "dbus-run-session", "--config-file", str(config), "--", "xvfb-run", "-a", "-s",
            "-screen 0 1024x768x24 -nolisten tcp -noreset", sys.executable, str(Path(__file__).resolve()),
            "--session", "--executable", str(arguments.executable),
            "--driver", arguments.driver,
            "--ime-prefix", str(arguments.ime_prefix), "--output", str(arguments.output),
            *(["--editor"] if arguments.editor else []),
            *(["--fractional-scale"] if arguments.fractional_scale else [])],
            check=False).returncode


if __name__ == "__main__":
    raise SystemExit(main())
