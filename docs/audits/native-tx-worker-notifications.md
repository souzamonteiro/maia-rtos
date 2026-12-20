# Notification-driven TX worker — 2026-11-11

Status: **HARDWARE-TESTED, LIMITED**, USB-Serial/JTAG on the ESP32-P4 rev v1.3.
Integrates the [native serial output](native-serial-output.md) with the
[kernel notifications](native-task-notifications.md). Optional service and
reference worker in the RAM diagnostic; it does not activate a hidden task nor
automatically migrate the complete desktop, which remains in the preserved FreeRTOS firmware.

## Production change and contract

- `maia_serial_output_write` publishes the record and statistics before notifying
  the owner, in the same local exclusion section. FULL/INVALID do not notify. It keeps
  the whole-record acceptance contract and the owner's permanent lifetime;
  notify cannot fail for that live owner. An owner that terminates/reuses the slot
  violates the contract, with no promise of recovery from that violation.
- New `maia_serial_output_wait()` is exclusive to the owner in a thread with IRQs
  enabled. Returns INVALID before init and PERM in the wrong context. If there is
  a record in the queue **or pending active bytes**, it returns OK immediately.
  Otherwise it enters the kernel's FOREVER wait, without polling or internal delay.
- A write between the empty check and the ECALL leaves a persistent notification;
  a write after blocking wakes the task. The bit is not cleared by the service.
  An old/coalesced notification may return OK without data: the owner always
  polls again and checks its predicate, without interpreting the event as a
  record count or delivery confirmation.
- The owner reserves its notification box for TX, or explicitly coordinates
  other uses. Init still does not create a task nor choose a scheduling policy.
  `poll` and the queue/statistics layouts remain compatible.
- **A busy FIFO is not an empty queue.** `wait()` returns immediately with pending
  bytes; using it as a peripheral readiness wait would cause polling.
  There is no TX IRQ tied to a wakeup in this increment. The reference worker uses
  `maia_task_wait_notification(1)` after BUSY: it wakes on a new record or a
  one-tick timeout and retries, preserving the offset. It does not sleep forever with
  pending data without a wakeup source.

Owner pattern (summarized flow; real errors must be handled by the caller):

```c
for (;;) {
    maia_status_t result = maia_serial_output_poll();
    if (result == MAIA_ERR_EMPTY) {
        /* OK only signals that it is time to check the queue again. */
        maia_serial_output_wait();
    } else if (result == MAIA_ERR_BUSY) {
        maia_task_wait_notification(1U); /* No TX IRQ, finite retry. */
    } else if (result != MAIA_OK) {
        /* Handle context/service error; do not retry blindly. */
        break;
    }
}
```

There is no change to the kernel/trap, MMIO, display configuration, module ABI,
parser/lexer/EBNF or functional ESP-IDF backend. Own code, with no import
of FreeRTOS source/header/runtime. Local exclusion remains single-core,
without cache/DMA barrier or SMP synchronization.

## Local and negative tests

Root suite **18/18 PASS**, ASan/UBSan TX + integer/FP notifications **3/3 PASS**,
public header strict C++98 PASS. The TX fixture keeps its register model
making calls to the driver/queue/service code; for the notify integration,
it models the task API and observes that the record/counters are already published
when the signal arrives. It does not execute real suspension on the host.

New cases: no signal on FULL/INVALID; mask preserved on ISR notification;
refusal of wait in the wrong context; enqueued work and an active record alone
do not enter a wait; old signal followed by a wait without signal; write injection
after the empty check and before consuming the notification, without losing the event.
The model records the point where it would block; the native target is what proves blocking.

Five isolated mutants are compiled and rejected: removing signaling;
signaling before publication; ignoring the active record; never waiting when
empty; using a periodic one-tick wait instead of FOREVER on the empty queue. No
mutant was sent to the device. The decoder rejects missing quiet periods,
finite retry, IRQ writer or trigger record, in addition to the
integrity/order checks of the previous TX profile. Incompatible profiles are rejected
before serial access/CMake build.

```sh
cmake -S . -B /tmp/maia-host-contracts-20261110
cmake --build /tmp/maia-host-contracts-20261110 -j4
ctest --test-dir /tmp/maia-host-contracts-20261110 --output-on-failure
cmake -S . -B /tmp/maia-host-contracts-sanitized-20261110 -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build /tmp/maia-host-contracts-sanitized-20261110 --target serial_output_test notification_integer_test notification_fp32_test -j4
ctest --test-dir /tmp/maia-host-contracts-sanitized-20261110 -R '^(serial_output_test|notification_integer_test|notification_fp32_test)$' --output-on-failure
```

## Evidence on the Tab5

GCC esp-14.2.0_20241119, RV32IMAC/ILP32, esptool4.12, RAM only. New profile
`MAIA_NATIVE_PROBE_SERIAL_TX_EVENT=ON`, with two producer tasks and a TX owner.
Before the first send, all block; during 20 timer IRQ observations,
the owner stays BLOCKED with `polls` and `run_ticks` unchanged. The timer only wakes the
producers; what wakes the owner is the publication by the service.

The two tasks publish the same 80 records of 48 bytes from the previous trial;
FULL and BUSY are still exercised and the host checks all bytes/order per
source. When finished, both producers return/EXITED and the owner blocks again
on the empty queue. Another 21 observations confirm stable `polls` and `run_ticks`.
The callback then publishes **one real record via write in IRQ context**, without
notifying the owner directly; the owner wakes and transmits `TX_EVENT_TRIGGER`.
The callback exists only in the diagnostic; it does not replace a USB readiness IRQ.

Actual capture in `native-probe-logs/tx-event-final.log`:

```text
TX_EVENT_TRIGGER
TX_SUM records=80 bytes=3840 errors=0
TX_HW irq=302 full=344 busy=313
TX_EVENT head=20 tail=21 idle=301
TX_WAIT empty=2 retry=313 timeout=240 irq_write=1
MAIA_NATIVE_PREEMPT_PASS
```

The payload summary excludes the 17-byte trigger and the five final report
records, all published by the service. Before the report, native
counters verify 81 accepted/completed records and 3857 bytes. The 240 timeouts
are busy-FIFO retries; the empty queue uses an indefinite wait. There is no synthetic
tick nor owner polling in the quiet periods. The exact window before the
ECALL is exercised in the local model; the target verifies the wakeup after
blocking and the real service/kernel integration, without claiming exhaustive reproduction of
interleavings. Idle ticks are not a power measurement or free-CPU percentage.

Regression of the previous TX profile, without using wait(): PASS, 80 records/3840 bytes,
260 IRQs, FULL=344, BUSY=239, errors=0. The new signal does not interrupt the old delay;
the pending event may coalesce without changing the transmission protocol. Post-link gates
pass in both profiles: project + libgcc, no foreign/unresolved symbols.
Old warnings about LOAD RWX and empty segments removed in the RAM ELF remain.

```sh
cmake -S . -B /tmp/maia-native-tx-event-20261111 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_SERIAL_TX_EVENT=ON
cmake --build /tmp/maia-native-tx-event-20261111 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-tx-event-20261111/maia_sched_probe_ram.elf
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --image /tmp/maia-native-tx-event-20261111/maia_sched_probe_ram.bin --log /tmp/maia-tx-event-hardware.log --serial-output-event
```

The runner confines the image to the existing SRAM window and resets in finally. Flash/SD
are not written. After the last reset, maia.py confirms shell, SciCalc
`2+3*4=14`, module output and active desktop. Logs alongside the report; ELFs/bins/
maps/cache/sources/scripts and SHA256 in the sibling directory
`../maia-rtos-recovery/native-tx-worker-notifications-20261111/`.
Primary references already recorded in [EVIDENCE](../hardware/EVIDENCE.md),
timer/trap/notification and TX sections; no new register/pinout fact.

## Limits and next step

No TX readiness IRQ, producer wait for space, teardown/rebind,
SMP, physical reconnection handling, revalidated physical UART or delivery ACK
on the host. Buffers and owner remain static until reset; a lifetime error is not
recovered. The polling API remains available for existing callers.

Files: TX service/header, CMake, local fixture, new RAM diagnostic, runner,
capture checks and evidence/status/handoff. No panel configuration
was changed. Next work: audit and preserve the initialization sequence
of the functional display, comparing sources/artifacts and dependencies, before porting
its driver. PSRAM/cache/DMA, reset/power and panel variants remain
risks of their own; USB success does not validate the display. POSIX remains DESIGN.
