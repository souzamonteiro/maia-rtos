# MaiaScript Widget Gallery

Open **MaiaScript Gallery.command** in the parent directory on a Mac,
or run the following from the repository root.

```sh
make -C maiascript -j4 desktop
```

The first build needs a C++17 compiler, Make, the maiaregex submodule
and Python 3 with Tk. Run `python3 -m tkinter` to check Tk support.
The launcher builds the host tools and the four applications under
`maiascript/build-ui`. Run the command again after editing an application.
No board, SD card, network service or firmware change is required.

## Try the applications

- **Widget Gallery** uses Window, Column, Row, Button, Label, Slider,
  CheckBox, TextArea, ListView, Canvas, Dialog and notifications. Click
  Level + or Level - to change the chart, Grid to toggle the grid and
  Clear to clear the event list. Type ASCII text and press Return to
  submit. Reset opens a confirmation dialog. Direct slider dragging and
  checkbox hit testing are pending in the shared UI library.
- **Calculator** runs the scientific calculator from the Tab5 project.
  Try `2+3*4`, `2^3` or the R shortcut followed by `9)` and Return.
- **Alarm** uses a monotonic host clock and a 500 ms tick. The window
  title shows the most recent tone frequency and duration. The runner
  does not simulate audio hardware or block for delays.
- **Notes** maps only `/sd/notes.txt` to `~/.maiascript/notes.txt`.
  The editor accepts ASCII and up to 2048 bytes. Save writes the local
  copy. Clear edits the buffer. Switching applications restarts the
  selected application and prompts before discarding pending edits.

## How it works

The [gallery](../apps/gallery/main.ms) and the other three applications
use the existing MaiaScript compiler, assembler and RV32 emulator.
[runner.cpp](runner.cpp) suspends main at app.run and executes the
compiled callbacks against the same guest memory. The Tk adapter
[gallery.py](gallery.py) translates the 1280 × 720 drawing commands and
forwards button presses, keys and ticks. UI code imports maia.ui.
Backend-specific types stay in the host process.

This is a development tool for trusted project sources. It uses the
existing 64 KiB emulator with 12 KiB reserved for stack and supports
the host calls needed by the four examples. It does not load arbitrary
Tab5 ELF modules. Font metrics, audio, hardware timing and the full
[LVGL inventory](../../docs/plans/MAIASCRIPT_LVGL.md) remain outside this
test. At present, each application runs in a fresh process.

## Tests

```sh
make -C maiascript -j4 desktop-test
MAIA_TK_TEST=1 make -C maiascript desktop-test
```

The first command exercises guest callbacks and storage with temporary
files. The second also opens a temporary window in a graphical session
and checks hit testing, tab changes, unsaved edits and rendered results.
Both use the same compiled applications as the launcher.
