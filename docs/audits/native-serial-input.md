# Native serial input with owner and queue — 2026-11-11

Status: **HARDWARE-TESTED, LIMITED** for USB-Serial/JTAG on the ESP32-P4 rev v1.3.
Increment following the [native queues](native-driver-queues.md). It separates
USB/UART reception from the keyboard/display and offers an optional service, without importing
SDK runtime. The complete desktop remains in the preserved FreeRTOS image;
this diagnostic is not a port of the shell/desktop nor does it replace that firmware.

## Implementation and contracts

- `soc_serial_rx.c` contains only non-blocking reading of USB-Serial/JTAG,
  followed by UART0 when USB is empty, using the same registers as the
  previous console. There are at most two availability queries and one FIFO
  read per call; token and FIFO access are under local IRQ exclusion.
- A stable non-null token reserves reception until reset, during initialization without
  concurrent readers. A wrong token returns -2 **without accessing MMIO**. NULL is
  the legacy reader only before the reservation. The reservation is an ownership discipline,
  not memory isolation or a security mechanism. No SMP or fair
  priority between sources: continuously active USB may postpone UART.
- `services/serial_input.c` keeps a static queue of **64 bytes** and associates
  reading with a READY task created before the scheduler starts, with IRQs
  disabled. It does not create a task or heap implicitly. The caller creates the task
  and defines its service frequency using the native APIs.
- Only that task may call `poll`, in thread context with IRQs
  enabled; each call moves up to **16 bytes**, without keyboard or display.
  A full queue returns FULL and does not consume another byte from the FIFO. EMPTY/OK/FULL and other
  errors are described in the header. There is no blocking wait nor wakeup by RX IRQ.
- The consumer uses `read`; EMPTY preserves the output byte. Read/statistics
  use the same local sections, also allowed in ISR on the same core.
  Publication to the queue and the received counter are atomic with each other. Statistics
  are coherent snapshots; uint32 counters wrap modularly.
- Initialization and reservation are permanent until reset. The owner task must not
  terminate nor have its slot reused while the service is active.
  Teardown/reassignment of owner and handle generation are left for another stage.
- The legacy console goes through the same driver. Before the reservation it keeps the
  serial/keyboard selection and display maintenance; afterwards it returns -1 without consuming input
  or calling keyboard/display. Whoever activates the service must use its read API;
  the shell is not converted automatically. Old signatures are preserved.
- TX is not changed nor made concurrent: it still requires serialized
  callers, including for display. The header no longer advertises the console
  as safe in panic/ISR; fatal traps already use their own bounded sink.

Direction: application -> service -> native driver/queue API -> SoC/architecture.
The low-level console does not depend on the service. The build adds the RX driver
to the common list of native targets; the service is included only in the new
opt-in diagnostic `MAIA_NATIVE_PROBE_SERIAL=ON` and in the tests. No TCB field, frame,
module ABI, parser/lexer/EBNF or external runtime source was changed.

## Local and negative tests

macOS arm64, C11, warnings-as-errors. Root CMake/CTest **15/15 PASS**.
ASan/UBSan serial service + queue **2/2 PASS**; new headers and console pass
strict C++98. The fixture uses the real service, driver and console wrapper code,
with register access modeled only for the host. It does not execute MMIO on the host.

Covers USB before UART, values 0/255, empty, legacy reader and keyboard before the
reservation; denial of the legacy path without MMIO/keyboard/display after it; initialization,
repetition and invalid owner; rejection of poll by another task/masked IRQ;
16-byte batches; full queue without extra read; resumption, order, statistics,
intact output on EMPTY and preservation of nested masks. Modeled task
objects/state and registers are not proof of execution on the target.

Four isolated mutants are compiled and rejected by the fixture: removing
owner-task validation; doubling the batch; reading the FIFO with a full queue;
allowing the legacy token after reservation. No mutant was sent to the device.
The runner also tests incomplete/repeated markers and short writes on the host;
the binary fixture is not sent before a complete diagnostic marker.

```sh
cmake -S . -B /tmp/maia-host-contracts-20261110
cmake --build /tmp/maia-host-contracts-20261110 -j4
ctest --test-dir /tmp/maia-host-contracts-20261110 --output-on-failure
cmake -S . -B /tmp/maia-host-contracts-sanitized-20261110 -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build /tmp/maia-host-contracts-sanitized-20261110 --target serial_input_test queue_atomic_test -j4
ctest --test-dir /tmp/maia-host-contracts-sanitized-20261110 -R '^(serial_input_test|queue_atomic_test)$' --output-on-failure
```

## Interactive test on the Tab5

GCC esp-14.2.0_20241119, RV32IMAC/ILP32, esptool 4.12. RAM only; SRAM window
validated before opening the port and reset in finally. The opt-in runner `--serial-input`
sends bytes 0..63 in blocks of 16, spaced 5ms apart, after `READY fill`. The owner task
polls and sleeps 1 tick; the consumer initially waits for the queue to reach 64 and
for the owner to observe FULL. After `READY drain`, the host sends bytes 64..255 at the same
cadence. The consumer checks each value, without CR/LF/NUL conversion, and sleeps
when empty; a third busy task measures concurrent progress.

Actual final result, `native-probe-logs/serial-final.log`:

```text
SERIAL received=256 published=256 full=1 polls=317 irq=317 heartbeat=22532623 errors=0
MAIA_NATIVE_PREEMPT_PASS
```

The consumer also verifies rejection of poll by the wrong task and reading through the
old console. Diagnostic-only stubs detect improper calls to
keyboard/display through the managed path; the timer's display stub remains
restricted to IRQ context. No tick is synthesized. The heartbeat counter indicates
progress of this workload, not minimum throughput or a fairness/latency guarantee.

First workload: same 256 correct bytes, FULL=1 and errors=0, but heartbeat=0;
result **FAIL** by the auxiliary progress criterion. An always-ready consumer
plus the high-priority producer waking every tick did not guarantee time
to the other task in this selection order. The consumer was adjusted to sleep
when empty/waiting to fill. This changes only the test; it does not add
a fair round-robin promise to the scheduler. Log and ELF of that first workload
are preserved; do not present it as PASS or as a serial integrity failure.

Regression with the service disabled: the previous queue profile passes **253 IRQs,
688 intact packets, errors=0**. Gate for both ELFs: project objects +
libgcc, no foreign/unresolved symbols. Pre-existing warnings about LOAD
RWX and empty segments removed from the RAM ELF remain.

```sh
cmake -S . -B /tmp/maia-native-serial-20261111 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_SERIAL=ON
cmake --build /tmp/maia-native-serial-20261111 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-serial-20261111/maia_sched_probe_ram.elf
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --image /tmp/maia-native-serial-20261111/maia_sched_probe_ram.bin --log /tmp/maia-serial-hardware-final.log --serial-input
```

Only the serial diagnostic uses `--serial-input`; do not send the sequence to the
shell/desktop. Other profiles cannot be combined with this workload. The real
`maia.py` interface confirmed shell, SciCalc `2+3*4=14`, module output and desktop after
the last reset. There was no flash/SD write. Logs in the directory above; ELF,
binary, map, configuration, sources/scripts and SHA256 in the sibling directory
`../maia-rtos-recovery/native-serial-input-20261111/`.

## Evidence and limitations

Primary references for the reused registers:
[EVIDENCE, serial input](../hardware/EVIDENCE.md). SDK reference headers
were only read; they are not includes/dependencies of the native build. The physical test
covers USB-Serial/JTAG. Physical UART was not revalidated; fallback/priority are
covered by the local model. Validate the BSP UART wiring before an external
trial; do not infer pinout from controller address macros.

A full queue prevents new reads by the service, but does not prevent overflow of the
hardware/host buffers if the source exceeds the service capacity. The trial
uses paced traffic; it does not certify lossless reception at an arbitrary rate.
No RX IRQ/deferred wakeup, SMP, cancellation, hot teardown, concurrent TX,
UART error handling, keyboard/touch merge, VFS or port of the complete shell.

Next small task: separate and define ownership of serial output, currently
coupled to UART/USB/display, before integrating multiple workers/apps. Native
blocking waits and keyboard/display/storage drivers remain as their own
increments. POSIX remains only a future project.
