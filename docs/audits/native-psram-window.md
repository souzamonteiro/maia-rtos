# Native mapped PSRAM: 2 MiB CPU data qualified — 2026-11-15

**HARDWARE-TESTED, LIMITED.** Ports the pinned Espressif HEX controller setup,
PSRAM pad configuration, MMU mapping and cache startup algorithms to native
MaiaRTOS C. Apache-2.0 notices/source revision retained. No SDK headers/runtime,
FreeRTOS shim, allocator or scheduler dependency. Sources: [hardware evidence](../hardware/EVIDENCE.md#native-psram-cpu-window-port-prerequisites--2026-11-15).

Boot/core0/IRQs-off, all external-memory/cache clients stopped and all code/data
in qualified low SRAM/ROM. Requires genuine private XTAL20MHz and X8 claims,
known warm device latency, calibrated existing supply and encryption disabled.
Twenty PSRAM pads and eight controller words are checked; flash pads unchanged.
Maps physical[0,2MiB) at4B800000..4BA00000 with32x64KiB MMU pages, slots896..927.
AXI opens only after mapping/configuration/cache invalidation; sync writes back
and invalidates the owned range then drains controller FIFOs with bounded polls.
Stop synchronizes, closes AXI, restores all32 MMU entries/selector and28 words.
Failures are sticky and do not permit blind retries or unowned cleanup.

ROM cache bootstrap globally initializes volatile cache/flash-MMU state for this
exclusive boot, not reversed by window_stop; no flash storage write. ROM services
are immutable chip code, not linked SDK code. Native polling is bounded; ROM wait
WCET and bus stalls are not established. Actual cache256KiB/line64/ways8 keeps
qualified low160KiB RAM image separate from cache SRAM allocation.

Actual one RAM upload, image SHA
23c512c93d72fc111a417829246eb73b3b6dc511e733bbaeebbcf10a408253cf,
24304bytes/entry4FF00100. CPU wrote and reread all524288 words over2MiB after
cache synchronization, bytewiseFNV2E4E04FE matched independent expected hash.
Direct command-port read after AXI closure independently matched first4096 bytes,
confirming cache-to-device visibility. All MMU entries restored fromC00..C1F to0;
controller/pads restored, actual AXIC0000000, X8->X16 MR8=4B and original clocks
restored. First4KiB saved bytes restored and reread byte-exactly. Remaining2MiB
array data was deliberately overwritten as exclusive volatile test memory and is
**not restored**; reset reloads the preserved full application. Earlier complete
four-pattern4KiB grouped test also passed in this run. Strict runnerPASS.

Host51/51PASS; actual driver ASan/UBSanPASS; six runtime mutants rejected (missing
mapping, missing restore, ignored FIFO, omitted sync, retry after fault, ignored
ROM failure). C++98 header and invalid profilePASS. Independent pinned SDK oracle
checks all28 register/pad plans, MMU, FIFO and encryption facts;14 source hashes
match revision. Final host-only fixture additions test encryption parity and AXI
closure ordering/dropped close; focused test and sanitizers/mutants rerunPASS.
Native source/image unchanged after target; manifest distinguishes host-only delta.
Standalone GCC14.2 strict native build/runtime dependency gatePASS.

[UART](native-psram-window-hardware.txt), [desktop](native-psram-window-desktop.txt),
[manifest](native-psram-window-manifest.json). Artifacts/source/checks preserved at
`../maia-rtos-recovery/native-psram-window-20261115/`. Reset shell/SciCalc2+3*4=14/
module exit0/desktopPASS. No flash/SD/parser/display timing/rotation changes.

This proves ordinary CPU access to an owned2MiB window, enough capacity for one
1843200byte RGB565 framebuffer. It does not prove full32MiB capacity, DMA visibility,
LCD-rate throughput, cold PSRAM startup or production concurrent memory service.
At nominal20MHz, higher operating speed/burst qualification remains necessary for
existing DPI rate. Next qualify clock/DMA and present a full framebuffer, then
continuous driver/acceptance and touch. Full installed desktop remains the original
ESP-IDF/FreeRTOS fallback; independent diagnostic imports none of that runtime.

## 8 MiB extension — 2026-12-18

**HARDWARE-TESTED, LIMITED.** The fixed CPU mapping now covers physical
`[0, 8 MiB)` at `0x4B800000..0x4C000000` with 128 64-KiB pages in MMU slots
896–1023. This fits the cached external-RAM range in the ESP32-P4 revision 1.3
TRM (§9.3, Table 9.3-1, PDF p. 910); the pinned ESP-IDF v5.4.2 memory-map
definitions and `mmu_hal_map_region` are cited in the
[hardware evidence](../hardware/EVIDENCE.md#native-mapped-psram-window-extended-to-8-mib--2026-12-18).

The Tab5 probe matched all 2,097,152 words with FNV-1a `465bfb4c`, then
restored all 128 original MMU entries, selector, window controller state, and
PSRAM mode/clock. The strict result parser passed. Its saved first 4 KiB was
restored and independently reread; the remaining tested 8 MiB was deliberately
overwritten and is not restored. The runner used RAM-only loading and reset to
the preserved flash image. The [UART capture](native-psram-window-8mib-hardware.txt)
contains the exact target records, with the host's unique device identifier
omitted. The RAM ELF SHA-256 is
`d80764141acaaf7345a21aea363c7f0fc66362e688c280e7c0aca74767c9eadc`; the
loaded image SHA-256 is
`3ec433625a41512dc2ec324b7ca1c4f5c0e0547da8975322de6611e272e15589`.

Environment: macOS, Tab5 ESP32-P4 rev1.3, RISC-V GCC 14.2.0, Python 3.14.5,
esptool 4.12.0. The runtime-symbol gate passed; the linker emitted a
non-fatal RWX load-segment warning.

```sh
cmake -S . -B /tmp/maia-native-psram-window \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_PSRAM_STATE=ON \
  -DMAIA_NATIVE_PROBE_PSRAM_ID=ON \
  -DMAIA_NATIVE_PROBE_PSRAM_CLOCK=ON \
  -DMAIA_NATIVE_PROBE_PSRAM_ARRAY=ON \
  -DMAIA_NATIVE_PROBE_PSRAM_WINDOW=ON
cmake --build /tmp/maia-native-psram-window --target maia_sched_probe_ram -j4
~/.espressif/python_env/idf5.4_py3.14_env/bin/python -m esptool \
  --chip esp32p4 elf2image /tmp/maia-native-psram-window/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 ~/.espressif/python_env/idf5.4_py3.14_env/bin/python \
  tests/hardware/run_native_scheduler_probe.py \
  --image /tmp/maia-native-psram-window/maia_sched_probe_ram.bin \
  --log /tmp/maia-native-psram-window/native-psram-window.log \
  --port /dev/cu.usbmodem1301 --psram-window --capture-seconds 20
```

Actual result: `MAIA_NATIVE_PSRAM_WINDOW_PASS` and strict host
`Native CPU8MiB PSRAM window/data/restore: PASS`; 2,097,152/2,097,152 words
matched, expected/actual hash `465bfb4c`, 128 mapping entries and selector
restored, first 4 KiB restored/read back. `load_ram` was used; no flash write.

**Not established:** cold startup, all 32 MiB, higher-speed operation,
throughput, DMA/cache ownership under concurrent clients, allocator integration,
LCD operation, or camera-buffer ownership. This is only a boot-exclusive CPU
mapping prerequisite; UQ-031 and UQ-032 remain open. ROM cache bootstrap is
boot-global and is not reversed by window stop.
