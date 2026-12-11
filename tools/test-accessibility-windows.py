"""Exercise the UTF-8 demo and optional acceptance form through native Windows UI Automation."""

import argparse
from contextlib import contextmanager
import os
from pathlib import Path
import subprocess
import sys
import threading
import time


def wait(check, description, seconds=10):
    """Poll check until it returns a truthy result or raise after seconds with the failed step."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        result = check()
        if result:
            return result
        time.sleep(0.05)
    raise RuntimeError(f"UI Automation timed out waiting for {description}.")


@contextmanager
def application(executable):
    """Start the interactive target and reap it on normal completion, timeout or failure."""
    process = subprocess.Popen([executable.resolve(strict=True)])
    try:
        yield process
    finally:
        if process.poll() is None:
            process.kill()
        process.wait()


class Client:
    """Access native UIA nodes and control patterns using the system type library."""

    def __init__(self):
        """Create an MTA automation client for cross-process focus and structure notifications."""
        sys.coinit_flags = 0  # COINIT_MULTITHREADED before comtypes initializes this thread.
        from comtypes.client import CreateObject, GetModule

        self.api = GetModule(str(Path(os.environ["SystemRoot"]) / "System32/UIAutomationCore.dll"))
        self.client = CreateObject(self.api.CUIAutomation, interface=self.api.IUIAutomation)
        self.desktop = self.client.GetRootElement()

    def find(self, root, property_id, value, children=False):
        """Find the first matching child or descendant, returning a null COM pointer when absent."""
        scope = self.api.TreeScope_Children if children else self.api.TreeScope_Descendants
        return root.FindFirst(scope, self.client.CreatePropertyCondition(property_id, value))

    def window(self, process):
        """Wait up to 15 seconds for the first top-level window belonging to process."""
        return wait(lambda: self.find(self.desktop, self.api.UIA_ProcessIdPropertyId,
                                      process.pid, children=True), "application window", 15)

    def named(self, root, name):
        """Return the descendant of root with the exact accessible name, if present."""
        return self.find(root, self.api.UIA_NamePropertyId, name)

    def control(self, root, kind):
        """Wait for a descendant of the requested UIA control type."""
        type_id = getattr(self.api, f"UIA_{kind}ControlTypeId")
        return wait(lambda: self.find(root, self.api.UIA_ControlTypePropertyId, type_id), kind)

    def pattern(self, element, name):
        """Return the typed UIA pattern interface for element or fail if it is unsupported."""
        pattern_id = getattr(self.api, f"UIA_{name}PatternId")
        return element.GetCurrentPattern(pattern_id).QueryInterface(
            getattr(self.api, f"IUIAutomation{name}Pattern"))


def check_demo(uia, executable):
    """Verify the UTF-8 label, initial value, focus and successful Close invocation in the demo."""
    with application(executable) as process:
        window = uia.window(process)
        edit = uia.control(window, "Edit")
        if (edit.CurrentLabeledBy.CurrentName != "Type a value and press Enter:"
                or uia.pattern(edit, "Value").CurrentValue != "Hello, world 🌍"):
            raise ValueError("Incorrect edit label or initial value.")
        edit.SetFocus()
        wait(lambda: edit.CurrentHasKeyboardFocus, "edit focus", 5)
        # Use the form's control tree so a native title-bar Close button cannot satisfy the check.
        parent = uia.client.ControlViewWalker.GetParentElement(edit)
        button = wait(lambda: uia.find(parent, uia.api.UIA_NamePropertyId, "Close", children=True),
                      "form Close button")
        if button.CurrentControlType != uia.api.UIA_ButtonControlTypeId:
            raise ValueError("Expected the Close button.")
        uia.pattern(button, "Invoke").Invoke()
        if process.wait(timeout=5) != 0:
            raise RuntimeError("The demo exited unsuccessfully.")
        print(f"UIA PID {process.pid}, label, value, focus and close passed.")


def check_form(uia, executable):
    """Verify Unicode selection, controls, row-removal events and modal focus in the acceptance form."""
    from comtypes import COMError, COMObject

    api = uia.api
    with application(executable) as process:
        window = uia.window(process)
        edit = uia.control(window, "Edit")
        text = uia.pattern(edit, "Text")
        if (edit.CurrentHelpText != "Check the name"
                or text.GetSelection().GetElement(0).GetText(-1) != "🌍"):
            raise ValueError("Incorrect validation message or emoji selection.")
        text.DocumentRange.Select()
        wait(lambda: text.GetSelection().GetElement(0).GetText(-1) == "A🌍Б", "Unicode selection")
        toggle = uia.pattern(uia.named(window, "Toggle"), "Toggle")
        toggle.Toggle()
        wait(lambda: toggle.CurrentToggleState == api.ToggleState_On, "toggle")
        first = uia.pattern(uia.named(window, "First"), "SelectionItem")
        second = uia.pattern(uia.named(window, "Second"), "SelectionItem")
        group = first.CurrentSelectionContainer
        if (not first.CurrentIsSelected or group.CurrentControlType != api.UIA_GroupControlTypeId
                or not uia.client.CompareElements(group, second.CurrentSelectionContainer)):
            raise ValueError("Incorrect initial radio selection or common group.")
        second.Select()
        wait(lambda: second.CurrentIsSelected and not first.CurrentIsSelected, "radio group")
        slider = uia.pattern(uia.control(window, "Slider"), "RangeValue")
        if (slider.CurrentMinimum, slider.CurrentMaximum) != (2, 8):
            raise ValueError("Incorrect slider range.")
        slider.SetValue(7)
        wait(lambda: slider.CurrentValue == 7, "slider value")
        check_virtual_table(uia, window)
        branch = uia.named(window, "Project files")
        if (branch.CurrentControlType != api.UIA_TreeItemControlTypeId
                or uia.named(window, "Source file")):
            raise ValueError("Incorrect initial TreeView hierarchy.")
        expand = uia.pattern(branch, "ExpandCollapse")
        assert expand.CurrentExpandCollapseState == api.ExpandCollapseState_Collapsed
        selected = uia.pattern(branch, "SelectionItem")
        selected.Select()
        wait(lambda: selected.CurrentIsSelected, "tree branch selection")
        assert expand.CurrentExpandCollapseState == api.ExpandCollapseState_Collapsed
        expand.Expand()
        wait(lambda: uia.find(branch, api.UIA_NamePropertyId, "Source file", children=True),
             "expanded tree child")
        assert expand.CurrentExpandCollapseState == api.ExpandCollapseState_Expanded
        expand.Collapse()
        wait(lambda: not uia.named(window, "Source file"), "collapsed tree child")
        check_editor_tab(uia, window)
        if uia.named(window, "City").CurrentControlType != api.UIA_HeaderItemControlTypeId:
            raise ValueError("Missing table header.")
        row = uia.pattern(uia.named(window, "Rome"), "SelectionItem")
        row.Select()
        wait(lambda: row.CurrentIsSelected, "row selection")
        removed = threading.Event()

        class RemovalHandler(COMObject):
            """Receive table changes on the UIA callback thread."""

            _com_interfaces_ = [api.IUIAutomationStructureChangedEventHandler]

            def HandleStructureChangedEvent(self, sender, change, runtime_id):
                """Signal a ChildRemoved event from the registered subtree without retaining its node."""
                if change == api.StructureChangeType_ChildRemoved:
                    removed.set()

        handler = RemovalHandler()
        uia.client.AddStructureChangedEventHandler(window, api.TreeScope_Descendants, None, handler)
        try:
            uia.pattern(uia.named(window, "Remove"), "Invoke").Invoke()
            wait(lambda: removed.is_set() and not uia.named(window, "Paris"), "row removal event")
            if not row.CurrentIsSelected:
                raise ValueError("The adjacent row lost selection.")
        finally:
            uia.client.RemoveStructureChangedEventHandler(window, handler)
        uia.pattern(edit, "Value").SetValue("Anna")
        wait(lambda: text.DocumentRange.GetText(-1) == "Anna", "name input")
        opener = uia.named(window, "Open")
        opener.SetFocus()
        wait(lambda: opener.CurrentHasKeyboardFocus, "owner focus")
        focused = threading.Event()

        class FocusHandler(COMObject):
            """Track focus entering this form's modal dialog."""

            _com_interfaces_ = [api.IUIAutomationFocusChangedEventHandler]

            def HandleFocusChangedEvent(self, sender):
                """Signal focus on the live Accept button belonging to the target PID."""
                try:
                    if sender and sender.CurrentProcessId == process.pid and sender.CurrentName == "Accept":
                        focused.set()
                except COMError:
                    # An unrelated window can disappear during global focus delivery.
                    pass

        def dialog_button():
            """Return the first Accept button in a top-level window of this process, if published."""
            condition = uia.client.CreatePropertyCondition(api.UIA_ProcessIdPropertyId, process.pid)
            windows = uia.desktop.FindAll(api.TreeScope_Children, condition)
            for index in range(windows.Length):
                button = uia.named(windows.GetElement(index), "Accept")
                if button:
                    return button
            return None

        handler = FocusHandler()
        uia.client.AddFocusChangedEventHandler(None, handler)
        try:
            uia.pattern(opener, "Invoke").Invoke()
            accept = wait(dialog_button, "dialog button")
            wait(lambda: accept.CurrentHasKeyboardFocus and focused.is_set(), "dialog focus event")
            uia.pattern(accept, "Invoke").Invoke()
            wait(lambda: opener.CurrentHasKeyboardFocus, "restored focus")
            if edit.CurrentHelpText == "Check the name":
                raise ValueError("Validation message persisted after confirmation.")
        finally:
            uia.client.RemoveFocusChangedEventHandler(handler)
        print(f"UIA PID {process.pid}, form controls, selection, events and modal focus passed.")


def check_virtual_table(uia, window):
    """Verify table cells, stable identity under reordering, and selection after paging.

    @param uia Connected test client.
    @param window Borrowed root element of the fixture.
    @return None on success. Raises when the UIA tree diverges.
    """
    walker = uia.client.ControlViewWalker
    paris = wait(lambda: uia.named(window, "Virtual Paris"), "virtual Paris row")
    rome = wait(lambda: uia.named(window, "Virtual Rome"), "virtual Rome row")
    italy = uia.named(rome, "Italy")
    assert italy.CurrentHelpText == "Country"
    assert uia.named(window, "Country").CurrentControlType == uia.api.UIA_HeaderItemControlTypeId
    assert walker.GetFirstChildElement(rome).CurrentName == "Virtual Rome"
    selection = uia.pattern(rome, "SelectionItem")
    selection.Select()
    wait(lambda: selection.CurrentIsSelected, "virtual row selection")
    assert walker.GetNextSiblingElement(paris).CurrentName == "Virtual Rome"
    uia.pattern(uia.named(window, "Reorder virtual rows"), "Invoke").Invoke()

    def reordered():
        """Report when Virtual Paris follows the same Virtual Rome element."""
        sibling = walker.GetNextSiblingElement(rome)
        return sibling and sibling.CurrentName == "Virtual Paris"

    wait(reordered, "virtual row reorder")
    assert selection.CurrentIsSelected
    assert uia.client.CompareElements(rome, uia.named(window, "Virtual Rome"))
    assert uia.client.CompareElements(italy, walker.GetFirstChildElement(rome))
    uia.pattern(uia.named(window, "Show next rows"), "Invoke").Invoke()
    wait(lambda: not uia.named(window, "Virtual Rome"), "next page of virtual rows")
    uia.pattern(uia.named(window, "Show previous rows"), "Invoke").Invoke()
    returned = wait(lambda: uia.named(window, "Virtual Rome"), "previous page of virtual rows")
    if not uia.pattern(returned, "SelectionItem").CurrentIsSelected:
        raise ValueError("Paging lost virtual row selection.")
    assert uia.named(returned, "Italy").CurrentHelpText == "Country"


def check_editor_tab(uia, window):
    """Check multiline replacement, selection, insertion, and undo through UIA.

    @param uia Connected test client.
    @param window Borrowed root element of the fixture.
    @return None on success. Raises when a value, text range, or selection diverges.
    """
    summary = uia.pattern(uia.named(window, "Summary tab"), "SelectionItem")
    editor_tab = uia.named(window, "Editor tab")
    selection = uia.pattern(editor_tab, "SelectionItem")
    assert summary.CurrentIsSelected and not selection.CurrentIsSelected
    editor_tab.SetFocus()
    wait(lambda: selection.CurrentIsSelected and editor_tab.CurrentHasKeyboardFocus, "editor tab")
    assert not summary.CurrentIsSelected
    label = wait(lambda: uia.named(window, "Code input"), "code editor label")
    panel = uia.client.ControlViewWalker.GetParentElement(label)
    editor = uia.control(panel, "Edit")
    value = uia.pattern(editor, "Value")
    text = uia.pattern(editor, "Text")
    assert value.CurrentValue == "first\nsecond"
    value.SetValue("updated\ncode")
    wait(lambda: value.CurrentValue == "updated\ncode", "updated code editor value")
    second_line = text.DocumentRange
    assert second_line.GetText(-1) == "updated\ncode"
    assert second_line.MoveEndpointByUnit(uia.api.TextPatternRangeEndpoint_Start,
                                         uia.api.TextUnit_Line, 1) == 1
    assert second_line.GetText(-1) == "code"
    second_line.Select()
    wait(lambda: text.GetSelection().GetElement(0).GetText(-1) == "code", "code selection")
    uia.pattern(uia.named(window, "Revise first line"), "Invoke").Invoke()
    wait(lambda: text.DocumentRange.GetText(-1) == "revised\ncode", "single-line edit")
    assert value.CurrentValue == "revised\ncode"
    assert second_line.GetText(-1) == "code"
    uia.pattern(uia.named(window, "Insert line"), "Invoke").Invoke()
    wait(lambda: text.DocumentRange.GetText(-1) == "revised\ninserted\ncode", "inserted line")
    assert value.CurrentValue == "revised\ninserted\ncode"
    assert second_line.GetText(-1) == "code"
    second_line.Select()
    wait(lambda: text.GetSelection().GetElement(0).GetText(-1) == "code",
         "selection on the shifted line")
    uia.pattern(uia.named(window, "Undo edit"), "Invoke").Invoke()
    wait(lambda: text.DocumentRange.GetText(-1) == "revised\ncode", "undo insertion")
    assert value.CurrentValue == "revised\ncode"
    assert second_line.GetText(-1) == "code"
    summary.Select()
    wait(lambda: summary.CurrentIsSelected and not uia.named(window, "Code input"), "summary tab")


def main():
    """Run the requested UIA acceptance checks in an interactive Windows session."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", "-Executable", type=Path, required=True)
    parser.add_argument("--form-executable", "-FormExecutable", type=Path)
    args = parser.parse_args()
    uia = Client()
    check_demo(uia, args.executable)
    if args.form_executable:
        check_form(uia, args.form_executable)


if __name__ == "__main__":
    main()
