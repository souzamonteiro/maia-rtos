# Native full-frame DMA destination write into PSRAM — 2026-12-10

**HARDWARE-TESTED, LIMITED; not a camera capture.** A RAM-only diagnostic
performed memory-to-memory DW-GDMA writes into the Tab5's mapped PSRAM at the
qualified nominal 200 MHz profile. No sensor, MCLK, CSI, ISP, DSI output,
interrupt, or flash/SD write was involved. UQ-007 remains open for the camera
path and runtime ownership/cache contract.

## Test contract

The probe builds on the previously qualified PSRAM state/identity/clock/array/
window and source-DMA profiles, then enables the separate
`MAIA_NATIVE_PROBE_PSRAM_DMA_WRITE` option. CMake and the hardware runner both
reject this profile unless `MAIA_NATIVE_PROBE_PSRAM_FAST=200` /
`--psram-fast 200` is selected.

The diagnostic writes a deterministic byte pattern through DW-GDMA from an
owned internal-SRAM source into 1280x720 RGB565-sized PSRAM range
`0x4B800080..0x4B9A2080` (1,843,200 bytes). The range is divided into 450
4,096-byte blocks; the destination is 128-byte aligned. It checks every
destination byte, both 128-byte guards, source preservation, the completion
counter/status, and cache handoff. Afterward it restores the overwritten
destination-plus-guard range to the diagnostic's deterministic PSRAM window
pattern and verifies all 460,864 words. This is restoration to the probe
pattern, not preservation of arbitrary application data that may previously
have occupied the range.

The probe requires an exclusive boot-time diagnostic profile with display and
other DMA users stopped. It saves/restores its selected channel configuration
and checks that the MIPI roots and unrelated channel/display state are
preserved. The test does not provide a general DMA allocator, concurrent-client
contract, or camera cache-direction policy.

## Target result

The runner used `/dev/cu.usbmodem1301` with the archived RAM image and
`--psram-fast 200 --psram-dma-write`.

The final captured UART record reports:

- `blocks=450`, `bytes=matched=0x001C2000` (1,843,200), `guards=1`,
  `source_kept=1`;
- `cache_prepared=1`, `cache_invalidated=1`,
  `restore_words=0x00070840` (460,864), `restore_cache=1`;
- `raw=0x1FF`, `status=0`, `common=0`, `rate=0xC8` (the configured 200 MHz
  profile); final DMA configuration/channels/FIFO were zero and saved
  configuration/unrelated state were reported restored/preserved;
- PSRAM window direct-read and restoration checks each matched 4,096 bytes;
  the fast-clock stop and PSRAM window/clock recovery markers passed.

The first full runner invocation returned nonzero because its then-current host
evaluator still expected the legacy 2 MiB tune count. The target had completed
the 4 MiB profile and emitted the complete destination-write/restoration
records. After correcting that expectation, the current
`evaluate_psram_fast(output, 200, write=True)` returned PASS when applied to
the captured firmware output with the stale `[HOST] ... FAIL` summary lines
removed. The same hardware capture was re-evaluated; no second device upload
was made. Therefore, the original runner invocation's exit code remains 1 even
though the current evaluator accepts the recorded target evidence.

The runner issued its reset to the preserved flash application. A visual
desktop/shell acceptance check after that reset was **NOT RUN**.

The RAM image SHA-256 is
`15a1f6a06f063f5a1bc809764a6a9efc27b8c626d595e044466af412cd1646a0`;
its ELF and map, CMake cache, and all five UART captures are retained in the
[recovery archive](../../../maia-rtos-recovery/native-psram-dma-write-20261209/).
The hardware facts and primary register references are recorded in
[EVIDENCE.md](../hardware/EVIDENCE.md#native-full-frame-psram-dma-destination-write--2026-12-10).

## Validation and limits

All commands ran on macOS in the project checkout. The host test used the
`maia-host` preset and the P4 build used
`cmake/toolchains/riscv32-esp32p4-elf.cmake`.

- `cmake --build --preset maia-host --target psram_dma_plan_test`, followed by
  `ctest --preset maia-host --output-on-failure -R
  'psram_dma_plan_test|native_probe_result_test'`: **2/2 passed**.
- `cmake --build /tmp/maia-native-psram-dma-write-20261209 --target
  maia_sched_probe_ram`: **passed**; the isolated native dependency gate
  confirmed only project code and `libgcc`. The build emitted linker warnings
  for an RWX load segment and empty loadable segments; those warnings were not
  investigated in this unit.
- P4-toolchain CMake configure with
  `MAIA_NATIVE_PROBE_PSRAM_DMA_WRITE=ON` and
  `MAIA_NATIVE_PROBE_PSRAM_FAST=100`: **rejected** with
  `Full-frame PSRAM DMA writes require the qualified 200 MHz profile`.
- `/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/python
  tests/hardware/run_native_scheduler_probe.py --image /tmp/not-used.bin --log
  /tmp/not-used.log --psram-dma-write`: **rejected** before device access
  because `--psram-dma-write requires --psram-fast 200`.
- `evaluate_psram_fast(output, 200, write=True)` on the archived UART capture
  after removing the one stale host failure-summary line: **PASS**. No second
  hardware upload was made; the original full-run invocation still exited 1.

This qualifies one boot-exclusive M2M write into a PSRAM destination under the
tested warm 200 MHz profile. It does **not** prove CSI/ISP camera writes,
camera-specific buffer layout or cache ownership, cold startup, shared display/
camera operation, IRQ/task integration, continuous video, or any timing bound.
UQ-007 is only partially advanced; UQ-014, UQ-016, and UQ-027 remain open.
