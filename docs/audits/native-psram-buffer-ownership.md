# Native PSRAM buffer-range ownership — 2026-12-18

**HOST-TESTED policy model only; not a runtime allocator or hardware
qualification.** This unit defines and tests interval ownership before camera
stream/rearm work, without choosing a camera frame size or storage address.

## Existing source contracts

The LCD DMA source is returned by
[`maia_psram_window_dma_acquire`](../../soc/espressif/esp32p4/soc_psram_window.c)
at the mapped PSRAM window base plus 128 bytes. The asynchronous LCD path uses
two adjacent `DSI_FB_BYTES` regions and checks that their combined extent fits
inside the mapped window
([`dsi_lcd_async_impl.h`](../../soc/espressif/esp32p4/dsi_lcd_async_impl.h),
[`dsi_framebuffer_probe.h`](../../soc/espressif/esp32p4/dsi_framebuffer_probe.h)).
This is the current software placement contract; it does not prove a camera
buffer allocation or camera/display coexistence.

The camera capture-session model accepts a caller-supplied pointer, capacity
and byte count, but does not check whether that range aliases an LCD buffer
([`capture_session.h`](../../drivers/camera/capture_session.h)). The existing
logical `FRAMEBUFFER` resource lease has no address or length and is not an
allocator ([`resource_lease.h`](../../drivers/camera/resource_lease.h)).

## Range ownership contract

[`buffer_range_lease.h`](../../drivers/camera/buffer_range_lease.h) and its
implementation are a private, host-testable policy model:

- Ranges use the half-open form `[begin, begin + bytes)`. Adjacent ranges are
  independent; any partial, contained or exact overlap is rejected.
- A zero-length or unrepresentable end address is invalid. Arithmetic is
  checked before comparing ranges.
- A caller-provided, zero-initialized fixed slot table stores exact owner,
  range and generation tokens. Acquisition is atomic at the model level:
  conflict, full table or generation exhaustion leave the table and output
  token unchanged.
- Quarantined ranges remain owned, cannot be released, and reject overlapping
  claims. Non-overlapping ranges may still be claimed.
- Calls must be serialized by their future runtime owner. The model itself has
  no lock, heap allocation, MMIO, PSRAM mapping, DMA/cache operation, or
  hardware-quiescence check.

The host test uses synthetic addresses, not the Tab5 framebuffer or camera
payload. It covers adjacent and overlapping ranges, overflow, exhausted table
capacity and generation, stale tokens, and sticky quarantine. This does not
assign a camera range or guarantee that any caller-provided address is backed
by memory, DMA-visible, cache-coherent, aligned, or safe to reuse.

## Validation

Environment: macOS host, existing `maia-host` CMake preset. The target uses
`-Wall -Wextra -Wpedantic -Werror`.

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target \
  camera_buffer_range_lease_test camera_resource_lease_test \
  camera_capture_session_test
ctest --preset maia-host \
  -R '^(camera_buffer_range_lease_test|camera_resource_lease_test|camera_capture_session_test)$' \
  --output-on-failure
```

Result: all three targets built **PASS**; CTest **3/3 PASS**. Hardware test:
**NOT RUN**; this model is not integrated into a firmware path.

## Remaining work

UQ-031 remains the gate for accepted camera transfer extent, stride and bridge
drain. Until that is closed, no camera buffer size or count is selected here.
The host-only stream model now composes these leases with synthetic buffer
descriptors and tests overlap rejection/rollback and teardown-gated release.
It is not connected to the real LCD/camera owners, cache ownership or DMA
rearm/backpressure, and does not permit CSI activation or production preview.
