# Working firmware checkpoint — 2026-11-10

Read this file on agent/model/context change. Follow root `AGENTS.md`, the
architecture and R-002. This checkpoint records evidence; it does not authorize
replacing the complete working system with a smaller demonstration.

Owner clarification (2026-11-10): changes to the MaiaScript/shell parser or
lexer must start from the owning EBNF and regenerate with the official
`tools/maiacc` compiler compiler. No handwritten syntax patches or direct edits
to generated output. Grammar locations and the mandatory rule are in AGENTS.md.
Inspection found a pre-existing `patch_parser_try.py` step in the MaiaScript
`make parser` recipe. Before the next regeneration, move that behavior into
the authoritative grammar/generator, preserving try/ternary behavior with tests.
This clarification changed no parser, grammar or generated artifact.

## Owner's objective and current trees

Continue MaiaRTOS toward an independent runtime without FreeRTOS underneath,
preserving the complete desktop, shell, MaiaScript compiler/apps and device
control interface. The owner requested a careful inventory before changes.

- Working tree: `/Volumes/External_SSD/Documentos/Projects/maia-rtos`.
- Experimental/reference tree: `../maia-rtos-temp`. Preserve its local changes.
- Known working source commit: `bf044d37e43c3b8db2011d6cbf81c9df2d2e1649`.
- Audit documents and an opt-in one-core driver experiment are tracked through
  checkpoints; inspect Git status afresh. The active device was restored to the
  preserved `bf044d3` application after the experiment.
- Recovery artifacts: `../maia-rtos-recovery/bf044d3-20261110/manifest.json`.
  These are copied build artifacts, not a full device flash/SD backup.

The working firmware uses ESP-IDF/FreeRTOS and is not yet compliant with R-002.
Its project-native kernel is a separate build, not a second running scheduler.
Do not claim that the current functional desktop is already an independent RTOS.

## Active camera-channel stop probe — 2026-12-19

The new RAM-only probe hardware-tested an active single-block SRAM M2M transfer
on Maia channel1 / DW-GDMA CH2. It observed `CHEN0=2`, requested disable, and
received `CH_DISABLED=0x40000000` after three polls; a stable partial prefix of
1,072/32,768 bytes, guards, sampled state and configuration restoration passed.
This is not CSI/ISP traffic or camera teardown. UQ-015/UQ-016/UQ-031 remain open.
See [audit and sanitized capture](audits/native-vdma-camera-channel-stop.md).

## Camera GDMA teardown gate — 2026-12-19

The test-only RAW8 path now waits for the camera-assigned GDMA stop condition
before disabling the CSI bridge or stopping/resetting ISP. A pre-existing
clean `DMA_DONE` or `CH_DISABLED` with idle channel/ABORT is terminal; after a
disable request, only `CH_DISABLED` with idle channel/ABORT passes. Timeout
returns before downstream shutdown, preserving quarantine. Host gate test and
P4 RAW8/JPEG/MJPEG diagnostic build pass. A protected Tab5 run exercised only
the natural-completion branch: 28 pre-stop samples had idle camera-channel
state, `dma_stop_requested=0`, and status `0xA`; 27 capture returns were logged
before the 35-second window ended during the next attempt. The active-stop
branch remains NOT RUN. The AVI was not finalized, its partial SD file was not
identified/cleaned, and USB export was not verified. The runner restored and
verified the original app. The CSI-host reset sequence and UQ-016/UQ-031 remain
open.
See [status](plans/STATUS.md#stop-gdma-antes-do-teardown-ispbridge--2026-12-19),
[source audit](audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19),
and [evidence](hardware/EVIDENCE.md#2026-12-19-protected-csiisp-run-natural-completion-only).

## Read next

1. [Current status](plans/STATUS.md).
2. [Detailed runtime audit and staged plan](audits/freertos-dependencies-2026-11-10.md).
3. [File/line inventory](audits/freertos-source-inventory-2026-11-10.tsv).
4. [Previous panel correction and hardware test](audits/maiascript-panel-text.md).
5. [First migration experiment, failures and restoration](audits/tab5-singlecore-stage-1-2026-11-10.md).
6. [CST ownership fix and successful device reproducer](audits/maiascript-cst-ownership-2026-11-10.md).
7. [Host contract build repair](audits/shell-host-contracts.md).
8. [Cross-core synchronization probe for lwIP prerequisites](audits/native-smp-sync-probe-2026-12-04.md).
8a. [Real lwIP core with Maia `sys_arch` on Tab5](audits/native-lwip-sys-arch-probe-2026-12-04.md).
9. Temporary checkout's `docs/AGENT_HANDOFF.md`, recovery audits and raw logs
   only as historical evidence of the experimental native console.

The temporary handoff describes the old failing flash image and the native
RAM-console experiment. The active device was subsequently restored and works.
Do not repeat that old image diagnosis as a description of the current device.
Do not copy the temporary CMake files that disable the working Tab5 build.
Do not transplant its platform API substitutions: that application was excluded
from its native build and is not a validated desktop port.

## What works and what was tested

The owner tested SciCalc/Alarm and confirmed the corrected panel appearance.
The preceding firmware test verified desktop shortcuts, `2+3*4=14`, powers,
domain error and timer firing/cancellation over serial. The shared rasterizer
now respects explicit newlines; no automatic-width wrapping API was added.

This audit reran MaiaScript tests (32/32), raster tests (PASS), and fresh builds
of current/temporary native and host targets. Current full host build FAILS on
shell test/header mismatch; current native build FAILS on `riscv_asm.hpp` include.
Temporary host tests pass 8/8 and its native console builds, but that is not
equivalence with the complete working system. Its prior `timer_irq=0`, display
stall and parked secondary core remain unresolved. No hardware was accessed in
this audit. Raw logs and the evidence collector are in the recovery `audit/` dir.

The subsequent one-core experiment compiled and passed SciCalc/Alarm and shell
background-job tests. It is NOT accepted as the default: on-device compilation
hits a mutex fault, and the same source also asserts in the preserved original
image. Initial compiler priority 5 also starved idle in the one-core profile;
the experimental priority was lowered, with watchdog retained. Do not equate
passing host compiler tests with successful compilation on the device.
The device was restored, test-created files removed, and SciCalc `2+3*4=14` plus
return to desktop verified over serial. Bootloader/partitions were not changed.
Experiment artifacts/logs live in the recovery `experiments/singlecore-20261110/`
directory. `MAIA_TAB5_SINGLECORE_DRIVERS` remains OFF by default.

Subsequent CST fix: target libstdc++ uses mutex-bearing shared control blocks.
Private temporary CST nodes now have one owner (`unique_ptr` storage) and borrowed
edges, removing per-CST-node mutexes. Public AST/Parser ABI, grammar/generated
parser and codegen remain unchanged. Normal host tests now include AST lifetime
after CST release, large/repeated parses and syntax-error recovery; ASan/UBSan
also pass. The same on-device 32-addition reproducer now compiles to a valid
680-byte module and returns 32. SciCalc/Alarm device regressions pass on the
one-core fixed image. Both profiles build; two-core execution and large on-device
compilation have not been retested. AST shared_ptr/runtime locks still remain.
The device was again restored to the original preserved image after this test;
the CST fix is in source/experimental artifacts, not the currently installed app.
Evidence: recovery `experiments/cst-ownership-20261110/` and the report above.

Latest host-contract step supersedes the old host-build failure: root build
and 5/5 CTest now pass, with real tool dependencies linked for full-shell
regressions. The diagnostic console adapter/fixtures were aligned to the
unchanged native v1 struct/values, with a separate validation helper; 2/2
ASan/UBSan and C++98 header checks pass. Default Tab5 build passes, no flash.
No lexer/parser/EBNF or shell command implementation changes. Full freestanding
shell/native-driver integration is still incomplete; do not equate host success
with a bootable native desktop.

## Next small implementation and constraints

**Camera (2026-12-16):** the native ISP/CSI/DMA path has reached block
completion on the Tab5, but a complete RGB565 frame is **not validated**.
The two earlier `MAIA_CAMERA_RAW8_FRAME_PASS` markers were based on the
framebuffer capacity and are superseded. The instrumented readback was
`BLOCK_TS=0x1C1FF`, `CTL0=0x221B14` (64-bit source width),
`STATUS0=0x383FF` (230,399 vs. 230,400 expected), `STATUS1=0`, and residual CSI
bridge depth 961. The fail-closed path rejected publication; the runner
restored and verified the original app. Track extent and safe bridge draining
in [UQ-031](hardware/OPEN_QUESTIONS.md#uq-031); see the
[hardware evidence](hardware/EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16)
and [boundary audit](audits/native-camera-csi-isp-boundary.md#measured-rgb565-dma-extent-and-bridge-depth--2026-12-16).
A 2026-12-16 opt-in visual diagnostic (`MAIA_DIAGNOSTIC_CAMERA_VISUAL`) found
no pixel word equal to the full-buffer sentinel after capture. This supports
overwrite but does not individually prove all pixels because a camera pixel
can equal the marker. The owner's brief view was upright, unmirrored and close
in color to the reference app. This is not acceptance.
[Evidence](hardware/EVIDENCE.md#visual-diagnostic-frame-with-full-buffer-sentinel--2026-12-16).
Do not change the transfer count heuristically or proceed to consecutive
frames/preview until UQ-031 passes.

The pinned CSI driver sets burst length 512 but does not program `DMABLK_SIZE`;
the Tab5 read it as `0x1FFF`, while `DMA_CFG_UPD_BY_BLK` remained zero. Two later
boots with staged, read-only depth samples stayed at zero through the guarded
teardown and passed the bridge-register restore check. The same builds still
read 230,399 items, rejected the short frame, and published nothing. An earlier
diagnostic variant observed depth 961; its logging timing differed, so the
depth discrepancy is not explained. TRM v1.3 defines `STATUS0` as the actual
source-width items transferred, but its `DMA_CFG_UPD_BY_BLK` polarity
contradicts the comment in the pinned ESP-IDF v5.4.2 register header. The
physical readback was zero and does not resolve that conflict. See the updated
UQ-031 evidence before changing transfer geometry or bridge behavior.

Other verified quirks:
- The SC2356 NACKs the `0x0100` stream write but latches it.
- A completed DMA block does not raise `CH_DISABLED`.

The [tail test](hardware/EVIDENCE.md#rgb565-destination-tail-and-uart-timing--2026-12-16)
changed all 16 marked bytes at the end of the buffer in two boots while
`STATUS0` still reported 230,399. With serial output deferred, these boots
passed the bridge restore guard; three live-output boots hit depth 961 and
did not inspect RAM. Neither configuration accepted a frame.

The [row probe](hardware/EVIDENCE.md#interior-rgb565-row-telemetry--2026-12-16)
then logged 720 contiguous rows with distinct CRCs and nonconstant byte ranges
in each of two boots. That measurement alone did not prove interior DMA
coverage because the run did not seed row markers. Both captures remained
rejected (`capture_count=0`); the runner verified restoration of the original
app.

The 2026-12-17 tail sweep applied two patterns to the final 64 bytes; every
offset changed from its pattern in at least one run, and the final eight
changed in both. Five snapshots per run kept `STATUS0=0x383FF`, FIFO remaining
zero and bridge flow `0x3C0` through the sampled teardown. Frames remained
rejected (`capture_count=0`) and the original app was restored.
[Evidence](hardware/EVIDENCE.md#64-byte-destination-tail-sweep-and-teardown-snapshots--2026-12-17).
Next: reconcile the count against destination writes and primary-source DMA
semantics, then qualify safe channel reuse separately. Keep the disputed bit,
geometry and fail-closed count gate unchanged; do not enable preview.
The same chip's DPI work already qualified raw `STATUS0=N-1` for byte-exact
SRAM copies ([audit](audits/native-dpi-dma-frame.md#counter-qualification-before-accepting-completion));
`0x383FF` therefore matches a full 230,400-item camera frame, pending a
camera-channel qualification. Host-tested scene tooling (no raw-frame export
yet): [Maia Camera Validation Suite](../tests/hardware/camera/README.md).
SC2356 mode-table writes retry only BUSY returned before acquiring the shared
software I2C lock, bounded to 20 one-tick waits per write. Wire-level failures
remain fatal and are never blindly retried, because a write prefix may have
reached the sensor. Five post-fix Tab5 boots completed all 130 mode writes with
28–30 overall bus contentions per boot; the per-writer retry counter stayed
zero, so the retry branch has host-test coverage but no direct hardware
execution yet. All camera frames were still rejected by UQ-031. See
[I2C contention evidence](hardware/EVIDENCE.md#sc2356-mode-table-retry-under-shared-i2c-contention--2026-12-17).

The recorded minimal compiler reproducer is fixed; do not repeat it as an
outstanding failure of the patched source. Full allocation-failure behavior and
large AST lock pressure still require separate validation. Continue toward a
separately verified native scheduling target: restore its build/test contracts,
then validate timer-driven preemption (not synthetic ticks/cooperative yields)
and FP context before integrating driver services. Reconcile shell tests with
the existing ABI and dependency reporting as supporting work. Preserve grammar, semantic
behavior, module ABI and the working desktop build. Do not change a public
contract merely to satisfy old test names. Keep experimental native targets
separate while hardware/driver equivalence is missing. The owner authorized
incremental implementation and device testing; report concrete results and risks.
The owner now requires commit + push after each completed unit, with descriptive
changes/tests/limitations and separate rollback points. No force-push or history
rewriting is authorized. Use Git history to identify the latest checkpoint.

Native migration must establish real timer preemption, floating-point context
and ABI support, memory/cache/DMA and synchronization before it can host the
same apps safely. Treat SMP separately. Never substitute a console-only result
for the requested desktop. A smaller source set passing a dependency guard is
not proof that omitted features have been ported.

## Existing device tools

Build/flash toolchain is `/Users/roberto/esp-idf`; device interaction is
`tools/maia-cli/maia.py`, port `/dev/cu.usbmodem1301`. The owner authorized build,
flash and interactive testing earlier. The CLI is for control/transfer; firmware
flashing uses ESP-IDF/esptool. This audit deliberately did not flash anything.

The device normally boots the desktop. Its shell is an integrated window:
Escape twice closes an app/window, `t` opens terminal, shell `exit` returns to
desktop, `g` opens SciCalc and `l` opens Alarm. Sending shell commands directly
to the desktop can trigger shortcuts. Prefer the existing
`tests/hardware/test_maia_apps.py` sequence; it sounds an alarm and verifies
serial results, not physical pixels/audio. Avoid simultaneous serial clients.
Use `PYTHONDONTWRITEBYTECODE=1` when importing the CLI: a pycache is tracked.
The desktop terminal accepts only 62 useful characters per input line. Pace
serial bursts to avoid its 63-character pending-key ring. The worker diagnostic
checks both constraints; the usual CLI push method expects an `msh>` prompt,
which the integrated desktop terminal does not emit.

Before any future device update, preserve the known working artifacts, verify
the proposed image's scope and retain a recovery path. Do not erase flash or SD
as a routine build/test step. Update this checkpoint with actual results.

## Latest native probe checkpoint

Read [native scheduler probe](audits/native-scheduler-probe.md) and captured logs.
Explicit target `maia_sched_probe_ram` now builds independently of the incomplete
full native shell. Host tests pass 6/6. Verified SYSTIMER base is **0x500E2000**,
not historical 0x500C6000 (I2S0); target-0 source is **53**, map offset **0xd4**.
After correcting both, real hardware delivers **one** IRQ and switches tasks,
then stalls with an enabled pending alarm. Zero ecalls/synchronous exceptions.
Do not claim working preemption. Next: measure CLIC CSR state across first
IRQ/context return and fix repeated delivery separately. Diagnostic ran in RAM
only and reset to preserved flash; no native image was flashed. No grammar edits.

## CLIC return correction — 2026-11-11 (supersedes one-IRQ stall above)

See [CLIC return report](audits/native-clic-return.md). Read-only study of the
owner's full FreeRTOS tree and silicon references led to an independently
authored one-bit fix: fresh task mcause must have INT=1 (`0xb8000000`) so mret
releases the active interrupt level when first selected inside an ISR. Previous
INT=0 frame left MIL=0x3f. Four corrected RAM runs: 250 IRQs/ticks, 251 switches,
both tasks progressing, zero ecalls/exceptions, MIL=0. No synthetic events.
Host 6/6 PASS and ASan/UBSan kernel PASS; negative old-frame test exits 52.
This is limited single-core integer-workload evidence, not full ABI/FP/SMP or
native desktop completion. Next: live integer-register and FP context tests.
No FreeRTOS code copied or linked into native target; no grammar changes.
After the final RAM reset, the preserved flash desktop was verified through
maia.py: shell echo, SciCalc 2+3*4=14, zero module exit and desktop left active.
Native test artifacts/manifest: `../maia-rtos-recovery/native-clic-return-20261111/`.

## Live integer context — 2026-11-11

The RAM probe now seeds x1/x4/x5–x31 with distinct task/register values and checks
them after interruptible busy windows, plus sp/gp snapshots and stack canary.
It reproduced **tp/x4 corruption after three IRQs** on `3f3bd80`. Saving/restoring
tp at byte124 (existing reserved final frame word) fixes it; frame remains 128 bytes.
Corrected workload reaches 250 real IRQs/251 switches, reg_errors=0, both tasks
progress, no ecalls/exceptions. Host 6/6/sanitized kernel pass. No TLS allocation,
FP/SMP or native desktop claim. See `audits/native-integer-context.md`.
Next small task: RV32F/FCSR context and consistent initialization/ABI tests.

## RV32F context — 2026-11-11 (supersedes FP-pending notes above)

See `audits/native-fp-context.md` and `architecture/RISCV_CONTEXT.md`. The private
shared frame layout selects 128-byte integer or 272-byte RV32F context. Independent
assembly saves all 32 FP registers and FCSR for enabled FS; fresh FP state is zero.
Two final FP RAM runs and integer regression each pass 250 IRQs/251 switches with
all sentinels intact, no ecalls/exceptions. Missing FP context and a temporary
FCSR-zero mutant both fail the hardware test. Host 7/7 and sanitized frame tests
2/2 pass. Diagnostic FP option `MAIA_NATIVE_PROBE_FP32=ON` uses RV32IMAFC/ILP32F.
Toolchain ASM flags now match C; use fresh build directories, old caches can
retain absent ASM flags and are rejected by layout FLEN guard.
No foreign code/runtime, parser edits or flash writes. No native desktop/SMP
completion. Next: mixed FS-Off/on and priority/yield/delay tests, plus fatal-trap
policy before driver integration. Preserve original flash/working desktop.
Final reset recovery was verified via maia.py: shell, SciCalc 2+3*4=14, module
exit0 and desktop active. Artifacts/checksums and FCSR mutant are preserved in
`../maia-rtos-recovery/native-fp-context-20261111/`.

## Mixed scheduling — 2026-11-11

See `audits/native-mixed-scheduling.md`. Mixed profile exposed INT=0 saved-ecall
frames restored from a timer ISR leaving MIL=0x3f. Saved task return frames now
normalize INT=1 while raw cause is passed separately for dispatch/statistics.
The mixed workload passes250 realIRQs,74947 ecalls,124 two-tick sleeps,125
high-priority yield checks and374 FS-Off checks, with register integrity/MIL0.
Host7/7, sanitized frame2/2 pass. Single-core SRAM scope; no flash/parser/imports.
Next authorized step is bounded fatal diagnostics/halt instead of unknown PC+4.

## Native fatal traps — 2026-11-11

Unknown PC+4 skipping is removed. Only enabled M-mode task ECALL resumes, with
alignment/overflow/lifecycle checks. Other exceptions/breakpoints/unknown IRQs
enter bounded USB fatal diagnostics + RAM record + WFI halt. No display/heap/lock
or scheduler in fatal sink. No alternate fault stack/double-fault recovery.
See `audits/native-fatal-traps.md`; do not infer native desktop/SMP completion.
Host 9/9, ASan/UBSan C fixtures 3/3 and C++98 headers pass. Hardware injected
illegal16/32 and C.EBREAK compare fatal PC against actual ELF symbol. Runner
requires both --expect-fatal-cause and --expect-fatal-pc; early armed serial
banner is optional, but if present must match. No diagnostic is flashed.
Next small task: scheduler operation atomicity/IRQ-state contract and idle path.
Final hardware: illegal16/illegal32/C.EBREAK fatal checks PASS at exact ELF PC;
mixed scheduler regression PASS (250 realIRQs,18142 ecalls,124 sleeps, MIL0).
After reset, shell/SciCalc 2+3*4=14/desktop verified. Artifacts+symbol metadata:
`../maia-rtos-recovery/native-fatal-traps-20261111/`. No flash/SD writes.

## Scheduler atomicity — 2026-11-11

See `audits/native-scheduler-atomicity.md`. Private local IRQ guards preserve
nesting; task/tick/stats snapshots coherent single-core. READY last; delay/exit
commit after frame save via dedicated ECALL labels. Raw yields remain supported.
Count is occupied slots including EXITED; reuse does not increase it. Init after
start BUSY; masked create after start PERM. No SMP claim. Host10/10, sanitized
fixtures3/3 and lifecycle hardware250 IRQs/125 transients pass.
Next in authorized order: fix no-ready behavior/internal idle, then stack bounds.
No native diagnostic flashed; functional desktop remains preserved on flash.

## Internal idle — 2026-11-11

See `audits/native-idle.md`. No-ready no longer revives blocked/exited apps.
Private idle owns 2048-byte stack, no public slot, MIE on/FS off/WFI; saved sp
is retained. current_id=-1 while idle; stats getter is coherent single-core.
Host 11/11 and ASan/UBSan fixtures 4/4 pass, revival mutant rejected. Hardware
all-sleeping/all-exited and empty boot each pass 150 real IRQs with no early wakes
or revived apps. Instrumented architecture idle wait hook observes state before
real WFI; no scheduling/tick substitution or power/timing claim.
Next in authorized order: stack protection/bounds before driver integration/SMP.
Final lifecycle regression after idle PASS (250 IRQs/125 transient tasks).
After reset, original flash shell/SciCalc 2+3*4=14/desktop verified. Exact recovery
artifacts/checksums: `../maia-rtos-recovery/native-idle-20261111/`.

## Stack protection — 2026-11-11

Read `audits/native-stack-protection.md` and updated context contract. Task/idle
guards, pre-save SP checks via mscratch, dedicated 4 KiB IRQ + 2 KiB emergency
stacks, and incoming-frame validation are implemented independently. Native
minimums now 304 integer/ 448 RV32F; guards/alignment consume caller-buffer space.
Seven RAM fault injections pass exact cause/PC/SP/reason and emergency-stack
checks, including SP=0 and in-range-too-small SP. Host 13/13, sanitizer 6/6 and
C++98 headers pass. No general memory isolation, SMP or double-fault guarantee.
Boot trap init must precede protected startup; mscratch is reserved to this port.
No parser/foreign runtime or flash writes. Next authorized order: native driver
services incrementally, keeping complete working desktop on preserved flash.

Final regressions PASS: lifecycle/FP and integer 250 real IRQs each; both idle
profiles 150 each; actual C IRQ-stack checks all pass. Three ordinary fatal
profiles preserve raw cause/exact ELF PC. Preserved flash shell, SciCalc
`2+3*4=14` and desktop verified after reset. Logs and exact recovery artifacts:
`../maia-rtos-recovery/native-stack-protection-20261111/` (SHA256SUMS).

## Future POSIX intent — 2026-11-11

Owner requested [a documented future minimal POSIX layer](plans/POSIX_MINIMAL.md),
with minimal changes to the native system available when that stage starts.
Re-audit then; use optional adapters over public native APIs, preserve ABI and
existing apps, isolate necessary native primitives in small tested commits.
DESIGN only, no POSIX implementation or PSE51 conformance claim. This request
records future scope and does not replace the next native-driver migration task.

## Driver communication prerequisite: native queues — 2026-11-11

Read [native driver queue audit/evidence](audits/native-driver-queues.md).
Queue send/recv/count now mask local IRQs around the complete copy/index update,
preserving nesting; init requires quiescence and rejects overflow/items >256B.
Existing struct layout/signatures unchanged. No SMP, blocking wait or wakeup.
Mutex/semaphore implementations are NOT covered by this queue fix. Do not
transplant the temporary checkout's delay-loop waits as atomic blocking waits.
Host 14/14, sanitizer queue/kernel fixtures 3/3 and C++98 header checks pass.
Actual Tab5 RAM burst workload: 253 IRQs, 688 packets, zero errors; raw logs also
retain an initial test-floor failure, not a corruption reproduction. Diagnostic
ISR producer replaces only its test display callback, not a production driver.
Desktop/shell/SciCalc 14 restored after reset; final artifacts/checksums in
`../maia-rtos-recovery/native-driver-queues-20261111/`. Legacy flash still uses
FreeRTOS. Next: separate native serial I/O ownership from keyboard/display and
integrate queue-backed input service; keep hardware drivers and blocking waits
as separate verified increments. Future POSIX remains DESIGN only.

## Managed native serial input — 2026-11-11

Read [serial input audit/evidence](audits/native-serial-input.md). Raw USB/UART
RX is now in soc_serial_rx.c, independent of keyboard/display. Optional service
binds one READY task in boot (IRQs off), reserves port until reset, and moves
at most 16 bytes/poll into a static 64-byte native queue. Owner cannot exit or
reuse its slot; teardown is not implemented. Wrong-task/masked poll is rejected;
legacy console returns -1 without I/O after claim. Service callers use read API;
this does not automatically migrate shell or provide blocking waits/RX IRQ wakeup.
Host 15/15, sanitizer service/queue 2/2, headers and four mutants pass. Real USB
0..255 test PASS with full queue, 317 IRQs, auxiliary progress and no errors;
initial auxiliary-progress FAIL is preserved separately. Service-off queue
regression passes. USB tested, physical UART fallback not revalidated, no SMP.
Recovery artifacts: `../maia-rtos-recovery/native-serial-input-20261111/`.
Preserved flash shell/SciCalc/desktop verified after reset; complete firmware
still uses FreeRTOS. Next: separate/serialize serial TX before multiple worker
writers; other drivers/blocking primitives remain separate. No parser changes.

## Managed native serial output — 2026-11-11

Read [serial output audit/evidence](audits/native-serial-output.md). Optional TX
service binds a boot-created owner until reset, queues up to 8 records (1..64B)
plus one active record, and makes at most 16 byte attempts/poll. Multiple writers
use whole-record write; FULL does not accept a prefix, BUSY preserves offset.
TX is raw to one selected USB/UART sink, no display. Legacy console writes are
suppressed after claim; convert callers to the status-returning service API.
Fatal diagnostics bypass this queue deliberately. TX/RX reservations independent.
No task/heap creation, teardown, blocking wait, SMP or host-delivery ACK.
Host 16/16, sanitizer 3/3, C++98 headers and five mutants pass; actual USB 80 records/
3840 bytes, 260 IRQs, FULL=344, BUSY=239, errors=0. RX regression passes 256 bytes/305 IRQs.
Desktop/shell/SciCalc restored after RAM reset. Exact artifacts/checksums:
`../maia-rtos-recovery/native-serial-output-20261111/`. First TX pass also retained;
final adds real BUSY observation. Legacy complete firmware still uses FreeRTOS.
Next: atomic native worker waits/wakeups, auditing semaphore/mutex contracts
separately and avoiding temporary-tree delay-loop waits. No grammar changes;
future POSIX remains DESIGN only.

## Native notification waits — 2026-11-11

Read [task notification contract/evidence](audits/native-task-notifications.md).
Public notify(id) is single-core ISR-safe/coalescing; wait(timeout) is thread-only
with IRQs enabled. Check/consume/block occurs in labeled ECALL after context save.
First timeout/post wins; late notification is pending for next wait. Completion
is stored in TCB and installed in a0 once only after saved-frame validation.
FOREVER=UINT32_MAX is untimed; timeout0 returns EMPTY. Notify marks READY, no
implicit yield; slots reusable, caller must keep valid task identity. No SMP,
counted semaphore, mutex/PI, cancellation or general driver IRQ routing.
Host 18/18, sanitizer 4/4, C++98 headers and five mutants pass. Native 40 rounds/
282 waits/80 timeouts/750 real IRQs/errors=0; blocked run_ticks stay stable, idle
runs, invalid IRQ waits generate no ECALL. FP/lifecycle and fatal-PC regressions
pass. Preserved flash shell/SciCalc/desktop verified after reset. Exact artifacts:
`../maia-rtos-recovery/native-task-notifications-20261111/`.
Next: make TX worker wait on empty and notify after enqueue, preserving predicate
ordering; FIFO BUSY still needs finite retry or a real IRQ wake source. Display
configuration remains untouched and requires its own hardware audit. POSIX stays
DESIGN; full desktop firmware is still FreeRTOS-dependent. No grammar changes.

## Notification-driven TX worker — 2026-11-11

Read [TX worker contract/evidence](audits/native-tx-worker-notifications.md).
write now notifies the dedicated owner after successful whole-record publication,
under local exclusion; FULL/INVALID do not signal. New serial_output_wait is
owner-thread/IRQs-on only; queued OR active pending bytes prevent blocking.
Empty -> FOREVER notification wait, with sticky event covering pre-ECALL gap.
Always recheck predicate (stale/coalesced hints). Owner reserves/coordinates
its mailbox; lifetime until reset remains required. BUSY requires finite retry
until a real peripheral wake source exists, never indefinite wait with pending TX.
Native event profile is opt-in, no hidden task creation or default firmware switch.
Host 18/18, sanitizer 3/3, header and five mutants pass. Target 80 payload records,
302 IRQs, stable polls/run_ticks over head20/tail21, and actual IRQ enqueue wakes
owner; 240 finite retry timeouts, errors=0. Old polling TX regression passes.
Desktop/shell/SciCalc restored. Artifacts/checksums:
`../maia-rtos-recovery/native-tx-worker-notifications-20261111/`.
Next: audit and preserve display initialization/power/panel/DMA/cache facts before
porting that driver. Config remains untouched; USB results are not display proof.
No parser changes; POSIX remains DESIGN and full desktop is still FreeRTOS-based.

## Display baseline audit — 2026-11-11

Read [display baseline audit](audits/display-baseline-audit.md) and its pinned
manifest. Documentation/evidence only: no native driver or firmware change.
Preserved flash boot selects ST7121 via touch firmware1; later ST7123 log is
generic. Active config is 70 MHz DPI/965 Mbps lane, not native 80/960. All30
ST7121 table entries match, but extra delays differ. PSRAM startup/ownership,
cache/DMA, safe reset, error propagation and memory reservations remain open.
Native Cache_WriteBack_All address/signature/0x30 match pinned ROM references;
policy/safety still need validation. Configured legacy L2 cache line is128B.
Retained panel drivers are required; discarded LVGL must not be grouped with them.
Recovery: `../maia-rtos-recovery/display-baseline-audit-20261111/`. Known baseline
artifacts rehashed/copied; current build/bin is a different experimental image.
Boot captured and maia.py shell/SciCalc14/desktop reverified. Native display
NOT RUN; complete desktop remains FreeRTOS-dependent, POSIX remains DESIGN.
Next: bounded system-I2C identification API/probe, read-only touch firmware
transaction, explicit timeout/missing-device tests; no LDO/reset/DMA yet.

## Native boot-only touch identification — 2026-11-11

Read [native touch transport/evidence](audits/native-touch-identify.md). New
independent GPIO register-read engine has explicit NACK/TIMEOUT/BUSY, full high
hold after stretching, bounded waits and output commit after successful STOP.
Boot-exclusive core0/IRQs-off SoC backend uses SYSTIMER, not presumed CPU MHz;
caller must ensure pre-scheduler pin/timer ownership. No runtime locking/teardown.
Tab5 status0/4 permits read-only firmware ID; other states return BUSY, unknown
firmware is preserved without panel fallback. No production driver is replaced.
Host19/19, sanitizer fixture, C++98 headers, six negative mutants and invalid
profile rejection PASS. Target warm-reset RAM probe reads status4/firmware1
16 times plus recovery read, actual0x56 NACK, sampled-SCL injection TIMEOUT,
errors0. Initial too-strict Normal-only gate failures are retained. Physical
stuck-wire/frozen-timer/cold-panel tests NOT RUN. No power/reset/DMA/flash/SD writes.
Legacy shell/SciCalc14/desktop verified after final reset. Artifacts/manifest:
`../maia-rtos-recovery/native-touch-identify-20261111/`. User's local Tab5 PDF
and Sitronix protocol now pin the inspected pages; see EVIDENCE. Full firmware
still uses FreeRTOS; POSIX DESIGN. Next: checked bounded expander-register access
and safe bit-preserving reset/power contract, separately from memory/display DMA.

## Native expander configuration port — 2026-11-11

Owner permits open-source driver adaptation/porting (M5Stack, ESP-IDF, owner
code and portable drivers found in FreeRTOS); zero underlying FreeRTOS remains
mandatory. AGENTS.md supersedes its prior blanket copying prohibition, requiring
license/attribution and native dependencies. Read [expander port](audits/native-expander-port.md).
M5Unified configuration/bit-update model ported to C over bounded native I2C;
MIT notice/source revision retained. New read8 repeated START/write8 transport,
restricted config register set, mask-preserving update, no-op and full readback
VERIFY error. Exclusive pre-scheduler ownership only; no retries/rollback/locks.
Host20/20, two sanitizer fixtures, C++98 header and five mutants PASS. Actual
RAM probe: banks43/44 accept identical OUT05 writes, five config bytes unchanged
over16 rounds each; touch16 reads firmware1, actual absent-write NACK, errors0.
Changed reset/power bits are NOT tested. Original flash shell/SciCalc14/desktop
verified after reset. Artifacts: `../maia-rtos-recovery/native-expander-port-20261111/`.
No flash/SD write; full desktop still depends on FreeRTOS. Next: checked board
reset sequence with safe LCD input/pull-up release and explicit partial-failure
contract, separately from LDO/DSI/PSRAM/DMA. POSIX remains DESIGN.

## Native LCD/touch reset — 2026-11-11

Read [native panel reset port](audits/native-panel-reset.md). ST712x-only checked
bank43 P4/P5 sequence ports functional BSP100/100ms waits, cross-checked with
M5Stack input/pull-up LCD release. Apache-2.0 Espressif notice/license retained;
all dependencies are native, no FreeRTOS/SDK runtime. Snapshot, masked updates,
full verification and report last completed stage; error stops, no compensating
writes/retry/rollback. Caller exclusively owns boot bus/pins, stable supplies,
GPIO23 input and inactive display/DMA. Bounded pauses use SYSTIMER, not CPU MHz.
Host21/21, sanitizer fixture, C++98, six mutants, profile-negative PASS. Target
RAM reset reaches stage9, preserved1, elapsed244643us; touch status0/firmware1
16 reads plus recovery, errors0. Both-bank snapshots preserve unrelated config.
No voltage/waveform/pixels/cold-power/SMP/runtime claim. Preserved flash shell,
SciCalc14/desktop verified after reset; no flash/SD write. Exact artifacts/logs:
`../maia-rtos-recovery/native-panel-reset-20261111/`. Legacy full desktop remains
FreeRTOS-based and POSIX DESIGN. Next: audit/port MIPI PHY LDO acquisition with
calibration/ownership/error contracts before DSI clocks or framebuffer/DMA.

## Native VO3 calibration planning — 2026-11-12

Read [VO3 calibration audit/port](audits/native-ldo3-calibration.md). Pure native
C port of SDK voltage conversion and read-only ROM-shadow/PMU snapshot; Apache
notice retained. No regulator acquisition/enable/write yet. Scope chip1.3, block
schema0/minor>=1; disabled/unknown revision flags and uncorrectable block1 reject.
SDK sign-magnitude/zero defaults,128-candidate first-minimum order, int64 math,
modeled-voltage/default diagnostics. Snapshot boot/core0/IRQs-off only.
Host22/22, sanitizer/C++98/six mutants PASS; exact SDK differential matches all
1048576 trim triples. Actual block0.3 raw55/33/33 ->1030/-4/989 ->dref13/mul3,
modeled2504637uV/error4637uV; sixteen snapshots unchanged, errors0. Current PMU
is already enabled/SW-selected with those codes: inherited state, NOT native
power-init proof. Old fixed code matches this chip but is not a generic port.
Artifacts: `../maia-rtos-recovery/native-ldo3-calibration-20261112/`. Builds retain
20261111 start-date suffix. Next: boot-exclusive acquire/lifetime/error policy,
adopt matching active rail, reject conflicts, masked write/verify for off rail.
No voltage/settling/cold-enable/display parity proof; full firmware still uses
FreeRTOS, POSIX remains DESIGN.

Preserved flash shell/SciCalc14/desktop verified after reset with paced keys;
initial unpaced3s capture failed to collect the result and is retained in the
VO3 report. No firmware fix or flash/SD write was made for this retest.

## Native VO3 acquisition — 2026-11-12

Read [VO3 acquisition/evidence](audits/native-ldo3-acquire.md). Boot-only fixed
reservation until reset, stable calibration snapshots, active matching adoption
without writes; active mismatch BUSY. Off path guards DSI/CSI clocks, preserves
other fields, verifies analog/source/enable in order. Failure after programming
starts is sticky FAILED until reset; no rollback/retry/release. SDK runtime and
locks are not imported; Apache notice retained. Host23/23, sanitizer/C++98/six
mutants PASS. Actual target: stage5/adopted1/changed0/preserved1/duplicate_busy1.
Important finding: MIPI clock enables persist through ROM load_ram (initial
words0x0C0D5678/0x2B3). First overly broad guard rejected adoption; final policy
permits write-free adoption only, preserving all guards for power writes. No
regulator power write occurred on target. Off programming is HOST-TESTED; cycle
candidate compiled, physical run NOT RUN due active-clock precondition. Never
assume RAM entry quiesces display/DMA or just clear clocks to pass the guard.
Paced shell/SciCalc14/desktop verified after reset; no flash/SD writes. Artifacts:
`../maia-rtos-recovery/native-ldo3-acquire-20261112/`. Next: joint audit/port of
ordered DSI/CSI/DMA quiesce before hardware off->on test and DSI bring-up. Full
legacy desktop still uses FreeRTOS; native cold display remains pending.

The earlier panel-reset probe did not establish consumer/DMA quiescence. Its
report is now qualified and its diagnostic rejects active MIPI clocks before
reset; guarded probe compile passes, physical rerun remains pending quiesce.

## Read-only inherited MIPI/DW-GDMA state — 2026-11-12

Read [MIPI state audit](audits/native-mipi-state.md). New isolated RAM diagnostic observes only
clock-enabled blocks, rechecks full clock words, never follows descriptors or
writes MIPI/DMA/power/reset. Host24/24, ASan/UBSan, three mutation negatives and
two mixed-profile rejection checks PASS; strict native runtime gate PASS.
Actual Tab5 eight samples PASS: clocksE6DFB7FF/0C0D5678/2B3 stable; validity0D
(DSI, CSI bridge, DW-GDMA; CSI host skipped). DSI bridge/DPI enable0, host power0/
PHY reset0; DMA global/channel/abort0 and all four channel FIFO/address/status0.
Active clocks are not evidence of enabled DMA in this observed state. This is
not an atomic snapshot, AXI outstanding-traffic proof or ordered shutdown test;
CSI host fields are unmeasured, not verified idle. Desktop/shell/SciCalc14 restored
via maia.py after reset; no flash/SD write. Full artifacts/reference hashes:
`../maia-rtos-recovery/native-mipi-state-20261112/`. Next: bounded native shutdown
contract covering reset/AXI completion, shared channels and PHY state before
clock gating/power tests. Full desktop still uses FreeRTOS; physical VO3 cycle,
guarded reset rerun, native cold display and POSIX implementation remain pending.

## Bounded native VDMA stop — 2026-11-12

Read [native VDMA stop](audits/native-vdma-stop.md). Original native C whole-controller boot
reservation: require both existing bus clocks/exclusive all-channel ownership,
reject abort/reset/inconsistent states, issue channel disable WE strobes only,
clear global EN preserving other bits, bounded total poll budget and checked
completion. TRM v0.4 CFG0 p349 readback stays1 until activity terminates; checking
channel bits alone is insufficient. No IRQ-clear/abort/reset/clock/power/memory
writes. FIFO residue reported, no lossless-transfer guarantee. Failure in stop
phase is sticky until reset; success makes duplicate BUSY. Pending IRQ flags
retained; handle before native IRQ enable. No ISR/task/SMP/runtime ownership.
Host25/25, ASan/UBSan/C++98, four mutants and two invalid CMake profiles PASS.
Target empty-controller arm/stop PASS: CFG0->1 verified, native stop->0 in one
poll, stage3/armed1/adopted0/changed1/requested0/preserved1/duplicate_busy1, no DMA
transfer started. Active-channel stop remains HOST-TESTED; PHY/MIPI clocks and
VO3/panel-reset guards untouched. Paced shell/SciCalc14/desktop verified after
reset, no flash/SD write. Artifacts: `../maia-rtos-recovery/native-vdma-stop-20261112/`.
Next: reserved DMA-visible SRAM/cache ownership and actual active-transfer stop
fixture, then separate PHY/bridge stop before clock gating/power tests. Full
legacy desktop still uses FreeRTOS; POSIX DESIGN and native cold display pending.

## Native SRAM transfer and active VDMA stop — 2026-11-12

Read [active DMA fixture/evidence](audits/native-vdma-transfer.md). Opt-in diagnostic reserves66048B
NOLOAD outside BSS/stack/ROM; checks actual L1D line64, invokes pinned silicon ROM
range writeback/invalidate, then uses only CPU NC alias8FF/physical DMA4FF.
No SDK headers/runtime/FreeRTOS; explicit ROM entries documented. Channel0 M2M
single-block8-bit/master1: actual full32768-byte copy, then active-channel stop
(initialCFG1/CHEN1/requested1) stage3/two polls/finalglobal0. Correct partial1152B,
zero tail31616B, source/guards intact and eight later full scans stable; sampled
MIPI/clocks/other channels unchanged. This supersedes HOST-TESTED-only active
stop for this SRAM workload, not peripheral/display/PSRAM/SMP/DMA IRQ behavior.
Host26/26, sanitizer, four compiled mutants and two invalid profiles PASS. Initial
RO/reserved INTSIGNAL readback refusal fixed with documented writable mask;
first post-fix run lost early banner, correctly rejected by capture validator.
Final complete capture PASS; no relaxed checks. Prior empty-controller binary
remains byte-identical after CMake changes. Paced shell/SciCalc14/desktop restored
and no flash/SD write. Artifacts: `../maia-rtos-recovery/native-vdma-transfer-20261112/`.
Next: DSI/CSI PHY/bridge shutdown under explicit failure/ownership policy before
clock gating/power tests. VO3 and panel-reset guards untouched; full desktop still
uses FreeRTOS, native cold display pending, POSIX DESIGN.

## Native boot MIPI reset parking — 2026-11-12

Read [MIPI reset parking](audits/native-mipi-park.md). New native boot-exclusive API requires
VDMA global/channel/abort/reset/FIFO0, already-shutdown DSI/CSI hosts/analog PHYs,
DPI0 and DSI FIFO0. Three MIPI/both DMA bus clocks +PHY config clocks must already
be enabled. Four masked/verified bridge/digital reset steps, preserved other bits,
fresh guards/no-op skipping and sticky failure until reset. No analog/clock/power/
DMA/IRQ-status writes. Live states reject; generic live-stream stop is not ported.
TRM38.7.2 p1974 also requires shared ISP reset for CSI stop; do not skip ownership
or treat this boot-only API as complete live teardown/power-cycle permission.
Host27/27, sanitizer/C++98/four mutants/two invalid profiles PASS. Target RAM
probe enables only CSI host bus SYS11 (0C0D5678->0C0D5E78) for inspection, arms
both bridge EN and two digital reset-release bits while hosts/analog remain low.
Native stage4/attemptmaskF/four control words0/preserved1/duplicate_busy1 PASS;
clocks (prepared baseline) and sampled DMA/channel/other fields unchanged.
DSI PHY clock-lane/forcePLL clearing host-tested only. Runner host-ready byte
precedes setup/capture. Shell/SciCalc14/desktop restored after reset, no flash/SD
write. Artifacts: `../maia-rtos-recovery/native-mipi-park-20261112/`.
Next: shared ISP/boot consumer prerequisites, checked reset-state clock gating;
then VO3/reset hardware gates and native display/PSRAM. Full desktop still uses
FreeRTOS; live-stream shutdown and POSIX implementation remain pending.

## Checked native MIPI clock gating — 2026-11-12

Read [MIPI gate evidence](audits/native-mipi-gate.md). Gate API requires internal native park
claim, inactive VDMA and reset-state MIPI. Initial clock-off-only ISP guard
refused02E82000; actual inspection found CNTL40002442/CAM4 (CSI input disabled,
DVP disabled/held reset). Final guard accepts only that disconnected input mode
when clocked, or skips unreadable clock-off/held-reset ISP; enabled/other sources
reject. No ISP clock enabling or fabricated idle signal. Hold ISP/CSI host/CSI
bridge/DSI bridge resets, then clear PHY93 and SYS1C00, checking full readbacks/
preserved bits and fresh RCC/VDMA. No MIPI/ISP MMIO after reset; DMA clocks stay on.
Failure after guards sticky until reset, no rollback/retry; duplicate BUSY.
Target RAM PASS: reset40->3C000040, PHY2B3->220, SYS0C0D5E78->0C0D4278;
stage5/attempt7/preserved1/duplicate_busy1. ISP clock remains on, module held reset.
Host28/28, sanitizer/C++98/four mutants and invalid profile PASS. Preserved flash
shell/SciCalc14/desktop verified after reset; no flash/SD/LDO/analog-power writes.
Artifacts: `../maia-rtos-recovery/native-mipi-gate-20261112/`. This resolves only
boot-reset clock gating; not live ISP/CSI/video stop, electrical settling or an
unconditional power-cycle permission. Next: compose guarded VO3 off/acquire test
with native park/gate, retaining supply/discharge/stabilization limitations.
Full desktop still FreeRTOS-based; native cold display/PSRAM/POSIX pending.

## Guarded native VO3 off/acquire — 2026-11-12

Read [VO3 cycle audit](audits/native-vo3-cycle.md). Opt-in RAM diagnostic composes native park/gate
with calibrated VO3 off request and unchanged native acquire. Boot CSI preparation
now checks idle DMA/disconnected or reset-held ISP, asserts CSI resets, enables
only its access/config clocks, releases CSI resets, then reads shutdown defaults.
Actual inherited RESET38000040 ->20000040 retains ISP reset; warm RAM/reset is
not a cold state. Early bus-clock refusal and CSI access-fault candidates are
preserved; neither reached VO3 writes. VO3 profile installs native trap vector.
Final target PASS: held reset3C000040/gated SYS0C0D4278/PHY220,
CTRL40200180 ->40200080 ->40200180, ANA D5800000/dref13/mul3 retained.
Native acquire verified5/non-adopted/changed,16 stable samples per phase, ten
other LDO words and clock/reset/VDMA guards preserved, duplicate BUSY. Host quiet
windows20.946/21.124ms are not physical voltage/settling proof; analog/source
programming was a no-op because values matched. Host30/30, two sanitizer fixtures,
four compiled negative mutants and invalid profile PASS. Shell/SciCalc14/desktop
restored, no flash/SD writes; artifacts `../maia-rtos-recovery/native-vo3-cycle-20261112/`.
No public API/default firmware change or new foreign runtime dependency. Full
desktop still FreeRTOS-based. Next: checked native DSI clock/PHY prerequisites;
cold panel/display/PSRAM, electrical characterization/live stream shutdown and
POSIX implementation remain pending.

## Native DSI configuration access — 2026-11-12

Read [native DSI access](audits/native-dsi-access.md). New boot-exclusive SoC API requires all MIPI
clocks gated, shared resets held, overrides clear, inactive clocked VDMA and
matching active calibrated VO3. Enables only DSI SYS12/PHY config0, then releases
only DSI bridge RCC reset26, with fresh full guards/readbacks. No DSI MMIO before
access/config clocks and reset release; no ISP/CSI MMIO. Target RAM stage5/attempt7
PASS: SYS0C0D4278->0C0D5278, PHY220->221, RESET3C000040->38000040; VO3 unchanged.
VERSION3134312A, POWER/PHY_RSTZ/BRIDGE/FIFO0, DPI19D0(enable0), STATUS1528 observed,
not treated as PHY-ready proof. CSI/ISP resets held; reference/DPI clocks remain
gated. No PLL/source/test-port/analog/lane/video/panel/DMA/PSRAM writes.
Sticky failure/no rollback, duplicate BUSY without I/O; no runtime ownership or
release implementation. Host31/31, sanitizer, C++98, four compiled mutants and
invalid profile PASS. Shell/SciCalc14/desktop recovery verified; no flash/SD writes.
Recovery `../maia-rtos-recovery/native-dsi-access-20261112/`. Default production
firmware unchanged and still FreeRTOS-based. Next: verified native DSI reference
source/provider/frequency, then PHY PLL/lane sequence; cold display/PSRAM/electrical
settling and POSIX implementation remain pending. No parser changes.

## Native nominal20MHz DSI PHY reference — 2026-11-13

Read [DSI reference](audits/native-dsi-reference.md). Existing native DSI module now requires internal
successful access claim, quiet DSI/VDMA, calibrated VO3, CSI/ISP reset-held state,
LP XTAL40/SPLL480 gates and shared REF20 divider24. Never reprograms shared divider
or root PLL/LP power. Enables provider if needed, gates config around mux change
(the mux feeds both config/reference), restores config, then enables reference.
No gated DSI MMIO; fresh full guards/readbacks, skipped matching writes, sticky
failure/no rollback, duplicate BUSY without I/O. Not a runtime clock manager.
Actual Tab5 RAM PASS stage7/mask10: divider58170503/LP1FFCFFFD/provider115/source
38862600 retained, PHY221->223 one actual reference-gate write;16 stable samples
and supplied VO3/eFuse preserved. Model20MHz, no physical measurement/PLL-ready
claim. Provider enable/nonzero mux switch branches HOST-TESTED only. Host32/32,
sanitizer ASan/UBSan, C++98, four compiled mutants/invalid profile PASS. Original
shell/SciCalc14/desktop restored, no flash/SD writes. Recovery:
`../maia-rtos-recovery/native-dsi-reference-20261113/`. Default firmware still
FreeRTOS-based. Next: native PHY PLL/test-port configuration with bounded failure,
then analog/lane lock/stop waits; no cold display/PSRAM/POSIX implementation yet.

## Native two-lane960Mbps DSI PHY — 2026-11-13

Read [native PHY](audits/native-dsi-phy.md). New native PHY API requires internal reference claim,
quiet inactive DMA/bridge/DPI/host/PHY, no HS request, lock initially low and fresh
clock/reset/provider/divider/supply guards. Adapted pinned SDK init/test-port byte
sequence, Apache-2.0 attributed in dsi_phy_program.h; no foreign runtime imported.
Fixed M48/N1/hsfreq1A =>nominal960Mbps (working BSP requests965, SDK rounds960).
Masked checked lane/host/analog/reset/clock/forcePLL and five byte writes, RO test
output excluded from writable readback. Caller budget1..100000 observes lockbit0
and all lane-stop94; sticky failure/timeout until reset, no rollback. PHY can drive
LP idle, no packet/HS/video/panel command. Actual Tab5 RAM stage11 PASS:40 stores
(lanes already1), five bytes, seven observations, STATUS15BD/power1/PHY_RSTZF;
16 stable samples/guards preserved/duplicate BUSY. Not measured bitrate/timing.
Host33/33/sanitizer/C++98/four compiled mutants/invalid profile PASS;41 dropped-
store tests distinguish37 real failures from4 harmless identical clock-low stores.
Shell/SciCalc14/desktop restored; no flash/SD writes. Recovery
`../maia-rtos-recovery/native-dsi-phy-20261113/`. Default desktop still FreeRTOS.
Next: native command-mode/escape+timeout clock configuration and bounded LP FIFO
transfers, then panel DCS initialization; video/PSRAM/full native desktop pending.

## Native DSI command-mode host configuration — 2026-11-13

Read [command configuration](audits/native-dsi-command.md). Native boot API requires internal PHY claim,
locked/stopped2lanes/quiet VDMA/bridge/DPI, stable clock/supply and generic FIFOs
empty/not busy.14 masked checked steps: mode1, timeoutdiv12/escapediv6, SDK PHY
switch/read/stop timings, CRC/ECC/HS-EoTp. Hardware timeout counts0 by setup policy;
no transaction/unbounded wait introduced. Packet-specific LP/BTA/read handling pending.
Fresh full table/root/PMU/PHY/FIFO guards, no-op skipping, sticky failure/duplicate
BUSY without I/O. Attributed Apache-2.0 table port; no foreign runtime headers/API.
Actual Tab5 RAM stage16/mask181E PASS: six writes, CLKMGR0C06/DATA00320068/
CLK002E0080/PCK19/MAXRD1770/PHY_IF3F01, MODE already1. STATUS15BD/FIFO00050015
(low7=15),16 later stable samples/guards preserved. Modeled20/10MHz, not measured.
No header/payload/HS/panel/video/DMA/PSRAM writes. Host34/34/sanitizer/C++98/four
compiled mutants/invalid profile PASS. Original shell/SciCalc14/desktop restored,
no flash/SD writes. Recovery `../maia-rtos-recovery/native-dsi-command-20261113/`.
Default desktop still FreeRTOS. Next: packet-specific LP/VC settings and bounded
short writes, distinguishing host completion from panel ACK; then panel DCS/video/
framebuffer/PSRAM. No full native desktop or POSIX implementation claimed.

## Bounded native LP DCS short writes — 2026-11-13

Read [LP short transport](audits/native-dsi-short.md). Native boot API requires internal command claim,
stable cached14 config/root/supply/PHY, empty generic FIFOs and ACK/TE/BTA off.
DCS0/1, VC0..3/byte validation, LP bit16/17 masked, one GEN_HDR publication (no
readback/payload), finite budget1..100000 observations, allow lane-stop activity
while PLL stays locked. Read/OR error0mask1FFFFF/error1mask81FFF; reads may consume
latches, no clear/mask writes. Sticky failure/timeout, no rollback/retry after
possible publication. Success allows next exclusive call; not a runtime queue.
Clock guard before LP readback fixed under host fault injection before target load.
Actual Tab516 VC0 NOPs PASS: stage5/header05/attempted1, each2polls/busy witnessed;
mode0->10000 once, final STATUS15BD/FIFO50015/errors0, prior config/root/supply
preserved. panel_ack0: host drain/stop, not panel reception proof. Fast/unobservable
publication limits explicit; DCS1/nonzeroVC host-tested only. Host35/35/sanitizer/
C++98/five compiled mutants/invalid profile PASS. Shell/SciCalc14/desktop restored,
no flash/SD writes. Recovery `../maia-rtos-recovery/native-dsi-short-20261113/`.
New packing helper Apache-2.0 attributed, no foreign runtime or parser changes.
Default desktop still FreeRTOS. Next: bounded LP long payload writes for vendor
panel startup, then panel-specific reset/DCS integration; ACK/read/video/PSRAM/
full native desktop and POSIX implementation remain pending.

## Bounded native LP DCS long framing — 2026-11-14

Read [long transport](audits/native-dsi-long.md). New boot API stages1..64 payload bytes (command
included) then exact WC/DCS39 header.64 is policy, not verified FIFO depth. Bytewise
unaligned/end-safe packing and zero high tail bytes; no SDK overread/unbounded wait.
Aggregate budget covers space/header/drain, no reset per word. Partial payload
failure poisons BOTH long/short paths until reset, no flush/retry/header on partial
WC. Shared guards renamed, short semantics otherwise preserved. Attributed Apache
packing helper, no runtime imports. First target capture exposed internal buffer
pending while front FIFO empty (10015). Preserved initial image/log; strengthened
long initial/final maskF007F==50015, command30003==10001, room80008, then retested.
Final Tab54 long VC0/NOP00/WC1 PASS: stage6/header139/1word/1byte,4polls/2space/busy
witness each, pre10015->final50015/STATUS15BD/errors0, LP10000->90000 once; short
NOP followup PASS. Full prior config/root/supply retained, panel_ack0. Multiword/
lengths2..64/nonzeroVC host-only; no panel acceptance or initialization claim.
Host36/36/sanitizer/C++98/seven compiled mutants/invalid profile PASS. Shell/SciCalc
14/desktop restored, no flash/SD writes. Recovery
`../maia-rtos-recovery/native-dsi-long-20261114/` (build paths13 reflect start date).
Default desktop still FreeRTOS. Next: bounded read/BTA for panel response/identity,
then verified reset/DCS startup; video/PSRAM/full native desktop/POSIX pending.

## Native bounded RDDID read: reproducible PHY refusal — 2026-11-14

Read [read/BTA audit](audits/native-dsi-read.md). Fixed VC0 DCS04/MRPS3 native API, bounded aggregate
poll budget, one RX-word maximum, error/guard checks, sticky shared failure and
success-only restoration of packet/RXVC/LP controls. No SDK/FreeRTOS runtime/header
imports; Apache-2.0 attributed packet definitions. HOST-TESTED successful path;
actual target successful read NOT DEMONSTRATED. Two RAM loads reproduced IO at
stage6/headers3/polls6, FIFO50005 (data available), PHY15BD, ST0=00100000
(DPHY_ERRORS_4). Rejected BEFORE pop, words0/restored0; zero ID fields mean unread.
No masking/clearing/automatic retry. Both preceding native short/long runs pass.
37/37 host tests/sanitizers/C++98/seven mutants/invalid profile PASS; runtime gate
clean. Exact error+RX-ready and capture false-success regressions included.
Both shell/SciCalc14/desktop recoveries verified; no flash/SD/default/parser changes.
Recovery `../maia-rtos-recovery/native-dsi-read-20261114/`. Working desktop remains
FreeRTOS-based. Next: resolve P4-specific error semantics and BTA/turnaround cause;
require error-free panel responses before panel-specific startup/video/PSRAM.
Do not ignore error20 based on SDK omissions or a different controller's manual.

## Native RDDID response after escape divider correction — 2026-11-14

Read [escape/BTA correction](audits/native-dsi-bta-escape.md). The prior ede1698 refusal is historical;
successful bounded response is now HARDWARE-TESTED, LIMITED. Fixed CLKMGR0C06->
0C07 follows official Espressif cebb3dd4d8704a5aa1c2b3a23c4c4b9b26e71194 rounded
18MHz-target divider policy for960Mbps: byte120MHz/7 = modeled17.142857MHz.
Report derives integer17142857Hz from checked divider. No relaxed error masks,
BTA/read guards or invented turnaround registers; exact electrical cause unmeasured.
Two FINAL RAM loads each pass4 RDDID responses: stage10/headers3/oneword00FBA080,
low bytes80 A0 FB/polls7/errors0/PHY15BD/FIFO50015, mode90000 restored, mask5,
stable1/preserved1. Model/exact response length NOT established. Preceding native
16short/4long/followup and all clock/supply checks pass. Intermediate successful
runs with stale frequency report are preserved separately. Host37/37, four
ASan+UBSan fixtures/C++98/two targeted mutants PASS; native runtime gate clean.
Shell/SciCalc14/desktop recovered, no flash/SD/foreign-runtime/parser changes.
Recovery `../maia-rtos-recovery/native-dsi-bta-escape-20261114/`. Default desktop
still FreeRTOS. Next: guarded native panel reset integration and variant-verified
bounded DCS startup, then video/framebuffer/PSRAM; no native desktop/POSIX claim.

## Quiet native panel reset before DSI responses — 2026-11-14

Read [integrated reset](audits/native-dsi-reset.md). New opt-in DSI_RESET profile reuses existing
native I2C/expander/board reset after proven MIPI gate+VO3, before DSI open. Exact
RCC/ISP/VDMA/supply guards, supported firmware1/3, verified GPIO23 input, both-bank
preservation and touch recovery; any error halts, no rollback/retry. Private boot
diagnostic only, no new production/public driver/parser changes. Actual two final
RAM loads PASS: sys0C0D4278/phy220/reset3C000040, stage9/reset~244ms, FW1/status0,
banks/clocks/supply/GPIO preserved, then four stable00FBA080 error-free RDDID words
each and prior native DSI/short/long checks. Host38/38, two ASan+UBSan fixtures/four
compiled mutants/invalid profile PASS, native runtime gate clean. Shell/SciCalc14/
desktop restored, no flash/SD writes. Recovery
`../maia-rtos-recovery/native-dsi-reset-20261114/`. Earlier standalone reset capture
remains qualified; new gate evidence applies to this integrated profile only.
Important: preserved BSP maps observed touch FW1 to ST7121, FW3 to ST7123. Do not
reverse this or guess from DSI raw word. Next: selected ST7121 command-table port
with bounded delays/failure policy; video/framebuffer/PSRAM/full native desktop/
POSIX pending. Default full desktop still FreeRTOS-based.

## Selected ST7121 command program and generic FIFO space fix — 2026-11-14

Read [program audit](audits/native-st7121-program.md). New native board API executes exact883e9a6 software
reset+vendor table:31 packets/461bytes/requested1150ms, max61byte packet, firmware1
only. Portable checked callbacks, no heap/MMIO/foreign runtime; single lifetime
claim, success duplicate BUSY/failure sticky FAILED, no rollback/retry. Apache-2.0
table attribution retained; no DPI init/final duplicate29 imported. First target
attempt stopped A3/40bytes at stage3 after8 staged bytes/FIFO90015/internal-full
but generic-front not full. Corrected only payload-space predicate per pinnedSDK
LL: use front fullbit3, not internalbit19. Both initial/final buffer completion,
errors/guards/budget/partial-sticky policy retained. Refusal images/logs preserved.
Two final RAM loads pass31 packets including A7/61bytes(stage6/23polls), full waits,
then4 stable00FBA080 words each/stage10/errors0/modeB0000 restored/mask5. Host39/39,
two ASan+UBSan fixtures/C++98/five runtime mutants/invalid profile/table comparison
PASS; native runtime gate clean. Original shell/SciCalc14/desktop restored, no
flash/SD/parser changes. Recovery `../maia-rtos-recovery/native-st7121-20261114/`.
Next bounded panel-state readback before DPI/video/framebuffer/PSRAM. Program
completion does NOT prove vendor registers/sleep/display state/pixels. Default
complete desktop still FreeRTOS-based; POSIX remains DESIGN.

## Native panel power-state readback — 2026-11-14

Read [power-state audit](audits/native-panel-power.md). New fixed VC0 RDDPM0A/MRPS1 API shares the existing
private bounded read state machine with RDDID04/MRPS3; guards/errors/sticky claim,
one RX pop and success-only host restoration unchanged. Low byte only is power
payload; upper word/id[1..2] are not requested data. MRPS1 persists until next
request. No arbitrary read API/foreign runtime/parser/board-table change.
Two final RAM loads each read4 stable08 before and4 stable9C after unchanged
ST7121 program. Every power read stage10/headerA06/headers3/polls6/oneword/errors0,
PHY15BD/FIFO50015, mode90000 orB0000 restored/mask5. Standard DCS bit4 SleepOut
andbit2 DisplayOn transition0->1; stronger than command drain, still no pixels.
Primary pinnedSDK0A and Linuxv6.12 bit facts, corroborating Sitronix ST7121P V1.0
2024/01 p103; P suffix not established for this device. No Linux code imported.
Host39/39/ASan+UBSan/C++98/five runtime mutants/invalid profile PASS. Capture tests
reject already-on baseline/missing transition and allow unrelated bit changes.
Runtime gate clean; prior native program/reset/read checks pass. Shell/SciCalc14/
desktop recovered, no flash/SD writes. Recovery
`../maia-rtos-recovery/native-panel-power-20261114/`. Next native DPI format/clock/
timing with DMA inactive and matched panel format, then video/framebuffer/PSRAM.
Complete installed desktop still FreeRTOS-based; no pixels/POSIX claim.

## Inactive native DPI format/clock-route/timing stage — 2026-11-14

Read [DPI staging audit](audits/native-dpi-stage.md). New generic SoC timing API stages19 words,
RGB565/VC0/burst+LP, nominalPLL240/div3=80MHz for existingPHY960. Geometry fromBSP
fixture720x1280/H2,40,40/V20,24,200; no resolution in generic kernel. Working BSP
requests70MHz but pinned integer divider produces80; report modeled only, gateoff.
Native exact RMW/readback/root/supply/VDMA/command/PHY/FIFO guards; frameACK/pattern
mustoff. No bridge update/output/video/HS/DMA/framebuffer/IRQ/provider/PLL writes.
Partial failure poisons stage+transfers until reboot; duplicate BUSY without I/O;
post-stage command reads work. Host40/40/ASan+UBSan/C++98/five runtime mutants/
invalid profile PASS, including20 dropped stores, clock-loss readback protection,
no-op profile and invalid geometry. Native runtime gate clean.
Two final RAM loads PASS stage22/maskFFF30(14stores), route223->223,19 words checked,
MODE1/bridge0/DPI19D0/clock223 gateoff/update0/DMAquiet1/preserved1/duplicateBUSY1;
four post-stage power words9C each/stage10/errors0/restored controls. Nonmatching
route-write branch HOST-TESTED only; live timing latch/actual frequency not proven.
Original shell/SciCalc14/desktop restored; no flash/SD/parser/default changes.
Recovery `../maia-rtos-recovery/native-dpi-stage-20261114/`. Next panel-format
verification and native clock source/provider/enable with output inactive, then
latch/video/framebuffer/PSRAM. No pixels/full native desktop/POSIX; installed
working desktop still FreeRTOS-based.

## Reported RGB565 selection and inactive DPI clock enable — 2026-11-14

Read [format/clock audit](audits/native-dpi-clock.md). Fixed color0C/MRPS1 read shares native guarded
transport; private staging cache and new clock API require actual stage claim,
exact19 words/root/supply/PHY/mode, bridge/output/DMA inactive. Enable REF240 bit30
atHP+28 (preserve shared20MHz divider), then DPIgate7 atHP+3C, no source retune/
PLL/latch/video/HS/DMA/IRQ writes. Duplicate BUSY/no I/O; partial failure poisons
all transfers until reboot. LP preflights accept clock-on only with private claim,
correct240/div3 route/provider; external enable and provider/route/gate drift reject.
First format read00 was refused before writes; documented initial00 and M5GFX
28d47949 COLMOD55 policy support explicit selection, not accepting00 as16-bit.
Two final RAM loads: color00->05 after one3A55 (header553A15), then clock223->2A3/
provider58170503 unchanged/mask2/stage4, MODE1/bridge0/DPI19D0/update0/DMAquiet1.
Four post-clock color05 and power9C reads each/errors0/restored LP controls.
Nominal80MHz only, no measurement; provider-off/skip-format branches host-only.
Host40/40/two ASan+UBSan fixtures/C++98/six runtime mutants/invalid profile PASS;
runtime gate clean. Shell/SciCalc14/desktop restored, no flash/SD/parser/table edits.
Recovery `../maia-rtos-recovery/native-dpi-clock-20261114/`, includes initial refusal.
DBI16-bit readback is not actual wire/pixel proof; supplier ST7121P suffix unproven
and its datatype table lists24-bit only. Working BSP/M5GFX use565; next guarded
latch/native test pattern (noDMA) to prove pixels/compatibility before framebuffer/
PSRAM. No full native desktop/POSIX; installed complete desktop still FreeRTOS.

## Native host color bars visible; bounded return to commands — 2026-11-14

Read [pattern audit](audits/native-dpi-pattern.md). Native boot-only pattern start/stop requires private
stage+clock ownership, full cached configuration/root/supply/PHY guards, shadow0,
bridge/output/DMA inactive. Checked SDK vertical VPG mode (owner observed horizontal bars), automatic HS request,
video mode; exclusive transport BUSY during active pattern. Stop command/LP,
bounded stopped/empty TX wait, exact VPG restore; partial failure sticky/reboot.
First attempt had error-free controls but owner saw black. Final diagnostic adds
private saved/restored GPIO22 DC HIGH lighting (Tab5 PDF p12 G22/LEDA, pinned GPIO
fields); owner confirmed stable bars. Final native RAM SHA22fa5cedf860437a2f1ec529
1119654cecab8008a6d0d452e3f8c1a84e4a91b2. VID1BF02/MODE0/LP3 for5 samples,
PHY1529/15B9/errors0; stop VIDBF02/MODE1/LP0 in1 poll, GPIO restored,4 power9C
responses/errors0/controls restored. Bridge/update/output/DMA stayed inactive.
Host41/41, two ASan+UBSan fixtures, C++98, six rejected runtime mutants and invalid
profile PASS; native runtime gate clean. No flash/SD/parser/table/timing changes.
Recovery `../maia-rtos-recovery/native-dpi-pattern-20261114/`. Installed full desktop
still FreeRTOS; restored shell/SciCalc14/desktop. Host pattern bypasses bridge, so
no DMA/framebuffer/PSRAM or full native desktop proof. Next guarded bridge/DPI latch
with output/DMA off, then owned SRAM framebuffer; POSIX remains DESIGN.

Orientation clarification: the owner observed HORIZONTAL stable bars. Production
`platforms/tab5/main/hal/hal_esp32.cpp:104` uses `LV_DISPLAY_ROTATION_90`, software
rotation: native panel720x1280, logical desktop1280x720. The host VPG bypasses LVGL
rotation. Preserve desktop and input-coordinate orientation when implementing
native framebuffer presentation; verify direction with an asymmetric pattern.
See [correction](audits/native-dpi-pattern-orientation.md).

## Native inactive bridge enable and update publication — 2026-11-14

Read [bridge audit](audits/native-dpi-bridge.md). New native boot/core0/exclusive API requires real
stage+clock claims and cached19/root/supply/PHY/LP-command guards, stopped/empty TX,
bridge/output/DMA/VPG/shadow/frameACK/IRQ enables off. Checked bridge EN0->1,
then literal1 to DPI_UPDATE+44. Register is WT, no ACK: no read/poll/RMW/retry;
latch_verified0, dropped publication explicitly unobservable in host fixture.
Private expected bridge bit permits LP traffic only after checked native enable;
external adoption/loss refuses. Original reference-acquisition bridge-off guard
preserved. Duplicate BUSY/no I/O; partial failure sticky/reboot, VPG refused once
bridge owned. Final native RAM load PASS stage4/mask3/EN1/DPI19D0/MODE1/LP0/
DMAquiet1/IRQ_RAW0/errors0 and four power9C words/errors0/restored controls. Earlier
candidate also passed, images/captures separate. Final SHA213a32b2288b58ebe4ea8363
d267a3b38c5d4cfbfc15a29ee5ac6999b476e10d. Host41/41/ASan+UBSan/C++98/six rejected
runtime mutants/invalid profile PASS; native runtime gate clean. Shell/SciCalc14/
desktop restored; no flash/SD/parser/table/timing/production rotation changes.
Recovery `../maia-rtos-recovery/native-dpi-bridge-20261114/`. No live latch or
DMA/framebuffer pixels claim. Next owned SRAM DMA/bridge flow/descriptor contract
and inactive staging before pixels; full frame1,843,200bytes cannot fit the tested
RAM-image window. PSRAM and full native desktop pending; installed complete desktop
still FreeRTOS. Logical1280x720/productionLV_DISPLAY_ROTATION_90 and owner's
horizontal visible-pattern clarification retained. POSIX remains DESIGN.

## Owned SRAM tile and finite DMA descriptors, no engine activation — 2026-11-15

Read [tile/list audit](audits/native-dpi-dma-tile.md). New private SoC pure plan/encoder validates bounded
RGB565 geometry, disjoint/aligned diagnostic SRAM capacities and item indices.
Source8rows/11,520bytes reused by160x64-byte LLIs, finite tail0/LAST only tail,
source/list master1, DSI destination50105000/master0/fixed,64-bit/item counts.
Host-only independent pinned SDK types/map oracle confirms constants. No target
SDK headers/runtime/allocator imported. Opt-in22,272byte NOLOAD reservation outside
BSS/stack, ROM cache WB/invalidate only owned range, then CPU-only NC access.
One RAM load: reserve4FF0FC80..4FF15380, source4FF0FD00/list4FF12B00/cacheline64;
source hashE18C2E45/listF8CAF0B9 independently match, guards/preserved/inert1.
All160 items read back,3 samples correct; four power9C reads/errors0/restored.
No DMA register programming or LLP publication/channel/video/pixel enable. Thus
HARDWARE-TESTED memory construction only, not descriptor fetch/pixels/PSRAM.
Host42/42/ASan+UBSan/C++98/six rejected mutants/invalid profile/oracle PASS; runtime
gate clean. Image SHA dfc11fe6b6012e7411e3cfaac2175c80383ee53ca307ab9ccc18d5a85d69f57b.
Shell/SciCalc14/desktop restored; no flash/SD/parser/table/timing/rotation changes.
Recovery `../maia-rtos-recovery/native-dpi-dma-tile-20261115/`. Next checked inactive
channel/list/handshake/bridge flow staging, then bounded transfer/stop/pixels.
Full installed desktop still FreeRTOS; native diagnostic independent. Keep owner's
horizontal-bar observation and logical1280x720/software90 rotation contract; POSIX
DESIGN. SDK marker-helper comment ambiguity remains for future actual fetch gate.

## Inactive single-block channel0 and DSI flow staging — 2026-11-15

Read [DMA stage audit](audits/native-dpi-dma-stage.md). New boot-only native solid-source API requires
actual bridge/stage/clock claims and full idle/root/config guards. Bridge frame
count field4bits cannot directly encode160; prior tile/list remains CPU-only and
unused. Stage contiguous single frame230400x64-bit, fixed8-byte source and fixed
DSI50105000, no LLP, DMAC flow/HW DSI0 handshake, priority1/outstanding5,2. Source
single-item/no ARLEN override, destination256items/AWLENfield15. Sixteen masked
words checked, reserved bits preserved; no enable/IRQ/WT/status-clear writes.
First optional status-address read50081148 trapped before configuration stores;
all four optional status-fetch addresses now excluded/writeback disabled. AWLEN16
read15; strict refusal retained, final explicit15 verified. Refusal images/logs
preserved; one failed diagnostic rebuild repeated prior image, not new evidence.
Final RAM PASS stage18/maskD975/source4FF10E80/CTL1F8000/CFG1A020001/globalCFG0/
channels0/DPIoff, hashes unchanged and four power9C replies/errors0. Host42/42,
ASan+UBSan/C++98/seven rejected mutants/invalid profile/SDK oracle PASS; runtime
gate clean. Final SHA20fe0dcdba0dc61ee1fbaf34163fc039a45a6788d408ff021795696a11d19287.
Shell/SciCalc14/desktop restored; no flash/SD/parser/table/timing/rotation changes.
Recovery `../maia-rtos-recovery/native-dpi-dma-stage-20261115/`. No transfer/pixels
proof yet. Next bounded solid single-frame activation/completion/stop and visual
color with temporary light; do not enable160-LLI plan. Optional-register fault and
AWLEN normalization root causes open. Native full desktop/PSRAM/rotation-input
acceptance pending; prior bars observed horizontal; POSIX DESIGN.

## One finite DMA frame completed/recovered; visual red unconfirmed — 2026-11-15

Read [frame audit](audits/native-dpi-dma-frame.md). New boot-only API consumes private solid-stage claim:
globalCFG1(no IRQ), channel101, MODE0/LP3/output1/WT, bounded completion/drain and
guarded cleanup channel100/global0/output0/WT/MODE1/LP0. Transfer/recovery results
separate; errors retained; lost ownership can prevent cleanup. Single use/BUSY,
partial failure sticky. Active guards allow live progress; source immutable8bytes.
Initial frame DMA-done/FIFOempty but raw count383FF was refused against38400.
Separate SRAM copies verify actual8/64/256/32768bytes with rawN-1 for8/64-bit data.
Expose raw/normalized separately: only done+natural-disable+expectedraw confirms
38400items. Qualification first HOST FAIL was an unnecessary done-bit requirement
(M2M target status0 with exact bytes); corrected byte-proof evaluator revalidated
the exact rows, preserving original raw FAIL. No display done requirement relaxed.
Final frame PASS: stage9/maskFFF/active1/done1/raw383FF/items38400/status12/errors0,
967 completion/2 recovery polls/13550us sample, all enables0/commands restored,
GPIO restored/hashes unchanged/four power9C replies. Visible red NOT CONFIRMED.
Host42/42/ASan+UBSan/C++98/six rejected mutants/invalid profile PASS; runtime gates
clean. Final SHAde826aeeb87f82a3a43d2e3e17bf4856b0d470525ffaebae56083924e2cc2e03.
Shell/SciCalc14/desktop restored; no flash/SD/parser/table/timing/rotation changes.
Recovery `../maia-rtos-recovery/native-dpi-dma-frame-20261115/`. Bridge raw0 is at
existing discard threshold413, not an all-pixel quality proof. Next bounded visual
refresh/color/underrun qualification, then framebuffer/PSRAM. Native full desktop
pending; installed complete desktop FreeRTOS; prior bars horizontal; POSIX DESIGN.

## Bounded native DMA refresh: stable red confirmed — 2026-11-15

Read [refresh audit](audits/native-dpi-dma-refresh.md). Boot-only exclusive immutable-source batch1..400,
per-frame completion/recovery and fresh idle guards before status-clear/rearm;
only completion/disabled mask4000001B cleared, failures sticky/no retry. Old
standalone frame stays one-shot. RAM opt-in400 frames after explicit user readiness:
HOST PASS, 399 rearms/436369 polls/92160000 items/6109505us sample, last active/done1,
raw383FF/items38400/status12/errors0/FIFO0, recovered and four power9C replies.
User: “Sim, vermelho estável” [“Yes, stable red”]. Previous short test had no valid visual observation
because user was not in front. Source/list hashes unchanged, light restored;
reset shell/SciCalc14/desktop PASS. Host42/42, sanitizers/C++98/five rejected
mutants/invalid profile/runtime gate PASS. SHA48ff157bbb7e68df5a2b65c32468d829371628ae251ae750c0df864b0d561650.
Recovery `../maia-rtos-recovery/native-dpi-dma-refresh-20261115/`. No flash/SD writes,
foreign runtime/parser/timing/rotation change. Diagnostic IRQs off; bounded batch
is not a production stream. Threshold413 still limits underrun interpretation.
Next owned finite SRAM pixel tile/source-increment spatial-color qualification;
PSRAM/full native desktop/rotation-input still pending, installed desktop original.

## Finite SRAM descriptor fetch/copy qualified — 2026-11-15

Read [list audit](audits/native-vdma-list.md). New isolated VDMA_LIST probe: two finite64-byte LLIs,
first RGB565720x8 tile source increment11520bytes, second fixed8-byte8410 source
21248bytes; destination32768 bytes. Initial refusal16832bytes and descriptor
changes preserved; sampling proves8correct+24A5 per32bytes with automatic ARLEN.
Explicit second-node ARLEN_EN1/field0 gives exact32768bytes; not a universal AXI
encoding claim. LLI writeback clears VALID, writes per-block raw counts/status
(first59F/40000000, tailA5F/C0000000) despite SSTAT/DSTAT fetch disabled. New
contract requires writable exclusive descriptors, exact expected writeback; no
arbitrary mutation mask. Guards/source/unrelated peripherals retained; global/
channels/FIFO0, natural stop1, polls4170, runner PASS. Host43/43+ASan/UBSan PASS,
runtime gate clean. SHA c5a06dd084445025f0e314024b8cff93447da9e34ae33b09994dde2750affcc7.
Reset shell/SciCalc14/desktop PASS; no flash/SD/parser/panel/rotation changes.
Recovery `../maia-rtos-recovery/native-vdma-list-20261115/`. No display pixels
proven in this unit. Prior solid stage's automatic ARLEN does not prove claimed
8-byte footprint: red observation holds, containing tile was owned/red, but force/
qualify explicit source length before future fixed-source reuse. Next <=15-block
finite spatial display diagnostic with source increment and LLI writeback handling;
no160-LLI activation. PSRAM/full native desktop/production mapping still pending.

## Five-node native display chain; four stable bands confirmed — 2026-11-15

Read [spatial audit](audits/native-dpi-dma-spatial.md). New opt-in private boot diagnostic, actual source tile
and writable five-LLI list, no160-LLI activation. Source increment for8 native rows,
then four solid bands312/320/320/320 rows; count5 fits bridge. Explicit ARLEN_EN1/
field0, source64-bit, finite LAST/terminal0, all exact LLI writeback checked. Existing
contiguous-frame completion contract unchanged; spatial path accepts only all five
writeback completion records/final DMA-done plus natural disable/rawE0FF/drain.
400 individually completed/recovered frames,399 checked rearms/414370 polls/
92160000 items/6109911us sample; stage18/frame9/maskFFF/status12/errors0/FIFOs0.
All80 descriptor words/source hashE18C2E45/unused tail/guards retained as specified.
Output/global/channel/command/LP/light restored; four9C replies; runner PASS.
Fresh readiness then one RAM upload. User confirmed four large stable bands but
DID NOT identify narrow strip: no complete incremental-pixel visual acceptance.
Initial capture45 command rejected before serial; actual capture30, same image.
Host44/44, ASan/UBSan, C++98/four rejected runtime mutants/invalid profile/runtime
gate PASS. SHA b2ae7a91e8f42a93283d39349cd639ca58df4b76db58a6f810b415f3e83a7648.
Reset shell/SciCalc14/desktop PASS. Recovery
`../maia-rtos-recovery/native-dpi-spatial-20261115/`. No flash/SD/parser/panel timing/
rotation change. Diagnostic boot IRQs off; not production streaming/desktop.
Next make incremental-source marker thicker/central within owned SRAM bounds,
then fresh visual readiness/test. Threshold413/WT no-ACK/counter-doc limitations
remain. PSRAM/full native framebuffer/desktop/production rotation-input pending;
installed desktop still original runtime. Prior solid API auto-ARLEN footprint
limitation remains documented in SRAM-list audit; new spatial path forces length.

## Central32-row native tile: stable aligned segments confirmed — 2026-11-15

Read [central audit](audits/native-dpi-dma-center.md). Separate opt-in CENTER profile/reservation46848bytes,
source46080/list320used+64unused; legacy eight-row profile remains available.
Five nodes: fixed red320rows, green304, incrementing tile32rows at native624–655,
blue304, yellow320. Full frame unchanged1843200bytes, native720x1280/rotation90
untouched. Guarded source span grows; actual descriptor/cleanup protocol unchanged.
RAM PASS:400frames/399rearms/414268polls/92160000items/6109902us sample, last rawE0FF/
status12/errors0/FIFOs0, all80 LLI words exact, source hash4B6A57C5/tail/guards kept,
GPIO/output/global/channel/command/LP restored, four power9C replies. Buffer:
4FF12580..4FF1DC80; source4FF12600/list4FF1DA80;16KiB stack ends4FF21C80<4FF28000.
Host46/46+ASan/UBSan/central C++98/four rejected runtime mutants/invalid profile/
runtime gate PASS; prior actual eight-row capture still validates as legacy only.
SHA834ce950de16f5a39b6aca27bf0c7c136ee7d6f554621b00549bff1e16e02435.
Fresh readiness, ONE RAM upload. User initially selected visual fault/other, then
said small colored pieces at center; after expected32x180segment explanation,
confirmed “Sim, estáveis e alinhados no centro” [“Yes, stable and aligned at the center”]. Preserve original answer and
clarification, not a bug fix/retest. Accept qualitative central marker, no all-pixel/
tear-free/full framebuffer acceptance. Reset shell/SciCalc14/desktop PASS.
Recovery `../maia-rtos-recovery/native-dpi-center-20261115/`, original digests intact.
No flash/SD/parser/panel timing/rotation changes. Next primary-source audit of native
PSRAM initialization/cache/DMA ownership and full-framebuffer memory budget.
Native production streaming/desktop and rotation-input acceptance still pending;
installed desktop original runtime. WT no-ACK/threshold413/counter-doc/legacy
solid auto-ARLEN footprint limitations remain; new spatial path constrains length.

## LCD/touch priority; native HEX PSRAM state observed — 2026-11-15

Owner prioritizes finishing native LCD+touch, remaining drivers, then MaiaScript.
See [delivery plan](plans/LCD_TOUCH_NATIVE.md) and [PSRAM audit](audits/native-psram-state.md). Correct earlier Octal shorthand:
working P4 SDK config/actual boot use HEX/X16/AP vendor0D/gen4/density7/32MB;
not S3 Octal driver. SDK startup reference: MPLL, VO2, dedicatedMSPI2/3, mode regs,
DQS/DLL/tuning, cache/MMU; these dependencies must be ported, not linked.
New boot-only read-only snapshot/isolated probe, nine roots/27 controller words,
conservative gated policy and fresh RCC comparison before every read; no array/
cache/MMU/power/clock writes. Host47/47+sanitizers+C++98/four runtime mutants/SDK
36-address oracle/invalid profile PASS. Actual result0/54samples stable: RCC
E6DFB7FF/D00C/38000040/norst0, VO2 40200180/76800000, bothCMD0/CLK30103;
MSPI0 AXI_REQ_EN0/read-write cmd0. Access is NOT memory readiness/init proof.
SHA a059fe491269d2cec18e4402a2edb45f441dcf32dd30f16d47744c7929bc29e1,
RAM4FF00000/6608bytes/entry4FF00100. Reset shell/SciCalc14/desktop PASS;
no flash/SD/parser/display changes. Recovery
`../maia-rtos-recovery/native-psram-state-20261115/`. Next bounded HEX MR identity/
restore, native power/clock/mode/MMU/cache and owned memory before framebuffer.
Touch coordinates/events/runtime bus ownership still pending. Native full desktop
not integrated; preserved complete installed firmware still original runtime.

## Native HEX mode-register identity and restore — 2026-11-15

Read [identity audit](audits/native-psram-identity.md). New boot-only direct PSRAM command-port read, no SPI
ROM helpers (reference helper has unbounded wait/mutable callback). Source facts
SDKf5c3654 HEX s_get_psram_mode_reg + P4 registers. Inherited powered/timed device,
AXI off; temp OPI_DTR/4040/cmd16/address32/dummy12/CS1/receive poison, bounded poll,
guarded ten-word restore; no device mode/array/clock/LDO/MMU write. Failure sticky,
no active cleanup/abort/retry. Actual one RAM run: MR0/1=8D30, MR2/3=A0DF, MR4=20,
MR8=4B twice; vendorD/density7/32MiB/device3(gen4)/KGD6/X16 confirmed. Every read
stage5/result0/setup+restore3FF/polls1/busy0/idle/restored1; busy edge not sampled,
response proof is poison replacement and repeatable device fields. Roots/27 words
unchanged after all eight reads, runner PASS. Host48/48 + ASan/UBSan/C++98/six
runtime mutants/invalid profile/SDK mask oracle PASS. SHA
95cec29d4b5fbd6ff0b635c2bf420a9eafc37be8e3c6509ae0f0c3421f8d8471,
RAM10448bytes/entry4FF00100. Reset shell/SciCalc14/desktop PASS, no flash/SD writes.
Recovery `../maia-rtos-recovery/native-psram-identity-20261115/`. No native cold
PSRAM/array/capability/mapping/framebuffer claim. Next checked native power/clock/
mode startup + owned memory, then cache/MMU/display. LCD+touch remain priority,
other drivers then MaiaScript; delivery checklist updated without claiming cold init.

## Native warm PSRAM clock qualification and VO2 guard fix — 2026-11-15

Read [clock audit](audits/native-psram-clock.md). Boot/core0/IRQs-off private native start/stop switches
warm HEX from MPLL/core-div1/bus-div4 to XTAL/core-div1/bus-div2, nominal20MHz
with ROM-reported40MHz XTAL. Core gated before mux; no controller accesses while
gated. Idle/AXIoff/calibrated1900-field VO2 preconditions, checked writes/roots/
controller ownership, sticky failures; exact stop restores original profile.
VO2 old identity guard corrected: XPDbit8, ownerbit7. Earlier actual40200180
had both so old observed responses remain valid. Host49/49+ASan/UBSan/C++98,
six clock mutants+old-mode-bit7 mutant/invalid profile/SDK oracle PASS. First
capture lost initial line: strict FAIL preserved, no reconstruction. Final adds
bounded host-readyC; actual eight mode reads8D30/A0DF/20/4B twice, start/stop
stage5/mask1F and nine roots/27 words restored; runner PASS. SHA
561588ba9a1301294c8c252f2c218224bea52f88fd1462ec1dc3daa5940114e2,
RAM13152bytes/entry4FF00100. Reset shell/SciCalc14/desktop PASS; no flash/SD/parser
writes. Recovery `../maia-rtos-recovery/native-psram-clock-20261115/`. No physical
frequency/voltage/clock-edge measurement or cold-init/array/MMU/framebuffer
claim. Next native VO2/mode setup and reserved array test, then cache/full LCD.
Touch events/runtime bus ownership still pending; installed full desktop original.

## Ported PSRAM mode + actual array data verified — 2026-11-15

[Array audit](audits/native-psram-array.md) groups native port of SDKf5c3654 DQS FIFO read/write algorithm
(Apache-2.0), checked mode switch, data patterns and exact data/mode/clock restore.
Boot/core0/IRQs-off/all internal buffers/exclusive PSRAM. Initial raw-X16 offsets
failed random data2060/4096; samples0..127 match expected1024..1151. Primary AP
Memory rev1.2 p11 CA10 ignored/X16 word addresses explains alias. No guessed
address remap. Adapt SDK8-line mode: exactMR8 4B->0B readback, byte aperture with
privateclaim, then checked0B->4B. Raw X16 byte transfers are now refused.
Final one RAM upload SHA830fd7d2a29e102a7a2a522aa9ad340851b4ecddf94f74a5e8288f15d56d32a3,
18320bytes/entry4FF00100. Eleven4KiB transfers/704chunks/45056bytes, four exact
patterns4096/4096 (76EFDDC5/34E76DC5/0F3A4DC5/E4B8E234), saved bytes hashD3D6E224
restored/all4096matched/guards kept. Mode andD00C/30103/30103 clocks restored,
nine roots/27 words equal original; runnerPASS, oldcapturesFAIL retained. Host50/50,
ASan+UBSan/C++98/six runtime mutants/invalid profile/SDK oraclePASS. Reset shell/
SciCalc14/desktopPASS; original hashes/no flash/SD/parser writes. Recovery
`../maia-rtos-recovery/native-psram-array-20261115/`, two refusal sibling dirs.
No cold startup/ordinary mapped PSRAM/full capacity/full framebuffer/continuous
LCD or touch claim. Next adapt controller AXI/cache/MMU startup/mapping, then
framebuffer. Owner requests grouping functional deliveries/autonomous electronic
tests, existing licensed driver reuse; AGENTS and four-gate delivery plan updated.
Installed complete desktop remains original runtime; native port imports none.

## AXI exclusion guard corrected before mapped-memory activation — 2026-11-15

[AXI correction](audits/native-psram-axi.md): previous CTRL1+0Cbit0 guard was clock mode, not AXI.
Use actual CACHE_FCTRL5008E03C AXI_REQ_EN0/CLOSE_AXI_INF_EN1 shared helper in mode,
clock and array initial/ownership checks; never read while core gated. Caller
boot exclusivity remains required. Historical AXI-off inference corrected, actual
previous data observations retained. Host50/50/sanitizers/mutants/C++98/SDKoffset
oraclePASS; actual whole X8 array/data/mode/clock test repeated with AXI C0000000
before/after, four exact4KiB patterns, full recovery and runnerPASS. SHA
4d96fb7a71a3b79ba2f20e5d4c1dc8a055a1212da255545d03edd71b9a5567a2,
18592bytes/entry4FF00100. Reset shell/SciCalc14/desktopPASS. No flash/SD/parser
writes or mapped-memory activation. Recovery `../maia-rtos-recovery/native-psram-axi-20261115/`.
Next controller/cache/MMU mapping port, then framebuffer; no cold/LCD/touch completion.

## Native 2MiB mapped PSRAM data qualified — 2026-11-15

[Window audit](audits/native-psram-window.md): native Apache-2.0 port of SDK HEX
controller/pad/MMU/cache algorithms, no foreign runtime/header. Actual one RAM
upload23c512c93d72fc111a417829246eb73b3b6dc511e733bbaeebbcf10a408253cf/24304bytes:
CPU524288/524288words over2MiB, hash2E4E04FE; post-sync direct SPI4096/4096bytes
confirms device visibility. MMU32entries/pads/controller/AXI/mode4B/clocks restored;
first4KiB saved data restored, rest2MiB intentionally volatile/overwritten. Global
ROM cache/flash-MMU bootstrap owned until reset, not undone by window stop. Host
51/51, ASan/UBSan/six rejected mutants/C++98/SDK oracle/invalid profile/runtime gate
PASS; additional host-only negatives rerun after target, native image unchanged.
Reset shell/SciCalc14/desktopPASS; no flash/SD/parser writes. Recovery
`../maia-rtos-recovery/native-psram-window-20261115/`. CPU window fits one full
RGB565frame; DMA/throughput/cold startup/production concurrency still unqualified.
Continue clock/burst/DMA/full-image integration autonomously, then continuous LCD/
touch. Existing full installed desktop still original runtime.

## Native PSRAM DMA burst/address qualification — 2026-11-15

[DMA audit](audits/native-psram-dma.md): one native RAM upload686f26dead6cee2033c6cec32250670e27d837a86e2fd273275ee89acd6d84dd/27152bytes.
All9x4096bytes PSRAM->SRAM matched, guards kept, offsets0/65408(pagecross)/1FF000,
explicit source1/4/16items andARLENfields0/3/15,64bit. All raw511/naturalstop/
errors0,12configwords restored and MIPI/otherchannels preserved. Nominal20MHz
4KiB samples1179/373/170–171us; insufficientfor currentDPIrate, not sustained
displaythroughput. Full2MiB CPU/cache/direct/mode/clock recovery alsoPASS. Host
52/52/sanitizers/SDKoracle/C++98/three rejected mutants/invalidprofile/runtime
gatePASS. Reset shell/SciCalc14/desktopPASS, no flash/SD/parserwrites. Recovery
`../maia-rtos-recovery/native-psram-dma-20261115/`. Next operationalclock adaptation
(bounded MPLLdivisorread/no sharedPLL retuning), data/DMA then fullframePSRAM->DSI.
No nativePLLchange/fullLCD/touch/coldstartup acceptance yet. Existing fullfirmware
remains originalruntime; native tests use none. Continue internally under existing
authorization; coordinate owner presence only for prepared visual/touch checks.

## Native200MHz PSRAM/DMA qualification — 2026-11-16

[Operational-clock audit](audits/native-psram-fast.md): native bounded analogMPLLread
(two99 =>400MHz, powered/calibrated), no PLLretuning; checked200MHz clock switch,
20pad/DQS setup, **both MSPI0+180/+190 DLLbit5** enable/exactrestore. Four-phase
readonly DMA search all9/9each, maskF/selected0; no zero-pass fallback. Final
CPU524288words/2MiB hash2E4E04FE,9x4KiB DMA allbytes/guards correct, directSPI
read/saved4KiB/mode4B/clocks/AXI/MMU/config restored.45 DMAcopies/184320matchedbytes
including training;16-item4KiB samples22–23us vs20MHz170–171us, not sustainedDSI
rate guarantee. Final85168103973a0ca39828eb8ee955289e11f1b8ece72139ab72370fab3c845af1/33056bytes.
Four refused earlier images/captures retained (DQS order, burstbits, samples, phase
mask0 beforeDLL enable), no acceptance relaxation. Host53/53/sanitizers/six rejected
mutants/SDKoracle/C++98/runtimegatePASS. Desktop shell/SciCalc14/exit0 restored.
No flash/SD/parser/rotation changes. Recovery
`../maia-rtos-recovery/native-psram-fast200-20261116/`.100MHz HOST-only. Stillwarm
boot-exclusive, not coldstartup/31point delayline/temp-margin/SMP acceptance.
Next fullframePSRAM->DSI grouped integration/visual test; then continuousLCD/touch.
Continue under existing authorization; no per-substep approval stops. Installed
full desktop still originalruntime; native tests import none.

## Full native framebuffer visible and accepted — 2026-11-16

[Framebuffer audit](audits/native-framebuffer.md): actual1843200B RGB565 source
4B800080 in native200MHz PSRAM, single-block sourceincrement/MSIZE16/ARLEN15 to
DSI, native720x1280/logical1280x720/software90. Private source claim/cache handoff
freezes window lifecycle until actualDMA drain/MMU/guard release; per-frameSAR
rewind only while idle. No LLP or relaxed legacy solid-source bounds.
Same image68a8dfc0f8d9c9cb8bd3c2cdad7635a2d2c610bb703c07d129bc65c587e97d8f/79488bytes:
electronic4frames/65383us; fresh-ready visual1000frames/230400000items/999rearms/
15282355us, raw383FF/status12/allerrors0/recovered1/released1. HashE3D71BEF/all
guards unchanged; preliminary9x4KiB PSRAMDMA exact; memory/mode4B/clocks/MMU
restored, fourRDDPM9C replies. Owner confirmed complete/stable/correct orientation
when asked about numbered red/green/blue/yellow corners. Qualitative acceptance,
not all-pixel/tear-free proof. Host56/56/ASan/UBSan/four mutants/oracle/C++98/runtime
gatePASS. Electronic initialhostFAIL was wrongwholeDPI0 predicate; correct exact
inherited19D0/enable0 comparison passes sameUART; original log retained. Visual
strictPASS. Reset shell/SciCalc14/desktop verified both runs; no flash/SD/parser
changes. Recovery `../maia-rtos-recovery/native-framebuffer-20261116/`.
Next continuous nativeLCD tasks/IRQ/source lifetime/updates/recovery, then touch.
Still boot-exclusive finite diagnostic, not native complete desktop/coldstartup/
SMP or31point margin acceptance. Full installed firmware remains originalruntime;
new native code imports none. Keep grouped work/autonomous electronic tests.

## Scheduled native LCD with actual IRQs — 2026-11-16

[Service audit](audits/native-lcd-stream.md): native owner task, split-phase framebuffer DMA, actual
DW-GDMA source24 routing to proven-free CLIC18 (17 already enabled, preserved),
native notification and100tick deadline. Target99frames/99realIRQs/99posts,
1517timerIRQs,1414heartbeat iterations and CPU-load progress; active-stop request,
actual drain/source release/exact route restoration, no timeout/spurious/error.
Hash/guards/9mirrorDMAcopies/restored4KiB/mode/clocks/MMU/fourRDDPM9C PASS.
Native/strict host PASS; no new visual claim. Image
f62e30839ff5ac3b7ba7ad63d5f0927fd9c4569701b1414ead30659db00e8c38/87008bytes.
Host60/60, ASan/UBSan/four rejected mutants/C++98/pinned SDK oracle/runtimegate
PASS. Two earlier safe init refusals preserved; fixed-line busy condition resolved
by bounded free-line selection. Recovery `../maia-rtos-recovery/native-lcd-stream-20261116/`.
Reset shell/SciCalc14/exit0/desktop verified. No flash/SD/parser changes.
HARDWARE-TESTED, PARTIAL: single warm session/core0/immutable buffer; no native
complete desktop, image updates/reinitialization/coldboot/SMP/margin acceptance.
Next grouped unit: safe source publication/reuse and LCD lifecycle, then native
touch contacts/rotation/service integration. Continue under existing authorization;
coordinate presence only for actual visual/touch observations. Installed complete
firmware remains original runtime; new native code imports none.

## Native LCD updates and warm restart — 2026-11-16

[Lifecycle audit](audits/native-lcd-lifecycle.md): one queued native owner callback edits only after actual
DMA completion; CPU edit lease freezes PSRAM lifecycle, cache publication returns
ownership to DMA. Clean owner-thread restart reclaims the warm source/IRQ route;
failed or uncertain state cannot restart. No foreign OS/runtime/headers.
Electronic three sessions x24frames, six complete image edits,72realIRQs;
visual three sessions x253frames,759realIRQs, six updates, correct hashes, all
active stops/releases/restoration with no errors/timeouts. Owner confirmed the
whole picture alternated correctly and stayed stable. Final harness makes the
duplicate-request test atomic; final electronic regression again72frames/IRQs
PASS. Final image3fda28fd6228a4bc40cd58527aa48dde2c66d4489c8ba6307c8089b16cd06f48/89792bytes.
Host61/61, four ASan/UBSan targets, six rejected mutants/C++98/runtimegate/pinned
SDK oracle PASS. Shell/SciCalc14/moduleexit0/desktop verified after both final resets.
Recovery `../maia-rtos-recovery/native-lcd-lifecycle-20261116/`. No flash/SD/parser
changes. HARDWARE-TESTED, LIMITED: warm fixed single-buffer/core0, trusted bounded
callbacks and exclusive PSRAM/cache clients; no cold startup/SMP/margin, brightness
lifecycle, target fault injection or complete native desktop acceptance.
Next grouped delivery: native touch contacts/coordinate rotation/input service
with LCD updates; preserve full installed original-runtime fallback. Continue
under existing authorization; coordinate presence only for actual touch/visual
observations, no per-substep approval stops.

## Native touch service / electronic checkpoint — 2026-11-16

[Touch input audit](audits/native-touch-input.md): adapted Apache-2.0 Espressif ST7123 read/capability
algorithms to bounded native block-I2C/controller/service, with complete10slot
reads,90degree checked coordinates and latest-state snapshots. No-data holds
contact state; complete empty report releases; errors/stale polling invalidate,
never synthesize UP. Native core0 bus try-ownership and short serialized timer
capture allow task use with wire phases interruptible. No foreign runtime/headers.
Host64/64, three ASan/UBSan targets, six rejected mutants and C++98 headers PASS.
Native runtime gate project+libgcc PASS. Two electronic RAM runs: firmware1,
maxX720/maxY1280/10slots,295polls/101LCDframes with realIRQ, errors/contentions0,
no fresh coordinate reports. Final image2482663ab6063b6ee76e97477858e3f5795efda43139c34194d15ae180f77fda/93040bytes.
Source hash/guards/memory/clocks/route/panel replies restored. Final desktop
shell/SciCalc14/exit0 verification in recovery evidence. No flash/SD/parser writes.
HOST-TESTED contacts, HARDWARE-TESTED LIMITED idle transport; physical contacts,
70byte reports under preemption, visible cursor/rotation/release are NOT RUN.
Prepared20second corner1/2/3/4 tap+lift and center drag test awaits owner readiness
(requested asynchronously); do not launch it until fresh confirmation. Next action
is this grouped hardware acceptance, fixing native layers if it exposes defects.
Recovery `../maia-rtos-recovery/native-touch-input-electronic-20261116/`. Full
installed desktop remains original-runtime fallback. Not production touch/cold
startup/SMP/multi-finger/lossless-queue/full native desktop acceptance.

## Physical native touch + LCD accepted — 2026-11-16

[Physical checkpoint](audits/native-touch-input.md): fresh owner readiness, same93040byte final image
2482663ab6063b6ee76e97477858e3f5795efda43139c34194d15ae180f77fda loaded in RAM.
1148polls/826fresh70byte reports/1974native bus transactions, ten downs/ten ups/
96moves and corner maskF, errors/contentions0.827LCD publications/presentations,
1211actualDMAframes/IRQs/posts, zero timeout/spurious/controller errors.20048timer
IRQs/17044heartbeats/CPU-load progress; all four other tasks exit before teardown.
Active stop/source release/exactroute/hash/guards/memory/panelRDDPM restoration
PASS. Native/strict host PASS. Owner confirms cross follows correct finger position
and disappears on release, with no image fault. Host64/64 regressions PASS with
actual physical capture and negative gesture/IRQ/presentation checks. No native
implementation/image changes, flash/SD/parser writes; original desktop restored.
Recovery `../maia-rtos-recovery/native-touch-lcd-physical-20261116/`.
This supersedes prior pending physical readiness/contact/70byte-under-preemption
notes. HARDWARE-TESTED LIMITED warm single-finger native LCD/touch interaction;
not coldboot/multi-finger/SMP/lossless-event/physical-fault/shared-extra-client or
complete native desktop acceptance. Keep original-runtime full firmware fallback.
Next grouped work: consolidate native board/display/input lifecycle and remaining
production gates, then remaining drivers; preserve MaiaScript EBNF/MaiaCC rule.

## Native input/bus lifecycle — 2026-11-16

[Lifecycle audit](audits/native-input-lifecycle.md): owner-thread touch stop/revalidate/restart, no stale
contact reuse; task bus close/reopen with closed reads refused and no pin/clock
reset. Three cycles plus final shutdown pass alongside102nativeDMAframes/IRQs;
296polls/302bus calls/errors0, three poll/closed-read/sequence guards,1569timerIRQs/
1460heartbeats and CPU-load progress. Source/route/memory/panel replies restored,
original shell/SciCalc14/exit0/desktop verified. Host65/65, three ASan/UBSan targets,
eight rejected mutants/C++98/native-runtime-gate PASS. Initial host FAIL preserved:
intentional invalid snapshot sentinel was treated as contact corruption; corrected
explicit lifecycle evaluator passes the same UART prefix. Native image unchanged
7204dc1076dfc79d12326a95a1b6f6108a8f943e9173084ec4037a2d7011bf90/94896bytes.
Recovery `../maia-rtos-recovery/native-input-lifecycle-20261116/`. No flash/SD/parser
writes. HARDWARE-TESTED LIMITED warm lifecycle, not cold startup/power-down/SMP or
full native desktop. Prior physical touch acceptance retained, not rerun here.
Audit inventories remaining inherited prerequisites: PSRAM supply/device modes,
already calibrated MPLL, fixed boot cache/reservation. Next grouped work is native
PSRAM device/clock cold-start ownership/acceptance from pinned vendor algorithms;
never relax warm guards to simulate cold support. Keep full fallback and continue
under existing authorization, coordinating presence only for actual visual tests.

## Native MPLL power/configuration/calibration — 2026-11-16

[Initializer audit](audits/native-mpll-initialize.md): native boot-only MPLL circuit power cycle, DHREF/RSTB/
divider400MHz programming and observed END0->END1, with PSRAM on genuineXTAL20;
LDO2 supply untouched, other MPLL/F25/F50 clients quiescent. No foreign runtime.
Actual before/after3=50->70,div99,cal34C, four analog writes/29polls/routing restored.
Then nativePSRAM200MHz/fullimage/guards/9byte-exact4KiB DMA cases/102LCDframes and
three input lifecycle cycles pass, errors0. Final desktop shell/SciCalc14/exit0
restored. Two prior END0 refusals retained; no acceptance guard relaxed. Image
f27fcb3fae416f5ca07a0b68625047a260e128a017c4d78cd34d159b47973da1/97776bytes.
Host67/67, initializer ASan+UBSan/five rejected mutants/C++98/official-header oracle/
six pinned sources/runtimegate PASS. MPLL-only diagnostic task stacks6KiB fit
unchanged low-SRAM boundary; context/stack checks pass. Recovery
`../maia-rtos-recovery/native-mpll-initialize-20261116/`. No flash/SD/parser writes.
HARDWARE-TESTED LIMITED powered-domain native PLL startup; PSRAM supply/device
modes still inherited, not cold board/full32MiB/margins/SMP/native desktop acceptance.
Next grouped work: native MR0/MR4/MR8 timing/interface configuration and supply/
device startup from primary documented defaults; preserve warm guards/fallback.

## Native PSRAM MR profile programming — 2026-11-16

[Profile audit](audits/native-psram-profile.md): native MR0 read/fixed latency/drive,MR4 write latency and
MR8 burst/interface programming from pinned Apache2 vendor algorithm, with
original-profile ownership/readback/restoration. Native command/FIFO guards,
no SDK/FreeRTOS runtime. Unexpected restore mode changes now poison the shared
profile so legacy array/X8 entry cannot bypass refusal. Host differing-mode entry
and exact restore/ignored writes/timeout/unowned fields/clock guards pass.
Actual powered device already8D30/20/4B; three programming attempts/readback and
restore pass, not a cold/default-mode transition claim. Subsequent MPLL native
power/cal400,PSRAM200/fullimage/guards/9x4KiBDMA/102LCDframes/three input restart
cycles/errors0 and desktop shell/SciCalc14/exit0 pass. Final image
57927950a3d722e5295b3a47a6e8b682a490cba8adb2f61612f872359515f1c3/99168bytes.
Host68/68, array/profile ASan+UBSan/five rejected mutants/C++98/vendor struct oracle/
pinned source/runtimegate PASS. Both initial and final successful image evidence
preserved in `../maia-rtos-recovery/native-psram-profile-20261116/`. No flash/SD/
parser changes, no new visual claim. HARDWARE-TESTED LIMITED powered mode setup;
actual differing-default startup HOST-only. Next native LDO2 supply/reset/power-on
entry, then exercise mode initialization against actual defaults. Keep private
warm guards/fallback; no cold/full32MiB/margins/SMP/native desktop acceptance yet.

## Native PSRAM VO2 supply configuration — 2026-11-16

[Supply audit](audits/native-psram-supply.md): native fixed1900mV/eFuse configuration,
strict no-write adoption or gated-consumer disabled-supply programming, unrelated
fields preserved, checked writes and sticky failure. Apache2 vendor adaptation;
no foreign runtime/headers. Actual powered Tab5 adoption result0/stage4/trim7/5/
writes0/control40200180/analog76800000 unchanged. Native MPLL cal400,mode profile,
PSRAM200/fullimage/guards/9x4KiBDMA/102LCDframes/threeinputcycles/errors0 pass;
295polls/301bus calls/1569timerIRQs. Saved4KiB/modes/clocks/MMU/IRQ routes and
panel replies restored; shell/SciCalc14/exit0/desktop verified after RAM reset.
Image119322f50a2443dfcadabc0fdc2e2e36c078683c6565f27c01ffbdd715db1138/100304bytes.
Host70/70, actual supply ASan+UBSan/five non-equivalent mutants rejected/original
PMU-eFuse field oracle/C++98/source pins/native runtime gate PASS. Initial harness
redundant-mutant expectation failure preserved; whole-snapshot check still caught
the omitted immediate readback. Recovery `../maia-rtos-recovery/native-psram-supply-20261116/`.
No flash/SD/parser changes. HARDWARE-TESTED LIMITED powered adoption; off-supply
programming HOST-only, no rail measurement/discharge/settling/device default/cold
claim. Next grouped work: primary documented supply/device power-on timing and
native PSRAM+MPLL consumer sequencing, then physical different/default-mode entry.
Keep warm guards/fallback; full32MiB/margins/SMP/native desktop still open.

## Native PSRAM/MPLL consumer parking — 2026-11-16

[Park audit](audits/native-psram-park.md): native boot XTAL20 -> core/modulePLL/
MPLL output/circuit off -> circuit/output/modulePLL/XTAL core restore, checked
writes/unchanged fields/no gated reads/sticky failure. VO2 stays on, not cold.
Actual PERI C00C->000C->C00C,RF09000000->08000000->09000000,output1FFCFFFD->
0FFCFFFD->1FFCFFFD. Then nativeMPLL END0->1/CAL024C->034C/400MHz,mode profile,
PSRAM200/fullimage/guards/9x4KiBDMA/102LCDframes/threeinputcycles/errors0 pass.
295polls/301bus calls/1569timerIRQs, saved4KiB/modes/clocks/MMU/IRQ routes restored.
Desktop shell/SciCalc14/exit0/desktop PASS. Image
5c5e46958229260d1d01ab316a02e23417fde572cde3ded616e683f1653023b2/101072bytes.
Host72/72, actualclock/park ASan+UBSan -Os/five rejected mutants/C++98/sixsource
pins/runtimegate PASS. Initial416byte SRAM overflow refused; clock -Os then exposed
unresolved compiler-generated memcpy, also link-refused. Bounded explicit snapshot
copy removes libc dependency. No boundary/stack reduction:160KiB window/16KiB boot
stack, final BSS4FF23FA0/stacktop4FF27FA0, task guards pass. Failed preparations
contain explicitly marked stale previous-image files NOT RUN; successful final
image/source/capture in `../maia-rtos-recovery/native-psram-park-20261116/`.
No flash/SD/parser changes/new visual claims. New PDF research: owner's Tab5.pdf
is17-page product export; linked official5-sheet schematic visually verifies
LDO2->U1 pins72/59/67 and capacitors, separate flashLDO1. Primary SDK documents
consumer-stop order but no fitted AP32MiB HEX/SIP discharge/initialization timing.
Do not substitute generic Octal timing or claim MPLL power-off resets PSRAM.
Next: establish applicable fitted-memory supply/reset specification, then qualify
native device entry after genuine supply loss. Power-off API remains absent;
full32MiB/margins/SMP/shared consumers/native desktop still open. Keep fallback.

## PSRAM boot-state observation preparation — 2026-11-16

[Boot observation](audits/native-psram-boot-state.md): new runner
--psram-boot-state requests installed esptool4.12 before=no_reset, only for isolated
existing state-only RAM image. Refuses active/fatal profiles before serial; normal
profiles retain default_reset. Logs operator power provenance, never infers cold
initialization from snapshots. Native firmware/MMIO unchanged; early startup still
configures UART/watchdogs/USB reset control, so PSRAM-read-only, not wholeSoC-readonly.
Host73/73, actual CLI fake-image/connection isolation, installed esptool no-reset
success/five failedsync attempts/default-reset behavior and image bounds PASS.
Fresh state-only image6704bytes/SHAaff430345ea1781429ed2541c7dcd40bd3a735dcbe9270a0d62cbc1f2f3960b7,
native runtimegate project+libgcc PASS. Prepared image/ELFs/map/config/source in
`../maia-rtos-recovery/native-psram-boot-state-prepared-20261116/`, checks/docs in
`../maia-rtos-recovery/native-psram-boot-state-20261116/`.
HOST-TESTED/PREPARED, actual no-reset target capture NOT RUN. Operator physical
power-off/all sources removed/atleast5s/directROMdownload preparation requested
via pending async question; wait for explicit report before serial access. Do not
claim absence of visible desktop proves no application code ran. Manufacturer5s
note concerns board/IMU; not assumed PSRAM discharge timing. Applicable AP HEX/SIP
power timing remains unresolved; no guessed VO2 pulse or supply-off API added.
Next after operator confirmation: exact preserved image/hash, --psram-boot-state
--capture-seconds8, retain raw/provenance, compare with warm roots, reset and verify
fallback shell/SciCalc14/exit0/desktop. Never silently fall back to resetting
connection on sync failure. No flash/SD/parser/EBNF changes, no cold acceptance.

## Armed PSRAM ROM-entry snapshot — 2026-11-16

[Actual boot snapshot and transport audit](audits/native-psram-boot-armed.md)
supersedes pending manual preparation. First no_reset connection failed/noimage;
operator then reported Desktop visible. Failure preserved. New host connector
opens preconfigured DTR/RTS false on macOS, passes open object to pinned esptool
4.12, optional held wait0..120s/no reset callback/re-enumeration/cleanup. Other
modes default_reset unchanged. This removes implicit asserted opens, not measured
proof of physical reset-free pins or cause of first failure. Source/CLI tests pass.
Armed capture synced promptly, no new manual request; no button action pending.
Actual unchanged state-only6704byte imageaff430345ea1781429ed2541c7dcd40bd3a735dcbe9270a0d62cbc1f2f3960b7,
result0/54samples/nine roots+27controllerwords before=after. SYS E6DF97AF,
PERI C00C(XTAL/core+PLL gates enabled),reset100,VO2control40200000(XPD8/SW7clear),
analogA0000000(DREF10/MUL0/VDET0),bothbusdiv30103; eFuse7B054313/3A184DEA/error0
stilldedicated1900mVtrim7/5. UnlikewarmVO240200180/76800000/MPLLmuxD00C, this is
an unconfigured/off-enable supply entry. No mode/array reads, no memory-ready or
factory/default/cold physical-provenance claim. Earlier desktop visibility and
unconfirmed power history prevent uninterrupted power-off-to-ROM assertion.
Native warmguards shouldcontinue refusing this entry. Next grouped work: native
boot entry from these observed roots, gateconsumers/configure+enable VO2 with
nonzero eFuse pair, establish MPLL prerequisites, then modes/data/DMA/LCD. No
invented rail power-off pulse/timing; warm and boot ownership remain distinct.
Host75/75 plus unchanged native runtimegate PASS. Final runnerreset immediate
shell check blank; explicit esptool standard reset/chip_id/hard_reset restored
fallbackboot. Short postbootchecks missed startup; retained all failures. Same
idleport held10s before existingcheck passes shell/SciCalc14/exit0/desktop.
Transient approval BadRequest blocked first recovery invocation, same reviewed
retry succeeded; no bypass. No commanded flash/SD writes; fallback existingboot
SDinitialization stillruns. Nativecode/parser/EBNF unchanged. All source/image/
rawsuccess+failedcaptures/recovery/GIF/pins/checks in
`../maia-rtos-recovery/native-psram-boot-armed-20261116/`.
HARDWARE-TESTED LIMITED observation only. Cold init/full32MiB/margins/SMP/shared
clients/native desktop stillopen. Keepfallback. No repeated button request needed.

## Native supply-to-mode boot implementation — 2026-11-16

Owner explicitly says proceed with manual power/button test NOT RUN; no further
chat-timed preparation requests. Recorded in AGENTS.md. [Native boot audit](audits/native-psram-native-boot.md).
HOST-TESTED/NATIVE-BUILT, new target boot and full pipeline NOT RUN. No device
connection/reset/flash/SD operation this unit. Prior raw snapshots/physical warm
LCD/touch evidence retained with their original limits, not promoted to new boot.
New maia_esp32p4_psram_boot_initialize200 composes private boot entry from VO2-off,
XTAL/bus-div4/idle closed AXI/accessibleregisters: gateconsumers, dedicatedtrim
VO2enable, LPPERI analogmaster clock/heldreset release/160Msource, MPLLpower/output,
XTAL20div2, native400Mcal END0->1 then MR0/MR4/MR8 target200/X16. No poweroffpulse,
resetprotocol/settlingguess; readabledevice/widerROMCPU/cache prerequisites remain.
Boot-lifetime owner cannot restore off-supply/oldfirmwareclocks. Warm guards retained;
only privateboot permits unknowninitialMPLLdivider/readableX8mode. Fastclockblocked
beforecal;park invalidatesready. Stickyphasefailure/no blindrollback/checkedroots.
Frame diagnostic/CMake/runner explicit --psram-native-boot path feeds existing
PSRAM200/window/DMA/LCD/input pipeline; native baseline retained onteardown,
no originaloff-state restoration. Host future-envelope fixture explicitlysynthetic,
not UART evidence. SourceAPI, integrationcode, header/contracts, tests, docs updated.
Host77/77 PASS, actualboot/array-profile/MPLL ASan+UBSan -Os, six rejectedmutants,
C++98/sevenprimarysourcepins PASS. Both warm/nativeboot builds runtimegate project+
libgcc PASS. Initial -Os libc-helper linkrefusal fixed via statictables/bounded
transfer clear; warm32byte overflow fixed withMPLL -Os, no stack/boundary change.
New coldprofile99840byte image45a2589c643d1118519a0330e4c8ad26ed04aa654524bf634571bf2e61bd187c;
BSS4FF23B20/stacktop4FF27B20, warm4FF23E20/4FF27E20. validate-onlybounds PASS,
no serialaccess. Full artifacts/source/config/commands/checks/failures in
`../maia-rtos-recovery/native-psram-native-boot-20261116/`.
Manualtiming and newboot physicalacceptance explicitly NOT RUN; proceed remaining
memory/driver work without treating that as developmentblocker. Electricalmargins,
32MiBcapacity, fullyindependent CPU/cachestartup,SMP/sharedclients/native desktop
and otherdrivers remainopen. No shell/MaiaScript parser/EBNF/MaiaCC changes.

## F0 kickoff — 2026-11-17

The native target's include roots were corrected, but `maia_m0.elf` remains
blocked by hosted C++ (`<vector>`, `<memory>`/`std::shared_ptr`) under
`-ffreestanding`; do not add stubs. A separate C-only
`maia_f0_flash_probe_image` now builds and passes structural checks against the
pinned ESP-IDF shared D/I segment format, including descriptor, entry, two
mapped segments and MMU alignment. Host configure/build/CTest is 77/77 PASS.
Device follow-up (same day): `tests/hardware/run_f0_flash_probe.py` backs up
the factory app (refuses to write if the readback does not validate), writes
the probe at `0x10000`, captures the boot, and always restores the backup.
The device bootloader loaded the probe and `MAIA_F0_FLASH_PROBE` appeared; the
backup (byte-identical to `bf044d3`) was restored and the desktop returned
(`maia.py info`). Logs: `maia-rtos-recovery/native-f0-flash-probe-20261117-215248/`.
The probe clears `USB_UART_CHIP_RST_DIS` so RTS reset keeps working; any
flash-resident native image must do the same until a host reset path exists.
Next: product linker (SRAM+PSRAM+flash), heaps, cold PSRAM, services, 10× boot.

F0 continuation (2026-11-17): a larger flash-mapped image now links the actual
native scheduler/timer, two preempted worker tasks, RV32F register checks and
the read-only PSRAM-controller snapshot. Device result: PSRAM snapshot result0,
54 controller samples; 250 timer IRQs/ticks, 251 switches, both task workers,
zero register/IRQ-stack errors and `MAIA_NATIVE_PREEMPT_PASS`. Kernel/task code
symbols are in IROM at `0x40000020`; DROM is `0x40010020`; writable state and
the boot stack fit SRAM through `0x4ff08650`. This does not initialize or read/
write the PSRAM array. App backup/restore and desktop return succeeded; capture
and exact flashed binary are at
`maia-rtos-recovery/native-f0-kernel-psram-flash-20261117-220134/`.
The recoverable build variant leaves USB RTS reset enabled from early startup,
so a failure before `maia_boot_main` still has a host reset path. Continue with
product memory map/heaps and truly cold PSRAM initialization; do not mark the
probe's controller snapshot as memory bring-up.

F0 memory follow-up (2026-11-18): kernel allocator now supports up to four
non-overlapping pools via `maia_mem_add_region`; allocations search all pools,
free/coalesce is region-local and stats aggregate. `tests/host/kmem_regions_test.c`
checks alignment, crossing to a second region, free/coalesce, overlap, overflow,
table limit and reset. Full host suite 78/78, focused ASan/UBSan and RV32
freestanding compile pass. This is groundwork only: boot still registers just
the 32 KiB SRAM pool, and allocator operations require external serialization.
Do not pass a PSRAM address until the native boot sequence has initialized and
mapped that exact range. Product linker and cold-init target acceptance remain.

The same probe was extended with the actual allocator and two static SRAM pools.
On-device it printed `MAIA_F0_SRAM_HEAP_PASS`: 64-byte alignment, fallback to
pool 2 for a large allocation, both frees and aggregate stats verified. Latest
image SHA-256 is
`72198537e34c141beb6c934686381d0ac5da3c9e6d0fa44d317a9ca79553e908`; BSS pools
occupy `0x4ff046c0..0x4ff056c0`, stack ends `0x4ff096c0`. Device capture and
exact image: `maia-rtos-recovery/native-f0-multiheap-flash-20261118-080619/`.
The app backup/restore and desktop check passed again. This is still SRAM-only;
PSRAM heap registration awaits a validated startup and CPU mapping.

F0 flash-XIP layout follow-up (2026-11-18): `boards/m5stack/tab5/flash_product.ld`
is now used by the scheduler/heap flash probe. It preserves the pinned shared
D/I image format, bounds mutable image state and the 16 KiB boot stack to the
validated low-SRAM window, and exports only absolute symbols for the qualified
2 MiB PSRAM CPU window. No image section is placed in PSRAM and no PSRAM heap
is registered. Offline image validation and host CTest 78/78 pass; on-device
warm reset produced `MAIA_F0_SRAM_HEAP_PASS` and `MAIA_NATIVE_PREEMPT_PASS`
(250 timer IRQs, 251 switches). Runner restored the backed-up factory app;
restore capture reached desktop wallpaper loading. Exact artifacts and logs:
`maia-rtos-recovery/native-f0-product-linker-20261118/flash-probe.bin`,
report, backup and captures.
This is not cold-start/PSRAM-array acceptance or a complete product linker:
native PSRAM startup code still needs an SRAM-resident call graph, and product
integration remains blocked on C++ runtime work in F1.

## PSRAM boot-order follow-up — 2026-11-19

The native framebuffer diagnostic now calls the composed PSRAM initializer
before cache bootstrap. CMake keeps the `load_ram` probe on the RAM linker,
independent of the product-XIP option. The updated probe builds, passes its
runtime-symbol gate and RAM-image validation; host CTest is 86/86. A warm-reset
device capture passed MIPI/DSI/panel/DPI setup, then returned
`MAIA_PSRAM_BUSY` (`-5`, stage0,
zero writes) before cache or framebuffer work. The runner reset to the flash
application; no flash write or physical power cycle occurred. This is a
guard-preserving refusal, not cold-start qualification, and the exact
call-time register snapshot is still missing.

See [native PSRAM boot audit](audits/native-psram-native-boot.md) and retained
artifacts at `../../maia-rtos-recovery/native-psram-native-boot-order-20261119/`.
Continue other driver work without weakening the entry guards; PSRAM cold
startup and its LCD/touch pipeline remain unqualified.

## PSRAM entry diagnosis — 2026-11-20

The native boot report now captures the exact read-only entry snapshot and a
named guard-failure mask. Host CTest passed 86/86; the updated RAM probe passed
its runtime-symbol gate and `--validate-only`. The automatic warm-reset Tab5
capture returned `MAIA_PSRAM_BUSY` at stage0 with zero writes and identified
`VO2_ENABLED | DIVIDER_NOT_XTAL` (`0x500`): VO2 `0x40200180`, root1 `0xD00C`.
The runner reset to the preserved flash application without writing flash.
This diagnoses the warm-state refusal only; do not weaken the guards or claim
cold PSRAM, memory, DMA, LCD or touch acceptance. Artifacts:
`../../maia-rtos-recovery/native-psram-entry-diagnostics-20261120/`.

## F1 Newlib/gthread device smoke — 2026-11-20

`maia_f1_runtime_probe_image` is a separate flash probe, not the full product.
On the Tab5 it exercised libc `write`, empty `read`/`EAGAIN`, monotonic time,
`nanosleep`, heap calls, task-local `errno`/`__getreent`, contended
`std::mutex`, pthread keys and task-return destructors. One initial and three
repeat warm-reset boots passed; the original app backup was restored and
verified, with the restored log reaching `msh>` and `desktop.mobj`.
See [F1 evidence](hardware/EVIDENCE.md) and
`../../maia-rtos-recovery/native-f1-runtime-probe-repeat-20261120/`.

Do not treat this as compiler `thread_local`/ELF TLS, C++ constructor/guard,
positive serial-read, task-ID slot-reuse, `std::thread`, or full-product
acceptance. The canonical `maia_m0_image` product target has now linked and
passed structural packaging with the current Newlib/gthread sources; image and
report are at
`../../maia-rtos-recovery/native-product-xip-link-20261120/`. The preserved
image then booted once on the Tab5 after a warm reset. It reported successful
cache/PSRAM startup through `window_sync`, LCD and ST7121 touch service startup,
passed the shell `qtest`, and reached `msh>` without fatal/stack-fault output.
The runner restored the original app and verified its hash; see
`../../maia-rtos-recovery/native-product-xip-smoke-20261120-1218/`.

This is warm-reset evidence. The owner then observed a second 60-second run and
confirmed the screen was correct and stable, without cyan, flicker or visible
artifacts. A third 60-second run confirmed the white touch cross followed the
owner's finger and disappeared on release. Both runs restored the original app
and verified its hash. Touch and display are verified on the warm-reset product
path; cold boot remains open. The separate RAM-only PSRAM diagnostic still
refuses its captured `0x500` entry guards; do not weaken them based on the
different product startup path. A previous exploratory variant that added the
probe-only smoke translation unit hit the SRAM assertion; the canonical target
does not. Next: pursue cold-start/PSRAM and repeated-boot validation separately.

## Canonical product ELF symbol/link-map audit — 2026-11-20

The canonical XIP product ELF was scanned for common FreeRTOS API families and
ESP-IDF runtime symbols: zero matches. `nm -u` reported zero undefined symbols,
and the linker map contained no matching FreeRTOS/ESP-IDF runtime archive paths.
ELF SHA-256:
`5148207b3c81bd298885735ccb92c200c99cc2c4271d035b451bceb6f76dcb89`; map
SHA-256:
`84f9785aa61199acaeceec772ef88ef14ba84622507c7a3b11b317caf6c310b8`.
The map and audit results are preserved beside the product image in
`../../maia-rtos-recovery/native-product-xip-link-20261120/`.

This closes the common symbol-name/link-input scan, not the broad F10 review
for renamed or otherwise embedded vendor code. Remaining F1 runtime work:
compiler TLS and `std::thread`.
Cold boot/PSRAM acceptance also remains open.

## F1 C++ initialization and guards — 2026-11-20

Selected the first pending F1 item: static C++ initialization and guard
variables. `start.S` calls `__libc_init_array` after SoC early init and before
`maia_boot_main`; product and F1 C++ targets opt into it. Product, probe and
boot-probe linker scripts retain `.preinit_array`/`.init_array`. The canonical
product link map contains shell/libstdc++ init entries, and the Tab5 product
image booted once through the full C++ initialization path to `msh>` on warm
reset, without fatal; the runner restored the original factory app and verified
its hash. Image SHA-256:
`3cb55a05b31776e31fffbe54b78aa6a9eab86166830094b7657583751f3281ac`.

The device probe checks a global constructor and a local-static guard under
two-task contention; four warm boots passed. Host `gthread_test` passed after
aligning `maia_gthread_once` with Newlib's `PTHREAD_ONCE_INIT == {1, 0}` while
also preserving zero-initialized-object behavior. Probe artifacts:
`../../maia-rtos-recovery/native-f1-cxx-init-repeat-20261120/` and
`../../maia-rtos-recovery/native-f1-cxx-init-fixed-20261120/`. Product report,
boot/restore logs and verified backup:
`../../maia-rtos-recovery/native-product-xip-cxx-init-20261120/`.

Remaining F1 items: compiler TLS (`thread_local`/ELF TLS) and `std::thread`.
Cold boot/PSRAM and the broad F10 audit remain separate open work.

## F1 successful serial input — 2026-11-20

Added optional input injection to `run_f0_flash_probe.py`, triggered only after
the target emits a caller-selected marker. The F1 runtime probe now checks
empty-read `EAGAIN`, emits an input-ready marker, reads exactly four bytes
(`Maia`) and validates the data before `MAIA_F1_RUNTIME_PASS`. Host tests cover
the send path, missing marker and invalid arguments; `f0_flash_runner_test`
and `gthread_test` passed 2/2.

The 108,640-byte probe image passed structural validation and four warm-reset
Tab5 boots passed with the expected input, no fatal, and verified restoration
of the original app (SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
Report and logs: `../../maia-rtos-recovery/native-f1-positive-read-20261120/`.
This confirms USB Serial/JTAG input only; UART0/keyboard, compiler TLS and
`std::thread` remain open.

## F1 Newlib `reent` slot reuse — 2026-11-20

After both initial workers return, the probe waits two ticks and creates a
replacement task. It asserts the replacement receives the first worker's
reused task ID, the same `__getreent()` storage with `_errno == 0`, and a
cleared pthread-key value. Four warm-reset Tab5 boots passed; each also passed
the USB serial input check, had no fatal marker and restored the original app
with its SHA-256 verified. The 108,944-byte image SHA-256 is
`3d2225cbf8925734a5c7748dbec14f232488005087f452c4fe4f2d645e3999fd`.
Host `newlib_reent_test`, `gthread_test` and `f0_flash_runner_test` passed 3/3.
Artifacts: `../../maia-rtos-recovery/native-f1-reent-reuse-20261120/`.

One slot-reuse lifecycle is covered; repeated high-churn recycling, compiler
TLS (`thread_local`/ELF TLS), and `std::thread` remain open.

## Static compiler TLS per task — 2026-11-20

Implemented static local-exec ELF TLS. All three Tab5 linkers delimit
`.tdata`/`.tbss` and enforce 1 KiB block / 64-byte alignment limits; the two
flash-XIP linkers expose a writable `PT_TLS` segment. Startup initializes the
boot thread; idle and task frames receive separate `tp` values. Task exit zeros
and releases its TLS block. F1 coverage checks initialized and zero-initialized
values, per-worker isolation across preemption, and initialization after task-ID
reuse.

Validation: `tls_runtime_test` passed, the complete host suite passed 87/87,
both the F1 probe image and canonical XIP product image built and passed
structural image validation, and four warm-reset Tab5 probe boots emitted
`MAIA_F1_RUNTIME_PASS` without fatal/stack-fault markers. The runner restored
the original app and verified its SHA-256. Artifacts:
`../../maia-rtos-recovery/native-f1-compiler-tls-20261120/`.

Scope is static local-exec TLS with trivial, constant-initialized variables.
Dynamic TLS and non-trivial `thread_local` constructors/destructors remain
unsupported; `std::thread`, cold boot and high-churn slot-reuse stress remain
open. The alternative non-XIP full product link remains unvalidated: its
`.text` exceeds `L2MEM_LOW` by 692,752 bytes. Do not equate this TLS support
with a complete C++ threading runtime.

## TLS alignment and product regression — 2026-11-20

The F1 probe now checks a 64-byte-aligned trivial TLS variable in boot, worker,
report and recycled contexts, including worker isolation. Its ELF has a 64-byte
`PT_TLS` alignment and an aligned variable at offset `0x40`. Four warm-reset
boots passed; host TLS/gthread and integer/FP scheduler tests passed 4/4.
Image, ELF, map, logs and report:
`../../maia-rtos-recovery/native-f1-tls-align64-20261120/`.

The canonical XIP product with TLS integrated passed one warm boot to `msh>`
with `qtest PASS` and LCD/touch service-ready messages; no new visual or touch
check was performed. Both controlled runs restored the original app with its
SHA-256 verified. Product image, ELF, map, logs and report:
`../../maia-rtos-recovery/native-product-xip-tls-20261120/`.

The basic `std::thread` subset is now implemented and exercised on hardware;
see the evidence below. This does not claim full POSIX, SMP, dynamic TLS,
cold-boot, or visual/touch acceptance.

## Basic `std::thread` runtime — 2026-11-20

Added `runtime/pthread.c` and the internal exit-completion hook. Stable pthread
handles do not alias reusable Maia task IDs. `join` preserves return values;
`detach` releases the record at exit. An owned stack is reclaimed only after
the task is marked `EXITED` and the synchronous exit trap has switched to the
IRQ stack, never from the pthread trampoline. The runtime depends on the
current single-core IRQ-exclusion model and is not an SMP-safe POSIX layer.

The host suite passed 88/88; focused gthread/TLS/pthread tests passed 3/3. The
F1 probe passed two warm-reset Tab5 boots with 16 sequential C++ thread
lifecycles per boot, alternating join and detach while checking IDs, results,
and detached completion. The canonical product image booted once to
`qtest PASS`/`msh>` with LCD/touch services ready. Both test paths restored the
original app and verified its SHA-256. Full reports, captures, binaries, ELFs
and maps are preserved in
`../../maia-rtos-recovery/native-f1-std-thread-churn-20261120/` and
`../../maia-rtos-recovery/native-product-xip-pthread-20261120/`.

Remaining: dynamic TLS and non-trivial `thread_local` initialization/destruction,
prolonged/high-volume task-slot stress, SMP synchronization, cold boot, and new
visual/touch acceptance. The hardware pass proves only the tested single-core
thread paths.

## F2 SD read groundwork — 2026-11-20

`maia_sd_read` is an independent, host-tested portable library for SDHC/SDXC
CSD v2 geometry and bounded single-block read dispatch. It compiles for P4 but
is not linked to the product and has no SDMMC transport or card initialization.
The host suite passed 89/89; the focused test passed ASan/UBSan and the public
header passed C++98. Sources and actual scope are in `hardware/EVIDENCE.md`.

No hardware was touched in this step. Earlier restored-boot logs show the
legacy app synchronizes files to `/sd`. The owner subsequently confirmed that
the microSD is test media; recovery boot may perform its normal sync, but do
not format it. The owner's USB pendrive is reserved for a later TinyUSB host
phase; leave it untouched during SD work.

## SDMMC/VO4 warm-state observation — 2026-11-20

The read-only RAM probe passed on two automatic warm-reset boots, eight stable
samples each. VO4 was enabled and bypassed, without a physical voltage
measurement; SD card clock was off and GPIO39–44 were not in SDMMC function.
The preserved legacy firmware subsequently mounted `/sd`, synchronized files
and loaded the desktop/wallpaper. Evidence, pinned register sources and logs:
`hardware/EVIDENCE.md`, `../../maia-rtos-recovery/native-sdmmc-state-20261120/`.
No native card command, sector read, FatFs or product integration is claimed.
The host suite passed 90/90; the two SD tests passed ASan/UBSan.

Next: port a guarded, bounded slot-0 host initialization/command transport,
including real pinmux/clock and power ownership checks. Establish the initial
SD protocol and a verified `CMD17` read before attempting writes; keep DMA,
cache coherency, cold boot, removal, VFS and FatFs explicitly open until tested.

## SDMMC CMD0/CMD8 boot-only diagnostic — 2026-11-20

The next step above has started, not completed: `sdmmc_boot.c` and a private
RAM probe configure slot 0 for nominal 400 kHz, one-bit commands and send only
`CMD0`/`CMD8`. The contract requires exclusive SDHOST, pin, VO4 and SYSTIMER
UNIT0 ownership, core 0 with interrupts disabled and the other core stopped.
Already-enabled software-selected VO4 in bypass and an idle, clocked controller
are required; physical voltage is not measured. D3 is driven and sampled high.
Failure after MMIO changes is sticky until reset, and success also retains
ownership until reset. Card presence is forced, not detected. Do not call this
from the product or a concurrent runtime as a storage driver.

Two synchronized warm-reset captures passed: controller completion for `CMD0`
and `CMD8` R7 `0x1aa` with no reported command error. The first unsynchronized
capture contained those fields but lost its header and was rejected; the probe
now waits for a bounded host-ready byte before reporting or touching SDHOST.
No sector transfer or flash write occurred in the probe. Afterward the existing
firmware mounted `/sd`, synchronized files, and loaded desktop/wallpaper; no
new flash-hash comparison was performed. Full host CTest passed 92/92; three
SD tests passed ASan/UBSan. Image, ELF, map and all captures:
`../../maia-rtos-recovery/native-sdmmc-cmd8-20261120/`. Pinned sources, exact
results, commands and limitations are in `hardware/EVIDENCE.md`.

Next: bounded `ACMD41` negotiation, actual identification/CSD and selection,
then `CMD17` with independent sector comparison and negative cases. `CMD8`
does not prove SDHC capacity. Writes, FatFs/VFS, DMA/cache coherency, cold boot,
media removal and a runtime-safe ownership model are still separate work.

## SDMMC CMD24 single-block prototype — 2026-11-21

The later IDMAC read work supersedes the older CMD17 next-step above: reads of
LBAs 0, 1, 32768 and 32774 were qualified on the Tab5 and compared against the
vendor-software reference on the same controller/card. Those results remain
diagnostic, not product-driver integration.

`maia_tab5_sdmmc_boot_write_block` implements a boot-only CMD24 prototype for
one 512-byte block. It stages data in the reserved SRAM DMA buffer via the
non-cacheable alias, enables IDMAC TX completion, checks returned descriptor
ownership and both exact byte counters, stops DMA, and requires CMD13 to report
READY_FOR_DATA in TRAN. The HOST-TESTED mock covers payload staging, direction,
completion, counters, response/DMA failures, cleanup and post-write readiness.
The host test and ESP32-P4 probe build/runtime gate pass.

Physical qualification now passed on LBA 69318, the first sector of FAT32
cluster 97, identified free in both mirrored FATs. MaiaRTOS first matched the
saved original 512 bytes, wrote a temporary pattern, read it back exactly,
restored the original with CMD24 and verified it again with CMD17. The test
used a separate RAM boot per operation because the prototype retains controller
ownership until reset. The full 16 MiB flash image was restored and read back
byte-for-byte; the restored MaiaRTOS boot reached `msh>`. Logs, probe image and
report: `../../maia-rtos-recovery/native-sdmmc-write-20261121-valid-image/`.

The portable block-device request contract now supports read/write requests
for one or more sectors, validates capacity/address/size, and preserves
completed-block progress and transport errors. Host, sanitizer, C++98 and P4
compile checks pass; no hardware callbacks are connected or run by the product.
This does not complete the storage driver. Runtime ownership, transport
serialization, product cache/DMA plumbing, real removal detection, physical
multi-block requests, FatFs and VFS remain open. The boot-only transport still
reconfigures SYSTIMER and depends on probe-only cache hooks. Do not format the
card; leave the USB pendrive untouched for the later TinyUSB host phase. See
`hardware/EVIDENCE.md`, `hardware/OPEN_QUESTIONS.md` and the F2 checklist/status.

## F2 MaiaVFS `/sd` file API — 2026-11-21

`include/maia/services/vfs.h` and `services/vfs.c` now provide the native file
API over the mounted FatFs volume: open/read/write/seek/sync/close/unlink. The
service confines paths to `/sd`, rejects dot/parent traversal, uses eight
generation-bearing static handles, and matches `FF_FS_LOCK=8`. Since FatFs is
non-reentrant and Maia's mutex is try-only, each operation returns `BUSY` on
contention rather than spinning/yielding. Mount/unmount remain quiescent-only.

Host test `fatfs_test` covers create/read/update/append/remove, no-truncate
create, invalid paths/flags, EOF/partial counts, stale/exhausted handles,
share-lock conflicts and write-error close/retry. CTest passes 96/96;
ASan/UBSan and C++98 public-header checks pass. Normal and diagnostic P4 XIP
images package and validate. The Tab5 diagnostic through MaiaVFS reports
`MAIA_VFS_RW_PASS`; the flash runner verified/restored the factory app and the
restored capture reaches `msh>`. No format was run; FAT metadata changed, and
the whole SD card and flash were not restored byte-for-byte.

Evidence and recovery files are recorded in `hardware/EVIDENCE.md`,
`plans/STATUS.md`, `hardware/OPEN_QUESTIONS.md`, and
`../../maia-rtos-recovery/maia-vfs-tab5-final-20261121/`.

Still separate work: directory enumeration/stat/mkdir, wiring file operations
into shell/Newlib consumers, actual multi-task stress, SD transport-failure and
power-loss recovery. Do not treat the fail-fast `BUSY` contract as a blocking
lock or as concurrency stress evidence.

## F2 native shell SD/LCD POC — 2026-11-21

MaiaVFS now supports stat, file size/position snapshots, mkdir/rmdir and four
fixed generation-bearing directory handles. `runtime/newlib_vfs.c` routes
Newlib file descriptors 3–10 and directory calls to VFS without heap storage.
Adapter → VFS is the lock order; both locks are try-only. Standard streams keep
the existing console. Normal XIP builds include the adapter; default-OFF
`MAIA_DIAGNOSTIC_VFS_SHELL` starts in `/sd` with instructions and no automatic
SD writes or desktop. Do not enable the automatic FATFS_RW diagnostic with it.

The shell now runs cd/pwd/ls/cat, echo redirection/append and mkdir/rm/rmdir over
native SD. Read/list/write/close errors propagate as nonzero status. Shared
redirection/pipe staging grows from 1 KiB instead of unconditionally reserving
64 KiB; allocation/limit errors do not truncate the target. No parser/grammar
change. Newlib's recycled FILE lock initialization was fixed: __sfp does not
clear the pointer freed by _fclose_r, so dynamic init must allocate a fresh lock.
Host reproduction trapped before the fix; repeated init/close now passes.

CTest 96/96, focused ASan/UBSan, C++98 headers and normal/POC P4 builds pass.
Actual shell demo read NATIVE_SD and APPEND, listed poc.txt at exactly 17 bytes,
and removed its exclusively created test directory without error. The owner
approved the final LCD shell-only observation: "Funcionou." See
`hardware/EVIDENCE.md`, `plans/STATUS.md` and recovery directories
`../../maia-rtos-recovery/vfs-shell-rw-20261121/` and
`../../maia-rtos-recovery/vfs-shell-visual-20261121/`.
The final observation report verifies factory restoration and no native fatal;
restored boot reaches msh>. Interactive ls/ps/pwd/ls lib are captured.
Dot/parent components in ls paths remain rejected, not POSIX-normalized.

Do not treat this as complete POSIX, full shell/app/compiler qualification,
multi-task SD stress or transport/power-loss recovery. Rename and real
permissions/timestamps are absent; unsupported open flags fail ENOTSUP.
Newlib offsets/metadata are limited to INT32_MAX. fclose destroys its stream
even if the native close fails; retain the raw fd for retry when using stdio.
The next storage task is actual multi-task read/write stress and failure
recovery, not desktop restoration under a foreign runtime.

## RNG/UQ-020 source audit — 2026-12-04

Read [RNG evidence](hardware/EVIDENCE.md#esp32-p4-rng-source-research--2026-12-04),
[UQ-020](hardware/OPEN_QUESTIONS.md), and the RNG section of
[project status](plans/STATUS.md). The v1.3 TRM Chapter 60 does not document the
analog entropy route used by the pinned ESP-IDF v5.4.2 bootloader source.
The current upstream P4 HAL maps `ADC_XPD_SARx_FORCE=3` to force power-up, but
the v1.3 TRM still omits values 2/3 and this is not hardware validation or a
replacement for the pinned v5.4.2 baseline. Remaining gaps include
`PMU_PERIF_I2C_RST` vs `RSTB`, analog routing, timer termination, and incomplete
state restoration by the reference disable function. At that checkpoint, no
native RNG code or new hardware writes had been made. The later owner decision
was to avoid SAR and use the ESP-IDF app's pseudo-random behavior; DHCP/DNS
remain disabled pending later network integration.

A later ESP-IDF P4 helper keeps `DTEST=0`/`ENT=1` and performs explicit trigger
and route cleanup, but does not restore prior snapshots or explain the route
electrically. TRM v0.7 uses `RSTB` and documents `ADC_APB_ADC_EOF_NUM`; it is a
later manual and its applicability to the Tab5 v1.3 silicon is unverified.
See the version comparison in `hardware/EVIDENCE.md`.

The official ESP32-P4 Errata v1.5 (2026-11-17) includes v1.3 in its revision
table but lists no ADC/RNG erratum; I2C-308 is about I2C slave non-FIFO reads,
not the analog REGI2C route. Public ESP-IDF issue searches found no matching
clarification. This errata result does not specify the SAR operating
procedure. The owner later closed UQ-020 by choosing not to use SAR entropy.

The v5.4.2 RNG guide says entropy is disabled before application startup; the
v6.1.1 guide says SAR entropy remains enabled by default, but v6.1.1 bootloader
source still calls `bootloader_random_disable()` and deinitializes `ENT=0`.
Treat that as a guide/source inconsistency. The v6.1.1 release supports P4
v1.3, but no target run was performed; do not infer live entropy from the guide.

Follow-up source research (2026-12-04): the official general P4 TRM v1.0,
dated 2026-11-16, updates the ADC procedure to `PMU_PERIF_I2C_RSTB` and
`ADC_APB_ADC_EOF_NUM`, but does not explain `ENT_VDD_GRP1` /
`DTEST_VDD_GRP1`. The P4 v3.x User Guide v1.1 (2026-08) says a separate RNG
module was added in v3.x; the v1.3 datasheet v1.2 (2026-06-10) confirms TRNG
existence without documenting setup. Do not assume the newer general TRM
applies to the Tab5's v1.3 silicon. No explicit v1.3 route clarification was
found; the SAR route remains unqualified and is not used by the native RNG.

## Native Wi-Fi STA MAC — 2026-12-04

The boot capture already identifies P4 v1.3; its separate bootloader entropy
message does not qualify the RNG for runtime use. The F7 MAC prerequisite
was verified independently: native `wifi mac` got two matching unicast STA
addresses over the existing C6 firmware and rejected an extra argument.
STA remained disconnected and the protected runner verified the original app
restore and boot. See [the capture results and commands](hardware/EVIDENCE.md#tab5-native-sta-mac-query--2026-12-04).
The next independent F7 step, the isolated lwIP core/`sys_arch` host smoke,
has been completed; see the checkpoint below. Do not enable `LWIP_RAND`, DHCP
or DNS, or claim physical STA traffic.

## lwIP core/`sys_arch` host smoke — 2026-12-04

The isolated host smoke is now implemented in `lwip_sys_arch_test`. It builds
the pinned lwIP `tcpip.c`, core/IPv4 and Ethernet sources with the real
`network/lwip_port/sys_arch.c`. `TCPIP_THREAD_TEST` drives actual lwIP queue
messages deterministically; the test covers regular/static callbacks and
`tcpip_inpkt` pbuf ownership on accepted and rejected input. The Maia kernel
APIs remain test doubles: `tcpip_init` registers a task, but no scheduler or
concurrent task runs. CMake build and focused CTest passed on macOS arm64
(core test 1/1; core plus three C6 regressions 4/4). This is HOST-TESTED only,
not product integration or Tab5 validation.

At this checkpoint the project lwIP options explicitly disabled DHCP and DNS,
and `LWIP_RAND` was undefined; the host test enforced that and disabled IPv6,
netconn and sockets. A later owner decision selected the app ESP-IDF
pseudo-random behavior; the provider is now wired and hardware-tested in the
checkpoint at the end of this file. This host test still does not validate
networking or physical STA RX.

## Cross-core synchronization probe for lwIP prerequisites — 2026-12-04

The cross-core kernel-primitives gate was exercised on the Tab5 v1.3 using an
isolated RAM-only profile. Result: 64 rounds; 8,192 concurrent `maia_time_us`
reads and 8,192 `maia_tick_get` reads; one blocked queue send, 62 blocked
receives, one semaphore wait and one mutex wait; zero errors. The host
`scheduler_smp_test` now also checks the remote IPI kick for notifying a blocked
task on core 1 from core 0.

This validates only the Maia primitives used by `sys_arch`; it does not link
lwIP or `sys_arch.c`, test Wi-Fi frames, or authorize DHCP/DNS/RNG. `maia_tick_get`
is read under the P4 SMP global kernel lock. `maia_time_us` remains an
unserialized SoC-timebase read: the probe observed nondecreasing reads per core
but does not prove simultaneous snapshot ordering, precision or WCET.

The RAM runner did not write flash and reset the device via RTS. A subsequent
CLI `uname` attempt timed out, so the flash application's shell/desktop state
after reset is **NOT VERIFIED** in this unit. Full results, build commands and
limitations are in [the audit](audits/native-smp-sync-probe-2026-12-04.md) and
[hardware evidence](hardware/EVIDENCE.md#maia-primitivas-de-sincronizacao-smp-no-tab5--2026-12-04).

Follow-up completed in the checkpoint below: the real lwIP core and Maia
`sys_arch` were exercised on the Tab5 in RAM, with DHCP/DNS/RNG and external
traffic still disabled. Product integration remains separate.

## Checkpoint: real lwIP core + Maia `sys_arch` on Tab5 — 2026-12-04

The isolated RAM-only profile `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH` ran the real
lwIP 2.2.0d `tcpip_thread` (`NO_SYS=0`, no `TCPIP_THREAD_TEST`) with
`network/lwip_port/sys_arch.c` on the P4 SMP scheduler: thread on core 1,
client on core 0, `tcpip_callback_wait`/`tcpip_callback`/`tcpip_try_callback`
all delivered, `errors=0`, `MAIA_NATIVE_LWIP_SYS_ARCH_PASS`. Only this profile
allows `libc.a` in the post-link gate (pure string/conversion members). Port
fixes: `noreturn` lwIP assertion hook in `arch/cc.h`; `sys_msleep` macro in
`arch/sys_arch.h` to keep the Maia implementation. Host workflow now uses the
`maia-host` CMake preset (121/121 passed). No flash write; post-reset
application state NOT VERIFIED. No netif, Wi-Fi, DHCP/DNS/RNG or product
integration. See [the audit](audits/native-lwip-sys-arch-probe-2026-12-04.md).

Follow-up completed in the checkpoint below: the same RAM-only profile now
injects a synthetic Ethernet/IPv4 frame through a stub netif; Wi-Fi, DHCP/DNS
and product integration remain separate.

## Checkpoint: native RNG ported from ESP-IDF `esp_random` — 2026-12-04

Owner decision: do what ESP-IDF does instead of qualifying the SAR route.
`soc/espressif/esp32p4/soc_random.c` ports v5.4.2 `esp_random()` (Apache-2.0):
rate-limited `WDEV_RND_REG` reads XORed with the LP timer, no SAR ADC, ratio
from HP_SYS_CLKRST dividers, per-hart timestamp. Two Tab5 RAM runs passed
sanity checks (`MAIA_RNG_READ_PASS`). Output is pseudo-random, as in ESP-IDF
apps; UQ-020 closed by that decision.

## Checkpoint: native `LWIP_RAND` exercised by real lwIP on Tab5 — 2026-12-04

`network/lwip_port/include/lwipopts.h` maps `LWIP_RAND` to
`maia_esp32p4_random`; the RAM-only P4 profile compiles `soc_random.c`. Host
`lwip_sys_arch_test` stubs MMIO and verifies `tcpip_init()` calls the RNG
provider. Tab5 v1.3 RAM execution passed with `lwip_rand=2269761558`,
`init=1 tcpip_core=1 callback_wait=1 callbacks=2 errors=0`, and
`MAIA_NATIVE_LWIP_SYS_ARCH_PASS`. Host suite: 121/121. No flash write;
DHCP/DNS, netif, traffic and product integration remain untested. The output
is pseudo-random, as in the ESP-IDF app without SAR; no entropy/crypto claim.
Checklist updated. Evidence: [audit](audits/native-lwip-sys-arch-probe-2026-12-04.md#addendum-lwip_rand-nativo--2026-12-04).

## Checkpoint: synthetic IPv4/UDP frame through lwIP on Tab5 — 2026-12-04

The RAM-only profile `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH` now registers a stub
netif and injects an Ethernet/IPv4/UDP frame through `netif->input` (`tcpip_input`).
The host test `lwip_sys_arch_test` passed (1/1); on Tab5 ESP32-P4 v1.3, the
real core callback received `MAIA`, confirmed execution on core 1 and released
its packet reference; the client observed `ipv4_udp=1 payload_ok=1
pbuf_ref=1 errors=0` and `MAIA_NATIVE_LWIP_SYS_ARCH_PASS`. RV32 build and
post-link gate passed. The capture and binaries are in
`../../../maia-rtos-recovery/native-lwip-frame-20261204/`; details and hashes
in [EVIDENCE.md](hardware/EVIDENCE.md#quadro-sintetico-ethernetipv4-no-core-lwip-tab5--2026-12-04)
and [audit](audits/native-lwip-sys-arch-probe-2026-12-04.md#quadro-sintetico-ethernetipv4-no-tab5--2026-12-04).

The run loaded only segments into RAM, without flash writes. Still
untested: physical Wi-Fi/STA, DHCP, DNS, external traffic, connectivity or
product integration; application state after reset not verified.
Next small unit: validate connection/authentication and STA events on Tab5
with a real network; handle IPv4 only after the DHCP path is implemented.

Run on Tab5 on 2026-12-04: transport, RPC and the
`StaDisconnected` event (reason=15, handshake) worked. Association failed.
Caution: do not send serial commands to the restored reference firmware — the
input goes to the GUI app fields (the old check with "same
credentials" was invalid). Owner's test network: SSID `Monteiro`; use of the
password authorized, passed via `MAIA_WIFI_PASSWORD` (logs mask it).
Follow-up: antenna switch ported, scan on all channels, BSSID/RSSI
log; fixed BSSID (-54 dBm), reading the config on the C6 confirming
SSID/password, `nvs_enable` and a prior disconnect did not change `reason=15`. In the
capture where the owner connected through the reference GUI (SDIO 40 MHz), there was also no
`connected`/`got IP`. Next step: UQ-022 — test another AP (e.g.
WPA2 hotspot without mesh/PMF) to separate the AP from C6/RF.
Update: native association PASSED on the `MONTEIRO_GSM BAHIA 2.4G` network
(same test password; `--wifi-ssid "MONTEIRO_GSM BAHIA 2.4G"`): `StaConnected`,
`STA: associated`, disconnect reason=8, app restored. Use this network for the
next gates (STA RX/TX in lwIP, DHCP, DNS).
Update: lwIP + STA netif + DHCP integrated into the product and validated on Tab5
(lease 192.168.1.34/24, rx/tx without errors, release on disconnect). The runner
`--wifi-sta-test` now sends two `wifi status` and reports `ipv4_bound`; use
`--capture-seconds 130`. Next gate: DNS (`LWIP_DNS=1`, server via DHCP)
and then SNTP/HTTP and spontaneous reconnection.
[Evidence](hardware/EVIDENCE.md#native-lwip-sta-netif-with-dhcp-on-tab5--2026-12-04).
Update (05/12): DNS + shell `ifconfig`/`nslookup` validated on Tab5
(`example.com` → 172.66.147.243). Then, `ping 192.168.1.1 1` received an
Echo Reply (109.550 ms, 0% loss); the runner also reports `ping_reply`.
Native SNTP for `sntp` also validated: `pool.ntp.org` synchronized and `date`
showed increasing UTC; the clock stays in RAM/monotonic, without persistence in the RTC
or `CLOCK_REALTIME` support. Next: HTTP client. Text browser proposal:
`examples/modules/browser/MaiaBrowser_Project_Plan.md` (future).
[Evidence](hardware/EVIDENCE.md#native-dns-and-shell-network-commands-on-tab5--2026-12-05).
[ICMP evidence](hardware/EVIDENCE.md#native-ipv4-icmp-echo-ping-on-tab5--2026-12-05).
[SNTP evidence](hardware/EVIDENCE.md#native-sntp-and-utc-date-on-tab5--2026-12-05).
[Evidence](hardware/EVIDENCE.md#native-sta-association-passes-on-a-second-ap--2026-12-04).
[Evidence](hardware/EVIDENCE.md#sta-association-follow-up-antenna-switch-diagnostics-reference-capture--2026-12-04).

## Native BSD sockets API on the P4 — 2026-12-05

The product profile enables `LWIP_NETCONN=1`/`LWIP_SOCKET=1` and compiles
`api_lib.c`, `api_msg.c`, `netbuf.c`, `err.c` and `sockets.c`; the isolated
profiles keep sockets disabled. The port uses the MaiaRTOS `sys_arch` and
`LWIP_ERRNO_STDINCLUDE` for the Newlib errno. There is no FreeRTOS runtime nor
unified POSIX/VFS descriptors.

`tcp-probe <host> [port]` is only an HTTP/1.0 HEAD transport smoke: DNS
via the existing API, nonblocking IPv4 socket, `select` up to a deadline, send,
validation of the `HTTP/` prefix, receive and `lwip_close`. The physical gate on
`example.com:80` passed on Tab5 v1.3; 256 bytes received and socket closed.
P4 build and `lwip_sys_arch_test` + `f0_flash_runner_test` passed; lwIP symbols
present in the ELF and searched FreeRTOS runtime symbols absent.
Protected capture `../maia-rtos-recovery/tab5-lwip-sockets-20261205-1510/`;
factory app restored/verified and shell observed. See
[detailed evidence](hardware/EVIDENCE.md#native-lwip-bsd-sockets-on-tab5--2026-12-05).

Limits: it is not a general HTTP client; HTTPS/TLS, error/timeout testing on
hardware, socket concurrency, VFS/POSIX integration and MaiaScript
bindings were not done. DNS and socket deadline are requested limits
per phase, not WCET; mailbox/scheduling congestion can extend them.
This step was succeeded by the minimal HTTP client below; the historical evidence
of `tcp-probe` remains in the corresponding record.

## Minimal HTTP GET client over lwIP sockets — 2026-12-05

`network/lwip_port/http_client.c` provides `maia_http_get_ipv4`: the caller
resolves DNS, provides the IPv4 address in network byte order and owns the body buffer.
The service sends an HTTP/1.0 GET over a non-blocking socket, uses `select` with a
deadline, limits headers to 1.024 bytes, validates status/`Content-Length` and
supports a body delimited by length or EOF. `Transfer-Encoding` is
explicitly rejected. The shell `http-get <host> [path] [port]` limits the
body to 2.048 bytes and sanitizes control characters before printing.
HTTPS/TLS, redirects, chunked, file writing, VFS and browser remain outside
this unit.

Host validation: `lwip_http_client_test`, `shell_host_contract`,
`lwip_sys_arch_test` and `f0_flash_runner_test` passed (4/4). Build
`maia_m0_image` passed; the image has 1.128.032 bytes and SHA-256
`fe07b3ec3916c0094fb5313aebdd1c8540d730872325dad57036e2ddaafdbaf3`.
On Tab5, this binary produced `http-get: HTTP status=200 body=577 bytes`.
In the full run, SNTP expired (`pool.ntp.org`) and `date` remained without
synchronization; the global runner was FAIL on those two criteria, although
`http_get=true`. Restore of the original app was verified by the hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`, and the
original shell was observed.
Capture: `../../../maia-rtos-recovery/tab5-http-get-final-20261205-1625/`.

Next small unit: evaluate MaiaBrowser resource loading or
saving responses to a file; keep TLS and more complex transfer protocols
as separate tasks.

## Native streamed HTTP download to MaiaVFS — 2026-12-05

Read [the download evidence](hardware/EVIDENCE.md#native-streamed-http-download-to-maiavfs-on-tab5--2026-12-05)
and the latest [STATUS.md](plans/STATUS.md) entry before extending this unit.
The HTTP service now exposes a binary streaming sink while retaining the
buffered GET wrapper. The native shell command
`http-download <host> <path> <file> [port]` writes at most 64 KiB to a new
`/sd` or `/usb` VFS file, rejects collisions, syncs on success and removes new
partial files on failure where VFS cleanup succeeds.

Host selection passed 5/5 and the native P4 image built. Physical download
acceptance remains **NOT RUN**: the exact image booted, but STA disconnected
with reason 15 before DHCP/DNS. A bounded VFS sync retry and callback deadline
check were added after that attempt, so the final image has not been flashed.
The safeguarded runner
restored the factory app and verified the original shell. Recovery artifacts:
`../../../maia-rtos-recovery/tab5-http-download-20261205-1636/`.

Next small task: repeat the HTTP download/readback/removal gate with the
existing runner when Wi-Fi association is available. Preserve the individual
download evidence even if the unrelated SNTP/date gate fails; do not mark the
download hardware-tested until the file is read back and removed on the Tab5.

## Final-image HTTP download acceptance — 2026-12-05

The safeguarded runner was rerun on the Tab5 with final image SHA-256
`08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`.
Association, DHCP, DNS, gateway ping, HTTP GET, streamed download, full
readback, removal, SNTP and date checks all passed. The file contained the
577-byte `example.com` response; after `rm`, `cat` confirmed the path was
absent. Runner report: `probe_pass=true`, no fatal marker, and factory app
restoration verified with the expected hash. The initial reason-15 attempt
above is historical and is superseded for final-image download acceptance.

Sanitized capture and backups:
`../../../maia-rtos-recovery/tab5-http-download-20261205-2135/`. The command's
failure paths and 64 KiB limit remain host-tested only. The existing-
destination check was completed in the follow-up below; keep remaining edge
validation separate from TLS or browser work.

## Final-image HTTP destination collision acceptance — 2026-12-05

The safeguarded runner now downloads a file, reads it, repeats the same
download to that existing path, reads it again, and compares the complete
readback output before removing it. Host regression passed. On the Tab5,
`destination exists; choose another file` was observed and the two readbacks
matched; removal and factory-app restoration were also verified.

Artifacts:
`../../../maia-rtos-recovery/tab5-http-collision-20261205-2150/`. Report:
`probe_pass=true`, `download_collision_refused=true`,
`download_preserved_after_collision=true`, no fatal marker, and
`restore_verified=true`. The next small task is a controlled target test of
the 64 KiB body limit and partial-file cleanup; HTTP failures remain outside
the current evidence.

## Controlled HTTP download edge-test preparation — 2026-12-06

Read [the latest edge-test evidence](hardware/EVIDENCE.md#controlled-http-download-edge-fixture-on-tab5--2026-12-06),
the corresponding [status](plans/STATUS.md), and the owner checklist before
continuing.

The local fixture and dedicated `--wifi-download-edge-test` runner path are
implemented. The fixture binds only to the explicitly supplied IPv4 address.
Host CTest passed 123/123 after the final runner changes. The P4 product image
was rebuilt and remains byte-identical to SHA-256
`08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`.

Two safeguarded Tab5 attempts associated and received DHCP `192.168.1.34/24`,
but could not reach the fixture host `192.168.1.16`: the second attempt's
single ping got no reply and both HTTP downloads timed out. The host firewall
was disabled, host-to-gateway ping passed, and the fixture saw no device
requests. AP client isolation is plausible but not confirmed. Do not claim
the size-limit or partial-file hardware tests passed; the files being absent
after a connection timeout is not partial-write cleanup evidence.

Both reports and sanitized captures are outside the repository at
`../maia-rtos-recovery/tab5-http-download-edge-20261206-01/` and `-02/`.
Restoration was verified on both; the second run also observed the restored
`msh>` shell and original app SHA-256
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.

Next: resume the same runner once the host is reachable from the Tab5's
associated network (or peer-to-peer LAN access is enabled). Keep the C6 and
firmware unchanged; the earlier timeout cause is not established. The
successful run below supersedes this pending acceptance.

## Final-image HTTP edge acceptance — 2026-12-05

Read [the final edge evidence](hardware/EVIDENCE.md#final-image-http-size-limit-and-truncated-body-acceptance--2026-12-05)
and the latest status/checklist before continuing. The native image above
passed the dedicated protected runner on the owner's confirmed network,
using fixture `192.168.1.27:18080`. DHCP was `192.168.1.34/24`; the fixture
logged both requests from that address. Header-declared 65,537-byte rejection
and cleanup after sending 1,024 of 2,048 declared bytes passed, with the exact
expected shell errors and both paths absent. No fatal marker occurred.

Report: `probe_pass=true`, `restore_verified=true`,
`restore_shell_seen=true`; the restored app hash is unchanged. Artifacts:
`../maia-rtos-recovery/tab5-http-download-edge-20261206-04/`. The directory
retains the earlier date naming; the local test date was December 5.
Attempt `-03` was interrupted before flash writes and is not acceptance
evidence. The local fixture has been stopped.

Do not repeat the earlier inference that a ping to the restored reference
firmware proves native-image reachability failure. The owner clarified the
reference firmware does not maintain its Wi-Fi connection. The earlier
macOS association message also did not establish that the Mac was offline;
AP isolation and the old timeout cause remain unconfirmed.

State: HARDWARE-TESTED, LIMITED for these two failure cases. Firmware source
is unchanged; host CTest remains 123/123. Other HTTP/VFS errors, power loss,
TLS and POSIX replacement remain unqualified. The separate EOF-delimited
overflow test below supersedes the former undeclared-length limitation.

## EOF-delimited HTTP overflow acceptance — 2026-12-05

Read [the evidence](hardware/EVIDENCE.md#close-delimited-http-body-overflow-on-tab5--2026-12-05),
latest status and checklist before continuing.

The fixture's `/close` sends exactly 65,537 bytes in an HTTP/1.0 response with
no `Content-Length` or `Transfer-Encoding`, then closes. The native
`maia_m0_image` rejected the stream while receiving it with the existing
64 KiB error, and `cat` verified the new `/sd/c87e48580.bin` destination was
removed. In the same protected runner execution, the declared-oversize and
truncated-body checks passed too. The fixture log records all three device
requests from `192.168.1.34`.

Host targeted CTest passed 2/2. No firmware source or image changed; image
SHA-256 remains `08d0b2d931952cc79fed0d2c1eacc6bfa3de6dcaa9eb0dfd0aaac6c32bb22c95`.
Report has `probe_pass=true`, `restore_verified=true`, and
`restore_shell_seen=true`; factory image hash matches the prior evidence.
Artifacts are in
`../maia-rtos-recovery/tab5-http-download-no-content-length-20261205-01/`.
The fixture has been stopped.

`wifi status` showed RX error counter 7 during this run; it did not prevent
the HTTP checks and remote status was 0, but its source is not diagnosed.
This only qualifies a finite 65,537-byte close-delimited response. Other
transport/VFS failures, TLS and POSIX replacement semantics remain
unqualified. Next small task should be selected from the P4 checklist; do not
infer broader HTTP reliability from this edge case.

## HTTP download VFS failure regression — 2026-12-06

Read [current status](plans/STATUS.md), the P4
[checklist](plans/CHECKLIST_P4_NO_FREERTOS.md), and the
[host test evidence](hardware/EVIDENCE.md#host-injected-http-download-vfs-failures--2026-12-06).

Added `http_download_vfs_failure_test`, which invokes the actual shell command
with controlled HTTP/DNS and VFS implementations. The success path and write
failure after partial content, sync failure, and close failure with cleanup
retry all passed. The test verifies explicit error messages, close retries,
and unlink of the new destination.

Validation on macOS arm64 / Apple Clang 21.0.0: focused build passed, related
CTest passed 4/4, and `git diff --check` passed. No firmware image was built
or flashed. **Hardware failure injection is NOT RUN**; these stubs do not
qualify FatFs/SD physical errors or cleanup under actual media failure.

Files changed: `CMakeLists.txt`,
`include/maia_shell/maia_shell.hpp` (test-only friend access guarded by a
test macro), `tests/host/http_download_vfs_failure_test.cpp`,
`docs/hardware/EVIDENCE.md`, `docs/plans/STATUS.md`,
`docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff.
Not implemented: changes to production download/VFS behavior or physical
fault injection. Next: select another small unchecked P4 checklist item;
do not treat this host test as hardware acceptance.

## C6 SDIO IRQ-only diagnostic — 2026-12-06

Read the current F7 checklist, status, and C6 SDIO/RPC evidence before testing.
The task was to make a diagnostic-only P4 image with periodic C6 status polling
disabled, test `wifi scan`, and retain the normal fallback in the default build.
No C6 firmware changes were in scope.

The opt-in image and the default image both built and passed image-structure
validation. Host CTest passed 3/3:
`tab5_sdio_irq_test`, `tab5_c6_rpc_test`, and `f0_flash_runner_test`. The
diagnostic marker is present only in the opt-in binary.

In the protected Tab5 test, the IRQ-only image logged the SDIO route and
diagnostic marker, then `no INIT event after 5 s`; `wifi scan` failed without a
fatal marker. The standard image with polling found 7 access points and showed
the C6 link/RPC ready. Both runs restored the same factory app hash and the
restored `msh>` shell was captured. Raw reports and logs are archived under
`../../maia-rtos-recovery/tab5-sdio-irq-only-20261206/` and
`../../maia-rtos-recovery/tab5-sdio-default-control-20261206/`.

**Conclusion:** the A/B shows successful scan only with fallback in this
execution; it does not isolate whether the IRQ line failed to signal or the
service path failed later. Keep the 100 ms fallback and leave physical IRQ
validation unchecked. Details:
[hardware evidence](hardware/EVIDENCE.md#teste-ab-do-perfil-irq-only-sdio-do-c6--2026-12-06),
[status](plans/STATUS.md), and
[checklist](plans/CHECKLIST_P4_NO_FREERTOS.md).

Implemented: opt-in diagnostic profile; no default behavior change.
Not implemented: fallback removal or proof of physical IRQ delivery.
Files changed: `CMakeLists.txt`, `boards/m5stack/tab5/c6_link.c`, hardware
evidence, status, checklist, and this handoff.
Test results: focused CTest 3/3; both images built; IRQ-only scan failed,
default-polling scan passed; both restorations verified.
Hardware evidence: Tab5 ESP32-P4 rev v1.3 captures and reports archived in
`maia-rtos-recovery`.
Known risk: the missing INIT is not yet localized to IRQ assertion, ISR
delivery, or service handling.
Next small task: instrument a bounded IRQ/notification counter in the
diagnostic path or inspect the existing latch/notification sequence before
another protected run; keep the production fallback enabled.

## C6 SDIO IRQ counter follow-up — 2026-12-06

The bounded instrumentation and a second protected IRQ-only run are complete.
Read [hardware evidence](hardware/EVIDENCE.md#contadores-do-perfil-irq-only-sdio-do-c6--2026-12-06)
and the matching [status](plans/STATUS.md) before further C6 IRQ work.

Implemented: saturating single-writer counters in the opt-in profile, a host
test for saturation, build-profile isolation, and captured on-device results.
Not implemented: physical IRQ validation, fallback removal, or a fix for the
missing INIT event.
Files changed: `CMakeLists.txt`, `boards/m5stack/tab5/c6_link.c`,
`boards/m5stack/tab5/c6_irq_diag.h`, `tests/host/tab5_c6_irq_diag_test.c`,
hardware evidence, `docs/hardware/OPEN_QUESTIONS.md`, status, checklist, and
this handoff.
Test results: focused CTest 4/4; default and IRQ-only P4 image builds passed;
diagnostic marker is present only in the opt-in image; `git diff --check`
passed.
Hardware evidence: IRQ-only run had zero callbacks/latches/notifies/wakes and
484 wait timeouts, while the initial remote `int_raw` read was `0x00484800`.
The scan failed, with no fatal marker. Protected restoration verified and the
original shell returned.
Known risks: this localizes the failure to before the registered callback in
this run, but does not establish whether the C6 asserted the physical line or
why the P4 handler was not invoked. Keep the 100 ms polling fallback.
Next small task: execute UQ-023 by inspecting/recording P4 controller status
and enable state plus C6 interrupt-enable state using verified references; do
not infer electrical assertion from remote `int_raw` or invent MMIO values.

## C6 SDIO global interrupt gate fixed and validated — 2026-12-06

Read the current [hardware evidence](hardware/EVIDENCE.md#gate-global-de-irq-do-sdhost-no-tab5--2026-12-06),
[UQ-023](hardware/OPEN_QUESTIONS.md#uq-023-c6-sdio-irq-delivery-to-p4),
[status](plans/STATUS.md), and the F7 section of the owner checklist before
continuing.

Implemented: SDHOST `CTRL.INT_ENABLE` global gate is enabled alongside the
slot-1 SDIO mask with ownership-aware cleanup. Read-only host/CCCR/CLIC
snapshots and successful-path IRQ counters are available only in the opt-in
diagnostic profile. UQ-023 is closed by the protected Tab5 run.
Not implemented: removal of the default 100 ms status fallback; no logic
analyzer waveform was captured. C6 firmware remains unchanged.
Files changed: `CMakeLists.txt`, `boards/m5stack/tab5/c6_link.c`,
`boards/m5stack/tab5/sdio_c6.c`, new `boards/m5stack/tab5/sdio_irq_control.h`,
`include/maia/boards/tab5_sdio.h`, `include/maia/soc/esp32p4_sdio_irq.h`,
`soc/espressif/esp32p4/soc_tab5_sdio_irq.c`, host tests, hardware evidence,
OPEN_QUESTIONS, status, checklist, and this handoff.
Test results: focused CTest 5/5; default and diagnostic P4 image builds passed;
diagnostic strings are absent from the default image; `git diff --check` passed.
Hardware evidence: callback=2, latch=1, notify_ok=2, wait_ok=2, no errors or
timeouts; INIT and six-AP scan succeeded with periodic polling disabled.
`probe_pass=true`, no fatal marker, and factory-app restoration verified.
Known limitations: no electrical waveform capture; STA remained disconnected
and had no IPv4 during this scan. The default polling fallback is intentionally
retained pending a separate removal decision.
Next small task: decide whether to remove the 100 ms fallback only after
reviewing this evidence and the remaining SDIO shared-host/microSD behavior.

## SAR entropy seed port for TLS — 2026-12-06

- Owner chose `sar_port`: port ESP-IDF v5.4.2 `bootloader_random_enable/
  disable` for a TLS seed. `LWIP_RAND` stays on the pseudo-random
  `maia_esp32p4_random`.
- New: `include/maia/soc/esp32p4_entropy.h`,
  `soc/espressif/esp32p4/soc_entropy_sar.c` (Apache-2.0 attribution in the
  header), host test `esp32p4_entropy_sar_test`, RAM probe
  `tests/hardware/native_sar_entropy_probe.c` (CMake option
  `MAIA_NATIVE_PROBE_SAR_ENTROPY`, run with
  `run_native_scheduler_probe.py --success-marker MAIA_SAR_ENTROPY_PASS
  --failure-marker MAIA_SAR_ENTROPY_FAIL` using the ESP-IDF Python env at
  `~/.espressif/python_env/idf5.4_py3.14_env/bin/python`).
- Status: HARDWARE-TESTED for enable/collect/exact restore on Tab5 v1.3
  (2 RAM loads, 4 × 64 bytes). Not statistically qualified (UQ-024). The call
  holds the global kernel lock for ~1.2 ms and must not overlap PSRAM MPLL or
  other SAR/REGI2C/`PMU_RF_PWC` users.
- Next: generic `maia_entropy_get_bytes` service seeded once after PSRAM init
  and feeding a standard DRBG; then pin Mbed TLS (check entropy macros for the
  selected major version), CA/hostname/time checks, HTTPS GET of
  `https://www.maiaplatform.org/robots.txt` (200, 69 bytes), and negative tests.
  Evidence: [EVIDENCE.md](hardware/EVIDENCE.md#fonte-de-entropia-sar-adc-portada-do-bootloader-esp-idf--2026-12-06).

## Mbed TLS CTR_DRBG entropy service — 2026-12-06

- Generic service `services/entropy.c` / `include/maia/services/entropy.h`
  (no SoC registers). Board seeds it once in `boot_main.c`
  `seed_system_entropy()` right after `maia_display_init` (PSRAM MPLL done,
  only other REGI2C user) and before task creation/core 1. Use
  `maia_entropy_mbedtls_rng` as `f_rng` for the TLS client.
- Mbed TLS 3.6.8 LTS vendored in `third_party/mbedtls` (provenance in its
  README); CMake helper `maia_add_mbedtls_drbg()` and library
  `maia_mbedtls_drbg`. Extend the Maia config, not upstream files.
- Boot-only context test must use `maia_sched_started()`, not
  `maia_sched_online_cores()` (core 0 is online after `maia_sched_init`).
- `SRAM_LOW` is tight (~16 KiB stack ends 0xC0 below the limit): new static
  BSS may overflow it; keep large buffers on stack/heap or high SRAM.
- Evidence: EVIDENCE.md "DRBG de entropia Mbed TLS semeado pelo SAR no produto".
- Next small task: Mbed TLS TLS client over lwIP sockets (no ESP-IDF net
  glue), then CA anchors, hostname check and invalid-clock refusal.

<a id="cliente-https-verificado-sobre-lwip--2026-12-06"></a>
## Verified HTTPS client over lwIP — 2026-12-06

- Implemented: Mbed TLS 3.6.8 TLS 1.2 client, verified CA/hostname, mandatory
  SNTP wall clock, `https-get` shell command, ISRG Root X1 anchor, and the
  generic HTTP parser over a private transport contract. PEM/base64 support
  and Maia monotonic millisecond time are enabled without adding an OS shim.
- Host: all 129 CTests pass, including the TLS fixture's valid, unknown-CA,
  wrong-host and invalid-clock cases. The negative cases sent no HTTP request.
  The HTTPS hardware runner option is covered by `f0_flash_runner_test`.
- P4: `maia_m0_image` builds with ESP RISC-V GCC
  `esp-14.2.0_20241119`; image SHA-256
  `61029a3d49c0ecacfafc9d15f66787d700a20723cf4230668941df77a8685e3e`
  (1,229,280 bytes), structural image validation passed.
- Hardware attempt 2026-12-07: the protected runner validated the factory
  backup, flashed the product image and verified its write hash. Serial capture
  produced no recorded boot or `probe-boot-1.log`; after more than 18 minutes,
  the runner was interrupted through its guarded restore path. It verified the
  factory-app hash and observed `msh>`. Report: `boots: []`, `probe_pass: false`,
  `restore_verified: true`, `restore_shell_seen: true`. HTTPS was NOT RUN
  in this attempt. Artifacts:
  `../../maia-rtos-recovery/tab5-https-20261207-1702/`.
- Follow-up: the runner bounds serial writes and no longer drains the tty.
  The mixed profile reached plain HTTP 200/577 bytes but stopped at the
  echo of `http-download`; the cause is unknown. The dedicated
  `--wifi-sta-test --https-test` profile removes the HTTP/SD prerequisite,
  requires DHCP, SNTP, `date`, the exact MaiaPlatform response, and
  disconnect, and reports `example.com` separately. In the dedicated Tab5
  run, DHCP and SNTP passed, but both TLS certificate checks rejected the
  peer. No verified GET reached HTTP. Both runs restored the factory app,
  had its hash verified, and observed `msh>`. See
  [EVIDENCE.md](hardware/EVIDENCE.md#cliente-https-verificado-sobre-lwip--2026-12-06).
- MaiaPlatform's served chain uses P-384 intermediate keys and ECDSA/SHA-384
  signatures. Enabled both without changing ISRG Root X1, TLS 1.2 suites, or
  verification policy. A host fixture reproduced the original rejection and
  now passes (129/129 full host suite); the new P4 image passed structural
  validation. On Tab5, DHCP and SNTP passed, MaiaPlatform returned
  `https-get: timed out`, and `example.com` still failed certificate
  verification. The factory app and `msh>` were restored and verified.
  [Evidence](hardware/EVIDENCE.md#suporte-a-p-384sha-384-na-cadeia-x509--2026-12-07).
- Limits: TLS 1.2, IPv4 GET, 2,048-byte shell body cap, 1,024-byte header cap;
  no redirect/chunked/persistent connections. SAR seed quality remains open
  (UQ-024).
- Final protected acceptance: timing isolated the timeout to TLS
  (28,158 ms inside Mbed TLS vs 223 ms explicit socket wait). Shell budget
  is now 45 s after DNS; the HTTPS runner waits 60 s after each GET and
  requires a 300 s capture. Focused host tests passed 4/4 and the final P4
  image passed the structural gate. The first final-image boot failed
  closed when SNTP timed out. On retry the same image synchronized,
  returned HTTP 200/69 bytes from MaiaPlatform, rejected `example.com`,
  and restored the factory app (verified hash and `msh>`). HTTPS is
  HARDWARE-TESTED for this limited scope. No timing code is in the product.
  [Evidence and procedure](hardware/EVIDENCE.md#aceitação-do-get-https-verificado-no-tab5--2026-12-07).

## SNTP retry window on Tab5 — 2026-12-07

- The BSP stopped waiting after 8 s, before lwIP's receive timer and
  first retry delay (15 s each) could both expire. It now waits 40 s
  after DNS, without changing lwIP's backoff or time validation. The
  private serial runner allows 55 s after `sntp`; capture minimum is
  340 s for the mixed STA/HTTP/microSD profile and still 300 s for HTTPS.
- Focused CTest 3/3. The real lwIP client and Tab5 wrapper in the host
  regression send exactly two requests per case. Loss of both replies
  leaves the fresh clock invalid; a reply only to the second request
  sets the expected UTC time. The structural P4 image gate passed.
- Product image on Tab5: DHCP, public SNTP, UTC `date`, verified
  MaiaPlatform GET (200/69 B), `example.com` certificate rejection and
  disconnect. The reference app hash and restored `msh>` were verified.
- Diagnostic image (UDP 18123): the LAN fixture got no requests. Both SNTP
  commands timed out, `date` stayed invalid and both GETs refused to
  start TLS. Reference app hash and shell restoration verified again.
  The controlled second-reply case is NOT RUN on hardware; repeat only
  with a fixture reachable from the Tab5.
- The initial missing or rejected reply in earlier runs is not explained
  by this fix. Next small task: measure TLS handshake variability
  without changing the trust policy.
  [Evidence](hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).

## TLS handshake variability on Tab5 — 2026-12-07

- Added opt-in `MAIA_DIAGNOSTIC_HTTPS_TIMING`; default product image remains
  free of the `[TLS_TIMING]` marker. The diagnostic image is
  `e8199088a88045119fc7541f5c9b843a8a350567cd2905c146b5942c2eb8ffd2`;
  normal image is `51b059fda9745ba5df6035b9b83a9d165d61e32151bb4f7aa8261e3550816b07`.
- Focused host tests pass 2/2. Runner now validates exact requested samples,
  exact positive GET count, the certificate-negative control and CRLF serial
  timing lines.
- Tab5 produced five verified MaiaPlatform GETs, all 200/69 bytes, and
  rejected the `example.com` certificate control. One raw DNS address was
  observed. Handshake wall time: min 28,053 ms, median 28,213 ms, max
  33,807 ms; one sample had 4,631 ms explicit socket wait. This is a five-run
  observation, not a worst-case bound.
- Original runner report was false-negative because its first parser rejected
  CRLF. The raw capture and report remain unchanged; `timing-reanalysis.json`
  records hashes and the corrected extraction. Reference app restoration,
  hash and `msh>` were verified.
- OpenSSL 3.6.2 with TLS 1.2, SNI and hostname verification accepted the
  separately observed `example.com` chain using the host trust store. This
  does not establish trust on the Tab5; keep `example.com` as the expected
  negative control while the device ships only ISRG Root X1.
- Evidence and complete sample table:
  [hardware/EVIDENCE.md](hardware/EVIDENCE.md#variabilidade-do-handshake-tls-no-tab5--2026-12-07).
- Next small task: use these measurements as a baseline before changing TLS
  timeout or crypto behavior; keep the trust policy unchanged.

## SNTP controlled retry recheck — 2026-12-07

- Reused the validated UDP-18123 diagnostic image with a new recovery
  directory. Tab5 associated and got DHCP `192.168.1.25`; the host fixture
  bound `192.168.1.16:18123`, but received zero requests. Both SNTP commands
  timed out, `date` stayed invalid, TLS correctly refused to start, and the
  reference app/hash/`msh>` were restored.
- A host Wi-Fi query after the run showed it was not on the SSID observed by
  the Tab5. This is a plausible reachability issue, not a proven root cause;
  no host firewall or network settings were changed.
- That attempt remained **NOT RUN on hardware**. Raw logs and hashes:
  [SNTP recheck evidence](hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).
- A later controlled run below supersedes the pending hardware status; this
  earlier zero-request capture remains historical and its cause is unconfirmed.

## SNTP controlled recovery accepted — 2026-12-07

The existing UDP-18123 diagnostic image was rerun with the host connected to
the Tab5 SSID. Host fixture `192.168.1.31:18123`; Tab5 DHCP address
`192.168.1.25`, SSID `MONTEIRO_GSM BAHIA 2.4G`. Four requests were observed:
drop at 0.000 s, drop at 30.594 s, drop at 69.738 s, reply at 99.722 s.
The first synchronization timed out and `date` stayed invalid; the second
received the reply on its second request, synchronized, and reported UTC.
Intervals within each pair were 30.594 s and 29.984 s. MaiaPlatform HTTPS
returned 200/69 bytes; `example.com` remained correctly rejected. The runner
reported `controlled_pass=true`, `probe_pass=true`, no fatal, and restoration
of the expected factory-app hash plus `msh>`.

The artifact directory is
`../../maia-rtos-recovery/tab5-sntp-controlled-retry-20261208/`; its suffix
differs from the local capture date. Logs also report `SDIO IRQ route lost;
polling fallback active` and one RX error; neither blocked this test, but this
does not validate the IRQ path. The earlier two zero-request attempts remain
unexplained. No source change or image rebuild occurred; the existing
diagnostic image was flashed for the test and the backed-up factory app was
restored. See
[hardware evidence](hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).

Next: select another independent P4 checklist item; the controlled SNTP
recovery gate is no longer pending.

## C6 SDIO rearm trace — 2026-12-08

The latest unit adds opt-in `MAIA_DIAGNOSTIC_C6_IRQ_TRACE`. It captures the
existing SDHOST and CLIC snapshots on a rearm failure while retaining the
standard 100 ms polling fallback. The default image contains no trace marker;
the diagnostic image does. No C6 firmware or host network settings changed.

Focused host tests passed 2/2, including simulated SDIO route-map and CLIC
configuration drift. Both default and trace P4 images passed the image gate.
The protected 300 s Tab5 run associated, synchronized SNTP, completed the
trusted HTTPS GET and rejected `example.com`; counters showed 2 callbacks,
1 latch, 2 notifications/wakes, and `rearm_err=0`. The route-loss condition
did not recur. Factory app hash
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06` and
`msh>` were verified.

The earlier generic route-loss event occurred during the first local-fixture
SNTP command. The exact fixture was not repeated because the host was not
connected to the Tab5 SSID; no network configuration was changed. Do not infer
the cause from this non-reproduction or remove the fallback. See [UQ-025](hardware/OPEN_QUESTIONS.md#uq-025-causa-da-falha-de-rearm-da-irq-sdio-do-c6),
[hardware evidence](hardware/EVIDENCE.md#diagnóstico-da-rota-irq-sdio-do-c6--2026-12-08),
[status](plans/STATUS.md), and the [F7 checklist](plans/CHECKLIST_P4_NO_FREERTOS.md).

Follow-up (same day): the exact UDP-18123 SNTP fixture was repeated with a
trace image built with `-DSNTP_PORT=18123` (SHA-256 `d1cc632d…f684fe`), host
`192.168.1.31` on the Tab5 SSID. Four requests (drop, drop, drop, reply at
100.888 s); `controlled_pass=true`, `probe_pass=true`, HTTPS 200/69 B,
`example.com` rejected, factory app restored. No `rearm-failure` or route-loss
line appeared. The failure remains unreproduced and its cause unknown.

Next: keep F7 fallback removal pending; if the route loss recurs under the
trace image, compare `armed` versus `rearm-failure` snapshots. Otherwise select
another independent P4 checklist item.

## HTTP chunked response decoding — 2026-12-08

Implemented strict HTTP/1.1 chunked body decoding in the shared HTTP client.
The parser bounds decoded bytes by `max_body_bytes`, supports fragmented
chunks, visible chunk extensions and bounded/validated trailers, and rejects
malformed framing, duplicate transfer-encoding, other transfer codings, and
responses combining `Content-Length` with `Transfer-Encoding`.

Focused host regressions passed 3/3 (`lwip_http_client_test`,
`https_client_test`, `http_download_vfs_failure_test`). The fixture/runner
regression also passed with
`python3 -B tests/host/f0_flash_runner_test.py`. A clean ESP32-P4 product image
passed `maia_m0_image`; SHA-256
`28d07eeb978291f847697a301b9f1a092da5f59febc141a08b65005ccf5b09fd`.
On the Tab5, the fixture recorded `/chunked` with status 200 and the shell
received the decoded 23-byte final body. The response used two chunks, an
extension and a trailer. The runner's original `probe_pass=false` resulted
only from a lost single ICMP ping; DHCP, HTTP response, decoded body, STA
disconnect and verified factory-app restoration succeeded. The chunked profile
now treats ping as diagnostic, and a host regression verifies that a valid GET
is not rejected for ICMP packet loss. See the [hardware evidence](hardware/EVIDENCE.md#http-chunked-response-decoding-on-tab5--2026-12-08).

## Same-origin HTTP/HTTPS redirects — 2026-12-08

The shared HTTP client now follows 301/302/303/307/308 for at most five hops.
Only the same protocol, hostname and effective port are accepted. Relative,
absolute and protocol-relative references are resolved and dot segments are
normalized without another DNS lookup; the original IPv4 and one deadline are
retained. Intermediate bodies are not sent to the sink. HTTPS creates a fresh
connection and repeats certificate verification at each hop. Missing,
duplicate, malformed, cross-origin and protocol-changing Locations return
explicit redirect errors; shell commands report these and redirect-limit
failures.

Focused host regressions passed 3/3 (`lwip_http_client_test`,
`https_client_test`, `http_download_vfs_failure_test`), including path/query
resolution, redirect bodies excluded from the sink, unsupported origins,
missing/duplicate Location, loop/limit, and a verified TLS redirect with two
connections. P4 `maia_m0_image` passed the structural image gate: 1,239,328
bytes, SHA-256
`d7a0b6e2abceeeb729a6cbbff0bf2ebfb3500f542e04fc579cd0e1442da19326`.

The protected `--wifi-http-redirect-test` runner profile and the local
`http_download_fixture.py` are implemented. The host runner test passed 1/1,
including the `/redirect` to `/final` flow, intermediate-body exclusion,
credential redaction, and factory-app restoration checks.

Tab5 acceptance is **HARDWARE-TESTED, LIMITED** for one HTTP 302 redirect.
The owner confirmed the SSID and unplugged Ethernet; the host could reach
the gateway via `en1`. The first attempt stopped before HTTP (STA reason
201). The repeat with the same image associated and obtained DHCP. The
fixture logged `/redirect` (302) then `/final` (200) from the Tab5;
the shell showed HTTP 200/23 bytes and the final body only.
Both attempts verified restoration and observed `msh>`. macOS SSID tools
did not confirm the network name, but the successful on-device GETs proved
reachability to the Wi-Fi-bound fixture.
[Evidence and reproduction](hardware/EVIDENCE.md#redirect-http-same-origin-no-tab5--2026-12-08).

Redirects over HTTPS remain **NOT RUN** on the device. HTTP persistent session
acceptance is recorded below; MaiaBrowser integration remains separate work.

## HTTP persistent session on Tab5 — 2026-12-08

The caller-owned HTTP/1.1 session now reuses one socket for sequential GETs.
Host client, HTTPS, VFS, fixture and protected-runner regressions passed;
public header C++98 compilation passed. The P4 `maia_m0_image` build and
structural gate passed (1,242,688 bytes,
SHA-256 `102f304121f1fcb4659d57da4e342eea40eb8daae31be11f7a475ac9a047e801`).

Protected Tab5 acceptance succeeded: STA associated and acquired DHCP; `/ka1`
and `/ka2` each returned HTTP 200, with body IDs and fixture output confirming
the same connection (`connection=3`). The report has `probe_pass=true`, no
fatal, connection reuse confirmed, STA disconnected, and the original app
restored with its verified hash and `msh>`. The final Wi-Fi status reported
`frames rx 523 err 32`; its cause is unknown and not attributed to HTTP.

Artifacts and command details are in
[hardware evidence](hardware/EVIDENCE.md#sessão-http11-persistente-no-tab5--2026-12-08).
HTTPS persistence, concurrent sessions, idle-timeout behavior and MaiaBrowser
integration remain untested.

## UQ-026 staged sampling attempt — 2026-12-08

The RX-counter snapshots are implemented and host-tested. Three protected Tab5
runs (third: after-disconnect 382/0, RSSI -80) restored the original application, but neither reached the host fixture:
the STA associated and acquired DHCP, while ping and TCP connection attempts
to `192.168.1.31` timed out on ports 18080 and 8080. No HTTP GET reached either
fixture, so the staged snapshots around GETs remain unavailable. After-disconnect
snapshots showed 379/0 and 366/0 frames/errors; they do not explain the earlier
32 RX errors. Do not attribute the prior errors to HTTP or SDIO IRQ from these
attempts. Unverified hypothesis: host and Tab5 sit on different access points
without client-to-client forwarding (the owner's router is on another floor).
Superseded: the different-AP hypothesis was refuted (Mac→Tab5 ping works). A
fourth run with the Mac pinging the Tab5 passed with complete staged samples:
2 RX errors appeared between DHCP bound and the first ping, none during the
keep-alive GETs or disconnect. Open: frame type of those errors, and why the
Tab5 reached the host only while the Mac initiated traffic (suspect outbound
ARP; unverified). Details in
[staged samples](hardware/EVIDENCE.md#uq-026--amostragem-staged-obtida--2026-12-08);
earlier attempts in
[hardware evidence](hardware/EVIDENCE.md#uq-026--tentativas-de-amostragem-sem-alcance-ao-host--2026-12-08).

## UQ-026b — C6 power save and Tab5→Mac reachability — 2026-12-08

Added `host_wifi_set_ps`/`host_wifi_get_ps` (ESP-Hosted `Req_WifiSetPs`/`GetPs`,
IDs 270/271, field `type`; values from ESP-IDF `wifi_ps_type_t`) and the shell
command `wifi ps [none|min|max]`; host test `tab5_c6_rpc_test` covers encoding,
range rejection, remote failure and invalid GetPs replies. Runner option
`--wifi-ps` inserts the command after `wifi scan`. Two Tab5 runs confirmed
`Wi-Fi power save: none`, yet Tab5→Mac ping/TCP still timed out without
Mac-initiated traffic. A broad Mac `en1` capture saw no Tab5 frame at all (not
even the DHCP broadcast the router accepted) and no third-party ARP broadcast.
Modem sleep is ruled out; do not patch lwIP ARP or the C6 TX path based on
this. Next: distinguish AP vs. Mac broadcast delivery (monitor mode or another
client). For fixture tests, have the Mac ARP/ping `.25` once after DHCP as a
documented environmental workaround. Evidence:
[UQ-026b](hardware/EVIDENCE.md#uq-026b--power-save-do-c6-e-alcance-tab5mac--2026-12-08).

## UQ-026b — tcpip thread starvation fixed — 2026-12-08

`ping` froze the shell because `tcpip_thread` ran at lwIP's default priority 1
(`MAIA_PRIO_LOW`) while the shell, C6 link, netif and most services run at
NORMAL; the Maia scheduler is strict-priority, so `tcpip_callback` work
(DNS/resolve, ping) waited indefinitely. `lwipopts.h` now sets
`TCPIP_THREAD_PRIO 3` (HIGH, below the LCD service at HIGH+1);
`lwip_sys_arch_test` asserts HIGH. On the Tab5 without Mac-initiated traffic,
gateway ping passed 3/3 and the shell no longer hangs. Tab5→Mac still needs the
Mac to ARP/ping `.25` first (then 3/3): the Tab5's ARP broadcast is not
answered. Keep new lwIP/network tasks at or below NORMAL unless they must
preempt application work, and never leave tcpip below its clients. Evidence:
[tcpip priority](hardware/EVIDENCE.md#uq-026b--prioridade-da-thread-tcpip-e-travamento-do-ping--2026-12-08).

## HTTP keep-alive revalidated after tcpip priority fix — 2026-12-08

Protected hardware run with image SHA-256
`3f2daec7e171e25cad6a5b43ab75b95196d2b6abc5262ad8223f5b5fb89473fa`.
After DHCP, a single Mac ping to Tab5 `.25` succeeded and primed peer ARP.
Tab5 ping to fixture `.31` succeeded; `/ka1` and `/ka2` returned HTTP 200,
27/28 bytes, on fixture connection 3. Report: `probe_pass=true`,
`restore_verified=true`, `restore_shell_seen=true`; RX error count stayed 0
through both GETs and disconnect. Original app hash restored:
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
This validates the networking path with `tcpip_thread` at HIGH but does not
resolve peer broadcast delivery; keep UQ-026b open. Full report and log hashes:
[hardware evidence](hardware/EVIDENCE.md#http-keep-alive-after-tcpip-priority-fix--2026-12-08).

## Second-router ping and owner redirection — 2026-12-08

Without Mac-originated ping to Tab5, native Tab5 `.25` reached router `.2`
(3/3 then 2/3), gateway `.1` (3/3), but not Mac `.31` (0/3). Original app
restored and verified. This is not proof of Mac vs. AP responsibility.
Owner deferred UQ-026b investigation: implement native HTTP server, then
camera. Existing `httpd` aliases `webcam`; its native host functions are stubs,
while reference `platforms/tab5/main/app_main.cpp` uses ESP-IDF httpd and
combines dashboard, VFS download/upload/delete, snapshot and MJPEG. Do not
claim those functions ported or pull ESP-IDF runtime into the native server.
[Evidence](hardware/EVIDENCE.md#tab5-ping-to-second-router--2026-12-08).

## Native read-only HTTP server — 2026-12-08

Owner selected dashboard plus `/sd` listing/download only. Native
`httpd [status|start [port]|stop]` (existing `web`/`webcam` aliases) now
uses `network/lwip_port/http_server.c`, lwIP sockets, one reusable Maia
NORMAL task and the public VFS. The ESP/reference command branch is unchanged;
no new vendor source or foreign OS runtime was imported, and C6 firmware
was not changed. Default port 80; bind is all available IPv4 interfaces.

**HARDWARE-TESTED, LIMITED:** 7/7 related host tests, five HTTP-test repeats,
ASan/UBSan, C++98 public header and P4 image gate passed. Sanitizers exposed
truncated rejection responses when POSIX close discarded unread input;
the service now half-closes output and drains at most 4 KiB/100 ms before
close. Complete response framing remains asserted in the socket test.

Final native image SHA-256
`8f3df4cdbc9b175dc3147f3dc2bcb0998e56cc1db7a1ac22086b1667e5043d8f`:
22 physical HTTP cases passed, including ten oversized-header responses,
exact 9-byte binary download, path/method/body rejection and preservation of
the fixture. Stop refused connection; same-port restart reused task ID 2,
priority 2, 16 KiB stack. Three earlier dashboard attempts in that session
were incomplete (1,072/2,671 bytes), with explicit exchange errors; cause
unproved. Final status was stopped, requests 31, errors 3. Do not erase those
failures or claim stable LAN delivery from the later successful batch.

No upload/delete, directory browsing, TLS/authentication or camera. Root
listing is limited to 32 entries/8 KiB; nested file downloads are supported
up to 1 MiB. One client at a time, 1 KiB request-header limit, 5 s exchange
deadline subject to scheduling/VFS; workspace remains allocated when stopped.
The owner-controlled server exposes read-only `/sd` files to reachable clients.

Controlled `/sd/hs20261208b` fixture was removed; absence was checked by
`hexread` and `ls`. Original application restored with hash verification
and `msh>` observed. Final logs, JSON results and tested image are in
`../maia-rtos-recovery/tab5-http-server-20261208-02/`; first delivery tests
are in `tab5-http-server-20261208-01/`.
Next small unit: research/port licensed SCCB/sensor support before CSI/ISP;
camera remains unimplemented. UQ-026b remains deferred, not resolved.
[Evidence](hardware/EVIDENCE.md#servidor-http-nativo-somente-leitura--2026-12-08).

## Native read-only SCCB and SC2356 probe (2026-12-08)

The current unit adds 16-bit register-address reads with repeated START and
one-byte register writes to the native bit-banged I2C transport, exposes them
through the serialized system-I2C service, and adds
`maia_sc2356_probe()`. The probe reads `0x3107`/`0x3108` at `0x36`, expects
`0xEB52`, and never writes sensor registers or sequences power, reset, MCLK or
CSI. The Espressif SC202CS/SC2356 reference snapshot is version 0.7.1 and
Apache-2.0; no vendor source or ESP-IDF/FreeRTOS dependency was added.

Focused I2C/service/sensor tests, the complete host suite (131/131),
ASan/UBSan, public C++98 header compilation and the P4 structural image gate
passed. The image was not flashed for a camera test. Physical identification
is **NOT RUN**, and the function is not yet wired to a shell/product
diagnostic. Do not infer sensor power/reset/MCLK conditions from GPIO pin
mapping alone.

Read [camera evidence](hardware/EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08)
and locate UQ-027 in [OPEN_QUESTIONS.md](hardware/OPEN_QUESTIONS.md).
Next small unit: resolve the physical clock-route assembly and SC2356 reset/
readiness requirements from primary sources, then add a bounded opt-in ID
diagnostic. Do not assume the GPIO36 clock route from the BSP or pin map;
the official B08 schematic shows an oscillator route and GPIO36 alternatives
marked NC. Keep CSI/ISP/capture out of scope until the physical ID is confirmed.

## SC2356 board-clock schematic research (2026-12-08)

Read the current camera section in [hardware evidence](hardware/EVIDENCE.md)
and UQ-027 in [open questions](hardware/OPEN_QUESTIONS.md). Official Tab5
schematic B08 sheet 1 maps PI4IOE5V6408-1 E1.P6 to CAM_RST. Sheet 2 shows
CAM_VDD1/2/3 regulators from SOC_3.3V, an onboard 24 MHz X2 -> R103 -> U35
route to CAM_MCLK_1V8, and a GPIO36 alternative through R27/R109 marked NC.
It also shows R104/R105 in the CAM_RST path. M5Stack's official PinMap and
the preserved BSP software use GPIO36 for CAM_MCLK; `bsp_cam_osc_init()` emits
24 MHz there, while the reference camera HAL leaves reset and power-down pins
disabled. The software does not establish which path is populated on the
physical v1.3 board or SC2356 reset polarity/timing.

No source or hardware changes were made in this research unit. The physical
probe remains NOT RUN; do not drive GPIO36, toggle CAM_RST, or activate CSI
until the actual route and sensor requirements are established. Next small
task: obtain primary evidence for the v1.3 resistor stuffing and SC2356 reset/
SCCB-before-MCLK requirements, then decide whether an opt-in ID diagnostic
can run without adding a guessed sequence.

## SC2356 source follow-up (2026-12-09)

The current public M5Stack factory firmware was checked at commit
`fe8aa051beb9385468f7e46b909e764169df3f7a`. It still outputs 24 MHz LEDC on
GPIO36 before I2C initialization and configures the camera HAL with reset and
power-down pins disabled. The preserved Espressif 0.7.1 SC202CS driver has a
generic 10 ms low / 10 ms high reset path when a reset pin is supplied, and
calls its generic power-on routine before reading the ID. Neither software
source proves the Tab5 v1.3 resistor stuffing or SC2356 requirements; the
public M5Stack Tab5 page has no SC2356 datasheet or v1.3-to-B08 assembly map.

UQ-027 remains **NOT RUN** on hardware. Do not flash/run the probe or drive
GPIO36/CAM_RST based on these software patterns. The next prerequisite is a
primary SC2356 electrical document plus evidence of the physical board's
populated clock route (e.g. a clear close-up of the relevant board area or an
M5Stack assembly/BOM document). Continue camera implementation only after
that evidence determines whether a read-only ID diagnostic is safe.

## SC2356 community software-reference cross-check (2026-12-09)

Verified the MIT-licensed `esp-cpp/espp` Tab5 component at commit
`0f4653871749d6f172478c4f102fe25450afa612`. Its `camera.cpp` calls E1.P6 on
expander `0x43` active-low, asserts it for 10 ms, releases it, waits 20 ms,
then starts `esp_video` CSI/ISP/sensor initialization. Its component manifest
requires ESP-IDF and Espressif video/sensor dependencies; none of this code
was imported. This is software precedent, not electrical or assembly evidence,
and it differs from the M5Stack factory HAL's disabled reset GPIO. UQ-027
remains open; physical camera test is NOT RUN, and GPIO36/CAM_RST/CSI remain
untouched.

Updated [hardware evidence](hardware/EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08),
[open questions](hardware/OPEN_QUESTIONS.md),
[status](plans/STATUS.md), and
[the P4 checklist](plans/CHECKLIST_P4_NO_FREERTOS.md). Next prerequisite:
obtain board-revision/assembly evidence for the populated MCLK route and
primary SC2356 electrical requirements before deciding whether to implement
or run an opt-in ID diagnostic.

## SC2356 physical identification (2026-12-09, supersedes "do not run" above)

The owner directed reverse engineering from official M5Stack/Espressif code
instead of waiting for a sensor datasheet. Added
[tab5_camera.h](../include/maia/boards/tab5_camera.h)/
[camera.c](../boards/m5stack/tab5/camera.c) (bound to System I2C in
`product_touch.c`) and native shell `camera probe`. It ports only the BSP's
final P6/CAM_RST state on expander `0x43` (masked RMW + readback, 50 ms
settle) and reads the ID. On hardware it read **PID `0xEB52`**; the first try
during boot returned `MAIA_I2C_BUSY`. GPIO36/MCLK, sensor writes and CSI/ISP
remain untouched; app restored. Note: flash `maia_m0_image`'s `.bin`, not just
`maia_m0.elf` — a stale `.bin` was flashed once.

At that checkpoint, the next task was to resolve the streaming clock and port
the SC202CS 1280×720 RAW8 register table. The clock-controller follow-up and
current next step are recorded below. CSI PHY shares LDO3/VDD_MIPI_DPHY with
DSI. [Evidence](hardware/EVIDENCE.md#sc2356-physical-identification-via-native-camera-probe--2026-12-09).

## Native opt-in camera MCLK control (2026-12-09)

Added `camera mclk on|off` as a manual native command. The implementation
configures LEDC timer 1/channel 0 for nominal 24 MHz on GPIO36 and changes the
global LEDC source. It adjusts timer 0's divider to preserve the backlight's
nominal 5 kHz, then restores the XTAL source/divider and drives GPIO36 low on
stop. It is not invoked at boot and does not touch camera reset/power, sensor
registers, CSI or ISP.

Focused host tests passed 3/3 (`tab5_camera_clock_test`, `tab5_camera_test`,
`sc2356_test`); the board header passed C++98 compilation; the P4
`maia_m0_image` structural gate passed. Image SHA-256:
`0e1fc79aa1f2e4d8bf8e6778f246e0cbee16ed998a6252986f0041e16a7715f7`.
Warnings were in unrelated existing functions; none pointed to the new MCLK
command or camera-clock source. No hardware flash or MCLK command was run.
GPIO36-to-sensor routing, actual waveform and reset timing remain unverified;
keep UQ-027 open and do not activate the manual clock on the Tab5 until the
route is verified.

The native SC2356 RAW8 1280x720 mode-table unit is now implemented and
HOST-TESTED: the 130 ordered entries match Espressif's pinned Apache-2.0
snapshot; the focused host tests passed 3/3; public headers passed C++98; and
`maia_m0_image` passed its structural gate. No image was flashed and the manual
`camera mode raw8-720p` command was not run. The mode leaves the sensor in
standby and does not configure MCLK, CSI, or ISP. UQ-027 remains open for the
physical clock route and reset margins; do not apply the table on the Tab5
until those preconditions are confirmed.

Read [native RAW8 mode audit](audits/native-camera-raw8-mode.md),
[native camera MCLK audit](audits/native-camera-mclk.md),
[hardware evidence](hardware/EVIDENCE.md#native-sc2356-raw8-1280x720-mode-table--2026-12-09),
[status](plans/STATUS.md), [checklist](plans/CHECKLIST_P4_NO_FREERTOS.md),
and [UQ-027](hardware/OPEN_QUESTIONS.md). Next small unit: inspect the pinned
native-compatible CSI/ISP driver references and define the minimum integration
boundary without activating the unresolved physical clock/reset path. That
research/design task is now completed below; no CSI/ISP code was enabled.

### CSI/ISP boundary — 2026-12-09

Completed the requested design-only boundary in
[native-camera-csi-isp-boundary.md](audits/native-camera-csi-isp-boundary.md).
The first vertical slice is one 1280x720 RGB565 frame into an explicitly
owned DMA buffer; no capture code, firmware build, or hardware activation was
performed. `esp_video`/ESP-IDF sources remain reference-only; no FreeRTOS
compatibility layer is acceptable.

Before implementation/hardware capture, resolve UQ-027 (physical MCLK/reset),
UQ-007 (PSRAM DMA destination/cache), UQ-014 (shared VO3 ownership), and UQ-016
(shared MIPI/ISP/GDMA/IRQ ownership, DSI coexistence, and active teardown).
The existing native DSI path uses GDMA channel0, while the boot-only stop
primitive claims all four channels; do not treat a handshake ID as a free
channel or call boot park/gate/stop APIs for runtime camera control. Evidence
and status were updated; this unit remains DESIGN, not implemented or
hardware-tested.

The host-only lifecycle model and fixture are implemented below. Keep this
logic independent of MMIO and do not enable CSI/ISP or the sensor while UQ-027
and the resource/cache gates remain open.

### One-shot capture runtime contract — 2026-12-09

The proposed task-only `capture_once` contract is now documented in
[native-camera-csi-isp-boundary.md](audits/native-camera-csi-isp-boundary.md#proposed-one-shot-runtime-contract).
It requires a finite `timeout_ticks`, an exclusively owned caller buffer,
pre-MMIO leases for shared resources, and a dedicated camera-owner task. A
completion ISR must remain bounded and notify on the same core unless
cross-core ISR behavior is separately qualified. A post-start failure may
release resources only after verified quiescence; otherwise the state and
buffer remain `QUARANTINED`/unusable. This is DESIGN only: no API, code, tests,
firmware build, or hardware activity was added.

UQ-007/UQ-014/UQ-016/UQ-027 remain open.

### Host-only capture session model — 2026-12-09

Added private `drivers/camera/capture_session.{h,c}` pure transition logic and
`tests/host/camera_capture_session_test.c`. The helper requires a zero-initialized
session and task-context serialization; it consumes externally established
preflight/lease/cache/hardware claims but does not perform those operations. It
is compiled only by the host test target, not a firmware target. The focused
camera regression selection passes 5/5, including preflight rejection, normal
completion, short/error frames, failed cache handoff, timeout/late event, safe
pre-DMA cleanup and sticky quarantine. This is HOST-TESTED state logic, not
camera functionality.

Next small unit: specify a host-testable shared-resource lease boundary for
UQ-014/UQ-016 without assigning a DMA channel or implementing peripheral MMIO.
Keep UQ-007/UQ-027 open; no CSI/ISP or sensor activation.

### Host-only camera resource lease model — 2026-12-09

Added private `drivers/camera/resource_lease.{h,c}` and
`tests/host/camera_resource_lease_test.c`; registered only in the host test
target. The model grants exclusive logical claims atomically for VO3 use, MIPI
fabric, ISP, an opaque whole-GDMA pool, and an abstract IRQ route. Release
validates the full resource mask and monotonic generation before clearing any
slot. Conflicts return BUSY without partial ownership; stale/tampered tokens
cannot release current claims. All operations require caller serialization.

The fixture uses a synthetic display owner and confirms camera acquisition is
denied without changing display ownership or partially claiming remaining
resources; after release, the camera claim succeeds. It also covers reentrancy,
stale/narrowed tokens, invalid requests, generation exhaustion, and sticky
quarantine that retains ownership and blocks reacquisition/release. The module
has no MMIO, lock, hardware-resource allocator, DSI integration, channel/IRQ
assignment, or power-control behavior. It is not compiled into firmware.

Focused build and six camera-related CTests PASS; `git diff --check` PASS.
Firmware build and hardware were NOT RUN. UQ-007/UQ-014/UQ-016/UQ-027 remain
open; this model does not resolve runtime resource ownership, coexistence, or
active-stream teardown.

### Native DSI owner lifetime trace — 2026-12-09

Completed a source-only trace in
[`native-camera-csi-isp-boundary.md`](audits/native-camera-csi-isp-boundary.md#native-dsi-runtime-owner-and-serialization-trace-2026-12-09).
The default product path configures MIPI/DSI and reserves fixed VO3 before it
creates the LCD owner task. A clean LCD stop releases only the framebuffer/
PSRAM DMA lease and IRQ route; VO3/MIPI and the staged DSI GDMA configuration
remain owned for warm reuse. The DSI context guard is core0/interrupts-off, not
an owner-task or cross-core lock. No DSI close or live DSI-to-CSI handoff exists.

This is a code/interface trace only: no code, firmware, MMIO, channel/IRQ
assignment, build, or hardware test. UQ-014/UQ-016 remain open. The synthetic
display-lease release in the host fixture is hypothetical and must not be read
as a current service capability.

### Host-only resource lifetime refinement — 2026-12-09

The private camera lease model now distinguishes operation-scoped and persistent
claims, adds an abstract framebuffer/buffer slot, and keeps persistent
VO3/MIPI/GDMA claims held across the synthetic LCD refresh stop. The stop
releases only the separate framebuffer and IRQ operation leases; camera
acquisition remains BUSY. Ordinary release of a persistent token is rejected;
release requires a separate caller-supplied verified-teardown assertion. The
assertion is purely host-model input and does not prove a hardware shutdown.

The focused strict-warning host target and CTest pass 1/1. No firmware build,
runtime integration, channel/IRQ assignment, or hardware test was performed.
UQ-014/UQ-016 remain open; see
[`native-camera-csi-isp-boundary.md`](audits/native-camera-csi-isp-boundary.md).

The host-only model below exercises the design contract without implementing
runtime ownership. It does not authorize hardware wiring before the teardown
contract and evidence are established.

### Native SoC MIPI owner coordinator — 2026-12-10

The shared transition helper is now
[`mipi_owner_state.c`](../soc/espressif/esp32p4/mipi_owner_state.c), wrapped by
[`mipi_owner_runtime.c`](../soc/espressif/esp32p4/mipi_owner_runtime.c) using
the architecture-wide recursive lock for short state transitions. The native
display path reserves `DISPLAY` before entering MIPI preparation. Any later
failure is quarantined. No persistent release API exists; no camera/CSI caller
is wired, and the change does not add MMIO or assign physical resources.

The strict-warning owner tests passed 2/2, the focused camera/ownership
regressions passed 7/7, and `maia_m0_image` passed its P4 image structural gate.
No firmware was flashed and no hardware test was run. UQ-014/UQ-015/UQ-016 and
UQ-027 remain open. The boot-exclusive M2M destination-write probe below
partially qualifies PSRAM writes, but not camera-specific cache/layout/ownership.
The physical MCLK/reset preconditions remain unverified; do not activate CSI/ISP
or infer a DSI-to-CSI handoff from this owner claim.

## Full-frame-sized PSRAM DMA destination write — 2026-12-10

Completed a boot-exclusive RAM-only M2M probe in
[native-psram-dma-write.md](audits/native-psram-dma-write.md). At the warm
nominal 200 MHz profile, 450 DW-GDMA blocks wrote and verified all 1,843,200
bytes in a 1280x720-sized PSRAM destination. Guard/source checks, cache
handoff, channel/state preservation, diagnostic-pattern restoration of 460,864
words, and direct-window recovery passed.

The original runner exited 1 because its host evaluator still expected the
legacy 2 MiB tune count. The updated evaluator passes on the same captured
firmware output after removing only the stale
`[HOST] Full-frame PSRAM DMA destination write: FAIL / NOT DEMONSTRATED` line;
no hardware upload was repeated. Keep that original result visible and do not
describe the runner invocation itself as a PASS. The RAM image, map, CMake
cache and all five UART logs are retained at
`../../../maia-rtos-recovery/native-psram-dma-write-20261209/`.

This is not camera evidence: sensor, MCLK, CSI and ISP were untouched; visual
desktop recovery after the runner's reset was NOT RUN. UQ-007 is partially
advanced but remains open for camera-specific cache/layout/ownership and
runtime concurrency. UQ-014/UQ-016/UQ-027 remain open. Next small task: resolve
the physical MCLK/reset gate from primary board evidence before any sensor
streaming or CSI activation.

## Official Tab5 camera BSP cross-check — 2026-12-10

The official Espressif `m5stack_tab5` BSP v1.3.4 at
`esp-bsp` commit `850ee485e9b03c32bc2a2bbc433dbfe98c132a6d` defines GPIO XCLK
and reset as not connected. It enables expander pin 6 (E1.P6/CAM_RST), waits
100 ms, then calls `esp_video_init()`. This corroborates the steady-high P6
state used by the native identification probe and makes the B08 onboard
oscillator route consistent with the software setup, but does not verify the
board stuffing, MCLK waveform or SC2356 electrical timing. It is
reference software only; no ESP-IDF/FreeRTOS code was imported or run.

At this point, UQ-027 still lacked live reference evidence. The following
entry records the result and the remaining native gate.
See [evidence](hardware/EVIDENCE.md#official-espressif-tab5-camera-bsp-configuration-2026-12-10),
[open questions](hardware/OPEN_QUESTIONS.md) and
[MCLK audit](audits/native-camera-mclk.md).

## Tab5 reference capture without GPIO36 output — 2026-12-10

Owner directed functional reverse engineering instead of visual board
inspection. The recovery desktop (boot ELF SHA prefix `f48695592`) bypasses
the M5Stack `HalEsp32::init()` clock path; ELF inspection and live readback
confirm the exercised path. Over USB serial, `camera view 1` and
`camera view 4` reported 30 and 120 dequeued frames. Read-only USB-JTAG showed
no GPIO36 output enable or LEDC route before camera init, after STREAMON, and
after the preview. No alternate firmware or MMIO write was needed. A separate
boot capture verified the same flash desktop and a camera idle report.

For the tested unit, **leave GPIO36 undriven**; `camera mclk off` is not a
high-impedance operation. No measured MCLK waveform, reset timing margin,
cold startup or native capture claim. Next small unit: an isolated, bounded
native standby test in the warm profile, with PID and mode readback, P6
stable, no GPIO36 writes, no STREAMON, no CSI/ISP and verified recovery.
UQ-007/UQ-014/UQ-016 remain open for native capture. See
[hardware evidence](hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10)
and [UQ-027](hardware/OPEN_QUESTIONS.md).

## Native SC2356 warm standby probe — 2026-12-10

The separate core0 MaiaRTOS RAM probe passed on the Tab5: PI4IO P6
configuration/output-latch readbacks matched expected BSP values before/after,
PID `0xEB52` was read, all 130 Espressif RAW8 writes completed, and
stream-off/RAW8/1280x720 registers matched. CAM_RST pin voltage was not measured.
The table sends the sensor soft-reset register but never pulses board CAM_RST.
No GPIO36, CSI, ISP, DMA or streaming was started; no frame was captured.
esptool 4.12.0 `load_ram` was used on `/dev/cu.usbmodem1301`, not flash
programming. A later read-only check confirmed the preserved flash desktop
returned with `Camera: Ready / Idle`.

This closes only the tested unit's warm-standby gate in UQ-027. The shell
command `camera mode raw8-720p` remains unrun; component stuffing, MCLK
waveform, electrical margins and cold start remain unknown. UQ-007/UQ-014/UQ-016
still gate capture. Continue with evidence-led CSI/ISP prerequisite work; do
not describe this result as frame capture or a complete camera driver.
See [detailed evidence](hardware/EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10),
[raw8 audit](audits/native-camera-raw8-mode.md),
[open questions](hardware/OPEN_QUESTIONS.md) and
[P4 checklist](plans/CHECKLIST_P4_NO_FREERTOS.md).

## Native MIPI per-resource ownership — 2026-12-10

The SoC MIPI owner coordinator is now per resource: `VO3_2500` shared;
`CLKRST`, `DSI`, `CSI`, `ISP`, `GDMA_CH0` exclusive. Display reserves all six
before boot MIPI preparation and calls `maia_esp32p4_mipi_owner_settle()` after
DSI setup, keeping `VO3_2500 | DSI | GDMA_CH0`. Camera may reserve
`VO3_2500 | CLKRST | CSI | ISP` and cancel before its first effect; no
post-effect release. No camera caller, GDMA channel/IRQ, CSI/ISP activation or
teardown exists. Host 138/138; product image booted on the Tab5 to LCD/touch/
module graphics without fatal and the original app was restored/verified.
Next: assign camera DW-GDMA channel/IRQ and wire a scheduler-context camera
claim that re-verifies parked CSI/ISP by readback before any write.
See [evidence](hardware/EVIDENCE.md#native-mipi-per-resource-ownership-and-display-settle--2026-12-10).

## Channel-local LCD stream and shared DW-GDMA IRQ — 2026-12-10

The running LCD stream no longer assumes the whole DW-GDMA controller or exact
CLKRST words: in stream mode `transfer_bus_guard()` masks only CSI/ISP fields
(`DSI_CAMERA_*_FIELDS` in `dsi_access_internal.h`); `CFG0=3` stays set; ISR,
roots, guards and cleanup are channel-0-local; a bad frame masks only channel
0's INTSIGNAL; `stop` returns BUSY (stays paused) while another channel runs.
`soc_dw_dma_irq.c` demultiplexes source 24 on `DMAC_INTSTATUS0`; camera code
must use `maia_dw_irq_attach(channel 1..3, fn, arg)`. `detach` requires the
channel disabled, not suspended or aborting, no pending `INTSTATUS0` bit, and
all writable signal-enable fields masked; RO/reserved bits are ignored.
Masking the signal does not clear pending status. The earlier "runtime readers
only test bit 5" note was wrong and is corrected in the audit/evidence. Host
138/138; product smoke PASS (no frame counters). The standalone
`maia_sched_probe_ram` LCD-stream probe has bitrotted (see evidence).
Completed in the following entry: add the camera GDMA channel to the owner
coordinator and scheduler-context read-only preflight for parked CSI/ISP.
See [evidence](hardware/EVIDENCE.md#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10).

## Camera channel reservation and parked-state preflight — 2026-12-11

The camera owner resource set now includes native zero-based DW-GDMA channel
1 (hardware CH2), separate from display channel 0 (CH1). This is a declared
native policy; pinned ESP-IDF `dw_gdma.c` allocates the first free software
channel, while `esp_cam_ctlr_csi.c` supplies the CSI role/handshake to that
generic allocator. CSI handshake ID 1 is not used as the basis for channel
selection. `maia_esp32p4_mipi_owner_camera_reserve_parked()` is the only
runtime reservation path for CAMERA; generic `reserve(CAMERA)` returns STATE.
It requires scheduler started, core0 and MIE enabled, then claims and performs
bounded read-only RCC and channel-1 checks under the global lock. It requires
CSI/ISP reset requests asserted, CSI clocks and FORCE_NORST fields clear, DMA
bus clocks available before DMA reads, and channel-1 enable/suspend/abort/
status/FIFO idle. The signal gate accepts only all-default or all-masked
writable bits; mixed configurations fail. It rechecks only channel-1 bits in
shared channel registers, so active channel0 does not cause a false conflict.
Any preflight failure cancels before first effect; no MMIO writes occur.

Host owner tests PASS (full suite 138/138); focused runtime test PASS under
ASan/UBSan; updated diagnostic P4 image passes the image gate. The pinned
Espressif `dw_gdma_reg.h` definition for `DMAC_CH2_INTSIGNAL_ENABLE0_REG`
(`+0x290`) gives its writable signal fields reset default 1. The delayed Tab5
readback `0xFFFFFFFF` matches that documented default; it does not identify
which stage left the value or prove an external owner. The native preflight now
accepts uniform all-default or all-masked writable bits and refuses partial
configurations.

After LCD/touch ready, the read-only preflight returned
`claim=0 cancel=0 core=0 reason=0x00000000 ch1_signal=0xFFFFFFFF`, followed by
`MAIA_CAMERA_OWNER_PREFLIGHT_PASS`; `effect=not-started`. The 30-second guarded
capture had `fatal=false`, `probe_pass=true`, and `restore_verified=true`.
Original-app SHA-256 remained
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`. No
MMIO write, DMA transfer, IRQ attach or frame capture occurred.

Update 2026-12-11: shared IRQ attach/detach was exercised on Tab5 after LCD/touch
ready. It used active CLIC route `0x12`, registered channel1, masked its
documented writable signal fields while CHEN/status/FIFO were idle, detached,
and restored the original writable signal state. Callback count stayed zero;
no pending event was generated. The guarded runner reported no fatal and
restored the original app/hash. Host tests cover a synthetic pending channel1
status and verify pending is not cleared by signal masking, dispatch reaches
the attached owner, and detach refuses until pending status is serviced.

At this 2026-12-11 checkpoint, the next unit was a bounded real channel1 event;
the following update records that test. External-producer quiescence,
availability under other owners, live teardown and camera/display coexistence
during capture remain unverified. First-frame work remains out of scope. See
[preflight evidence](hardware/EVIDENCE.md#camera-dma-channel-reservation-and-parked-state-preflight--2026-12-11),
[IRQ evidence](hardware/EVIDENCE.md#channel-1-dw-gdma-irq-attachdetach--2026-12-11),
[audit](audits/native-camera-csi-isp-boundary.md#camera-dma-channel-reservation-and-parked-state-preflight--2026-12-11),
and [UQ-016](hardware/OPEN_QUESTIONS.md).

## Bounded physical CH2 completion IRQ

- **Implemented:** opt-in diagnostic-only SRAM M2M fixture used DW-GDMA CH2
  (Maia channel 1) for 256 bytes; callback observed status `0x2` on CLIC route
  `0x12`, exactly once. Its configuration preflight accepts only the captured
  reset defaults and the post-effect owner remains quarantined until reset.
- **Not implemented:** camera frame capture; CSI/ISP activation; sensor
  streaming; CSI handshake/DMAs; PSRAM frame buffers; production interrupt
  lifecycle or post-effect channel release.
- **Files changed:** `CMakeLists.txt`,
  `boards/m5stack/tab5/flash_product.ld`,
  `tests/hardware/native_camera_irq_event.c`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/hardware/vdma_transfer_fixture.h`,
  `tests/host/vdma_transfer_fixture_test.c`,
  `docs/hardware/EVIDENCE.md`,
  `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`,
  `docs/plans/STATUS.md`, and this handoff.
- **Tests:** fixture positive/negative host test PASS; complete host suite
  138/138 PASS; P4 image/build gate PASS; `git diff --check` PASS. Image
  SHA-256: `73d1747697256e7ced1655f59300ff6f3a901deea8eefc5cbe47596536ee53b1`.
- **Hardware evidence:** runner artifact `20261212-06` reports
  `probe_pass=true`, `fatal=false`, and `restore_verified=true`. Callback-time
  `INTSTATUS0=0x2`, channel status `0x2`, `callbacks=1`, `bytes=0x100`.
  The original application hash
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`
  was restored and verified. See
  [capture log](../../maia-rtos-recovery/tab5-camera-irq-event-20261212-06/probe-boot-1.log),
  [runner report](../../maia-rtos-recovery/tab5-camera-irq-event-20261212-06/report.json),
  [evidence](hardware/EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06),
  and [audit](audits/native-camera-csi-isp-boundary.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06).
- **Known risks/limits:** this was a short SRAM M2M diagnostic with the LCD
  channel active, not camera data. It does not establish CSI routing,
  availability against external producers, sustained channel coexistence,
  cross-core ISR behavior, frame/cache ownership or live teardown. No
  CSI/ISP/sensor writes occurred; UQ-014/UQ-016 remain open.
- **Next small task:** use the verified register/source boundary to plan the
  smallest reversible CSI/ISP camera-start preflight, first resolving the
  specific handshake, frame-buffer/stride/cache, and ownership prerequisites.
  Keep unknown hardware facts in `docs/hardware/OPEN_QUESTIONS.md`; do not
  activate CSI/ISP until every write and cleanup path is source-grounded.

## CSI/ISP geometry and handshake source audit — 2026-12-12

- **Implemented:** reviewed the pinned ESP32-P4 rev.1.3 TRM v0.4 against the
  pinned ESP-IDF and `esp-video` sources. Confirmed CSI handshake ID 1 is a
  peripheral ID, not the native DW-GDMA channel index. Derived a
  source-grounded 1280x720 RGB565 candidate: 320 HADR units, 230,400 64-bit
  transfer items (`BLOCK_TS=230,399`) and 1,843,200 output bytes. Recorded the
  pinned reference's different direct-pixel HADR and RAW8-based transfer-size
  values without asserting a defect.
- **Not implemented:** no CSI/ISP start, sensor streaming, camera DMA/frame
  buffer, cache contract, runtime teardown or register changes.
- **Files changed:** `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this
  handoff.
- **Tests:** documentation-only; `git diff --check` and the listed geometry
  arithmetic were checked. No host/build suite was run because no code changed.
- **Hardware evidence:** none from this unit; no CSI/ISP/sensor write, DMA
  transfer or frame capture was performed. TRM revision, sections and pages
  and the pinned software revisions are cited in the audit/evidence entry.
- **Known risks:** the calculated values are a tightly packed output candidate,
  not hardware-validated register values. The pinned source differs in HADR
  assignment and transfer sizing; actual bytes, stride, cache handoff and
  complete-frame contents remain unproven. UQ-007/UQ-016 remain open.
- **Next small task:** audit the full CSI/ISP/GDMA start and stop/drain sequence
  against the exact TRM and pinned driver sources. Keep the no-effect gate
  until every write and bounded cleanup path is source-grounded; then implement
  one controlled native capture and verify its actual destination extent.

## CSI/ISP lifecycle source audit — 2026-12-12

- **Implemented:** compared the exact ESP32-P4 rev.1.3 pre-release v0.4 TRM
  start/stop procedures with pinned ESP-IDF `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`
  and `esp-video` `4cf66fe7aa60df51e6d858047651d089e44e6a2e`. Recorded the
  `CH_DISABLED` drain requirement and the pinned driver's non-waiting stop,
  reset omissions, fail-fast cleanup and source-order differences.
- **Not implemented:** no CSI/ISP/sensor register access, native runtime
  lifecycle, camera DMA/frame buffer, or capture.
- **Files changed:** `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this
  handoff.
- **Tests:** `git diff --check` **PASS**; added local Markdown links and anchors
  **9/9 PASS**. No build or host suite was run because no code changed.
- **Hardware evidence:** none from this unit; camera validation is **NOT RUN**.
  The prior CH2 `DMA_TFR_DONE` event was SRAM M2M and does not prove a CSI
  transfer or VDMA `CH_DISABLED`.
- **Known risks:** TRM §38.7.1.1 reset wording conflicts with the reset-field
  definition and §34.7.1. CSI-specific linked-list and generic contiguous
  procedures differ; `ISP_EN`/`MIPI_DATA_EN` order also differs between TRM and
  pinned helper. UQ-007/UQ-016 remain open; preserve the no-effect gate.
- **Next small task:** resolve the reset wording and CSI VDMA mode/terminal
  status from authoritative sources, then specify a bounded stop/drain and
  quarantine contract. No runtime reset sequence or hardware capture until
  these prerequisites are explicit.

## Current TRM v1.0 CSI/ISP reconciliation — 2026-12-12

- **Implemented:** reviewed the current official ESP32-P4 TRM Version 1.0.
  Chapters 7, 39 and 43 are marked Published. The old v0.4 “set reset bit to
  release” wording is corrected: the current register says 1=reset/0=release;
  §39.7.1 specifies the pulse and integrated §39.7.5 references it. Selected
  the CSI-specific linked-list procedure as the DESIGN basis, with a one-entry
  `LAST=1` descriptor in internal memory. Distinguished normal transfer-done
  status from `CH_DISABLED` stop acknowledgement and confirmed the existing
  geometry candidate from v1.0.
- **Not implemented:** no firmware, MMIO, sensor stream, CSI VDMA transaction,
  camera buffer, or hardware capture.
- **Files changed:** `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this
  handoff.
- **Tests:** documentation-only; `git diff --check` **PASS**; added local
  links/anchors **10/10 PASS**. No build or host suite was run because no code
  changed.
- **Hardware evidence:** none; camera validation remains **NOT RUN**. The
  previous CH2 event was M2M SRAM and proves neither the selected CSI LLI nor
  camera `CH_DISABLED`.
- **Known risks:** v1.0 §43.7.1.1 separately asserts the Bridge/ISP reset but
  does not specify release placement in the combined flow; §39.7.1 gives a
  pulse and §39.7.5 refers to it. Keep runtime reset writes blocked until this
  composition is explicit. LLI setup, status handling, target STOPSTATE,
  ownership and buffer/cache behavior remain unvalidated.
- **Next small task at that checkpoint:** extend the private host-only camera
  session model with normal completion versus stop/drain (`CH_DISABLED`),
  timeout, and quarantine transitions. Completed in the next handoff entry;
  reset ordering was intentionally not encoded.

## Host-only DMA/stop lifecycle model — 2026-12-12

- **Implemented:** separated observed DMA completion, disable request, and
  caller-confirmed channel-disabled state in the private capture session.
  Finalization quarantines and retains leases when `CH_DISABLED` is not
  confirmed. Timeout and failure transitions also record the disable request.
- **Not implemented:** no reset ordering, bounded hardware wait, event/ISR
  synchronization, MMIO, camera DMA/cache operation, runtime integration, or
  physical capture. The unresolved combined reset sequence still blocks CSI/
  ISP writes.
- **Files changed:** `drivers/camera/capture_session.h`,
  `drivers/camera/capture_session.c`,
  `tests/host/camera_capture_session_test.c`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff.
- **Tests:** on macOS ARM64 with CMake 4.4.4,
  `cmake --build build --target camera_capture_session_test` **PASS**;
  `ctest --test-dir build -R '^camera_capture_session_test$' --output-on-failure`
  **1/1 PASS**; `git diff --check` **PASS** after documentation edits.
- **Hardware evidence:** none from this unit; camera validation remains
  **NOT RUN**. The CH2 event remains an SRAM M2M result, not camera evidence.
- **Known risks:** this pure model treats caller-supplied `CH_DISABLED` as an
  observation but cannot establish its source, ordering, timeout bounds, or
  correspondence to actual hardware. The reset composition, CSI target STOPSTATE,
  LLI accessibility, and capture buffer/cache behavior remain unverified.
- **Next small task at that checkpoint:** resolve the combined reset sequence
  from authoritative evidence and update UQ-016 before designing bounded
  hardware stop/reset operations. The following errata cross-check found no
  clarification; the gate remains open.

## Official CSI/ISP reset errata cross-check — 2026-12-12

- **Implemented:** reviewed the current official ESP32-P4 Series SoC Errata
  v1.6, dated 2026-12-11, including summary Tables 3–4. It has no CSI/ISP reset
  correction. Reconciled that result against TRM v1.0 §39.7.1/§39.7.5 and
  §43.7.1.1–§43.7.1.2: the combined placement/release is still unspecified.
- **Not implemented:** no reset ordering was inferred, no source code or
  register definitions changed, and no MMIO, reset, stream, DMA, or capture
  was performed.
- **Files changed:** `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this
  handoff.
- **Tests:** documentation-only; `git diff --check` **PASS**; added local
  Markdown targets/anchors **4/4 PASS**. No build or host tests were needed.
- **Hardware evidence:** none; camera validation remains **NOT RUN**.
- **Known risks:** the TRM sequence remains ambiguous despite the errata
  cross-check; software references are not authority for choosing the order.
  CSI/ISP ownership, hardware stop timing, and capture prerequisites also
  remain unverified.
- **Next small task:** obtain an explicit vendor clarification or prepare a
  separately reviewed controlled reverse-engineering procedure with clear
  preconditions, observations and recovery. No CSI/ISP reset write until that
  procedure resolves the ambiguity.

## Native parked CSI access with LCD refresh — 2026-12-12

- **Implemented:** adapted the pinned Espressif host/bridge access and D-PHY
  configuration clock order into the native MIPI coordinator. Fixed the
  PSRAM window guard to exclude only the CSI/ISP reset bits in `HP_RST_EN0`.
  The opt-in test requires LCD scanout progress before and after CSI access;
  it quarantines the camera lease until reset, without enabling reception.
- **Not implemented:** actual D-PHY initialization, active bridge/ISP, sensor
  streaming, CSI DMA, capture and active-channel teardown/release.
- **Files changed:** `mipi_owner_runtime*`, `soc_psram_window.c`, product
  diagnostic wiring in CMake and boot, native camera preflight, focused MIPI
  and PSRAM host tests, and the camera audit/evidence/checklist/status.
- **Tests and hardware evidence:** host CTest 6/6, P4 structural image check,
  and two Tab5 reset boots passed. Host version `0x3135302A`, LCD 133→460
  frames per boot, zero LCD errors/timeouts, touch service initialized.
  Backup app restore verified. [Evidence and sources](hardware/EVIDENCE.md#native-parked-csi-access-with-lcd-refresh--2026-12-12),
  [reproduction](audits/native-camera-csi-isp-boundary.md#native-parked-csi-access--2026-12-12).
- **Known risks:** UQ-016 remains open for the integrated TRM sequence and
  active stop. No visual/touch test, cold boot, PHY lock, camera frame
  extent or DMA/cache correctness proven. No vendor clarification sent or
  required for the next incremental port.
- **Next small task:** port effective D-PHY/bridge initialization from the same
  pinned reference as the next step toward a single guarded photo. Continue
  with ISP and camera DMA, then reuse the verified path for recording.

## Parked D-PHY test-port write/readback — 2026-12-12

- **Implemented:** followed pinned ESP-IDF v5.4.2 test-port sequence, code
  `0x44`, data `0x0E`, and verified `dphy_test_dout`. Added host regressions
  for write failure and incorrect readback. Added UQ-028 for TRM-vs-driver
  frequency-code mismatch.
- **Not implemented:** D-PHY release/analog bring-up, CSI reception, ISP,
  sensor streaming, DMA, capture, photo, or video. The test readback does not
  establish the correct electrical frequency encoding.
- **Files changed:** `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `tests/hardware/native_camera_owner_preflight.c`, `CMakeLists.txt`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/hardware/EVIDENCE.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, `docs/plans/STATUS.md`,
  and this handoff. The unrelated dirty
  `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  must remain excluded.
- **Tests:** focused host build and CTest **6/6 PASS**; P4
  `maia_m0_image` structural check **PASS** (image SHA-256
  `760ceefc97f3152b1384b533f0e56e74209ad99aebc27e1d79f7e111ea9dc851`);
  `git diff --check` **PASS** after documentation edits.
- **Hardware evidence:** protected two-boot Tab5 run reported
  `dphy_test_dout=0x0E`, host version `0x3135302A`, LCD 133→460 frames, zero
  LCD errors/timeouts, no fatal, and `restore_verified=true`; the original
  application SHA-256 is
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Logs/report:
  `../maia-rtos-recovery/tab5-camera-csi-dphy-config-20261212-01/`.
- **Known risks:** TRM v1.0 §43.5.2 Table 43.5-2 gives `0x17` for 550–599
  Mbps; pinned ESP-IDF v5.4.2 uses `0x07` and writes `0x0E`. UQ-028 remains
  open. PHY shutdown/reset stayed asserted and CSI reception disabled; the
  run proves only test-port readback, not lane readiness or camera capture.
- **Next small task at that checkpoint:** resolve the frequency-code
  discrepancy without releasing PHY reset or enabling CSI reception; then
  proceed to the next source-grounded, bounded camera-link step.

## CSI D-PHY frequency selector correlation — 2026-12-12

- **Implemented:** correlated the preserved reference firmware's successful
  30/120-frame Tab5 capture with its 576 Mbps one-lane profile and the pinned
  v5.4.2 table/HAL path (`0x07`, test-port write `0x0E`). Closed UQ-028 only
  for selecting that value for the tested profile; updated its limits and
  directly related source comment.
- **Not implemented:** native D-PHY release/readiness, CSI reception, ISP,
  camera DMA, pixels, photo, video, or integrated active teardown.
- **Files changed:** `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/hardware/EVIDENCE.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`,
  and this handoff.
- **Validation:** documentation/source-reference review and
  `git diff --check`; no functional test was required or run for this
  documentation plus comment-only unit.
- **Hardware evidence:** reused the preserved 2026-12-10 reference capture
  logs (30 and 120 successful dequeues); no new hardware run. This does not
  prove electrical rate, native PHY readiness, or pixel correctness.
- **Known risks:** TRM v1.0 still says `0x17` for the range; the v5.4.2 source
  and reference result support `0x07` only for this Tab5 profile. UQ-016's
  integrated CSI/ISP reset and live-stop sequence remains open.
- **Next small task:** source-audit the TRM's D-PHY-only startup/readiness
  sequence against the already released host/bridge access state. If it is
  independent of the unresolved UQ-016 composition, add a guarded diagnostic
  that releases only D-PHY, keeps ISP/CSI reception/DMA and sensor streaming
  inactive, and observes the documented stop-state signals with reset recovery.

## Native D-PHY setup host-read stall — 2026-12-14

- **Implemented:** staged the diagnostic D-PHY setup through preflight,
  host-clock/reset, D-PHY clock, individual host readbacks, and individual
  D-PHY test-port writes. The composed setup path retains one lock across the
  whole sequence. Increased only the opt-in camera diagnostic task stack to
  2 KiB, reserving it from the low-SRAM heap pool in that configuration; this
  followed a 1 KiB stack-guard fault during sensor standby.
- **Not implemented:** D-PHY ready/STOPSTATE, CSI reception, active bridge,
  ISP, camera DMA, frame capture, photo, or video. The physical diagnostic
  failed to return from the CSI host-version read.
- **Files changed:** `CMakeLists.txt`, `boards/m5stack/tab5/audio.c`,
  `boards/m5stack/tab5/boot_main.c`, `include/maia/boards/tab5_audio.h`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/hardware/EVIDENCE.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The
  unrelated dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  must remain excluded.
- **Validation:** focused MIPI CTests **10/10 PASS** with
  `cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test`
  and
  `ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`.
  The P4 `maia_m0_image` structural gate passed with standalone GCC 14.2.0
  and esptool 4.12.0. `git diff --check` passed after the final
  documentation/source edits.
- **Hardware evidence:** protected one-boot Tab5 run reached
  `sensor_standby_returned`, then `setup_step_begin stage=0x00000005`
  (`CAMERA_CSI_PHY_CLOCK`) and emitted no step-return marker within 30 s.
  That branch reads the CSI host version at `0x5009F000`; the physical cause
  is unproved. No fatal marker; no STOPSTATE or camera capture. The runner
  reported `restore_verified=true`; original app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Image SHA-256
  `e5e950dfd2db396a4b395dbf93367673767234c2bc26cf36bbf3e55be1669755`.
  Logs/report:
  `../maia-rtos-recovery/tab5-camera-dphy-ready-20261214-07/`.
- **Known risks:** this probe intentionally holds CSI bridge and ISP reset,
  while the previously successful parked-CSI sequence also performed bridge
  access and released bridge reset. UQ-029 tracks whether bridge clock/access
  is required to read the host while preserving the bridge-reset invariant.
  No unsupported reset or clock value may be tried without source evidence.
- **Next small task:** add a staged readback of host-clock, host-reset, and
  D-PHY-config-clock system registers before the next host-version read.
  Preserve bridge/ISP reset and CSI reception/ISP/DMA inactivity; run one
  protected probe and verify app restore.

## Native D-PHY system-register readbacks — 2026-12-14

- **Implemented:** added separate staged readbacks for CSI host clock, the
  camera reset bits, and D-PHY configuration clock; the protected serial log
  records each snapshot before the host-version access. Added a host regression
  for a mismatched host-clock readback.
- **Not implemented:** D-PHY readiness/STOPSTATE, CSI reception, ISP
  operation, camera DMA, frames, photos, or video.
- **Files changed:** `CMakeLists.txt`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/hardware/EVIDENCE.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  remains excluded.
- **Validation:** focused MIPI CTests **11/11 PASS**, including the new
  readback-fault test; P4 `maia_m0_image` structural gate **PASS** with
  standalone GCC 14.2.0 and esptool 4.12.0; `git diff --check` passes.
- **Hardware evidence:** protected one-boot Tab5 probe logged system values
  `sys_clock=0x0C0D5A78`, `sys_reset=0x30000040`, and
  `phy_clock=0x000002B3`. The next host-version access at stage `0x8` did not
  return within 30 seconds; no fatal marker. Runner verified restoration of
  the original app (SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`).
  Probe image SHA-256:
  `efaf9dae3879c77cc592239038d1b90d393571247e4d7bf452707096941e4689`.
  Logs/report:
  `../maia-rtos-recovery/tab5-camera-dphy-ready-20261214-08/`.
- **Known risks:** TRM v1.0 §43.7.1.1 asserts bridge reset before host
  initialization, while the pinned ESP-IDF v5.4.2 creation path claims the
  bridge (clock, reset pulse, internal clock) before enabling the D-PHY
  configuration clock and calling `mipi_csi_hal_init`. This ordering
  discrepancy remains unresolved.
- **Next small task:** mirror the pinned bridge-claim clock/reset sequence in
  one protected D-PHY diagnostic while keeping ISP reset asserted, CSI
  reception off, and camera DMA inactive; verify app restore and do not claim
  readiness from compilation or a host-register read.

## Native D-PHY STOPSTATE — 2026-12-14

- **Implemented:** staged the pinned ESP-IDF v5.4.2 bridge clock/reset claim
  sequence in the diagnostic D-PHY setup path. Host regressions cover stage
  order, reset state, clock bits, and readback failure.
- **Not implemented:** CSI frame reception, ISP operation, camera DMA, frame
  capture, photo, or video. This is D-PHY readiness only.
- **Files changed:** `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/hardware/EVIDENCE.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  remains excluded.
- **Validation:** focused MIPI CTests **11/11 PASS**; P4 `maia_m0_image`
  structural gate **PASS** with standalone GCC 14.2.0 and esptool 4.12.0;
  `git diff --check` **PASS** after the final documentation edits.
- **Hardware evidence:** protected one-boot Tab5 probe returned sensor from
  standby, read host version `0x3135302A`, then observed STOPSTATE
  `0x00010001` after one poll and 7 µs in this execution. Readbacks:
  `sys_clock=0x0C0D5E78`, `sys_reset=0x20000040`,
  `phy_clock=0x000002B3`; ISP stayed reset, no CSI frame reception or DMA
  started. LCD frame counter advanced 32→69 with zero errors/timeouts. The
  success marker was present, no fatal marker was observed, and
  `restore_verified=true`; original app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Probe image SHA-256:
  `bfe74e3e5ba072ff7cb5ebf5eae66949d0e6a4e40afad1422a374c6c67c097ab`.
  Logs/report:
  `../maia-rtos-recovery/tab5-camera-dphy-ready-20261214-09/`.
- **Known risks:** this proves only that the tested profile reaches STOPSTATE
  with the pinned sequence. It does not isolate the necessary bridge
  operation or resolve the TRM v1.0 / ESP-IDF ordering discrepancy. UQ-029
  and UQ-016 remain open.
- **Next small task:** resolve the bridge/reset-order evidence and integrated
  stop/reset contract (UQ-029/UQ-016) before enabling CSI frame reception,
  ISP, or DMA.

## CSI bridge module-clock-only probe — 2026-12-13

- **Implemented:** added a protected staged variant that enables the CSI host
  and bridge module clocks plus D-PHY configuration clock while keeping
  bridge and ISP reset asserted and without issuing bridge internal-clock or
  data-path enable writes. Added host success/fault regressions for the staged
  contract.
- **Not implemented:** CSI host access in this state, D-PHY readiness, CSI
  reception, ISP operation, camera DMA, frame capture, photo, or video.
- **Files changed:** `CMakeLists.txt`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  remains excluded.
- **Validation:** focused MIPI CTests **13/13 PASS**; P4 `maia_m0_image`
  structural gate **PASS** with standalone Espressif GCC 14.2.0 and esptool
  4.12.0; `git diff --check` **PASS**.
- **Hardware evidence:** protected one-boot Tab5 run returned sensor standby,
  then stalled at host-version read `stage=0x00000028`. Before the read,
  `sys_clock=0x0C0D5E78`, `sys_reset=0x30000040`,
  `phy_clock=0x000002B3`; bridge/ISP resets stayed asserted. The runner
  reported `marker=false`, `fatal=false`, `probe_pass=false`,
  `restore_verified=true`; original app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Probe image SHA-256
  `053a6bbf292ccc66f262ccb93350e52af217c9a6dd65d4678cebfcb7870b9aa6`.
  Logs/report:
  `../../maia-rtos-recovery/tab5-camera-bridge-clock-probe-20261213-01/`.
- **Known risks:** the bridge internal-clock state was not independently
  read while bridge reset remained asserted. This proves only that the module
  clock enable, without an internal-clock enable write, did not unblock the
  version read in this reset profile. The final LCD frame-counter check was
  not reached. UQ-029 and UQ-016 remain open.
- **Next small task:** establish a source-backed way to set and verify the
  internal-clock state, then test bridge reset release without enabling the
  bridge data path, CSI reception, ISP, or DMA. Do not proceed to frame
  reception until UQ-029 and the integrated UQ-016 stop/drain contract are
  addressed.

## CSI host access with clock lane disabled — 2026-12-14

- **Implemented:** added an opt-in staged P4 probe that follows the pinned
  bridge reset pulse/release, confirms `CSI_CFG_CLK_EN=1`, clears and reads
  back `CSI_ENABLECLK=0`, then reads the CSI host version. Added host success
  and failed-write regressions.
- **Not implemented:** D-PHY STOPSTATE in this variant, CSI frame reception,
  ISP operation, camera DMA, frames, photos, or video. UQ-029 and UQ-016 stay
  open; do not enable the camera data path.
- **Files changed:** `CMakeLists.txt`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  remains excluded.
- **Validation:** focused MIPI CTests **15/15 PASS** using
  `cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test`
  and
  `ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`.
  P4 `maia_m0_image` structural gate **PASS** with standalone Espressif GCC
  14.2.0/esptool 4.12.0; `git diff --check` **PASS**.
- **Hardware evidence:** protected one-boot Tab5 run returned sensor standby,
  host version `0x3135302A`, and `HOST_CTRL=0x00000002`
  (`CSI_ENABLECLK=0`, configuration clock enabled). Readbacks:
  `sys_clock=0x0C0D5E78`, `sys_reset=0x20000040`,
  `phy_clock=0x000002B3`; ISP stayed reset, no STOPSTATE or CSI/DMA capture.
  LCD advanced 32→61 with zero errors/timeouts. Marker present, no fatal,
  `restore_verified=true`; original app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Probe image SHA-256
  `c5307ea9591a48ed7b96c133a0fdda4f8a7f493ae8e265b9a0dd039bc326d535`.
  Logs/report:
  `../../maia-rtos-recovery/tab5-camera-bridge-clock-lane-off-probe-20261214-01/`.
- **Known risks:** this proves host-register access only in the tested profile;
  it does not isolate the individual need for bridge reset pulse/release or
  configuration clock and does not resolve TRM v1.0 §43.7.1.1 versus the
  pinned ESP-IDF order. No camera-frame claim is supported.
- **Next small task:** keep UQ-029/UQ-016 explicit; design the next bounded
  D-PHY experiment without enabling CSI reception, ISP, or DMA until the
  reset/order and stop/drain contracts permit it.

## CSI host access with configuration-clock gate disabled — 2026-12-14

- **Implemented:** added an opt-in staged P4 probe that follows the pinned
  bridge reset pulse/release, keeps `CSI_ENABLECLK=1`, clears and verifies
  `CSI_CFG_CLK_EN=0`, then reads the CSI host version. Added host success and
  failed-write regressions. Fixed the diagnostic harness to keep this
  host-access-only mode out of the D-PHY STOPSTATE wait.
- **Not implemented:** D-PHY STOPSTATE in this variant, CSI frame reception,
  ISP operation, camera DMA, frames, photos, or video. UQ-029/UQ-016 remain
  open.
- **Files changed:** `CMakeLists.txt`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  remains excluded.
- **Validation:** focused MIPI CTests **17/17 PASS** with
  `cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test`
  and
  `ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`.
  P4 `maia_m0_image` structural gate **PASS** with standalone Espressif GCC
  14.2.0/esptool 4.12.0; `git diff --check` **PASS**.
- **Hardware evidence:** corrected protected one-boot Tab5 run read
  `HOST_CTRL=0x00000001` and host version `0x3135302A`; system readbacks:
  `sys_clock=0x0C0D5E78`, `sys_reset=0x20000040`,
  `phy_clock=0x000002B3`. ISP remained reset, STOPSTATE zero, no CSI/DMA
  capture. LCD advanced 32→61 with zero errors/timeouts. Marker present, no
  fatal, `restore_verified=true`; original app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Probe image SHA-256
  `2f144cacac4b86711884f1dc97928f59dd4cdc5d2bf33d3a6dc257156be2e32b`.
  The preliminary run had a harness false-negative after the host read and
  also restored the app; both artifact directories are documented in
  `docs/hardware/EVIDENCE.md`.
- **Known risks:** this only tests host access with one HOST_CTRL gate off at
  a time. Both gates off together is untested; module clocks, D-PHY config
  clock and reset pulse/release remain present. The TRM/driver discrepancy and
  live stop/drain contract remain unresolved.
- **Next small task:** use a protected, host-only variant to test both
  `HOST_CTRL` clock gates off together, preserving bridge/ISP reset and
  keeping CSI reception and DMA inactive; then update UQ-029 from the
  measured result.

## CSI host access with both HOST_CTRL clock gates disabled — 2026-12-14

- **Implemented:** added a diagnostic-only staged P4 probe that continues
  from the verified config-clock-off state, clears `CSI_ENABLECLK`, verifies
  `HOST_CTRL=0`, and reads the CSI host version again. CSI RX, bridge data,
  ISP operation and camera DMA remain inactive. Added success and failed-write
  host regressions; the hardware dispatcher keeps this mode out of STOPSTATE.
- **Not implemented:** no CSI frame reception, active ISP/DMA, photo or video.
  UQ-029 and UQ-016 remain open.
- **Files changed:** `CMakeLists.txt`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  remains excluded.
- **Validation:** focused MIPI CTests **19/19 PASS** with
  `cmake --build --preset maia-host --target esp32p4_mipi_owner_runtime_test`
  and
  `ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`.
  P4 `maia_m0_image` structural gate **PASS** with standalone Espressif GCC
  14.2.0/esptool 4.12.0; `git diff --check` **PASS**.
- **Hardware evidence:** protected Tab5 probe continued from
  `HOST_CTRL=0x1`, cleared `CSI_ENABLECLK`, read back `HOST_CTRL=0`, and
  returned host version `0x3135302A`. Readbacks:
  `sys_clock=0x0C0D5E78`, `sys_reset=0x20000040`,
  `phy_clock=0x000002B3`; ISP stayed reset, no STOPSTATE or active lanes,
  sensor PID `0xEB52`, LCD 32→60 with no errors/timeouts. The success marker
  appeared, no fatal was observed, and `restore_verified=true`; original app
  SHA-256 `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Probe image SHA-256
  `2b2833dd12cf6940f32bf8a3bef1ba294a252dc37480c139879c9c7f90a7c0b4`.
  Captures/report:
  `../../maia-rtos-recovery/tab5-camera-host-both-gates-off-probe-20261213-01/`.
- **Known risks:** this proves host-version access with both HOST_CTRL gates
  off only after the tested module-clock, D-PHY config-clock and reset
  sequence. It does not resolve TRM §43.7.1.1 versus the pinned driver order
  or the live stop/drain contract.
- **Next small task:** retain UQ-029/UQ-016 as gates; do not activate CSI RX,
  ISP or DMA until reset/order and stop/drain contracts are validated.

## CSI host access with bridge and D-PHY config clocks disabled — 2026-12-14

- **Task and scope:** finish the opt-in host-only D-PHY configuration-clock
  probe, capture its Tab5 result, update the evidence/status records, and keep
  CSI reception, ISP and DMA inactive.
- **Implemented:** starting from `HOST_CTRL=0`, the staged probe clears the
  D-PHY configuration-clock enable, verifies `phy_clock=0x000002A3`, then
  re-reads host version `0x3135302A`. Added success and failed-write host
  regressions and dispatched this mode without a STOPSTATE wait.
- **Not implemented:** no CSI RX, live-stop/drain proof, active ISP or camera
  DMA, frame, photo, or video. UQ-029 and UQ-016 remain open.
- **Files changed:** `CMakeLists.txt`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/hardware/native_camera_owner_preflight.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The unrelated
  dirty `tests/hardware/__pycache__/run_native_scheduler_probe.cpython-314.pyc`
  is excluded.
- **Validation:** focused MIPI CTests **21/21 PASS** using
  `ctest --preset maia-host -R 'esp32p4_mipi_owner_(runtime|csi|dphy)' --output-on-failure`;
  P4 `maia_m0_image` structural gate **PASS** with standalone Espressif GCC
  14.2.0/esptool 4.12.0; `git diff --check` **PASS**. The build emitted
  warnings in unchanged shell, assembler, generated parser, Helix and HTTPS
  sources; none were in this probe's changed sources.
- **Hardware evidence:** protected Tab5 probe returned `HOST_CTRL=0`,
  `phy_clock=0x000002A3`, and host version `0x3135302A`.
  `sys_clock=0x0C0D5E78`, `sys_reset=0x20000040`; ISP stayed reset, no active
  lanes or STOPSTATE, sensor PID `0xEB52`, LCD 32→68 with no errors/timeouts.
  Success marker present, no fatal, and original app restored; its SHA-256 is
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
  Probe-image SHA-256:
  `e7e4f49f8c744d0480d1962e5403cc83425b61cb5ea62c274985fab71c7c17a5`.
  Report/captures:
  `../../maia-rtos-recovery/tab5-camera-bridge-dphy-config-off-probe-20261213-01/`;
  exact reproduction command and primary sources are in
  `docs/hardware/EVIDENCE.md`.
- **Known risks:** this only proves host-version access in the tested sequence;
  host/bridge module clocks and reset pulse/release remained present. It neither
  establishes D-PHY readiness nor resolves the TRM/driver ordering discrepancy.
- **Next small task:** keep UQ-029/UQ-016 as gates; continue with a separately
  bounded source-backed probe to isolate a remaining clock/reset dependency.
  Do not enable CSI RX, ISP or DMA until the reset/order and stop/drain
  contracts are established.

## RAW8 GDMA configuration mismatch — 2026-12-14

- **Task:** continue the opt-in Tab5 SC2356 one-shot RAW8 capture diagnostic,
  resolving the latest configuration readback failure without claiming a frame.
- **Implemented:** changed the candidate DW-GDMA CH2 `CTL1` from `0x00108840`
  to `0x000F87C0`, matching the third protected attempt's silicon readback and
  the value used by the prior native framebuffer path. Pre-enable failure
  paths attempt to restore the idle channel, bridge configuration, and LCD
  edit lease; a failed restore is reported distinctly. Added the result and
  gate status to hardware evidence, the CSI/ISP audit, STATUS, and checklist.
- **Not implemented:** no successful DMA setup with the corrected value, no
  CSI reception/ISP transfer, frame, photo, or video. Do not retry the current
  capture image: it proceeds directly from config readback to channel/bridge
  enable, while UQ-016/UQ-029 still prohibit activating that path.
- **Files changed in this unit:** `tests/hardware/native_camera_raw8_capture.c`,
  `docs/hardware/EVIDENCE.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff. The earlier
  uncommitted RAW8 helper/cache-preparation changes remain in the worktree.
- **Validation:** `camera_raw8_frame_plan_test` and `psram_window_test`
  **2/2 PASS**. P4 `maia_m0_image` flash-XIP structural validation **PASS**
  (six segments, entry `0x40000020`, checksum and validation hash valid);
  ELF has no undefined or matching FreeRTOS/ESP-IDF runtime symbols.
  Image SHA-256:
  `53962b60af7c8dc02b5698848d419b2a8324e4e426b8568a4e6eaae36a60ba92`.
  `git diff --check` passed.
- **Hardware evidence:** the three prior protected attempts all failed without
  fatal and restored the original app. Attempt 3 observed
  `CTL1 expected=0x00108840`, `observed=0x000F87C0`, `capture_stage=0x6`,
  `dma_status=0`, `bytes=0`; no channel enable or frame. The corrected image
  has not been run. Artifacts and hashes are in
  [hardware evidence](hardware/EVIDENCE.md#protected-raw8-capture-probe-stopped-at-gdma-configuration--2026-12-14).
- **Known risks:** RAW8 transfer geometry and camera DMA/cache ownership remain
  candidates; pre-enable rollback is compile-tested but not device-tested.
  UQ-016 reset/stop/drain and UQ-029 ordering remain unresolved.
- **Next small task:** reconcile the source-backed integrated CSI/ISP reset and
  stop/drain sequence; only after those gates are satisfied, split a safe
  configuration-readback check from any diagnostic that starts CSI/DMA.

## TRM CSI reset and VDMA stop/drain reconciliation — 2026-12-14

- **Task:** compare the current official TRM and errata with the pinned
  ESP-IDF v5.4.2 CSI/GDMA start-stop helpers; do not activate the device path.
- **Implemented:** documented the TRM's bounded stop acknowledgement contract:
  disable the VDMA channel, wait for `CH_DISABLED_INTSTAT`, then consider the
  ISP/CSI-host reset steps. Clarified that `DMA_TFR_DONE` is not stop
  acknowledgement, the P4 GDMA has no `FIFO_EMPTY` field, and `CH_SUSP` alone
  does not prove a current transaction has completed. Recorded the pinned
  vendor controller's non-waiting stop as a source difference, not a native
  teardown contract. Kept the combined CSI-Bridge reset placement unresolved:
  §39.7.1/§39.7.5 specify a `1`→`0` pulse, while §43.7.1.1 later says set `1`
  without a release step; Errata v1.6 does not correct this.
- **Not implemented:** native bounded hardware wait, CSI/ISP reset sequence,
  camera no-DMA probe, CSI reception, frame capture or video. UQ-016/UQ-029
  remain open; the no-effect gate remains in force.
- **Files changed:** `docs/hardware/EVIDENCE.md`,
  `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this
  handoff.
- **Validation:** source excerpts checked against Espressif ESP32-P4 TRM v1.0
  §§7.5.7, 39.7.1, 39.7.5, 43.7.1–2 and ESP-IDF commit
  `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`; Espressif Errata v1.6 summary
  checked. Local links/anchors **7/7 PASS**; `git diff --check` **PASS**.
- **Hardware evidence:** none from this task; no register writes, CSI RX,
  sensor stream or DMA. Existing evidence remains limited to parked access and
  D-PHY STOPSTATE, not active capture or teardown.
- **Known risks:** reset-step composition is still ambiguous; `CH_DISABLED`
  implementation/timing and live resource ownership have no target validation.
- **Next small task:** design a source-grounded, bounded reset-only experiment
  that keeps CSI RX/ISP/DMA and the sensor stream off, or obtain a primary-source
  correction. Do not run any frame-path probe before reset placement is
  resolved and the native stop/drain contract is implemented.

## Parked CSI-Bridge reset-field probe design — 2026-12-14

- **Task:** define a bounded reset-only experiment without activating CSI RX,
  ISP, camera DMA, or sensor streaming.
- **Implemented:** documentation-only design for a separate diagnostic. It
  requires healthy LCD progress, successful parked MIPI-owner/GDMA preflight,
  an added explicit zero-mask check for the ISP clock (the current owner
  helper samples but does not enforce it), and a future read-only SC2356
  stream-state check (`0x0100 == 0`). It excludes
  the current standby helper because that helper writes the RAW8 mode table.
  The only planned MMIO writes are masked updates to `RST_EN_CSI_BRG`: verify
  asserted (`1`), write `0` for the `1`→`0` pulse, then restore/verify `1`.
  All CSI clocks remain parked; host/ISP stay reset; no
  host/data-enable/D-PHY/GDMA/DSI accesses, sensor writes, CAM_RST, or
  GPIO36/MCLK. The protected runner's 120-tick LCD ceiling is reused as a
  bounded test budget, not a measured deadline. Pre-write abort cancels the
  logical owner claim; any reset pulse quarantines camera ownership for that
  boot. Do not attach/enable a camera IRQ route; abort if any other required
  pending status cannot be verified read-only in the parked state. Failed
  reset restoration also requires a clean product reboot.
- **Not implemented:** no firmware diagnostic or read-only sensor-state API;
  no reset write or hardware run. This experiment can show only register
  field readback and no observed LCD regression. It cannot establish reset
  propagation or resolve the active-capture sequence; UQ-029 remains open.
- **Files changed:** `docs/hardware/EVIDENCE.md`,
  `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this
  handoff.
- **Validation:** `git diff --check` **PASS**; all new relative documentation
  links and anchors **PASS**. No build/test suite was run because this unit
  changes documentation only.
- **Hardware evidence:** none from this task. CSI RX, ISP, camera DMA, sensor
  streaming, GPIO36/MCLK and CAM_RST were not activated or written.
- **Known risks:** the TRM's reset steps remain ambiguous; a reset-field
  readback is not proof of internal reset propagation. UQ-016 stop/drain
  implementation and target validation are also still required before an
  active-path test.
- **Next small task:** implement the read-only stream-state preflight and a
  standalone parked reset-field diagnostic with fail-closed guards. Build and
  host-test it first; do not run it on hardware until its no-effect gates and
  recovery behavior are reviewed. Even a passing parked run must leave UQ-029
  open and must not enable CSI RX, ISP, or DMA.

## Read-only SC2356 status and parked bridge-reset probe — 2026-12-14

- **Task:** implement the read-only sensor stream check, require the ISP camera
  clock mask to be parked, and add an isolated masked reset-field diagnostic.
- **Implemented:** `maia_tab5_camera_stream_get()` verifies PID `0xEB52`, reads
  `0x0100`, performs no sensor/expander writes, and leaves output unchanged on
  failure. Parked owner preflight now rejects nonzero ISP camera-clock fields.
  The opt-in reset operation revalidates parked MIPI/GDMA/ISP state under lock,
  writes only the `RST_EN_CSI_BRG` field `1`→`0`, attempts restoration to `1`,
  cancels the claim on pre-write refusal, and quarantines after any write
  attempt. A separate runner checks healthy LCD progress, sensor stream-off,
  and 120 ticks of post-action LCD progress.
- **Not implemented:** no reset pulse, LCD observation, or camera test was run
  on the Tab5. No CSI RX, ISP, DMA, or frame capture was enabled. UQ-016 and
  UQ-029 remain open.
- **Files changed:** `boards/m5stack/tab5/camera.c`,
  `include/maia/boards/tab5_camera.h`,
  `soc/espressif/esp32p4/mipi_owner_runtime.c`,
  `soc/espressif/esp32p4/mipi_owner_runtime_internal.h`,
  `tests/host/tab5_camera_test.c`,
  `tests/host/esp32p4_mipi_owner_runtime_test.c`,
  `tests/hardware/native_camera_owner_preflight.c`, `CMakeLists.txt`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`, and this handoff.
- **Validation:** `cmake --build --preset maia-host --target
  tab5_camera_test esp32p4_mipi_owner_runtime_test` **PASS**;
  `ctest --preset maia-host -R '^(tab5_camera_test|esp32p4_mipi_owner_)'`
  **27/27 PASS**; opt-in flash-XIP image
  `cmake --build build-p4-reset-probe --target maia_m0.elf` **PASS**.
- **Hardware evidence:** the runner was executed on `/dev/cu.usbmodem1301`
  with ESP32-P4 rev. v1.3; see the follow-up entry below. It aborted at the
  parked-field gate before any camera reset MMIO write.
- **Known risks:** TRM v1.0 §43.7.1.1 and the pinned ESP-IDF v5.4.2 reset order
  remain unresolved; readback cannot prove internal reset behavior. The native
  UQ-016 stop/drain implementation and target validation are still required
  before active reception.
- **Next small task:** identify the exact mismatching parked field using
  read-only `SYS/PHY/ISP/RESET/NORST` values. Do not weaken the guard or repeat
  the pulse until every field passes. Keep CSI RX, ISP, camera DMA, and frame
  capture disabled.

## Parked CSI-Bridge reset-field probe — Tab5 preflight abort — 2026-12-14

- **Task:** run only the exclusive reset-field diagnostic and preserve UART,
  LCD counters, and the original application.
- **Result:** the P4 rev. v1.3 booted the diagnostic. It reported
  `claim=-5`, `preflight=0x00000004` (`PARKED_FIELDS`), `stage=0`, and
  `write_attempted=0`. The sensor getter and reset pulse were not reached.
  LCD counters advanced `0x85`→`0x8D`; errors, timeouts, and stopped remained
  zero. Runner result was correctly `probe_pass=false`.
- **Recovery:** the runner captured and validated the original factory app
  (2,093,696 bytes), restored it with hash verification, and captured its
  original ESP-IDF boot output. `restore_verified=true`.
- **Files changed:** `docs/AGENT_HANDOFF.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, and `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`.
- **Artifacts:** [local run directory](../../maia-rtos-recovery/native-camera-reset-field-20261214-2232/),
  including `probe-boot-1.log`, `restore-boot.log`, `report.json`, and the
  factory backup. The captured probe does not include the individual values
  behind `PARKED_FIELDS`; that is the immediate diagnostic gap.
- **Validation:** `cmake --build build-p4-reset-probe --target maia_m0_image`
  **PASS**; standalone esptool v4.12.0 image packaging and
  `f0_flash_image_test` **PASS**. The runner used the same pinned environment
  and `--capture-seconds 45`.
- **Known risks:** this did not exercise the reset field and cannot establish
  reset propagation or visual LCD quality. UQ-016/UQ-029 remain open.
- **Next small task:** add a source-grounded, read-only snapshot of the exact
  masked parked-field values; keep the preflight fail-closed and rerun the
  reset pulse only after every gate passes. Do not enable CSI RX, ISP, or DMA.

## Parked CSI-Bridge ISP-mask diagnosis — 2026-12-15

- **Task:** run the updated reset-only image once to expose the masked
  `SYS/PHY/ISP/RESET/NORST` values already read by preflight. Do not continue
  to the sensor getter or reset pulse unless every parked-field gate passes.
- **Result:** the Tab5 ESP32-P4 rev. v1.3 reported
  `SYS=0`, `PHY=0`, `ISP=0x02800000`, `RESET=0x38000000`, and `NORST=0`.
  Since `MAIA_MIPI_CAMERA_ISP_FIELDS=0x03800000` is required to be zero, the
  ISP mask alone explains `preflight=0x4`. The run aborted with
  `claim=-5`, `write_attempted=0`; no sensor getter or bridge reset write was
  reached. LCD advanced `0x85`→`0x8D` with zero errors, timeouts, or stopped.
- **Recovery:** runner returned `probe_pass=false`, backed up the factory app
  (2,093,696 bytes; SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`),
  and verified restoration (`restore_verified=true`). The original app's boot
  output was captured.
- **Files changed:** `docs/AGENT_HANDOFF.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, and `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`.
- **Artifacts:** [local run directory](../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/),
  including the probe UART, restore UART, report, and factory backup.
- **Validation:** existing P4 image build/hash recorded above; the protected
  hardware runner completed its automatic restore and verified it. The
  diagnostic itself is a negative result, not a reset-pulse test.
- **Known risks:** the earlier native MIPI gate audit observed the ISP
  function clock on while its module remained in reset. The meaning and owner
  of the observed mask must be reconciled before changing the fail-closed
  requirement. UQ-016/UQ-029 remain open; CSI RX, active ISP, camera DMA, and
  frame capture remain prohibited.
- **Next small task:** verify the masked ISP bits against the primary register
  definition and trace which native startup path owns/enables them. Keep the
  guard unchanged; do not repeat the reset pulse until the expected parked
  state is justified and all gates pass.

## ISP clock-selector source conflict and native boot trace — 2026-12-15

- **Task:** decode the preflight ISP mask against the TRM and pinned SDK, then
  trace the native boot path for a writer/owner without changing MMIO state.
- **Result:** `0x02800000` means selector `[24:23]=1`, enable bit25=1. TRM
  v1.0 Register 12.43 pp.1151–1152 says selector 1 is PLL_F240M and 2 is
  PLL_F160M. Pinned ESP-IDF v5.4.2 commit
  `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` maps PLL160 to 1 and PLL240 to 2
  in `isp_ll_select_clk_source()`. Physical source frequency is unresolved.
- **Native path:** `boot_main` calls `maia_display_init` before task creation;
  ST7121 display preparation reads the ISP word, then native park/gate and
  camera preflight preserve/read it. No ISP clock-register writer was found
  in the inspected path. The current capture starts after display init, so
  the initial owner/value is still unknown.
- **Files changed:** `docs/AGENT_HANDOFF.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/audits/native-mipi-gate.md`, `docs/hardware/EVIDENCE.md`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/plans/STATUS.md`, and
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`.
- **Validation:** source trace and pinned field definitions reviewed; no code
  changed and no hardware access/reset was performed.
  `git diff --check` **PASS**.
- **Known risks:** TRM and pinned HAL disagree on the PLL selector mapping.
  Do not assert the physical frequency or relax the fail-closed ISP check.
  UQ-016/UQ-029/UQ-030 remain open.
- **Next small task:** identify the pre-app owner or obtain an authoritative
  Espressif correction for the selector mapping. Keep ISP clocks, camera
  preflight, and CSI Bridge reset behavior unchanged until then.

## Read-only ISP clock trace across native product startup — 2026-12-15

- **Task:** resolve the applicable TRM/SDK source conflict as far as the
  published sources allow and sample `HP_SYS_CLKRST+0xA8` at boot entry and
  immediately before/after native display initialization.
- **Result:** the official ESP32-P4 chip-revision v1.3 TRM Pre-release v0.4,
  Register 10.43 pp.689–690, confirms the v1.0 mapping (selector 1 =
  PLL_F240M, 2 = PLL_F160M). Pinned ESP-IDF v5.4.2 maps the named PLL sources
  oppositely. The official errata v1.6 summary has no selector correction.
  The semantic disagreement is confirmed, not resolved.
- **Hardware:** Tab5 ESP32-P4 rev. v1.3 sampled `0x02F82000` at
  `maia_boot_main` entry, before `maia_display_init()`, and after display
  initialization. Masked ISP fields were `0x02800000` in all three readings.
  The value was present by native app entry and unchanged through the display
  path. `start.S`/`maia_soc_early_init()` do not write this register; the
  earlier owner remains unknown. Native LCD reported ready. No camera frame
  capture, ISP processing, or camera DMA was started.
- **Restoration:** runner `probe_pass=true`, `restore_verified=true`,
  no fatal/stack-fault marker. Original app SHA-256
  `08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`;
  diagnostic image SHA-256
  `3a279e3141a25b9e5f25b896f62d3febb07d0fb33250ccc14813843bfc0ed6a5`.
  Captures: [ISP trace run](../../maia-rtos-recovery/isp-clock-trace-20261215/).
- **Files changed:** `CMakeLists.txt`, `boards/m5stack/tab5/boot_main.c`,
  `docs/hardware/EVIDENCE.md`, `docs/hardware/OPEN_QUESTIONS.md`,
  `docs/plans/STATUS.md`, `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`,
  `docs/audits/native-mipi-gate.md`, and this handoff.
- **Validation:** RV32 flash-XIP image build **PASS**; non-product CMake profile
  correctly rejected; protected Tab5 runner **PASS**; native LCD-ready log
  observed; restoration hash verified. `git diff --check` **PASS**.
- **Known risks:** the TRM and SDK still conflict about physical source
  encoding; the value's owner predates `maia_boot_main` and is unidentified.
  The trace is diagnostic-only and writes no ISP register. UQ-016/UQ-029/UQ-030
  remain open; the camera guard was not changed and the CSI Bridge reset was
  not retried.
- **Next small task:** obtain authoritative selector clarification or trace
  the firmware/boot stage before this app entry without changing ISP clocks.

## Read-only installed bootloader ownership audit — 2026-12-15

- **Task:** inspect the pre-app second-stage bootloader without changing ISP,
  CSI, or DMA state.
- **Result:** `sdkconfig` sets bootloader offset `0x2000`. A read-only
  `esptool.py v4.12.0 read_flash` captured 23,136 bytes from the Tab5; SHA-256
  `5d0feef7760570bdecbcb23220742b08a297e039062479d3b633ed53635233b5` matches
  both preserved bootloader binaries byte-for-byte. `image_info` validated its
  checksum/hash. The embedded build-time string is `Nov 10 2026 17:18:35`;
  the prior boot log reports `ESP-IDF v5.4.2-dirty`.
- **Static/source review:** all three segments were disassembled with the
  Espressif `riscv32-esp-elf-objdump` from `esp-14.2.0_20241119`. The
  disassembly scan found no target `0x500e60a8` literal or direct operand
  clearly resolving to `+0xa8` from the `0x500e6000` base; neighboring
  `+0xa0`/`+0xa4` references are present. A generic `168(a0)` operand in
  segment 1 cannot be resolved to this MMIO address from disassembly alone.
  Pinned upstream v5.4.2 startup code has no explicit ISP selector operation
  in the reviewed path, but no matching bootloader ELF/map or exact dirty
  source revision is preserved. This does not exclude indirect access, ROM
  behavior, or inherited hardware state.
- **Hardware:** only flash reads were issued; esptool performed an RTS hard
  reset afterward. No flash write, ISP change, CSI reset, camera capture, or
  camera DMA occurred. A first read at `0x0000` returned erased bytes; the
  configured offset is `0x2000`, and the blank capture is labeled accordingly.
- **Files changed:** `docs/hardware/EVIDENCE.md`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, and this handoff.
- **Validation:** image/hash comparison and static disassembly completed;
  documentation references checked; `git diff --check` **PASS**. No firmware
  build or runtime test was needed for this documentation-only unit.
- **Known risks:** this narrows but does not identify the ISP clock's initial
  owner. Selector mapping, pre-app source, and UQ-030 remain unresolved; keep
  the camera guard unchanged and do not retry the CSI Bridge reset.
- **Next small task:** obtain the exact source/build manifest or bootloader ELF
  for the preserved dirty image, or authoritative Espressif clarification.
  Until then, do not infer ROM ownership or physical ISP frequency.

## Installed ISP bootloader ELF/map follow-up — 2026-12-15

- **Task:** use the build ELF/map and exact linked source context to refine the
  read-only second-stage audit for UQ-030.
- **Implemented:** confirmed the recovery build manifest points to the
  `bootloader.elf`; verified the ELF/map hashes and that sibling
  `bootloader.bin` matches the installed readback. Symbolized disassembly
  resolves `+0x14/+0x30` as MSPI/flash clock accesses and `+0xA0/+0xA4` as
  ADC clock/divider accesses. No direct ISP `CTRL25`/`+0xA8` operation appears
  in the reviewed source or executable sections. The TRM v1.0 reset row lists
  ISP bits [25:23] as zero, unlike the observed snapshot.
- **Not implemented:** no claim that ROM wrote the value; no selector mapping
  resolution, clock/reset change, camera retry, or DMA/capture.
- **Files changed:** `docs/hardware/EVIDENCE.md`,
  `docs/hardware/OPEN_QUESTIONS.md`, `docs/plans/STATUS.md`,
  `docs/plans/CHECKLIST_P4_NO_FREERTOS.md`,
  `docs/audits/native-camera-csi-isp-boundary.md`, and this handoff.
- **Test results:** documentation-only; `git diff --check` **PASS**; new
  internal links match the evidence heading and referenced files. No firmware
  build or automated test is applicable.
- **Hardware evidence:** no new device interaction. Prior readback remains
  byte-identical to the build binary; no flash write, ISP change, CSI reset,
  camera stream, or DMA was performed.
- **Known risks:** ESP-IDF checkout remains dirty, so the exact complete source
  state is not reproducible from a clean revision. Static review cannot rule
  out indirect/data-driven writes or ROM behavior; TRM v1.0 reset defaults do
  not establish v1.3 reset behavior. UQ-030, selector encoding and ownership
  remain open.
- **Next small task:** obtain authoritative selector/reset clarification or
  source-level/observable evidence from before the second-stage bootloader;
  keep camera guards and clock/reset state unchanged.

## Isolated ISP startup hook capture — 2026-12-16

- **Implemented:** built a temporary direct-log hook in a separate
  `idf.py -B` directory and sampled `CTRL25` immediately before and after
  `bootloader_init()` on a USB reset. Both samples were `0x02f82000`.
- **Important correction:** an initial prototype kept the pre-init sample in
  BSS; `bootloader_init()` clears BSS, making its `before=0` log invalid.
  That sample is discarded. The final hook logs directly from each callback.
- **Not implemented / risks:** no POR sample, attribution to the earlier
  writer, physical clock-source confirmation, camera capture, CSI reset, or
  DMA. UQ-030 remains open; keep camera guards unchanged.
- **Validation:** isolated ESP-IDF v5.4.2-dirty build passed; image size
  `0x5b30`, checksum valid, and hook disassembly shows reads only from
  `0x500e60a8`. The original full `0x6000`-byte region was restored and
  verified byte-identical; serial boot loaded the factory app and reported
  wallpaper applied.
- **Files changed:** hardware evidence, open questions, camera audit, status,
  checklist, and this handoff. Temporary source and build/log artifacts are
  preserved outside the repository in the recovery directory.
  [Capture, sources and rollback](hardware/EVIDENCE.md#isolated-direct-log-bootloader-hook-capture-for-uq-030--2026-12-16).
- **Next small task:** establish POR/reset-state ownership or obtain
  authoritative Espressif clarification; do not touch camera clocks, guards,
  resets, or DMA.

## Protected RAW8 capture retry — 2026-12-16

- **Implemented:** opt-in RAW8 reservation and D-PHY setup accept the
  documented inherited ISP clock fields without writing them or releasing
  ISP reset. Reset-only preflight is unchanged. The diagnostic requires an
  active LCD before attempting capture and reports an unconfirmed channel
  stop separately without releasing its framebuffer.
- **Hardware:** sensor standby, STOPSTATE and DMA configuration passed.
  `CH_DISABLED` was observed without `DMA_TFR_DONE`; no frame was
  validated. LCD resumed and the factory app was restored and verified.
- **Tests:** 28/28 focused host CTests and flash-XIP image validation passed.
  See [command, sources and logs](hardware/EVIDENCE.md#raw8-csi-dma-start-and-stop-without-frame--2026-12-16).
- **Risk / next task:** this does not prove the reason for the RAW8
  timeout or validate the active ISP pipeline. Port the working reference
  order (DMA and bridge, configure/enable ISP, stream-on), then require a
  complete RGB565 frame with bounded shutdown. Do not wait for UQ-030 or
  assume vendor `bypass_isp` leaves ISP in reset.

## MJPEG clip owner review — 2026-12-18

- **Task:** record the owner's visual review of the diagnostic clip.
- **Implemented:** the owner watched the clip and confirmed: “O vídeo ficou bom.” [“The video looks good.”]
  STATUS, EVIDENCE and CHECKLIST now record this review.
- **Not changed:** no camera acceptance criteria or UQ-031 status changed.
- **Validation:** documentation-only; `git diff --check` and evidence-link
  verification.
- **Next small task:** improve MJPEG frame rate and add LCD preview while
  keeping the diagnostic-only acceptance and UQ-031 open.

## Continuous CSI stream source review — 2026-12-18

- **Task:** identify a source-grounded path to avoid restarting the camera for
  every diagnostic MJPEG frame.
- **Implemented:** reviewed the preserved M5Stack two-buffer V4L2 loop,
  Espressif `esp_video` 0.7.0 queue/backup-buffer callbacks, and pinned
  ESP-IDF v5.4.2 CSI controller completion/rearm order. Added UQ-032 and
  synchronized EVIDENCE, the CSI/ISP audit, STATUS and CHECKLIST.
- **Not implemented:** no firmware, register writes, stream-on interval or DMA
  behavior changed or tested. No foreign runtime/API was ported.
- **Key risk:** the reference transfer size is input-RAW8-derived while its
  destination capacity is output-RGB565-derived; this remains entangled with
  UQ-031. Do not copy that geometry or relax frame acceptance.
- **Validation:** documentation-only; verify source revisions/licenses,
  internal links and `git diff --check`.
- **Next small task:** design and implement a bounded native frame queue and
  DMA rearm callback using the existing MaiaRTOS DW-GDMA IRQ ownership,
  explicit cache handoff and a safe drop/backup policy; then validate on Tab5.

## 8 MiB native PSRAM window — 2026-12-18

- **Task:** provide the next memory prerequisite for camera buffering by
  expanding the boot-exclusive native CPU mapping, without changing CSI/DMA
  geometry.
- **Implemented:** mapped physical `[0, 8 MiB)` at `0x4B800000` with 128
  64-KiB pages (MMU slots 896–1023). The report remains 536 bytes by storing
  format-checked 13-bit PSRAM MMU entries in `uint16_t`.
- **Files:** public PSRAM header, internal window driver, P4 native probe,
  strict probe parser/host fixture, CMake option description, PSRAM audit,
  EVIDENCE, OPEN_QUESTIONS, STATUS and checklist.
- **Validation:** `psram_window_test` and `native_probe_result_test` pass.
  P4 RAM probe build passed the native-runtime symbol gate. On Tab5 rev1.3,
  2,097,152 words matched FNV-1a `465bfb4c`; all 128 MMU entries/selector and
  PSRAM mode/clock restored; saved first4KiB restored and reread. The strict
  runner passed. Sanitized capture:
  `docs/audits/native-psram-window-8mib-hardware.txt`.
- **Not implemented:** no DMA/cache concurrency, allocator, LCD reservation,
  camera buffers, CSI stream or frame-geometry change. UQ-031/UQ-032 remain
  open. Test overwrote the rest of the 8-MiB physical range intentionally;
  only the first4KiB was restored before the RAM-only runner reset to flash.
- **Next small task:** specify non-overlapping LCD/camera memory ownership, then
  implement bounded native rearm/backpressure without inferring UQ-031 geometry.

## Host-only PSRAM buffer-range ownership — 2026-12-18

- **Task:** define and test non-overlapping buffer ownership before continuous
  camera rearm, without inventing the unresolved camera extent or buffer count.
- **Implemented:** private fixed-slot interval leases use checked half-open
  ranges, exact owner/generation tokens, and sticky quarantine. Adjacent
  intervals are accepted; overlap and overflow are rejected.
- **Validation:** `cmake --preset maia-host`,
  the interval/logical-lease/capture-session targets built with warnings as
  errors, and the focused related CTest set passed (3/3).
- **Limitations:** synthetic host addresses only; no allocation, lock, mapping,
  DMA/cache qualification, camera/display integration, or device test. The
  current LCD source range remains a software placement contract, not evidence
  of camera coexistence. UQ-031/UQ-032 remain open.
- **Files:** `drivers/camera/buffer_range_lease.{h,c}`,
  `tests/host/camera_buffer_range_lease_test.c`, CMake, buffer ownership audit,
  CSI/ISP audit, OPEN_QUESTIONS, STATUS and checklist.
- **Next small task:** integrate interval claims with actual LCD/camera buffer
  lifetimes only after the camera extent is accepted; then build bounded DMA
  rearm/backpressure with explicit cache handoff.

## Host-only camera stream handoff policy — 2026-12-18

- **Task:** advance UQ-032 with a bounded buffer-state/selection model without
  assuming the unresolved frame geometry or changing hardware.
- **Implemented:** fixed caller-provided descriptor array; O(1) free/ready
  queues; one backup/drop buffer; generation-checked consumer tokens; explicit
  `REARM_BUFFER`, `REARM_BACKUP` and safe-boundary `STOP` decisions.
- **Validation:** host build with warnings-as-errors and related CTest set
  passed (4/4): stream handoff, PSRAM range lease, logical resource lease and
  one-shot capture session models. Test payloads are synthetic 64-byte frames.
- **Limitations:** no real addresses/range leases, DMA/cache operation, IRQ,
  scheduler, sensor, CSI/ISP, MJPEG integration or hardware test. `STOP` means
  “do not select another buffer”; it does not stop or drain hardware.
  UQ-031/UQ-016 remain open and UQ-032 is not complete.
- **Files:** `drivers/camera/stream_handoff_model.{h,c}`,
  `tests/host/camera_stream_handoff_model_test.c`, CMake, stream-handoff audit,
  CSI/ISP audit, OPEN_QUESTIONS, STATUS and checklist.
- **Next small task:** connect this policy to real buffer leases and the native
  camera owner only after validating boundary/teardown conditions; then plan
  the hardware capture procedure for one continuous stream.

## Host-only camera stream/range lease composition — 2026-12-18

- **Task:** compose stream buffer descriptors with half-open address-range
  leases without selecting camera geometry or introducing hardware/runtime
  behavior.
- **Implemented:** queue initialization leases each caller-provided capacity
  range and rolls back earlier claims if a later range conflicts or cannot be
  claimed. Tests preload a synthetic display lease and verify overlap rollback.
  `STOP` retains every range; release is denied until the queue is stopped,
  consumers are drained and the caller separately reports hardware quiescence.
  Failed buffers quarantine their ranges. Consumer generations survive clean
  teardown/reinitialization so copied stale tokens cannot release new frames.
- **Validation:** `cmake --preset maia-host`; warnings-as-errors build of
  `camera_stream_handoff_model_test`, `camera_buffer_range_lease_test`,
  `camera_resource_lease_test` and `camera_capture_session_test`; related
  CTest **4/4 PASS**. Frames and addresses are synthetic.
- **Limitations:** HOST-TESTED model only. No runtime owner integration,
  allocator, real LCD/camera addresses, cache/DMA/IRQ/task operation or
  hardware test. Caller-reported quiescence is not hardware evidence. UQ-031
  and UQ-016 remain open; UQ-032 physical acceptance is incomplete.
- **Files:** stream handoff model/header/test, CMake, stream/range/CSI-ISP
  audits, OPEN_QUESTIONS, STATUS and checklist.
- **Next small task:** trace the existing native camera owner’s buffer and
  teardown boundary against UQ-031/UQ-016; do not bind runtime ranges or assert
  safe reuse until those contracts are verified.

## Existing native camera owner/buffer/teardown trace — 2026-12-19

- **Task:** inspect the current native capture owner and map its buffer lifetime
  and teardown against UQ-031/UQ-016, without changing MMIO or choosing frame
  geometry.
- **Finding:** there is no production camera capture service yet. The checked-in
  capture path is `tests/hardware/native_camera_owner_preflight.c` calling the
  one-shot `tests/hardware/native_camera_raw8_capture.c` probe. It borrows the
  LCD edit backbuffer, uses the framebuffer-sized candidate extent, and does
  not invoke the host capture-session or stream/range lease models. MJPEG
  diagnostic iterations each execute a separate sensor stream-on/off. At this
  audit checkpoint, if cache preparation failed after the LCD edit lease was
  acquired, the probe returned without publishing the marked buffer; the LCD
  service had no edit-abort API, so that failure path could leave its edit
  state active. The following host-tested unit addresses this lease edge.
- **Teardown boundary:** the probe's order is sensor off, ISP stop/reset,
  bridge disable, then GDMA disable/poll. The poll accepts `DMA_DONE` with CHEN
  clear as an alternative to `DMA_DISABLED`, not the separate TRM `CH_DISABLED`
  acknowledgement. The capture routine does not issue a CSI-host reset. After
  any capture attempt, the outer MIPI owner quarantines its claim; the path is
  diagnostic and does not release it for runtime reuse.
- **Validation:** source trace only; no code or MMIO changes. `git diff --check`
  is the acceptance check for the documentation update. Hardware test:
  **NOT RUN**.
- **Files:** CSI/ISP boundary audit, OPEN_QUESTIONS, STATUS, checklist and this
  handoff.
- **Risks at that checkpoint:** the LCD edit-lease failure path needed a safe
  abort/recovery contract; UQ-016 shutdown order/acknowledgement and UQ-031
  frame/bridge extent remained open. No buffer range could be bound to runtime
  ownership yet.
- **Next small task at that checkpoint:** define and validate the LCD
  edit-lease abort/recovery behavior for the cache-preparation failure path.
  See the following host-tested unit for that result; use pinned TRM/vendor
  source and captured target evidence to settle teardown acceptance before
  runtime-owner integration. Do not reorder live MMIO speculatively.

## Host-tested LCD edit-lease abort — 2026-12-19

- **Task:** prevent a cache/DMA preparation failure from stranding the LCD
  edit lease, without changing camera MMIO or clearing sticky PSRAM faults.
- **Implemented:** the probe calls `maia_lcd_output_edit_abort()` and records
  its result. With healthy ownership, the backend returns the edit range
  through the existing guarded cache/ownership handoff without scheduling a
  framebuffer swap; the complete backbuffer is marked stale for the next
  lease. If the PSRAM window is faulted, the abort fails closed and the LCD
  service retains its resources in a terminal error state.
- **Not implemented:** no CSI/GDMA teardown, `CH_DISABLED` acknowledgement,
  MIPI release, production camera service, frame acceptance or hardware
  validation. UQ-016/UQ-031 remain open.
- **Files changed:** LCD output public/service APIs, DSI async backend, PSRAM
  ownership handoff, RAW8 probe, focused host tests, CSI/ISP audit,
  OPEN_QUESTIONS, STATUS and checklist.
- **Test results:** `cmake --preset maia-host`; build
  `lcd_output_test dsi_dpi_test psram_window_test`; focused CTest **3/3 PASS**;
  `git diff --check` PASS. The RAW8 P4 `maia_m0.elf` link fails because
  `SRAM_LOW` is over by 112 bytes. A detached build at baseline `b8555e0` with
  the same options fails by the same 112 bytes. Reusing the existing guarded
  handoff removed the 128-byte increase from the first implementation; no
  stack or linker limit was changed.
- **Hardware evidence:** NOT RUN. No hardware facts or captures were added.
- **Known risks:** this only prevents a healthy LCD lease from being stranded;
  a PSRAM ownership fault remains reset-only. Camera teardown/bridge drain and
  frame geometry remain unqualified.
- **Next small task at that checkpoint:** resolve the reported P4 low-SRAM
  link overflow, then resume source-grounded UQ-016 teardown verification.
  The follow-up below records the exact-profile replay and resolution; do not
  reduce stacks or alter the linker window without evidence.

## P4 RAW8 diagnostic scratch placement — 2026-12-19

- **Task:** resolve the reproducible `SRAM_LOW` link overflow without reducing
  stacks or changing linker limits.
- **Implemented:** placed the 1 KiB VFS/SD readback scratch
  `g_camera_sd_buffer` in `.maia_high_bss`. Source inspection confirms SDMMC
  DMA uses its dedicated low-SRAM storage and copies into the caller's buffer;
  this scratch is not passed directly to DMA.
- **Not implemented:** no CSI/ISP/GDMA capture sequence, accepted frame,
  teardown proof or hardware validation. UQ-016/UQ-029/UQ-031 remain open.
- **Files changed:** RAW8 diagnostic probe, CSI/ISP audit, STATUS, checklist
  and this handoff.
- **Test results:** the original profile reproduced a 208-byte low-SRAM
  overflow in both the current pre-change image and baseline `b8555e0`.
  `cmake --build build-p4-reset-probe --target maia_m0.elf -j4` then passed
  after relocation. The map reports `__stack_top=0x4ff27cd0`, leaving 0x330
  bytes below the low-SRAM limit; high BSS ends at `0x4ff67800`, and the
  unchanged 0x18800 heap ends at `0x4ff80000`. The earlier 112-byte note was
  not reproduced and its source configuration is unknown. `git diff --check`
  passed. CMake Tools had no active configure preset, so this build used the
  existing configured P4 build directory.
- **Hardware evidence:** NOT RUN; no capture or hardware result is claimed.
- **Known risks:** relocation consumes the prior 1 KiB high-SRAM margin;
  stack/linker limits remain unchanged. The high heap still has its configured
  0x18800 capacity. Runtime camera ownership, CSI teardown and frame geometry
  are unqualified.
- **Next small task:** continue source-grounded UQ-016/UQ-031 work; do not
  attempt a capture until CSI/DMA stop and frame-extent gates are resolved.
  See [the audit](./audits/native-camera-csi-isp-boundary.md).

## Error-aware camera DMA destination gate — 2026-12-19

- **Task:** prevent a DMA completion carrying error bits from being treated
  as a stable destination by the RAW8 diagnostic.
- **Implemented:** the probe and host regression share a private predicate.
  Clean natural single-block `DMA_DONE` is accepted only with no DMA errors
  and clear channel state; `DMA_DISABLED` is accepted only with the channel
  inactive. An active channel or `DONE` plus errors is rejected.
- **Not implemented:** no active-stop `CH_DISABLED` measurement, CSI-host
  reset, frame acceptance or hardware capture. UQ-016/UQ-029/UQ-031 remain
  open.
- **Files changed:** RAW8 probe, private DMA stop-gate header, capture-session
  host test, CSI/ISP audit, OPEN_QUESTIONS, STATUS, checklist and this handoff.
- **Test results:** `cmake --build build --target camera_capture_session_test
  -j4` and `ctest --test-dir build -R '^camera_capture_session_test$'
  --output-on-failure`: **1/1 PASS**. P4 image build
  `cmake --build build-p4-reset-probe --target maia_m0.elf -j4`: **PASS**.
- **Hardware evidence:** NOT RUN. The predicate is host-tested only; no
  physical DMA stop or frame is claimed.
- **Known risks:** this only tightens error handling on the existing
  diagnostic path. Natural completion remains distinct from an active-stop
  acknowledgement; MIPI ownership is still quarantined after every attempt.
- **Next small task:** implement a bounded channel-1 active-stop diagnostic
  that observes `CH_DISABLED` without resetting CSI-host or accepting a frame;
  run it only with a protected restore path and keep UQ-016 open until the
  physical acknowledgement is captured.
