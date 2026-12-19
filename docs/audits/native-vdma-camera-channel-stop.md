# Native camera-channel DW-GDMA stop — 2026-12-19

**HARDWARE-TESTED, LIMITED:** active single-block SRAM M2M on Maia channel 1
(hardware channel CH2), followed by an exact `CH_DISABLED` acknowledgement.
This tests the channel-stop path assigned to the camera with a software-driven
memory source, not a CSI/ISP peripheral transfer or camera frame.

## Contract and primary sources

The [ESP32-P4 chip revision v1.3 TRM, pre-release v0.4](https://documentation.espressif.com/esp32-p4-chip-revision-v1.3_technical_reference_manual_en.pdf)
§5.5.7 pp.337–338 describes disabling a non-suspended channel during a
transfer, completing already initiated source AXI transactions, and handling
residual FIFO data. The pinned
[ESP-IDF v5.4.2 DW-GDMA register header](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/dw_gdma_reg.h)
defines CHEN at `+0x18`, ABORT at `+0x1C`, per-channel status and the
`CH_DISABLED` flag; the pinned
[DW-GDMA LL](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/dw_gdma_ll.h)
uses the `0x100 << channel` disable strobe. The existing
[SRAM-transfer audit](native-vdma-transfer.md) documents the 66,048-byte
reservation, non-cacheable alias, cache ROM calls, M2M setup and failure
boundaries.

The camera-assigned channel is Maia channel 1 / DW-GDMA CH2. The probe requires
all channels, global CFG, ABORT, reset, status, FIFO and common status initially
idle; it also requires the channel configuration to match its verified reset
values. It saves the signal register's writable bits, masks those sources
during M2M, and restores them after the stop. An initial read-only attempt found
the signal register read as `0xFFFFFFFF`; the preflight now treats this as
saved state rather than assuming it is zero.

## Procedure and acceptance

The probe reserves 66,048 bytes in SRAM, prepares 32-KiB source/destination
buffers through the non-cacheable alias, and starts one contiguous M2M transfer
on channel 1. It only requests disable after observing the channel enable bit
and a copied destination prefix while no completion/error status is set.
Acceptance requires status `CH_DISABLED` alone, the channel no longer active,
a non-empty partial prefix with zero tail, stable repeated scans, intact source
and guards, unchanged sampled MIPI/other-channel state, and restored channel
configuration, signal bits and global CFG. The bounded poll count is not a
time/WCET guarantee.

Reproduction (RAM linker only; `load_ram`, no flash-write command):

```sh
cmake -S . -B /tmp/maia-native-vdma-camera-stop-20261217 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake -DMAIA_USE_FLASH_PRODUCT_LINKER=OFF -DMAIA_NATIVE_PROBE_MIPI=ON -DMAIA_NATIVE_PROBE_VDMA_STOP=ON -DMAIA_NATIVE_PROBE_VDMA_TRANSFER=ON -DMAIA_NATIVE_PROBE_VDMA_CAMERA_STOP=ON
cmake --build /tmp/maia-native-vdma-camera-stop-20261217 --target maia_sched_probe_ram -j4
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool --chip esp32p4 elf2image /tmp/maia-native-vdma-camera-stop-20261217/maia_sched_probe_ram.elf
/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python tests/hardware/run_native_scheduler_probe.py --image /tmp/maia-native-vdma-camera-stop-20261217/maia_sched_probe_ram.bin --log /tmp/maia-vdma-camera-channel-stop.log --vdma-camera-stop --capture-seconds 12
```

## Result and limitations

On the Tab5 ESP32-P4 rev.1.3, the active channel readback was `CHEN0=0x2`,
`ABORT=0`, with destination progress observed and no completion/error status.
The disable request was `0x200`; in three polls the probe observed
`CH_DISABLED=0x40000000`, `CHEN0=0`, and `ABORT=0`. The exact copied prefix was
`0x430` (1,072 bytes) of 32,768; the remaining tail was zero, `bad=0`, and
guards, stability, sampled-state preservation and restoration all passed.
Final CFG/channels/abort/FIFO/status/common values were zero. The strict runner
reported PASS. The runner issued a hard reset toward the preserved flash
application; post-reset desktop behavior was not independently checked in this
run.

The sanitized
[UART/runner capture](native-vdma-camera-channel-stop-hardware.txt) records the
actual result. No CSI, ISP, sensor, MIPI reset/clock, panel, flash or SD write
was performed. The result is limited to a deliberately active SRAM M2M transfer
on the camera-assigned DW-GDMA channel. It does not prove a CSI peripheral
handshake, camera data drain, frame extent, multi-channel behavior, concurrent
LCD operation, SMP ownership, physical worst-case timing or lossless delivery.
UQ-015/UQ-016/UQ-031 remain open.
