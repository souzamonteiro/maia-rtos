# Native queues for the driver migration — 2026-11-11

Status: **HARDWARE-TESTED, LIMITED**. This increment fixes the native queue for
local concurrency between tasks and IRQ. It is a prerequisite for communication
between driver workers; it does not replace the ESP-IDF drivers nor make the current
desktop independent of FreeRTOS. The working firmware remains preserved in flash.

## Survey and choice of increment

Context references: [runtime audit](freertos-dependencies-2026-11-10.md),
[stack protection](native-stack-protection.md) and
[scheduler atomicity](native-scheduler-atomicity.md).

| Boundary examined | Situation and decision |
|---|---|
| Tasks, preemption, idle and stacks | Native foundations already have specific target tests; do not change the frame/context in this increment |
| `kernel/ksync.c`, queues | Copied payload and changed head/tail/count without exclusion. Fix before sharing driver events |
| `../maia-rtos-temp/kernel/ksync.c` | Same queue core without exclusion; recv_timeout uses repeated delay and is not an atomic wait. Do not transplant as a solution |
| Native mutexes and semaphores | Remain outside this fix; do not advertise their operations as safe because of the queues |
| Native console | USB/UART/keyboard and display are coupled; the USB output counter and consumers have no multiple-owner contract. Needs its own boundary/service |
| Timer/display | DMA maintenance callback is called by the trap and also by console polling. Ownership and execution of this maintenance require a separate audit before integrating display |
| Complete firmware | Keeps the direct/indirect dependencies recorded in the audit; no removal in that ELF is claimed here |

Reference reading, without copying/importing: the `queue.c` provided by the
owner at `/Users/roberto/esp-idf/FreeRTOS/FreeRTOS/Source/queue.c` protects
the copy/count operation in the task and ISR paths. The Maia fix uses
its own queue and the already validated local IRQ primitive; it does not implement the same
blocking services, wait lists or priority inheritance as FreeRTOS.

## Contract and changes

- `maia_queue_send`, `recv` and `count` preserve the previous MIE state;
  capacity check, complete copy and update of the indices/count
  belong to the same critical section. A nested call with IRQ already disabled does not
  re-enable interrupts. This serializes access only on the same core.
- No waiting, heap, blocking or transfer of payload ownership.
  Initialization/reinitialization requires an object without concurrent users.
  Object and storage must remain valid; accessing fields/storage
  directly during concurrent use violates the contract. Input/output buffers
  must not overlap the object or its storage and must be stable during the call.
- New explicit limit: **256 bytes per item**, to bound the amount copied
  with IRQs disabled. Use descriptors with a defined lifetime for larger data.
  This limit is not a maximum-latency measurement. The API and the struct layout
  are preserved; anyone who previously initialized larger items will receive INVALID.
- `init` also rejects capacity*size multiplication and address-end
  overflow; failure leaves the object intact. FULL/EMPTY do not change queue or payload.
  All consumers found outside platform dependencies use
  4-byte items (`boot_main`, MVP/complete shell and kernel fixture).
- There is no protection against another core, DMA or code that corrupts the fields.
  Do not add these queues to an SMP path without inter-core synchronization.

No new MMIO address. The exclusion basis is the MIE/CSRRC[I]/CSRRS[I] CSR
already documented in [EVIDENCE](../hardware/EVIDENCE.md), scheduler local-exclusion
section. There is no new claim about peripheral protocols.

## Local verification

macOS arm64, C11 with warnings-as-errors. Root Build/CTest: **14/14 PASS**.
ASan/UBSan: queue and kernel integer/FP fixtures, **3/3 PASS**. Public header
passes strict C++98. The fixture covers:

- 1,000 FIFO/wrap cycles with capacity 3 and 256-byte items;
- whole copy with IRQ disabled, protected snapshot and nested masks;
- IRQ producer modeled only at mask restoration;
- FULL/EMPTY, intact output, guards outside the storage and null arguments;
- item limit, multiplication/address-end overflow and init without mutation
  on error. The artificial overflow pointer is never dereferenced.

Local mutants, never sent to the device, are rejected: removing the local
mask, removing only the send protection, removing the item limit or the overflow
checks. These algorithm tests do not simulate simultaneous host execution
nor replace the preemption proof on the target.

Commands (from the root):

```sh
cmake -S . -B /tmp/maia-host-contracts-20261110
cmake --build /tmp/maia-host-contracts-20261110 -j4
ctest --test-dir /tmp/maia-host-contracts-20261110 --output-on-failure
cmake -S . -B /tmp/maia-host-contracts-sanitized-20261110 -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build /tmp/maia-host-contracts-sanitized-20261110 --target queue_atomic_test kernel_mvp_test kernel_fp_frame_test -j4
ctest --test-dir /tmp/maia-host-contracts-sanitized-20261110 -R '^(queue_atomic_test|kernel_mvp_test|kernel_fp_frame_test)$' --output-on-failure
c++ -std=c++98 -Wall -Wextra -Wpedantic -Werror -I include -x c++ -fsyntax-only include/maia/kernel.h
```

## Tab5 evidence and recovery

ESP32-P4 rev v1.3, GCC esp-14.2.0_20241119, RV32IMAC/ILP32, esptool 4.12.
Opt-in profile `MAIA_NATIVE_PROBE_QUEUE=ON`, without mixing other workloads. Uses
a 7-slot queue and 256-byte packets: source, sequence and 62 pattern words
verified. Two task producers make bursts of 3 attempts and
sleep for 3/4 ticks; one IRQ producer uses the real timer. The consumer drains and
verifies per-source order, integrity and counts before finishing.

The display-callback substitution exists **only in the diagnostic** to
exercise the real ISR context, check SP inside the IRQ stack and test that MIE is
preserved. It does not use the display driver nor claim that it was migrated. No
synthetic tick is injected; the production service will still need integration.

Final result, actual capture in `native-probe-logs/queue-final.log`:

```text
QUEUE irq=253 switches=276 errors=0 done=2
SOURCE id=0 sent=250 received=250 full=0
SOURCE id=1 sent=249 received=249 full=0
SOURCE id=2 sent=189 received=189 full=0
MAIA_NATIVE_PREEMPT_PASS
```

The total is 688 packets. The final profile did not provoke FULL on hardware; exhaustion
is covered by the local fixture. The first workload, with producers continuously
ready, finished without an integrity error, but failed the arbitrary floor of 20
sends per source (84/499/7 accepted). That was not a queue fairness guarantee.
The workload was adjusted to periodic bursts; that FAIL is preserved in
`native-probe-logs/queue-initial-workload.log`, without presenting it as PASS or
as a reproduction of corruption. The ELF of that first workload was not preserved;
the recovery artifacts correspond to the final workload.

```sh
cmake -S . -B /tmp/maia-native-queue-20261111 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_QUEUE=ON
cmake --build /tmp/maia-native-queue-20261111 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-queue-20261111/maia_sched_probe_ram.elf
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --image /tmp/maia-native-queue-20261111/maia_sched_probe_ram.bin --log /tmp/maia-queue-hardware-final.log
```

The post-link gate passes: project objects + libgcc, with no foreign
or unresolved symbols. Known warnings remain about LOAD RWX and empty segments
removed in the RAM ELF. The runner confines the image to the already validated SRAM
window and resets in finally; no command writes flash or SD.

After the reset, the `maia.py` interface confirmed a responsive shell, SciCalc
`2+3*4=14`, module output and active desktop. Capture:
`native-probe-logs/queue-desktop-restored.log`. ELF/bin/map/cache and increment
sources, logs, commands and SHA256 are preserved in the sibling directory
`../maia-rtos-recovery/native-driver-queues-20261111/`.

## Limits and next task

Not implemented: blocking waits/atomic timeout, wakeup/reschedule by
queue, SMP synchronization, priority inheritance and port of the complete drivers.
Existing mutexes/semaphores still require their own review; the waits from the
temporary tree are not a validated solution. There is no measured maximum latency nor
claim of POSIX conformance. No parser/EBNF, module ABI, SDK
source, working firmware or Tab5 platform configuration was changed.

Files of this unit: `kernel/ksync.c`, contract in `include/maia/kernel.h`,
CMake, local fixture, RAM diagnostic and evidence/status/handoff records.
Next small task: define the boundary and owner of native serial I/O,
separating USB/UART access from keyboard/display, and validate input passing
between service and task using the now-protected queue. Display/PSRAM/DMA,
storage and the other drivers remain in separate increments.
