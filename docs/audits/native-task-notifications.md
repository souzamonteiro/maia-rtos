# Native per-task wait and notification — 2026-11-11

Status: **HARDWARE-TESTED, LIMITED**, single core ESP32-P4 rev v1.3.
Increment following the [serial workers](native-serial-output.md): adds
event-driven blocking/wakeup, without delay loops, FreeRTOS or external runtime.
It does not automatically migrate drivers/desktop nor change the display configuration.
The complete functional firmware remains preserved in flash and uses FreeRTOS.

## API and protocol

- `maia_task_notify(id)` publishes an event to a live task, from boot/thread/ISR,
  preserving the local mask. An invalid/UNUSED/EXITED index returns INVALID.
  A task blocked in this wait becomes READY; a task sleeping in a delay is not
  woken early. Without an active wait, it retains a pending bit: repeated
  events coalesce, they do not form a counter. No payload or allocation.
- `maia_task_wait_notification(timeout_ticks)` requires a RUNNING thread with IRQs
  enabled; any other context returns PERM without executing ECALL. Returns OK on
  consuming an event, EMPTY if timeout=0 with nothing pending, TIMEOUT on finite
  expiration. `MAIA_TASK_WAIT_FOREVER=UINT32_MAX` never expires; the other positive
  values are a finite duration in ticks. There is no measured maximum latency bound.
- Consume/test/block are one transaction in the trap **after saving the context**,
  identified by a labeled ECALL, like delay/exit. A notification between the public
  validation and the ECALL stays pending and is consumed there: there is no lost-event
  window. The relative deadline is computed at the trap commit, not before it.
- Timeout and post use the same local exclusion; the first completion wins.
  A post that wakes a BLOCKED task does not also create a second pending event; another post
  after the wake is kept for the next wait. A post after timeout, before the task
  runs again, does not turn TIMEOUT into success: it stays separately pending.
- The result stays in the private TCB until selection. Only **after validating guards,
  alignment and the complete frame**, the selector writes the return value into a0/slot6 and clears
  the marker once. It does not change a0 of interrupts/ecalls without a pending wait.
  Layout/offsets of the integer/RV32F frame and module ABI remain the same.
- Expiration uses the modular uint64 comparison already used for delays; FOREVER has
  an explicit flag, it does not depend on a special numeric deadline. Blocked tasks are not
  READY candidates and do not accumulate run ticks while waiting.
  With no ready tasks, the private idle/WFI keeps working.
- notify does not yield implicitly: the READY task will be selected at the next
  scheduling point. A thread may yield explicitly; an IRQ handler needs the
  port's scheduling epilogue. The test uses the already supported real timer IRQ;
  this does not implement IRQ routing for all future drivers.
- State is cleared on slot initialization/reuse and on exit. IDs remain reusable
  indices; the caller must keep a live identity, without using stale IDs.
  There are no generation handles, cancellation, multi-object waits or SMP.

The notification signals a **predicate**, it does not replace a data queue. The producer
publishes data before notifying; the consumer drains/rechecks the predicate. Do not
use a coalescing event as a packet count. There is no cache/DMA barrier
nor buffer ownership transfer in this API. Mutexes, semaphores and their
waits still require their own contracts; they are not fixed by this patch.

## Implementation and references

Small changes to the private TCB/selector/tick in `kernel/ksched.c`, public/private
declarations, ECALL stub in `arch/riscv/trap_context.S` and port dispatch in
`soc_timer.c`. No new MMIO, pinout, clock, IRQ source or boot sequence.
The [context contracts](../architecture/RISCV_CONTEXT.md) and the
primary references already recorded in [EVIDENCE](../hardware/EVIDENCE.md) are used,
sections on local exclusion, CLIC/ECALL and timer. Original project code; no
FreeRTOS/ESP-IDF/Arduino header/implementation was copied or linked.

Publication/post/commit are O(1); the tick/selector scan remains limited to
16 slots. The frame update does not require copying the whole frame. This bounds
algorithmic work, it does not establish WCET or a real-time guarantee.
The host architecture fallback returns PERM and does not emulate native suspension;
fixtures exercise the private model and immediate returns, with that limitation.

## Local tests

macOS arm64, C11 with warnings-as-errors. Root suite **18/18 PASS**. Integer/FP32
notification and atomicity/idle fixtures under ASan/UBSan **4/4 PASS**. Public/private
headers pass strict C++98. Models cover:

- early posts/coalescing and injection at IRQ restoration between public
  validation and trap entry, without losing the notification;
- blocking, post before the deadline, timeout before the post, second post retained,
  EMPTY return and no result overwritten by a late notification;
- deadline crossing UINT64_MAX; FOREVER beyond UINT32_MAX and at uint64 wrap;
  the largest finite timeout does not expire early;
- delay not interrupted by notify, both blocked/idle, invalid IDs,
  exit/reuse without an old pending event and nested masks;
- context a0 without a pending return preserved, single delivery and refusal to
  write the return value into a frame with a corrupted guard.

Five source mutants are compiled in isolation and rejected: losing the pending
bit; overwriting the result on a late post; treating FOREVER as finite;
reapplying the return value on future selections; waking to SLEEPING instead of READY.
No mutant was sent to the device. Combining the notification workload with
another profile is rejected by CMake.

```sh
cmake -S . -B /tmp/maia-host-contracts-20261110
cmake --build /tmp/maia-host-contracts-20261110 -j4
ctest --test-dir /tmp/maia-host-contracts-20261110 --output-on-failure
cmake -S . -B /tmp/maia-host-contracts-sanitized-20261110 -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build /tmp/maia-host-contracts-sanitized-20261110 --target notification_integer_test notification_fp32_test scheduler_atomic_test scheduler_idle_test -j4
ctest --test-dir /tmp/maia-host-contracts-sanitized-20261110 -R '^(notification_integer_test|notification_fp32_test|scheduler_atomic_test|scheduler_idle_test)$' --output-on-failure
```

## Proof on the Tab5 and regressions

GCC esp-14.2.0_20241119, RV32IMAC/ILP32, esptool4.12. RAM only, same validated SRAM
window and automatic reset in finally. New profile
`MAIA_NATIVE_PROBE_NOTIFY=ON`: two tasks, no busy loop to wait for events.
One waits for posts from the IRQ/the other task, timeout and FOREVER over 40 rounds;
the controller also blocks. The display callback stub exists only
in the diagnostic to observe and post from a real timer IRQ; it does not configure
or drive the panel. No hardware tick/notification is synthesized.

The callback checks the IRQ stack SP/guard, rejection of wait in IRQ context and
stable `run_ticks` while the task is BLOCKED. The controller publishes two
posts under an external mask to require that both precede the worker's
return; the API does not promise atomicity across separate calls. The worker returns
normally at the end, and notify on its EXITED slot is rejected.

Actual final result in `native-probe-logs/notify-final.log`:

```text
NOTIFY rounds=40 waits=282 timeouts=80 isr_worker=80 isr_controller=41 thread_posts=80 errors=0
WAIT_HW irq=750 ecall=325 blocked_checks=520 idle_ticks=749 irq_perms=750
MAIA_NATIVE_PREEMPT_PASS
```

The 325 ecalls include waits, the controller's final delay and normal exit. They are not
750 wait traps inside the IRQ: those attempts returned PERM without ECALL.
Idle ticks indicate the selected context, not a power/latency measurement.

RV32F/mixed/lifecycle regression: 250 IRQs/ticks, 54,012 ecalls, 54,137 switches,
125 creates/returns/nesting checks, 4 slots, zero register/IRQ-stack errors,
MIL=0. Illegal16 fault: raw cause `0x30000002`, exact PC `0x4ff01402` from the ELF,
without improper resumption. The post-link gate passes in all: own objects + libgcc,
no foreign or unresolved symbols. Previous warnings about LOAD RWX and
empty segments removed from the RAM ELF remain.

```sh
cmake -S . -B /tmp/maia-native-notify-20261111 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_NATIVE_PROBE_NOTIFY=ON
cmake --build /tmp/maia-native-notify-20261111 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-notify-20261111/maia_sched_probe_ram.elf
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --image /tmp/maia-native-notify-20261111/maia_sched_probe_ram.bin --log /tmp/maia-notify-hardware-final.log
```

The first trial also passed; the final one adds the external mask on the pair of posts
to eliminate a timing assumption in the test. Logs/ELFs of both preserved.
An automatic permission review of the repetition expired before executing;
the single new attempt was approved and completed with PASS. There was no flash/SD.
After reset, maia.py confirms shell, SciCalc `2+3*4=14`, output and active desktop.
Artifacts/scripts/sources and SHA256 in the sibling directory
`../maia-rtos-recovery/native-task-notifications-20261111/`.

## Limits and next increment

No blocking mutex/priority inheritance, counting semaphore, waiter list,
SMP, cancellation, generic driver IRQs, new C++ runtime or complete port
of shell/desktop. There is no new fairness guarantee across priorities/latency.
No parser/lexer/EBNF, module ABI or display configuration was changed.
The display/PSRAM/cache/DMA/reset/panel difficulties remain a risk of their own;
do not reuse the success of these tests as validation of those sequences.

Next small increment: make the TX worker block on notification when
its queue is empty and notify after publishing a record; preserve the queue and
validate the window between draining and waiting. Waiting for a busy FIFO/peripheral IRQ
is another contract; do not replace it with an infinite wait without a wakeup source.
