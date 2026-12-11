# Verify input method composition

The IME acceptance program opens an EditLine containing the selected text `seed`. It logs preedit, committed input and model changes. Run it with an actual input method to check candidate placement, cancellation and undo. The normal CTest cases also exercise synthetic input events.

## Build the test program

Enable the interactive target in a full SDL/text build. It waits for external input, so it is built separately from the unattended CTest suite.

```sh
cmake -S . -B build/ime -DTACTIK_BUILD_IME_ACCEPTANCE=ON
cmake --build build/ime --target tactik_ime_acceptance
```

On Windows use the same toolchain, architecture, CRT and text prefix as your GUI build. The target is a console program on both x86 and x64.

## Linux with Fcitx5 and Pinyin

The runner uses an isolated display and D-Bus session. The X11 case needs Xvfb, xauth, Openbox, Xlib, Fcitx5 with Pinyin, xdotool and CJK fonts. The native Wayland case additionally uses a nested Sway compositor and its input-method support. Point `--ime-prefix` at your extracted package prefix if the tools and data are outside `/usr`. Use `--output` to keep logs and screenshots for a particular build.

```sh
python3 tools/test-linux-ime.py --driver x11 \
    --executable build/ime/tactik_ime_acceptance
python3 tools/test-linux-ime.py --driver wayland \
    --executable build/ime/tactik_ime_acceptance
```

The runner checks preedit, cancellation, commit, undo and window closure. The X11 geometry
check runs at scale 1 in a fixed 1024 × 768 display. Moving the window should move the
candidate UI by the same amount. Add `--fractional-scale` to the Wayland command to
change the nested output from 100% to 125% between compositions and check the new
candidate position. The runner records the compositor scale and field anchor with the
candidate screenshots. [Runner](../tools/test-linux-ime.py) · [Wayland runtime](../third_party/libdecor/README.md)

Add `--editor` to run the same checks with a CodeEditor scrolled to a selected word on line 65.
Combine it with `--fractional-scale` to verify the editor's caret after Sway changes scale.
Use a distinct `--output` directory to retain each set of results.

![Fcitx5 candidates displayed at the EditLine caret after changing the nested Wayland output to 125%](media/ime-wayland-125.png)

## Windows with TSF

Run the executable from a test desktop with a Pinyin input method available. Capture the console output as UTF-8 if recording the result. Repeat the steps with `tactik_ime_acceptance.exe --editor` for the scrolled CodeEditor, on x86 and x64.

1. Activate Pinyin. The field begins with `seed` selected.
2. Type `ni`. The uncommitted text should appear in the field and the candidate list at the caret. Press Escape. The committed text should still be `seed`.
3. Move the window, type `ni` again, select **你** and confirm. Check the candidate position after the move. The commit should replace the selected text in a single edit.
4. Press Ctrl+Z once. The field should return to `seed`. The two model changes are the commit and the undo.
5. Run again and close the window during composition. The candidate window should disappear and the application should exit cleanly.

On a mixed-DPI desktop, repeat the move across monitors with different display scales. Start
composition on the first display, cancel it, move the window completely onto the second display,
and begin composition again. For both fixtures, compare the candidate window to the caret on
each monitor and capture the screenshots, display scales, and event output. Repeat the move in
the other direction to check reuse of the text input session.

The repository previously recorded manual x86 and x64 runs at revision `02b2985`. For a new release, record the candidate revision, OS, input method and observed results. [Acceptance program](../tests/portability/ime_acceptance.c)
