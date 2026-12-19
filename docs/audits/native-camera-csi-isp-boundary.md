# Native SC2356 CSI/ISP integration boundary — 2026-12-09

**CAPTURE DESIGN; PARKED CSI REGISTER ACCESS HARDWARE-TESTED.** This document
defines a small native integration target for one camera frame. The
[parked access diagnostic](#native-parked-csi-access--2026-12-12)
does not enable camera MCLK, write the sensor, start CSI reception/ISP,
or allocate a camera frame buffer.

## Current stopping point

Native MaiaRTOS support currently includes read-only SC2356 identification,
manual MCLK control, and an opt-in 130-write RAW8 1280x720 mode table. The
physical `camera probe` read PID `0xEB52`; a separate core0 RAM probe later
applied the table and verified warm standby, RAW8 1280x720 and stream-off
without driving GPIO36 or pulsing CAM_RST. The manual MCLK command and shell
`camera mode raw8-720p` command remain NOT RUN. This does not establish MCLK
waveform, cold-start margins, CSI/ISP operation, or frame capture.
[Warm standby evidence](../hardware/EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10).

The 2026-12-12 source-only geometry audit found unresolved differences between
the pinned TRM and software references for CSI-Bridge horizontal units and
RAW8-input/RGB565-output transfer sizing. Neither candidate has been qualified
by native camera capture; see
[source reconciliation](#pinned-csiisp-geometry-and-handshake-reconciliation--2026-12-12).

A private host-only interval-lease model rejects overlapping ranges. A
host-only stream-handoff model now composes those leases with synthetic buffer
descriptors, including rollback on conflicts and teardown-gated release. These
models are not connected to the LCD or camera runtime and do not resolve
UQ-031/UQ-032. See the [PSRAM buffer-ownership audit](native-psram-buffer-ownership.md)
and [stream handoff audit](native-camera-stream-handoff.md).

## Existing native diagnostic capture-owner and teardown trace — 2026-12-19

This is a source audit of the existing diagnostic path, not a production-driver
or hardware qualification. The owner-preflight task calls
[`maia_camera_raw8_capture_probe`](../../tests/hardware/native_camera_raw8_capture.c#L1463)
from a serial capture loop
([call site](../../tests/hardware/native_camera_owner_preflight.c#L512)).
`CAMERA_CAPTURE_SEQUENCE_COUNT` is two for the ordinary RAW8 probe and follows
the MJPEG frame count for the diagnostic MJPEG build
([sequence selection](../../tests/hardware/native_camera_owner_preflight.c#L47)).
Each loop iteration invokes the whole one-shot probe, which starts and stops
the sensor stream; a multi-frame diagnostic sequence is not one uninterrupted
sensor-stream interval.

The probe uses the existing LCD edit lease as its DMA destination:
[`maia_lcd_output_edit_begin`](../../services/lcd_output.c#L51) gives the
non-owner task a seeded backbuffer, while publish hands that buffer back to
the LCD owner and waits for presentation
([edit service](../../services/lcd_output.c#L170),
[API contract](../../include/maia/services/lcd_output.h#L30)). The probe checks
the pointer fits its 32-bit DMA register and is 128-byte aligned
([destination checks](../../tests/hardware/native_camera_raw8_capture.c#L1524)).
It then uses the candidate `MAIA_CAMERA_LCD_FRAME_BYTES` extent for cache
preparation/synchronization and DMA validation
([frame plan](../../drivers/camera/raw8_frame_plan.c#L3),
[cache preparation](../../tests/hardware/native_camera_raw8_capture.c#L1565),
[post-DMA sync](../../tests/hardware/native_camera_raw8_capture.c#L1751)).
This is a borrowed LCD buffer and a probe-specific candidate extent, not an
independently allocated camera range or an accepted UQ-031 layout. The probe
does not call the host-only `capture_session`, stream-handoff, or address-range
lease models; repository references show those are used only by host tests.

The hardware probe's local preflight checks the chosen GDMA channel, status and
FIFO are idle, and that CSI bridge is disabled with zero reported depth before
it configures the candidate transfer. It polls completion in task context; it
does not use a camera completion ISR or the host stream-handoff queue. After
the transfer attempt, cleanup now samples GDMA after sensor stream-off. A
pre-existing terminal state is accepted only when the channel/ABORT state is
idle: either clean natural `DMA_DONE` or `CH_DISABLED`. Otherwise the probe
requests channel disable and its bounded poll requires the `CH_DISABLED` bit
with channel/ABORT state idle; a post-request `DMA_DONE` alone is not accepted
([stop gate](../../tests/hardware/native_camera_raw8_capture.c#L1666)).
If acknowledgement is absent, the probe returns before disabling the bridge or
stopping/resetting the ISP, leaving the capture resources quarantined. After
the terminal DMA condition, it disables the bridge and then stops/resets the
ISP. It still does not issue a CSI-host reset.

The shared gate has host tests for natural completion, stop acknowledgement,
dirty completion and active-channel rejection. At the time of this source
audit, the ordering was HOST-TESTED/build-checked only. A later protected Tab5
run exercised only the pre-existing natural-completion branch; the active-stop
`CH_DISABLED` branch remains untested (see the hardware follow-up below). Its
success path checks PHY STOPSTATE only after publishing the LCD edit buffer
([publish/STOPSTATE](../../tests/hardware/native_camera_raw8_capture.c#L1866)).

After any capture attempt, the outer diagnostic owner quarantines the camera
MIPI claim, including after a successful frame
([owner quarantine](../../tests/hardware/native_camera_owner_preflight.c#L545)).
Thus it intentionally does not release the MIPI resources for subsequent
runtime use. A cache/DMA preparation failure after acquiring the LCD edit lease
now restores the bridge and calls `maia_lcd_output_edit_abort()`, recording its
status
([failure branch](../../tests/hardware/native_camera_raw8_capture.c#L1565)).
With healthy PSRAM ownership, the LCD backend returns the edit range through
the existing guarded cache/ownership handoff without scheduling a framebuffer
swap, then marks the whole backbuffer stale so a later lease first preserves
the complete front image. If PSRAM ownership is faulted, the handoff fails;
the service enters its terminal error path and retains the resources rather
than clearing sticky fault state. This repairs the stranded-lease edge but is
not a per-buffer camera lifecycle or a reusable MIPI owner.

The prior handoff recorded a 112-byte overflow, but its originating build
configuration was not preserved. Replaying the exact profile below produced a
208-byte `SRAM_LOW` overflow both before this placement change and at baseline
`b8555e0`. The 1 KiB `g_camera_sd_buffer` is a VFS readback scratch buffer, not
a DMA destination: the SDMMC block transfer uses its dedicated low-SRAM DMA
storage and copies bytes to `read_destination`. It now resides in
`.maia_high_bss`, which is available in this diagnostic profile.

**Validation:** `cmake --build build-p4-reset-probe --target maia_m0.elf -j4`
passes with owner preflight, RAW8, JPEG and MJPEG enabled; SD-frame export is
off, with high SRAM, SMP and 360 MHz enabled. The map places `__stack_top` at
`0x4ff27cd0`, 0x330 bytes below the `SRAM_LOW` limit `0x4ff28000`. High BSS
ends at `0x4ff67800`; the 0x18800 high heap still ends at `0x4ff80000`, exactly
at the region limit. This consumes the former 1 KiB high-SRAM margin; no stack
size or linker limit changed. The previous 112-byte measurement remains
unreconciled, and is not claimed to represent this exact profile. No host test
was added for this placement-only change. A later protected hardware attempt
is recorded below; it does not exercise the active-stop branch.

**Disposition:** no MMIO sequence was changed. UQ-016's required ordered
disable/drain/acknowledgement and reset contract remains unresolved for this
probe; UQ-031 still blocks accepting the extent, bridge drain and frame layout.
The host-only models remain unconnected. Active-stop hardware validation for
this trace remains **NOT RUN**.

## Protected capture follow-up: natural completion only — 2026-12-19

**HARDWARE-TESTED, limited.** The protected Tab5 run recorded 28 pre-stop
samples, all with the camera channel/ABORT packed state idle,
`dma_stop_requested=0`, and natural status `0xA`; all reported
`dma_drained=1`. Thus the test passed through the natural-completion branch,
not the active disable/`CH_DISABLED` acknowledgement branch.

Twenty-seven capture returns and MJPEG frame-byte records were logged. Each of
the 28 DMA samples reported `0x383FF` items versus `0x38400` expected
(`0x1C1FF8` bytes); the 28th attempt did not produce a return marker within the
35-second capture window. The runner reported no fatal marker and verified
restoration of the preserved app. It did not produce the 30-frame AVI
finalization marker or a USB copy. A partial indexed AVI may remain on SD; its
suffix and cleanup were not verified. See the [measured evidence and limits](../hardware/EVIDENCE.md#2026-12-19-protected-csiisp-run-natural-completion-only).

## Host-tested source groundwork — not frame capture

The native Tab5 driver now has diagnostic stream control for sensor register
`0x0100`: `1` enables and `0` disables streaming, followed by register
readback. This behavior is adapted from the Espressif SC202CS sensor driver
[`sc202cs.c`, revision `035775e81d911ebb6aee57e55fcb969c97331e54`](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/sc202cs.c),
licensed Apache-2.0. The native implementation uses only MaiaRTOS I2C and
bounded retries; no Espressif runtime is included.

The PSRAM edit lease also exposes a pre-DMA-write cache synchronization step
and retains the existing post-write publication sync. Host regressions pass
for stream on/off, invalid input, bus failure/readback mismatch, and cache
sync success/failure. These are prerequisites only: neither helper is yet
integrated with CSI/ISP/GDMA, and neither host tests nor this code establish a
valid frame. There is no P4 build or physical capture in this unit; UQ-007,
UQ-016, and UQ-029 remain open.

## Sources and what they establish

- The [ESP32-P4 chip revision 1.3 TRM, pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
  documents the ISP input/camera/DMA controls in §34.7.5–7, pp.1574–1575,
  MIPI receive shutdown requirements in §38.7.2, p.1974, and DW-GDMA global
  completion in register 5.3, p.349. These are hardware design references, not
  evidence that a new sequence has been implemented or qualified.
- Pinned ESP-IDF revision
  [`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0):
  [`esp_cam_ctlr_csi.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c),
  [`isp_core.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_isp/src/isp_core.c),
  [`dw_gdma_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h),
  and [`ldo_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ldo_ll.h)
  are software/register references only. The CSI and ISP drivers include
  FreeRTOS queues/locks and SDK cache/lifecycle services; they must not be linked
  or wrapped by a compatibility shim.
- The preserved Espressif `esp_video` 0.7.0 snapshot is pinned to
  [`4cf66fe7aa60df51e6d858047651d089e44e6a2e`](https://github.com/espressif/esp-video-components/tree/4cf66fe7aa60df51e6d858047651d089e44e6a2e).
  Its [`esp_video_csi_device.c`](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c)
  chooses ISP processing when sensor `isp_info` is present and defaults that
  path to RGB565/16 bpp. It configures CSI, enables/starts the controller,
  starts ISP, then enables sensor streaming; its stop path stops sensor, ISP,
  then the controller. It requests LDO channel ID 3 at 2500 mV and sets a
  64-byte DMA alignment. The pinned LDO LL defines channel IDs as 1-based, so
  ID 3 maps to VO3. These are software settings, not measured voltage or a
  qualified native buffer contract. This is a reference sequence, not a proven
  native start/stop contract. The framework also depends on VFS, V4L2, and
  other Espressif components, so it is not the integration boundary.
- The SC202CS/SC2356 software profile in
  [`sc202cs.c`](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/sc202cs.c)
  describes RAW8 1280x720, 24 MHz XCLK, one lane, 576 MHz MIPI clock, and BGGR
  Bayer metadata. These are source settings, not measured Tab5 signals or
  verified sensor behavior.

See also the existing [MIPI gate](native-mipi-gate.md),
[MIPI state](native-mipi-state.md), [VDMA stop](native-vdma-stop.md),
[VDMA transfer](native-vdma-transfer.md), [PSRAM DMA](native-psram-dma.md),
[MCLK](native-camera-mclk.md), and [RAW8 mode](native-camera-raw8-mode.md)
audits. They establish narrower contracts; none implements a camera stream.

## Preserved desktop capture reference

The functioning desktop source is preserved at repository commit
[`bf044d37e43c3b8db2011d6cbf81c9df2d2e1649`](https://github.com/souzamonteiro/maia-rtos/tree/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649);
it is a software reference, not hardware proof for the native path.
[`HalEsp32::init`](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/main/hal/hal_esp32.cpp)
calls the BSP's `bsp_cam_osc_init()` before I2C initialization, but it is not
the desktop entry path in the tested recovery ELF. The preserved desktop
dequeued 30 and 120 frames, with GPIO36 verified undriven before, during and
after the instrumented capture. See
[reference capture evidence](../hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10).

The desktop's
[`host_camera_init`](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/main/app_main.cpp)
initializes `esp_video` with the BSP I2C handle and `reset_pin = -1`,
`pwdn_pin = -1`; it reads the negotiated V4L2 format, requests RGB565 if
needed, requests two MMAP buffers, queues both, and issues `VIDIOC_STREAMON`.
The same commit's `sdkconfig` selects SC202CS MIPI RAW8 1280x720 at 30 fps and
enables the ISP/MIPI-CSI video device. The pinned `esp_video` 0.7.0 CSI backend
uses RGB565 output and 64-byte DMA alignment; its start order is CSI controller
enable/start, ISP start, then sensor stream-on. Stop order is sensor stream-off,
ISP stop, then controller stop/disable/delete.

The snapshot path dequeues one MMAP frame, derives its pixel byte count from
the negotiated dimensions and RGB565, writes/encodes it, then requeues the
buffer. Preview dequeues frames, rotates them through PPA into the LCD
framebuffer, and requeues them. These details guide the eventual MaiaRTOS
behavior, but V4L2, `esp_video`, PPA, their buffer allocator and lifecycle are
not to be linked or adapted as runtime dependencies. The source does not prove
the actual MCLK waveform, native DMA-to-PSRAM/cache ownership, or native
DSI/CSI coexistence.

## Minimum proposed vertical slice

The first observable camera delivery should be **one 1280x720 RGB565 frame in
a caller-owned buffer**, with no video loop, UI integration, SD write, PPA, or
JPEG encoder. The nominal pixel payload is 1,843,200 bytes
(`1280 * 720 * 2`); stride, padding, alignment, and actual received length must
be established by the native driver contract rather than inferred from that
calculation. RGB565 is the Espressif software reference's default ISP output,
not a validated MaiaRTOS output.

Keep the layers narrow:

1. The SC2356 driver owns sensor identity, mode metadata, and SCCB operations;
   it does not own board pins or SoC MMIO.
2. The Tab5 BSP owns the expander state and the MCLK policy. On the tested
   unit, keep GPIO36 undriven and qualify the native mode in standby with P6
   stable before streaming; the cold-start reset contract remains open.
3. ESP32-P4 SoC code owns CSI host/PHY, CSI bridge, ISP, DW-GDMA, cache
   handoff, and interrupt registration. A future API must return explicit
   failure stage/progress and define task-versus-ISR behavior. Do not expose a
   speculative public capture API before those contracts exist.
4. A higher-level camera service may later request one frame and receive the
   completed buffer. It must not depend on V4L2, `esp_video`, FreeRTOS, or
   Arduino.

## Proposed one-shot runtime contract

**DESIGN ONLY; no public API or implementation is added.** A future
`capture_once(buffer, capacity, timeout_ticks, report)` operation is
synchronous and task-context-only. It runs in one dedicated camera-owner task;
only one capture or sensor-mode operation may be active. A concurrent caller,
MCLK/mode command, or conflicting resource lease returns `BUSY` before MMIO.
Calls from ISR, before scheduler startup, or while the camera is
`QUARANTINED` are rejected.

The proposed arguments and result follow existing MaiaRTOS conventions in
[`kernel.h`](../../include/maia/kernel.h): blocking APIs take scheduler
`timeout_ticks`, zero is nonblocking, and task notifications are separate from
data storage. For capture, a zero timeout returns `BUSY` without touching the
camera MMIO; `MAIA_TASK_WAIT_FOREVER` is rejected. A finite, nonzero deadline
covers resource acquisition and observing the frame. On expiry, the driver
enters a separately bounded stop/drain phase; the API may take longer than
`timeout_ticks` by that explicitly documented cleanup budget. The stop/drain
budget and protocol are not established yet. These are scheduler deadlines,
not measured durations or hard-real-time bounds.

The caller supplies a buffer and capacity; the driver performs no implicit
allocation or fallback. The buffer must remain allocated, mapped, and
exclusive to the camera from DMA handoff through verified quiescence. The caller
must not read or modify it during that interval. On `OK`, the driver has
verified the complete frame layout/length, completion, cache handoff, and
hardware quiescence; ownership returns to the caller and the buffer is valid.
On a preflight error, the buffer is untouched. After DMA may have started, an
error invalidates its contents; if quiescence is not proven, the caller must
keep the buffer alive and must not reuse it.
DMA-capable region, alignment, layout/stride, and cache policy remain
unresolved under UQ-007; CPU accessibility or PSRAM placement alone must not be
treated as proof of DMA suitability. Reject an unverified buffer before MMIO.

### Ownership and interrupt rules

Acquire all software leases before the first peripheral write: sensor
operation, shared VO3, CSI/ISP state, one DW-GDMA channel, interrupt source,
and the caller's DMA-capable buffer. If any lease or compatibility check fails,
return `BUSY` with no camera MMIO. Keep the existing display's DSI, framebuffer,
VO3 supply, and DMA ownership intact. Camera code never toggles/releases VO3
independently and never calls the boot-exclusive all-channel VDMA stop/park/gate
probes. Because no runtime allocator/lease manager currently covers these
resources, this acquisition behavior is a requirement, not existing
functionality.

The camera owner task reserves its task notification for this operation. The
ISR does only bounded status capture/acknowledgement and publishes a completion
record with release ordering before notifying the owner; the owner consumes the
record with acquire ordering (or an equivalent documented barrier). A task
notification is not a DMA/cache barrier. After every wake, the owner rechecks
the latched camera state so coalesced, spurious, or late notifications cannot
masquerade as frame completion. The ISR does not block, allocate, perform SCCB,
log, or touch application pixels. The ISR and owner must be on the same core
unless a cross-core ISR notification path is separately qualified. The kernel
documents task-to-task notifications as tested but leaves cross-core ISR
contention unqualified. DMA cache synchronization and all lifecycle decisions
remain in task context. No interrupt source number or channel assignment is
chosen by this design.

### State and terminal outcomes

| State | Meaning / allowed transition |
|---|---|
| `IDLE` | No capture owns hardware or buffer. Validate request and acquire leases. |
| `RESERVED` | All leases acquired; no camera register write yet. Preflight failure releases leases and returns to `IDLE`. |
| `PREPARING` | Sensor/controller setup has started. Any failure goes through cleanup; do not assume writes were rolled back. |
| `ARMED` | Descriptor/buffer ownership and completion path are installed; sensor is not yet reported streaming. |
| `CAPTURING` | Sensor/CSI/ISP/DMA may be active; only the camera owns the buffer. |
| `FRAME_OBSERVED` | A frame completion indication was received. This is not success until transfer length, cache ownership, and hardware stop are verified. |
| `QUIESCING` | Stop/drain is in progress. Keep every relevant lease and the buffer until quiescence is proven. |
| `COMPLETE` | Full frame is valid and hardware is quiescent. Return ownership, release leases, then transition to `IDLE`. |
| `QUARANTINED` | A post-write failure left activity/ownership uncertain. Retain the affected leases and buffer; reject new operations without MMIO until a separately verified recovery or reset. |

`OK` is returned only from `COMPLETE`. A failure before the first peripheral
write returns to `IDLE` with no hardware side effect. A failure after writes
may return to `IDLE` only after a checked cleanup proves the affected blocks
quiescent; the frame remains invalid. If that proof fails or times out, report
the last confirmed state and transition to `QUARANTINED`. Do not retry, clear
global DMA state, gate clocks, reset shared blocks, free/reuse the buffer, or
pretend cleanup succeeded.

The report is mandatory: a null report returns `INVALID`; otherwise initialize
it before request validation or side effects. It records the result, last
confirmed phase, underlying I2C/controller error, byte count only when the
hardware count is trustworthy, whether the buffer may have changed, whether it
is valid, whether hardware is proven quiescent, and which leases remain held.
Required result categories are `INVALID`, `BUSY`, `NO_BUFFER`,
`BUS_ERROR`, `IO_ERROR`, `VERIFY`, `TIMEOUT`, and `QUARANTINED`; exact enum
names/ABI wait until implementation. `NO_BUFFER` covers insufficient capacity
or unverified DMA region/alignment; `VERIFY` covers an unexpected sensor or
format identity, short/incorrect transfer, or bad completion status. Resource
acquisition expiry returns `TIMEOUT`; a zero-time request that cannot acquire
immediately returns `BUSY`. A timeout after arming is not a clean timeout
unless stop/drain also succeeds.

The exact register sequence, stop protocol, DMA destination/cache operations,
and ISR route remain unimplemented and must be established against the TRM and
target evidence. `soc_mipi_park`/`soc_mipi_gate` and
`maia_esp32p4_vdma_stop_all` remain boot-state diagnostics, not this lifecycle.

## Resource and proof gates

- **Board clock/reset — UQ-027:** the reference capture establishes that
  GPIO36 is not needed on the tested unit, and the isolated MaiaRTOS warm
  standby probe passed with PI4IO P6 configuration/output-latch readbacks
  matching expected BSP values. It did not measure CAM_RST pin voltage.
  Physical stuffing, MCLK waveform, electrical margins and cold-start behavior
  remain open; do not infer timing margins or stream from this result.
- **DMA memory/cache — UQ-007:** a boot-exclusive M2M probe now verifies a
  full-frame-sized destination write into PSRAM, alignment, cache handoff,
  guards, CPU readback and diagnostic-pattern restoration; see the
  [destination-write audit](native-psram-dma-write.md). This narrows the memory
  uncertainty but does not prove camera CSI/ISP DMA, camera buffer layout/
  stride, runtime cache ownership or display coexistence. Do not reuse the
  display framebuffer without an explicit ownership/lifetime contract.
- **Shared power/MIPI/ISP/DMA — UQ-014/UQ-016:** the camera reference requests
  LDO channel ID 3 at 2500 mV; the pinned LL maps this 1-based ID to VO3, the shared
  `VDD_MIPI_DPHY` resource used by the native DSI path. Camera code must not
  independently acquire/release or cycle it while the display owns it; the
  existing VO3 probe is not a reusable runtime lease. Native product display
  code uses DW-GDMA channel 0, and the current
  `maia_esp32p4_vdma_stop_all` primitive is boot-exclusive and reserves all
  four channels until reset. The pinned SDK's DSI0/CSI1/ISP2 values are
  handshake assignments, not evidence that a particular channel is free.
  Runtime per-channel ownership, IRQ routing, coexistence with display refresh,
  and active CSI/ISP stop/drain are not implemented.
- **Failure and timing:** do not call the SDK's unbounded abort loop or claim a
  hard-real-time bound. A native capture must define finite wait limits,
  partial-transfer handling, sticky/cleanup behavior, and when a buffer may be
  read or reused. ISR work must be bounded and non-blocking.

## Acceptance sequence for future implementation

1. Define native ownership for VO3, MIPI/ISP, one DW-GDMA channel, interrupt
   state, and the caller-owned frame memory; prove that camera setup/teardown
   leaves the active native display intact.
2. Prove a DMA destination/cache handoff with the selected frame region before
   enabling sensor streaming. Host tests should cover register order, bounds,
   alignment, short/failed transfers, timeouts, ownership, and no MMIO after
   gated/reset domains.
3. On the Tab5, capture exactly one frame and validate the reported byte count,
   completion/stop state, buffer stability, and pixel content. Record a genuine
   serial capture and restore the preserved firmware. A host test or successful
   build alone does not establish a working camera.
4. Only after that vertical slice passes, consider continuous video, display
   presentation, JPEG, or PPA as separate increments.

## Result of this design unit

No source code, firmware, sensor, MCLK, CSI, ISP, or DMA state was changed or
tested in this unit. The output is a design boundary only; camera capture
remains **NOT IMPLEMENTED** and **NOT HARDWARE-TESTED**.

## Host-only capture session model — 2026-12-09

**HOST-TESTED; NOT A CAMERA DRIVER; NO HARDWARE TEST.** The private
[`capture_session.h`](../../drivers/camera/capture_session.h) /
[`capture_session.c`](../../drivers/camera/capture_session.c) module encodes
only the lifecycle transitions and result/buffer/lease flags from this
contract. It is compiled by the host fixture, not integrated into a firmware
target. Callers still supply resource-availability and preflight claims; the
model does not acquire real leases, track time, synchronize ISR events, access
MMIO, or perform DMA/cache operations.

The fixture
[`camera_capture_session_test.c`](../../tests/host/camera_capture_session_test.c)
covers invalid/busy/unqualified-buffer preflight, successful frame/cache
handoff, short and failed completion, timeout followed by a late completion,
safe drain before DMA, and sticky quarantine with retained logical ownership.
It uses a synthetic 64-byte frame length, not the nominal camera payload or a
validated stride.
Passing these cases validates this pure state model only; it does not resolve
UQ-007/UQ-014/UQ-016/UQ-027 or enable future camera hardware work.

## Host-only DMA completion and stop acknowledgement — 2026-12-12

**HOST-TESTED; NO CAMERA DRIVER; NO HARDWARE TEST.** The private session now
tracks DMA completion observation, a disable request, and the channel-disabled
acknowledgement as separate facts. A completed frame does not imply
`CH_DISABLED`; finalization releases logical leases only when the caller
reports that acknowledgement after entering the quiescing phase. Without it,
the session is quarantined and retains its leases. Timeout and failure paths
also record that disable was requested before finalization.

The focused regression verifies both the successful distinct milestones and
the negative case where DMA completed but `CH_DISABLED` was not observed. Run
on the macOS ARM64 host with CMake 4.4.4:

```text
cmake --build build --target camera_capture_session_test
ctest --test-dir build -R '^camera_capture_session_test$' --output-on-failure
```

Result: build **PASS**; CTest **1/1 PASS**. This model has no event
synchronization, bounded wait, MMIO, reset ordering, DMA/cache operation, or
hardware source for either observation. Reset composition remains unresolved;
camera hardware validation is **NOT RUN**.

## Host-only shared-resource lease model — 2026-12-09

**HOST-TESTED; NOT A RUNTIME RESOURCE MANAGER; NO HARDWARE TEST.** The private
[`resource_lease.h`](../../drivers/camera/resource_lease.h) /
[`resource_lease.c`](../../drivers/camera/resource_lease.c) model makes a
multi-resource claim all-or-none and exclusive. Its logical slots are VO3 use,
the MIPI fabric, ISP, the whole GDMA pool, an abstract IRQ route, and an
abstract framebuffer/buffer lease. The GDMA slot deliberately represents no
channel number, and the IRQ slot represents no source or core route. The
framebuffer slot is not an allocator or a PSRAM address. The VO3 slot does not
configure, release, or cycle power.

The table must be zero-initialized and every call serialized by its caller.
Acquisition checks every requested slot before changing state; any conflict
returns `BUSY` without partial ownership. A monotonically increasing generation
and lifetime are attached to the exact resource mask; release validates the
complete token before clearing any slot, so stale or narrowed tokens cannot
release a newer or partial claim. Operation-scoped leases use ordinary release.
Persistent leases reject ordinary release and require a separate release call
with an explicit `teardown_verified` assertion. That assertion is caller input,
not hardware verification. A quarantined token keeps every slot owned; release
and overlapping acquisition are rejected, with no reset/recovery operation in
this model. Generation exhaustion fails closed. This helper supplies no
locking, cross-core safety, compatibility matrix, MMIO, channel/IRQ allocation,
or real DSI/CSI ownership and is registered only in the host-test CMake target.

The fixture uses a synthetic display owner with a persistent VO3/MIPI/GDMA-pool
claim and separate operation-scoped framebuffer and IRQ claims. A camera
request for all six logical resources is rejected without partial ownership.
Simulated clean LCD refresh stop releases only the operation-scoped claims; the
camera remains `BUSY` on persistent resources. Ordinary release returns
`TEARDOWN_REQUIRED`, an unverified teardown assertion returns
`TEARDOWN_UNVERIFIED`, and only the explicitly marked verified-teardown branch
releases the synthetic persistent claim. The camera can then acquire the
logical set. The fixture also checks stale and modified tokens, reentrant
conflict, invalid masks, generation exhaustion, and sticky quarantine. These
are policy-model tests, not evidence that the actual DSI path acquires such a
lease, that teardown occurred, or that camera and display can coexist.

The focused lease and camera tests are recorded in
[`EVIDENCE.md`](../hardware/EVIDENCE.md#host-only-camera-resource-lease-model-2026-12-09).
UQ-014/UQ-016 remain open: runtime owners, compatibility, bounded live teardown,
and DSI non-interference are not implemented or hardware-qualified.

## Native DSI runtime owner and serialization trace (2026-12-09)

**SOURCE AUDIT ONLY; no implementation, build, firmware, or hardware test.**
This trace follows the active checkout and identifies where a future shared
lease must include the existing DSI owner. It does not establish a safe
DSI-to-CSI handoff or any camera channel/IRQ assignment.

### Persistent display ownership starts before the LCD service

The default `MAIA_USE_FLASH_PRODUCT_LINKER=ON` build includes
[`soc_display_product.c`](../../soc/espressif/esp32p4/soc_display_product.c)
and the shared
[`soc_display_native.c`](../../soc/espressif/esp32p4/soc_display_native.c).
`maia_display_init()` calls `maia_esp32p4_display_st7121_prepare()` before
`native_lcd_start()` creates the LCD owner task and calls
`maia_lcd_output_init()`. The non-flash product branch also calls the same
ST7121 preparation routine from `soc_display.c`.

The preparation routine first runs `display_native_prepare_mipi()` (MIPI reset,
park and clock-gate setup), then `display_native_dsi_setup()`. The latter's
first resource reservation is
`maia_esp32p4_ldo3_acquire2500()`, followed by DSI configuration, PHY, panel,
DPI clock and bridge setup. The LDO3 contract explicitly reserves fixed VO3
until reset and has no release, retune or reference-count API. The DSI access,
reference, PHY and command setup contracts are boot-exclusive reservations until
reset and expose no full close/release operation. The boot-only MIPI park/gate
operations are not runtime teardown APIs.

Consequently, `maia_lcd_output_init()` is too late to be the first DSI resource
claim point: DSI/VO3/MIPI effects have already occurred. A shared coordinator
must acquire the display's persistent claim before the first MIPI effect in
`maia_esp32p4_display_st7121_prepare()`, and retain it until an actual,
verified full teardown exists. Current code has no such teardown.

### Runtime service ownership is narrower

`maia_lcd_output_init(owner)` stores one task ID; `maia_lcd_output_run()` accepts
only that owner. Stop is requested asynchronously and the owner performs frame
cleanup. A clean `maia_lcd_async_stop()` verifies DMA quiescence, releases the
framebuffer/PSRAM DMA lease and the DW-GDMA IRQ route, then marks the stream
stopped. It does **not** release VO3, park/gate/close the active DSI path, or
return the staged DSI DMA configuration to an unclaimed state.

Specifically, `dma_stage_body()` marks `dpi_dma_state=OWNED`, while a clean
stream stop leaves that state intact; a warm `maia_lcd_async_prepare()` reuses
the owned configuration. The synthetic display-lease test's explicit release
therefore models a hypothetical verified shutdown, not the current LCD stop.
After `maia_lcd_output_request_stop()` completes, camera code must still treat
the DSI/VO3/MIPI and staged DMA configuration as display-owned.

The DSI context guard checks hart 0 and interrupts disabled; it does not check
the LCD owner task or provide cross-core exclusion. The LCD service serializes
its own operations through its owner task, but this is not a shared DSI/CSI
resource manager or an SMP lock. Existing LCD stream evidence is single-core;
cross-core camera/display coordination remains unqualified.

### Integration contract and remaining unknowns

- DSI-side persistent claims must be acquired before MIPI/VO3/DSI setup and
  remain held across ordinary LCD stream stop/restart. Camera claims must
  conflict with them unless a separately verified compatibility/teardown path
  is introduced.
- Framebuffer and IRQ route are operation-scoped leases and may be released
  after their existing checked cleanup. This does not make the staged DSI GDMA
  configuration, VO3, or MIPI available.
- The current DSI path does not claim an active ISP lease. Shared ISP
  ownership/compatibility still requires its own evidence; do not infer it from
  DSI or CSI handshake values.
- The private camera lease model is host-only and is not connected to either
  the DSI bring-up path or the LCD service. No runtime owner registry or safe
  live DSI-to-CSI handoff exists.

UQ-014/UQ-016 remain open. No source, MMIO sequence, DSI behavior, camera
hardware state, GDMA channel, or IRQ source was changed or selected in this
audit.

## Proposed SoC shared-resource ownership boundary — 2026-12-10

**DESIGN with display-side coordinator integration; no camera caller or
hardware test.** The owner coordinator belongs to the ESP32-P4 SoC layer and is
shared by native display and camera paths. It is a logical reservation, not the
physical VO3 regulator operation and not proof that any peripheral is quiescent.

### Acquisition point and resource set

`maia_esp32p4_display_st7121_prepare()` currently validates the boot context,
then calls `display_native_prepare_mipi()` before entering
`display_native_dsi_setup()`. The MIPI preparation already writes controller
registers; the physical `maia_esp32p4_ldo3_acquire2500()` call happens later in
DSI setup because its contract requires the MIPI clocks to be gated before an
off-rail programming attempt. Preserve that electrical ordering.

The display path now acquires one persistent software reservation after
argument/context validation and before calling `display_native_prepare_mipi()`,
which contains the first MIPI register writes. It covers the shared VO3
consumer reservation, MIPI/DSI fabric, and the DSI GDMA configuration resource.
It does not claim that the DSI path actively owns ISP or select a GDMA
channel/IRQ route where the current evidence does not establish that. The
existing later LDO3 acquisition remains the physical rail operation under its
own guards.

The camera path must request its complete conflicting resource set from this
same SoC coordinator before sensor, MIPI, ISP, DMA, or IRQ side effects. While
the persistent display reservation is held, camera acquisition returns
`BUSY` atomically and causes no camera MMIO. The current driver lease model is
not this coordinator and is not connected to display.

### Lifetime, failure, and serialization

- The display reservation survives LCD refresh stop and restart. Releasing the
  framebuffer/PSRAM DMA lease or IRQ route does not release VO3, MIPI/DSI, or
  staged DSI GDMA ownership.
- Once a MIPI/DSI setup write has been attempted, any uncertain failure keeps
  the persistent reservation held (or marks it quarantined); no generic
  caller-supplied boolean may release it. The initial coordinator exposes no
  persistent-release operation. A verified full teardown and VO3 consumer
  ownership contract must exist before a release API is designed.
- An acquisition conflict is checked before MMIO. The owner-table transition
  is atomic and serialized; callers never infer ownership from hart number,
  interrupts-off state, handshake ID, channel number, or a successful
  readback.
- The ownership API is task/boot-context-only, never ISR-callable. Boot-time
  core0/interrupts-off execution is a single-writer pre-scheduler condition.
  The coordinator serializes each short owner-state transition with the
  existing global recursive `maia_arch_irq_save/restore` lock; it does not hold
  that lock across peripheral setup or teardown. No release operation exists.

### SoC owner state transitions

The private
[`mipi_owner_state_internal.h`](../../soc/espressif/esp32p4/mipi_owner_state_internal.h)
and [`mipi_owner_state.c`](../../soc/espressif/esp32p4/mipi_owner_state.c)
implement only the serialized transitions `UNCLAIMED -> RESERVED ->
EFFECT_STARTED`, with a post-effect failure transition to `QUARANTINED`. A
single exclusive owner slot abstracts the shared persistent conflict domain;
the transition helper has no release API, MMIO, channel/IRQ assignment, or
physical VO3 operation.

The host regression proves that an effect cannot begin without a claim;
display reentry and camera conflicts are rejected without changing the owner
or simulated write count; releasing the driver's operation-scoped framebuffer
and IRQ leases leaves the SoC display reservation intact; and a post-effect
failure quarantines ownership and blocks the other owner. All calls are
externally serialized by contract. The state helper is now shared with the
runtime coordinator; this model test alone does not exercise SMP locking.

### Runtime SoC owner coordinator — 2026-12-10

The private
[`mipi_owner_runtime.c`](../../soc/espressif/esp32p4/mipi_owner_runtime.c)
wraps those state transitions with the existing global recursive kernel lock
via `maia_arch_irq_save/restore`; its critical sections cover only the owner
state, never peripheral setup. The product's shared
[`maia_esp32p4_display_st7121_prepare`](../../soc/espressif/esp32p4/soc_display_native.c#L479)
reserves `DISPLAY` and crosses the conservative effect boundary before entering
the existing MIPI preparation. Any later preparation/setup failure is
quarantined. This now makes the existing display's persistent claim real and
prevents a future camera claimant from acquiring the shared conflict domain.
There is deliberately no release operation.

Host tests cover state transitions, conflicts, sticky quarantine, and that
runtime calls pair each state update with the architecture lock API. The P4
image structural build passes. No camera caller is wired to the coordinator,
no CSI/ISP/DMA sequence is implemented, and no channel, IRQ source or sharing
policy is assigned. As the conservative effect boundary precedes existing
preparation, a failure there retains ownership even if no write occurred.
This coordinator is not proof of physical quiescence, teardown, voltage, or
camera/display coexistence and does not authorize CSI activation.

Only a separately designed and verified teardown may later add persistent
release. It must account for active DMA completion, ISP/CSI/DSI/PHY/bridge
quiescence, staged DSI GDMA state, and all VO3 consumers without reusing the
boot-only park/gate/stop probes as runtime cleanup. The exact sequence remains
blocked by UQ-014/UQ-015/UQ-016. This design does not resolve those questions or
authorize CSI activation.

### Per-resource ownership and display settle — 2026-12-10

**HOST-TESTED model; display boot path HARDWARE-SMOKE-TESTED; no camera
caller, CSI/ISP activation or capture.** The single exclusive owner slot made
display/camera coexistence impossible: after boot the display held the whole
domain with no release, yet the preserved desktop dequeued frames while its
DSI display was active. The coordinator now tracks resources per owner:

| Resource | Meaning | Sharing |
|---|---|---|
| `VO3_2500` | VO3 consumer reservation at the fixed 2500 mV setting | shared |
| `CLKRST` | `HP_SYS_CLKRST` MIPI system/PHY clock and `+0xC0` reset registers (read-modify-write), ISP clock | exclusive |
| `DSI` | DSI host, bridge, PHY | exclusive |
| `CSI` | CSI host, bridge, PHY | exclusive |
| `ISP` | ISP block | exclusive |
| `GDMA_CH0` | DW-GDMA channel 0 used by native DSI refresh | exclusive |

VO3 sharing follows the pinned ESP-IDF
[`esp_ldo_regulator.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/ldo/esp_ldo_regulator.c)
`esp_ldo_acquire_channel()`: a second non-adjustable consumer requesting the
same voltage only increments `ref_cnt`; a different voltage or an adjustable
consumer is rejected; the regulator is disabled only when `ref_cnt` reaches 0.
The M5Stack Tab5 BSP (`BSP_MIPI_DSI_PHY_PWR_LDO_CHAN 3`, 2500 mV, comment
"LDO_VO3 is connected to VDD_MIPI_DPHY") and the pinned `esp_video`
`esp_video_csi_device.c` (`CSI_LDO_UNIT_ID 3`, `CSI_LDO_CFG_VOL_MV 2500`, no
adjustable flag) both request that same non-adjustable setting. This is
software-reference evidence; rail voltage and load remain unmeasured (UQ-014).

Display boot preparation (`display_native_prepare_csi`/`prepare_mipi`) parks
CSI, touches the ISP clock/reset guards and rewrites shared MIPI clock/reset
registers, so `DISPLAY` reserves all six resources. After
`display_native_dsi_setup()` succeeds, the new `settle` transition keeps only
`VO3_2500 | DSI | GDMA_CH0`. Code trace for that reduction: every
`maia_esp32p4_dsi_*` access and every write to `HP_MIPI_SYS_CLK`,
`HP_MIPI_PHY_CLK` or `HP_SYS_CLKRST+0xC0` occurs only in the boot-only
(core0, interrupts-off) display preparation, PSRAM initialisation or boot
probes; runtime readers (`soc_psram_window.c`, `soc_dw_dma_irq.c`) only test
the MIPI system clock bit 5. LEDC/I2S/SDMMC runtime writers use different
`HP_SYS_CLKRST` registers (`+0x20`, `+0xC4`, `+0x50..0x5C`, `+0x98`, `+0xA4`).

**Correction (2026-12-10, later unit):** the "runtime readers only test bit 5"
statement above was incomplete. The running LCD stream also compared, on every
frame, whole `HP_SYS_CLKRST` words `+0x14/+0x18/+0x3C/+0xA8/+0xC0/+0xCC`, the
DSI reference/LP words and VO3 against the boot snapshot
(`transfer_bus_guard()` via `frame_roots()`), and treated the whole DW-GDMA
controller as its own. Any CSI/ISP clock/reset write would have failed the
stream. Fixed in the next section.

Camera claims `VO3_2500 | CLKRST | CSI | ISP | GDMA_CH1`, where `GDMA_CH1` is
native zero-based channel 1 (DW-GDMA CH2), a native allocation policy rather
than a fixed CSI hardware route. The camera can reserve it only through the
scheduled read-only preflight documented below. A reservation may be cancelled
only before its first effect; there is still no post-effect release, no camera
IRQ callback is attached, and the camera has no settle point.

Remaining caller preconditions for a future camera path (not implemented):
use the preflight only from a scheduled core0 task with interrupts enabled;
call `begin_effect()` immediately before the first hardware write; attach the
per-channel callback only after the shared source is owned; never acquire,
reprogram or cycle VO3 independently. Live CSI/ISP teardown and release remain
blocked by UQ-015/UQ-016.

Validation: owner model/runtime tests pass (including ASan/UBSan on the model);
full host CTest 138/138 after fixing the stale `product_touch_test` camera-bind
stub. The P4 product image built and booted on the Tab5 through DSI setup and
settle to the LCD, touch and module-graphics services with no fatal during 20 s;
the original app was restored and verified. See
[evidence](../hardware/EVIDENCE.md#native-mipi-per-resource-ownership-and-display-settle--2026-12-10).

## Channel-local LCD stream and shared DW-GDMA IRQ — 2026-12-10

**HOST-TESTED contract; HARDWARE smoke of the product LCD path only. No camera
write, DMA or IRQ was exercised.** Prerequisite for any CSI/ISP/DW-GDMA camera
effect while the display runs.

Field guard (`soc_dsi_access.c`, `dsi_access_internal.h`). While the stream
runs, `transfer_bus_guard()` compares the five CLKRST words with the CSI/ISP
fields masked out; every other bit, `+0x14`, reference/LP words and VO3 stay
exact. Boot paths are unchanged (exact compare). Masks from pinned ESP-IDF
`f5c3654` `hp_sys_clkrst_reg.h`:

| Word | Masked camera fields | Mask |
|---|---|---|
| `+0x18` SOC_CLK_CTRL1 | CSI_BRG/CSI_HOST sys clk [11:10] | `0x00000C00` |
| `+0x3C` PERI_CLK_CTRL03 | CSI DPHY clk src [3:2], cfg clk en [4] | `0x0000001C` |
| `+0xA8` PERI_CLK_CTRL25 | ISP clk src [24:23], en [25] | `0x03800000` |
| `+0xC0` HP_RST_EN0 | CSI_HOST/CSI_BRG/ISP reset [29:27] | `0x38000000` |
| `+0xCC` FORCE_NORST0 | same blocks [14:12] | `0x00007000` |

Channel-local DMA (`dsi_dma_frame.h`, `dsi_lcd_async_impl.h`). The stream owns
Maia channel 0 (SDK CH1) only. `DMAC_EN|INT_EN` (`CFG0=3`) stays set across
frames and pauses, as in the SDK's once-per-group `dw_gdma_hal_init`. Frame
roots tolerate other channels' enable/suspend/abort bits and FIFOs, but never
channel 0's suspend/abort. The ISR writes only channel-0 registers: it clears
`CH1_INTCLEAR`, rearms with `CHEN0=0x101`, or on a bad frame masks only its own
`INTSIGNAL_ENABLE` and enters ERROR. `cancel` restores the signal only after
the controller is off and channel-0 status cleared (else `VERIFY`, start
refused). Cleanup drains channel 0 first and writes `CFG0=0` only when no
other channel is enabled/suspended/aborting; otherwise `stop` returns `BUSY`
and the stream remains paused. Init/prepare and release still require the
whole controller idle.

Shared IRQ (`soc_dw_dma_irq.c`). DW-GDMA source 24 is shared by all channels
(SDK: `ESP_INTR_FLAG_SHARED`, `esp_intr_alloc_intrstatus` on `DMAC_INTSTATUS0`
with mask `1<<chan`, `dw_gdma.c` 636–650). Dispatch now reads `INTSTATUS0`
(`+0x30`): CHn bits call the claimant (channel 0) or an `attach()`ed owner
(channels 1..3); an unowned channel's `INTSIGNAL_ENABLE` (`+0x190+n*0x100`) is
cleared and counted; common bit 16 masks `COMMONREG_INTSIGNAL_ENABLE` and is
counted. `detach` refuses while that channel is enabled, suspended, aborting,
pending in `INTSTATUS0`, or has any writable signal-enable field set; RO and
reserved readback bits are ignored. Masking signal-enable does not clear
`INTSTATUS0`. `release` refuses while any channel is attached.

Host tests: CSI/ISP field flips plus an active foreign channel (CHEN0/CHEN1/
FIFO) keep the stream running; a non-camera bit change in `+0xCC` still fails
`VERIFY`; channel-0 suspend fails; `stop` with a foreign channel returns
`BUSY` with `CFG0` still 3; bad frames mask only channel 0's signal; an
uncleareable status keeps it masked and refuses restart; IRQ demux, attach,
detach and unowned/common masking. The CH1 fake preserves RO bits and pending
status when signal-enable is masked, dispatches an attached callback for a
pending event, and rejects detach until pending is serviced. The fake's old
requirement that `+0x3C` bit 4 be zero was dropped: that bit is the CSI DPHY
cfg clock.

Tab5 attach/detach smoke: with LCD/touch ready, the diagnostic observed the
shared CLIC route `0x12`, attached CH1, masked its writable signal bits while
the channel and status were idle, detached, and restored the signal state.
Callback count remained zero. This did not produce or deliver a physical
pending event and did not start DMA, CSI or ISP.

Not established: physical delivery of a CH1 pending IRQ, INTSTATUS0 behaviour
with two channels active on hardware, camera channel selection and handshake,
frame-rate impact, and camera coexistence on hardware. See
[IRQ evidence](../hardware/EVIDENCE.md#channel-1-dw-gdma-irq-attachdetach--2026-12-11)
and [LCD/shared-IRQ evidence](../hardware/EVIDENCE.md#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10).

## Camera DMA channel reservation and parked-state preflight — 2026-12-11

**HOST-TESTED resource claim/preflight with an opt-in product diagnostic.** The
preflight-only diagnostic in this 2026-12-11 snapshot made no CSI/ISP writes,
DMA transfer or IRQ callback; the later bounded M2M/IRQ diagnostic is recorded
below. The owner now includes native
zero-based DW-GDMA channel 1 (hardware CH2) in the camera resource set, distinct
from the display's channel 0 (hardware CH1). This is an explicit native
allocation policy, not a claim that the CSI handshake ID selects a channel.
The pinned ESP-IDF `dw_gdma.c` `channel_register_to_group()` searches software
channel slots from index 0 and takes the first free slot; `esp_cam_ctlr_csi.c`
sets the peripheral role/handshake and calls the generic channel allocator,
not a channel-ID selector. With the native display's channel 0 occupied, the
native camera chooses channel 1, subject to runtime readback that it is idle.

`maia_esp32p4_mipi_owner_camera_reserve_parked()` is the only supported
runtime camera reservation path; generic `reserve(CAMERA)` is rejected. It
requires the scheduler started, core0, and local interrupts enabled, then
holds the architecture lock across a bounded read-only check. It requires the
CSI system/PHY clock fields off, CSI host/bridge and ISP reset requests
asserted, and `FORCE_NORST` fields clear. It does not read CSI/ISP peripheral
registers while their bus clocks are gated or their blocks are held in reset.
Before reading DW-GDMA channel registers, it confirms the documented CPU/SYS
DMA bus clocks are on. Channel 1's enable/suspend/abort, pending status and
FIFO state must be idle. For `DMAC_CH2_INTSIGNAL_ENABLE0_REG`, it masks to the
documented writable fields and accepts only the all-on reset default or the
all-off state used by the unowned-channel IRQ mask; mixed settings remain
`DMA_SIGNAL` conflicts. Shared CHEN/status words are checked only in channel-1
bits so an active display channel or another channel does not cause a false
conflict; the relevant values are read back for stability.

Any invalid parked state returns `VERIFY`; active/unclear channel state returns
`BUSY`; context violations return `CONTEXT`. A failed preflight cancels the
reservation before returning. It performs no MMIO writes and does not cross
the owner's first-effect boundary. It proves only the observed digital
clock/reset and channel-register state under native-owner serialization, not
external-producer quiescence, analog settling, a live CSI/ISP stop, IRQ
availability, or hardware camera coexistence.

Primary references: ESP-IDF
[`dw_gdma.c` @ f5c3654a](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c),
`channel_register_to_group()` / `dw_gdma_new_channel()` (first-free allocation);
[`esp_cam_ctlr_csi.c` @ f5c3654a](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c),
CSI role/handshake allocation around lines 183–211; [`dw_gdma_reg.h`
@ f5c3654a](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h)
and [`hp_sys_clkrst_reg.h`
@ f5c3654a](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h).
`dw_gdma_reg.h` section `DMAC_CH2_INTSIGNAL_ENABLE0_REG`, lines 3431–3618,
defines the register at `+0x290`, RW signal fields with reset default 1, and
the RO bit25 field with default 1. The writable mask is `0xF83F7FFB`; the
complement is excluded from signal-state classification. Reset prerequisites
are bounded by ESP32-P4 chip1.3 TRM pre-release v0.4, 38.7.2 p1974; see
[native park audit](native-mipi-park.md) and [native gate audit](native-mipi-gate.md).
No vendor implementation was imported.

The first opt-in diagnostic safely returned `BUSY` (`reason=0x00000400`) but
its raw signal value was interleaved with SDMMC output. The delayed diagnostic
then captured `ch1_signal=0xFFFFFFFF`, matching the pinned register defaults.
After the writable-bit classification update, the Tab5 preflight returned
`claim=0 cancel=0 core=0 reason=0x00000000`, followed by
`MAIA_CAMERA_OWNER_PREFLIGHT_PASS`. LCD/touch were ready; `effect=not-started`.
The 30-second guarded capture had `fatal=false`, `probe_pass=true`, and
`restore_verified=true`; the original app hash remained
`08cee753c0c7c1bd8c69ea4bcaebf41dea5e8c19d1136f7838a8e36ca96abc06`.
No MMIO write, DMA transfer, IRQ attach or camera capture occurred. This
qualifies the read-only claim/cancel only; it does not prove external-producer
quiescence, camera-channel availability under all owners, IRQ attachment or
camera/display coexistence. UQ-014/UQ-016 remain open.

Repository write-site trace at the time of the 2026-12-11 preflight: native LCD
setup writes DW-GDMA channel 0's signal-enable register; the shared IRQ
demultiplexer only writes zero to an unowned channel's signal-enable register
when that channel has a pending interrupt. No native P4 source write enabling
channel 1 had then been found. The opt-in fixture documented below enables CH2
only after strict preflight. The observed all-one value is documented as the
register default, but the stage
that left it in that state is not attributed. Attach/detach was qualified on
hardware without generating an IRQ in this 2026-12-11 test. The later bounded
physical CH2 event is documented below and is not represented by the host-only
synthetic pending event.

## Bounded physical CH2 DMA completion IRQ (runner artifact 20261212-06)

The requested safe pending event was generated by a diagnostic-only 256-byte
SRAM-to-SRAM transfer on DW-GDMA CH2 (native Maia channel 1), while the LCD's
DW-GDMA CH1 stream was active. The channel callback ran once on shared CLIC
route `0x12`; callback snapshots showed `INTSTATUS0=0x2` and channel status
`0x2`, the documented `DMA_TFR_DONE` bit. The fixture verified all 256 bytes.
This establishes a real physical transfer-completion interrupt for this
specific channel/configuration and a limited overlap with the LCD stream.

The probe requires exact reset snapshots (`CTL0=0x1200`, `CFG1=0x0004001B`),
uses a bounded SRAM fixture, and quarantines channel ownership until reset
after the transfer. The runner reports `probe_pass=true`, `fatal=false`, and
verified restoration of the original application/hash. The final captured
`INTSTATUS0=0` is after the callback masked its signal and does not contradict
the callback-time `0x2` snapshot.

This is not a camera frame, CSI handshake, or sensor/CSI/ISP test. No CSI/ISP
or sensor writes were made. It does not qualify external-producer quiescence,
continuous two-channel traffic, production interrupt ownership, cross-core
contention, frame-buffer/cache ownership, camera/display coexistence during
capture, or post-effect teardown. UQ-014/UQ-016 remain open. See the
[hardware evidence](../hardware/EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06)
and [open questions](../hardware/OPEN_QUESTIONS.md).

## Pinned CSI/ISP geometry and handshake reconciliation — 2026-12-12

**SOURCE AUDIT ONLY; no implementation or hardware test.** This review narrows
the next gate but does not choose register values or authorize CSI/ISP writes.

### Handshake IDs are not DW-GDMA channel indices

The ESP32-P4 chip revision 1.3 TRM pre-release v0.4 assigns CSI source
handshake ID 1 and ISP destination handshake ID 2 for the documented VDMA
paths ([§34.7.3, p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573)).
The pinned ESP-IDF LL enum likewise assigns DSI=0, CSI=1, ISP=2. Its CSI
controller requests a CSI hardware-handshake source and calls the generic
`dw_gdma_new_channel()` allocator; the pinned allocator searches software
channel slots for the first free slot. Thus CSI handshake ID 1 is not a
selection of Maia channel 1 / DW-GDMA CH2. The native CH2 choice remains an
allocation policy, and the physical CH2 event remains an SRAM M2M test, not a
CSI-handshake test.

Sources: [pinned `dw_gdma_ll.h`, enum and role mapping](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h#L79-L85),
[pinned `esp_cam_ctlr_csi.c`, CSI role and generic allocation](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L182-L205),
and [pinned `dw_gdma.c`, first-free channel-slot allocation](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c#L171-L197).

### TRM-derived CSI-Bridge and frame-size candidate

The same TRM says `CSI_BRIG_HADR_NUM` counts 64-bit data units across the
image width ([§34.7.2, p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573);
[register 34.133, p.1652](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1652)).
The pinned `mipi_csi_brg_ll.h` instead documents its setter argument as a pixel
count and stores it directly in `hadr_num`; `mipi_csi_hal.c` passes
`frame_height` to that setter, while
[`esp_cam_ctlr_csi.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L173-L179)
assigns `config->h_res` to `frame_height` and `config->v_res` to
`frame_width`. No 64-bit conversion appears on this path. This is an
unresolved source discrepancy, not a confirmed hardware defect or a value to
copy into MaiaRTOS.

The TRM also describes ISP-tail output in Image Interface 64 format to the
CSI Bridge and the bridge's VDMA path to system memory
([§34.5.3–.5, p.1569](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1569)).
In the pinned `esp_video` path, RAW8 input is 8 bpp and an ISP-equipped sensor
defaults to RGB565 output at 16 bpp; its buffer capacity is computed from the
output BPP and uses a 64-byte alignment. The pinned CSI controller computes
its GDMA `size` from `h_res * v_res * in_bpp / 64`, configures 64-bit source
and destination widths, checks buffer capacity against the output-derived
frame size, and reports that output-derived size as `received_size` after
completion. For 1280x720, the source expressions therefore yield a `size`
value of 115,200 and an output capacity of 1,843,200 bytes. The sources do not
reconcile the resulting transfer count, output layout/stride, or actual
received bytes; do not infer a complete RGB565 frame from the callback length.

Sources: [pinned bridge setter](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_brg_ll.h#L58-L67),
[pinned `mipi_csi_hal.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L67-L74),
[pinned CSI size and buffer handling](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L131-L156),
[pinned `esp_video` format and buffer setup](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c#L56-L64),
[ISP output selection and capacity](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c#L243-L271),
the [GDMA size formula](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L182-L205),
[64-bit transfer widths](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L310-L324),
and [completion size reporting](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L327-L361).

#### Transfer-size interpretation and candidate values

The same TRM defines `DMAC_CHn_BLOCK_TS` as a count of source-width transfer
items, with the programmed value representing the item count minus one
([§5.8, p.353](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=353)).
The pinned LL takes `sz` as a number of transfer items and writes `sz - 1`;
the CSI setup uses 64-bit source and destination widths
([`dw_gdma_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h#L373-L380),
[`dw_gdma.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c#L490-L493)).
The pinned color HAL maps RAW8 to 8 bpp and RGB565 to 16 bpp
([`color_hal.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/color_hal.c#L11-L31)).

For a tightly packed 1280x720 RGB565 output, the TRM-derived design candidate
is 320 64-bit units per image row (`1280 * 16 / 64`), a nominal packed row
size of 2,560 bytes, and 230,400 64-bit transfer items for the frame
(`320 * 720`). The corresponding `BLOCK_TS` field value is 230,399 and the
frame capacity is 1,843,200 bytes. This is a source-derived candidate, not an
approved or hardware-validated register configuration; actual layout, stride,
and completion behavior remain unverified.

By comparison, the pinned RAW8-to-RGB565 reference computes `size=115,200`
items (`1280 * 720 * 8 / 64`), corresponding to 921,600 bytes at 64 bits per
item and a `BLOCK_TS` field value of 115,199. Its output-derived buffer
capacity and callback length remain 1,843,200 bytes. The pinned code and the
TRM therefore describe different transfer geometry. This is not proof of a
software or hardware defect, nor proof that the callback's full reported
length was written.

Before any CSI/ISP effect, audit the full source-grounded start and stop/drain
sequence, then validate the candidate against the actual transfer, output
layout/stride and cache ownership. Preserve the no-effect preflight and
post-effect quarantine until a bounded live stop/drain contract exists. This
review made no firmware changes, register writes, sensor writes, DMA transfers
or captures.

### Pinned CSI/ISP lifecycle audit 2026-12-12

**DESIGN / source audit only.** No CSI/ISP or sensor writes, DMA transfer,
capture, build, or hardware test was performed.

#### TRM sequence and reset wording

The ESP32-P4 rev.1.3 pre-release v0.4 TRM register description says
`RST_EN_CSI_BRG=1` resets CSI Bridge and ISP, while `0` releases them
([register description, p.700](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=700)).
The ISP procedure says to pulse that field `1` then `0` to reset the ISP and
CSI Bridge ([§34.7.1, p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573)).
However, the MIPI start procedure says to set the same field to `1` “to release
the CSI_Bridge module ... and reset the ISP”
([§38.7.1.1, p.1974](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1974)).
That “release” wording conflicts with the field description and does not state
when the bridge reset is released. The pinned SDK helper pulses `1` then `0`,
but that software is not authority to silently resolve the TRM conflict.
**Do not choose a runtime reset value/order until this wording is resolved.**

The TRM stop procedure requires disabling the related VDMA channels, waiting
until VDMA is disabled, then resetting the ISP and CSI host
([§38.7.2, p.1974](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1974)).
Channel disable is asynchronous: VDMA finishes already-issued AXI work, drains
its FIFO and indicates `CH_DISABLED`; software must wait for that state before
re-enabling or treating the channel as stopped
([§5.5.7, pp.337–338](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=337)).
The earlier M2M `DMA_TFR_DONE` callback is not evidence that a live CSI channel
has reached `CH_DISABLED`.

#### Pinned reference start and stop

The pinned `esp_video` `csi_video_start()` path creates and enables the camera
controller, starts it, creates/enables the ISP, then starts the sensor stream.
The controller start configures and enables GDMA before enabling the CSI
Bridge. The ISP processor setup selects CSI input, which sets
`ISP_MIPI_DATA_EN=1`, before `esp_isp_enable()` sets `ISP_EN=1`; the TRM's
general setup procedure lists enabling `ISP_EN` before `ISP_MIPI_DATA_EN`
([§34.7.5, p.1574](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1574)).
The source ordering is recorded as a difference, not as a proven hardware
failure. The pinned CSI HAL/controller path has no explicit `STOPSTATE` poll
before capture start.

The pinned stop path turns the sensor stream off, stops the ISP, then stops,
disables and deletes the camera controller. ISP stop disables ISP submodules
and clears `ISP_EN`; processor deletion disables the ISP module clock. The
CSI-controller stop disables the Bridge and requests GDMA disable, then
returns without waiting for `CH_DISABLED`. Deletion releases the software DMA
channel handle without a hardware-disabled check, and this path does not reset
the CSI host. CSI input setup sets `MIPI_DATA_EN=1`; the examined stop path has
no explicit clear of that input gate before clock-off. A later processor claim
performs a module reset; this is not a reset in the stop path.

This differs from the TRM stop sequence: the reference stops ISP before
requesting VDMA disable, does not wait for VDMA drain, and does not reset the
CSI host. Its cleanup is also fail-fast: an error stopping the sensor or ISP
prevents later controller cleanup; the start unwind calls stop/disable/delete
without checking those cleanup results. Do not copy this as MaiaRTOS's
teardown contract.

The TRM's CSI-specific VDMA procedure calls for linked-list mode
([§34.7.3, p.1573](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1573)),
while its generic single-block procedure describes contiguous mode
([§5.7.4, p.343](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=343)).
The pinned CSI controller selects contiguous transfer types. The mode needed
for a one-frame CSI transfer remains to be explicitly reconciled; do not
silently assume the generic procedure overrides the CSI-specific one.

Sources: [pinned `esp_video_csi_device.c`, start/stop and error cleanup](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_csi_device.c#L298-L367),
[pinned `esp_video_isp_device.c`, ISP setup/stop](https://github.com/espressif/esp-video-components/blob/4cf66fe7aa60df51e6d858047651d089e44e6a2e/esp_video/src/device/esp_video_isp_device.c#L1499-L1644),
[pinned `esp_cam_ctlr_csi.c`, GDMA allocation/start/stop/delete](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L173-L205),
[pinned CSI controller start/stop](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L421-L495),
[pinned CSI HAL initialization](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L25-L75),
[GDMA disable and channel deletion](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c#L200-L220),
[GDMA disable request](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/dma/dw_gdma.c#L303-L323),
[ISP input selection and enable/disable](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/isp_ll.h#L283-L312),
[pinned ISP module claim/reset/clock-off](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_isp/src/isp_core.c#L38-L71),
and [pinned reset helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L44-L52).

**Disposition:** retain the no-effect gate. Resolve the TRM reset wording and
CSI VDMA transfer-mode interpretation, then define a bounded stop/drain contract
that observes `CH_DISABLED` and quarantines ownership on timeout or partial
cleanup. No runtime register sequence is approved by this audit.

### Current official TRM v1.0 follow-up 2026-12-12

This follow-up supersedes the v0.4 reset-wording conclusion above and updates
the camera design references. The official ESP32-P4 TRM is now **Version 1.0**;
its release-status pages list VDMA, ISP and MIPI CSI as published chapters
(pp.3–4).

#### Reset procedure

The v1.0 reset-field description states `RST_EN_CSI_BRG=1` means reset and
`0` means release (p.1162). The ISP procedure explicitly pulses `1` then `0`
(§39.7.1, p.2154), and the integrated ISP/CSI capture procedure refers to that
clock/reset procedure (§39.7.5, p.2156). This resolves the v0.4 sentence that
called setting `1` a release: v1.0 §43.7.1.1 now says setting `1` resets the
CSI Bridge and ISP (p.2607).

One ordering detail remains unresolved: §43.7.1.1 says to set the field to `1`
but does not state its release there, while §39.7.5 directs the integrated path
to use the pulse in §39.7.1. Do not add a second assertion or infer its
placement in the combined sequence without clarification. No native reset
write is authorized by this source review.

#### VDMA transfer and completion design

The CSI-specific VDMA procedure in v1.0 §39.7.3 (p.2155) explicitly selects
linked-list transfer for source and destination and says to establish the
linked list. The generic single-block procedure separately describes
contiguous transfer (§7.5.4.1, p.783; §7.7.4, p.795). For MaiaRTOS's one-frame
CSI design, select the CSI-specific linked-list procedure: one descriptor with
`SHADOWREG_OR_LLI_LAST=1` is the documented one-block final-list candidate
(§7.5.5, p.786; §7.7.3, pp.794–795). This is a source-based design choice,
not a claim that the pinned contiguous reference is defective or that this
candidate has run on hardware.

If `CHn_SSTAT` and `CHn_DSTAT` write-back are not enabled, the TRM says not to
place the descriptor in PSRAM (§7.5.5, p.787); the design candidate therefore
keeps the LLI in internal memory, with the exact DMA-accessible region still
to be verified. The final linked-list block sets the transfer-done status
(`DMA_TFR_DONE` and `BLOCK_TFR_DONE`, §7.5.5, p.787). That normal-transfer
completion is distinct from live-stop completion: after a disable request,
wait for `CH_DISABLED` before reset/release (§7.5.7, pp.789–790). The TRM also
requires waiting for the CSI host data/clock `STOPSTATE` signals before
starting capture (§43.7.1.2, p.2607); the pinned HAL/controller path has no
such explicit wait.

The v1.0 ISP procedure retains `ISP_EN` before `ISP_MIPI_DATA_EN`
(§39.7.5, p.2156), unlike the pinned helper order. HADR remains measured in
64-bit units (§39.7.2, p.2155), and VDMA block size remains source-width items
with programmed value plus one (register 7.10, p.805), confirming the earlier
geometry candidate without validating its actual frame layout or write extent.

Sources: [official ESP32-P4 TRM v1.0 release status and version, pp.3–4](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=3),
[reset field](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=1162),
[ISP reset and integrated capture procedure](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154),
[CSI-specific VDMA and HADR procedures](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2155),
[ISP enable order and block-size register](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2156),
[MIPI host start/stop and STOPSTATE](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607),
[VDMA contiguous single-block procedure](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=783),
[VDMA LLI descriptor and status](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=786),
[VDMA channel-disable/drain procedure](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=789),
and [VDMA linked-list and single-block programming procedures](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=794).

**Disposition:** the v1.0 CSI-specific LLI is the design basis for the
one-frame transfer; `CH_DISABLED` remains the required stop/drain condition.
The host-only state model is documented separately; physical stop timing,
combined reset-step placement, and any runtime CSI/ISP write remain unresolved.
Hardware validation: **NOT RUN**.

## Official errata cross-check for the CSI/ISP reset sequence — 2026-12-12

The official ESP32-P4 Series SoC Errata is at v1.6 (revision history dated
2026-12-11). Its current summary tables 3 and 4 contain no CSI/ISP reset
erratum or correction to the TRM sequence. This negative cross-check does not
amend the TRM or resolve the ordering.

The remaining textual conflict is specific: §39.7.1 says to pulse
`RST_EN_CSI_BRG` from `1` to `0`; integrated procedure §39.7.5 refers to that
configuration, then directs software to configure the MIPI CSI Host per
Chapter 43. The referenced §43.7.1.1 later says to set the same field to `1`
but gives no release step there. §43.7.1.2's later release of
`CSI_HOST_CSI2_RESETN` is for the host controller's internal logic and does
not specify release of `RST_EN_CSI_BRG`. The document does not say whether
the pulse is to be repeated, deferred, or otherwise composed across these
procedures.

**Disposition:** UQ-016 remains open. Do not infer reset ordering from the
pinned implementation or from the errata summary; no reset write or camera
capture was performed. Resolve through an explicit Espressif clarification or
a separately reviewed, controlled reverse-engineering procedure with defined
preconditions, observations and recovery before any runtime CSI/ISP reset.

Sources: [ESP32-P4 TRM v1.0, §39.7.1 and §39.7.5, pp.2154–2156](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154),
[TRM v1.0, §43.7.1.1–§43.7.1.2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607),
[ESP32-P4 Series SoC Errata v1.6, Tables 3–4](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/02-errata-summary/index.html),
and [errata revision history, Table 5](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/revision-history/index.html).

## Native parked CSI access — 2026-12-12

The first part of the working vendor sequence is now native: reserve the
parked camera from a scheduled core0 task, then enable host access, bridge
access and the D-PHY configuration clock in that order. The adaptation
retains Apache-2.0 attribution from ESP-IDF
`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` (v5.4.2); no ESP-IDF headers,
queues, locks, runtime libraries or FreeRTOS remain in this path. The native
coordinator serializes the bounded writes and readback, with no delay or
hardware wait under the lock. The opt-in diagnostic requires a progressing
LCD and retains the camera lease until reset. Refusal before writing can
cancel; an uncertain post-write state cannot release.

The initial attempt found a second, independent display guard: the PSRAM
window rejected the CSI reset release even though the DSI guard allowed it.
Only the camera reset bits in the shared word are exempted now. The host
regression failed before the fix and passes afterward, including refusal of
a Dual MSPI AXI reset-bit change.

**Reproduction (macOS arm64; connected Tab5, exclusive serial access, existing
application must be recoverable):**

```sh
cmake -S . -B /tmp/maia-p4-camera-csi-access-20261212 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_USE_FLASH_PRODUCT_LINKER=ON -DMAIA_PRODUCT_HIGH_SRAM=ON \
  -DMAIA_PRODUCT_SMP=ON -DMAIA_PRODUCT_SHELL_AFFINITY=2 \
  -DMAIA_DIAGNOSTIC_CAMERA_OWNER_PREFLIGHT=ON \
  -DMAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS=ON \
  -DMAIA_ESPTOOL_EXECUTABLE="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
cmake --build /tmp/maia-p4-camera-csi-access-20261212 --target maia_m0_image -j8
PYTHONDONTWRITEBYTECODE=1 "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_f0_flash_probe.py --port /dev/cu.usbmodem1301 \
  --image /tmp/maia-p4-camera-csi-access-20261212/maia_m0.bin \
  --out ../maia-rtos-recovery/tab5-camera-csi-access-repeat \
  --boots 2 --capture-seconds 30 --observe-seconds 3 \
  --marker MAIA_CAMERA_CSI_ACCESS_PASS
```

Use a fresh output directory. Leave IRQ ownership/event diagnostics off.
Check both boot logs for frames increasing after CSI access, zero LCD errors
and timeouts, and touch service ready. Check `report.json` for both markers,
no fatal, and verified restore. The tested P4 image passed its structural
check using standalone Espressif GCC 14.2.0/esptool 4.12.0; the original stack
and linker bounds were retained. Host build and CTest **6/6 PASS**:

```sh
cmake --build build --target esp32p4_mipi_owner_runtime_test \
  esp32p4_mipi_owner_model_test dsi_lcd_async_test psram_window_test -j8
ctest --test-dir build \
  -R '^(esp32p4_mipi_owner_(runtime|model|csi_access|csi_fault)_test|dsi_lcd_async_test|psram_window_test)$' \
  --output-on-failure
```

Configuring CSI access together with the IRQ ownership diagnostic was rejected
as expected. [Physical results, failure logs and source references](../hardware/EVIDENCE.md#native-parked-csi-access-with-lcd-refresh--2026-12-12).

**Next:** resolve the TRM-versus-pinned-driver frequency encoding in UQ-028
before releasing PHY reset or enabling CSI reception. The current test-port
readback does not establish lane readiness; no streaming, capture, active
teardown, or release was exercised here.

## Parked D-PHY frequency test-port readback — 2026-12-12

The native CSI diagnostic now follows the pinned ESP-IDF v5.4.2 test-port
sequence for test code `0x44`, writes data `0x0E`, and verifies DOUT. The
frequency field comes from the pinned driver's `0x07` value for 550–599 Mbps.
This is deliberately limited to test-port programming while D-PHY shutdown
and reset remain asserted and CSI reception stays disabled; the camera owner
remains quarantined until reset. No FreeRTOS or ESP-IDF runtime dependency was
added.

On the Tab5, two reset boots read back `dphy_test_dout=0x0E`; both retained
LCD progress from 133 to 460 frames with zero LCD errors/timeouts. The
protected runner restored the original application and verified its hash.
Host CTest passed 6/6, and the P4 product image passed the structural gate.
See the [hardware evidence](../hardware/EVIDENCE.md#native-parked-d-phy-test-port-writereadback--2026-12-12).

This does **not** establish D-PHY lock/readiness, sensor transmission, CSI
reception, DMA, frame capture, photo, or video. At the time of this test, the
TRM v1.0 §43.5.2 Table 43.5-2 (`0x17`) and pinned-driver (`0x07`, writes
`0x0E`) difference was still open. A later source-to-reference-capture
correlation resolves the selector only for the tested 576 Mbps Tab5 profile;
see the [reconciliation](#csi-d-phy-frequency-selection-correlation-2026-12-12).
It does not establish native readiness or resolve the separate UQ-016
integrated reset/stop sequence.

## CSI D-PHY frequency selection correlation — 2026-12-12

**SOURCE-TO-REFERENCE-CAPTURE CORRELATION; no new hardware run.** The preserved
reference capture on this Tab5 opened the camera and successfully dequeued 30
and 120 frames. The firmware profile selects 1280x720 RAW8 at 30 fps,
576,000,000 Hz on one lane. Its CSI device path converts `mipi_clk` to Mbps
and passes the result to the CSI HAL; the pinned ESP-IDF v5.4.2 table maps
576 Mbps to `0x07`, and the HAL writes `0x07 << 1`, or `0x0E`, to D-PHY test
register `0x44`.

The preserved build reports `ESP-IDF v5.4.2-dirty`; its project metadata points
to `/Users/roberto/esp-idf`. That checkout is currently at the exact v5.4.2
commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, and the relevant table and
HAL files are unmodified. This correlates the reference capture with the
selector used by the pinned source, but is not a byte-for-byte ELF/source
proof or an electrical measurement.

**Disposition:** UQ-028 is closed only for choosing `0x07` with the tested
576 Mbps reference profile on this Tab5. The TRM table's `0x17` entry remains
a documented source discrepancy. This evidence does not prove the actual
electrical lane rate, native D-PHY readiness, CSI reception, DMA, pixels,
photo/video capture, or safe integrated reset/stop. UQ-016 remains open.

References: [ESP32-P4 TRM v1.0 §43.5.2, Table 43.5-2, p.2595](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2595);
[pinned frequency table, v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/mipi_csi_periph.c#L27-L31);
[pinned D-PHY setup, v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L25-L53);
[sensor profile at the preserved baseline](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_cam_sensor/sensors/sc202cs/sc202cs.c#L924-L936);
[rate propagation](https://github.com/souzamonteiro/maia-rtos/blob/bf044d37e43c3b8db2011d6cbf81c9df2d2e1649/platforms/tab5/components/esp_video/src/device/esp_video_csi_device.c#L238-L245);
[reference capture evidence](../hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10).

## CSI host access with configuration-clock gate disabled — 2026-12-14

A protected Tab5 probe followed the pinned ESP-IDF v5.4.2 bridge reset
pulse/release sequence, kept `CSI_ENABLECLK=1`, cleared
`CSI_CFG_CLK_EN`, read back `HOST_CTRL=0x00000001`, and then read CSI host
version `0x3135302A`. The final readbacks were
`sys_clock=0x0C0D5E78`, `sys_reset=0x20000040`, and
`phy_clock=0x000002B3`; the ISP remained reset. LCD counters advanced 32→61
with zero errors/timeouts. The success marker appeared and app restoration was
verified.

The clock-lane-off probe (`HOST_CTRL=0x2`) also returned the host version.
Together, they show that either HOST_CTRL clock gate can be individually off
while host-version access returns in this tested profile; that probe did not
establish behavior with both gates off (see the later
[both-gates-off probe](#csi-host-access-with-both-host_ctrl-clock-gates-disabled--2026-12-14)).
The host/module clocks, D-PHY configuration clock, and reset pulse/release
remain present. STOPSTATE was not reached, and CSI reception, ISP operation
and camera DMA remained inactive. UQ-029 and UQ-016 remain open.

One initial run reached host version but reported a failed marker because the
host-access-only mode incorrectly entered the STOPSTATE wait. After correcting
the harness dispatch, a protected repeat produced the pass marker and verified
restore. The preliminary artifact is retained separately; the corrected run's
hash, restore result and logs are documented in
[EVIDENCE.md](../hardware/EVIDENCE.md#csi-host-access-with-configuration-clock-gate-disabled--2026-12-14).
Focused MIPI CTests passed **17/17** and the P4 product image structural gate
passed. Primary references: [TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned bridge-control register bits, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L368-L385);
[pinned CSI bridge reset/claim sequence](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## CSI host access with both HOST_CTRL clock gates disabled — 2026-12-14

A protected Tab5 probe continued the verified config-clock-off sequence:
after `HOST_CTRL=0x00000001` returned host version `0x3135302A`, it cleared
`CSI_ENABLECLK`, verified `HOST_CTRL=0x00000000`, and read the host version
again as `0x3135302A`. System readbacks were
`sys_clock=0x0C0D5E78`, `sys_reset=0x20000040` (host/bridge released, ISP
reset), and `phy_clock=0x000002B3`. The sensor returned to standby (PID
`0xEB52`); LCD advanced 32→60 with no errors/timeouts. STOPSTATE and active
lanes remained zero.

The host-version read succeeds with both HOST_CTRL gates off in this tested
sequence. The host/module clocks, D-PHY configuration clock and bridge reset
pulse/release remain present; this does not isolate those prerequisites or
resolve the TRM v1.0 §43.7.1.1 versus pinned-driver order discrepancy. CSI RX,
bridge data, ISP operation and camera DMA remained inactive. UQ-029 and UQ-016
remain open; no frame, photo or video was demonstrated.

The protected runner found the marker, observed no fatal, and verified the
original app restore. The image hash, app hash, exact command and captures are
in [EVIDENCE.md](../hardware/EVIDENCE.md#csi-host-access-with-both-host_ctrl-clock-gates-disabled--2026-12-14).
Focused MIPI CTests passed **19/19** and the P4 product-image structural gate
passed. Primary references: [TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned bridge-control register bits, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L368-L385);
[pinned CSI bridge reset/claim sequence](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## CSI host access with bridge and D-PHY config clocks disabled — 2026-12-14

A protected Tab5 probe continued from the verified `HOST_CTRL=0` state,
cleared the D-PHY configuration-clock enable, and verified
`phy_clock=0x000002A3` while preserving the low two clock fields. It then read
the CSI host version `0x3135302A` again. `sys_clock=0x0C0D5E78` and
`sys_reset=0x20000040` were unchanged (host/bridge clocks on and released,
ISP in reset). The sensor returned to standby (PID `0xEB52`); LCD advanced
32→68 with no errors/timeouts. STOPSTATE and active lanes were zero.

This demonstrates host-version access in the tested sequence with both
HOST_CTRL gates and the D-PHY configuration clock disabled. The host/bridge
module clocks and reset pulse/release remained present, so those dependencies
are not isolated. The test did not enable CSI RX, bridge data, ISP, or DMA and
does not establish D-PHY readiness. UQ-029 and UQ-016 remain open; no frame,
photo, or video was demonstrated.

The protected runner found the marker, observed no fatal, and verified the
original app restore. Exact hashes, reproduction command, and captures are in
[EVIDENCE.md](../hardware/EVIDENCE.md#csi-host-access-with-bridge-and-d-phy-config-clocks-disabled--2026-12-14).
Focused MIPI CTests passed **21/21** and the P4 product-image structural gate
passed. Primary references: [TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned D-PHY config-clock helper, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
[pinned CSI bridge reset/claim sequence](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## CSI host access with clock lane disabled — 2026-12-14

A protected one-boot Tab5 probe followed the pinned ESP-IDF v5.4.2 bridge
reset pulse/release sequence, kept the bridge configuration clock enabled,
cleared the bridge clock-lane enable, and read back `HOST_CTRL=0x00000002`.
The CSI host version read then returned `0x3135302A`. System readbacks were
`sys_clock=0x0C0D5E78`, `sys_reset=0x20000040` (host/bridge reset released,
ISP reset asserted), and `phy_clock=0x000002B3`. The sensor returned from
standby; LCD counters advanced 32→61 with zero errors/timeouts. The success
marker was present, no fatal marker was observed, and the original app restore
was verified.

This shows that `CSI_ENABLECLK` may be off while the host-version access
returns in this tested profile; `CSI_CFG_CLK_EN` remained on. It does not
isolate whether the reset pulse/release or configuration clock is individually
necessary. The probe did not observe D-PHY STOPSTATE (`0` in the report), start
CSI reception, operate the ISP, or transfer camera DMA. The TRM v1.0
§43.7.1.1 and pinned ESP-IDF order discrepancy remains under UQ-029; UQ-016
still gates capture.

Focused MIPI CTests passed **15/15** and the P4 product image structural gate
passed. The image hash, app restore result, exact reproduction command and
logs are recorded in
[EVIDENCE.md](../hardware/EVIDENCE.md#csi-host-access-with-clock-lane-disabled--2026-12-14).
Primary references: [TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned CSI clock/reset helpers, ESP-IDF v5.4.2](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
[pinned bridge-claim sequence, same revision](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43).

## Native D-PHY setup localization — 2026-12-14

The diagnostic setup API now advances through independently observable
preflight, host-clock/reset, D-PHY-clock, host-version/control-readback, and
D-PHY test-port operations. The composed setup path keeps the global
serialization lock while applying the same sequence; the diagnostic step API
releases it between bounded steps and remains task-context-only. Host
regressions cover each successful stage and the composed ready path.

On the Tab5, the protected run returned from the sensor standby routine and
completed the first three setup transitions. The next transition, stage
`CAMERA_CSI_PHY_CLOCK`, did not return during the 30-second capture. Its only
peripheral operation is reading the CSI host version at `0x5009F000`. The
runner observed no fatal, no setup return, and `restore_verified=true`. The
CSI bridge and ISP remained reset; CSI reception and camera DMA remained
inactive. This is a failure-localization result, not evidence that the read
is electrically or architecturally invalid, and not a D-PHY readiness result.

The immediately preceding native parked-CSI path that read host version
`0x3135302A` enabled host access, then bridge access, then the D-PHY
configuration clock; that path also released the bridge reset. A later
protected probe followed the pinned ESP-IDF v5.4.2 bridge-claim order and
reached D-PHY STOPSTATE: host version `0x3135302A`, STOPSTATE `0x00010001`,
ISP reset asserted, sensor in standby, no frame or camera DMA, and original
app restore verified. This is hardware evidence for D-PHY readiness in this
profile only.

The source sequence discrepancy remains unresolved: TRM v1.0 §43.7.1.1
asserts bridge reset before host initialization; pinned ESP-IDF v5.4.2 claims
the host, then claims the bridge (module clock, reset pulse, internal clock),
then enables the D-PHY configuration clock before calling
`mipi_csi_hal_init`. This successful sequence does not identify which bridge
operation was essential or prove CSI frame reception, ISP, DMA, photo, or
video. Keep UQ-029 and UQ-016 open before moving to those stages. The latest
probe's clock/reset values, image hash, restore result, and reproduction
command are recorded in
[the STOPSTATE evidence](../hardware/EVIDENCE.md#native-d-phy-stopstate-from-source-sequence--2026-12-14).

The focused MIPI CTests passed **11/11** and the P4 product image structural
gate passed. Hardware evidence, image hash, restore result, and exact
reproduction command are recorded in
[EVIDENCE.md](../hardware/EVIDENCE.md#native-d-phy-stopstate-from-source-sequence--2026-12-14).
Primary references: [TRM v1.0 §39.7.1, p.2154](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154);
[TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned CSI clock/reset helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
[pinned bridge-claim clock/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43);
[pinned CSI controller creation order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L105-L129);
[pinned peripheral address map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/ld/esp32p4.peripherals.ld#L96-L99).

## Bridge module-clock-only host-access probe — 2026-12-13

The staged probe now separates a bridge-module-clock-only state from the
previous broader bridge claim. On the Tab5 it returned from sensor standby,
enabled host/bridge module clocks and the D-PHY configuration clock, and
verified `sys_clock=0x0C0D5E78`, `sys_reset=0x30000040`, and
`phy_clock=0x000002B3`. Bridge and ISP reset stayed asserted; no bridge
internal-clock or bridge-data-enable write, CSI reception, ISP, or camera DMA
was issued. The internal-clock state was not independently read while bridge
reset remained asserted. The host-version access at `0x5009F000` began at
stage `0x28` and did not return during the 30-second capture. The runner found
no success marker or fatal marker, returned `probe_pass=false`, and verified
restoration of the original app.

This narrows the failure: enabling the bridge module clock, while bridge and
ISP reset remain asserted and without an internal-clock enable write, did not
make the host-version read return in this tested profile. It does not identify
whether releasing bridge reset, setting the internal-clock state, or both are
needed. The successful STOPSTATE profile changed bridge reset state and
explicitly enabled the internal clock, so those factors remain confounded.
Do not treat this negative read as proof of an invalid register address or a
general hardware rule. No frame path or post-probe LCD counter observation
was reached.

The TRM v1.0 §43.7.1.1 reset instruction and the pinned ESP-IDF v5.4.2
bridge-claim sequence remain unreconciled. The next controlled variant should
first establish a source-backed way to set and verify the internal-clock
state, then test bridge reset release without enabling the bridge data path,
CSI reception, ISP, or DMA. Do not infer the internal-clock state merely
because this probe issued no enable write while reset was asserted. UQ-016's
separate live-stop/drain requirement remains a hard gate before any capture
path.

Hardware evidence, image/backup hashes, validation commands, and exact
artifact directory are recorded in
[EVIDENCE.md](../hardware/EVIDENCE.md#csi-bridge-module-clock-only-host-access-probe--2026-12-13).
Primary references: [ESP32-P4 TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
[pinned bridge-claim clock/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43);
[pinned CSI clock/reset helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137).

## RAW8 one-shot probe configuration readback — 2026-12-14

Three protected attempts reached the source-configured D-PHY STOPSTATE but
failed while programming DW-GDMA CH2, before channel enable. The third read
identified `CTL1` (`channel +0x1C`) as the mismatch: `0x00108840` requested,
`0x000F87C0` observed. The probe reported no DMA status, bytes, CRC, or frame;
the runner verified restoration after each attempt. The diagnostic now uses
the observed `0x000F87C0` encoding, which also appears in the prior
hardware-tested native framebuffer path. This is a candidate correction, not
camera-path qualification.

No retry was made with the new value. The probe proceeds from configuration
readback directly to channel/bridge enable, so another run would activate the
unqualified CSI/DMA path. UQ-016's native bounded stop/drain implementation
and UQ-029's reset-order discrepancy remain gates; keep CSI RX, ISP, and DMA
inactive until resolved. Host tests and the P4 image build pass, but hardware
capture remains **NOT RUN after the correction** and no frame has been
captured. Exact logs, hashes, source references, and build results are in
[hardware evidence](../hardware/EVIDENCE.md#protected-raw8-capture-probe-stopped-at-gdma-configuration--2026-12-14).

## TRM v1.0 reset and VDMA stop/drain source reconciliation — 2026-12-14

**DESIGN / primary-source audit only.** No camera, CSI RX, ISP or DMA was
activated.

### Stop/drain contract

The official TRM v1.0 §43.7.2 (p.2607) says to disable the related VDMA
channels and wait until VDMA is disabled, then reset ISP and CSI host.
Section 7.5.7 (pp.789–790) defines the hardware acknowledgement. For a
non-suspended channel disabled during a transfer, VDMA finishes source AXI
transfers already initiated, drains its channel FIFO to the destination and
sets `CH_DISABLED_INTSTAT`. The TRM notes that when
`SRC_TR_WIDTH < DST_TR_WIDTH`, an incomplete final destination-width item can
be discarded. If the channel was suspended, software must first observe
`CH_SUSPENDED_INTSTAT`, then disable it and still wait for
`CH_DISABLED_INTSTAT`. `DMA_TFR_DONE`/`BLOCK_TFR_DONE` is not a substitute for
that stop acknowledgement.

The P4 register definitions do not provide a `FIFO_EMPTY` status field. The
pinned ESP-IDF v5.4.2 LL says suspension does not guarantee that the current
transaction completes. Therefore the proposed `CH_SUSP` + `FIFO_EMPTY` recipe
is not a source-supported P4 stop sequence. The native design contract is a
channel-disable request followed by a bounded wait for `CH_DISABLED_INTSTAT`
and disabled channel state. If the acknowledgement times out or any cleanup
step fails, the buffer and channel owner remain quarantined; no reset or buffer
reuse is permitted. This contract is DESIGN only and has not been implemented
or measured on hardware.

The pinned CSI controller start enables GDMA before enabling the CSI Bridge.
Its stop disables the Bridge, requests GDMA disable and returns without waiting
for `CH_DISABLED`; channel deletion also has no disabled-state check. This
documents a source difference, not a claim that the vendor driver fails in its
supported profile. MaiaRTOS must not copy that stop as its teardown contract.

### Reset sequence remains unresolved

TRM §39.7.1 (p.2154) directs a `1`→`0` pulse on `RST_EN_CSI_BRG`, and
integrated capture §39.7.5 (p.2156) refers to that procedure. In contrast,
MIPI §43.7.1.1 (p.2607) later directs setting the same field to `1` to reset
CSI Bridge/ISP without stating where it is released. The pinned ESP-IDF helper
uses the `1`→`0` pulse during bridge claim, while the host claim separately
pulses its own reset. The current Errata v1.6 summary has no CSI/ISP reset
correction. Neither the software sequence nor the errata resolves how the TRM
steps compose for a live capture path.

**Disposition:** UQ-016 now has a source-grounded DESIGN stop acknowledgement,
but remains open for native implementation, bounded target timing, shared
resource ownership and live validation. UQ-029 remains open for the combined
bridge-reset placement/release. Do not activate CSI RX, ISP or camera DMA.
The detailed source record is in
[hardware evidence](../hardware/EVIDENCE.md#trm-v10-csi-reset-and-vdma-stopdrain-reconciliation--2026-12-14).

## Reset-only experiment design DESIGN NOT RUN 2026-12-14

The implemented diagnostic is deliberately limited to checking whether the
documented bridge-reset field can be written and read back while the camera
path remains parked. It cannot determine which reset sequence is correct for
frame reception: there is no documented inactive-state status/readback here
that distinguishes a successful internal bridge reset from a register write.
A passing run must not close UQ-029 or authorize CSI RX, ISP, or camera DMA.

### Entry gates

- Run as a new, mutually exclusive diagnostic, not through the existing
  D-PHY/bridge-clock probe path. That path releases CSI resets/enables clocks;
  its current sensor standby helper also writes the RAW8 mode table.
- Require the LCD service to be running and its frame counter to advance before
  the diagnostic claims camera ownership. Abort if display state is not
  healthy.
- Require `maia_esp32p4_mipi_owner_camera_reserve_parked()` to succeed and
  retain its readback report. It checks the parked camera clock/reset fields,
  GDMA channel-1 enable/abort/status/FIFO/interrupt state, and stable readback.
  The helper now also requires `MAIA_MIPI_CAMERA_ISP_FIELDS` to be clear.
  The reset operation repeats this complete parked-state readback under the
  coordinator lock immediately before its first effect. Any failed or
  unverified prerequisite aborts before the first reset write.
- Do not attach or enable a camera IRQ route. The current preflight verifies
  GDMA channel-1 pending/status fields; if another required camera-pending
  status cannot be established by a source-grounded read-only check while
  parked, abort rather than enabling clocks or releasing reset to inspect it.
- The read-only `maia_tab5_camera_stream_get()` verifies PID `0xEB52` and reads
  SC2356 register `0x0100`; proceed only when it reads `0x00`. If the read is
  unavailable or inconclusive, abort.
  Do not call `maia_tab5_camera_standby_test()` or `maia_tab5_camera_stream_set()`:
  the former writes the full sensor mode table and the latter writes `0x0100`.
  The new getter leaves its output unchanged on failure and issues no sensor or
  expander writes. Do not write CAM_RST or configure GPIO36/MCLK.
- Keep CSI host, bridge, ISP and D-PHY module clocks in their parked state;
  keep host/ISP reset asserted; do not touch bridge data-enable, HOST_CTRL,
  D-PHY test-port, GDMA, DSI, or LCD registers.

### Bounded action and cleanup

After all entry gates pass, the operation uses masked
read-modify-write-readback on only the `RST_EN_CSI_BRG` field, preserving every
other `HP_SYS_CLKRST` bit. The parked preflight verifies asserted (`1`), then
the operation performs the TRM §39.7.1 pulse by writing `0` and verifying
readback, and restores/verifies asserted (`1`). It avoids an unnecessary write
of the already-asserted value. A failed release readback still proceeds to the
masked restore attempt. Do not enable a clock to make another register
accessible. The final state must have bridge/ISP reset asserted and camera
clocks still parked.

Observe only the reset-field readbacks and LCD health. The runner allows a
fixed 2000-tick startup settle before its LCD baseline, then uses a fixed
120-tick post-action observation ceiling; the latter is a bounded test budget,
not a measured LCD deadline. It requires the counter to advance without an
error/timeout. No retry loop extends the observation. It logs the preflight
report, masked values/readbacks, LCD counters, failure stage, and lease result.
On any reset-write/readback mismatch, it attempts only the documented masked
restore to asserted reset and verifies it; if that cannot be confirmed, the
camera owner remains quarantined and a clean product reboot is required before
further diagnostics. After any write attempt, retain/quarantine camera
ownership for the rest of that boot, even if restoration succeeds. Abort before
the first reset write cancels the logical owner claim. Never continue into
host-access, STOPSTATE, or capture probes in the same run.

### Interpretation and limits

The result can establish only that the reset control field accepted the tested
masked writes and that no LCD regression was observed in this parked-clock
profile. It cannot establish reset propagation, internal bridge readiness,
the correct combined reset placement/release for active reception, or
sensor-to-frame operation. The §43.7.1.1 instruction to set the field to `1`
is already represented by the parked state; testing a released/active profile
to compare interpretations is explicitly out of scope.

The implementation is **HOST-TESTED / HARDWARE ATTEMPTED, ABORTED AT PREFLIGHT**.
`tab5_camera_test` and all `esp32p4_mipi_owner_*` tests pass (27/27); the
selected flash-XIP P4 image compiles and passes `f0_flash_image_test`. The
host tests cover stream-state reads without writes, ISP-mask refusal,
pre-write cancellation, the masked reset pulse and restore, and injected
release/restore write failures.

On the Tab5 (ESP32-P4 rev. v1.3), the reset-only image reported
`claim=-5`, `preflight=0x00000004` (`PARKED_FIELDS`), `stage=0`, and
`write_attempted=0`. The source check rejects mismatches in the masked camera
`SYS`, `PHY`, `ISP`, `RESET`, or `NORST` fields. The 2026-12-14 UART did not
include individual values. A follow-up run on 2026-12-15 added the already-read
masked values to UART without adding MMIO access. It identified
`ISP=0x02800000` under mask `0x03800000`; `SYS=0`, `PHY=0`,
`RESET=0x38000000`, and `NORST=0`. This isolates the preflight rejection to
the ISP mask. The source check remains fail-closed; do not weaken it or perform
the reset pulse until the meaning and owner of these ISP clock bits are
reconciled. The earlier [native MIPI gate audit](native-mipi-gate.md) records
the ISP function clock on while its module remained in reset, which must be
considered before changing the required parked state.

The follow-up still reported `claim=-5`, `preflight=0x00000004`,
`write_attempted=0`, and `probe_pass=false`. It did not reach the SC2356 getter
or reset operation. LCD advanced `0x85`→`0x8D` with zero reported errors,
timeouts, or stopped state. Automatic restoration of the 2,093,696-byte
factory app was verified by SHA-256. Captures, report, and local backup are in
[`native-camera-reset-field-20261215-1125`](../../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/);
the exact diagnostic line is in
[`probe-boot-1.log`](../../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/probe-boot-1.log).
Do not retry the reset pulse until the ISP mask and its startup owner are
source-grounded.

Reproduction commands, macOS environment, esptool.py v4.12.0 and pyserial 3.5
are recorded in the [hardware evidence](../hardware/EVIDENCE.md#parked-csi-bridge-reset-field-probe-design-2026-12-14).

These attempts are not evidence that the Tab5 accepted the reset pulse or that
reset propagated internally. UQ-029 remains open pending a primary-source
correction or separately justified active-path test after native UQ-016
stop/drain implementation and target validation. CSI RX, ISP operation, camera
DMA, sensor streaming, GPIO36/MCLK, and CAM_RST were not activated or written. See
the [reset-only implementation evidence](../hardware/EVIDENCE.md#parked-csi-bridge-reset-field-probe-design-2026-12-14).

## ISP clock mask and native boot ownership follow-up — 2026-12-15

The `ISP=0x02800000` snapshot decodes to source selector `1` in bits [24:23]
and clock enable `1` in bit 25. Both ESP32-P4 TRM v1.0 Register 12.43
pp.1151–1152 and the chip-revision v1.3 TRM Pre-release v0.4 Register 10.43
pp.689–690 map `1` to PLL_F240M and `2` to PLL_F160M. Pinned ESP-IDF v5.4.2
`isp_ll_select_clk_source()` maps PLL160 to `1` and PLL240 to `2`; the official
errata v1.6 summary has no selector-mapping correction. The discrepancy is
confirmed, but do not claim a physical frequency or change the preflight until
Espressif clarifies the authoritative mapping.

The opt-in read-only trace captured the full ISP clock word as
`0x02F82000` at `maia_boot_main` entry, before `maia_display_init()`, and after
display initialization; the masked ISP fields stayed `0x02800000`. The value
was already present at app entry, and the native display path did not change
it. The inspected `start.S`/`maia_soc_early_init()` path does not write this
register, so the owner before the app starts remains unknown. The flash runner
reported `probe_pass=true`, no fatal marker, and `restore_verified=true`;
native LCD service startup completed. No camera frame capture or ISP/DMA path
was started (the normal ST7121/DSI display setup still ran). Keep UQ-030 open
and the camera preflight unchanged. See the [field/source trace and capture](../hardware/EVIDENCE.md#isp-clock-mask-decode-and-native-startup-trace-2026-12-15)
and [UQ-030](../hardware/OPEN_QUESTIONS.md).

## Read-only installed second-stage bootloader audit — 2026-12-15

The configured bootloader offset is `0x2000`. A read-only Tab5 flash read at
that offset returned a valid 23,136-byte image, SHA-256
`5d0feef7760570bdecbcb23220742b08a297e039062479d3b633ed53635233b5`,
byte-identical to both preserved bootloader binaries. The image reports a
valid checksum/hash and build-time string `Nov 10 2026 17:18:35`. There is no
preserved `bootloader.elf` or `bootloader.map`; the boot log reports
`ESP-IDF v5.4.2-dirty`, so exact source provenance is not established.

Static disassembly of all three image segments found no literal
`0x500e60a8` or direct memory operand clearly resolving to `+0xa8` from the
`0x500e6000` base; it found references to neighboring
`0x500e60a0`/`0x500e60a4`. A generic `168(a0)` operand in segment 1 cannot be
resolved to this MMIO address from disassembly alone. In the pinned upstream
v5.4.2 startup path, `call_start_cpu0()` calls `bootloader_init()`, which calls
the general `bootloader_clock_configure()`; the clock-init source says other
clocks remain unmodified and the reviewed path contains no explicit ISP
selector operation. This bounded review does not rule out an
indirect/data-driven access, a ROM call, or inherited hardware state, and it
cannot prove the dirty image matches the upstream source.

No flash-write command, ISP clock change, CSI reset, camera stream, or DMA
operation was performed. UQ-030 remains open; keep the camera preflight
fail-closed. See the [readback, source references, and limitations](../hardware/EVIDENCE.md#read-only-installed-second-stage-bootloader-audit-for-uq-030-2026-12-15)
and [UQ-030](../hardware/OPEN_QUESTIONS.md).

## Installed bootloader ELF/map static follow-up — 2026-12-15

The build manifest points to an unstripped `bootloader.elf`; its linker map
and `bootloader.bin` are present in the same Tab5 build directory. The binary
hash matches the installed readback. The source checkout identifies ESP-IDF
commit `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, but its worktree is dirty
outside the reviewed bootloader/SoC/HAL directories; this is not a clean
source reproduction.

Symbolized disassembly resolves the nearby register accesses: the MSPI
initializer uses `HP_SYS_CLKRST+0x14` and `+0x30`; the bootloader SAR/ADC
entropy initializer accesses `+0xA0` and `+0xA4`. The clock initializer calls
`rtc_clk_init()` and its source says other clocks remain unmodified. No direct
ISP `CTRL25`/`+0xA8` operation appears in the reviewed bootloader source or
ELF executable sections. A generic `168(a0)` from raw segment disassembly is
not present in the ELF executable-section disassembly and does not establish
an access to this register.

The general ESP32-P4 TRM v1.0 Register 12.43 lists reset-zero values for ISP
bits [25:23], unlike the observed mask `0x02800000`. That does not establish
the reset default for the Tab5's v1.3 silicon or identify a writer. ROM or
indirect/data-driven access remains possible, not proven. The selector mapping
and initial owner remain unresolved; do not change the clock guard, alter
resets, or retry camera capture.

Details and hashes: [ELF/map follow-up](../hardware/EVIDENCE.md#installed-second-stage-bootloader-elfmap-follow-up-for-uq-030--2026-12-15).

## Isolated direct-log bootloader hook capture — 2026-12-16

A temporary ESP-IDF v5.4.2 bootloader hook was built in a separate recovery
directory, not the active Tab5 build. The first prototype retained the
pre-init sample in BSS; `bootloader_init()` clears BSS, so its reported zero
was invalid and is discarded. The corrected hooks log directly at each
sample point using the documented hook pattern.

On `CHIP_USB_UART_RESET`, serial output recorded `CTRL25=0x02f82000` before
and immediately after `bootloader_init()`. This confirms the same value at
both sampled boundaries for this reset path. It does not show the power-on
default, exclude intermediate changes, or identify who established the
value before the pre-init hook. The selector's physical source and UQ-030
remain unresolved.

The `0x5b30`-byte candidate fit the `0x6000`-byte bootloader region; its
image checksum and register-read-only disassembly were verified. The test
image was written only at `0x2000`, then the original full region was restored
and verified byte-for-byte (`b75fbd3e81c77ad03ed373b53819cd0c15046ff862b9303dfa89b31d0d1e4b33`).
The restored serial boot loaded the factory app and reported the wallpaper
applied. No CSI reset, camera stream, or DMA operation was performed. See
the [full capture and rollback evidence](../hardware/EVIDENCE.md#isolated-direct-log-bootloader-hook-capture-for-uq-030--2026-12-16).

## Measured RGB565 DMA extent and bridge depth — 2026-12-16

The first instrumented active-path run now records the DMA configuration
readback as well as the completion counters. On the Tab5, it read back:

- `BLOCK_TS=0x0001C1FF` (115,199), the pinned RAW8-based value;
- `CTL0=0x00221B14`, with `SRC_TR_WIDTH=3` (64 bits);
- `CTL1=0x000F87C0`;
- `STATUS0=0x000383FF` (230,399 completed source-width items);
- `STATUS1=0` (no remaining channel FIFO data).

The RGB565 capacity requires 230,400 64-bit items, so the status-derived
extent is 1,843,192 bytes rather than 1,843,200. The programmed `BLOCK_TS`
represents 115,200 items, whereas the status count is `2 * BLOCK_TS + 1`.
The [ESP32-P4 chip revision v1.3 TRM](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
defines the programmed count-minus-one rule in §5.8 p.353, the 64-bit width
encoding in Register 5.11 pp.354–355, and `STATUS0`/`STATUS1` in Registers
5.27/5.28 p.375. This is an observed discrepancy, not a basis for changing
the count semantics or transfer geometry.

The same run found CSI bridge depth zero before capture and 961 afterward
(`BUF_FLOW_CTL=0x03C107F8`, with the saved writable threshold `0x000007F8`).
The native restoration guard correctly refused to claim bridge restoration.
The capture returned at `DMA_DRAINED`, with no cache-publication stage, CRC, or
frame publication; the hardware runner reset the device and verified the
factory application restore. Thus block completion is hardware-tested, but
frame extent and safe bridge draining are not.

The earlier two `MAIA_CAMERA_RAW8_FRAME_PASS` runs are not valid full-frame
evidence: their builds reported the buffer capacity as `bytes_out` and did not
validate `STATUS0`. A separate instrumented boot stopped before the camera
path because a sensor mode write returned `MAIA_I2C_BUSY` with zero writes
completed; it also restored the factory application.

Do not set `BLOCK_TS=230399`, add one to `STATUS0`, discard the residual bridge
depth, or publish a frame until the relationship among the RAW8-based
reference configuration, ISP output packing, DMA status, and CSI bridge drain
is verified from primary sources and a repeatable hardware result. Track this
verification in [UQ-031](../hardware/OPEN_QUESTIONS.md#uq-031).

### Pinned CSI-Bridge block settings and staged depth readback — 2026-12-16

The pinned ESP-IDF v5.4.2 controller sets the CSI-Bridge burst length to 512
64-bit words and computes its GDMA size from input BPP; the CSI controller
path does not program `DMABLK_SIZE`. The pinned register header locates that
field at bridge base `+0x30`, declares a reset default of `8191`, and describes
it as the number of DMA bursts in a block. It locates `DMA_CFG_UPD_BY_BLK` at
bit 12. Those source comments do not establish the live reset provenance or
revision-v1.3 behavior. The general, unqualified ESP32-P4 TRM v1.0 §39.5.7
p.2151 recommends the maximum value `0x1FFF` when one block is used; do not
treat that manual as the revision-v1.3 authority.

Two boots of the staged-readback image observed `DMABLK_SIZE=0x1FFF` before,
during, and after capture; `DMA_REQ_CFG` was `0x80` before configuration and
`0x200` during/after capture, with bit 12 remaining zero. `BUF_FLOW_CTL` was
`0x3C0` (almost-full threshold 960, depth zero) at the five sampled points:
DMA completion, sensor stream-off, ISP stop, bridge disable, and GDMA drain.
The existing bridge-register restoration guard passed in these two boots.
Nevertheless both runs retained `STATUS0=230399`, computed a CRC over the
1,843,192-byte status-derived extent, rejected the capture, kept
`capture_count=0`, and published no frame. The preserved logs are linked in
[hardware evidence](../hardware/EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16).

An earlier diagnostic image with serial prints before stream-off observed
depth 961 in the bridge restore check and returned at `DMA_DRAINED`. Since that
image and the staged-readback image differ in diagnostic logging placement,
the outcomes are not a controlled comparison. The observations neither
establish a cause for the depth discrepancy nor prove safe drain for a
complete frame. Keep the count and preview gates closed.

### ESP32-P4 v1.3 CSI-Bridge semantics vs. pinned SDK comments — 2026-12-16

The chip rev. v1.3 TRM (pre-release v0.4) §34.5.5 p.1569 defines `DMABLK_SIZE`
as the number of VDMA bursts in a block and recommends `0x1FFF` when one frame
is transferred in a single block. Register 34.129 p.1650 defines the
`DMA_CFG_UPD_BY_BLK` polarity as:

- `0`: update `DMA_BURST_LEN` and `DMABLK_SIZE` on completion of each VDMA
  block;
- `1`: update at the end of each frame.

The pinned ESP-IDF v5.4.2 register-header comment states the opposite polarity:
`1` for block-finish update and `0` for frame update. Its comment also names
`reg_dma_burst_len` twice. The Tab5 readback observed bit 12 as zero, but that
does not determine which description is correct for the silicon. Do not
silently choose one interpretation or change the bit based on this source
conflict.

The same TRM Register 5.27 p.375 defines GDMA `STATUS0` as the
number of source-width items transferred in the previous block (or the
actual amount transferred without error if an error occurred). Since the
Tab5 reported a 64-bit source width and `STATUS0=230399`, this is the
documented transfer count, not evidence that the full 230,400-item RGB565
capacity was written. The TRM definition still does not explain the one-item
shortfall, establish RGB565 packing/stride, or explain the differing bridge
depth observations.

Sources: [ESP32-P4 chip revision v1.3 TRM §34.5.5 p.1569](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1569),
[Registers 34.129–34.131 pp.1650–1651](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=1650),
[Register 5.27 p.375](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf#page=375),
and the [pinned ESP-IDF v5.4.2 register header](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/mipi_csi_bridge_reg.h#L45-L56).

**Result:** leave the disputed bit unchanged. Continue UQ-031 by comparing
the working reference and controlled, fail-closed measurements on the Tab5,
without waiting for a vendor clarification.

### Destination tail under the same GDMA configuration

The [marked-buffer experiment](../hardware/EVIDENCE.md#rgb565-destination-tail-and-uart-timing--2026-12-16)
observed a mismatch between the reported count and the destination memory:
both deferred-UART runs overwrote the full 16-byte pattern ending at the
buffer boundary, despite `STATUS0=230399`. With live UART the tail was not
inspected: bridge depth rose from zero at completion to 961 after stream-off
and blocked restoration. With UART deferred, the same sampled depth stayed
zero in two boots. This supports removing serial output from the timed path,
but does not prove a general drain contract or correct pixel data.

That earlier experiment was followed by the full-buffer sentinel and
byte-by-byte tail sweep below. Do not equate changed destination bytes with a
resolved count or full-frame validity.

### Full-buffer sentinel and visual diagnostic — 2026-12-16

A magenta sentinel covering the whole buffer left zero surviving pixels after
DMA. This strongly supports overwrite but cannot prove every pixel because a
camera value can equal the sentinel. A rotated diagnostic frame looked
visually close to the reference app. The one-item `STATUS0` shortfall and
bridge depth remain unresolved; the count, geometry and bridge bit were not
changed.
[Evidence](../hardware/EVIDENCE.md#visual-diagnostic-frame-with-full-buffer-sentinel--2026-12-16).

### Interior row telemetry — 2026-12-16

Two boots of the row-probe image logged 720 contiguous row indices
(0–719), 720 distinct CRC32 values per boot, and a nonconstant byte range on
every row. The detailed captures and limitations are recorded in
[hardware evidence](../hardware/EVIDENCE.md#interior-rgb565-row-telemetry--2026-12-16).
This probe seeded only the destination tail, not the interior rows; the
existing LCD edit buffer may therefore account for some or all of these
measurements. They do not prove DMA coverage or valid camera image content.

Both runs remained fail-closed (`STATUS0=230399`, `capture_count=0`, failure
marker), and the runner restored the original application. The later
full-buffer sentinel and byte-by-byte tail sweep are recorded below. Keep
preview disabled and do not adjust the disputed transfer count, geometry, or
bridge bit.

### 64-byte tail sweep and teardown snapshots — 2026-12-17

Two diagnostic boots seeded the final 64 destination bytes with different
deterministic patterns, then logged every expected/observed byte after
cache-sync. Every byte differed from its seed in at least one run; the final
eight differed in both. In each run, five snapshots (wait exit, sensor
stream-off, ISP stop, bridge disable and GDMA drain check) kept `STATUS0` at
`0x383FF`, `INTSTATUS0=0xA`, FIFO remaining at zero and bridge flow at
`0x3C0`. The runner observed the expected rejection marker and restored the
original app. Full logs and hashes are in
[hardware evidence](../hardware/EVIDENCE.md#64-byte-destination-tail-sweep-and-teardown-snapshots--2026-12-17).

This confirms writes into the last eight bytes despite the status-derived
extent ending eight bytes earlier, and no counter change at the sampled
teardown points. It does not reconcile the register with memory, establish
universal drain safety, or qualify channel reuse for consecutive frames. Keep
frame acceptance closed and do not alter the count, geometry or disputed bit.

### Continuous CSI stream reference and native port boundary

**Source review only; no continuous CSI stream or DMA was tested in this
review.**

The preserved M5Stack camera application
([`hal_camera.cpp`](../../platforms/tab5/main/hal/components/hal_camera.cpp))
requests two V4L2 buffers, queues them, starts streaming once, and repeatedly
dequeues a completed buffer, processes it and requeues it. The bundled
Espressif `esp_video` 0.7.0 CSI backend, pinned at commit
[`4cf66fe7aa60df51e6d858047651d089e44e6a2e`](https://github.com/espressif/esp-video-components/tree/4cf66fe7aa60df51e6d858047651d089e44e6a2e),
sets `CSI_QUEUE_ITEMS=1`, obtains the next buffer in its transaction callback,
and falls back to its controller backup buffer when no user buffer is queued.
Its DMA-completion ISR configures/enables the next transfer before publishing
the previous completed buffer. The application uses V4L2; the CSI backend
depends on the ESP-IDF camera-controller interface.

The controller implementation is in the pinned ESP-IDF v5.4.2
[`esp_cam_ctlr_csi.c`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c)
(`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, Apache-2.0). It uses
FreeRTOS queue/ISR APIs and ESP-IDF GDMA/cache services; these are source
references only and must not enter the MaiaRTOS runtime or be retained as a
compatibility layer. The `esp_video` component is Espressif MIT-licensed.

Important interaction with UQ-031: the controller's transfer-size field is
derived from input BPP (`h_res * v_res * in_bpp / 64`), while buffer capacity
is derived from output BPP. For RAW8→RGB565, this reproduces the unresolved
source/output-size discrepancy; it is not an approved native DMA size. Do not
copy the formula, change `BLOCK_TS`, or relax production acceptance based on
this source.

The current native MJPEG path still configures and completes one DMA block,
then stops the sensor, ISP and bridge for each frame. A native continuous
design therefore needs an ISR-bounded next-buffer rearm, explicit buffer
ownership/backpressure (including a safe drop/backup path), and cache handoff
outside long ISR work. It must use MaiaRTOS APIs and the existing shared
DW-GDMA IRQ owner. This is **DESIGN only**; Tab5 continuous streaming remains
unverified under [UQ-032](../hardware/OPEN_QUESTIONS.md#uq-032). See the
[source review and limitations](../hardware/EVIDENCE.md#continuous-csi-stream-reference-and-native-port-boundary--2026-12-18).
