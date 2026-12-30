# Implementation roadmap — gated milestones

**Do not skip gates.** Each milestone produces a short PR, tests, evidence and updated STATUS.md.

## MaiaRTOS 1.0.0 release sequence

**Owner decision, 2026-12-21.** Finish the native ESP32-P4 release on the
M5Stack Tab5 before resuming the [MaiaScript WASM experiment](MAIASCRIPT_WASM.md).
The sequence below guides release planning. The existing milestone gates
and [P4 checklist](CHECKLIST_P4_NO_FREERTOS.md) remain in effect.

| Release | Focus and evidence |
|---|---|
| [1.0.0-alpha](../releases/1.0.0-alpha.md) | Published native desktop baseline. |
| 1.0.0-alpha.2 | Start [F8 multimedia work](MULTIMEDIA_ACCELERATION.md) with a measured camera baseline, safe DMA buffer reuse and continuous capture tests on Tab5. |
| 1.0.0-alpha.3 and further alphas as needed | Integrate validated drivers and services, exercise the desktop and resolve remaining P4 issues. Record measured results and limits for each release. |
| 1.0.0-beta series | Stabilize the native API and exercise complete workflows, recovery and long-running workloads on hardware. |
| 1.0.0-rc series | Verify reproducible builds, regressions, release documentation and the P4 runtime dependency audit. |
| 1.0.0 final | Confirm F10 acceptance, including stability and functional equivalence on Tab5. |

**Owner decision, 2026-12-29.** Keep the [working camera baseline](MULTIMEDIA_ACCELERATION.md)
for 1.0.0. Further recording speed work, including 15 fps, is deferred.
The [MaiaScript UI inventory](MAIASCRIPT_LVGL.md) guides native LVGL integration.

## Engineering milestones

| Milestone | Scope | Gate |
|---|---|---|
| M0 | Toolchain, linker, image research, UART bare-metal | Actual UART banner on Tab5; no FreeRTOS linkage |
| M1 | Trap vector, timer, basic IRQ | Verified exception/interrupt logs |
| M2 | Single-core TCB, stacks, context switch, preemption | Repeated independent task preemption on hardware |
| M3 | Secondary core, IPI, per-core queues, atomics | Simultaneous SMP execution and contention stress |
| M4 | SRAM/PSRAM regions and allocator | Region, alignment, exhaustion and stress tests |
| M5 | Mutex, semaphore, queues, timers | Concurrent stress, timeout and wakeup tests |
| M6 | HAL and board drivers (SD, input, display) | Hardware-specific peripheral acceptance logs |
| M7 | Diagnostics, latency, robustness and release | Reproducible build, measured results, regression suite |
| M8 | After 1.0.0 final, optional external MaiaWASMVM integration | WASM app on MaiaRTOS without kernel changes |

## Future release — suspend and resume

**DESIGN, unscheduled.** Allow a user to suspend MaiaRTOS and return to
the same desktop session with open applications and unsaved edits intact.
Keep the current 1.0.0 release gates unchanged.

- Define a portable suspend and resume contract. Verify supported power
  states, memory retention and wake sources per board, starting with Tab5.
  Evaluate the power button and scheduled alarms as wake sources.
- Coordinate both cores and drivers before sleep. Finish pending storage
  writes and DMA transfers or defer suspension safely. Recover the active
  session if a driver cannot suspend.
- On wake, account for elapsed time, restore the display and input, and
  recheck removable media and the C6 connection before resuming their use.
- Measure idle and suspended current and wake latency. Test repeated cycles
  with unsaved notes, a running timer and a USB drive removed during sleep.

## Future optional POSIX subset — DESIGN

After the equivalent functional system runs without FreeRTOS, evaluate an
[optional minimal POSIX layer](POSIX_MINIMAL.md). Re-audit the APIs available at
that time; prefer adapters over existing public native services, with only small,
separately justified native extensions. This does not change the current driver
migration order or make full POSIX a v0.1 goal. No POSIX implementation is claimed.

## Milestone execution template
1. Research and record evidence.
2. Specify interface and invariants.
3. Implement minimum viable feature.
4. Add host tests where meaningful.
5. Run target tests; capture real logs.
6. Review failure cases and update status.
7. Request human approval before next milestone.

## Initial Antigravity scope
Only M0 research and build/toolchain scaffold. Do not implement scheduler, drivers or fake board support before hardware evidence.
