# Hardware evidence register

## MaiaScript bounded text copy and touch queries on Tab5

2027-01-01, M5Stack Tab5, installed Studio firmware unchanged. Compiled
both modules on macOS using `build-ui/maiasc tests/NAME.ms -I lib -c -o /private/tmp/FILE.mobj`
from maiascript/. Verified unused SD names, uploaded with maia.py push,
checked byte readback and MNM-1 status, ran the modules from the USB shell
and verified removal of both temporary files.

| Source | File | Bytes | Local SHA-256 |
| --- | --- | ---: | --- |
| [copy_touch](../../maiascript/tests/copy_touch.ms) | TCH01.mobj | 5900 | `f99d07d4820a76109d6945d71442869d99ee516cfed7a806d0d48b195fbe1a9a` |
| [touch_samples](../../maiascript/tests/touch_samples.ms) | TCH02.mobj | 1864 | `4d2eac145b4343d8065af0bd5f5bc286e25466cfa3796b635419a2472f35a145` |

HARDWARE-TESTED for text copy and the unavailable input path. Three runs
of TCH01 returned 42, covering exact and insufficient capacity, UTF-8,
padding, truncation, overlap rejection, empty strings and zero count.
All three printed `poll=-1 x=0 y=0`. TCH02 returned 2 with
`pressed=0 released=0 unavailable=100` across 100 polls spaced by 20 ms
requests. The boot log reported the native ST7121 service ready.
The [snapshot service](../../services/touch_input.c) requires a fresh
report, a valid state and a recent poll. The query cannot distinguish
these failure causes. Local logs are results.log and samples.log under
`../maia-rtos-recovery/lvgl-20261231/touch-20270101/`.

Physical press, drag and release through the new wrappers remain unverified.
To repeat, run TCH02 after a fresh tap and press, move and release during
the two-second sampling window. Check for both pressed and released
samples, valid coordinates and return 42. Inspect the snapshot status
and polling history if every query still returns -1.

## MaiaScript clocks on Tab5

2027-01-01, M5Stack Tab5, installed Studio firmware unchanged. Ran
`build-ui/maiasc tests/clock_values.ms -I lib -c -o /private/tmp/CLK01.mobj`
from maiascript/ on macOS. The 3,388-byte module had local SHA-256
`2dbdc6e83c5e0944d31b8ecd7b68a6c1da4386aed98d7b195b55cbd7f59f2ee9`.
Checked that the name was unused, transferred the module with maia.py push,
verified the readback and checked the MNM-1 status and size.

Three invocations of `run /sd/CLK01.mobj` returned 42. The
[probe](../../maiascript/tests/clock_values.ms) measured an integer loop
between cycles and rdcycle and used millis around each blocking delay.
Verified removal of the temporary file. Local log is at
`../maia-rtos-recovery/lvgl-20261231/clock-20270101/results.log`.

| Run | Cycle difference | sys.sleepMs(40) in ms | delay_ms(30) in ms |
| --- | ---: | ---: | ---: |
| 1 | 338 | 39 | 30 |
| 2 | 334 | 39 | 30 |
| 3 | 336 | 39 | 30 |

The [loader](../../components/exec/elf_loader.c) reads rdcycle on RV32.
The [shell](../../include/maia_shell/maia_shell.hpp) uses CLOCK_MONOTONIC
and nanosleep. The [native syscall](../../runtime/newlib_syscalls.c)
waits for [scheduler ticks](../../kernel/ksched.c). Tick phase is a
possible source of the one-millisecond difference. These observations
do not establish timing bounds. The host uses instruction counts for
the same loop, so its numbers are not hardware cycle measurements.

## MaiaScript floating printf on Tab5

2027-01-01, M5Stack Tab5, installed Studio firmware unchanged. The
[RV32 integer calling convention](https://github.com/riscv-non-isa/riscv-elf-psabi-doc/blob/master/riscv-cc.adoc#integer-calling-convention)
defines register pairing and stack placement for aligned variadic arguments.
From maiascript/ on macOS ran
`build-ui/maiasc tests/printf_float.ms -I lib -c -o /private/tmp/FLT01.mobj`.
Local SHA-256 of the 3,324-byte module was
`521689321bbeb5504fe4ff1141ff70ff90cc268a3866b6dadd0d19143b981424`.
Verified the name was free, used maia.py push with byte readback and
checked the MNM-1 status and size.

Three runs of `run /sd/FLT01.mobj` returned 42. Each USB transcript
matched the five lines from maia-vm --console after newline normalization.
The [probe](../../maiascript/tests/printf_float.ms) checks sys.printFloat,
mixed strings, integers and floats, the formatted byte count, a register
gap, an integer following a spilled double and seven floating arguments.
Verified SD cleanup. Local log is at
`../maia-rtos-recovery/lvgl-20261231/float-20270101/results.log`.
A final rebuild after compacting compiler strings produced an identical module.
The Studio and optional compact LVGL images passed structural checks
only. The installed on-device compiler was not updated or tested.

## MaiaScript console output on Tab5

2027-01-01, M5Stack Tab5, installed Studio firmware unchanged. From
maiascript/ on macOS, ran
`build-ui/maiasc tests/console_values.ms -I lib -c -o /private/tmp/CON01.mobj`.
Local SHA-256 of the 2,716-byte module was
`926e8c3f43913c82ad6bcd526a9303e81e0b5afe47886bffe163330f77f0d791`.
Verified the SD name was unused, transferred the file with maia.py push
and checked the readback, size and MNM-1 status.

All three runs of `run /sd/CON01.mobj` returned 42. Each USB transcript
contained the same seven output lines as maia-vm --console after newline
normalization. The [probe](../../maiascript/tests/console_values.ms)
exercised print, println, print_int, puts, printf, sys wrappers, integer
padding, escaped percent signs and formatted byte counts. Verified removal
of the temporary module. Local log is at
`../maia-rtos-recovery/lvgl-20261231/console-20270101/results.log`.
Float formatting and malformed input tests ran only in the VM.

## MaiaScript byte buffers on Tab5

2027-01-01, M5Stack Tab5, installed Studio firmware unchanged. From
maiascript/ on macOS, ran
`build-ui/maiasc tests/buffer_values.ms -I lib -c -o /private/tmp/BUF01.mobj`.
Local SHA-256 of the 6,508-byte module was
`c9b72eb7d9c60786ddbbe09f43a6c0e1eb51d879e593a825472dcdc1be33a783`.
Checked the name was unused, transferred it with maia.py push and verified
the readback. The device reported a valid MNM-1 module of the same size.

Three runs of `run /sd/BUF01.mobj` returned 42. The
[probe](../../maiascript/tests/buffer_values.ms) checked all four loader
imports, embedded zeros, fill truncation, adjacent copies, overlapping
moves in both directions, wrapper rejection paths and empty spans.
Verified removal of the test file. Local log is at
`../maia-rtos-recovery/lvgl-20261231/buffer-20270101/results.log`.
Invalid guest-address and raw overlapping memcpy probes ran only in the VM.

## MaiaScript text services on Tab5

2027-01-01, M5Stack Tab5, installed Studio firmware unchanged. From
maiascript/ on macOS, ran
`build-ui/maiasc tests/text_values.ms -I lib -c -o /private/tmp/TXT01.mobj`.
The 3,616-byte module had local SHA-256
`821231c0ef0364831e94587e2e25aead6de8dac689ccef33a78e9d6730226d6a`.
The installed modinfo omits the digest. The initial digest assertion
stopped before execution. After cleanup, repeated the transfer with
maia.py push, verified by byte-for-byte readback and checked the size
and valid MNM-1 status with modinfo.

Three invocations of `run /sd/TXT01.mobj` returned 42. The
[probe](../../maiascript/tests/text_values.ms) checks UTF-8 byte length,
unsigned comparison, empty and null strings, prefixes and comparison limits.
Verified removal of the temporary file. Logs are in
`../maia-rtos-recovery/lvgl-20261231/text-20270101/installed.log`.
The invalid-address tests in text_vm.py are exclusive to the VM.

## MaiaScript Result values on Tab5

2027-01-01, M5Stack Tab5. Backed up the installed Studio application
partition at 0x10000 (0x140000 bytes) and booted a temporary native Studio
image (1,290,176 bytes, SHA-256
`8741491cc0770cfb54e24d22e00390fa0370dc0aababf2cc09fb8323a6309132`).
The optional compact LVGL image passed structural checks only.

Compiled [result_values.ms](../../maiascript/tests/result_values.ms)
using `maiasc /sd/RES01.ms -o /sd/RES01.mobj`. The 3,008-byte MNM-1
module matched the macOS build by SHA-256
`9fdaf2f64bed602dcdc1b004d8f5d0a3dc2d4e32588bcf0048062f6caf709ca8`.
Three runs returned 42. Each checked independent copies, multiple arguments,
deferred reassignment, 4,096 success and error pairs and 8,192 cleanups.
The host assembly check found no allocator calls in this probe.

Verified removal of both RES01 files. Restored and verified the original
partition byte for byte (SHA-256
`16442e3f32b91b5994716a469e9b17a511c8f2319e7bd8f28ba47f8d5d0a8471`).
The desktop reported its first sync after reboot. Local logs and backup
are in `../maia-rtos-recovery/lvgl-20261231/result-20270101/`.

## Native MaiaScript control flow on Tab5

2026-12-31, M5Stack Tab5, installed Studio firmware unchanged. Compiled
the two [control flow examples](../../maiascript/docs/manual/02-language.md#loop-branch-and-assignment-examples)
on macOS with build-ui/maiasc. Both produced byte-identical modules on
a repeat build after the import line fix.

| Example | Temporary SD filename | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| decisions | FLOW31.mobj | 748 | `5ea9933d070ff679805e230dfa6c372b0f97aba33d07f5fc3523ddecdf5b807f` |
| select_readings | SEL31.mobj | 992 | `848450701e796844991c469fbfd8c169303e8a7f69d53649d0921c1dd6d32281` |

Checked that both filenames were unused. For each module, used
tools/maia-cli/maia.py to push and verify the file, execute
`run /sd/<filename>`, remove only that test file and verify its
absence in the SD listing. Both executions reported
`Loader: Module returned 42 (0x2A)`. The shell then echoed flow-ready.
The first exercised do/while, switch, break, continue and compound shift.
The second exercised a binary literal, fixed-array foreach and ternary
selection. The board ran host-generated code. The following trial exercised the embedded compiler separately.

## MaiaScript timers, bounded input and beep on Tab5

2026-12-31, installed Studio firmware unchanged. From maiascript/ on macOS,
compiled the [probe](../../tests/hardware/maiascript_services.ms) with
`build-ui/maiasc ../tests/hardware/maiascript_services.ms -I lib -c -o build-ui/services.mobj`.
The resulting 7,140 bytes had SHA-256
`0b007b517bd831224e7da4ca94d346793807bc754cb62e568ba1cf2dc27af4a6`.
Checked that AP31 names were unused, then used tools/maia-cli/maia.py
to upload and verify the six ASCII bytes ABCDEF as /sd/AP31.txt and
the module as /sd/AP31.mobj. The command `run /sd/AP31.mobj` reported
`Loader: Module returned 42 (0x2A)`. Removed both files and verified
their absence.

The test checked a four-byte read into five bytes, boundary characters
and terminator, invalid capacity, invalid duration and a successful
800 Hz, 20 ms beep request. The first timer callback registered a 40 ms
period and the second requested exit. Actual periods and audible output
were not measured. The host also logged `Legacy touch input unavailable;
retaining prior state`. This probe does not exercise touch. The cause
and duration of the unavailable sample are unknown.

## MaiaScript launch arguments on Tab5

2026-12-31, same temporary [Studio trial](#native-modinfo-sha-256-on-tab5).
Compiled ARG31.ms on macOS with build-ui/maiasc, imported maia.app and
used the following function. Ran `run /sd/ARG31.mobj` via the USB CLI.

```cpp
i32 main() {
    if (app.hasArg("--probe")) { return 1; }
    return app.hasArg("--probe-ok") ? 42 : 7;
}
```

No argument returned 7. Appending --probe-ok returned 42, confirming that
the shorter prefix did not match. Appending --probe returned 1.
The test exercised the existing loader ABI. The seven application updates
were tested in the VM only. No installed applications were replaced.

## Native modinfo SHA-256 on Tab5

2026-12-31, Studio SMP, macOS USB Serial/JTAG. Backed up the app partition
and compared it to the [Studio baseline](#visible-lvgl-window-on-tab5).
Temporarily wrote 1,286,864 bytes at 0x10000 with esptool, SHA-256
`2ec97b00579ac8b17becd44a9f9abf6cf21401a46fc5c00c468808e562f02c1a`.
The desktop reached first sync. Repeated the [SD compile procedure](#on-device-maiascript-compilation-and-sd-round-trip)
using HF31 and HS31. Both `modinfo /sd/<stem>.mobj` SHA-256 values
matched the full Mac digests in the [example table](#native-maiascript-control-flow-on-tab5).

For a separate 1,212-byte Mac module ARG31.mobj, the board reported
`491e213071d8fc98ddd7c03107d0f3b165d33ed6350b5c4fce1e48d86a2f92e2`,
matching shasum. With ARG31.mnm.json containing one elf_sha256 field,
uppercase hex yielded VERIFIED OK, 64 zeros yielded MISMATCH WARNING,
and a 65th hex digit yielded UNCHECKED. Each time the ELF remained valid.
Verified temporary names were free before use and absent after cleanup.
Restored Studio and compared the entire 0x140000-byte partition byte for
byte. Confirmed desktop first sync. Local logs and the replay script are
in `../maia-rtos-recovery/lvgl-20261231/modinfo/`.

## On-device MaiaScript compilation and SD round trip

2026-12-31, Tab5, macOS USB Serial/JTAG, revision 148225e. Read the
0x140000-byte app partition at 0x10000 with esptool and compared it
with the [Studio backup](#visible-lvgl-window-on-tab5) before writing.
Tested each temporary image at the same address.

| Image | Bytes | SHA-256 |
| --- | ---: | --- |
| Studio | 1286256 | `ea33c896f0e306dac048eaa02edd8285974dcc597866714c9da786773bcc6a8a` |
| Compact LVGL | 1304928 | `58e30291ca0e0b5ad909035e2aec57f0fcf95fdbccd309218183b5a987995380` |

Both reached desktop first sync. Compact also reported `[LVGL] PASS peak=2524`
and `lvwin --test` returned window result 1. For each image, checked
unused names with `ls /sd`, pushed and verified each source with maia.py,
then ran the following commands on the device, replacing F31A with
the corresponding stem. Skipped execution for the rejected source.

```text
maiasc /sd/F31A.ms -o /sd/F31A.mobj
run /sd/F31A.mobj
```

| Stem | Source | Result on each image |
| --- | --- | --- |
| F31A | decisions above | 748-byte ELF32, returned 42 |
| F31C | `i32 main(){break;return 1;}` | `break outside loop or switch`, no output file |
| F31B | select_readings above | 992-byte ELF32, returned 42 |

Removed each temporary source and output and checked the directory
after each case. The second successful compile exercised recovery after
an error. This covers small SD files through FATFS and VFS. USB mass
storage and sustained I/O were not tested. Module sizes match the Mac
builds. The native shell's `modinfo` did not report SHA-256, so binary
identity of the generated modules remains unchecked.

Restored the original Studio partition. Readback matched all 1,310,720
bytes of the initial backup and the desktop reached first sync again.
Local logs and recovery files are in `../maia-rtos-recovery/lvgl-20261231/flow/`.

## Visible LVGL window on Tab5

2026-12-31, Studio SMP on M5Stack Tab5. Started with a fresh read of
the application partition matching the [previous backup](#native-lvgl-off-screen-probe-on-tab5).
Used the [visible window procedure](../plans/MAIASCRIPT_LVGL.md#visible-tab5-diagnostic-window).
Esptool verified the temporary 1,307,632-byte image at 0x10000.
Its SHA-256 was
`2ca423d1ec0709f563e9f8bb87f8d96fa9ca2b2935c34aca217d458374be3fda`.
The off-screen boot test reported a 2,524-byte pool peak and the desktop
reached first sync. The scripted visible window logged the following.

```text
[DISPLAY] Serial overlay restored
[LVGL] Window result=1
```

The owner confirmed that the counter showed two, continued testing,
and closed with X. The desktop reappeared. USB reported the following
final count. The number of additional physical taps was not independently
measured.

```text
[DISPLAY] Serial overlay restored
[LVGL] Window result=14
```

Keys and installed Notes pointer tests, the Meters timer test and
the Selectors pointer test each restored the overlay and returned zero.
Restored Studio, compared all 1,310,720 bytes against the initial
readback and confirmed desktop first sync. Before and after SHA-256
was `16442e3f32b91b5994716a469e9b17a511c8f2319e7bd8f28ba47f8d5d0a8471`.
Local logs are under `../maia-rtos-recovery/lvgl-20261231/window/`.
Alarm, SciCalc, timeout recovery and network/TLS validation were NOT RUN
on this image.

## Native LVGL off-screen probe on Tab5

2026-12-31, M5Stack Tab5, Studio SMP, [75a797c](https://github.com/souzamonteiro/maia-rtos/commit/75a797c),
[compact diagnostic build](../plans/MAIASCRIPT_LVGL.md#native-off-screen-measurement--2026-12-31).
Read 0x140000 bytes at 0x10000 with esptool over USB. The first
1,291,488 bytes matched the [Studio firmware](#serial-gui-return-on-tab5).
Full partition SHA-256 was
`16442e3f32b91b5994716a469e9b17a511c8f2319e7bd8f28ba47f8d5d0a8471`.
The temporary 1,302,528-byte image had SHA-256
`100cba88069115dc4208b3194beacfe29d56309179fbc66d783b487dd949cbf2`.

The first run passed the off-screen check and Keys. The script stopped
at the temporary NK30 path, which was absent from the SD listing.
After restoring Studio, the installed 51,956-byte Notes module passed
with --pointer-test. This mode bypasses note loading and saving.
Meters and Selectors also passed on Studio. Repeated the diagnostic
using the installed module. Shell commands via tools/maia-cli/maia.py
exec were as follows.

```sh
bootlog
mem
run /sd/KEY30.mobj --pointer-test
run /sd/notes.mobj --pointer-test
run /sd/MET30.mobj --timer-test
run /sd/SEL30.mobj --pointer-test
```

Both temporary boots logged `[LVGL] PASS peak=2524` followed by
`[DESKTOP] First sync returned`. The 2,524 bytes are peak LVGL pool
usage within the 14,704-byte RV32 workspace. On the second run all
four modules logged `[DISPLAY] Serial overlay restored` and
`Loader: Module returned 0 (0x0)`. After each trial, restored the
original application partition and compared a fresh readback byte for
byte. Both matched. The original desktop reached first sync on both
restored boots. Local recovery files are in
`../maia-rtos-recovery/lvgl-20261231/`.

The LVGL input was synthetic and its rendering off-screen. The four
modules exercised the existing graphics path. Physical touch on LVGL,
a visible LVGL window, Alarm, SciCalc, network and TLS were NOT RUN
on the compact image.

## MaiaScript touch keyboard on Tab5

2026-12-30, M5Stack Tab5, native Studio 7319093, unchanged firmware.
Confirmed that both test module paths were unused and followed the
[Keys and Notes procedure](../../maiascript/desktop/README.md#keys-and-notes-on-tab5).
Readback matched both builds.

| Module | Bytes | Loader allocation | SHA-256 |
| --- | ---: | ---: | --- |
| Keys | 50,680 | 30,240 | `780b04d428bcbdc86aff854e008c76d4a859bfcd843dea39e85640dbfb885495` |
| Notes | 51,956 | 30,784 | `3c0e318bbdc335e2a61ead11d579c3a6b4d37be983f23b195e8b0ed7ea900693` |

`run /sd/KEY30.mobj --pointer-test` and `run /sd/NK30.mobj --pointer-test`
both logged `[DISPLAY] Serial overlay restored` and
`Loader: Module returned 0 (0x0)`. The first covered cell cancellation,
Shift, letter and keypad input, cursor movement, deletion, symbols and
submission. The second edited a scratch buffer and skipped file access.

The manifest points to /sd/notes.mobj. Backed up both that module and
/sd/apps/notes.mobj under ../maia-rtos-recovery/notes-keyboard-20261230.
Both matched the previous 28,596-byte module with SHA-256
`008c46fddebd4d5ee77f822e9d301519331d540bf052cb57b7f7a6dde8d53be1`.
Copied the tested Notes build to both locations. Full readback and
`--pointer-test` succeeded at each installed path with return code 0.
Physical key taps and real SD note editing were not tested.

## Serial GUI return on Tab5

2026-12-30, Studio SMP on M5Stack Tab5. With the previous firmware the
owner saw an unresponsive Meters window with a stationary spinner.
The USB console returned a prompt to an empty line. The serial module
console executes a nested command synchronously from the desktop's
key poll, unlike an icon launch that calls the desktop repaint path.
The previous session had no captured module exit log.

Read back 0x140000 bytes at 0x10000 and matched the complete previous
[1,291,152-byte Studio build](#maiascript-meters-on-tab5). The flash
tool verified the replacement 1,291,488-byte image with SHA-256
`dc26c56ee15fbd8b0765c33fe81d893cfe2447a69b9ad15138b6f24ed9bfacf8`.
The boot log showed the 28,528-byte desktop loading and drawing.
With the desktop still active, executed these USB commands in order.

```sh
run /sd/MET30.mobj --timer-test
run /sd/MET30.mobj --pointer-test
run /sd/SEL30.mobj --pointer-test
run /sd/UIT29.mobj --pointer-test
echo still-ready
```

All four runs logged `[DISPLAY] Serial overlay restored` and
`Loader: Module returned 0 (0x0)`. The timed run logged 16 steps
in 1,313 ms. The final echo returned its argument without a restore
message. These tests check publication and return to the parent. The
initial touch warning still occurred before a valid sample.

**Interactive acceptance, 7319093.** Launched `run /sd/MET30.mobj`
over USB and kept the serial reader connected. The owner confirmed
that the controls responded and tapping X returned to the desktop.
The same session logged the following sequence.

```text
[DISPLAY] Serial overlay restored
Loader: Module returned 0 (0x0)
[SUCCESS] Module executed! Exit code: 0 (0x00)
msh>
```

The next `echo desktop-ready` returned `desktop-ready`. The initial
unavailable-sample warning occurred on this successful run too.
The number of touches before the first response was not recorded.

## MaiaScript meters on Tab5

2026-12-30, M5Stack Tab5, Studio SMP. Read back 0x140000 bytes at
0x10000 before flashing. The prefix matched all 1,291,056 bytes of the
[earlier Studio image](#maiascript-gallery-on-tab5). The flashing tool
verified the new 1,291,152-byte image, SHA-256
`6919e990aa8884125e6b34aaa2088bdc19164fd3ad9224638fe495e0917a132c`.
Boot logged `Loading: /sd/desktop.mobj (28528 bytes)` and
`[DESKTOP] Drawing canvas`.

Followed the [Meters procedure](../../maiascript/desktop/README.md#meters-on-tab5)
after confirming the test path was free. USB readback matched the
50,748-byte module, SHA-256
`d0d9f6ec3c01288ca13feee13cf929bc223909c41b31f8a5da535f40a52758bf`.
The loader allocated 31,152 bytes. Both `--pointer-test` and
`--timer-test` returned zero. The former injects pointer events at the
window boundary. The latter uses the actual application loop and clock.
It logged `[Meters] 16 steps in 1314 ms` for an 80 ms requested period.
This single run measures callback progress including rendering. It
does not measure display refresh or bound scheduling latency.

The timed run and the first two seconds of interactive startup both
logged `Legacy touch input unavailable; retaining prior state`.
[The touch service](../../services/touch_input.c) requires a fresh
report before the first valid snapshot. Stale or invalidated snapshots
can also produce the warning. Its exact cause remains unconfirmed.

## MaiaScript selectors on Tab5

2026-12-30, M5Stack Tab5, Studio SMP e6f8727, unchanged firmware.
Built [Selectors](../../maiascript/apps/selectors/main.ms) and followed
the [USB procedure](../../maiascript/desktop/README.md#selectors-on-tab5).
Verified the destination was unused. The 49,656-byte module matched
the local build on readback. SHA-256
`07e1c0a037696f9c21e131295f89dfe2aec4ebc05a3db62cd068d12f548ae477`.

`run /sd/SEL30.mobj --pointer-test` allocated 29,856 bytes and logged
`Loader: Module returned 0 (0x0)`. Injected events covered menu
cancellation, palette choice, roller selection, decrement below zero,
scroll clamping and absolute row selection. The interactive launch reached
`maia_module_main` with no touch warning during the initial 1.8-second
capture. This short sample cannot rule out intermittent touch errors.

## MaiaScript gallery on Tab5

2026-12-30, M5Stack Tab5, Studio SMP, native firmware e6f8727. Read
0x140000 bytes from app offset 0x10000 before writing. The backup
prefix matched the complete 1,290,880-byte Studio image from 0540767
documented [below](#studio-live-preparation-during-writes). The flashing
tool verified the new 1,291,056-byte image after writing. SHA-256
`28399371bc342e3a778cc607407de2774ca2dc9a80fe26d0b57e60023ce26376`.
The serial log included `Loading: /sd/desktop.mobj (28528 bytes)` and
`[DESKTOP] Drawing canvas`.

Checked that /sd/UIT29.mobj was absent. Used the
[gallery procedure](../../maiascript/desktop/README.md#tab5-verification)
with USB readback verification. The 41,080-byte gallery returned
`Loader: Module returned 0 (0x0)` for `run /sd/UIT29.mobj --pointer-test`.
This tests slider capture, bar updates, checkbox and switch behavior
using synthetic window events.

Verified the previous test file before replacing it with the 44,048-byte
ListView gallery (SHA-256
`d5b941d4331c9ee5a13550eb4f43bf5d67b1524e266f5ed812d7fa0840fa1258`).
USB readback matched. The same command returned 0 after selecting row
index 1 and rejecting a press on an empty list after Clear.
Interactive launch reported `Legacy touch input unavailable; retaining prior state`.
The [adapter](../../components/exec/legacy_host_compat.c) logs this at
most once per scope. The message alone cannot establish the duration or
cause of the failed read.

## Studio live preparation during writes

2026-12-29, M5Stack Tab5, native SMP, 640 × 360 MJPEG, same SD card.
Compared [09dc06c](#studio-discard-recovery) and
[0540767](#studio-rgb565-preparation-during-sd-writes) using the
verified Studio binaries identified below. No sensor, clock, sampling,
encoder or DMA configuration changes. Verified the app partition backup
against the preceding image before each flash and verified each write.

Ran `run /sd/R26OV44.mobj` to call
`camera_stream("/sd/DCIM/R26OV44.AVI",0,limit_ms)`. Read `camera status`,
ran `vidplay /sd/DCIM/R26OV44.AVI` without an fps override and read
`camera status` again. Used 9000 ms for the first three runs and 58000 ms
for the fourth. Checked for absent paths before uploading the module
and after removing it and its temporary AVI. Only timings and counters
left the device. Used the [Studio rate check](../../tests/hardware/camera/README.md#studio-rate-check)
on each Record/CSI/Play group.

| Firmware | Frames / ms | Saved fps | AVI µs / frame | AVI bytes | CSI done / dropped | Rows ahead | Playback ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 09dc06c | 75 / 9060 | 8.278 | 115826 | 1513418 | 263 / 188 | — | 8589 |
| 0540767 | 97 / 9052 | 10.716 | 90076 | 1679752 | 265 / 168 | 2704 | 8665 |
| 09dc06c | 88 / 9023 | 9.753 | 99084 | 1865572 | 264 / 176 | — | 8637 |
| 0540767 | 582 / 58066 | 10.023 | 99190 | 13936214 | 1735 / 1153 | 28128 | 57647 |

All four runs returned stage 16 with zero CSI faults or short transfers.
Every saved frame used hardware JPEG, PPA and early reader release.
Playback returned every frame at its recorded period. Each session
finished within 18 ms of the last scheduled playback start. All four
missed 15 saved fps. Timed Stop completed in each run. Physical Stop
latency, rollover and visual quality were not tested.

| Average µs per frame | Grab | Sync | Pack | JPEG | SD I/O | LCD |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 09dc06c first | 65176 | 5677 | 54919 | 16254 | 38742 | 23878 |
| 0540767 short | 43459 | 1445 | 38726 | 14694 | 33996 | 23365 |
| 09dc06c repeat | 50382 | 3707 | 43454 | 12785 | 38740 | 25186 |
| 0540767 long | 40032 | 1915 | 37554 | 14574 | 44125 | 25273 |

Sync and pack are included in grab. LCD overlaps SD I/O. Advance
preparation averaged 28.17 and 48.41 of 360 rows per transition.
The short optimized clip averaged 17317 AVI bytes per saved frame
against 20179 and 21200 for the two baselines. The long test averaged
23945. Input and write load varied. The two previous long recordings
on 09dc06c achieved 10.137 and 9.960 saved fps. This test confirms
overlap but cannot establish a sustained speedup. Compare fixed
generated input and identical JPEG payloads before attributing gains.

During the long recording the C6 link reported a lost SDIO IRQ route
and polling fallback. This message follows a failed interrupt rearm in
[the C6 link worker](https://github.com/souzamonteiro/maia-rtos/blob/05407677decc393b792435fe9fcb3b8b470bd38b/boards/m5stack/tab5/c6_link.c#L697-L707).
Its effect on timing is unknown. No changes to that driver. The final
boot loaded the desktop and reported the camera idle. Left 0540767
installed. Counter regression command
`python3 -B tests/host/camera_studio_rates_test.py` passed all five tests.

## Studio RGB565 preparation during SD writes

2026-12-28, native Tab5 SMP, GCC 14.2.0. **HOST-TESTED scheduling,
HARDWARE-TESTED synthetic pixels.** Uses the existing [guarded CSI
reader, JPEG copy and RGB surface](#studio-recording-surface-and-cache-handoffs).
No new DMA mapping, clock, register or frame allocation.

When a detached JPEG is being written, the worker can use the time
after PPA completion to prepare the next reserved CSI reader. It checks
ownership under local IRQ exclusion and synchronizes the reader with
interrupts enabled. Only the worker releases a reserved reader. The
writer publishes a timing hint with release ordering and the worker
checks it with acquire ordering before synchronization and between
eight-row batches. The request and response semaphores still transfer
ownership. A short write or Stop drains presentation and discards the
pending work. Oversized JPEGs retain the conservative path. The next
GRAB checks the synchronized address and splits the remaining rows
between cores. The `ahead` counter excludes work discarded on Stop.
The reported sync and pack times cover work remaining after GRAB.

On macOS, `cmake --build build -j8` and
`ctest --test-dir build -j6 --output-on-failure` passed 184/184.
Host coverage includes IRQ arrivals during a held read, an invalid slot,
a failed cache handoff, a missing reader, Stop and write failures.
Built `maia_m0_image` for default SMP (1309296 bytes) and Studio PPA
(1290880 bytes). Studio candidate SHA-256
`b5836a86a9a1c34cc87c093038947803628a78994d7ca3a5ea9d7947cffdea8e`.

**Synthetic procedure.** A temporary diagnostic image with SHA-256
`d63904420ab2356d5d70029b3941300cddc4c7db09a43b2d431eb0a93c9f5cf9`
redirected `camera encode-test` to a serialized surface check on core 0
under the LCD replacement lease. For passes 0 through 45, fill the
1280 × 720 input with the low 16 bits of `i * 37 + (i >> 4) + pass * 101`
and freeze the first pass color tables. Pack the first `8 * pass` rows
in eight-row batches, then run both remaining partitions in alternating
order. Synchronize the output and compare every pixel against the even
source coordinates with the frozen tables. All 46 passes completed,
with zero mismatches across 10598400 pixels. The 1958100 µs total covers
packing only. The sensor and SD writer were inactive. Verified backups
and writes, restored the 09dc06c Studio firmware and confirmed desktop
startup and idle camera.

[Live testing on 2026-12-29](#studio-live-preparation-during-writes)
subsequently verified preparation during writes and local playback.

## Studio discard recovery

2026-12-28, native Tab5 SMP at 360 MHz, GCC 14.2.0, Studio PPA enabled.
The [previous failure](#studio-recording-surface-and-cache-handoffs)
had no register snapshot. A new 58000 ms attempt on 04edf3d stopped
at 44872 ms with 452 frames, stage 11, result -7. CSI had completed and
rearmed 1335 times, with 883 drops. The rejected IRQ reported
`status=10 raw=230264 bridge=36 depth=0 active=0 fifo=0 high=0 dt=33442`.
The item count was 135 below the normal 230399. The bridge signaled
DISCARD (bit 2) alongside configuration update (bit 5). The underlying
reason the bridge sent a partial frame remains unknown.

Sources are ESP-IDF v5.4.2
[CSI bridge raw status and clear register, lines 156–227](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L156-L227)
and the [DMA completion and rearm references](#native-csi-burst-rearm).
Studio recording clears only DISCARD and checks readback. Recovery requires
a prior full transfer, a short nonzero count, the exact bridge flags,
natural completion with an idle channel, empty FIFO and zero bridge depth.
The IRQ counts the transfer in `done`, `dropped` and `short` and rearms
the same destination without publishing it. Stop waits for a complete
transfer. Adjacent short transfers, failed clear or rearm and other
errors remain fatal. Standalone preview keeps the strict gate.

**Device procedure.** Used `run /sd/R26OV44.mobj` to invoke
`camera_stream("/sd/DCIM/R26OV44.AVI",0,58000)` and read `camera status`.
For completed clips ran `vidplay /sd/DCIM/R26OV44.AVI` and read status
again. Reset after the diagnostic failure before removing its partial
file. Checked both temporary paths before and after every run. Only
timings and counters were collected. Verified the partition backup and
write of the 1290352-byte Studio image with SHA-256
`5a86667c262db0ad3553617ebb80080ed417938261249ed50419ace0313c9162`.

| Run | Saved / ms | CSI done / rearmed / dropped | Short | AVI period µs | Played / ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 589 / 58104 | 1737 / 1736 / 1148 | 0 | 98093 | 589 / 57696 |
| 2 | 579 / 58132 | 1735 / 1734 / 1156 | 4 | 99806 | 579 / 57704 |

Both recordings and local playbacks returned stage 16 with one hardware
JPEG and PPA completion per saved or played frame. Both had zero CSI
faults. Run 2 exercised four isolated recoveries. The desktop restarted
with the camera idle. Physical Stop, rollover and visual inspection were
not tested in these timed sessions.

On macOS, `python3 -B tests/hardware/camera/studio_rates.py` on each
Record/CSI/Play group returned 1 for the unmet 15 fps target. Saved rates
were 10.137 and 9.960 fps. AVI rates were 10.194 and 10.019 fps. Playback
finished 17.316 and 16.132 ms after the last scheduled frame start.
Packing averaged 42.386 and 42.770 ms, I/O 37.014 and 38.165 ms.
`cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 184/184 including injected short frames at Stop, adjacent discards,
failed clear, mixed errors and inconsistent counter logs. Built
`maia_m0_image` for both Studio and default SMP (1309296 bytes).

## Studio recording surface and cache handoffs

2026-12-27, Tab5, native SMP 360 MHz, GCC 14.2.0, Studio PPA enabled.
See [continuous CSI configuration](#camera-studio-continuous-csi-recording),
[JPEG and DMA references](#tab5-hardware-mjpeg-recording) and Espressif
ESP-IDF v5.4.2 [JPEG descriptor setup, lines 158–279](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_encode.c#L158-L279).
No changes to clocks, sensor mode, color lookup, visible size or JPEG quality.

The camera worker and foreground each write 180 rows into a separate
640 × 368 RGB565 surface at PSRAM window offset 0x388000. The last eight
rows repeat the final visible row for JPEG. The LCD layout asserts that
all 471040 bytes fit after both guarded framebuffers and before the
wallpaper. Only Studio adds this range to the preview cache allowlist.
The worker synchronizes the packed surface once for JPEG and PPA.

Each incoming CSI reader still receives a full cache handoff. The worker
synchronizes both scan guards before JPEG DMA and the rounded scan plus
guards on completion. Invalid lengths take the full scan path. After the
foreground copies the JPEG, only the encoder state and header can remain
dirty in the reader. The worker synchronizes those ranges and releases
the reader **before** rotating the separate RGB image. An oversized JPEG
keeps the reader through the write and takes the full release path.
A failed rotation after release stops the session and quarantines the lease.

**Procedure.** Verified partition backups and firmware writes. Ran
`camera_stream("/sd/DCIM/R26OV44.AVI",0,limit_ms)` via
`run /sd/R26OV44.mobj`, then `camera status`, `vidplay /sd/DCIM/R26OV44.AVI`
and `camera status` on the same Tab5. The first three limits were 7000 ms.
The final build returns the packed RGB surface to the media layer and
keeps the CSI pointer private to the encoder. Its limits were 9000 and
58000 ms. Only counters and timings left the device.

| Build | Saved / ms | Saved fps | AVI period µs | AVI bytes | CSI done / dropped | Play ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| eb369f9 baseline | 51 / 7030 | 7.25 | 133472 | 1068450 | 206 / 155 | 6691 |
| Bounded cache ranges | 67 / 7004 | 9.57 | 100160 | 775374 | 203 / 136 | 6628 |
| Separate surface | 73 / 7052 | 10.35 | 92284 | 923522 | 205 / 132 | 6661 |
| Final short | 94 / 9055 | 10.38 | 93044 | 1145098 | 265 / 171 | 8670 |
| Final long, aborted | 437 / 40490 | — | 91888 | 5481958 | 1204 / unknown | skipped |

The four short clips completed at stage 16 with zero CSI faults. Each
played all saved frames at the original source period, using JPEG and
PPA hardware for each frame. Reader wait averaged 17011, 13407, 1247 and
686 µs respectively. Release averaged 5957, 243, 345 and 341 µs. File sizes
and storage latency varied across runs. These results cannot isolate the
effect of each change. The final short clip took 41938 µs for packing,
14537 µs for JPEG, 25690 µs for I/O and 22994 µs for presentation per
frame. Presentation overlaps storage.

**Long-run failure.** Image SHA-256
`a0c3dc6096718e3f6cb587cd3e57ea9e02173c2a8bdfc7808231df2d4ae09fb7`
returned -7 at stage 11. The IRQ path accepted 1204 completions and
rearmed 1204 times before rejecting a completion with fault 1. All 437
reported frames used hardware JPEG, PPA and early release. The previous
fault path skipped copying the drop count, so the reported zero was
unreliable. USB timed out listing the partial AVI. Reset restored the
desktop. Verified removal of both temporary files after each test.
The fault does not identify which completion check failed. The diagnostic
build preserves drops at IRQ detach and reports the rejected DMA status,
item count, bridge, depth, active state, FIFO, high status and elapsed
delta on recording faults. All completion checks remain in force.

**Validation.** On macOS, `cmake --build build -j8` and
`ctest --test-dir build -j6 --output-on-failure` passed 184/184. Coverage
includes both packing orders, RGB equivalence, scan boundaries, wrong
surface rejection, post-release failure and the DMA fault message.
`python3 -B tests/hardware/camera/studio_rates.py` on the last complete
clip returned 1 as expected, with 10.381 saved fps, 10.748 AVI fps and
playback finishing 16.908 ms after the last scheduled frame start.
Built `maia_m0_image` for default SMP (1309296 bytes) and Studio
(1290016 bytes). The diagnostic Studio image SHA-256 is
`478e2111e489221142a9006ae4adf6d2ad3abd10c25346a82cb6e238b9d3ab9c`.
After verified installation, `camera encode-test` and `camera ppa-test`
both returned zero mismatches. Desktop boot and idle camera verified.

**Separate synthetic experiment.** A temporary build ran two nine-pass
single-core RGB565 comparisons via `camera encode-test` with generated
input, without camera acquisition. Mean serial times were 42.180 and
42.697 ms, next-row L2 preload 36.079 and 35.649 ms, L1 preload 38.348
and 38.956 ms. All outputs matched. Global preload control remains outside
the product pending SMP validation. References from ESP-IDF v5.4.2,
[ROM cache declarations, lines 942–1008](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/esp32p4/include/esp32p4/rom/cache.h#L942-L1008)
and [ROM bindings, lines 217–222](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/esp32p4/ld/esp32p4.rom.ld#L217-L222).

## Studio rate check

2026-12-27, macOS host, offline analysis only. Reused the archived IRQ
line from the [eight-second preview](#camera-studio-continuous-ppa-preview)
and the Record, CSI and Play lines from the [64-frame early release
run](#camera-studio-early-csi-reader-release). These are separate
sessions. The firmware, camera and SD were untouched.

`python3 -B tests/hardware/camera/studio_rates.py studio.log` reported
29.100 displayed preview fps, 9.050 saved fps (64 frames over 7072 ms)
and 9.436 AVI fps (105978 µs per frame). Playback returned 64 frames
at the same source period in 6694 ms, 17.386 ms past the last scheduled
frame start. The command returned 1 as expected for a clip below the
15 fps recording target. This is a short baseline. Sustained recording,
frame pacing and physical Stop require separate hardware validation.

`cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 184/184. The new regression checks the rounded 66667 µs boundary,
a slow recording despite fast metadata, slow metadata despite a fast
recording, invalid timings, mismatched playback and CSI faults.

## Camera Studio early CSI reader release

2026-12-27, native Tab5 SMP 360 MHz, GCC 14.2.0. The Studio path
uses the [existing continuous CSI configuration and DMA references](#camera-studio-continuous-csi-recording)
and [parallel RGB565 sampler](#camera-studio-parallel-rgb565-packing).
No changes to clocks, hardware registers, DMA targets or JPEG quality.

After encoding, the foreground copies the complete JPEG into the first
230400-byte console overlay reservation in PSRAM. The camera service lock
excludes console save/restore during Studio recording. This CPU-only
reservation already fits between the wallpaper and CSI staging areas
under the assertions in `boards/m5stack/tab5/flash_product.ld`. Larger
JPEGs retain the original reader until SD completion. The foreground
submits the display only after the copy and cannot request another frame
until the write and presentation have both completed.

For a copied JPEG the camera worker drains PPA, synchronizes the reader
and clears busy under local IRQ exclusion. With IRQs enabled it acknowledges
presentation and waits for GRAB or END. CSI may reserve the next completed
frame in the meantime. Further completions reuse only the unreserved slot.
Stop discards a queued reader without appending it. A failed cache handoff
retains the reader and suppresses the early acknowledgement.

`camera status` reports the number of these handoffs as `early`. This
counts eligible releases, regardless of when the SD write actually finished.
The JPEG time includes the copy. Release cost may now overlap I/O. For
these frames the reported wait begins at the next grab request, so adding
release time to wait, sync and pack can double-count part of a frame.

**Live timing.** With owner approval, ran the same temporary module with
`camera_stream("/sd/DCIM/R26OV44.AVI",0,7000)` on the new build first,
then on the previous installed image. Read `camera status`, ran
`vidplay /sd/DCIM/R26OV44.AVI` and read status again. Checked that both
temporary paths were absent before each run and after cleanup. No images
were transferred. Each operation returned stage 16, with one hardware
JPEG and PPA completion per frame. Both recordings reported zero CSI faults.

| Metric | Previous 5ce1a95 | Early release |
| --- | ---: | ---: |
| Recorded frames / ms | 51 / 7054 | 64 / 7072 |
| AVI bytes | 1194804 | 801392 |
| AVI period µs | 132899 | 105978 |
| AVI fps | 7.52 | 9.44 |
| CSI done / rearmed / dropped | 205 / 204 / 154 | 206 / 205 / 142 |
| Early handoffs | 0 | 64 |
| Grab µs | 76153 | 59301 |
| Wait / sync / pack / release µs | 23844 / 3770 / 39502 / 3786 | 12019 / 3819 / 39221 / 3701 |
| JPEG / I/O / LCD µs | 17732 / 43763 / 21641 | 18011 / 30036 / 21299 |
| Played frames / ms | 51 / 6662 | 64 / 6694 |
| Playback JPEG / I/O / LCD / wait µs | 4404 / 36561 / 17308 / 89371 | 4141 / 19712 / 17298 / 80413 |

Stage times are per saved frame. The new run averaged 9.05 saved frames
per second over the measured recording interval. Its AVI used about
12.5 kB per frame including overhead versus 23.4 kB previously. The
difference in storage load prevents attributing the observed 25.4%
cadence increase entirely to earlier release. A repeatable fixed scene
or identical generated frames would improve the comparison. Physical
Stop, long segment rollover and oversized live JPEGs remain untested.

**Validation.** Built `maia_m0_image` with the default SMP and Studio
configurations. Verified backups and writes, then restored the new
1289552-byte Studio image with SHA-256
`ded6a869912fb9e1ab59f810b86e18244ab9a542aa36b6713cb3a28dac94ac6c`.
Desktop started, `camera encode-test` and `camera ppa-test` reported
zero mismatches, and the CLI reported camera idle. On macOS,
`cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 183/183. Tests cover the exact size boundary and one byte over,
overwriting the original scan, delayed writes, Stop with a pending frame,
cache failure, oversized fallback and DMA failure.

## Camera Studio parallel RGB565 packing

2026-12-27, native Tab5 SMP 360 MHz, GCC 14.2.0. Reused the
[continuous CSI recording procedure and DMA references](#camera-studio-continuous-csi-recording).
No register, pixel format, sampling, codec or DMA layout changes.
The earlier [PPA measurements](#continuous-csi-with-ppa-presentation)
include rotation and use a different color path. This experiment keeps
the existing RGB565 samples and first-frame white balance.

The core 0 camera task computes the gains once and posts the reader to
the foreground. Both tasks pack in place. Source row 2y occupies the
same bytes as packed rows 4y and 4y+1. Assigning both of those rows to
the task handling y prevents either task from overwriting the other's
input. Each task advances in ascending order. Leading base-four digits
0 and 1 select 190 foreground rows and digits 2 and 3 select 170 worker
rows. The PACKED request and response join both tasks before JPEG.
The PPA still handles display rotation while the foreground writes the AVI.

With owner permission, ran one 7000 ms native `camera_stream` clip on
each build and collected `camera status` before and after local `vidplay`
without a rate override. Both reached stage 16 with zero CSI faults,
51 JPEG and 51 PPA completions on each pass. Both AVIs and temporary
modules were absent before upload and after removal. No images were
transferred. The desktop restarted and the CLI reported an idle camera.

| Metric | fa4a6e8 | Parallel |
| --- | ---: | ---: |
| CSI done / rearmed / dropped | 207 / 206 / 156 | 205 / 204 / 154 |
| Recorded frames / ms | 51 / 7104 | 51 / 7046 |
| AVI period µs | 133681 | 132909 |
| AVI fps | 7.48 | 7.52 |
| Grab µs | 79663 | 76742 |
| Reader wait µs | 13226 | 24701 |
| Input sync µs | 3649 | 3877 |
| Pack including join µs | 53531 | 39168 |
| Release µs | 3834 | 3721 |
| JPEG / I/O / LCD µs | 15725 / 43297 / 26500 | 17957 / 42843 / 21723 |
| Played frames / ms | 51 / 6700 | 51 / 6661 |
| Playback JPEG / I/O / LCD / wait µs | 4553 / 36137 / 17446 / 90358 | 4390 / 35995 / 17374 / 90009 |

Stage times are per saved frame. Pack time fell 26.8% while the next
reader wait grew by 11.5 ms. Both sessions averaged roughly four sensor
periods per saved frame. Two short recordings with different file sizes
cannot establish an end-to-end fps gain. Investigate releasing the reader
earlier by decoupling SD writes from JPEG scan storage. Preserve the
PPA drain and test writer backpressure before enabling earlier reuse.

Built `maia_m0_image` in the default and Studio configurations. After a
verified app backup, installed the 1,289,264-byte Studio image, SHA-256
`2b813c2edf6c3b76dbee48ab7b36ef07c4a71a0cd86571bb5e4ac26ea97cee85`.
On macOS, `cmake --build build -j8` and
`ctest --test-dir build -j6 --output-on-failure` passed 183/183. The
tests verify row dependencies, compare all 230400 pixels in both task
orders, check the untouched tail and reject missing gains or an early
encode. Long recordings, visual quality and physical Stop remain untested
on this build.

## Camera Studio acquisition timing

2026-12-27, Tab5 native SMP 360 MHz, GCC 14.2.0. Same build and
[CSI and DMA references](#camera-studio-continuous-csi-recording) as
the continuous recording test. No changes to device registers, interrupts,
DMA ownership or cache policy. The Studio image built with
`cmake --build /private/tmp/maia-studio26 --target maia_m0_image -j8`
is 1,289,056 bytes, SHA-256
`9722362a6d66a6aef400ad3c93d1f11655d2aa5fab6cc41a35eee4f727851f09`.
The default SMP build passed image validation at 1,309,296 bytes.

Read `camera status` after stopping a Studio recording and before playback.
The new `grab_us` line gives worker wall time in µs divided by the number
of saved frames. On successful recordings, the fields partition most of
the foreground `grab` time. Startup, semaphore handoffs and scheduling
outside the measured sections account for the remainder.

- `wait` runs from releasing the previous reader to starting the next
  reader sync. This includes worker scheduling and excludes sensor startup.
- `sync` includes the incoming reader cache pass and both guard checks.
- `pack` includes first-frame white balance and in-place 640 × 360 sampling.
- `release` covers the outgoing cache pass for each subsequent grab.
  The final Stop handoff is excluded.

Host validation on macOS passed 183/183 with `cmake --build build -j8`
and `ctest --test-dir build -j6 --output-on-failure`. Tests cover low
clock word wrap, slow readers, final Stop, failed DMA, shell output
capacity and suppression of recording timing during playback.

**Synthetic Tab5 test.** Backed up and verified each app partition.
A temporary build redirected `camera encode-test` to the core 0 worker
with a replacement LCD lease and no camera traffic. For each of ten
passes, fill the inactive surface with RGB565 words
`(uint16_t)(i * 37U + (i >> 4))`, clean the guarded range, then time
a second full range sync, first-pass gray-world setup, packing and the
outgoing sync separately. Alternate the existing sampler with a version
reading two even pixels before copying their two output words together.
Recompute each expected pixel from the input index and gains after the
outgoing sync. Abort the lease without publishing. Run the command twice.

| Run | Input sync µs | First AWB µs | Current pack µs | Paired pack µs | Release µs | Mismatches |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 3909 | 16895 | 41591 | 42233 | 4670 | 0 |
| 2 | 3497 | 15715 | 41581 | 42603 | 4776 | 0 |

Each packing mean covers five passes. Each cache mean covers ten.
The paired variant was slower in both runs and was discarded. No live
CSI, SD writes or JPEG operations ran during these synthetic timings.
They cannot establish a live frame rate or isolate live sensor wait.
Restored the verified Studio image, observed desktop startup and ran
`camera encode-test` and `camera ppa-test` with zero mismatches.

See [live phase measurements](#camera-studio-parallel-rgb565-packing).

## Camera Studio continuous CSI recording

2026-12-27, Tab5, native SMP 360 MHz, GCC 14.2.0. Built the
[Studio configuration](#camera-studio-continuous-ppa-preview) with
`MAIA_CAMERA_STUDIO_PPA=ON` and `cmake --build /private/tmp/maia-studio26 --target maia_m0_image -j8`.
The installed image is 1,288,864 bytes, SHA-256
`f780847dddacef75fd1ae8bb4bb88ef799254daea03dc412527acd206897c4da`.
Backed up and checked each previous app partition before writing and
verifying the replacement at 0x10000. The default SMP build also passed
image validation at 1,309,296 bytes. It retains single-frame acquisition,
as does timed shell recording.

Studio keeps CSI armed while core 0 packs the completed reader in place
and balances its colors using first-frame gains. JPEG uses the unused
tail of that reader. The foreground can write the scan while PPA rotates
the packed view. Only the next grab or end request releases the reader.
While busy, the ISR rearms the other target and counts skipped frames.
Stop parks CSI at a validated completion and discards any final unrequested
reader. A failed hardware operation quarantines the lease. The IRQ clock
has a one-hour safety limit per segment in addition to the existing AVI
limits. No new register sequence or foreign runtime was added. See
ESP-IDF v5.4.2, Apache-2.0, revision f5c3654,
[CH2 signaling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3431-L3449),
[encoder setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_encode.c#L158-L279)
and [JPEG layout and DMA evidence](#tab5-hardware-mjpeg-recording).

With owner permission, ran a temporary native module calling
`camera_stream("/sd/DCIM/R26OV44.AVI", 0, limit_ms)`, followed by
`camera status`, `vidplay /sd/DCIM/R26OV44.AVI` and `camera status`.
Verified absence of the paths before each run and after removal of both
the module and clip. No images were transferred. All runs reached stage
16 with one hardware JPEG and PPA operation per frame in both directions.

| Cache checks | Limit ms | Recorded frames / ms | AVI µs/frame | AVI fps | Played frames / ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full mapping per operation | 4000 | 19 / 4075 | 200729 | 4.98 | 19 / 3630 |
| Touched pages within lease | 4000 | 27 / 4055 | 140382 | 7.12 | 27 / 3667 |
| Same with CSI counters | 7000 | 51 / 7062 | 132995 | 7.52 | 51 / 6667 |

The last clip had 205 CSI completions in 6853794 µs, 204 rearms, 154
drops including shutdown and zero IRQ faults. Recording averaged 85255 µs
for acquisition and packing, 15620 µs JPEG, 36989 µs I/O and 26424 µs
display. Playback averaged 4260 µs JPEG, 30650 µs I/O, 17332 µs display
and 95477 µs waiting. Display and I/O can overlap. The AVI rate excludes
startup and finalization. The 51 frames over 7062 ms give 7.22 fps overall
during the measured media interval. Scenes and SD times vary across runs.
The desktop loaded after reset and the CLI reported the camera idle.

On macOS, `cmake --build build -j8` and
`ctest --test-dir build -j6 --output-on-failure` passed 183/183 including
in-place pixel comparison, delayed reader release, shutdown, DMA failure,
invalid surface pairs and write errors. Physical Stop and long segment
rollover on this build remain untested. To check them, record in Studio,
tap Stop, play the resulting file, then repeat through a segment boundary
and check both segments and the next preview.

## Camera Studio recording and SD write overlap

2026-12-26, Tab5, SMP 360 MHz. The owner reported a good live preview
and slower recording and playback with 77c0f80. Reading only `camera status`
after playback showed 14 frames, 3683 ms, a source interval of 281953 µs
(3.55 fps) and 14 uses each of hardware JPEG and PPA. Mean times were
4726 µs decoding, 27733 µs reading, 17586 µs displaying and 228873 µs
waiting per frame. Playback schedules the first frame immediately and
uses the AVI period for subsequent deadlines. The observed cadence is
consistent with the source interval. The previous recording counters had
already been replaced by playback counters.

The foreground now submits the RGB565 view after [hardware JPEG
completion](#tab5-hardware-mjpeg-recording) and before writing the AVI
chunk. The worker can present the source while the foreground consumes
the separate JPEG bytes. The two DMA2D engines remain serialized. Drain
every submitted display, including on write errors, before returning the
frame. A display failure still permits finalizing the current JPEG.
Software encoding keeps its original presentation order. LCD and I/O
times can overlap and must not be added to estimate frame duration.

**Synthetic Tab5 run.** Repeated the generated bars and checkerboard
procedure from the JPEG test with a temporary build based on the Studio
configuration. The worker substituted generated input for GRAB_BALANCED.
The temporary console route called `host_camera_stream(path,0,1500)`.
Six frames completed in 1485 ms. Mean times in µs were 173581 generating
and packing, 7147 encoding, 66489 writing and 17615 displaying. Playback
completed all six frames at the recorded 244398 µs interval in 1238 ms.
Both runs reported six PPA and six JPEG completions. Removed the temporary
AVI. The earlier 1655 ms synthetic run also had slower input generation,
so the difference cannot be attributed solely to overlap.

**Live Tab5 timing.** With owner permission a temporary native module
called `camera_stream(path, 0, 4000)` on the installed integrated build.
Read `camera status` after capture and after `vidplay` without an fps
override. Recording wrote 19 frames in 4053 ms (4.69 fps overall).
The measured AVI interval was 205387 µs (4.87 fps). Mean acquisition
and packing took 179591 µs, JPEG 7185 µs, SD I/O 25969 µs and display
17680 µs. Playback completed 19 frames in 3714 ms with 4140 µs decode,
20509 µs I/O, 17437 µs display and 169978 µs wait per frame. Both
operations used hardware JPEG and PPA 19 times and returned stage 16.
The 3.55 fps observation came from a different clip and cannot serve as
a controlled comparison. Single-frame acquisition is the largest cost.
No images left the board. Verified both temporary paths were absent
before the run and again after removing the clip and module.

Backed up each previous partition and installed the verified Studio build
(SHA-256 `c3cfe743e1f53b1c51806e318f555736af83f14bedf0a595e6d969908bf62255`).
Desktop loaded. `camera encode-test`, `camera jpeg-test` and
`camera ppa-test` passed with zero mismatches. On macOS,
`cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 183/183. The media test checks hardware overlap, software fallback,
write failure with a borrowed frame, rejected submission and failed drain.
Rebuilding the media test with `-DMAIA_TEST_FULL_AVI -O2` passed 4096
frames (17686760 bytes). For a live comparison, collect `camera status`
right after stopping recording and again after playing the same clip.

## Camera Studio continuous PPA preview

2026-12-26, Tab5, ESP32-P4 SMP at 360 MHz, native GCC 14.2.0. Add
`-DMAIA_CAMERA_STUDIO_PPA=ON` to the high SRAM product configuration
and build `maia_m0_image`. This selects the [three-row DMA2D setup](#ppa-preview-row-spacing)
and existing [CSI interrupt and cache handoff](#continuous-csi-with-ppa-presentation).
No register sequence changed. The shell publishes the existing
[Camera Studio ABI 1.5 callback](#camera-studio-stop-controls).
The app binary requires no update. The build includes the instrumented
preview and size-optimized shell. Low SRAM has 32 bytes left. High SRAM
reaches its limit. The default build remains byte-identical to the backup.

The foreground waits up to ten ticks at a time for the worker response.
On a new touch, Escape, Space or deadline it publishes Stop with release
ordering and waits for the worker to drain. Between PPA operations the
worker observes Stop with acquire ordering and shortens the deadline to
one microsecond past the last completion under local IRQ exclusion. The
next validated completion ends rearming. The worker parks the sensor,
finishes any pending reader and returns the LCD lease before replying.
A lost response keeps the service busy. A zero user deadline renews the
session after each 60-second interval, which may produce a brief pause.
The snapshot and recording paths remain single-frame. Recording clears
the burst state before taking the JPEG staging area.

**Tab5 timing.** Backed up the app partition and verified the 1,286,864-byte
firmware write. Installed SHA-256
`21883e9acf9d65d0344766ee99e0fb0b5b7f55aa2b6e974f88ef6ce00987c5c9`.
Desktop loaded. Run `camera init` and then `camera view S` and
`camera status` on the same boot. These commands exercise the Studio
preview loop with deadline Stop. All three ended at stage 16 with fault
0, depth 0 and one fewer IRQ and rearm than validated completions.

| S | Captures | LCD writes | Drops | Total ms | Draw µs | Sleep µs |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 27 | 27 | 0 | 1103 | 790098 | 788711 |
| 4 | 117 | 115 | 2 | 4107 | 3365816 | 3360611 |
| 8 | 237 | 236 | 1 | 8110 | 6920171 | 6909430 |

The longest test delivered 29.10 completed writes/s including setup and
drain. Subsequent `camera encode-test`, `camera jpeg-test` and
`camera ppa-test` returned zero with zero mismatches on generated pixels.
No images were saved or transferred.

**Host.** On macOS, `cmake --build build -j8` and
`ctest --test-dir build --output-on-failure -j6` passed 183/183.
Tests cover the foreground callback, deadline, cumulative taps, keyboard,
session renewal, recording reset, playback dispatch, lost response,
early Stop, Stop during capture and a missing completion.

**Physical checks pending.** Open Camera Studio, select Preview and tap
Stop twice in separate sessions. Check color, fine detail, orientation,
controls and desktop recovery. Cross the one-minute boundary in a longer
session. With a suitable scene, record a new short clip, stop and replay
it, then reopen Preview. The PPA preview samples 240 source rows and
bypasses software white balance. Recording retains its usual correction.

## PPA preview row spacing

2026-12-26, Tab5, 360 MHz SMP, GCC 14.2.0. The reviewed sources do not
establish a pre-DMA image scaler. ESP-IDF v5.4.2 revision f5c3654 uses
[ISP input dimensions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_isp/src/isp_core.c#L137-L155)
and [CSI bridge frame dimensions and checks](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L103-L143).
The [SC202CS mode tables](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/private_include/sc202cs_settings.h#L19-L277)
in esp_cam_sensor 0.7.1 list RAW8 at 1280 × 720 and 1600 × 1200.
Keep the sensor, ISP, bridge and CSI transfer size unchanged.

Follow [continuous PPA setup and descriptor references](#continuous-csi-with-ppa-presentation).
Add `-DMAIA_CAMERA_PPA_ROW_STEP=N` at configure time. For N = 2, 3 or 4
the TX block has 1280 columns, 720/N rows and pitch 1280N pixels.
SRM scales X by 0.5 and Y by N/2 before rotation. The last source row
is 720−N. This keeps the output at 640 × 360 and avoids the short DMA tail.
During the exclusive lease the CPU reads only the two 128-byte guard
lines for each reader. Both payloads remain DMA-owned between full cache
handoffs at setup and drain. A CPU pixel reader would require a new
cache handoff. The CPU preview retains the original full synchronization.

Back up and verify the app before each flash. Run `camera init`, then
`camera view S` followed by `camera status` for each duration. All five
runs returned stage 16, fault 0, depth 0 and one fewer IRQ than transfers.
Only timings and counts were collected. No images were stored or transferred.

| Step | S | Captures | LCD writes | Drops | Total ms | Sync µs | Draw µs | Mean draw ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 | 5 | 150 | 75 | 75 | 5210 | 16746 | 3064715 | 40.86 |
| 3 | 2 | 60 | 57 | 3 | 2203 | 12247 | 1670923 | 29.31 |
| 3 | 5 | 150 | 147 | 3 | 5207 | 31667 | 4337706 | 29.51 |
| 3 | 9 | 270 | 267 | 3 | 9210 | 57623 | 7895893 | 29.57 |
| 4 | 5 | 150 | 148 | 2 | 5193 | 31645 | 3341581 | 22.58 |

With step 2, guard-only synchronization reduced mean sync time from
3.77 to 0.22 ms in the five-second comparison. Draw time still exceeded
the capture interval. Step 3 produced 28.99 completed writes/s including
setup and shutdown in the longest test. Step 4 samples 180 rows versus
240 for step 3. Prefer step 3 for visual assessment. The default diagnostic
step remains 2. Panel scanout, aliasing, color without CPU white balance,
interactive Stop and JPEG coexistence remain unverified.

On macOS, `cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 182/182, including both guard failure paths and all three descriptor
layouts. CMake rejected step 1. The normal build matched the backup
byte for byte. After verified restoration the desktop loaded, the camera
was idle and media clock, reset and force masks were zero.

## Continuous CSI with PPA presentation

2026-12-26, Tab5, native SMP, 360 MHz. Follow the
[timed CSI procedure](#timed-continuous-csi-preview) with the additional
`-DMAIA_CAMERA_PPA_OVERLAP=ON`. The owner reported good visual results
on the previous CPU run. Color and orientation with PPA remain unverified.
Only counters and timings were collected. No images were saved or transferred.

The camera worker pins the LCD front and hands its output rows to DMA2D
once per lease. The back and staging alternate as guarded CSI destinations.
The worker retains the reader across one-tick sleeps until DMA2D parks
and the RX descriptor confirms 360 × 640. An uncertain transfer keeps
the lease until reset. Stop launching work within 70 ms of the deadline
to let the worker park CSI promptly. Finish the last reader after shutdown.

The TX block is 1280 × 360 with a 2560-pixel pitch, covering even rows
0 through 718. This excludes the uncertain final CSI item. SRM scales X
by 8/16, keeps Y at unity and rotates 90 degrees counterclockwise.
See ESP-IDF v5.4.2 revision f5c3654, Apache-2.0,
[block and picture dimensions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_ppa/src/ppa_srm.c#L48-L85),
[scale fields](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/ppa_reg.h#L681-L714),
[fraction units](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ppa_ll.h#L84-L110)
and [DMA2D ownership and completion](#tab5-ppa-playback-rotation).

Scaling both axes hit the 50 ms timeout and fault 7 after two completions.
With a longer timeout the first two-second session accumulated 1,578,351 µs
of drawing, 19 concurrent renders and failed at stage 11 before bridge
restoration completed. The next command timed out. Double pitch and a
150 ms shutdown margin passed 2/5/9 seconds with 28/73/133 renders.
The final one-tick wait variant with a 70 ms budget reached stage 16,
fault 0 and depth 0 on all three runs.

| Requested s | Transfers | IRQs | Renders | Drops | Total ms | Draw µs | Within delay calls µs |
|---|---:|---:|---:|---:|---:|---:|---:|
| 2 | 60 | 59 | 30 | 30 | 2216 | 1223785 | 1221898 |
| 5 | 150 | 149 | 75 | 75 | 5222 | 3059246 | 3054692 |
| 9 | 270 | 269 | 135 | 135 | 9225 | 5520855 | 5511966 |

The longest run averaged 40.90 ms per PPA draw, exceeding the 33.33 ms
capture interval. Reader protection still drops every other frame.
Time inside delay calls includes scheduling and IRQs. It does not measure
total CPU utilization. Display writes averaged 14.63/s including setup
and drain, close to the CPU baseline of 14.61/s. This path bypasses
software white balance and excludes JPEG recording. Interactive Stop,
visual validation and production integration remain open.

On macOS, `cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 180/180 including bad addresses, stalled DMA and reader retention.
The tested diagnostic SHA-256 was
`39afeb61b26c4d8311045de62dace035a16b45516bcbab05cfa4e4d16d0ba237`.
After isolating the normal rotation entry point only the embedded ELF
hash and trailing checksum and digest changed in the diagnostic image.
The default product reproduced the previous binary byte for byte.
Verified the app partition before each flash and restored the production
image. Desktop loaded, camera idle, clock/reset/force masks zero.

## Timed continuous CSI preview

2026-12-26, Tab5, native SMP 360 MHz, high SRAM, GCC 14.2.0. Build
`maia_m0_image` with the product flags and all four camera options
`MAIA_CAMERA_PREVIEW_EXTENT`, `MAIA_CAMERA_BURST_TEST`,
`MAIA_CAMERA_IRQ_TEST` and `MAIA_CAMERA_OVERLAP_TEST` enabled.
The diagnostic uses high SRAM for CPU reports, places aligned PPA descriptors
before the camera stack and builds the shell with `-Os`. Image size was
1,285,552 bytes. Low SRAM had 32 bytes left and high SRAM reached its limit.
The register sequence follows ESP-IDF v5.4.2 revision f5c3654
[CH2 signaling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3431-L3449)
and the [native rearm evidence](#native-csi-burst-rearm).

After a verified backup and flash, run `camera init` once, then
`camera view N` and `camera status` for each row on the same boot.
Each request held CSI open until the first valid completion at or past
the deadline. The worker polled the first completion. Each subsequent
completion used one interrupt. All rows reached stage 16 with fault 0,
raw 230399, bridge 32, depth 0 and both buffer guards intact.

| N | CSI µs | Transfers | IRQs and rearms each | Rendered | Dropped | Total ms | Rendered/s |
|---|---:|---:|---:|---:|---:|---:|---:|
| 2 | 2020322 | 60 | 59 | 29 | 31 | 2206 | 13.15 |
| 5 | 5020405 | 150 | 149 | 75 | 75 | 5237 | 14.32 |
| 9 | 9020503 | 270 | 269 | 135 | 135 | 9240 | 14.61 |

The worker finished 133 renders during the longest capture and drained
the rest on exit. CPU drawing took 7,323,995 µs. A busy reader causes an
intentional drop. Render counts measure completed LCD writes. Panel scans
and visual quality were not measured. No images were stored or transferred.
The staging area serves as a second CSI target, so this test excludes JPEG
recording and PPA presentation. Interactive Stop remains untested here.

On macOS, `cmake --build build -j8` and `ctest --test-dir build -j6 --output-on-failure`
passed 179/179 including deadline, missing IRQ and detach failure cases.
The normal build reproduced the installed 1,308,880-byte image exactly
(SHA-256 `9d0764bbc8ffa0672eac29bbc9effaf6952fbbc23b3505ea89e876d1c356d975`).
Restored it with flash verification. Desktop loaded and camera reported idle.

## Tab5 hardware MJPEG recording

**2026-12-26.** The Tab5 SMP camera worker encodes pre-balanced 640 × 360
RGB565 frames as baseline 4:2:0 at quality 80. The preview sampler fixes
white balance on frame one. The worker duplicates row 359 through row
367 for 16 × 16 MCUs and keeps height 360 in the 607-byte JFIF prefix.
DMA2D reads the first padded slot and writes an aligned scan between
128-byte guards. Scan capacity is 793728 bytes (1843200 minus 1049344
minus 128). The encoder state at offset 0x80000 is outside both ranges.
After checking DMA ownership, both length fields, guards and EOI, the
worker prepends the header. The AVI writer knows the chunk length before
writing and transfers up to 16 KiB at a time. A pre-submission decline
uses software on the same balanced pixels. A codec failure before writing
the next chunk allows earlier complete frames to be indexed. Storage
errors follow the existing write failure path. Photos still use software.

**Reference sections.** ESP-IDF v5.4.2, Apache-2.0, revision f5c3654.
The native code reuses the [playback DMA2D contract](#tab5-hardware-mjpeg-playback).
No IDF runtime, allocator or FreeRTOS service is linked.

- [Picture and descriptor setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_encode.c#L158-L279)
  and [length, reordering, start order and sampling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_encode.c#L353-L536).
  [Tile table](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_param.c#L54-L61) selects width 48
  for RGB565 and 4:2:0. The TX macroblock is 16 × 16 per
  [DMA2D LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dma2d_ll.h#L852-L873).
- [Quantization FIFO setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/jpeg_hal.c#L99-L110),
  [sampling and tail controls](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/jpeg_ll.h#L474-L576),
  [pixel format](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/jpeg_ll.h#L635-L656),
  [JPEG CONFIG and INT_RAW](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/jpeg_reg.h),
  [descriptor layout](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/include/hal/dma2d_types.h#L20-L57)
  and [DMA2D OUT_REORDER_EN and OUT_TOTAL_EOF](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dma2d_reg.h).

The initial probe without TX suc_eof returned raw 0x20800, including
EN_FRAME_EOF_LACK. It aborted and released the clocks. Marking the sole
TX descriptor as final produced TX=0xb, RX=3, raw=0x1a01. The encoder
requires JPEG done, TX total EOF, RX EOF and both parked channels ready
for reset. A failed drain retains staging until hardware reset.

**Synthetic SD tests.** The temporary test builds substituted generated
1280 × 720 input for the sensor before the normal packing step. Even
coordinates carried five equal RGB bars (red, green, blue, white, black)
above a black/white checkerboard with three-pixel squares at packed row
288 and below. The sensor stayed idle. No personal media was used.

- A timed two-frame AVI (69504 bytes) played on Tab5. On macOS
  `ffprobe` reported MJPEG 640 × 360 yuvj420p and 1.007998 seconds.
  `ffmpeg -v error -xerror -i E26SYN.AVI -pix_fmt rgb24 -f rawvideo -`
  decoded both frames. Both JPEGs had 34612 bytes, correct SOI and EOI,
  bar centers within nine levels of each 8-bit reference channel and
  all 640 green samples in row 359 within 31 levels of the checkerboard.
- After enabling sequential chunk writes, a diagnostic invoked the
  Camera Studio stream path with a 1500 ms deadline. Six frames completed
  in 1655 ms, with `hwjpeg=6 ppa=6`. Mean times in µs were 185458 for
  generated input and packing, 6734 for encoding, 65876 for I/O and
  17440 for display. This is not a live capture benchmark. Playback
  requested at 30 fps used both engines for all six frames in 370 ms.

**Production verification.** App partition backups preceded each flash.
Installed SHA-256 `9d0764bbc8ffa0672eac29bbc9effaf6952fbbc23b3505ea89e876d1c356d975`.
The 1308880-byte image leaves 1840 bytes in the 0x140000-byte partition.
After the first flash boot, two USB `mem` attempts timed out. The saved
boot log reached desktop execution and C6 link initialization. Another
USB reset restored the prompt. See [UQ-034](OPEN_QUESTIONS.md#uq-034).

Repeat `camera encode-test`, `camera jpeg-test`, `camera ppa-test` five
times. All 15 probes returned zero mismatches. The encode test round
trips five bars through both hardware codecs. Encoding including buffer
setup took 7127–8921 µs, including 4317–6974 µs in DMA. Clock, reset and
force masks returned to zero. The six- and two-frame clips then played
at file timing in 1375 and 521 ms with every frame accelerated. Free
memory held at 159820 bytes. No test input substitution remains installed.

On macOS `cmake --build build -j8` and
`ctest --test-dir build --output-on-failure -j6` passed 179/179 including
header equivalence, split length and overflow checks, codec refusal,
stop, playback and recovery of the two complete frames on failure of
frame three. Live validation is pending. With a suitable scene record
through Camera Studio, stop by touch, check `camera status` before
playback, and verify recorded colors, timing and return to the desktop.

## Tab5 hardware MJPEG playback

**2026-12-26.** Camera Studio and console playback now share a native
SMP decoder for MaiaRTOS 640 × 360 baseline 4:2:0 frames. The worker
checks marker layout, canonical Huffman tables, nonzero quantizers and
scan stuffing. Entropy decoding remains the codec's responsibility.
SD reads can overlap presentation. Drain the previous display request
before using DMA2D for JPEG. Only the existing two 640 × 368 slots
and separate compressed input are eligible. Single-slot playback and
unsupported profiles use software. A negative decoder result stops
playback. An undrained channel quarantines staging until reset.

**Failure and correction.** The initial build hung during console
playback. Temporary tracing showed descriptor readback failure on
frame two in one run and a channel abort followed by a stopped LCD
service in another. EOF and idle control state could coincide with RX
reset unavailable. Both JPEG and PPA now require TX and RX descriptor
parking and reset availability as well as the previous completion checks
before clock release. This retains the bounded abort path. See the
[decoder references](#tab5-native-jpeg-decode-probe), ESP-IDF v5.4.2
[DMA2D channel 0 fields](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dma2d_reg.h)
OUTLINK_PARK, INLINK_PARK, OUT_RESET_AVAIL and IN_RESET_AVAIL, and
[RX](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dma2d_ll.h#L400-L414) and
[TX](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dma2d_ll.h#L925-L937) idle helpers.

**Reproduction.** On macOS build with CMake and run
`build/camera_media_test still.jpg J23BAR.AVI J26MIX.AVI` in an empty
output directory using an absolute executable path. Stage only the two
generated clips on SD at unused paths. Run `vidplay /sd/J23BAR.AVI 30`
and then `camera status`. The counters report frames decoded by JPEG
and presented by PPA. Omit 30 to preserve file timing. The production
image uses SMP at 360 MHz and the high SRAM product linker. The app
partition was backed up and the verified installed SHA-256 is
`b11b66b6031fd472ff4596ead30d857bc9df3b860e39b2604136dbeee1e1ae08`.
Both hardware probes returned zero mismatches after boot.

| Same seven-frame AVI, 30 fps request | Runs | JPEG µs/frame | LCD µs/frame | Total ms |
| --- | ---: | ---: | ---: | ---: |
| Software JPEG + PPA | 1 | 73161 | 20734 | 589 |
| Hardware JPEG + PPA | 20 | 4092 | 17326 | 216.8 |

All 140 frames in the fast series used both engines. Two additional
file-paced runs took 4816 ms each for six 800 ms intervals and the
final frame. Both reported `ppa=7 hwjpeg=7`. Free memory before and
after the series was 159820 bytes. These are synthetic timings including
pacing. They do not establish sustained rates on camera footage.

Run `vidplay /sd/J26MIX.AVI 30` then `camera status`. The 56970-byte
first JPEG exercises the high length bits and multiple SD reads. An
APP1 marker in the middle frame forces software before returning to
hardware for the last frame. Four runs took 221–225 ms each. Every
run reported `ppa=3 hwjpeg=2`. Both test clips were generated locally
and verified byte for byte on SD.

The 179 host tests passed via `ctest --test-dir build --output-on-failure -j6`.
Coverage includes delayed RX readiness, quantizer order, invalid tables,
a declined decode and failure without submitting the stale output.
Visual checks on actual footage, interactive Stop on the new build,
and hardware JPEG encoding remain open.

## Tab5 native JPEG decode probe

**2026-12-23.** Run `camera jpeg-test` on the 360 MHz native SMP build.
The camera worker generates five RGB565 bars in staging and encodes
640 × 360 baseline 4:2:0 with MaiaRTOS at quality 90. No file or sensor
is involved. The diagnostic accepts only the local fixed header layout.
It uses the encoder's natural-order quantization tables. The guarded
64 KiB input and 640 × 368 output do not overlap the encoder state.
Check all 235520 words including the replicated edge rows against the
source bars with one level of tolerance per channel.

**References.** ESP-IDF v5.4.2, Apache-2.0, revision f5c3654. The native
worker reuses the [DMA2D lease and abort path](#tab5-ppa-playback-rotation).
The DSI guard permits the exact JPEG plus DMA2D clock delta only during
its lease. No foreign runtime or interrupt service is linked.

- [JPEG base](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h),
  [gate, reset and FIFO programming](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/jpeg_ll.h#L85-L378),
  [JPEG register fields](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/jpeg_reg.h)
  CONFIG, DQT_INFO, PIC_SIZE, DECODE_CONF, C0–C2, DHT and INT_RAW.
- [Marker processing](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_parse_marker.c#L60-L187)
  rounds dimensions to MCU boundaries and includes SOS in DMA input.
  [Huffman minimum codes](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/jpeg_hal.c#L25-L85) are left-aligned.
  [Descriptor and engine setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_decode.c#L359-L638)
  uses single 1D TX and multi-block 2D RX with
  [48 × 16 tiles](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_param.c#L42-L47).
- [JPEG triggers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/dma2d_channel.h),
  [conversion and reorder](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dma2d_ll.h#L311-L635),
  [BT.601 coefficients](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/include/hal/dma2d_types.h),
  [reset values](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dma2d_struct.h#L1686-L1712)
  and [DMA2D registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dma2d_reg.h)
  OUT_DONE, IN_SUC_EOF, STATE, IN_COLOR_CONVERT and IN_SCRAMBLE.

**Device results.** The first two attempts reported JPEG raw 0x240020
and 0x40800. Both drained on abort and restored clock masks. Correcting
DQT identifiers and Huffman alignment yielded TX=1 RX=3 JPEG=0x801.
Multi-block RX wrote 0x600c0010 (tile size) in word zero. Word one
preserved full geometry. Post-scramble 1 gave red 0x00f8 and blue 0x1f00
with 141312 mismatches. Selection zero returned 0xf800 and 0x001f.
This observation applies only to decoded JPEG output.

The partition was backed up before each flash. Verified image SHA-256
`b0549966848766e6cbe939c047772dbe14258e3057add52eca3633e9e153618a`.
Seven successful probes took 5052–7307 µs including setup and cache
maintenance, of which 2503–4190 µs were in transfer. All guards passed
and no pixel exceeded tolerance. Alternate `camera ppa-test` and
`camera jpeg-test` six times, check `camera status` and `ls /sd` between
pairs, then repeat the PPA test. All passed. Clock/reset/force masks
returned to zero and free memory held at 159820 bytes. These times
exclude encoding, verification, file I/O and display.

On macOS, `cmake --build build -j8` and
`ctest --test-dir build --output-on-failure -j6` passed 179/179, including
truncation, marker damage, clock conflicts and simulated decode failure.
Arbitrary JPEG input, stuck-channel recovery on silicon and hardware
encoding remain unverified.

## Tab5 PPA preview presentation

**2026-12-23.** The native SMP preview now shares the
[playback accelerator and register references](#tab5-ppa-playback-rotation).
After the existing capture and cache handoff, the worker computes gray-world
gains once per session. Every fourth source pixel in both axes gives the
same samples as every second packed pixel. The worker applies the lookup
tables while packing even coordinates. It tests the original samples for
flat frames before correction. Recording requests uncorrected samples.
The presenter finishes before Stop polling and before another grab. A
refusal before DMA uses the CPU renderer on already corrected data.

**Host.** On macOS, `cmake --build build -j8` followed by
`ctest --test-dir build --output-on-failure -j6` passed 179/179 with
local fixture permissions. The media test compares all 230400 packed
pixels to the original LCD output, checks the tail guard, reuses gains,
stops after 80 frames and injects submission and completion failures.
GCC 14.2 with product flags and `-fstack-usage` reported a 432-byte
worker frame including the lookup table. This excludes nested calls
and interrupts. The worker stack remains 8192 bytes.

**Synthetic Tab5 comparison.** A temporary 360 MHz SMP diagnostic
(image SHA-256 `e0dc21b0937fb01c55ac10426df1eb371bcde5e7e2902147aebfb2743594928c`)
replaced sensor acquisition in the worker with an LCD edit lease,
filled 1280 × 720 RGB565 words with `(i * 103 + i / 1280) & 0x7fff`,
packed them and aborted the edit before presentation. Three alternating
pairs used the same two-second deadline. The CPU case used uncorrected
packing and the old media renderer. Each console overlay restore passed.
The camera stayed idle at stage 0.

| Path | Frames per run | Pack µs/frame | LCD µs/frame | PPA frames |
| --- | --- | --- | --- | --- |
| CPU | 8, 8, 8 | 44210, 43903, 44176 | 32029, 32068, 32108 | 0 |
| PPA | 9, 9, 9 | 48597, 48314, 49006 | 18224, 18096, 18162 | 27 |

Mean pack plus LCD time fell from 76.16 to 66.80 ms (12.3%). CPU
first-frame gain estimation is outside both CPU counters. PPA packing
includes it. Pattern generation and lease waits are excluded. No live
frame rate can be inferred.

**Installed build.** The app partition was backed up before each flash.
The production image SHA-256 is
`b2a551ab7705873112ba36c3ce31909e7f3ce647e19e5c97f39e41b55d45ccc3`.
Flash verification passed and boot loaded the desktop. `camera ppa-test`
returned rc=0, mismatch=0, total_us=19735, dma_us=17173. The clock,
reset and force masks returned to zero. The diagnostic substitution
is absent from the installed build.

**Live validation — NOT RUN.** With a suitable scene, run `camera init`,
then `camera view 5` and `camera status` twice. Compare frame counts
with `ppa`, check LCD time, verify color and orientation, then use
Camera Studio Preview and Stop twice. Check the following recording for
single white balance correction and confirm the desktop repaints.

## Tab5 PPA playback rotation

**2026-12-23.** On the 360 MHz SMP Tab5 build the core 0 display worker
borrows one of two decoded RGB565 slots. The P4 pixel processing
accelerator (PPA) rotates 640 × 360 pixels 90 degrees counterclockwise
at unit scale. DMA2D TX0 and RX0 transfer the result directly into the
leased LCD front buffer at (120, 320), with a stride of 720 pixels.
The worker synchronizes caches in page-bounded chunks and marks the
inactive surface stale. Single-slot playback retains software drawing.
No additional framebuffer, SDK runtime or FreeRTOS dependency is needed.

**Implementation references.** ESP-IDF v5.4.2, Apache-2.0, pinned below
to revision f5c3654. These are source sections for the native register path.

- [SRM transaction setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_ppa/src/ppa_srm.c#L44-L164)
  covers 18 × 18 TX tiles and TX, RX and SRM start order.
  [Buffer windows](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_ppa/src/ppa_srm.c#L219-L251),
  [angle definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/include/hal/ppa_types.h) and
  [SRM configuration](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ppa_ll.h#L27-L232)
  cover cache extents, direction, color and scale.
- [DMA2D descriptors](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/include/hal/dma2d_types.h#L20-L76)
  define ownership and five words per descriptor.
  [Channel triggers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/dma2d_channel.h)
  select PPA SRM. See [channel setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dma2d.c#L570-L628),
  [link and idle helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dma2d_ll.h)
  and [abort order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/dma2d_hal.c#L14-L29).
- [Peripheral bases](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h) and
  [HP system clocks](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h) define PPA and DMA2D
  addresses, SYS_CLK_CTRL1 gates and HP_RST_EN0/1 reset bits.
  [DMA2D](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dma2d_reg.h) defines channel 0 CONF0, LINK, STATE,
  INT_RAW, DSCR_PORT_BLK and RST_CONF. [PPA](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/ppa_reg.h) defines
  SR_COLOR_MODE, SR_SCAL_ROTATE and INT_RAW.

Refuse conflicting clock ownership before submission. Check configuration
readback, SRM and DMA completion, both channel states and RX descriptor
writeback. If bounded abort cannot prove drain during presentation,
retain staging and the LCD lease until reset. The first scratch probe
rotated correctly but the LCD guard rejected the clock change (rc -15).
The corrected guard accepts only the owned clock delta under the kernel
lock. Host fault injection covers refusal, abort and stuck hardware.
No hardware fault was deliberately injected on the Tab5.

**Device validation.** The installed image SHA-256 is
`b78c93ed1396f09d8081edaee133e5287a2a2e1fbf30535781f8efaf20451e1e`.
The app partition was backed up before flashing. Run `camera ppa-test`
to compare generated pixels in guarded PSRAM with LCD geometry. Before
and after playback all 230400 pixels, margins and guards passed. Total
times were 18629 and 19686 µs, including 17280 and 17166 µs in DMA.
The diagnostic reserves camera staging until reboot on a failed probe.

The same seven-frame synthetic MJPEG AVI on SD was used in both builds.
Use `vidplay /sd/P23BAR.AVI 30` to remove the original 800 ms frame
spacing, then read `camera status`. Times below are run means.

| Drawing path | Runs | LCD ms/frame | Elapsed ms/clip |
| --- | ---: | ---: | ---: |
| CPU | 2 | 29.686 | 658.5 |
| PPA | 10 | 20.280 | 591.0 |

Drawing took 31.7% less time and elapsed time fell 10.3%. With the
original cadence, `vidplay /sd/P23BAR.AVI` took 4819 ms for six intervals
and the final frame. Each accelerated run reported `ppa=7` (77/77 total).
Console overlay restoration passed and the byte-verified synthetic clip
was removed. These timings do not measure live capture, sustained playback
of camera footage or visual tearing. JPEG remains in software.

## Camera Studio stop controls

**2026-12-22.** The optional MNM host ABI 1.5 tail callback
`camera_stream(path, playback, limit_ms)` runs synchronously in the
foreground task. The app checks table size and callback availability.
A null path selects preview. An unused AVI path records unless playback
is requested. A zero deadline is interactive. Timed console commands
retain their previous capture limits. The normal Tab5 build checks the
touch service's cumulative contact-start count, Esc and Space between
frames. A short tap can finish during JPEG encoding and still be counted.
The shell cannot process USB commands while inside the callback.

A recording shows live video and uses a 16 KiB index. It closes and
returns zero at 4096 frames or when the video payload reaches 1 GiB.
Camera Studio continues in the next available VID000–VID999 slot under
`/sd/DCIM` using exclusive creation. Existing files are skipped.
A file transition can introduce a gap. A positive return is a frame
count. On camera or display failure after a complete frame the recorder
tries to finalize prior frames. A write failure can lose the current
segment. A power loss before finalization can leave an incomplete file.
There is no automatic deletion of earlier recordings.

**HOST-TESTED.** Build with `make -C examples/modules/camera` and
`cmake --build build -j8`. The macOS suite passed 178/178 with
`ctest --test-dir build --output-on-failure -j6`. The app test covers
an older host, held contact, rollover and name collisions. The media
test covers preview past 64 frames, recording and replay of 85 frames,
early playback stop and a simulated camera failure. For the extended
host test, compile the same camera_media_test sources with
`-DMAIA_TEST_FULL_AVI -O2` and run the executable. A simulated 4096-frame
segment returned rollover and replayed all frames (17686760 bytes).

**HARDWARE-TESTED with a deadline.** Backed up the previous application
partition and Camera Studio module, verified the native SMP firmware
write and compared all 11908 installed module bytes. SHA-256 values follow.

- Firmware `05e2a9e31b98c2a36d2b35f2cd168c1c37466b2b87bf38b2d65f03d4451cc0ec`
- Camera Studio `2ffdeb095fc742e9d7d57a3b7d04ba3cca528920762659dc9f2b65192ee5f49a`

With explicit permission, a suitable scene and an unused temporary path,
run a native test module calling `camera_stream(NULL, 0, 8000)`,
`camera_stream(path, 0, 34000)` and `camera_stream(path, 1, 39000)`.
The Tab5 reported 40, 84 and 84 frames respectively. The 1909490-byte
file reported 404777 microseconds per frame and played in 33625 ms.
Only counters and metadata were collected. The clip and test module
were removed and the desktop was restarted.

**HARDWARE-TESTED by the owner on Tab5, 2026-12-22.** In Camera Studio,
PREVIEW, RECORD and PLAY each continued until the owner tapped STOP.
This confirms the on-screen control in all three modes.

**Remaining hardware checks.** With a suitable scene and permission,
start RECORD and press Esc after at least 30 seconds. Open the file
in PLAY and press Space. Check both keys in PREVIEW. Repeat with a
short tap during encoding and hold STOP across release of the camera
service. Verify separate playable files across a real rollover and
check SD exhaustion.

## Tab5 desktop first frame

**2026-12-22.** The owner saw the boot text without an error or a visible
`msh>` prompt on repeated power-button starts. The shell prints the prompt
after the startup script returns. A foreground desktop keeps the script
active, and exclusive LCD mode suppresses further terminal text. The last
visible line does not identify the blocked operation.

The SD module now uses the single exclusive acquisition in `gui_init`,
renders the full desktop before polling touch or keys, and consumes at
most 16 keys per iteration. Four one-time `[DESKTOP]` messages mark the
manifest scan, canvas drawing, sync request and sync return. The sync
callback has no return value. Check for native display errors as well.
If startup stalls before the input loop, USB commands may be unavailable
because the module services the shell when it polls the keyboard.

**HOST-TESTED.** `make -C examples/modules/desktop` produced a 28528-byte
RV32 module. `cmake --build build --target desktop_apps_test` and
`ctest --test-dir build --output-on-failure -j6` passed 178/178 on macOS.
The desktop test feeds a continuous key stream and asserts one display
acquisition and release, first sync before key polling and a yield after
16 keys. No continuous stream was observed on the affected board.

**HARDWARE-TESTED, warm reset without a reader.** Backed up the SD
module and staged its replacement. The active module was write-locked.
Verified both files, saved the app partition and temporarily booted the
native product with `MAIA_DIAGNOSTIC_VFS_SHELL=ON`. Copied the staged
module to `/sd/desktop.mobj`, verified all bytes (SHA-256
`44d3c3f5d1275ffbc30f37bb69f2607e1c66351213e4b430872eb20f981de8e8`),
removed the staging file and restored the saved product partition with
flash verification. No startup script changes.

Pulse RTS via `run_f0_flash_probe.capture(port, 0, log)`, close the port
and wait ten seconds before opening the [CLI](../../tools/maia-cli/README.md#desktop-startup-diagnostics).
The captured `bootlog` included all four desktop markers in order and
no graphics error. `mem` returned 159820 bytes free. `pwd` returned
`/sd`. Visual confirmation and power-button acceptance on this module
are **NOT RUN**. See [UQ-034](OPEN_QUESTIONS.md#uq-034).

## Tab5 desktop startup lookup and boot log

**2026-12-22.** The owner reported the desktop absent after a power-button
restart. The available log contained the preceding USB test commands and
the owner confirmed the desktop was open at inspection time. The failed
boot was unavailable. Keep [UQ-034](OPEN_QUESTIONS.md#uq-034) open.

**Reproducible failure modes.** The SD startup check used a single
nonblocking VFS lookup. USB storage attachment can hold the same lock
during mount. A busy result previously skipped the script just like a
missing file. Lookup now waits up to 500 ticks per path on busy only.
Only a missing script selects the alternate path. A later open or execution
failure is logged without replaying any script. No SD power or clock
settings changed. Contention during the reported failure is unconfirmed.

The previous CLI stopped reading at a historical prompt in the boot log.
On Tab5 it returned 5012 characters and subsequent commands received old
video test output. The [updated CLI](../../tools/maia-cli/README.md#desktop-startup-diagnostics)
returned 6579 characters from the same frozen history. Separate
`mem`, `pwd` and `ticks` replies followed.

**HOST-TESTED, macOS.** Configure with `cmake -S . -B build`, then run
`cmake --build build -j8` and `ctest --test-dir build --output-on-failure -j6`.
178/178 passed, including busy recovery and exhaustion, missing file,
I/O error, embedded prompt and missing live prompt cases.

**HARDWARE-TESTED, USB reset.** Saved the current log and app partition,
matched the previous image, then flashed the native SMP product and
verified the write (SHA-256
`d46a772fa945d839e8f936867c5daa4dcd104b97ae5fc5efb88018283844606f`).
`bootlog` showed SDMMC ready, FatFs mounted, `[INIT] Running /sd/.shrc`,
`Loading: /sd/desktop.mobj (27692 bytes)` and module entry.
`mem` showed 160300 bytes free and `pwd` returned `/sd`.
Power-button acceptance and live lock contention on this image are
**NOT RUN**. On a subsequent natural occurrence, capture the log before
any reset using the CLI procedure above and compare those milestones.

## Tab5 console video cleanup

**2026-12-22, native SMP product.** Console playback over the desktop
left the last video frame visible because it wrote directly to the LCD
buffer without invalidating the covered desktop area. The native shell
now saves the rotated 640×360 region before `vidplay` or `camera view`.
It restores, flushes and compares that region before releasing the
camera service. A lost worker response prevents safe restoration and
keeps the service busy until reset. The Camera Studio module still owns
its own redraws. Two linker-checked 230400-byte regions use spare space
after the wallpaper cache and guarded camera staging in the existing
[PSRAM mapping](../audits/native-psram-window.md#8-mib-extension--2026-12-18).

**HOST-TESTED.** On macOS, `cmake --build build -j8` and
`ctest --test-dir build --output-on-failure -j6` passed 177/177.
`camera_media_test` compares the full framebuffer after drawing and
restoring a synthetic frame and checks detection of a corrupted pixel.
The native product and preview profiling images passed image validation.

**HARDWARE-TESTED, error path only.** Backed up and compared the previous
app partition before flashing. The flash tool verified the native image
(SHA-256 `614866a82f57e65befe528bbefbeabf9a0a9604979ca34b06b4962767164cad6`).
USB boot logged `Loading: /sd/desktop.mobj (27692 bytes)`.
`camera status` reported idle. With the target absent,
`vidplay /sd/DCIM/absent-test.avi 30` returned the file error (-1).
An overlay failure would return -9. Both surrounding `mem` calls
reported 160300 bytes free. This checks buffer access and cleanup
without displaying another video. Six subsequent USB `mem` queries at
15-second intervals reported 160284 bytes free each. After closing and
reopening the port, `mem` and `camera status` still responded.

**NOT RUN on the updated device.** With permission and an idle desktop,
run `vidplay /sd/DCIM/VID001.AVI 30` and `camera view 2` separately.
Check the covered area after each command, then open and close a desktop
app by touch. Track startup separately in [UQ-034](OPEN_QUESTIONS.md#uq-034).

## Camera Studio video timing and P4 playback

**HARDWARE-TESTED, Tab5, 2026-12-22.** The native 360 MHz SMP product
booted with shell affinity 2. The shell decodes MJPEG while the existing
core 0 camera worker presents the preceding frame. A request publishes
one borrowed RGB565 slot. Its response releases that slot. Playback
drains outstanding work on end, error and transition to one slot. A lost
response blocks reuse until reset. Playback bypasses sensor initialization.
The normal recording path takes even-coordinate 640×360 RGB565 samples
from the synchronized camera source, then encodes without a second resize.
This replaces the previous four-pixel average and may increase aliasing
or noise. Stills retain their full-resolution path. Burst diagnostics
retain the previous recorder because they reuse staging for capture.

**Reproduction.** Build the [native product](../releases/1.0.0-alpha.md)
with the camera diagnostics off. Back up the app partition before flashing.
Use an authorized local AVI with the layout produced by Camera Studio.
Run `vidplay /sd/DCIM/VID001.AVI 30`, then repeat without the final
argument and again with 30. Read `camera status` after each command.
The override requests a short period to measure throughput. Camera Studio
uses the AVI period. Neither mode interpolates or drops frames. These measurements predate console cleanup. The LCD
retained the last frame until the caller drew again. Elapsed time ends
after presenting the final frame and closing the file, without waiting
an additional frame period. The synthetic control was generated with
`build/camera_media_test /private/tmp/mv22.jpg /private/tmp/mv22.avi`.

| Clip and build | Frames | Requested 30 fps, ms | File timing, ms |
|---|---:|---:|---:|
| Synthetic bars, instrumented baseline | 7 | 733, 754 | 4824 |
| Synthetic bars, SMP presentation | 7 | 662, 657 | 4829 |
| VID001, instrumented baseline | 9 | 1245, 1242 | 4727 |
| VID001, SMP presentation | 9 | 1075, 1069 | 4733 |

The first 64 bytes of VID000 and VID001 each reported nine frames.
Periods were 590124 and 588124 µs respectively. VID001 processing rose
from 7.24 to 8.40 frames/s across the two fast runs per build. After
reboot the same test took 1074 ms. At file timing, the new build averaged
93.4 ms decoding, 22.8 ms transferring bytes, 29.6 ms drawing and 406.6 ms
waiting per frame. Drawing overlaps other work. The codec counter includes
conversion and the recording path also includes initial white balance and
chunk bookkeeping. IO measures VFS byte transfers, excluding seeks.

With permission and a suitable scene, run `camera init`, then
`vidrec /sd/DCIM/MP22REC.AVI 4 0` with an unused name, followed by
`vidplay` on that file with and without the override. The new recording
completed 11 frames in 4074 ms, period 369698 µs (2.70 fps). Average
grab, encode and transfer times were 158529, 157242 and 54892 µs.
Playback completed all 11 frames in 3725 ms at file timing and 1543 ms
with the override. Camera ready, stage 16. The scene differed from earlier
clips, so recording rates are observational. Only timing and metadata left
the board for the real videos. The temporary recording and synthetic test
AVI were removed and the two existing clips remained on SD.

**Read-only clock check.** Two boots reported zero for the three masked
fields in `camera status` before camera init. Bit positions 0, 1 and 2
in each reported mask denote JPEG, DMA2D and PPA. No accelerator register
was accessed and no clock was changed. These values do not prove the
engines are free. Primary sources at ESP-IDF v5.4.2 revision f5c3654
are [SOC_CLK_CTRL1](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h#L373-L446),
[HP_RST_EN0 and HP_RST_EN1](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h#L3275-L3301)
and [HP_FORCE_NORST0](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h#L3700-L3829).
See [codec integration plan](../plans/MULTIMEDIA_ACCELERATION.md#native-p4-video-path).
Hardware JPEG, PPA, long recordings and visual quality checks remain
**NOT RUN**. Compare edges, color, motion and desktop return using
Record and Play in Camera Studio.

Local archive `../maia-rtos-recovery/camera-csi-play-20261222/` holds
the baseline patch, timing log, boot logs, app backup and readback.
The installed product matched smp.bin SHA-256
`7c425e67bb7c2355bc5bb576c684d5384bc4df18c3bb67bc7307050a1a210ac3`.
Desktop boot and USB playback passed. L2 had 160300 bytes free.

## Preview phase timings

**HARDWARE-TESTED diagnostic, Tab5, 2026-12-22.** Use the
[CH2 interrupt build and procedure](#ch2-interrupt-rearm) with all four
diagnostic options enabled. The [mapped PSRAM window](../audits/native-psram-window.md#8-mib-extension--2026-12-18)
and [capture geometry](#overlapping-csi-capture-and-preview) are unchanged.
No new register access. The core 0 worker measures elapsed microseconds
around each step with `maia_time_us()`. The counters include preemption
inside a step and exclude gaps between steps. They overlap DMA activity.
They cannot measure the instant a pixel becomes visible on the panel.

`camera status` reports phase totals for the **last burst** only. Sync
covers cache synchronization and guard checks. AWB builds the color
tables once per burst. Draw covers sampling, RGB565 lookup, rotation and
LCD writes together. Release prepares the read-only source for DMA reuse.
Flush writes back the pinned LCD rows. The full command includes setup,
waits, teardown and completion of outstanding work.

| IRQ variant | Commands | Renders | Total ms | Renders/s |
|---|---:|---:|---:|---:|
| Original order with timers | 3 | 30 | 3641 | 8.24 |
| 32-column strips | 1 | 10 | 1186 | 8.43 |
| Paired output stores, rejected | 1 | 10 | 1202 | 8.32 |
| Strips and page-bounded cache calls | 4 | 49 | 4890 | 10.02 |
| Also release the source before the front flush | 6 | 110 | 9674 | 11.37 |

Each cache call now stops at a 64 KiB page boundary so consecutive chunks
avoid rechecking a shared page. Every touched mapping is still checked
before and after the call. Only after all source cache operations succeed
may the IRQ reserve the next reader during the independent LCD flush.
The worker finishes that flush before drawing again. Teardown allows one
outstanding flush and one queued reader. A failed handoff retains the reader.

| Phase | Original ms | Final ms | Unit |
|---|---:|---:|---|
| Sync | 5.68 | 3.89 | per render |
| AWB | 21.01 | 19.28 | per burst |
| Draw | 58.55 | 54.57 | per render |
| Release | 5.48 | 3.87 | per render |
| Flush | 5.17 | 3.59 | per render |

These averages use the three baseline and six final last-burst reports,
covering 30 and 82 renders respectively. Draw accounts for 81% of the
final measured step time. The improvement in full command throughput
also reflects fewer dropped frames. Further work should evaluate PPA
rotation and scaling against the exact CPU reference and preserve color
correction. This test used the CPU only for the transform.

Run `camera init` once per boot, then `camera view N` followed by
`camera status` for each row. The first four variants used N=1 throughout.
The final image produced the following results.

| Boot/run | N | Renders | Total ms | Last burst renders / drops |
|---|---:|---:|---:|---:|
| 1/1 | 1 | 14 | 1220 | 14 / 16 |
| 1/2 | 1 | 14 | 1225 | 14 / 16 |
| 1/3 | 1 | 13 | 1175 | 13 / 17 |
| 1/4 | 1 | 13 | 1209 | 13 / 17 |
| 2/1 | 1 | 14 | 1209 | 14 / 16 |
| 2/2 | 3 | 42 | 3636 | 14 / 16 |

All eight final bursts passed the 30-transfer and 29-IRQ gates. Every
command returned ready at stage 16, fault 0 and depth 0. No image was
saved or transferred. Physical quality and tearing checks remain **NOT
RUN**. Observe motion, color and margins during a timed preview before
desktop integration. The polling configuration built but was not run.

Local archive `../maia-rtos-recovery/camera-csi-prof-20261222/` contains
counts.log, flash.log, the backup, readback and test binaries. Final
early.bin SHA-256 was
`454ba90f62aded47b7b55758caf21fe43e1f7490897e565c042210ac9a84a22b`.
The default build reproduced the original image. The entire restored
partition matched its backup. Desktop boot and USB camera idle were verified.

## CH2 interrupt rearm

**HARDWARE-TESTED diagnostic on Tab5, 2026-12-22.** With the existing
[shared DW-GDMA route](../audits/native-camera-csi-isp-boundary.md#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10),
enable and read back CH2 signaling **before** starting the channel.
See ESP-IDF v5.4.2 revision f5c3654
[CH2 signal enable](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3431-L3449),
[channel enable](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L57-L137)
and the [burst references](#native-csi-burst-rearm). The order constraint
is an observation on this board and configuration.

A temporary single-buffer probe alternated enabling DONE before and
after channel start. The worker polled completion regardless of dispatch.
Across three 30-transfer runs the before group read back enabled, saw
global CH2 pending and entered the callback 45/45 times. The after group
observed 0/42 for each counter. All transfers completed. This explains
the prior prototype timeout. The comparison patch against 5d0b1fa and
binary are archived locally as order.patch and burst.bin.

In the corrected diagnostic the worker polls the first completion,
attaches the callback and starts the second transfer. The core 0 callback
masks CH2, validates completion, selects the destination and rearms until
completion 30. It does no cache maintenance or rendering. The worker
releases the reader with local interrupts masked. It revokes the session
pointer before detach, including on timeout. Require 29 IRQ completions,
29 rearms, 30 validated transfers, fault 0 and ready stage 16.

Build the [native product](../releases/1.0.0-alpha.md) separately with
`-DMAIA_CAMERA_PREVIEW_EXTENT=ON -DMAIA_CAMERA_BURST_TEST=ON -DMAIA_CAMERA_IRQ_TEST=ON`.
Add `-DMAIA_CAMERA_OVERLAP_TEST=ON` for two buffers. Back up the app.
With a suitable scene run `camera init` once per boot and `camera view N`
then `camera status` for each row. No image was saved or transferred.

| Targets | Boot/run | N | Last burst µs | Renders | Total ms |
|---|---|---:|---:|---:|---:|
| 1 | 1/1 | 1 | 1020317 | 1 | 1343 |
| 2 | 1/1 | 1 | 1020294 | 10 | 1219 |
| 2 | 1/2 | 1 | 1020623 | 10 | 1209 |
| 2 | 1/3 | 3 | 1020304 | 30 | 3628 |
| 2 | 1/4 | 1 | 1020301 | 10 | 1219 |
| 2 | 2/1 | 1 | 1020313 | 10 | 1208 |

All rows passed. Last-burst status was 10, raw count 230399, bridge 32
and depth 0. Each reported two-target burst rendered nine frames during
capture and one after, dropping 20. The three-second command checked
three full bursts internally and reported details for its last burst.
Two-target throughput was 70/8.483 = 8.25 CPU renders/s versus 8.24/s
with polling. Visual quality, extended operation, active stop and fault
recovery on hardware remain **NOT RUN**. UQ-031 and UQ-032 remain open.

Local archive `../maia-rtos-recovery/camera-csi-irq-20261222/` includes
counts.log, flash.log, factory.bin, readback.bin and diagnostic images.
SHA-256 for single.bin was
`13582878e97c83d607c76dd65051c9c636a8b33bf0eaccd2f9c588e9a2f378e0`
and for dual.bin
`c0ea2747333497bfa395f2619776cf08bc92d9ab74f3bbed01ae98c372442509`.
Default build reproduced the original hash in the burst evidence.
The restored partition matched the backup byte for byte. Desktop boot,
USB camera idle and 160268 free L2 bytes were verified.

## Overlapping CSI capture and preview

**HARDWARE-TESTED diagnostic on Tab5, 2026-12-22.** The core 0 camera
worker polls between cache chunks and rendering steps. It alternates
between the leased LCD backbuffer and the guarded staging reservation
at PSRAM offset 6 MiB. A busy CPU reader keeps its buffer until cache
handoff completes. The worker counts intervening completions as
drops and reuses only the unread target. The LCD front stays pinned during
the edit lease. The CPU applies first-frame gray-world gains per burst
and rotates and downsamples RGB565 into the center of the live scanout.
No channel, byte or bit reversal is applied. Scanout may tear.

Use the [CH2 and bridge references below](#native-csi-burst-rearm),
[ESP-IDF v5.4.2 P4 MMU LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mmu_ll.h)
and the [native PSRAM audit](../audits/native-psram-window.md#8-mib-extension--2026-12-18).
Full mapping checks bracket each burst. During the exclusive lease, check
roots and all pages touched before and after each aligned ROM cache
operation of at most 64 KiB. Check guard lines before sampling and again
at teardown. The renderer skips the final source row. UQ-031 remains open.

Build the native product as below with the additional CMake option
`-DMAIA_CAMERA_OVERLAP_TEST=ON`. Back up the app. Run `camera init` once
per boot, then `camera view N` and `camera status` for each row. The deadline
is checked between whole bursts. The counters after “last” cover the last
burst only. No image was saved or transferred.

| Boot/run | N | Rendered | Total ms | Last burst µs | Rendered during / after | Dropped in last burst |
|---|---:|---:|---:|---:|---:|---:|
| 1/1 | 1 | 10 | 1216 | 1020318 | 9 / 1 | 20 |
| 1/2 | 1 | 10 | 1208 | 1020769 | 9 / 1 | 20 |
| 1/3 | 3 | 30 | 3658 | 1021258 | 9 / 1 | 20 |
| 1/4 | 1 | 10 | 1208 | 1020471 | 9 / 1 | 20 |
| 2/1 | 1 | 10 | 1207 | 1020352 | 9 / 1 | 20 |

All seven bursts passed the 30-completion, 29-rearm gate. Each command
returned ready at stage 16 with fault 0, status 10, raw 230399, bridge
32 and depth 0. Total throughput was 70 renders in 8.497 s (8.24/s).
This includes setup and teardown. The earlier single-frame run measured
5.07/s over a different interval. The counters measure completed CPU
renders and cache handoffs. Physical presentation and visual quality
were **NOT RUN**. Check motion, margins and tearing on the display
during a timed preview before considering desktop integration.

Two rejected approaches exposed recovery risks. Long work between polls
led to bridge raw 36 and depth 961 after three accepted completions.
An experimental shared interrupt path timed out after one accepted
completion and one rearm. USB commands then timed out and the board
was reset. The cause of missing interrupt delivery is unresolved.
The diagnostic uses polling only. Test IRQ routing in isolation before
retrying it. No active-stop or fault recovery qualification is implied.

The diagnostic SHA-256 was
`55935ef7313e063e28222cab3b50004b2e612c856bc3a233e462ab14efffe5e9`.
The default build reproduced the original image hash below. The complete
restored app partition matched its backup byte for byte. Desktop boot,
USB camera idle and 160268 free L2 bytes were verified. Local evidence
is in `../maia-rtos-recovery/camera-csi-overlap-20261222/` (counts.log,
flash.log, chunk1.bin, factory.bin and readback.bin).

## Native CSI burst rearm

**HARDWARE-TESTED diagnostic, Tab5, 2026-12-21.** During a single
stream-on interval, the core 0 worker polls CH2, accepts 30 natural
completions and rearms the channel 29 times. Sensor, ISP and bridge
stay enabled. Only the last frame is sampled for display. The entire
burst holds one guarded LCD edit lease with exclusive DMA ownership.
Intermediate frames are discarded. There is no CPU access to the pixels
between the initial cache handoff and the final drain and synchronization.

The native implementation follows the configuration and enable order in
[ESP-IDF v5.4.2 CSI completion](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L308-L361).
See [P4 rev.1.3 TRM pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.7 pp.337–338, register 5.27 p.375 and §34.5.5 p.1569,
[CH2 status](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3211-L3242),
[interrupt clear](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3653-L3684)
and [bridge flags](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L156-L201).
No SDK or FreeRTOS runtime code is linked. The N−1 check remains a
[measured diagnostic condition](#camera-channel-psram-extent).

Require DONE, optional source transaction complete, no other status,
inactive channel, empty FIFO, raw count 230399, zero bridge depth and
no bridge flags except configuration update. Before each rearm clear
the observed completion, verify idle and no pending event, reconfigure
and read back the channel, then confirm enable. Failures take the
existing bounded teardown path and quarantine the camera on grab failure.
Each wait is limited to 500 polls with one tick between polls.

Build the [native product](../releases/1.0.0-alpha.md) in a separate
directory with `-DMAIA_CAMERA_PREVIEW_EXTENT=ON -DMAIA_CAMERA_BURST_TEST=ON`.
Back up the app first. With a suitable scene, run `camera init` once per
boot and `camera view 1` followed by `camera status` for each row.
The view deadline is checked after a whole burst. Require one displayed
view and a ready result at stage 16. No images were stored or transferred.

| Boot / run | Completions | Rearms | Start to last (µs) | First (µs) | Min / max interval (µs) |
|---|---:|---:|---:|---:|---:|
| 1 / 1 | 30 | 29 | 1021782 | 54786 | 32013 / 34980 |
| 1 / 2 | 30 | 29 | 1020415 | 53668 | 31993 / 34991 |
| 1 / 3 | 30 | 29 | 1021117 | 54120 | 32002 / 34981 |
| 2 / 1 | 30 | 29 | 1021157 | 54163 | 32018 / 34975 |

The 116 intervals from first to last completion averaged 29.99 transfers/s.
Including stream-on through the last poll gives 29.38/s. These times
exclude teardown, guard scans, rotation and LCD presentation. All bursts
ended with status 0xA, bridge raw 0x20, depth zero, guards intact and
zero unchanged marker items across the burst. This verifies separate
completion events. It cannot prove each intermediate image was complete
or distinct. IRQ-driven delivery, slow-consumer protection, active-stop
recovery and continuous visible preview are untested here.

Diagnostic SHA-256 `0b5e6b76ea1150193a1b734cb8875d235e2c6529e4643c9797d48f5c43bad1d7`.
The default image reproduced `e09262fee2105d97f3eaeb8075560d1f53f2e9c5e788ab541604ae291cdbe0c2`.
The restored app partition matched the backup byte for byte. The desktop
launched and USB reported camera idle and 160268 free L2 bytes.
Local evidence in `../maia-rtos-recovery/camera-csi-burst-20261221/`
includes counts.log, flash.log, diagnostic binary and partition readbacks.

## CSI bridge byte order

**Tab5 native preview HARDWARE-TESTED, 2026-12-21.** All 27 samples with
the bridge enabled on both sides of the read gave `0x00000000` at
`CSI_BRG_ENDIAN_MODE_REG` (0x5009F818). These are samples, not distinct
frames. The camera reported 26 frames in 5134 ms, ready at stage 16,
N−1 on 26 frames, tail8 on 25 and bridgeBusy on zero. No firmware was
flashed, no camera registers were written by the debugger and no images
were saved or transferred.

Register sources at ESP-IDF v5.4.2 commit f5c3654 are
[base addresses](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h#L9-L62),
[bridge enable at +0x04](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L26-L36)
and [byte order at +0x18](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L136-L154).
Bit 0 selects normal order when clear. The header marks bit 1 N/A.
Do not infer a supported bit-reversal mode from its name.

On macOS, use the native USB shell with a suitable scene. Run
`camera init`, then `camera view 5`. After 550 ms start Espressif
OpenOCD v0.12.0-esp32-20250422 with its bundled scripts,
`-f board/esp32p4-builtin.cfg` and the following command block.
Read `camera status` after the preview. Reject disabled or transitioning
samples and treat an empty result as inconclusive.

```tcl
gdb port disabled; tcl port disabled; telnet port disabled; init
riscv set_mem_access sysbus
for {set i 0} {$i < 100} {incr i} {
 set en [lindex [read_memory 0x5009f804 32 1] 0]
 if {$en == 1} {
  set endian [lindex [read_memory 0x5009f818 32 1] 0]
  set after [lindex [read_memory 0x5009f804 32 1] 0]
  echo [format "CSI %d %08x %08x %08x" $i $en $endian $after]
 }
 sleep 20
}
shutdown
```

**Reference comparison by disassembly.** The preserved desktop ELF
SHA-256 `f486955925d7fa85539d4f5b8381ea187a04c9d7bb5df37e175a7260f6f1e45c`
matches the earlier reference boot. The [reference driver](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_video/src/device/esp_video_csi_device.c#L33-L39)
sets CSI_BYTE_SWAP_EN false and [passes it to the controller](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_video/src/device/esp_video_csi_device.c#L305-L309).
Reproduce with `riscv32-esp-elf-objdump -d --disassemble=SYMBOL` on
`../maia-rtos-recovery/bf044d3-20261110/platforms/tab5/build/m5stack_tab5.elf`.

- `csi_video_start` at 0x480675C4–DE clears both low flag bits and sets
  only bit 1 (backup buffer disable), leaving byte swap clear.
- `esp_cam_new_csi_ctlr` at 0x480753F6–5408 extracts bit 0 into HAL
  config byte 20.
- `mipi_csi_hal_init` loads bridge base 0x5009F800 at 0x4809FF7A and
  updates only bit 0 at offset 24 via 0x480A009E–AC. See the
  [pinned HAL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L68-L74).

The native readings match the reference initialization setting. The
reference was not booted for a live readback. This does not establish
downstream pixel packing, intensity or white balance. Keep UQ-031 open.
Local logs and disassembly are in `../maia-rtos-recovery/camera-endian-20261221/`.

## Bright red preview counters

**HARDWARE-TESTED diagnostic, color conclusion inconclusive, 2026-12-21.**
Follow the [guarded preview procedure](#guarded-csi-preview-and-archived-layout-measurements)
with owner authorization for aggregate color counts. Use a bright red
target, `camera init`, then `camera view 5` and `camera status` twice.
The opt-in build counts pixels before downsampling and software white
balance. It assumes little-endian RGB565. Compare R/31 strictly against
G/63 and B/31. A set bit 15 implies R ≥ 16 under that interpretation.
See [ESP-IDF v5.4.2 ISP output selection](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/isp_ll.h#L394-L412)
and the [native ISP configuration](../../drivers/camera/raw8_capture.c).
No camera pixels were exported or saved.

| Run | Frames | Pixels | Red dominant | Bit 15 set | Both | Max R | All tail bytes changed |
|---|---:|---:|---:|---:|---:|---:|---:|
| Initial | 14 | 12902400 | 2524 | 0 | 0 | 12 | 13 |
| Repeated after owner confirmation | 14 | 12902400 | 2440 | 0 | 0 | 13 | 14 |

Both previews preserved both guards, changed every item, reported N−1
and had zero bridge depth at every checkpoint. Under 0.02% of pixels
were red dominant in each run. This is insufficient evidence of a strong
red input reaching the raw buffer. The physical target, exposure, mosaic
order and ISP response were not independently measured. No conclusion
about a stuck bit or an alternative packing follows. Check the sensor and
ISP settings against the pinned reference before changing color processing.

Diagnostic SHA-256 `13e128ffdaee0607f086437a2e17885d2b5431bbfbd9849f583e2b643df3b501`.
Explicit unsigned format casts cleared compiler warnings and reproduced
the exact tested binary. Local archive `../maia-rtos-recovery/camera-csi-red-20261221/`
contains counts.log, builds and partition evidence. The restored app partition matched the backup byte for byte. The desktop started and USB reported camera idle.

## Guarded CSI preview and archived layout measurements

**HARDWARE-TESTED, limited, Tab5, 2026-12-21.** Follow the
[live preview procedure](#live-csi-preview-coverage) on two boots with
`MAIA_CAMERA_PREVIEW_EXTENT=ON`. The diagnostic now reserves 128 bytes
before and after each LCD surface within the lower 4 MiB. Each edit
lease covers its own guards, separate from active scanout. Cache handoff
covers the guards and frame together. A changed guard rejects the grab
and retains the lease until reset. The normal product keeps its original
placement. See [native PSRAM window](../audits/native-psram-window.md),
[ESP32-P4 rev.1.3 TRM pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
register 5.27 p.375 and §7.3.1 pp.451–454, and
[ESP-IDF v5.4.2 bridge depth](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L65-L82).
The guard layout is a MaiaRTOS diagnostic choice.

On **each** boot, 3 s and 5 s previews returned 11 and 18 frames.
All 58 frames reported guards=ok, STATUS0=0x383FF, zero unchanged items,
changes in all eight last bytes and zero depth at all five checkpoints.
No new images were stored or transferred. The measurement covers these
adjacent guard lines and sampled instants only. It cannot establish
continuous operation or cover every possible out-of-range write.
Diagnostic image SHA-256 `2a0fa5b31d5034b7a8e8ac933baf6f3a744fae067b8360c6c32656330baec33b`.
The default build matched the previous image SHA-256 `e09262fee2105d97f3eaeb8075560d1f53f2e9c5e788ab541604ae291cdbe0c2`.
The restored app partition matched the 0x140000-byte backup. Desktop
launch, camera idle and 160268 free L2 bytes were verified over USB.
Logs and readbacks are in `../maia-rtos-recovery/camera-csi-guard-20261221/`.

**Offline measurements.** Run the [layout check](../../tests/hardware/camera/README.md#layout-check)
on the [red/blue/red](#on-device-sd-frame-verification-and-scene-tracking-tail--2026-12-17)
and [green ramp](#green-ramp-pixel-packing-check--2026-12-17) native captures.
All four CRC sidecars matched. Values are normalized channel means and
mean absolute differences for the best and second-best pixel lag.

| Frame | Stimulus | R/G/B | Best stride (bytes) | Best / next error |
|---|---|---|---:|---|
| 002 | red | .161/.143/.077 | 2560 | .004883 / .005626 |
| 003 | blue | .064/.152/.242 | 2560 | .005033 / .006187 |
| 004 | red | .160/.142/.077 | 2560 | .004878 / .005605 |
| 020 | green ramp | .070/.130/.070 | 2560 | .004510 / .005017 |

Little-endian RGB565 had the expected dominant channel in all four.
Byte swapping did so only for blue. The strongest mean jump was after
column 1279 in the blue and ramp frames and inside both red frames.
This supports 1280 pixels per row. The search is local and scene dependent.
No frame exercised bit 15, leaving high-bit packing unresolved. UQ-031
still requires independent reference comparison and bridge qualification.

## Live CSI preview coverage

**HARDWARE-TESTED on Tab5, 2026-12-21.** This opt-in test uses the
[existing native capture path](../audits/native-camera-csi-isp-boundary.md)
and the five existing bridge reads. No MMIO or stop order changes.
See [ESP32-P4 rev.1.3 TRM pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
register 5.27 p.375 and §34.5.5 p.1569, and
[ESP-IDF v5.4.2 CSI_BUF_DEPTH bits 29–16](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L65-L82).
Compare with [CH2 memory transfers](#camera-channel-psram-extent).
The following numbers are measurements on one unit.

Use the [alpha product build](../releases/1.0.0-alpha.md) in a separate
build directory with `-DMAIA_CAMERA_PREVIEW_EXTENT=ON`. Back up the app
partition before installing the test image. With a suitable scene and
the desktop running, issue `camera init`, `camera view 3`, `camera status`,
`camera view 5`, `camera status`. Reset and repeat. Preview is local.
No images were stored or transmitted. The diagnostic slows preview and
replaces the normal timing line. It is off by default.

Before handing the leased LCD buffer to DMA, write a varying marker to
each of 230,400 eight-byte items. After the existing synchronization,
compare every item with its marker independently of STATUS0. Report the
maximum number unchanged in any frame and count frames where all eight
final bytes changed. Report peak bridge depths in execution order after
the DMA wait, stream-off, DMA drain check, bridge disable and ISP stop.

| Boot | Seconds requested | Frames | Raw 0x383FF | All final bytes changed | Max unchanged items | Peak depths |
|---|---:|---:|---:|---:|---:|---|
| 1 | 3 | 11 | 11 | 11 | 0 | 0/0/0/0/0 |
| 1 | 5 | 18 | 18 | 18 | 0 | 0/0/0/0/0 |
| 2 | 3 | 11 | 11 | 11 | 0 | 0/0/0/0/0 |
| 2 | 5 | 18 | 18 | 17 | 0 | 0/0/0/0/0 |

Every item changed in all 58 frames. One frame had at least one equal
byte in the final item. Equal data can result from a marker collision.
The test establishes writes throughout the destination at item granularity.
It cannot prove every byte changed, pixel validity, stride, adjacent guards,
or idle state between samples. The previous depth of 961 remains unexplained.
Keep UQ-031 and active stop/reuse open. Retain the existing short-tail rule.

Diagnostic SHA-256 `1651ba823d1fbb1c93f460496a11c8d640d95053839b75102a9627a069f535fc`.
The normal rebuild reproduced `e09262fee2105d97f3eaeb8075560d1f53f2e9c5e788ab541604ae291cdbe0c2`.
The restored 0x140000-byte partition at 0x10000 matched the backup byte
for byte. Desktop launch and USB camera idle status were verified.
Local evidence in `../maia-rtos-recovery/camera-csi-extent-20261221/`
includes counts.log, flash.log, both partition reads and build logs.

## Camera channel PSRAM extent

**HARDWARE-TESTED on Tab5, 2026-12-21.** Two separate RAM boots
at the native 200 MHz PSRAM setting gave identical CH2 results.
Follow the [PSRAM destination audit](../audits/native-psram-dma-write.md)
with the product linker and the 8 MiB window. Run
`python3 -B tests/hardware/run_native_scheduler_probe.py --image "$d/maia_sched_probe_ram.bin" --log "$d/frame3.log" --psram-fast 200 --psram-dma-write --capture-seconds 22`
with the build directory in `d`. This overwrites the exclusive diagnostic
window. Never run it alongside an application. Use the [clock](../audits/native-psram-clock.md)
and [array](../audits/native-psram-array.md) preconditions.
See [ESP32-P4 rev.1.3 TRM pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.7.4 p.343 and §7.3.1 pp.451–454 and the [v5.4.2 CH2 definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L2749-L2770).
The count interpretation below comes from byte comparisons on this unit.

| Single block, 64-bit items | Bytes verified | Raw STATUS0 |
| ---: | ---: | ---: |
| 230,399 | 1,843,192 | 0x383FE |
| 230,400 | 1,843,200 | 0x383FF |
| 1 | 8 | 0 |

After the original 450-block write, copy from 0x4BA00080 to 0x4B800080.
Initialize the destination with the complement of the expected pattern.
Write back and invalidate both regions before DMA and invalidate after DONE.
Both runs preserved the source, uncopied tail and four 128-byte guards.
The last transfer returned the retained count to zero. DMA configuration,
window pattern, clock roots and controller checks passed. The full-size
result supports N−1 for memory copies. CSI flow control, output geometry,
bridge depth and concurrent LCD use remain open under UQ-031.

Run 1 rejected warm x8 adoption and exited before clock restoration.
Run 2 refused the retained XTAL selector (0xC00C). Display startup failed
while the USB shell remained usable. A one-off RAM recovery matched all
nine roots and 27 controller words against run 1 except the selector,
checked AXI idle and supply, then used the guarded stop to restore 0xD00C.
It deliberately refused further work after stage 5, restored=1.
Runs 3 and 4 preserved the inherited MR8=0x0B across both phases.
The original x16 path received host coverage only in this revision.
After reset, USB reported desktop launch, LCD and touch tasks and camera idle.
No flash writes or camera image transfers occurred.

Local archive `maia-rtos-recovery/ch2-psram-alpha2-20261221` contains
captures, build settings and RAM binary SHA-256
`6c9c0ef350edc3c83d61e4fcf0f2b37975acf97b532c28bbe909d8545878b158`.
The diagnostic build retained the RWX LOAD and empty segment warnings.

## Camera channel SRAM rearm

**HARDWARE-TESTED on Tab5, 2026-12-21, exclusive RAM probe only.**
The [camera-channel stop audit](../audits/native-vdma-camera-channel-stop.md)
gives the build and USB runner commands. The same profile now requires
schema 2. See the [ESP32-P4 rev.1.3 TRM, pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.7 pp.337–338, §5.7.4 p.343, and the [pinned v5.4.2 register definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L2749-L2770).
CH2 STATUS0 at offset 0x230 is read-only. Its observed encoding below is
an experimental result. The 64-bit memory control matches the existing
channel-0 count probe.

After the active disable and restoration check, run four cycles of
1, 8, 255, 256, 257, 4095, 4096 and 9 eight-byte items on Maia channel 1
(DW-GDMA CH2), then one more single-item copy. Keep global DMA enabled
between these copies. Change the source pattern and zero the destination
before each block. Require exact DONE, idle channel and abort state,
empty FIFO, no common errors, matching source and destination, untouched
tail and intact guards. Clear the interrupt and check count retention.

The first two runs ended after 32 blocks and failed final state comparison.
The second isolated the sole difference to CH2 STATUS0, 0 initially and
8 after the final nine-item copy. The final design requires initial zero and
a checked one-item copy at the end. It preserves the full snapshot check.

Runs 3 and 4 each stopped an active transfer after a 1056-byte prefix,
observed CH_DISABLED in three polls, then passed all 33 natural completions
with INTSTATUS0=2, STATUS0=N−1 including after interrupt clear, and full
restoration. The raw counter alone cannot identify a fresh completion.
RAM image SHA-256
`452eaea26e88a23bdec7e4a615d479270dae9ba5eee5a41312cc33157e1f228b`.
Logs and final artifacts are in `../maia-rtos-recovery/ch2-alpha2-20261221/`.
The RAM build passed its native dependency gate and emitted existing RWX
and empty segment warnings. The runner reset to the installed application.
No flash writes, sensor activation or image transfers. The results cover
SRAM M2M only. CSI geometry and bridge drain remain open.

## Tab5 preview timing and DMA tail

**2026-12-21 · HARDWARE-TESTED · Single captures only.** Same Tab5 and USB
shell, desktop active. No captured media stored or transferred. Native P4
product with the [existing CSI/ISP configuration](../audits/native-camera-csi-isp-boundary.md).
No MMIO changes. Backed up the factory partition and verified the previous
image prefix in `../maia-rtos-recovery/camera-alpha2-20261221/`.

With a suitable scene, run `camera init`, then `camera view 5` twice
and `camera view 7` once. Read `camera status` after each preview. The
preview can cover the desktop until redraw. Initialize first to measure
steady operation. No per-frame logging occurs during preview.

| Build | Frames | Duration (ms) | Mean grab (µs) | Mean wait (µs) | Mean copy (µs) |
|---|---:|---:|---:|---:|---:|
| Installed before update, USB wall time | 9 | 5396 | — | — | — |
| Installed before update, USB wall time | 9 | 5399 | — | — | — |
| Instrumented original path | 10 | 5059 | 255949 | 54134 | 125833 |
| Instrumented original path | 10 | 5059 | 255950 | 53806 | 125424 |
| Optimized, final | 26 | 5162 | 166102 | 53883 | 32259 |
| Optimized, final | 26 | 5119 | 164348 | 53960 | 32477 |
| Optimized, final | 36 | 7090 | 164584 | 53937 | 32008 |

Instrumented durations use the board clock. Grab includes the worker
round trip, including wait (stream enable through DMA polling) and copy
(sample and stage after synchronization). The remaining time includes
white balance, LCD access, rotation and flushing. The timers overlap.
The preview finishes the current frame at the deadline.

Final firmware SHA-256
`e09262fee2105d97f3eaeb8075560d1f53f2e9c5e788ab541604ae291cdbe0c2`.
Flash hash verified. The final runs measured 88 frames in 17.371 s
(5.07 fps), compared with 20 in 10.118 s (1.98 fps) with the original
instrumented path. After reset the desktop and USB link started, the camera
was idle and the allocator reported 160268 bytes free.

Each preview varies the pre-DMA marker per frame. The following are
frame counts. `N-1` counts reports of 230399 items rather than 230400.
`tail8` counts frames where all eight final bytes differ from their
respective markers. `bridgeBusy` counts nonzero bridge depth at the
post-DMA sample before stream-off.

| Frames | N-1 | tail8 | bridgeBusy |
|---:|---:|---:|---:|
| 26 | 26 | 25 | 0 |
| 26 | 26 | 26 | 0 |
| 36 | 36 | 35 | 0 |

Coincidental byte matches are possible. These samples show writes beyond
the count-derived extent but cannot establish exact counter semantics,
pixel validity or safe rearm. UQ-016, UQ-031 and UQ-032 remain open.
No continuous streaming, physical recording or visual acceptance test
was performed in this run.

## Desktop Camera Studio — 2026-12-20

Tab5, native P4 flash product, SD and USB shell. The pre-update partition
and module are in `../maia-rtos-recovery/camera-app-20261220/`. Existing
[CSI/ISP provenance and open issues](../audits/native-camera-csi-isp-boundary.md)
apply. No new register definitions. Playback links the repository copy of
ChaN's TJpgDec R0.03 (2021), Git blob `7152adf175114b215c677f7a88993d68eb8cde9c`,
under its retained source notice. There is no LVGL scheduler dependency.

- macOS host build and `ctest --test-dir build --output-on-failure -j6`
  passed 172/172 including camera UI, media errors and LCD abort context.
  `make -C examples/modules/camera` and
  `cmake --build build-p4-product --target maia_m0_image -j6` passed.
- Temporary test firmware linked with `--wrap=tab5_capture_frame` substituted
  moving red/blue bars for sensor DMA. The first test failed at buffer return
  and stopped LCD service. After the interrupt fix, `camera snap /sd/DCIM/SYN20.JPG`,
  `camera view 2`, `vidrec /sd/DCIM/SYN20.AVI 3 2` and
  `vidplay /sd/DCIM/SYN20.AVI` passed. Five preview frames and seven AVI
  frames were reported. The files pulled over USB decoded with FFmpeg,
  JPEG 1280×720 and MJPEG AVI 640×360. Test files were removed from SD.
- A scripted Camera Play action also played a seven-frame host fixture on
  the device. The installed sensor build SHA-256 is
  `bf39ef2761d2a588bdf9cbebceb5310f5bcfc5eb37af36d4bf19283bc916070e`.
  Flash verification passed. `vidplay /sd/ctest20.avi 10` played seven frames,
  `camera init` succeeded and `camera status` returned ready. The CLI verified
  the 11052-byte camera.mobj by readback. After the final reset the desktop
  and USB shell started, the camera was idle and L2 reported 160268 bytes free.
- **NOT RUN** on this product build — capture of a real scene and physical
  touch acceptance. Follow the [procedure](../plans/STATUS.md#desktop-camera-studio--2026-12-20).
  Standby and generated media do not qualify sensor DMA or repeated exposure.

## Native read-only SCCB and SC2356 probe (2026-12-08)

### Primary references and provenance

The [official M5Stack Tab5 documentation](https://docs.m5stack.com/en/core/Tab5)
identifies the camera as SC2356 over MIPI-CSI under **Description** and
**Specifications → Camera**. Its **PinMap → CAM** table maps CAM_SCL to GPIO32,
CAM_SDA to GPIO31 and CAM_MCLK to GPIO36; the CSI lanes are dedicated P4 pins.
**PinMap → PI4IOE5V6408** maps CAM_RST to E1.P6 of expander 1 at `0x43`.
The webpage publishes no revision or update date; it was consulted on
2026-12-08; its **Datasheets** and **Version Change** sections were rechecked
on 2026-12-09. The linked [Tab5 schematic PDF](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf)
is presented with five B08 sheet previews (`sch_tab5_b08_page_01.webp` through
`page_05.webp`); its PDF metadata reports creation date 2025-06-09. No
power-up sequence, reset polarity/timing, or required input-clock settings
were inferred from the pin map.

Review of official B08 schematic sheets 1 and 2 (same PDF, consulted
2026-12-08) adds these circuit-level observations:

- Sheet 1 connects PI4IOE5V6408-1 E1.P6 to `CAM_RST`.
- Sheet 2 shows U9/U10/U11 fed from `SOC_3.3V` and producing nets
  `CAM_VDD1`/`CAM_VDD2`/`CAM_VDD3`; no separate switched enable is drawn on
  that sheet. It shows oscillator X2 (OT201624M...) producing `PXT_24M`,
  routed through R103 (22 ohm) to U35 (SN74LVC1T45) and then to
  `CAM_MCLK_1V8`. The alternate path from GPIO36 is drawn through R27 and
  R109, both marked `NC`. The reset net passes through R104 (5.1 kOhm) to
  `CAM_RST_1V8`, with R105 (5.1 kOhm) to ground.

These are schematic observations, not proof of component stuffing on the
tested Tab5. The official PinMap labels GPIO36 as CAM_MCLK, while the
preserved M5Stack BSP snapshot (repository commit `1775c0d`) configures a
24 MHz LEDC output on GPIO36 in `bsp_cam_osc_init()` and calls it from
`HalEsp32::init()`. Its SC202CS/SC2356 mode table also specifies 24 MHz XCLK,
but its camera HAL sets reset and power-down pins to `-1`. This software
reference does not resolve which clock route is populated on the physical
board or establish sensor reset polarity/timing. The
[live reference test below](#tab5-reference-capture-without-gpio36-output-2026-12-10)
shows why the tested-unit profile should not copy that GPIO36 setup.

The preserved Espressif reference snapshot is in
`platforms/tab5/components/esp_cam_sensor` and
`platforms/tab5/components/esp_sccb_intf`, as imported by MaiaRTOS commit
`1775c0d` (2026-11-09). Their manifests identify `esp_cam_sensor` 0.7.1 and
`esp_sccb_intf` 0.0.4; both carry Apache-2.0 licenses. The SC202CS (SC2356)
reference identifies SCCB address `0x36`, ID registers `0x3107`/`0x3108`, and
PID `0xEB52` (`sensors/sc202cs/include/sc202cs.h`,
`private_include/sc202cs_regs.h`, `sc202cs.c`). The vendor component itself
requires ESP-IDF; this implementation imports no vendor source and has no
ESP-IDF or FreeRTOS dependency. The imported project snapshot is identified;
the upstream component commit hash was not separately recorded. Upstream project:
[esp_cam_sensor](https://github.com/espressif/esp-video-components/tree/master/esp_cam_sensor),
[esp_sccb_intf](https://github.com/espressif/esp-video-components/tree/master/esp_sccb_intf).

The latest checked M5Stack factory-firmware source is pinned to
[M5Tab5-UserDemo commit `fe8aa051beb9385468f7e46b909e764169df3f7a`](https://github.com/m5stack/M5Tab5-UserDemo/tree/fe8aa051beb9385468f7e46b909e764169df3f7a).
Its [BSP](https://github.com/m5stack/M5Tab5-UserDemo/blob/fe8aa051beb9385468f7e46b909e764169df3f7a/platforms/tab5/components/m5stack_tab5/m5stack_tab5.c)
still configures 24 MHz LEDC on GPIO36; its
[board HAL](https://github.com/m5stack/M5Tab5-UserDemo/blob/fe8aa051beb9385468f7e46b909e764169df3f7a/platforms/tab5/main/hal/hal_esp32.cpp)
calls that setup before I2C initialization. The
[camera HAL](https://github.com/m5stack/M5Tab5-UserDemo/blob/fe8aa051beb9385468f7e46b909e764169df3f7a/platforms/tab5/main/hal/components/hal_camera.cpp)
sets `reset_pin` and `pwdn_pin` to `-1`. These are reference-software choices,
not proof of the physical B08 resistor stuffing or sensor requirements.

### Additional third-party software reference (2026-12-09)

A second, third-party software reference is
[`esp-cpp/espp` commit `0f4653871749d6f172478c4f102fe25450afa612`](https://github.com/esp-cpp/espp/tree/0f4653871749d6f172478c4f102fe25450afa612),
whose Tab5 component is MIT-licensed ([manifest](https://github.com/esp-cpp/espp/blob/0f4653871749d6f172478c4f102fe25450afa612/components/m5stack-tab5/idf_component.yml),
[license](https://github.com/esp-cpp/espp/blob/0f4653871749d6f172478c4f102fe25450afa612/LICENSE)).
Its [`camera.cpp`](https://github.com/esp-cpp/espp/blob/0f4653871749d6f172478c4f102fe25450afa612/components/m5stack-tab5/src/camera.cpp#L32-L37)
describes CAM_RST as active-low on expander `0x43` P6. Its
[initialization path](https://github.com/esp-cpp/espp/blob/0f4653871749d6f172478c4f102fe25450afa612/components/m5stack-tab5/src/camera.cpp#L52-L70)
asserts reset for 10 ms, releases it, waits 20 ms, then calls
[`esp_video_init()`](https://github.com/esp-cpp/espp/blob/0f4653871749d6f172478c4f102fe25450afa612/components/m5stack-tab5/src/camera.cpp#L72-L100)
to initialize the CSI/ISP/sensor pipeline. That path uses FreeRTOS
`vTaskDelay()` and Espressif `esp_video`; the component manifest also declares
ESP-IDF and camera-pipeline dependencies. No code from this component has
been imported. This is useful software precedent, but it is not an electrical
specification or proof of the physical board's resistor stuffing. It does not
reconcile the reset-disabled M5Stack factory HAL, establish that SCCB
identification needs no MCLK, or authorize driving GPIO36/CAM_RST on this
Tab5.

The preserved Espressif `esp_cam_sensor` 0.7.1 SC202CS driver also provides
only an implementation reference: when a reset pin is configured, its generic
power-on path drives reset low for 10 ms and then high for 10 ms; detection
calls the power-on path before reading the sensor ID. This does not establish
the SC2356 electrical specification or whether SCCB works without MCLK. The
official [Tab5 documentation](https://docs.m5stack.com/en/core/Tab5) does not
list an SC2356 datasheet in its **Datasheets** section, and its **Version
Change** table does not map hardware revision v1.3 to B08 or publish resistor
stuffing.

### Official Espressif Tab5 camera BSP configuration (2026-12-10)

The official Component Registry lists `espressif/m5stack_tab5` version 1.3.4.
Its source is pinned here to
[esp-bsp commit `850ee485e9b03c32bc2a2bbc433dbfe98c132a6d`](https://github.com/espressif/esp-bsp/tree/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/bsp/m5stack_tab5);
the package manifest confirms version 1.3.4. The
[public header](https://github.com/espressif/esp-bsp/blob/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/bsp/m5stack_tab5/include/bsp/m5stack_tab5.h#L115-L117)
defines both `BSP_CAMERA_GPIO_XCLK` and `BSP_CAMERA_RST` as `GPIO_NUM_NC`, and
`BSP_CAMERA_EN` as IO-expander pin 6. The
[feature-enable path](https://github.com/espressif/esp-bsp/blob/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/bsp/m5stack_tab5/src/bsp_feature_en.c#L46-L50)
sets that pin to the requested level; the
[camera-start path](https://github.com/espressif/esp-bsp/blob/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/bsp/m5stack_tab5/src/bsp_camera.c#L15-L38)
enables the feature, waits 100 ms, then calls `esp_video_init()` with reset
and power-down pins disabled. In the official Tab5 pin map and B08 schematic,
expander E1.P6 is `CAM_RST`. This BSP path therefore corroborates a steady-high
P6 state and no P4-generated XCLK in that software configuration; it is
consistent with the schematic's onboard oscillator route, but does not prove
the physical board's resistor stuffing, an MCLK waveform, or the sensor's
electrical/reset requirements. Its use of FreeRTOS/ESP-IDF remains reference
software only; no source or runtime dependency was imported.

### Tab5 reference capture without GPIO36 output (2026-12-10)

**HARDWARE-TESTED, reference firmware only.** The preserved desktop booted
on the attached Tab5, reporting ESP32-P4 silicon rev. v1.3 (not a PCB
revision) and ELF SHA prefix `f48695592`. The
[recovery manifest](../../../maia-rtos-recovery/bf044d3-20261110/manifest.json)
and `shasum -a 256` of the preserved ELF agree on
`f486955925d7fa85539d4f5b8381ea187a04c9d7bb5df37e175a7260f6f1e45c`.
The manifest ties the build to the `bf044d3` baseline; the boot log reports a
dirty build, so the ELF and live state, not the source commit alone, identify
the tested image. The manifest, ELF and serial/JTAG logs are archived in the
local recovery directory, outside this repository.

The reference source at `bf044d37e43c3b8db2011d6cbf81c9df2d2e1649`
contains a `HalEsp32::init()` that invokes `bsp_cam_osc_init()`, but the
separate [desktop entry point](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/main/app_main.cpp#L3162-L3169)
calls the I2C and expander initialization directly. ELF symbol inspection and
disassembly corroborated that path: `app_main` makes those calls, and
`bsp_cam_osc_init` is absent as a linked symbol. The
[expander boot path](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/m5stack_tab5/m5stack_tab5.c#L245-L286)
leaves E1.P6 high as an output. The
[desktop camera initializer](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/main/app_main.cpp#L1858-L1882)
passes `reset_pin = -1` and `pwdn_pin = -1`. This is the observed software
path, not a sensor reset-timing requirement.

On macOS arm64 with pyserial 3.5 and Espressif OpenOCD
`v0.12.0-esp32-20250422`, opening `/dev/cu.usbmodem1301` reset the board.
Wait for the preserved desktop to boot, open its terminal and verify an
`echo` marker before sending camera commands. Confirm `camera status` is
idle, then issue `camera view 4`. Read the three registers before the command,
after the `MIPI CSI Camera opened successfully` log (which follows successful
`VIDIOC_STREAMON`), and after the frame report.
Use OpenOCD `-f board/esp32p4-builtin.cfg` with the bundled script directory
and the following read-only session; no halt, reset, or target register write
is requested by OpenOCD:

```text
gdb port disabled; tcl port disabled; telnet port disabled; init
riscv set_mem_access sysbus
foreach addr {0x500e002c 0x500e05e8 0x500e1094} {
    echo [format "REG %s %08x" $addr [lindex [read_memory $addr 32 1] 0]]
}
shutdown
```

All three samples reported the same values:

| Register | Readback | Interpretation for GPIO36 |
|---|---:|---|
| `GPIO_ENABLE1_REG` (`0x500e002c`) | `0x00000401` | GPIO36 output enable (bit 4) clear |
| `GPIO_FUNC36_OUT_SEL_CFG_REG` (`0x500e05e8`) | `0x00000100` | Selector 256: GPIO latch/enable, no LEDC route or inversion |
| `IO_MUX_GPIO36_REG` (`0x500e1094`) | `0x00000800` | Function 0 is GPIO; no alternate peripheral output selected |

Decode sources: [ESP32-P4 chip revision 1.3 TRM, pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
chapter 9, GPIO36 pin-function table p.544 and registers 9.10, 9.30 and 9.43
(pp.561, 574, 580–581); corresponding [GPIO definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/gpio_reg.h#L11057-L11091)
and [IO MUX definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/io_mux_reg.h#L389-L394)
at ESP-IDF commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`.

The [first completed preview](../../../maia-rtos-recovery/tab5-camera-xclk-reference-20261210/reference-camera.log)
read PID `0xEB52` and returned 30 frames. The
[instrumented fresh preview](../../../maia-rtos-recovery/tab5-camera-xclk-reference-20261210/gpio36-stream-check.log)
returned 120 frames with the GPIO readbacks above. The
[preview loop](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/main/app_main.cpp#L2191-L2232)
counts only iterations with a successful `VIDIOC_DQBUF`. The commands
`camera view 1` and `camera view 4` set caps of 30 and 120 frames, not measured
durations; the count does not verify pixels, display operations or frame rate.
The [initial attempt](../../../maia-rtos-recovery/tab5-camera-xclk-reference-20261210/baseline.log)
sent commands too early in boot and did not run the camera. The instrumented
run's cleanup sent `Esc`, which left the terminal before `reboot`; the camera
still reported active and the runner exited 1 despite passing the
frame/readback checks. A separate
[recovery capture](../../../maia-rtos-recovery/tab5-camera-xclk-reference-20261210/recovery.log)
recorded a USB-serial reset, the same desktop ELF prefix, camera idle and
terminal exit. No firmware was flashed, no diagnostic wrote a file on the
Tab5, and the test did not explicitly pulse E1.P6. The preserved desktop's
normal boot still initializes the expander and synchronizes its usual SD files.

**Port decision:** leave GPIO36 untouched and undriven. The reference
streams without a P4-generated clock on that pin at the sampled points,
consistent with the B08 sheet 2 oscillator route above. The samples are not
a continuous waveform measurement. This does not identify populated
components or measure the sensor's MCLK waveform, electrical margins or
cold-start sequence. It does not qualify native sensor writes, CSI/ISP,
DMA or resource ownership.

### Native change and validation

The Maia bit-banged I2C driver now supports a 16-bit register-address read
using a repeated START and a one-byte register write. The serialized
`maia_i2c_bus` service exposes these transactions. `maia_sc2356_probe()` reads
the two ID bytes at `0x36`, returns the observed ID, and reports
`MAIA_I2C_VERIFY` for anything other than `0xEB52`; it performs no sensor
writes or power/reset/clock sequencing.

Host tests cover transaction ordering, ACK/NACK, timeout and output behavior,
bus-service delegation/serialization, and correct/wrong sensor ID and bus
failures.

Validation on macOS arm64 (AppleClang 21.0.0; ESP32-P4 toolchain GNU
14.2.0_20241119; esptool 4.12.0):

```sh
cmake --preset maia-host
cmake --build --preset maia-host
ctest --preset maia-host
```

Result: 131/131 host tests passed.

```sh
cmake -S . -B build/sc2356-asan-20261208 -DCMAKE_BUILD_TYPE=Debug \
  -DMAIA_BUILD_HOST_TESTS=ON \
  -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/sc2356-asan-20261208 \
  --target i2c_bitbang_test i2c_bus_test sc2356_test -j 4
ctest --test-dir build/sc2356-asan-20261208 --output-on-failure \
  -R '^(i2c_bitbang_test|i2c_bus_test|sc2356_test)$'
```

Result: 3/3 focused ASan/UBSan tests passed.

```sh
printf '#include <maia/drivers/sc2356.h>\nint main() { return 0; }\n' |
  c++ -std=c++98 -Wall -Wextra -Werror -Iinclude -x c++ -fsyntax-only -
```

Result: public header compiled successfully.

```sh
cmake -S . -B build/maia-p4-sc2356-20261208 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build build/maia-p4-sc2356-20261208 --target maia_m0_image -j 4
```

Result: `maia_m0_image` built and passed the image structural gate; image
SHA-256 `66b99935173d505ecc175d5ab636aee4f63e863e1e67a3f651825c3f7929fcac`.
These are software/build results only. The image was not flashed for this
probe, no physical camera ID was read, and no camera functionality is claimed.

### Exact next hardware gate and limitations

**NOT RUN on hardware.** There is no shell/product diagnostic invoking this
probe yet. UQ-027 remains open: verify the B08 camera clock-route stuffing on
the physical Tab5 v1.3 and establish sensor reset polarity/timing and whether
SCCB identification requires MCLK. The schematic observations above narrow
the question but do not prove the board assembly or sensor-specific sequence.
The pinned M5Stack firmware, Espressif driver, and MIT-licensed `espp`
component provide software references, not sensor specifications. In
particular, `espp`'s reset pulse is followed by full `esp_video` CSI/ISP
initialization and cannot be treated as a read-only ID-probe recipe. Obtain a
primary SC2356 electrical document and board-revision/assembly evidence (or
direct verification of the populated clock route) before adding a bounded
diagnostic that calls
`maia_sc2356_probe()` through the serialized system-I2C service, records both
the result and observed ID, and performs no register writes or CSI activation.
If any prerequisite is unknown, do not run the physical test. CSI/ISP,
capture, image output and video remain out of scope.

## Native Tab5 USB-A EP0 descriptors — 2026-11-29

The [EP0 profile](../../tests/hardware/native_usb_host_port_probe.c) reuses the
root-port test for a directly attached High Speed device. It uses DWC channel 0
with polled descriptor DMA into internal SRAM, accessing the DMA storage through
the uncached CPU alias. It reads the initial device header at address 0,
issues `SET_ADDRESS(1)`, then reads the 18-byte device descriptor and all
32 bytes of configuration descriptor index 0. No `SET_CONFIGURATION`, class
commands, sector access, or interrupt routing are used.

Build with `-DMAIA_NATIVE_PROBE_USB_HOST_EP0=ON` and target
`maia_sched_probe_ram`, package with `esptool --chip esp32p4 elf2image`, and run
the [RAM runner](../../tests/hardware/run_native_scheduler_probe.py) with
`--usb-host-ep0`. The native dependency gate, SRAM image gate and both focused
host tests passed. Image SHA-256:
`9843ec0b91be5fe73ecb58b16ee72c95cef3039230edf089f4ab62924d7160e1`.

[Boot 1](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/probe-boot-1.log)
and [boot 2](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/probe-boot-2.log)
on Tab5 rev. v1.3 returned identical descriptors and verified VBUS
configuration restoration. The device reported VID:PID `13fe:6000`, USB 2.0,
EP0 max packet size 64, and an interface with class/subclass/protocol
`08/06/50` (SCSI over Bulk-Only Transport). The bulk endpoints are `0x81`
(IN) and `0x02` (OUT), each with max packet size 512. These descriptors do not
demonstrate storage readiness or supported capacity.

The [reference reboot](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/reference-boot.log)
confirmed SPI flash boot into the original `m5stack_tab5` app and shell. The
reference still reported SCSI sense `02/3A/00` and did not install the MSC
device. No flash or media writes were issued by the EP0 probe or runner.
Full-/Low-Speed devices, hot-plug, and product HCD integration remain untested.

## Native Tab5 USB-A MSC read-only probe — 2026-11-30

An isolated RAM-only MSC probe selects configuration 1 and performs
Bulk-Only Transport with SCSI `INQUIRY`, `TEST UNIT READY`, and `REQUEST SENSE`;
it only attempts `READ CAPACITY(10)` and `READ(10)` if the device reports ready
and a 512-byte block size. It contains no media-write or format command. The
build, native dependency gate, focused host tests, and `git diff --check` pass.

The initial bulk transfers stalled because the probe configured only 64 words
for the non-periodic TX FIFO, too little for a 512-byte High-Speed bulk packet.
Sizing RX/TX FIFOs from the DWC-reported depth using the ESP-IDF HCD ratios
allowed the first device (`13fe:6000`) to complete `INQUIRY`, `TEST UNIT READY`,
and `REQUEST SENSE`; it returned `02/3A/00` (medium not present). The probe
skipped capacity and sector reads. The host-result validator initially
rejected this valid diagnostic because it expected `READY` before `SENSE`;
the firmware emits `SENSE` first. The validator and regression fixture now
match the observed order.

After the user re-seated the drive, it enumerated as SanDisk `0781:b155`.
[Boot 20](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/msc-read-boot-20.log)
reported ready but exposed a stale byte in the `READ CAPACITY(10)` CDB. The
probe now clears each CDB before filling it.
[Boot 21](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/msc-read-boot-21.log)
completed `INQUIRY`, `TEST UNIT READY`, `READ CAPACITY(10)`, and `READ(10)` at
LBA 0. Capacity was 488,914,944 blocks of 512 bytes (last LBA
`0x1d243fff`); the single 512-byte read returned CRC32 `ac2c863e`. This is a
read-only transport/media-access probe, not product HCD, VFS, or mount
integration. No media-write or format command was sent.

On a follow-up RAM boot, the probe sent `TEST UNIT READY` twice to
`13fe:6000`: first with the CBW direction bit IN, matching the Espressif MSC
source, then with the bit OUT. Both returned CSW status `01` and sense
`02/3A/00`, so capacity and sector reads were skipped. This rules out the
no-data direction-bit difference for that device/run.

After reseating the SanDisk, the probe confirmed VID:PID `0781:b155` and sent
the same IN-then-OUT comparison. Both TUR commands returned CSW status `00`;
the probe then read capacity and LBA 0 successfully, again reporting 488,914,944
512-byte blocks and CRC32 `ac2c863e`. No write command was sent. The CBW
direction bit therefore does not explain the difference on this SanDisk run.

The reference component sets a 12-byte CDB length for TUR, INQUIRY, and REQUEST
SENSE through `CBW_CMD_SIZE` in
[msc_scsi_bot.c](../../platforms/tab5/managed_components/espressif__usb_host_msc/src/msc_scsi_bot.c).
The RAM probe was repeated with that 12-byte CDB profile and the SanDisk still
returned CSW status `00` for both TUR directions, with the same capacity and
LBA 0 CRC32. Thus neither the CBW direction bit nor the CDB length difference
explains the result on this device/run.

The runner reset to the preserved flash application after the RAM test.
The [restore capture](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/msc-read-boot-21-restore.log)
confirmed `msh>`; the reference driver continued reporting `02/3A/00` and did
not mount `/usb`, even though the native probe had read LBA 0.
After the latest reseated-SanDisk probe, a serial capture with the drive still
connected again showed the reference MSC driver opening address 1 and
repeatedly reporting `02/3A/00` at roughly 100 ms intervals. No successful
`/usb` mount was observed. This reproduces the reference/native discrepancy
without changing the media between the RAM probe and flash reboot, including
after matching the reference's CDB length.
Earlier logs are in the
[USB probe evidence directory](../../../maia-rtos-recovery/native-tab5-usb-host-ep0-20261129/).

## Native USB5V cycle before MSC read — 2026-11-30

The owner confirmed that `13fe:6000` and `0781:b155` are the same SanDisk
pendrive, which stayed connected except when reseating was explicitly requested.
The optional RAM-probe mode now turns the Tab5 USB5V expander output off for
1 second, turns it back on for 1 second, then initializes the DWC host and runs
the existing read-only MSC sequence. It restores the expander configuration
before returning. No write or format command is present.

The no-cycle baseline identified the drive as SanDisk `0781:b155`, reported
ready, read its capacity (488,914,944 blocks of 512 bytes), and read LBA 0 with
CRC32 `ac2c863e` ([log](../../../maia-rtos-recovery/native-tab5-usb-vbus-cycle-20261130/baseline-no-cycle.log)).

In three VBUS-cycle runs, the off/on expander writes and both 1-second waits
succeeded. The drive still enumerated as `0781:b155`, reported ready, and
returned the same capacity. Every run then stalled during the first bulk-IN
data transfer for `READ(10)` on endpoint `0x81`, before any sector bytes were
received ([run 1](../../../maia-rtos-recovery/native-tab5-usb-vbus-cycle-20261130/vbus-cycle-1.log),
[run 2](../../../maia-rtos-recovery/native-tab5-usb-vbus-cycle-20261130/vbus-cycle-2.log),
[validated-order run](../../../maia-rtos-recovery/native-tab5-usb-vbus-cycle-20261130/vbus-cycle-verified-order.log)).
A no-cycle run after the first attempts and another after the final cycle both
read LBA 0 successfully with CRC32 `ac2c863e`
([first](../../../maia-rtos-recovery/native-tab5-usb-vbus-cycle-20261130/retest-no-cycle.log),
[after final cycle](../../../maia-rtos-recovery/native-tab5-usb-vbus-cycle-20261130/retest-after-final-cycle.log)).

This test therefore does not reproduce the earlier `13fe:6000` recovery-mode
state, nor prove that VBUS cycling fixes it. It does show that a successful
power cycle and SCSI readiness are not sufficient for this probe's `READ(10)`
transfer; the repeatable bulk-IN stall after cycling remains to be diagnosed.
The RAM image SHA-256 was
`b7f2762abd620d6bbfe1c97056e4f68d14224352655287760be114c30899e76c`.

## Native Tab5 USB-A root port — 2026-11-29

The [isolated RAM probe](../../tests/hardware/native_usb_host_port_probe.c)
enables the ESP32-P4 DWC high-speed controller and UTMI PHY. It drives only
the USB5V_EN bit (expander `0x44`, P3, per the
[Tab5 pin map](https://docs.m5stack.com/en/core/Tab5)), verifies the bit
configuration, and restores it before reporting. It debounces attachment for
100 ms, asserts bus reset for 50 ms, then checks port enable and speed after
20 ms of recovery. No endpoint requests, DMA, or interrupt routing are used.

Build with `-DMAIA_NATIVE_PROBE_USB_HOST_PORT=ON` and target
`maia_sched_probe_ram`, package the ELF with `esptool --chip esp32p4 elf2image`,
then run the [RAM runner](../../tests/hardware/run_native_scheduler_probe.py)
with `--usb-host-port`. The native dependency gate, SRAM image validation,
and two host gate tests passed. Image SHA-256:
`f499ec939688072e13716d2f499b59a02c738a3f2af34ad1afc47fbe4fe03c11`.

Two RAM boots on Tab5 rev. v1.3 with the test device connected reported DWC ID
`0x4f54400a`, HPRT `0x00021403` before reset and `0x0000100f` after reset:
attached, powered, enabled and High Speed (480 Mb/s). Both reported verified
VBUS configuration restoration. The runner used only `load_ram`, and a later
serial capture confirmed SPI flash boot into the original `m5stack_tab5` app
and its `msh>` prompt. The reference app enumerated a mass-storage device at
address 1, but SCSI sense `02/3A/00` (medium not present) prevented MSC install
and mounting `/usb`. This is not a storage or hot-plug qualification and does
not identify the cause of the reference app's SCSI response. No media writes
or formatting were requested by the test.

UART logs: [native-tab5-usb-host-port-20261129](../../../maia-rtos-recovery/native-tab5-usb-host-port-20261129/).

## Native Tab5 MP3 playback with libhelix — 2026-11-29

The host audio tests passed, and the P4 product image was built and packaged.
The 1,673-byte synthetic stereo MP3 fixture decodes to approximately 183 ms,
with source peaks near 437 Hz and 662 Hz. Two guarded Tab5 runs transferred the
fixture to SD and `play` returned `Playback finished.`; neither run reported a
fatal marker. Both reports have `probe_pass=true` and `restore_verified=true`.
The original factory app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

A 35-second local C920 microphone capture was analyzed and then deleted. It
did not isolate the fixture tones well enough to make a reliable claim about
their acoustic frequency, so no quantitative frequency claim is made. In a
later controlled run, three MP3 playbacks and a 700 ms beep control both
returned successfully; the owner heard both and considered the MP3 volume and
timbre acceptable.

The tested image SHA-256 was
`666f2dfcd30078d7db4c882f147a421dce7cfeefce8eefac266135cb6fa0a835`.
Reports and UART logs are in
`/Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-tab5-mp3-playback-20261129-1515/`
and
`/Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-tab5-mp3-playback-20261129-1517/`.
The controlled listening run is in
`/Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-tab5-mp3-control-20261129-1522/`.

## Native Tab5 beep and boot chime — 2026-11-29

An image using one-shot TX descriptors completed the chime and three beeps,
but the owner heard a tremor: the DMA parked after each 480-frame (10 ms)
buffer until software restarted it. The circular descriptor ring was restored
with reset-and-START recovery from the oldest queued buffer after a real
underrun. One run of that build (`tab5-audio-ring-20261129-1245/`) removed the
tremor but one of three beeps timed out acquiring a buffer
(`stage=5`, I2S `4`). Resetting the DMA out channel and the I2S TX FIFO before
every fresh start fixed this.

The final image (SHA-256
`5e880aadec5350a09380fc7a9546901e65499ee0bb7ba15a61f118af487082cb`) completed
the boot chime and 5/5 `beep` commands in two guarded runs
(`tab5-audio-ring-reset-20261129-1300/` and
`tab5-audio-ring-reset-20261129-1310/`), with no fatal marker,
`probe_pass=true` and `restore_verified=true`; the restored factory app
SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`. The owner
heard the chime and beeps without tremor; a faint power-on-like noise at the
end of each sound resembles the reference firmware and was accepted.

A separate C920 stereo capture compared the native chime with the restored
factory application's boot chime. The factory recording showed three ascending
notes near 520, 660, and 780 Hz. The native chime is configured for 523, 659,
and 784 Hz, so its pitch sequence matches. The native samples are generated as
a triangle wave in `audio.c`; on the captured 784 Hz note, the third harmonic
was about -20 dBc, versus about -42 dBc in the factory recording. The native
note was also about 14 dB quieter in these captures, assuming the microphone
position stayed the same. The first two native notes were close to the room
noise floor, so their recorded levels are less reliable. This explains the
audible timbre difference; the owner considered the sound acceptable, and no
retuning was requested.

The original continuous recording and isolated comparison are retained in
`tab5-audio-comparison-20261129-1247/` and
`tab5-audio-chime-comparison-20261129-1247b/` in the session artifacts. The
isolated run passed with no fatal marker and restored the factory app verified;
its tested image SHA-256 was
`5e880aadec5350a09380fc7a9546901e65499ee0bb7ba15a61f118af487082cb`.

## Native Tab5 known-tone WAV recording and playback — 2026-11-29

The host played the 48 kHz stereo source containing a one-second 440 Hz tone
while the native image recorded
`/sd/MAIA-WAV-QUALITY-20261129.wav` for 4 s. The first attempt sent `rec` as
soon as the shell prompt appeared, before asynchronous audio initialization
finished, and returned `-3` (`MAIA_TAB5_AUDIO_RECORD_NOT_READY`). The guarded
runner reported no fatal marker and restored the original application.

The successful retry waited for
`[AUDIO] ES8388 playback and speaker amp ready` before issuing `rec`. It wrote
768,000 PCM bytes; the capture queue high-water mark was 12/128 blocks and the
longest synchronous write was 55,827 us. A separate guarded run played the WAV
on the Tab5 and returned `Playback finished.` The owner confirmed the recorded
tone was clear and at an acceptable level. Both successful runs had no fatal
marker and `restore_verified=true`; the restored factory app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

The tested image SHA-256 was
`72f612c80ee32b30e172f61152de25eb0703efe22d312e988a1e4584bb7f6b6d`.
Capture report and UART log:
`tab5-audio-quality-20261129-capture2/`; playback report and UART log:
`tab5-audio-quality-20261129-playback/` in the session artifacts. The initial
not-ready attempt is retained at `tab5-audio-quality-20261129-0956/`.

## Native Tab5 WAV recording to SD — 2026-11-27

The product records stereo PCM WAV (16-bit, 48 kHz) from I2S1 RX/TDM slots 0
and 2. Capture and VFS writing run in separate core-0 tasks. The current
128-block queue holds 640 ms nominally: 56 blocks remain in high internal SRAM
and 72 spill blocks are allocated from the MaiaRTOS heap only while recording.
Each write batch is copied to a separate buffer before the synchronous VFS
call. The native SDMMC service switches from its 400 kHz identification clock
to transfer divider 1 and supports multi-block writes with CMD25/CMD12,
avoiding the earlier per-sector CMD24 bottleneck.

On `/dev/cu.usbmodem1301`, `rec /sd/MAIA-WAV-PROBE.wav 2` completed with
`Recording complete: 384000 bytes`. The guarded probe had no fatal marker and
restored the factory application successfully; its report recorded
`probe_pass=true` and `restore_verified=true`. The host tests
`tab5_audio_test` and `tab5_sdmmc_boot_test` passed, and the P4 product image
passed link, packaging, and image-structure validation.

The guarded probe report and UART capture are retained at
`/Users/roberto/.copilot/session-state/79e3a5d6-7653-4cda-9830-edbdcc7ecc6a/files/tab5-wav-recording-probe-20261127-09/`.
Tested image SHA-256:
`b54ff0a487cd6aa5aad101541dcec422811e762d9394d768d0f19a1109df0c0b`.
Restored factory app SHA-256:
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

The restored reference firmware read all 384,044 bytes back from the SD
over USB serial. The RIFF header, end of file and PCM length agreed:
96,000 stereo frames at 48 kHz, 16 bits, or 2.00 s at the declared rate.
Both channels had signal and no full-scale samples; RMS levels were
−50.22 dBFS (left) and −48.60 dBFS (right). WAV SHA-256:
`26eab056682e1eeb4787ea2aa3c103f8c3424c1cae61c738d1b90b8e44d04d55`.
Only the readback measurements were retained, in
`tab5-wav-readback-20261127.json` in the session artifacts.

The reference firmware played the file twice through the Tab5 speaker.
The owner heard a low, shrill sound that was not recognizable. The file
readback passed, but acoustic acceptance is still open; a capture with a
known sound is needed to establish where the quality degrades. This test
did not exercise native WAV playback.

## Controlled 440 Hz recording comparison — 2026-11-27

A 48 kHz stereo PCM source with a 440 Hz, one-second tone and leading/trailing
silence was played from the host during recording. The owner confirmed the
source tone was audible and played well.

The installed reference firmware's `rec /sd/MAIA-REF-440-1610.wav 4` returned
`Recorded 0 bytes` and `rec: failed to record audio`; it did not provide a
valid comparison WAV. Log:
`tab5-wav-comparison-reference-20261127-1610.log` in the session artifacts.

The native image completed a four-second recording (`768000` PCM bytes). The
restored reference firmware reported the file as `768044` bytes and its RIFF
header declared the expected PCM length. Short readback windows showed only a
weak peak near 433 Hz (10 Hz analysis resolution) at about `-69.6 dBFS` in the
tone interval, with interval RMS at `-59.6 dBFS` versus `-66.8 dBFS` in the
preceding quiet interval. Despite the audible source, the captured tone was
weak relative to the noise floor, so this is not enough to conclude that the
microphone captured it clearly. The readback measurements are in
`tab5-wav-comparison-native-20261127-1610/readback.json` in the session artifacts.

A repeat with a stronger source exposed native recorder overrun: the queue
reached 56 blocks, a synchronous SD write took `290128 us` (longer than the
queue's nominal 280 ms), and capture stopped at `72960` PCM bytes with error
`-7`. No fatal occurred; the guarded runner restored the original firmware
and verified its SHA-256. Probe report and log:
`tab5-wav-comparison-native-strong-20261127/` in the session artifacts
(`probe_pass=false`, `restore_verified=true`). Thus neither a reference
recording comparison nor a reliable strong-tone native capture was obtained.

## Native WAV queue headroom — 2026-11-28

The ring was extended to 128 blocks (640 ms nominal) without growing the
product's fixed high-SRAM section. The 72-block spill allocation is 69,120
bytes and is acquired before starting capture; failure is returned explicitly
as `MAIA_TAB5_AUDIO_RECORD_MEMORY_ERROR`. Success and failure paths now report
the queue high-water mark and maximum synchronous write duration.

On `/dev/cu.usbmodem1301`, a guarded native probe recorded 4 s to
`/sd/MAIA-WAV-RING-METRICS-20261128.wav` and completed with 768,000 PCM bytes.
The observed queue high-water mark was 7/128 blocks and the longest write was
38,943 us. There was no fatal marker; `probe_pass=true`,
`restore_verified=true`, and the restored factory app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`. The
probe sent cleanup commands for both temporary WAVs and returned to the shell
prompt. Log and report:
`tab5-wav-ring-metrics-20261128/` in the session artifacts.
Tested image SHA-256:
`1ac93627d804b90f5ed825e0b08c66a43a78dd2eae8820a20b9e65d9961ff66e`.

This run did not reproduce the earlier 290 ms SD stall and had no known sound
playing. It validates recording completion and cleanup on this run, not the
queue's full 640 ms tolerance or acoustic quality. The reference recorder's
source now logs its read error and reports zero bytes on failure, but the
legacy ESP-IDF project had not yet been rebuilt or flashed at that point.

### Instrumented reference recorder — 2026-11-28

The ESP-IDF 5.4.2 reference build ran `rec` for a requested 2 s. The ES7210
reported unmute and successful codec open at 17,357 ms. At 18,357 ms the
first 4,096-byte microphone read failed after about 1 s; the codec adapter
reported `-1` and 0 frames.
All 2,101,248 bytes of affected flash sectors matched the pre-test backup on
readback, and the original desktop booted. Serial evidence:
`tab5-reference-rec-20261128-2156/retry-diagnostic.log` in the session artifacts.
The follow-up raw-I2S trace recorded both TX `ESP_ERR_INVALID_STATE` and RX
`ESP_ERR_TIMEOUT` with zero bytes:
`tab5-reference-rec-20261128-2214/diagnostic.log`.

### Reference duplex I2S pending-disable fix — 2026-11-28

A diagnostic TX write during recording also failed immediately with
`ESP_ERR_INVALID_STATE` and 0 bytes. In the shared full-duplex I2S data
interface, closing TX while RX was active defers the TX stop in
`out_disable_pending`; re-enabling TX did not cancel that pending stop. A
later RX close could therefore stop the TX master that supplies shared BCLK
and WS, leaving the following RX capture without DMA data. Clearing the
corresponding pending-disable flag when a channel is enabled fixed the state
transition. The diagnostic logs also retain the raw I2S return codes instead
of exposing only the codec layer's generic `-1`.

The final reference image, with the temporary TX warmup removed, recorded
exactly 384,000 PCM bytes for a 2 s `rec`; no I2S read or write failure was
logged. All 2,101,248 affected flash bytes were restored and compared
byte-for-byte, and the original desktop booted. Build image SHA-256:
`4a9955ecb4e0bd95992a362259c7e605e8efacc032a63e3dad7e47dc76801db3`.
Raw error and final-capture logs:
`tab5-reference-rec-20261128-2214/diagnostic.log` and
`tab5-reference-rec-20261128-2230/diagnostic.log`; restore and boot evidence:
`tab5-reference-rec-20261128-2230/restore.log` and `restore-boot.log` in the
session artifacts. This verifies reference capture recovery, not acoustic
quality; the run used no known sound.

## Native Tab5 ES7210 capture and playback handoff — 2026-11-27

The native driver configures the ES7210 at I2C address `0x40` and receives
four interleaved signed 16-bit TDM slots at a nominal 48 kHz via GPIO28.
RX temporarily drives BCLK/WS/MCLK; stopping capture parks the AHB-DMA
input, restores TX clock routing, and puts the ES7210 in standby. The RX
ring has eight 240-frame blocks (40 ms nominal) in high internal SRAM;
AHB-DMA ownership checks remain enabled. Capture and playback are exclusive.

An early diagnostic at boot measured a 99.3 ms gap between service calls and
reported an RX descriptor fault. The optional diagnostic waits 250 ms before
starting capture to avoid early console contention. A 40 ms ring alone does
not cover that pause; a recorder will need to drain RX independently of file
writes and report overruns.

With `MAIA_DIAGNOSTIC_AUDIO_CAPTURE=ON` and `MAIA_DIAGNOSTIC_AUDIO_PROBE=ON`,
two guarded USB boots each captured 24,000 frames in about 493 ms (largest
service gap 6.01 ms), logged variable samples in all four slots, and completed
the 1 kHz playback probe after capture stopped. Peak-to-peak values by TDM
slot were `339, 17, 341, 143` and `627, 114, 674, 192`. No samples were
printed or saved. The test validates short capture and the handoff back to
playback, not acoustic quality, exact sample clock frequency, or WAV files.

The report (`tab5-es7210-final-20261127/report.json` in the session artifacts)
records `probe_pass=true`, no fatal marker in either boot, and
`restore_verified=true`. Tested image SHA-256:
`310016e73e831dc7ecc83f3131ada8d47ad11d628295cdb8265f0ca6a4c40d53`.
Restored factory app SHA-256:
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The three focused host tests passed. The normal P4 image passed packaging
and structure validation, with no capture probe or RX ring linked.

## Native Tab5 I2S playback and ES8388 startup — 2026-11-26

The native I2S1 TX clock now uses the ESP32-P4 XTAL source (40 MHz), with a
fractional divider for 12.288 MHz MCLK and a 7:1 BCLK divider for stereo
48 kHz/16-bit audio. This matches the ESP-IDF v5.4.2 Tab5 clock-source
configuration; the earlier unsupported source selector left the I2S update
handshake pending.

The focused host tests (`product_touch_test`, `tab5_i2s_tx_test`, and
`tab5_audio_test`) passed, and the diagnostic P4 image passed packaging and
image-structure validation. On `/dev/cu.usbmodem1301`, the guarded hardware
probe completed two boots; both logged
`[AUDIO] ES8388 playback and speaker amp ready` and
`[AUDIO] 1kHz probe tone completed`, with no fatal marker. The probe report
recorded `probe_pass=true` and `restore_verified=true`. The original factory
app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Captures and report are retained at
`/Users/roberto/.copilot/session-state/79e3a5d6-7653-4cda-9830-edbdcc7ecc6a/files/tab5-audio-probe-xtal-20261126/`.

A repeat using the cleaned diagnostic image also completed both boots, with no
fatal marker and verified restoration. Its image SHA-256 was
`343c6e133303bd9037d30b12c8e9532ea0fb2a45ae691b603d8d2caafdfcbd47`;
the report and captures are retained at
`/Users/roberto/.copilot/session-state/79e3a5d6-7653-4cda-9830-edbdcc7ecc6a/files/tab5-audio-probe-repeat-20261126/`.
The user confirmed the 1 kHz tone was audible, validating the speaker output
path. ES7210 microphone capture, WAV/MP3 playback and recording, and a
product boot sound remain open. Temporary register-snapshot and timeout-delay
instrumentation was removed after the first successful probe.

## Native MNM graphics capability gate on Tab5 — 2026-11-23

The native shell previously exposed a fixed framebuffer at `0x48100000`,
outside the qualified PSRAM window at `0x4B800000`, while its drawing callbacks
were null and exclusive-mode acquisition returned success. The shell now
registers no module display table and reports the limitation at boot; the
touch/keyboard input table is still registered. The loader's imported
`fill_rect` wrapper returns `-1` if the display or callback is absent, and
continues forwarding both success and failure results when present. The ESP
display adapter is separate and was not changed.

Before the fix, the native-shell capability and missing-display wrapper tests
failed. Afterward, five focused host tests passed, including LCD-service and
MNM-write regressions; the shell/loader tests also passed in Release with
assertions and under ASan/UBSan. The P4 build and image validation passed.
An isolated snapshot with pinned submodules passed the same five host tests in
Release with `-UNDEBUG` and built a valid 847,088-byte P4 image
(`56b7baa7c1207ff60adedfe27d55db5b426ec47652e3ea002a2605936f9cef49`).
That isolated image was not flashed and lacks the uncommitted cache fix.
With stock Release `-DNDEBUG`, the existing `lcd_output_test` does not compile:
assertions disappear and leave unused parameters/variables under `-Werror`.
The isolated run explicitly retained assertions rather than changing that
pre-existing test.

On one warm-reset ESP32-P4 Tab5 boot over USB, the
[fixture](../../tests/hardware/maia_mnm_graphics_unavailable_probe.c) ran as a
1,748-byte RISC-V module. It checked the null display table, registered input
callbacks and negative `fill_rect` result; it returned zero and the shell
subsequently echoed `MNM_SHELL_ALIVE`. The boot warning and these results were
checked separately from the runner's prompt marker. The probe was transferred
in 32-byte chunks with every chunk and EOF verified, and its temporary file and
new `/sd/tc42h` directory were removed (`MNM_GRAPHICS_CLEAN`).

The protected flash runner observed no fatal marker and verified restoration
of the previous factory-app write. The backed-up app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`,
the tested image was
`1db3dae86cba0b371171eed427cb1b3e3ff78146e476ab14b6190a8bf05b7006`
and the probe module was
`ebd2482c48907e6f057f945851be6c72e958ab7407b9016bf0503f6e5091a81e`.
The image includes earlier uncommitted changes, including instruction-cache
synchronization; no full-flash comparison was made. FAT metadata may have
changed, and the restored firmware synchronizes its desktop module to SD.
The images, runner, input/output, backup, report and restored boot capture are
in [the recovery evidence](../../../maia-rtos-recovery/native-tab5-mnm-graphics-gate-20261123/).

This is a safety gate, not a graphics bridge: `display_sync` is void, modules
that ignore unavailable capabilities can run invisibly, and no native desktop
or SciCalc rendering is established.

```sh
cmake --build /tmp/maia-rtos-battery-host --target native_shell_display_test elf_loader_context_test elf_loader_context_no_tls_test shell_mnm_write_test lcd_output_test -j4
ctest --test-dir /tmp/maia-rtos-battery-host --output-on-failure -R '^(native_shell_display_test|elf_loader_context_test|elf_loader_context_no_tls_test|shell_mnm_write_test|lcd_output_test)$'
cmake --build /tmp/maia-rtos-battery-p4 --target maia_m0_image -j4
```

## MNM shell write callback on Tab5 — 2026-11-23

The shell's `write_fd` returned zero after successful writes because the
remaining count was decremented to zero. It now returns the number of bytes
handed to the callback, or `-1` for invalid input, missing output callbacks,
and observed redirection/pipeline staging failure. Only stdout/stderr and
NUL-free text are supported; a zero-length write to a valid handle succeeds.
Callbacks return `void`, so their physical delivery cannot be confirmed.
See the [current shell contract](../shell/MaiaRTOS_Native_Execution_Architecture.md#54-native-host-abi-v1).

The host regression exercises direct output, chunking, stdout redirection,
stderr, pipeline, missing callbacks, invalid arguments and embedded NUL.
It confirms 65,535 staged bytes succeed, 65,536 fail, and an existing target
is preserved on staging exhaustion. Five focused host tests passed; the write
test also passed in Release with assertions active and under ASan/UBSan.
The P4 `maia_m0_image` build and image-structure validation passed.
An isolated snapshot of the staged source with pinned submodules also passed
the five host tests in Release and built a valid 847,200-byte P4 image
(`85d4ee77d01cb3bda5b506431cbdbd71f3530601d4b1c9cd6efc3060e08ea845`).
That isolated image was not flashed and lacks the uncommitted cache fix.

On one warm-reset ESP32-P4 Tab5 boot over USB, the
[fixture](../../tests/hardware/maia_mnm_write_probe.c) executed as a 1,836-byte
RISC-V module. It checked a 138-byte stdout return, stderr, invalid handles,
embedded NUL, null buffers and oversized length, then returned zero. A second
execution redirected stdout; stderr remained in the capture, and the 138-byte
file and EOF were verified by reading them back. The module was transferred in
32-byte chunks with every chunk and EOF checked. The test removed its files
and newly created `/sd/tc42g` directory (`MNM_WRITE_CLEAN`); FAT metadata may
have changed.

The protected flash runner observed no fatal marker and verified restoration
of the previous factory-app write. The backed-up app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`,
the tested image was
`cc1e7484c84787d0b7276ae591980ff2347942769f77e23536c54b381ace4aa6`
and the module was
`7192ffc3072e6d189d6c24cd53b05c72b69f66ec31a069d7a00f71f2d414937a`.
The image includes earlier uncommitted work, including instruction-cache
synchronization; no full-flash comparison was made. The restored firmware's
boot log shows it synchronized its desktop module to the SD card.
The images, runner, input/output, backup, report and restored boot capture are
in [the recovery evidence](../../../maia-rtos-recovery/native-tab5-mnm-write-20261123/).
This smoke does not qualify binary output, physical serial reliability, native
desktop rendering or SciCalc.

```sh
cmake --build /tmp/maia-rtos-battery-host --target shell_mnm_write_test shell_mnm_sleep_test elf_loader_context_test elf_loader_context_no_tls_test shell_expr_control_test -j4
ctest --test-dir /tmp/maia-rtos-battery-host --output-on-failure -R '^(shell_mnm_write_test|shell_mnm_sleep_test|elf_loader_context_test|elf_loader_context_no_tls_test|shell_expr_control_test)$'
cmake --build /tmp/maia-rtos-battery-p4 --target maia_m0_image -j4
```

## Nested MNM host context on Tab5 — 2026-11-23

The loader now sets the wrappers' active host only while invoking a module
entry and restores the previous host on return. Validation failures no longer
replace it. The native build with `MAIA_ENABLE_COMPILER_TLS=1` stores the
pointer in static task TLS; the non-TLS and ESP fallback is global. All
concurrent loader invocations still require caller serialization; neither this
change nor the test claims that the loader or shell is generally reentrant.
Nonlocal exits from a module are unsupported.

On macOS, `elf_loader_context_test` and `elf_loader_context_no_tls_test`
passed for invalid ELF and synchronous nesting with distinct host tables.
Only the TLS variant interleaves two host threads. Successful nesting in
these tests invokes the internal entry helper directly, whereas the invalid
ELF case exercises `mnm_load_and_run`. Both variants passed ASan/UBSan, and
both plus `shell_mnm_sleep_test` passed a Release build with assertions
retained. A deliberately global-pointer mutant failed the isolation
assertion. The public loader header compiled as C11 and C++98. The P4
`maia_m0_image` target built; `riscv32-esp-elf-readelf -sW` showed
`s_active_host` as a local, four-byte TLS symbol.

On one warm-reset ESP32-P4 Tab5 boot over `/dev/cu.usbmodem1301`, the C fixture
`tests/hardware/maia_mnm_nested_probe.c` executed as a 2,024-byte RISC-V
module. It used the real shell callback to run the embedded `hello` module,
checked its return code 42, then ran a one-byte invalid ELF and checked the
validation error. Calls to `millis`/`delay_ms` before and after those operations
each satisfied the smoke-test window of 95–5,000 ms for a requested 100 ms.
The parent returned 77 (`0x4D`). These checks are encoded in the fixture; the
inner output is diverted to the parent rather than printed in the capture.
The two real host tables use the same callback functions, so the hardware
smoke is not a distinct-host identity or task-isolation proof.

The module was transferred in 32-byte chunks and verified by reading each
chunk and EOF back before execution; the invalid fixture was read back too.
The test created `/sd/tc42f` only after successful `mkdir`, then removed both
files and the empty directory (`MNM_CONTEXT_CLEAN`). FAT metadata may have
changed. A prior attempt timed out after reopening the serial port following
the native prompt, before confirming directory creation; it restored the
application. The successful attempt kept one serial connection and confirmed
that `/sd/tc42e` from the first attempt was absent.

The protected flash runner reported no fatal marker and verified the restored
factory-app write. The backed-up app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`;
the tested image was
`386761ccde44636cba5b7dbd2456bba864e9d4e90f2929e26bca97f41b840713`
and the probe module was
`9ff0931b09768398774f201cef8c39673aa5895d235351aa18272f7b0244972e`.
The image included earlier uncommitted work, including native instruction-cache
synchronization; no full-flash comparison was made.
The image, module, interactive driver, input/output, backup, report and restored
boot capture are in
`../../../maia-rtos-recovery/native-tab5-mnm-context-retry-20261123/`;
the failed attempt is in
`../../../maia-rtos-recovery/native-tab5-mnm-context-20261123/`.

Focused host validation:

```sh
cmake --build /tmp/maia-rtos-battery-host --target elf_loader_context_test elf_loader_context_no_tls_test shell_mnm_sleep_test tls_runtime_test newlib_syscalls_test -j4
ctest --test-dir /tmp/maia-rtos-battery-host --output-on-failure -R '^(elf_loader_context_test|elf_loader_context_no_tls_test|shell_mnm_sleep_test|tls_runtime_test|newlib_syscalls_test)$'
cmake --build /tmp/maia-rtos-battery-p4 --target maia_m0_image -j4
```

Result: 5/5 focused host tests and P4 build PASS. This does not qualify desktop,
graphics, multi-task loader execution, complete shell nesting or timing bounds.
An isolated snapshot of the staged source, with the three pinned submodules,
also passed these 5 host tests in Release and built a valid 847,184-byte P4
image with `s_active_host` in TLS. That isolated image was not flashed and
does not include the earlier uncommitted cache-synchronization work.

## Native MNM scheduler delay on Tab5 — 2026-11-23

In the current native worktree, the shell's MNM `sleep_ms` callback now uses
the existing Newlib `nanosleep` and MaiaRTOS task delay instead of returning
immediately. It returns Newlib failures to the MNM caller; zero duration
returns immediately without yielding. The native syscall requires a running
task for positive delays and rejects durations above `INT32_MAX` milliseconds.
The existing MaiaScript `delay_ms` wrapper returns `void` and cannot report
the callback's error.

On one warm-reset ESP32-P4 Tab5 boot over `/dev/cu.usbmodem1301`, the source
in `tests/hardware/maia_mnm_sleep_probe.ms` was entered in a newly created
directory, compiled on-device and executed as an MNM module. It requested
300 ms via `delay_ms` and returned the `millis()` difference: **309 ms**
(`0x135`). The creation was guarded by `mkdir` and `cd`; after the run,
removal of both files and the empty directory produced `SLEEP_PROBE_CLEAN`.
The card was not formatted, although FAT metadata may have changed.

The protected flash runner observed `msh>` with no fatal marker and restored
the previous factory app, with esptool's write hash verification and backed-up
app SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The tested image SHA-256 was
`b2091a1d4388a3cdb076cebe170d2fe205e65830f403b2c1f31bd18f1c834105`.
The exact serial input, output, backup and report are in
`../../../maia-rtos-recovery/native-tab5-mnm-sleep-20261123/`. The command's
309 ms result and cleanup marker were checked separately from `probe_pass`;
no full-flash comparison was made. This single measurement is not a latency
or real-time bound and does not qualify desktop rendering.

The hardware image included earlier uncommitted work in the local worktree.
An independent snapshot of the staged commit, using the pinned local regex
and glob submodules, also passed the three host tests and built a valid P4
image (847,184 bytes); that separate image was not flashed.

Validation commands used the existing configured build directories:

```sh
cmake --build /tmp/maia-rtos-battery-host --target shell_mnm_sleep_test newlib_syscalls_test shell_expr_control_test -j4
ctest --test-dir /tmp/maia-rtos-battery-host --output-on-failure -R '^(shell_mnm_sleep_test|newlib_syscalls_test|shell_expr_control_test)$'
cmake --build /tmp/maia-rtos-battery-p4 --target maia_m0_image -j4
```

## Tab5 battery read and shared-I2C contention — 2026-11-23

- The read-only `battery` command obtains bus voltage from INA226 `0x41` and
  reads Input Status `0x0F` from expander `0x44`, pin P6. The output is
  `Monitor bus=7987 mV, IP2326 charge signal=LOW (raw; no SOC percent)`.
  This does not establish charge-signal polarity or battery state-of-charge.
- The first USB attempt encountered shared-bus `MAIA_I2C_BUSY`. Read-only
  shell commands now retry that result at most twice after yielding; they do
  not retry wire errors. A subsequent probe completed the battery read without
  a touch failure message. The touch service retains its last valid snapshot
  on BUSY without refreshing its timestamp; the existing age timeout still
  applies. The product suppresses BUSY as a failure even before the first
  valid report.
- Six focused host tests passed: touch input, battery, PI4IOE5V6408, INA226,
  RX8130 and I2C bus. The runner reported `probe_pass=true` and
  `restore_verified=true`, restoring the original application with SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  [Report](../../../maia-rtos-recovery/native-tab5-battery-touch-busy-final-20261123/report.json)
  and [probe log](../../../maia-rtos-recovery/native-tab5-battery-touch-busy-final-20261123/probe-boot-1.log).

## Native MaiaRTOS Tab5 power-off — 2026-11-23

- Native `poweroff` pulses PI4IOE5V6408 `0x44` P4 high/low three times (100 ms
  each) over the shared System I2C bus, ported from the M5Stack BSP
  `bsp_generate_poweroff_signal()`; backlight is turned off first.
- On hardware with USB attached, the shell printed `Powering off...`, the USB
  serial port disappeared and the owner confirmed the device was off. The
  automatic restore therefore failed as expected; after the owner powered the
  device on, the backed-up app was written manually ("Hash of data verified",
  SHA-256 `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`)
  and the captured boot reached the desktop.
  [Probe log](../../../maia-rtos-recovery/native-tab5-poweroff-20261123/probe-boot-1.log),
  [manual restore](../../../maia-rtos-recovery/native-tab5-poweroff-20261123/restore-manual.log),
  [restore boot](../../../maia-rtos-recovery/native-tab5-poweroff-20261123/restore-boot.log).

## Native BMI270 identification, initialization and sampling — 2026-11-23

- `imu id` reads only register `CHIP_ID` (`0x00`) at BMI270 I2C address `0x68`
  through the shared native System I2C bus. No sensor configuration or register
  writes occur in this probe; on Tab5 it returned `0x24`.
- Host test `tab5_bmi270_test` passed for expected ID `0x24`, unexpected ID,
  BUSY propagation, unchanged output on I2C failure and zero writes. On Tab5,
  `imu init` loaded the Bosch configuration and enabled accelerometer/gyroscope
  at 200 Hz (±4 g / ±1000 dps); `imu read` returned raw values
  `accel=(7593,5,-2916)`, `gyro=(3,-1,-3)` while stationary.
- Focused host tests `tab5_bmi270_test`, `i2c_bus_test` and `i2c_bitbang_test`
  passed; the `maia_m0_image` target built successfully.
- The runner reported `probe_pass=true` and `restore_verified=true`, restoring
  the original application with SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  [Report](../../../maia-rtos-recovery/native-tab5-bmi270-id-20261123/report.json)
  and [ID probe log](../../../maia-rtos-recovery/native-tab5-bmi270-id-20261123/probe-boot-1.log).
  [Init/read report](../../../maia-rtos-recovery/native-tab5-bmi270-clean-init-read-20261123/report.json)
  and [init/read log](../../../maia-rtos-recovery/native-tab5-bmi270-clean-init-read-20261123/probe-boot-1.log).

## Native MaiaRTOS Tab5 backlight control — 2026-11-23

- Over the USB shell, `backlight 50` reported success. Read-only inspection
  returned `LEDC_CH1_DUTY` `0x00001FF0` at `0x500D301C` and GPIO22 output
  selector `0x0000007F` at `0x500E05B0` (LEDC).
- `backlight 100` reported success and switched GPIO22 back to GPIO output:
  `GPIO_OUT` at `0x500E0004` was `0x00400003` (bit 22 high), and the GPIO22
  output selector was `0x00000100`. The check changes brightness only through
  the shell API; register inspection is read-only.
- Visual sweep `100→75→50→25→5→0→100` (5 s per step) was confirmed by the
  owner ("Brilho funcionou."), with the original application restored and
  verified. [Report](../../../maia-rtos-recovery/native-tab5-backlight-visual-20261123/report.json).
- The recovery runner reported `probe_pass=true` and `restore_verified=true`,
  restoring the original application with SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  [Report](../../../maia-rtos-recovery/native-tab5-backlight-20261123/report.json),
  [probe log](../../../maia-rtos-recovery/native-tab5-backlight-20261123/probe-boot-1.log),
  and [restore log](../../../maia-rtos-recovery/native-tab5-backlight-20261123/restore-boot.log).

## RX8130CE read-only calendar service — implementation, 2026-11-23

- Primary component reference: Epson [RX8130CE datasheet](https://download.epsondevice.com/td/pdf/app/RX8130CE_en.pdf),
  document ETM50E-10, revision 2026-01-30. Register table (p. 22) places
  seconds through year at `0x10..0x16` and VLF at bit 1 of `0x1D`.
  Clock/calendar behavior (pp. 25-26) specifies BCD seconds/minutes/hours,
  one-hot weekday, BCD day/month/year and a calendar snapshot during continuous
  access. A set VLF reports data loss; the implementation reports that state
  without clearing flags or writing any RTC register.
- The native service uses the managed Tab5 System I2C bus at 7-bit address
  `0x32`, shares ownership with touch, and propagates I2C failures. Host tests
  cover a valid leap-day reading, invalid BCD/calendar/weekday, VLF, NACK and
  timeout; failed reads leave the caller's output unchanged.
- The `rtc` shell command is read-only. P4 image build and targeted host test
  passed. On Tab5, USB command output was
  `rtc: invalid data (raw=47 45 16 0C 28 00 00 flags=25)`: month is zero and
  weekday `0x0C` has multiple bits set; VLF bit 1 is clear. The service
  correctly rejected the calendar and made no writes.
- The recovery runner reports `probe_pass=true` and `restore_verified=true`;
  it restored the original application with SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  [Report](../../../maia-rtos-recovery/native-rtc-rx8130-raw-20261123/report.json),
  [probe log](../../../maia-rtos-recovery/native-rtc-rx8130-raw-20261123/probe-boot-1.log),
  and [restore log](../../../maia-rtos-recovery/native-rtc-rx8130-raw-20261123/restore-boot.log).
- Valid physical date/time remains unverified. Do not initialize or alter the
  RTC until an authoritative time source/value is agreed.

## Native Tab5 A164 keyboard input — 2026-11-23

- The native product identified the physical A164 keyboard coprocessor as
  firmware `0x01` at address `0x6D` on ExtI2C GPIO0/1. During the USB recovery
  run, the physical keyboard entered `ls` and `pwd` at the native MaiaShell;
  their output appeared as `Directory of /` and `/`. This confirms character
  input and Enter delivery through the native console.
- A typed character sample also reached the shell. Arrow keys currently arrive
  as literal `[A`/`[B`/`[D` text and are not handled as line-edit/history
  controls; that remains a shell UX limitation. This run validates the A164,
  not the alternate TCA8418 path.
- The runner reported `probe_pass=true` and `restore_verified=true`, restoring
  the original application with SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  [Report](../../../maia-rtos-recovery/native-keyboard-a164-live-20261123/report.json),
  [probe log](../../../maia-rtos-recovery/native-keyboard-a164-live-20261123/probe-boot-1.log),
  and [restore log](../../../maia-rtos-recovery/native-keyboard-a164-live-20261123/restore-boot.log).

## PSRAM startup closure resident in internal SRAM — 2026-11-18

- `flash_product.ld` now collects the selected PSRAM boot, clock, supply,
  MPLL, array, mode, snapshot and window code plus constants into
  `.maia_psram_iram` at `0x4ff00000`. Linker assertions check the critical
  entry points, and `NOCROSSREFS_TO` rejects relocations from that section to
  flash text or rodata. Disassembly confirms that the remaining indirect
  cache calls target ROM (`0x4fc...`); direct calls stay in SRAM.
- The generated ELF has separate RX code and RW BSS/stack program headers
  (no RWX segment). `maia_f0_kernel_psram_probe_image` built a valid 79,600-byte
  app image with four records, including the 0x3710-byte IRAM segment at
  `0x4ff00000`; image SHA-256:
  `5f447bff77ccab515a29619a999515e1729cad86162f5518871af0eac688644a`.
- On Tab5 ESP32-P4 v1.3, the recovery runner wrote the image at `0x10000`,
  observed `MAIA_F0_SRAM_HEAP_PASS`, the read-only PSRAM snapshot
  (`result=0`, 54 controller samples), and `MAIA_NATIVE_PREEMPT_PASS`
  (250 timer IRQs, 251 switches). It restored and verified the factory app;
  the restore capture loaded the MaiaOS desktop and Notes app. The factory
  backup SHA-256 is
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Exact image, backup, report and logs are in
  `maia-rtos-recovery/native-f0-psram-iram-20261118-084629/`.
- Host CTest passed 78/78. This warm-reset probe verifies image acceptance and
  loading of the SRAM segment; it does not call the PSRAM startup routines,
  validate cold startup, access the PSRAM array, or qualify a product linker
  or PSRAM heap. Those remain open.

## Flash-XIP product-layout baseline — 2026-11-18

Primary references: Espressif ESP-IDF v5.4.2 second-stage
[boot flow](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-guides/startup.html#second-stage-bootloader),
[application image format](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/system/app_image_format.html#application-description),
and pinned source revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:
[P4 memory linker template](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_system/ld/esp32p4/memory.ld.in),
[P4 section template](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_system/ld/esp32p4/sections.ld.in),
the [P4 SoC memory map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/soc.h),
and [shared D/I image loader](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_utility.c).

- `boards/m5stack/tab5/flash_product.ld` applies the pinned IROM/DROM image
  structure to the scheduler/heap diagnostic. The descriptor is first in DROM;
  initialized image data, BSS and boot stack stay in the validated low-SRAM
  window. Linker assertions bound the entry, descriptor and stack.
- The script exports `__maia_psram_window_start/end` as absolute symbols for the
  previously qualified CPU window `0x4b800000..0x4ba00000`
  ([native PSRAM window audit](../audits/native-psram-window.md)). These symbols
  create no section or load segment. The heap is not registered, and the linker
  does not place code/data in PSRAM; cold startup and full-product IRAM closure
  remain unqualified.
- Standalone GCC 14.2 and esptool 4.12.0 produced an 80,080-byte app image.
  `f0_flash_image_test.py --sram-window 0x4FF00000:0x4FF28000` passed; image
  inspection found two mapped records plus the reserved padding record, entry
  `0x40000020`, descriptor `0x40010020`, valid checksum/hash. ELF symbols:
  BSS `0x4ff00000..0x4ff056c0`, stack
  `0x4ff056c0..0x4ff096c0`, PSRAM window symbols as above. Image SHA-256:
  `3aa5179dd6a5c8e95daee485571353edf7cfa2f70bd10b6bd22ee34709deeff4`.
- On Tab5 ESP32-P4 v1.3, the existing recovery runner backed up and validated
  the factory app, wrote the probe at `0x10000`, captured
  `MAIA_F0_SRAM_HEAP_PASS` and `MAIA_NATIVE_PREEMPT_PASS` (250 timer IRQs,
  251 switches), then restored the app with esptool hash verification. The
  restore capture shows the MaiaOS desktop module and wallpaper loaded.
  This is a warm RTS reset test; it does not qualify cold PSRAM startup or
  PSRAM array access. Exact image (`flash-probe.bin`), report, backup and
  boot captures are in `maia-rtos-recovery/native-f0-product-linker-20261118/`.

## ESP-IDF second-stage image and offline native probe — 2026-11-17

Primary references: Espressif ESP-IDF Programming Guide
[second-stage boot flow](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-guides/startup.html#second-stage-bootloader)
and [application image format](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/system/app_image_format.html#application-description),
plus the repository's pinned ESP-IDF v5.4.2 source revision
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`.

- The P4 source linker template selects `0x40000020` for flash-mapped IROM
  and DROM when PSRAM code/rodata mapping is disabled. The `0x20` offset
  satisfies the 64 KiB flash-MMU page alignment with the image header and
  segment header. Its `.flash_rodata_dummy` reserves the DROM page after the
  text section, then puts `esp_app_desc_t` first in `.flash.appdesc`.
  References: [memory.ld.in](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_system/ld/esp32p4/memory.ld.in)
  and [sections.ld.in](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_system/ld/esp32p4/sections.ld.in).
- P4 uses a shared D/I virtual address window (`0x40000000..0x44000000`).
  The pinned bootloader expects exactly two flash/PSRAM mapped segments in
  that window. It also treats addresses below `0x10000000` as reserved
  non-loaded blocks, including the image `PADDING` block.
  References: [P4 memory map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/soc.h),
  [shared D/I loader](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_utility.c),
  and [reserved-segment handling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/esp_image_format.c).
- The checked-in Tab5 build configuration still maps code and constants to
  PSRAM (`CONFIG_SPIRAM_FETCH_INSTRUCTIONS=y`,
  `CONFIG_SPIRAM_RODATA=y`, 64 KiB MMU pages). The local
  `platforms/tab5/build/m5stack_tab5.bin` artifact is 2,092,288 bytes with
  eight segments, entry `0x4ff003fe`, and its mapped code/descriptor use
  `0x48000020` / `0x48130020`. This is a local build artifact, not a readback
  of the connected device and not a direct-flash native image.
- Project configuration, not verified physical flash contents:
  `partitions.csv` places the factory app at `0x10000` with size `10M`;
  `sdkconfig` sets the partition table offset to `0x8000`, DIO/80 MHz/16 MB
  image settings, and the 64 KiB MMU page size.
- The new C-only `maia_f0_flash_probe_image` target was built offline with
  GCC `esp-14.2.0_20241119` and esptool 4.12.0. Its 66,192-byte candidate has
  three image records: the descriptor starts at DROM `0x40010020`, a
  reserved address-zero `PADDING` record, and the second shared D/I mapping
  at `0x40000020`, which contains the entry point. `image_info` reports a
  valid checksum and validation hash
  `6bcf9958a74e79a23e173e30d99fb55e127b26f496cdb23a01ade08554895029`
  (file SHA-256 `c29163763556f391edd59277af7992c27d84b2db09cb1d47f1f90b5c8e3ca3a6`).
  The header carries chip ID 18 and an unrestricted chip-revision range.
  The Python validator checks the header, descriptor, entry point, exactly
  two mapped segments, and 64 KiB MMU alignment; malformed descriptor,
  extra-mapping and alignment cases are rejected. The probe ELF has no
  undefined symbols and no FreeRTOS/ESP-IDF runtime symbols.
- Use esptool's default section-based `elf2image` packaging. `--use_segments`
  is unsuitable for this linker layout because the ELF's NOLOAD DROM
  reservation produces overlapping program-header address ranges; the
  generated image's two mapped records follow the pinned bootloader's shared
  D/I format.

Device run, 2026-11-17 (`tests/hardware/run_f0_flash_probe.py`, ESP32-P4
v1.3, `/dev/cu.usbmodem1301`):

- Readback of the factory app at `0x10000` validated (2,093,696 bytes) and is
  byte-identical to the preserved `bf044d3` `m5stack_tab5.bin`.
- After writing the probe with esptool verification and an RTS reset, the
  installed bootloader (`ESP-IDF v5.4.2-dirty`, built Nov 10 2026) printed the
  partition table (nvs `0x9000`, phy_init `0xf000`, factory `0x10000` size
  `0xa00000`, then two data partitions), mapped `paddr 0x10020 → 0x40010020`
  and `paddr 0x20020 → 0x40000020`, did not load the padding record, reported
  "Loaded app from partition at offset 0x10000", and the probe printed
  `MAIA_F0_FLASH_PROBE` over USB Serial/JTAG.
- The probe clears `USB_UART_CHIP_RST_DIS` (set by `maia_soc_early_init`), so
  host RTS reset still works from a flash-resident native image.
- The backup was written back and verified; the restored firmware reached the
  desktop and `notes.mobj`, confirmed by `maia.py info`.
- Logs, readback and report: `maia-rtos-recovery/native-f0-flash-probe-20261117-215248/`.

This proves second-stage bootloader acceptance and execution of a minimal
native image from flash (warm, after RTS reset). It does not cover the product
image, PSRAM, cold power-on or repeated boots; those remain under UQ-016.

## Flash-mapped kernel, tasks and PSRAM-controller snapshot — 2026-11-17

The `maia_f0_kernel_psram_probe_image` target reuses the native scheduler
preemption workload and adds the existing read-only PSRAM snapshot. Its
83,376-byte image has entry and executable code at IROM `0x40000020`,
app descriptor/constants at DROM `0x40010020`, and exactly two mapped D/I
segments. The kernel scheduler, SYSTIMER path, both task workers and entry
resolve into IROM. BSS ends at `0x4ff04650`; the 16 KiB boot stack ends at
`0x4ff08650`, within the linker-bounded SRAM range
`0x4ff00000..0x4ff28000`. ELF audit found no undefined symbols or FreeRTOS/
ESP-IDF runtime references.

Device run (ESP32-P4 v1.3, `/dev/cu.usbmodem1301`): after a verified factory-app
backup, the image was written at `0x10000` and booted by the installed second
stage. UART reported `MAIA_F0_PSRAM_STATE result=0 roots_valid=1
controller_samples=54`; this means the 27 whitelisted controller registers
matched across two read-only passes and the nine roots remained stable. It did
not initialize PSRAM, test its array, establish usable capacity or prove cold
startup. The kernel then recorded 250 real SYSTIMER IRQs/ticks, 251 task
switches, progress by both workers, zero register errors, zero IRQ-stack errors
and `MAIA_NATIVE_PREEMPT_PASS`.

The original factory app was rewritten and verified. Its SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`
matches the previous recovery image; `maia.py info` and serial output confirmed
desktop, wallpaper and `notes.mobj` restored. Full capture/readback/report:
`maia-rtos-recovery/native-f0-kernel-psram-flash-20261117-220134/`; the exact
flashed artifact is saved there as `flash-probe.bin`.

This demonstrates flash XIP for the native scheduler and task code with working
SRAM state/stack on this warm boot. Product linker/heaps, native cold PSRAM
initialization and PSRAM memory allocation/access remain unverified.

## Multi-region SRAM heap under flash XIP — 2026-11-18

The flash probe now links `kernel/kmem.c` and tests the public region allocator
against two disjoint 2 KiB pools in SRAM. The 85,008-byte image SHA-256 is
`72198537e34c141beb6c934686381d0ac5da3c9e6d0fa44d317a9ca79553e908`.
Both pools are in BSS at `0x4ff046c0..0x4ff056c0`; the 16 KiB boot stack ends at
`0x4ff096c0`, within the existing 160 KiB linker bound.

On the Tab5 the probe reported `MAIA_F0_SRAM_HEAP_PASS`: a 64-byte-aligned
allocation succeeded in pool 1, an 1,800-byte allocation was served from pool 2,
both frees succeeded, and aggregate `used_bytes` returned to zero with
`free_bytes == total_bytes`. It then passed the read-only PSRAM-controller
snapshot and the existing 250-tick/two-worker scheduler test. The app backup was
verified and restored; desktop and `notes.mobj` returned. Exact binary and logs:
`maia-rtos-recovery/native-f0-multiheap-flash-20261118-080619/`.

This qualifies allocator use over multiple SRAM regions only. It does not add a
PSRAM pool, prove allocator concurrency, or establish PSRAM initialization,
capacity or array access. `maia_mem_add_region` must receive only an exclusive,
already initialized and mapped pool; caller serialization remains required.

## Notification-driven native TX worker — 2026-11-11

Reuses the verified queue, notification/ECALL, SYSTIMER/CLIC and USB TX paths;
no new MMIO, pinout or display initialization fact. Rev-v1.3 RAM evidence:
80 intact payload records/3840 bytes, 302 real IRQs, stable TX polls/run_ticks
through 20 initial and 21 final quiet IRQ observations, then one actual record
published in IRQ context wakes the owner and is captured by the host. BUSY
uses finite retries (240 timeouts); empty queue uses an indefinite kernel wait.
This does not establish a USB TX-ready IRQ, SMP, power/WCET bounds, reconnect
or panel/DMA correctness. [Exact logs and limits](../audits/native-tx-worker-notifications.md).

## Native task notification waits — 2026-11-11

Uses the already verified MIE exclusion, M-mode ECALL/context restore and
SYSTIMER/CLIC IRQ. No new MMIO, route, pinout, clock or display configuration.
Kernel stores completion in TCB and writes a0 only after validating the saved
frame. Rev-v1.3 RAM workload passes 40 rounds/282 waits/80 timeouts, 750 real IRQs,
520 blocked-state observations and 750 rejected IRQ-context waits; idle runs.
FP/mixed lifecycle and exact-PC illegal16 regressions pass. This does not prove
SMP, arbitrary driver IRQ routing, power/WCET bounds or panel/DMA correctness.
[Raw logs, API, race ordering and limits](../audits/native-task-notifications.md).

## Native serial output ownership — 2026-11-11

Reuses EP1/EP1_CONF WR_DONE[0] and SERIAL_IN_EP_DATA_FREE[1], plus UART0
STATUS TXFIFO_CNT[23:16]. Primary SDK register definitions, commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` (v5.4.2 checkout), sections
[USB_SERIAL_JTAG_EP1_CONF_REG / WR_DONE / SERIAL_IN_EP_DATA_FREE](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/usb_serial_jtag_reg.h)
and [UART_STATUS_REG / TXFIFO_CNT](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/uart_reg.h).
These definitions were read locally, not compiled/imported. No new MMIO or pins.
32-byte USB watermark is software policy; UART threshold 120 is inherited
conservative policy. Actual rev-v1.3 RAM USB capture: 80 intact ordered records,
3840 bytes, 260 real IRQs, 344 FULL and 239 BUSY events with correct resume.
This does not establish physical reconnect/UART, SMP or a time bound.
[Exact captures, reproduction and limitations](../audits/native-serial-output.md).

## Native serial input ownership — 2026-11-11

RX reuses existing USB-Serial/JTAG EP1 availability bit2 and data register,
then UART0 STATUS RXFIFO_CNT[7:0] and FIFO. Primary register definitions at SDK
commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` (v5.4.2 checkout), sections
[USB_SERIAL_JTAG_EP1_CONF_REG / SERIAL_OUT_EP_DATA_AVAIL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/usb_serial_jtag_reg.h)
and [UART_STATUS_REG / RXFIFO_CNT](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/uart_reg.h).
Local reference headers match this commit (no diff); read only, no SDK header
or runtime linked. Software ownership/batching does not introduce new MMIO.
Actual rev-v1.3 USB RAM test: all 256 byte values in order, full queue observed,
317 real IRQs and zero errors. UART physical wiring/traffic is not revalidated;
its fallback is host-model evidence only. [Capture, initial test failure and
limits](../audits/native-serial-input.md).

## Native queue task/IRQ exclusion — 2026-11-11

Uses the existing single-core CSR MIE exclusion and validated SYSTIMER/CLIC path;
no new MMIO, pin, clock or boot claim. References remain the local-exclusion and
timer/context sections below. The RAM-only diagnostic checks real C IRQ-stack
SP and MIE preservation while a timer-IRQ producer shares a copying queue with
task producers/consumer. Final result: 253 real IRQs, 688 intact ordered packets,
zero errors. This is not an SMP, blocking-wait, driver-equivalence or latency
bound claim. [Exact workload, initial failure, logs and recovery](../audits/native-driver-queues.md).

## Native stack entry protection — 2026-11-11

Primary references: [ESP32-P4 rev-v1.3 TRM Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
register 1.11 p.72 (`mscratch`, CSR 0x340 R/W), and
[RISC-V Privileged ISA 20240411, Machine Scratch Register](https://docs.riscv.org/reference/isa/v20240411/_attachments/riscv-privileged.pdf),
section 3.1.13. Scratch CSR swapping provides initial working registers without
writing through the interrupted SP. All metadata layouts, guard patterns and
IRQ/emergency buffers here are project software, not invented MMIO addresses.
Boot bounds come from the existing linker __stack_bottom/__stack_top symbols.
Single-core/non-nested only; this does not establish SMP or memory isolation.
Actual rev-v1.3 RAM evidence: seven bad-stack injections stop on the emergency
stack with exact ELF cause/PC and expected guard/SP; normal lifecycle/integer
and idle handlers independently observe their C SP within the IRQ buffer.
See [stack protection report and raw logs](../audits/native-stack-protection.md)
for final counts, negative tests, recovery and limitations.


## Internal idle and WFI diagnostic — 2026-11-11

Uses the already verified timer/CLIC and M-mode context-return paths. Standard
instruction reference: [RISC-V privileged ISA,20240411, Machine ISA: Wait for Interrupt](https://docs.riscv.org/reference/isa/v20240411/_attachments/riscv-privileged.pdf).
The private idle context keeps MIE enabled, FS off, and uses WFI rather than
reviving blocked/exited applications. The architecture wait hook is instrumented
only in the RAM diagnostic to inspect coherent idle/task/IRQ snapshots before
the same WFI instruction. No interrupt, tick or application wake is synthesized.
No power-saving/latency claim is inferred: WFI may return spuriously.


## Scheduler local exclusion and transactional task traps — 2026-11-11

Primary ISA reference: [Zicsr v2.0, CSR Instructions](https://docs.riscv.org/reference/isa/unpriv/zicsr.html)
(20260120 ISA library), atomic CSRRC[I] read/clear and CSRRS[I] set semantics;
rev-v1.3 TRM mstatus p.68–69 defines MIE bit3. Local critical sections retain
only the old MIE bit and restore it, including nested already-disabled callers.
Compiler memory clobbers bracket accesses. This is single-core exclusion,
not an SMP/DMA/cache synchronization claim. No new MMIO register is introduced.
Dedicated project-owned delay/exit ECALL labels let dispatch commit the state
transition after the trap frame is saved, while IRQs are disabled. The raw
cause/return validation and real timer accounting remain unchanged.


## Controlled fatal traps — 2026-11-11

Primary references: [RISC-V unprivileged ISA, 20240411, C v2.0 sections26.5.4/26.5.6](https://docs.riscv.org/reference/isa/v20240411/_attachments/riscv-unprivileged.pdf)
define all-zero16-bit illegal and C.EBREAK; the already cited rev-v1.3 TRM
register1.13 p.73 defines illegal instruction cause2 and breakpoint cause3,
with mepc/mtval retaining trap details. The controlled32-bit fault writes the
read-only cycle CSR (`CSRRW x0,cycle,x0`), addressed in the ISA CSR-access rules
and the rev-v1.3 CSR summary (p.65: cycle 0xC00 is read-only). Fault-PC labels are deliberately halfword aligned.
The USB fatal sink uses only previously verified USB-Serial/JTAG registers,
with bounded polling/byte count and no display callbacks, heap or scheduler.
Old behavior on hardware prints FAULT_RESUMED after illegal16; the fixed path
reports raw cause/original halfword PC/value/sp and halts, verified by exact
PC comparison to the matching ELF symbol. See [fatal-trap report](../audits/native-fatal-traps.md)
for actual captures, expected failures, hardware scope and reset recovery.


## Mixed FS-state and scheduler diagnostic — 2026-11-11

Uses the previously cited rev-v1.3 mstatus.FS/CLIC references and verified
32-bit M-mode ecall path. No new MMIO or peripheral protocol. Test-only profile
`MAIA_NATIVE_PROBE_MIXED` combines two FP sentinel tasks with a higher-priority
integer task that clears FS, yields while ready, then sleeps two real ticks.
Expected invariants: no lower-priority work while high task yields ready; no
early wake; both lower tasks progress while it sleeps; FS remains off across
switch/ISR paths. Live FP/integer sentinels also span explicit ecalls. Real
IRQ/tick counters are still required; ecalls are reported separately.
Before correction, the probe reached250IRQs but failed with active MIL=0x3f
while a normal task was executing (`mcause=0x0800000b`). The previously cited
fresh-frame INT behavior also applies to saved ecall frames restored from a
timer ISR. The saved return frame now sets INT=1 while preserving saved MPIL;
the raw cause is passed separately to dispatch/statistics before normalization.
No synthetic IRQ/tick is recorded. Final hardware results are required below.


## RV32F context experiment — 2026-11-11

Primary source: [ESP32-P4 Chip Revision v1.3 TRM, Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
section 1.6.3, p.95: 32 single-precision FP registers and manual enablement via
mstatus.FS; FP instructions/CSRs fault with FS off. Register 1.38, p.82: fcsr
contains rounding mode and exception flags. mstatus FS descriptions are on p.68.
The opt-in RAM probe compiles RV32IMAFC/ILP32F (single-precision hardware ABI),
seeds all FP registers with task-distinct bit patterns and fcsr with distinct
legal rounding modes/flags, and checks them before calling C. A separate C
translation unit exercises actual float arguments/result (`2.0f+3.0f`).
Before adding FP context, the hardware test failed after three IRQs with f0
cross-task contamination (`reg=256 expected=1073742080 actual=1056964864`).
The independently authored 272-byte frame preserves all 32 registers plus fcsr.
Two final RV32F runs and an integer-profile regression each pass 250 real IRQs
and 251 switches without register errors. A RAM-only mutant that restores fcsr
as zero fails at `reg=512 expected=82 actual=0`; zero-initialized FP state and
ILP32F argument/result calls are checked too. No double-precision claim.
See [FP context report](../audits/native-fp-context.md) for exact scope and logs.


## Integer context register probe — 2026-11-11

Primary ABI reference: [RISC-V psABI](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/),
version 2.0-rc0, November 04, 2026, sections 1.1 and 2.1: integer register
roles, gp/tp reserved for global/thread pointers, and 16-byte stack alignment.
The diagnostic is an explicitly authored assembly workload that seeds x1,
x4 and x5–x31 with distinct task/register patterns, holds them through a busy
window, then checks them before calling C. x2/sp and x3/gp retain their normal
values and are checked against stack snapshots. On the unchanged trap code the hardware probe failed after three IRQs:
`task=1 reg=4 expected=2986344452 actual=2701131784` (tp). This confirms
cross-task register contamination; interruptions can also occur between the two
instructions that materialize a sentinel constant. Fix under test: use the
existing reserved frame word at byte 124 for tp, zero for a fresh context.
It does not allocate TLS or claim a C/C++ TLS runtime. No new peripheral/MMIO facts are introduced.


## ESP32-P4 fresh-context return investigation — 2026-11-11

Primary source: [ESP32-P4 Chip Revision v1.3 TRM, Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
register 1.13 (`mcause`, p.73), register 1.17 (`mintstatus`, p.75), section
1.9.2.5 (p.113), register 1.84 (p.116). INT bit 31 selects interrupt versus
exception; MPIL is bits 23:16. Interrupt delivery requires a level greater than
both the active MIL and configured threshold. The revision-specific manual,
not the newer generic ESP32-P4 document, matches CSR mintstatus at 0x346.

Measured failing return: `mcause=0x08000000`, `mintstatus=0x3f000000`,
`last_mcause=0xb8000010`, `mstatus=0x88`, enabled pending source. The incoming
fresh task frame uses `mcause=0x38000000` (INT=0); active MIL stays at the
just-serviced level. Controlled experiment: initialize the fresh frame for an
interrupt return (INT=1), keeping MPIL=0 and all other state unchanged. Four corrected runs passed: each delivered 250 real IRQs/ticks and 251 switches,
with both busy tasks progressing and no ecalls/synchronous exceptions. Active
MIL is zero after return (`mintstatus=0`). The final probe also requires enabled
MIE, MIL zero and at least 250 switches. Returning to the former frame reproduces
the one-IRQ failure; the host frame regression rejects it with exit 52.
This silicon-specific behavior is measured, not inferred as a universal CLIC
rule. MIL is read-only and never written. No timer events are fabricated.
Raw captures and exact limits: [CLIC return report](../audits/native-clic-return.md).
Downloaded revision-specific PDF SHA-256:
`ae1fa2a411776760e03329adc3f9a7c13e98c440168cab208f06e3b2d5818830`.

## ESP32-P4 CLIC status diagnostic — 2026-11-11

Primary reference: ESP-IDF v5.4.2, commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`,
[interrupt_clic.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/riscv/include/esp_private/interrupt_clic.h),
ESP32P4 conditional and MINTSTATUS definitions (lines 49–86): this chip uses
CSR **0x346** for mintstatus, with MIL at bits 31:24; interrupt threshold is
memory-mapped. Read-only diagnostic accesses use that documented CSR, not
the different standard-CLIC CSR address.
[Vectors return](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/riscv/vectors.S)
lines 398–405 explain preserving mcause to restore the prior interrupt level
on mret. These sources are consulted, never included/copied/linked.


## Native SYSTIMER base address verification

Primary reference: Espressif ESP-IDF v5.4.2, commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`,
[ESP32-P4 peripheral base map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h),
PERIPHERAL1 section, `DR_REG_HPPERIPH1_BASE = 0x500c0000` and
`DR_REG_SYSTIMER_BASE = DR_REG_HPPERIPH1_BASE + 0x22000` (line 115).
Thus SYSTIMER is at **0x500e2000**. The former native address `0x500c6000`
is I2S0, not SYSTIMER. Before correcting the base, the on-device RAM probe
read `conf=0 raw=0 ena=0 st=0`, despite initialization, while the interrupt
matrix route read back 16. Capture: `/tmp/maia-native-probe-diagnostics.log`.
The register contract test previously repeated the wrong address; it is being
corrected against the independent vendor map. No vendor runtime is linked.

## Native SYSTIMER routing verification

Primary reference: Espressif ESP-IDF v5.4.2, commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`,
[interrupt source enum](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/interrupts.h)
(`ETS_SYSTIMER_TARGET0_INTR_SOURCE`) and
[core-0 interrupt matrix register](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/interrupt_core0_reg.h)
(`INTERRUPT_CORE0_SYSTIMER_TARGET0_INT_MAP_REG`, offset `0xd4`). Both reference
files in the local SDK are unchanged from that commit. Compiling the source enum
with the host C compiler prints **53**. It is used only as specification evidence,
not included or linked into the native firmware.

The existing native constants used source 54 and offset `0xd8`. The new isolated
RAM diagnostic, before correcting them, observed `irq=0 ticks=0 ecall=0 sync=0
switches=1 workA=11962368 workB=0` and `MAIA_NATIVE_PREEMPT_FAIL`. It ran two
busy tasks without cooperative yields or synthetic ticks and reset back to the
preserved flash application. No flash write was performed. Raw evidence:
`/tmp/maia-native-probe-before-route.log`. Post-correction evidence is recorded
separately; these negative results are not a preemption claim.

## CST ownership fix — 2026-11-10 (limited device test)

On the one-core experimental firmware, the same small source that previously
faulted in the on-device compiler now compiles, validates and executes with
exit code 32. SciCalc/Alarm and background-job tests also pass over serial.
The change removes temporary CST shared control blocks; it does not change
hardware registers, claim native scheduling/SMP or remove the full foreign
runtime. Original application restored after testing. Exact artifacts, primary
runtime implementation references and limits:
[CST ownership report](../audits/maiascript-cst-ownership-2026-11-10.md).

## Runtime migration experiment — 2026-11-10 (limited scope)

The opt-in one-core legacy-driver profile was built and temporarily installed
on the connected Tab5 by app-only flashing. Serial tests passed scientific
calculations, timer fire/cancel, desktop return and shell background jobs. The
generated configuration selects `CONFIG_FREERTOS_UNICORE=y`; the ELF omits the
secondary-core startup and cross-core tick/IPC functions. It still uses FreeRTOS.
Primary software reference: [ESP-IDF v5.4.2, Single-Core Mode](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/system/freertos_idf.html#single-core-mode).

The on-device compiler test failed, including a mutex assertion reproduced on
the original preserved firmware. The experiment was not promoted. The original
application was restored and verified (`2+3*4=14`, return to desktop); no
bootloader/partition-table replacement or new MMIO/pinout implementation occurred.
Exact image hashes, scope and raw-log locations:
[stage-one report](../audits/tab5-singlecore-stage-1-2026-11-10.md).
Historical hardware claims below do not certify this migration complete.

Record each validated hardware claim as:

| ID | Claim | Primary source URL | Revision / section / page | Confirmed on board? | Date |
|---|---|---|---|---|---|
| HW-001 | ESP32-P4 contains a dual-core High-Performance (HP) 32-bit RISC-V CPU system (up to 400 MHz, `RV32IMAFC` with `Zicsr`/`Zifencei`, `misa = 0x40901125`) and a single-core Low-Power (LP) RISC-V CPU, without a conventional virtual-memory MMU for POSIX process isolation | https://www.espressif.com/en/products/socs/esp32-p4 | ESP32-P4 Series Datasheet v0.7 / v1.2, Section "Features" & "CPU and Memory"; verified CSR `misa=0x40901125` and `mhartid=0x00000000` on Tab5 | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-002 | ESP32-P4 HP memory subsystem includes 768 KB internal HP L2MEM (`0x4FF00000..0x4FFC0000`, ROM reserved window `0x4FF296B8..0x4FF40000`), 128 KB HP ROM (`0x4FC00000`), 32 KB LP SRAM (`0x50108000`), and external Flash/PSRAM mapped via Cache/MMU | https://www.espressif.com/en/support/documents/technical-documents | ESP32-P4 TRM v0.7, Chapter "System and Memory" & `esp-idf/components/soc/esp32p4/include/soc/soc.h`; verified bare-metal execution in `L2MEM_LOW` (`0x4FF00000`) | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-003 | ESP32-P4 interrupt architecture uses the RISC-V Core-Local Interrupt Controller (CLIC, base `0x20800000`, `MTVEC` mode `3`, 64-byte aligned `_maia_trap_entry`) where `mret` restores `MPP[29:28]`, `MPIE[27]`, and `MPIL[23:16]` from `mcause` (`0x38000000`) | https://www.espressif.com/en/support/documents/technical-documents | ESP32-P4 TRM v0.7, Chapter "High-Performance CPU" & `esp-idf/components/riscv/vectors.S:398-403`; verified `ebreak` (`mcause=0x30000003`) and `ecall` (`mcause=0x3800000B`) context switching on Tab5 | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-004 | ESP32-P4 boot ROM evaluates strapping pins (GPIO34–GPIO38) on reset and provides direct `USB-Serial/JTAG` download/console on `/dev/cu.usbmodem1301` (`0x500D2000`, `EP1_REG=0x500D2000`, `EP1_CONF_REG=0x500D2004`) and `UART0` (`0x500CA000`) | https://www.espressif.com/en/products/socs/esp32-p4 | `esp-idf/components/soc/esp32p4/register/soc/usb_serial_jtag_reg.h` & `uart_reg.h`; verified interactive TX/RX over `/dev/cu.usbmodem1301` | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-005 | M5Stack Tab5 integrates an ESP32-P4 (`rev v1.3`, `ESP32-P4NRW32`, 32 MB PSRAM) with 16 MB XMC SPI Flash (`XM25QH128C`, Flash ID `0x184020`), USB-C routed to ESP32-P4 internal USB-Serial/JTAG (`303a:1001`), and ROM watchdogs (`TIMG0_WDT=0x500C2048`, `TIMG1_WDT=0x500C3048`, `LP_WDT=0x50116000`, `SWD=0x5011601C`, key `0x50D83AA1`) | https://docs.m5stack.com/en/core/Tab5 | M5Stack Tab5 Docs & `esp-idf/components/soc/esp32p4/register/soc/lp_wdt_reg.h`; verified continuous bare-metal uptime without watchdog reset | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-006 | M5Stack Tab5 physical keyboard accessory (`A164`) communicates over external I2C (`GPIO0`/`GPIO1`) at 7-bit slave address `0x6D` with STM32F030 coprocessor. Mode `0x02` (String/Character Mode in reg `0x10`) returns formatted ASCII string events via register `0x40` (queue length) and register `0x50` (modifier + characters), cleared via register `0x01` (`INT_STA = 0x00`) and register `0x02` (`EVENT_NUM = 0x00`). Named keys (`"backspace"`, `"enter"`, `"space"`, `"tab"`, `"esc"`, `"DEL"`) translated to control characters | https://docs.m5stack.com/en/core/Tab5 | `m5stack/M5Tab5-Keyboard-UserDemo` components/m5_tab5_keyboard_component/src/m5_tab5_keyboard.cpp; verified live key captures from physical keyboard into MaiaShell | YES (`A164 @ 0x6D`) | 2026-11-04 |
| HW-007 | ESP32-P4 clean-room bare-metal MIPI-DSI subsystem drives the M5Stack Tab5 5.0" panel (`720x1280` RGB565) using internal L2MEM SRAM (`0x4FF18000..0x4FF9F000`) without PSRAM dependency. Panel detection distinguishes ST7121 (touch `0x55` firmware `1`) which requires full 28-command DCS vendor init sequence (`0x60`, `0x78`, `0x79`, `0xA4`, `0xB7`, `0xB0`, `0xBF`, `0xA5`, `0xD7`, `0x90`, `0xA3`, `0xA6`, `0xA7`, `0xAC`, `0xAD`, `0xAE`, `0xB2`, `0xE8`, `0x75`, `0xE7`, `0xE1`, `0xEA`, `0xC8`, `0xC9`, `0x60`, `0x11`, `0x29`, `0x35`) and ST7121 DPI timing (`802x1524`, HSA=2, HBP=40, HFP=40, VSA=20, VBP=24, VFP=200). Backlight driven via LEDC PWM (1000 Hz, 10-bit) on GPIO22 | ESP32-P4 TRM Chapter "MIPI-DSI Host & Bridge", "DW_GDMA", "PMU", "LEDC" & `espressif/esp-iot-solution` `esp_lcd_st7121.c` | Verified continuous D-PHY lock, ST7121 vendor DCS sequencing, LEDC PWM backlight, and circular multi-block DMA frame streaming on M5Stack Tab5 hardware | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-008 | ESP32-P4 standalone Flash boot requirements: ESP-IDF 2nd-stage bootloader requires 256-byte `esp_app_desc_t` header (`magic_word = 0xABCD5432`, `min_efuse_blk_rev_full = 0`) at Segment 0 (`0x4FF00000`) and strictly asserts `rom_index == 2` in `unpack_load_app` (requiring two Flash MMU-mapped segments in `SOC_DROM_LOW..SOC_DROM_HIGH`, e.g. `0x40000000` and `0x40010000`). Once verified, bootloader loads `L2MEM_LOW` into SRAM and jumps directly to `0x4FF00100` (`_start`) | `esp-idf/components/bootloader_support/src/bootloader_utility.c:750-785` | Verified standalone cold flash boot from SPI Flash partition `0x10000` surviving USB disconnect and power cycles | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |
| HW-009 | M5Stack Tab5 MicroSD Card slot connects to ESP32-P4 SDMMC host via dedicated 4-bit bus: `CLK=GPIO43`, `CMD=GPIO44`, `D0=GPIO39`, `D1=GPIO40`, `D2=GPIO41`, `D3=GPIO42` (card detection `DET=NC`) | https://github.com/m5stack/M5Tab5-Keyboard-UserDemo/blob/main/components/m5_tab5_component/include/m5tab5_pinmap.h | Verified from official `m5tab5_pinmap.h` and factory app symbol analysis | YES (Pinmap verified) | 2026-11-04 |
| HW-010 | M5Stack Tab5 power sequencing & hardware reset: PI4IOE 0x43 controls `LCD_RST` (Pin 4), `TP_RST` (Pin 5), `CAM_RST` (Pin 6), and `EXT5V_EN` (Pin 2). Requires `IO_DIR=0x7F`, `OUT_HI_Z=0x00`, reset pulse `OUT_STATE=0x44` (reset low, EXT5V high), followed by `OUT_STATE=0x74` (all resets released high, active push-pull). When `TP_RST=1` and `LCD_RST=1`, ST7121 panel and touch controller respond on `SysI2C` at address `0x55` (`fw=1`). LEDC LCD backlight on `GPIO22` operates at 5000 Hz, 12-bit PWM (`duty=4095`) via LEDC Channel 1 (`SIG_LEDC_LS_OUT1_IDX = 127`, timer divider `0x01F4`) | Tab5 factory firmware binary analysis & M5Stack Tab5 BSP | Verified cold boot detection: `[PANEL] Detected ST7121 (touch 0x55 fw=1)` and LEDC channel 1 backlight driving on physical hardware | YES (`ESP32-P4 rev v1.3`) | 2026-11-04 |

---

## Live Hardware Verification Log (M5Stack Tab5 — ESP32-P4 rev v1.3)

- **Date:** `2026-11-04`
- **Target Board:** M5Stack Tab5 (`ESP32-P4NRW32`, Chip Revision `v1.3`, MAC `30:ed:a0:e3:6c:2b`, 16 MB SPI Flash `0x184020`, 32 MB Octal PSRAM)
- **Serial Interface:** `/dev/cu.usbmodem1301` (ESP32-P4 built-in USB-Serial/JTAG controller at `0x500D2000`)
- **Cross-Compiler:** `riscv32-esp-elf-gcc (crosstool-NG esp-14.2.0_20241119) 14.2.0` (`-ffreestanding -nostdlib -march=rv32imafc_zicsr_zifencei -mabi=ilp32f`, SHA-256: `2bc6b93e97fbe3b5662655bafab65377a84c2850fff1f2abda97abeb91f5690b`)
- **Loader Tool:** `esptool.py v4.12.0` (`elf2image` + `load_ram` into `L2MEM_LOW` at `0x4FF00000`, SHA-256: `8ec1e4d5736e97248bc0eac713d94fba5a002b725d74d9d4c850d570e50ded5a`)
- **Runtime Dependencies:** Zero FreeRTOS, zero ESP-IDF runtime, zero Arduino, zero libc.

### Unedited Serial Capture (`/dev/cu.usbmodem1301`)

```text
esptool.py v4.12.0
Creating esp32p4 image...
Merged 1 ELF section
Successfully created esp32p4 image.
Connecting...
Detecting chip type... ESP32-P4
Connected to ESP32-P4 (revision v1.3)
RAM boot...
Downloading 12096 bytes at 4ff00000... done!
All segments done, executing at 4ff00000
=== CAPTURED SERIAL OUTPUT ===

========================================================
MaiaRTOS v0.1.0 — Bare-Metal Kernel & Shell Bring-Up
Target : M5Stack Tab5 (ESP32-P4 rev v1.3)
Runtime: ZERO FreeRTOS / ZERO ESP-IDF / ZERO Arduino
mhartid: 0x00000000  misa: 0x40901125  sp: 0x4FF13620
========================================================
[M1] Trap vector verified (ebreak): sync_exceptions=1 last_mcause=0x30000003 systimer_us=1221096
[M2] Created 3 RTOS tasks (idle=0, telemetry=1, maia_shell=2) — starting scheduler...
[M2/M5] Telemetry task queue verified: rx_seq=3

========================================================
 MaiaRTOS v0.1.0 + MaiaShell Native Execution MVP (N2)
 Board  : M5Stack Tab5 (ESP32-P4 rev v1.3, 40MHz XTAL)
 Kernel : Clean-Room C11/RV32IMAFC (Zero FreeRTOS/IDF)
 Type 'help' for built-in RTOS introspection commands.
========================================================
[AUTO-SELFTEST] Running: uname; ticks; ps; mem; alloc 256; qtest
MaiaRTOS 0.1.0 riscv32-esp32p4 (M5Stack Tab5) [Zero-FreeRTOS/Zero-IDF]
tick_ms=60  systimer_us=1297744  ctx_switches=8
traps: total=6493 timer_irq=0 ecall=6492 last_mcause=0x3800000B
TID  PRIO  STATE  STACK   SWITCHES  TICKS  NAME
  0     0  READY  4096      6488     60  idle
  1     2  SLEEP  4096      3     0  telemetry
  2     2  RUN    8192      2     0  maia_shell
L2MEM Region Allocator:
  total=32748B  used=0B  free=32748B  peak=0B  allocs=0  frees=0
alloc OK ptr=0x4FF076A8 size=256 (verified & freed)
qtest PASS: mutex + sem + queue verified (0xCAFEBABE)
msh> help
MaiaShell Native Commands:
  help          - Show this command summary
  uname         - Show MaiaRTOS kernel & SoC architecture info
  uptime        - Show SYSTIMER microseconds & RTOS tick uptime
  ticks         - Show CLIC/SYSTIMER interrupt & trap counters
  ps            - List RTOS tasks (ID, prio, state, switches, ticks)
  mem           - Show L2MEM region allocator statistics
  alloc <bytes> - Allocate, verify & free a block from L2MEM heap
  qtest         - Run live mutex/semaphore/queue self-test
  pwd           - Print working directory
  set K=V       - Set shell variable (use $K in commands)
  env           - List shell variables
  echo ...      - Print arguments
  clear         - Clear terminal screen
msh> set BOARD_TEST=Tab5_Interactive_OK; echo $BOARD_TEST; uptime; ps
Tab5_Interactive_OK
tick_ms=9310  systimer_us=10565931  ctx_switches=9813
traps: total=1017004 timer_irq=0 ecall=1017003 last_mcause=0x3800000B
TID  PRIO  STATE  STACK   SWITCHES  TICKS  NAME
  0     0  READY  4096      1012004     9310  idle
  1     2  SLEEP  4096      373     0  telemetry
  2     2  RUN    8192      4627     0  maia_shell
msh> 
=== END CAPTURED OUTPUT (bytes: 2724 ) ===

---

### M5Stack Tab5 Clean-Room MIPI-DSI, Hardware Keyboard & Flash Boot Verification (2026-11-05)

- **Target:** M5Stack Tab5 (`ESP32-P4 rev v1.3`, Chip Revision `v1.3`, MAC `e8:f6:0a:e2:fd:4c`)
- **Firmware:** Clean-Room freestanding RV32IMAFC (Zero FreeRTOS / Zero ESP-IDF / Zero Arduino)
- **SPI Flash:** 16 MB flashed at partition `0x10000` via `esptool.py`

#### Cold Boot Output Capture (Standalone SPI Flash @ 0x10000)

```text
========================================================
MaiaRTOS v0.1.0 — Bare-Metal Kernel & Shell Bring-Up
Target : M5Stack Tab5 (ESP32-P4 rev v1.3)
Runtime: ZERO FreeRTOS / ZERO ESP-IDF / ZERO Arduino
mhartid: 0x00000000  misa: 0x40901125  sp: 0x4FF18B40
========================================================
[I2C] Scanning SysI2C(GPIO31/32): 0x10 0x28 0x32 0x36 0x40 0x41 0x43 0x44 0x55 0x68
[I2C] Scanning ExtI2C(GPIO0/1): 0x6D
[PANEL] Detected ST7121 (touch 0x55 fw=1)
[KBD] Initialized M5Stack Tab5 Keyboard (A164 @ 0x6D on GPIO0/1)
[DSI] D-PHY status: 0x00001529
[DISPLAY] Initializing ST7121 panel commands & timings...
[DISPLAY] Initialized MIPI-DSI 720x1280 (10x128 multi-block DMA in L2MEM)
[M1] Trap vector verified (ebreak): sync_exceptions=1 last_mcause=0x30000003 systimer_us=1786068
[M2] Created 3 RTOS tasks (idle=0, telemetry=1, maia_shell=2) — starting scheduler...
[M2/M5] Telemetry task queue verified: rx_seq=3

========================================================
 MaiaRTOS v0.1.0 + MaiaShell Native Execution MVP (N2)
 Board  : M5Stack Tab5 (ESP32-P4 rev v1.3, 40MHz XTAL)
 Kernel : Clean-Room C11/RV32IMAFC (Zero FreeRTOS/IDF)
 Type 'help' for built-in RTOS introspection commands.
========================================================
[AUTO-SELFTEST] Running: uname; ticks; ps; mem; alloc 256; qtest
MaiaRTOS 0.1.0 riscv32-esp32p4 (M5Stack Tab5) [Zero-FreeRTOS/Zero-IDF]
tick_ms=60  systimer_us=3914628  ctx_switches=8
traps: total=6242 timer_irq=0 ecall=6241 last_mcause=0x3800000B
TID  PRIO  STATE  STACK   SWITCHES  TICKS  NAME
  0     0  READY  4096      6237     60  idle
  1     2  SLEEP  4096      3     0  telemetry
  2     2  RUN    8192      2     0  maia_shell
L2MEM Region Allocator:
  total=32748B  used=0B  free=32748B  peak=0B  allocs=0  frees=0
alloc OK ptr=0x4FF0CBC8 size=256 (verified & freed)
qtest PASS: mutex + sem + queue verified (0xCAFEBABE)
msh> 
--> peek 0x500A0888
0x500A0888 = 0x000000A0  (DSI Bridge multiblk_num = 10, DMA active)
--> peek 0x50081018
0x50081018 = 0x00000001  (DW_GDMA Channel 0 enabled & streaming)
--> backlight 50
Backlight set to 50%
--> backlight 100
Backlight set to 100%
```
```

### Display baseline audit and corrections — 2026-11-11

See [report, primary references and exact sections](../audits/display-baseline-audit.md)
and [source/artifact manifest](../audits/display-baseline-manifest.json). M5Stack
[Tab5 documentation](https://docs.m5stack.com/en/core/Tab5), unversioned, accessed
2026-11-11, PinMap/Tab5 Screen Reset/Version Change: system I2C GPIO31/32,
ST712x touch address0x55, reset P4 high via input pull-up. Requested clocks,
porches and initialization are firmware configuration facts pinned to bf044d3,
not measured waveforms. ESP-IDF f5c3654 ROM linker table + cache.h verify native
writeback symbol address/signature/map; DPI driver/startup explain the legacy
DMA/PSRAM dependencies. Reference files match pinned SDK HEAD.
Actual boot selects ST7121 (FW1), reports32MiB PSRAM/200MHz, CPU360MHz and known
ELF prefix. Canonical host comparison finds30 matching ST7121 table entries.
Source inspection finds extra command-delay differences, native80/960 versus
legacy70/965 requests, and unreserved SRAM bands conflicting with the diagnostic
memory contract. No native display test or runtime import. Legacy shell/SciCalc14
and desktop reverified through maia.py. Logs and limitations are in the report.
This supersedes old blanket display-success claims as evidence of full parity,
and corrects initial shorthand: panel constructors remain in ELF, lv_init absent.

### Boot-only native system-I2C prerequisites — 2026-11-11

[Touch identification source ledger](../audits/native-touch-identify.md) records
primary URLs, revisions and pages: user-supplied Tab5.pdf update2026-11-05 p12
(SDA31/SCL32/address0x55), embedded schematics pp8–10 visually inspected; Sitronix
ST7123 interface protocol v01.11 2023-12-25 pp9/10/15 (16-bit pointer, STOP/START,
timing, firmware/status readiness). ESP32-P4 rev1.3 TRM Pre-release v0.4 ch9,
p552 and ch15 pp1041/1044, plus pinned v5.4.2 GPIO register definitions establish
IO_MUX offsets, GPIO input/output-enable registers and OEN_SEL bit10. The new
boot transport uses low latch + release-by-output-disable; SYSTIMER with bounded
snapshot/progress waits. No voltage, clock waveform, cold panel startup or
multi-task I2C functionality is inferred from those references.

Target result (same report): status4/Idle, firmware1 stable16 reads plus recovery
read; actual0x56 NACK and software-sampled SCL-low TIMEOUT, errors0. No physical
stuck-wire/frozen-timer/cold-panel injection. First strict-status-gate failures
are preserved; final policy accepts Normal/Idle only for read-only firmware ID.
Native ELF gate PASS, host19/19/sanitized fixture/C++98/six mutants PASS. After
RAM-only probe/reset, preserved shell/SciCalc14/desktop verified via maia.py.
No FreeRTOS/SDK runtime imports or flash/SD/power/reset/DMA writes.

### Native PI4IOE5V6408 port prerequisites — 2026-11-11

Primary [Diodes PI4IOE5V6408 datasheet](https://www.diodes.com/datasheet/download/PI4IOE5V6408.pdf),
DS40583 Rev3-5, September2022, pp8–10 register map/configuration and p13 Figures6/7
(single-register write and repeated-START read; page rendered/visually inspected).
OUT05 reads the latch, not physical pin voltage; DIR03 bit1 means output, and
HIGH_Z07/PULL_ENABLE0B/PULL_SELECT0D are plain configuration. ID/control01 and
interrupt/status registers have side effects, so the new subset excludes them.
The local M5Unified revision44952cb8e4ac88bf04ad23b9dfd6f4b05c788348,
PI4IOE5V6408_Class.inl/I2C_Class.inl, supplies the port's configuration/bit-update
model under MIT (notice retained in LICENSES/M5Stack-MIT.txt). Its calls delegate
to native transport; no M5Unified/Arduino/ESP-IDF/FreeRTOS runtime linkage.
Existing Tab5 PDF pinmap/schematic and BSP audit establish system bus/address43/44.
The forthcoming hardware probe mirrors only the current OUT05 latch byte and
checks unchanged configuration; this does not measure electrical levels or reset.

Actual target result: both expanders preserve five config bytes across16 rounds
after identical OUT05 writes (43: DIR0x6F/OUT0x66;44: DIR0xB9/OUT0x09). Native
transport/port has no foreign runtime symbols/archives. Actual absent-address
write NACK and touch firmware1 regression pass. No changed reset/power bits or
physical voltage/glitch measurement. Host20/20, two sanitizer fixtures, C++98 and
five driver mutants PASS; original flash shell/SciCalc14/desktop verified after
RAM reset. Raw evidence/provenance/limits in ../audits/native-expander-port.md.

### Native panel-reset port prerequisites — 2026-11-11

[Reset source ledger](../audits/native-panel-reset.md): Tab5.pdf update2026-11-05
p9 schematic bank43 P4/P5 and p16 reset electrical-mode rule; functional bf044d3
bsp_reset_tp100ms assertion +100ms stabilization; M5Unified Power_Class.inl
input/pull-up release, M5GFX tab5_power_on10/100ms distinguished from that baseline.
GPIO23 input preparation reuses pinned GPIO/IO_MUX constants and primary register
references in the touch audit. Apache-2.0 Espressif notice/full license retained
for the modified BSP reset port; MIT expander adaptation remains separately
attributed. No new MMIO addresses or CPU-frequency delay assumption introduced.

Actual reset target: stage9/changed1/preserved1, native SYSTIMER elapsed244643us,
GPIO23 input readback1; after reset touch status0/firmware1 sixteen reads plus
recovery, errors0. Both-bank snapshots compare final reset masks/unrelated bits.
This proves register sequencing/touch recovery on warm supplies, not electrical
voltages/waveforms, pixels or cold power-up. Host21/21, sanitizer/C++98/six mutants
PASS. Preserved shell/SciCalc14/desktop verified after runner reset; no flash/SD
write. Raw captures/artifact hashes/limits: ../audits/native-panel-reset.md.

### Read-only native VO3 calibration prerequisites — 2026-11-12

[Calibration source ledger](../audits/native-ldo3-calibration.md) pins primary
ESP-IDF f5c3654 ldo_ll.h conversion/unit mapping, efuse_reg.h revision/VO3 trims,
reg_base.h eFuse base5012D000 and pmu_reg.h P0_0P2A control/analog. Exact shadow
addresses5012D04C/5012D050/5012D1C0 are read only; no eFuse command/program register
is introduced. SDK model conversion is ported under retained Apache-2.0 notice.
The current native stage computes a2500mV plan and observes registers; it neither
claims the physical voltage nor acquires/enables the regulator. Actual power
programming and ownership/failure contracts remain a separate step.

Actual2026-11-12 RAM observation: chip1.3/block0.3, no version-disable or block1
RS errors. Trims55/33/33 ->model coefficients1030/-4/989 ->dref13/mul3, model
2504637uV/error4637uV, no default coefficients. Existing PMU enable/SW-selection
and codes already match; no writes were made.16 snapshots unchanged, errors0.
This validates reading/model arithmetic, not measured voltage or native power
initialization. Host22/22, sanitizer/C++98/six mutants and1048576-case exact SDK
differential PASS.

Preserved flash shell/SciCalc14/desktop verified after reset with paced keys;
initial unpaced3s capture failed to collect the result and is retained in the
VO3 report. No firmware fix or flash/SD write was made for this retest.

### Native VO3 acquisition prerequisites — 2026-11-12

[Acquisition source ledger](../audits/native-ldo3-acquire.md) pins SDK f5c3654
esp_ldo_regulator.c/ldo_ll.h acquire and VO3 mapping, pmu_reg.h control4F80 and
analogF7800000 masks. Current-limit/delay/other fields are preserved. Pinned
hp_sys_clkrst_reg.h +18 mask1C00 and +3C mask93 guard CSI/DSI functional clocks;
API/diagnostic do not gate or program these clocks. LCD MIPI example identifies
VO3 as VDD_MIPI_DPHY supply. Native API is boot-exclusive; the controlled enable
probe may clear only VO3 XPD before invoking acquire, after checking existing
calibration/source and all guarded clocks. This is not voltage/discharge proof.

Target finding: retained clock words0x0C0D5678/0x2B3 keep guarded MIPI enables
active across ROM RAM entry. Initial guard refused before writes; final native
policy adopts matching active VO3 without writing. Actual stage5/adopted1/changed0,
clock/PMU-slot preservation1 and duplicate BUSY. Inactive configure/enable is
host-tested only; physical cycle NOT RUN until ordered consumer/DMA quiesce.
Host23/23, sanitizer/C++98/six mutants PASS. Paced shell/SciCalc14/desktop verified
after reset; no flash/SD or target regulator write. See ../audits/native-ldo3-acquire.md.

The earlier panel-reset probe did not establish consumer/DMA quiescence. Its
report is now qualified and its diagnostic rejects active MIPI clocks before
reset; guarded probe compile passes, physical rerun remains pending quiesce.

### Read-only inherited MIPI/DW-GDMA state — 2026-11-12

[Source/register ledger and actual values](../audits/native-mipi-state.md)
pins ESP-IDF f5c3654 revision/sections and primary URLs. In particular,
[peripheral linker symbols](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/ld/esp32p4.peripherals.ld)
verify DW_GDMA50081000 and CSI/DSI host/bridge bases. Pinned hp_sys_clkrst_reg.h
SOC_CLK_CTRL0+14/CTRL1+18 bus gates control diagnostic access; DW-GDMA requires
both CPU13/SYS5 per dw_gdma_ll_is_bus_clock_enabled. Native reads only listed
non-clearing config/status registers; never reads memory through DMA pointers.

Tab5 eight complete sequential samples: CPU/SYS/PHY E6DFB7FF/0C0D5678/2B3,
valid0D. DSI bridge/DPI enable0, host POWER/PHY_RSTZ0; CSI bridge0. CSI host
skipped because bus clock off. DW-GDMA CFG/CHEN0/CHEN1 all0, four channel
FIFO/status/address/LLP0. Clock enables persist, but controller enables were0;
active DMA is not established. Snapshot cannot certify AXI drain/PHY stop or
cold initialization. Host24/24, ASan/UBSan and negative checks PASS. Preserved
flash shell/SciCalc14/desktop verified after reset; no flash/SD write. This
checkpoint does not remove VO3/panel-reset guards or port native shutdown yet.

### Native VDMA completion contract — 2026-11-12

Primary silicon source: [ESP32-P4 chip1.3 TRM Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
section5.5.7 pp337–338 (early channel disable), register5.3 p349 (global EN
readback stays1 until channel activity terminates), register5.4 p350 (EN_WE),
register5.5 p351 (RESET), section5.8 pp344–347 (register offsets). SDK f5c3654
[dw_gdma_ll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
channel-disable strobes/global completion/both bus clocks cross-check the same
contract. Addresses remain DW_GDMA50081000, CFG+10, CHEN+18, ABORT+1C, RESET+58,
channel FIFO+134/+234/+334/+434; no new interrupt mappings or DMA memory claims.
Exact PDF/source hashes, local extraction and source sections are retained in
[the stop audit/manifest](../audits/native-vdma-stop.md).

Tab5 actual empty-controller test: CFG write1/read1 with all channels disabled,
then native global stop0/read0 in one poll, no transfers. stage3/armed1/changed1/
requested0/preserved1/duplicate_busy1; all sampled MIPI/clock/channel words
preserved. This is not active DMA drain evidence; active path/failures are host
25/25 +sanitizer tested. No clock/power/reset/IRQ clear/descriptor/flash/SD writes;
shell/SciCalc14/desktop verified after RAM reset. PHY/bridge, DMA-visible memory
and active-transfer tests remain separate prerequisites for full native display.

### Native DMA-visible SRAM and active stop — 2026-11-12

Primary source [ESP32-P4 chip1.3 TRM Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
7.3.1 pp451–454 (CPU NC alias8FF and L2MEM4FF/DMA access),5.7.4 p343 (single
block),5.5.7 pp337–338 and CFG0 p349 (stop/completion). Pinned SDK f5c3654
[cache alias definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/cache_ll.h),
ext_mem_defs.h offset40000000, dw_gdma_ll.h/register layout confirm memory-master1/
width8/increment/burst1. ROM cache.h signature/L1D map10 and esp32p4.rom.ld
4FC003FC/4FC003C8 are explicit immutable-ROM calls, not an IDF runtime link.
Register INTSIGNAL writable maskF83F7FFB preserves observed07C08004 reserved/RO
bits; the original zero-readback assumption was refused before channel enable.
Exact source revisions/hashes/sections in [the fixture audit](../audits/native-vdma-transfer.md).

Actual reserved SRAM4FF03500–4FF13700, CPU NC alias8FF03500, L1D64B/range purge
success. Full32768B M2M verified; second transfer stopped with initialCFG1/CHEN1/
requested1, two polls, finalglobal/channel/abort0, correct1152B prefix+zero tail,
source/guards intact and eight full NC scans stable. Sampled clocks/MIPI/other
channels unchanged. Status/common0 (no reported errors); no DMA IRQ claim.
Host26/26/sanitizer/negative checks PASS. Final capture complete; earlier truncated
banner retained/rejected. Shell/SciCalc14/desktop verified after reset; no flash/
SD/power/reset/clock writes. Peripheral handshake/PHY stop and PSRAM remain open.

### Native boot/reset MIPI parking — 2026-11-12

Primary [ESP32-P4 chip1.3 TRM Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
38.7.2 p1974 identifies DMA completion/ISP reset/CSI host reset for live RX stop.
This is not implemented by the smaller boot parking API. Pinned SDK f5c3654
[mipi_csi_hal.c](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c)
init asserts shutdown/reset controls low; DSI/CSI LL functions and register
headers pin bridge500A0804/5009F804 bit0, DSI PHY500A00A0 bits1..3 (bit0 shutdown
release must already0), CSI PHY5009F044 bit0 reset release, host controls500A0004/
5009F008/5009F040. hp_sys_clkrst_reg.h SYS+18 bit11/mipi_csi_ll host-bus helper
allow CSI host inspection; no PHY clock/power change. Exact source hashes/sections
and remaining contracts: [parking audit](../audits/native-mipi-park.md).

Actual Tab5 digital-arm/park RAM test PASS. SYS0C0D5678->0C0D5E78 enables only CSI
host access; shutdown/host controls remain low, DSI RSTZ2/CSI RSTZ1 and bridges1
are armed, then native stage4/attemptF/four reported control words0. Sampled
clocks after preparation and VDMA/channel/other config unchanged. DSI PHY clock-
lane/forcePLL dirty cases host-tested only. Host27/27/sanitizer/header/negative
checks PASS. Shell/SciCalc14/desktop verified after reset; no flash/SD/LDO/analog
power writes. Shared ISP/live-stream quiesce and physical settling remain open
before treating this as unconditional permission for clock/power gating.

### Shared ISP prerequisite and native clock gating — 2026-11-12

[ESP32-P4 chip1.3 TRM Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
38.7.2 p1974 requires VDMA completion/ISP reset/CSI host reset; 34.7.5–7 pp1574–1575
separates input-source/input-enable from ISP global enable. Pinned SDK f5c3654
[isp_ll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/isp_ll.h)
module clock/reset and input source helpers, isp_reg.h CNTL+8 source bits28:27/
MIPI_DATA_EN0 and CAM_CNTL+114 enable/update/reset bits0..2, plus mipi_csi_ll.h/
mipi_dsi_ll.h clock/reset primitives pin the native policy. hp_sys_clkrst_reg.h
RCC500E6000+A8 ISP clock25, +C0 reset26..29 mask3C000000, +CC reset overrides11..14
mask7800, +3C PHY93 and +18 SYS1C00; preserve other fields. Exact sources/hashes and
restrictions: [gate audit](../audits/native-mipi-gate.md).

Target initially refused active ISP clock02E82000 before gate writes; clocked
inspection measured CNTL40002442/CAM4: CSI source, no MIPI data input, DVP held
reset/disabled. Native park claim +fresh input/VDMA/RCC guards then hold reset
40->3C000040, PHY2B3->220, SYS0C0D5E78->0C0D4278; stage5/attempt7/preserved1/
duplicate_busy1 PASS. All guarded MIPI clock bits0; ISP clock unchanged/module reset
held, CPU/VDMA retained. No MIPI/ISP MMIO after reset, no LDO/analog power/flash/SD
writes. Host28/28/sanitizer/header/negative checks PASS; shell/SciCalc14/desktop
verified after RAM reset. Electrical settling and live shared-ISP shutdown not proven.

### Guarded VO3 off and native inactive-rail acquire — 2026-11-12

Primary sources: ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[regulator](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/ldo/esp_ldo_regulator.c),
[ldo_ll](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ldo_ll.h),
[CSI constructor](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c)
and mipi_csi_ll.h/RCC/PMU/CSI register headers pinned in
[manifest](../audits/native-vo3-cycle-manifest.json). TRM chip1.3 Pre-release v0.4
38.7.2 p1974/34.7.5–7 pp1574–1575/VDMA CFG0 p349 remain park/gate prerequisites;
[primary TRM](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf).
SDK enable/disable is an XPD write, with no explicit voltage-ready/discharge wait.
Native supply port attribution unchanged; no SDK runtime/refcounts imported.

[Actual capture/audit](../audits/native-vo3-cycle.md): CSI clock/reset preparation
38000040 ->20000040 before host MMIO; native park/gate held3C000040 and all MIPI
clock masks0. CTRL40200180 ->40200080 ->40200180/ANA D5800000 retained, calibrated
dref13/mul3/defaults0. Existing native acquire stage5/adopted0/changed1; sixteen
samples each phase/other ten LDO words/guards preserved/duplicate BUSY. Host windows
20.946/21.124ms are observation only, no electrical measurement. Analog/source
writes skipped because already matching. Early clock refusal/access fault logged,
no VO3 writes in either; final native trap vector and complete prerequisites pass.
Host30/30, ASan/UBSan, four compiled mutants/invalid profile PASS. Native ELF runtime
gate clean, SRAM-only image; preserved shell/SciCalc14/desktop verified after reset.
No flash/SD writes; no native cold display, voltage/ramp/load or live-stream proof.

### Native DSI register/config access — 2026-11-12

Pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[DSI bus constructor](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/dsi/esp_lcd_mipi_dsi_bus.c)
`esp_lcd_new_dsi_bus` and
[mipi_dsi_ll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_ll.h)
pin RCC SYS12, PHY config0/reference1/DPI7 and reset26; source selection separate.
Pinned RCC/DSI register headers define host version+0/power+4/PHY_RSTZ+A0/status+B0,
bridge+4/DPI+40/FIFO+14. No guessed registers/timings. Earlier TRM chip1.3 v0.4
38.7.2 p1974/34.7.5–7 pp1574–1575/VDMA CFG0 p349 remain park/gate prerequisites.
Primary [TRM](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf).

[Audit/capture/manifest](../audits/native-dsi-access.md): native gated/reset-held
access preparation after guarded VO3 cycle passes actual SYS0C0D4278->0C0D5278,
PHY220->221, RESET3C000040->38000040. VO3 CTRL40200180/ANA D5800000 unchanged.
VERSION3134312A/POWER0/PHY_RSTZ0/BRIDGE0/DPI19D0(enable0)/FIFO0/STATUS1528;
status is observation, not PLL/lanes ready proof. All CSI/ISP resets remain held,
reference/DPI clocks off. Only three RCC writes by new API, stage5/attempt7,
duplicate BUSY and final RCC/VDMA/eFuse/PMU guards pass. No source/PLL/test-port/
analog power/transmit/panel/video/PSRAM writes. Host31/31/sanitizer/C++98/four compiled
mutants/invalid profile PASS. SRAM image dependency gate clean; installed baseline
shell/SciCalc14/desktop recovered; no flash/SD writes. Cold native display remains
pending. Exact pinned source hashes in manifest; original native code, no SDK runtime.

### Native nominal20MHz DSI reference routing — 2026-11-13

Primary [chip1.3 TRM Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf):
10.2.2 p616 clock tree SPLL480MHz; registers10.11 p651 REF_CLK_CTRL1/+28,
10.12 p652 REF_CLK_CTRL2/+2C,10.15 pp657–658 PERI_CLK_CTRL02/+38,
10.16 p659 PERI_CLK_CTRL03/+3C. DSI source31:30 drives BOTH config/reference;
0=PLL_F20M,1=RC_FAST,2=PLL_F25M,3=invalid. Gate config around mux changes.
Pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[clk_tree_ll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/clk_tree_ll.h)
F20 divider=getfield+1,
[esp_clk_tree.c](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/port/esp32p4/esp_clk_tree.c)
nominal480MHz/div24,
[clk_gate_ll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/clk_gate_ll.h)
REF20 provider bit8. Pinned
[lp_clkrst_reg.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/lp_clkrst_reg.h)
HP_CLK_CTRL50111040 XTAL40bit25/SPLL480bit27 sampled read-only, not lock proof.

[Audit/capture/manifest](../audits/native-dsi-reference.md): actual RAM stage7/
mask10/16 stable samples PASS. DIV58170503, LP1FFCFFFD, provider115, source38862600
already match; retained unchanged. PHY221->223 only actual write, reference on,
config retained. No physical frequency measurement: reported20MHz is model only.
DSI analog/digital/host/bridge controls0, DPI19D0(enable0), FIFO0/STATUS1528 observed,
no PLL-ready inference. VO3/eFuse/SYS/reset preserved; CSI/ISP resets held. Other
provider/mux programming branches host-tested only. Host32/32, sanitizer/C++98/four
compiled mutants/invalid profile PASS; native runtime gate clean; desktop recovery
shell/SciCalc14 PASS, no flash/SD writes. Native cold display/PSRAM/PHY PLL pending.

### Native DSI PHY PLL lock and lane stop — 2026-11-13

Primary ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[mipi_dsi_hal.c](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_dsi_hal.c)
init/PLL/test-byte functions,
[PHY LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_phy_ll.h),
[range table](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/mipi_dsi_periph.c)
and host register header: PHY_STATUS+B0 lockbit0/stopbits2,4,7; PHY_RSTZ+A0 bits0..3;
PHY_IF_CFG+A4 lanes0..1; LPCLK+94 HS requests0..1; test+B4/B8 writable masks3/100FF,
RO TESTDOUT15:8. Register facts from pinned SDK where TRM omits PHY internals.
[TRM chip1.3 Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
10.2.2 p616/regs10.11–10.16 pp651–659 remain clock prerequisites. No guessed timing.

Working local M5Stack-derived BSP ST7123/ST7121 constructor requests2lanes/965Mbps;
SDK chooses M48/N1 from20MHz, modeled960Mbps/hsfreq1A. BSP hash and pinned source
hashes in [audit/manifest](../audits/native-dsi-phy.md), not claimed unmodified upstream.
Adapted test-port sequence carries Apache-2.0 attribution, no runtime/task dependencies.

Actual native RAM PHY stage11 PASS:40 stores/five completed bytes/7polls,
POWER1/PHY_RSTZF/lane word1, STATUS15BD(lock+all-stop95),16 stable later observations,
clock/reset/VO3/eFuse guards preserved, duplicate BUSY. Initially status1528/lock0,
so no stale-lock adoption. Physical bitrate/timing/settling unmeasured. Bridge/DPI
remain off/FIFO0, no HS/packets/DCS/video/PSRAM. PHY powered/LP idle possible.
Host33/33/sanitizer/C++98/four compiled mutants/invalid profile PASS.41 dropped-store
positions tested,4 identical clock-low no-ops correctly tolerated. Original shell/
SciCalc14/desktop recovery passes, no flash/SD writes. Native cold display pending.

### Native DSI command-host setup — 2026-11-13

Primary ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[DSI bus constructor](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/dsi/esp_lcd_mipi_dsi_bus.c),
[host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h),
[PHY LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_phy_ll.h)
and host register header pin MODE+34, CLKMGR+8 (escape low8/timeout8..15),
DATA_TMR+9C/CLK_TMR+98(10bit LP/HS fields), PCKHDL+2C(mask39), timeout registers
+78..8C, MAX_RD+F4(low15), PHY_IF+A4(stop-wait8..15), LPCLK+94(low2). Generic
CMD_PKT_STATUS+74 low7 empty0/2/4, full1/3/5, readbusy6; require15. SDK switch
counts50/104/46/128, maxread6000/stop63, timeout counts0. At nominal960Mbps,
byteclk120MHz/div6=20MHz escape and/div12=10MHz timeout, not measured clocks.
Earlier [TRM chip1.3 Pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
10.2.2 p616/regs10.11–10.16 pp651–659 remain reference routing prerequisites.
No guessed timing; complete parameter masks/source hashes in
[audit/manifest](../audits/native-dsi-command.md).

Actual native RAM command stage16/mask181E: six writes. CLKMGR0C06/DATA00320068/
CLK002E0080/PCK19/MAXRD1770/PHY_IF3F01, MODE1 already retained. STATUS15BD and
FIFO00050015(low7=15),16 stable later observations/clock/reset/supply/PHY guards
preserved, duplicate BUSY. No header/payload or panel/HS/video/DMA/PSRAM writes;
HW timeout counts0, transaction completion API still pending. Host34/34/sanitizer/
C++98/four compiled mutants/invalid profile PASS. Native runtime gate clean,
preserved shell/SciCalc14/desktop verified; no flash/SD writes. No full native
panel/display, physical timing or packet acceptance proof claimed.

### Native bounded LP short packet publication — 2026-11-13

Primary SDK f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[HAL DCS short cases](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_dsi_hal.c),
[host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h),
[type definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/include/hal/mipi_dsi_types.h)
and host register header: DT05/15, CMD_MODE_CFG+68 LP16/17/ACK1/TE0, GEN_HDR+6C
parameter16..23/command8..15/VC6..7/DT0..5. RX VC untouched; no BTA/read. INT_ST0+BC
bits0..20 mask1FFFFF, INT_ST1+C0 bits0..12/19 mask81FFF. Status reads may consume
diagnostics: exclusive ownership/OR accumulation/immediate failure, no blind clear.
Native packing helper Apache-2.0 attributed; no SDK runtime imports.

Primary local [ST7123 SPEC V0.5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/ST7123_SPEC_Preliminary_V0.5.pdf)
2021/09 section6.2.1 p140 defines NOP00 with no display effect, usable in sleep-in/
sleep-out. Source URL catalog/local SHA in [audit/manifest](../audits/native-dsi-short.md).
Earlier chip1.3 TRM v0.4 ch10/p616/regs10.11–10.16 pp651–659 clock facts unchanged.

Actual native Tab5 RAM16 NOPs PASS: one attempted header05 each, stage5, each2polls
and busy witnessed before drain/stop. LP selector0->10000 once, STATUS15BD/
FIFO50015/errors0, all prior config/root/supply/PHY guards retained. Explicit ACK0:
no panel response/reception/initialization proof. Hardware DCS1/nonzeroVC and faults
not exercised. Host35/35/sanitizer/C++98/five compiled mutants/invalid profile PASS;
GEN_HDR dropped-store ambiguity modeled/documented, not falsely detected. Runtime
gate clean, original shell/SciCalc14/desktop recovered, no flash/SD writes. Native
long writes/ACK/read/panel/video/PSRAM/full desktop remain pending.

### Native LP long framing and internal-buffer completion — 2026-11-14

Primary SDK f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[HAL long path](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_dsi_hal.c),
[host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h),
[register header](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_dsi_host_reg.h):
GEN_PLD+70, GEN_HDR+6C WC8..23, DCS39/LPbit19, CMD_PKT_STATUS+74 low interface
bits0..6 plus GEN_BUFF_CMD_EMPTY/FULL16/17, GEN_BUFF_PLD_EMPTY/FULL18/19. Require
both levels idle (F007F=50015); space checks mask80008, pre-header command30003=
10001. No capacity inferred. Native bytewise packing avoids SDK unaligned/tail
32-bit overread, Apache-2.0 port attribution retained.
[ST7123 V0.5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/ST7123_SPEC_Preliminary_V0.5.pdf)
2021/09 sections5.4.2.3.1 p92/typep99/WCp102/payload103,109/NOP6.2.1p140 support
framing/content. DT39 is not payload command39. No ACK/panel acceptance proof.
Earlier TRM chip1.3 v0.4 ch10/p616/regs10.11–10.16 pp651–659 clock facts unchanged.

[Final capture/audit/manifest](../audits/native-dsi-long.md): preliminary capture
revealed10015 after staging despite front-empty; preserved and guard strengthened.
Revised Tab5 RAM4 one-byte NOP long frames stage6/header139/oneword/onebyte/4polls/
2space/busy1, pre10015->50015/PHY15BD/errors0, mode10000->90000 once, preserved1/
panel_ack0. Short NOP followup succeeds. Multiword/otherVC/buffer-depth unverified
on target. Host36/36/ASan+UBSan/C++98/seven compiled mutants/invalid profile PASS.
Native runtime gate clean, old shell/SciCalc14/desktop recovered. No flash/SD/
parser/video/PSRAM/panel configuration writes. Recovery carries both candidates.

### Native RDDID/BTA request and PHY refusal — 2026-11-14

Primary pinned SDK f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[HAL read path](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_dsi_hal.c),
[host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h),
[registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_dsi_host_reg.h):
MRPS DT37/read DT06, LP bits24/18, BTA PCKHDLbit2/RXVC low2; RXempty4/readbusy6,
PHYdirection1; GEN_PLD+70 pop. ST0bit20 named DPHY_ERRORS_4, detailed meaning NA.
[ST7123 SPEC V0.5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/ST7123_SPEC_Preliminary_V0.5.pdf)
2021/09 section6.2.3 p142 specifies DCS04 and3 ID bytes/defaultFF in sleep-in/out;
p99 packet types. Does not prove this device's response or identity.

[Read audit/captures/manifest](../audits/native-dsi-read.md): two actual RAM loads
return IO at stage6/polls6/headers3, RXready FIFO50005/PHY15BD/ST0=00100000.
No payload pop/ID/restoration accepted; halt+reset preserved baseline. Working
shell/SciCalc14/desktop verified twice. Native predecessors pass, runtime gate
clean;37/37 host/sanitizer/C++98/seven mutants/invalid profile PASS. Success path
HOST-TESTED ONLY. Error meaning/cause unresolved, no mask/IRQ-status writes.
Microchip section6.5.42 labels an identically named bit LP1 contention; this is a
research clue, not P4 confirmation (primary link and limits in audit). No DSI
erratum in Espressif summary consulted2026-11-14; does not prove error benign.
No flash/SD/parser/production changes. Read/initialization/video/PSRAM gate open.

### DSI escape divider correction and bounded responses — 2026-11-14

Primary official ESP-IDF [bus initialization](https://github.com/espressif/esp-idf/blob/cebb3dd4d8704a5aa1c2b3a23c4c4b9b26e71194/components/esp_lcd/dsi/esp_lcd_mipi_dsi_bus.c)
revision cebb3dd4d8704a5aa1c2b3a23c4c4b9b26e71194, esp_lcd_new_dsi_bus,
MIPI_DSI_DEFAULT_ESCAPE_CLOCK_FREQ_MHZ=18, TxClkEsc2..20MHz comment and rounded
lane_Mbps/8/18. Native fixed960Mbps selects7, replacing original pinned f5c3654
integer-truncated6. Register field CLKMGR+08 TX_ESC_CLK_DIVISION low8 is from
[original LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h).
No new addresses/PHY analog timing assumed. CLKMGR0C07 => nominal120/7MHz escape,
timeout unchanged10MHz; report17142857Hz. Not physically measured. Attribution
Apache-2.0 retained; no foreign runtime/headers/roundf function imported.

[Final audit/captures/manifest](../audits/native-dsi-bta-escape.md): two final RAM
loads pass4 bounded reads each, stage10/header attempts3/oneword00FBA080/bytes
80 A0 FB/polls7/error0=error1=0/PHY15BD/FIFO50015/restored mask5/mode90000,
stable1/preserved1. Earlier2 divider6 loads rejected ST0bit20; no acceptance rule
relaxed. Intermediate divider7 captures with stale report retained separately.
Host37/37/four ASan+UBSan fixtures/C++98/two targeted mutants PASS, runtime gate
clean. Full predecessor checks pass; shell/SciCalc14/desktop recovered. No flash/SD
writes. Response word does not prove exact length/model. Electrical error cause
and detailed P4bit20 meaning remain unresolved; native cold panel init/video/
framebuffer/PSRAM/full desktop still pending. Default firmware still FreeRTOS.

### Quiet native reset integrated before DSI — 2026-11-14

Primary [Tab5 PDF](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/static/pdf/static/en/core/Tab5.pdf)
update2026-11-05 schematicp9/P4 LCD_RST/P5 TP_RST, p12/GPIO23 and p16 reset-release
input/pull-up; unchanged native100/100ms port documented in native-panel-reset.md.
[Preserved working BSP](https://github.com/souzamonteiro/maia-rtos/blob/d0886c3/platforms/tab5/components/m5stack_tab5/m5stack_tab5.c)
bsp_detect_display_type maps touch firmware1->ST7121,3->ST7123; this device reports1.
This is BSP variant policy, not independent die identification. No mapping from
DSI00FBA080 to an assumed model. Native guarded clock/DMA/supply facts unchanged
from earlier pinned TRM/SDK references; no new MMIO/pin/timing fact introduced.

[Integrated reset audit/captures/manifest](../audits/native-dsi-reset.md) records two
final RAM loads: MIPI sys0C0D4278/phy220/reset3C000040/DMAquiet1/supplyready1;
reset result0/stage9/changed1/elapsed3BD55 and3B5FEus hex, firmware1/status0,
banks/clocks/supply/GPIO input preserved1, followed by four bounded stable00FBA080
RDDID words each/errors0/restored controls. Earlier standalone reset had no proven
gate; this closes that limited integration gate. No cold power/electrical pulse/
visual/panel-startup proof. Host38/38, two sanitized fixtures/four mutants/invalid
profile PASS, native runtime gate clean; original shell/SciCalc14/desktop restored.
No flash/SD/parser/foreign-runtime changes. Next selected ST7121 command sequence;
video/framebuffer/PSRAM/full native desktop remain pending.

### Native ST7121 command program and generic FIFO space — 2026-11-14

Primary preserved [ST7121 driver](https://github.com/souzamonteiro/maia-rtos/blob/883e9a6/platforms/tab5/components/esp_lcd_st7121/esp_lcd_st7121.c)
883e9a6, panel_st7121_reset/reset_gpio=-1, vendor_specific_init_default,
panel_st7121_init:01/120ms then30 table entries with source delays+5ms. Port exact
31 packets/461 bytes/1150ms, max61bytes. Apache-2.0 source/attribution retained;
no foreign runtime/DPI code imported. BSP firmware1 policy selects this program.
No new vendor-register semantics guessed; data is the known-working board recipe.

Primary pinnedSDK f5c3654 [host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h)
gen_is_write_fifo_full uses GEN_PLD_W_FULL/bit3;
[HAL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_dsi_hal.c)
checks it before each payload write. Actual initial90015/internal-full bit19 with
front bit3clear blocked old conservative mask after8bytes/before header. Corrected
space predicate tobit3, retained both-level empty/full completion F007F=50015 and
all native guards/errors/budgets. No FIFO capacity or streaming inferred.

[Audit/captures/manifest](../audits/native-st7121-program.md): two final RAM loads
pass31 packets/all waits, A7/61bytes stage6/23polls/errors0, then four stable
00FBA080 responses each/stage10/PHY15BD/FIFO50015/modeB0000 restored/mask5/errors0.
Host39/39/two sanitized fixtures/C++98/five mutants/invalid profile/table equality
PASS; runtime gate clean. Original shell/SciCalc14/desktop restored, no flash/SD.
No register/state/visual readback yet; next bounded panel-state verification,
then DPI/video/framebuffer/PSRAM. Default full desktop still FreeRTOS-based.

### Bounded RDDPM and reported SleepOut/DisplayOn transition — 2026-11-14

Primary pinnedSDK [commands](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/include/esp_lcd_panel_commands.h)
LCD_CMD_RDDPM0A. [Linuxv6.12 DCS constants](https://github.com/torvalds/linux/blob/v6.12/include/drm/drm_mipi_dsi.h)
corroborate bit2 Display/bit4 Sleep positions; facts only, no source imported.
Supplier-hosted [Sitronix ST7121P V1.0](https://www.display-lcd.com/data/upload/admin/202509/68b935053144a.pdf)
2024/01 section6.1 p95/6.2.6 p103:0A/one byte, SleepOut1/DisplayOn1, available
in sleep-in/out. Actual P suffix unproven; used only to corroborate standard DCS,
not identify silicon. Independent standard definition cross-checks heading typo.
All SoC packet/register/guard facts unchanged from native-dsi-read pinned HAL/LL.

[Power audit/captures/manifest](../audits/native-panel-power.md): two final RAM loads
observe4 stable08 before and4 stable9C after selected program each, all stage10/
requestA06/headers3/polls6/oneword/PHY15BD/FIFO50015/errors0; host mode restored
90000/B0000/mask5. Bits14h change0->14h; no full-byte hardcoding. Confirms reported
power-state transition, not pixels/color format/all vendor registers. Host39/39,
ASan+UBSan/C++98/five mutants/invalid profile PASS, runtime gate clean.
Original shell/SciCalc14/desktop recovered; no flash/SD/parser/table/foreign-runtime
changes. Next DPI format/timing/clock before video/framebuffer/PSRAM/full desktop.

### Inactive native DPI register staging — 2026-11-14

Primary pinned SDKf5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[clock enums](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/clk_tree_defs.h)
DPIdefaultPLL240;
[HAL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_dsi_hal.c)
integer divider and per-duration lane-byte conversion;
[bus LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_ll.h)
HP+3C sourcebits6:5/divbits15:8/gate7;
[host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h),
[bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_brg_ll.h)
and matching register headers define masks/encoding. Working BSPc046903 ST7121
usesRGB565/720x1280/H2,40,40/V20,24,200/request70MHz =>240/div3=modeled80MHz;
PHY960/8=120MHz ->ratio3/2. No measured pixel frequency; clock stays gated.
Apache-2.0 attribution retained for adapted layout, no SDK runtime imported.

[Audit/captures/manifest](../audits/native-dpi-stage.md): two actual RAM loads pass
stage22/attemptFFF30(14stores),19 checked host/bridge config words, route223 retained;
HSA3/HBP60/HLINE1203/V20,24,200,1280; bridge totals802/1524/rawRGB5652.
MODE1/bridge0/DPI19D0/clockgateoff/update0/DMAquiet1/preserved1/duplicateBUSY1.
Four subsequent power9C reads each/error0=error1=0/controls restored. Host40/40/
sanitizer/C++98/five mutants/invalid profile PASS; runtime gate clean. Shell/SciCalc
14/desktop recovered, no flash/SD/parser changes. Route switching branch host-only,
no live latch/provider startup/active clock/output/pixels proof. Panel format still
to verify before activation. No framebuffer/PSRAM/full native desktop claim.

### Reported format selection and inactive DPI clock gate — 2026-11-14

Primary pinnedSDKf5c3654 [commands](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/include/esp_lcd_panel_commands.h)
0C read color/3A select; [clk_gate_ll](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/clk_gate_ll.h)
REF240bit30 HP+28; [DSI LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_ll.h)
DPIgate7 HP+3C. Shared reference divider unchanged except allowed provider bit.
Primary M5GFX28d47949 [Panel_DSI](https://github.com/m5stack/M5GFX/blob/28d47949bdc84f30881623476f555398e2194313/src/lgfx/v1/platforms/esp32p4/Panel_DSI.inl)
RGB565 setColorDepth/init_dpi and COLMOD55 init_panel; no vendor runtime imported.
Supplier ST7121P V1.0/2024/01 p105 corroborates DBI low3=5(16bpp), initial00;
P suffix/wire-type applicability unproven, tablep56 listsRGB888. See audit for
qualification; don't equate reported DBI mode with actual pixel/wire acceptance.

[Audit/captures/manifest](../audits/native-dpi-clock.md): first00 read halted before
write; final two RAM loads select3A55/00->05, verify four reads, then clock223->2A3/
stage4/mask2/provider58170503 unchanged. MODE1/bridge0/DPI19D0/update0/DMAquiet1;
four post-clock color05 and power9C responses each/errors0/restored controls.
40/40 host tests/two sanitized fixtures/C++98/six mutants/invalid profile PASS,
runtime gate clean; shell/SciCalc14/desktop recovered. No flash/SD/parser/table
changes. Logical gates/model80MHz only, provider-off branch host-only; no measured
frequency/live latch/pixels/DMA/framebuffer/PSRAM/full native desktop proof.

### Native host VPG, illumination and command recovery — 2026-11-14

Primary pinned SDKf5c3654 [DSI host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h)
`dpi_set_pattern_type`, `set_clock_lane_state`, `enable_video_mode` and
[host register definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_dsi_host_reg.h):
VPG16/mode20/orientation24 at+38, AUTOclockbits1:0 at+94, command/video0 at+34,
shadow controls+100. [SDK pattern selector](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/dsi/esp_lcd_panel_dpi.c)
uses host VPG with bridge DPI output off. [Tab5 PDF](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/static/pdf/static/en/core/Tab5.pdf)
update2026-11-05 p12 G22/LEDA, preserved BSPe92305a DC HIGH100%; pinned
[GPIO fields](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/gpio_reg.h)
output256/OEN10/invert9,11/OD2 and [mux](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/io_mux_reg.h)
MCU_SEL14:12=1. New native transition/light code original MIT, parameter facts only.

[Audit/captures/owner observation/manifest](../audits/native-dpi-pattern.md) record
first black screen and final stable bars confirmed by owner after temporary native
GPIO22 illumination. Final one RAM load, five samples/errors0, no bridge/update/
DMA, exact stopped command/LP/VPG/GPIO restoration and four9C replies. This proves
visible native host-pattern output on this board, not bridge/DMA/framebuffer
pixels, physical80MHz, colorimetry or cold standalone PLL startup. Host41/41 and
negative/ASan/UBSan checks PASS; original flash firmware preserved/restored.

### Pattern orientation correction — 2026-11-14

Owner clarified the stable native VPG bars appeared HORIZONTAL. The previous
“vertical” description came from the SDK enum/question wording, not a measured
screen orientation. Captured VPG_ORIENTATION24=0 remains unchanged. Production
[HAL at58e8f47](https://github.com/souzamonteiro/maia-rtos/blob/58e8f47/platforms/tab5/main/hal/hal_esp32.cpp#L104)
selects `LV_DISPLAY_ROTATION_90` and software rotation. Native panel720x1280 and
logical desktop1280x720 are separate coordinate spaces. No firmware change or
hardware rerun; see [correction](../audits/native-dpi-pattern-orientation.md).

### Native bridge enable and WT update publication — 2026-11-14

Pinned SDKf5c3654 [bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_brg_ll.h)
`enable/update_dpi_config` and [register definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_dsi_bridge_reg.h):
EN+04 bit0 R/W, DPI_UPDATE+44 bit0 WT (write1 updates DPI_*), output+40 bit0,
INT_ENA+50/INT_RAW+58 underrun0. [DPI setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/dsi/esp_lcd_panel_dpi.c)
enables bridge before update. Native original MIT guarded policy uses these facts,
no runtime imports. No completion ACK exists in the cited WT interface; a read0
or an issued store is not proof the live latch applied. No trigger read/RMW/poll.

[Bridge audit/captures/manifest](../audits/native-dpi-bridge.md) records final RAM
EN0->1/stage4/mask3/request1, cached config unchanged, MODE1/LP0/DPI19D0/DMAquiet,
IRQ_RAW0/PHY15BD/FIFO50015/errors0, four subsequent power9C replies with restored
controls. Host41/41/negative/sanitizer checks PASS. No pixel/output/latch-completion
claim; original firmware restored. No new pin/timing/rotation/PLL fact introduced.

### Native SRAM tile/LLI construction, DMA inactive — 2026-11-15

Pinned SDKf5c3654 [LLI layout/setters](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h),
[register types](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_struct.h),
[enums](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/include/hal/dw_gdma_types.h),
[map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h),
[DPI initializer](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/dsi/esp_lcd_panel_dpi.c):
64-byte item layout,64-bit source/master1 increment and DSI/master0 fixed50105000,
LLP physical/master1, count-minus1, control width/burst fields, valid/last31/30.
Original native MIT encoder; host-only SDK types oracle confirms fields/map.
Memory/cache ROM facts reuse TRMchip1.3v0.4 §7.3.1 pp451–454 and pinned ROM bindings
from [earlier DMA proof](../audits/native-vdma-transfer.md); no new cache API fact.

[Audit/captures/manifest](../audits/native-dpi-dma-tile.md) records one RAM load:
22,272byte owned NOLOAD reservation and NC-only fill/readback of11,520byte tile plus
160LLIs, hashes/guards match independent host model, peripheral snapshots unchanged,
DMA inactive and four power9C/error-free replies. Host42/42 plus sanitizers/mutants/
SDK oracle PASS. No engine descriptor fetch/transfer/live latch/pixel/PSRAM claim.

### Inactive solid channel/bridge staging and silicon observations — 2026-11-15

Pinned SDKf5c3654 [DMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
channel flow/handshake/burst/priority/outstanding setters, [register types](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_struct.h),
[bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_brg_ll.h),
[bridge registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_dsi_bridge_reg.h):
contiguous fixed-source64-bit/M2P/DMAC/HW DSI0 config and bridge count7:4=1,
controller0, multiblock28off, threshold768/burst256. A4-bit direct count cannot
encode160; do not activate the earlier tile list without a verified new contract.
[Chip1.3 TRMv0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
register5.12 pp357–358 describes AWLEN range; final field15 verified. Exact cause
of16->15 readback is open. Host SDK types oracle checks register encoding only.

[Audit/captures/manifest](../audits/native-dpi-dma-stage.md) preserve a read fault
at optional status-fetch address50081148 despite SDK RW description (excluded now,
fetch/writeback off), strict AWLEN16 refusal/read15 and final stage18/maskD975
with source4FF10E80/CTL01C1B51/CTL1F8000/CFG1A020001/globalCFG0/channel0/outputoff,
unchanged memory/peripherals and four9C/error-free replies. Host42/42, sanitizers,
seven runtime mutants PASS. No activation/transfer/pixels or physical burst claim.

### Finite DSI DMA completion and qualified raw counter — 2026-11-15

Pinned SDKf5c3654 [DPI init](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_lcd/dsi/esp_lcd_panel_dpi.c),
[host LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_host_ll.h),
[bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_brg_ll.h),
[DMA LL/registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h),
[TRMchip1.3v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.7 pp337–338/§5.7.4 and reg5.27 p375: activation/disable/drain and documented
item-count interpretation. Actual independent SRAM byte-copy proof at widths8/64
and counts8/256/4096 yields rawN-1, contradicting literal wording; scope qualified
on this board, root cause open. No universal counter convention assumed.

[Frame audit/captures/manifest](../audits/native-dpi-dma-frame.md) preserves initial
count refusal and qualification's HOST FAIL (later byte-proof reevaluation), then
final active/natural-done/raw383FF/items38400, FIFO0/latched errors0, restored
command/LP/output/global/channel/GPIO and four9C replies.967 polls/13550us is one
diagnostic sample, not WCET/frequency. DMA-done still required for display. Raw
underrun at existing413-line discard threshold and no independent visual-red
confirmation: no all-pixel/continuous-refresh acceptance. Host42/42 + sanitizers/
negative checks PASS; no FreeRTOS runtime imported; original flash preserved.

## Bounded native DMA refresh and completion rearm — 2026-11-15

Pinned SDKf5c3654 [DW-GDMA registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h),
DMAC_CH1_INTCLEAR0_REG +198, WO completion/disabled bits0,1,3,4,30;
mask4000001B excludes errors. DSI/timing/counter sources unchanged from
[finite-frame audit](../audits/native-dpi-dma-frame.md), chip1.3 TRM v0.4
§5.5.7 pp337–338 and §5.27 p375. [Refresh audit](../audits/native-dpi-dma-refresh.md)
records400 finite DMA frames/399 checked rearms/92160000 items/errors0/recovery
and four9C replies; user explicitly ready before upload and confirmed stable red.
Single elapsed6109505us sample, not WCET/frequency/all-pixel coverage. Existing
underrun discard threshold413 unchanged. No foreign runtime; original flash kept.

## Two-block SRAM list fetch, writeback and source AXI length — 2026-11-15

Pinned [DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
and [registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h),
CFG0 LIST3/LLP64-byte/master1, CTL0 widths/source/destination increment controls,
CTL1 ARLEN_EN bit6/ARLEN14:7; [TRM chip1.3 v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.4.2 pp334–336 LLI update/writeback/VALID clear, register5.12 p357 burst length,
§5.5.7 pp337–338 drain. [List audit](../audits/native-vdma-list.md) preserves automatic
ARLEN data refusal/actual32byte groups and exact successful copy after override
EN1/field0. SRAM LLIs receive count/status/VALID-clear writes even with peripheral
status-fetch bits0. Exact32768-byte proof+writeback/guard checks, no display or
universal burst-encoding inference. No SDK headers/runtime in target.

## Native five-node spatial display chain — 2026-11-15

Pinned SDKf5c3654 [bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_brg_ll.h)
`set_multi_block_number`, [bridge registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_dsi_bridge_reg.h):
count5 at+88[7:4]/DMAC flow and multi-block+6C[28].
[DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
LLI/LIST3 and fixed/increment/source burst controls; [TRM chip1.3 v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.4.2 pp334–336 LLI writeback/VALID clear/completion and §5.5.7 pp337–338 drain;
register5.12 p357 ARLEN. [Spatial audit](../audits/native-dpi-dma-spatial.md) records
400 finite five-block frames, exact per-node count/status writeback, rawE0FF,
guards/preserved source/tail/restored GPIO/commands and four9C replies. User
confirmed four stable large color bands after readiness; narrow eight-row strip
not identified. No all-pixel visual acceptance. No new runtime/header dependency,
no timing/rotation/flash/SD changes; elapsed6109911us is one diagnostic sample.

## Central32-row incremental-source tile — 2026-11-15

[Central audit](../audits/native-dpi-dma-center.md) records separate46848-byte NC
reservation, source720x32/list5, marker native rows624–655. Geometry/software-only
change uses previous [spatial primary sources](../audits/native-dpi-dma-spatial.md):
[SDKf5c3654 DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h),
[bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_dsi_brg_ll.h),
[TRM chip1.3 v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.4.2 pp334–336, §5.5.7 pp337–338, reg5.12 p357, §7.3.1 pp451–454.
No new MMIO/timing fact. Actual400 frames/complete five-node writeback/rawE0FF/
drain/errors0/recovery/preserved source4B6A57C5/guards/power9C PASS. Owner clarified
initial fault/other answer: stable aligned colored segments in center, as intended;
same image/run, no repaired-defect or repeat-test claim. Per-pixel/PSRAM/native
desktop not accepted. Elapsed6109902us sample only. No foreign runtime imported.

## P4 HEX/X16 PSRAM route and read-only controller state — 2026-11-15

[PSRAM audit](../audits/native-psram-state.md) pins SDKf5c3654
[HEX implementation](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c),
[P4 Kconfig](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/esp32p4/Kconfig.spiram),
[controller LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h),
register files reg_base/hp_sys_clkrst/spi_mem_s/spi1_mem_s/pmu/efuse and ldo_ll
unit mapping. Named register sections/fields detailed in audit; host oracle compares
all36 addresses/gate masks to unchanged pinned headers. Working boot says HEX/X16,
not Octal. Native read-only54 observations stable, inherited AXI_REQ_EN0; no array,
MR identity or cold initialization proof. No SDK headers/runtime in target. Host47/
47, sanitizers and failure guards PASS; original desktop recovered after RAM test.

## Native inherited HEX device identity — 2026-11-15

[Identity audit](../audits/native-psram-identity.md), SDKf5c3654
[HEX source s_get_psram_mode_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c),
[P4 command-port registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi1_mem_s_reg.h),
[controller LL common transaction](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h):
4040/16bit command/32bit MR address/read16 or8bits/dummy12 for preserved200M mode,
OPI_DTR/CS1. Native code bounded direct reads, no ROM driver call. SDK data-macro
oracle checks all ten addresses/masks/startbit. Actual8D30/A0DF/20/4B repeated,
AP/density7/32MiB/gen4/KGD6/X16 and exact controller/root restoration PASS. Busy
edge unobserved; poisoned receive value changed to valid repeatable device data.
No cold init/array/mapping/frequency or timing proof. Host48/48 and failure checks
PASS; original firmware recovered. No SDK runtime imported or device-mode writes.

## PSRAM warm XTAL clock qualification and VO2 bit correction — 2026-11-15

Primary register sources, pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[psram_ctrlr_ll](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h),
`_select_clk_source` XTAL0/MPLL1, `_set_core_clock_div` divide-minus1,
`_enable_core_clock`, `set_bus_clock` N/H/L encoding;
[hp_sys_clkrst_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h),
PERI_CLK_CTRL00+30 source[13:12]/core-enable15/core-divider[23:16];
[spi_mem_s_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi_mem_s_reg.h), SRAM_CLK+50,
and [spi1_mem_s_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi1_mem_s_reg.h), CLOCK+14:
divide2=10001, divide4=30103. Native policy gates core before changing source,
selects XTAL with existing divide4, enables core, then sets both divide2. Restore
both divide4 before gating/restoring original source. This is native policy,
not a vendor guarantee about unmeasured clock transitions. Controller state is
not accessed while core gated. Qualified Tab5 ROM esptool XTAL40MHz supplies
nominal20MHz interpretation; no physical frequency measurement is claimed.

[ldo_ll](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ldo_ll.h),
voltage_to_dref_mul unit1/1900 override, set_owner and adjust_voltage;
[pmu_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/pmu_reg.h),
EXT_LDO_P1_0P1A+1D0 / ANA+1D4;
[efuse_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/efuse_reg.h),
MAC_SYS2 VO2 DREF[31:28], MAC_SYS3 MUL[5:3]. **Correction:** VO2 software owner
bit7 is not XPD; XPD is bit8. Earlier identity code/audit described bit7 as power.
Actual previous target control40200180 had both enabled, so prior observed reads
remain valid. Native mode guard now checks XPD8; host negative rejects owner-only80.
Clock profile additionally requires owner1, select0, bypass0, nonzero calibration
pair matching analog DREF/MUL and qualified rev1.3/eFuse schema/error checks.
No VO2 programming, voltage measurement, cold power-up, PSRAM mode writes or
array/MMU/cache readiness are inferred. Source/mask oracle is host-only;
native build imports no vendor headers or runtime.

## Ported HEX PSRAM training-array transfers — 2026-11-15

Primary implementation [ESP-IDF mspi_timing_by_dqs.c](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mspi_timing_by_dqs.c),
pinned f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0, Apache-2.0,
`mspi_timing_config_psram_write_data/read_data`: split into <=64byte FIFO chunks,
byte offset advances by chunk size; SYNC_WRITE8080 / SYNC_READ0000, command16 /
address32.200M configured device profile uses read26/write12 dummy bits. Source
[HEX implementation](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c)
mode fields fix MR0 lt1/readlatency4/drive0, MR4 write latency1, MR8 X16/burst2048.
[Controller LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h)
common_transaction selects OPI_DTR/CS1 on command port3. Adaptation retains that
algorithm/protocol and replaces SDK/ROM command engine with bounded native code.
[spi1_mem_s_reg.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi1_mem_s_reg.h)
USER MOSIbit27/MISObit28, MOSI_DLEN+24/MISO_DLEN+28 bits[9:0] length-minus1,
W0..W15+58..94 plainR/W FIFO. Host SDK oracle checks these facts; target imports
no SDK headers. No claim of a PSRAM device ACK from an idle command alone;
independent patterns/readback must establish actual data transfer. First4096
physical bytes are an explicit boot-exclusive training reservation, not an
inherited SDK heap allocation or assumed CPU virtual address. Warm powered modes,
DQS/DLL and nominal20MHz clock profile remain preconditions, not cold-init proof.

Correction during actual array testing: raw byte-valued command addresses while
MR8=4B (X16) alias CA10. Two refused images/captures retained. Samples show
read0..127 equals expected1024..1151, not random signal corruption. The small SDK
DQS-training algorithm is not a general linear-byte allocator for inheritedX16.
Primary [AP Memory APS256XXN-OBx9 datasheet](https://www.apmemory.com/en/downloadFiles/0325021716tb786912),
rev1.2 Jan3,2025, PDF p11 §§7.1–7.4/table: X8 byte vs X16 word addressing,
CA10 ignored in X16; p16 §7.7 Figures12/13: mode reads/writes use DQ7..0 even inX16,
MR8 is8bits and write latency1 independent of MR4; p21 Table19: MR8bit6 selects
X8/X16 and switching after power-up is supported. PDF downloaded from primary URL,
text extracted and pages11/16/21 rendered/visually inspected with macOS PDFKit
(Poppler absent). This is a protocol-family reference, not identification of exact
package part number. Native adaptation follows SDK CONFIG_SPIRAM_USE_8LINE_MODE:
claim exactMR8=4B, write0B via C0C0/address8/one-byte data/no dummy, verify readback,
then byte-addressed training only with private X8 claim/profile0B. Restore4B by
checked write/readback before restoring clock. No guessed address transformation,
reset opcode, clock delay, or adjacent-byte reads beyond the one-byte mode value.
Initial raw-offset tests do not prove a contiguous4KiB physical aperture or saved
contents restoration; they failed before restore and were reset. All PSRAM was
boot-exclusive, no live external-memory clients/flash/SD writes. Successful X8
mode+data+restore acceptance must come from subsequent actual device capture.

## PSRAM AXI guard register correction — 2026-11-15

Pinned [spi_mem_s_reg.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi_mem_s_reg.h),
CACHE_FCTRL+3C: AXI_REQ_ENbit0 / CLOSE_AXI_INF_ENbit31. Companion
[spi_mem_s_struct.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi_mem_s_struct.h)
mem_cache_fctrl offset3C vs mem_ctrl1 offset0C. Previous native mode/clock/array
code incorrectly used CTRL1bit0 as an AXI exclusion guard. Earlier documented
AXI-off inference was therefore not register-verified; actual byte tests remain
valid evidence, with caller-enforced boot-exclusive/no-live-client preconditions.
Current helper reads actual5008E03C and requires(mask80000001)==80000000, both
initially and during ownership checks, only with accessible clocks. Old CTRL1
bit0 restriction remains an additional warm-profile clock-mode restriction,
not an AXI claim. Snapshot's27 words unchanged; dedicated AXI before/final records
provide extra evidence. New actual full X8 pattern/mode/clock recovery run reports
C0000000 before/after and hostPASS; this validates actual closure for this run,
not a retroactive measurement of old captures. Host SDK address/offsetof/mask
oracle and negative actualAXI-enabled/open fixtures prevent repeating the mistake.

## Native PSRAM CPU-window port prerequisites — 2026-11-15

Pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[HEX config](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c),
s_config_mspi_for_psram/s_set_psram_cs_timing; [controller LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h):
command16/addr32, read26/write12 dummy for known200M latency mode, DDR/variable
dummy/no swap, OCT command/address/data, HEX data disabled for X8, AXI and splice;
CS setup4/hold4/ECC4/hold-delay3 (stored-minus1). [MSPI timing LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mspi_timing_tuning_ll.h)
pin_drv_set2 and enable_dqs true: twenty PSRAM pads only, no flash pads. Companion
[iomux_mspi_pin_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/iomux_mspi_pin_reg.h)
base500E1200, regular drive[13:12], DQS drive[16:15]/XPD0, phase/delay preserved.
[spi_mem_s_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/spi_mem_s_reg.h)
CTRL1+0C splice25/26, CACHE_SCTRL+40 lengths/phases, SRAM_CMD+44 OCT/HEX/dummy,
commands+48/+4C, DDR+D8, SMEM_AC+1A0, real CACHE_FCTRL+3C AXI enable/close.
FIFO+178 all six empty flags[31:26] must reachFC000000 under bounded polls.
PMS attrs+130..13C require RW3/ECC0, default PMS0 base0/+140 and size4096/+150;
SDK ECC source documents default region0..256MB. ECC_CTRL+174 address conversion
bit20 must be0. No unit guessed from register names; only exact qualified default.

[MMU HAL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mmu_hal.c)
map-region algorithm and [MMU LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mmu_ll.h),
[ext_mem_defs](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/ext_mem_defs.h):
64KiB pages, per-PSRAM table INDEX5008E380/CONTENT5008E37C, value physical-page |
PSRAM-valid bit11 | access-PSRAM bit10. Proposed fixed native reservation physical
[0,2MiB) maps VADDR4B800000..4BA00000 via slots896..927; this geometry is native
policy, not an inherited SDK heap address. [eFuse](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/efuse_reg.h)
REPEAT_DATA1+34 SPI_BOOT_CRYPT_CNT[20:18], odd popcount enabled per efuse_ll/MMU LL;
unimplemented encrypted path refused, no sensitive-bit mapping assumption.

[MMU/cache HAL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/cache_hal.c),
[ROM cache declarations](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/esp32p4/include/esp32p4/rom/cache.h)
and [ROM bindings](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/esp32p4/ld/esp32p4.rom.ld):
ROM_Boot_Cache_Init4FC003DC as RAM-app mmu_hal_init does; L1D enable4FC004F4 and
L2 enable4FC00504, autoload0, Get_Mode4FC003D0. Get_Mode struct size/line/ways/type
layout and cache-type5 query checked from header. WB+invalidate4FC003FC and
invalidate4FC003E4 use map30 (L1D bit4/L2 bit5) on ONLY owned window. These are
immutable chip ROM services, not SDK/FreeRTOS runtime; no ROM SPI helpers/callback
interfaces. Global cache/flash-MMU bootstrap is a boot-lifetime ownership change,
not undone by window_stop; no flash storage write. ROM internal wait WCET is not
established; CPU bus faults/stalls need actual target diagnostics/reset recovery.
[SDK linker layout](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_system/ld/esp32p4/memory.ld.in)
keeps lowSRAM4FF00000..4FF2CBD0 independent of cache size, ROM reserve below
4FF40000, high SRAM ends4FFC0000 minus cache size. Thus supported128/256/512KiB
L2 cache layouts exclude the qualified native low160KiB window; do not infer
S3-style cache allocation at lowSRAM start. No extension of RAM-load window.

Controller/MMU/cache integration is now HARDWARE-TESTED in the exclusive warm
boot profile: all524288words over2MiB matched FNV2E4E04FE; direct SPI read
after cache sync independently matched4096bytes. See [window audit](../audits/native-psram-window.md)
for exact restoration boundaries, actual capture and remaining startup/speed gates.
No generic nocache alias for PSRAM inferred from L2MEM-only cache_ll macros.

## PSRAM DMA source qualification — 2026-11-15

Pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
master1 supports L2MEM/ROM/MSPI Flash/PSRAM, ordinary mapped address used as SAR;
source/destination increment, width64 enum3, source MSIZE1/4/16 enum0/1/3.
[registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h)
CTL0+18 widths[10:8]/[13:11], sourceMSIZE[17:14], CTL1+1C ARLEN_EN6/
ARLEN[14:7]. Explicit candidate fields0/3/15, NOT automatic ARLEN; encoding is
qualification input, not yet assumed hardware proof. Native test requests4096B
from three offsets0/65408/1FF000 within the owned2MiB window, after window sync;
known deterministic full-window pattern provides independent byte oracle. Middle
source crosses a64KiB page. Dedicated4352B SRAM aligned128,128B guards; ROM sync
only this owned internal region then existing L2MEM NC alias+40000000. No PSRAM
nocache alias inferred. Save/restore12 channel configuration words; raw/status
progress and intentional status clears are not restored. MIPI clocks/peripherals/
other channels preserved; disable/drain before releasing source/destination.
Boot-only/all clients stopped, no IRQ/task/SMP integration. Actual9x4096B target
copies all matched, including page crossing/tail; fields0/3/15 with MSIZE1/4/16
are now qualified for these memory transfers. See [DMA audit](../audits/native-psram-dma.md)
for capture, restoration and performance limits.

## Native full-frame PSRAM DMA destination write — 2026-12-10

Primary register references: ESP32-P4 revision 1.3 TRM pre-release v0.4,
DW-GDMA §5.3, p.349
([official PDF](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf));
pinned ESP-IDF revision
[`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0),
[`dw_gdma_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
and
[`dw_gdma_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h).
These documents/source establish the controller/register reference only; the
target capture below establishes the specific tested behavior.

One RAM-only probe on the Tab5 completed 450 memory-to-memory DW-GDMA transfers
of 4,096 bytes each from internal SRAM to the 1280x720 RGB565-sized PSRAM range
starting at `0x4B800080`, using the qualified nominal 200 MHz warm profile.
All 1,843,200 destination bytes matched the deterministic pattern; 128-byte
guards and source were intact. Cache preparation/invalidation reported success.
The ROM cache routine declarations/bindings and owned-window synchronization
limits are documented in the
[PSRAM CPU-window source evidence](#native-psram-cpu-window-port-prerequisites--2026-11-15).
The probe restored 460,864 words covering the destination and guards to its
diagnostic PSRAM window pattern and verified them; this is not recovery of
arbitrary pre-test application bytes. `raw=0x1FF`, DMA status/common status zero,
channel configuration restored, unrelated state preserved, and final direct
window/recovery checks matched 4,096 bytes each.

The original runner invocation returned 1 because its host evaluator expected
the legacy 2 MiB tune count. The current evaluator was then run on the captured
firmware records, excluding only the stale `[HOST] ... FAIL` summary, and
returned PASS; the target was not uploaded again. The original log and image,
ELF, map, CMake cache, and all five captures are in
[`native-psram-dma-write-20261209`](../../../maia-rtos-recovery/native-psram-dma-write-20261209/);
see the [audit](../audits/native-psram-dma-write.md) for profile, validation,
recovery details, and limits.

This is a boot-exclusive M2M destination-write qualification, not evidence of
camera/CSI/ISP DMA, a generic PSRAM buffer/cache API, concurrent display/camera
ownership, cold startup, video, or timing guarantees. Sensor, MCLK, CSI and ISP
were not activated. UQ-007 remains open for camera-specific cache/ownership
integration; UQ-014/UQ-016/UQ-027 also remain open.

## Native operational PSRAM clock port — 2026-11-16

Pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[analog-I2C patch](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/patches/esp_rom_regi2c_esp32p4.c)
regi2c_enable_block/read_impl, Apache2 port: analogmaster0, slave63/address2,
WR_CNTL24=0/read, BUSY25, data[23:16]; routing conf1/2 masks00FFFFFF, selectMSPIbit9.
Native driver requires existing clock/resetidle, saves/restores both routing words,
checks both mastersidle, bounded waits/two repeated reads, no analog write command.
[regi2c_mpll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/regi2c_mpll.h)
DIV[7:3]/REFDIV[2:0]; [clock LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/clk_tree_ll.h)
clk_ll_mpll_get_freq_mhz formula40*(div+1)/(refdiv+1), only reliable powered.
Power check PMU_RF_PWC+15C MSPI_PHY_XPD24, LP_CLKRST_HP_CLK_CTRL+40 MPLL_EN28;
HP_SYS_CLKRST_ANA_PLL_CTRL0+BC MSPI_CAL_END8/STOP9 required, never programmed.
[register map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h)
LPAON50110000, LPPERIPH50120000; analogI2C50124000, conf1+1C/conf2+20;
LPPERIclock+0 I2CMST27/reset+8 I2CMST26, PMU50115000, LP_CLKRST50111000.

[PSRAM controller LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h)
_select_clk_source MPLL=1/XTAL=0, corediv storedminus1, busclock div2=10001 /
div4=30103. Native policy: genuineXTAL20/X8claim and closedAXI; accept only existing
MPLL400, use corediv1 and busdiv4=100MHz or2=200MHz. Gatecoreoff before mux; slower
source before lowering divisor on return. No PLLpower/config/calibration or flash
clock changes. These are calculated nominalrates, not measuredclock frequencies.
[HEX device setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c)
200M latency profile readLC14/regLC7/writeLC7 already validated by privateX8claim;
window port retains DQS/padphase inherited from warmdevice. Actual CPU/cache/raw
and DMA data qualification required at newrate; no cold/DQS-tuning claim yet.

Operational-clock qualification found two retained refusals: DQS pads must be
prepared before clock selection (SDK order), then phase0 at200MHz still produced
persistent wrong bits during16-item DMA, despite fullCPUdata match. Samples show
bit1/2 differences with correctCPUreads, not merely late destination visibility.
Now adapt [DQS phase algorithm](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mspi_timing_by_dqs.c)
get_psram_tuning_phases/select_best_tuning_phase and
[LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mspi_timing_tuning_ll.h):
four phases67.5/78.75/90/101.25degrees encoded0..3, both DQS pinsPHASE[2:1].
Native sweep initializes/verifies reference2MiB at20MHz first, then read-onlyDMA
9address/burst cases at each phase, requires safe completion/config/windowrestore
before moving to next candidate. Byte mismatch is training evidence only; control/
guard/stop errors remain fatal. Select first phase of longest passing consecutive
run, no zero-pass fallback. Final fullCPUwrite/read/DMA/raw recovery must pass.
This is phase qualification, not full SDK31-point delayline calibration, coldboot,
temperature/voltage margin or productionconcurrency acceptance. PrivateX8claim
already validates profile at20MHz; fast mapping uses that exclusive claim rather
than issuing mode commands at deliberately unqualified training phases.

Four-phase sweep initially found no complete passing phase (all6/9copies).
Review of psram_ctrlr_ll_enable_dll revealed another required SDK startup step:
MSPI2 AXI uses SPIMEM2.smem_timing_cali+190bit5; MSPI3 command DLL uses
SPIMEM2.mem_timing_cali+180bit5, **not** only MSPI3 ownD4 register. Both actual
warm+180/+190 words were1 (DLL disabled), so padphase changes alone were not full
sampling setup. Fast clock ownership now enables both bit5 and restores exact
saved words after XTAL return. Snapshot model updated only after guarded readback;
window saves/restores the enabled DLL profile, then clock stop restores originals.
Independent pinned SDK struct-offset/bit oracle and dropped-store tests cover both.
No guessed wait/lock bit, PLL adjustment or PSRAM mode write added.

Final actual200MHz qualification now PASS: bothDLLwords1->21->1, MPLL99 twice/
400MHz, four phasecandidates each9/9copies, final2MiB CPU hash2E4E04FE and9/9DMA
copies. All45copies byte-exact, guarded cleanup/mode/clocks/window restored and
desktop verified. See [operational audit](../audits/native-psram-fast.md) for
four retained refusals, source hashes, full capture and remaining warm-only limits.

## Full native PSRAM framebuffer transfer — 2026-11-16

Pinned SDK f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
master1 reads MSPI PSRAM, master0 writes DSI FIFO50105000. Contiguous single block,
64bit/increment source, sourceMSIZE16 enum3, explicit ARLEN_EN/field15 (qualified
in native200MHz M2M). Destination fixed256items/AWLEN15 retains earlier display
path. Register plan CTL0=1CDB41 / CTL1=F87C0,230400items/full1843200B frame. No LLP.
[registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h),
sourceSAR can advance only within owned aligned frame span; before each rearm,
verify previous recovery/idle, clear only qualified status flags, rewind SAR.
Bridge single-block controls, status/DMA-done/rawN-1/drain/recovery unchanged from
finite solid-frame path; no relaxed display completion or new unverified status.

Fixed native policy: framebuffer4B800080..+1843200 in owned2MiB window,128B prefix
and all unused tailA5 guards; cache writeback/invalidate before private DMA claim.
Window sync/stop refuses while DMA owns source; release requires live memory guard,
MMU table and actualDMA clock/disabled/drained checks. Caller immutability/exclusive
boot still mandatory; no thread/SMP/ISR/allocator safety claim. Public legacy solid
API keeps SRAM-only bounds; framebuffer path is separate private diagnostic.

Production reference `platforms/tab5/main/hal/hal_esp32.cpp` sets software
LV_DISPLAY_ROTATION_90. Vendored [LVGL draw rotation](https://github.com/lvgl/lvgl/blob/v9.2.2/src/draw/sw/lv_draw_sw.c)
rotate90_rgb565 maps logical(x,y) to native(y,width-1-x); actual local source and
version checked during implementation. Test picture uses inverse logicalx=1279-
nativey/logicaly=nativex, with four large numbered red/green/blue/yellow corners,
white grid/border and central six-color rectangle. Native720x1280/logical1280x720;
no panel MADCTL/production timing change. Host corner/mapping/hash tests precede
hardware/visual proof. Electronic4frame run and visual1000frame run are distinct;
visual requires fresh owner readiness. New integration pending actual target.

First actual electronic integration completed all4 full frames with hashE3D71BEF
unchanged, guards retained, raw383FF/items921600/DMAstatus12/errors0/drain/release1,
3checked SARrewinds, total65383us. Nine preliminary PSRAM-to-SRAM copies also
byte-exact. Native memory/mode/clock restoration and fourRDDPM9C replies passed.
Initial host evaluator incorrectly required whole DPI control register0; actual
inherited/returned disabled value19D0 preserves configuration with enablebit0clear.
Evaluator now compares exact originalDPI_BRIDGE_IDLE word and checks enable0.
Same recorded device output before host reset/status footer re-evaluatesPASS;
original raw log/hostFAIL retained, no synthetic log or hardware rerun. Visual
acceptance remains pending fresh owner readiness; no visible-picture claim yet.

Actual prolonged1000frame run now strictPASS:230400000items/999rearms/15282355us,
all errors0/sourcehashE3D71BEF unchanged, guards/memory/mode/clocks/MMU recovered.
Fresh owner readiness then qualitative complete/stable/correct orientation
confirmed. See [framebuffer audit](../audits/native-framebuffer.md) for exact
logs, original electronic verifier refusal, source/runtime gates and limits.

## Native DW-GDMA completion interrupt — 2026-11-16

Pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0
[interrupt sources](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/interrupts.h):
ETS_DW_GDMA_INTR_SOURCE=24, ETS_MAX_INTR_SOURCE=128. [Core0 matrix](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/interrupt_core0_reg.h)
GDMA_INT_MAP=500D6060,6bit CPUline;128 map words contiguous. Native single-owner
policy selects the first free CLIC17..47 after scanning every other producer and confirming
line disabled/nonpending and DMAidle; restores exact previous route/control.
CLIC register layout/level/nonvectoredM-mode uses existing verified timer-port
facts; [soc_caps](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/soc_caps.h)
provides32 CPUinterrupts. CLIC16 remains the native timer; selection17..47 is native policy, not an SDK allocated handle.
[DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h):
globalCFG bit1 INT_EN, channel INTSTATUS_ENABLE0+80 generation versus
INTSIGNAL_ENABLE0+90 propagation. Native ISR masks propagation before waking
worker; completion/source release still require actualcount/done/drain guards.
No SDK IRQ allocator/runtime linked. Task/IRQ/stop target validation is recorded in the native LCD stream audit.

Native async LCD engine/service: start publishes one hardware frame under local
IRQ exclusion, returns immediately; DW-GDMA ISR masks globalINT_EN bit1, latches
status predicate and notifies native owner. Worker verifies actual done/raw383FF/
naturaldisable/FIFOs and qualified recovery before rearm, with IRQs enabled during
hardware wait. Residual drain uses bounded-deadline1tick sleeps, not a frame-long
spin. Unknown/unclaimed externalIRQ remains fatal; ownedIRQ uses existing trap
context and scheduler epilogue without advancing timer ticks. Service uses native
coalescing notifications plus predicate,100tick frame timeout and32poll error
cleanup. Source remains immutable/claimed until guarded actual stop/release.
No heap/printing/cache maintenance in ISR. Single-session warm native service;
source updates/reinitialization/SMP/margin qualification are separate open gates.


Native LCD publication/reuse (software ownership extension, no new MMIO facts):
CPU edit lease freezes window sync/stop/release while the owner draws with IRQs
and scheduling enabled. Begin requires the already qualified channel/controller
idle and MMU/table guards; publish uses the existing pinned ROM cache writeback
binding and bounded MSPI drain before returning the lease to DMA. Cache ABI,
range/line and MMU facts remain those cited for the native PSRAM window. Warm
prepare after clean stop reuses the checked DMA configuration, restores its IRQ
signal mask and reacquires the proven-free matrix/CLIC route; it does not reset
or cold-initialize the panel/PSRAM. Prior failed or uncertain state stays refused.
Evidence: [LCD lifecycle audit](../audits/native-lcd-lifecycle.md).


Native ST712x contacts / concurrent I2C — 2026-11-16:
[Sitronix TDDI Interface Protocol A v01.11,2023-12-25](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/ST7123-TDDI-Interface-Protocol-V01.11.pdf.pdf),
local `ST7123-TDDI-Interface-Protocol-V01.11.pdf.pdf`: p9 section5.3.2 sequential
16bit high/low-pointer read with STOP before data START; pp12-13 report map
(maximumX0005/6,maximumY0007/8,slots0009,advanced0010,7byte slots0014..0059),
p18 section6.6 reading the final supported coordinate register acknowledges the
report; no-coordinate bit means no fresh coordinate report, not finger release.
Valid flag Xhighbit7, X/Yhigh6bits, stable ID is slot index; p20 XY valid/area,
p21 section6.7 read-only advertised maxima/capacity. Proximity, gesture/checksum
modes are outside this native subset; reset/proximity-data flags are refused.
Read all advertised slots (1..10), never just first active finger. Geometry maps
native(x,y) to logical(1279-y,x) for90degrees, inverse of qualified framebuffer.
Out-of-raster coordinates are rejected, never clipped into a false edge touch.

Adapted primary implementation:
[Espressif ST7123 driver](https://github.com/espressif/esp-iot-solution/blob/1f855ac00e3fdb33773c8ba5893d4f98f1d9b576/components/display/lcd_touch/esp_lcd_touch_st7123/esp_lcd_touch_st7123.c),
Apache-2.0,2023-2024 attribution preserved in `drivers/input/st712x.c`; local
component1.0.0 pins that revision. Ported report/capability algorithm only: no
FreeRTOS locks/delays, SDK APIs, bitfield ABI, allocation or foreign runtime.
M5GFX `Touch_ST7123.inl` at28d47949bdc84f30881623476f555398e2194313 was reviewed
as corroboration, no code copied from it. ST7121 FW1 sharing remains limited to
the supplied BSP and actual device qualification, not a claim of all ST7123
silicon modes. Register/document hashes recorded with recovery evidence.

Native bus adoption keeps existing GPIO31/32/reset/power state. Core0 service
serializes callers with short IRQ-protected try-ownership; wire reads run with
IRQs enabled. Only UNIT0 capture is locally IRQ-excluded to avoid interleaved
snapshots by native timer/time clients; no timer-clock reconfiguration in tasks.
Existing GPIO/timer facts from the touch-identification audit apply. Concurrent
ISR/SMP/multi-master access and automatic recovery pulses are not supported.
Latest-state input snapshots preserve held contacts on no fresh report, invalidate
on errors/stale polling and recover only from a complete fresh report. They are
explicitly not a lossless gesture/event queue. Target integration evidence:
[touch/LCD audit](../audits/native-touch-input.md).


Touch/LCD physical checkpoint2026-11-16: [actual capture/owner confirmation](../audits/native-touch-input.md)
qualifies ST7121/fw1 on this Tab5:10slot/70byte reports under native preemption,
1148polls/826reports/1974bus transactions, ten downs/ten releases/96moves/four
corners, no bus/decode/controller errors.827image publications,1211actualDMAIRQs
and20048timerIRQs. Owner confirms cross alignment/following/release disappearance.
This supersedes the prior NOT RUN physical interaction status, not cold/SMP/
multi-finger/all-controller/latency/tear-free/full-native-desktop acceptance.


Native input/bus warm lifecycle2026-11-16 (software-only ownership extension,
no new MMIO facts): three touch stop/capability revalidation/restart and bus
close/reopen cycles alongside102LCDframes pass. Closed bus/poll refusal and
snapshot invalidation are verified; no hardware reset/pin/clock power-down
implied. [Audit, inherited startup inventory and primary algorithm comparison](../audits/native-input-lifecycle.md).
[Pinned SDKf5c3654 PSRAM reference](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c#L368)
`esp_psram_impl_enable` (Apache-2.0) includes MPLL start/frequency ownership, full
mode configuration and tuning beyond the existing native warm-qualified subset.
Native cold startup remains open; these facts do not authorize guessed register
values, warm-guard relaxation or SDK runtime/header linkage.


## Native MPLL programming and power cycle — 2026-11-16

Primary SDK revision f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[rtc_clk.c MPLL configure](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/port/esp32p4/rtc_clk.c#L597)
starts calibration, applies config, waits for end, stops calibration.
[clk_tree_ll MPLL power/config](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/clk_tree_ll.h#L154):
PMU_MSPI_PHY_XPD bit24 at PMU_RF_PWC5011515C powers the MPLL circuit; LP HP MPLL
gate bit28 at50111040. Disable/enable circuit is distinct from PSRAM LDO2 supply.
Same file lines445–459: slave63/reg3 DHREF bits5:4 OR3, reg1 RSTB bit5 low/high,
reg2 divisor (div<<3)|refdiv, fixed400MHz/40MHz gives99.
[regi2c_mpll.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/regi2c_mpll.h)
confirms fields; [regi2c_ctrl_ll calibration](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/regi2c_ctrl_ll.h#L81)
uses HP_SYS_CLKRST+BC CAL_STOP9/CAL_END8. Native waits are bounded rather than
vendor unbounded loops. [Analog patch](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/patches/esp_rom_regi2c_esp32p4.c#L157)
encodes slave7:0/address15:8/data23:16/WR24/BUSY25, matched by native readback.
[Clock definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/clk_tree_defs.h)
identify MPLL PSRAM/F25/F50 consumers: all must be quiescent during the boot port;
this does not provide a runtime shared-clock manager. Native DSI uses qualified
SPLL-derived20MHz reference, not F25, in this diagnostic.
Apache2 source attribution retained. Independent official-header oracle verifies
addresses/masks; source byte hashes pinned in recovery. [Actual calibration,
refusals and downstream PSRAM/DMA/LCD evidence](../audits/native-mpll-initialize.md).
This qualifies native powered-domain circuit restart/programming, not cold
PSRAM supply/device startup or a measured clock waveform.


## Native PSRAM mode profile — 2026-11-16

[AP HEX implementation at pinned f5c3654](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c#L138),
Apache-2.0, s_init_psram_mode_reg plus the field struct/constants at lines21–112:
200M fixed read latency4/drive0 gives MR0 masked3F/value30; write latency1 gives
MR4 maskedE0/value20; burstlen3/type0/rbx1/X16 gives MR8=4B (X8=0B). Read command
4040, writeC0C0,16bit commands/32bit address, register writes without dummy.
Vendor uses16bit MR0 and MR4 writes and16bits starting at its byte MR8 object;
native port uses explicit2byte MR0/MR4 buffers and the previously qualified
one-byte MR8 writer to avoid an object over-read. It obtains MR4/MR8 bytes with
separate qualified reads, without assuming paired-read upper-byte behavior.
Masked fields and unowned MR0/MR4 bits preserved; no arbitrary register API.
The oracle compiles the exact pinned vendor struct and confirms30/20/4B/0B.
[Actual programming/readback, original-profile recovery and downstream DMA/LCD](../audits/native-psram-profile.md)
pass on this powered AP32MiB/X16 entry; initial fields already match the target,
so differing/default-field startup remains host-only evidence. Supply/reset/cold
entry is not inferred from same-value device readback. No SDK runtime/header.

## Native PSRAM VO2 configuration — 2026-11-16

Primary ESP-IDF revision f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0, Apache-2.0:
[Kconfig.ldo](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/port/esp32p4/Kconfig.ldo)
reserves channel2/1900mV for PSRAM **and MPLL**. This supply must not be treated
as a PSRAM-only reset line. [ldo_ll.h, voltage/owner/enable/ripple helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ldo_ll.h#L70)
maps channel2 (unit1) to PMU.ext_ldo[3]; uses dedicated nonzero VO2 DREF/MUL
eFuse calibration for1900mV. Native implementation refuses absent calibration
instead of importing the SDK nominal-coefficient fallback. The SDK acquisition
[sequence](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/ldo/esp_ldo_regulator.c)
programs voltage, owner, ripple suppression and enable. No runtime/locks imported.
[PMU register layout](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/pmu_struct.h#L700)
places VO2 control/analog at PMU+1D0/+1D4: force7/XPD8/source11:9/bypass14;
analog MUL25:23/VDET26/DREF31:28. Masks4F80/F7800000 preserve all other fields.
[eFuse layout](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/efuse_struct.h#L618)
has VO2 DREF MAC_SYS2[31:28], MUL MAC_SYS3[5:3]. Existing rev1.3/schema/RS guard
retained. Off-supply configuration requires both PSRAM core/PLL gates off and
MPLL circuit/output off using previously pinned clock/power facts above. Digital
readback does not establish voltage/discharge/settling or device reset/defaults.
No power-off primitive or guessed time delay is introduced by this port.


## Native PSRAM/MPLL consumer parking — 2026-11-16

Primary pinned ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0:
[pmu_sleep_start](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/port/esp32p4/pmu_sleep.c#L372)
waits for memory clients, selects XTAL, gates PSRAM core/module and disables MPLL
before the deep-sleep VO2 power-off path. Native scope stops short of VO2 writes.
[psram_ctrlr_ll](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/psram_ctrlr_ll.h#L292)
maps core gate to PERI_CLK_CTRL00 bit15, PLL gate bit14. Native changes those
only, retaining the shared register-bus gate SOC_CLK_CTRL0 bit31. No controller
access with core gated. [clk_ll_mpll_enable](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/clk_tree_ll.h#L154)
sets circuit power then output gate; the existing RF_PWC bit24/LP_HP_CLK_CTRL
bit28 definitions above are used with unrelated fields preserved. Native park
adds explicit output gating before circuit off, reverses on resume, restores
XTAL core last, then invokes native MPLL initialization/calibration before use.
Power readback alone is not PLL-ready or PSRAM retention evidence.

[Official Tab5 schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf),
5 sheets, inspected sheet1 on2026-11-16: ESP_LDO2 connects U1 pin72 VO2 and pins
59/67 VDDPST, with C15=1uF and C18/C19=1uF/100nF to GND. Flash uses separate
ESP_LDO1. The owner's docs/hardware/Tab5.pdf is a17-page product documentation
export linking this schematic; it is not itself the5-sheet circuit drawing.
[Local ESP32-P4 datasheet v0.5](datasheets/esp32-p4_datasheet_en.pdf), printed
pages29-30/sections2.6.1-2.6.2, identifies59/67 as PSRAM supply and72 as output,
VO2 nominal1.9V. These documents do not establish the fitted in-package AP
memory discharge/initialization timing or a readable rail-off/ready indicator.
Generic AP Octal device timing is not assumed valid for this HEX/SIP part.

## Native off-supply boot composition — 2026-11-16 (HOST-TESTED)

Same pinned SDK f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0, Apache-2.0 sources;
native source notices retained, no vendor headers/runtime linked. Existing VO2,
PSRAM gates/dividers and MPLL facts above are reused. New analog-master setup:
[regi2c_ctrl_ll.h lines24-50](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/regi2c_ctrl_ll.h#L24)
enables LPPERI.CLK_EN.CK_EN_LP_I2CMST, releases RESET_EN.RST_EN_LP_I2CMST and
selects I2C_ANA_MST.CLK160M.CLK_I2C_MST_SEL_160M. The
[P4 bootloader hardware setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/esp32p4/bootloader_esp32p4.c#L96)
calls master enable/configure before analog programming. Native releases an
already held reset, without pulsing a live shared master; all analog clients
must be excluded. [LPPERI definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/lpperi_reg.h)
give50120000 bit27 clock enable and50120008 bit26 reset.
[I2C analog master definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/i2c_ana_mst_reg.h#L268)
give CLK160M at50124034/bit0, initial default0; native selects1 and preserves all
other bits. It reads this gated peripheral only after clock/reset access exists.
No claim is made to initialize the whole CPU/CPLL clock tree from no ROM support.

Pinned [AP HEX s_init_psram_mode_reg](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_psram/device/esp_psram_impl_ap_hex.c#L138)
reads/writes modes and selects the requested MR8.x16 field; native boot ownership
therefore permits a readable X8 starting mode before selecting targetX16. Warm
entry retains its prior X16 requirement. Unknown MR8 fields/identity/protocol are
still refused. MPLL configure writes divisor99 without requiring it already99;
only the private boot claim admits that transition, retaining strict warm recovery.
These are source/host-qualified adaptations, not physical cold/default proofs.
Seven source hashes and sanitizer/mutation checks preserved with
[native boot audit](../audits/native-psram-native-boot.md). Operator-synchronized
power/button acceptance remains NOT RUN by owner instruction; no guessed timing.

## Native PSRAM order correction and warm refusal — 2026-11-19

The full RAM-loaded diagnostic now attempts native supply/clock/MPLL/device
initialization before cache bootstrap. Host tests verify this ordering and
reject an inverted capture. CMake keeps the `load_ram` probe on `linker.ld`
even when the product-XIP option is enabled. The final default-option image
(97,760 bytes; SHA-256
`903234a96dbbb00a6458490e399c3fb52850786f016e45f820e0ba9cb67a0ecc`) passed
RAM-window validation and the no-foreign-runtime-symbol gate.

On the Tab5, the automatic warm-reset capture passed MIPI/VO3, DSI, ST7121/panel
and DPI bridge setup. At `DPI_FB_READY`, native boot returned
`MAIA_PSRAM_BUSY` (`-5`, stage0, zero writes). No cache-bootstrap marker or
downstream memory/DMA/LCD/touch acceptance was reached. The runner returned
`FAIL / NOT DEMONSTRATED` and invoked reset to the preserved flash application.
No flash image was written. Because this was not a physical power cycle and no
call-time PSRAM register snapshot was captured, the result is only evidence of a
safe refusal in the tested warm state; it is not cold-start evidence.

Exact image, ELF, linker map, CMake cache and capture:
[`default-product-option/`](../../../maia-rtos-recovery/native-psram-native-boot-order-20261119/default-product-option/).

## Native PSRAM entry-guard diagnostic — 2026-11-20

The boot report and RAM probe now preserve/print the snapshot used by the
entry guards and identify failed predicates. Automated host coverage exercises
all hardware-entry guards, software clock/X8 claims, duplicate/prior failure,
and the conditional MPLL-busy refusal. Host CTest passed 86/86. The RV32
diagnostic passed the native runtime-symbol gate; esptool 4.12.0 packaged the
RAM image, and runner `--validate-only` confirmed all load segments and the
entry point are within L2MEM_LOW.

The automatic 30-second Tab5 warm-reset run reached `DPI_FB_READY`, then
returned `MAIA_PSRAM_BUSY` (`-5`), stage 0, zero boot writes. Its stable
read-only snapshot reports `guards=00000500`: `VO2_ENABLED` (`0x100`) and
`DIVIDER_NOT_XTAL` (`0x400`). Corresponding observed values were VO2
`0x40200180` and PSRAM root word 1 `0x0000D00C` (native guard mask
`0x00FF3000`). AXI was `0xC0000000` and passed the quiet predicate; sampled
controller and eFuse predicates passed. Register naming/layout follows the
pinned ESP-IDF `f5c3654` sources documented in the
[native PSRAM state audit](../audits/native-psram-state.md).

No cache bootstrap, PSRAM array transfer, DMA, LCD stream or touch validation
followed. The runner issued a reset to the preserved flash application; it did
not write flash. This was not a physical power cycle and is not cold-start
acceptance. Image (99,008 bytes) and actual UART capture:
[`native-psram-entry-diagnostics-20261120/`](../../../maia-rtos-recovery/native-psram-entry-diagnostics-20261120/).
Image SHA-256:
`67ccae80de64d55fc5ec9340ac71d4248c2f78045700271e3f735b36178e06ac`;
capture SHA-256:
`f2dcd2494f89227e6c96486534cd17bf10b1eaf56b1ad624c7694ee198391607`.

Validation record: macOS host build with AppleClang 21 and Python 3.14.5 used
`cmake --build /tmp/maia-rtos-diagnostic-build -j4` and
`ctest --test-dir /tmp/maia-rtos-diagnostic-build --output-on-failure`
(86/86 passed); the focused `psram_boot_test` also passed. The public header
compiled with the ESP32-P4 GCC 14.2 C++98 cross-compiler. From the repository
root, the device probe build command was
`cmake --build ../maia-rtos-recovery/native-psram-entry-diagnostics-20261120/build --target maia_sched_probe_ram -j4`;
its post-link runtime gate passed. esptool 4.12.0 packaged the image, and the
runner's image/entry-point `--validate-only` check passed. From the recovery
directory, the target run was
`run_native_scheduler_probe.py --port /dev/cu.usbmodem1301 --image maia_sched_probe_ram.bin --log native-psram-entry-hardware.log --capture-seconds 30 --psram-native-boot`;
it returned the expected `FAIL / NOT DEMONSTRATED` because the native
initializer safely refused this warm entry.

## F1 Newlib/gthread runtime smoke — 2026-11-20

The separate `maia_f1_runtime_probe_image` target uses the Maia scheduler,
1 kHz SYSTIMER, console and Newlib/gthread runtime; it does not initialize the
display, touch or PSRAM. Two worker tasks each run eight rounds. They verify
task-local `errno` against distinct `__getreent()` pointers, call
`clock_gettime(CLOCK_MONOTONIC)` and `nanosleep`, contend on `std::mutex` while
delaying inside the critical section, exercise `calloc/realloc/free`, and
set/get separate `pthread_key_t` values. Key destructors are checked on task
return. The report task verifies that an empty libc `read(STDIN_FILENO)` returns
`EAGAIN`, then emits the result using libc `write`.

The 102,752-byte P4 image (entry `0x40000020`) passed esptool 4.12.0 packaging
and the image structural/SRAM-window validator (`0x4FF00000..0x4FF28000`).
The linked-symbol scan found the expected Newlib/gthread/time functions and no
FreeRTOS symbols. Image SHA-256:
`a7c0048c6edcebf7a787a893f68a36dcd164cc3884f368b27807fbbe5e9e42f8`.

The initial Tab5 boot and a separate three-boot repeat all emitted
`MAIA_F1_RUNTIME_PASS`; none had a fatal/stack-fault marker. Both runs restored
and verified the original app backup. Its SHA-256 is
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`; the
restore capture reached `msh>` and loaded `desktop.mobj`. The repeat report,
image, captures and backup are in
[the recovery directory](../../../maia-rtos-recovery/native-f1-runtime-probe-repeat-20261120/);
see its [report](../../../maia-rtos-recovery/native-f1-runtime-probe-repeat-20261120/report.json)
and [restore capture](../../../maia-rtos-recovery/native-f1-runtime-probe-repeat-20261120/restore-boot.log).
The initial single-boot artifacts are in
[the initial recovery directory](../../../maia-rtos-recovery/native-f1-runtime-probe-20261120/).

Host `newlib_syscalls_test`, `newlib_reent_test` and `gthread_test` passed (3/3).
Both `maia_f1_runtime_probe_image` and the existing `maia_f0_flash_probe_image`
packaged and passed structural validation. `flash_boot_probe.ld` now defines
explicit flash/SRAM program headers and collects C++ exception tables into
DROM, needed for this C++ runtime probe.

Limits: hardware exercised only the no-input `_read` case; successful input
was not tested on the device, and filesystem-related syscall stubs and broader
syscall error paths remain unvalidated. This does not
validate compiler `thread_local`/ELF TLS, C++ static constructors or guard
variables, `std::thread`, or reent slot reuse after task-ID recycling. An
earlier exploratory variant that included the probe-only smoke source in the
product ELF stopped at the linker assertion
`PSRAM cache adoption must execute from internal SRAM`; the guard was not
changed. The canonical product target with its normal runtime sources now
links and packages successfully, as recorded below; product device boot, cold
boot, display, touch and PSRAM acceptance remain open.

Build command from the repository root:

```sh
cmake --build /tmp/maia-rtos-f1-probe \
  --target maia_f1_runtime_probe_image maia_f0_flash_probe_image -j4
```

## Canonical product XIP link with F1 runtime — 2026-11-20

The normal product target, whose source list includes `newlib_locks`,
`newlib_heap`, `newlib_reent`, `newlib_syscalls` and `gthread`, now builds and
packages successfully:

```sh
cmake --build /tmp/maia-rtos-f1-runtime --target maia_m0_image -j4
```

`maia_m0.elf` linked with `MAIA_USE_FLASH_PRODUCT_LINKER=ON`; the
`maia_m0_image` target passed esptool 4.12.0 and
`f0_flash_image_test.py`. The image is 804,144 bytes, entry `0x40000020`,
five segments, app descriptor `0x400B0020`, valid checksum/hash, validation
hash `99a22f67d9697c839ac949daeafb326391d4ccf29227620b67489a5fe821d650`.
Image SHA-256:
`e9615cf79c2f1c910bbc5581896b8bd7f4db832a2f223081554850e44ca97f3d`.
ELF inspection confirms `__getreent`, `_read`, `_write`, `clock_gettime`,
`nanosleep` and `pthread_mutex_lock`; the guarded
`maia_esp32p4_psram_cache_adopt` symbol is at `0x4ff03b1c` in internal SRAM.
The product ELF symbol audit found zero matches for the common FreeRTOS API
families (`xTask`, `vTask`, `uxTask`, `xQueue`, `vQueue`, `xSemaphore`,
`vSemaphore`, `xTimer`, `vTimer`, `pvPortMalloc`, `vPortMalloc`,
`xPortStartScheduler`, `portYIELD`, `heap_2/3/4`) and runtime symbols
(`esp_timer`, `esp_event`, `esp_log`, `esp_system`, `esp_heap_caps`, `esp_cache`,
`esp_task_wdt`, `esp_pthread`, `esp_newlib`, `esp_pm`). `nm -u` reports zero
undefined symbols. The linker map has no matching FreeRTOS/ESP-IDF runtime
archive paths. This is a symbol-name/link-input audit, not the broader final
review that rules out all embedded vendor code; that F10 audit remains open.
ELF SHA-256 is
`5148207b3c81bd298885735ccb92c200c99cc2c4271d035b451bceb6f76dcb89`;
linker-map SHA-256 is
`84f9785aa61199acaeceec772ef88ef14ba84622507c7a3b11b317caf6c310b8`.

The audited [product ELF](../../../maia-rtos-recovery/native-product-xip-link-20261120/maia_m0.elf),
[image](../../../maia-rtos-recovery/native-product-xip-link-20261120/maia_m0.bin),
[linker map](../../../maia-rtos-recovery/native-product-xip-link-20261120/maia_m0.map),
and [build/audit report](../../../maia-rtos-recovery/native-product-xip-link-20261120/report.json)
are preserved in the recovery directory.
The link-only run did not flash the image; its subsequent controlled warm-reset
boot is recorded below. An earlier exploratory variant that added the probe-only
smoke source to the product ELF hit the
`PSRAM cache adoption must execute from internal SRAM` assertion; the
canonical product source list now links without changing that guard.

## Canonical product XIP warm-reset boot — 2026-11-20

The preserved 804,144-byte product image was run once through
`tests/hardware/run_f0_flash_probe.py` on `/dev/cu.usbmodem1301`, using marker
`msh>`. The runner read and validated the original factory app, confirmed
coverage before writing at `0x10000`, captured 20 seconds, then restored the
backup and verified its hash. The report says `probe_pass=true`,
`restore_verified=true`, one boot with marker and no fatal, and original app
SHA-256 `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

The warm-reset UART log reached the native cache/PSRAM sequence:
`cache_adopt`, snapshot, `xtal20_start`, `x8_mode`, `fast_start`,
`window_start` and `window_sync` all returned 0. It then reported the native
LCD service ready on its PSRAM framebuffer and the ST7121 touch service ready.
The scheduler started its three tasks; shell automatic self-test passed
`qtest` (mutex, semaphore and queue), then reached `msh>`. No
`MAIA_NATIVE_FATAL` or `MAIA_STACK_FAULT` was present.

The restore capture returned to the original app, reached `msh>`, loaded
`/sd/desktop.mobj` and applied `/sd/wallpaper.raw`. Report, original backup,
product capture and restore capture are in
[the recovery directory](../../../maia-rtos-recovery/native-product-xip-smoke-20261120-1218/);
see the [report](../../../maia-rtos-recovery/native-product-xip-smoke-20261120-1218/report.json),
[product boot log](../../../maia-rtos-recovery/native-product-xip-smoke-20261120-1218/probe-boot-1.log)
and [restore log](../../../maia-rtos-recovery/native-product-xip-smoke-20261120-1218/restore-boot.log).

This first pass was one electronic warm-reset boot; it did not include visual
observation or touch input. A second warm-reset boot with a 60-second visual
observation is recorded next. The first pass establishes that the canonical
product's current native cache/PSRAM initialization path reaches the shell on
this warm-reset state; the separate RAM-only probe's guarded refusal remains
valid for its different entry snapshot.

### Owner visual observation — 60 seconds

A second run used the same image and recovery runner with
`--observe-seconds 60`. The owner reported the screen was correct and stable,
with no cyan screen, flicker or visible artifacts throughout the observation.
Serial capture again reached `msh>` without fatal/stack-fault output. The runner
restored the original app and verified the same backup SHA-256. Report and
captures are in
[the visual-run directory](../../../maia-rtos-recovery/native-product-xip-visual-20261120-1220/);
see the [report](../../../maia-rtos-recovery/native-product-xip-visual-20261120-1220/report.json)
and [product log](../../../maia-rtos-recovery/native-product-xip-visual-20261120-1220/probe-boot-1.log).
This remains a warm-reset visual check only; touch input was tested in the
following run, while cold boot was not tested.

### Touch interaction — owner confirmation

A third run kept the same product image active for a 60-second observation.
The owner confirmed the white cross appeared, followed the finger, and
disappeared on release. The product log reached `msh>` with the ST7121 service
ready and no fatal/stack-fault marker; the runner restored the original app
and verified its hash. The UART does not emit per-contact coordinates, so the
movement/release result is the owner's visual observation. Report and capture:
[touch-run directory](../../../maia-rtos-recovery/native-product-xip-touch-20261120-1233/),
[report](../../../maia-rtos-recovery/native-product-xip-touch-20261120-1233/report.json),
[product log](../../../maia-rtos-recovery/native-product-xip-touch-20261120-1233/probe-boot-1.log).
This validates touch on the warm-reset product path only; cold-start touch
remains untested.

## F1 C++ static initialization and guards — 2026-11-20

The Newlib toolchain defines `PTHREAD_ONCE_INIT` as `{1, 0}`. The Maia
gthread backend had treated `is_initialized == 1` as an in-progress state,
so a static once object could wait forever. The backend now accepts both the
Newlib initializer and a zero-initialized object, uses state `2` while the
initializer is running, and publishes completion as state `1` with
`init_executed` set. The host regression checks the Newlib initializer,
zero-initialized object and single execution.

The RISC-V startup now calls `__libc_init_array` after SoC early initialization
and before `maia_boot_main`; product and F1 C++ targets enable this path. All
three Tab5 linker scripts retain and delimit `.preinit_array` and `.init_array`.
The F1 device probe checks a global constructor and a function-local static
guard contended by two tasks. Its initial boot and three repeats passed; the
original app was restored and its hash verified. The artifacts and reports are
in the [four-boot recovery directory](../../../maia-rtos-recovery/native-f1-cxx-init-repeat-20261120/)
and [initial run](../../../maia-rtos-recovery/native-f1-cxx-init-fixed-20261120/).

The canonical `maia_m0_image` product also built and passed structural image
validation: 806,592 bytes, five segments, entry `0x40000020`, app descriptor
`0x400B0020`, image SHA-256
`3cb55a05b31776e31fffbe54b78aa6a9eab86166830094b7657583751f3281ac`.
The ELF has no undefined symbols; its map shows `__libc_init_array` and
`.init_array` entries, including the shell and libstdc++ constructors. The
controlled warm-reset run reached `msh>` with no fatal marker
(`probe_pass=true`); the original 2,093,696-byte app was restored and its
SHA-256 verified as
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The [product report](../../../maia-rtos-recovery/native-product-xip-cxx-init-20261120/report.json),
[boot log](../../../maia-rtos-recovery/native-product-xip-cxx-init-20261120/probe-boot-1.log)
and [restore log](../../../maia-rtos-recovery/native-product-xip-cxx-init-20261120/restore-boot.log)
preserve the device result.

This confirms C++ initialization on the tested warm-reset path, not cold boot.
Compiler TLS (`thread_local`/ELF TLS) and `std::thread` remain unvalidated.

## F1 successful USB serial input — 2026-11-20

Extended the F1 runtime probe to first verify empty `read(STDIN_FILENO)` returns
`EAGAIN`, announce `MAIA_F1_RUNTIME_INPUT_READY`, then read and compare the
four-byte payload `Maia`. The flash runner gained optional `--input-marker` and
`--input-hex` arguments; it transmits once when the marker appears and fails
explicitly if the marker is never seen or the serial write is short. Existing
captures are unchanged when these options are omitted.

The host `f0_flash_runner_test` covers marker-triggered transmission,
missing-marker failure and argument validation; `gthread_test` also passed
(2/2 focused CTest cases). The 108,640-byte P4 probe image passed structural
validation (four segments, entry `0x40000020`) with SHA-256
`da13ba02c73fde4a8f4b707c9e5aecbfff20fa3135b102aa0d168b9990af4de0`.
On the Tab5, four warm-reset boots each received the payload, emitted
`MAIA_F1_RUNTIME_PASS`, and had no fatal/stack-fault marker. The runner restored
the original app and verified SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The [report](../../../maia-rtos-recovery/native-f1-positive-read-20261120/report.json),
[host/device transcript](../../../maia-rtos-recovery/native-f1-positive-read-20261120/run.log),
and [boot captures](../../../maia-rtos-recovery/native-f1-positive-read-20261120/)
preserve the result.

This validates successful USB Serial/JTAG input through Newlib `_read`; it
does not validate UART0 input or the board keyboard path. Cold boot remains
separate.

## F1 Newlib `reent` slot reuse — 2026-11-20

The F1 probe now waits until both workers return, delays two ticks for the
trampoline to reclaim their runtime state, then creates a replacement task.
The replacement must receive the first worker's reused task ID, the same
`__getreent()` storage address with `_errno == 0`, and a cleared
`pthread_getspecific()` value. These assertions run before the replacement
exits, exercising the scheduler's real exited-slot reuse and Newlib/gthread
cleanup path.

The expanded 108,944-byte probe image passed structural validation (four
segments, entry `0x40000020`), SHA-256
`3d2225cbf8925734a5c7748dbec14f232488005087f452c4fe4f2d645e3999fd`. Four
warm-reset Tab5 boots emitted `MAIA_F1_RUNTIME_PASS`, with no fatal marker;
each also repeated the successful USB input check. The runner restored the
original app and verified SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Focused host tests `newlib_reent_test`, `gthread_test` and
`f0_flash_runner_test` passed (3/3). The [report](../../../maia-rtos-recovery/native-f1-reent-reuse-20261120/report.json),
[transcript](../../../maia-rtos-recovery/native-f1-reent-reuse-20261120/run.log)
and [boot captures](../../../maia-rtos-recovery/native-f1-reent-reuse-20261120/)
retain the evidence.

This checks one recycled slot and its errno/key reset; repeated high-churn
slot cycling, compiler TLS and `std::thread` remain open.

## Static compiler TLS per task — 2026-11-20

Added static local-exec ELF TLS support for the boot thread, idle context and
scheduler tasks. The two flash-XIP linker scripts delimit `.tdata`/`.tbss` and
expose a `PT_TLS` segment; the RISC-V context saves/restores `tp`, and new task
frames start with their own TLS block. The F1 probe checks initialized and
zero-filled TLS in the boot/report/reused task contexts, and verifies that two
workers keep different values across preemption. The host `tls_runtime_test`
checks template copying, zero-fill, alignment, isolation, reclamation and slot
reuse.

The F1 image (110,048 bytes; SHA-256
`dfda87ca4484f4dbd4b573cafa87812243e36db0eeb58fd95568174a1f9ee655`) passed
structural validation. Its ELF has a writable `PT_TLS` segment with 16-byte
`.tdata` and `.tbss`; the worker uses TP-relative accesses. The complete host
suite passed (87/87). Four warm-reset Tab5 boots emitted
`MAIA_F1_RUNTIME_PASS` without fatal/stack-fault markers; each also passed the
serial-input assertion. The runner restored the original 2,093,696-byte app
and verified SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The [report](../../../maia-rtos-recovery/native-f1-compiler-tls-20261120/report.json),
[transcript](../../../maia-rtos-recovery/native-f1-compiler-tls-20261120/run.log)
and [boot captures](../../../maia-rtos-recovery/native-f1-compiler-tls-20261120/)
preserve the device result.

Support is limited to statically linked local-exec TLS with constant-initialized
trivial variables. Dynamic TLS modules and non-trivial `thread_local`
initialization/destruction are not implemented; `std::thread`, cold boot and
high-churn task-slot stress remain open.

## TLS 64-byte alignment and product warm boot — 2026-11-20

Extended the F1 probe with a volatile 64-byte-aligned `thread_local` variable.
Boot, worker, report and recycled task contexts assert the alignment and zero
initialization; workers also verify isolation across scheduling. The ELF has
`PT_TLS` alignment 64, `.tdata` at `0x4ff00140`, and the aligned variable at
TLS offset `0x40`. The 110,160-byte image passed structural validation and four
warm-reset boots emitted `MAIA_F1_RUNTIME_PASS` without fatal/stack-fault
markers. Its SHA-256 is
`71e2d1bab2ce613b64f0c5c094d181c04b286694441152c05bca7b7dcaf990d0`.
Host `tls_runtime_test`, `gthread_test`, `kernel_mvp_test` and
`kernel_fp_frame_test` passed (4/4). The
[probe artifacts](../../../maia-rtos-recovery/native-f1-tls-align64-20261120/)
include the image, ELF, map, report and logs.

The canonical XIP product with TLS runtime integrated also reached `msh>` in
one warm-reset boot, with `qtest PASS` and LCD/touch service-ready messages;
no new visual or touch interaction was performed. The 807,328-byte image
passed structural validation and has SHA-256
`42fc5b74b12a775da14a06dd075f0d6f501f8697cc59a1df3e587030a9a0edf9`.
For both runs the runner restored the original app and verified SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The [product artifacts](../../../maia-rtos-recovery/native-product-xip-tls-20261120/)
include the image, ELF, map, report and logs. These results do not qualify cold
boot.

## Basic `std::thread` on Tab5 — 2026-11-20

The pthread runtime supplies the libstdc++-required create/join/detach path,
stable thread handles separate from reusable scheduler IDs, basic stack
attributes, and return values. Owned stacks are reclaimed only after the
scheduler marks the task `EXITED` and the exit trap has switched off that
stack. Host `pthread_runtime_test` covers join, detach, explicit exit, external
stacks, allocation failure, stack release and reuse of a scheduler task ID
while an earlier pthread remains joinable. The F1 C++ probe checks
`std::thread` creation, `get_id` against `this_thread::get_id`, join, detach
and detached worker completion.

`maia_f1_runtime_probe_image` passed image validation (113,216 bytes, SHA-256
`3c520339e84114fbb03653a8f36be2db1d5a0ec100e1784f94c6e63ca6b30065`). Two
warm-reset Tab5 boots emitted `MAIA_F1_RUNTIME_PASS`; both also passed the
serial input check. The original 2,093,696-byte app was restored and its SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`
verified. The full host suite passed 88/88.

The product XIP image with pthread linked passed structural validation
(807,824 bytes, SHA-256
`f35554a45aa7c6d9bee5295743f6bb8cbfbfe8d78971f22ad7375c55f685ccbc`) and one
warm-reset boot reached `qtest PASS` and `msh>`, with native LCD and ST7121
touch services reporting ready. No new visual/touch acceptance was performed.
The original app restoration/hash check also passed, and the restored boot
reached `msh>` and loaded `desktop.mobj`. Probe and product reports, captures,
backups, ELF files, maps and images are preserved in
[F1 evidence](../../../maia-rtos-recovery/native-f1-std-thread-20261120-with-input-detach/)
and [product evidence](../../../maia-rtos-recovery/native-product-xip-pthread-20261120/).

The current product ELF has zero undefined symbols; its symbol table and link
map contain no matches for the scanned common FreeRTOS/ESP-IDF runtime names.
This targeted regression check does not replace the broader F10 source audit.

Scope: this is the basic single-core libstdc++ thread subset exercised above,
not full POSIX or SMP support. Dynamic TLS and non-trivial `thread_local`
initialization/destruction, cold boot, and visual/touch regression remain
separate work.

A preliminary probe invocation omitted the positive serial-input injection and
therefore failed its existing input assertion after emitting the ready marker;
the runner still restored and verified the original app. That diagnostic run
is preserved separately in
`../../../maia-rtos-recovery/native-f1-std-thread-20261120/`. The accepted
two-boot result above sends the required `Maia` input.

## `std::thread` sequential lifecycle churn — 2026-11-20

Extended the F1 probe to create 16 sequential C++ threads per boot, alternating
eight `join` and eight `detach` lifecycles. Joined workers verify stable
`thread::id` and return data; detached workers must run to completion. The
detached path waits after its result so the exit hook can reclaim the stack and
record before the next iteration reuses scheduler resources.

The 113,744-byte image passed structural validation (SHA-256
`7c48c895f4949b6004fabf2f60b6074978543d78a7cb339d90808dd553d6fe39`). Both
warm-reset Tab5 boots emitted `MAIA_F1_RUNTIME_PASS` without fatal markers and
passed the required USB serial input check. The runner restored the original
app and verified SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The [probe artifacts](../../../maia-rtos-recovery/native-f1-std-thread-churn-20261120/)
include the image, ELF, map, report, captures and restoration logs.

This is bounded single-core lifecycle churn, not prolonged/high-volume stress
or SMP validation. Cold boot and dynamic/non-trivial TLS remain untested.

## SDHC read-only protocol groundwork — 2026-11-20

References:

- Espressif ESP-IDF v5.4.2
  [SDMMC host documentation](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/peripherals/sdmmc_host.html),
  sections Overview and Configuring Voltage Level, documents the P4 host slots
  and the SD VDDPST_5 power requirement.
- Pinned ESP-IDF revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:
  [`sdmmc_sd.c`, `sdmmc_decode_csd`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/sdmmc/sdmmc_sd.c)
  and [`sd_protocol_defs.h`, SD R2 CSD definitions and `MMC_RSP_BITS`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/sdmmc/include/sd_protocol_defs.h);
  [`sdmmc_transaction.c`, response handling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_sdmmc/src/sdmmc_transaction.c)
  copies the four long-response registers into the CSD response array.
  The port retains the original permissive copyright and license in the source;
  no ESP-IDF or FreeRTOS headers or runtime are linked.
- The project BSP snapshot at revision `1775c0dab0fac2b1658c68f017bd62182631554b`
  uses slot 0, GPIO 43/44 for CLK/CMD, GPIO 39–42 for D0–D3, and requests LDO
  channel 4 in `bsp_sdcard_init`. This is a source inventory, not independent
  proof of the electrical circuit or a safe native power sequence.
  [M5Stack Tab5 documentation](https://docs.m5stack.com/en/core/Tab5),
  specification section, confirms a microSD slot.

The independent `maia_sd_read` library decodes a validated SDHC/SDXC CSD v2
and checks block address bounds for a single-block read callback. It is not yet
connected to the P4 controller or the product image. CSD v1/SDSC, SDUC,
initialization, physical transport and writing are not implemented. The host
fixture is synthetic; it uses the block count from an earlier legacy firmware
boot and is not a captured raw CSD.

Validation on macOS, AppleClang 21: full host CTest 89/89; `sd_read_test`
passed ASan/UBSan; public header compiled with C++98 and warnings as errors.
`maia_sd_read` cross-compiled with Espressif GCC 14.2 and the existing product
image target built. Hardware **NOT RUN**: no serial access, flash/reset, SD
commands or USB operations were performed for this step.

Commands executed with the existing configured build directories:

```sh
cmake --build /tmp/maia-rtos-host -j4
PYTHONDONTWRITEBYTECODE=1 ctest --test-dir /tmp/maia-rtos-host --output-on-failure
cmake --build /tmp/maia-sd-sanitized --target sd_read_test -j4
ctest --test-dir /tmp/maia-sd-sanitized --output-on-failure -R '^sd_read_test$'
cmake --build /tmp/maia-rtos-f1-runtime --target maia_sd_read maia_m0_image -j4
printf '#include <maia/drivers/sd_read.h>\n' | c++ -std=c++98 -Wall -Wextra -Wpedantic -Werror -I /Volumes/External_SSD/Documentos/Projects/maia-rtos/include -x c++ -fsyntax-only -
```

The sanitizer configuration used
`-fsanitize=address,undefined -fno-omit-frame-pointer` for C.

The earlier
[restored boot](../../../maia-rtos-recovery/native-f1-std-thread-churn-20261120/restore-boot.log)
reports an SDHC card and `/sd` mounted, then automatically synchronizes files
onto the card. That is evidence of the legacy application, not the native
driver. The owner clarified on 2026-11-20 that this microSD is test media.
Restoration may therefore perform its normal sync; do not format it. Once a
native transport exists, send initialization and `CMD17` reads, compare known
sector contents against an independent reference, include timeout/removal/error
tests, and capture actual UART results. Do not mark the SDMMC or protocol
checklist items done until those tests pass.

## SDMMC and VO4 warm-reset state — 2026-11-20

Sources, all pinned to ESP-IDF commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:

- [`reg_base.h`, peripheral bases](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h),
  [`sdmmc_reg.h`, controller registers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/sdmmc_reg.h),
  [`hp_sys_clkrst_reg.h`, SOC_CLK_CTRL1/PERI_CLK_CTRL01/02](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h)
  and [`lp_clkrst_reg.h`, HP_SDMMC_EMAC_RST_CTRL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/lp_clkrst_reg.h).
- [`io_mux_reg.h`, GPIO39–44 and MCU_SEL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/io_mux_reg.h)
  and [`sdmmc_pins.h`, slot 0 pins/function](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/sdmmc_pins.h).
- [`ldo_ll.h`, channel mapping and bypass](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ldo_ll.h)
  and [`pmu_struct.h`, ext_ldo field layout](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/pmu_struct.h):
  VO4 maps to `ext_ldo[4]`; `tieh=1` bypasses the regulator to its input.
  The BSP uses LDO4 and the [SDMMC host default](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_sdmmc/include/driver/sdmmc_default_configs.h)
  specifies 3.3 V. This is a requested nominal setting, not a voltage measurement.

The private RAM probe reads an explicit whitelist, skips SDHOST when its bus
clock is gated or reset is asserted, and rechecks clocks/reset/VO4 for changes.
It never reads the data FIFO, writes SDMMC/IO-mux/VO4 registers, or issues SD
commands. The ordinary probe startup still initializes console/watchdog state.
The host test checks the whitelist, all clock/reset combinations, skipped
registers and changed-state rejection; the Python capture validator rejects
missing, duplicate, inconsistent and malformed records.

Two automatic ROM-loader/warm-reset observations on the connected Tab5 passed,
each with eight stable samples. Observed: bus clock enabled, reset deasserted,
VO4 control `0x40204180` (software selection, enabled, bypass), host clock
enable `0`, and GPIO39–44 IO-mux values `0x1800` (`MCU_SEL=1`, not SDMMC
function 0). The SDHOST version was `0x5342270a`. These observations do not
establish physical voltage, electrical routing, card state or successful SD
communication; no cold boot was tested.

No flash writes were made by the RAM runner. After the second observation, an
additional normal reset was captured using `run_f0_flash_probe.capture`:
the legacy firmware mounted `/sd`, synchronized files, loaded
`/sd/desktop.mobj` and displayed its wallpaper. The USB pendrive was not
accessed by the diagnostic. Image, ELF, map and real UART logs are at
`../../../maia-rtos-recovery/native-sdmmc-state-20261120/`; image SHA-256
`9276a07be9b6c963dd7853173d55707d576563e07d0be002d00e927b15d44dfc`.

Validation on macOS/AppleClang 21: full host CTest 90/90; SD tests 2/2 with
ASan/UBSan. The RISC-V GCC 14.2 build passed the native-runtime and RAM-window
gates. Conflicting probe build/runner options were rejected before device
access. Commands:

```sh
cmake -S . -B /tmp/maia-native-sdmmc-state-20261120 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_SDMMC_STATE=ON
cmake --build /tmp/maia-native-sdmmc-state-20261120 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-sdmmc-state-20261120/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --port /dev/cu.usbmodem1301 --image ../maia-rtos-recovery/native-sdmmc-state-20261120/maia_sched_probe_ram.bin --log ../maia-rtos-recovery/native-sdmmc-state-20261120/probe-boot2.log --sdmmc-state --capture-seconds 8
cmake --build /tmp/maia-rtos-host -j4
PYTHONDONTWRITEBYTECODE=1 ctest --test-dir /tmp/maia-rtos-host --output-on-failure
cmake --build /tmp/maia-sd-sanitized --target sdmmc_snapshot_test sd_read_test -j4
PYTHONDONTWRITEBYTECODE=1 ctest --test-dir /tmp/maia-sd-sanitized --output-on-failure -R '^(sdmmc_snapshot_test|sd_read_test)$'
```

## SDMMC boot-only CMD0/CMD8 diagnostic — 2026-11-20

Primary sources and provenance:

- Espressif's [ESP32-P4 Technical Reference Manual, section 59.9](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3421)
  describes SDHOST register initialization and command submission. This is the
  online edition; the register definitions used by this diagnostic are pinned
  to the SDK revision below.
- ESP-IDF revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:
  [`sdmmc_host.c`, slot/clock setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_sdmmc/src/sdmmc_host.c),
  [`sdmmc_transaction.c`, command and response handling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_sdmmc/src/sdmmc_transaction.c),
  [`sdmmc_ll.h`, controller operations](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/sdmmc_ll.h),
  [`sdmmc_reg.h`, SDHOST register fields](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/sdmmc_reg.h),
  [`sd_protocol_defs.h`, command and response definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/sdmmc/include/sd_protocol_defs.h),
  and [`sdmmc_common.h`, idle delay](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/sdmmc/include/esp_private/sdmmc_common.h).
  Pin, clock and VO4 register sources and the Tab5 BSP pin inventory are in the
  two preceding sections. The board-specific source retains the Apache-2.0
  attribution for adapted Espressif material; no ESP-IDF/FreeRTOS runtime is
  linked into the diagnostic.
- Espressif's [ESP-IDF v5.4.2 SDMMC host documentation, Configuring Voltage Level](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/peripherals/sdmmc_host.html#configuring-voltage-level)
  states the VDDPST_5 IO-voltage requirement. It does not establish this
  particular board's physical voltage.

The private boot-only routine requires core 0, interrupts disabled, core 1
stopped and exclusive ownership of SDHOST, GPIO39/42/43/44, VO4 and SYSTIMER
UNIT0. Guards check the inherited software-selected, enabled, bypassed VO4 and
an idle, clocked host. They neither configure the supply nor measure it. It
configures slot 0 as 1-bit `CLK=GPIO43`, `CMD=GPIO44`, `D0=GPIO39`, drives
`D3=GPIO42` high and samples its input. D1/D2 are not used; card detect is
forced present, not physically observed. The nominal divider is
`PLL160M / 10 / (2 * 20) = 400 kHz`, not a measured frequency.

The controller sends only `CMD0` with the initial clocks and `CMD8` with
argument `0x1aa`, with a 20 ms delay between them. Polling, timer and handshake
waits are bounded. The code checks the R7 response index, voltage/pattern and
controller status/CRC; `RINTSTS` is write-one-to-clear and residual status is
checked. A failure after configuration begins is sticky until reset, and a
successful call also retains ownership until reset. No teardown, retry, sector
transfer, filesystem or runtime-safe/SMP use is provided.

The initial unsynchronized [capture](../../../maia-rtos-recovery/native-sdmmc-cmd8-20261120/probe-boot1.log)
lost the beginning of its schema header. It showed controller completion and
`0x1aa`, but the validator rejected it because the record was incomplete.
The host and probe were changed to exchange a ready byte before output or
SDHOST access. Two subsequent warm-reset captures passed the unchanged strict
record validation:

| Capture | CMD0 raw | CMD8 raw | R7 | Host status |
|---|---:|---:|---:|---:|
| [boot 2](../../../maia-rtos-recovery/native-sdmmc-cmd8-20261120/probe-boot2.log) | `0x4` | `0x4` | `0x1aa` | `0x41e6` |
| [boot 3](../../../maia-rtos-recovery/native-sdmmc-cmd8-20261120/probe-boot3.log) | `0x4` | `0x4` | `0x1aa` | `0x41e6` |

`CMD0` has no response: `0x4` is completion reported by the controller.
`CMD8` is an actual response consistent with the requested R7 pattern, but does
not prove SDHC capacity or establish that a complete card initialization or
read occurred. Captured settings included VO4 `0x40204180`, peripheral divider
`0x38929200`, `CLKDIV=0x14` and `CLKENA=1`. These are warm-reset observations,
not cold-boot, waveform, frequency or voltage measurements.

The runner used RAM loading and did not write flash; the probe did not read or
write card sectors and did not access the USB pendrive. After the tests, a
separately captured normal reset of the existing firmware showed `/sd` mounted,
files synchronized, desktop loaded and wallpaper applied. Legacy firmware's
normal synchronization can write to the test card; do not format it. No fresh
flash-hash comparison was performed, and this result makes no claim about
legacy firmware USB enumeration.

The [evidence directory](../../../maia-rtos-recovery/native-sdmmc-cmd8-20261120/)
contains both images, ELFs, maps and all serial logs. The synchronized image
SHA-256 is `17f57479346caba3cdd6d774e1519c4d4461b27f2403f106014b1c12dace8b99`;
the rejected first image is
`164093bfa76276bfcc21c6361ca91e940ad89a18947562d4a11b89ecccf9cdfb`.
The original firmware's [restored boot](../../../maia-rtos-recovery/native-sdmmc-cmd8-20261120/restore-boot.log)
also reports an SDHC card, but that is legacy evidence, not native
identification.

Host CTest passed 92/92 on macOS/AppleClang 21; the three SD tests passed with
ASan/UBSan. Tests cover register guards, bounded failures, status/response
errors, corrupted readbacks and invalid/incomplete/duplicate serial captures.
The public header compiled as C++98. The RISC-V GCC Espressif 14.2 build passed
the native-runtime and RAM-window gates. Conflicting probe options were rejected
before opening the device. Representative commands:

```sh
cmake -S . -B /tmp/maia-native-sdmmc-cmd8-20261120 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_SDMMC_CMD8=ON
cmake --build /tmp/maia-native-sdmmc-cmd8-20261120 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-sdmmc-cmd8-20261120/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --port /dev/cu.usbmodem1301 --image ../maia-rtos-recovery/native-sdmmc-cmd8-20261120/maia_sched_probe_ram.bin --log ../maia-rtos-recovery/native-sdmmc-cmd8-20261120/probe-boot2.log --sdmmc-cmd8 --capture-seconds 8
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --port /dev/cu.usbmodem1301 --image ../maia-rtos-recovery/native-sdmmc-cmd8-20261120/maia_sched_probe_ram.bin --log ../maia-rtos-recovery/native-sdmmc-cmd8-20261120/probe-boot3.log --sdmmc-cmd8 --capture-seconds 8
cmake --build /tmp/maia-rtos-host -j4
PYTHONDONTWRITEBYTECODE=1 ctest --test-dir /tmp/maia-rtos-host --output-on-failure
cmake --build /tmp/maia-sd-sanitized --target tab5_sdmmc_boot_test sdmmc_snapshot_test sd_read_test -j4
PYTHONDONTWRITEBYTECODE=1 ctest --test-dir /tmp/maia-sd-sanitized --output-on-failure -R '^(tab5_sdmmc_boot_test|sdmmc_snapshot_test|sd_read_test)$'
```

### Native SDHC identification and PIO block-0 attempt — 2026-11-20

The separate RAM probe advanced past `CMD8`: OCR was `0xc0ff8000`; CID was
`220197df 80599084 43363447 03534453`; RCA was `0xaaaa`; CSD
`0a4040df dbd37f80 5b590001 400e0032` decoded to `124735488` blocks, matching
the legacy-reported capacity. `CMD7` selection and `CMD13` ready/transfer-state
checks passed.

`CMD17` for block 0 returned R1 `0x900`; raw status `0x0c` contained
`CMD_DONE|DATA_OVER` and no controller data-error bits. This is not sufficient
to accept data. The PIO probe made 128 32-bit reads from `SDHOST_BUFFIFO` at
`SDHOST_BASE+0x200`; all returned zero. Before the first read the observed FIFO
count was 1; status immediately after the first and last reads remained
`0x00028d00` (count 1, not empty). Final status after `DATA_OVER` was
`0x01008900` (count 128, not empty). The emitted block was all zeroes and did
not contain the expected sector trailer, so the strict runner rejected the
capture. No native block was accepted and there was no independent data
comparison. Do not mark the read driver complete. The ESP32-P4 TRM chapter 59
defines `STATUS.FIFO_COUNT` at bits 29:17 as filled FIFO locations and
`BUFFIFO` at offset `0x200` as the software data port; the observed non-decrement
and zero data are not explained by those register definitions.

Captures:

- [retry 1](../../../maia-rtos-recovery/native-sdmmc-block0-20261120/probe-block0-retry1.log):
  initial FIFO check failed after identification.
- [retry 2](../../../maia-rtos-recovery/native-sdmmc-block0-20261120/probe-block0-retry2.log):
  PIO data/count instrumentation; 128 zero words.
- [retry 3](../../../maia-rtos-recovery/native-sdmmc-block0-20261120/probe-block0-retry3.log):
  status sampled after first and last read; FIFO count stayed at 1.
- [retry 4](../../../maia-rtos-recovery/native-sdmmc-block0-20261120/probe-block0-retry4.log):
  explicit I/O fences made no observed difference; the experimental fences
  were removed from the source.

All runs used RAM loading, no flash-write command, and no card write command.
The runner reset to the preserved flash application after capture; the original
firmware may synchronize files to `/sd`. The test medium was not formatted.
The focused host tests and complete 93/93 host suite passed; the SDMMC C test
passed ASan/UBSan with LeakSanitizer disabled because it is unsupported on this
platform. Native-runtime/RAM-window gates also passed. The immediate blocker
is understanding why reads from the documented FIFO port return zero without
reducing its reported count. Outstanding: valid `CMD17` data and an independent
comparison, failure/removal behavior, physical power/cold boot, DMA/cache
coherence, writes, FatFs/VFS and product integration.

### RX-watermark follow-up — 2026-11-20

The next RAM-only run lowered `FIFOTH.RX_WMARK` from the inherited value 511
(`FIFOTH=0x01ff0000`) to 0 and set `INTMASK` to RXDR only (`0x20`), with global
interrupts still disabled. This made RXDR observable: raw status during the
first and last FIFO reads was `0x24` (`CMD_DONE|RXDR`). It did not fix the
transfer. `CMD17` returned R1 `0x900`; 128 reads still returned zero. The
reported FIFO count stayed at 1 after the first and last accesses
(`STATUS=0x00028d01`), then was 128 at transfer completion
(`STATUS=0x01008901`); the final result was `MAIA_SDMMC_BOOT_IO`. The strict
runner rejected the capture. Lowering the watermark therefore confirms RXDR
activity but does not explain the read port or FIFO-count behavior, and does
not validate any sector.

The image was loaded at `0x4ff00000` using esptool `load_ram`; no flash-write
or card-write command was used. The runner reset to the preserved flash app
after capture; its legacy boot may synchronize files to `/sd`. The test medium
was not formatted. Preserved image, ELF, map and UART capture are in
`../../../maia-rtos-recovery/native-sdmmc-block0-rx-watermark-20261120/`;
the RAM image SHA-256 is
`9b3f31dcfbf63d962e73a28cba71fdd9cd0b04c0a96fdb06c03dd85a3db36a2f`.

The focused C test passed with ASan/UBSan, the runner test passed, full host
CTest passed 93/93, and the RISC-V probe passed its native-runtime and
L2MEM_LOW gates. The image passed runner `--validate-only` before the single
hardware run. Reproduction commands:

```sh
cmake -S . -B /tmp/maia-sdmmc-block0-rx-20261120 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_SDMMC_BLOCK0=ON
cmake --build /tmp/maia-sdmmc-block0-rx-20261120 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image --output /tmp/maia-sdmmc-block0-rx-20261120/maia_sched_probe_ram.bin /tmp/maia-sdmmc-block0-rx-20261120/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --port /dev/cu.usbmodem1301 --image /tmp/maia-sdmmc-block0-rx-20261120/maia_sched_probe_ram.bin --log /tmp/maia-sdmmc-block0-rx-20261120/probe-rx-watermark.log --sdmmc-block0 --expected-sd-block-count 124735488 --capture-seconds 8
cmake --build /tmp/maia-rtos-host -j4
ctest --test-dir /tmp/maia-rtos-host --output-on-failure
```

### RXDR acknowledgement and FIFO telemetry — 2026-11-20

A further read-only run acknowledged RXDR by writing its W1C bit after servicing
the FIFO. The immediate post-ack raw status still read `0x24` (`CMD_DONE|RXDR`),
and the transfer remained unsuccessful: all 128 reads were zero, the FIFO
count stayed 1 after the first and last reads (`STATUS=0x00028d01`), then was
128 at completion (`STATUS=0x01008901`). The final result was
`MAIA_SDMMC_BOOT_IO`; R1 was still `0x900` and `CMD17` raw status was `0x2c`
without data-error bits. The W1C acknowledgement did not resolve the problem.

Additional post-transfer observations were `CTRL=0`, `BMOD=0`, `TCBCNT=0x200`,
`TBBCNT=0`, and `GPIO_IN1=0x1cc0`. These narrow the diagnostic state but do not
explain why CPU reads from `BUFFIFO` return zero or why `FIFO_COUNT` does not
decrease. No sector was accepted or compared to an independent reference.
The image, ELF, map and UART capture are preserved in
`../../../maia-rtos-recovery/native-sdmmc-block0-fifo-diag-20261120/`; image
SHA-256:
`06e31c9470446866eb562529caad0efb17b11b26ab495560e483558c80573c41`.

The probe again used RAM loading only, with no flash-write or card-write
command. The runner reset to the preserved flash app, whose legacy boot may
synchronize files to `/sd`; the card was not formatted. The CTest suite passed
93/93, the focused C test passed ASan/UBSan, and the RISC-V native-runtime and
L2MEM_LOW gates passed after adding the W1C acknowledgement and telemetry.

### DTO-gated FIFO drain follow-up — 2026-11-20

The TRM/SDK cross-check found no PIO receive routine to port from the pinned
ESP-IDF revision (`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`): its SDMMC data
path is DMA-only. TRM chapter 59 says software reads received data from
`SDHOST_BUFFIFO_REG`; its RX watermark note assigns the final partial drain to
`DATA_OVER`, but does not define a complete PIO receive loop. This experiment
is therefore a bounded TRM-based diagnostic, not a reproduction of an
ESP-IDF PIO sequence.

To test whether the earlier FIFO reads were simply too early, a new diagnostic
left `RX_WMARK` at its inherited value 511, set `INTMASK=0`, waited for
`DATA_OVER`, and only then read the reported 128 FIFO words. `CMD17` still
returned R1 `0x900`; `RINTSTS=0x0c` reported `CMD_DONE|DATA_OVER` without data
errors. All 128 reads returned zero, and `STATUS` remained `0x01008900` after
the first and last reads (count 128, not empty). `TCBCNT=0x200`, `TBBCNT=0`,
`CTRL=0`, and `BMOD=0` were observed. The probe returned
`MAIA_SDMMC_BOOT_IO`; no block was accepted or compared to an independent
reference. Waiting for DTO therefore did not resolve FIFO visibility or
consumption.

Disassembly of this exact probe confirms the FIFO load targets
`0x50083200` (`SDHOST_BASE+0x200`) using a 32-bit `lw`. This rules out the
specific hypothesis that the earlier reads happened only before DTO, and
confirms the generated load address/width, but does not explain why the
controller reports 128 words remaining after all 128 reads.

The RAM-loaded image, ELF, map, and UART log are preserved in
`../../../maia-rtos-recovery/native-sdmmc-block0-dto-drain-20261120/`; image
SHA-256:
`9a806fb0ee7b4f5d7373957f8b88f4727abc3227dac9240dbfb3e0bbc4328fe1`.
The image passed `--validate-only` and the P4 native-runtime/L2MEM_LOW build
gates. The focused SDMMC C test passed with ASan/UBSan and the runner test
passed. The single hardware attempt used RAM loading only; no flash/card write
command was issued and the card was not formatted. The runner reset the device
to its preserved flash application after the capture; that legacy boot may
synchronize files to `/sd`.

### Explicit CARDTHRCTL setup follow-up — 2026-11-20

The TRM's [command procedure, §59.9.2](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3421)
explicitly includes `CARDTHRCTL` among the data-transfer registers to configure.
Register 59.21 defines `CARDRDTHREN` at bit 0 and a byte threshold in bits
31:16, valid only when enabled and required to be less than 512
([register description](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3443)).
The probe now clears those configuration fields before `CMD17` and reports the
register value before and after. On this run both values were already zero;
the transfer still returned R1 `0x900`, `RINTSTS=0x0c`, 128 zero words, and
`STATUS=0x01008900` after the first and last FIFO reads. The result remains
`MAIA_SDMMC_BOOT_IO`. This explicit TRM-required setup is now covered, but the
threshold register was not the cause of the FIFO failure.

The image, ELF, map, and UART log are preserved in
`../../../maia-rtos-recovery/native-sdmmc-block0-cardthrctl-20261120/`; image
SHA-256:
`0abf8e09f5dba77fe59b7505dd64dc86dc6e732daf10a500a6a5421fbd6b63f2`.
The P4 native-runtime/L2MEM_LOW gates and image `--validate-only` passed; the
focused SDMMC C and runner tests passed. The one device attempt used RAM
loading only, issued no flash/card write commands, and did not format the
card. The runner reset the device to the preserved flash application.

### Native one-block IDMAC read — 2026-11-20

The PIO investigation did not produce a usable receive path. The pinned
ESP-IDF implementation and TRM §59 instead support an internal-IDMAC receive
sequence. The boot-only probe now prepares a single 64-byte descriptor and a
512-byte buffer in a separate 640-byte `NOLOAD` L2MEM reservation, aligned to
128 bytes and kept outside startup-cleared BSS and the stack. It purges old
L1D aliases through the P4 ROM writeback/invalidate entry, then accesses the
reservation only through the NC alias; the IDMAC receives the physical
`0x4ff...` addresses. The pinned ROM cache line query returned 64 bytes.
Descriptor ownership, DMA completion, controller DTO, FIFO-empty state and
error flags are all checked; DMA and its interrupt state are stopped/cleared
before the probe returns.

Two earlier RAM-only device runs completed SDHC identification and `CMD17`
block 0.
`RINTSTS=0x2c` contained `CMD_DONE|DATA_OVER|RXDR` without data-error bits;
IDMAC status was `0x102` (`RI|NIS`), and the completed descriptor returned to
the host with `DES0=0x1c`, `DES1=512`, `DES2=0x4ff03d00`. The emitted 512 bytes
had the `0x55aa` MBR trailer and a nonzero first partition entry; its SHA-256
was `32a28faf07d55fa077b3b188b06085d4d7ee8091fa1c6f672f1ddd864c75fae5` in
both runs, with all 512 bytes matching exactly. The runner checked the
previously observed capacity of `124735488` blocks and accepted both
structural captures. This establishes repeatability for one diagnostic LBA,
not yet a production read driver or an independent byte-for-byte comparison
against another reader.

The first image, ELF, map, and UART log are preserved in
`../../../maia-rtos-recovery/native-sdmmc-block0-idmac-20261120/`; the RAM
image SHA-256 is
`c96bfdefbd89cdad131845bc7d9f795b70ff812a8bd02af52e885646db01b0be`.
The focused host C and capture tests passed, the P4 native-runtime/L2MEM_LOW
gate passed, and runner `--validate-only` accepted that image before its
hardware run. After limiting `IDINTEN` writes to documented bits, the host C
and capture tests passed again, the P4 gate passed, and the rebuilt image
passed `--validate-only` before the repeat hardware run. That exact image, ELF,
map, and second UART log are preserved in
`../../../maia-rtos-recovery/native-sdmmc-block0-idmac-repeat-20261120/`; its
RAM image SHA-256 is
`9aa09ae9922e07e98089c42cb60f8a2d6a0a2ec55a8c873c58b21a3f146f8e84`.
Both block-0 runs used `load_ram`, issued no flash-write or card-write command,
and did not format the card. The runner reset to the preserved flash
application afterward; its legacy boot may synchronize files to `/sd`.

The probe and boot-only API now accept a selected SDHC LBA. The API rejects
addresses above `UINT32_MAX` before device access and rejects LBAs outside the
decoded CSD capacity before selecting the card. Host tests cover LBA 1 data,
argument propagation, capacity bounds and sticky failures; the runner accepts
generic one-block captures and preserves `--sdmmc-block0` as an LBA-0 alias.
The RISC-V native-runtime/L2MEM_LOW gate and `--validate-only` passed for the
LBA-32768 image.

RAM-only `CMD17` reads then passed at LBA 1 and LBA 32768. LBA 1 returned 512
zero bytes (SHA-256
`076a27c79e5ace2a3d47f9dd2e83e4ff6ea8872b3c2218f66c92b89b55f36560`). The
captured MBR identifies the first partition start at LBA 32768 with 124702720
sectors. At that LBA the read returned a FAT32 boot sector (`EB 58 90`, 512
bytes/sector, `55 AA` trailer); its BPB sector count matched the MBR partition
size. Two separate RAM-only runs of LBA 32768 produced identical 512-byte
payloads, SHA-256
`ebdfb90905827cbc8e0cd6f8b851c51552e7915ff0e27810834fe03b6d92978a`.
Images and UART captures are preserved in
`../../../maia-rtos-recovery/native-sdmmc-lba1-20261120/` and
`../../../maia-rtos-recovery/native-sdmmc-lba32768-20261120/`; the latter RAM
image SHA-256 is
`0a1db2e2f3b13a1371b4081038c023b72269e90a56f6f2f869aea56a6cd87d08`.
These checks establish bounded, repeatable reads at multiple LBAs and
consistency between the on-card MBR and partition boot record, not an
independent byte-for-byte comparison with another reader or production-driver
readiness. No run wrote to flash or card or formatted the card. Still pending:
an independent data comparison, broader LBA coverage, failure/removal behavior,
driver integration, writes, FatFs/VFS, and cold power sequencing.

### IDMAC byte-count checks and FAT32 backup — 2026-11-20

The one-block boot diagnostic now requires both `SDHOST_TCBCNT_REG` and
`SDHOST_TBBCNT_REG` to equal 512 after DTO, IDMAC RX and ownership return,
before reporting success. The P4 TRM §59.13 identifies these registers as the
CIU/card and BIU/DMA byte counters, respectively. The block is copied to the
report only after these checks and successful DMA shutdown. Host tests inject
0, 511 and 513 bytes for each counter, verify an explicit I/O failure, DMA
cleanup, no published block and failure-sticky behavior. The capture runner
also rejects post-shutdown counter values other than 512. This check is for
the current single-transfer boot probe; counter behavior across consecutive
transfers has not yet been qualified.

The primary FAT32 boot sector previously captured at LBA 32768 identifies a
backup boot-sector offset of 6, within the 32 reserved sectors. A new RAM-only
image using the byte-count checks read LBA 32774. The strict runner accepted
the transfer, with `TCBCNT=TBBCNT=0x200`, and all 512 bytes matched the earlier
primary boot-sector capture; both SHA-256 values are
`ebdfb90905827cbc8e0cd6f8b851c51552e7915ff0e27810834fe03b6d92978a`.
This compares two redundant sectors of the same medium through the same
native path, not an independent reader. A second image built from the same
source read LBA 0; its 512 bytes matched the earlier capture, SHA-256
`32a28faf07d55fa077b3b188b06085d4d7ee8091fa1c6f672f1ddd864c75fae5`.

The images, ELF files, maps and logs are preserved in
`../../../maia-rtos-recovery/native-sdmmc-fat32-backup-20261120/` and
`../../../maia-rtos-recovery/native-sdmmc-counts-lba0-20261120/`. Their image
SHA-256 values are
`dc1030c46fe01796ec5a2bc206b1a563a7b0281042e795cb8fe84a3bd0769e30` and
`bba7882502a76d2128d9aa95b6e2fac202e76cd96c1284fb1a849dad9132fac4`.
Both passed the native-runtime and L2MEM_LOW checks and `--validate-only` before
execution. Each run used `load_ram`, sent no card or flash write commands and
reset to the preserved application; its legacy boot may synchronize `/sd`.
Consecutive transfers are qualified below. Independent comparison, broader
LBA coverage, removal/error recovery and product integration remain open.

### Consecutive CMD17 transfers in one boot — 2026-11-20

The RAM-only probe now initializes the card once and reads LBA 32768 followed
by LBA 32774 in the same boot. On the Tab5, both reads completed through IDMAC;
the API checked `TCBCNT=TBBCNT=512` for each transfer, and the report recorded
two successful reads. The two 512-byte payloads matched exactly, each with
SHA-256
`ebdfb90905827cbc8e0cd6f8b851c51552e7915ff0e27810834fe03b6d92978a`.
The report's final DMA state was idle with ownership returned, and the final
host byte counters were both `0x200`. The strict schema-6 runner accepted the
capture.

The second transfer begins with `FIFOTH=0` because the IDMAC preparation sets
the RX threshold to zero; the schema-6 runner distinguishes this from the
single-transfer probe's inherited pre-transfer threshold. The successful
payload and byte-count checks establish consecutive-transfer behavior for
these two LBAs, not broader SD-card error recovery or production integration.
This is still a same-medium comparison of redundant FAT32 sectors, not an
independent-reader comparison.

The image, ELF, map and UART capture are preserved in
`../../../maia-rtos-recovery/native-sdmmc-consecutive-20261120/`; the RAM image
SHA-256 is
`e5c04541cd742a8a21f4752be0db7a0a2d34ed6275d1a00818e72be1efb3cbe9`.
Build and `--validate-only` passed before the device run. The test used
`load_ram`, sent no card or flash write commands and did not format the card.
The runner reset to the preserved flash application afterward; its legacy
boot may synchronize files to `/sd`. Software-independent comparison is
qualified below. Broader LBA coverage, removal/error handling, product driver
integration, writes, FatFs and VFS remain unqualified.

Reproduction used the isolated RAM linker and the two tested LBAs:

```sh
cmake -S . -B /tmp/maia-sdmmc-repeat-build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_USE_FLASH_PRODUCT_LINKER=OFF -DMAIA_NATIVE_PROBE_SDMMC_BLOCK0=ON -DMAIA_NATIVE_PROBE_SDMMC_REPEAT=ON -DMAIA_NATIVE_SDMMC_READ_LBA=32768 -DMAIA_NATIVE_SDMMC_REPEAT_LBA=32774
cmake --build /tmp/maia-sdmmc-repeat-build --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image --output /tmp/maia-sdmmc-repeat-build/maia_sched_probe_ram.bin /tmp/maia-sdmmc-repeat-build/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --port /dev/cu.usbmodem1301 --image /tmp/maia-sdmmc-repeat-build/maia_sched_probe_ram.bin --log /tmp/maia-sdmmc-repeat-build/probe-validated.log --sdmmc-read --sdmmc-lba 32768 --sdmmc-repeat-read --sdmmc-second-lba 32774 --sdmmc-identical-blocks --expected-sd-block-count 124735488 --capture-seconds 8
```

### Native CMD24 write path — host-tested only — 2026-11-21

Added `maia_tab5_sdmmc_boot_write_block`, a boot-only, single-block `CMD24`
prototype. It stages the caller's 512 bytes in the reserved SRAM DMA buffer
through the non-cacheable alias, enables IDMAC transmit completion (`TI`), and
requires `DATA_OVER`, returned descriptor ownership, and both `TCBCNT` and
`TBBCNT` to equal 512. After stopping DMA it polls `CMD13` until the card
reports `READY_FOR_DATA` and state `TRAN`. A timeout after data transfer does
not prove that the card remained unchanged; the report counts only writes
confirmed ready by the final status.

The command-direction bit follows Espressif ESP-IDF v5.5.1: its command builder
sets `rw=1` when the data command is not marked `SCF_CMD_READ`, and its
single-block write issues CMD24 without that read flag. The pinned source maps
IDMAC transmit/receive completion to `TI`/`RI` in
[`sdmmc_ll.h`](https://github.com/espressif/esp-idf/blob/v5.5.1/components/hal/esp32p4/include/hal/sdmmc_ll.h);
the command builder is in
[`sdmmc_transaction.c`](https://github.com/espressif/esp-idf/blob/v5.5.1/components/esp_driver_sdmmc/src/sdmmc_transaction.c),
and the CMD24 invocation is in
[`sdmmc_cmd.c`](https://github.com/espressif/esp-idf/blob/v5.5.1/components/sdmmc/sdmmc_cmd.c).
The byte-count interpretation remains as documented from ESP32-P4 TRM §59.13.

The host mock validates the bytes staged for TX, CMD24 direction, `TI`
completion, descriptor return, exact counters, response errors, DMA errors,
cleanup, and failure to reach the ready/transfer state. The focused
`tab5_sdmmc_boot_test` passes. **No physical CMD24 was issued and the card was
not written by this implementation.** This does not qualify hardware writes or
complete the SD driver. Before device testing, select and preserve a safe test
LBA and agree on write/readback/restore verification.

### Vendor-software reference and verified flash restoration — 2026-11-21

The owner authorized a temporary reference firmware instead of removing the
SD card from the keyboard-equipped Tab5. The owner's example at
`src/MicroSD/MicroSD.ino` in the neighboring `m5stack-tab5-examples` repository
(base revision `8ab8b1d6b8b29406f1702211e417eeccb775b19a`, Apache-2.0) informed a
separate `src/MicroSDReference/MicroSDReference.ino`. Unlike the file-writing
example, the reference calls `sdmmc_card_init` and `sdmmc_read_sectors` directly;
it does not mount FatFs, open files, write sectors or format the card.

It was built with installed M5Stack Arduino core 3.3.10; the application image
reports ESP-IDF v5.5.4. The resolved board configuration selects pre-v3 P4,
PSRAM enabled and hardware USB CDC/JTAG. Slot 0 is configured for 4 bits at
20 MHz, with on-chip LDO4. Primary configuration source is the
[M5Stack 3.3.10 package](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/arduino/m5stack-3.3.10.zip):
`libraries/SD_MMC/src/SD_MMC.cpp`, `SDMMCFS::begin`, lines 233-284, and
`variants/m5stack_tab5/pins_arduino.h`, lines 58-61. These are external test
dependencies, not native MaiaRTOS dependencies.

The real UART capture reports capacity 124735488 sectors, sector size 512 and
OCR `0xc0ff8000`. The host verified exactly 32 ordered 16-byte data records for
each requested LBA, one terminal PASS, and no reference FAIL. It revalidated
the stored native captures with the current strict runner before comparing
every byte. All four sectors matched:

| LBA | Compared bytes | SHA-256 of both native/reference data |
|---|---:|---|
| 0 | 512 | `32a28faf07d55fa077b3b188b06085d4d7ee8091fa1c6f672f1ddd864c75fae5` |
| 1 | 512 | `076a27c79e5ace2a3d47f9dd2e83e4ff6ea8872b3c2218f66c92b89b55f36560` |
| 32768 | 512 | `ebdfb90905827cbc8e0cd6f8b851c51552e7915ff0e27810834fe03b6d92978a` |
| 32774 | 512 | `ebdfb90905827cbc8e0cd6f8b851c51552e7915ff0e27810834fe03b6d92978a` |

There were three distinct sector payloads, excluding the all-reads-return-one-
buffer hypothesis for this sample. This is an independent software reference
using the same controller/card, not another physical reader or production SD
driver qualification. Broader LBA coverage, errors/removal, power sequencing
and product integration remain open. The auxiliary firmware's failure branches
were not physically fault-injected.

Before any flash write, security information showed secure boot and flash
encryption disabled, and `flash_id` reported 16 MiB. Two complete flash reads
using the esptool v4.12.0 RAM stub and `--after no_reset` matched byte for byte.
A first ROM-only read failed during packet transfer and was not accepted as
a backup. The reference was flashed only after the full backup was verified.
After its capture, `write_flash --flash_mode keep --flash_freq keep
--flash_size keep 0 flash-before.bin` restored the entire original flash.
A complete readback matched all 16777216 bytes before allowing the application
to boot. Both backup and restored snapshot SHA-256:
`674ce7e2efe406637f1534388bf4f70136a55c82a82824977a32268916e02e7c`.

RTS reset did not resume the restored legacy firmware, and the owner initially
reported a blank display. The official esptool `--after watchdog_reset chip_id`
then resumed it; a serial port reopened with DTR/RTS initially deasserted
captured display/keyboard initialization and desktop startup. The owner
confirmed the desktop returned and the keyboard responded. Reset source:
[esptool v4.12.0 P4 target](https://github.com/espressif/esptool/blob/v4.12.0/esptool/targets/esp32p4.py),
`ESP32P4ROM.watchdog_reset`. Do not equate flash equality or an RTS pulse alone
with successful application recovery. The restored legacy boot visibly
logged synchronization of files to `/sd`; no-card-write applies to the raw
reference firmware, not that legacy boot.

Artifacts are preserved in
`../../../maia-rtos-recovery/native-sdmmc-vendor-reference-20261120/`:
reference source/images/ELF, `reference-uart-reopened.log`, `comparison.json`,
full flash snapshots and backup/restore/boot logs. The reference application
SHA-256 is
`59d37470d6a8703c64f35a8e8fa78cf3bc9045dd8744886151d48925e2a7983c`.
Backups are outside both Git repositories. No native MaiaRTOS source was
linked to Arduino, ESP-IDF or FreeRTOS for this test.

### Native CMD24 write/read/restore test — 2026-11-21

The read-only scanner found FAT32 cluster 97 free in both mirrored FATs and
reported its first data-sector LBA as 69318 (64 sectors per cluster). The
original 512-byte sector was saved before testing; its SHA-256 is
`32aefed26b737027376dbc961157ae63cfaf6f34577c39d6b8aed51e4700a3c0`. A
one-operation-per-boot MaiaRTOS RAM probe was built with
`MAIA_NATIVE_PROBE_SDMMC_WRITE=ON`. One initial invocation passed the ELF rather
than its `elf2image` output; esptool rejected the `0x7f` ELF magic before the
probe ran, issued no SD command, and the full-flash restore/readback still
matched. The corrected ESP image is 11792 bytes, SHA-256
`b4177576cccdc23644c845bab376845eb2e3ea3287fb5bf7539d8b0b2178353f`.

On the successful run, the probe's precondition read matched all 512 saved
bytes (`result=0`, `completed=0x0d`, `reads=1`, `matches=1`). CMD24 then
returned success with one write confirmed ready by CMD13. A separate boot read
matched the entire temporary pattern (SHA-256
`1234b103e02d0b3fa8c0ad5b298bf9bf7218398d2be5aa1dce98ca4980a72f2e`).
The runner wrote the preserved original sector and a subsequent CMD17
comparison again matched all 512 bytes; restoration passed on its first
attempt. The pattern changed only the first sector of the already-free cluster;
no filesystem was mounted, no FAT entry was changed, and the card was not
formatted.
The USB pendrive reserved for TinyUSB host testing was not accessed.

Two full 16 MiB flash captures before the successful run matched the previously
verified image (SHA-256
`674ce7e2efe406637f1534388bf4f70136a55c82a82824977a32268916e02e7c`); after the
test the complete image was restored and read back byte-for-byte. The restored
MaiaRTOS boot capture contains `msh>`. Probe image, operation captures, flash
snapshots and report are preserved in
`../../../maia-rtos-recovery/native-sdmmc-write-20261121-valid-image/`.

The focused host test passed, and CMake rejected an out-of-range write LBA.
Reproduction commands (use a new empty `--out` directory for another run):

```sh
cmake -S . -B /tmp/maia-sdmmc-write-probe-20261121 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=OFF \
  -DMAIA_NATIVE_PROBE_SDMMC_WRITE=ON \
  -DMAIA_NATIVE_SDMMC_WRITE_LBA=69318
cmake --build /tmp/maia-sdmmc-write-probe-20261121 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool \
  --chip esp32p4 elf2image \
  --output /tmp/maia-sdmmc-write-probe-20261121/maia_sched_probe_ram.bin \
  /tmp/maia-sdmmc-write-probe-20261121/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_sdmmc_write_probe.py \
  --image /tmp/maia-sdmmc-write-probe-20261121/maia_sched_probe_ram.bin \
  --original-sector /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-sdmmc-fat-scan-20261121/free-sector-original.bin \
  --restore-flash /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-sdmmc-fat-scan-20261121/flash-before-a.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-sdmmc-write-20261121-valid-image \
  --lba 69318 --port /dev/cu.usbmodem1301
```

This is hardware evidence for the boot-only single-block CMD24 path, not a
general storage-driver qualification. Multi-block I/O, runtime ownership,
concurrency, removal/error recovery, power interruption, FatFs, VFS and product
integration remain untested. The auxiliary Arduino/ESP-IDF scanner was used
only to identify the free cluster and preserve its original bytes; none of
those runtime dependencies were linked into MaiaRTOS.

### Portable SD block-device request contract — 2026-11-21

`include/maia/drivers/sd_read.h` and `drivers/storage/sd_read.c` now define a
stationary block-device descriptor and whole-request read/write callbacks.
Requests validate nonzero count, 512-byte buffer-size arithmetic, capacity and
32-bit SDHC address bounds before dispatch. The callback reports the number of
fully completed blocks; partial progress is preserved on error, while success
with incomplete or over-reported progress is rejected. `BUSY` and `NO_MEDIA`
are represented in the portable result set. The callback contract requires
the transport to serialize each full request and to return in bounded time.

On macOS with AppleClang 21:

```sh
cmake -S . -B /tmp/maia-sd-block-host -DCMAKE_BUILD_TYPE=Debug
cmake --build /tmp/maia-sd-block-host --target sd_read_test tab5_sdmmc_boot_test -j4
ctest --test-dir /tmp/maia-sd-block-host --output-on-failure -R '^(sd_read_test|tab5_sdmmc_boot_test)$'
cmake -S . -B /tmp/maia-sd-block-asan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build /tmp/maia-sd-block-asan --target sd_read_test -j4
ctest --test-dir /tmp/maia-sd-block-asan --output-on-failure -R '^sd_read_test$'
```

Results at the contract-only step: focused CTest 2/2; ASan/UBSan 1/1; public
header compiled as C++98 with warnings-as-errors. The P4 `maia_m0.elf` target
also built, compiling `sd_read.c`; that step had no product caller and made no
card access. The following addendum records the subsequent runtime backend
integration; device execution and real card-removal detection remain open.

### SDMMC native runtime service — 2026-11-21

The Tab5 product now links `boards/m5stack/tab5/sdmmc_boot.c` as a runtime
block service. Core 0 initializes and selects the card before the scheduler;
the product reserves its 640-byte, 128-byte-aligned IDMAC buffer from the
existing internal heap. The driver validates the SRAM range, uses the
non-cacheable alias for descriptors/data, serializes access with a
single-core IRQ-protected busy state, and performs each block of a range with
the already qualified CMD17/CMD24 path. Completed-block counts are preserved,
write completion still requires CMD13 READY/TRAN, and hardware failures are
sticky because controller/card recovery is not established.

The runtime cache adapter uses the same pinned P4 ROM entry points already
used by the isolated probes and `soc_psram_window.c`; it performs only a
range-scoped L1D writeback/invalidate and does not initialize or reconfigure
global cache state. Initialization runs before `maia_soc_systimer_init`; later
waits use `mcycle` so the driver does not reuse UNIT0 after the kernel claims
it. Product initialization errors are logged and do not stop the rest of boot.
If initialization succeeds, the shell task attempts a read-only LBA0 transfer.

The Tab5 pin map has no connected card-detect input (`DET=NC`), so the backend
does not claim to detect physical removal or report a trustworthy
`MAIA_SD_NO_MEDIA`; communication failures map to timeout/I/O/not-ready, then
leave the service faulted until reset.

Validation on 2026-11-21:

- The focused `sd_read_test` and `tab5_sdmmc_boot_test` passed (2/2). The latter
  now covers runtime service initialization, two-block read/write callbacks,
  sticky initialization failure, out-of-range rejection, partial progress on a
  later-block timeout and sticky failure after that timeout.
- The same two tests passed with ASan/UBSan (2/2); the complete host CTest suite
  passed (93/93).
- The P4 `maia_m0.elf` linked, and `maia_m0_image` produced an 814,096-byte
  five-segment XIP image with valid checksum/hash. Linker symbols show BSS
  ending at `0x4FF1E060` and the 16 KiB boot stack ending at `0x4FF22060`,
  within the configured `0x4FF28000` SRAM limit.
- The legacy `maia_sched_probe_ram` SDMMC block-0 target also built and passed
  the native runtime gate. The linker reported an RWX LOAD-segment warning;
  that diagnostic was not loaded onto the device.
- No device was flashed and no SD card I/O was performed in this step. Runtime
  LBA0 read under the scheduler, runtime multi-sector writing/restoration,
  physical fault injection and FatFs/VFS remain unqualified.

## SDMMC runtime-service task read/write qualification — 2026-11-21

The new RAM-only `MAIA_NATIVE_PROBE_SDMMC_RUNTIME` target initialized the
runtime service with interrupts disabled before scheduler startup, then called
the public block-device API from a MaiaRTOS task after the SYSTIMER scheduler
was active. The task read two contiguous sectors beginning at LBA 69318,
wrote a temporary two-sector pattern through one range request, and read it
back byte-for-byte. The backend issued CMD24 once per sector; both sectors
were confirmed ready before the request reported two completed blocks.

The target LBA was the start of FAT32 cluster 97, already identified as free in
both FAT copies. Before writing, the runner saved both original sectors and
confirmed the first against the independently preserved 512-byte reference
(SHA-256 `32aefed26b737027376dbc961157ae63cfaf6f34577c39d6b8aed51e4700a3c0`).
After the pattern readback, the runner wrote the saved 1024 bytes back and
verified both sectors byte-for-byte. No filesystem was mounted or modified.

The runner captured the full 16 MiB flash twice before testing; both captures
matched the supplied restore image. It restored and read back the complete
flash with SHA-256
`674ce7e2efe406637f1534388bf4f70136a55c82a82824977a32268916e02e7c`, then
captured the restored MaiaRTOS boot through `msh>`. The test report, exact
sector backup, test pattern, operation captures and flash snapshots are in
`../../../maia-rtos-recovery/native-sdmmc-runtime-20261121/`.

The host runner parser test passed, and the complete host CTest suite passed
94/94. The host mock also triggered an overlapping request while a transfer was
active; it returned `MAIA_SD_BUSY` without additional MMIO. The focused test
passed with ASan/UBSan. The RAM image was validated inside the qualified
`0x4FF00000..0x4FF28000` window before loading; it was not written to flash.
Runtime fault injection, physical concurrency/stress, recovery after power
loss, FatFs and VFS remain open.

## Full XIP product boot with runtime SDMMC LBA0 read — 2026-11-21

The current product XIP image built as an 814,096-byte ESP32-P4 image,
entry `0x40000020`, five segments, valid checksum and validation hash; SHA-256:
`bf889774e0e2b5a11a12792f3f5c8c70e6de54f84a6ac5d1236d97519ba34659`.
Before the test, a fresh 16 MiB flash read matched the verified recovery image
byte-for-byte (SHA-256
`674ce7e2efe406637f1534388bf4f70136a55c82a82824977a32268916e02e7c`).

`run_f0_flash_probe.py` backed up and validated the factory app, temporarily
wrote the product at `0x10000`, and captured one boot. The serial log contains
`[F2] Native SDMMC block service ready`, `[F2] Runtime SDMMC read LBA0 passed`,
the shell self-test, and `msh>`; no fatal marker was observed. This run only
read the card. The runner restored the original 2,093,696-byte app and verified
its hash. A second full 16 MiB flash read matched the pre-test capture exactly
with the same SHA-256.

The product image, both full-flash captures, factory app backup, boot logs and
runner report are in
`../../../maia-rtos-recovery/native-product-sdmmc-lba0-20261121/`. The SDMMC
initialization-failure/nonfatal path was not induced; physical card-removal
testing is unavailable through the board's `DET=NC` pin map.

## Product boot after an injected SDMMC error — 2026-11-21

With the explicit, default-OFF CMake option
`MAIA_DIAGNOSTIC_SDMMC_CMD8_TIMEOUT=ON`, the SDMMC backend returns the normal
timeout error in software immediately after CMD8 actually completes and before
its response is processed. The diagnostic banner identifies this injection.
The host test confirms one CMD0 and CMD8, reported timeout and CMD0 stage,
no published block device, and a sticky refusal without further MMIO writes.
This tests the product's failure propagation after host ownership is taken; it
does not simulate a controller still waiting for a real response, a physical
transport timeout, card removal, or DMA fault.

The diagnostic product image, SHA-256
`7af164556e9d59705ee447df8b22188a79c2ee6c978117963a4b690fb1d5fe35`, booted
once on the ESP32-P4 v1.3. UART captured the diagnostic banner,
`SDMMC service unavailable (error=-7, stage=6); boot continues`,
`qtest PASS`, and `msh>` without a fatal marker. No data-transfer command was
issued by this diagnostic. The recovery runner restored and verified the app;
16 MiB full-flash captures before and after the test match byte-for-byte, with
SHA-256 `674ce7e2efe406637f1534388bf4f70136a55c82a82824977a32268916e02e7c`.
The original app's boot capture also reached `msh>`. Image, logs, report and
flash captures are preserved in
`../../../maia-rtos-recovery/native-product-sdmmc-cmd8-fault-20261121/`.

The host default and injected tests passed 2/2, including ASan/UBSan. Full
host CTest passed 95/95. A default product rebuild with injection OFF was
byte-for-byte identical to the previously verified product image, SHA-256
`bf889774e0e2b5a11a12792f3f5c8c70e6de54f84a6ac5d1236d97519ba34659`.
Physical transport faults, concurrent physical requests, stress and power-loss
recovery are not qualified.

Reproduction (the flashing runner writes and restores the factory app):

```sh
cmake -S . -B /tmp/maia-product-sdmmc-cmd8-fault \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON \
  -DMAIA_DIAGNOSTIC_SDMMC_CMD8_TIMEOUT=ON \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build /tmp/maia-product-sdmmc-cmd8-fault --target maia_m0_image -j4
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-product-sdmmc-cmd8-fault/maia_m0.bin \
  --out /path/to/new/recovery-directory \
  --port /dev/cu.usbmodem1301 --capture-seconds 45 --observe-seconds 2 \
  --marker 'msh>'
```

Separately capture and compare full flash before and after; check the diagnostic
and error lines in the probe log rather than relying solely on the runner's
`msh>` marker.

## FatFs native mount and file I/O — 2026-11-21

FatFs R0.15 with Espressif patch2 was taken from ESP-IDF v5.4.2 commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, path
`components/fatfs/src`. The imported core retains ChaN's copyright and
redistribution notices. MaiaRTOS uses only `ff.c`, `ff.h`, `ffunicode.c`, and
`diskio.h`; it supplies its own `ffconf.h` and `diskio` adapter. ESP-IDF VFS,
FreeRTOS synchronization, `sdkconfig.h`, and ESP-IDF disk glue are excluded.
`FF_USE_MKFS=0`; exFAT is disabled; long filenames use UTF-8. FatFs is not
reentrant in this configuration; the MaiaVFS layer below serializes its calls.

Host validation used a synthetic FAT12 image in RAM. The invalid-image mount
returned `MAIA_FATFS_NO_FILESYSTEM` with zero writes. Mounting the valid image
also made zero writes. The test then created a long-name file, wrote/synced 700
bytes, read and compared it, updated one byte, verified the updated contents,
and removed the file. Repeating `FA_CREATE_NEW` for the existing path returned
`FR_EXIST` without a write. The focused test passed under ASan/UBSan; full CTest
passed 96/96.

The normal P4 product image was 816,864 bytes (SHA-256
`51aa400b501e6350c8ca8c362f2d3c1ac4f3c85aefd055a79cba8bc96970e5fc`).
The diagnostic image, built with default-OFF option
`MAIA_DIAGNOSTIC_FATFS_RW=ON`, was 831,840 bytes and passed image validation
(SHA-256
`a98fbe45dccca135bc3c4e651d69c6171a7bc5c38eaf2b006ba6952957440d83`).

On the Tab5, the diagnostic reported:

```text
[F2] Runtime SDMMC read LBA0 passed
[F2] FatFs mounted; media not formatted
[F2] MAIA_FATFS_RW_PASS create/update/read/remove
```

The diagnostic uses `FA_CREATE_NEW` for
`0:/MaiaRTOS FatFs test.txt`; if that name already exists, it exits without
changing or deleting it. It wrote and synchronized 700 bytes, read and
compared them, updated byte 19, read and compared again, and removed the file
before reporting PASS. The runner report records `probe_pass=true`,
`restore_verified=true`, and no fatal marker. It restored the factory app and
verified its app hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`; the
restored capture shows the legacy app mounting `/sd`. The test file was
removed, but normal FAT metadata sectors were updated; no byte-for-byte
restoration of the complete SD card was made. No full-flash comparison was
made in this run.

Image, probe/restore logs, app backup and report:
`../../../maia-rtos-recovery/fatfs-tab5-20261121/`. This qualifies the tested
single-task FatFs path, not multi-task stress, transport-failure recovery,
power-loss recovery, or file transfer through `maia.py`. No format command is
enabled or called.

## MaiaVFS `/sd` file API — 2026-11-21

The new `maia_vfs` library wraps FatFs with a native Maia C API for `open`,
`read`, `write`, `seek`, `sync`, `close`, and `unlink`. It accepts files only
under `/sd`; invalid mount prefixes, dot/parent components, backslashes and
drive-colon paths are rejected. It uses eight fixed file slots with
generation-bearing handles and sets `FF_FS_LOCK=8` to prevent incompatible
simultaneous opens. No heap or FreeRTOS/ESP-IDF runtime glue is used.

FatFs is configured with `FF_FS_REENTRANT=0`. Each VFS call uses the kernel's
nonblocking `maia_mutex_trylock`; concurrent callers receive `MAIA_VFS_BUSY`
without internal polling or yielding. Calls are thread-context-only;
mount/unmount require a quiescent system. A failed close preserves its handle
for retry. Directory enumeration and shell/Newlib adapters are not implemented.

Host validation extends `fatfs_test` over a synthetic FAT12 image. It covers
no-format mount, path confinement, invalid/missing paths, create-new and
non-truncating create, read/update/append/unlink, partial EOF, stale and
exhausted handles, file-sharing conflicts, injected lock/context errors, and
retry after a simulated disk-write failure. The focused test passed under
ASan/UBSan; CTest passed **96/96**; public headers compile with C++98 and
warnings-as-errors.

The normal P4 image is 818,704 bytes (SHA-256
`b4eb03d4e068185888d169d240e0eab1c7b167989aa6317f63d9721ce443a1a3`). The
default-OFF VFS diagnostic image is 838,880 bytes (SHA-256
`d233e1640fd5830158e245ea9307fd1b702e07a4485e740e4e1f3acb154a3e1b`); both
have five validated XIP segments and entry `0x40000020`.

On the Tab5, the final diagnostic emitted:

```text
[F2] FatFs mounted; media not formatted
[F2] MAIA_VFS_RW_PASS create/update/read/remove
```

The runner report records `probe_pass=true`, `restore_verified=true`, no fatal
marker, and a restored app SHA-256 of
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The restored boot returned to `msh>`. The test file was created with
`CREATE_NEW`, removed before PASS, and never formatted the card. FAT metadata
sectors changed; the entire card was not backed up/restored, and no full-flash
comparison was made.

Reproduction:

```sh
cmake -S . -B /tmp/maia-vfs-p4-diag \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON \
  -DMAIA_DIAGNOSTIC_FATFS_RW=ON \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build /tmp/maia-vfs-p4-diag --target maia_m0_image -j4
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-vfs-p4-diag/maia_m0.bin \
  --out ../../../maia-rtos-recovery/maia-vfs-tab5-final-20261121 \
  --port /dev/cu.usbmodem1301 --capture-seconds 45 \
  --marker MAIA_VFS_RW_PASS
```

Logs and report:
`../../../maia-rtos-recovery/maia-vfs-tab5-final-20261121/`. This is a
single-task hardware qualification; it does not prove concurrent stress,
directory operations, shell integration, transport-failure recovery, or
power-loss recovery.

## Native shell SD files on LCD, no desktop — 2026-11-21

This extends the preceding file-only qualification with MaiaVFS stat,
mkdir/rmdir and fixed opendir/readdir/closedir handles plus a Newlib adapter.
The existing native product already runs its shell on the native LCD service
and accepts USB serial/A164 keyboard input; no desktop or foreign runtime was
added. Default-OFF `MAIA_DIAGNOSTIC_VFS_SHELL=ON` starts in `/sd` and prints
instructions, without automatic SD writes. The host supplies the demo commands.

Host acceptance: CTest 96/96; `fatfs_test`, `newlib_locks_test`,
`newlib_heap_test` and `shell_expr_control_test` pass with ASan/UBSan.
Tests cover directories/EOF/stale handles/capacity, errno mapping, file
seek/append/truncate, invalid paths/flags, contention/context failures, failed
close retry, actual host shell commands, staged-output growth and exhaustion
without truncating an existing destination. Public VFS/FatFs headers compile
with `c++ -std=c++98 -Wall -Wextra -Wpedantic -Werror -I include -fsyntax-only`.
Host adapter tests call hooks directly; only the P4 test exercises Newlib stdio.

The first electronic attempt
(`../../../maia-rtos-recovery/vfs-shell-electronic-20261121/`) had a
`MAIA_NATIVE_FATAL cause=4c4f434b value=0000000e`. Disassembly of this compiler's
Newlib `_fclose_r` and `__sfp` confirmed close frees a dynamic FILE lock without
clearing its pointer and init later reuses that pointer. The host lock test
reproduced SIGTRAP before the native init fix. Reinitialization now allocates
a new dynamic lock rather than resetting released memory.

Two intermediate runs (`vfs-shell-lock-fix-20261121/` and
`vfs-shell-final-20261121/`) reached the host completion marker without fatal,
but **did not pass storage acceptance**: echo text went to the console,
cat reported a missing file and ls found zero entries. Their `probe_pass=true`
means only completion-marker acceptance. The shell's 64 KiB redirection
allocation exceeded the 32 KiB heap and failed silently. Shared pipe/redirection
staging now starts at 1 KiB, grows within the previous 64 KiB bound, and reports
allocation/limit errors without opening/truncating the destination.

The corrected electronic run
(`../../../maia-rtos-recovery/vfs-shell-rw-20261121/`) used this input:

```sh
if mkdir poc-20261121-1830; then
  cd poc-20261121-1830
  echo NATIVE_SD > poc.txt
  echo APPEND >> poc.txt
  cat poc.txt
  ls
  rm poc.txt
  cd /sd
  rmdir poc-20261121-1830
  echo MAIA_SHELL_SD_END
fi
```

The actual input was one semicolon-separated line ending in CR (existing shell
if syntax, not a parser change). mkdir failure skips the test, protecting
pre-existing data. The output now contains:

```text
NATIVE_SD
APPEND
Directory of /sd/poc-20261121-1830:
  [FILE] poc.txt (17 bytes)
Total 1 entries
MAIA_SHELL_SD_END
msh>
```

No cat/ls/rm/rmdir failure or fatal marker occurred. The 17-byte size matches
`NATIVE_SD\nAPPEND\n`; it is not acceptance based solely on a marker. The runner
restored the factory app, verified its hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`,
and captured its boot. The earlier empty test directories were also removed
by their own shell cleanup; no card format or full-card backup/restore occurred.

The final normal image is 847,072 bytes, SHA-256
`dbc358c040b135e32d62b219825a1353ef6d1cef848e59db8f38319f54f0e73c`;
the final POC image is 847,152 bytes, SHA-256
`2b8f37660fe0a8fc901ad9e390b335bddde4992aad4bbd673efe6ff5b863f284`.
Both package/validate with five XIP segments and entry `0x40000020`.

The final POC repeated the demo in `poc-20261121-visual`, then kept the native
prompt available for 120 seconds using the existing flash runner's
`--observe-seconds 120`. The owner reported **"Funcionou."** during this window,
confirming the visible shell-only POC. Evidence:
`../../../maia-rtos-recovery/vfs-shell-visual-20261121/`.
The final report records marker=true, fatal=false, 10,535 captured bytes and
restore_verified=true with the same backed-up app hash. The restored capture
returned to `msh>`. After the host demo, interactive `ls`, `ps`, `pwd` and
`ls lib` were captured; `/sd` had 60 existing entries and no leftover demo
directory. `ls ..`/`ls ../` were rejected by the existing dot/parent-component
confinement rule, not silently resolved as POSIX paths.

Reproduction: configure the normal P4 toolchain build with
`-DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_DIAGNOSTIC_VFS_SHELL=ON`, build
`maia_m0_image`, then use `tests/hardware/run_f0_flash_probe.py` with the POC
image, an exclusive recovery output directory, `--input-marker 'msh> '`,
the demo as `--input-hex`, marker CRLF + `MAIA_SHELL_SD_END` + CRLF, and
`--observe-seconds 120`. Do not use automatic FATFS_RW simultaneously.

Limits: fail-fast BUSY, not a blocking VFS API; eight file slots and four
directory slots also share FatFs's eight object locks. Newlib descriptors are
private to the adapter; it holds adapter → VFS locks for compound position
operations. Metadata/offsets above INT32_MAX return EOVERFLOW. O_TRUNC without
O_CREAT, read-only creation and unsupported flags return ENOTSUP. No rename,
actual POSIX permissions/timestamps, complete POSIX or full shell/apps/compiler
qualification. A failed native close keeps its descriptor; callers using
fclose must retain the raw fd if they need retry. Shell recovery after real
transport/close failures, power-loss recovery and cold/SMP storage remain open.
FAT metadata changed; no complete-card or full-flash comparison is claimed.

## MaiaVFS multi-task stress and injected I/O recovery — 2026-11-21

The default-OFF `MAIA_DIAGNOSTIC_VFS_STRESS=ON` test is limited to the Tab5 P4
and requires the flash-XIP product. It refuses to use a pre-existing test
directory and never formats the card. Two MaiaRTOS workers each completed 16
iterations of 512-byte write, sync, close, reopen, read/compare and EOF checks.
The test handles fail-fast `MAIA_VFS_BUSY` with a bounded 5,000-attempt,
one-tick retry; the passing run reported 6,173 retries. Each worker used its
own file. Successful completion removed both worker files and the test
directory; the separate temporary fault-test file was also unlinked.

The same opt-in diagnostic injects a one-shot write error before the real
disk-write callback, observed the sync error and then successfully retried sync.
It injects a read error before the real disk-read callback, closes the FatFs
object with its sticky read error, reopens the file and verifies all 512 bytes.
An explicit clear-pending-fault API and host regression ensure an unconsumed
injection cannot leak into a later I/O operation. This tests software error
propagation and recovery only; it is not a real SD transport fault, card-removal,
power-loss or media-integrity test.

Host CTest passed 96/96; the targeted FatFs fault test passed with
ASan/UBSan. Normal and stress-enabled P4 images built. The final recovery-wrapped
Tab5 run captured `MAIA_VFS_STRESS_WORKERS_PASS workers=2 iterations=32`,
`MAIA_VFS_FAULT_RECOVERY_PASS` and
`MAIA_VFS_STRESS_PASS ... files_removed=2`; no fatal marker occurred.
`report.json` records `probe_pass=true` and `restore_verified=true`. The runner
restored the factory app with hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`; the
restored boot loaded the desktop. Logs and report:
`../../../maia-rtos-recovery/native-vfs-stress-20261121-final/`.

Several earlier bounded diagnostic attempts failed before the final pass and
left their uniquely named test directories/files on `/sd` for inspection; no
format or full-card restore was performed. The successful run removed only its
own test files. The retry bound and coordinator stack were increased after
hardware observations; the final coordinator stack is 8 KiB. This is
single-core task contention, not SMP stress. Real transport/removal and
power-loss recovery remain open.

The host regression now also writes and syncs a 512-byte file, closes it,
unmounts/remounts FatFs on the same memory-backed block device, and verifies
the bytes after remount. It passes both normally and with ASan/UBSan. This is
an in-process host persistence check only; it is not a hardware reboot,
cold-boot, transport-failure or power-loss result.

## MaiaVFS persistence after clean Tab5 reset — 2026-11-21

The opt-in P4 diagnostic created a new file at
`/sd/MaiaVFSReboot-20261121/persist.bin`, wrote a deterministic 512-byte
record, called `sync`, and closed it. After a clean USB RTS reset, the next
boot mounted FatFs, reopened the file, compared all 512 bytes, confirmed EOF,
and emitted `MAIA_VFS_REBOOT_PERSIST_PASS`. The first boot emitted
`MAIA_VFS_REBOOT_ARMED`; both boots also passed the two-worker stress and
injected diskio-fault recovery markers. No fatal/stack-fault marker occurred.

The runner read the 3 MiB factory app region twice before flashing and required
identical backups. It restored that region after the test, verified the
readback byte-for-byte, and captured 25,735 bytes from the restored boot.
The restored boot log shows MaiaOS Desktop loading from `desktop.mobj`.
`report.json` records both boot stages and `flash_restore_verified=true`.
Evidence is in
`../../../maia-rtos-recovery/native-vfs-reboot-clean-20261121/`.

This proves persistence across a clean warm reset only. It is not a cold boot,
physical transport/card-removal, or power-loss test. The uniquely named
512-byte test file and directory were intentionally left on the test SD card
for inspection; no format or card-wide restore was performed.

## Simulated runtime transport faults — 2026-11-21

The owner cannot remove the card with the keyboard installed, so physical
removal is outside the current plan and remains untested. DET is not connected;
the Tab5 service cannot distinguish removal from another transport fault or
report it as `MAIA_SD_NO_MEDIA`.

The host MMIO mock now times out on the second block of both a two-block read
and a two-block write. Each returns `MAIA_SD_TIMEOUT` with one completed block;
the faulted service rejects subsequent reads and writes with
`MAIA_SD_NOT_READY`, zero completed blocks and no further MMIO. A separate
memory-backed block callback injects `MAIA_SD_TIMEOUT` and `MAIA_SD_NOT_READY`
through diskio and MaiaVFS, including failed `sync` and `close`. The mock is
manually restored for cleanup, not as evidence that the actual faulted service
can recover without reset. The three targeted host tests and two ASan/UBSan
tests passed.

Neither mock reproduces an electrical card removal, establishes the physical
state of a partially written block, or qualifies power-loss recovery. No
device access, removal or power interruption was performed for these tests.

## MaiaKV snapshots and native flash guard — host/build baseline

The native C MaiaKV service uses two 8 KiB banks in the reserved Tab5 range
`0xC74000..0xC77FFF`. Each update erases and rebuilds the inactive bank,
writes its payload and checksums, then writes a commit marker last. The previous
bank is left intact until a later update. Host tests inject failures in each
flash callback and reinitialize the service to verify recovery to either the
old committed value or the fully committed new value. Normal CTest and
ASan/UBSan passed. If both banks lack a valid commit, initialization returns
`MAIA_KV_RECOVERED_EMPTY` instead of silently reporting a normal empty store.

The ESP32-P4 product image linked and packaged with five segments. The
`flash_transaction` routine is in internal SRAM at `0x4FF00000`; its
disassembly calls ROM cache and raw SPI-flash routines without references into
the XIP text/rodata sections. At the time this baseline was recorded, no physical flash operation had been
run. The functional read/erase/write/reboot follow-up below supersedes that
limitation, but does not measure scheduler latency or cover power-loss
recovery. The native Tab5 profile registers the MaiaKV host imports for
MaiaScript; the compiler/emulator covers `get/set/remove/contains` (33/33
compiler cases).

### MaiaScript parser token-capacity fix and clean-image check — 2026-11-22

The parser now sizes its token vector from the expanded source length plus the
EOF token, capped at 32,768 entries, instead of reserving at least 1,024 tokens
for every input. `make -C maiascript test` passed all 33 compiler/emulator
cases and the AST-lifetime/repeated-parse checks.

The clean P4 image
(`30c44c1b5ddda2486fd7db887d0f30e0889ad2ed27e8bb7ef5173a6428aed0d5`) booted
on the Tab5. A minimal script, `i32 main() { return 42; }`, compiled through
`maiasc` to a 416-byte ELF32. The protected runner verified restoration of the
original application (SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
Capture and restore report:
`../../../maia-rtos-recovery/maia-maiasc-final-simple-20261122/`.

This initial attempt stopped after include expansion and before tokenization.
The later parser/CST, codegen and assembler memory reductions changed that
result; see the follow-up below.

### MaiaKV compilation and native module-run follow-up — 2026-11-22

The firmware heap was set to 44 KiB after a 48 KiB linker configuration
overflowed the validated SRAM window. The parser event log/CST were compacted,
the codegen optimizer avoids per-line string allocations, and the assembler
stores `string_view` source-line references and reparses each line in pass 2.
`make -C assembler test` passed 21/21 disassembly cases and assembled all 6/6
positive test files. `make -C maiascript test` passed 33/33 compiler/emulator
cases plus AST-lifetime and repeated-parse checks.

The protected Tab5 probe compiled a source importing `maia.kv` to a 2,224-byte
ELF32 and emitted `[SUCCESS] Compiled`. The instrumented image hash was
`9155df828390f7271d3d508e4066022a567d1d79119ff66da00144feecef9497`.
The runner restored the original application and verified SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Capture and restore report:
`../../../maia-rtos-recovery/maia-kv-assembler-pass2-consistent-name/`.

Execution is not yet demonstrated. `maiasc --run` compiled the plain
`i32 main(){return 42;}` source to 416 bytes, and the loader logged
`Executing maia_module_main`, but the probe did not observe a module-return or
success marker. This reproduces the run blocker without MaiaKV imports, so it
does not yet implicate the KV backend. A slightly larger KV source reached
grammar-parse success but did not reach the next CST diagnostic; its cause is
also unresolved. No KV read/write/persistence result is claimed.

Temporary parser, codegen, shell and assembler diagnostics were removed after
the probe. The rebuilt clean image
(`e9ec4b1879c6c8ebadf3a2d67c002b0c566b7f50c855d75228db53b15d880865`) was
then tested with the same import and compiled to a 2,236-byte ELF32. The probe
removed its scratch source/module files, and the protected runner restored the
original firmware with the same verified SHA-256. Capture and restore report:
`../../../maia-rtos-recovery/maia-kv-clean-final/`.

### Native ELF entry/return trace — follow-up

The device-generated assembly for `i32 main(){return 42;}` is an eight-
instruction, 32-byte function with a normal stack frame, local `jal` to its
epilogue, and `ret`. The host compiler/emulator reports 42; all 33 MaiaScript
compiler/emulator cases and the assembler's 21 disassembly plus 6 assembly
tests pass.

The protected Tab5 probe also ran a separately compiled C control module whose
entire `.text` is `addi a0, zero, 42; ret` (8 bytes). Both it and the
MaiaScript module reached `Loader: Executing maia_module_main`, but neither
produced the loader's return message or the following shell marker. A
MaiaScript probe that called `println` before returning produced no print
either. This localizes the blocker below MaiaScript parsing/code generation;
the loader/hardware execution path is still unresolved, and the absent fatal
marker does not prove that no trap occurred.

The minimal C ELF was allocated at `0x4ff133d8`; the clean-image map places
the general heap pool at `0x4ff12a90` within the linker-defined executable
`SRAM_LOW` range. This is an observation, not a confirmed cause. The protected
runner restored the original application after each probe and verified its
SHA-256 as
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Temporary diagnostic files were removed from the device SD card. Reports:
`../../../maia-rtos-recovery/maia-ret-trace-chunked/`,
`../../../maia-rtos-recovery/maia-hello-control-run/`,
`../../../maia-rtos-recovery/maia-ret42-c-control/`, and
`../../../maia-rtos-recovery/maia-module-debug-cleanup/`.

### Native ELF execution — cache coherency fix

Root cause of the missing return: the native loader only issued `fence.i`
after writing the module, whereas the ESP-IDF build calls
`esp_cache_msync(C2M|DATA)` and `esp_cache_msync(M2C|INST)`. On the ESP32-P4
those map to the ROM calls `Cache_WriteBack_Addr(CACHE_MAP_L1_DCACHE)` and
`Cache_Invalidate_Addr(CACHE_MAP_L1_ICACHE_MASK)` (ESP-IDF v5.4
`esp32p4.rom.ld`: `0x4FC003F4` and `0x4FC003E4`). The native loader now calls
`maia_esp32p4_cache_sync_code()` with the same operations over the line-expanded
module range.

Comparison with the working FreeRTOS build: `platforms/tab5/main/CMakeLists.txt`
compiles the same `components/exec/elf_loader.c` under `ESP_PLATFORM`, so
that build takes the `esp_cache_msync` branch. The FreeRTOS kernel sources
(`esp-idf/components/freertos`) contain no cache maintenance; the flush comes
from ESP-IDF `esp_mm/esp_cache.c` (`cache_hal_writeback_addr` /
`cache_hal_invalidate_addr`). The scheduler swap was therefore not the
difference. The native build compiled the same loader without `ESP_PLATFORM`,
so it skipped that branch.

With only that change (image
`4b22ef1f8727e69fe4002b556af44e10338ca38b58de3d37541ac9acfb15f3ea`), a
MaiaScript module returned `42`, but its `println` emitted only `M`: newlib
`_write` returned a partial write on the first busy USB IN endpoint. `_write`
now retries with the console's bounded spin; `newlib_syscalls_test` covers a
transient busy endpoint. With image
`1caec394e6ee787278e815177ebacb3417572b64b09dbdcf817474ec484da87a`, the probe
printed `MAIA_ENTRY_REACHED`, logged `Loader: Module returned 42 (0x2A)`,
removed its SD files, and the runner restored and verified the original
application SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Reports: `../../../maia-rtos-recovery/maia-exec-cache-sync/` and
`../../../maia-rtos-recovery/maia-exec-stdout-retry/`.

### MaiaKV Tab5 functional test — 2026-11-22

The current native product image (`1caec394e6ee787278e815177ebacb3417572b64b09dbdcf817474ec484da87a`)
was exercised on the Tab5 over USB with the protected flash runner. A
read-only call to `host_kv_contains_text("copilot_probe")` returned 0, so that
key was absent and was not modified.

The test then confirmed `mkvp_221758` was absent, called the registered
`host_kv_set_text("mkvp_221758", "ok")` and received return 0. On a subsequent
runner boot, `host_kv_get_text` returned `"ok"` and the module returned 42
after comparing both bytes. A third boot called `host_kv_delete_text`, checked
`contains == 0`, and confirmed `get` returned `MAIA_KV_NOT_FOUND` (-3). A
fourth boot again observed `contains == 0`, proving deletion survived reset.
These operations exercised the inactive-bank erase, write, verification, and
commit path. Removal is logical snapshot deletion, not secure erasure of the
older inactive bank.

All successful runner reports record `probe_pass=true` and
`restore_verified=true`; each restored the original application with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The temporary source/module files were removed from the SD card. Reports:
`../../../maia-rtos-recovery/maia-kv-device-host-contains-20261122/`,
`../../../maia-rtos-recovery/maia-kv-device-set-20261122/`,
`../../../maia-rtos-recovery/maia-kv-device-get-20261122/`,
`../../../maia-rtos-recovery/maia-kv-device-remove-20261122/`,
`../../../maia-rtos-recovery/maia-kv-device-check-removed-20261122/`, and
`../../../maia-rtos-recovery/maia-kv-device-temp-cleanup-20261122/`.

The initial wrapper probe stopped during code generation, before either
`[SUCCESS] Compiled` or `Wrote assembly` appeared. A direct call to the
registered C symbol compiled and ran. The follow-up below resolved this
specific wrapper path; this does not qualify arbitrary larger modules.
No power-loss, latency, or secure-erase qualification is claimed. The initial
compile-only capture is
`../../../maia-rtos-recovery/maia-kv-device-wrapper-assembly-20261122/`.
The minimal control and operation sources are in `../../tests/hardware/`.

### MaiaKV wrapper compile and run — clean Tab5 image, 2026-11-22

The on-device stall was reproduced after parsing and at the final function
output: the assembly stream had reached 4,082 bytes, with 22.5 KiB total heap
free but no available 8 KiB contiguous block. The shell stack had over 11 KiB
of remaining guard margin, so increasing stack was not the fix. Redistributing
the static L2 pool/task-stack budget to a 49 KiB heap and 16 KiB shell stack
provided the required contiguous allocation; the small-shell/telemetry boot
self-test and the actual wrapper run both passed.

On the Tab5 over USB, the original
`maia_kv_wrapper_compile_probe.ms` (`import maia.kv`, `kv.contains`,
`isError()`, and `return 42 + r.value()`) compiled, assembled, and executed.
The loader reported `Module returned 42 (0x2A)`. This was repeated on the
uninstrumented image with SHA-256
`1d1f83ca2ed12e1fb969f1ff6e1a3e99aea8323e4fa2c3605afd4ab8f38b439c`.
`make -C maiascript test` passed 33/33 compiler/emulator cases and the
AST-lifetime/repeated-parse checks; `make -C assembler test` passed 21/21
disassembly tests and assembled all 6/6 positive sources.

The protected runner reported `probe_pass=true` and `restore_verified=true`,
restored the original application with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`, and
the shell removed `/sd/kv_device_probe.ms` and its `.mobj`. Capture and restore
report: `../../../maia-rtos-recovery/maia-kv-device-original-clean-heap49-20261122/`.
This resolves UQ-018 for the tested wrapper; broader module-size limits,
power-loss recovery, latency, and secure erase remain unqualified.

The library path `/sd/lib/maia/kv.ms` was then read through the
`MaiaSerialClient` transfer implementation in `tools/maia-cli/maia.py`. The
file already existed, so it was not overwritten. A full 1,259-byte pullback
matched the workspace source exactly (SHA-256
`2ac4734b6bb1cea998fa5b49f1f742d0dee04ab341f80dba388ad2a35e8e60e0`).
The protected session restored and hash-verified the original app; report:
`../../../maia-rtos-recovery/maia-kv-push-library-client-heap49-retry-20261122/`.

### Native desktop stack correction and visual startup — 2026-11-25

The P4 product image was rebuilt with the native loader fix and passed the
structural image validator (five segments, 889,216 bytes). Three focused host
tests passed: `legacy_host_compat_test`, `elf_loader_context_test`, and
`elf_loader_context_no_tls_test`.

The USB-only visual runner uploaded the rebuilt
`desktop.mobj` (27,180 bytes; SHA-256
`c6818372711b42925266ac5d3881e41c9a0a8c79ca7d063a5b2ab6ec1c21b7e4`) to a
temporary SD path and ran it for 60 seconds. The final report has
`probe_pass=true`, `fatal=false`, and `restore_verified=true`. The owner
confirmed the desktop elements were visible and stable. The temporary module
was removed; the restored application SHA-256 is
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Product image SHA-256:
`6c329335bd2dd0ae6a743b5842129ccc838be400c633ba8402856a4ee3493d6c`.

The first attempt after making the legacy scope conditional still faulted in
`send_command`; its capture is retained and restoration was verified. The
final change also removes one 256-byte local section-offset table by reusing
the address table between layout and relocation. Disassembly of the final ELF
shows a 1,648-byte loader stack frame; this is not a measurement of total
remaining stack margin or high-water usage. The final capture is at
`../../../maia-rtos-recovery/native-tab5-desktop-native-visual-probe-20261125-05/`;
the earlier fault is at
`../../../maia-rtos-recovery/native-tab5-desktop-native-visual-probe-20261125-04/`.
### Desktop app launch and return — 2026-11-25

A second USB-only probe uploaded `desktop.mobj` to the temporary path
`/sd/desktop-interaction-probe-20261125-06.mobj` and ran it for 120 seconds.
The report records `probe_pass=true`, `fatal=false`, `runelf_started=true`,
`active_until_reset=true`, and `restore_verified=true`. The host transcript
records removal of the temporary module and successful probe completion. The
restored app hash is again
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

During the observation window, the owner confirmed that touching the Banner
icon opened the app and that it returned to the desktop. This validates the
touch-to-launch-and-return flow for Banner only, on the tested warm boot path.
Other app launches, keyboard shortcuts, cold boot, and stack high-water margin
remain unverified. Capture:
`../../../maia-rtos-recovery/native-tab5-desktop-interaction-probe-20261125-06/`.

### Files input, VFS listing, and loader timing — 2026-11-26

The product shell now normalizes the A164 keyboard's ANSI arrow sequences for
MNM modules while preserving raw shell input. Focused host tests
(`native_shell_display_test`, `elf_loader_context_test`) passed, and the Files
module compiled as a RV32IMAF relocatable ELF.

On the Tab5, direct execution of `/sd/apps/files.mobj` loaded a 19,708-byte
module. Diagnostic timing was 187,434 us for validation and 16,745,886 us for
load/relocation. The MaiaVFS direct-directory path listed `/sd` (74 entries)
in 130–137 ms and `/sd/DCIM` (2 entries) in 59,338 us. The earlier `/sd`
listing through per-entry `stat` took about 4.35 s. The owner confirmed that
the up/down arrows did not close Files and that X closed it normally; the
module returned code 0. The runner reports `probe_pass=false` for this
interaction because the app returned before the requested 120-second window,
but it observed no fatal and verified restoration.
The owner described the observed response time as similar to the reference
desktop app and later confirmed that response time was normal and the arrows
were working.

The first diagnostic image kept a 512-byte read cache in `cmd_runelf`'s task
stack and produced `MAIA_STACK_FAULT reason=1` with `sp=0x4ff0ca30`, below the
shell stack base at `0x4ff0cb10`. The cache was moved to static storage. The
rebuilt diagnostic image kept the desktop alive for 120 seconds without a
fatal. Its desktop loader still measured 25,051,883 us; the Files loader and
remaining module-load latency therefore still need optimization. During that
diagnostic desktop probe, the owner could not open Files before the runner's
automatic reset; the later production probe confirmed that launch path.

The final diagnostic image SHA-256 was
`c8b1b52bcec92b6354f2be7d74a4b234144574c789c2546de4aaa5000a5090db`.
All probes restored the original app; the verified app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Captures:
[desktop stack-fault attempt](../../../maia-rtos-recovery/native-tab5-desktop-files-fastinput-probe-02/),
[desktop stable run](../../../maia-rtos-recovery/native-tab5-desktop-files-fastinput-probe-03/),
[Files direct baseline](../../../maia-rtos-recovery/native-tab5-files-direct-probe-01/),
[Files direct interaction](../../../maia-rtos-recovery/native-tab5-files-direct-probe-02/).

After the device probes, the production image was rebuilt with
`MAIA_DIAGNOSTIC_MODULE_TIMING=OFF`. Structural validation passed with five
segments; the 889,888-byte image SHA-256 is
`b0337655064a6a6271cdb12a2fed73dac25446317f9facb6dbe25fc6ddb2a7ee`.

A [USB-only production probe](../../../maia-rtos-recovery/native-tab5-desktop-files-production-20261126-01/report.json)
ran the installed desktop with this image. The desktop stayed active until
reset, no fatal marker was reported, and the original factory app was restored
with the same verified SHA-256 (`probe_pass=true`, `restore_verified=true`).
The owner confirmed that Files opened from its desktop icon in about 15 s.
After opening, entering `/sd/apps` was nearly instantaneous, up/down arrows
worked, and clicking X returned immediately to the desktop. These are the
owner's observations; the non-instrumented serial log confirms desktop
execution but does not record the navigation or break down launch time.

### HP core 1 startup reference — 2026-11-26

The isolated probe does not enable the single-core scheduler/trap metadata on
core 1. The source protocol and subsequent target evidence are recorded below.
Pinned primary source: ESP-IDF v5.4.2 local HEAD
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` (the files below have no local diff).

- [cpu_start.c, start_other_core](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_system/port/cpu_start.c#L293):
  unstall core 1, enable its clock, release global reset, then publish the entry
  via `ets_set_appcpu_boot_addr`. `call_start_cpu1` clears that boot address.
- [cpu_utility_ll.h, unstall](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/cpu_utility_ll.h#L43):
  PMU core-1 stall code `0xff`, with core-stalled status checked before proceeding.
- [hp_sys_clkrst_reg.h, SOC_CLK_CTRL0 and HP_RST_EN0](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h#L144):
  clock register `0x500e6014`, core-1 clock bit 4; reset register `0x500e60c0`,
  core-1 global-reset bit 8.
- [pmu_reg.h, CPU_SW_STALL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/pmu_reg.h#L4718):
  core-1 stall code is bits 23:16 at PMU + `0x200` (`0x50115200`).
- [hp_system_reg.h, CPU_CORESTALLED_ST](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_system_reg.h#L359):
  core-1 stalled status is bit 1 at HP_SYS + `0x64` (`0x500e5064`).
- [lp_system_reg.h, BOOT_ADDR_HP_CORE1](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/lp_system_reg.h#L827):
  full-width boot mailbox at LP_SYS + `0x164` (`0x50110164`).
  Base addresses come from the same revision's
  [reg_base.h](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h).
  The local official `esp-rom-elfs/20241011/esp32p4_rev0_rom.elf` independently
  disassembles `ets_set_appcpu_boot_addr` at `0x4fc05640` as a store to this
  address (ROM jump-table entry `0x4fc000a8`). This checks the published API;
  actual rev-v1.3 startup still requires target evidence.

The probe adapts only that register protocol, preserving Apache-2.0 attribution;
no vendor header, FreeRTOS scheduler, or ESP-IDF runtime is linked. The secondary
entry and worker must reside in the already qualified low-SRAM window so the
probe does not assume core-1 flash/PSRAM cache setup. Shared aligned 32-bit words
use release/acquire ordering; the existing single-core drivers stay unused.

The first protected flash run returned `MAIA_CORE1_BUSY` before writes:
`clock=e6dfb7ff reset=38000040 stall=00ff0000 boot=00000000`.
It reported no fatal and restored the original app with hash verification.
The initial diagnostic guard incorrectly rejected an already clocked,
reset-released secondary; the vendor startup explicitly permits that state.
The corrected guard rejects a nonzero boot mailbox and restricts use to initial
boot while ROM still owns the secondary, not runtime takeover. Capture:
`../../../maia-rtos-recovery/native-tab5-core1-startup-20261126-01/`.

The corrected isolated image ran twice on the rev-v1.3 Tab5 over the existing
USB cable. Each boot produced:

```text
CORE1 result=00000000 completed=00000005 hart=00000001 sp=4ff00510 rounds=00000400 cause=00000000 pc=00000000
CORE1_INITIAL clock=e6dfb7ff reset=38000040 stall=00ff0000 boot=00000000
MAIA_NATIVE_CORE1_PASS
```

Each round publishes a distinct payload using a release command, checks the
core-1-transformed result after an acquire acknowledgement, then proceeds.
The final stop acknowledgement is accepted only with state 2 and intact stack
guard. The dedicated secondary code (including its fault sink) occupies a
256-byte SRAM section at `0x4ff00000`; the stack is at `0x4ff00110` and the
mailbox at `0x4ff00510`. The worker does not call any function or access
flash/PSRAM and does not use floating-point instructions. No core-1 interrupt,
scheduler, TLS, cache behavior or driver concurrency is qualified by this test.
The stack pointer and guard are checked; this assembly worker has no C call
frames, so it does not qualify future task-stack requirements.

The [protected runner report](../../../maia-rtos-recovery/native-tab5-core1-startup-20261126-02/report.json)
records two boots with `marker=true`, `fatal=false`, `probe_pass=true` and
`restore_verified=true`. Probe SHA-256:
`e699a73d179343c42b0454cbc374fc9598ee4b069a65a76a7a76d6061bff99a3`.
Restored original app SHA-256:
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Only the app region was temporarily flashed; bootloader, partitions and SD
contents were not written. Procedure:

```sh
cmake --build <p4-build> --target maia_core1_probe_image maia_f0_flash_probe_image -j 8
<idf-python> tests/hardware/run_f0_flash_probe.py \
  --image <p4-build>/maia_core1_probe.bin --out <new-recovery-directory> \
  --port /dev/cu.usbmodem1301 --marker MAIA_NATIVE_CORE1_PASS \
  --capture-seconds 15 --boots 2
```

Host validation on macOS: build `core1_start_test`, then
`ctest --test-dir <host-build> --output-on-failure -R '^(core1_start_test|native_probe_gate|f0_flash_runner_test)$'`
passed 3/3. The new host test covers wrong context, occupied boot mailbox,
already-clocked startup, dropped writes, stuck unstall, boot/round/stop
timeouts, fault reporting, wrong hart/SP, uncleared ROM mailbox, corrupt
results, wrong stop state, guard damage, and rejection of retries.
The same C test passed under host ASan/UBSan, and the public header passed a
C++11 syntax check. The isolated ELF has no undefined symbols and no symbols
matching the checked `FreeRTOS|xTask|vTask|esp_` runtime-name patterns; this
supports, but is not by itself a complete dependency audit.
Both isolated flash images passed the existing image validator. Rebuilding the
product with the pre-existing working-tree Files changes retained its exact
pre-probe SHA-256
`b0337655064a6a6271cdb12a2fed73dac25446317f9facb6dbe25fc6ddb2a7ee`.
No product performance improvement is claimed; IPI and per-core interrupt
state are the next independent gate.

## HP core 1 online in the product firmware — 2026-11-26

`maia_m0` (flash-XIP product, `MAIA_PRODUCT_CORE1=1`) calls
`maia_esp32p4_core1_start()` from `maia_boot_main` before any IRQ is enabled.
It reuses the probe's register protocol and SRAM worker; after 64 verified
exchanges the worker stays online, increments `heartbeat` and services the
mailbox (no park). `maia_esp32p4_core1_ping()` performs one bounded exchange
from any core-0 task, rejects concurrent callers and marks core 1 offline on
timeout/fault. Worker code lives in `.maia_core1` inside the `flash_iram`
segment (5 LOAD segments retained); the unused worker stack was reduced to
64 bytes so SRAM ends exactly at `__stack_top = 0x4ff28000` (zero margin).

Image SHA-256: `c591af64680bb191bbfedc7f43967b08fcf75f6ab56c840f5777c90aa667d381`.

Host: `core1_start_test` (probe + start/ping, timeout/fault/verify/busy paths)
passed natively and under ASan/UBSan; focused CTest 5/5.

Tab5 rev-v1.3 over USB only:
- `native-tab5-core1-product-20261126-01` (`run_f0_flash_probe.py --boots 2
  --marker "Cores: 2 online" --input-marker "msh> "`, input `smp` ×3 +
  `cpuinfo`): both boots printed `[F9] MAIA_CORE1_ONLINE hart=1
  sp=0x4FF1DA50 rounds=64`; every `smp` returned `result=0` with heartbeat
  advancing (e.g. 988174 → 1161297 → 1346157); `probe_pass=true`, no fatal,
  `restore_verified=true`, restored app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
- `native-tab5-core1-desktop-20261126-01` (`run_mnm_visual_app_probe_usb.py
  --app /sd/desktop.mobj --observe-seconds 120`): core 1 online, desktop
  stayed up 120 s, `probe_pass=true`, no fatal, `restore_verified=true`.

Limits: core 1 runs no scheduler, libc, TLS, drivers, flash or PSRAM code and
there is no IPI, so no performance improvement is claimed.

## Product heap expanded to ~256 KiB (high L2MEM + reclaimed bootloader SRAM) — 2026-11-26

`maia_m0` with `MAIA_PRODUCT_HIGH_SRAM=ON` (default): shell/LCD/terminal/touch
stacks live in NOLOAD `.maia_high_bss` (`0x4FF40000`, 46 KiB, zeroed by
`start.S` after checking `CACHE_L2_CACHE_CACHESIZE_CONF_REG 0x3FF10278` is
128 or 256 KiB). Heap = low pool 78,848 B + reclaimed 2nd-stage bootloader
area `0x4FF28000..0x4FF3AFC0` (77,760 B) + `.maia_high_heap`
`0x4FF4B800..0x4FF65800` (106,496 B) = 263,044 B. The image keeps 5 LOAD
segments; high sections are `:NONE`.

Before adding the high region the boot writes `li a0,0x5A; ret`, calls
`maia_esp32p4_cache_sync_code`, `fence.i`, and executes it. Without the L1D
writeback the first attempt (`native-tab5-sram-heap256-20261126-01`) trapped
with Illegal instruction at `PC=0x4ff4b802`, `MCAUSE=0x30000002`, so the
bootloader PMP does allow execution there and the cause was cache coherence.

Image SHA-256: `6b7ed1442f2d5a07f4e2f86aa65b68ff0fa4cef4bd093e269a90b849f10e1587`.

Tab5 over USB only (outputs in `maia-rtos-runs/`):
- `native-tab5-sram-heap256-20261126-02` (`--boots 2`, input `mem`, `smp`,
  `cpuinfo`): both boots printed `[F1] Heap += bootloader SRAM 0x4FF28000
  bytes=77760` and `[F1] Heap += high SRAM 0x4FF4B800 bytes=106496`; `mem`
  total=263044 B; core 1 online, `smp` result=0; `probe_pass=true`,
  `restore_verified=true`.
- `native-tab5-sram-heap256-desktop-20261126-01` (desktop 120 s):
  `probe_pass=true`, no fatal, `restore_verified=true`.
- Files alone 60 s passed on the intermediate image (reclaim only).
- Control `native-tab5-control-files-desktop-20261126-01` (build with
  `MAIA_PRODUCT_HIGH_SRAM=OFF`, SHA `4d3e23e5…06ac`): Files then desktop in the
  same session fails with `Native graphics transaction failed`, the same as the new
  image, so this is pre-existing. Restored and verified.

Incident: an earlier run (`native-tab5-sram-expand-desktop-20261126-03`) died
because the host disk was full (`ENOSPC`) and left the probe image on the
device. The factory app was restored manually with `esptool write_flash
0x10000` and verified by a full readback (SHA-256 `08cee753…bc06`). Run outputs
now go to the external SSD.

Host: focused CTest 4/4 passed.

## Native PSRAM X8 adoption after warm reset — 2026-11-26

Root cause of the former "Files then desktop" failure: the visual runner resets
by RTS between apps; the powered AP HEX device keeps MR8=0x0B (X8) from the
previous native boot, and `maia_esp32p4_psram_x8_mode(0)` required 0x4B (X16,
IDF state), returning BUSY. Diagnostic run `native-tab5-psram-warm-diag-20261126-03`:
boot 1 (after IDF) passed; boot 2 read MR0=0x8D30, MR2=0xA0DF, MR4=0x20,
MR8=0x0B and failed x8_mode with 0xFFFFFFFB.

Fix: `x8_mode(0)` adopts an already-X8 device only if the full X8 profile
matches and an MR8 reread is 0x0B (`stage=4`, no writes); otherwise BUSY as
before. The product prints MR0/2/4/8 on failure. Host test `psram_array_test`
covers adoption and rejection of a mismatched profile (PSRAM CTest 18/18).

Tab5 over USB only:
- `native-tab5-psram-warm-fix-20261126-01` (`--boots 4`): all four boots
  reached `Native LCD service ready`; boot 1 x8 stage=3, boots 2–4 stage=4;
  `probe_pass=true`, `restore_verified=true`.
- `native-tab5-files-desktop-psramfix-20261126-01` (image SHA
  `be305dd4…f7d1c`): `/sd/apps/files.mobj` then `/sd/desktop.mobj` in the
  same session, 40 s each: both `APP_STAGE_PASS`; restored and verified.

Cold boot still pending.

## Fast `.mobj` loading (whole-file read + reader release hook) — 2026-11-26

Timing build (`MAIA_DIAGNOSTIC_MODULE_TIMING=ON`, `maia-rtos-runs/build-p4-timing`):
- Before, `native-tab5-loader-timing-20261126-01`: Files validation=183481 us,
  load-relocate=16755724 us; desktop validation=206019 us,
  load-relocate=24941228 us.
- After, `native-tab5-loader-timing-20261126-02`: Files validation=565 us,
  load-relocate=9189 us; desktop validation=588 us, load-relocate=12402 us.

Cause: `runelf` streamed through a single 512-byte page cache while relocation
reads headers, symbols and strings at random offsets. Fix: `runelf` reads the
whole module into the heap (falling back to the paged reader on allocation
failure); new optional `elf_reader_t.release` is called by the loader after
relocation and before execution, freeing the buffer while the module runs.
Host: loader/shell CTest 7/7 (`elf_loader_context_test` asserts no release on
a failed load).

Product image (SHA `69b8b471…8f23`), `native-tab5-desktop-fastload-20261126-02`:
desktop 120 s, `probe_pass=true`, `restore_verified=true`; owner opened Files
and other apps from the desktop: fast and working. MaiaScript calculator
drawing still slow.


## Dirty-box framebuffer preserve and MaiaScript fs imports — 2026-11-26

- `native-tab5-desktop-dirtybox-20261126-01` (SHA `3b06688f…1e91`): desktop 120 s, `probe_pass=true`, `restore_verified=true`;
  owner: calculator fast as reference; Notes crashed to cyan.
- `native-tab5-notes-direct-20261126-01`: loader warnings `Unresolved external symbol 'host_fs_*'` — root cause.
- `native-tab5-notes-fsimports-20261126-01` (SHA `e8d79691…ac85`): Notes loads with no unresolved symbols.
- `native-tab5-desktop-fsimports-20261126-01`: desktop 120 s; owner: Notes, calculator, Files and Terminal all working.

## SMP scheduler on both HP cores — 2026-11-26

Image built from `build-p4-threads` with `MAIA_PRODUCT_SMP=ON` and shell affinity 2. Runs are in `maia-rtos-runs/`.

- `smp-2-181407`: `smp` reports `scheduler cores=0x3` and `shell runs on core 1`. `ps` shows `lcd` RUN on CPU 0 and `maia_shell` RUN on CPU 1 at the same time. `ipi1` grows at about 1 kHz.
- `smp-3-181542`: a KV module on core 1 returned `IO_ERROR`, because `valid_buffer` only accepted low SRAM (task stacks are now in high SRAM). Fixed by widening the range to `0x4FF00000..0x4FF80000`.
- `smp-4-181718` and `smp-5-*`: the KV module (8× set/contains, then delete) returns 0 twice. Counters show `freezes=234 migrations=234`, and the shell is back on core 1 afterwards.
- `smp-desktop-182005` and `smp-desktop2-200302`: the USB-Serial/JTAG link dropped during `write_flash`, which left a partially written app (black screen). The reference was rewritten manually with hash `08cee753…` verified. `run_f0_flash_probe.py` now retries `write_flash` up to 3 times.
- `smp-desktop3-200439`: desktop ran 120 s with `probe_pass=true` and `restore_verified=true`. Owner checked Files, Notes and the calculator: all working, but MaiaScript apps are "a bit slower" than the reference.
- Host CTest: 112/112, including the new `scheduler_smp_test`.

## Direct scanout drawing — 2026-11-26

- Image SHA `c8186f46…5836` (`build-p4-threads`, SMP on, shell affinity 2).
- `direct-lcd-202118`: boot OK, `probe_pass=true`, `restore_verified=true`. Nobody was watching the screen.
- `direct-lcd-211624`: desktop ran 120 s, `probe_pass=true`, `restore_verified=true`. Owner: "Está excelente! Parece mais rápido para carregar os apps." The calculator buttons, Files scrolling and the other apps now match the reference.
- Host CTest: 112/112.

## Ten-minute SMP driver stress — 2026-11-26

- `smp-driver-stress-20261126-retry-212721`, image SHA
  `c8186f46…5836`: `probe_pass=true`, `restore_verified=true`, no fatal boot.
- Native ST7121 service reported ready. MaiaScript ran on the shell-affined
  core 1 for 600 s while LCD/DMA scanout continued; each iteration exercised
  read-only KV lookup, SD stat, direct RGB565 drawing/flush, and a 1 ms yield;
  `/sd` directory enumeration ran every 16 iterations.
- 3,703 iterations, 19 progress checkpoints, `MAIA_SMP_STRESS_PASS`, module
  exit code 0. Temporary module removed. No KV/SD writes were performed.
- Initial probe incorrectly treated legacy module `touch_poll` returning `-1`
  as a driver failure; the native shell host does not expose that legacy input
  API. The corrected probe checks the native ST7121-ready boot marker instead.
- Host runner test passed; full CTest: 112/112.

## Native USB mass-storage service — 2026-12-01

- Product HCD (`soc/espressif/esp32p4/soc_usb_host.c`, descriptor DMA in high
  SRAM at `0x4FF66000`), MSC Bulk-Only layer (`drivers/usb/usb_msc.c`) and the
  Tab5 `usb_storage` task (polling 250 ms, hot-plug, `/usb` on FatFs pdrv 1).
  No FreeRTOS/ESP-IDF code in the path.
- Device: SanDisk `0781:55b1` (older notes wrote `0781:b155`, bytes swapped),
  High Speed, 488,914,944 blocks.
- `tab5-usb-service-20261201-01`: `/usb` mounted at boot and listed; 67 MSC
  commands, 0 failures; `probe_pass=true`, `restore_verified=true`.
- `tab5-usb-service-write-20261201-01` (before fix): `write` could not open,
  `cp` lost the last 44 bytes yet reported success, `rm` failed; 8 HCD
  timeouts. Cause: the CSW after WRITE was read with the 1 s command timeout
  while the stick was still programming flash. Fix: `read_csw` takes the
  command's own timeout, data timeout 10 s; shell `cp`/`write` check
  `fclose`/`ferror`. Host regression with delayed CSW fails before / passes
  after; host CTest 116/116 (ASan).
- `tab5-usb-service-write-20261201-02` (after fix): `write`+`cat`; `cp` of
  384,044 B WAV and 1,843,266 B BMP to `/usb`; `umount` → `usb rescan` →
  remounted with content persisted; BMP copied back to `/sd` with the right
  size; test files removed. 3,708 MSC commands, 0 failures, 0 timeouts;
  `restore_verified=true`.
- `tab5-usb-final-smoke-20261201` (image SHA `dd4e1d24…a8d0`): 2 boots, `/usb`
  listed in both, chime completed in both, original firmware restored/verified.
- Boot chime `stage=5, I2S error=4` seen in 1/3 boots of
  `tab5-usb-chime-boots-20261201`; the control image without the
  `usb_storage` task (`tab5-nousb-chime-boots-20261201`) also failed 1/3, so
  the failure predates USB and is tracked under audio pending items.
- Not tested: physical hot removal/reinsertion; the `13fe:6000` no-media state
  did not occur in these runs.
- Source SHA-256: `usb_msc.c` `12aa5937…60b9`, `soc_usb_host.c`
  `ea47a445…7573`, `usb_storage.c` `c276ead7…73ab90`.
- Logs: Copilot session `files/` folder (names above).

## C6 SDIO link and esp_hosted handshake — 2026-12-01

- Native slot-1 SDIO host `boards/m5stack/tab5/sdio_c6.c` (GPIO matrix
  CLK12/CMD13/D0-D3 11..8, C6 reset GPIO15; D3 held high until 4-bit mode),
  polled IDMAC with a 2,176-byte heap buffer. Slot 0 and slot 1 share the host
  through `maia_tab5_sdmmc_bus_acquire/release`; slot-0 requests now wait up to
  2 s instead of returning BUSY (host build keeps the BUSY semantics, CTest
  116/116 ASan).
- `tab5-c6-sdio-probe-1`: CMD5 OCR `0xA0FFFF00` (1 function), RCA 1, CCCR rev
  `0x32`, card cap `0x17`, 4-bit bus, 16 MHz; slave TOKEN `0x00140000`
  (20 RX buffers). Two packets received, reported as checksum mismatches.
- `tab5-c6-sdio-probe-2` (hex dump): payloads were intact; the slave leaves
  the checksum field 0 because its capability byte `0x0D` lacks
  CHECKSUM_ENABLED (bit 7). Packets: PRIV INIT event (chip `0x0D`, RX queue
  20) and SERIAL `RPCEvt` (ESPInit).
- `tab5-c6-sdio-probe-3`: checksum verified only when advertised; INIT parsed,
  host config (PRIV event `0x22`, 5 TLVs) sent, then SERIAL packet of 20 B
  received; `ls /sd` listed the card concurrently; `probe_pass=true`,
  `restore_verified=true`. Image SHA `2beb4099…4a71`.
- Source SHA-256: `sdio_c6.c` `b4b24a62…c027`, `c6_link.c` `4117a217…f236`.
- Logs: Copilot session `files/` folder (names above).

## C6 SDIO bounded transport — 2026-12-03

- Added four-entry RX/TX frame queues (payload up to 1,524 B), copy-based
  `maia_tab5_c6_send`/`maia_tab5_c6_receive` APIs, frame header parsing,
  conditional checksum validation and START/STOP throttle handling.
- `tab5-c6-transport-20261203-02`: device received and queued PRIV INIT
  (`if=5 len=14 type=0x33`) and SERIAL `RPCEvt` (`if=3 len=20`). INIT/host
  config handshake remained successful; `/sd` listed while the link was active.
  The generic queued-TX API is implemented and builds, but has not yet been
  exercised by a Wi-Fi/RPC caller; only the startup host-config packet was sent.
  The SDMMC SDIO interrupt latch is sampled every 10 ms and slave status is
  polled every 100 ms as a fallback; CPU interrupt routing/kernel handler is
  not implemented yet.
- Product build passed; host CTest 116/116 passed. Protected runner:
  `probe_pass=true`, `restore_verified=true`.
- Image SHA-256 `9691ae85…02f2`; source `c6_link.c` SHA-256
  `1eb187c5…225c7`.
- Logs: Copilot session `files/` folder (`tab5-c6-transport-20261203-02`).

## C6 SDIO IRQ encaminhada ao kernel — 2026-12-03

- Implementada a rota core-0 da fonte SDIO do ESP32-P4 (fonte 23) para uma
  linha CLIC disponível; a seleção verifica rotas e linhas já ocupadas, em
  particular a linha dinâmica do LCD.
- O handler desabilita temporariamente sua linha CLIC, reconhece o latch
  SDIO e notifica `c6_link`. A tarefa drena o status/pacotes do slave e rearma
  a linha. A espera usa notificações do kernel, com polling de status a cada
  100 ms como contingência.
- Testes host `tab5_sdio_irq_test` e `dw_dma_irq_test`: passaram (2/2). Build
  bare-metal `maia_m0.elf`: passou.
- Não houve gravação nem boot de teste no Tab5 nesta etapa. A IRQ física não
  está validada; manter o fallback até esse teste.

## Cliente RPC Wi-Fi do C6 — 2026-12-03

- Implementado `c6_rpc.c`, consumidor síncrono serializado do canal RPC de
  `esp_hosted`: framing TLV `RPCRsp`/`RPCEvt`, protobuf limitado a Wi-Fi init,
  modo STA, start, scan, configuração/conexão STA e disconnect; respostas
  exigem ID esperado e UID correspondente. Eventos ESPInit e ScanDone são
  consumidos durante as chamadas; eventos STA conectado/desconectado são
  processados no RX SDIO, sem depender de chamadas RPC ou roubar pacotes da
  fila compartilhada. O status reporta
  connecting/associated/disconnected e explicita que IPv4 requer DHCP.
- `wifi connect` codifica a configuração STA exigida pelo firmware remoto,
  incluindo os subcampos `threshold` e `pmf_cfg`; senha não é exibida no status.
  A validação host cobre a configuração aninhada, eventos durante conexão e
  evento STA assíncrono sem enfileiramento.
  `tab5_c6_rpc_test` passou com ASan/UBSan e o build bare-metal
  `maia_m0_image` passou.
- A configuração de init segue os defaults do componente `esp_wifi_remote`
  versionado em `platforms/tab5/managed_components`; o scan solicita registros
  ativos e limita a saída a 12 redes para caber no transporte SDIO.
- `tab5_c6_rpc_test`: passou, cobrindo bytes/valores dos pedidos, rejeição de
  resposta com UID divergente, evento de scan, sanitização de SSID e rejeição de TLV
  malformado, resposta sem `resp=0` (valor protobuf padrão) e status remoto não
  zero. Build bare-metal `maia_m0_image`: passou.
- No primeiro boot de teste, o C6 respondeu `wifi_init` com `resp=0` omitido,
  conforme protobuf; o parser o tratava como erro por exigir o campo. A leitura
  foi corrigida para assumir zero quando o campo escalar não está presente.

## C6 Wi-Fi scan físico — 2026-12-03

- `wifi scan` encontrou 16 redes; 12 foram exibidas pelo limite de saída.
  `wifi status` confirmou `C6 link: ready`, `Wi-Fi RPC: initialized` e status
  remoto 0. Sem fatal no boot.
- O runner protegido confirmou `probe_pass=true` e `restore_verified=true`;
  imagem original do app salva com 2.093.696 bytes e hash verificado. [Log](../../../maia-rtos-recovery/native-c6-wifi-rpc-fixed-20261203/probe-boot-1.log)
  · [relatório](../../../maia-rtos-recovery/native-c6-wifi-rpc-fixed-20261203/report.json).
- Uma mensagem `[C6] malformed RX stream` foi registrada durante o scan, mas
  os resultados chegaram completos e o estado RPC permaneceu inicializado.
  Os bytes mostraram que o parser arredondava o tamanho do quadro para 4 bytes,
  enquanto o `esp_hosted` concatena quadros usando exatamente `len + offset`.
- O parser agora avança pelo tamanho exato e retém fragmentos incompletos entre
  leituras SDIO. Em nova execução protegida, o scan encontrou 21 redes (12
  exibidas), sem warning de framing; `wifi status` confirmou RPC inicializado.
  [Log final](../../../maia-rtos-recovery/native-c6-wifi-carry-fixed-20261203/probe-boot-1.log)
  · [relatório](../../../maia-rtos-recovery/native-c6-wifi-carry-fixed-20261203/report.json).
- Após integrar o callback de eventos STA no RX do C6, novo smoke test protegido
  inicializou o link, encontrou 12 redes e confirmou `wifi status` com RPC pronto
  e STA desconectada. Não houve fatal. O runner salvou 3 MiB da região de app,
  gravou a imagem MaiaRTOS e restaurou a região; o hash lido após a restauração
  correspondeu ao backup, e o boot original foi confirmado.
  [Relatório](../../../maia-rtos-recovery/native-c6-wifi-event-dispatch-20261203/report.json).
- Não houve teste físico de conexão/autenticação nesta etapa. O dispatcher STA
  é executado pelo callback no serviço RX SDIO. Também não se validou a IRQ
  SDIO física; o fallback de
  polling permanece. DHCP e DNS não estão implementados, portanto endereço IPv4
  e acesso IP ainda não são suportados pelo MaiaRTOS nativo.

## C6 STA RX interface reference — 2026-12-03

This is a source-backed protocol correction, not a new hardware test. The
configured esp-hosted-mcu component is version 1.4.0, pinned in
`platforms/tab5/managed_components/espressif__esp_hosted/idf_component.yml`
to commit `6040085eefe908de68fcd3438bf10b8ecd6de0c6`. At that revision,
[`esp_hosted_interface.h`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/common/esp_hosted_interface.h#L14-L22)
orders `ESP_INVALID_IF` as 0 and `ESP_STA_IF` as 1;
[`app_main.c`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/slave/main/app_main.c#L226-L245)
sets the STA RX callback's interface to `ESP_STA_IF`, and
[`sdio_slave_api.c`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/slave/main/sdio_slave_api.c#L449-L456)
copies that value into `esp_payload_header.if_type`. The host SDIO dispatcher
routes STA/AP packet types to their interface callback at
[`sdio_drv.c`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/host/drivers/transport/sdio/sdio_drv.c#L965-L985).

For the packet format, ESP-IDF v5.4.2 commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`'s
[`wlanif_input`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_netif/lwip/netif/wlanif.c#L146-L179)
wraps the received buffer as a pbuf and passes it to `netif->input` as a full
packet. This supports routing the STA payload to an Ethernet netif; it does not
prove that a connected physical Tab5 delivered a frame through this path.
Existing Tab5 scans ran with STA disconnected. Capturing and validating the
first real STA RX packet remains open under
[OPEN_QUESTIONS.md](OPEN_QUESTIONS.md).

The same esp-hosted-mcu revision defines `GetMACAddress` request/response IDs
257/513 and the protobuf fields: request `mode` is field 1; response `mac`
bytes are field 1 and `resp` status is field 2. The
[pinned RPC schema](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/common/proto/esp_hosted_rpc.proto#L980-L986)
and [C6 handler](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/slave/main/slave_control.c#L253-L264)
show the request mode passed to `esp_wifi_get_mac` and the response carrying
the returned MAC. This is source-level protocol evidence; a physical MAC query
is recorded separately below.

## Tab5 native STA MAC query — 2026-12-04

The native shell's `wifi mac` queries the ESP32-C6 STA address through the
`GetMACAddress` RPC on SDIO, using the pinned schema and handler above. It
does not associate with a network. There was no change to C6 firmware, the
RNG/ADC configuration, or the IP stack.

On the Tab5 with the P4 v1.3, the protected flash runner observed `wifi mac
extra` return `Usage: wifi mac` and two `wifi mac` calls return the same
nonzero, unicast six-byte address. `wifi status` reported link ready, RPC
initialized, STA disconnected and remote status 0. No native fatal marker
was captured. The runner verified the hash of the restored factory app and
captured its boot to `m5stack_tab5` and `msh>`. The capture does not validate
association, physical STA frame delivery or IP. The device address is omitted
from this ledger.
[Recovery report](../../../maia-rtos-recovery/native-c6-sta-mac-20261204/report.json).

Reproduce on macOS with ESP RISC-V GCC 14.2.0 and esptool 4.12.0:

```sh
toolenv="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin"
cmake -S . -B /tmp/maia-c6-sta-mac-p4 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_ESPTOOL_EXECUTABLE="$toolenv/esptool.py"
cmake --build /tmp/maia-c6-sta-mac-p4 --target maia_m0_image -j8
"$toolenv/python" -B tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 --image /tmp/maia-c6-sta-mac-p4/maia_m0.bin \
  --out ../maia-rtos-recovery/native-c6-sta-mac-repro --backup-size 0x300000 \
  --capture-seconds 35 --marker 'STA MAC:' --input-marker 'msh>' \
  --input-hex "$(printf 'wifi mac extra\nwifi mac\nwifi mac\nwifi status\n' | xxd -p -c 256)" \
  --input-line-delay 2 --observe-seconds 8
```

In addition to `probe_pass` and `restore_verified`, check the ordered serial
results above (the runner's success marker alone checks only the first MAC
reply) and confirm that `restore-boot.log` reaches the original shell.

### Private STA association test — RUN, association FAILED (AP handshake)

The native P4 RPC request leaves `wifi_init_config.nvs_enable` false so it
does not request Wi-Fi persistence on the C6. The pinned ESP-Hosted MCU 1.4.0
[protobuf schema](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/common/proto/esp_hosted_rpc.proto#L574)
defines field 11 as the Wi-Fi NVS enable flag; the
[slave handler](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/slave/main/slave_control.c#L737-L755)
copies it into the ESP-IDF init config. This is source and host-test evidence,
not a physical check of C6 NVS. No C6 firmware change is required.

From the repository root in an interactive local terminal, with no other
serial monitor attached, build the P4 image and use a fresh recovery output
directory:

```sh
toolenv="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin"
cmake -S . -B /tmp/maia-c6-sta-private-p4 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_ESPTOOL_EXECUTABLE="$toolenv/esptool.py"
cmake --build /tmp/maia-c6-sta-private-p4 --target maia_m0_image -j8
"$toolenv/python" -B tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 --image /tmp/maia-c6-sta-private-p4/maia_m0.bin \
  --out "$(mktemp -d ../maia-rtos-recovery/native-c6-sta-private-XXXXXX)" \
  --wifi-sta-test --wifi-ssid Monteiro --capture-seconds 45
```

Provide the test network password through `MAIA_WIFI_PASSWORD` (or, if it is
unset, at the hidden prompt). Do not pass it through a command-line argument
or `--input-hex`. The runner sends commands 15 s apart, writes
`probe-boot-1.log` with the password replaced by `***`, and constructs `wifi connect Monteiro <password>` in memory and
temporarily
flashes the **P4 app only**, then restores and verifies the saved app. Wi-Fi
configuration is requested in RAM on the C6. The runner keeps UART text in
memory, writes only the redacted probe log and a boolean summary to
`report.json`. Check
`associated`, `disconnected_after_association`, `probe_pass`,
`restore_verified`, and `restore_shell_seen`. This verifies the association
state and explicit disconnect, not spontaneous disconnect events, DHCP, DNS
or external IP traffic.

Host: `tab5_c6_rpc_test` and `f0_flash_runner_test` passed on macOS arm64 (2/2);
the runner regression includes split UART echo and out-of-order states.
ESP RISC-V GCC 14.2.0 built `maia_m0_image`; esptool 4.12.0 and the image
structure check passed.

Board result, 2026-12-04, Tab5 ESP32-P4 rev v1.3 on `/dev/cu.usbmodem1301`,
P4 image SHA-256
`45db391089d1da2a0b8090e994dc0ba3101f0ca02e4ef8e707644ac01905f807`,
artifacts in `../maia-rtos-recovery/native-c6-sta-association-20261204-2150/`:
the native C6 link reached `ready`, Wi-Fi RPC init, set-config and connect
succeeded (`last remote status: 0`), and after about 15 s the P4 received and
parsed an unsolicited `Event_StaDisconnected` with `reason=15`
(`WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT` in ESP-IDF `esp_wifi_types`). The
explicit `wifi disconnect` reply and final `disconnected` status were
observed; `associated` was false, so `probe_pass` was false. The original
app was restored (`restore_verified`, `restore_shell_seen` true); no file
contains the password. Immediately afterwards, the restored reference
firmware (ESP-IDF/ESP-Hosted on the same C6) was given the same SSID and
password through its serial console and also logged "Wi-Fi disconnected from
AP" about 2.4 s after each of two `esp_wifi_remote_connect` calls.
**Correction (2026-12-04):** that reference check is invalid — the restored
firmware routes serial input into the focused GUI Wi-Fi app fields, so the
SSID and password were not entered as intended. It does not support the
AP/credential attribution made here; see the follow-up section below.
Association and STA connected-event handling remain **NOT VERIFIED** on hardware.

### STA association follow-up: antenna switch, diagnostics, reference capture — 2026-12-04

Changes kept: `maia_tab5_set_ext_antenna()` (`boards/m5stack/tab5/power.c`)
ports M5Stack BSP `bsp_set_ext_antenna_enable()`
(`platforms/tab5/components/m5stack_tab5/m5stack_tab5.c:467`, repository
commit `91957fb6`), a read-modify-write of PI4IOE5V6408 @0x43 `OUT_SET`
(reg 0x05) bit 0; the C6 RPC init sets it after `WIFI_START` as the
reference does (`platforms/tab5/main/app_main.cpp:1658`). Bit semantics
(internal vs external antenna) are not documented; see UQ-021. The STA config
now requests `scan_method=WIFI_ALL_CHANNEL_SCAN`; the disconnect event log
shows `reason`, `bssid` and `rssi`. Runner fix: the stop marker
(`STA: disconnected`) no longer ends the capture while commands are pending;
the input now starts with `wifi scan`.

Host: `tab5_c6_rpc_test`, `tab5_power_test` (including the antenna bit-0
RMW and bus-error path) and `f0_flash_runner_test` (early-marker regression)
passed, 3/3, macOS arm64.

Board, Tab5 ESP32-P4 rev v1.3, `/dev/cu.usbmodem1301`, SSID `Monteiro`
(owner test network, WPA2 mesh, channel 4); every run restored and verified
the saved app (`08cee753…`):

- Final image SHA-256
  `2d40f96c9d5bef3e871c8da9598d6899210910437a3f9d84f3e03a72bfbc9edc`,
  `../maia-rtos-recovery/native-c6-sta-final-20261204-221655/`: link ready,
  `[WIFI] RF antenna switch enabled`, scan listed 5 APs (strongest node
  `50:91:E3:B0:A0:08` at -50 dBm), connect status 0, then
  `STA disconnected event reason=15`; `associated` false. A run one minute
  earlier (`native-c6-sta-final-20261204-2213/`) failed at SDIO CMD5
  (`init=-8 stage=1`), right after the reference firmware had used Wi-Fi;
  the immediate retry succeeded. Treat that as an unexplained transient.
- Temporary diagnostic images (not committed) showed: reason=15 at
  `rssi=-54` with the BSSID pinned to the strongest node; the C6
  `GetConfig` (RPC 285) readback matched the sent SSID (8 bytes) and password
  (9 bytes); `nvs_enable=1` and a disconnect + 100 ms delay before
  `SetConfig` (reference order) did not change the result. Without pinning,
  the final reported BSSID is often the weakest node (reason 15 or 4).
- Reference capture, `../maia-rtos-recovery/reference-wifi-gui-connect-20261204.log`
  (owner connected through the reference GUI Wi-Fi app; SDIO 40 MHz 4-bit,
  stock ESP-Hosted): `esp_wifi_remote_connect` at 170573 ms, then
  `Wi-Fi disconnected from AP` at 182797 ms; neither `Wi-Fi connected to AP`
  nor `Wi-Fi got IP` (both logged at INFO by `wifi_event_handler`,
  `app_main.cpp:1602-1615`) appeared before the capture ended. So in this
  capture the reference stack did not associate either. The capture ended
  with a USB reset into download mode about 12 s after the disconnect, so
  a later successful retry by the reference stack cannot be excluded.
- The reference GUI's success text is not association evidence: the Wi-Fi
  app (`examples/modules/wifi/wifi.c:171-172`, also line 238) shows
  `[OK] Connected! IP acquired successfully.` whenever
  `host->wifi_connect()` returns 0, and the reference `host_wifi_connect`
  (`platforms/tab5/main/app_main.cpp:1735-1761`) returns 0 as soon as
  `esp_wifi_connect()` accepts the request, before any STA-connected or
  got-IP event. This explains why the owner saw "connected" for `Monteiro`
  and `MONTEIRO_GSM BAHIA 5G` while the serial evidence shows no association.

Conclusion: the 4-way-handshake timeout reproduces with both the native
driver and the reference ESP-IDF/ESP-Hosted stack on this C6 and AP; it is
not shown to be caused by the native transport. Antenna P0, NVS, scan method,
AP selection and the init/config encoding were ruled out as sole causes. The
root cause (AP/mesh compatibility, PMF/security negotiation, C6 firmware or RF)
is open (UQ-022).

### Native STA association passes on a second AP — 2026-12-04

Runner change: `--wifi-ssid` may contain spaces (not quotes); the runner sends
`wifi connect "<ssid>" <password>`, using the shell's existing quoted-argument
tokenizer. `f0_flash_runner_test` covers a spaced SSID and rejects an SSID
containing `"` (exit 2). Host: passed.

Same P4 image (`2d40f96c…bfbc9edc`), Tab5 rev v1.3, owner's test password,
app restored and verified after each run:

- `../maia-rtos-recovery/native-c6-sta-gsm24-20261204-223046/`, SSID
  `MONTEIRO_GSM BAHIA 2.4G` (WPA/WPA2, ch 11, BSSID `C8:3A:35:62:95:B5`,
  -79 dBm): `[WIFI] STA connected event`, then `wifi status` →
  `STA: associated; SSID: MONTEIRO_GSM BAHIA 2.4G`; `wifi disconnect` →
  `STA disconnected event reason=8` (`WIFI_REASON_ASSOC_LEAVE`) and final
  `STA: disconnected`. `report.json`: `associated`,
  `disconnected_after_association`, `probe_pass`, `restore_verified`,
  `restore_shell_seen` all true.
- `../maia-rtos-recovery/native-c6-sta-gsm-20261204-222844/`, SSID
  `MONTEIRO_GSM BAHIA 5G`: `reason=201` (`WIFI_REASON_NO_AP_FOUND`); expected,
  the ESP32-C6 radio is 2.4 GHz only and the scan did not list that SSID.
  The owner saw the reference GUI report success for this SSID; that text is
  shown when the connect request is accepted (see above), not on association,
  and no reference serial capture of that attempt was taken.

Reason values cited from ESP-IDF v5.4 `esp_wifi_types_generic.h` (vendored
`esp_wifi_remote`, lines 118/125/160). This verifies native STA association,
the STA-connected event and explicit disconnect on hardware for one WPA/WPA2
AP. **HARDWARE-TESTED (association).** Not verified: spontaneous disconnect /
reconnect handling, frame RX/TX into lwIP, DHCP, DNS, external traffic. The
`Monteiro` mesh still fails with reason 15 (UQ-022).

## ESP32-P4 RNG source research — 2026-12-04

The [ESP-IDF v5.4.2 ESP32-P4 RNG guide](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/system/random.html#random-number-generation)
documents a hardware RNG and states that true random output is guaranteed while
the second-stage bootloader is running or while its internal SAR ADC entropy
source is enabled with `bootloader_random_enable()`. After the bootloader
disables that source, the application must not assume true random output unless
it enables a qualifying source again. The same guide warns that the SAR ADC
entropy source must not overlap another ADC user and must be disabled before
using ADC features.

The [ESP32-P4 chip revision v1.3 TRM, pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1513)
chapter **32**, §§32.3–32.5 (pp. 1513–1515), describes SAR noise, the asynchronous
clock and `LPPERI_CK_EN_RNG`. Register fields were cross-checked against ESP-IDF
commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:
[`reg_base.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/reg_base.h)
and [`lpperi_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/lpperi_reg.h)
give `LPPERI_CLK_EN_REG` at `0x50120000`, RNG gate bit 16;
[`hp_sys_clkrst_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h)
gives `SOC_CLK_CTRL2` at `0x500E601C`, ADC APB gate bit 5, and
`PERI_CLK_CTRL23` at `0x500E60A0`, ADC functional gate bit 0.
The [reference SAR setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_random_esp32p4.c)
also configures the analog noise route and starts ADC conversions. Its enable
wait is unbounded, and disable does not restore all changed state. It was
consulted, not imported or linked.

The versioned [ESP-IDF v5.4.2 RNG guide](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/system/random.html#startup)
identifies the temporary startup source as SAR ADC noise from the internal
reference voltage and says the application normally has only pseudo-random
output after the source is disabled. The [ESP-IDF v6.1.1 guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32p4/api-reference/system/random.html#startup)
instead says the SAR entropy source remains enabled by default at application
startup because the high-speed ADC is unavailable. However, the same v6.1.1
source calls `bootloader_random_disable()` before application execution
([bootloader utility](https://github.com/espressif/esp-idf/blob/v6.1.1/components/bootloader_support/src/bootloader_utility.c#L787-L788));
the P4 disable routine stops the ADC trigger and calls its analog deinitializer
([P4 source](https://github.com/espressif/esp-idf/blob/v6.1.1/components/bootloader_support/src/bootloader_random_esp32p4.c#L73-L95)),
which writes `DTEST=0` and `ENT=0`
([P4 helper](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_hal_ana_conv/esp32p4/include/hal/adc_ll.h#L811-L829)).
The v6.1.1 [compatibility table](https://github.com/espressif/esp-idf/blob/v6.1.1/COMPATIBILITY.md#L151-L155)
lists chip revisions v1.0 and v1.3 as supported since v5.3. The guide and
source therefore conflict within a release that supports v1.3. No v6.1.1
hardware run was performed; do not infer the entropy state from the guide alone.

Espressif's current general [ESP32-P4 TRM revision history](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3761)
identifies revision v1.0 dated 2026-11-16. Its [RNG chapter](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2051)
(Chapter 36, §§36.3–36.4) describes SAR ADC noise, `RC_FAST_CLK`, and
`BUF_CHAIN` as entropy sources, recommends a maximum RNG-register read rate
of 1 MHz, and says either SAR ADC or `RC_FAST_CLK` must be enabled to avoid
pseudo-random output. Its [ADC procedure](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3718)
(Chapter 67, §67.8.1) specifies `PMU_PERIF_I2C_RSTB` and termination at
`ADC_APB_ADC_EOF_NUM`. It still does not document the entropy-route fields
`ENT_VDD_GRP1`/`DTEST_VDD_GRP1` used by ESP-IDF.

Applicability to the Tab5's v1.3 silicon is not established by those general
TRM excerpts. The [ESP32-P4 chip revision v3.x User Guide v1.1](https://documentation.espressif.com/esp32-p4-chip-revision-v3.x_user_guide_en.pdf#page=8)
(2026-08, §1.18) explicitly lists a separate RNG module as added in v3.x,
which the guide describes as wafer-level changes based on earlier v1.x
revisions. The [v1.3-specific datasheet v1.2](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_datasheet_en.pdf#page=54)
(2026-06-10, §4.1.5.9) confirms a TRNG exists but does not specify its ADC
entropy setup. These documents therefore do not resolve whether the newer
generic TRM procedures apply to v1.3 or explain the v1.3 analog route.

The pinned `bootloader_random_enable()` source changes these states: ADC APB
and functional clock gates; `RTCADC_SAR1_DIG_FORCE`; `PMU_XPD_PERIF_I2C`; SAR1
initial-code analog registers (2166); pattern table 0 (four channel-10,
attenuation-3 entries) and SAR1 pattern length (0); both `ADC_XPD_SARx_FORCE`
fields (written as 3); `ENT_VDD_GRP1` and `DTEST_VDD_GRP1`; `ADC_START_FORCE`;
and the ADC timer enable/target (`SAR1 divider * 25`). It then waits without a
bound for `SAR1_DONE` and clears that W1C status. The paired
`bootloader_random_disable()` only writes zero to the two initial-code fields
and the two analog route fields. It does not restore the prior values or undo
the clock, mux, PMU, pattern, force, timer, or interrupt state.

The [v1.3 TRM ADC chapter](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=2923)
does not document an RNG entropy route or the `ENT_VDD_GRP1`/`DTEST_VDD_GRP1`
fields. Sections 60.5.1 and 60.8.1 (pp. 2923, 2931) describe SAR power-up and
generic HP ADC sampling; §60.8.1 describes timer-triggered sampling and an
`ADC_APB_ADC_EOF_NUM` termination limit. It does not describe the entropy
setup used by the pinned bootloader. The TRM also names
`PMU_PERIF_I2C_RST` in its HP procedure, while its LP procedure and reset/clock
chapter use `PMU_PERIF_I2C_RSTB`; the pinned v5.4.2 `pmu_reg.h` defines only
`PMU_PERIF_I2C_RSTB` at bit 26 ([pinned header](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/pmu_reg.h#L2578-L2584)).
For `ADC_XPD_SARx_FORCE`, the pinned v5.4.2 register header defines a two-bit
field ([pinned header](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/adc_reg.h#L103-L116)),
while the TRM description lists only 0 ("No effect") and 1 ("Power on
forcefully"), leaving values 2 and 3 undocumented. The pinned bootloader writes
3. A later upstream ESP-IDF P4
helper explicitly defines `LP_ADC_FORCE_XPD_SAR_PU` as 3 ("Force power up")
and assigns it for `ADC_LL_POWER_SW_ON`
([header at commit `c5e77756710dae3ffa794b3c55698470e3c7d686`](https://github.com/espressif/esp-idf/blob/c5e77756710dae3ffa794b3c55698470e3c7d686/components/esp_hal_ana_conv/esp32p4/include/hal/adc_ll.h#L37-L39),
[P4 power helper](https://github.com/espressif/esp-idf/blob/c5e77756710dae3ffa794b3c55698470e3c7d686/components/esp_hal_ana_conv/esp32p4/include/hal/adc_ll.h#L590-L611)).
This clarifies Espressif's software intent for value 3, but does not amend the
TRM or validate the v5.4.2 sequence on Tab5 hardware. The reset-name mismatch
remains unresolved.

For version comparison only, upstream ESP-IDF commit
`c5e77756710dae3ffa794b3c55698470e3c7d686` keeps the same analog setup intent:
its P4 `adc_ll_regi2c_init()` writes `DTEST=0` and `ENT=1`, and
`adc_ll_regi2c_adc_deinit()` writes both fields to zero
([P4 helper](https://github.com/espressif/esp-idf/blob/c5e77756710dae3ffa794b3c55698470e3c7d686/components/esp_hal_ana_conv/esp32p4/include/hal/adc_ll.h#L803-L842)).
Its `bootloader_random_disable()` also disables RNG and ADC triggering, resets
the pattern table, clears calibration values, deinitializes those analog
fields, and disables the analog clock
([source](https://github.com/espressif/esp-idf/blob/c5e77756710dae3ffa794b3c55698470e3c7d686/components/bootloader_support/src/bootloader_random_esp32p4.c#L67-L85)).
These writes are explicit cleanup, not restoration of a captured prior
configuration; neither helper explains the electrical meaning of the entropy
route.

The later official ESP32-P4 TRM v0.7 §67.8.1 (p. 3718) uses
`PMU_PERIF_I2C_RSTB` in the HP ADC procedure and says timer-triggered sampling
terminates at `ADC_APB_ADC_EOF_NUM`
([TRM](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3718)).
Its revision history identifies v0.7 as dated 2026-08-20 (p. 3763)
([revision history](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3763)).
This is a later manual, not the pre-release v0.4 document used for the Tab5
chip-revision-v1.3 audit; no source found establishes that its changed
procedures apply unchanged to that silicon. It therefore does not close the
v1.3 reset, entropy-route, or timer questions.

On 2026-12-04, the official [ESP32-P4 Series SoC Errata v1.5 revision
history](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/revision-history/index.html)
showed v1.5 dated 2026-11-17. Its [Errata Summary, Table
3](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/02-errata-summary/index.html)
has an explicit v1.3 affected-revision column and lists no ADC- or RNG-related
erratum. The listed I2C-308 item concerns I2C slave multiple reads in non-FIFO
mode, not the SAR ADC's internal analog REGI2C route. Targeted searches of the
public `espressif/esp-idf` issue tracker for the route fields, v1.3 ADC/RNG,
and reset/timer names returned no matching issue. This confirms only that no
matching item appears in this published errata edition or those searches; it
does not document the entropy route or prove its safe use. The v1.3 hardware
questions remain open.

The version conflict above is separate from the errata result: the v5.4.2
guide agrees with the pinned v5.4.2 bootloader's disable path, while the v6.1.1
guide's startup statement conflicts with its same-release source. The observed
Tab5 boot log reports early entropy being disabled, but it does not establish
the behavior of v6.1.1 or prove entropy quality.

The TRM RNG procedure (Chapter 32, §§32.3–32.4, pp. 1513–1514) says to enable
at least SAR ADC or `RC_FAST_CLK`, warns that output is pseudo-random if neither
is enabled, and limits RNG data-register reads to at most 1 MHz for maximum
entropy. It refers ADC setup to Chapter 60, which contains no entropy-specific
procedure. Therefore the exact analog routing, ADC termination/ownership, and
safe cleanup for this chip revision still need authoritative verification.

The [RAM probe](../../tests/hardware/native_rng_state_probe.c) reports just
these three gates. Two warm ROM `load_ram` runs on the Tab5 v1.3 reported
`lp_rng_clock=1 adc_apb_clock=1 adc_clock=1` and `entropy=UNVERIFIED`.
The probe did not access the RNG data register, read the analog route, or
write RNG/ADC configuration. There was no flash write command. An RTS reset
returned to `m5stack_tab5` and `msh>`; its boot log reported disabling early RNG
entropy before handing off to the app. No flash readback was performed.
Capture: `tab5-rng-state-20261204/run.log` (session artifacts). RAM image SHA-256:
`8de5d2c0ef91000d74a6ae8adc3f6e2382609715d57b80ddf45c7b89c655d0bc`.

Reproduce on macOS with ESP RISC-V GCC 14.2.0 and esptool 4.12.0:

```sh
cmake -S . -B /tmp/maia-rng-state-p4 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_RNG_STATE=ON
cmake --build /tmp/maia-rng-state-p4 --target maia_sched_probe_ram -j4
esptool.py --chip esp32p4 elf2image --output /tmp/maia-rng-state-p4/rng-state.bin \
  /tmp/maia-rng-state-p4/maia_sched_probe_ram.elf
```

Keep the USB-Serial/JTAG connection open at 115200 after ROM connect and
issue `--chip esp32p4 --no-stub load_ram /tmp/maia-rng-state-p4/rng-state.bin`
on that connection. Require the three gate values and the
`MAIA_RNG_STATE_DONE entropy=UNVERIFIED` marker. Repeat after a warm ROM reset,
then hard-reset to flash and check for the original app and `msh>`. Adding
`-DMAIA_NATIVE_PROBE_TOUCH=ON` to configure was rejected as expected; the
isolated build passed the native dependency gate.

Gate state is not proof of entropy, ADC availability, or product/cold-boot
state. No native RNG source was implemented or activated in this audit.
Resolve the source differences, shared analog/ADC ownership, bounded wait,
full state restoration on both success and failure, and read-rate policy under
[UQ-020](OPEN_QUESTIONS.md) before sampling or enabling network protocols.

## Maia primitivas de sincronização SMP no Tab5 — 2026-12-04

ESP32-P4 rev v1.3, confirmado pela saída do esptool 4.12.0. O perfil
`MAIA_NATIVE_PROBE_SMP_SYNC` compilou um probe bare-metal RV32 com ESP RISC-V
GCC `esp-14.2.0_20241119`, iniciou os dois HP harts e executou tarefas Maia
fixadas em cores distintos. Não carregou `sys_arch.c` nem o core lwIP. O
protocolo de partida do core 1 e as fontes primárias ESP-IDF v5.4.2
(`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`) estão registrados em
[HP core 1 startup reference](#hp-core-1-startup-reference--2026-11-26);
as fontes do SYSTIMER estão em
[base](#native-systimer-base-address-verification) e
[roteamento](#native-systimer-routing-verification). Não foram introduzidos
novos endereços MMIO, rotas ou protocolos.

O probe verificou filas de uma posição nos dois sentidos, conteúdo e
sequência, envio bloqueado com fila cheia, consumidor bloqueado em fila vazia,
semáforo, mutex e leituras simultâneas de `maia_time_us`/`maia_tick_get`.
Resultado real:

```text
SMP_SYNC rounds=64 clock_reads=8192 tick_reads=8192 send_blocks=1 recv_blocks=62 sem_blocks=1 mutex_blocks=1 errors=0
MAIA_NATIVE_SMP_SYNC_PASS
MAIA_NATIVE_PREEMPT_PASS
```

As leituras de tempo e tick permaneceram não decrescentes em cada core durante
as amostras; isso não estabelece ordenação de snapshots simultâneos para
`maia_time_us`, precisão ou WCET. A execução valida primitivas usadas pelo
`sys_arch`, não o adaptador real, tráfego STA, DHCP/DNS/RNG ou integração do
produto. `scheduler_smp_test` também passou no host (1/1) e agora verifica o
kick remoto ao notificar uma tarefa bloqueada no core 1.

Build limpo e gate pós-link passaram: somente objetos Maia + libgcc, sem
símbolos estrangeiros/não resolvidos. Permanecem avisos de segmento LOAD RWX
e segmentos loadable vazios. O runner carregou a imagem apenas em RAM e
finalizou com reset RTS; não houve comando de gravação de flash. A tentativa
de `uname` após reset expirou, portanto a shell/desktop da aplicação flash não
foram confirmados nesta unidade.

Artefatos, captura e hashes: [diretório de recovery](../../../maia-rtos-recovery/native-smp-sync-20261204/)
e [auditoria do probe](../audits/native-smp-sync-probe-2026-12-04.md). UQ-020
permanece aberta; a próxima validação deverá executar o core lwIP e `sys_arch`
reais sem DHCP, DNS, RNG ou tráfego externo.

## RNG nativo portado do `esp_random` — 2026-12-04

Fonte primária: ESP-IDF v5.4.2 (`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`):
- `components/lwip/port/include/lwipopts.h:86`: `#define LWIP_RAND esp_random`;
- `components/esp_hw_support/hw_random.c`: no P4 (`SOC_LP_TIMER_SUPPORTED`,
  sem `SOC_RNG_CLOCK_IS_INDEPENDENT`) lê `WDEV_RND_REG` até passar
  `cpu/apb * CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ(360) * 14` ciclos desde a última
  palavra e faz XOR de cada byte com o byte baixo de `lp_timer_hal_get_cycle_count()`;
- `components/soc/esp32p4/include/soc/wdev_reg.h:13`: `WDEV_RND_REG 0x501101a4`;
- `components/soc/esp32p4/register/soc/reg_base.h:11,119,130` e
  `lp_timer_reg.h:79-119`: LP_TIMER `0x50112000`, `UPDATE` +0x10 bit 28,
  `MAIN_BUF0_LOW` +0x14;
- `hp_sys_clkrst_reg.h:69-130`: `ROOT_CLK_CTRL1` +0x8 (`MEM_CLK_DIV_NUM`
  [7:0], `SYS_CLK_DIV_NUM` [31:24]), `ROOT_CLK_CTRL2` +0xC
  (`APB_CLK_DIV_NUM` [23:16]); `rtc_clk.c:454-484` deriva APB = CPU/(mem*sys*apb);
- `bootloader_utility.c:733`: `bootloader_random_disable()` antes do app;
  `riscv/rv_utils.h:87-92`: contador de ciclos = `mcycle` no P4.

Tab5 ESP32-P4 rev v1.3, RAM-only, sem gravação de flash. Capturas reais:

```text
MAIA_RNG_READ words=256 ones=4093 repeats=0 cpu_apb_ratio=2 cycles=3468345 min_cycles=2570400 lp_delta=1144 fill_ok=1
MAIA_RNG_READ sample=e066a66f 5b8ae04d 97b0020c d249b31d
MAIA_RNG_READ_PASS entropy=UNVERIFIED
MAIA_RNG_READ words=256 ones=4051 repeats=0 cpu_apb_ratio=1 cycles=1525064 min_cycles=1285200 lp_delta=2012 fill_ok=1
MAIA_RNG_READ sample=717d5c48 0f2f6ab9 6f36b246 3c40e0e9
MAIA_RNG_READ_PASS entropy=UNVERIFIED
```

Artefatos em `../../../maia-rtos-recovery/native-rng-read-20261204/`
(SHA-256): `maia_sched_probe_ram.bin`
`a600ebf36a50418a26e5318dc8e460bef74e52b86dae5a50708626300bc34e0e`,
`maia_sched_probe_ram.elf`
`62c7add54a84504e6893419405bffa6ca0ef956ed0afcac13cb8893ec9332a76`,
`rng-read-1.log` `88818233e8a6d53f019b02b932db02334fb8d57c5cd9ec1397ca1d9546b84fc3`,
`rng-read-2.log` `3193fc66bacf304202edfa441fde6967883191f1390d4f66e02f467f5e670b38`.
Limites: saída pseudoaleatória como no app ESP-IDF sem SAR; checagens de
sanidade não medem entropia; razão CPU/APB herdada variou entre execuções
(1 e 2), e a espera é recalculada a cada chamada.

## Core lwIP real com `sys_arch` Maia no Tab5 — 2026-12-04

ESP32-P4 rev v1.3 (esptool 4.12.0), ESP RISC-V GCC `esp-14.2.0_20241119`.
Perfil `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH`, carregado somente em RAM. Reutiliza
os mesmos fatos de hardware já citados para
[partida do core 1](#hp-core-1-startup-reference--2026-11-26) e
[SYSTIMER](#native-systimer-base-address-verification); não introduz MMIO,
rotas ou protocolos novos. O core lwIP vem do fork Espressif 2.2.0d fixado em
`fa4dffdfac52587a26c1f29258376df750cf8474`. Captura real:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Gate pós-link PASS (projeto + `libc.a` puro + `libgcc.a`). Reset RTS ao final,
sem gravação de flash; aplicação pós-reset não consultada. Artefatos e hashes:
[recovery](../../../maia-rtos-recovery/native-lwip-sys-arch-20261204/) e
[auditoria](../audits/native-lwip-sys-arch-probe-2026-12-04.md). Não valida
netif, Wi-Fi, DHCP/DNS/RNG ou integração do produto. Esta primeira execução
precedeu o fechamento de UQ-020 por decisão do owner; o adendo abaixo registra
o `LWIP_RAND` ativo.

## `LWIP_RAND` nativo no core real no Tab5 — 2026-12-04

O perfil foi atualizado para mapear `LWIP_RAND` a
`maia_esp32p4_random`, port de `esp_random()` descrito acima. O teste host
substitui o acesso MMIO por um stub determinístico e confirma que
`tcpip_init()` chama o provedor. No Tab5 ESP32-P4 rev v1.3, ESP RISC-V GCC
`esp-14.2.0_20241119` e esptool 4.12.0, o mesmo core real e `sys_arch` foram
executados com RNG ativo, somente em RAM:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 lwip_rand=2269761558 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Build host + `ctest --preset maia-host`: 121/121. Gate pós-link PASS
(objetos do projeto + `libc.a` e `libgcc.a`; sem símbolos não resolvidos ou
estrangeiros). Nenhuma gravação de flash. Isso valida o callback RNG no core
lwIP isolado, não a rede do produto. DHCP/DNS permanecem desligados; não há
netif, tráfego ou integração ao firmware do produto nesta unidade.

Artefatos em `../../../maia-rtos-recovery/native-lwip-rand-20261204/`
(SHA-256):

| Arquivo | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `258cc805625cde67465cdb1d5d07f59679947e1c06b65ce9a192379a0a3ad4a6` |
| `maia_sched_probe_ram.elf` | `abfae26609199c49346ea1a8766af3f4a7eb184d1ece0b4c49f75711c6c4184a` |
| `maia_sched_probe_ram.bin` | `5c7efa4b2aa6e28a15d935957b508c521549d4cbd6c7d6dc0179d6789ea00428` |
| `maia_sched_probe.map` | `4fef6e55aada11db07042acd17223fb8a2a87e8a58aecb2f4231369eb2de7935` |
| `lwip-rand.log` | `9820e0a8472347dbe4ef60003e909af3b697b1613b5e75f0a801be0d0c0c4317` |

Detalhes e reprodução: [adendo da auditoria lwIP/sys_arch](../audits/native-lwip-sys-arch-probe-2026-12-04.md#addendum-lwip_rand-nativo--2026-12-04).

## Quadro sintético Ethernet/IPv4 no core lwIP Tab5 — 2026-12-04

**HARDWARE-TESTED, LIMITED.** No Tab5 identificado pelo esptool como ESP32-P4
rev v1.3, o perfil `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH` iniciou o core lwIP real
com `sys_arch` Maia e registrou uma netif stub. Um quadro Ethernet/IPv4/UDP
sintético entrou pela função `netif->input` (`tcpip_input`); o callback UDP
recebeu o payload esperado, executou no core 1 e liberou sua referência do
pacote. O cliente observou uma referência retida no `pbuf` e a liberou após a
conclusão:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 lwip_rand=3754080147 ipv4_udp=1 payload_ok=1 pbuf_ref=1 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Host macOS arm64 / Apple Clang: `lwip_sys_arch_test` passou (1/1). Build RV32
com ESP RISC-V GCC `esp-14.2.0_20241119`; gate pós-link PASS, sem símbolos
não resolvidos/estrangeiros. esptool 4.12.0 carregou 2 segmentos em RAM e
transferiu a execução; não houve gravação de flash. O teste não envia tráfego
pela netif (seu `linkoutput` descarta quadros) e não valida Wi-Fi/STA, RX/TX
físico, DHCP, DNS, conectividade externa ou integração ao produto. Estado da
aplicação após o reset final não verificado. O quadro usa `192.0.2.0/24`,
bloco reservado para documentação pelo RFC 5737 §3
(https://datatracker.ietf.org/doc/html/rfc5737#section-3); são dados
sintéticos, não configuração ou evidência de uma interface física.

O setup da netif, core 1 e SYSTIMER não introduz novos endereços/protocolos de
hardware; evidências primárias dos mecanismos de partida e timer usados pelo
perfil estão em [partida do core 1](#hp-core-1-startup-reference--2026-11-26)
e [SYSTIMER](#native-systimer-base-address-verification). A origem e revisão
do core lwIP estão registradas na [auditoria](../audits/native-lwip-sys-arch-probe-2026-12-04.md).

Artefatos e SHA-256 em
`../../../maia-rtos-recovery/native-lwip-frame-20261204/`:

| Arquivo | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `a866a80f913ea945898ff8ddfbfb1ab09cf9de0601ed8a6bf657983b81c3788b` |
| `maia_sched_probe_ram.elf` | `d26a977bc854b26a058cb28ba3f41960e2f0948e0473cfeec4557db7831a918b` |
| `maia_sched_probe_ram.bin` | `ffb5286f3ca9606bfab8e6392da32b0189bc1e773cd39f5e7e97c9e5b5f7ad86` |
| `maia_sched_probe.map` | `369b5ec5576cb0da60aa5d44f046d4ee6fe1978d35c35604f181537a141ae22a` |
| `lwip-frame.log` | `0001009fac93cf5a82f121d3c9cd74d146ad5f5e21bc41385fbd3928cbc8de7d` |

Procedimento e limitações: [auditoria do probe lwIP/sys_arch](../audits/native-lwip-sys-arch-probe-2026-12-04.md#quadro-sintetico-ethernetipv4-no-tab5--2026-12-04).

## Native lwIP STA netif with DHCP on Tab5 — 2026-12-04

- **Build:** `maia_m0.elf` (flash product, high SRAM, SMP) with lwIP 2.2.0d
  core (Espressif fork `fa4dffd`), `network/lwip_port/sys_arch.c`,
  `LWIP_DHCP=1`, `LWIP_NETIF_STATUS_CALLBACK=1`, lwIP heap/pools from the
  MaiaRTOS kernel heap (`MEM_LIBC_MALLOC`/`MEMP_MEM_MALLOC`). No FreeRTOS or
  ESP-IDF runtime. Committed image SHA-256
  `7531aacc75ba40aa1db50edf5e8c39f12bb8d4dbf4feff081fcde3a9ba1b3359`
  (run `tab5-wifi-dhcp-20261204-2250`); an earlier run
  (`tab5-wifi-dhcp-20261204-2247`, image `68bb8f16…`) differed only by an
  accidental `webcam status` buffer change and gave the same result.
- **Frame path (source):** ESP-Hosted MCU host netif sends STA frames as
  `if_type=ESP_STA_IF (1)`, `if_num=0`, packet type 0
  (`esp-hosted-mcu host/drivers/transport/transport_drv.c`, `esp_hosted_tx`);
  received `if_type=1` frames go to the STA queue and `tcpip_input`.
- **Command:** `MAIA_WIFI_PASSWORD=<owner test password>
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-wifi-dhcp-20261204-2250 --wifi-sta-test
  --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 130`.
- **Environment:** M5Stack Tab5 v1.3 over USB-Serial/JTAG, warm reset, AP
  `MONTEIRO_GSM BAHIA 2.4G` (BSSID C8:3A:35:62:95:B5, RSSI -79 at disconnect).
- **Result:** PASS (`associated`, `ipv4_bound`, `disconnected_after_association`
  all true; no fatal; original app restored, hash verified,
  `restore_shell_seen`). Log (password masked):
  - `[NET] lwIP tcpip thread ready`
  - `[WIFI] STA connected event` → `[NET] STA netif added` →
    `[NET] STA link up; DHCP started` → `[NET] STA IPv4 192.168.1.34`
  - `wifi status` (~15 s and ~30 s): `IPv4 192.168.1.34 mask 255.255.255.0 gw
    192.168.1.1 (DHCP bound); frames rx 76 err 0 tx 7 err 0`, then
    `rx 138 err 0 tx 7 err 0`.
  - `wifi disconnect`: `[NET] STA link down; DHCP stopped` (DHCP release sent,
    tx 8), event `reason=8`, status `IPv4 unavailable (link down); frames rx
    192 err 0 tx 8 err 0`. Password absent from both logs.
- **Proves:** real STA Ethernet RX/TX between lwIP and the C6 over SDIO, ARP and
  DHCP DISCOVER/OFFER/REQUEST/ACK via the native stack, lease applied to the
  netif, release on explicit disconnect.
- **Not proven:** DNS, SNTP, TCP/HTTP, ICMP reachability from the LAN,
  lease renewal (T1/T2), spontaneous disconnect/reconnect, throughput,
  long-run memory stability, cold boot. The GUI Wi-Fi app reads status into a
  96-byte buffer and still truncates the native status (pre-existing).

## Native DNS and shell network commands on Tab5 — 2026-12-05

- **Build:** as the DHCP entry plus `LWIP_DNS=1` (DNS server from the DHCP
  lease), `maia_tab5_wifi_netif_resolve` (query started with
  `dns_gethostbyname` through `tcpip_callback`, bounded semaphore wait,
  cancellation and stale-callback guard) and the shell commands `ifconfig` and
  `nslookup`/`host`. The low heap pool shrank from 73728 to 71680 bytes for
  lwIP's static DNS table (1104 bytes). Image SHA-256
  `f42149dab6a0750e0ac2aa906812bff253d98fd43c467af5be0487d6f522eb18`.
- **Command:** `MAIA_WIFI_PASSWORD=<owner test password>
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-wifi-dns-20261205-1231 --wifi-sta-test
  --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 190`. The STA
  sequence now also sends `ifconfig`, `nslookup example.com` and `mem`.
- **Environment:** M5Stack Tab5 v1.3 over USB-Serial/JTAG, warm reset, AP
  `MONTEIRO_GSM BAHIA 2.4G` (RSSI -82 at disconnect).
- **Result:** PASS (`associated`, `ipv4_bound`, `dns_resolved`,
  `disconnected_after_association`; no fatal; original app restored and hash
  verified). Log excerpts:
  - `ifconfig`: `st0: IPv4 192.168.1.34 mask 255.255.255.0 gw 192.168.1.1
    dns 192.168.1.1 (DHCP bound); frames rx 101 err 0 tx 7 err 0`,
    `ether 98:a3:16:b8:6e:94`.
  - `nslookup example.com`: `example.com has address 172.66.147.243`.
  - `mem`: `total=249732 B used=48700 B free=199852 B peak=50224 B`.
  - Disconnect: `[NET] STA link down; DHCP stopped`, frames rx 221 tx 11, 0
    errors.
- **Proves:** DNS server learned from DHCP, UDP query/answer through the native
  netif, shell-level name resolution.
- **Not proven:** negative lookup (NXDOMAIN) and timeout paths on hardware
  (host-free logic only, no automated test), DNS cache expiry, multiple
  servers, SNTP, TCP/HTTP, ICMP, lease renewal, spontaneous reconnect.

## Native IPv4 ICMP Echo ping on Tab5 — 2026-12-05

- **Build:** product image with `LWIP_RAW=1`; `ping` sends an IPv4 Echo
  Request through a RAW PCB created/used in the lwIP `tcpip_thread`. Replies
  are matched by destination, identifier and sequence, and the ICMP checksum
  is verified. Per-probe timeout is bounded; shell accepts 1–10 probes
  (`ping <host> [count]`, default 4). Image SHA-256
  `dca6131ede17a45c6a6c736c8b8e7e99e7af5f523ba067033ccdb701e688f16f`.
- **Command:** `MAIA_WIFI_PASSWORD=<owner test password>
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-wifi-ping-20261205-1450 --wifi-sta-test
  --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 220`.
- **Environment:** M5Stack Tab5 v1.3 over USB-Serial/JTAG, warm reset, AP
  `MONTEIRO_GSM BAHIA 2.4G`; target `192.168.1.1` (DHCP gateway).
- **Result:** PASS: association, DHCP, DNS, ping reply and disconnect checks
  passed; no fatal; factory app backup restored and shell observed.
  Transcript:

  ```text
  PING 192.168.1.1 (192.168.1.1): 8 data bytes
  8 bytes from 192.168.1.1: icmp_seq=1 time=109.550 ms
  --- 192.168.1.1 ping statistics ---
  1 packets transmitted, 1 received, 0% packet loss
  ```

- **Memory:** `mem` after ping reported `total=249732 B`, `used=48768 B`,
  `free=199764 B`, `peak=52684 B`. Netif counters reported zero RX/TX errors.
- **Proves:** real ICMPv4 Echo Request/Reply through the Tab5 C6 STA link,
  lwIP and shell, with checksum and request matching. The shell's hostname
  path shares the separately hardware-tested DNS resolver.
- **Not proven:** packet loss/timeouts, multiple probes in one invocation,
  arbitrary Internet hosts, negative DNS lookup, ICMPv6, SNTP, TCP/HTTP,
  lease renewal or spontaneous reconnect. RTT is one observation, not a
  latency guarantee or WCET measurement.

## Native SNTP and UTC date on Tab5 — 2026-12-05

- **Build:** lwIP 2.2.0d Espressif fork (`fa4dffd`), using its included
  `third_party/lwip/src/apps/sntp/sntp.c` (BSD license retained). SNTP is
  configured for one-shot synchronization with response checks, resolves the
  server through the already validated DNS API, and writes the Unix timestamp
  into a RAM wall clock anchored to `maia_time_us()`. The client is stopped
  after a response or timeout. Image SHA-256
  `c3aeaef0438311a8462f0d02d397fc7814247d5c1d45814dceb70cf57580dfff`.
- **Command:** `MAIA_WIFI_PASSWORD=<owner test password>
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-wifi-sntp-20261205-1457 --wifi-sta-test
  --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 270`.
- **Environment:** M5Stack Tab5 v1.3 over USB-Serial/JTAG, warm reset, AP
  `MONTEIRO_GSM BAHIA 2.4G`; NTP server `pool.ntp.org`.
- **Result:** PASS: association, DHCP, DNS, ICMP ping, SNTP, `date` and
  disconnect checks passed; no fatal; backed-up factory app restored and
  shell observed. Captured output:

  ```text
  Synchronizing system time via SNTP (pool.ntp.org)...
  Time synchronized successfully: 2026-12-05 17:59:49 UTC
  msh> date
  2026-12-05 18:00:03 UTC
  ```

- **Proves:** DNS resolution of the NTP hostname, SNTP request/response via
  native lwIP and the C6 STA netif, time update callback and monotonic
  advancement used by `date`. The request validates server address and
  originate timestamp.
- **Not proven:** DNS/response timeout behavior, alternate servers, time
  persistence across reboot, RTC writes, `CLOCK_REALTIME`/`time()` integration,
  local timezone conversion, or authentication of NTP (SNTP is unauthenticated).
  Displayed time is UTC; this single observation is not a time-accuracy or
  real-time guarantee.

## Native lwIP BSD sockets on Tab5 — 2026-12-05

- **Implementation:** the product-only lwIP profile enables
  `LWIP_NETCONN=1` and `LWIP_SOCKET=1`, compiling the vendored
  `api_lib.c`, `api_msg.c`, `netbuf.c`, `err.c` and `sockets.c`. Isolated
  probes/host tests retain `LWIP_NETCONN=0` and `LWIP_SOCKET=0`. The port uses
  Maia `sys_arch`; no FreeRTOS/ESP-IDF runtime was added.
- **Smoke operation:** shell `tcp-probe <host> [port]` resolves IPv4 through
  the existing DHCP-provided DNS resolver, creates a nonblocking lwIP TCP
  socket, waits with `lwip_select`, sends an HTTP/1.0 `HEAD`, checks that the
  received prefix is `HTTP/`, then closes the socket. The DNS wait and socket
  deadline each use 10 s in this shell command; scheduler/mailbox delays may
  extend observed duration. This command is a transport diagnostic, not a
  general HTTP implementation.
- **Build/host validation:** macOS arm64, ESP RISC-V GCC
  `esp-14.2.0_20241119`, esptool 4.12.0. `cmake --build
  /tmp/maia-netif-p4 --target maia_m0_image -j8` passed and generated a
  1,127,024-byte image (SHA-256
  `e1571682ae56c1dbedc4de314bdbce5a197ae8e10987dff15cae0b6815cc4c62`).
  `ctest --preset maia-host -R '^(lwip_sys_arch_test|f0_flash_runner_test)$'
  --output-on-failure` passed 2/2; `git diff --check` passed. The linked ELF
  defines `lwip_socket`, `lwip_connect`, `lwip_send`, `lwip_recv`,
  `lwip_close`, `lwip_select` and `lwip_getsockopt`; the symbol check found no
  `vTask`/`xTask`/`xQueue`/`xSemaphore` runtime names.
- **Protected device command:** `MAIA_WIFI_PASSWORD=<owner test password>
  /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-lwip-sockets-20261205-1510 --wifi-sta-test
  --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 260`. The runner
  keeps the credential out of captured logs and its report.
- **Environment/result:** M5Stack Tab5 v1.3 over USB-Serial/JTAG, warm reset.
  Association and DHCP succeeded (`192.168.1.34/24`, gateway/DNS
  `192.168.1.1`); `example.com` resolved to `172.66.147.243`; gateway ping
  returned once (205.773 ms). `tcp-probe example.com` reported
  `received 256 HTTP response bytes; socket closed`. SNTP synchronized at
  `2026-12-05 18:15:04 UTC`; disconnect and the runner's overall result
  passed. The runner read/restored the factory app, confirmed restoration
  (`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`),
  and observed the original shell after reset.
- **Proves:** product-level DNS lookup followed by real TCP connect, request
  send, HTTP response receive and socket close through the native MaiaRTOS
  `sys_arch`/lwIP stack and Tab5 C6 STA link.
- **Not proven:** general HTTP parsing/content handling, HTTPS/TLS, non-80
  port behavior, negative DNS/connect/receive paths on hardware, concurrent
  socket/select workloads, exhaustive close/resource reclamation, libc
  POSIX/VFS descriptor compatibility, MaiaScript socket bindings, WCET or
  network guarantees. The `mem` reading was taken before the socket test, not
  after it.

## Native bounded HTTP GET over lwIP sockets on Tab5 — 2026-12-05

- **Implementation:** `network/lwip_port/http_client.c` adds
  `maia_http_get_ipv4`, which uses the product's BSD socket API without a
  FreeRTOS/ESP-IDF runtime. The caller supplies an IPv4 address in network byte
  order, host header, path, timeout and body buffer. The shell
  `http-get <host> [path] [port]` resolves through the existing DHCP DNS path.
  The request is HTTP/1.0 GET with `Connection: close` and
  `Accept-Encoding: identity`.
- **Bounds and behavior:** response headers are capped at 1,024 bytes; the
  shell body buffer is capped at 2,048 bytes and allocated from the Maia heap.
  Header parsing validates HTTP/1.x final status lines and `Content-Length`,
  including case-insensitive header names, duplicate-length consistency and
  incomplete bodies. `Content-Length` and connection-close framing are
  supported. Transfer encodings (including chunked), TLS, redirects, persistent
  connections and file/VFS output are not supported. The shell replaces
  control bytes before printing.
- **Host validation:** macOS arm64. `cmake --build --preset maia-host --target
  lwip_http_client_test shell_host_contract -j8` passed.
  `ctest --test-dir build -R
  '^(lwip_http_client_test|f0_flash_runner_test|lwip_sys_arch_test|shell_host_contract)$'
  --output-on-failure` passed 4/4. Tests cover fragmented headers/body,
  Content-Length and EOF framing, non-2xx status, malformed/incomplete
  responses, unsupported transfer encoding, header/body overflow, timeout,
  invalid host/path and close failure. `git diff --check` passed.
- **P4 build:** ESP RISC-V GCC `esp-14.2.0_20241119`, esptool 4.12.0;
  `cmake --build /tmp/maia-netif-p4 --target maia_m0_image -j8` passed.
  Image size: 1,128,032 bytes. SHA-256:
  `fe07b3ec3916c0094fb5313aebdd1c8540d730872325dad57036e2ddaafdbaf3`.
- **Protected device procedure:** the existing runner backed up the factory
  app, flashed this image, captured one boot, then restored the app:
  `/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-http-get-final-20261205-1625 --wifi-sta-test
  --wifi-ssid "<authorized test network>" --capture-seconds 260`.
  The credential was passed only through the protected local environment and
  is not included here or in the runner artifacts.
- **Observed on the exact image hash above:** association, DHCP, DNS, gateway
  ping and `http-get` passed. The shell printed
  `http-get: HTTP status=200 body=577 bytes` for `example.com`; the received
  HTML body was printed. The full runner report is **not a pass**: the following
  SNTP request timed out and `date` remained unsynchronized, so
  `probe_pass=false` although `http_get=true`. Restoration was independently
  verified; factory app SHA-256 was
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`, and
  the original shell was observed after reset.
- **Proves:** one real bounded HTTP GET, HTTP status/header parsing, body
  receive and socket close through the native MaiaRTOS/lwIP/Tab5 network path.
- **Not proven:** HTTP error/timeout/overflow paths on hardware, chunked,
  redirects, TLS/HTTPS, other servers/ports, concurrent sockets, browser
  rendering, VFS/file output, general POSIX compatibility or real-time
  guarantees. Host tests use socket mocks and do not establish device behavior
  for those paths.

## Native streamed HTTP download to MaiaVFS on Tab5 — 2026-12-05

- **Implementation:** `maia_http_get_ipv4_stream` delivers binary body chunks
  to a caller sink with a caller-provided byte limit. `http-download
  <host> <path> <file> [port]` writes those chunks through MaiaVFS using
  `CREATE_NEW`; the shell refuses to overwrite an existing destination, limits
  the body to 64 KiB, syncs before success and attempts to remove a newly
  created partial file on failure. The original buffered `maia_http_get_ipv4`
  remains available as a wrapper.
- **Host validation:** macOS arm64. Focused CTest selection
  `^(lwip_http_client_test|shell_host_contract|fatfs_test|lwip_sys_arch_test|f0_flash_runner_test)$`
  passed 5/5. HTTP tests cover binary bytes (including NUL), fragmented
  streaming, declared/EOF size limits, sink failure and timeout after a slow
  callback. `fatfs_test` verifies the VFS create-new collision contract.
  `git diff --check` passed.
- **P4 build:** ESP RISC-V GCC `esp-14.2.0_20241119`, esptool 4.12.0;
  `cmake --build /tmp/maia-netif-p4 --target maia_m0_image -j8` passed.
  Image size: 1,129,840 bytes. SHA-256:
  `08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`.
- **Device procedure:** the safeguarded runner read back and validated the
  current factory app, flashed the preceding image build
  (`d359d1c996697fe65ed2d7b5d5c4412d06321b183071c05d27571ee99bdbf47f`)
  and restored the app afterward:
  `/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
  /tmp/maia-netif-p4/maia_m0.bin --out
  ../maia-rtos-recovery/tab5-http-download-20261205-1636 --wifi-sta-test
  --wifi-ssid "<authorized test SSID>" --capture-seconds 300`.
  The runner prompts for the Wi-Fi password without echo in an interactive
  terminal; no credential is stored in this repository or capture.
- **Observed limitation:** the image booted and reached the native shell, but
  the STA disconnected with reason 15 before obtaining IPv4. DHCP, DNS, HTTP
  GET and HTTP download therefore were not reached in this run; the download
  path `/sd/maia-http-18ee733ad969fd50.html` was not created. Mark physical
  download acceptance **NOT RUN**, not failed. Do not infer the command's
  hardware behavior from the build or mocked sockets.
- **Final-image limitation:** after the attempt, VFS `sync` gained a bounded
  retry on transient `MAIA_VFS_BUSY`, and the HTTP deadline is checked after
  each synchronous sink callback. The final image hash above was rebuilt but
  not flashed. The final image still needs the physical gate.
- **Restoration:** report `restore_verified=true`, factory app hash
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`,
  and `restore_shell_seen=true`. Raw UART and runner artifacts are in
  `../../../maia-rtos-recovery/tab5-http-download-20261205-1636/`.
- **Next physical procedure:** after STA association is available, rerun the
  same command with the interactive password prompt (use `--capture-seconds
  340` with the current runner). The runner will download
  `example.com` to a unique `/sd/maia-http-*.html` path, read it back with
  `cat`, remove it with `rm`, and verify that the file is absent. Its global
  pass also requires the existing SNTP/date checks; report the individual
  download/readback/removal fields separately if SNTP fails.

### Final-image hardware acceptance — 2026-12-05

- **Runner command:** run from the repository root with
  `MAIA_WIFI_PASSWORD` supplied in the process environment; its value is
  intentionally omitted:
  `/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image /tmp/maia-netif-p4/maia_m0.bin --out ../maia-rtos-recovery/tab5-http-download-20261205-2135 --wifi-sta-test --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 300`.
- **Image:** the final P4 image above, SHA-256
  `08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`
  (1,129,840 bytes), was flashed by the safeguarded runner after the factory
  app backup validated.
- **Network and HTTP:** STA associated to the previously validated test AP;
  DHCP bound `192.168.1.34/24` with gateway and DNS `192.168.1.1`;
  `example.com` resolved to `172.66.147.243`; gateway ping replied; HTTP GET
  and download both returned status 200 with a 577-byte body.
- **File acceptance:** the downloaded `/sd/maia-http-18ee8360b9488fb0.html`
  was read back with `cat` and its full `Example Domain` HTML body matched the
  response. `rm` removed it; a subsequent `cat` reported that it could not
  open the path. Runner fields `http_download`, `download_readback` and
  `download_removed` were all true.
- **Run result and restoration:** no fatal marker; `probe_pass=true`,
  `restore_verified=true`, and `restore_shell_seen=true`. The restored factory
  app SHA-256 was
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  SNTP synchronized and `date` advanced, so the runner's overall result also
  passed. The earlier reason-15 attempt above remains historical and is
  superseded for final-image acceptance by this run.
- **Privacy and artifacts:** the runner masked the Wi-Fi password in the
  captured shell log. Report, sanitized UART capture, and flash backups are in
  `../../../maia-rtos-recovery/tab5-http-download-20261205-2135/`.
- **Scope:** this proves the successful HTTP download/readback/removal path on
  this device and network. HTTP error/timeout behavior, collision refusal,
  size-limit enforcement and partial-file cleanup are not thereby hardware-
  validated; retain their existing host-test status.

### Existing-destination collision acceptance — 2026-12-05

- **Runner command:** run from the repository root with
  `MAIA_WIFI_PASSWORD` supplied in the process environment; its value is
  intentionally omitted:
  `/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image /tmp/maia-netif-p4/maia_m0.bin --out ../maia-rtos-recovery/tab5-http-collision-20261205-2150 --wifi-sta-test --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 360`.
- **Result:** the final image (`08d0b2d9…`) downloaded 577 bytes to
  `/sd/maia-http-18ee83ec9b4eb228.html`. The runner read the file, attempted
  the same download again, and observed
  `http-download: destination exists; choose another file`. The subsequent
  `cat` output was identical to the first readback; the runner reports
  `download_collision_refused=true` and
  `download_preserved_after_collision=true`. It then removed the file and
  confirmed the path was absent.
- **Overall result:** `probe_pass=true`, no fatal marker,
  `restore_verified=true`, and `restore_shell_seen=true`. Association, DHCP,
  DNS, ping, HTTP GET, SNTP and date gates also passed. The restored factory
  app hash matches the prior acceptance:
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
- **Privacy and artifacts:** the runner masked the Wi-Fi password in the
  captured shell log. Report, sanitized UART capture, and flash backups are in
  `../../../maia-rtos-recovery/tab5-http-collision-20261205-2150/`.
- **Scope:** this validates refusal and preservation for one existing file on
  this device. The 64 KiB limit, HTTP failures and partial-file cleanup remain
  host-tested only.

## Controlled HTTP download edge fixture on Tab5 — 2026-12-06

- **Fixture:** `tests/hardware/http_download_fixture.py` serves only fixed
  `/health`, `/oversize` and `/truncated` responses and binds to one explicit
  IPv4 address. The oversized response declares 65,537 bytes; the truncated
  response declares 2,048 and sends 1,024 bytes. Wildcard binds are rejected.
- **Host validation:** `f0_flash_runner_test` and
  `http_download_fixture_test` passed (2/2); the full host suite passed
  123/123 after the final runner changes. The P4 XIP image rebuilt successfully with
  unchanged SHA-256
  `08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`.
- **First guarded device attempt:** the Tab5 associated and obtained
  `192.168.1.34/24`, but both fixture downloads timed out. The destination
  paths were absent afterward. The runner verified restoration of the factory
  app hash `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
- **Connectivity diagnosis:** a second guarded run also associated and obtained
  DHCP, but `ping 192.168.1.16 1` from the Tab5 received no reply and both HTTP
  requests timed out. The fixture recorded no requests from the device. The
  macOS application firewall was disabled; a host ping sourced from
  `192.168.1.16` reached gateway `192.168.1.1`. The route to the Tab5 address
  selected `en1`, but the host had no ARP neighbor entry for `192.168.1.34`.
  These observations indicate a host/AP peer-reachability issue; client
  isolation is plausible but not proven.
- **Result at that time:** the physical 64 KiB rejection and partial-body cleanup acceptance
  is **NOT RUN**. An absent destination after a connection timeout does not
  prove cleanup of a file that received body bytes. The second run restored
  the factory app, verified its hash and observed the restored `msh>` shell.
- **Artifacts:** both complete attempts, sanitized captures, reports, image
  backup and restoration logs are in
  `../../../maia-rtos-recovery/tab5-http-download-edge-20261206-01/` and
  `../../../maia-rtos-recovery/tab5-http-download-edge-20261206-02/`.
- **Historical next step (superseded by the successful run below):** provide a host address reachable by the Tab5 on its associated
  network (or enable peer-to-peer LAN traffic), then rerun the dedicated
  `--wifi-download-edge-test`. Keep the size-limit and partial-file cleanup
  hardware claims pending until the fixture receives both requests and the
  runner observes the expected HTTP errors and absent paths.

## Final-image HTTP size-limit and truncated-body acceptance — 2026-12-05

- **Environment:** Tab5 ESP32-P4 rev v1.3; native MaiaRTOS image SHA-256
  `08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`;
  macOS fixture `192.168.1.27:18080`; runner/fixture revision `98b5ec8`.
  The local date was December 5; the recovery directory retains the earlier
  December 6 naming convention.
- **Procedure:** with the previously authorized test password supplied only
  through `MAIA_WIFI_PASSWORD`, start the fixture with
  `python3 tests/hardware/http_download_fixture.py --bind-address 192.168.1.27 --port 18080`,
  verify `/health`, then run:

  ```sh
  /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
    tests/hardware/run_f0_flash_probe.py \
    --port /dev/cu.usbmodem1301 --image /tmp/maia-netif-p4/maia_m0.bin \
    --out ../maia-rtos-recovery/tab5-http-download-edge-20261206-04 \
    --wifi-download-edge-test --http-fixture-host 192.168.1.27 \
    --http-fixture-port 18080 --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" \
    --capture-seconds 240
  ```

  Use a new recovery directory for each repetition. The protected runner
  backs up and validates the reference app before writing the native image,
  then restores the reference app.
- **Actual target results:** association and DHCP `192.168.1.34/24` passed.
  The native image received a host ping reply (305.387 ms). The fixture
  logged both `/oversize` and `/truncated` requests from `192.168.1.34`.
  The declared 65,537-byte response produced
  `http-download: response body exceeds 64 KiB`; `cat` confirmed
  `/sd/ofd4278a8.bin` absent. The response sending 1,024 of 2,048 declared bytes
  produced `http-download: malformed or incomplete HTTP response`; `cat`
  confirmed `/sd/pfd4278a8.bin` absent.
- **Recovery:** `probe_pass=true`, no fatal marker, `restore_verified=true`
  and `restore_shell_seen=true`. Restored app SHA-256:
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  The fixture was stopped after the test.
- **Artifacts:** `report.json`, sanitized `probe-boot-1.log`, `fixture.log`,
  flash/restore `run.log` and app backups are in
  `../../../maia-rtos-recovery/tab5-http-download-edge-20261206-04/`.
  Attempt `-03` was interrupted during the initial backup command, before
  any flash write; it is not an HTTP test result.
- **Diagnostic correction:** a ping to the reference firmware after restoration
  cannot qualify connectivity of the native image. The owner confirmed the
  Mac's network; the earlier macOS association message was not sufficient to
  establish disconnection. The cause of the earlier `.16` timeouts remains
  unconfirmed; this run does not prove AP isolation.
- **Scope:** **HARDWARE-TESTED, LIMITED** for header-declared oversize rejection
  and cleanup after this truncated transfer, superseding the earlier NOT RUN
  acceptance. No firmware source changed. Host CTest remains 123/123.
  Other transport/write/cleanup failures, power-loss recovery, POSIX
  replacement semantics and TLS are not qualified. The close-delimited
  overflow case is tested separately below.

## Close-delimited HTTP body overflow on Tab5 — 2026-12-05

- **Fixture:** extended `tests/hardware/http_download_fixture.py` with `/close`,
  returning HTTP/1.0 and a fixed 65,537-byte body, with neither
  `Content-Length` nor `Transfer-Encoding`; the server closes after the body.
  The host fixture test asserts both headers are absent and reads the exact
  body length. The runner now checks the same 64 KiB error and destination
  cleanup for this EOF-delimited case.
- **Host validation:** `ctest --preset maia-host -R
  '^(f0_flash_runner_test|http_download_fixture_test)$' --output-on-failure`
  passed (2/2). These tests cover the EOF-delimited payload, the runner's
  expected error/missing-file predicates, and negative result parsing.
  Firmware source did not change; the tested image SHA-256 is
  `08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`.
- **Reproduction:** provide `MAIA_WIFI_PASSWORD` in the local environment
  without recording its value, then run:

  ```sh
  python3 tests/hardware/http_download_fixture.py \
    --bind-address 192.168.1.27 --port 18080
  PYTHONDONTWRITEBYTECODE=1 \
    /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
    tests/hardware/run_f0_flash_probe.py \
    --port /dev/cu.usbmodem1301 --image /tmp/maia-netif-p4/maia_m0.bin \
    --out ../maia-rtos-recovery/tab5-http-download-no-content-length-20261205-01 \
    --wifi-download-edge-test --http-fixture-host 192.168.1.27 \
    --http-fixture-port 18080 --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" \
    --capture-seconds 240
  ```

  Use a fresh `--out` directory for each run. The runner validates a factory
  app backup before flashing and restores it after the probe.
- **Target:** on Tab5 ESP32-P4 rev v1.3, the native MaiaRTOS image associated
  to `MONTEIRO_GSM BAHIA 2.4G`, obtained DHCP `192.168.1.34/24`, and received
  the fixture's ping at `192.168.1.27` (324.098 ms). The fixture logged
  `/close` from `192.168.1.34`. Shell output was
  `http-download: response body exceeds 64 KiB`; `cat` confirmed
  `/sd/c87e48580.bin` absent. In the same run, the declared-length overflow
  and truncated-body cases also passed.
- **Recovery and artifacts:** `probe_pass=true`, no fatal marker,
  `restore_verified=true`, and `restore_shell_seen=true`. Factory app SHA-256:
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Fixture log, sanitized UART capture, report and flash/restore logs are in
  `../../../maia-rtos-recovery/tab5-http-download-no-content-length-20261205-01/`.
  The fixture was stopped after the run.
- **Observed limitation:** `wifi status` reported RX frames with error counter
  7 later in the run; HTTP requests succeeded and the remote status was 0.
  The counter was not investigated in this acceptance. No new firmware code
  or hardware register behavior was introduced.
- **Scope:** **HARDWARE-TESTED, LIMITED** for a fixed-size EOF-delimited body
  exceeding 64 KiB and cleanup of its new destination. This does not test
  unbounded transfer duration, other transport/VFS failures, write/sync/close
  injection, TLS, or POSIX replacement semantics.

## Host-injected HTTP download VFS failures — 2026-12-06

- **Scope:** host regression only. `http_download_vfs_failure_test` invokes
  the actual `MaiaShell::cmd_http_download` implementation with controlled
  HTTP/DNS and VFS functions. It verifies the successful path plus:
  - write failure after the first 3-byte body chunk, explicit VFS error, and
    removal of the partial destination;
  - sync failure after all 6 bytes, explicit VFS error, and destination
    removal;
  - three close failures, explicit close error, a successful cleanup retry,
    and removal of the destination. The test verifies four close attempts
    and two retry ticks.
- **Environment:** macOS arm64, Apple Clang 21.0.0, CMake preset `maia-host`.
- **Commands and results:**

  ```sh
  cmake --preset maia-host
  cmake --build --preset maia-host --target product_terminal_test fatfs_test \
    lwip_http_client_test http_download_vfs_failure_test -j8
  ctest --preset maia-host -R \
    '^(product_terminal_test|fatfs_test|lwip_http_client_test|http_download_vfs_failure_test)$' \
    --output-on-failure
  git diff --check
  ```

  Build passed; CTest passed 4/4; `git diff --check` passed.
- **Hardware:** **NOT RUN.** The test substitutes VFS calls and does not
  exercise FatFs, SD transport, or physical write/sync/close failures. No
  firmware image was built or flashed for this host-only test.

## Teste A/B do perfil IRQ-only SDIO do C6 — 2026-12-06

- **Objetivo e escopo:** testar a entrega do evento SDIO sem polling periódico
  e comparar com a imagem padrão. A opção `MAIA_DIAGNOSTIC_C6_IRQ_ONLY` é
  opt-in; o build padrão mantém o fallback de status de 100 ms. Nenhuma
  alteração foi feita no firmware do C6.
- **Build e host:** ambos os alvos `maia_m0_image` foram compilados com
  Espressif GCC 14.2.0 e empacotados com esptool.py 4.12.0; a validação de
  estrutura da imagem passou. A string `[C6] IRQ-only diagnostic: periodic
  status polling disabled` existe somente no binário IRQ-only. CTest focado
  (`tab5_sdio_irq_test`, `tab5_c6_rpc_test`, `f0_flash_runner_test`) passou
  3/3.
- **Procedimento físico:** Tab5 ESP32-P4 rev v1.3, porta
  `/dev/cu.usbmodem1301`, runner protegido
  `tests/hardware/run_f0_flash_probe.py`, captura de 60 s; após `msh>`, enviou
  `wifi scan` e `wifi status` com intervalo de 10 s. Um diretório `--out`
  distinto foi usado para cada imagem.
- **IRQ-only:** o boot registrou `SDIO init=0`, `SDIO IRQ routed to kernel` e
  a marca diagnóstica, mas o log registrou `no INIT event after 5 s`.
  `wifi scan` terminou com `wifi: scan failed` e `wifi status` mostrou
  `C6 link: waiting init`, `Wi-Fi RPC: not initialized`, RX 0/erros 0.
  `probe_pass=false`, sem marcador fatal.
- **Controle padrão:** com polling mantido, o handshake registrou INIT do chip
  `0x0D`, enviou host config, e `wifi scan` encontrou 7 redes, incluindo
  `MONTEIRO_GSM BAHIA 2.4G`. `wifi status` confirmou `C6 link: ready`,
  `Wi-Fi RPC: initialized` e status remoto 0. `probe_pass=true`, sem marcador
  fatal.
- **Restauração:** ambos os relatórios indicam `restore_verified=true`; o app
  salvo tinha hash SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Os logs de restauração mostram o shell original `msh>`. Capturas UART,
  relatórios e logs completos do runner:
  [IRQ-only](../../../maia-rtos-recovery/tab5-sdio-irq-only-20261206/) ·
  [controle padrão](../../../maia-rtos-recovery/tab5-sdio-default-control-20261206/).
- **Resultado e limitação:** o A/B demonstra que o scan concluiu com o fallback
  nesta execução e não concluiu sem ele. A causa do INIT ausente não foi
  isolada; este teste não comprova se a linha IRQ deixou de sinalizar ou se
  houve falha posterior no caminho de serviço. A IRQ física permanece
  **NOT VALIDATED**; não remover o fallback. A seção
  [C6 SDIO IRQ encaminhada ao kernel](#c6-sdio-irq-encaminhada-ao-kernel--2026-12-03)
  registra o desenho e os testes host do handler.

## Contadores do perfil IRQ-only SDIO do C6 — 2026-12-06

- **Implementação e validação:** adicionados contadores saturantes limitados a
  65.535, somente no perfil opt-in `MAIA_DIAGNOSTIC_C6_IRQ_ONLY`. O incremento
  usa load/store relaxed sem operação RMW; o teste host verifica incremento e
  saturação sem wrap. A imagem padrão não contém as mensagens `IRQ-DIAG`.
- **Ambiente e comandos:** macOS arm64, Apple Clang 21.0.0, CMake preset
  `maia-host`; imagem P4 com GCC Espressif 14.2.0 e empacotamento esptool.py
  4.12.0. Ambos os builds P4 (`maia_m0_image`, padrão e IRQ-only) passaram;
  CTest focado (`tab5_sdio_irq_test`, `tab5_c6_irq_diag_test`,
  `tab5_c6_rpc_test`, `f0_flash_runner_test`) passou **4/4**; `git diff
  --check` passou. A checagem de strings encontrou `IRQ-DIAG` somente na imagem
  opt-in.

  ```sh
  cmake --build --preset maia-host --target \
    tab5_sdio_irq_test tab5_c6_irq_diag_test tab5_c6_rpc_test -j8
  ctest --preset maia-host -R \
    '^(tab5_sdio_irq_test|tab5_c6_irq_diag_test|tab5_c6_rpc_test|f0_flash_runner_test)$' \
    --output-on-failure
  cmake --build /tmp/maia-c6-irq-probe-20261206 --target maia_m0_image -j8
  cmake --build /tmp/maia-c6-irq-default-20261206 --target maia_m0_image -j8
  git diff --check
  ```

- **Execução física:** Tab5 ESP32-P4 rev v1.3, `/dev/cu.usbmodem1301`, runner
  protegido `tests/hardware/run_f0_flash_probe.py`, imagem SHA-256
  `09ede20bcfeaae92b13fa0dead2e43a30cf88911566813494d7fd46f3dbb52bf`,
  captura de 45 s. Após `msh>`, foram enviados `wifi scan` e `wifi status`
  (intervalo de 10 s). Sem marcador fatal, mas sem marcador de link/RPC pronto;
  `probe_pass=false` (o runner retornou código 1 por esse resultado).
- **Contadores observados:** serviço no core 0; `irq=0xFFFFFFFF` (sentinela,
  callback não observado), `callback=0`, `latch=0`, `notify_ok=0`,
  `notify_err=0`, `wait_ok=0`, `wait_timeout=484`, `wait_err=0`,
  `task_latch=0`, `polls=0`, `rearm_err=0`. O estado remoto lido uma vez antes
  da espera foi `int_raw=0x00484800`. `remote_nonzero=0` porque o polling foi
  intencionalmente desabilitado; não representa uma leitura periódica.
  `wifi scan` falhou e `wifi status` permaneceu em `waiting init`.
- **Interpretação limitada:** nesta execução, a callback do handler não foi
  alcançada; portanto não houve latch/notify/wake da tarefa. O valor inicial de
  `int_raw` não prova que a linha elétrica SDIO tenha sido assertada. O teste
  não distingue ausência de sinal do C6, configuração/status da controladora
  P4 ou outra falha anterior à callback. A IRQ física segue **NOT VALIDATED**;
  manter o fallback de 100 ms. A verificação pendente está registrada em
  [UQ-023](OPEN_QUESTIONS.md#uq-023-c6-sdio-irq-delivery-to-p4).
- **Restauração:** `restore_verified=true`; hash SHA-256 do app salvo
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  O boot restaurado mostrou o shell original `msh>`. Captura UART, relatório,
  logs do runner e backups:
  [diagnóstico de contadores](../../../maia-rtos-recovery/tab5-sdio-irq-counters-20261206/).

## Gate global de IRQ do SDHOST no Tab5 — 2026-12-06

- **Causa e alteração:** o snapshot inicial no Tab5 mostrava `SDHOST.CTRL=0`
  enquanto a máscara do cartão ainda estava desabilitada. O ESP32-P4 TRM
  identifica `CTRL.INT_ENABLE` (bit 4) como habilitação global da saída de
  interrupção; configurar apenas `INTMASK.IO_SLOT1` (bit 17) não habilitava
  essa saída. `maia_tab5_sdio_irq_enable()` agora habilita o bit global junto
  com a máscara SDIO e rastreia a propriedade do bit para não limpar uma
  habilitação preexistente ou ainda necessária a outras fontes. O fallback de
  status de 100 ms permanece no build padrão; o perfil IRQ-only é opt-in e o
  firmware do C6 não foi alterado.
- **Fontes primárias:** [ESP32-P4 Technical Reference Manual, §59.13,
  p. 3428](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3428);
  cópia online consultada em 2026-12-06, sem revisão identificada no documento
  baixado. O ESP-IDF v5.4.2 no commit
  [`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0)
  habilita as máscaras padrão e a saída global em
  [`sdmmc_host.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_sdmmc/src/sdmmc_host.c#L479-L490);
  [`sdmmc_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/sdmmc_ll.h#L36)
  define o evento do slot 1 como bit 17 e
  [mapeia a habilitação global](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/sdmmc_ll.h#L783-L785)
  para `CTRL.INT_ENABLE`.
- **Host/build:** macOS arm64, Apple Clang 21.0.0, preset `maia-host`;
  imagem P4 com GCC Espressif 14.2.0 e esptool.py 4.12.0. Os cinco testes
  focados (`tab5_sdio_irq_control_test`, `tab5_sdio_irq_test`,
  `tab5_c6_irq_diag_test`, `tab5_c6_rpc_test`, `f0_flash_runner_test`) passaram
  **5/5**. Os builds P4 padrão e IRQ-only passaram; `IRQ-DIAG` existe somente
  na imagem opt-in; `git diff --check` passou.

  ```sh
  cmake --preset maia-host
  cmake --build --preset maia-host --target \
    tab5_sdio_irq_control_test tab5_sdio_irq_test tab5_c6_irq_diag_test \
    tab5_c6_rpc_test -j8
  ctest --preset maia-host -R \
    '^(tab5_sdio_irq_control_test|tab5_sdio_irq_test|tab5_c6_irq_diag_test|tab5_c6_rpc_test|f0_flash_runner_test)$' \
    --output-on-failure
  cmake --build /tmp/maia-c6-irq-probe-20261206 --target maia_m0_image -j8
  cmake --build /tmp/maia-c6-irq-default-20261206 --target maia_m0_image -j8
  git diff --check
  ```

- **Aceitação física:** Tab5 ESP32-P4 rev v1.3, runner protegido
  `tests/hardware/run_f0_flash_probe.py`, captura de 45 s. A imagem
  `maia_m0.bin` tinha SHA-256
  `f4611f16c36a5351068e033c858ad39b79a48cd3b455877060bf925e7029b5f9`.
  Snapshot pré-habilitação: `CTRL=0`, `INTMASK=0`, `CCCR_INT_ENABLE=0x03`,
  rota CLIC linha 19 (`map=0x13`, `control=0x3FC00100`). Após habilitar:
  `CTRL=0x10`, `INTMASK=0x00020000`, CCCR `0x03`, mesma rota CLIC.
- **Caminho IRQ:** serviço e IRQ no core 0; `callback=2`, `latch=1`,
  `notify_ok=2`, `notify_err=0`, `wait_ok=2`, `wait_timeout=0`, `wait_err=0`,
  `task_latch=0`, `rearm_err=0`. O latch foi reconhecido no callback antes da
  tarefa; as duas notificações acordaram a tarefa. `polls=2` conta as duas
  drenagens do estado do slave iniciadas por esses wakes; não representa o
  fallback periódico, desativado neste perfil (marcador
  `periodic status polling disabled`). INIT do chip `0x0D` chegou, a
  configuração do host foi enviada e `wifi scan` encontrou 6 APs, incluindo
  `MONTEIRO_GSM BAHIA 2.4G`. `wifi status` confirmou C6/RPC prontos; STA ficou
  desconectada e sem IPv4 nesta execução.
- **Resultado/restauração:** `probe_pass=true`, sem marcador fatal e
  `restore_verified=true`. O backup do app tinha 2.093.696 bytes e SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`; o boot
  restaurado retornou ao shell original `msh>`. Relatório, capturas UART,
  logs do runner e backups:
  [teste do gate global](../../../maia-rtos-recovery/tab5-sdio-irq-global-gate-counters-20261206/).
- **Limite:** a entrega SDIO pelo SDHOST/CLIC e o caminho até a tarefa foram
  exercitados no hardware sem polling periódico. Não foi feita captura com
  analisador lógico do nível elétrico da linha. O fallback padrão permanece
  ligado até a decisão separada de removê-lo.

## Fonte de entropia SAR ADC portada do bootloader ESP-IDF — 2026-12-06

- **Decisão:** para TLS, o owner escolheu portar o procedimento
  `bootloader_random_enable/disable` do ESP-IDF v5.4.2: coletar uma semente
  curta pelo SAR ADC e desligar a rota. Isso substitui, apenas para uma futura
  semente criptográfica, a decisão anterior de não usar a rota SAR (UQ-020). O
  `LWIP_RAND` continua no gerador pseudoaleatório `maia_esp32p4_random`.
- **Fontes primárias (ESP-IDF
  [`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0), Apache-2.0):**
  [`bootloader_random_esp32p4.c` L48-L101](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_random_esp32p4.c#L48-L101)
  (enable/disable),
  [`bootloader_random.c` L41-L83](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_random.c#L41-L83)
  (laço de preenchimento: espera de 360×16 ciclos por byte, XOR com o LP timer),
  [`esp_rom_regi2c_esp32p4.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_rom/patches/esp_rom_regi2c_esp32p4.c)
  (master REGI2C analógico) e os mapas de registradores em
  `components/soc/esp32p4/register/soc/` (`adc_reg.h`, `hp_sys_clkrst_reg.h`,
  `i2c_ana_mst_reg.h`, `lp_adc_reg.h`, `lpperi_reg.h`, `pmu_reg.h`) e
  `components/soc/esp32p4/include/soc/regi2c_saradc.h`. Os campos da rota
  (`ENT_VDD_GRP1`, `DTEST_VDD_GRP1`) não aparecem no TRM v1.3; o significado
  elétrico continua apenas como intenção do fornecedor.
- **Alterações em relação ao upstream:** sem headers/runtime ESP-IDF ou ROM;
  10 registradores capturados e restaurados em ordem inversa com leitura de
  confirmação (ANA_CONF1/2 comparados sob `0x00FFFFFF`, pois [31:24] são
  status RO); registradores SAR REGI2C 0x0/0x1/0x9 restaurados como
  encontrados; toda espera é limitada; o DONE antigo do SAR1 é limpo antes da
  espera; escritas REGI2C conferidas (`reg0=0x76`, `reg1&0xF=0x8`,
  `reg9&0x1F=0x10`); falha de restauração vira `FAULTED` permanente; buffer
  zerado em qualquer falha. Toda a chamada segura `maia_arch_irq_save()`
  (lock global e IRQ local), até ~1,2 ms para 64 bytes a 360 MHz. O chamador
  deve excluir outros usuários de SAR ADC/REGI2C/`PMU_RF_PWC`, inclusive as
  rotinas PSRAM MPLL.
- **Host:** macOS arm64, Apple Clang 21.0.0. `esp32p4_entropy_sar_test` (MMIO e
  REGI2C simulados, `-Werror`) cobre sucesso com restauração completa,
  argumentos inválidos e master ocupado sem escritas, rota indisponível,
  timeout de conversão e falha de restauração permanente: **PASS**.

  ```sh
  cmake -S . -B build && cmake --build build --target esp32p4_entropy_sar_test
  ctest --test-dir build -R esp32p4_entropy_sar_test --output-on-failure
  cmake -S . -B /tmp/maia-sar-entropy-p4 \
    -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
    -DMAIA_NATIVE_PROBE_SAR_ENTROPY=ON
  cmake --build /tmp/maia-sar-entropy-p4 --target maia_sched_probe_ram
  python -m esptool --chip esp32p4 elf2image --output sar-entropy.bin \
    /tmp/maia-sar-entropy-p4/maia_sched_probe_ram.elf
  python tests/hardware/run_native_scheduler_probe.py --image sar-entropy.bin \
    --log run-N.log --success-marker MAIA_SAR_ENTROPY_PASS \
    --failure-marker MAIA_SAR_ENTROPY_FAIL
  ```

- **Tab5 (ESP32-P4 rev v1.3, esptool 4.12.0, RAM-only, sem gravação de flash):**
  duas cargas independentes, cada uma com duas coletas de 64 bytes. Gate de
  dependências nativas do probe: PASS. Estado inicial idêntico nas duas cargas:
  `20e0b13e 00000009 7fff0000 09000000 80000000 00000000 00001000 403fc120 0000a1fe 00000000`.
  Em todas as coletas: `result=0 stage=5 div=4 target=100 sar_before=006000
  sar_active=766810 restored=1 unchanged=1`; `done_cycles` 9534–9638,
  `collect_cycles` 456212–456380. Bits 1 por 512: 258, 268, 253, 291. Primeiras
  amostras de 16 bytes: `8e53eb52…`, `d1dc850f…`, `507dc8ec…`, `96a365af…`;
  todas distintas entre coletas e entre cargas. Marcador final
  `MAIA_SAR_ENTROPY_PASS entropy=VENDOR_PROCEDURE_UNQUALIFIED`. Após reset, o
  app da flash voltou ao `msh>`.
- **Artefatos (SHA-256):** `sar-entropy.bin`
  `700c7bd9c9fc00745e7734cbd9b0d9da5a7e65e894bbc3445a7e4957ca30a5c8`;
  `maia_sched_probe_ram.elf`
  `05b27c4089562529f10a7b708c3b17b94e4a98e1a6ed081d32efb32585fc20ae`;
  logs `run-1.log` `da56dc41…`, `run-2.log` `46bff450…`. Em
  [native-sar-entropy-20261206](../../../maia-rtos-recovery/native-sar-entropy-20261206/)
  com `SHA256SUMS`.
- **Limites:** comprova no hardware a ativação, a conversão, a coleta e a
  restauração exata do estado observado, não a qualidade criptográfica. Não houve
  teste estatístico (NIST SP 800-90B/dieharder), nem medição de min-entropia,
  boot a frio, temperatura/tensão, comportamento com o ADC em uso ou estado
  pós-boot do produto. O byte é XOR de leituras repetidas de `WDEV_RND_REG` com
  o byte baixo do LP timer; parte da variação pode vir do timer. Classificação: VENDOR_PROCEDURE_UNQUALIFIED
  (UQ-024). A semente só deve alimentar um DRBG padronizado (p. ex. CTR/HMAC
  DRBG do Mbed TLS), sem expor o fluxo bruto como CSPRNG.

## DRBG de entropia Mbed TLS semeado pelo SAR no produto — 2026-12-06

- **Escopo:** interface genérica `maia_entropy_seed/get_bytes/mbedtls_rng/state`
  (`include/maia/services/entropy.h`, `services/entropy.c`), binding da placa
  `maia_tab5_entropy_seed` (`boards/m5stack/tab5/entropy_seed.c`), chamada em
  `boot_main.c` logo após `maia_display_init` (PSRAM MPLL pronto) e antes da
  criação de tarefas e do core 1, e `maia_sched_started()` no kernel.
- **Biblioteca:** Mbed TLS 3.6.8 LTS, tag `v3.6.8`, commit
  `eea50bd0fe804a43caff1ff97318331a5dad28c0`, tarball SHA-256
  `bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b`
  (igual ao publicado no release
  <https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8>), Apache-2.0.
  Só `aes.c`, `ctr_drbg.c`, `platform_util.c` são ligados; config
  `crypto/mbedtls_port/include/maia_mbedtls_config.h` com
  `MBEDTLS_NO_PLATFORM_ENTROPY`, sem `MBEDTLS_ENTROPY_C`.
- **Desenho:** CTR_DRBG AES-256 com função de derivação (NIST SP 800-90A),
  entropy_len 192, nonce_len 64, personalização "MaiaRTOS entropy service v1",
  reseed interval `INT_MAX`. O pool bruto fica na pilha do boot e é zerado; um
  descritor estático vazio faz qualquer reseed falhar fechado. Chunks totalmente
  constantes ou iguais ao anterior são rejeitados (HEALTH). Uma tentativa por
  boot; falhas são persistentes até reboot. `mbedtls_hardware_poll` não é usado:
  polling SAR em runtime conflitaria com a exclusão SAR/REGI2C/PSRAM MPLL.
- **Host:**
  ```sh
  cmake -S . -B build && cmake --build build -j8 && ctest --test-dir build -j8
  ```
  128/128 PASS, incluindo `entropy_service_test` (self-tests NIST AES/CTR_DRBG,
  saída idêntica a um CTR_DRBG de referência com os mesmos bytes, pedido de
  2500 bytes fatiado, PERM/ALREADY/INVALID/SOURCE/HEALTH, falha fechada por
  esgotamento de reseed e balanço do mutex) e `scheduler_smp_test`
  (`maia_sched_started()` falso após init com core 0 online, verdadeiro após
  `maia_sched_start`).
- **Build P4:** `cmake -S . -B /tmp/maia-entropy-product-20261206
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake
  -DMAIA_ESPTOOL_EXECUTABLE=<esptool.py>` e `--target maia_m0_image`.
  `__bss_end` 0x4FF23F40, `__stack_top` 0x4FF27F40 (limite 0x4FF28000).
- **Tab5 (P4 v1.3), execução negativa (1ª imagem):** `run_f0_flash_probe.py
  --boots 2 --marker "[M2] Created 3 RTOS tasks" --observe-seconds 6
  --capture-seconds 20`. Ambos os boots: `[SEC] Entropy DRBG unavailable
  (error=-3, ...)`. Causa: o serviço usava `maia_sched_online_cores()!=0` como
  "escalonador iniciado", mas `maia_sched_init()` marca o core 0 online. O
  serviço falhou fechado como projetado; corrigido com `maia_sched_started()`.
  Arquivo: `../maia-rtos-recovery/tab5-entropy-drbg-product-20261206-perm-fail/`.
- **Tab5, execução final (mesmo comando):** imagem `maia_m0.bin` SHA-256
  `097990fae58407c14678118d22962b71b2be608099d1fdeda7a160c421224976`.
  Boot 1: `[SEC] Entropy DRBG seeded from SAR chunks=4 sample=0x49870FD0
  0xD9FDF303 (discarded)`; boot 2: `... sample=0xF96A296D 0x5489BBE1
  (discarded)`; ambos chegaram a `[M2] Created 3 RTOS tasks` e `msh>`, sem
  marcador fatal nem linhas de falha. `probe_pass=true`,
  `restore_verified=true`, app de fábrica `08cee753…` restaurado.
  Arquivo: `../maia-rtos-recovery/tab5-entropy-drbg-product-20261206/` com
  `SHA256SUMS` (logs `probe-boot-1.log` `b651ebeb…`, `probe-boot-2.log`
  `cdd9a453…`, `report.json` `981bb5cf…`, `maia_m0.elf` `6a3c2937…`).
- **Limites:** semente SAR segue `VENDOR_PROCEDURE_UNQUALIFIED` (UQ-024); as
  checagens só detectam fonte travada. Hardware exercitou semeadura e geração
  no contexto de boot; o caminho com mutex em tarefas, concorrência SMP e
  esgotamento de reseed são só HOST-TESTED. Sem reseed em runtime (comprometer
  o estado exige reboot para recuperar). Duas amostras distintas não medem
  qualidade. `LWIP_RAND` continua pseudoaleatório. TLS ainda não integrado.

## Cliente HTTPS verificado sobre lwIP — 2026-12-06

**Estado: HARDWARE-TESTED, LIMITED** para o GET MaiaPlatform e a recusa de
`example.com` com ISRG Root X1 na imagem final. Os ensaios abaixo distinguem
a implementação inicial, a correção da cadeia e o aceite final.
`network/lwip_port/https_client.c` implementa GET IPv4 sobre os sockets lwIP
com Mbed TLS 3.6.8 TLS 1.2. A conexão requer relógio de parede válido de SNTP,
usa SNI e verificação obrigatória de nome/cadeia, e recebe uma CA PEM explícita.
O shell expõe `https-get <host> [path] [port]`; o limite é 2.048 bytes de corpo
e 1.024 bytes de cabeçalho, conforme o cliente HTTP reutilizado. Não suporta
redirect, transferência chunked, conexões persistentes ou TLS além de 1.2.
O caminho não usa runtime FreeRTOS, Arduino ou ESP-IDF.

A âncora incorporada é ISRG Root X1. Origem oficial:
https://letsencrypt.org/certs/isrgrootx1.pem
SHA-256 do PEM embutido, sem o NUL de terminação C:
`22b557a27055b33606b6559f37703928d3e4ad79f110b407d04986e1843543d1`.
Fingerprint SHA-256 do certificado X.509:
`96:BC:EC:06:26:49:76:F3:74:60:77:9A:CF:28:C5:A7:CF:E8:A3:C0:AA:E1:1A:8F:FC:EE:05:C0:BD:DF:08:C6`.

**Host:** macOS arm64, Apple Clang; `cmake --preset maia-host`,
`cmake --build --preset maia-host -j8` e
`ctest --preset maia-host --output-on-failure` passaram (129/129). O fixture
TLS 1.2 local passou nos casos de certificado/nome válidos, CA desconhecida,
hostname divergente e relógio inválido; nos três negativos não recebeu
requisição HTTP. `lwip_http_client_test` e `f0_flash_runner_test` passaram.

**P4:** ESP RISC-V GCC `esp-14.2.0_20241119`, esptool 4.12.0. O alvo
`maia_m0_image` passou e gerou 1.229.280 bytes, SHA-256
`61029a3d49c0ecacfafc9d15f66787d700a20723cf4230668941df77a8685e3e`;
`f0_flash_image_test.py` aprovou os 6 segmentos e a janela SRAM. A configuração
inclui Mbed TLS PEM/base64 e fornece `mbedtls_ms_time()` pela fonte monotônica
MaiaRTOS; o timestamp civil para validade X.509 continua sendo SNTP.

**Tab5, primeira tentativa (2026-12-07):** HTTPS NOT RUN. Nessa tentativa,
o backup da aplicação de fábrica foi validado (2.093.696 bytes;
SHA-256 `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
A imagem MaiaRTOS foi gravada no offset `0x10000` e o hash da gravação foi
verified. However, the serial capture produced neither a recorded boot nor
`probe-boot-1.log`; the runner stayed active for more than 18 minutes without a
report and was interrupted. The protected restore path flashed the
backup, verified its hash and observed the `msh>` shell. The final report records
`boots: []`, `probe_pass: false`, `restore_verified: true` and
`restore_shell_seen: true`. There is no evidence that Wi-Fi, SNTP or
HTTPS commands were executed; do not classify as a TLS failure.
Artifacts: `../../../maia-rtos-recovery/tab5-https-20261207-1702/`.

**Runner and following trials (2026-12-07):** On macOS arm64, pySerial 3.5,
the runner now limits writes to 2 s and no longer calls the serial drain.
A host regression verified restore after a write timeout. In the
first trial with this change, association, DHCP, DNS, ping and plain
HTTP (200/577 bytes) passed. The capture ended at the echo of
`http-download`, without establishing the cause nor whether there was a partial write.
SNTP and HTTPS were not observed. Artifacts:
`../../../maia-rtos-recovery/tab5-https-bounded-20261207/`.

The dedicated profile `--wifi-sta-test --https-test` does not depend on plain HTTP
nor on microSD. It requires DHCP, SNTP, `date`, HTTP 200/69 bytes **from MaiaPlatform**
and disconnection; it reports `example.com` separately. The normal STA sequence and the
download edge profile remain separate. Focused CTest
`ctest --preset maia-host --output-on-failure -R '^(f0_flash_runner_test|https_client_test)$'`:
2/2, including absence of SNTP and a control response that does not mask a
MaiaPlatform failure.

Tab5, with the same P4 image: association and DHCP passed, SNTP synchronized
at 20:46:10 UTC, `date` confirmed the clock and both `https-get` returned
`certificate verification failed (CA, hostname, or validity)`. The specific cause
cannot be concluded from the message. On the Mac, TLS 1.2 verification of
MaiaPlatform with only ISRG Root X1 passed (HTTP 200, 69 bytes);
`example.com` did not chain to that anchor. The Mac result does not replace
the Tab5's. The Tab5 disconnected without fatal, `probe_pass=false`,
`https_get=false`, `https_example_result=certificate_rejected`. In both
subsequent attempts the restored hash matched the backup and the
`msh>` shell was observed. Sanitized capture and report:
`../../../maia-rtos-recovery/tab5-https-isolated-20261207/`
(`probe-boot-1.log` SHA-256 `b69c7a034b86aceff5ee43b2b086a932696f4392b336f6e52196a684442454d9`;
`report.json` SHA-256 `f5483d08cc1ca30783edf20cb7b99e91d6c6a07556f70dda83167a3ca4968276`).

<a id="suporte-a-p-384sha-384-na-cadeia-x509--2026-12-07"></a>
### P-384/SHA-384 support in the X.509 chain — 2026-12-07

Observation from the Mac (`openssl s_client -tls1_2 -showcerts`, with SNI
`www.maiaplatform.org` and the product's TLS 1.2 ciphers): the server
delivered the P-256 leaf, YE1 and Root YE P-384, followed by ISRG Root X2
P-384 signed by ISRG Root X1. The leaf, YE1 and Root YE use
ECDSA/SHA-384 signatures. The previous configuration only included P-256 and SHA-256 among
these curves and digests. It now enables P-384 and SHA-384 in the already vendored Mbed TLS
3.6.8 copy (`library/sha512.c` is the module that provides SHA-384);
the embedded anchor, the TLS 1.2 ciphers and the mandatory chain,
name and validity verification remain intact.

**Host:** offline fixture with a P-256 leaf, P-384 issuer and
ECDSA/SHA-384 signature, anchored in a test RSA root. Before the change it
failed with `MAIA_HTTP_GET_ERR_TLS_VERIFY` and no HTTP response; afterwards
it returned HTTP 200 with the expected body. On macOS arm64, `cmake --build
--preset maia-host -j8` and `ctest --preset maia-host --output-on-failure -j6`
passed, 129/129, including the CA/name/clock negatives.

**P4:** `maia_m0_image` with ESP RISC-V GCC `esp-14.2.0_20241119` and
esptool 4.12.0 passed the 6-segment validation. Image: 1.235.280 bytes
(+6.000), SHA-256
`c62b0bf5b15d902f8d757284858ad1d43b9065bf278d72d6f70a2374f88a76fc`.

**Tab5:** isolated profile `--wifi-sta-test --https-test` with the new image
`/tmp/maia-https-p384-product-20261207/maia_m0.bin`. DHCP and SNTP passed,
`date` showed `2026-12-07 20:52:27 UTC`, MaiaPlatform returned
`https-get: timed out`, and `example.com` kept the certificate refusal.
The timeout does not indicate whether the deadline expired in TCP, TLS or HTTP.
No fatal, disconnection observed, `probe_pass=false`; restore of the
factory app verified by hash and `msh>`. Artifacts:
`../../../maia-rtos-recovery/tab5-https-p384-20261207/`
(`probe-boot-1.log` SHA-256 `0fbd030ab6dec7499583400804f3cfe3dacc0c516e59ef19bd528312ac1d5b62`;
`report.json` SHA-256 `eddf32c1df62df4c4918022761e779a294cf08be0f95c7698b5c9a59719011e2`).

<a id="aceitação-do-get-https-verificado-no-tab5--2026-12-07"></a>
### Acceptance of the verified HTTPS GET on Tab5 — 2026-12-07

**Diagnostic with the original 15 s deadline:** temporary image with SHA-256
`b48bca506c9dcd74dc30fb76222551aa4805fa74bae4cbc912644dc70c808013`.
For MaiaPlatform, TCP took 65 ms and TLS returned timeout at 28.391 ms.
Of these, 28.158 ms elapsed in the calls to `mbedtls_ssl_handshake` and
223 ms in the explicit socket waits; these are wall-time measurements,
not CPU. Mbed TLS was still returning `WANT_READ` when the budget was already
exhausted; the HTTP phase did not start. In the `example.com` control,
verification returned `X509_CERT_VERIFY_FAILED`, flag `0x08`
(`MBEDTLS_X509_BADCERT_NOT_TRUSTED`). The diagnostic and the temporary patch
are in `../../../maia-rtos-recovery/tab5-https-timing-20261207/`
(`probe-boot-1.log` SHA-256 `d2eff850cbe669741f130810b3eaf7793616ab696b9f5279b8cc63557f0d2cea`).

**Final image:** `https-get` now gives 45 s to TCP+TLS+HTTP after DNS.
The runner keeps 15 s between ordinary commands and, in the HTTPS profile, waits
60 s after each GET to accommodate up to 10 s of DNS plus the exchange
budget. The minimum capture is 300 s. The diagnostic is not present in the
final image. The I/O budget does not preempt synchronous cryptographic
operations; it is not a proven bound on the total task time.

**Host/P4:** macOS arm64, focused CTest 4/4 (`https_client_test`,
`f0_flash_runner_test`, `shell_host_contract`, `native_shell_display_test`),
including a simulated serial busy for 55 s and rejection of an insufficient window.
`maia_m0_image` passed the 6-segment validation with ESP RISC-V GCC
`esp-14.2.0_20241119` and esptool 4.12.0. Image of 1.235.280 bytes, SHA-256
`2f6f73317f6588125126410ef73172d64f88c23686526a2ea284b8acc457fc98`.

**Tab5, without instrumentation:** in the first attempt, `pool.ntp.org` did not
respond in time, and both commands refused to proceed without an SNTP
clock. No GET over TLS was executed in that attempt; the original app
was restored and verified. On the repetition with the same image, there was
association, DHCP and SNTP (`2026-12-07 21:07:47 UTC`), valid `date`,
**HTTP 200/69 bytes for `https://www.maiaplatform.org/robots.txt`** and
refusal of the `https://example.com/` certificate. The Tab5 disconnected without
fatal. `probe_pass=true`, `restore_verified=true` and `restore_shell_seen=true`;
the hash of the restored original app matched the backup `08cee753…`.

- First attempt: `../../../maia-rtos-recovery/tab5-https-deadline-20261207/`.
- Approved repetition: `../../../maia-rtos-recovery/tab5-https-deadline-retry-20261207/`
  (`probe-boot-1.log` SHA-256 `86e8eae977d87fdbeeab6b0a852d89b4a6cbe476cb0c5a31578bc82605fd93d8`;
  `report.json` SHA-256 `db17f3b50c75642f329228d78da34551801c9126f9075a9fa89758f6807500db`).

Protected reproduction, in an interactive terminal with a private prompt and an output
directory that does not yet exist:

```sh
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 \
  --image /tmp/maia-https-deadline-product-20261207/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-https-next \
  --wifi-sta-test --https-test \
  --wifi-ssid "<test SSID>" --capture-seconds 300
```

**Limits and next step:** the validation covers the observed endpoints and chain,
not a broad set of CAs nor the MaiaBrowser. SAR entropy
not yet qualified (UQ-024). Isolate the SNTP intermittency and measure
the handshake time variation before optimizing or changing the deadline policy.

<a id="janela-de-retransmissão-sntp-no-tab5--2026-12-07"></a>
### SNTP retransmission window on Tab5 — 2026-12-07

**Identified cause:** the BSP's 8 s wait expired before the first
retry due to lack of a response. With one server, lwIP waits 15 s for the
response and another 15 s before retransmitting. The window now adds the two
timers `SNTP_RECV_TIMEOUT` and `SNTP_RETRY_TIMEOUT` plus 10 s for the second
response (40 s in the product, plus up to 10 s of DNS). The backoff remains
lwIP's, without changing the response checks and without a clock fallback
for TLS. This avoids cutting the retransmission; it does not identify the cause of
eventual losses or rejections of the first response.

References: [lwIP Espressif 2.2.0d, revision `fa4dffd`, `sntp_try_next_server` and `sntp_send_request`](https://github.com/espressif/esp-lwip/blob/fa4dffdfac52587a26c1f29258376df750cf8474/src/apps/sntp/sntp.c)
and [RFC 4330, §10](https://www.rfc-editor.org/rfc/rfc4330.html#section-10).
There are no changes to hardware, C6 nor vendored sources.

**Host:** macOS arm64, Apple Clang 21, CMake 4.4.4. With lwIP's real SNTP
client and the Tab5 wrapper, the loss regression failed on the
two-request assertion with the old deadline. With the new deadline, the test
observed two requests per synchronization, the second emission after at
least 30 s, the timeout without a valid time when both are discarded and the
expected UTC time when only the second is answered. The client stopped
in both cases. The runner test also passed: it waits 55 s after
`sntp` and 60 s after each `https-get`, without sending commands while the simulated
shell is busy. Minimum capture: 340 s in the STA profile with microSD,
300 s for HTTPS, 240 s in the download edge profile (without SNTP).

```sh
cmake --build --preset maia-host --target lwip_sys_arch_test -j8
ctest --preset maia-host --output-on-failure \
  -R '^(lwip_sys_arch_test|f0_flash_runner_test|https_client_test)$'
```

Result: 3/3; `git diff --check` passed.

**Product image:** `cmake --build /tmp/maia-sntp-retry-20261207
--target maia_m0_image -j8` passed with ESP RISC-V GCC
`esp-14.2.0_20241119` and esptool 4.12.0. Six-segment structural gate
approved. Size 1.235.280 bytes, SHA-256
`c16cdc9c6cb194ca256e75d5775f7be3c5e40249c32d9c5411496d5816d5a7bc`.

**Tab5, product image:** in the isolated HTTPS profile, there was DHCP,
synchronization with `pool.ntp.org` (`2026-12-07 21:17:22 UTC`), valid
`date`, **HTTP 200/69 bytes** from MaiaPlatform, refusal of the
`example.com` certificate and disconnection. `probe_pass=true`, no fatal. The reference app
was restored: `restore_verified=true`, hash `08cee753…` and
`restore_shell_seen=true`. The number of requests in the exchange
with the public server was not observed.

Artifacts in `../../../maia-rtos-recovery/tab5-sntp-retry-20261207/`:
`probe-boot-1.log` SHA-256
`95f80962813ae0b66677a5e89791915c19b3f8fa79bc559003e27a141820c353`;
`report.json` SHA-256
`e259e54b553b0f0fe642aa365f3e62df7d7e2d3b8735ec1d8fd1c98d714e8abc`.
Reproduction with a new output and the credential provided via private prompt:

```sh
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 \
  --image ../maia-rtos-recovery/tab5-sntp-retry-20261207/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-sntp-product-recheck \
  --wifi-sta-test --https-test --wifi-ssid "<test SSID>" --capture-seconds 300
```

**Tab5, controlled loss:** diagnostic image with `CFLAGS=-DSNTP_PORT=18123`
in the initial CMake configuration (same product options and toolchain flags
preserved), SHA-256
`ca3a7ac9ac6a7ba9f6cac6b04955e1bc4dbd96c7abc6bca65410cb1b984369ca`.
DHCP passed; both `sntp` calls to the local fixture ended in timeout,
`date` remained without a valid time and both GETs refused to start TLS for
lack of a clock. The listener received no requests from the Tab5. In that attempt,
the controlled recovery remained **NOT RUN on hardware**; the result is
superseded by the acceptance recorded below. The trial confirms
the refusal without a clock, but not the number of sends or the cause of the requests
not reaching the fixture. The reference app was restored, hash and `msh>`
verified; no fatal in the probe.

Diagnostic image, credential-free script and captures preserved in
`../../../maia-rtos-recovery/tab5-sntp-controlled-loss-20261207/`.
`probe-boot-1.log` SHA-256
`d6c266e7b5cce9a1e0d16bbfd0dd818d3d852201aad78ef03fff0ae5a4c59f3f`;
`controlled-report.json` SHA-256
`2dc493c3c4414ab8c38c0dba96c4207e81d99e9bf84b901b69c9eceb61625b03`.
To repeat, use a local IPv4 reachable by the Tab5 (UDP 18123), the IPv4
assigned to the Tab5 via DHCP, a new output and private provision of the credential:

```sh
F=../maia-rtos-recovery/tab5-sntp-controlled-loss-20261207
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  "$F/sntp_loss_probe.py" "<local IPv4>" "<Tab5 IPv4>" "$F/maia_m0.bin" \
  ../maia-rtos-recovery/tab5-sntp-controlled-recheck "<test SSID>"
```

The fixture must record four requests (discards 1 and 2 of the first
synchronization, discards 1 and answers 2 of the second), with an interval of
29–35 s between the requests of each synchronization. The first `date` must
remain invalid; the second must display UTC. Verify the restore.

**Recheck 2026-12-07:** the same diagnostic image was run again.
The Tab5 associated and received `192.168.1.25`; the host served UDP 18123 at
`192.168.1.16`. The fixture recorded zero requests; both SNTP commands
timed out, `date` remained invalid and the GETs did not start TLS.
`controlled_pass=false`, no server error; restore of the reference
app and `msh>` verified, with the hash already recorded above. The host
query after the run showed that its Wi-Fi did not match the SSID
observed on the Tab5. This may explain the lack of a local path, but does not
establish the cause; neither the firewall nor the network configuration was changed.
In that attempt, the controlled recovery remained **NOT RUN on hardware**;
the accepted trial below supersedes the pending status.

Recheck artifacts in
`../../../maia-rtos-recovery/tab5-sntp-controlled-retry-20261207-1852/`:

- `probe-boot-1.log`, SHA-256
  `b4bd2da18544ab5c188b293fecf73dea6c47b51b935f49f2b9fd700c07b95bd5`.
- `fixture.log`, SHA-256
  `dc4a8a0973712e02c956ef8e89d6acbb95dc94f684f3653c5d7fc04bddbfd21d`.
- `report.json`, SHA-256
  `cb2dde5d95cc7ac115abfa96e5afca9fbe3d26e3d578d1fcbb93a1eda65e2d12`.
- `controlled-report.json`, SHA-256
  `2dc493c3c4414ab8c38c0dba96c4207e81d99e9bf84b901b69c9eceb61625b03`.
- `run.log`, SHA-256
  `275dfbbd1c74fde983de6e27e3deb2ad0f87c00f4151d5f93eec4ec46906d8a6`.

**SNTP recovery with controlled loss — HARDWARE-TESTED, LIMITED
(capture 2026-12-07; directory with suffix `20261208`):** reusing the same
diagnostic image (`ca3a7ac9ac6a7ba9f6cac6b04955e1bc4dbd96c7abc6bca65410cb1b984369ca`),
the fixture was bound to the host Wi-Fi at `192.168.1.31:18123`; the Tab5
associated with SSID `MONTEIRO_GSM BAHIA 2.4G` and received `192.168.1.25`.
The server discarded the first two requests and the first request of the second
synchronization, answering the fourth. Intervals within each pair:
30,594 s and 29,984 s (criterion: 29–35 s). The first `sntp` call timed out and
`date` remained invalid; the second synchronized and `date` showed
`2026-12-07 22:16:55 UTC`. Next, the verified MaiaPlatform GET returned
HTTP 200/69 bytes and `example.com` was refused by certificate verification.
`controlled_pass=true`, four requests, no fixture error; `probe_pass=true`,
no fatal marker. The reference app was restored, its expected hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` was
confirmed and `msh>` was observed.

This run demonstrates the limited controlled scenario; it does not identify with
certainty the cause of the two previous captures with zero requests. The log also
records `SDIO IRQ route lost; polling fallback active` and one RX error on the
C6 link; they did not prevent SNTP/HTTPS, but this test does not qualify the SDIO IRQ nor the
fallback. There was no code change nor rebuild; the existing diagnostic image
was used and the original app was restored.

Artifacts in
`../../../maia-rtos-recovery/tab5-sntp-controlled-retry-20261208/`:

- `probe-boot-1.log`, SHA-256
  `12d50b228121cc66ce0bdfe41ec0b5a5436c72f82b520dffc050e7f684891393`.
- `fixture.log`, SHA-256
  `7cbbb01a0b870d7a9006582d772bb206d8d2f6c7b2e44c984c05b47341159adc`.
- `report.json`, SHA-256
  `780ab4695787269572509d2fe34234e06f5e7e56ddf278df817192f5dac3d17c`.
- `controlled-report.json`, SHA-256
  `f5be30c3acd9ce52eba686b64a00cf7533121ce6d82c78a29b68c63620c775ab`.
- `run.log`, SHA-256
  `dd374f1e86a111aa0c98811c47c18d5a8e7f30bae9942dab007bfcdf001d4efe`.
- `factory-backup-app.bin`, SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
- `factory-backup-raw.bin`, SHA-256
  `e168d6028ce5afa3a4c83353f2f644f22486efa09d57d60080ac8cc4efdc70d1`.

<a id="variabilidade-do-handshake-tls-no-tab5--2026-12-07"></a>
### TLS handshake variability on Tab5 — 2026-12-07

**Scope:** opt-in instrumentation `MAIA_DIAGNOSTIC_HTTPS_TIMING`, off
by default and restricted to the flash-XIP product linker. It measures the total
wall time of the handshake, the wall time inside the
`mbedtls_ssl_handshake()` calls and the explicit socket waits. The
`mbedtls_us` portion includes time spent in socket callbacks called by Mbed TLS;
it is not CPU time. The window does not include DNS, TCP connection nor preparation of the
TLS context. No trust policy was changed.

**Host/P4:** on macOS arm64, `https_client_test` and `f0_flash_runner_test`
passed (2/2). The runner requires the requested number of valid handshakes and
GETs 200/69, in addition to rejecting the negative control `example.com`; the regression
covers CRLF serial lines. `maia_m0_image` was structurally validated with
ESP RISC-V GCC `esp-14.2.0_20241119` and esptool 4.12.0. The normal image
(1.236.176 bytes, SHA-256
`51b059fda9745ba5df6035b9b83a9d165d61e32151bb4f7aa8261e3550816b07`)
does not contain `[TLS_TIMING]`. The diagnostic image (1.235.776 bytes, SHA-256
`e8199088a88045119fc7541f5c9b843a8a350567cd2905c146b5942c2eb8ffd2`)
contains the instrumentation.

**Tab5:** diagnostic image, valid SNTP, five independent GET connections
to `https://www.maiaplatform.org/robots.txt`, followed by the control
`https://example.com/`. DNS pointed the five samples to the same
recorded address (`server_addr=16c862c8`). All five handshakes returned
success and each GET received HTTP 200/69 bytes. The control was rejected by
certificate verification (`result=-12`). The wall-time measurement was:

| GET | Total handshake (ms) | Inside Mbed TLS (ms) | Explicit socket wait (ms) |
|---:|---:|---:|---:|
| 1 | 28.053 | 27.711 | 0.343 |
| 2 | 33.807 | 29.176 | 4.631 |
| 3 | 28.104 | 27.741 | 0.362 |
| 4 | 28.644 | 28.285 | 0.359 |
| 5 | 28.213 | 27.801 | 0.412 |

Summary of the five samples for this address: minimum 28,053 ms, median
28,213 ms, maximum 33,807 ms and range 5,754 ms. The second sample had
4,631 ms of explicit socket wait; the others were between 0,343 and
0,412 ms. Five measurements from a single run do not characterize the worst case,
do not establish a timing bound and do not justify a claim of a real-time
guarantee.

The first `report.json` marked `probe_pass=false` because the original
regular expression did not accept `\r\n` from the Tab5 serialization; the five
`[TLS_TIMING]` lines were in the raw log. I fixed the parser to accept CRLF,
added a host regression and re-analysed the log without changing the original capture
or the original report. The re-analysis validated five samples, five positive
responses, the certificate refusal, the restore and the shell. The
reference app was restored with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`;
`msh>` was observed.

Protected capture in `../../../maia-rtos-recovery/tab5-https-timing-repeat-20261207/`:

- `probe-boot-1.log`, SHA-256
  `fce1e58ac98af22ad78e4c1238b2bb602dfe40b489fd120bb6b8e8f4c06826cc`.
- original `report.json` (preserves the parser false negative), SHA-256
  `0648f107001e417de2465a9f5e069cd1888e81fb7933d0a4a7aed247953de1c7`.
- `timing-reanalysis.json`, with the hashes of the source data and re-extracted
  samples, SHA-256
  `97193e19f502fa96a649fcafe04af2707e840737af2219a36b592f5bd488fad8`.

Focused regression after the parser fix:

```sh
ctest --preset maia-host --output-on-failure \
  -R '^(https_client_test|f0_flash_runner_test)$'
```

Result: 2/2. Repeating the measurement requires the diagnostic image, a new output
directory, a credential provided via private prompt and five samples:

```sh
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 \
  --image /tmp/maia-https-timing-diag-20261207/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-https-timing-next \
  --wifi-sta-test --https-test --https-timing-samples 5 \
  --wifi-ssid "<test SSID>" --capture-seconds 540
```

**Interpretation of the `example.com` control (host, 2026-12-07):** OpenSSL
3.6.2 verified the endpoint with TLS 1.2, SNI and hostname:

```sh
openssl s_client -tls1_2 -servername example.com \
  -verify_hostname example.com -verify_return_error -showcerts \
  -connect example.com:443 </dev/null
```

The host returned `Verification: OK`. The chain sent was leaf
`example.com` → Cloudflare TLS Issuing ECC CA 3 → SSL.com TLS Transit ECC CA
R2 → SSL.com TLS ECC Root CA 2022, with the last certificate issued by
AAA Certificate Services. This confirms verification in the host trust store,
not on the Tab5 nor which local trust anchor was selected. The Tab5 still
embeds only ISRG Root X1; therefore, the refusal of `example.com` remains
an expected negative control, not a reason to broaden the trust store.

<a id="diagnóstico-da-rota-irq-sdio-do-c6--2026-12-08"></a>
### C6 SDIO IRQ route diagnostic — 2026-12-08

**Scope:** the opt-in option `MAIA_DIAGNOSTIC_C6_IRQ_TRACE` was added.
It reuses the existing C6 counters and snapshots and prints SDHOST,
CLIC map and CLIC control on the failure path of `maia_esp32p4_sdio_irq_rearm()`.
The profile keeps the default 100 ms status polling; the option is off
by default. The C6 firmware was not changed.

**Host/build:** `tab5_sdio_irq_test` and `tab5_c6_irq_diag_test` passed 2/2,
including host regressions for SDIO map drift and CLIC configuration
bits. The default and trace images passed `maia_m0_image` with ESP RISC-V GCC
14.2.0 and esptool.py 4.12.0. `MAIA_DIAGNOSTIC_C6_IRQ_TRACE=OFF` was confirmed
in the default cache; the string `rearm-failure` does not appear in that image and appears
in the trace image. The default image has SHA-256
`51b059fda9745ba5df6035b9b83a9d165d61e32151bb4f7aa8261e3550816b07`; the trace
has 1.237.680 bytes. The clean build of the trace image also emitted two
unused parameter/variable warnings in
`network/lwip_port/https_client.c`; they were not changed in this unit.

**Tab5:** ESP32-P4 rev v1.3; protected 300 s capture with
`--wifi-sta-test --https-test`, SSID `MONTEIRO_GSM BAHIA 2.4G`. The armed
snapshot recorded SDHOST `CTRL=0x00000010`, `INTMASK=0x00020000`,
`CCCR_INT_ENABLE=0x03`, CLIC line 19, map `0x00000013` and control
`0x3FC00100`. The counters recorded 2 callbacks, 1 latch, 2 notifications,
2 wakes and `rearm_err=0`. There was no `rearm-failure` line nor
`SDIO IRQ route lost`; SNTP synchronized, the MaiaPlatform GET succeeded and
`example.com` was refused by the certificate control. `probe_pass=true`,
no fatal marker. The runner restored the original app, verified its hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` and observed
`msh>`.

**Limit:** the previous capture recorded the generic route loss during the
first SNTP call to the local fixture, but did not report the CLIC state.
This run did not reproduce the failure. The controlled fixture was not repeated:
in the post-capture check, the host was not on the Tab5's SSID; no
network configuration was changed. Therefore, the cause of the previous loss remains
unknown and the fallback remains necessary. The interpretation of the SDHOST
bits referred to above is documented with the primary source in
[SDHOST global IRQ gate](#gate-global-de-irq-do-sdhost-no-tab5--2026-12-06):
ESP32-P4 Technical Reference Manual, copy consulted on 2026-12-06,
document revision not identified, §59.13, p. 3428.

Images and commands:

```sh
ctest --preset maia-host -R '^(tab5_sdio_irq_test|tab5_c6_irq_diag_test)$' \
  --output-on-failure
cmake --build /tmp/maia-c6-irq-default-20261206 --target maia_m0_image -j8
cmake --build /tmp/maia-c6-route-trace-20261208 --target maia_m0_image -j8
```

Physical run with the Espressif Python (pyserial 3.5); the runner received
`MAIA_WIFI_PASSWORD` in-process from `~/.config/maia-rtos/wifi.env`,
without displaying or persisting the value:

```sh
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-c6-route-trace-20261208/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-c6-route-trace-20261208 \
  --port /dev/cu.usbmodem1301 --wifi-sta-test --https-test \
  --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" --capture-seconds 300
```

The capture is in `../../../maia-rtos-recovery/tab5-c6-route-trace-20261208/`:

- Trace image, SHA-256 `d01955d1a7a5f8b43293f253022a6cb0858476f02e4e4056a95f9cfb4e810598`.
- `probe-boot-1.log`, SHA-256
  `36021621d8e051fc57778b5380ef90806c5d4e6624b05921631f33b1118a4254`.
- `report.json`, SHA-256
  `988644b7db173a67d0ae6b641c603cd833cc01d5740ea8b0cb1c758485462579`.
- `run.log`, SHA-256
  `a385dcfbbe2109d68fe9dfd9866445fa597c53e40ec2417d6e2a8153e8675ef0`.
- `factory-backup-app.bin`, SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

<a id="trace-com-a-fixture-sntp-local--2026-12-08"></a>
#### Trace with the local SNTP fixture — 2026-12-08

**Image:** same trace configuration (`MAIA_DIAGNOSTIC_C6_IRQ_TRACE=ON`,
flash-XIP, SMP, high SRAM) with `CFLAGS=-DSNTP_PORT=18123` in the initial
configuration, SHA-256
`d1cc632d36a8d5033407995141be7cf4cf7f71d35d645785bafe61c079f684fe`;
`maia_m0_image` passed. The compilation warnings are the pre-existing ones
(`%x`/`uint32_t` format and unused parameters); no code changed.

**Tab5:** host at `192.168.1.31:18123`, on the same SSID
`MONTEIRO_GSM BAHIA 2.4G`; Tab5 with DHCP `192.168.1.25`. The fixture received
four requests: discard at 0,000 s, discard at 29,991 s, discard at
70,030 s and reply at 100,888 s. The first `sntp` timed out and `date` was
invalid; the second synchronized. MaiaPlatform returned 200/69 bytes and
`example.com` was refused at certificate verification.
`controlled_pass=true`, `probe_pass=true`, no fatal, original app
restored with hash `08cee753…abc06` and `msh>` observed.

The armed snapshot repeated SDHOST `CTRL=0x00000010`, `INTMASK=0x00020000`,
`CCCR_INT_ENABLE=0x03`, CLIC line 19, map `0x00000013` and control
`0x3FC00100`; counters at boot: 2 callbacks, 1 latch, 2 notifications,
2 wakes, `rearm_err=0`. Throughout the capture there was no `rearm-failure`
nor `SDIO IRQ route lost`; the final status recorded 1 accumulated RX error.

**Limit:** the condition in which the loss was observed (first `sntp` to the
local fixture) was reproduced without the failure. A non-reproduction does not identify
a cause nor prove absence; the 100 ms fallback remains in the default build.

```sh
CFLAGS=-DSNTP_PORT=18123 cmake -S . -B /tmp/maia-c6-trace-sntp18123-20261208 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_SMP=ON \
  -DMAIA_PRODUCT_HIGH_SRAM=ON -DMAIA_DIAGNOSTIC_C6_IRQ_TRACE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-c6-trace-sntp18123-20261208 --target maia_m0_image -j8
F=../maia-rtos-recovery/tab5-c6-trace-sntp-fixture-20261208
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" "$F/sntp_loss_probe.py" \
  192.168.1.31 192.168.1.25 "$F/maia_m0.bin" "$F/run" "MONTEIRO_GSM BAHIA 2.4G"
```

`MAIA_WIFI_PASSWORD` was loaded in-process from
`~/.config/maia-rtos/wifi.env`; the value does not appear in the logs. Artifacts in
`../../../maia-rtos-recovery/tab5-c6-trace-sntp-fixture-20261208/`:

- `maia_m0.bin` `d1cc632d36a8d5033407995141be7cf4cf7f71d35d645785bafe61c079f684fe`;
  `sntp_loss_probe.py` (only the expected digest differs from the 2026-12-07 helper)
- `run/probe-boot-1.log` `84ab19b1d8ba48c05e9d2c40b73849b7e28e20b8e09d3787ebc1e6d191e46bc3`;
  `run/fixture.log` `942a07dc48a2dd28c151069d3fb37e720c04c487bee1135e807f83b03208a093`.
- `run/report.json` `b1e863b67d5c9db7987549356efb41f21d90d6c4c57b13e7d2071b6e795192df`;
  `run/controlled-report.json` `f5be30c3acd9ce52eba686b64a00cf7533121ce6d82c78a29b68c63620c775ab`;
  `run/run.log` `e9b654a5ed8abbb3b4c7455c4a2f8b8551cf0473160128b2fc05376b0878d0a2`.

<a id="redirect-http-same-origin-no-tab5--2026-12-08"></a>
## Same-origin HTTP redirect on Tab5 — 2026-12-08

**HARDWARE-TESTED, LIMITED:** an HTTP GET followed `302 Location: /final`
on the same origin and delivered only the final body. Trial on 07/12, between
21:34 and 21:43 UTC−03 (08/12 UTC), on Tab5 ESP32-P4 rev v1.3, macOS 27.0.1
arm64, esptool 4.12.0 and pyserial 3.5. The host had the Ethernet cable
disconnected, route via Wi-Fi `en1` and fixture at `192.168.1.31:18080`.
The native image from commit `77ccb5f`, with no firmware changes for this trial, passed
the `maia_m0_image` gate and had 1.239.328 bytes, SHA-256
`d7a0b6e2abceeeb729a6cbbff0bf2ebfb3500f542e04fc579cd0e1442da19326`.
The HTTP/TLS client and download regressions previously passed 3/3;
the runner/fixture host test passed 1/1, including an invalid final response
and leakage of the intermediate body.

First attempt: the scan found the test SSID at −80 dBm, but
association did not complete (`reason=201`, `WIFI_REASON_NO_AP_FOUND` in
[ESP-IDF v5.4, esp_wifi_types_generic.h, reason enum, line 160](https://github.com/espressif/esp-idf/blob/v5.4/components/esp_wifi/include/esp_wifi_types_generic.h#L160)).
There was no DHCP, nor any GET from the Tab5 at the fixture; only the local health check.
The cause of the association failure was not determined.

On the repetition with the same image, SSID and fixture, the Tab5 obtained
`192.168.1.25/24` via DHCP and received a reply to the fixture ping.
The server log recorded, in order, `GET /redirect` → 302 and
`GET /final` → 200, both from `192.168.1.25`. The shell displayed
`http-get: HTTP status=200 body=23 bytes` and `redirect-final-fixture`,
without the `intermediate-body-must-not-leak` marker in the capture, and confirmed
the disconnection. The report recorded `probe_pass=true`, with no fatal marker.

**Restore:** in both attempts, the runner validated the backup before
flashing, restored the original app and recorded `restore_verified=true`
(write hash verified by esptool) and `restore_shell_seen=true`.
The SHA-256 of the saved app was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The fixture was shut down after each test; the password does not appear in the logs/reports
of either attempt.

**Reproduction:** with the host on the same Wi-Fi as the Tab5, run the fixture
and the runner in separate terminals. Set `TEST_SSID` to the network name,
provide `MAIA_WIFI_PASSWORD` only through the runner's private environment and use
a new output directory:

```sh
python3 tests/hardware/http_download_fixture.py \
  --bind-address 192.168.1.31 --port 18080

"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 \
  --image ../maia-rtos-recovery/tab5-http-redirect-20261208-02/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-http-redirect-repeat \
  --wifi-http-redirect-test --wifi-ssid "$TEST_SSID" \
  --http-fixture-host 192.168.1.31 --http-fixture-port 18080 \
  --capture-seconds 180
```

**Local artifacts:** `../../../maia-rtos-recovery/tab5-http-redirect-20261208/`
(no association) and `../../../maia-rtos-recovery/tab5-http-redirect-20261208-02/`
(PASS), with image, backup, logs and report. SHA-256 of the repetition:

| File | SHA-256 |
|---|---|
| `fixture.log` | `302ca8b3b922be3f576e5cf1e6d9bb0cef4cd851213faf5b24ecd6b1af8aef0f` |
| `probe-boot-1.log` | `613f961becf9c78d82c38a95b30b4f6c0bc5426b05d611e68f138fb7f25dff8c` |
| `report.json` | `de35f8b8a7c8210163c455fd81e8a6b4a2a16fc1becfa3a4c7ae026f16561981` |
| `run.log` | `3fcace3ed301f6d23f8e9adf0c2956a2079a68dca41e039261a94d7deb146443` |

**Limits:** only one relative HTTP redirect with 302 exercised on the
device. HTTPS redirect, invalid destinations, cycles and other codes
were not exercised on hardware in this unit. The test does not qualify
Wi-Fi association reliability.

## HTTP chunked response decoding on Tab5 — 2026-12-08

**HARDWARE-TESTED, LIMITED:** the HTTP/1.1 response with
`Transfer-Encoding: chunked` was accepted and decoded on the Tab5. The fixture
at `192.168.1.31:18080` sent two chunks (`chunked-response-` and `final\n`),
an extension on the first chunk (`fixture=first`) and the trailer
`X-Fixture-Trailer: accepted`. The server recorded
`GET /chunked` → 200 from `192.168.1.25`. The serial capture showed
`http-get: HTTP status=200 body=23 bytes` and `chunked-response-final`;
the framing markers and the trailer did not appear as body.
The chunked framing corresponds to [RFC 9112 (June 2022), §7.1,
Chunked Transfer Coding](https://www.rfc-editor.org/rfc/rfc9112#section-7.1).

**Environment and image:** trial on 07/12 local (UTC−03), after 21:45, with
macOS 27.0.1 arm64 host, Tab5 on the test Wi-Fi,
esptool 4.12.0, pyserial 3.5 and the previously validated P4 image
`maia_m0_image`, SHA-256
`28d07eeb978291f847697a301b9f1a092da5f59febc141a08b65005ccf5b09fd`
(1.236.640 bytes). The firmware did not change in this unit.

**Result and runner limitation:** STA association, DHCP
`192.168.1.25/24`, GET 200, decoded body, hiding of framing and
disconnection passed. The single-packet ICMP ping to the fixture timed out,
although the subsequent GET reached the server and received 200. Therefore,
the original `report.json` contains `probe_pass=false` only due to the ping gate.
The chunked profile now keeps the ping as a diagnostic and does not use it as an
acceptance criterion when the GET itself completed; the host regression
confirms this condition. Re-evaluating the original capture with the updated gate
passed the chunked criteria, without repeating the flash.

**Restore:** the runner verified the backup coverage and validity before
writing. At the end, `restore_verified=true`, write hash verified by
esptool and `restore_shell_seen=true`. The saved original app has SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The fixture was shut down and the password does not appear in the logs/reports.

**Host validation:** `python3 -B tests/host/f0_flash_runner_test.py` passed
(includes fixture response decoded by `http.client`, the runner's final
response, framing exclusion, no-ping result and negative cases). CMake Tools
discovery did not list tests and the CTest run via VS Code
returned a build error without diagnostics; the C++ tests
3/3 already recorded for the image/decoder were not re-run.

Reproduction with a new directory; provide `MAIA_WIFI_PASSWORD` to the runner via the
private environment, without putting it in the command or the logs:

```sh
python3 tests/hardware/http_download_fixture.py \
  --bind-address 192.168.1.31 --port 18080

"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 \
  --image ../maia-rtos-recovery/tab5-http-chunked-20261208/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-http-chunked-repeat \
  --wifi-http-chunked-test --wifi-ssid "MONTEIRO_GSM BAHIA 2.4G" \
  --http-fixture-host 192.168.1.31 --http-fixture-port 18080 \
  --capture-seconds 180
```

Run artifacts and the image copy are in
`../../../maia-rtos-recovery/tab5-http-chunked-20261208/`.

| File | SHA-256 |
|---|---|
| `maia_m0.bin` | `28d07eeb978291f847697a301b9f1a092da5f59febc141a08b65005ccf5b09fd` |
| `fixture.log` | `9700b39fd645d654991b9c25dc4080f8618b782fbc6a21bcfb6e883233a06e34` |
| `probe-boot-1.log` | `485e0ac4c67fd5e7ba31c61127a724552c2b5339b1d776fc6b580b571f89a1f5` |
| `report.json` | `c130afa149af62c5bcfe0f56e9cc5a5c3b52fb3a208f36f97d59ae73b9424eb8` |
| `run.log` | `d73693a1d4c9bcb3c6d4d98e636ce8af89a789dc5dec22b98c002f79700f5d55` |
| `factory-backup-app.bin` | `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` |

Other framing combinations and the MaiaBrowser integration remain outside
this acceptance. Sequential HTTP reuse is recorded below.

<a id="sessão-http11-persistente-no-tab5--2026-12-08"></a>
## Persistent HTTP/1.1 session on Tab5 — 2026-12-08

**State: HARDWARE-TESTED, LIMITED.** The caller-owned API
`maia_http_session_*` opens an HTTP/1.1 connection and allows sequential
requests. The diagnostic/acceptance command `http-seq` requires the first
response to keep the connection open and verifies two GETs; it does not test TLS nor
MaiaBrowser integration.

**Host validation:** macOS arm64. `lwip_http_client_test` passed; the build and
run of `https_client_host_test` via
`tests/host/https_client_test.py` passed (valid TLS, same-origin redirect,
RSA and P-384/SHA-384 chains and negative controls); `http_download_vfs_failure_test`
passed. `tests/host/http_download_fixture_test.py` and
`tests/host/f0_flash_runner_test.py` passed, including reuse in the
fixture, the no-ping case and the secret/restore checks. The header
`include/maia/network/http_client.h` passed C++98 compilation with
`-Wall -Wextra -Wpedantic -Werror`. The full CTest suite was not run
in this unit.

**P4 image:** `cmake --build /tmp/maia-netif-p4 --target maia_m0_image -j8`
passed; the structural gate accepted the 1.242.688-byte image, SHA-256
`102f304121f1fcb4659d57da4e342eea40eb8daae31be11f7a475ac9a047e801`.
Build and flashing tools were used only as tools, without an
ESP-IDF/FreeRTOS runtime in the firmware.

**Tab5:** one protected run on the ESP32-P4 v1.3 used the fixture host
`192.168.1.31:18080`; the STA obtained DHCP `192.168.1.25/24`. The diagnostic ping
to the host answered once. The serial capture showed:

```text
msh> http-seq 192.168.1.31 /ka1 /ka2 18080
http-seq: first HTTP status=200 body=27 bytes
fixture-connection=3 first
http-seq: connection reused
http-seq: second HTTP status=200 body=28 bytes
fixture-connection=3 second
```

The fixture output also recorded `/ka1` and `/ka2` as HTTP 200 under
`connection=3`. The report contains `probe_pass=true`, `fatal=false`,
`first_response_received=true`, `second_response_received=true`,
`client_reused_connection=true`, `fixture_confirmed_same_connection=true` and
`disconnected_after_association=true`. After disconnection, `wifi status`
showed `frames rx 523 err 32`; the cause was not isolated and is not attributed to
HTTP reuse. The insufficient sampling is recorded in
`OPEN_QUESTIONS.md` as UQ-026.

The runner read and validated the backup before writing, verified the
restore hash and observed `msh>` after restoring the factory app. App backup:
2.093.696 bytes, SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The report records `restore_verified=true` and `restore_shell_seen=true`.

**Limits:** one physical cycle, two sequential requests to a local
fixture; it does not qualify HTTPS keep-alive, idle timeout, concurrency, other
servers, MaiaBrowser behaviour nor real-time limits. The
RX counter with 32 errors remains without an identified cause.

**Artifacts:** `../../../maia-rtos-recovery/tab5-http-keepalive-102f3041/`.

| File | SHA-256 |
|---|---|
| `maia_m0.bin` | `102f304121f1fcb4659d57da4e342eea40eb8daae31be11f7a475ac9a047e801` |
| `probe-boot-1.log` | `38fc88e6be19ea9ddfe9fb0f4de87b0477bb59fb6897eeec461faefd29fdb6e9` |
| `report.json` | `465ed52e3ef0edf61755ddf216592ef0c8576fb90de96f7d00fba58bff71edc1` |
| `run.log` | `bccdc280535f777ae89e4083f88e7c7b4c050c077907257df04184215395f1e2` |
| `factory-backup-app.bin` | `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` |

<a id="uq-026--tentativas-de-amostragem-sem-alcance-ao-host--2026-12-08"></a>
## UQ-026 — sampling attempts without reaching the host — 2026-12-08

**State: HARDWARE-TESTED, INCONCLUSIVE.** The instrumented image
`maia_m0_image` (1.242.960 bytes, SHA-256
`109d34b28e2f7ae2e34503f96023152aa689770712bebc418a95238e8f8ff072`)
was loaded in two protected trials on the ESP32-P4 v1.3. In both, the STA
associated and obtained DHCP (`192.168.1.25`), but did not reach the fixture host
`192.168.1.31`: the diagnostic ping timed out and `http-seq` ended with
`connection timed out`, with no GET received by the fixture. The second attempt
used the alternate port 8080; the result was the same. The fixtures answered
the local `/health` on the host, whose application firewall was disabled.
This does not determine whether there is isolation/routing on the link or another
connectivity cause.

Since the HTTP connection did not open, there was no sample before/during the GETs. The
only snapshot available in each report was after disconnecting: 379 frames /
0 errors on port 18080 (RSSI -80) and 366 frames / 0 errors on port 8080
(RSSI -81). The logs also show 118 and 149 frames / 0 errors in `ifconfig`,
respectively; these values do not replace the staged snapshots. No
complete sample was obtained and UQ-026 remains open. Both reports
confirm verified restore of the original app and observation of `msh>`.

Artifacts of the first attempt:
`../../../maia-rtos-recovery/tab5-http-keepalive-rx-20261208/`.

| File | SHA-256 |
|---|---|
| `probe-boot-1.log` | `6b0bad2162a65cc57ba34778d582c9aeb81073ff79005f7c37f587c24bbb864f` |
| `report.json` | `41b68498c4771f24aa531f40512cfbc43eba0b4c5470dd76787c4a318ea0b041` |
| `run.log` | `b78d25e87fb5c2ef73ded2082d8027ac99a10e6b75c648286272d68526623f6e` |

Artifacts of the repetition on port 8080:
`../../../maia-rtos-recovery/tab5-http-keepalive-rx-20261208-retry8080/`.

| File | SHA-256 |
|---|---|
| `probe-boot-1.log` | `e40578b6c746ecce9fd79f403723aa0f316ecd3510f475b0fef07b0869e9f94e` |
| `report.json` | `e2abf13f3b9c791c01a2de7ae0ef79f91b9aec702a39eab65c3ea388a86298ab` |
| `run.log` | `d221eb5bb64676696e27bce0bf2cbfed61d6d766be0b3d71c693fa6e01eeb083` |

In both directories, `maia_m0.bin` has the SHA-256 above and
`factory-backup-app.bin` has SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
**Third attempt (same image, port 18080):** same result — DHCP,
ping and TCP timed out, BSSID `C8:3A:35:62:95:B5`, RSSI -80, final snapshot
382/0; restore verified. RSSI does not explain the difference: the previous
successful acceptance recorded -82 and an answered ping. At this time, the Mac
was on 2,4 GHz Wi-Fi channel 11 at -57 dBm, reaching the gateway; the owner
reported that the router is on another floor and that there is no 2,4 GHz network on the
Tab5's floor. Unverified hypothesis: the Mac and the Tab5 are on different access
points and the path between clients is blocked. Mac firewall ruled out
in the same session: Application Firewall disabled (no stealth/block-all), `pf`
`Status: Disabled` and no network filter extension listed. Artifacts in
`../../../maia-rtos-recovery/tab5-http-keepalive-rx-20261208-retry3/`:
`probe-boot-1.log` `ed965458bc1fa8c96554b0fc37d5e33baecf56e0e8b11a8bdbe8044630aef4df`,
`report.json` `6ebb5c7d275aac8c58c8675a42154f79e26635be93017381900a58d5d38b5e35`,
`run.log` `ad5e09d26fc3f3ade0fe0fb3f204ec464f7a519a56b04d00a32ed637c38f91c3`.

The different-APs hypothesis was later **refuted**: the Mac's ping to the Tab5
(`.25`, MAC `98:a3:16:b8:6e:94`, TTL 255) was answered manually by the owner and in the
following trial.

<a id="uq-026--amostragem-staged-obtida--2026-12-08"></a>
## UQ-026 — staged sampling obtained — 2026-12-08

**HARDWARE-TESTED (one run).** Same image (`109d34b2…f8ff072`), fixture
`192.168.1.31:18080`, with the Mac running ping/ARP to `192.168.1.25` once per
second during the trial. The Mac's ARP went from `incomplete` (17:10:54) to
`98:a3:16:b8:6e:94` (17:10:56) and the ping answered from then on (86–316 ms).
On the Tab5: `ping 192.168.1.31` answered (658 ms), `http-seq` returned 200/27 and
200/28 bytes with `connection reused`; `probe_pass=true`,
`rx_counter_samples_complete=true`; original app restored (`msh>` seen).

| Stage | RX frames | RX errors | TX |
| --- | ---: | ---: | ---: |
| DHCP in progress | 48 | 0 | 5 |
| DHCP bound | 130 | 0 | 7 |
| next status (before ping) | 217 | 2 | 25 |
| before GET 1 | 389 | 2 | 59 |
| after GET 1 | 400 | 2 | 64 |
| after GET 2 | 408 | 2 | 68 |
| after disconnecting | 586 | 2 | 99 |

Result: in this run the 2 RX errors occurred between DHCP bound and the ping,
before any HTTP; the keep-alive GETs and the disconnection did not increment
errors. It does not reproduce the 32 previous errors and does not identify the type of
rejected frame. Unexplained observation: in the three previous trials the Tab5 did not
reach the host without traffic initiated by the Mac; here, with the Mac sending ARP/ICMP
continuously, it did. Unverified hypothesis: failure in the Tab5's outbound ARP
resolution (or in the AP's delivery of ARP broadcast to the Mac); requires a dedicated
test without the Mac ping, with ARP capture on the host.

Artifacts in `../../../maia-rtos-recovery/tab5-http-keepalive-rx-20261208-macping/`:
`probe-boot-1.log` `541dc91841e6fb4c36f072df92ac18dd62eeb788fea23d8bd0f60dac67b317b5`,
`report.json` `13700dbfe1eadab08d1d29919c9e208ea2495cf4756fb44240af7f05dfb150d4`,
`run.log` `ca7f878f626775a83d7bc6c3d697b05fb89d0ed46664d348be694b747980f564`,
`mac-side.log` `0b794a072fe554143b1c8eebe4f13411bf2288a3f1c2680cf4ec530e48f19094`.

<a id="uq-026b--power-save-do-c6-e-alcance-tab5mac--2026-12-08"></a>
## UQ-026b — C6 power save and Tab5→Mac reachability — 2026-12-08

**RPC primary sources.** esp-hosted-mcu 1.4.0, commit
`6040085eefe908de68fcd3438bf10b8ecd6de0c6` (same pin as the SDIO transport
section):
[`esp_hosted_rpc.proto`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/common/proto/esp_hosted_rpc.proto#L314-L315)
defines `Req_WifiSetPs = 270` and `Req_WifiGetPs = 271`;
[`Rpc_Req_SetPs`/`Rpc_Resp_GetPs`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/common/proto/esp_hosted_rpc.proto#L1005-L1019)
use `type` in field 1 (request) and 2 (GetPs response);
[`slave_control.c`](https://github.com/espressif/esp-hosted-mcu/blob/6040085eefe908de68fcd3438bf10b8ecd6de0c6/slave/main/slave_control.c#L331-L353)
forwards to `esp_wifi_set_ps`/`esp_wifi_get_ps`. The values of
`wifi_ps_type_t` (`NONE=0`, `MIN_MODEM=1`, `MAX_MODEM=2`) come from ESP-IDF v5.4
[`esp_wifi_types_generic.h`](https://github.com/espressif/esp-idf/blob/v5.4/components/esp_wifi/include/esp_wifi_types_generic.h#L367-L371).

**Trial without Mac ping (image `109d34b2…`).** Association and DHCP `.25` ok;
`ping 192.168.1.31` and `http-seq` timed out; original app restored (`msh>`).
A `tcpdump` capture on the Mac's `en1` (client mode, ARP/host filter) saw no ARP
nor IP from `.25`. Artifacts in
`maia-rtos-recovery/tab5-http-keepalive-rx-20261208-no-mac-ping/`:
`probe-boot-1.log` `65b7b3317ff292c9bc783ce0b17ff92bed4c96909af041e24a4dc2bec0aa26d8`,
`report.json` `2c2dead6aac747c484a72237d4d6eb5094e9ba65d349d5f10353fdf5d4904897`,
`run.log` `ce0db571f5587f76ba70d8d480759b23d256e43889fa529184c478e6205dfe9d`,
`mac-traffic.txt` `299d18c76ed713208326fd5fc022e1c1db70308a93ce75e589e04261c1a6ae3f`.

**Trials with `wifi ps none`.** Image `/tmp/maia-netif-p4/maia_m0.bin`,
1.243.712 bytes, SHA-256
`ca319446caeacec3ab6f23e4fcc3b461b34ef9c2f725c408ed88541c7d932af3`; runner
with `--wifi-ps none` (command inserted after `wifi scan`, before `wifi connect`).
In both trials the Tab5 printed `Wi-Fi power save: none` (value read back
via `GetPs` after `SetPs`, remote status 0), associated, obtained `.25` and **still**
ping and TCP to `192.168.1.31` timed out. `probe_pass=false`,
`restore_verified=true`, `restore_shell_seen=true` in both.

- `tab5-wifi-ps-none-20261208/`: `probe-boot-1.log`
  `79fd6d9284e2b389e9e099e1986462cf7e6f77246d2ea153af01129b319344bd`,
  `report.json` `214af30d5927c864104f7fd98b91ac3bd25dee9c4f164cfaaea3decf3b732f41`,
  `run.log` `c852c58b6bc72611a659a3cc022aaf989dcb40202cb1b0bdc25c148ffc86f190`.
- `tab5-wifi-ps-none-capture-20261208/`: `probe-boot-1.log`
  `d45d87fdc0ba3aa44d9c8223820a3b07867298e88184ee38b7843bacb1944a41`,
  `report.json` `ad128a4980104c6822fd05a57db91d5f157fa04172ced157ad56c7cb32f88203`,
  `run.log` `11b287a603d4777eeff7e030aa383ee1634958beb36b10b593f42b2472dc1634`,
  `mac-traffic.txt` `62cad10fbf74c0b59ad8119a2c29a09400e8a4af669f150ec9cb75dade842b0a`.

The capture of the second trial used `(ether host 98:a3:16:b8:6e:94) or arp or
udp port 67/68` on `en1` (Mac on 2,4 GHz, channel 11, same network). Throughout
the run the Mac **did not receive any frame from the Tab5's MAC — not even the DHCP
broadcast, which the router demonstrably received (DHCP bound)** — nor ARP broadcast
from any other device; only unicast ARP router↔Mac.

**Interpretation (limited).** Disabling the C6 modem-sleep did not resolve the case.
The Tab5 TX reaches the AP (DHCP; history of DNS/ping/HTTPS via the gateway). The
missing side is delivery of broadcast frames to the Mac: the Tab5's ARP `who-has .31`
is never answered. When the Mac pings first, its ARP teaches the MAC
to the Tab5's lwIP, which explains the passing trial. It was not distinguished whether the AP
does not relay broadcast from client to client or whether the Mac discards them;
this requires a monitor-mode capture or another client. It is not evidence of a defect
in the netif→C6→SDIO path.

<a id="uq-026b--prioridade-da-thread-tcpip-e-travamento-do-ping--2026-12-08"></a>
## UQ-026b — tcpip thread priority and `ping` hang — 2026-12-08

**Symptom (interactive session, image `ca319446…af3`).** `ping 192.168.1.31`
typed on the Tab5 froze the shell before printing `PING …`; `mem` sent
afterwards also did not respond. `ps` showed `tcpip_thread` with PRIO 1 (LOW),
while shell, `c6_link`, `wifi_netif`, touch, telemetry, audio and
usb_storage are at 2 (NORMAL) and the LCD at 3/4. The MaiaRTOS scheduler
(`select_next_locked`, `kernel/ksched.c`) strictly picks the highest-priority READY
task; `lwipopts.h` did not define `TCPIP_THREAD_PRIO`, so the
lwIP default (1) became `MAIA_PRIO_LOW` in `map_priority` (`sys_arch.c`).
`maia_tab5_wifi_netif_resolve` uses `tcpip_callback` and waits on the semaphore; with
the tcpip thread starved the shell blocked. A second automated session
reproduced the freeze with `ping 192.168.1.31 2` (no later `ps`
responded).

**Fix.** `#define TCPIP_THREAD_PRIO 3` (→ `MAIA_PRIO_HIGH`, below the
LCD service at HIGH+1, as ESP-IDF places tcpip above the application
tasks). Host test `lwip_sys_arch_test` updated to require HIGH;
`ctest -R "lwip|tab5_c6"` 6/6 PASS. P4 image `maia_m0.bin` 1.243.712 bytes,
SHA-256 `3f2daec7e171e25cad6a5b43ab75b95196b2d6abc5262ad8223f5b5fb89473fa`.

**Result on Tab5 (no traffic initiated by the Mac):**
- `ping 192.168.1.1 3`: 3/3 replies, 4,678–13,135 ms; `ps` showed
  `tcpip_thread` PRIO 3, BLOCK, 1195 switches. The shell no longer hung.
- `ping 192.168.1.31 3`: 0/3, but the command returned normally. The
  Mac ICMP counters (`netstat -s -p icmp`, `echo: 11`) did not change:
  no echo from the Tab5 reached the Mac.
- After the Mac ran `ping -c 1 192.168.1.25` (1/1, 172,8 ms), `ping
  192.168.1.31 3` on the Tab5 got 3/3, 11,6–23,3 ms.

**Interpretation.** The shell hang was CPU starvation of the tcpip thread,
now fixed. The remaining Tab5→Mac failure is outbound ARP resolution:
unicast works in both directions as soon as the Tab5 learns the Mac's MAC from
the Mac's ARP; the Tab5's `who-has .31` broadcast is not answered. Since the Tab5's DHCP
broadcast reaches the router and the Mac saw no ARP broadcast from other
clients, the suspicion remains AP→Mac broadcast delivery (not
distinguished between AP and Mac). The tcpdump capture of this trial was not done
(sudo prompt cancelled). Factory app restored in all sessions
(`restore_verified=true`, `restore_shell_seen=true`, app backup
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).

Artifacts in `maia-rtos-recovery/`:
- `tab5-manual-ping-20261208/`: `live.log`
  `fad5c1aa3d7fa877bfe6c5a12eefde0679e99c321a23549bf89ad2c1bc0d677d`,
  `run.log` `217273dd9276e48f21be0a61a7a5a00a21565fc84e67d3bb2e4ed7859e876fec`,
  `report.json` `05722f9e1348efc9f2a7e272b716e6483d1c270cbd13be929cd761be2130ee75`.
- `tab5-tcpip-starvation-20261208/`: `live.log`
  `1dbaa37d12657e4905e4a14779220916f0eddbc49bb757f376f19880e567a8ea`,
  `run.log` `ba3ad07044759a3468d0c40a4c21e819e2a40ba9e50c4a196c05010ef0091829`,
  `report.json` `05722f9e1348efc9f2a7e272b716e6483d1c270cbd13be929cd761be2130ee75`.
- `tab5-tcpip-prio-20261208/`: `live.log`
  `512ecb26054b257cce45f91412351aa6993367c3751d9ab2563af2d2fc5efd73`,
  `run.log` `acdab1d2df1fd1ccb75e7768727a968174382b4f69d9ccd2381e2e09529c9281`,
  `report.json` `7d739862cc14265fbf205560f926e46da79e0ec710c31de6655ac8c27b7a6606`.

  <a id="servidor-http-nativo-somente-leitura--2026-12-08"></a>
  ## Native read-only HTTP server — 2026-12-08

  **HARDWARE-TESTED, LIMITED.** The owner approved dashboard/status and listing/download
  of `/sd`, excluding upload/deletion and leaving the camera for the next unit.
  The new C11 implementation in `network/lwip_port/http_server.c` uses lwIP
  sockets, Maia task/mutex/notifications/heap and the public VFS. It does not import the
  reference ESP-IDF `httpd`, does not add a FreeRTOS/Arduino/ESP-IDF runtime
  on the P4 and does not modify the C6 firmware. It introduces no MMIO, pinout or other
  hardware fact; the previous lwIP/SDIO/VFS evidence remains valid.

  ### Interface and limits

  - `httpd [status|start [port]|stop]`; existing aliases `web`/`webcam`.
    Opt-in, default port 80, IPv4 on all available interfaces.
  - `GET /`: dashboard with uptime/counter and up to 32 entries of the `/sd` root,
    limited to an 8 KiB page, with an explicit truncation notice.
    HTML-escaped names and percent-encoded URLs; directories not navigable.
  - `GET /health`: `MaiaRTOS HTTP server ready\n`.
  - `GET /download?file=/sd/...`: nested paths, READ-only open,
    binary up to 1 MiB. Rejects invalid escapes, traversal and external roots.
  - GET only; incompatible methods 405, missing routes 404. No upload,
    deletion, TLS, authentication, snapshot or MJPEG.
  - One reusable NORMAL task, 16 KiB stack and heap workspace
    retained after stop; one client at a time. Headers up to 1 KiB; one request
    per connection, `Content-Length` and `Connection: close`.
  - Exchange deadline 5 s; half-close followed by draining up to 4 KiB/100 ms.
    Stop interrupts socket waits and waits for cleanup for up to 2 s; timeout
    returns an error, not success. Times subject to the scheduler/VFS, not WCET.
    Handles whose close fails remain under ownership for retry.
  - No access control: once started, `/sd` files are readable by
    clients reachable on the LAN. Do not expose to untrusted networks.

  ### Host and build

  macOS arm64, Apple Clang, preset `maia-host`: tests use real loopback TCP,
  pthread as the kernel adapter and a mock VFS, fragmenting send into up to 37 B and
  recv into up to 17 B. They cover binary with NUL, complete framing, escaping, paths,
  invalid methods/headers, limits, storage BUSY, truncated read, close
  retry, stop with a partial client and restart without creating another task.

  ```sh
  cmake --preset maia-host
  cmake --build build --target http_server_test lwip_sys_arch_test \
    lwip_http_client_test tab5_c6_lwip_input_test tab5_c6_rpc_test \
    tab5_c6_sta_rx_test -j8
  ctest --test-dir build -R 'lwip|tab5_c6|http_server' --output-on-failure
  ctest --test-dir build -R '^http_server_test$' --repeat until-fail:5 --output-on-failure
  cc -std=c11 -Wall -Wextra -Wpedantic -Werror \
    -fsanitize=address,undefined -pthread \
    -Iinclude -Inetwork/lwip_port/include -Ithird_party/lwip/src/include \
    -DLWIP_NETCONN=1 -DLWIP_SOCKET=1 -DLWIP_TIMEVAL_PRIVATE=0 \
    -DMEMP_NUM_NETCONN=64 tests/host/http_server_test.c \
    network/lwip_port/http_server.c third_party/lwip/src/core/def.c \
    -o /tmp/maia-httpd-asan
  /tmp/maia-httpd-asan
  printf '#include <maia/network/http_server.h>\nint main() { return 0; }\n' | \
    c++ -std=c++98 -Wall -Wextra -Wpedantic -Werror -Iinclude -x c++ -fsyntax-only -
  cmake --build /tmp/maia-netif-p4 --target maia_m0_image -j8
  ```

  Result: 7/7 related tests, five HTTP repetitions, ASan/UBSan and
  C++98 header passed. Negative VFS/client exchange messages on the host
  come from the injected truncated-read case. Initially the ASan test failed
  in framing (no memory diagnostic): 431 response cut at 37 B by
  POSIX close with pending input. Half-close/draining fixed the cause without
  weakening the complete-response assertion.

  Existing P4 profile: `MAIA_USE_FLASH_PRODUCT_LINKER=ON`,
  `MAIA_PRODUCT_SMP=ON`, `MAIA_PRODUCT_HIGH_SRAM=ON`; other probes off.
  ESP RISC-V GCC build passed the structural gate, 1.256.080 B; final image
  SHA-256 `8f3df4cdbc9b175dc3147f3dc2bcb0998e56cc1db7a1ac22086b1667e5043d8f`.

  ### Physical Tab5 and restore

  Port `/dev/cu.usbmodem1301`; Wi-Fi/DHCP `192.168.1.25`, Mac `.31`,
  server 8080. Original app validated/backed up before each flash.
  There was no separate priming ping before the first GET `/health`.

  First image (`2c14463e0a8e05fd60ec05d0bc982cdd0138ea7c3011ae875000ab7fe59bef19`)
  passed ten HTTP and lifecycle cases, before the half-close fix.
  On the final image, the battery passed **22 cases**: dashboard, health, download,
  traversal, external root, missing file, POST, DELETE and absent upload/delete
  routes (ten); oversized header → complete 431 repeated ten times;
  4 KiB body and duplicate Host → 400. Framing/Content-Length verified.
  Download of `/sd/hs20261208b/probe.bin`: nine bytes
  `00017FFF3C260D0A2A`, SHA-256
  `015d459ae64b9d29c1ee8fab8d7de8620704e3f93ae16020d4a41885b8f6bc65`.
  A new download after rejections confirmed byte-for-byte preservation.

  **Preserved failures:** before the final successful battery, three
  dashboard GETs ended at 1.072/2.671 B and generated `[HTTPD] client exchange
  failed (-1)`. Two curls measured 7,772 s and 9,093 s; another complete GET,
  2.671 B, took 1,475 s. `ifconfig` then showed RX 658/errors 0/TX 79.
  The deadline can end an incomplete transfer; the total time also
  includes teardown. The cause of these three stalls was not determined. Do not
  attribute it to the Mac/AP/C6 without evidence, nor declare stable delivery.

  Port 0 rejected; start 8081 with 8080 active returned -2. Stop acknowledged
  and curl received connection refused. Restart 8080 served health; `ps` showed
  the same task ID 2/priority 2/stack 16.384 before/after. Final state:
  stopped, requests 31, errors 3. Fixture removed with `rm`/`rmdir`;
  `hexread` refused to open the file and `ls` confirmed the directory absent.
  Both sessions restored the original app, `restore_verified=true`,
  `restore_shell_seen=true`; SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

  Final artifacts in `maia-rtos-recovery/tab5-http-server-20261208-02/`:

  | File | SHA-256 |
  |---|---|
  | `native-http-server.bin` | `8f3df4cdbc9b175dc3147f3dc2bcb0998e56cc1db7a1ac22086b1667e5043d8f` |
  | `live.log` | `57c2a24d51dd90f13846c02f55a82ffd570ee72cd28d17f2c883bb702b437f44` |
  | `run.log` | `ec4a1637ae12a1f9c6316afd41ce8217094747c608ac08ba88110470c568b9c3` |
  | `report.json` | `ba0e783aafb0dff3d30dca241e966c8b5c2518c267df64d068a58d7da5ab1376` |
  | `http-results.json` | `7c9c048ab623b3fa8281077cd6873c3871d16cdcba11c0d2732788db4c2e90dc` |

  First session in `tab5-http-server-20261208-01/`: `live.log`
  `abff0faff9b146f2ece803ebd41734e9bd09bf2c6d8f40ec8007a4cc062b5579`,
  `report.json` `577505223f75f194492ff306c42f589f3af7c80628bcbb92db3a8b22fc3e705f`,
  `http-results.json` `4d76a210a927651b72f4fba6740ba77dd8d13899056436c66112f24b17f9dc6e`.

  Physical reproduction: app backup/validation → flash only the native
  application → Wi-Fi/DHCP connection → new directory and `hexwrite` of the fixture above
  → `httpd start 8080` → listed requests (curl or real sockets) → validate
  hash/preservation → stop/connection refused/restart/`ps` → remove only the
  controlled fixture → restore/verify app. Credentials kept out of logs.
  Camera and prolonged stability: **NOT RUN**; next port SCCB/sensor.

## HTTP keep-alive after tcpip priority fix — 2026-12-08

**HARDWARE-TESTED, LIMITED (one run, with ARP workaround).** Native P4
image `maia_m0.bin`, SHA-256
`3f2daec7e171e25cad6a5b43ab75b95196b2d6abc5262ad8223f5b5fb89473fa`;
local fixture explicitly bound to `192.168.1.31:18080`. The protected
runner validated the factory app backup before flashing. After the probe
booted and the STA obtained DHCP `192.168.1.25/24`, the Mac started a single
ping to `.25` (1/1, 46,331 ms), resolving the peer's ARP. Then the
Tab5 pinged the fixture (1/1, 113,136 ms) and executed `http-seq`.

Both GETs returned HTTP 200 on the same connection: `/ka1` returned 27 bytes
with `fixture-connection=3 first`; the client confirmed `connection reused`;
`/ka2` returned 28 bytes with `fixture-connection=3 second`. The live output
of the fixture recorded both paths with HTTP 200 and `connection=3`. The
report verified `associated`, `ipv4_bound`, `fixture_host_ping_reply`,
both responses, reuse and the same connection ID, complete RX samples
and disconnection. RX errors: 0 before GET 1, after GET 1, after GET 2 and after
disconnection (frames 228, 231, 249 and 331).

**Recovery:** `probe_pass=true`, no fatal; `restore_verified=true` and
`restore_shell_seen=true`. The restored app has SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The fixture was shut down after the trial. This run validates the HTTP path
with the tcpip thread at HIGH, but does not remove the network limitation: the Mac ping
was needed before the Tab5 traffic; the cause of ARP broadcasts between
clients remains undistinguished.

Artifacts in `maia-rtos-recovery/tab5-http-keepalive-tcpipfix-20261208/`:
`report.json` `ddabf929a30667ac422ffde6edb4e2fb586bf99605e1d5bf321ace31f475c786`,
`probe-boot-1.log` `9bf9f54df29daa90670c07688414796a8cd037946e6c0300620892f863c3c497`,
`run.log` `f8efc218c1e06832b484ad9f366f4ca5af6ac1a26d66b0065f4aaf96eab93387`,
`mac-prime.log` `0bc3927fa96f2b0183bafc6a66d7c5ac6e8b1e39eb24b82d09bf8a6a8409ad96`,
`factory-backup-app.bin` `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`,
`factory-backup-raw.bin` `e168d6028ce5afa3a4c83353f2f644f22486efa09d57d60080ac8cc4efdc70d1`.

## Tab5 ping to second router — 2026-12-08

**HARDWARE-TESTED, LIMITED.** On the same native image
`3f2daec7e171e25cad6a5b43ab75b95196b2d6abc5262ad8223f5b5fb89473fa`,
with DHCP `.25` and no ping initiated by the Mac to the Tab5, the destination `192.168.1.2`
(another router, identified by the owner) replied 3/3 and then 2/3:
5/6 replies, 7,282–118,168 ms, one loss. The control `192.168.1.1`
replied 3/3; the Mac `192.168.1.31` replied 0/3 in the same session. All
commands returned to the shell. Before the ping to the Mac, `ifconfig` recorded
247 RX frames, zero RX errors and 19 TX.

This demonstrates reach to another LAN destination without Mac assistance, but
does not distinguish filtering on the Mac from traffic handling by the AP. UQ-026b
remains open, deferred by the owner to proceed with the HTTP server and camera.
The original app was restored: `restore_verified=true`,
`restore_shell_seen=true`, SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

Artifacts in `maia-rtos-recovery/tab5-ping-router2-20261208/`:
`live.log` `989bea340ce435599da333c4139f598d82ddc61cb17c33e06506b29ab859f9e3`,
`run.log` `2bf17f5e29125c058f6d37b6a5bea7846220dbe811fbb8370e62e532981effce`,
`report.json` `7d739862cc14265fbf205560f926e46da79e0ec710c31de6655ac8c27b7a6606`.

## SC2356 physical identification via native `camera probe` — 2026-12-09

**HARDWARE-TESTED, LIMITED (identification only).** The owner directed reverse
engineering from the official M5Stack/Espressif sources instead of waiting for
a sensor datasheet. `maia_tab5_camera_probe()`
([camera.c](../../boards/m5stack/tab5/camera.c)) ports only the steady state
that the M5Stack BSP `bsp_io_expander_pi4ioe_init()` (M5Tab5-UserDemo
`fe8aa051beb9385468f7e46b909e764169df3f7a`, `m5stack_tab5.c` L245-L286)
leaves on expander `0x43` P6/CAM_RST: `PULL_SEL=0x7F`, `PULL_EN=0x7F`,
`OUT_SET=0b01100110` (P6 high), `OUT_H_IM=0`, final `IO_DIR=0b01101111`
(P6 output), then the BSP's 50 ms wait. The native port changes only bit 6 by
masked read-modify-write with readback, waits 50 ms only if a bit changed,
then reads `0x3107`/`0x3108` at SCCB `0x36`. It does not pulse reset (the
`espp` sequence was not adopted), drive GPIO36/MCLK, write sensor registers or
touch CSI/ISP. Native sources contain no GPIO36 configuration, and the run
reset the chip through RTS before boot; no oscilloscope measurement was made.

Run on `/dev/cu.usbmodem1301`, esptool 4.12.0/pyserial 3.5 from
`idf5.4_py3.14_env`, image
`19fd60afc6380b1d6d1473486fde0c699d8da296367e75f2aaddeb5b48056d97`:

- 1st `camera probe`, issued while audio/C6 boot was still using System I2C:
  `failed during CAM_RST release (result=-1, i2c=-4)` (`MAIA_I2C_BUSY` after
  20 × 1 ms retries).
- 2nd `camera probe`: `chip ID 0xEB52 (SC2356/SC202CS); CAM_RST already
  released`, i.e. the first attempt had already left P6 in the BSP state.
- The app was restored: `restore_verified=true`, `restore_shell_seen=true`,
  SHA-256 `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  An earlier run flashed a stale `.bin` (`66b99935…`) without the command;
  it only printed the old usage line and was also restored.

Conclusions: this unit's sensor answers SCCB with PID `0xEB52` once P6 is in
the BSP state, without P4 driving GPIO36. That is consistent with the B08
onboard-oscillator route but does not prove which MCLK route feeds the sensor
during streaming, nor reset timing margins. Expander `0x43` OUTPUT is also
updated by audio (`audio.c`) and the antenna switch (`power.c`); these
per-transaction RMWs are not atomic across clients. P6 is verified by
readback, but a lost update remains possible until a shared expander owner
exists.

Related source facts for the next CSI stage:

- CSI power: ESP32-P4 datasheet Appendix A (pin overview, p. 94,
  <https://documentation.espressif.com/esp32-p4_datasheet_en.pdf#page=94>)
  places `CSI_DATA*` pins in the `VDD_MIPI_DPHY` domain (pin 41), shared with
  DSI. ESP32-P4 TRM §16.4.2.9.2 Example 1
  (<https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=1436>)
  uses VO3 at 2.5 V for `VDD_MIPI_DPHY`, and the Tab5 BSP
  `include/bsp/display.h:58` states `LDO_VO3 is connected to VDD_MIPI_DPHY`.
  MaiaRTOS already enables LDO3 at 2.5 V natively for DSI
  (`soc_ldo3_plan.c`); CSI reuse of that rail is not hardware-tested.
- Espressif `esp-video-components` `esp_cam_sensor/sensors/sc202cs`
  (commit `035775e81d911ebb6aee57e55fcb969c97331e54`, Apache-2.0): PID
  `0xEB52` from `0x3107`/`0x3108`; `SC202CS_ENABLE_OUT_XCLK` is an empty macro
  (the driver never generates XCLK); reset/PWDN are only toggled when GPIOs
  are configured; 1280×720 RAW8 30 fps uses 24 MHz XCLK and `mipi_clk`
  576 MHz on one lane. The Tab5 reference `sdkconfig` selects
  `CONFIG_CAMERA_SC202CS_MIPI_RAW8_1280x720_30FPS`. None of this code was
  imported yet.

Artifacts in `maia-rtos-recovery/tab5-camera-probe-20261209/`:
`probe.log` `d34e5b9893bb3f277d1b1c3990574f319f1f2c460b581f1b6d5061daf27a01a0`,
`run.log` `3183636dda6ada7f362735adee30914a4e92df1fa0b27872c14505eaa02ec90d`,
`report.json` `e512f8580bf29686ee0bbb37d54bfaae5b7e59c5ce09126f3a9f280218b81088`,
`stale-image-probe.log` `be4fb64d29b0ad5e5ee0b0b045553d77a0fc850ee6ed5b151e88ac713b622eb3`,
`tab5_camera_probe_run.py` `aba11afc98a2805919883f4624d555010ffeedc1d6ae8a4c0eb962ed4a7cf51b`.

Host: `tab5_camera_test` (masked bits, no-change path, BUSY retries, readback
mismatch, sensor NACK, wrong ID), `sc2356_test`, `tab5_power_test`,
`http_download_vfs_failure_test` and `native_shell_display_test` passed 5/5
(macOS arm64, Apple Clang); P4 `maia_m0_image` built and passed the
structural image gate.

## Native opt-in GPIO36 camera MCLK control — 2026-12-09

**HOST-TESTED; P4 image structurally built; NOT RUN on hardware.** Added the
native `camera mclk on|off` shell command and SoC API. It is not invoked during
boot and does not touch sensor registers, reset/power, CSI or ISP. The source
and register choices follow the pinned M5Stack BSP and ESP-IDF references
listed below; no ESP-IDF/FreeRTOS runtime or vendor code is imported.

### Primary references and register basis

- The official [M5Stack Tab5 documentation](https://docs.m5stack.com/en/core/Tab5),
  PinMap → CAM, labels GPIO36 `CAM_MCLK`. The official
  [B08 schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf),
  sheet 2 (PDF metadata date 2025-06-09), shows an onboard 24 MHz oscillator
  route to `CAM_MCLK_1V8` and the GPIO36 alternative through R27/R109 marked
  `NC`. This does not establish actual component stuffing on the physical
  Tab5 v1.3.
- The official [M5Stack `M5Tab5-UserDemo` source](https://github.com/m5stack/M5Tab5-UserDemo/tree/fe8aa051beb9385468f7e46b909e764169df3f7a),
  revision `fe8aa051beb9385468f7e46b909e764169df3f7a`,
  `platforms/tab5/components/m5stack_tab5/m5stack_tab5.c`,
  `bsp_cam_osc_init()`, sets 24 MHz LEDC on GPIO36. This is software precedent,
  not electrical or assembly proof.
- The register reference is ESP-IDF revision
  `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:
  [`ledc_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ledc_ll.h),
  `ledc_ll_set_slow_clk_sel()` and clock-divider accessors;
  [`hp_sys_clkrst_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h),
  `HP_SYS_CLKRST_PERI_CLK_CTRL22_REG` source/enable fields;
  [`ledc_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/ledc_reg.h),
  `LEDC_CONF`, timer, and channel register fields;
  [`clk_tree_defs.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/clk_tree_defs.h),
  `SOC_MOD_CLK_PLL_F80M` frequency;
  [`gpio_sig_map.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/gpio_sig_map.h),
  LEDC channel output signal indices. The source enum maps XTAL/RC_FAST/PLL_DIV
  to 0/1/2; timer-divider values are fractional.

### Implemented behavior

- `camera mclk on` selects LEDC PLL_DIV (nominal 80 MHz), configures timer 1
  at one-bit resolution with divider 427, and routes channel 0 to GPIO36. The
  divider calculation yields nominal 23.98 MHz; this is a register calculation,
  not a measured frequency.
- The LEDC source is global. To preserve the existing 5 kHz backlight on
  channel 1/timer 0, its 10-bit divider changes from 2000 (40 MHz XTAL) to
  4000 (nominal 80 MHz). `camera mclk off` stops channel 0, drives GPIO36 low,
  clears timer 1, and restores the original timer-0 divider/source.
- The command is manual, requires serialized task-context use, and must not be
  used while camera streaming. Neither `on` nor `off` belongs in the
  [tested no-GPIO36 profile](#tab5-reference-capture-without-gpio36-output-2026-12-10).

### Validation and limitations

The host `tab5_camera_clock_test` fixture validates clock/reset guards, divider
and channel configuration, source preservation, idempotent start/stop, and
that the known channel-1 backlight values are untouched. It passed together
with `tab5_camera_test` and `sc2356_test` (3/3); the public board header passed
a C++98 syntax compile; `git diff --check` passed.

The P4 `maia_m0_image` target built with the new source and passed the
structural image gate. Image SHA-256:
`0e1fc79aa1f2e4d8bf8e6778f246e0cbee16ed998a6252986f0041e16a7715f7`.
The build emitted warnings in unrelated existing functions; none pointed to
the new MCLK command or camera-clock source.

**NOT RUN on hardware:** no flash, shell invocation, backlight observation,
clock waveform measurement, or camera stream occurred. Tests do not establish
GPIO mux propagation, the fitted MCLK route, actual clock frequency, or sensor
compatibility. No camera-streaming behavior is claimed.

Full design, limitations, and commands: [native camera MCLK audit](../audits/native-camera-mclk.md).

## Native SC2356 RAW8 1280x720 mode table — 2026-12-09

**HOST-TESTED; NOT RUN on hardware.** Ported the ordered 130-entry
SC202CS/SC2356 RAW8 mode table to native `maia_i2c_bus_write16()` calls and
exposed it as the manual command `camera mode raw8-720p`. The command is not
called at boot. The mode sequence starts with software reset and retains
standby; this unit does not drive MCLK, touch board reset or power, enable
streaming, configure CSI/ISP, or capture a frame.

### Source provenance

Espressif `esp_cam_sensor` 0.7.1, `esp-video-components` revision
`035775e81d911ebb6aee57e55fcb969c97331e54`, Apache-2.0:
[`sc202cs_settings.h`](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/private_include/sc202cs_settings.h#L144-L212),
comment `cleaned_0x18_FT_SC2356_24Minput_576Mbps_1lane_8bit_1280x720_30fps`,
array `init_reglist_MIPI_1lane_raw8_1280x720_30fps`. The source profile
declares 24 MHz input, 576 Mbps, one lane, RAW8, 1280x720, 30 fps; these are
software mode parameters, not hardware measurements. See the [third-party
notice](../../LICENSES/THIRD_PARTY_NOTICES.md) and the existing [Tab5
camera and schematic evidence](#native-read-only-sccb-and-sc2356-probe-2026-12-08)
for board-level limitations and primary hardware references.

The port matches all 130 ordered register/value pairs. FNV-1a 64-bit over
`reg_hi, reg_lo, value`: `2e28d3cea2a39687`; SHA-256 over those serialized
bytes: `5ba5d0cc617ed067f19c5b36f5d0cf721a524ec11e7cf1fa079c108a2f978b3e`.
Host tests passed 3/3 (`sc2356_mode_test`, `tab5_camera_test`, `sc2356_test`),
including injected failure on the 50th transaction. Public board/sensor
headers passed C++98 syntax validation.

The native P4 `maia_m0_image` build passed its structural gate (six segments,
entry `0x40000020`); image SHA-256:
`3242f1ceab02b4aee01f12a325dc8b2c3230f650d9c77e9d6c09f1da8a7ea918`.
This was a build only, not a flash or a sensor test.

**NOT RUN on hardware:** no sensor writes, MCLK activation/measurement,
streaming, CSI/ISP initialization, or capture in this native unit. Reset
margins and the MCLK waveform remain unverified in [UQ-027](OPEN_QUESTIONS.md).
The [later reference test](#tab5-reference-capture-without-gpio36-output-2026-12-10)
sets the profile for a separate, bounded warm standby diagnostic; it does not
qualify this manual mode command on hardware.

Full design and test record: [native RAW8 mode audit](../audits/native-camera-raw8-mode.md).

## Native CSI/ISP integration boundary — 2026-12-09

**DESIGN ONLY; no implementation or physical test.** The first proposed slice is
a single RGB565 1280x720 capture. The calculated nominal size is 1.843.200
bytes; stride, alignment, DMA destination and cache coherence still need a
contract and validation. No firmware was flashed and no sensor, MCLK, CSI,
ISP or DMA was activated in this unit.

Primary sources consulted:

- [ESP32-P4 chip revision 1.3 TRM, pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf),
  §34.7.5–7, pp.1574–1575 (ISP input/camera/DMA controls), §38.7.2,
  p.1974 (MIPI reception stop) and DW-GDMA register 5.3, p.349 (global
  completion).
- ESP-IDF revision
  [`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0):
  [`esp_cam_ctlr_csi.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c),
  [`isp_core.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_isp/src/isp_core.c),
  [`dw_gdma_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h),
  and [`ldo_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ldo_ll.h).
- Espressif `esp_video` 0.7.0,
  [`esp-video-components` revision `4cf66fe7aa60df51e6d858047651d089e44e6a2e`](https://github.com/espressif/esp-video-components/tree/4cf66fe7aa60df51e6d858047651d089e44e6a2e):
  [`esp_video_csi_device.c`](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c)
  and [`esp_video_isp_device.c`](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_isp_device.c).
  They were used only as configuration and lifecycle references; their
  V4L2/VFS/FreeRTOS dependencies were not imported.
- Espressif sensor profile 0.7.1,
  [`esp-video-components` revision `035775e81d911ebb6aee57e55fcb969c97331e54`](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/sc202cs.c):
  RAW8, BGGR, 1280x720, one lane, 24 MHz XCLK and 576 MHz MIPI metadata are
  software profile values, not Tab5 measurements.

The reference path selects the ISP when `isp_info` exists and uses RGB565
as default output; this does not prove correct pixels on the device. The reference
requests LDO channel ID 3/2500 mV, mapped by the pinned LL to VO3; see
also the [native VO3 evidence](../audits/native-vo3-cycle.md) for the relation
with `VDD_MIPI_DPHY` and the electrical limits. UQ-014/UQ-016 remain open for
runtime ownership of VO3/MIPI/ISP/GDMA/IRQ and shutdown; UQ-007 for
PSRAM buffer/destination/cache. UQ-027 still requires native standby qualification
in the [profile without GPIO36](#tab5-reference-capture-without-gpio36-output-2026-12-10)
before streaming; the electrical margins and cold boot remain open.
The design result and its limits are in
[native-camera-csi-isp-boundary.md](../audits/native-camera-csi-isp-boundary.md).

The same document defines a proposed contract for the synchronous in-task call,
caller buffer, leases and `QUARANTINED` state on teardown failure. It is
**DESIGN**, not an API or interrupt/coherence proof: the cross-core ISR
notification remains unqualified. The state machine fixture below
does not prove interrupt/coherence, MMIO or hardware.

<a id="modelo-de-estado-de-captura-da-câmera--2026-12-09"></a>
## Camera capture state model — 2026-12-09

**HOST-TESTED; NOT A CAMERA DRIVER; hardware NOT RUN.** The private module
`drivers/camera/capture_session.c` implements only pure transitions and
state metadata. It is not integrated into a firmware target and does not perform
MMIO, allocation, tick waits, real leases, ISR, DMA or cache maintenance.
The precondition flags are inputs provided by the future hardware owner.

Command, macOS environment, host preset:

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target camera_capture_session_test sc2356_test sc2356_mode_test tab5_camera_test tab5_camera_clock_test
ctest --preset maia-host -R '^(camera_capture_session_test|sc2356_test|sc2356_mode_test|tab5_camera_test|tab5_camera_clock_test)$' --output-on-failure
```

Result on macOS: strict-warning build PASS; five camera-related tests
5/5 PASS, including `camera_capture_session_test`. Cases include
rejection without logical lease, valid completion, failed cache-sync, short
frame/error status, timeout/late event, safe teardown before DMA and
sticky quarantine. `git diff --check` PASS. Firmware build and hardware NOT
RUN; UQ-007/UQ-014/UQ-016/UQ-027 remain open.

## Host-only camera resource lease model (2026-12-09)

**HOST-TESTED; NOT A RUNTIME RESOURCE MANAGER; hardware NOT RUN.** A fixture
compiles the private camera lease model only in the host test target. Its six
exclusive logical slots are VO3 use, MIPI fabric, ISP, an opaque whole-GDMA
pool, an abstract IRQ route and an abstract framebuffer/buffer lease. The
current model also labels leases as operation-scoped or persistent. Persistent
claims reject normal release; the separate teardown release requires an
explicit caller assertion and cannot verify hardware. Requests are all-or-none;
conflicts return `BUSY`, and stale/tampered generation/lifetime tokens cannot
release current claims. No channel number, IRQ source, shared-resource
compatibility, MMIO, power action, or DSI integration is modeled as a hardware
fact.

Environment: macOS, `maia-host` CMake preset. The focused build/test command is:

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target camera_resource_lease_test camera_capture_session_test sc2356_test sc2356_mode_test tab5_camera_test tab5_camera_clock_test
ctest --preset maia-host -R '^(camera_resource_lease_test|camera_capture_session_test|sc2356_test|sc2356_mode_test|tab5_camera_test|tab5_camera_clock_test)$' --output-on-failure
```

The fixture checks synthetic display/camera conflicts, no partial acquisition,
successful acquisition after release, reentrant conflict, stale and narrowed
tokens, invalid inputs, generation exhaustion, and sticky quarantine with
retained ownership and blocked reacquisition/release. The strict-warning build
and all six focused camera CTests PASS; `git diff --check` PASS. These results
validate only the host state model. Firmware build and hardware capture are NOT
RUN. UQ-007/UQ-014/UQ-016/UQ-027 remain open.

### Persistent versus operation-scoped lifetime refinement (2026-12-09)

The host fixture now gives the display a persistent VO3/MIPI/GDMA-pool lease
and separate operation-scoped framebuffer and IRQ leases. Its simulated
ordinary LCD stop releases only the operation leases; a camera request for all
six logical resources remains `BUSY` without partial acquisition. Ordinary release
of the persistent token returns `TEARDOWN_REQUIRED`; a false teardown assertion
returns `TEARDOWN_UNVERIFIED`; the explicit true case models a separately
verified teardown and then allows the camera claim. The boolean is test input,
not a hardware or runtime proof. The regression checks that rejected release
leaves both the persistent token and table intact, altered lifetime tokens are
stale, and the verified-teardown path rejects an operation-scoped token.

Environment: macOS, `maia-host` preset; target hardware and firmware not used.
The strict-warning target build and focused CTest passed (1/1):

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target camera_resource_lease_test
ctest --preset maia-host -R '^camera_resource_lease_test$' --output-on-failure
```

`git diff --check`: **PASS**. No firmware or hardware test was run;
UQ-014/UQ-016 remain open.

## Native SoC MIPI owner coordinator (2026-12-10)

**HOST-TESTED; display owner integrated in firmware; no camera/CSI or hardware
claim.** The state transitions are shared by a private SoC coordinator:
`UNCLAIMED -> RESERVED -> EFFECT_STARTED`, with post-effect failure entering
`QUARANTINED`. The native display preparation path reserves `DISPLAY` before
MIPI preparation and retains it after any later failure. The coordinator uses
the existing architecture-wide recursive lock only around state transitions;
it has no release API and makes no peripheral or VO3 writes itself. Camera has
not been connected to this coordinator.

Sources: [display prepare entry](../../soc/espressif/esp32p4/soc_display_native.c#L479),
[MIPI preparation](../../soc/espressif/esp32p4/soc_display_native.c#L126),
[owner runtime](../../soc/espressif/esp32p4/mipi_owner_runtime.c),
[state transitions](../../soc/espressif/esp32p4/mipi_owner_state.c),
[kernel lock contract](../../include/maia/arch/irq.h),
[runtime host test](../../tests/host/esp32p4_mipi_owner_runtime_test.c),
[state host test](../../tests/host/esp32p4_mipi_owner_model_test.c), and
[DSI owner trace](../audits/native-camera-csi-isp-boundary.md#native-dsi-runtime-owner-and-serialization-trace-2026-12-09).

Environment: macOS; strict-warning CMake `maia-host` preset.
Focused owner CTests: **PASS (2/2)**; seven camera/ownership regression CTests:
**PASS (7/7)**. Native image command:
`cmake -S . -B /tmp/maia-p4-mipi-owner-20261210 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py && cmake --build /tmp/maia-p4-mipi-owner-20261210 --target maia_m0_image -j4`.
Result: **PASS**, F0 flash image structural validation passed; existing warnings
were in unrelated files. No flash, UART run or hardware test: **NOT RUN**.
`git diff --check`: **PASS**. UQ-014/UQ-015/UQ-016 remain open.

Host command:
`cmake --build --preset maia-host --target esp32p4_mipi_owner_model_test esp32p4_mipi_owner_runtime_test -j4 && ctest --preset maia-host -R '^(esp32p4_mipi_owner_model_test|esp32p4_mipi_owner_runtime_test|camera_capture_session_test|camera_resource_lease_test|tab5_camera_test|tab5_camera_clock_test|sc2356_test)$' --output-on-failure`.

## Native SC2356 warm standby qualification — 2026-12-10

**HARDWARE-TESTED, bounded sensor standby only.** A separate core0-only MaiaRTOS
RAM probe prepared GPIO31/32 and adopted them into the native I2C bus. It read
the PI4IO E1.P6 configuration and output-latch bits before and after the sensor
operation, aborting before sensor access unless they matched the expected
steady-high BSP values.
The probe did not write the expander, configure GPIO36, initialize display, SD,
CSI, ISP or DMA, or start sensor streaming. The selected sensor mode table
does issue its sensor soft-reset write (`0x0103=0x01`); it did not pulse the
board CAM_RST line.

On the attached Tab5, the RAM UART capture reported
`CAMERA_STANDBY result=0 stage=6 id=0xEB52 writes=130 bus_error=0` followed by
`MAIA_CAMERA_STANDBY_PASS`. The pass path requires readbacks `0x0100=0x00`
(stream off), `0x3031=0x08` (RAW8), `0x3208/09=0x0500` (1280 pixels) and
`0x320A/B=0x02D0` (720 lines), followed by successful P6 verification.
Individual PI4IO bytes and sensor readbacks are not printed by this probe; the
captured stage-6 PASS records completion of those checks, not a waveform or
pixel measurement. The PI4IO reads do not measure CAM_RST pin voltage. No frame
was captured.

The 13,760-byte probe image was loaded on `/dev/cu.usbmodem1301` with esptool
4.12.0 `load_ram`; `write_flash` was never used. After the run, a separate
reset booted the preserved flash desktop; the recovery capture records
`Camera: Ready / Idle (SC202CS MIPI CSI 1280x720)`. The first recovery check
omitted the terminal-selection keystrokes and did not confirm idle; the
corrected read-only sequence (`Esc Esc`, `t`, `echo`, then `camera status`)
succeeded. No flash contents were changed.

### Hardware/software references

- [M5Stack Tab5 documentation](https://docs.m5stack.com/en/core/Tab5), no
  published revision/date; consulted 2026-12-10, **PinMap → CAM** and
  **PinMap → PI4IOE5V6408**: GPIO31/32 camera I2C and E1.P6 CAM_RST at
  expander `0x43`.
- [Tab5 schematic PDF](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf),
  B08, metadata creation date 2025-06-09, sheets 1–2: E1.P6/CAM_RST and the
  camera power/clock circuit. The document does not establish component
  stuffing on this unit.
- Espressif `esp_cam_sensor` 0.7.1, Apache-2.0,
  [`sc202cs_settings.h`](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/private_include/sc202cs_settings.h#L144-L212),
  revision `035775e81d911ebb6aee57e55fcb969c97331e54`, array
  `init_reglist_MIPI_1lane_raw8_1280x720_30fps`: source of the 130 writes.
  Its 24 MHz input is a profile precondition, not a measurement.
- See also [the no-GPIO36 reference capture](#tab5-reference-capture-without-gpio36-output-2026-12-10)
  and [the pinned table port](#native-sc2356-raw8-1280x720-mode-table--2026-12-09).

### Reproducible validation

macOS arm64; GCC `riscv32-esp-elf` 14.2.0
(`esp-14.2.0_20241119`); esptool 4.12.0; pyserial 3.5. Build and host
regression:

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target tab5_camera_test sc2356_mode_test sc2356_test -j4
ctest --test-dir build -R '^(tab5_camera_test|sc2356_mode_test|sc2356_test)$' --output-on-failure
cmake -S . -B /tmp/maia-camera-standby-probe-20261210 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_CAMERA_STANDBY=ON
cmake --build /tmp/maia-camera-standby-probe-20261210 --target maia_sched_probe_ram -j4
cmake -S . -B /tmp/maia-camera-standby-conflict-20261210 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_CAMERA_STANDBY=ON -DMAIA_NATIVE_PROBE_TOUCH=ON
printf '#include <maia/boards/tab5_camera.h>\nint main() { return MAIA_TAB5_CAMERA_STANDBY_OK; }\n' \
  | c++ -std=c++98 -Wall -Wextra -Werror -Iinclude -x c++ -fsyntax-only -
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py \
  --chip esp32p4 elf2image \
  --output /tmp/maia-camera-standby-probe-20261210.bin \
  /tmp/maia-camera-standby-probe-20261210/maia_sched_probe_ram.elf
shasum -a 256 /tmp/maia-camera-standby-probe-20261210.bin
```

Host camera regressions: **PASS (3/3)**, including success, invalid P6 (no
sensor access or write), wrong PID, failed fourth table write (three
completed), and mismatched mode readback. Public camera header C++98 syntax
check: **PASS**. The intentionally incompatible camera-standby + touch CMake
profile was rejected with the expected fatal conflict message. The native
runtime-symbol gate passed; the linker accepted the ELF in the RAM image's
160 KiB region (`.text + .bss`: 54,292 bytes). The linker emitted an RWX
LOAD-segment warning, and `objcopy` reported empty flash load segments while
producing the RAM image; neither command failed, and the runtime-symbol gate
passed.
`elf2image` produced a one-segment image at `0x4FF00000`, entry `0x4FF00100`,
13,760 bytes, SHA-256
`09ae9d5d9f377f2b31a02758f1fbe56bde603a97719438770f01e533d4c460c1`.

Raw device captures are archived outside Git:
[probe UART](../../../maia-rtos-recovery/tab5-camera-standby-native-20261210/probe-uart.log)
(SHA-256 `64e25fd688a3afe37f4f87cef15126b181255f3573f03121aa95bd3c27bd371f`)
and [verified flash recovery](../../../maia-rtos-recovery/tab5-camera-standby-native-20261210/flash-recovery-verified-2.log)
(SHA-256 `f5909b39cb87c79d2d183fc211b6347e9cd813a0d42207dd7ee4945ab2c44c41`).
`git diff --check`: **PASS**.

This qualifies only the tested unit's warm standby path. The board's fitted
clock route, MCLK waveform/frequency, sensor electrical margins and cold-start
reset behavior remain unverified under [UQ-027](OPEN_QUESTIONS.md). No native
CSI/ISP setup, streaming, DMA capture or image-quality result is claimed;
UQ-007/UQ-014/UQ-016 remain separate gates.

## Native DSI ownership and serialization trace (2026-12-09)

**CODE AUDIT ONLY; no hardware claim.** The active source trace follows the
default flash-XIP path from `maia_display_init()` through
`maia_esp32p4_display_st7121_prepare()` and `display_native_dsi_setup()` to the
LCD owner service. It confirms that VO3/MIPI/DSI setup precedes LCD task/service
creation, and that the fixed VO3 and DSI boot claims have no full runtime
release. The clean LCD stream stop releases the framebuffer/PSRAM DMA lease and
IRQ route, but leaves the DSI GDMA staged state `OWNED` for warm reuse. Thus
`request_stop()` is not a resource handoff to CSI. This trace assigns no camera
channel or IRQ and establishes no DSI/CSI coexistence.

Sources: [build selection](../../CMakeLists.txt#L227),
[product display startup](../../soc/espressif/esp32p4/soc_display_product.c#L329),
[native DSI setup](../../soc/espressif/esp32p4/soc_display_native.c#L373),
[LCD service](../../services/lcd_output.c#L217),
[async prepare](../../soc/espressif/esp32p4/dsi_lcd_async_impl.h#L95) and
[stop](../../soc/espressif/esp32p4/dsi_lcd_async_impl.h#L284),
[persistent DSI DMA stage](../../soc/espressif/esp32p4/dsi_dma_stage.h#L99),
[VO3 lifetime contract](../../include/maia/soc/esp32p4_ldo3.h#L53),
[DSI access contract](../../include/maia/soc/esp32p4_dsi_access.h#L23),
and the existing [LCD lifecycle](../audits/native-lcd-lifecycle.md) and
[LCD stream](../audits/native-lcd-stream.md) audits. These are source/interface
facts; no new hardware behavior is inferred. MIPI/ISP/DMA silicon behavior
continues to be bounded by the primary TRM sources already cited in those
audits and in [the CSI/ISP boundary](../audits/native-camera-csi-isp-boundary.md).

Environment: macOS; active checkout source/documentation review only.
Firmware build, host tests, and hardware test: **NOT RUN** (documentation-only
unit). `git diff --check`: **PASS**.
UQ-014/UQ-016 remain open.

## Native MIPI per-resource ownership and display settle — 2026-12-10

**HOST-TESTED ownership model; HARDWARE smoke of the changed display boot path
only.** The SoC owner coordinator now tracks `VO3_2500` (shared), `CLKRST`,
`DSI`, `CSI`, `ISP` and `GDMA_CH0` per owner. The native display reserves all of
them for boot preparation and settles to `VO3_2500 | DSI | GDMA_CH0` after DSI
setup succeeds; the camera set is `VO3_2500 | CLKRST | CSI | ISP`. Contract and
code trace: [audit](../audits/native-camera-csi-isp-boundary.md#per-resource-ownership-and-display-settle--2026-12-10).

Primary software sources (pinned): ESP-IDF
[`esp_ldo_regulator.c` @ f5c3654a](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/ldo/esp_ldo_regulator.c),
`esp_ldo_acquire_channel()` lines 44–116 (non-adjustable same-voltage
consumers share `ref_cnt`) and `esp_ldo_release_channel()` lines 118–143;
`esp_video` 0.7.0
[`esp_video_csi_device.c` @ 4cf66fe7](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c)
lines 25–26 and 277–296 (VO3/ID 3 at 2500 mV); M5Stack Tab5 BSP
`include/bsp/display.h` lines 58–59 and `m5stack_tab5.c` lines 1164–1173 in the
preserved reference tree. No voltage, current or physical coexistence was
measured.

Host (macOS, Apple Clang, `build/`): `make esp32p4_mipi_owner_model_test
esp32p4_mipi_owner_runtime_test product_touch_test && ctest -j8` → **138/138
PASS**. The model test also passed with `-fsanitize=address,undefined`.
`product_touch_test` had stopped linking after `maia_tab5_camera_bind` joined
product touch startup; its stub and bind mask were updated.

P4 image: `cmake -S . -B /tmp/maia-p4-mipi-split-20261210
-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake
-DMAIA_ESPTOOL_EXECUTABLE=$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
&& cmake --build /tmp/maia-p4-mipi-split-20261210 --target maia_m0_image -j8` →
**PASS** (6 segments; existing unrelated warnings).

Hardware (Tab5, `/dev/cu.usbmodem1301`):
`$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python
tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
../maia-rtos-recovery/tab5-mipi-owner-split-20261210/maia_m0.bin --out
../maia-rtos-recovery/tab5-mipi-owner-split-20261210/run --marker "Native module
graphics integrated with LCD service" --observe-seconds 20 --capture-seconds 90`.
Result: **PASS** — ST7121 reset/ID, all `NATIVE_LCD` steps `result=0`, LCD,
touch and module-graphics services ready, no `MIPI owner` failure or fatal
marker in 20 s of observation; original app restored and esptool-verified
(`restore_verified: true`). No visual observation was requested.

| Artifact (`../maia-rtos-recovery/tab5-mipi-owner-split-20261210/`) | SHA-256 |
|---|---|
| `maia_m0.bin` | `3317e38eba48cb0aa87e91c72b8b895ab28ff521c59d6316341e1a034da6d492` |
| `run/probe-boot-1.log` | `9d793c14a9cf6bbd8277144a967bea9e9beb48ed1073446c1ff55766a40c2c83` |
| `run/report.json` | `66b7ab8ecd3e465dac68f986df908b60bb423095794bf740402b932bee078494` |
| `run/restore-boot.log` | `81c0b5b2b664a54ed89669f5c3eabc148ba0248be8e80c0fdf8b1514feaf8b3d` |
| `run/factory-backup-app.bin` | `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` |

Not established: camera claim from a real caller, CSI/ISP/DMA activation,
camera GDMA channel/IRQ assignment, live teardown/release, VO3 voltage/load,
and display/camera coexistence on hardware. UQ-014/UQ-015/UQ-016 remain open.

**Correction (later the same day):** the claim in this unit's audit section
that runtime readers only test the MIPI system clock bit 5 was incomplete; the
running LCD stream compared whole CLKRST words and assumed the whole DW-GDMA
controller. See the next section.

## Channel-local LCD stream and shared DW-GDMA IRQ — 2026-12-10

**HOST-TESTED contract; HARDWARE smoke of the product LCD path only.** The
LCD stream now masks only CSI/ISP clock/reset fields in its runtime CLKRST
guard, keeps `DMAC_EN|INT_EN` set, touches only DW-GDMA channel 0, and the
shared source-24 IRQ demultiplexes on `DMAC_INTSTATUS0` with per-channel
attach. Contract:
[audit](../audits/native-camera-csi-isp-boundary.md#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10).

Primary software sources (ESP-IDF `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`):
`components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h` (SOC_CLK_CTRL1
CSI_BRG/CSI_HOST bits 10/11; PERI_CLK_CTRL03 CSI DPHY bits 2–4, DSI DPHY bits
0–1; PERI_CLK_CTRL25 ISP bits 23–25; HP_RST_EN0 bits 27–29; FORCE_NORST0
bits 12–14); `components/soc/esp32p4/register/soc/dw_gdma_reg.h`
(`DMAC_INTSTATUS0` +0x30 CHn bits 0–3; CHn INTSIGNAL_ENABLE0 +0x190+n*0x100);
`components/hal/esp32p4/include/hal/dw_gdma_ll.h` (`CHANNEL_EVENT_MASK(chan)
= 1<<chan`, common mask `1<<16`); `components/esp_hw_support/dma/dw_gdma.c`
lines 578–650 (per-channel ISR, shared interrupt on `INTSTATUS0`);
`components/hal/dw_gdma_hal.c` lines 12–18 (controller enabled once per group);
`components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c` lines 183–211 and
300–353 (CSI allocates its own channel). No measurement of two simultaneous
channels was made.

Host (macOS, Apple Clang, `build/`): `cmake --build build && ctest --test-dir
build -j8` → **138/138 PASS**. `dw_dma_irq_test` and `dsi_lcd_async_test` also
passed with `-fsanitize=address,undefined` (`/tmp/maia-asan-gdma-local`).

P4 image: `cmake -S . -B /tmp/maia-p4-gdma-local-20261210
-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake
-DMAIA_ESPTOOL_EXECUTABLE=$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
&& cmake --build /tmp/maia-p4-gdma-local-20261210 --target maia_m0_image -j8`
→ **PASS** (existing unrelated warnings).

Hardware (Tab5, `/dev/cu.usbmodem1301`):
`$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python
tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 --image
../maia-rtos-recovery/tab5-gdma-channel-local-20261210/maia_m0.bin --out
../maia-rtos-recovery/tab5-gdma-channel-local-20261210/run --marker "Native module
graphics integrated with LCD service" --observe-seconds 60 --capture-seconds 90`.
Result: **PASS** — all `NATIVE_LCD` steps `result=0`, LCD, touch and
module-graphics services ready, shell self-test ran, no fatal in 60 s; last
trap `mcause=0xB8000011` (external line 17), 65 non-timer/non-ecall/non-sync
traps versus 67 in the previous unit's smoke. Unknown external IRQs are fatal
and a level source left pending would stall the system, so the demux served
the LCD channel; LCD frame counters were not captured (the product prints none)
and no visual observation was requested. Original app restored and
esptool-verified (`restore_verified: true`).

The standalone `maia_sched_probe_ram` LCD-stream probe was not used: it no
longer builds without the PSRAM boot profile (unused `fb_boot_entry_report`,
missing SDIO dispatch symbol, `L2MEM_LOW` overflow by 4640 bytes). Not fixed
in this unit.

| Artifact (`../maia-rtos-recovery/tab5-gdma-channel-local-20261210/`) | SHA-256 |
|---|---|
| `maia_m0.bin` | `5e5ae8ae685b89a546b48ff35708b62f57c163cb3cb6ac2b38dbc0d414f0e0a2` |
| `run/probe-boot-1.log` | `0c4dffeff86493100971d94013d4be76bce349a9c478fd6c2bc56c01ba6580b6` |
| `run/report.json` | `9b2c9daf22adb7fb983ac72cebb567b5845915f352ee46ac2d0d9c74a0f813c9` |
| `run/restore-boot.log` | `68d0274645323ebbbde4b9622609769400d55ede1c7b27f7cb0ef49e0fb729d4` |
| `run/factory-backup-app.bin` | `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` |

Not established: two channels active on hardware, camera channel/handshake,
LCD frame rate under camera load, camera claim from a real caller.
UQ-014/UQ-015/UQ-016 remain open.

## Camera DMA channel reservation and parked-state preflight — 2026-12-11

**HOST-TESTED; the opt-in read-only preflight was exercised on the Tab5. Its
initial conservative gate safely refused; the corrected signal-state gate
passed as recorded below.** The runtime camera owner set now
includes native zero-based DW-GDMA channel 1 (hardware CH2), leaving channel 0
(CH1) with the native DSI stream. This is an explicit native allocation policy:
the pinned ESP-IDF camera driver configures `DW_GDMA_ROLE_PERIPH_CSI` and calls
the generic allocator; `dw_gdma.c` `channel_register_to_group()` searches
software slots from index 0 and picks the first free one. The CSI handshake
identifier is not a hardware channel number or availability check.

`maia_esp32p4_mipi_owner_camera_reserve_parked()` rejects calls unless the
scheduler has started, the caller is on core0 and local interrupts are enabled.
It atomically claims ownership, then performs bounded read-only checks of the
RCC clock/reset fields and DW-GDMA channel-1 state under the global lock.
CSI-specific system/PHY clocks must be off; CSI host/bridge and ISP resets must
be asserted; `FORCE_NORST` fields must be clear. It reads no CSI/ISP peripheral
register while their buses are gated or blocks held in reset. It reads DW-GDMA
only after CPU and SYS bus-clock bits are enabled, and requires channel 1's
enable/suspend/abort/status/FIFO state idle. The channel signal gate considers
only documented writable bits and accepts the all-on reset default or the
all-off state used by the unowned-channel IRQ mask; mixed signal settings remain
a refusal. Shared words compare only channel-1 bits so activity on LCD channel0
or another channel does not invalidate this claim. Failed checks cancel the
pre-effect reservation. The API has no MMIO write path and generic
`reserve(CAMERA)` is rejected.

Sources, pinned ESP-IDF commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`:
[`dw_gdma.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c),
`channel_register_to_group()`/`dw_gdma_new_channel()` (first-free allocation);
[`esp_cam_ctlr_csi.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c),
lines 183–211 (CSI role/handshake and generic allocation);
[`dw_gdma_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h)
and [`hp_sys_clkrst_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h)
for register layout and clock/reset masks. Reset prerequisite:
ESP32-P4 chip1.3 TRM pre-release v0.4, section 38.7.2 p1974. No third-party
code was imported.

Signal-state source: the pinned
[`dw_gdma_reg.h` @ f5c3654a, `DMAC_CH2_INTSIGNAL_ENABLE0_REG` lines 3431–3618](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3431-L3618)
defines register `+0x290`; the writable interrupt-signal fields have reset
default 1, and the RO bit25 field also has default 1. The writable mask is
`0xF83F7FFB` (complement `0x07C08004`). Thus the later observed
`0xFFFFFFFF` matches the documented writable-field reset pattern; it does not
identify which boot stage last left the register at that value or establish
external-producer quiescence.

Host (macOS, Apple Clang):
`cmake --build build --target esp32p4_mipi_owner_runtime_test
esp32p4_mipi_owner_model_test -j8 && ctest --test-dir build -R
'esp32p4_mipi_owner_(runtime|model)_test' --output-on-failure` → **2/2 PASS**.
The tests cover boot/ISR/core1 context refusal without MMIO, conflict with
display boot, non-parked CSI fields, occupied channel1, stability changes,
allowed concurrent changes on other channels, successful reservation, and
pre-effect cancel.

The focused runtime test also passed with
`cc -std=c11 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined
-DMAIA_MIPI_OWNER_RUNTIME_TEST=1 -Iinclude -Isoc/espressif/esp32p4
tests/host/esp32p4_mipi_owner_runtime_test.c
soc/espressif/esp32p4/mipi_owner_state.c
soc/espressif/esp32p4/mipi_owner_runtime.c -o
/tmp/maia_mipi_owner_runtime_asan && /tmp/maia_mipi_owner_runtime_asan`.

Full host: `cmake --build build -j8 && ctest --test-dir build -j8
--output-on-failure` → **138/138 PASS**.

P4 image (toolchain GCC 14.2):
`cmake -S . -B /tmp/maia-p4-camera-claim-20261211
-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake
-DMAIA_ESPTOOL_EXECUTABLE=$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
&& cmake --build /tmp/maia-p4-camera-claim-20261211 --target maia_m0_image -j8`
→ **PASS**. Image SHA-256:
`24bdb87077594caff0bad17e096160f5049e848321ddf8315f9e3e6046485347`.

### Opt-in LCD-adjacent preflight on Tab5 — 2026-12-11

The diagnostic is disabled by default and was enabled only for the flash-XIP
product image. It creates a normal-priority core-0 task after native display
initialization. The task calls the read-only camera claim/preflight, cancels
immediately if it succeeds, and never starts a hardware effect. The LCD and
touch services reported ready before the task ran.

Validation on macOS arm64:

```sh
cmake --build build -j8
ctest --test-dir build -j8 --output-on-failure
```

Result: **138/138 host tests passed** (3.33 s). The focused runtime test also
passed with AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic -Werror \
  -fsanitize=address,undefined -DMAIA_MIPI_OWNER_RUNTIME_TEST=1 \
  -Iinclude -Isoc/espressif/esp32p4 \
  tests/host/esp32p4_mipi_owner_runtime_test.c \
  soc/espressif/esp32p4/mipi_owner_state.c \
  soc/espressif/esp32p4/mipi_owner_runtime.c \
  -o /tmp/maia_mipi_owner_runtime_preflight_asan
/tmp/maia_mipi_owner_runtime_preflight_asan
```

P4 image builds (GCC 14.2):

```sh
cmake --build /tmp/maia-p4-camera-preflight-off-20261211 \
  --target maia_m0_image -j8
cmake --build /tmp/maia-p4-camera-preflight-on-20261211 \
  --target maia_m0_image -j8
```

Both passed the image structural gate. The normal image SHA-256 is
`8c57e9805b2b1bab955aef4105e4207534b1d55eabd9711e21652db801f85618`.
The diagnostic image used for the device run has SHA-256
`522e0d4170c75658f37d1677b9702d4bce0e2872ab83c035a5717db426503260`.

The first guarded `tests/hardware/run_f0_flash_probe.py` run, invoked with
Espressif's `idf5.4_py3.14_env` Python, backed up the original app, loaded the
diagnostic image, captured UART, restored the app and verified the backup
SHA-256. With the then-current conservative gate, it reported
`claim=-2` (`BUSY`), `reason=0x00000400`, `core=0`, followed by
`MAIA_CAMERA_OWNER_PREFLIGHT_FAIL`. The raw signal word was interleaved with a
concurrent SDMMC log, so its bits were not inferred. This was a safe refusal
and not a preflight pass; the corrected classification and repeat are below.

That initial runner report had `marker=true`, `fatal=false`, and
`restore_verified=true`; its `probe_pass=true` meant only that the diagnostic
marker appeared, not that the camera preflight passed. The restored app backup
SHA-256 is
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
See the [captured boot log](../../../maia-rtos-recovery/tab5-camera-owner-preflight-20261211-1152/final/probe-boot-1.log)
and [runner report](../../../maia-rtos-recovery/tab5-camera-owner-preflight-20261211-1152/final/report.json).

Repository write-site review found that native LCD setup programs channel 0's
signal-enable register, while the shared IRQ demultiplexer only writes zero to
unowned channel signal-enable registers when their interrupt is pending. No
native P4 write enabling channel 1 was found. The all-one readback matches the
documented default; the writer/stage is not attributed.

The delayed read-only run with the original gate then captured
`claim=-2 cancel=skipped core=0 reason=0x00000400
ch1_signal=0xFFFFFFFF effect=not-started`; the old `ch1_signal != 0` predicate
therefore rejected the documented default. Its runner marker was not a
preflight pass, and the original app restore/hash verified:
[UART capture](../../../maia-rtos-recovery/tab5-camera-owner-preflight-delayed-f841a55/probe-boot-1.log),
[runner report](../../../maia-rtos-recovery/tab5-camera-owner-preflight-delayed-f841a55/report.json).

The initial run demonstrated safe refusal only. The corrected classification
and successful read-only claim/cancel are recorded below; neither proves camera
operation or frame capture.

### Documented signal default and corrected Tab5 preflight — 2026-12-11

The preflight now accepts a signal-register readback only when all writable
fields are at the documented all-on default or all writable fields are off;
mixed writable bits still report `DMA_SIGNAL`. The focused host test covers
default-on acceptance, all-off acceptance with non-writable bits set, and
partial-state refusal. Validation on macOS:

```sh
cmake --build build --target esp32p4_mipi_owner_runtime_test -j8
ctest --test-dir build -R '^esp32p4_mipi_owner_runtime_test$' --output-on-failure
cc -std=c11 -Wall -Wextra -Wpedantic -Werror \
  -fsanitize=address,undefined -DMAIA_MIPI_OWNER_RUNTIME_TEST=1 \
  -Iinclude -Isoc/espressif/esp32p4 \
  tests/host/esp32p4_mipi_owner_runtime_test.c \
  soc/espressif/esp32p4/mipi_owner_state.c \
  soc/espressif/esp32p4/mipi_owner_runtime.c \
  -o /tmp/maia_mipi_owner_runtime_preflight_asan
/tmp/maia_mipi_owner_runtime_preflight_asan
cmake --build build -j8
ctest --test-dir build -j8 --output-on-failure
```

Result: focused test **1/1 PASS**, ASan/UBSan **PASS**, complete host suite
**138/138 PASS** (3.32 s). The GCC 14.2 diagnostic P4 image build
`cmake --build /tmp/maia-p4-camera-preflight-on-20261211 --target maia_m0_image -j8`
passed the image structural gate: 1,262,432 bytes, SHA-256
`4551795650f011d1934c6eeca3a57f0589ddfd90be96e7c1bd108cce7edf1e0d`,
validation hash
`99aed13cf2541a8df0d1ba258cfccae3feb784596b5a2d84c896ec7d5d167b82`.

The first target capture used the runner's 8-second default and ended during
LCD `fast_start` before the diagnostic marker; it had no fatal and restored
the app (`restore_verified=true`). Repeating with a 30-second capture:

```sh
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --port /dev/cu.usbmodem1301 \
  --image /tmp/maia-p4-camera-preflight-on-20261211/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-owner-preflight-mask-retry30-20261211 \
  --capture-seconds 30 \
  --marker MAIA_CAMERA_OWNER_PREFLIGHT_PASS
```

Tab5 result: `claim=0 cancel=0 core=0 reason=0x00000000
ch1_signal=0xFFFFFFFF effect=not-started`, followed by
`MAIA_CAMERA_OWNER_PREFLIGHT_PASS`; runner `fatal=false`, `probe_pass=true`,
`restore_verified=true`. The app was restored with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
See the [UART capture](../../../maia-rtos-recovery/tab5-camera-owner-preflight-mask-retry30-20261211/probe-boot-1.log)
and [runner report](../../../maia-rtos-recovery/tab5-camera-owner-preflight-mask-retry30-20261211/report.json).

This proves only the read-only claim/cancel under the observed parked state.
It does not prove channel availability under every external producer, IRQ
attachment, two-channel operation, camera/display coexistence, sensor
operation, analog settling, or frame capture. No CSI/ISP/DMA write or camera
interrupt was attempted. UQ-014/UQ-016 remain open.

## Channel-1 DW-GDMA IRQ attach/detach — 2026-12-11

**HARDWARE-TESTED limited attach/detach; no physical interrupt delivery.**
With the Tab5 LCD/touch path ready, the opt-in diagnostic reserved the camera
owner, attached the Maia channel-1 callback to the active shared CLIC route,
checked the parked channel state, masked only writable CH2 signal-enable
fields, detached, and restored the original writable signal state. Observed
`line=0x00000012 signal_before=0xFFFFFFFF callbacks=0 result=PASS`; no DMA
transfer, pending event, CSI/ISP write, or camera capture was performed. The
runner reported `probe_pass=true`, `fatal=false`, and verified restoration of
the original application, SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

The diagnostic build completed; image SHA-256
`c86df015a910530f19034edaaaed45a10c7324c84f510805b0ac61eda9b74705`.
Bundled esptool 4.12.0 `image_info` accepted the image and validated its
checksum and validation hash. Host suite: **138/138 PASS**; focused test under
ASan/UBSan: **PASS**. Host tests establish only the software contract: masking
signal-enable preserves the pending status in the fake, dispatch invokes the
attached callback for a simulated pending CH1, and detach rejects abort/pending
state until cleared. They do not prove physical CH1 IRQ delivery.

Capture: [Tab5 diagnostic log](../../../maia-rtos-recovery/tab5-camera-irq-ownership-20261211/probe-boot-1.log)
and [runner report](../../../maia-rtos-recovery/tab5-camera-irq-ownership-20261211/report.json).
Register layout and writable fields follow the pinned Espressif source already
cited in [channel-local LCD/shared IRQ evidence](#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10),
including `dw_gdma_reg.h` and the shared-source ISR in `dw_gdma.c`; the test
reports observations, not a new board-routing claim.

Validation on macOS arm64, Apple Clang 21.0.0:

```sh
cmake --build build --target dw_dma_irq_test -j8
ctest --test-dir build -R '^dw_dma_irq_test$' --output-on-failure
cc -std=c11 -Wall -Wextra -Wpedantic -Werror \
  -fsanitize=address,undefined -DMAIA_PSRAM_TEST=1 \
  -Iinclude -Isoc/espressif/esp32p4 \
  tests/host/dw_dma_irq_test.c \
  soc/espressif/esp32p4/soc_dw_dma_irq.c \
  soc/espressif/esp32p4/soc_tab5_sdio_irq.c \
  -o /tmp/maia-dw-dma-irq-asan-20261211
/tmp/maia-dw-dma-irq-asan-20261211
cmake --build build -j8
ctest --test-dir build -j8 --output-on-failure
cmake --build /tmp/maia-p4-camera-irq-ownership-20261211 \
  --target maia_m0_image -j8
shasum -a 256 /tmp/maia-p4-camera-irq-ownership-20261211/maia_m0.bin
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py \
  --chip esp32p4 image_info \
  /tmp/maia-p4-camera-irq-ownership-20261211/maia_m0.bin
```

Results: focused CTest **1/1 PASS**; direct ASan/UBSan test **PASS**; complete
host suite **138/138 PASS** (3.33 s); GCC 14.2 P4 image build **PASS** with
the SHA-256 above; esptool 4.12.0 reported a valid checksum and validation
hash.

At the time of this 2026-12-11 attach/detach test, still open were a bounded,
real CH1 pending-event/CLIC-delivery test; external producer quiescence;
concurrent-channel behavior; camera/display coexistence; and actual frame
capture. The subsequent bounded event test is recorded below. Do not mark
camera capture implemented based on the attach/detach smoke.

## Bounded physical CH2 DMA completion IRQ (runner artifact 20261212-06)

**HARDWARE-TESTED, diagnostic-only.** On the Tab5 with the native LCD/touch
path active, the opt-in probe copied 256 bytes between two SRAM buffers using
DW-GDMA hardware channel CH2 (native Maia channel 1), then received the
completion callback on shared CLIC route `0x12`. The captured callback reported
`callback_intstatus=0x00000002` and `callback_irq_status=0x00000002`, matching
`DMA_TFR_DONE` bit 1; `callbacks=1`, `bytes=0x100`, and the fixture verified the
copy. `intstatus_after_callback=0` is expected after the callback masks its
signal. The signal used for the test was `0x07C08006`.

The probe accepted only the observed reset configuration (`CH2_CTL0=0x1200`,
`CH2_CFG1=0x0004001B`; nonzero-word mask `0x120`) and restored the saved
configuration and interrupt state. Its owner is quarantined until reset after
the transfer, rather than released based on an unqualified post-effect
teardown. This verifies one bounded SRAM M2M completion and callback while the
LCD channel was active; it does not verify camera handshake routing, CSI/ISP,
sensor streaming, PSRAM/frame buffers, sustained two-channel operation,
external-producer quiescence, or camera/display coexistence during capture.
No CSI/ISP or sensor register was written and no frame was captured.

Runner result: `probe_pass=true`, `fatal=false`, `restore_verified=true`.
Original application restoration was verified; its SHA-256 remained
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Capture: [probe log](../../../maia-rtos-recovery/tab5-camera-irq-event-20261212-06/probe-boot-1.log)
and [runner report](../../../maia-rtos-recovery/tab5-camera-irq-event-20261212-06/report.json).

Register facts are grounded in the pinned Espressif ESP-IDF source revision
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`: [CH2 CTL0 fields and defaults](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L2432-L2477),
[CH2 CFG1 fields and defaults](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L2629-L2685),
[DMA transfer-done status bit](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3222-L3228),
[signal-enable bit](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3442-L3448),
and [clear-status bit](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h#L3664-L3670).
The ESP32-P4 TRM, revision 0.4 pre-release, §5.8, pp. 344–347, is the
primary register-map reference; the pinned source supplies the exact field
definitions used by the fixture.

Automated validation on macOS arm64:

```sh
cmake --build build --target vdma_transfer_fixture_test -j8
ctest --test-dir build -R '^vdma_transfer_fixture_test$' --output-on-failure
ctest --test-dir build -j8 --output-on-failure
cmake --build /tmp/maia-p4-camera-irq-ownership-20261211 \
  --target maia_m0_image -j8
git diff --check
```

Results: focused fixture test **PASS**; complete host suite **138/138 PASS**;
P4 image build and structural gate **PASS**, image SHA-256
`73d1747697256e7ced1655f59300ff6f3a901deea8eefc5cbe47596536ee53b1`,
size 1,268,656 bytes; `git diff --check` **PASS**. The device result is a
bounded diagnostic proof only, not implementation or qualification of camera
frame capture. External-producer availability, production interrupt ownership,
cross-core contention, camera handshake, CSI/ISP setup, buffer/cache ownership,
and post-effect teardown remain open.

## Pinned CSI/ISP source geometry review — 2026-12-12

**SOURCE AUDIT ONLY; no native CSI/ISP test or register write.** The exact
primary reference used was the ESP32-P4 chip revision 1.3 Technical Reference
Manual, pre-release v0.4:

- [§34.5.3–.5, p.1569](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1569):
  ISP tail outputs Image Interface 64 data to CSI Bridge; the bridge uses VDMA
  to transfer data to system memory.
- [§34.7.2–.3, p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573):
  CSI-Bridge HADR width is measured in 64-bit data units; the documented
  handshake IDs are CSI source 1 and ISP destination 2 for the corresponding
  VDMA paths.
- [Register 34.133, p.1652](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1652):
  `CSI_BRIG_HADR_NUM` is described as the amount of 64-bit data in an image
  frame's width.

Pinned software evidence:

- ESP-IDF [`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0):
  [`mipi_csi_brg_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_brg_ll.h#L58-L67)
  documents a horizontal pixel count and directly assigns it to `hadr_num`;
  [`mipi_csi_hal.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L67-L74)
  passes `frame_height` to that setter. The pinned CSI controller
  ([dimension mapping](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L173-L179))
  sets `frame_height=config->h_res` and `frame_width=config->v_res`, so the
  direct HADR input is the horizontal resolution in the caller's
  configuration; no conversion is visible in this path.
- The pinned [`dw_gdma_ll.h` enum](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h#L79-L85)
  maps DSI/CSI/ISP to handshake IDs 0/1/2, but
  [`esp_cam_ctlr_csi.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L182-L205)
  requests the CSI peripheral role and calls the generic allocator.
  [`dw_gdma.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c#L171-L197)
  allocates the first free software channel slot. A peripheral handshake ID
  is therefore distinct from the native zero-based channel allocation policy.
- In the pinned `esp-video-components`
  [`4cf66fe7aa60df51e6d858047651d089e44e6a2e`](https://github.com/espressif/esp-video-components/tree/4cf66fe7aa60df51e6d858047651d089e44e6a2e),
  [`esp_video_csi_device.c`](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c#L56-L64)
  maps RAW8 input to 8 bpp; the ISP path defaults to RGB565/16 bpp and derives
  buffer capacity from output BPP
  ([lines 243–271](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c#L243-L271)).
  The pinned CSI controller computes GDMA `size` from input BPP
  ([lines 182–205](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L182-L205))
  and configures 64-bit transfer widths
  ([lines 310–324](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L310-L324)),
  while checking capacity and reporting `received_size` from output BPP
  ([lines 131–156](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L131-L156),
  [327–361](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L327-L361)).

For the 1280x720 RAW8-to-RGB565 reference profile, those expressions produce a
GDMA `size` value of 115,200 and an output buffer capacity of 1,843,200 bytes.
This is a source-level difference only: it does not prove actual transferred
bytes, frame layout/stride, or a software or hardware defect. The following
subsection quantifies a TRM-derived design candidate; hardware behavior and
the reason for the pinned-source differences remain unverified. See
[UQ-007](OPEN_QUESTIONS.md) and [UQ-016](OPEN_QUESTIONS.md).
No CSI/ISP/sensor writes, DMA transfer, frame capture or firmware changes were
performed for this audit. Hardware validation: **NOT RUN**.

### TRM-derived one-frame geometry candidate

The ESP32-P4 rev.1.3 pre-release v0.4 TRM defines CSI-Bridge HADR in 64-bit
data units (§34.7.2, p.1573; register 34.133, p.1652) and defines
`DMAC_CHn_BLOCK_TS` in source-width transfer items, encoded as item count minus
one (§5.8, p.353). The documented ISP-tail-to-CSI-Bridge path uses Image
Interface 64 (§34.5.3–.5, p.1569). These are the primary hardware references:
[TRM p.1569](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1569),
[TRM p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573),
[TRM p.353](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=353),
[TRM p.1652](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1652).

For a tightly packed 1280x720 RGB565 frame, the resulting source-derived
candidate is 320 64-bit HADR units per row, nominal 2,560-byte rows, 230,400
64-bit GDMA items, `BLOCK_TS=230,399`, and 1,843,200 output bytes. The pinned
ESP-IDF commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` maps RAW8/RGB565 to
8/16 bpp, computes GDMA `size=115,200` from input BPP, and sets 64-bit transfer
widths; the LL stores `size-1` in `BLOCK_TS`. That is 921,600 bytes of
configured transfer items versus the 1,843,200-byte output capacity reported
by the source. This discrepancy is static source evidence only: neither the
actual write extent nor a defect is established.

**Classification:** DESIGN/source-derived candidate only. No firmware or
register changes, no DMA, no frame capture. Actual HADR interpretation,
output stride, cache handoff, bytes written and bounded live teardown remain
unverified. Hardware validation: **NOT RUN**.

## Pinned CSI/ISP lifecycle source comparison — 2026-12-12

**DESIGN / source audit only.** No CSI/ISP or sensor writes, DMA transfer,
capture, or hardware test was performed.

The primary hardware source is the [ESP32-P4 rev.1.3 pre-release v0.4 TRM].
Its reset-register description states that `RST_EN_CSI_BRG=1` resets the CSI
Bridge and ISP and `0` releases them ([p.700](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=700)).
The ISP procedure says to pulse the field `1` then `0`
([§34.7.1, p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573)),
but the MIPI start procedure says to set it to `1` “to release” the Bridge and
reset the ISP ([§38.7.1.1, p.1974](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1974)).
The release wording and field polarity do not agree; no native reset value or
sequence is inferred here.

The TRM stop procedure requires related VDMA channels disabled and observed
disabled before ISP reset and CSI-host reset (§38.7.2, p.1974). The VDMA
disable operation is asynchronous and reports `CH_DISABLED` after already
issued AXI work and FIFO contents drain (§5.5.7, pp.337–338). A transfer-done
callback is not a substitute for this stopped-state observation.

The pinned software references are ESP-IDF commit
[`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0)
and `esp-video-components` commit
[`4cf66fe7aa60df51e6d858047651d089e44e6a2e`](https://github.com/espressif/esp-video-components/tree/4cf66fe7aa60df51e6d858047651d089e44e6a2e).
Their source path starts GDMA/Bridge, then configures and enables the ISP,
then starts the sensor. CSI input selection sets `MIPI_DATA_EN` before
`ISP_EN`; the stop path turns the sensor off, disables ISP, disables the
Bridge, requests GDMA disable, and deletes the controller. It does not wait
for `CH_DISABLED` or reset the CSI host. ISP processor deletion turns off the
module clock; the examined stop path does not explicitly clear `MIPI_DATA_EN`
or reset ISP before that clock-off.

Additional source differences remain unresolved: the TRM's CSI-specific VDMA
procedure specifies linked-list mode (§34.7.3, p.1573), its generic
single-block procedure describes contiguous mode (§5.7.4, p.343), and the
pinned CSI controller selects contiguous mode. The TRM's general ISP setup
lists `ISP_EN` before `MIPI_DATA_EN` (§34.7.5, p.1574), while the pinned ISP
helper sets the CSI input gate before calling ISP enable. These are source
comparisons, not proof that the reference fails on hardware.

The reference stop path is fail-fast: a sensor-stop or ISP-stop error returns
before later controller cleanup. Its start unwind ignores the return values
from stop/disable/delete cleanup calls. MaiaRTOS must use its own bounded
cleanup contract and keep ownership quarantined if any stage cannot be
confirmed.

Sources: [TRM reset field](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=700),
[TRM ISP procedure](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573),
[TRM MIPI procedures](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1974),
[TRM VDMA disable semantics](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=337),
[pinned CSI controller](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L421-L495),
[pinned CSI HAL initialization](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L25-L75),
[pinned CSI video start/stop](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c#L298-L367),
[pinned ISP start/stop](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_isp_device.c#L1499-L1644),
[pinned ISP module claim/reset/clock-off](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_isp/src/isp_core.c#L38-L71),
[pinned GDMA channel disable/delete](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c#L200-L220),
[pinned ISP LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/isp_ll.h#L283-L312),
and [pinned reset helper](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L44-L52).

**Hardware validation: NOT RUN.** The previous CH2 event was an SRAM M2M
diagnostic, not CSI traffic or proof of `CH_DISABLED`. No register sequence,
live teardown, or camera frame is qualified.

[ESP32-P4 rev.1.3 pre-release v0.4 TRM]: https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf

## Current ESP32-P4 TRM v1.0 camera-procedure reconciliation — 2026-12-12

**DESIGN / source reconciliation only.** The current official PDF identifies
itself as ESP32-P4 TRM Version 1.0. Its release-status pages mark chapters 7
(VDMA), 39 (ISP) and 43 (MIPI CSI) as published (pp.3–4). This supersedes the
v0.4 reset-wording conclusion above; it does not supersede hardware-test
limitations or the pinned software revisions.

The v1.0 reset-field description says `RST_EN_CSI_BRG=1` is reset and `0` is
release (p.1162); §39.7.1 specifies a `1` then `0` pulse (p.2154), and §39.7.5
refers the integrated capture flow to that procedure (p.2156). §43.7.1.1 now
also says `1` resets the CSI Bridge and ISP (p.2607), correcting v0.4's
“release” wording. However, that separate MIPI procedure does not state where
the field is released in the combined sequence. Keep the exact combined
placement unresolved; do not write the reset register.

For CSI, v1.0 §39.7.3 explicitly selects linked-list mode and directs software
to establish the list (p.2155). The generic contiguous single-block mode is
described separately in §§7.5.4.1 and 7.7.4 (pp.783, 795). The MaiaRTOS design
choice is therefore a one-entry CSI LLI with `SHADOWREG_OR_LLI_LAST=1`
(§§7.5.5, 7.7.3; pp.786–787, 794–795). If `CHn_SSTAT` and `CHn_DSTAT`
write-back are not enabled, the LLI must not reside in PSRAM (§7.5.5, p.787);
the internal-memory location remains a design candidate whose DMA access must
be verified. This selects the TRM-specific CSI procedure; it neither
invalidates the pinned contiguous driver nor proves hardware operation.

The final LLI block's transfer-done indications are distinct from `CH_DISABLED`
after a channel-disable request (§7.5.5, p.787; §7.5.7, pp.789–790). Stop
must wait for `CH_DISABLED` before ISP/host reset. The host procedure also
requires data-lane and clock `STOPSTATE` before capture (§43.7.1.2, p.2607).
The ISP procedure retains `ISP_EN` before `ISP_MIPI_DATA_EN` (§39.7.5, p.2156),
while the pinned helper sets the CSI input gate first. The pinned controller
still uses contiguous mode and does not show the explicit `STOPSTATE` wait or
the TRM's full live-stop sequence.

The v1.0 geometry statements preserve the prior candidate: HADR width is in
64-bit units (§39.7.2, p.2155), and `BLOCK_TS` counts source-width transfers
with programmed value plus one (register 7.10, p.805). This confirms only the
source arithmetic; actual stride, bytes written, cache handoff and frame
contents remain unverified.

Sources: [official ESP32-P4 TRM Version 1.0 and chapter release status, pp.3–4](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3),
[reset field](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=1162),
[ISP reset and CSI LLI configuration](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2155),
[integrated capture order and geometry](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2156),
[host start/stop](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607),
[VDMA LLI and status write-back](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=786),
[VDMA disable semantics](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=789),
[VDMA linked-list programming procedure](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=794),
and [pinned CSI controller transfer mode](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L182-L205).

**Hardware validation: NOT RUN.** No camera register writes, sensor stream,
VDMA CSI transaction or frame capture was performed.

## Official ESP32-P4 errata cross-check for CSI/ISP reset — 2026-12-12

**DOCUMENT REVIEW ONLY; no hardware test or register write.** The current
official ESP32-P4 Series SoC Errata is v1.6, dated 2026-12-11 in its revision
history (Table 5). Its current summary (Tables 3–4) lists no CSI/ISP reset
erratum or correction to the official ESP32-P4 TRM v1.0 sequence. This does
not resolve the ordering conflict: TRM v1.0 §39.7.1 and §39.7.5 (pp.2154–2156)
specify/reference a `1`→`0` reset pulse, while §43.7.1.1 (p.2607) later
specifies setting the same field to `1` without stating its release in that
procedure. UQ-016 remains open; no order is inferred and no CSI/ISP reset was
written.

Sources: [ESP32-P4 TRM v1.0, §39.7.1 and §39.7.5, pp.2154–2156](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154),
[TRM v1.0, §43.7.1.1–§43.7.1.2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607),
[ESP32-P4 Series SoC Errata v1.6, Tables 3–4](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/02-errata-summary/index.html),
and [errata revision history v1.6, Table 5](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/revision-history/index.html).

## Native parked CSI access with LCD refresh — 2026-12-12

**HARDWARE-TESTED: register access only, not camera capture.** No Espressif
clarification was requested. The native port follows the pinned reference
sequence and verifies each step. At ESP-IDF `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`,
[`s_csi_claim_controller`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L55-L79)
enables the host bus clock and pulses its reset; the first
[`mipi_csi_brg_claim`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L31-L60)
enables the bridge bus clock, pulses its reset and enables the bridge's internal
clock. The [CSI constructor](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L105-L129)
then selects and enables the D-PHY configuration clock. The
[ISP claim](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_isp/src/isp_core.c#L34-L57)
has its own later clock/reset sequence. This is implementation evidence, not
an amendment to the integrated TRM procedure.

The MaiaRTOS preflight already established asserted host/bridge/ISP resets,
disabled CSI clocks, `PLL_F20M` mux selection and idle DW-GDMA CH2. The port
releases the host and bridge resets in reference order without reasserting
them. It reuses the LCD's nominal 20 MHz reference after checking its gate and
divider, without reprogramming it or releasing the ISP reset. Verified reads
require the host controller reset and D-PHY shutdown/reset to stay asserted
and bridge reception to stay off. Primary register references:
[ESP32-P4 TRM v1.0 §39.7.1, p.2154](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154),
[§43.7.1, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607),
[ESP-IDF f5c3654 CSI LL clock/reset functions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137),
[ESP32-P4 peripheral addresses](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/ld/esp32p4.peripherals.ld#L96-L99),
and [CSI bridge HOST_CTRL register](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L368-L378).

Initial CSI readback succeeded but the LCD stopped. A controlled run proved
the LCD had reached 133 frames before the CSI operation and stayed at 133 with
two LCD service errors afterward. The PSRAM window's guard compared all of
`HP_RST_EN0`, even though the display's own guard already ignored camera
fields. The window guard now excludes only CSI host/bridge and ISP reset bits
[29:27]; Dual MSPI AXI/APB reset bits [23,25] and other fields remain checked.
Sources: [TRM v1.0 HP_RST_EN0 fields, p.1162](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=1162)
and [ESP-IDF f5c3654 HP_RST_EN0 field definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h#L3226-L3274).

**Corrected Tab5 result:** both reset boots returned `claim=0 access=0
finish=0 preflight=0 stage=5 host_version=0x3135302A`. LCD frames advanced
133→460 in each boot with zero service errors/timeouts and ST7121 touch
service initialized. The runner found both `MAIA_CAMERA_CSI_ACCESS_PASS`
markers, no fatal, and `restore_verified=true` for the backed-up app. Logs:
`../maia-rtos-recovery/tab5-camera-csi-access-coexist-20261212/` (image SHA-256
`bda65ea989c383ec9af0b19705198758fab835adcf4f76415bf99e75a48f644c`). Failure
logs: `../maia-rtos-recovery/tab5-camera-csi-access-lcd-fault-20261212/`.
This proves electronic scanout progress, not visual/touch interaction, cold
power-on, D-PHY readiness, ISP operation, CSI DMA, or capture. Those tests are
**NOT RUN** for this port. See the [diagnostic and reproduction](../audits/native-camera-csi-isp-boundary.md#native-parked-csi-access--2026-12-12).

## Native parked D-PHY test-port write/readback — 2026-12-12

**HARDWARE-TESTED, parked test-port access only.** The ESP32-P4 TRM v1.0
§43.5.2 Table 43.5-2 (PDF p.2595) maps 550–599 Mbps to `hsfreqrange=0x17`.
Pinned ESP-IDF v5.4.2 commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` maps the same interval to `0x07`
and writes `0x0E` for test code `0x44`; the TRM §43.5.3.1–§43.5.3.2 defines
the test-port sequence and DOUT readback. The native diagnostic follows the
pinned implementation, reads back `dphy_test_dout=0x0E`, and keeps D-PHY
shutdown/reset asserted and CSI reception disabled. This validates the
test-port readback only; it does not determine which frequency encoding is
electrically correct or prove the lane rate.

The focused host build and CTest selection passed **6/6**:

```sh
cmake --build build --target esp32p4_mipi_owner_runtime_test \
  esp32p4_mipi_owner_model_test -j8
ctest --test-dir build \
  -R '^(esp32p4_mipi_owner_(runtime|model|csi_access|csi_fault)_test|dsi_lcd_async_test|psram_window_test)$' \
  --output-on-failure
```

The P4 `maia_m0_image` target passed its structural image gate with standalone
ESP RISC-V GCC 14.2.0 and esptool 4.12.0. Image SHA-256:
`760ceefc97f3152b1384b533f0e56e74209ad99aebc27e1d79f7e111ea9dc851`.
The protected runner executed two Tab5 reset boots. Both reported
`claim=0 access=0 finish=0 preflight=0 stage=9`,
`host_version=0x3135302A`, `dphy_test_dout=0x0000000E`, LCD frames
133→460, zero LCD errors/timeouts, and
`MAIA_CAMERA_CSI_DPHY_CONFIG_PASS`; neither report had a fatal marker.
`probe_pass=true` and `restore_verified=true`; the original app was restored
with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

Reproduction (macOS arm64, exclusive serial access, connected Tab5, recoverable
original app):

```sh
cmake -S . -B /tmp/maia-p4-csi-dphy-config-20261212 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-p4-csi-dphy-config-20261212 \
  --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 \
  --image /tmp/maia-p4-csi-dphy-config-20261212/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-camera-csi-dphy-config-20261212-01 \
  --boots 2 --capture-seconds 30 --observe-seconds 3 \
  --marker MAIA_CAMERA_CSI_DPHY_CONFIG_PASS
```

Captured logs and `report.json`:
[`tab5-camera-csi-dphy-config-20261212-01`](../../../maia-rtos-recovery/tab5-camera-csi-dphy-config-20261212-01/).
At this test checkpoint UQ-028 was still open; the later
[reference-capture correlation](#csi-d-phy-frequency-selection-correlated-with-reference-capture-2026-12-12)
closes it only for the tested profile's selector choice. No native PHY release,
sensor stream, CSI reception, DMA, frame capture, photo, or video was attempted.
Sources: [ESP32-P4 TRM v1.0 §43.5.2, Table 43.5-2, p.2595](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2595),
[pinned ESP-IDF frequency table](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/mipi_csi_periph.c#L27-L31),
and [pinned HAL test-port write](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L31-L60).

## CSI D-PHY frequency selection correlated with reference capture — 2026-12-12

**SOURCE-TO-REFERENCE-CAPTURE CORRELATION; no new hardware run.** The
[preserved reference capture](#tab5-reference-capture-without-gpio36-output-2026-12-10)
on this Tab5 opened the camera and successfully dequeued 30 and 120 frames.
The preserved firmware profile selects 1280x720 RAW8 at 30 fps and
576,000,000 Hz on one lane. The CSI device path converts `mipi_clk` to Mbps
and passes that rate to the CSI HAL. The pinned ESP-IDF v5.4.2 source table
maps 576 Mbps to `0x07`; the HAL writes `0x07 << 1` (`0x0E`) to D-PHY test
register `0x44`.

The preserved boot reports `ESP-IDF v5.4.2-dirty`, and its build metadata
points to `/Users/roberto/esp-idf`. That checkout is currently at the exact
v5.4.2 commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`; the relevant
frequency-table and HAL files are unmodified. This is source-to-capture
correlation, not byte-for-byte proof of the reference ELF's source or an
electrical measurement.

**Disposition:** the reference result supports selecting `0x07` for this
576 Mbps profile on this Tab5. The TRM v1.0 §43.5.2 Table 43.5-2 still
specifies `0x17` for 550–599 Mbps; this remains a documented source
discrepancy, not evidence that the TRM is incorrect. UQ-028 is closed only
for this profile's selector choice. No native PHY release/readiness, CSI
reception, DMA, pixel validity, photo/video capture, or integrated reset/stop
behavior is established; UQ-016 remains open.

Primary references: [ESP32-P4 TRM v1.0 §43.5.2, Table 43.5-2, p.2595](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2595);
[pinned frequency table, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/mipi_csi_periph.c#L27-L31);
[pinned D-PHY setup, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L25-L53);
[sensor profile at the preserved baseline](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_cam_sensor/sensors/sc202cs/sc202cs.c#L924-L936);
[rate propagation](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_video/src/device/esp_video_csi_device.c#L238-L245);
[preserved preview logs](../../../maia-rtos-recovery/tab5-camera-xclk-reference-20261210/).

## Native D-PHY setup host-read stall — 2026-12-14

**HARDWARE-TESTED failure localization only; D-PHY readiness was not reached.**
The diagnostic task now has a 2 KiB stack; in the opt-in high-SRAM diagnostic
build, its stack is reserved from the low-SRAM heap pool. This followed an
earlier 1 KiB run that ended with the stack guard fault during sensor standby.
With the larger stack, the sensor standby routine returned successfully and
the probe advanced through the camera parked-state checks, host clock/reset
setup, and D-PHY configuration clock setup.

The last captured marker is
`setup_step_begin stage=0x00000005`, with no corresponding step-return marker
in the 30-second capture. Stage `0x5` is `CAMERA_CSI_PHY_CLOCK`; that one-step
branch reads the CSI host version at `OWNER_CSI_HOST` (`0x5009F000`). The
capture therefore localizes the non-return to that read or its immediate
execution path; it does not establish why the access stalls. There was no
`MAIA_STACK_FAULT` or `MAIA_NATIVE_FATAL`. The probe did not reach the D-PHY
test port or STOPSTATE wait. CSI bridge and ISP resets remained asserted; CSI
reception and camera DMA remained inactive.

The protected runner reported `marker=false`, `fatal=false`, and
`restore_verified=true`. The preserved application backup SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Artifacts: [probe boot, report, and restore log](../../../maia-rtos-recovery/tab5-camera-dphy-ready-20261214-07/).
The image SHA-256 was `e5e950dfd2db396a4b395dbf93367673767234c2bc26cf36bbf3e55be1669755`.

Host validation: focused MIPI CTest **10/10 PASS** with
`cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test`
and
`ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`.
The P4 `maia_m0_image` structural gate **PASS** using standalone Espressif
GCC 14.2.0 and esptool 4.12.0. These results validate the staged software and
image structure only, not host-register accessibility or PHY operation.

Reproduction from the repository root (connected Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up/restores the application region):

```sh
cmake --build /tmp/maia-camera-dphy-ready --target maia_m0_image -j4
PYTHONDONTWRITEBYTECODE=1 \
  /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-dphy-ready/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-dphy-ready-20261214-07 \
  --port /dev/cu.usbmodem1301 --capture-seconds 30 \
  --marker MAIA_CAMERA_DPHY_READY_PASS --boots 1
```

Primary references: [ESP32-P4 TRM v1.0 §39.7.1, p.2154](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154);
[TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned ESP-IDF v5.4.2 CSI clock/reset helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
[pinned bridge-claim clock/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43);
[pinned CSI host address map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/ld/esp32p4.peripherals.ld#L96-L99).
See [UQ-029](OPEN_QUESTIONS.md) and the [D-PHY setup audit](../audits/native-camera-csi-isp-boundary.md#native-d-phy-setup-localization--2026-12-14).

## Native D-PHY system-register readbacks — 2026-12-14

**HARDWARE-TESTED failure localization only; D-PHY readiness was not reached.**
Added a bounded readback step for the system host clock, combined camera reset,
and D-PHY configuration clock before retrying the host-version register read.
The sensor returned from standby. The captured values were
`sys_clock=0x0C0D5A78`, `sys_reset=0x30000040`, and
`phy_clock=0x000002B3`; the expected host-clock and D-PHY-clock bits were set,
host reset was released, and bridge/ISP reset remained asserted. The next
`setup_step_begin stage=0x00000008` (host-version access) emitted no return
marker during the capture. A C6 SDIO log interleaved with the printed
`phy_clock` value, but the fragments reconstruct the full value shown above.
No STOPSTATE, test-port access, CSI reception, ISP operation, DMA, or capture
was reached. The runner reported no marker or fatal and verified restoration
of the original app.

The source sequence discrepancy remains: TRM v1.0 §43.7.1.1 asserts bridge
reset before host initialization, while pinned ESP-IDF v5.4.2 claims the host,
claims the bridge (clock enable, reset pulse, internal clock enable), enables
the D-PHY config clock, then calls `mipi_csi_hal_init` for host setup. The
next bounded test should follow the pinned bridge-claim ordering while
retaining ISP reset and keeping CSI reception/DMA inactive; this will compare
the sequence, not prove D-PHY readiness.

The protected runner reported `restore_verified=true`; the original app
backup SHA-256 remained
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Artifacts: [probe boot, report, and restore log](../../../maia-rtos-recovery/tab5-camera-dphy-ready-20261214-08/).
The image SHA-256 was
`efaf9dae3879c77cc592239038d1b90d393571247e4d7bf452707096941e4689`.

Host validation: focused MIPI CTest **11/11 PASS** with
`cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test`
and
`ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`.
The P4 `maia_m0_image` structural gate **PASS** using standalone Espressif
GCC 14.2.0 and esptool 4.12.0. These validations do not prove physical host
register accessibility or D-PHY readiness.

Reproduction from the repository root (connected Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up/restores the application region):

```sh
cmake --build /tmp/maia-camera-dphy-ready --target maia_m0_image -j4
PYTHONDONTWRITEBYTECODE=1 \
  /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-dphy-ready/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-dphy-ready-20261214-08 \
  --port /dev/cu.usbmodem1301 --capture-seconds 30 \
  --marker MAIA_CAMERA_DPHY_READY_PASS --boots 1
```

Primary references: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned CSI controller creation order, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L105-L129);
[pinned bridge claim, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L31-L45).

## Native D-PHY STOPSTATE from source sequence — 2026-12-14

**HARDWARE-TESTED: D-PHY readiness only; no camera frame was captured.**
The protected one-boot Tab5 probe followed the pinned ESP-IDF v5.4.2 bridge
claim sequence. Sensor standby returned successfully; CSI host version was
`0x3135302A`; the system readbacks were `sys_clock=0x0C0D5E78`,
`sys_reset=0x20000040`, and `phy_clock=0x000002B3`. In the reset register,
host and bridge resets were released while ISP reset remained asserted. The
bridge internal clock was enabled, but CSI bridge data enable remained off.
The HS-frequency test-port readback check passed. D-PHY STOPSTATE was
`0x00010001`, observed after one poll and 7 µs in this single run. This timing
is an observation, not a worst-case bound. No frame, camera DMA transfer, ISP
operation, photo, or video was demonstrated.

The final probe line reported `claim=0 effect=0 access=0 finish=0`,
`sensor=0`, `sensor_bus_error=0`, `host_version=0x3135302A`,
`stopstate=0x00010001`, `elapsed_us=7`, `polls=1`; LCD counters advanced
32→69 with zero errors/timeouts. The success marker was present; no fatal
marker was observed. The C6 SDIO task interleaved several setup-step log
lines, but the final summary line was intact.

The protected runner reported `restore_verified=true`; original application
SHA-256:
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Artifacts: [probe boot, report, and restore log](../../../maia-rtos-recovery/tab5-camera-dphy-ready-20261214-09/).
Probe image SHA-256:
`bfe74e3e5ba072ff7cb5ebf5eae66949d0e6a4e40afad1422a374c6c67c097ab`.

Host validation: focused MIPI CTests **11/11 PASS**, including staged
bridge-order, reset-state, and readback-fault coverage. P4 `maia_m0_image`
structural gate **PASS** using standalone GCC 14.2.0 and esptool 4.12.0.
The target result demonstrates this tested profile reaches STOPSTATE with the
pinned sequence; it does not resolve the TRM/driver ordering difference or
prove CSI frame reception, ISP, DMA, photo, or video. UQ-029 and UQ-016 remain
open.

Reproduction from the repository root (connected Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up/restores the application region):

```sh
cmake --build /tmp/maia-camera-dphy-ready --target maia_m0_image -j4
PYTHONDONTWRITEBYTECODE=1 \
  /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-dphy-ready/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-dphy-ready-20261214-09 \
  --port /dev/cu.usbmodem1301 --capture-seconds 30 \
  --marker MAIA_CAMERA_DPHY_READY_PASS --boots 1
```

Primary references: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned CSI controller creation order, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L105-L129);
[pinned host/PHY initialization, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L25-L60);
[pinned bridge claim, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L31-L45).

## CSI bridge module-clock-only host-access probe — 2026-12-13

**HARDWARE-TESTED failure localization only; no D-PHY readiness or capture.**
The protected one-boot Tab5 probe returned from sensor standby, enabled the
CSI host and bridge module clocks plus the D-PHY configuration clock, and
kept the CSI bridge and ISP resets asserted. It did not enable the bridge's
internal clock or bridge data path, and did not enable host CSI reception,
ISP, or camera DMA. Because bridge reset remained asserted, the probe did not
independently read back the internal-clock enable state.
Readbacks immediately before host access were
`sys_clock=0x0C0D5E78`, `sys_reset=0x30000040`, and
`phy_clock=0x000002B3`. The next operation, host-version access at
`0x5009F000` (`stage=0x00000028`), did not return during the 30-second
capture. No host-version value or success marker was produced.

The runner reported `marker=false`, `fatal=false`, `probe_pass=false`, and
`restore_verified=true`; it returned exit code 1 because the probe marker was
absent, not because restoration failed. The backed-up application was
restored and verified with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The probe image SHA-256 was
`053a6bbf292ccc66f262ccb93350e52af217c9a6dd65d4678cebfcb7870b9aa6`.
Logs and report:
[probe artifacts](../../../maia-rtos-recovery/tab5-camera-bridge-clock-probe-20261213-01/).

This result shows that enabling the bridge module clock, while bridge and ISP
reset remain asserted and without issuing an internal-clock enable write, did
not make the host-version read return in this profile. The internal-clock
register state was not independently verified. It does not establish why the
read stalls or prove that either reset release or the internal bridge clock
is individually required. The documented STOPSTATE profile changed bridge
reset state and explicitly enabled the internal clock, so those differences
remain confounded. No post-probe LCD frame-counter result was reached.

Automated validation on macOS arm64:

```sh
cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test
ctest --preset maia-host \
  -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure
cmake --build /tmp/maia-camera-bridge-clock-probe \
  --target maia_m0_image -j8
git diff --check
```

Results: focused MIPI CTests **13/13 PASS**; P4 `maia_m0_image` structural
gate **PASS** using standalone Espressif GCC 14.2.0 and esptool 4.12.0;
`git diff --check` **PASS**. These validate the staged probe and image
structure, not physical host-register accessibility.

Reproduction from the repository root (connected Tab5 on
`/dev/cu.usbmodem1301`; the protected runner backs up and restores the
application region):

```sh
cmake -S . -B /tmp/maia-camera-bridge-clock-probe \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-camera-bridge-clock-probe \
  --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 \
  "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-bridge-clock-probe/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-bridge-clock-probe-20261213-01 \
  --port /dev/cu.usbmodem1301 --capture-seconds 30 \
  --marker MAIA_CAMERA_BRIDGE_CLOCK_ACCESS_PASS --boots 1
```

Primary references: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned bridge-claim clock/reset order, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43);
[pinned CSI clock/reset helpers, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137).

## CSI host access with clock lane disabled — 2026-12-14

**HARDWARE-TESTED limited to host access; no D-PHY readiness or capture.**
The protected probe followed the bridge reset pulse and release used by the
pinned ESP-IDF v5.4.2 claim, kept the bridge configuration clock on
and cleared `CSI_ENABLECLK` before reading the host version. The readback of
`HOST_CTRL=0x00000002` confirms `CSI_ENABLECLK=0` and
`CSI_CFG_CLK_EN=1`. The host read returned `0x3135302A`.

On Tab5, the sensor returned from standby (PID `0xEB52`); `sys_clock=0x0C0D5E78`,
`sys_reset=0x20000040` (host and bridge released, ISP in reset) and
`phy_clock=0x000002B3`. The final stage was `0x33`, `access=0`,
`finish=0`; the LCD advanced from 32 to 61 frames, with zero errors/timeouts.
`stopstate=0`, active lanes zero, CSI reception disabled, ISP in reset and
camera DMA inactive. Therefore, the lane clock was not needed for the
host read in this sequence; this does not demonstrate D-PHY ready, capture or
video, nor does it isolate the individual need for the reset pulse and the configuration
clock. The C6/SDIO log interleaved some step lines, but the
final probe summary line remained intact.

The protected runner found the marker, observed no fatal and verified the
restore of the original app (`restore_verified=true`; SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
Probe image SHA-256:
`c5307ea9591a48ed7b96c133a0fdda4f8a7f493ae8e265b9a0dd039bc326d535`.
Logs/report:
[probe artifacts](../../../maia-rtos-recovery/tab5-camera-bridge-clock-lane-off-probe-20261214-01/).

Automated validation on macOS arm64: focused MIPI CTests **15/15 PASS**;
P4 image `maia_m0_image` structural **PASS** with Espressif GCC 14.2.0 and
esptool 4.12.0; `git diff --check` **PASS**. These gates do not replace the
physical evidence above nor validate frame reception.

Reproduction from the repository root (Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up and restores the app region):

```sh
cmake -S . -B /tmp/maia-camera-bridge-clock-lane-off-probe \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-camera-bridge-clock-lane-off-probe \
  --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 \
  "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-bridge-clock-lane-off-probe/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-bridge-clock-lane-off-probe-20261214-01 \
  --port /dev/cu.usbmodem1301 --capture-seconds 30 \
  --marker MAIA_CAMERA_BRIDGE_CLOCK_LANE_OFF_PASS --boots 1
```

Primary sources: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[CSI clock/reset helpers in ESP-IDF v5.4.2 pinned at `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
[bridge claim order at the same revision](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## CSI host access with configuration-clock gate disabled — 2026-12-14

**HARDWARE-TESTED limited to host access; no D-PHY readiness or capture.**
The protected probe followed the bridge reset pulse/release and kept the lane
clock on. It cleared `CSI_CFG_CLK_EN` and verified `HOST_CTRL=0x00000001`
(`CSI_ENABLECLK=1`, `CSI_CFG_CLK_EN=0`) before reading the host version.
The host returned `0x3135302A`; final readbacks:
`sys_clock=0x0C0D5E78`, `sys_reset=0x20000040` (host/bridge released, ISP in
reset) and `phy_clock=0x000002B3`. The sensor returned from standby (PID `0xEB52`).
LCD advanced 32→61 frames, without errors/timeouts; `stopstate=0`, active lanes
zero, CSI RX off and camera DMA inactive.

Combined with the previous probe (`HOST_CTRL=0x2`, lane clock off and
configuration clock on), this result shows that each gate can be
individually turned off without preventing the host read in this profile. Both
gates turned off simultaneously were not tested in this run; the
later result is documented in
[CSI host access with both HOST_CTRL clock gates disabled](#csi-host-access-with-both-host_ctrl-clock-gates-disabled--2026-12-14).
The host/bridge module clocks, the D-PHY configuration clock and the
reset pulse/release remained present; the need for
these states is not isolated nor is the TRM/driver divergence resolved. No STOPSTATE,
frame, ISP operation, camera transfer, photo or video was demonstrated.

The first harness validation run read the host version, but marked
failure because the routine tried to call the STOPSTATE wait, which does not belong to
this access mode. The harness was fixed and the probe repeated; only the
corrected run below is the success result. The preliminary run
also restored and verified the original app. Its logs/report are in
[preliminary artifacts](../../../maia-rtos-recovery/tab5-camera-config-clock-off-probe-20261213-01/).

In the corrected run, the runner found the marker, observed no fatal and
verified the restore (`restore_verified=true`; original app SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
Image SHA-256:
`2f144cacac4b86711884f1dc97928f59dd4cdc5d2bf33d3a6dc257156be2e32b`.
Logs/report:
[corrected probe artifacts](../../../maia-rtos-recovery/tab5-camera-config-clock-off-probe-20261213-02/).
The C6/SDIO interleaved some step lines; the final summary line is
intact.

Automated validation on macOS arm64: focused MIPI CTests **17/17 PASS**;
P4 image `maia_m0_image` structural **PASS** with Espressif GCC 14.2.0 and
esptool 4.12.0; `git diff --check` **PASS**.

Reproduction from the repository root (Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up and restores the app region):

```sh
cmake -S . -B /tmp/maia-camera-bridge-config-clock-off-probe \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-camera-bridge-config-clock-off-probe \
  --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 \
  "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-bridge-config-clock-off-probe/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-config-clock-off-probe-20261213-02 \
  --port /dev/cu.usbmodem1301 --capture-seconds 30 \
  --marker MAIA_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_ACCESS_PASS --boots 1
```

Primary sources: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[`CSI_BRG_HOST_CTRL_REG` register, bits 0/1, ESP-IDF v5.4.2 at pinned commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L368-L385);
[lane clock helper at the same revision](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_brg_ll.h#L24-L36);
[bridge claim/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## CSI host access with both HOST_CTRL clock gates disabled — 2026-12-14

**HARDWARE-TESTED limited to host access; not ready for capture.**
The protected probe continued the validated sequence with `CSI_CFG_CLK_EN=0`:
after confirming `HOST_CTRL=0x00000001` and reading the host version, it cleared
`CSI_ENABLECLK`, confirmed `HOST_CTRL=0x00000000` and read the version again
`0x3135302A`. Final readbacks: `sys_clock=0x0C0D5E78`,
`sys_reset=0x20000040` (host/bridge released, ISP in reset) and
`phy_clock=0x000002B3`. The sensor returned to standby (PID `0xEB52`); LCD
advanced 32→60 frames without errors/timeouts; `stopstate=0`, active lanes zero.
The probe did not enable CSI RX, bridge data path, ISP or camera DMA.

In this profile and after the bridge reset pulse/release, host access
kept working with both `HOST_CTRL` bits cleared. This does not
isolate the need for the module clocks, the D-PHY configuration clock
or the reset sequence, nor does it resolve UQ-029. UQ-016 still blocks the
frame path; there was no capture, photo or video.

The runner found the marker, observed no fatal and verified the restore
of the original app (`restore_verified=true`; SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
The restored boot returned to the `msh>` prompt; some step lines were
interleaved with C6/SDIO logs, but the final probe summary remained intact.
Probe image SHA-256:
`2b2833dd12cf6940f32bf8a3bef1ba294a252dc37480c139879c9c7f90a7c0b4`.
Report, serial log and restored boot:
[probe artifacts](../../../maia-rtos-recovery/tab5-camera-host-both-gates-off-probe-20261213-01/).

Validation on macOS arm64: focused MIPI CTests **19/19 PASS**; P4 image
`maia_m0_image` structural **PASS** with Espressif GCC 14.2.0 and esptool 4.12.0;
`git diff --check` **PASS**.

Reproduction from the repository root (Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up and restores the app region):

```sh
cmake -S . -B /tmp/maia-camera-bridge-both-clocks-off-probe \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-camera-bridge-both-clocks-off-probe \
  --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 \
  "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-bridge-both-clocks-off-probe/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-host-both-gates-off-probe-20261213-01 \
  --port /dev/cu.usbmodem1301 --capture-seconds 45 \
  --marker MAIA_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_ACCESS_PASS --boots 1
```

Primary sources: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[`CSI_BRG_HOST_CTRL_REG` register, bits 0/1, ESP-IDF v5.4.2 at pinned commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L368-L385);
[bridge claim/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## CSI host access with bridge and D-PHY config clocks disabled — 2026-12-14

**HARDWARE-TESTED limited to reading the host version; not ready for
capture.** After the previous probe confirmed `HOST_CTRL=0x00000000` and version
`0x3135302A`, this probe turned off only the D-PHY configuration clock.
The readback was `phy_clock=0x000002A3` (configuration bit off; low
bits kept) and `HOST_CTRL` remained at zero. A new read returned
`0x3135302A`. `sys_clock=0x0C0D5E78` and
`sys_reset=0x20000040` (host/bridge released, ISP in reset) remained
unchanged. Sensor in standby (PID `0xEB52`); LCD advanced 32→68 frames without
errors/timeouts; STOPSTATE and active lanes zero. CSI RX, bridge data path,
ISP and camera DMA were not enabled.

In this profile, turning off the D-PHY configuration clock after the
reset sequence and with both HOST_CTRL gates off did not prevent reading the
host version. The host/bridge module clocks and the reset pulse/release
remained present; this does not establish D-PHY readiness nor resolve
UQ-029. UQ-016 remains the gate before any frame path. No
capture, photo or video.

The runner found the marker, observed no fatal and verified the restore
of the original app (`restore_verified=true`; SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`); the
restored boot returned to the `msh>` prompt. Some step lines were
interleaved with C6/SDIO logs, but the final summary remained intact. Probe
image SHA-256:
`e7e4f49f8c744d0480d1962e5403cc83425b61cb5ea62c274985fab71c7c17a5`.
Report and captures:
[probe artifacts](../../../maia-rtos-recovery/tab5-camera-bridge-dphy-config-off-probe-20261213-01/).

Validation on macOS arm64: focused MIPI CTests **21/21 PASS**; P4 image
`maia_m0_image` structural **PASS** with Espressif GCC 14.2.0 and esptool 4.12.0;
`git diff --check` **PASS**. The build also emitted warnings in unchanged
shell, assembler, generated parser, Helix and HTTPS sources.

Reproduction from the repository root (Tab5 on
`/dev/cu.usbmodem1301`; the runner backs up and restores the app region):

```sh
cmake -S . -B /tmp/maia-camera-bridge-dphy-config-off-probe \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-camera-bridge-dphy-config-off-probe \
  --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 \
  "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-camera-bridge-dphy-config-off-probe/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/tab5-camera-bridge-dphy-config-off-probe-20261213-01 \
  --port /dev/cu.usbmodem1301 --capture-seconds 45 \
  --marker MAIA_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_ACCESS_PASS --boots 1
```

Primary sources: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[CSI configuration clock in the ESP-IDF v5.4.2 helper pinned at `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
[bridge claim/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## RAW8 CSI DMA start and stop without frame — 2026-12-16

The opt-in native RAW8 diagnostic accepts the unchanged inherited ISP field
snapshot `0x02800000` (or zero) for its reservation and D-PHY setup only.
It still requires asserted ISP reset and stable readback; it does not select
or write the ISP clock. The reset-only path still requires zero. The bridge
setup uses the pre-existing CSI setup order rather than retrying reset-only.

On the Tab5 rev. v1.3, the protected run passed preflight, SC2356 standby
(PID `0xEB52`), one-lane STOPSTATE (`0x00010001`), and DW-GDMA CH2
configuration. After the stream/stop attempt, `dma_status=0x40000000`
confirmed `CH_DISABLED` but not `DMA_TFR_DONE`. The diagnostic reached
stage `0x0E` after register restoration and cache sync; it validated **zero
frame bytes**. The reported CRC/range are not camera frame evidence.
LCD refresh advanced `0x20` to `0xA0` with no reported errors/timeouts.
The runner reported `probe_pass=false`, `fatal=false`, `restore_verified=true`.
The original app's verified SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`; the
restored desktop boot reported wallpaper applied. No visual acceptance.

The preserved reference at `bf044d3` calls the CSI start, then
[`esp_video_isp_start_by_csi`, then sensor stream-on](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_video/src/device/esp_video_csi_device.c#L323-L335).
Its [`bypass_isp` branch still creates/configures the processor](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_video/src/device/esp_video_isp_device.c#L1568-L1606).
This does not isolate the cause of the RAW8 timeout. It identifies a
specific difference to remove by porting the proven RGB565 path rather than
assuming that a reset-held ISP reproduces vendor bypass. UQ-030 remains
open but is not a prerequisite for following the reference sequence.

Primary register/stop references: ESP32-P4 TRM
[v1.0 §7.5.7, pp.789–790](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=789),
[§43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607),
and [ESP-IDF v5.4.2 CH2 definitions at `f5c3654`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h).

On macOS arm64, focused owner, RAW8 frame plan and PSRAM host CTests passed
28/28. `maia_m0_image` passed the six-segment flash-XIP validation with
Espressif GCC 14.2.0/esptool 4.12.0. Image SHA-256:
`75672af1c9cda3a8228407d344392fe03d8c7d8e4178533c08613a86e1d29dc7`.
Reproduction (with the flash-XIP RAW8 diagnostic image and existing rollback runner):

```sh
PYTHONDONTWRITEBYTECODE=1 /Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 \
  --image /tmp/maia-p4-camera-raw8-ctl1-20261214/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-camera-raw8-frame-probe-20261216-01 \
  --capture-seconds 35 --marker MAIA_CAMERA_RAW8_FRAME_PASS --boots 1
```

[Runner report and serial logs](../../../maia-rtos-recovery/tab5-camera-raw8-frame-probe-20261216-01/).

## Protected RAW8 capture probe stopped at GDMA configuration — 2026-12-14

**NO FRAME CAPTURED.** Three protected one-boot attempts reached the camera
preflight and D-PHY STOPSTATE, but returned failure before enabling the camera
DMA channel. Each runner reported `probe_pass=false`, `fatal=false`, and
`restore_verified=true`; the preserved application hash was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

The third capture log isolated the failure to DW-GDMA CH2 `CTL1` at channel
offset `+0x1C`: requested `0x00108840`, read back `0x000F87C0`. The final
report showed `capture_stage=0x6`, `dma_status=0`, `bytes=0`, and no success
marker. Thus no channel enable, bridge enable, sensor stream-on, DMA transfer,
frame validation, or LCD publication occurred. The sensor standby readback
was PID `0xEB52`; the D-PHY reported one lane and STOPSTATE `0x00010001`.
These observations locate a rejected configuration value; they do not
qualify the camera transfer path.

The opt-in probe now requests `CTL1=0x000F87C0`, matching the value read back
in the failed attempt and the encoding used by the earlier
[hardware-tested native framebuffer transfer](#full-native-psram-framebuffer-transfer--2026-11-16).
The prior encoding came from the DSI descriptor; the camera path remains
unqualified. Pre-enable failures now attempt to restore the saved idle channel
and bridge configuration and publish the unchanged LCD edit lease; failed
restoration is reported as a distinct stage. This cleanup is compile-tested,
not hardware-tested. No hardware run was made with the changed value: UQ-016 and UQ-029 still
prohibit enabling CSI RX, ISP, or DMA. The VDMA stop acknowledgement is now
source-grounded at DESIGN level, but its native implementation/target behavior
and the integrated reset ordering remain unresolved.

Primary register references: [ESP32-P4 chip revision 1.3 TRM pre-release v0.4 §5.12, p.357](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=357);
[pinned ESP-IDF v5.4.2 `dw_gdma_reg.h`, revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h).

Artifacts: [attempt 1](../../../maia-rtos-recovery/tab5-camera-raw8-frame-probe-20261214-01/),
[attempt 2](../../../maia-rtos-recovery/tab5-camera-raw8-frame-probe-20261214-02/),
[attempt 3](../../../maia-rtos-recovery/tab5-camera-raw8-frame-probe-20261214-03/).
The third image SHA-256 was
`14a806249ea07c125327f468403f1f69909a26be8ad1a110932bd52fb49652f8`.

The corrected candidate was host-tested and built as a P4 flash-XIP image on
macOS arm64 with Espressif GCC 14.2.0 and esptool 4.12.0. Focused CTests
`camera_raw8_frame_plan_test` and `psram_window_test` passed **2/2**. The P4
image structural gate passed with six segments, entry `0x40000020`, and a
valid checksum/validation hash; image SHA-256:
`53962b60af7c8dc02b5698848d419b2a8324e4e426b8568a4e6eaae36a60ba92`.
The ELF had no undefined symbols and no matching FreeRTOS/ESP-IDF runtime
symbols. The corrected image was **not run on hardware**.

## TRM v1.0 CSI reset and VDMA stop/drain reconciliation — 2026-12-14

**DOCUMENT/SOURCE AUDIT ONLY; no hardware test or register write.** The
official ESP32-P4 TRM v1.0 distinguishes two points:

- The reset setup in §39.7.1 (p.2154) says to pulse
  `RST_EN_CSI_BRG` `1` then `0`; integrated capture §39.7.5 (p.2156) refers
  to that setup. The MIPI start procedure §43.7.1.1 (p.2607) later says to
  set the same field to `1` to reset CSI Bridge/ISP, but does not state its
  release in that procedure. Errata v1.6, current revision dated 2026-12-11,
  has no CSI/ISP reset correction in its summary. The combined reset placement
  therefore remains unresolved; no order is inferred.
- The stop procedure §43.7.2 (p.2607) requires related VDMA channels disabled
  and observed disabled before ISP reset and CSI-host reset. §7.5.7
  (pp.789–790) defines the acknowledgement: a non-suspended channel completes
  already-issued source AXI transfers, drains its channel FIFO to the
  destination, and raises `CH_DISABLED_INTSTAT`. The TRM notes that when
  `SRC_TR_WIDTH < DST_TR_WIDTH`, an incomplete final destination-width item can
  be discarded. A suspended channel must
  first report `CH_SUSPENDED_INTSTAT` before disable, and still requires the
  disabled acknowledgement. Transfer-done alone is not the stop acknowledgement.

For MaiaRTOS this yields a **DESIGN** contract, not an implemented or
hardware-qualified sequence: issue the channel disable request, poll with a
bounded deadline for `CH_DISABLED_INTSTAT` and disabled channel state, and
retain/quarantine buffer and channel ownership on timeout or partial cleanup.
Only after that acknowledgement may the documented ISP/CSI-host reset steps
be considered; the CSI-Bridge reset placement remains gated by UQ-029. The
pinned ESP-IDF v5.4.2 controller stop disables the bridge and requests GDMA
disable but returns without waiting for `CH_DISABLED`; it is not the MaiaRTOS
stop contract. The P4 GDMA register definitions expose suspend and disabled
status but no `FIFO_EMPTY` field. The pinned LL also states that suspending a
channel does not guarantee completion of its current transaction, so
`CH_SUSP`/`FIFO_EMPTY` is not a supported substitute for the TRM disable
acknowledgement.

UQ-016 remains open for implementation, measured bounded wait behavior,
runtime ownership and live hardware validation. UQ-029 remains open for the
combined reset sequence. CSI RX, ISP and camera DMA remain inactive; no frame,
photo or video was produced.

Primary sources and revisions:
[ESP32-P4 TRM v1.0 §39.7.1, p.2154](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154);
[§39.7.5, p.2156](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2156);
[§43.7.1–§43.7.2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[§7.5.7, pp.789–790](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=789);
[ESP32-P4 Series SoC Errata v1.6 summary](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/02-errata-summary/index.html)
and [revision history, Table 5](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/revision-history/index.html);
[pinned ESP-IDF v5.4.2 `esp_cam_ctlr_csi.c`, stop](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L469-L495);
[pinned `dw_gdma_ll.h`, suspend semantics](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h#L303-L322);
[pinned P4 `dw_gdma_struct.h`, channel status register definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_struct.h);
[pinned `mipi_csi_share_hw_ctrl.c`, bridge claim/reset](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43);
[pinned `mipi_csi_ll.h`, bridge reset helper](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L52);
and [host reset helper](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L112-L135).

### 2026-12-19 bounded camera GDMA stop gate before ISP teardown

- Owner review: on 2026-12-18, the owner confirmed “O vídeo ficou bom.” [“The video looks good.”] This records visual acceptance of the clip, not general camera-frame acceptance.
RAW8 probe checks for an already-terminal state with idle channel/ABORT state
before requesting disable: clean natural `DMA_DONE` or `CH_DISABLED`. If it
must request disable, only `CH_DISABLED` with idle channel/ABORT state
satisfies the stop gate. A timeout returns before bridge disable or ISP
stop/reset, retaining the probe's capture ownership in quarantine. After a
terminal DMA condition, the probe disables the bridge and then stops/resets
the ISP. It does not reset the CSI host. The protected hardware attempt below
exercised only the already-terminal natural-completion branch; it did not test
an active disable request.

Environment: macOS host, configured `maia-host` CMake preset and existing
`build-p4-reset-probe` ESP32-P4 product configuration.

Commands and actual results:

```sh
cmake --preset maia-host && cmake --build --preset maia-host --target camera_capture_session_test -j4 && ctest --preset maia-host -R '^camera_capture_session_test$'
cmake --build build-p4-reset-probe --target maia_m0.elf -j4
git diff --check
```

Results: `camera_capture_session_test` **1/1 PASS**; the P4 product diagnostic
target with camera owner preflight, RAW8, JPEG and MJPEG enabled built
successfully; `git diff --check` **PASS**. The protected camera-path follow-up
is recorded below. The separate RAM M2M runner does not exercise active CSI
transfer drain, camera buffer extent, bridge drain, runtime ownership or
coexistence with LCD, and does not close UQ-016 or UQ-031.

The ordering contract is from ESP32-P4 TRM v1.0 §43.7.2 (p.2607) and the
`CH_DISABLED_INTSTAT` semantics from §7.5.7 (pp.789–790), cited above. The
bounded software poll is not a measured wall-clock or WCET guarantee.

### 2026-12-19 protected CSI/ISP run: natural completion only

**HARDWARE-TESTED, limited; active-stop branch NOT RUN.** A flash-XIP image
with `OWNER_PREFLIGHT`, RAW8, JPEG and MJPEG enabled
(`37cc2b06cdbac957fbbecd06b4e8ffd3887d0d47d37fb59f4446059de18e7329`) ran
through the protected owner-preflight flow on the Tab5. All 28 pre-stop samples
reported `dma_state_before_stop=0`, `dma_stop_requested=0`,
`dma_status_before_stop=0xA`, `dma_status_final=0xA`, and `dma_drained=1`.
The packed field covers only the camera channel's CHEN state and its ABORT
bit; it is not a global DW-GDMA-idle assertion.

The 28 samples reported `dma_completed_items=0x383FF` versus
`dma_expected_items=0x38400`, `dma_transfer_bytes=0x1C1FF8`, and zero FIFO
remaining. Twenty-seven `capture_returned` records and 27
`mjpeg_frame_bytes` records were captured. The 28th attempt had begun and
reached the natural-completion telemetry but had no return marker before the
runner's 35-second capture window ended. No `mjpeg_file_bytes`/finalization
record or completion marker was captured. The diagnostic MJPEG path tolerates
one trailing DMA item; this does not qualify the full frame extent or resolve
UQ-031.

Runner report: `marker=false`, `fatal=false`, `probe_pass=false`,
`restore_verified=true`. The preserved application backup was 2,093,696 bytes
with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`, and the
runner verified restoration. The incomplete MJPEG writer may have left a
partial indexed AVI in `/sd/MCVS`; its exact suffix was not observed.
`camera_create_indexed()` uses `CREATE_NEW`, so the diagnostic does not
overwrite an existing indexed clip. A read-only directory listing did not
return a result; no file was deleted. The restore logs report USB mass storage
not found, and no USB copy was verified.

Primary semantics: ESP32-P4 chip revision v1.3 TRM, pre-release v0.4,
§5.5.7 pp.337–338 (channel disable/drain) and §7.5.5/§7.5.7 pp.787, 789–790
(transfer completion versus disabled acknowledgement):
[official TRM](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf).
The measurement does not exercise the requested active-stop acknowledgement.

Artifacts: [protected UART capture](../../../maia-rtos-recovery/tab5-camera-gdma-teardown-20261219-01/probe-boot-1.log),
[runner report](../../../maia-rtos-recovery/tab5-camera-gdma-teardown-20261219-01/report.json),
[restore boot](../../../maia-rtos-recovery/tab5-camera-gdma-teardown-20261219-01/restore-boot.log),
[read-only listing attempt report](../../../maia-rtos-recovery/tab5-camera-mjpeg-cleanup-20261219-03/report.json).

## Parked CSI Bridge reset field probe design 2026-12-14

**HOST-TESTED; HARDWARE ATTEMPTED (ABORTED BEFORE RESET WRITE).** The opt-in
reset-only diagnostic is implemented. It does not enable CSI/ISP/D-PHY clocks
or access the host, bridge data-enable, GDMA, DSI, or LCD registers. The parked
MIPI-owner/GDMA preflight now rejects a nonzero ISP camera-clock mask.
`maia_tab5_camera_stream_get()` verifies SC2356 PID `0xEB52` and reads register
`0x0100` without sensor or expander writes; the runner proceeds only for
stream-off. It does not call the standby/table writer or stream-control writer.
No camera IRQ route is attached.

The sole MMIO writes in the reset operation are masked updates to
`RST_EN_CSI_BRG`: parked asserted value (`1`), the §39.7.1 `1`→`0` pulse, then
restoration/readback of asserted (`1`). All other bits are preserved. It
revalidates parked camera/ISP/GDMA state under the coordinator lock before
effect, cancels the logical claim on a pre-write refusal, and quarantines camera
ownership after any write attempt. Camera clocks stay parked, host/ISP reset
stays asserted; no CAM_RST or GPIO36/MCLK operation occurs. The runner settles
for 2000 ticks, then observes LCD progress for a fixed 120-tick post-action
budget. This is not a measured deadline.

Validation on the host: `cmake --build --preset maia-host --target tab5_camera_test esp32p4_mipi_owner_runtime_test` **PASS**;
`ctest --preset maia-host -R '^(tab5_camera_test|esp32p4_mipi_owner_)'`
**27/27 PASS**. Cases cover read-only stream-off/on/invalid/error paths,
ISP-mask refusal, pre-write cancellation, preserved masked fields, reset
release/restore, and injected write failures. The opt-in P4 image configured
with the standalone `riscv32-esp-elf` toolchain and built via
`cmake --build build-p4-reset-probe --target maia_m0.elf` **PASS**.

**Tab5 attempt 2026-12-14 — ABORTED BEFORE RESET WRITE.** On the connected
ESP32-P4 rev. v1.3, the exclusive reset-only image booted and initialized the
native LCD, but the owner claim failed with `claim=-5`, `preflight=0x00000004`
(`PARKED_FIELDS`), `stage=0`, and `write_attempted=0`. The SC2356 stream getter
was not reached. Consequently no `RST_EN_CSI_BRG` reset-field write or
readback occurred. The reported LCD frame counter advanced `0x85`→`0x8D`;
errors, timeouts and stopped were all zero. This is electronic counter evidence,
not a visual inspection.

The runner report is correctly `probe_pass=false`; its automatic factory-app
restore was hash-verified (`restore_verified=true`, backup app length 2,093,696
bytes) and the original app's boot output was captured. The diagnostic output
does not identify which masked `SYS`, `PHY`, `ISP`, `RESET`, or `NORST` field
caused `PARKED_FIELDS`; those raw values must be collected read-only before any
retry. Do not weaken the preflight or perform the reset pulse unless every
parked-field gate passes. UART captures, report, and local flash backup are in
[`native-camera-reset-field-20261214-2232`](../../../maia-rtos-recovery/native-camera-reset-field-20261214-2232/);
the exact diagnostic line is in
[`probe-boot-1.log`](../../../maia-rtos-recovery/native-camera-reset-field-20261214-2232/probe-boot-1.log).

Reproduction from the repository root (macOS, esptool.py v4.12.0, pyserial
3.5). Only `MAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT` and
`MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE` were ON among camera diagnostic
options:

```sh
cmake -S . -B build-p4-reset-probe \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build build-p4-reset-probe --target maia_m0_image
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_f0_flash_probe.py \
  --image build-p4-reset-probe/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/native-camera-reset-field-20261214-2232 \
  --port /dev/cu.usbmodem1301 --capture-seconds 45 \
  --marker MAIA_CAMERA_RESET_FIELD_PASS
```

The image build passed, including `f0_flash_image_test`; the hardware
runner returned `probe_pass=false` and `restore_verified=true`.

The attempt does not establish hardware reset-field write/readback, reset
propagation, visual LCD integrity, or the active-path sequence. UQ-029 stays
open; UQ-016 still gates CSI RX, ISP, and camera DMA.

Primary references: ESP32-P4 TRM v1.0 §39.7.1, p.2154,
§39.7.5, p.2156, and §43.7.1.1–2, p.2607
([official TRM PDF](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf));
ESP32-P4 Series SoC Errata v1.6, revision history Table 5 and errata summary
([summary](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/02-errata-summary/index.html),
[revision history](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/revision-history/index.html));
pinned ESP-IDF v5.4.2 `mipi_csi_share_hw_ctrl.c` bridge claim/reset sequence
([source](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43));
Espressif `esp_cam_sensor` 0.7.1, Apache-2.0, revision
`035775e81d911ebb6aee57e55fcb969c97331e54`
([SC202CS stream-control source](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/sc202cs.c));
and repository implementation contracts in
[`mipi_owner_runtime.c`](../../soc/espressif/esp32p4/mipi_owner_runtime.c),
[`camera.c`](../../boards/m5stack/tab5/camera.c), and
[`tab5_camera.h`](../../include/maia/boards/tab5_camera.h).

## Parked CSI Bridge reset-field read-only diagnosis 2026-12-15

**HARDWARE-TESTED, DIAGNOSTIC ONLY; reset pulse not reached.** Re-ran the
instrumented reset-only image on the Tab5 ESP32-P4 rev. v1.3. The snapshot
reports the masked fields from the existing parked-state reads; it adds no
MMIO access and does not change the fail-closed preflight.

The UART reported:

```text
[CAMERA_RESET_FIELD] claim=-5 ... preflight=0x00000004 stage=0x00000000 ... write_attempted=0x00000000 ... lcd_frames_before=0x00000085 lcd_frames_after=0x0000008D lcd_errors=0x00000000 lcd_timeouts=0x00000000 lcd_stopped=0x00000000
[CAMERA_RESET_FIELD_PARKED] source=reserve flags=0x00000004 sys=0x00000000 phy=0x00000000 isp=0x02800000 reset=0x38000000 norst=0x00000000
MAIA_CAMERA_RESET_FIELD_FAIL
```

Only the masked ISP value is nonzero. The preflight requires
`MAIA_MIPI_CAMERA_ISP_FIELDS` (`0x03800000`) to be clear; it reported
`0x02800000`. The other values match the expected parked values: `SYS=0`,
`PHY=0`, `RESET=0x38000000`, and `NORST=0`. This identifies the cause of
`PARKED_FIELDS`; it does not establish whether the ISP bits are an expected
shared-clock state, an unintended enable, or evidence that the guard's required
parked state is too strict. Do not change the guard or retry the reset pulse
until the bit definitions and runtime clock owner are verified. The earlier
[native MIPI gate audit](../audits/native-mipi-gate.md) observed the ISP
function clock staying on while its module remained in reset, so the apparent
conflict needs source-grounded reconciliation.

No SC2356 getter or bridge-reset operation was reached; `write_attempted=0`.
The LCD counter advanced `0x85`→`0x8D` with zero reported errors, timeouts, or
stopped state. The runner returned `probe_pass=false`, captured the factory
application (2,093,696 bytes; SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`), and
verified restoration (`restore_verified=true`). The diagnostic image was
1,265,936 bytes, SHA-256
`8e7252face1e07d45c862e2b964cd39b3645d60082b3ae91d1ce45fdc4c100bf`.

The run artifacts, including `probe-boot-1.log`, `run.log`, `report.json`,
`restore-boot.log`, and the protected factory backup, are in
[`native-camera-reset-field-20261215-1125`](../../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/).
UQ-016 and UQ-029 remain open. No CSI RX, ISP operation, camera DMA, sensor
streaming, or frame capture was enabled or demonstrated.

The parked masks are from the repository's pinned ESP-IDF v5.4.2 register
field definitions at revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`;
the reset-only interpretation remains limited by the unresolved sequence in
ESP32-P4 TRM v1.0 §39.7.1, p.2154, and §43.7.1.1–2, p.2607
([official TRM](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154)).
See the [masked field definitions](../../soc/espressif/esp32p4/mipi_clock_fields_internal.h),
[owner preflight](../../soc/espressif/esp32p4/mipi_owner_runtime.c), and
[native MIPI gate audit](../audits/native-mipi-gate.md).

## ISP clock-mask decode and native startup trace 2026-12-15

**SOURCE-AUDITED; HARDWARE-TESTED, READ-ONLY ISP SNAPSHOTS.** The parked
snapshot's `ISP=0x02800000` decodes under `MAIA_MIPI_CAMERA_ISP_FIELDS`
(`0x03800000`) as `ISP_CLK_SRC_SEL=1` in bits [24:23] and
`ISP_CLK_EN=1` in bit 25. Bit 24 is clear. The preflight rejects the complete
mask when any of these bits is nonzero; the register value alone does not
identify which source selector value corresponds to a physical frequency.

The official ESP32-P4 Chip Revision v1.3 TRM, Pre-release v0.4, Register 10.43
(Chapter 10, pp.689–690), maps selector 1 to `PLL_F240M_CLK` and selector 2
to `PLL_F160M_CLK`, matching ESP32-P4 TRM v1.0 Register 12.43. Pinned ESP-IDF
v5.4.2 at revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` maps
`ISP_CLK_SRC_PLL160` to register value 1 and `ISP_CLK_SRC_PLL240` to 2 in
`isp_ll_select_clk_source()`. The pinned register header agrees on field
positions [24:23] and [25], not on the selector-to-frequency meaning. The
official ESP32-P4 errata v1.6 summary (2026-12-11) has no ISP clock-selector
correction. The conflict is therefore confirmed for the chip-revision TRM
and pinned SDK, but which mapping is authoritative remains unresolved. Do not
describe selector 1 as either 160 MHz or 240 MHz, and do not alter the clock.

The trace is opt-in as `MAIA_DIAGNOSTIC_ISP_CLOCK_TRACE` and only reads
`HP_SYS_CLKRST+0xA8`; it inserts no camera clock/reset/DMA operation. The
captured full register word was `0x02F82000` at all three observation points:

```text
[ISP_CLK_TRACE] phase=boot_main_entry raw=0x02F82000
[ISP_CLK_TRACE] phase=before_display raw=0x02F82000
[ISP_CLK_TRACE] phase=after_display raw=0x02F82000
MAIA_ISP_CLOCK_TRACE_PASS
```

The masked camera fields remain `0x02800000`. `start.S` invokes
`maia_soc_early_init()` before `maia_boot_main()`; the inspected early init
only changes watchdog/USB-reset state and initializes UART, not this ISP
register. The word was therefore already present at `maia_boot_main` entry
and did not change through board I/O or `maia_display_init()`. This narrows
the initial owner to before the native app entry or inherited hardware state;
it does not identify a ROM/bootloader writer. The product ST7121 path is
`soc_display_product.c` -> `maia_esp32p4_display_st7121_prepare()` in
`soc_display_native.c`. That path and the MIPI park/gate/camera-owner paths
read or preserve the ISP word, with no ISP clock-word writer found in the
inspected MaiaRTOS startup path.

On the Tab5 ESP32-P4 rev. v1.3, the protected flash runner observed the marker
with no native fatal/stack-fault marker and confirmed restoration of the
original app (`restore_verified=true`). The diagnostic build SHA-256 was
`3a279e3141a25b9e5f25b896f62d3febb07d0fb33250ccc14813843bfc0ed6a5`; the
backed-up app SHA-256 was
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
The native LCD service reported ready. Normal ST7121/DSI display initialization
ran, including its existing panel reset and shared MIPI setup; the trace itself
performed no MMIO writes. No SC2356 stream, camera CSI frame reception, ISP
processing, camera DMA, or frame capture was started. This does not resolve
the inherited initial owner or selector semantics, so keep the camera preflight
fail-closed and do not retry the CSI Bridge reset.

Reproduction (macOS, ESP-IDF Python 3.14 environment, esptool.py v4.12.0):

```sh
cmake -S . -B /tmp/maia-isp-clock-trace-20261215-p4 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_DIAGNOSTIC_ISP_CLOCK_TRACE=ON \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build /tmp/maia-isp-clock-trace-20261215-p4 --target maia_m0_image -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_f0_flash_probe.py \
  --image /tmp/maia-isp-clock-trace-20261215-p4/maia_m0.bin \
  --out /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/isp-clock-trace-20261215 \
  --port /dev/cu.usbmodem1301 --capture-seconds 45 \
  --marker MAIA_ISP_CLOCK_TRACE_PASS
```

Captured UART and runner report:
[`probe-boot-1.log`](../../../maia-rtos-recovery/isp-clock-trace-20261215/probe-boot-1.log),
[`report.json`](../../../maia-rtos-recovery/isp-clock-trace-20261215/report.json),
and [restored-app boot](../../../maia-rtos-recovery/isp-clock-trace-20261215/restore-boot.log).

Sources: [ESP32-P4 Chip Revision v1.3 TRM, Pre-release v0.4, Register 10.43, pp.689–690](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=689);
[ESP32-P4 TRM v1.0, Register 12.43, pp.1151–1152](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=1151);
[ESP32-P4 errata v1.6 summary and revision history](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/02-errata-summary/index.html);
pinned ESP-IDF v5.4.2 [`hp_sys_clkrst_struct.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_struct.h),
[`hp_sys_clkrst_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h),
and [`isp_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/isp_ll.h#L204-L229);
MaiaRTOS startup/read path in
[`start.S`](../../arch/riscv/start.S),
[`soc_early_init.c`](../../soc/espressif/esp32p4/soc_early_init.c),
[`boot_main.c`](../../boards/m5stack/tab5/boot_main.c),
[`soc_display_product.c`](../../soc/espressif/esp32p4/soc_display_product.c),
[`soc_display_native.c`](../../soc/espressif/esp32p4/soc_display_native.c),
[`soc_mipi_park.c`](../../soc/espressif/esp32p4/soc_mipi_park.c), and
[`mipi_owner_runtime.c`](../../soc/espressif/esp32p4/mipi_owner_runtime.c).

## Read-only installed second-stage bootloader audit for UQ-030 — 2026-12-15

`platforms/tab5/sdkconfig` sets `CONFIG_BOOTLOADER_OFFSET_IN_FLASH=0x2000`.
A read-only esptool.py v4.12.0 read of `0x5a60` bytes from that offset on the
Tab5 ESP32-P4 rev. v1.3 returned a valid 23,136-byte image. `image_info`
reported entry `0x4ff2abda`, three segments, and valid checksum/hash. Its
SHA-256,
`5d0feef7760570bdecbcb23220742b08a297e039062479d3b633ed53635233b5`, is
byte-identical to both preserved `bootloader.bin` copies. The image strings
include build time `Nov 10 2026 17:18:35`; the prior boot capture identified
the running bootloader as `ESP-IDF v5.4.2-dirty`. This identifies the installed
binary with the preserved build artifact, but not the exact dirty source
revision. No bootloader ELF or bootloader map was preserved alongside it.

All three captured image segments were disassembled with the Espressif
`riscv32-esp-elf-objdump` from `esp-14.2.0_20241119` (`-D -b binary -m
riscv:rv32 -M rvc,arch=rv32imac`). The disassembly text had no literal
`0x500e60a8` or direct memory operand clearly targeting `+0xa8` from the
`0x500e6000` base; it did contain references to the neighboring
`0x500e60a0` and `0x500e60a4` addresses. A generic `168(a0)` operand appeared
in segment 1, but its base cannot be resolved to this MMIO address from the
disassembly alone. This is a bounded static result, not proof against
indirect/data-driven access or a call into ROM. In the pinned upstream
ESP-IDF v5.4.2 startup sources, `call_start_cpu0()` calls `bootloader_init()`,
which calls `bootloader_clock_configure()`; the clock-init source says to keep
other clocks unmodified. No explicit ISP source selection appears in the
reviewed upstream startup code. The live image is marked `dirty`, so this
source review does not prove that every local change matches the upstream
commit.

An initial read at `0x0000` returned erased (`0xff`) bytes and an invalid image
header; it was not treated as a bootloader capture. The successful read at
`0x2000` issued no flash-write command and ended with esptool's RTS hard reset.
No ISP/CSI/DMA operation was performed. The bootloader identity and static
scan narrow the search but do not identify whether ROM, earlier inherited
state, or an indirect path established the ISP clock. UQ-030 stays open; do
not change the camera preflight or reset behavior.

Readback artifact:
[`bootloader-readback-at-0x2000.bin`](../../../maia-rtos-recovery/isp-bootloader-audit-20261215/bootloader-readback-at-0x2000.bin);
the erased offset-zero capture is
[`flash-readback-at-0x0000.bin`](../../../maia-rtos-recovery/isp-bootloader-audit-20261215/flash-readback-at-0x0000.bin).

Reproduction (macOS, ESP-IDF Python 3.14 environment, esptool.py v4.12.0):

```sh
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool \
  --chip esp32p4 --port /dev/cu.usbmodem1301 --after hard_reset \
  read_flash 0x2000 0x5a60 \
  /Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/isp-bootloader-audit-20261215/bootloader-readback-at-0x2000.bin
```

Sources: [ESP-IDF v5.4.2 second-stage boot flow](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-guides/startup.html#second-stage-bootloader);
pinned upstream [`bootloader_start.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader/subproject/main/bootloader_start.c),
[`bootloader_esp32p4.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/esp32p4/bootloader_esp32p4.c),
and [`bootloader_clock_init.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_clock_init.c);
project bootloader offset in [`sdkconfig`](../../platforms/tab5/sdkconfig).

## Installed second-stage bootloader ELF/map follow-up for UQ-030 — 2026-12-15

**READ-ONLY STATIC/SOURCE AUDIT; no new target execution.** The recovery
[`project_description.json`](../../../maia-rtos-recovery/bf044d3-20261110/audit/project_description.json)
records `IDF_PATH=/Users/roberto/esp-idf`, `git_revision=v5.4.2-dirty`, and
the current build's
[`bootloader.elf`](../../platforms/tab5/build/bootloader/bootloader.elf).
The sibling [`bootloader.map`](../../platforms/tab5/build/bootloader/bootloader.map)
and [`bootloader.bin`](../../platforms/tab5/build/bootloader/bootloader.bin)
are also present. SHA-256:

| Artifact | SHA-256 |
|---|---|
| `bootloader.elf` | `092021278f1cea037307a77121f81078809699636ca06ed92a38206517277b79` |
| `bootloader.map` | `26e145b3f9a9bc294fcd4d1657a2ab8b089989249f2e594449408f7ae18b499e` |
| `bootloader.bin` | `5d0feef7760570bdecbcb23220742b08a297e039062479d3b633ed53635233b5` |

The binary hash matches the installed readback and both preserved copies
documented above. The SDK checkout is at commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`; its worktree has changes in
`esp_memory_utils.c` and `ffconf.h` plus an untracked `FreeRTOS/` directory,
but no diff in the reviewed bootloader, bootloader-support, ESP32-P4 SoC, or
ESP32-P4 HAL directories. Thus the exact linked ELF/map can be inspected, but
the complete dirty source state is not a clean, reproducible source revision.

The map associates the linked startup path with `bootloader_start.c`,
`bootloader_esp32p4.c`, and `bootloader_clock_init.c`. Symbolized ELF
disassembly resolves the nearby system-clock accesses:

- `bootloader_init_mspi_clock()` uses `HP_SYS_CLKRST+0x14` and
  `HP_SYS_CLKRST+0x30` for MSPI/flash clocks, not `+0xA8`.
- `bootloader_random_enable()` writes `HP_SYS_CLKRST+0xA0` and reads
  `+0xA4`; the matching source identifies these as ADC clock/divider fields.
- `bootloader_clock_configure()` calls `rtc_clk_init()`; its source says to
  keep other clocks unmodified. The reviewed bootloader source search and
  executable-section disassembly contain no direct ISP `CTRL25`/`+0xA8`
  operation. The generic `168(a0)` seen when raw image segments were
  disassembled is not present in the ELF's executable-section disassembly and
  cannot be used to attribute an ISP access.

This rules out a direct ISP clock write in the inspected linked bootloader
path, but not indirect/data-driven access or behavior in ROM. The ESP32-P4
TRM v1.0 Register 12.43 reset row (p.1151) shows bits [25:23] as zero; the
pinned SDK header also lists default zero for the ISP selector and enable
fields. The observed `0x02800000` is therefore not the documented v1.0 reset
field value. This does not establish the reset value for every silicon
revision or identify which earlier stage changed it. Do not infer ROM
ownership, relax the fail-closed guard, or change clocks/resets.

No flash write, clock/reset change, camera stream, or DMA operation was
performed in this follow-up. UQ-030 remains open.

Sources: [ESP32-P4 TRM v1.0, Register 12.43, pp.1151–1152](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=1151);
pinned ESP-IDF v5.4.2 [`bootloader_start.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader/subproject/main/bootloader_start.c),
[`bootloader_esp32p4.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/esp32p4/bootloader_esp32p4.c),
[`bootloader_clock_init.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_clock_init.c),
[`bootloader_flash_config_esp32p4.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/bootloader_flash/src/bootloader_flash_config_esp32p4.c),
[`bootloader_random_esp32p4.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_random_esp32p4.c),
[`rtc_clk_init.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/port/esp32p4/rtc_clk_init.c),
and [`hp_sys_clkrst_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h).

## USB-JTAG boot boundary attempt for UQ-030 — 2026-12-15

**HARDWARE ATTEMPTED; no CLK sampling.** On macOS, esptool v4.12.0
`read_flash 0x2000 0x6000` on `/dev/cu.usbmodem1301` saved the full
24,576-byte bootloader region. Its first 23,136 bytes match the preserved
image byte for byte; the tail is all `0xff`. Full-region SHA-256:
`b75fbd3e81c77ad03ed373b53819cd0c15046ff862b9303dfa89b31d0d1e4b33`.

The verified ELF places the entry at `0x4ff2abda`, the call to
`bootloader_init()` at `0x4ff2abec`, and the success path after init at
`0x4ff2abf4`. Espressif OpenOCD `v0.12.0-esp32-20250422`,
`board/esp32p4-builtin.cfg`, attached via USB-JTAG. With flash support
disabled (`ESP_FLASH_SIZE=0`) and the `halted`/`reset-assert-post` callbacks
overridden with empty handlers, the debugger halted core 0, armed hardware
breakpoints at entry and post-init, resumed, and issued esptool's USB
`HardReset` through the serial port. After reporting reset cause 23, OpenOCD
timed out waiting 1,500 ms for the first halt. It never reached the
`mdw 0x500e60a8` commands: no pre/post-init value or attribution is available.
This only rules out this particular attach/reset sequence as a working
capture method; the observed reset is not a power-on reset.

A separate USB reset after detaching JTAG captured
`CHIP_USB_UART_RESET`, entry `0x4ff2abda`, the installed second-stage banner,
the factory app load at `0x10000`, and the legacy desktop's wallpaper
application. The capture also contains USB MSC media-not-present reports;
this is boot continuity evidence, not peripheral acceptance. No flash
write, ISP clock change, CSI reset, or camera DMA was requested.

Local evidence: [full-region backup](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/bootloader-region-before.bin),
[JTAG attachment](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/jtag-attach.log),
[failed boundary capture](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/jtag-boot-boundary.log),
and [serial boot capture](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/jtag-recovery-boot.log).
Primary sources: [ESP-IDF v5.4.2, ESP32-P4 JTAG Debugging, Configure and Connect JTAG Interface](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-guides/jtag-debugging/configure-builtin-jtag.html),
[esptool v4.12.0 `HardReset`](https://github.com/espressif/esptool/blob/v4.12.0/esptool/reset.py),
and the TRM and pinned startup source above.

No hook build or flash was part of this JTAG attempt. A later isolated
bootloader-hook capture is recorded below.

## Isolated direct-log bootloader hook capture for UQ-030 — 2026-12-16

**HARDWARE-TESTED diagnostic hook; not camera acceptance.** The peripheral
accesses were read-only; a temporary second-stage image was flashed and then
restored. An initial probe prototype stored the pre-init sample in a global
BSS variable. Its log reported `before=0`, but this value is invalid: pinned ESP-IDF v5.4.2
`bootloader_init()` calls `bootloader_clear_bss_section()` before returning,
so the stored sample was erased. That first capture is retained as a failed
iteration and is not evidence about `CTRL25`
([discarded log](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/hook-boot.log)).
The corrected hooks log each read directly at its own call site, following
Espressif's bootloader-hook example; no pre-init value is carried across
initialization.

The corrected hook was built only in
`maia-rtos-recovery/isp-bootloader-entry-probe-20261215/build-isolated`,
using ESP-IDF `v5.4.2-dirty` at
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, the existing Tab5
configuration copied to `sdkconfig.probe`, and the `Unix Makefiles`
generator. The command was
`idf.py -B <recovery>/build-isolated -D SDKCONFIG=<recovery>/sdkconfig.probe -D IDF_TARGET=esp32p4 bootloader`.
The isolated build passed; its `bootloader.bin` is `0x5b30` (23,344) bytes,
leaving `0x4d0` bytes before the `0x8000` partition-table boundary. esptool
v4.12.0 reports a valid ESP32-P4 image checksum and validation hash. The
linked hook disassembly contains `lw` reads from `0x500e60a8` in both hooks
and no store to that address. The regular `platforms/tab5/build` bootloader
ELF, map, and binary hashes remained unchanged.

Final isolated artifact hashes:

| Artifact | SHA-256 |
|---|---|
| `bootloader.bin` | `e4ff4b849086e8a78ba31d97f51bd2012ad7bf5bb0b52a5b1c9dd0b334a6a5cd` |
| `bootloader.elf` | `b41ee4489f39789d1cf3b123e7036edbc61e31e0c5246e02a6e0ca02375e93d6` |
| `bootloader.map` | `59a64424c9fb9d9c2a8dee9ec03237fbe6eaec5f7db0560406b29b3108c369bc` |
| `isp_clock_probe-direct-log.c` | `54a182b6373dca08679801550b9aa9a9d61350a33d51bb9163c5783350f96cad` |

A fresh full-region read at offset `0x2000` matched the verified 24,576-byte
rollback image before the test. The candidate was written only at `0x2000`
with esptool `--verify`. On the resulting `CHIP_USB_UART_RESET` boot, the
serial capture recorded:

```
I (8)  ISP_PROBE: CTRL25 stage=before value=0x02f82000
I (15) ISP_PROBE: CTRL25 stage=after  value=0x02f82000
I (308) boot: Loaded app from partition at offset 0x10000
I (6560) KBD_TAB5: Real wallpaper ... applied (1843200 bytes)!
```

Thus, on this USB-reset path, the sampled register word was already
`0x02f82000` at second-stage entry and had the same value immediately after
`bootloader_init()`. This does not identify who established the earlier
state, prove a power-on-reset value, exclude transient writes between the two
samples, or resolve the selector's physical source. The run did not stream
camera data, reset CSI, or enable camera DMA.

The original complete `0x6000`-byte region was then written back at `0x2000`
with esptool `--verify`, read back, and compared byte-for-byte. The restored
region hash is
`b75fbd3e81c77ad03ed373b53819cd0c15046ff862b9303dfa89b31d0d1e4b33`,
identical to the pre-test backup. A subsequent serial boot loaded the
factory app and reported the wallpaper applied. No other flash offset was
written.

Evidence and reproducible inputs are preserved in
[the recovery directory](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/):
[corrected hook source](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/source/isp_clock_probe-direct-log.c),
[build log](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/build-direct-log-hook.log),
[probe boot log](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/hook-boot-direct.log),
[fresh preflash backup](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/bootloader-region-preflash-direct.bin),
[restored region](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/bootloader-region-restored-direct.bin),
and [restored boot log](../../../maia-rtos-recovery/isp-bootloader-entry-probe-20261215/restore-boot-direct.log).

Primary sources: [ESP32-P4 TRM, chip revision v1.3, pre-release v0.4,
Register 10.43, pp. 689–690](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=689);
pinned ESP-IDF [`bootloader_esp32p4.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/esp32p4/bootloader_esp32p4.c),
[`bootloader_init.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/bootloader_support/src/bootloader_init.c),
and [bootloader hook example](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/examples/custom_bootloader/bootloader_hooks/bootloader_components/my_boot_hooks/hooks.c).
UQ-030 remains open; keep camera guards unchanged.

## Native ISP RGB565 single-frame capture — 2026-12-16

**Status:** HARDWARE-TESTED only for activating the reference-ordered sensor,
CSI, ISP, and DMA path through one completed DMA block. A complete RGB565 frame
is **not validated**. The two earlier `MAIA_CAMERA_RAW8_FRAME_PASS` markers
below are superseded: those builds reported the framebuffer capacity as
`bytes_out` and did not verify the DMA completion count. Do not treat those
markers or CRCs as full-frame evidence.

**Sources:** ESP-IDF v5.4.2 (`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, Apache-2.0):
- `components/esp_driver_isp` (start sequence);
- `hal/isp_ll.h` / `clk_tree_ll` (ISP clock: CTRL25 en bit25 + src_sel=1, CTRL26 div=1);
- `components/esp_driver_cam` CSI bridge (`hadr=1280`, `vadr=720`, burst 512).

The reference Tab5 `esp_video`/`sc202cs` path at preserved baseline `bf044d3`
selects RAW8 in and RGB565 out (not bypass), with a 1,843,200-byte output
buffer capacity.

**Implementation:** `tests/hardware/native_camera_raw8_capture.c`
- Vendor start order: DMA config and enable → bridge enable → ISP
  (reset release, clocks, `CNTL=0x80002441`, `FRAME_CFG=0x004FF2CF` for
  1279/719 BGGR, `YUV_FORMAT=0`, then `isp_en`) → sensor stream on.
- Stop: sensor stream off → ISP `CNTL=0`, `CLK_EN=0`, reset re-asserted, and
  the saved CLKRST `REF_CLK_CTRL2`/`CTRL25`/`CTRL26` restored → bridge
  disabled → DMA channel disabled and drained.
- Deviation: the vendor writes ISP `INT_ENA=~ALL_MASK`; the native code
  writes 0, because no ISP interrupt is routed.

**Driver fix:** `boards/m5stack/tab5/camera.c` `stream_set`
- On hardware the SC2356 NACKs the `0x0100` stream-on write but latches it.
- A NACKed write is now accepted only if a bounded readback (10 attempts)
  returns the requested value.
- The vendor `sc202cs_set_stream` writes without any readback.
- Host tests cover a transient NACK, a persistent NACK, an unlatched NACK
  and a latched NACK.

**Drain rule (deviation from the TRM v1.0 guidance to wait for
`CH_DISABLED`):**
- The completed single-block transfer reports `DMA_STATUS=0x0000000A`
  (`DONE`), and the hardware clears the `CHEN0`/`CHEN1` channel bits by itself.
- The disable request on the idle channel never raised `CH_DISABLED`, so the
  previous rule stalled at stage 19 (`DMA_STOP_UNVERIFIED`) even though the
  capture had succeeded (run `tab5-camera-isp-rgb565-diag6-20261216`).
- Drained is now `(DISABLED | DONE)` together with the channel bits read back
  clear. A mid-transfer abort still requires `CH_DISABLED`.

**Historical markers, reclassified (Tab5 at `/dev/cu.usbmodem1301`):** the
reported byte count came from the framebuffer capacity, not an observed DMA
count. These runs show live-looking buffer data, but do not prove a full frame:

| Run | Historical marker | Reported capacity | CRC32 | byte range |
|---|---|---|---|---|---|
| `tab5-camera-isp-rgb565-diag7-20261216` | `MAIA_CAMERA_RAW8_FRAME_PASS` (superseded) | `0x1C2000` | `0x63ACC664` | `0x02..0xEB` |
| `tab5-camera-isp-rgb565-pass2-20261216` | `MAIA_CAMERA_RAW8_FRAME_PASS` (superseded) | `0x1C2000` | `0xB8CD5B6D` | `0x00..0xED` |

The subsequent count-only run,
`tab5-camera-isp-rgb565-dma-measured-20261216`, returned the same
`STATUS0=0x383FF`, `STATUS1=0`, and 1,843,192-byte count-derived extent.
That build computed CRC `0x62A8B76B` over this short extent but rejected the
capture (`probe_pass=false`, `capture_count=0`). It is not a full-frame result.
The [capture log](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-dma-measured-20261216/probe-boot-1.log)
and [runner report](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-dma-measured-20261216/report.json)
are preserved separately.

**Measured DMA readback run:** `tab5-camera-isp-rgb565-dma-readback-retry-20261216`
(one boot; image SHA-256
`879ef9504ea66cf7e74ec8e41d7f45d9ad526b8709f207f6b101fcc267e8c10c`).
The runner reported `probe_pass=false`, `fatal=false`, and
`restore_verified=true`; the original 2,093,696-byte app hash was restored.
The capture log is
[`probe-boot-1.log`](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-dma-readback-retry-20261216/probe-boot-1.log),
and the runner report is
[`report.json`](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-dma-readback-retry-20261216/report.json).

The device read back `BLOCK_TS=0x0001C1FF` (115,199),
`CTL0=0x00221B14`, and `CTL1=0x000F87C0`. `CTL0.SRC_TR_WIDTH=3` means
64 bits per item (ESP32-P4 chip revision v1.3 TRM Register 5.11, pp.354–355).
The capture reported `STATUS0=0x000383FF` (230,399 completed items) and
`STATUS1=0`, while the full RGB565 capacity requires 230,400 64-bit items.
The status-derived length is 1,843,192 bytes, 8 bytes short of 1,843,200.
The [ESP32-P4 chip revision v1.3 TRM](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
defines the width in Register 5.11, pp.354–355, the completed item and FIFO
status fields in Registers 5.27 and 5.28, p.375, and the `BLOCK_TS`
count-minus-one rule in §5.8, p.353. The observed status therefore remains
inconsistent with the exact full-frame extent; neither changing `BLOCK_TS`
nor treating the counter as inclusive is justified yet.

The same run started with bridge depth zero but ended with read-only
`CSI_BUF_DEPTH=961` (`BUF_FLOW_CTL=0x03C107F8`; saved writable threshold
`0x000007F8`). The fail-closed restore check refused to report the bridge
restored. The diagnostic returned at `DMA_DRAINED` (`capture_stage=0x0B`),
with `capture_count=0`, no CRC, and no frame publication. The runner reset the
device and verified restoration of the factory app (SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`); this
does not establish a safe runtime bridge teardown. The `CSI_BUF_DEPTH` field
is read-only bits [29:16] in the pinned
[ESP-IDF v5.4.2 CSI bridge register header](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L65-L82).

A preceding instrumented boot,
`tab5-camera-isp-rgb565-dma-readback-20261216`, stopped before CSI/ISP/DMA
because the first sensor mode write returned `MAIA_I2C_BUSY` with zero writes
completed. Its runner also reported `fatal=false` and `restore_verified=true`.
It does not change the DMA findings.

**Pinned bridge setup and staged readback (2026-12-16):** The pinned
ESP-IDF v5.4.2 CSI controller calls `mipi_csi_brg_ll_set_burst_len(..., 512)`
and derives `csi_transfer_size` from input BPP; the controller path does not
write `DMABLK_SIZE`. Its LL describes the burst length in 64-bit words. The
pinned register header places `DMABLK_SIZE` at CSI Bridge base `+0x30`, gives
it a declared default of `8191`, and describes it as the number of DMA bursts
per block. It places `DMA_CFG_UPD_BY_BLK` at bit 12. These SDK descriptions
identify the source configuration, not the live reset provenance.

**Revision-specific source review (2026-12-16):** the ESP32-P4 chip revision
v1.3 TRM (pre-release v0.4) §34.5.5 p.1569 defines `DMABLK_SIZE` as the number
of VDMA bursts per block and recommends `0x1FFF` for a single-block frame. Its
Register 34.129 p.1650 says `DMA_CFG_UPD_BY_BLK=0` updates on each VDMA block
completion and `1` updates at frame end. This is the opposite of the comment
in the pinned ESP-IDF v5.4.2 register header, which says `1` means block finish
and `0` means frame update (and repeats `reg_dma_burst_len` for both fields).
The observed bit-12 value of zero does not resolve which description matches
the silicon.

The same TRM Register 5.27 p.375 defines GDMA `STATUS0` as the total
number of items of width `SRC_TR_WIDTH` transferred in the previous block; on
an error it reports the actual amount transferred without error. With the
observed 64-bit source width, this supports treating `STATUS0=230399` as the
reported transfer count, not as the requested frame capacity. It does not
explain why the report is one item below capacity or establish output packing.

The read-only Tab5 probe observed `DMABLK_SIZE=0x1FFF` before configuration,
after configuration, and after the completed DMA. `DMA_REQ_CFG` changed from
`0x00000080` to `0x00000200` when the existing path set burst length 512;
bit 12 remained zero. Two boots of image SHA-256
`299333d39f49d2e42e960970d6cb4c0073ca3b8171a9537257ddeaaf091bb6aa`
captured `BUF_FLOW_CTL=0x000003C0` at each staged sample after DMA completion,
sensor stream-off, ISP stop, bridge disable, and channel drain. The bridge
restore guard passed in both boots and execution reached
`FRAME_VALIDATED` (`capture_stage=0x0E`), but `STATUS0` remained 230,399
against 230,400 expected, so each emitted `MAIA_CAMERA_RAW8_FRAME_FAIL`,
reported `capture_count=0`, and published no frame. The CRC was computed over
the short extent and is not full-frame evidence. In both boots the runner
reported `fatal=false`, `probe_pass=false`, and `restore_verified=true`; the
original app hash was restored.

An earlier instrumentation variant, image SHA-256
`162b4670f6e508a14b60ec7ca9ccf9d0b4d66f80b2f7de7509a4ed09c4beb167`,
observed `CSI_BUF_DEPTH=961` during the bridge restore check and returned at
`DMA_DRAINED` without cache sync or CRC. Its diagnostic printed additional
lines before stream-off, unlike the later staged-readback image. This is not a
controlled comparison and does not establish why the observations differ; keep
the depth behavior and safe drain unresolved.

Sources: [pinned `esp_cam_ctlr_csi.c` at ESP-IDF commit
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L179-L206),
[pinned bridge LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_brg_ll.h#L47-L55),
[pinned bridge register definitions](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L45-L56),
[DMABLK_SIZE register definition](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L356-L366),
[ESP32-P4 chip revision v1.3 TRM §34.5.5 p.1569](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1569),
[TRM Register 34.129 p.1650](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1650),
[TRM Register 34.131 p.1651](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1651),
and [TRM Register 5.27 p.375](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=375).
The hardware logs and runner reports are preserved in
[`tab5-camera-isp-rgb565-bridge-depth-stages`](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-bridge-depth-stages/)
and
[`tab5-camera-isp-rgb565-bridge-depth-stages-repeat`](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-bridge-depth-stages-repeat/);
the earlier depth-961 run is in
[`tab5-camera-isp-rgb565-dmablock-readback-followup-35s`](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-dmablock-readback-followup-35s/).

The image content has not been accepted or inspected visually. No complete
frame, consecutive-frame operation, oriented preview, or camera claim teardown
has been demonstrated.

**Validation:** P4 build `cmake --build build-p4-reset-probe --target
maia_m0_image -j8` passed. Focused host CTest
`ctest --test-dir build -R 'tab5_camera_test|camera_raw8_frame_plan|mipi_owner|psram' --output-on-failure`
passed 46/46.

**Limits:**
- No complete RGB565 frame has been validated.
- Bridge-depth observations differ across diagnostic variants: one restore
  check saw 961; two later staged probes stayed at zero and passed the bridge
  register guard. The discrepancy and safe drain under a complete frame remain
  open.
- No rotation or PPA.
- No consecutive validated frames or framerate measurement.
- The ISP is used only with its default pipeline (no AE/AWB/color tuning).
- A CSI `phy_rx` sample showing the HS clock bit (bit17) was seen only in diag6.

### RGB565 destination tail and UART timing — 2026-12-16

The opt-in camera probe seeds `[1843184, 1843200)` in the LCD edit buffer
before the existing PSRAM cache handoff to DMA. It compares each of those 16
bytes with the known pattern only after channel stop, register restoration,
and CPU-side cache sync. A set bit in `dma_tail_changed_mask` means that
byte differs from the pattern, starting at bit 0 for offset 1843184. No DMA
count, CSI setting, or frame-acceptance predicate was changed.

Three warm USB boots with live UART output showed bridge depth zero after DMA
completion and 961 after stream-off through the restore check. The guard
stopped the probe at `DMA_DRAINED`; the CPU did not inspect the tail. With
capture/teardown UART messages deferred until after the DMA stop check, two
boots of image SHA-256
`f977c19ba922c077c8c21ce146c3f4bb8d18749e9f21220359e19746d25b6e44`
showed zero depth at all five sampled checkpoints and passed the bridge
restore guard. Both read `STATUS0=0x383FF`, `STATUS1=0`, and
`dma_tail_changed_mask=0xFFFF`. All eight bytes beyond the counter-derived
extent of 1,843,192 changed. This proves modification at the end of the
destination on these runs, not that every line contains valid RGB565, that
`STATUS0` is universally count-minus-one, or that drain is generally safe.
Both frames were rejected with `capture_count=0`.

Build: `cmake --build build-p4-reset-probe --target maia_m0_image -j8`
passed on macOS. The focused host CTest selector
`tab5_camera_test|camera_raw8_frame_plan|mipi_owner|psram` passed 46/46.
For hardware, with the Tab5 rev. v1.3 connected via USB, run the installed
ESP-IDF tools environment's Python (only for flashing/serial capture):

```sh
"$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" -B \
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 \
  --image build-p4-reset-probe/maia_m0.bin \
  --out "../maia-rtos-recovery/tab5-camera-isp-rgb565-tail-$(date +%Y%m%d-%H%M%S)" \
  --capture-seconds 35 --boots 2 --marker MAIA_CAMERA_RAW8_FRAME_FAIL
```

In the repeated runs, the runner's `probe_pass=true` means the expected
**rejection** marker was seen, not that the camera passed. All five boots had
`fatal=false`; each runner verified restoration of the original app
(`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
Evidence: [initial run](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-tail-20261216/),
[live UART repeat](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-tail-20261216-repeat/),
and [deferred UART](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-tail-deferred-uart-20261216/).
Visual acceptance and orientation: **NOT RUN**. After accepting the frame
layout and adding the portrait transform, point the Tab5 at an asymmetric
target marked `TOPO` and verify on the LCD that the top mark and left/right
features agree with the physical scene.

### Interior RGB565 row telemetry — 2026-12-16

The follow-up image
`9c9c4cde0ec899c78790ec23073180890783a9340b46de0c7ef5c06ef888890e`
emitted one `camera.row` record for each index 0 through 719 in both Tab5
boots. Each boot had 720 distinct row CRC32 values, and every row's
byte-wise minimum differed from its maximum. The first/middle/last samples and
row statistics were logged only after DMA stop, register restoration, and
CPU-side cache synchronization.

Both boots still reported `STATUS0=0x383FF`, `dma_tail_changed_mask=0xFFFF`,
`capture_count=0`, and the expected `MAIA_CAMERA_RAW8_FRAME_FAIL` marker;
neither emitted the PASS marker. The runner reported no fatal error and
`restore_verified=true`, restoring the original app with SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Here `probe_pass=true` means the intended rejection marker and restoration
were observed; it is not camera-frame acceptance.

These are content measurements of the LCD edit buffer, not proof that the DMA
wrote every interior row: this run seeded only the 16-byte tail sentinel, so
unwritten interior bytes cannot be distinguished from pre-existing buffer
contents. The distinct CRCs and nonconstant byte ranges therefore do not
validate camera pixels, RGB565 channel/byte order, stride, or image orientation.
No frame was accepted, published, or inspected visually. The preserved logs
and report are in
[`tab5-camera-isp-rgb565-row-probe-20261216`](../../../maia-rtos-recovery/tab5-camera-isp-rgb565-row-probe-20261216/).
Environment: macOS host, Tab5 ESP32-P4 rev. v1.3 over USB-Serial/JTAG at
`/dev/cu.usbmodem1301`, `esptool.py` v4.12.0. The captured run records the
flash command
`esptool.py --chip esp32p4 --port /dev/cu.usbmodem1301 --after no_reset write_flash 0x10000 build-p4-reset-probe/maia_m0.bin`;
the runner performed two boots and restored the original application.

**Next:** add reversible interior row markers to establish write coverage,
then compare controlled output against the working reference. Keep the
count/geometry and bridge-drain gates unchanged.

### Visual diagnostic frame with full-buffer sentinel — 2026-12-16

The opt-in `MAIA_DIAGNOSTIC_CAMERA_VISUAL` build filled the whole 1280×720
RGB565 LCD edit buffer with magenta `0xF81F` before handing it to DMA. After
DMA stop, register restoration and cache synchronization, it counted the pixels
still equal to the sentinel. It then rotated the buffer in place with the
desktop mapping `(x,y) -> (1279-x)*720+y`, published the result, and suspended
terminal redraws for 25 s. This path returns failure and never increments
`capture_count`. Its log marker is
`MAIA_CAMERA_VISUAL_DIAGNOSTIC_SHOWN (not accepted)`.

The first image, `3ce1a2ea5ffcc66d76008dfdd8fe78923c6fbbd5fb96f9b3d75a26ae7017338d`, reported
`visual_sentinel_pixels=0` and `visual_sentinel_full_rows=0`. Its rotation
returned 0 because allocating a 115,200-byte bitmap in SRAM failed. The
second image,
`b1617edb2f4a6cdae04d8e3b477f65c05e625c15990aa1c92f094bde5744a5a2`, used
cycle-leader rotation without extra memory. Before flashing, an exact
permutation check of that rotation passed on the macOS host. The second image
again reported zero sentinel pixels and `visual_rotated=1`. Both runs still
reported `dma_completed_items=0x383FF` against `dma_expected_items=0x38400`,
plus `dma_tail_changed_mask=0xFFFF`. Both restored the original app
(`08cee753...`, `restore_verified=true`). The serial capture window ended
before the release marker.

**Coverage result:** none of the 921,600 pixel words remained equal to the
magenta sentinel. This strongly supports that the frame buffer was overwritten,
but cannot prove each pixel individually because a camera pixel can equal
`0xF81F`. The tail sweep below directly tests a smaller destination region with
two distinct patterns. The one-item count discrepancy remains unexplained.

**Owner visual observation (Tab5, room scene, the owner's face):** upright
orientation, no mirroring, and colors very close to the working reference app's
capture. The observation was brief and qualitative; no pixel-level comparison
was made.

Artifacts:
[`tab5-camera-visual-20261216-1`](../../../maia-rtos-recovery/tab5-camera-visual-20261216-1/)
and [`tab5-camera-visual-20261216-2`](../../../maia-rtos-recovery/tab5-camera-visual-20261216-2/).
Environment: macOS host, Tab5 ESP32-P4 rev. v1.3 on `/dev/cu.usbmodem1301`,
`run_f0_flash_probe.py` with one boot and a 60 s capture.

### 64-byte destination-tail sweep and teardown snapshots — 2026-12-17

The opt-in `MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP` path seeded the final 64 bytes
of the LCD edit buffer with a deterministic pattern, captured once, then
recorded each expected/observed byte after DMA shutdown and cache
synchronization. It also kept five snapshots in RAM and printed them only after
the timed capture path: immediately after the wait loop, after sensor
stream-off, after ISP stop, after bridge disable, and after the GDMA drain
check. Each snapshot includes tick, channel interrupt status, `STATUS0`,
FIFO remaining, `CHEN0`, `CHEN1`, and bridge flow.

Two separately built patterns were tested. Variant 1 used seed `0xD37630F8`;
63 of 64 observed bytes differed from the seeded values (offset `0x09` happened
to equal its sentinel). Variant 2 used seed `0x712FBA33`; all 64 differed.
Across the two runs, every offset differed from its seeded value in at least
one run. In particular, the final eight bytes differed in both runs:
`A4 19 84 19 84 19 84 19` and `E5 19 05 22 E5 19 E5 19`. The complete
byte-by-byte expected/observed records are in the preserved probe logs.

All five snapshots in both boots reported `STATUS0=0x383FF`,
`INTSTATUS0=0xA`, FIFO remaining `0`, and `BUF_FLOW_CTL=0x3C0`; the counter
did not change at the sampled teardown stages. `dma_drained=1`, the fail
marker appeared, and `capture_count=0`. `BUF_FLOW_CTL=0x3C0` represents the
previously observed zero bridge depth at these checkpoints, not a general
drain guarantee. These runs show that the tested tail bytes were overwritten
despite the status-derived extent ending eight bytes earlier; they do not
reconcile `STATUS0` semantics, prove every framebuffer byte valid, or justify
accepting frames or reusing the channel for another capture.

Images: variant 1 SHA-256
`eb70a15e8789af3fc38611decba7679bec0b2963bf78b533d9fd884d819b25bf`;
variant 2 SHA-256
`bfa94ea070bf5646b6d50b8e6db77239c3212a9c8c0aabdf46376f6208395250`.
Both hardware runner reports had `fatal=false`, `probe_pass=true` for the
expected rejection marker, and `restore_verified=true`; both restored the
original application SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
Artifacts:
[`variant 1`](../../../maia-rtos-recovery/tab5-camera-tail-sweep-v1-20261217/)
and
[`variant 2`](../../../maia-rtos-recovery/tab5-camera-tail-sweep-v2-20261217/).
Environment: macOS host, Tab5 ESP32-P4 rev. v1.3 over USB-Serial/JTAG at
`/dev/cu.usbmodem1301`; one boot per image, 120 s serial capture.

**Result:** the status register remained stable through these sampled teardown
points, while writes reached the final eight destination bytes. The mismatch
between reported count and observed destination remains open. No count,
geometry, bridge setting, or acceptance gate was changed.

### On-device SD frame verification and scene-tracking tail — 2026-12-17

**Build:** `MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME=ON`, `MAIA_DIAGNOSTIC_CAMERA_SD_FRAME=ON`
(`build-p4-reset-probe`), image SHA-256
`bad6fd00d166fdba08f7e9d6c2b5c8ecbf1dcbaf1bf12dd2ce01940d31e5185d`. Each run
used `run_f0_flash_probe.py --boots 1 --marker MAIA_CAMERA_SD_FRAME_`; the runner
restored the reference app (SHA-256 `08cee753…abc06`) and verified it after
every run, so the reference firmware booted between consecutive MaiaRTOS runs.

**Stimulus:** Tab5 fixed facing the local MCVS `stimulus.html` page in full
screen, HUD hidden; pattern switched by keyboard between runs.

**Procedure added to the probe:** before saving, every existing
`/sd/MCVS/frame_NNN.rgb565` is re-read on the device and its CRC-32 compared
with the `frame_NNN.crc` sidecar written at save time (`camera.sd_check`). The
new frame's full CRC-32 (all 1,843,200 bytes) is logged, the file is written
with `CREATE_NEW`, re-read byte by byte, then the sidecar is created. The last
68 pixels of the frame (64 last-row neighbours + the 4 pixels in the final
8 DMA bytes) are logged as RGB565 hex (`camera.tail_pixels`).

| Run (log under `maia-rtos-recovery/`) | Stimulus | Result |
|---|---|---|
| `camera-sdv-red-20261217` | red | sensor setup failed, stage 3, `sensor_bus_error=-4`, `sensor_writes=0`; no capture |
| `camera-sdv-red2-20261217` | red | `frame_002` CRC `10c7aa3d`, written = verified = `0x1C2000`, sidecar OK |
| `camera-sdv-blue-20261217` | blue | `frame_002` check **OK**; `frame_003` CRC `e5992e49` saved/verified |
| `camera-sdv-red3-20261217` | red | same stage-3 sensor failure; no capture |
| `camera-sdv-red4-20261217` | red | `frame_002` and `frame_003` checks **OK**; `frame_004` CRC `fcb87eb3` saved/verified |

**Overwritten earlier file:** on the device, `frame_000` and `frame_001`
(written in the two runs of 2026-12-17 15:56/15:58, before sidecars existed)
both read CRC-32 `3fc1be2b`, equal to the Mac copies. The blue run's MaiaRTOS
log had verified `frame_001` against the blue capture (row CRC mismatch 720/720
against the red log), and its directory timestamp read 1980-01-13 while
MaiaRTOS FatFs (`FF_FS_NORTC`) always stamps 2026-01-01. So `frame_001` was
rewritten after the MaiaRTOS run by another writer. Sidecar-protected frames
survived one or two reference-firmware boots unchanged; the
overwrite therefore coincides with the manual SD-to-pendrive copy, which has not
been reproduced.

**Tail tracking (mean RGB565 channel values; R,B 0–31, G 0–63):**

| Capture | 64 last-row neighbours | 4 tail pixels |
|---|---|---|
| red (`frame_002`) | (3.00, 5.92, 2.00) | (3.00, 5.75, 1.75) |
| blue (`frame_003`) | (1.72, 6.45, 4.73) | (2.00, 6.00, 4.00) |
| red (`frame_004`) | (3.00, 5.86, 1.94) | (3.00, 5.25, 2.00) |

Deltas: red→blue neighbours (−1.28, +0.53, +2.73), tail (−1.00, +0.25, +2.25);
blue→red neighbours (+1.28, −0.59, −2.79), tail (+1.00, −0.75, −2.00);
red→red control neighbours (0, −0.06, −0.06), tail (0, −0.50, +0.25).

**Interpretation:** in two opposite stimulus transitions, the final 8 bytes beyond the
`STATUS0`-derived extent changed in the same direction and similar magnitude as their
neighbours, and stayed near zero in the same-stimulus control. With the earlier
pattern sweeps, this is strong evidence that the DMA fills the last block with
scene data, i.e. `STATUS0=N-1` reports a complete frame. Limits: dark scene
(values 2–6 of 31/63), four pixels, three captures, one framing; full-frame
A×A/B×B statistics and a reference-firmware export are not done. Frame acceptance
remains closed. The stage-3 sensor-setup failure recurred in 2 of 5 boots
before the shared-I2C contention retry was added; see the follow-up evidence
below for diagnosis and post-fix hardware runs.

### SC2356 mode-table retry under shared-I2C contention — 2026-12-17

**Cause investigation:** the standby report's stage `3` is
`MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_WRITE`, after successful SC2356 ID
readback. In a five-boot diagnostic run before the fix, the one failure had
`sensor_id=0xEB52`, `sensor_writes=0`, `sensor_bus_error=-4`,
`sensor_mode_contentions=1`, and sampled SDA/SCL low (`sensor_mode_bus_lines=0`).
The four successful boots completed all 130 writes despite 29–31 concurrent
bus contentions. This points to transient shared-I2C software-lock contention,
not sensor identification or mode-table data; the old mode writer returned
immediately on BUSY.

**Change:** `maia_i2c_bus_write16_retry_contention()` retries only when the
shared software lock prevents a transaction from starting. It waits at most
20 one-tick intervals per attempt. Once the bus lock is acquired, every
wire-level result—including BUSY—is returned immediately, because a write
prefix may already have reached the sensor. The SC2356 mode-table path now uses
this bounded retry; raw bus APIs and their nonblocking behavior are unchanged.

**Post-fix hardware verification:** P4 diagnostic image SHA-256
`eadecb0750b8960f512b4ab1f34592ba1603ed7cfc72a25dbc708970bf45baf5`, flashed
with `tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301
--capture-seconds 120 --boots 5 --marker sensor_mode_lock_retries=`. All 5 boots
identified `0xEB52`, completed the 130-write mode sequence (`stage=6`,
`sensor_writes=0x82`, `sensor_bus_error=0`), and sampled both bus lines high.
The bus recorded 28–30 contention attempts per boot, but the new per-writer
retry counter was zero in all five runs. Thus the hardware run verifies five
successful mode applications under ordinary concurrent bus activity, but did
not itself exercise the retry branch; the host test exercises both lock retry
and no-retry on wire-level BUSY. The runner restored and verified the original
app (SHA-256 `08cee753…abc06`).

All five runs still emitted `MAIA_CAMERA_RAW8_FRAME_FAIL`: sensor setup is now
reliable in this sample, but the independent camera-frame acceptance gate
remains closed under UQ-031. The runner's `probe_pass=true` means only that the
requested serial marker was observed; it is not camera-frame acceptance.
The pre-fix and post-fix captures are preserved in
`maia-rtos-recovery/camera-i2c-origin-full-20261217/` and
`maia-rtos-recovery/camera-i2c-retry-final-20261217/`.

Build configuration and host regression commands:

```sh
cmake -S . -B build-p4-reset-probe \
  -DMAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_SD_FRAME=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_VISUAL=OFF \
  -DMAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP=OFF
cmake --build build-p4-reset-probe --target maia_m0_image -j8
cmake --build build --target i2c_bus_test sc2356_mode_test tab5_camera_test -j8
ctest --test-dir build -R 'tab5_camera_test|i2c_bus_test|sc2356_mode_test' \
  --output-on-failure
```

Result: P4 image structural validation passed; focused host tests passed 3/3.

### Green-ramp pixel packing check — 2026-12-17

The Tab5 faced the full-screen Maia Camera Validation Suite black-to-green
ramp (`G`, HUD hidden). The macOS host ran `run_f0_flash_probe.py` on
`/dev/cu.usbmodem1301` with the same diagnostic image as above (SHA-256
`eadecb0750b8960f512b4ab1f34592ba1603ed7cfc72a25dbc708970bf45baf5`),
`--boots 1 --capture-seconds 600 --marker
MAIA_CAMERA_SD_FRAME_SAVED`. The on-device export wrote and read back all
1,843,200 bytes of `/sd/MCVS/frame_020.rgb565` and wrote its `.crc` sidecar.
On the Mac, the copied frame's CRC-32 (`2f84e8cc`) matched both the sidecar and
the pre-write UART CRC. The runner verified restoration of the original app.
The earlier 120-second run left `frame_019` without a sidecar; the subsequent
boot found it with the CRC logged before that earlier write (`f45a72d2`).

Interpreting the copied buffer as 921,600 little-endian 16-bit words,
bit 0 was zero in 742,773 pixels and one in 178,827; bit 15 was always
zero. The mean green value in eight equal-width vertical bands under
RGB565 was 4.84, 5.57, 6.69, 7.98, 9.70, 10.85, 10.58, and 9.13 out of 63.
After normalizing each channel by its own range, green dominated all eight
bands in RGB565. In R5G5B5A1, blue dominated all eight, and the putative
alpha bit was not constant. This favors RGB565 for this capture and is
consistent with `ISP_CNTL=0x80002443` and the pinned ISP reference path
described above. The scene did not exercise bit 15, so this frame alone
cannot rule out a high-bit alpha layout.

Artifacts: [UART log and restore report](../../../maia-rtos-recovery/camera-green-ramp-20261217-1952/)
and [copied frame and sidecar](../../../maia-rtos-recovery/MCVS/).
This is one native stimulus capture, not a reference-firmware comparison or
a full DMA qualification. [UQ-031](OPEN_QUESTIONS.md#uq-031) remains open;
no frame acceptance or preview gate changed.

### Native shell wildcard copy from SD to USB — 2026-12-17

The shell already expanded wildcards, but `cp` treated the first two
expanded operands as source and destination. It now consumes the final
operand as the destination and joins source basenames to an existing
directory. Expansion retains valid argument pointers and rejects excess
matches instead of dropping the destination.

On macOS, `cmake --build build --target shell_expr_control_test -j6` and
`ctest --test-dir build -R '^shell_expr_control_test$' --output-on-failure`
passed (1/1). Cases cover 17 distinct copies, rejection of a nonexistent
multi-source destination, self-copy, single-file rename, and rejection
before copying when glob matches exceed the argument limit.

The native P4 image built with camera capture/SD export disabled passed
structural validation (SHA-256
`d0539daf7ed592496f3184ab723566450c5457a2a22092930b7b9a70318b1571`).
Via `run_f0_flash_probe.py` over Tab5 USB-Serial/JTAG
(`/dev/cu.usbmodem1301`), the shell created `a.jpeg` and `b.jpeg` in a fresh
SD directory, with distinct text payloads `RED\n` and `BLUE\n`. From that
directory, `cp *.jpeg /usb/cp807` reported 4 and 5 bytes copied; `cat` of
both USB files returned the expected payloads. The data were test fixtures,
not encoded JPEGs. The runner verified restoration of the original firmware.
See the [UART and restore logs](../../../maia-rtos-recovery/native-cp-usb-20261217-2115/).

### Native JPEG photo from SD to USB — 2026-12-17

A native baseline JPEG encoder (`services/jpeg_encoder.c`) was added: integer DCT, JFIF 4:2:0, T.81 Annex K tables with IJG quality scaling, and no heap or FPU. The host test `jpeg_encoder_test` passed. It decodes the fixtures with Pillow and a strict `djpeg`: bars at q85 reach 35.95 dB PSNR, solid colours 52.9 dB, and noise at q100 50.7 dB luma. It also rejects invalid arguments and writer failures.

The P4 image was built with `MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME=ON`, `MAIA_DIAGNOSTIC_CAMERA_SD_FRAME=OFF` and `MAIA_DIAGNOSTIC_CAMERA_JPEG=ON` (SHA-256 `caa79817f03a6a9cf12bc5f74b28a6298b1b3074dc58ca1a2d779e15ee5f9f8e`). It was run with `run_f0_flash_probe.py --marker MAIA_CAMERA_JPEG_USB_COPIED` on `/dev/cu.usbmodem1301`.

In one boot, the probe encoded the RGB565 frame and wrote `/sd/MCVS/photo_000.jpg` (`jpeg_bytes=0x17ccf`, CRC `0xaaf244d7`, readback CRC equal). It then waited for the USB mount and copied the file to `/usb/Temp/photo_000.jpg`; the USB readback also returned CRC `0xaaf244d7`. `jpeg_encode_us` was 5,507,689 µs, including SD writes. The runner restored and verified the reference application (SHA-256 `08cee753…`).

On macOS, the file from the pendrive had the same size and CRC and decoded as 1280×720 with `djpeg`. The owner saw the expected scene with a green cast. Channel means were R 54.7, G 101.6, B 63.5. Adjacent even/odd pixel differences were about 1.6, so there is no period-2 YUV-as-RGB pattern. Gray-world gains alone (R×1.857, B×1.600) yield a neutral image. The cast is therefore missing white balance/colour correction, not a pixel-format error. The reference build enables `CONFIG_ESP_IPA_AWB_GRAY_WORLD` and `CONFIG_ESP_IPA_CC_LINEAR` (`platforms/tab5/sdkconfig:2732-2743`).

The frame is still a diagnostic export: [UQ-031](OPEN_QUESTIONS.md#uq-031) remains open. Artifacts: [UART and restore logs](../../../maia-rtos-recovery/native-jpeg-usb-20261217-2128/).

### Native gray-world white balance for JPEG — 2026-12-17

Cause of the green cast: the native ISP runs with `ISP_CNTL=0x80002443`, so `ccm_en` (bit 8) is 0. Pinned ESP-IDF `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` `components/soc/esp32p4/register/soc/isp_struct.h` defines `ccm_en` at `ISP_CNTL[8]` and the 13-bit sign-magnitude CCM coefficients at `ISP_CCM_COEF0..5`. The reference IPA uses `CONFIG_ESP_IPA_AWB_GRAY_WORLD` and `CONFIG_ESP_IPA_CC_LINEAR`. No CCM register was written natively in this change.

A native gray-world estimator (`services/image_awb.c`) samples every 4th pixel in x and y, skips clipped and black pixels, and returns Q8 gains clamped to [0.25, 4.0]. `maia_jpeg_encode_rgb565_gain` applies the gains while reading pixels and leaves the DMA frame unmodified. Host tests `image_awb_test` and `jpeg_encoder_test` passed (2/2). The new `awb_q85` case decodes a green-cast grey encoded with gains as neutral grey at ≥38 dB. The tests also reject gains of 0 and above 4.0.

The P4 image (SHA-256 `34134639c99d8ec7f65cbb7f315e2a9104dd276a186143b26c9388da9b53b681`) ran twice:
- With the pendrive absent, it computed gains R `0x1dc`, B `0x19b` over 57,600 samples and saved `/sd/MCVS/photo_001.jpg`. It reported `MAIA_CAMERA_JPEG_USB_FAILED` (`state=no device`), as designed.
- With the pendrive inserted, it computed gains R `0x1d3` (1.82) and B `0x192` (1.57), wrote `/sd/MCVS/photo_002.jpg` and copied it to `/usb/Temp/photo_001.jpg`. Size was 129,338 bytes; SD, SD readback and USB readback CRCs were all `0x3fb4d074`. `jpeg_encode_us` was 5,894,666 µs.

The runner verified restoration of the reference application after both runs. On macOS, the pendrive file had the same size and CRC, `djpeg` succeeded, and it decoded as 1280×720 with channel means R 76.8, G 76.5, B 76.5. The owner reported natural colour, matching the FreeRTOS reference photo. [UQ-031](OPEN_QUESTIONS.md#uq-031) remains open. Artifacts: [no-USB run](../../../maia-rtos-recovery/native-jpeg-awb-20261217/) and [USB run](../../../maia-rtos-recovery/native-jpeg-awb-20261217-b/).

### Native CPU root clock 90 to 360 MHz — 2026-12-17

Finding: the native image ran at the second-stage bootloader clock. A JPEG timing probe measured 473,772,395 `mcycle` in 5,263,724 µs, about 90 cycles/µs. The reference app uses `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ=360` (preserved `platforms/tab5/sdkconfig:1336`).

Source (pinned ESP-IDF `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, Apache-2.0):
- `components/esp_hw_support/port/esp32p4/rtc_clk.c:206-277`:
  - the 360 MHz profile is CPLL 360 → CPU ÷1 = 360, MEM ÷2 = 180, SYS ÷1 = 180, APB ÷2 = 90, with the constraint MEM ≤ 200 MHz, APB ≤ 100 MHz;
  - upscaling writes dividers in the order APB, SYS, MEM, CPU, each followed by a bus update, and selects the source last.
- `components/hal/esp32p4/include/hal/clk_tree_ll.h:519-651`:
  - the update is `soc_clk_div_update` (`ROOT_CLK_CTRL0[4]`), then poll until it clears;
  - divider fields hold value−1; SYS divides MEM and APB divides SYS.
- `components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h:29-135`:
  - `ROOT_CLK_CTRL0..3` at `0x500E6000` + `0x4`/`0x8`/`0xC`/`0x10`;
  - CPU div [12:5], numerator [20:13], denominator [28:21];
  - MEM div [7:0], SYS div [31:24], APB div [23:16].
- `lp_clkrst_reg.h:662-669`: `HP_CLK_CTRL` at `0x50111040`, `hp_root_clk_src_sel` [1:0] with 1 = CPLL.

Native port (`soc/espressif/esp32p4/soc_cpu_clock.c`):
- The switch runs from `maia_soc_early_init` after console init, on core 0, with interrupts off and core 1 parked.
- It refuses to write unless the state is exactly CPLL with CPU ÷4, MEM/SYS/APB ÷1 and no fractional numerators.
- The register writes and the bounded update poll (100,000 reads) run from `.maia_flash_iram` (168 bytes, SRAM), because MEM_CLK clocks the flash cache. The low heap gives up 256 bytes for this.
- Host `cpu_clock_test` passed: boot, already-360, XTAL/RC_FAST source, fractional and other divider profiles.

Tab5 rev v1.3 results:
- Camera JPEG probe, SHA-256 `add2ea311431b4ed18a18cd78f5fd74b6b795368f8d2c14e190b0c0e51828221`:
  - `[CLK] cpu_switch result=0 src=0x1ffcfffd ctrl0=0x60->0x0 ctrl1=0x0->0x1 ctrl2=0x0->0x10000`;
  - `measured_cycles_per_us=359` (mcycle against SYSTIMER over 10 ms).
  - Null-sink 1280×720 encode: 1,227,159 µs, previously 5,263,724. AWB: 15,481 µs, previously 44,163. Encode plus SD write: 1,788,740 µs.
  - Core 1, KV, SDMMC, I2C, LCD, touch, audio, C6 SDIO, camera capture and USB copy all ran in the same boot. `/usb/Temp/photo_002.jpg` was 134,401 bytes with CRC `0x57e16183` on the SD, SD readback and USB readback.
- Default product, SHA-256 `736f39db9bc3aad4d7ec4b9ce4f30c1d5134c0c2f7c53f2e0b2e556a555111bb`:
  - same switch lines and 359 cycles/µs;
  - LCD, touch, module graphics, shell, audio chime and C6 link ready, no fatal within 90 s.
- The runner restored and verified the reference app after both runs.

Limits:
- No owner visual or touch inspection at 360 MHz yet. Desktop apps, Wi-Fi traffic and long-run thermal behaviour are not yet observed.
- Cycle-based delays still assume 400 cycles/µs (`soc_board_io.c`, `sdio_c6.c`, `sdmmc_boot.c`), so they now run about 1.1× the requested time instead of 4.4×. This shortened the SDMMC write-busy budget below the SD spec; it was corrected in [Fast JPEG DCT and SDMMC write-busy budget](#fast-jpeg-dct-and-sdmmc-write-busy-budget--2026-12-17).
- The DCDC/LDO voltage was not changed natively, matching the IDF `rtc_clk` path, which does not touch it.

Artifacts: [probe](../../../maia-rtos-recovery/native-cpu360-20261217/) and [product](../../../maia-rtos-recovery/native-cpu360-product-20261217/).

### Fast JPEG DCT and SDMMC write-busy budget — 2026-12-17

Encoder (`services/jpeg_encoder.c`):
- The 8×8 forward DCT keeps the same integer coefficients but factors the matrix product into even/odd butterflies, 22 instead of 64 multiplies per 1-D pass. Each output is the identical integer sum, so the bitstream is unchanged.
- Quantization uses `ceil(2^24/q)` reciprocals. A Python check confirmed it is exact for every q in 1..255 and every numerator < 65,793; DCT outputs are below 2^11.
- RGB565 to gained 8-bit conversion uses per-encode LUTs.
- Host check: all 7 `jpeg_encoder_tool` fixtures and an encode of the real capture `MCVS/frame_010.rgb565` (q85, gains 300/256/280) are byte-identical to the previous encoder (`frame_010` SHA-1 `4b7eaf4303c68d2cdc7214339d127c83c9dfc9bd`). `jpeg_encoder_test` passed.

Regression found on target:
- The first Tab5 run with the faster encoder (image SHA-256 `987a9fec93b9847152d10cef7417b45f50bc4d3d66539a043c7c56c56ff55f71`) failed with `jpeg_encode_result=-2` and `jpeg_sd_result=-10` (`MAIA_VFS_IO_ERROR`) after 360,195 µs.
- `boards/m5stack/tab5/sdmmc_boot.c` `wait_transfer_ready` polled CMD13 at most 100 times with `delay_us(1000)`. Delays count `mcycle` assuming 400 cycles/µs, so the budget was about 440 ms at the old 90 MHz clock and about 111 ms at 360 MHz.
- SD Physical Layer Simplified Specification, section 4.6.2.2, allows write busy up to 250 ms (SDHC) or 500 ms (SDXC). The budget is now `SDMMC_TRANSFER_READY_POLLS=500`.
- The SDMMC result code was not captured, so the timeout cause is inferred from the timing, not observed directly.
- Host `tab5_sdmmc_boot_test` now expects 500/501 CMD13 attempts; all 7 SDMMC/FatFs tests passed.
- The other cycle-delay budgets (SD ACMD41, C6 CMD5 and IO_READY) remain about 1.1 s or more at 360 MHz.

Tab5 rev v1.3 rerun (image SHA-256 `02750e615ab233729b6688f19598ef619e1e0ad652b087ebc4efee81323dbee0`, 359 cycles/µs):
- `/sd/MCVS/photo_006.jpg` was 133,990 bytes with CRC `0xf8c9e3ac`, identical on SD readback and on `/usb/Temp/photo_003.jpg` readback.
- Encode plus SD write took 1,066,000 µs (`0x104410`), previously 1,788,740.
- The reference app was restored and verified.

Artifacts: [failed run](../../../maia-rtos-recovery/native-jpeg-fastdct-20261217/) and [passing run](../../../maia-rtos-recovery/native-jpeg-fastdct-20261217-b/).

### Diagnostic MJPEG clip with 30 same-boot captures — 2026-12-18

- Build:
  - `cmake -S . -B build-p4-reset-probe -DMAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME=ON -DMAIA_DIAGNOSTIC_CAMERA_SD_FRAME=OFF -DMAIA_DIAGNOSTIC_CAMERA_JPEG=ON -DMAIA_DIAGNOSTIC_CAMERA_MJPEG=ON`, then `cmake --build build-p4-reset-probe --target maia_m0_image`;
  - image SHA-256 `41b8fb6c12664ddbd35c50b1a05e109dd05c4d8fcd60184faff6d08a2cfd48a1`, CPU at 360 MHz.
- Run: `run_f0_flash_probe.py --capture-seconds 150 --boots 1 --marker MAIA_CAMERA_MJPEG_USB_COPIED`, with a USB pendrive in the Tab5.
  - Result: marker true, fatal false, and the original app was restored with its SHA-256 verified (`08cee753…`).
- Capture reuse: all 30 sequential captures ran in one boot.
  - Each reported `dma_completed_items=0x383FF` (expected `0x38400`), `bytes=0x1C1FF8` and a distinct frame CRC (frame 0 `9A4CD6B0`, frame 1 `B510EB62`, …).
  - Each returned the diagnostic stage `0x10` after STOPSTATE.
  - AWB gains from frame 0: R `0x1DD`, B `0x195` (Q8).
- Clip:
  - `/sd/MCVS/clip_000.avi`, 30 frames, `mjpeg_file_bytes=0x79BEA` (498,666), equal to the SD readback length, CRC `0xE1A79E56`;
  - `/usb/Temp/clip_000.avi` has the same length and CRC;
  - measured `us_per_frame=0x10BB9F` (1,096,607 µs) and `encode_write_us_total=0x880C3A` (8.9 s for 30 frames).
- Mac validation of `/Volumes/SANDISK/Temp/clip_000.avi`:
  - CRC `e1a79e56`;
  - `ffprobe -count_frames` gave `mjpeg,640,360,1000000/1096607,32.898210,30`;
  - `ffmpeg -v error -f null` reported no errors;
  - frames 0/15/29 were inspected visually as a natural-colour scene.
**HOST-TESTED; HARDWARE-TESTED limited to natural completion.** The test-only
- Not established:
  - general frame acceptance (UQ-031: one trailing DMA item and the strict `MAIA_CAMERA_RAW8_FRAME_FAIL`);
  - continuous streaming without per-frame stream restart;

Host: `ctest -R "jpeg_encoder|sdmmc|fatfs|vfs"` passed 9/9. The product image (`build-p4-product`) builds.

Artifacts: [run](../../../maia-rtos-recovery/tab5-camera-mjpeg-20261218-1/).

### Continuous CSI stream reference and native port boundary — 2026-12-18

**SOURCE REVIEW ONLY.** No firmware, register configuration, camera stream or
DMA was changed or tested in this review.

- The preserved M5Stack `hal_camera.cpp` sets up two V4L2 buffers, queues both,
  starts the stream once, then repeatedly dequeues a completed buffer,
  processes it for display and queues it again.
- The pinned Espressif `esp_video` 0.7.0 CSI backend uses one controller queue
  item. Its `on_get_new_trans` callback selects a queued frame buffer (or the
  controller's backup buffer); on DMA completion, the driver selects and starts
  the next transfer before delivering the completed buffer to its callback.
- The application pattern is useful design evidence, not permission to link
  V4L2, ESP-IDF or FreeRTOS. The bundled `esp_video` source is Espressif MIT,
  commit `4cf66fe7aa60df51e6d858047651d089e44e6a2e`. The pinned ESP-IDF v5.4.2
  CSI controller source is Apache-2.0, commit
  `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`; its FreeRTOS queue, ISR and cache
  APIs must not become MaiaRTOS dependencies.
- Important boundary: the pinned controller computes
  `csi_transfer_size` from `h_res * v_res * input_bpp / 64`, while the frame
  buffer length is computed using output BPP. For RAW8-to-RGB565, do not
  transplant this transfer-size formula: its relation to the Tab5's observed
  `STATUS0`, tail writes and bridge drain remains part of UQ-031.
- The current native MJPEG diagnostic still performs a single-block capture
  and tears down sensor stream, ISP and bridge for each frame. Continuous
  stream scheduling, buffer ownership/backpressure, and cache handoff are
  **DESIGN / NOT HARDWARE-TESTED** under [UQ-032](OPEN_QUESTIONS.md#uq-032).

Primary source links:
[esp_video 0.7.0 CSI backend](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c),
[ESP-IDF v5.4.2 CSI controller](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c),
[M5Stack camera app in the preserved source](../../platforms/tab5/main/hal/components/hal_camera.cpp),
and [continuous capture example](../../platforms/tab5/components/esp_video/examples/capture_stream/main/capture_stream_main.c).

## Native mapped PSRAM window extended to 8 MiB — 2026-12-18

**HARDWARE-TESTED, LIMITED.** On the Tab5 ESP32-P4 revision 1.3, the protected
RAM-only probe mapped physical PSRAM `[0, 8 MiB)` at virtual
`[0x4B800000, 0x4C000000)` using 128 64-KiB MMU entries (slots 896–1023).
The ESP32-P4 TRM identifies cached external-RAM addresses
`0x48000000..0x4BFFFFFF` and explains MMU translation
([chip revision v1.3 TRM, pre-release v0.4, §9.3, Table 9.3-1, PDF p. 910](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=910)).
The pinned ESP-IDF v5.4.2 source defines the 64-KiB PSRAM page, 1024 MMU
entries, address range, and entry encoding
([`ext_mem_defs.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/ext_mem_defs.h),
[`mmu_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mmu_ll.h),
[`mmu_hal_map_region`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mmu_hal.c)).
These files are design references only; no ESP-IDF runtime or FreeRTOS code is
linked.

The probe wrote and reread all 2,097,152 words: `matched=00200000`,
expected/actual FNV-1a `465bfb4c`. It verified all 128 mapped entries
(`0xC00..0xC7F`) and restoration of the original MMU entries and selector;
the strict runner accepted every phase. The first 4 KiB saved through the
independent HEX command path was read back byte-exactly, restored, and reread.
The rest of the tested 8 MiB was intentionally overwritten and is **not**
restored; the RAM probe then reset to the preserved flash application. No flash
write occurred. Cache bootstrap is boot-global and is not undone by window stop.
The RAM ELF (37,772 bytes) SHA-256 is
`d80764141acaaf7345a21aea363c7f0fc66362e688c280e7c0aca74767c9eadc`; the
loaded ESP32-P4 image (24,704 bytes) SHA-256 is
`3ec433625a41512dc2ec324b7ca1c4f5c0e0547da8975322de6611e272e15589`.

The mapping operation ran in the existing warm, exclusive PSRAM probe at the
XTAL20 phase. The 8-MiB test is not a cold-start, full-32-MiB capacity,
throughput, DMA, concurrent-client, allocator, LCD, or camera-buffer
qualification. It does not resolve camera frame extent or bridge drain (UQ-031)
and does not implement continuous CSI ownership/rearm (UQ-032). See the
[audit](../audits/native-psram-window.md#8-mib-extension--2026-12-18) and
[sanitized UART capture](../audits/native-psram-window-8mib-hardware.txt).

## Active DW-GDMA stop on camera-assigned channel — 2026-12-19

Primary references: [ESP32-P4 chip revision v1.3 TRM, pre-release v0.4,
§5.5.7 pp.337–338](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
for in-flight non-suspended channel disable/drain behavior; pinned
[ESP-IDF v5.4.2 `dw_gdma_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h)
and [`dw_gdma_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
for CHEN/ABORT/status fields and the channel-disable write-enable strobe.
The [SRAM transfer audit](../audits/native-vdma-transfer.md) records the
TRM/source revision, owned-buffer and cache contract; no ESP-IDF runtime or
FreeRTOS code is linked into this probe.

On the Tab5 ESP32-P4 rev.1.3, the opt-in RAM probe ran contiguous 8-bit M2M on
Maia channel1 / DW-GDMA CH2 using the owned 66,048-byte NOLOAD SRAM reservation
and its non-cacheable alias. It observed active `CHEN0=0x2`, `ABORT=0`, and
progress before requesting disable. Three polls later, status was exactly
`CH_DISABLED=0x40000000`, `CHEN0=0`, `ABORT=0`. The destination held a correct
stable partial prefix of `0x430` (1,072) of 32,768 bytes; bad bytes/errors were
zero, source and guards remained intact, and sampled MIPI/other-channel state
and channel configuration were restored. Final CFG/channels/abort/FIFO/status/
common values were zero. Strict runner PASS. A read-only preflight initially
observed `INTSIGNAL_EN=0xFFFFFFFF`; the probe preserves its writable bits,
masks them while transferring, and verifies restoration.

This is hardware evidence for an active M2M stop on the camera-assigned
DW-GDMA channel only. It does not exercise CSI/ISP, the camera peripheral
handshake, frame extent, PHY/bridge shutdown, LCD coexistence or SMP. The
runner issued a hard reset toward the preserved flash application; desktop
behavior was not independently checked in this run. No flash/SD write occurred.
UQ-015/UQ-016/UQ-031 remain open. See the
[audit](../audits/native-vdma-camera-channel-stop.md) and
[sanitized capture](../audits/native-vdma-camera-channel-stop-hardware.txt).

## Native SDMMC cold-reset power and clock acquisition — 2026-12-19

Status: HOST-TESTED + HARDWARE-TESTED with emulated cold SD state; real
power-cycle boot NOT RUN yet.

Observed cold state (power-cycled Tab5 rev v1.3, `peek` from native shell,
`maia-rtos-recovery/native-full-install-20261219/cold-regs.txt`):
PMU `ext_ldo[4]` (VO4) control `0x501151D8=0x40200000`, analog
`0x501151DC=0xA0000000`; `HP_SYS_CLKRST+0x18=0x7C7F001F` (SDMMC sys clock
bit14 clear); `+0x34=0x00000401` (sdio_ls clock disabled); `+0x38=0`;
LP_AON `0x5011104C=0`. The warm state left by the FreeRTOS product had
VO4 `0x40204180`, `+0x34=0x01000401`, `+0x38=0x38929200`, so the native SD
guards (`MAIA_SDMMC_BOOT_POWER`) only passed after a warm reset.

Ported sequence (`boards/m5stack/tab5/sdmmc_boot.c:cold_acquire`), ESP-IDF
f5c3654a (v5.4.2):
1. `components/esp_hw_support/ldo/esp_ldo_regulator.c` + `hal/esp32p4/include/hal/ldo_ll.h`
   for VO4 at 3300 mV (`components/sdmmc/sd_pwr_ctrl/sd_pwr_ctrl_by_on_chip_ldo.c`,
   BSP `m5stack_tab5.c:575-640`): `ldo_ll_enable_ripple_suppression`
   (analog `en_vdet` bit26), `ldo_ll_set_owner` software (`force_tieh_sel`
   bit7=1, `tieh_sel` bits9-11=0), `tieh` bit14=1 (3.3 V rail bypass, so
   dref/mul are not reprogrammed), `xpd` bit8=1. Unit-to-index map
   `{0,3,1,4}` gives VO4 = `ext_ldo[4]` at PMU+0x1D8/0x1DC (`pmu_struct.h`).
2. `esp_driver_sdmmc/src/sdmmc_host.c:sdmmc_host_init` +
   `hal/esp32p4/include/hal/sdmmc_ll.h`: `sdmmc_ll_enable_bus_clock`
   (`soc_clk_ctrl1.reg_sdmmc_sys_clk_en`, +0x18 bit14),
   `sdmmc_ll_reset_register` (LP_AON `rst_en_sdmmc` bit28 pulse),
   `sdmmc_ll_select_clk_source` PLL160M + `reg_sdio_ls_clk_en`
   (+0x34 bits22-24 = `1<<24`), then `sdmmc_host_set_clk_div` before
   `sdmmc_host_reset`: the existing native `peri_clk_ctrl02` divider
   (`0x38929200`: edge l=9/h=4/n=9, drive edge 1, slf/drv/sam enables).

The acquisition runs only when VO4 and all host clock fields are exactly
in reset state; mixed state still fails the original guards (host test).

Negative finding: pulsing the reset and enabling the source with
`peri_clk_ctrl02=0` left the DW-MSHC CTRL reset bits set forever
(`error=-7, stage=3`); IDF ordering (divider before `sdmmc_host_reset`)
fixed it.

Hardware procedure (emulated cold SD only): boot native image, `poke`
`0x500E6034=0x401`, `0x500E6038=0`, `0x500E6018=0x7C7F001F`,
`0x501151D8=0x40200000`, RTS reset (preserves PMU/HP clock registers).
Result: `[F2] Native SDMMC block service ready`, `FatFs mounted`,
`ls /sd/apps` lists files, C6 `SDIO init=0` (C6 shares the host clock).
Display still fails `Native DSI CSI preparation` in cold state (separate
task). Commands: host `tab5_sdmmc_boot_test` and
`tab5_sdmmc_cmd8_fault_test` PASS.

## Native MIPI/GDMA and PSRAM cold-reset acquisition — 2026-12-19

Status: HARDWARE-TESTED with MIPI and VO2 left in reset state by the
preceding power-cycle; repeated warm (RTS) resets also HARDWARE-TESTED.
Full power-on boot replay via `bootlog` pending.

MIPI (`soc_display_native.c:display_native_cold_mipi`). Cold state from
`cold-regs.txt`: `HP_SYS_CLKRST+0x14=0xE6DF97FF` (bit13 `gdma_cpu_clk_en`
clear), `+0x18` bit5 (`gdma_sys_clk_en`) and MIPI sys bits 10-12 clear,
`peri_clk_ctrl03` MIPI phy bits clear, `hp_rst_en0` bits 21/26-29 clear.
The warm park+gate sequence (`soc_mipi_park.c`) instead requires an active
CSI path. Ported from ESP-IDF f5c3654a `hal/esp32p4/include/hal/dw_gdma_ll.h`
`dw_gdma_ll_enable_bus_clock` (soc_clk_ctrl0 bit13 + soc_clk_ctrl1 bit5)
and `dw_gdma_ll_reset_register` (hp_rst_en0 bit21 pulse); bit names from
`soc/esp32p4/register/soc/hp_sys_clkrst_struct.h`. DSI bridge, CSI host,
CSI bridge and ISP resets (bits 26-29) are then held, matching the state the
park+gate path produces. Runs only when every listed field is exactly in
reset state; read-back verified. Log `boot-cold-mipi.log`:
`Cold MIPI state: GDMA clock on, MIPI resets held`, `ST7121 physical reset
verified`, `DSI panel id=00FBA080`; it then stopped at `xtal20_start=-5`.

PSRAM (`soc_display_product.c:native_lcd_start`): the existing HOST-TESTED
`maia_esp32p4_psram_boot_initialize200` (VO2 1900 mV supply, MPLL 400 MHz,
calibration) is now the power-on path; `xtal20_start` is skipped after it.
Log `boot-cold-psram.log`: `psram_boot result=0 stage=7`, `cache_adopt`,
`x8_mode`, `fast_start(200)`, `window_start`, `window_sync` OK, LCD service,
touch, audio, SDMMC, FatFs and C6 SDIO ready.

Warm-reset selection: `boot20` reports `failed_guards=0x500`
(`VO2_ENABLED|DIVIDER_NOT_XTAL`) after firmware that left VO2 on and the
PSRAM clock select at `0x1000` (`peek 0x500E6030=0x0000D05D`). Exactly
those guards (VO2 required) select the warm path; `xtal20_start` keeps its
own exact checks (select `0x1000`, MSPI clock words `0x30103`). Negative
finding: requiring `failed_guards==VO2_ENABLED` alone rejected every warm
reset after a native cold boot (`Native LCD startup failed`). Log
`boot-warm-after-native.log`: `psram_boot_skipped 0x500`, `xtal20_start`
through `LCD service ready`; repeated once more with the same result.
Logs are in `maia-rtos-recovery/native-full-install-20261219/`.

## Native console without a USB host reader — 2026-12-19

Status: HARDWARE-TESTED (Tab5, ESP32-P4 rev v1.3, real power-on with
battery and USB removed ~10 s).

Finding: on a power-on boot with USB attached but no host process reading,
each console byte waited the full `MAIA_CONSOLE_SPIN_LIMIT`; the scheduler
started only at SYSTIMER ~77 s. Fix (`soc_console.c:legacy_putc`), ported
from ESP-IDF f5c3654a `esp_driver_usb_serial_jtag/src/usb_serial_jtag_vfs.c`
lines 148-170: after one full timeout the sink is marked stalled and later
bytes get a single attempt until the FIFO accepts data again. UART output
is unaffected.

Second finding: after that boot, USB RX worked but TX never resumed.
Registers read on the LCD: `EP1_CONF=0x00000000` (IN_EP_DATA_FREE=0),
`IN_EP1_ST=0x00000001`, `INT_RAW=0xB30E` (SOF, IN_TOKEN_REC_IN_EP1,
USB_BUS_RESET, DTR/RTS/line-coding changes). Writing `WR_DONE` (`poke
0x500D2004 0x1`) immediately restored TX. Per ESP-IDF
`hal/esp32p4/include/hal/usb_serial_jtag_ll.h:168-185`, WR_DONE makes the
buffer available to the host. `maia_serial_tx_usb_rearm` now writes WR_DONE
once per stalled/dropped USB byte when no bytes are uncommitted and
DATA_FREE is 0. Root cause of the stuck endpoint (bus reset vs.
uncommitted 64-byte packet) is not isolated.

Boot capture: the first 8 KiB of console output are kept in LP SRAM
`0x50109000` (`.maia_lp_bootlog`, outside RTC retain and ROM data per
ESP-IDF `ld/esp32p4/memory.ld.in:31-102`) and frozen on first `bootlog`.

Result after power-on (USB reconnected afterwards, no reader during boot):
banner in 1-2 s, chime <1 s, keyboard `help`/`ps` responsive; opening the
port gave `echo COLD_TX_OK` without reset. `bootlog` showed `Cold MIPI`,
`psram_boot stage=7`, LCD, touch, SDMMC, FatFs and C6 link ready
(`maia-rtos-recovery/native-full-install-20261219/bootlog-power-on.txt`).
Host: `serial_output_test` PASS (stall drop, recovery, WR_DONE re-arm,
boot-log freeze).

Console line arbitration (same date, HARDWARE-TESTED on warm RTS reset):
the power-on boot log showed the shell banner (core 1) interleaved byte by
byte with `[AUDIO]` (core 0), and the `msh>` prompt buried under later C6
messages, so the user had to press ENTER. `maia_console_putc` now gives a
task the console from the first byte of a line to its `\n`; a partial line
idle for 20 ticks is broken, the waiter's line printed, the partial line
(prompt plus typed text, 128 bytes max) reprinted before ownership returns.
ISR/IRQ-masked/pre-scheduler writers are not arbitrated and never wait;
waiters give up after 200 ticks. Line buffers use LP SRAM (boot log shrunk
to 7936 bytes). Result: banner lines intact, each async C6/chime line
followed by a fresh `msh> `; `help` (5304 bytes) and `echo ARB_OK` normal.
Host: `serial_output_test` covers prompt break/reprint, waiter released by
owner, active owner never broken, non-task writer never waits.
