# Libraries, applications and deployment

A MaiaScript application consists of source, imported library code and services supplied at execution time. This volume follows a button click from the source file to the host and back. It also explains where simulation ends and real hardware begins.

## Choose a runtime

| Environment | Input | Best use | Boundary |
|---|---|---|---|
| Compiler emulator | Source with --run | Algorithms and return-value tests | Small set of host hooks, no GUI loop |
| Desktop VM | RV32 .mobj | Interactive apps on macOS, Linux and Windows | Implemented services in desktop/runtime.cpp |
| Tk development adapter | Assembly via the gallery runner | Inspect commands and scripted events | Separate drawing adapter |
| Native MaiaRTOS | Compatible .mobj | Device services, touch and display | Firmware imports and available memory |

The VM executes guest RV32 instructions inside a C++ interpreter. SDL2 supplies the desktop window and input. LVGL renders the desktop interface. The same portable application classes can draw through MaiaRTOS on Tab5. The diagnostic firmware's lvwin command is a separate test of native LVGL integration.

Run only trusted modules. The desktop interpreter is a development tool with a 64 KiB guest address space, including 12 KiB for the stack. It limits callback execution to five million steps. It does not isolate untrusted code. A module's size on disk includes ELF metadata and will differ from its memory use.

### Build and run

Start in maiascript/. The following Make targets use CMake, C++17 and an installed SDL2 development package. For the alternative pinned SDL2 build, use the CMake commands below.

```sh
make build-ui/maiasc
python3 docs/manual/check.py
make vm-build
make vm-test
make vm-gallery
```

Close the gallery before running the next application. Other targets include `vm-selectors`, `vm-meters`, `vm-keys`, `vm-scicalc`, `vm-alarm` and `vm-notes`. These targets use existing module files. Recompile a modified source and pass its output path explicitly.

```sh
cmake -S desktop/native -B build-ui/pinned -DVM_BUILD_SDL=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-ui/pinned --config Release --parallel 4
ctest --test-dir build-ui/pinned -C Release --output-on-failure
```

The pinned build downloads SDL2 during configuration. With a multi-configuration generator, look under Release for the executable. The tested Windows path uses Visual Studio for the VM. The source compiler commands here assume a Unix-like shell.

## Write to the console

Import maia.sys to write to the terminal on the desktop or to the USB
console on Tab5. print writes a string verbatim. println and print_int
append a newline. puts appends a newline and returns a nonnegative value
on success. printf returns the number of bytes written or a negative
value on output failure. Supply the correct types and argument count.

<!-- module report -->
```cpp
import maia.sys;

i32 main() {
    print("sensor ");
    println("ready");
    if (printf("value=%04X\n", 42) != 11) { return 1; }
    f32 reading = 21.25;
    printf("sensor %d = %.2f %s\n", 2, reading, "C");
    return 0;
}
```

From maiascript/ after building the VM and checking the manual, run

```sh
build-ui/native/maia-vm build-ui/manual/examples/report.mobj --console
```

The output is `sensor ready`, `value=002A` and `sensor 2 = 21.25 C` on
separate lines. The VM sends
console output to standard output even when a window is open. Use
--console for programs that need no SDL window, audio or event loop.
It accepts the SD and KV options. The process returns the guest exit code.

The desktop VM supports %d, %i, %u, %x, %X, %c, %s, %% and %f, with up to
seven arguments after the format, numeric widths through 256 and optional
zero padding. Use up to nine decimal places for %f. Unsupported conversions
and invalid guest string addresses stop execution with a diagnostic.
Use print for arbitrary strings containing percent signs.

Pass an f32 expression to %f. An integer such as 2 requires %d, while
2.0 uses %f. The compiler promotes each floating argument of an external
printf call to a C double. The Tab5, desktop VM and compiler --run emulator
read aligned pairs of integer registers and then the stack. Ordinary
MaiaScript functions still receive f32 arguments in floating registers.
The promotion applies specifically to printf. It does not implement
general variadic calls or change the precision of MaiaScript arithmetic.

Recompile modules that call printf with floats or use sys.printFloat.
A module built with the updated compiler works on the existing Tab5
loader. Update the desktop VM together with the compiler.

## Build a window with a real callback

The following module draws a button and a status label. Press the button to change the label. Close the window with X. The status pointer must remain available to the callback while the event loop runs.

<!-- module welcome -->
```cpp
import maia.app;
import maia.ui;

ui.Label* status;

void greet() {
    status->setText("Hello!");
}

i32 main() {
    ui.Window* win = ui.Window("First window", 480, 260);
    win->show();
    status = ui.Label(win, "Ready.");
    status->setPosition(24, 160);
    ui.Button* action = ui.Button(win, "Greet");
    action->onClick(greet);
    i32 result = app.run();
    delete action;
    delete status;
    delete win;
    return result;
}
```

```sh
build-ui/maiasc build-ui/manual/examples/welcome.ms -I lib -c -o build-ui/welcome.mobj
build-ui/native/maia-vm build-ui/welcome.mobj
```

**Call order matters.** The window factory centers a window on a logical 1280 × 720 surface. Calling show draws the window. A label draws when positioned or updated. A button can use a Window or a Row parent. The compiler selects the factory from the declared parent type. This example uses a Window. Calling onClick registers a callback against its current drawing coordinates. If you move a button, check the previous drawing and binding, then register at the final position. In this example the initial button is at logical (424, 320).

The function name passed to onClick has no parentheses. Parentheses would call it immediately. Keep callbacks short. Use `app.quit(0)` to request exit from a callback. The Window close method alone changes a visibility field. It does not implement the application loop. Release dependent objects after app.run returns and before deleting their parent.

## Route pointer events to controls

Use the optional pointer extension for controls that track gestures. This module drives a bar from a switch. The switch handles a press immediately. A button, slider or key can follow a different rule. Check when a control commits a gesture before writing a test.

<!-- module levels -->
```cpp
import maia.app;
import maia.ui;
import maia.pointer;
import maia.controls;

ui.Switch* power;
ui.Bar* meter;

void changed(i32 checked) {
    meter->setValue(checked * 100);
}

void input(ui.PointerEvent* event) {
    power->handlePointer(event);
}

i32 main() {
    ui.Window* win = ui.Window("Level", 480, 280);
    win->show();
    meter = ui.Bar(win);
    meter->setPosition(32, 160);
    meter->setSize(360, 24);
    meter->setValue(0);
    power = ui.Switch(win, 0);
    power->setPosition(32, 84);
    power->onToggle(changed);
    power->render();
    win->onPointer(input);
    pointer.bind(win);
    i32 result = app.run();
    pointer.unbind();
    delete power;
    delete meter;
    delete win;
    return result;
}
```

```sh
build-ui/native/maia-vm build-ui/manual/examples/levels.mobj
```

Press the switch at (440, 310). The bar should fill. Press it again to empty the bar. A press outside the switch should leave the value unchanged. The window begins at (400, 220). Its local switch position is (32, 84), so its absolute origin is (432, 304).

### Read the current touch sample

Import maia.touch to query a single contact without registering a callback.
touch.read() returns 1 for a press, 0 for a release and -1 if no sample
is available. Test for 1 explicitly. A negative result is also nonzero.
Read touch.getX() and touch.getY() after a successful poll. These are
absolute screen coordinates. Release retains the last pressed position.

<!-- module sample_contact -->
```cpp
import maia.touch;

i32 main() {
    i32 state = touch.read();
    if (state < 0) { return 2; }
    if (state == 0) { return 0; }
    i32 x = touch.getX();
    i32 y = touch.getY();
    if (x >= 0 && y >= 0) { return 1; }
    return 3;
}
```

The SDL backend samples the left mouse button. During a pointer callback
the sample belongs to that event. Polling does not remove queued events.
The Tk adapter uses dispatched pointer events. Console mode returns -1.
On Tab5, a fresh sample may be unavailable at startup. Retry on a later
timer tick. Use pointer callbacks to track individual gestures.

### Launch arguments

Import maia.app to check for a complete, case-sensitive argument. On Tab5,
`run /sd/flags.mobj --pointer-test` returns 42. Omitting the flag returns
7. The module path and empty strings never match. The desktop VM supplies
only `--pointer-test` during its pointer self-test. Its own command-line
options are separate from module arguments.

<!-- module flags -->
```cpp
import maia.app;
i32 main() {
    if (app.hasArg("--pointer")) { return 1; }
    return app.hasArg("--pointer-test") ? 42 : 7;
}
```

### Event contracts

| Source | Registration | Callback contract |
|---|---|---|
| Button | button->onClick(fn) | No parameters |
| Switch or CheckBox | control->onToggle(fn) | New integer state |
| Slider or Arc | control->onChange(fn) | New value |
| Window pointer | win->onPointer(fn) and pointer.bind(win) | Borrowed ui.PointerEvent* |
| Raw keyboard | host_bind_key(fn) | Integer key code |
| Default timer | app.onTick(fn) | No parameters, 500 ms |
| Custom timer | app.onInterval(fn, periodMs) | No parameters |
| Application exit | app.quit(code) | Request termination from the host |

The pointer dispatcher tracks a single bound window. Pointer phases are Down (1), Up (2) and Move (3). Coordinates are absolute until a control subtracts its parent origin. Never retain the temporary event object. Copy data you need before returning. Unbind the pointer before deleting the window. The window's onKey method stores a callback. Programs such as Alarm register the host key hook explicitly.

Tab5 and the VM clamp the requested period to 20 through 60,000 ms. Each application has one timer slot. A new registration replaces the previous one. Pass 0 as the callback to disable it. Dispatch timing depends on the host. Compute time differences instead of treating a tick as an exact elapsed duration. Use app.onInterval for recurring work. Sleeping in a callback blocks event dispatch.

### Measure elapsed time and guest work

Use sys.getMillis() to take a timestamp and sys.elapsedMillis(start) to
subtract it from the current reading. A 32-bit millisecond value wraps
after about 49.7 days. Subtract before comparing and keep intervals below
2,147,483,648 ms for signed comparisons.

<!-- module measure_time -->
```cpp
import maia.sys;

i32 main() {
    u32 start = sys.getMillis();
    sys.sleepMs(20);
    u32 elapsed = sys.elapsedMillis(start);
    u32 before = sys.getCycles();
    i32 sum = 0;
    for (i32 i = 0; i < 10; i++) { sum += i; }
    u32 work = rdcycle() - before;
    if (elapsed == 0 || work == 0 || sum != 45) { return 1; }
    return 42;
}
```

The Tab5 reads uptime and the low 32 bits of its hardware cycle counter.
The desktop VM and compiler --run start a monotonic clock for each run.
Time advances without input events. Scripted events can advance the VM
clock further. The cycles and rdcycle imports return the low 32 bits of
the guest instruction count on these hosts. Use that count to compare
guest execution paths. It does not predict physical CPU cycles.

sys.sleepMs ignores nonpositive durations. The underlying sleep_ms and
delay_ms imports request a blocking pause in milliseconds. Use values
from 0 through 2,147,483,647. The VM rejects larger raw values. Native
delays use scheduler ticks and can measure slightly short or long. On a
Tab5 test a request for 40 ms measured 39 ms. These void calls do not
report scheduler errors or guarantee a deadline.

### Changing the timer period

The first callback requests a short beep and changes the interval from
500 to 80 ms. The second ends the event loop. This example has no window.
Run the compiled module from the Tab5 shell or use the manual VM checks.

<!-- module pulse -->
```cpp
import maia.app;
import maia.audio;

i32 count = 0;
void onTimer() {
    count++;
    if (count == 1) {
        audio.beep(800, 20);
        app.onInterval(onTimer, 80);
    } else {
        app.quit(0);
    }
}

i32 main() {
    if (audio.beep(800, -1) >= 0) { return 1; }
    app.onTick(onTimer);
    return app.run();
}
```

Use positive frequencies in hertz and durations in milliseconds. A negative
return indicates an error. Tab5 accepts 100 to 12,000 Hz and caps the
duration at 5,000 ms. SDL queues sound asynchronously and ignores requests
longer than 2,000 ms. A zero return does not guarantee audible output.

## Widget and drawing guide

| Import | Objects and functions | Example under apps/ |
|---|---|---|
| maia.app | app.run, app.quit, app.hasArg, app.onTick, app.onInterval | All GUI applications |
| maia.ui | Window, Label, Button, Column, Row, CheckBox, Slider, TextArea, ListView, Dialog | gallery/main.ms |
| maia.pointer | pointer.bind, pointer.unbind, dispatchPointer | gallery/main.ms |
| maia.controls | ui.Switch, ui.Bar | gallery/main.ms |
| maia.selectors | ui.Dropdown, ui.Roller, ui.SpinBox | selectors/main.ms |
| maia.meters | ui.Arc, ui.LED, ui.Spinner, ui.Scale | meters/main.ms |
| maia.keyboard | ui.ButtonMatrix, ui.Keyboard | keys/main.ms, notes/main.ms |
| maia.graphics | graphics.Color, graphics.Canvas, primitives | gallery/main.ms |

**Layout.** Create a Column for the window and a Row for related controls. Establish widths and gaps before creating row buttons. Use explicit positions for custom graphics. Preserve space for the title bar and close control. Many methods paint immediately. When shrinking a label or moving an object, clear the old region if old pixels remain.

**Lists and selection.** Maintain the data separately from the view. Keep the label provider and its returned text alive. Validate indexes before reading data. Route a press to an open dropdown before testing controls behind it. Exercise first and last entries, scrolling, empty data and cancellation.

**Text.** TextArea displays text. An editor also needs a mutable buffer, cursor, length, capacity and input handling. Study Keys for in-memory editing. Notes adds paging and persistence. For a virtual keyboard, forward pointer events and release internal resources through its dispose method before discarding the object.

**Drawing.** Pass red, green and blue components in the range 0 to 255 to graphics.Color. The result packs 5, 6 and 5 bits. For example, red is 0xf800. Use draw_rect for an outline and fill_rect for a solid region. Position primitives in screen coordinates. Call display_sync after a batch of direct drawing. The VM can implement this call differently from the LCD driver.

**Dialogs.** A modal dialog owns input until resolved. Keep its state separate from the background window. The VM supports one modal dialog and one active pointer. Do not assume that every native LVGL widget or event has a MaiaScript binding.

## Compare text by byte

Import maia.text for the Tab5 loader and desktop VM. These calls borrow
NUL-terminated strings during the call. byteLength counts bytes up to the
first NUL. compare returns a negative number, zero or a positive number
in unsigned byte order. startsWith checks a case-sensitive prefix. An empty
prefix matches every non-null string. There is no Unicode normalization.

<!-- module check_prefix -->
```cpp
import maia.text;

i32 main() {
    string name = "ação.txt";
    if (text.byteLength(name) != 10) { return 1; }
    if (text.compare(name, "z") >= 0) { return 2; }
    u8[11] copy;
    if (!text.copy(copy, 11, name)) { return 3; }
    if (text.startsWith(copy, "aç")) { return 42; }
    return 3;
}
```

text.copy takes a writable destination, its byte capacity and a terminated
source. It returns 1 for a complete copy including the NUL. It returns 0
without writing on insufficient capacity, null pointers or partial overlap.
An exact self-copy succeeds if the capacity is sufficient. The caller must
supply the true capacity. The raw strncpy import copies up to count bytes
and pads short strings with zeros. When the source fills the span, strncpy
leaves no terminator. Use disjoint spans for the raw call.

A null string has length zero and compares below any non-null string.
Two null strings compare equal. startsWith returns false if either argument
is null. The desktop VM returns the result of main for modules that do
not import host_app_run. The example above exits with code 42.

## Work with binary buffers

Use maia.buffer to process bytes including embedded zeros. All sizes and
offsets are in bytes. For a pointer inside an array, pass the remaining
capacity from that pointer. This example shifts a packet to insert a header.

<!-- module packet -->
```cpp
import maia.buffer;

i32 main() {
    u8[4] payload;
    u8[5] packet;
    if (!buffer.fill(payload, 4, 42, 4)) { return 1; }
    payload[1] = 0;
    if (!buffer.copy(packet, 5, payload, 4, 4)) { return 2; }
    if (!buffer.move(packet + 1, 4, packet, 5, 4)) { return 3; }
    packet[0] = 4;
    if (!buffer.equal(packet + 1, 4, payload, 4)) { return 4; }
    return packet[1];
}
```

- fill writes the low eight bits of the value.
- copy requires disjoint ranges. move allows overlap in either direction.
  Both take destination, writable capacity, source, readable size and count.
- fill, copy and move return 1 on success. Negative sizes, insufficient
  capacity and null pointers for nonempty spans return 0 before writing.
- equal returns 1 for identical lengths and contents, including two empty
  spans. Invalid spans return 0. No operation adds a string terminator.

The caller owns the storage and must provide accurate sizes. The wrappers
cannot infer allocation boundaries. The raw memcpy, memmove, memset and
memcmp imports bypass these capacity checks. The VM checks nonempty ranges
against guest memory and rejects overlapping raw memcpy calls. Native code
must supply valid pointers and disjoint ranges for memcpy.

## Text files and persistent settings

The file wrapper in lib/fs.ms provides fs.exists, fs.readText, fs.writeText and fs.remove. Check results before extracting values. For each new runtime verify the individual hooks. The presence of a wrapper does not establish that all four operations work there.

For bounded input use `fs.readInto(path, buffer, capacity)`. Allocate at
least capacity writable bytes and keep the buffer alive while it is in use.
Never pass a string literal as the destination. On Tab5 the result is
a byte count or a negative error. A successful read appends a zero byte.
A missing file reads as empty. A full buffer can hide truncation. To enforce
a limit of N bytes, allocate N + 2 and reject a count greater than N.

### Mapping a folder or mounted SD card

The native desktop VM disables file access by default. Use an existing
directory as the root of /sd for one run. For example, from maiascript/
on macOS, run the following with a mounted card named MY CARD.

```sh
build-ui/native/maia-vm ../include/maia/exec/notes.mobj --sd-ro "/Volumes/MY CARD"
```

Use --sd in place of --sd-ro to permit writes and deletion of real files.
Only run trusted modules. Choose a dedicated folder, avoid concurrent
changes and quit before ejecting the drive. Neither option mounts a raw
device. Relative paths, parent traversal and links below the root are
rejected. A program that returns before app.run in either mode returns
its main result to the host.

For directory browsing, call fs.listCount(path), then fs.itemName(path,
index) and fs.itemIsDirectory(path, index) with zero-based indexes.
The name is borrowed until the next name lookup. Copy it to keep it.
An unavailable directory counts as empty. Call fs.listCount to refresh the VM snapshot. It sorts names by byte
value. Avoid relying on this order on Tab5. Mounted media can include
metadata files such as macOS names starting with ._. Look up entries by
name instead of assuming fixed indexes. Whole-file text reads consume
guest heap and may return empty text on failure. Prefer fs.readInto when
the size is unknown.

The desktop Notes adapter requires explicit opt-in. Run `make vm-notes` to see the local preferences path. It maps only `/sd/notes.txt` to a local file. The reader requires a capacity of 2050 and accepts at most 2048 bytes without embedded zero bytes. Use fs.readInto with this adapter. A missing file starts empty. Test edits with disposable content. Use the automated Notes test for temporary-file isolation.

### Persistent settings

Use maia.kv for short settings. The VM uses the same two-bank store as
the Tab5. A normal VM run starts with empty, temporary settings. Pass
`--kv DIR` to share settings between runs, or `--kv-ro DIR` to read them
without saving changes. Choose an existing directory outside the guest
SD tree. Modules using the same directory share every key.

First save a title. Zero means success.

<!-- module save_setting -->
```cpp
import maia.kv;

i32 main() {
    Result<i32, i32> saved = kv.set("manual.title", "Maia");
    if (saved.isError()) { return saved.error(); }
    return 0;
}
```

Now read the title from another module. The expected exit code is 4,
the length of Maia in bytes.

<!-- module setting -->
```cpp
import maia.kv;
import string;

i32 main() {
    Result<string, i32> r = kv.get("manual.title");
    if (r.isError()) { return r.error(); }
    string text = r.value();
    i32 length = strings.len(text);
    kv.freeText(text);
    return length;
}
```

From maiascript/ after running the manual checker, use a new test folder.

```sh
mkdir build-ui/demo-settings
build-ui/native/maia-vm build-ui/manual/examples/save_setting.mobj --kv build-ui/demo-settings
build-ui/native/maia-vm build-ui/manual/examples/setting.mobj --kv-ro build-ui/demo-settings
echo $?
```

The compiler manages Result storage, including in loops. The text returned
by kv.get belongs to the caller. Copying the Result copies the text address,
so all copies refer to the same allocation. Call kv.freeText once after
the last use. A failed lookup has no text to release.

Keys are limited to 31 bytes and text values to 1024 bytes. Release a successful get exactly once with kv.freeText. Copy the contents first if a widget will keep using them. The other operations are kv.contains, kv.set and kv.remove. Keep a failed lookup distinct from a valid empty string.

Error codes include 1 for invalid input, 3 for a missing key, 5 for no
space, 6 for a conflicting update and 7 for an I/O failure or a read-only
write. Restart a stale session to reload the file. The 16 KiB maia.kv
file contains two snapshots with space for at most 64 entries in each.
Record headers, keys and values must fit in one 8 KiB bank. Avoid frequent
writes. The file is unencrypted and may retain earlier values.

## Library availability and simulations

The following distinctions apply to the library sources shipped with this edition. A real board service may exist even where an older MaiaScript wrapper still simulates a result.

| Import | What to expect |
|---|---|
| maia.sys | Console output, monotonic time, blocking sleep and cycle counters |
| maia.math | Integer powers, floating functions and approximations. Some code references the powf host hook |
| maia.buffer | Byte fill, copy, overlapping move and equality on Tab5 and the desktop VM |
| maia.text | Native byte length, comparison, prefix tests and bounded copy |
| maia.touch | Poll the current sample and read the last pressed coordinates |
| string, str | Byte-string functions including length, comparison, search and bounded copy |
| maia.fs | The VM exposes all eight file hooks with --sd. The --sd-ro mode denies writes and removal |
| maia.kv | Tab5 and desktop VM. Use --kv or --kv-ro for persistent VM settings |
| maia.audio | audio.beep calls the host. System sound IDs and volume remain simulated |
| maia.net.wifi | scan constructs two fixed networks and isConnected returns 1. No radio measurement |
| maia.hardware.i2c | Sample register responses. No physical bus transaction |
| maia.storage | Simulated storage operations. A success message cannot prove a mount |
| maia.lvgl | Prototype objects. Use maia.ui and the optional controls for the demonstrated applications |

The complete MaiaRTOS kernel, POSIX, networking and driver APIs are outside this tested binding set. For each extension follow the chain from its declaration in lib/ through symbol resolution to the host implementation and a test on the intended runtime. Avoid inferring real device access from a successful demonstration.

## Deploy a module to Tab5

These commands assume a compatible board already running Studio, a mounted SD card, USB access and a working Python serial environment. Check the destination first. If WELCOME.mobj already exists, choose an unused name in both commands. Run from maiascript/.

```sh
python3 ../tools/maia-cli/maia.py ls /sd
python3 ../tools/maia-cli/maia.py push build-ui/manual/examples/welcome.mobj /sd/WELCOME.mobj
python3 ../tools/maia-cli/maia.py exec "run /sd/WELCOME.mobj" -t 120
```

Keep the CLI connected and close the application with X. The serial command is synchronous. A timeout can leave the application running. The upload and hardware steps are a procedure for the reader. This edition tested the sample GUI modules through the desktop VM. When opened as a serial child of the desktop, look for the overlay restoration message and a zero module result. No firmware flash is needed to upload a compatible application.

For opt-in event logging, the existing SciCalc and Alarm applications recognize `--debug-usb`. Close the desktop and use `python3 ../tools/maia-cli/maia.py debug /sd/apps/scicalc.mobj`. Keep the reader attached and avoid entering private information. Debug output may contain input. This command streams logs. It provides no breakpoint or stepping interface.

## Troubleshooting by symptom

| Symptom | First check |
|---|---|
| Module loads in one runtime only | Compare imported host symbols, memory size and entry point |
| Application exits before displaying anything | Confirm show and app.run are reached |
| Button is visible but does nothing | Register after final positioning. Check overlapping input regions |
| Switch does not react | Bind the window, register onPointer and forward the event |
| Keyboard events never arrive | Check the raw key binding and active modal state |
| Text changes disappear | Verify redraw order and the lifetime of the backing buffer |
| Timer stays at zero | Use the interactive VM or board instead of the compiler emulator |
| Notes cannot open a file | Check --notes, exact path, capacity, size and embedded zero bytes |
| USB reports a timeout | Check whether a child application still owns the event loop |

For a regression exercise, rebuild the seven applications from their sources. Compare behavior with the supplied modules. Record the runtime, compiler revision, launch command and actual input sequence. A useful report distinguishes compilation, module loading, drawing, input delivery and teardown.
