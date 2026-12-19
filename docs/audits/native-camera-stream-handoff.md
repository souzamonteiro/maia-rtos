# Native camera stream handoff policy — 2026-12-18

**HOST-TESTED policy model only; no firmware or hardware integration.** This
unit models bounded buffer ownership and the decision made at a completed-frame
boundary. It does not configure or rearm a camera DMA channel.

## Policy

[`stream_handoff_model.h`](../../drivers/camera/stream_handoff_model.h) and
[`stream_handoff_model.c`](../../drivers/camera/stream_handoff_model.c) use a
caller-provided fixed descriptor array. The caller supplies each capacity and
the expected transfer size; the model has no default frame geometry and no
buffer address. Configuration requires at least one consumer buffer and
exactly one designated backup/drop buffer.

- Initialization builds an intrusive FIFO of free consumer buffers.
- On a valid normal-buffer completion, the model publishes that buffer to a
  ready FIFO. It returns the next free normal buffer for rearm, or the backup
  buffer if consumers still own all normal buffers.
- A completed backup buffer is counted as dropped and is never published to
  the consumer. It may be selected again after the caller confirms that it is
  prepared for DMA.
- Consumer dequeue/release uses generation tokens. A stale release cannot
  return a buffer that has already been reused.
- Each valid completion requires the exact caller-configured byte count and a
  caller-reported safe frame boundary. Publishing a normal buffer additionally
  requires caller-reported cache synchronization. Failed transfer, short
  extent, unsafe boundary, missing cache handoff, or failed rearm preparation
  fails closed and quarantines the affected buffer.
- A stop request produces a `STOP` decision at the next valid safe completion
  and returns no next buffer. This is a queue-policy decision only; it does not
  stop the sensor, DMA, CSI/ISP, bridge or prove `CH_DISABLED`.

The free and ready FIFOs make runtime state transitions O(1); initialization
scans the caller's finite descriptor count. The model performs no allocation,
locking, address-range lease, memory access, cache operation, waiting, IRQ
handling, sensor control or hardware-state validation. The caller must serialize
it and must independently maintain non-overlapping buffer-range leases.

## Validation

The test uses synthetic 64-byte frame extents and three logical buffers. It
covers consumer-held buffers, switching to the backup under pressure, repeated
drop/reuse, stale consumer tokens, stop-at-boundary policy, invalid frame/cache/
boundary input, failed DMA preparation, and counter exhaustion.

Environment: macOS host, existing `maia-host` CMake preset; warnings treated as
errors.

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target \
  camera_stream_handoff_model_test camera_buffer_range_lease_test \
  camera_resource_lease_test camera_capture_session_test
ctest --preset maia-host \
  -R '^(camera_stream_handoff_model_test|camera_buffer_range_lease_test|camera_resource_lease_test|camera_capture_session_test)$' \
  --output-on-failure
```

Result: all four targets built **PASS**; CTest **4/4 PASS**. Hardware test:
**NOT RUN**.

## Remaining work

UQ-031 still blocks choosing or accepting camera transfer extent/stride, and
UQ-016 still governs safe hardware teardown. The model is not connected to the
one-shot capture service, MaiaRTOS task scheduling, the shared DW-GDMA IRQ, the
PSRAM range-lease table, or MJPEG. It does not demonstrate one uninterrupted
sensor-stream interval, bounded hardware backpressure, or safe channel reuse.
Do not treat its `STOP`/`REARM_*` decisions as register-level proof.
