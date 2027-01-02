# MaiaScript Widget Gallery

Open **MaiaScript Gallery.command** in the parent directory on a Mac,
or run the following from the repository root.

```sh
make -C maiascript -j4 desktop
```

The first build needs a C++17 compiler, Make, the maiaregex submodule
and Python 3 with Tk. Run `python3 -m tkinter` to check Tk support.
The launcher builds the host tools and the seven applications under
`maiascript/build-ui`. Run the command again after editing an application.
No board, SD card, network service or firmware change is required.

## Run a console program

Build from the repository root. The VM uses standard output and returns
the guest exit code. This probe prints seven lines and exits with 42.

```sh
cd maiascript
make build-ui/maiasc vm-build
build-ui/maiasc tests/console_values.ms -I lib -c -o build-ui/console.mobj
build-ui/native/maia-vm build-ui/console.mobj --console
```

The --console option skips SDL initialization and accepts --sd, --sd-ro,
--kv and --kv-ro. Use the regular window mode for UI and audio.
See the [console guide](../docs/manual/03-applications.md#write-to-the-console)
for supported formats. Rebuild modules that pass floating arguments to
printf when upgrading the VM and compiler.

## Native RV32 VM

Open **MaiaScript VM Apps.command** on macOS to choose one of seven
applications in Terminal. Close the application to return to the menu.
**MaiaScript VM.command** still opens the scientific calculator.
Use the following commands from the repository root. This target needs CMake 3.20+, Make, a C/C++17
toolchain and SDL2 with its CMake package (tested with Homebrew SDL2
2.32.10). LVGL 9.2.2 is built from the repository. Python, Tk, a board
and the RISC-V toolchain are unnecessary for this target.

```sh
make -C maiascript vm
make -C maiascript vm-test
```

The first command builds the host executable and opens the tracked
[scientific calculator](../../examples/modules/scicalc/scicalc.mobj).
Click the keys or type an expression and press Return. Use C to clear,
Backspace to delete and X or Escape to exit. To repeat the automated
interaction in a visible window, run

```sh
maiascript/build-ui/native/maia-vm examples/modules/scicalc/scicalc.mobj --self-test
```

The test injects SDL mouse events for `2+3*4` and text events for `2^3`,
checks LVGL labels after calculation and clearing, then clicks X.
`vm-test` uses the SDL dummy video driver and also checks malformed
modules and integer and floating-point memory boundaries.

To open the tracked [Alarm](../../examples/modules/alarm/alarm.mobj), run

```sh
make -C maiascript vm VM_MODULE=../examples/modules/alarm/alarm.mobj
```

Click +10 SEC or type 1. SDL timestamps and the monotonic guest clock drive the countdown.
Space resets the alarm. Interactive runs queue guest beeps through SDL.
With no audio device the application stays usable without sound.
The `--alarm-test` option runs a ten-second countdown, checks the fired
label and queued sounds, resets with Space and closes with X. Automated
runs use dummy audio. They cannot verify audible playback.

### Persistent MaiaScript settings

The native VM accepts the six maia.kv imports. By default each launch
starts with a private, empty in-memory store. For persistent settings,
choose an existing directory dedicated to that application or profile.
A writable session creates maia.kv there on its first successful change.
Use the same directory in a later session to read the saved settings.

```sh
maia-vm app.mobj --kv ./settings
maia-vm app.mobj --kv-ro ./settings
maia-vm app.mobj --sd-ro ./card --kv ./settings
```

Access modes are independent. The KV folder must be outside the /sd
tree. A key is data, never a filename. All modules sharing a folder can
read its settings. Do not store secrets. Use `--kv-ro` for read-only
access. With a missing file the store starts empty. An invalid file size
or an unrecoverable snapshot stops startup without overwriting the file.

The VM links the [MaiaRTOS store](../../services/kv.c). The 16 KiB image
uses two alternating snapshots. If the newest bank fails validation,
the older committed bank can still be loaded. Each successful mutation
replaces the image through a sibling staging directory. The VM checks for
a conflicting change before replacement. Restart to reload a stale session.
There is no live merge or power-loss guarantee. If maia.kv.saving remains
after an interruption, close all writers and inspect it before moving it aside.

See the [two-module example](../docs/manual/03-applications.md#persistent-settings).
Run `python3 maiascript/tests/kv_vm.py maiascript/build-ui/native/maia-vm`
from the repository root after building the compiler and VM. It runs
the Tab5 test sources in isolated processes with a temporary directory.

### Mount a folder or SD card

Use option 8 in **MaiaScript VM Apps.command** to choose a directory for
Notes on macOS. It opens read-only unless you explicitly allow saving.
Option 5 keeps using the original local preferences file.

For any trusted module, mount an existing directory for one invocation.
The operating system must already have mounted the card. From the repository
root, after building the VM, replace these example paths with your own.

```sh
maiascript/build-ui/native/maia-vm include/maia/exec/notes.mobj --sd-ro "/Volumes/MY CARD"
maiascript/build-ui/native/maia-vm include/maia/exec/notes.mobj --sd "/media/user/MY CARD"
```

On Windows, from the build directory in PowerShell, use
`./Release/maia-vm.exe notes.mobj --sd-ro 'E:\'`. A folder such as
`'E:\Maia'` also works. Inside the guest, /sd/notes.txt refers to notes.txt
directly under that folder. The selection is never saved.

**Write access affects the real files.** With `--sd` a module can replace
and delete ordinary files throughout the selected tree. Use a dedicated
folder or `--sd-ro` to inspect a card. Save will fail on a read-only mount.
Exit the VM before ejecting the volume. Do not change the tree concurrently.
The VM checks path components and root identity, but it runs trusted modules
and cannot prevent another host process from swapping paths during a call.
Staged replacement protects against ordinary save failures. It provides no
power-loss guarantee.

The VM accepts absolute /sd paths. It rejects dot components, backslashes,
drive prefixes, symbolic links below the root, hard-linked files and special
files. Directories must exist. Only regular files can be removed.
Directory entries use bytewise name order, which can differ from FAT order.
Call fs.listCount to refresh the VM snapshot. A guest write or removal
invalidates it. Directory entries include host metadata such as ._ files.
Text reads share the 64 KiB guest address space. Prefer fs.readInto for a
bounded read. See the [file API](../docs/manual/03-applications.md).
Run `python3 maiascript/tests/sd_mount.py maiascript/build-ui/native/maia-vm`
after building the compiler to check both modes in a temporary directory.

### Selectors, Meters, Keys and Notes

| Command | What to try |
| --- | --- |
| `make -C maiascript vm-selectors` | Pick a palette, drag the roller or month list, select a row and adjust the spin box. |
| `make -C maiascript vm-meters` | Drag the arc, watch the LED and scale, then tap the spinner twice to pause and resume it. |
| `make -C maiascript vm-keys` | Use the ASCII keyboard and number pad. Drag off a pressed cell to cancel. Try Shift, Left, Right, Backspace and Return. |
| `make -C maiascript vm-notes` | Toggle Keys, edit with either keyboard, save, close and reopen. |

The Notes launcher passes `--notes` to the VM. This maps the guest name
`/sd/notes.txt` to a local `notes.txt` in SDL's per-user preference directory
for MaiaRTOS / MaiaScript VM. The VM prints the exact path on launch.
It does not access a connected board, the Tk notes file or a host SD card.
The file is limited to 2048 bytes without embedded NULs. Clear changes
the editing buffer. Save replaces the file after a successful staged write.
If a previous interrupted save left a `notes.txt.saving` directory,
inspect it for recoverable data before moving it aside with the app closed.
Concurrent editors do not merge changes.

To check the close prompt manually, type without saving, then press X.
Choose Keep editing and check that the text remains. Close again, choose
Discard, then reopen and check that the saved content is unchanged.
The automated `--notes-test` exercises only a private temporary directory.
It verifies failed saves, keyboard editing, replacement, reopening and
rejection of oversized files and embedded NULs.

For an existing CMake build, run the executable with one of the copied
modules in the build directory. Multi-configuration generators place the
executable under the configuration directory, for example
`Release/maia-vm.exe notes.mobj --notes` from the build directory.
The VM uses the same Notes module as the Tab5 distribution. To rebuild
a separate demo for comparison, run the following in `maiascript`.

```sh
make build-ui/maiasc
build-ui/maiasc apps/meters/main.ms -I lib -c -o build-ui/verify-meters.mobj
cmp build-ui/verify-meters.mobj ../examples/modules/meters/meters.mobj
```

### Widget Gallery in the LVGL VM

On macOS, open **MaiaScript VM Gallery.command**. The original
**MaiaScript Gallery.command** still starts the Tk suite. The following
commands launch the LVGL gallery natively or in the Windows VM under Wine.

```sh
make -C maiascript vm-gallery
make -C maiascript vm-wine VM_MODULE=../examples/modules/gallery/gallery.mobj
```

Drag the slider beyond its track, toggle Show grid and Warm, click an
event row, or type ASCII and press Return. Notify draws a message.
Reset opens a modal window. Its X, Escape and No cancel the reset.
Yes restores the initial settings. The main X exits the application.

The [distributed module](../../examples/modules/gallery/gallery.mobj)
is compiled from [the gallery source](../apps/gallery/main.ms).
For a source comparison with the compiler prerequisites installed, run
the following from `maiascript`.

```sh
make build-ui/maiasc
build-ui/maiasc apps/gallery/main.ms -I lib -c -o build-ui/verify-gallery.mobj
cmp build-ui/verify-gallery.mobj ../examples/modules/gallery/gallery.mobj
build-ui/native/maia-vm build-ui/verify-gallery.mobj --gallery-test
```

The automated test checks labels, chart lines and meter width, ignores
clicks outside the app and behind the dialog, and compares LVGL object
counts after repeated redraws. It uses the same SDL event path as manual
interaction.

### Test the same module across platforms

The [VM workflow](../../.github/workflows/maiascript-vm.yml) builds and tests
on Linux x64 and ARM64, macOS ARM64 and Windows x64. Each job uses the
same tracked modules, software rendering and headless SDL input. The
MinGW and Rosetta builds also use SDL 2.32.10 compiled from a SHA-256
verified upstream source archive. The first build needs network access.
The default Mac build still uses the installed SDL2 package.

From the repository root on macOS with Apple Silicon, select a target.

```sh
make -C maiascript vm-rosetta-test
make -C maiascript vm-win64
make -C maiascript vm-wine-test
```

The first target needs Rosetta. The second uses the MinGW-w64 toolchain
(`brew install mingw-w64`) and writes `maia-vm.exe` and `vm-checks.exe`
under `maiascript/build-ui/win64`. The third needs a working Win64 Wine
installation. It uses a separate prefix under `maiascript/build-ui`.
Wine is optional for the native Windows tests.

To reproduce the local Wine build with Rosetta and Xcode Command Line
Tools, run the following once. The script verifies the upstream Wine
11.0 archive and builds only the 64-bit configuration under
`maiascript/build-ui/tooling`. It does not install a system Wine runtime.
The build omits Vulkan and is intended for the SDL software renderer.

```sh
brew install bison mingw-w64
maiascript/desktop/native/build-wine-macos.sh
make -C maiascript vm-wine-test
make -C maiascript vm-wine
```

The final command opens the Windows calculator. Use the same `VM_MODULE`
option as above for Alarm. To use an existing Wine installation instead,
pass `WINE=/absolute/path/to/wine` to Make. The source build may log
Vulkan, Bluetooth and initial 32-bit setup warnings. Check the test exit
status and all seven application PASS messages.

For Windows with Visual Studio C++ or Linux with CMake and a C++17
toolchain, run the same steps as CI from the repository root.

```sh
cmake -S maiascript/desktop/native -B vm-build -DVM_BUILD_SDL=ON -DCMAKE_BUILD_TYPE=Release
cmake --build vm-build --config Release --parallel 4
ctest --test-dir vm-build -C Release --output-on-failure --no-tests=error
```

### Scope

Use trusted, local modules only. This interpreter is not a sandbox.
The loader accepts the little-endian MaiaScript ELF32 subset with a
leading code section, aligned data, a `maia_module_main` entry and
external CALL or CALL_PLT relocations. It uses 64 KiB of guest memory
with 12 KiB reserved for stack. Each callback has a five-million-step
limit. Unsupported host calls fail when reached.

The Tk and LVGL adapters share RV32 execution and host services in
`runtime.cpp`. Only the LVGL adapter loads the distributed module directly.
It renders the applications' windows, labels, buttons, lines and rectangles in a
1280 × 720 SDL2 window. Timing and rendering can differ from the board.
Each module starts a monotonic clock. Event timestamps can advance it,
including scripted jumps and wraparound. The guest clock advances during
console execution and between events. Both delay_ms and sleep_ms block
the current thread. Use app.onInterval to keep the UI responsive.
cycles and rdcycle report guest instructions modulo 2^32. See the
[timing guide](../docs/manual/03-applications.md#measure-elapsed-time-and-guest-work).
The native VM grants file access only with --notes, --sd or --sd-ro.
One active pointer and one modal dialog are supported.
[Touch queries](../docs/manual/03-applications.md#read-the-current-touch-sample)
preserve the last pressed coordinates after release. SDL supports direct
polling and Tk uses dispatched pointer events. Console mode has no touch input. The guest controls
use the portable drawing API. Full native widget bindings remain open.

## Try the applications

- **Widget Gallery** uses Window, Column, Row, Button, Label, Slider,
  CheckBox, TextArea, ListView, Canvas, Dialog and notifications. Click
  Level + or Level - to change the chart, Grid to toggle the grid and
  Clear to clear the event list. Type ASCII text and press Return to
  submit. Reset opens a confirmation dialog. Drag the slider past either
  end and check that the Bar follows the level from 0 to 100 percent.
  Press the Show grid box or its label, then toggle the Warm switch
  to change the chart color. Select an event in the list. A green
  marker and a one-based row number identify the selected event.
- **Selectors** demonstrates a palette dropdown, a month roller, a
  signed spin box and a scrollable month list. Tap a neighboring month
  or drag the roller. Drag the list to December, then select a row.
  The preview shows both months and the current color and level.
- **Meters** links a draggable Arc to LED brightness and the Scale
  marker. Drag from the lower left through the top to the lower right.
  Tap the Spinner to pause or resume it independently.
- **Keys** combines a QWERTY touch keyboard and a numeric button matrix.
  Enter submits the current line to the preview and clears the input.
  The example holds up to 40 characters in memory and saves nothing.
- **Calculator** runs the scientific calculator from the Tab5 project.
  Try `2+3*4`, `2^3` or the R shortcut followed by `9)` and Return.
- **Alarm** uses a monotonic host clock and a 500 ms tick. The window
  title shows the most recent tone frequency and duration. The runner
  does not simulate audio hardware.
- **Notes** maps only `/sd/notes.txt` to `~/.maiascript/notes.txt`.
  Press Keys to open or hide the touch keyboard. The editor switches
  between three and ten visible rows and preserves the cursor position.
  It accepts ASCII and up to 2048 bytes. Save writes the local
  copy. Clear edits the buffer. Switching applications restarts the
  selected application and prompts before discarding pending edits.

## How it works

The [gallery](../apps/gallery/main.ms) and the other six applications
use the existing MaiaScript compiler, assembler and RV32 emulator.
[runner.cpp](runner.cpp) suspends main at app.run and executes the
compiled callbacks against the same guest memory. The Tk adapter
[gallery.py](gallery.py) translates the 1280 × 720 drawing commands and
forwards button presses, pointer events, keys and ticks.
Backend-specific types stay in the host process.

This is a development tool for trusted project sources. It uses the
existing 64 KiB emulator with 12 KiB reserved for stack and supports
the host calls needed by the seven examples. It does not load arbitrary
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

## Pointer input

Import `maia.ui` and `maia.pointer`. Register a window callback with
`win->onPointer(onPointer)`, call `pointer.bind(win)` before `app.run()`
and `pointer.unbind()` after it returns. The window callback forwards
a `ui.PointerEvent*` to each visible control's `handlePointer` method.
See the gallery for modal input handling. Import `maia.controls` for
`ui.Bar(win)` and `ui.Switch(win, initial)`.

One contact produces Down, zero or more Moves and Up at the last pressed
position. Window close and buttons take priority on press. A slider
captures only drags that start on it. The checkbox and switch toggle on
Down. Existing applications can omit both new imports.

## List selection

Forward the window event to `list->handlePointer(event)`. A press on a
visible row calls the callback registered with `list->onSelect(callback)`
with a zero-based index. Pressing the same row again is silent.
`list->getSelected()` returns -1 initially and after `list->clear()`.
The list draws a marker in the left margin without retaining item strings.
For a scrollable list call `list->setSource(count, provider)` after
setting its geometry. The provider takes an absolute zero-based index
and returns a string. The list fetches only visible rows. Drag to scroll
in 24-pixel increments or call `scrollTo(index)`. Read the first visible
index with `getFirst()`. The selected index survives scrolling. A tap
selects on release. A vertical drag beyond eight pixels suppresses the
tap. Clear detaches the provider and restores the immediate `add` mode.

## Selector controls

Import `maia.selectors` and follow the [example](../apps/selectors/main.ms).
Call `setPosition(x, y)` relative to the window and `render()`. Forward
window pointer events with `handlePointer(event)`.

- `ui.Dropdown(win, count, provider)` needs a 260 × 44 header and
  40 pixels below it per option. Reserve that area and set `background`
  to the panel color. While `isOpen()` is true route events exclusively
  to the menu. An outside press cancels it.
- `ui.Roller(win, count, provider)` displays three 44-pixel rows in a
  260-pixel column. Tap above or below the center or drag vertically.
  Both choice controls use the list provider signature, `getSelected()`
  and `onSelect(callback)`. Supply short labels that fit the column.
- `ui.SpinBox(win, low, high, initial)` uses a 292 × 48 area and a
  one-unit integer step. Use `getValue()`, `setValue(value)` and
  `onChange(callback)`. Values clamp to the inclusive range.
  Direct numeric entry and hold-to-repeat are pending.

## Meter controls

Import `maia.meters` and follow [Meters](../apps/meters/main.ms).
Positions are relative to the window. Reserve each control's drawing
area and set its RGB565 `background` before calling `render()`.

- `ui.Arc(win, radius, initial)` uses a clockwise 270-degree sweep from
  the lower left. Set the center with `setCenter(x, y)`. Pass pointer
  events to `handlePointer(event)`. A press within 24 pixels of the
  track starts a drag. `onChange(callback)` receives changed values
  only. `getValue()` and `setValue(level)` use integer percentages.
- `ui.LED(win, radius, color)` draws a circular indicator with linear
  RGB565 channel scaling. Set the center and use `setBrightness(level)`
  and `getBrightness()` with values from 0 to 100.
- `ui.Scale(win, width)` draws 50 horizontal divisions, with a major
  tick every five divisions. Set the top left with `setPosition(x, y)`.
  Its value API uses the same percentage range as Arc. The example
  supplies the labels.
- `ui.Spinner(win, radius)` draws 16 spokes. Set the center, call
  `advance()` from a timer and control motion with `start()` and
  `stop()`. The spinner retains its phase when stopped.

The example registers `app.onInterval(onFrame, 80)` before
`app.run()`. Each foreground module has one timer callback. The host
clamps the requested period to 20 through 60000 ms and dispatches on
the application loop. Drawing and scheduling can delay the next step.
`app.onTick(callback)` retains its 500 ms period for existing apps.

## Touch keyboard and button matrix

Import `maia.keyboard` alongside `maia.ui` and `maia.pointer`. See
[Keys](../apps/keys/main.ms) for the two controls and
[Notes](../apps/notes/main.ms) for a multiline editor. Both controls use
window-relative positions. Call `setPosition(x, y)` and `render()` and
forward events to `handlePointer(event)` only while visible.

- `ui.ButtonMatrix(win, columns, rows, pitch, height)` reserves equal
  cells with four-pixel gutters. Each label must fit its cell. Register
  a label function with `setLabels(provider)` and a selection callback
  with `onSelect(callback)`. Both receive the zero-based row-major
  index. A press highlights the cell. Release activates it once.
  Moving outside that cell cancels the press, even when returning.
- `ui.Keyboard(win)` needs 720 × 230 pixels. Use `onKey(callback)` to
  route touch input to the same handler as the physical keyboard.
  Shift uppercases the next letter. Sym opens the ASCII punctuation
  page and ABC returns to letters. Bksp sends 8, Enter sends 13,
  Left sends 130 and Right sends 131. Call `dispose()` before deleting
  the keyboard. Accents, composition and hold-to-repeat are pending.

The matrix uses pointer events, so its cells do not consume native
button slots. The Mac runner compares the live Notes buffer with the
last loaded or saved text before warning about unsaved changes.
Opening the keyboard and moving the cursor do not change the buffer.

## Tab5 verification

Use native firmware with `host_bind_pointer` and exit the desktop.
Build from the repository root and check that UIT29.mobj is unused.

```sh
make -C maiascript -j4 desktop-build
cd maiascript
build-ui/maiasc apps/gallery/main.ms -I lib -c -o build-ui/gallery.mobj
cd ..
python3 tools/maia-cli/maia.py ls /sd
```

With a free test path, run the scripted checks first.

```sh
python3 tools/maia-cli/maia.py push maiascript/build-ui/gallery.mobj /sd/UIT29.mobj
python3 tools/maia-cli/maia.py exec "run /sd/UIT29.mobj --pointer-test" -t 30
```

Expect return code 0. At the device shell enter `run /sd/UIT29.mobj`.
Repeat the drag and toggle checks above. Select two different events
and check the marker and number. Tap Clear and check that pressing an
empty row leaves the list empty. Open Reset and verify that
touches outside the dialog leave the controls unchanged. Dismiss the
dialog, close the gallery and check that the shell responds. Remove only
the test copy with `rm /sd/UIT29.mobj`.

### Selectors on Tab5

Build the second module from the repository root after `desktop-build`.
Check that SEL30.mobj is free before uploading it.

```sh
cd maiascript
build-ui/maiasc apps/selectors/main.ms -I lib -c -o build-ui/selectors.mobj
cd ..
python3 tools/maia-cli/maia.py ls /sd
python3 tools/maia-cli/maia.py push maiascript/build-ui/selectors.mobj /sd/SEL30.mobj
python3 tools/maia-cli/maia.py exec "run /sd/SEL30.mobj --pointer-test" -t 30
```

Expect 0. Run `run /sd/SEL30.mobj` interactively. Open the palette
and press + outside the menu. The level must stay at zero. Pick Amber,
tap February in the roller and press minus once. Check the preview and
the value -1. Drag the list to the end and select July. Check that the
selection marker follows July when scrolling back. Close with X.

### Meters on Tab5

Use firmware exporting `host_bind_interval`. Build after `desktop-build`.
Check that MET30.mobj is free before uploading.

```sh
cd maiascript
build-ui/maiasc apps/meters/main.ms -I lib -c -o build-ui/meters.mobj
cd ..
python3 tools/maia-cli/maia.py ls /sd
python3 tools/maia-cli/maia.py push maiascript/build-ui/meters.mobj /sd/MET30.mobj
python3 tools/maia-cli/maia.py exec "run /sd/MET30.mobj --pointer-test" -t 30
python3 tools/maia-cli/maia.py exec "run /sd/MET30.mobj --timer-test" -t 30
```

Both commands should return zero. The second prints elapsed milliseconds
for one 16-step revolution. Run `run /sd/MET30.mobj` interactively.
Check the arc at 0%, 50% and 100%, matching LED and scale changes,
pause and resume the spinner, then close with X.

### Keys and Notes on Tab5

Use native firmware with pointer support and serial screen restoration.
After `desktop-build`, build the modules and check that both test paths
are unused before uploading.

```sh
cd maiascript
build-ui/maiasc apps/keys/main.ms -I lib -c -o build-ui/keys.mobj
build-ui/maiasc apps/notes/main.ms -I lib -c -o build-ui/notes.mobj
cd ..
python3 tools/maia-cli/maia.py ls /sd
python3 tools/maia-cli/maia.py push maiascript/build-ui/keys.mobj /sd/KEY30.mobj
python3 tools/maia-cli/maia.py push maiascript/build-ui/notes.mobj /sd/NK30.mobj
python3 tools/maia-cli/maia.py exec "run /sd/KEY30.mobj --pointer-test" -t 30
python3 tools/maia-cli/maia.py exec "run /sd/NK30.mobj --pointer-test" -t 30
```

Expect zero from both modules. The scripted Notes test skips loading
and saving the note. For a physical test without file access, launch
`run /sd/KEY30.mobj`, try Shift, a letter, a keypad digit and Enter.
Drag across two keys to check cancellation. Close with X and confirm
that the desktop reappears.
