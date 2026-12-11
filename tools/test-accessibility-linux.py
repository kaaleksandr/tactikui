"""Verification demo_utf8 systemic AT-SPI-Client in a separate D-Bus session."""
import argparse
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import time

import pyatspi
from gi.repository import Gio, GLib


def wait_for(read):
    """@brief Waits for the asynchronous result to be published and maintains the bus.
    @param read A function without arguments that returns the searched object or false value.
    @return Object or exception after 10 seconds.
    """
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        context = GLib.MainContext.default()
        while context.pending():
            context.iteration(False)
        value = read()
        if value:
            return value
        time.sleep(0.05)
    raise RuntimeError("AT-SPI timed out waiting for the system response")


def descendants(node):
    """@brief Lists the system nodes of a single application.
    @param node The root of the application, pre-checked by PID.
    @return Iterator of descendants from parent to children.
    """
    for child in node:
        if child:
            yield child
            yield from descendants(child)


def inspect_form(app):
    """@brief Manages form validation exclusively via the system bus.
    @param app The available AT-SPI root of the PID-tested process.
    @return Nothing for successful properties, actions, focus, and deletion checks.
    """
    def named(name):
        """@brief Finds a visible node by its exact name.
        @param name The name in the process system tree.
        @return The first available host or None until the update is delivered.
        """
        return next((node for node in descendants(app) if node.name == name), None)

    edit = wait_for(lambda: named("Name") and next(
        (node for node in descendants(app) if node.getRole() in
         (pyatspi.ROLE_ENTRY, pyatspi.ROLE_TEXT)), None))
    assert edit.description == "Check the name", edit.description
    text = edit.queryText()
    assert text.getText(*text.getSelection(0)) == "🌍"
    assert text.setSelection(0, 0, 1)
    wait_for(lambda: text.getSelection(0) == (0, 1))
    print("AT-SPI validation error and Unicode selection passed", flush=True)
    toggle = named("Toggle")
    assert not toggle.getState().contains(pyatspi.STATE_PRESSED)
    toggle.queryAction().doAction(0)
    wait_for(lambda: toggle.getState().contains(pyatspi.STATE_PRESSED))
    first, second = named("First"), named("Second")
    assert first.parent == second.parent and first.parent.getRole() == pyatspi.ROLE_PANEL
    assert first.getState().contains(pyatspi.STATE_CHECKED)
    second.queryAction().doAction(0)
    wait_for(lambda: second.getState().contains(pyatspi.STATE_CHECKED) and
             not first.getState().contains(pyatspi.STATE_CHECKED))
    slider = next(node.queryValue() for node in descendants(app)
                  if node.getRole() == pyatspi.ROLE_SLIDER)
    assert (slider.minimumValue, slider.maximumValue) == (2, 8)
    slider.currentValue = 7
    wait_for(lambda: slider.currentValue == 7)
    print("AT-SPI toggle, radio group and range passed", flush=True)
    virtual_paris, virtual_rome = named("Virtual Paris"), named("Virtual Rome")
    italy = named("Italy")
    assert italy.parent == virtual_rome and italy.getRole() == pyatspi.ROLE_TABLE_CELL
    assert italy.description == "Country"
    assert named("Country").getRole() in (pyatspi.ROLE_COLUMN_HEADER,
                                         pyatspi.ROLE_TABLE_COLUMN_HEADER)
    assert virtual_rome[0].name == "Virtual Rome"
    assert virtual_paris.getIndexInParent() < virtual_rome.getIndexInParent()
    virtual_rome.queryAction().doAction(0)
    wait_for(lambda: virtual_rome.getState().contains(pyatspi.STATE_SELECTED))
    named("Reorder virtual rows").queryAction().doAction(0)
    wait_for(lambda: virtual_rome.getIndexInParent() < virtual_paris.getIndexInParent())
    assert virtual_rome.getState().contains(pyatspi.STATE_SELECTED)
    assert virtual_rome[0] == italy
    named("Show next rows").queryAction().doAction(0)
    wait_for(lambda: not named("Virtual Rome"))
    named("Show previous rows").queryAction().doAction(0)
    returned = wait_for(lambda: named("Virtual Rome"))
    assert returned.getState().contains(pyatspi.STATE_SELECTED)
    assert returned[0].name == "Italy"
    branch = named("Project files")
    assert branch.getRole() == pyatspi.ROLE_TREE_ITEM and not named("Source file")
    branch.queryAction().doAction(0)
    leaf = wait_for(lambda: named("Source file"))
    assert leaf.parent == branch
    branch.queryAction().doAction(0)
    wait_for(lambda: not named("Source file"))
    print("AT-SPI virtual table paging and tree expansion passed", flush=True)
    summary, editor_tab = named("Summary tab"), named("Editor tab")
    assert summary.getRole() == editor_tab.getRole() == pyatspi.ROLE_PAGE_TAB
    assert summary.getState().contains(pyatspi.STATE_SELECTED)
    editor_tab.queryAction().doAction(0)
    wait_for(lambda: editor_tab.getState().contains(pyatspi.STATE_SELECTED))
    assert not summary.getState().contains(pyatspi.STATE_SELECTED)
    caption = wait_for(lambda: named("Code input"))
    editor = next(node for node in caption.parent
                  if node.getRole() in (pyatspi.ROLE_ENTRY, pyatspi.ROLE_TEXT))
    assert editor.queryEditableText().setTextContents("updated\ncode")
    wait_for(lambda: named("Code value updated"))
    code = editor.queryText()
    assert editor.childCount == 0
    assert code.getText(0, -1) == "updated\ncode"
    assert code.setSelection(0, 8, 12)
    wait_for(lambda: code.getSelection(0) == (8, 12))
    text_changes = []

    def on_text_change(event):
        """@brief Records the affected range and content for editor notifications.
        @param event Borrowed AT-SPI text change event.
        @return None. Appends editor events in delivery order.
        """
        if event.source == editor:
            text_changes.append((str(event.type), event.detail1, event.detail2, event.any_data))

    pyatspi.Registry.registerEventListener(on_text_change, "object:text-changed")
    try:
        named("Revise first line").queryAction().doAction(0)
        wait_for(lambda: code.getText(0, -1) == "revised\ncode" and len(text_changes) >= 2)
        assert text_changes == [
            ("object:text-changed:delete", 0, 5, "updat"),
            ("object:text-changed:insert", 0, 5, "revis"),
        ], text_changes
        assert editor.queryEditableText().setTextContents("🌍é\ncode")
        wait_for(lambda: code.getText(0, -1) == "🌍é\ncode" and len(text_changes) >= 4)
        for previous, replacement in (("é", "è"), ("è", "Ш")):
            text_changes.clear()
            value = f"🌍{replacement}\ncode"
            assert editor.queryEditableText().setTextContents(value)
            wait_for(lambda: code.getText(0, -1) == value and len(text_changes) >= 2)
            assert text_changes == [
                ("object:text-changed:delete", 1, 1, previous),
                ("object:text-changed:insert", 1, 1, replacement),
            ], text_changes
        text_changes.clear()
        named("Insert line").queryAction().doAction(0)
        wait_for(lambda: code.getText(0, -1) == "🌍Ш\ninserted\ncode" and text_changes)
        assert text_changes == [("object:text-changed:insert", 3, 9, "inserted\n")], text_changes
        assert editor.childCount == 0
        text_changes.clear()
        named("Undo edit").queryAction().doAction(0)
        wait_for(lambda: code.getText(0, -1) == "🌍Ш\ncode" and text_changes)
        assert text_changes == [("object:text-changed:delete", 3, 9, "inserted\n")], text_changes
    finally:
        pyatspi.Registry.deregisterEventListener(on_text_change, "object:text-changed")
    summary.queryAction().doAction(0)
    wait_for(lambda: summary.getState().contains(pyatspi.STATE_SELECTED) and not named("Code input"))
    print("AT-SPI tab selection and multiline editor update passed", flush=True)
    assert named("City").getRole() in (pyatspi.ROLE_COLUMN_HEADER, pyatspi.ROLE_TABLE_COLUMN_HEADER)
    row = named("Rome")
    row.queryAction().doAction(0)
    wait_for(lambda: row.getState().contains(pyatspi.STATE_SELECTED))
    removed = []

    def on_remove(event):
        """@brief Logs the deletion event delivered by the table of the audited process.
        @param event The system event children-changed:remove, borrowed from AT-SPI.
        @return Nothing, keeps the index of the remote child for delivery verification.
        """
        if event.source.get_process_id() == app.get_process_id():
            removed.append(event.detail1)

    pyatspi.Registry.registerEventListener(on_remove, "object:children-changed:remove")
    try:
        named("Remove").queryAction().doAction(0)
        wait_for(lambda: removed and named("Paris") is None)
        assert row.name == "Rome" and row.getState().contains(pyatspi.STATE_SELECTED)
    finally:
        pyatspi.Registry.deregisterEventListener(on_remove, "object:children-changed:remove")
    print("AT-SPI header, row selection and removal event passed", flush=True)
    edit.queryComponent().grabFocus()
    wait_for(lambda: edit.getState().contains(pyatspi.STATE_FOCUSED))
    assert text.setSelection(0, 0, text.characterCount)
    wait_for(lambda: text.getSelection(0) == (0, 3))
    assert edit.queryEditableText().setTextContents("Anna")
    wait_for(lambda: text.getText(0, -1) == "Anna")
    opener = named("Open")
    opener.queryComponent().grabFocus()
    wait_for(lambda: opener.getState().contains(pyatspi.STATE_FOCUSED))
    focused = []

    def on_focus(event):
        """@brief Marks the recipient of the system event focus of the test form.
        @param event borrowed notification to AT-SPI about the change of focused state.
        @return Nothing, keeps the name when it gets focused.
        """
        if event.detail1 and event.source.get_process_id() == app.get_process_id():
            focused.append(event.source.name)

    pyatspi.Registry.registerEventListener(on_focus, "object:state-changed:focused")
    try:
        opener.queryAction().doAction(0)
        accept = wait_for(lambda: named("Accept"))
        wait_for(lambda: "Accept" in focused and accept.getState().contains(pyatspi.STATE_FOCUSED))
        accept.queryAction().doAction(0)
        wait_for(lambda: named("Accept") is None)
        try:
            wait_for(lambda: focused[-1:] == ["Open"] and
                     opener.getState().contains(pyatspi.STATE_FOCUSED))
        except RuntimeError as error:
            raise RuntimeError(f"Owner focus events: {focused}, "
                               f"Open.focused={opener.getState().contains(pyatspi.STATE_FOCUSED)}") from error
    finally:
        pyatspi.Registry.deregisterEventListener(on_focus, "object:state-changed:focused")
    print("AT-SPI modal focus and restoration passed", flush=True)
    assert edit.description != "Check the name"


def inspect(executable, extended=False):
    """@brief Tests the signature link, the base value, the focus retrieval, and the button action.
    @param executable The path to the compiled demo_utf8, without smoke mode.
    @param extended Test the extended form instead of demo_utf8.
    @return Nothing on success, exception on failure; the child process is always released.
    """
    bus = Gio.bus_get_sync(Gio.BusType.SESSION)
    original = bus.call_sync("org.a11y.Bus", "/org/a11y/bus", "org.freedesktop.DBus.Properties",
                             "Get", GLib.Variant("(ss)", ("org.a11y.Status", "ScreenReaderEnabled")),
                             None, Gio.DBusCallFlags.NONE, 5000, None).unpack()[0]
    bus.call_sync("org.a11y.Bus", "/org/a11y/bus", "org.freedesktop.DBus.Properties",
                  "Set", GLib.Variant("(ssv)", ("org.a11y.Status", "ScreenReaderEnabled",
                                                GLib.Variant("b", True))),
                  None, Gio.DBusCallFlags.NONE, 5000, None)
    process = None
    try:
        desktop = pyatspi.Registry.getDesktop(0)
        process = subprocess.Popen([executable])
        app = wait_for(lambda: next((child for child in desktop if child and
                                     child.get_process_id() == process.pid), None))
        if extended:
            print(f"AT-SPI form PID {process.pid}", flush=True)
            inspect_form(app)
            return
        edit = wait_for(lambda: next((node for node in descendants(app)
                                      if node.getRole() in (pyatspi.ROLE_ENTRY,
                                                            pyatspi.ROLE_TEXT)), None))
        names = [target.getTarget(0).name for target in edit.getRelationSet()
                 if target.getRelationType() == pyatspi.RELATION_LABELLED_BY]
        assert "Type a value and press Enter:" in names, names
        value = edit.queryText().getText(0, -1)
        assert value == "Hello, world 🌍", value
        edit.queryComponent().grabFocus()
        wait_for(lambda: edit.getState().contains(pyatspi.STATE_FOCUSED))
        button = next(node for node in descendants(app)
                      if node.getRole() == pyatspi.ROLE_PUSH_BUTTON and node.name == "Close")
        button.queryAction().doAction(0)
        assert process.wait(timeout=10) == 0
        print(f"AT-SPI PID {process.pid}, field {names[0]}, value {value}, focus and close passed")
    finally:
        try:
            if process and process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
        finally:
            bus.call_sync("org.a11y.Bus", "/org/a11y/bus", "org.freedesktop.DBus.Properties",
                          "Set", GLib.Variant("(ssv)", ("org.a11y.Status", "ScreenReaderEnabled",
                                                        GLib.Variant("b", original))),
                          None, Gio.DBusCallFlags.NONE, 5000, None)


def run_sway(command, environment, log_directory):
    """@brief Run the client and GUI children under a private Sway compositor.
    @param command Nonempty argument list for the client and its fixtures.
    @param environment Private X11 host environment with SDL clients set to Wayland.
    @param log_directory Existing directory for diagnostics.
    @return Client exit status, or raises on compositor startup failure.
    """
    executable = shutil.which("sway", path=environment.get("PATH"))
    if not executable:
        raise RuntimeError("The Wayland AT-SPI test requires Sway")
    ime = runpy.run_path(str(Path(__file__).resolve().with_name("test-linux-ime.py")))
    log_path = log_directory / "sway.log"
    with tempfile.TemporaryDirectory(prefix="tactik-sway-") as directory:
        session = Path(directory)
        runtime = session / "runtime"
        runtime.mkdir(mode=0o700)
        environment["XDG_RUNTIME_DIR"] = str(runtime)
        environment.pop("WAYLAND_SOCKET", None)
        environment.pop("WAYLAND_DISPLAY", None)
        try:
            with log_path.open("w", encoding="utf-8") as log:
                compositor = ime["start_sway"](
                    environment, Path(executable).parent.parent, session, log,
                )
                try:
                    result = subprocess.run(command, env=environment, check=False).returncode
                finally:
                    ime["stop_process"](compositor)
        finally:
            if log_path.is_file():
                print(log_path.read_text(encoding="utf-8"), end="", file=sys.stderr)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("demo")
    parser.add_argument("form", nargs="?")
    display = parser.add_mutually_exclusive_group()
    display.add_argument("--openbox", action="store_true", help="Test X11 in Xvfb with Openbox")
    display.add_argument("--weston", action="store_true", help="Test Wayland in nested Weston")
    display.add_argument("--sway", action="store_true", help="Test Wayland in nested Sway")
    parser.add_argument("--library-directory", type=Path, help="Client libdecor directory")
    args = parser.parse_args()
    if args.openbox or args.weston or args.sway:
        # Use the same seat and window manager configuration as in the GUI CTest.
        tools = Path(__file__).resolve().parent
        run_session = runpy.run_path(str(tools / "test-linux-gui.py"))["run_x11_session"]
        child = [sys.executable, __file__, args.demo]
        if args.form:
            child.append(args.form)
        if args.library_directory:
            directories = [str(args.library_directory.resolve())]
            if os.environ.get("LD_LIBRARY_PATH"):
                directories.append(os.environ["LD_LIBRARY_PATH"])
            child = ["env", "LD_LIBRARY_PATH=" + ":".join(directories)] + child
        environment = dict(os.environ, SDL_VIDEO_DRIVER="x11" if args.openbox else "wayland")
        options = {"wayland_runner": run_sway} if args.sway else {}
        with tempfile.TemporaryDirectory(prefix="tactik-atspi-") as directory:
            sys.exit(run_session(child, environment, Path(directory), **options))
    inspect(args.demo)
    if args.form:
        inspect(args.form, extended=True)
