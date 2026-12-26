# Hardware unknowns — status register

- [x] **UQ-001 (Silicon & PCB Revision — RESOLVED on hardware):** Physical M5Stack Tab5 unit confirmed via `esptool.py flash_id` as **ESP32-P4 revision v1.3** (`ESP32-P4NRW32`, 32 MB in-package Octal PSRAM, MAC `30:ed:a0:e3:6c:2b`, 16 MB SPI Flash `0x184020`, USB VID:PID `303a:1001` on `/dev/cu.usbmodem1301`).
- [ ] **UQ-002 (Register and CLIC audit reopened):** Previous blanket verification was incorrect: native SYSTIMER base was I2S0 (`0x500C6000`), and target-0 interrupt routing was off by one. Official v5.4.2 map establishes SYSTIMER `0x500E2000` and source 53/map `0x500D60D4`. Correcting both initially delivered one real IRQ. The subsequent fresh-frame INT correction restores MIL=0 and passes four 250-IRQ/251-switch RAM runs; see `../audits/native-clic-return.md`. Full context ABI, FP and SMP still require validation; do not restore this blanket verification checkbox. See `EVIDENCE.md` and `../audits/native-scheduler-probe.md`. Other historical peripheral/CSR claims need individual evidence, not this closed checkbox.
- [x] **UQ-003 (ROM Image Format & Direct RAM/Flash Load — RESOLVED & HARDWARE-TESTED):** Confirmed `esptool.py --chip esp32p4 elf2image` (`chip_id = 0x0012`) + `esptool.py load_ram` loads single-segment bare-metal ELF images directly into `L2MEM_LOW` (`0x4FF00000..0x4FF28000`, below the ROM reserved window `0x4FF296B8..0x4FF40000`) and jumps to `_start` (`0x4FF00000`) without touching SPI Flash.
- [x] **UQ-004 (Console & Debug Routing on Tab5 — RESOLVED & HARDWARE-TESTED):** Confirmed M5Stack Tab5 USB Type-C port connects directly to the ESP32-P4 internal `USB-Serial/JTAG` controller (`0x500D2000`, `EP1_REG=0x500D2000`, `EP1_CONF_REG=0x500D2004`). Dual-sink/source driver in `soc/espressif/esp32p4/soc_console.c` verified with bidirectional interactive `MaiaShell` I/O on `/dev/cu.usbmodem1301`.
- [ ] **UQ-005 (Executable Memory Matrix):** Exact instruction-fetch (`X`) permissions and cache mapping windows for mapped SPI Flash (XIP) and 32 MB Octal PSRAM, plus required `fence.i` and L1/L2 cache writeback/invalidation instructions before executing dynamically loaded `.mobj` code (`L2MEM_LOW` execution at `0x4FF00000` is now `HARDWARE-TESTED`).
- [ ] **UQ-006 (Secondary Core Bring-Up & IPI — startup partially hardware-tested):** The pinned vendor clock/reset/unstall/ROM boot-mailbox protocol started an isolated SRAM worker on HP core 1 twice on the Tab5 rev-v1.3 (26/11). Both boots verified `hart=1`, a dedicated stack, 1,024 release/acquire mailbox exchanges and a stop acknowledgement. Original app restored/hash-verified. This does not qualify IPI/CLIC, per-core traps/TLS, cache/PSRAM access, scheduler SMP or concurrent drivers; those remain open. See the core-1 startup section of `EVIDENCE.md` and `../../../maia-rtos-recovery/native-tab5-core1-startup-20261126-02/`.
- [ ] **UQ-007 (Cache, PSRAM & DMA Coherency):** Preserved sdkconfig sets L2 lines to128B (L1 64B); native cache/MMU setup, PSRAM initialization and runtime ownership remain open; see [display baseline audit](../audits/display-baseline-audit.md). A boot-exclusive 200 MHz M2M probe now verified one 1280x720-sized PSRAM destination write, cache handoff, guards, CPU readback and diagnostic-pattern restoration ([audit](../audits/native-psram-dma-write.md)). This does not establish accepted CSI/ISP camera output extent, buffer layout/stride, runtime concurrency, cold startup or a general cache API. The camera path has since reached DMA block completion, but its transfer count and bridge depth remain unresolved; validate before accepting a complete frame under [UQ-031](#uq-031) and the [CSI/ISP boundary](../audits/native-camera-csi-isp-boundary.md). The earlier [PSRAM source DMA qualification](../audits/native-psram-dma.md) remains limited to PSRAM-to-SRAM reads.

  A separate warm, boot-exclusive CPU mapping passed an 8-MiB write/read and
  MMU restoration test; this does not close runtime ownership, cache/DMA
  coherency, cold startup, or full-capacity questions. See the
  [8-MiB evidence](EVIDENCE.md#native-mapped-psram-window-extended-to-8-mib--2026-12-18).

  **Camera source gap (2026-12-12):** the ESP32-P4 chip revision 1.3 TRM
  pre-release v0.4 defines CSI-Bridge HADR width in 64-bit data units
  (§34.7.2 p.1573; register 34.133 p.1652) and `BLOCK_TS` in source-width
  transfer items, encoded as count minus one (§5.8 p.353). For tightly packed
  1280x720 RGB565, this yields a design candidate of HADR=320, 230,400 64-bit
  GDMA items, `BLOCK_TS=230,399`, 2,560 nominal bytes per row and 1,843,200
  bytes per frame. The pinned ESP-IDF path instead passes HADR as pixels and
  computes 115,200 items from RAW8 input BPP (921,600 bytes), while capacity
  and callback length use RGB565 output BPP (1,843,200 bytes). This is a
  source discrepancy, not a confirmed defect or approved hardware setting.
  Before accepting a full frame, reconcile actual HADR, transfer extent, stride
  and cache handoff on target.
  See the [source audit](../audits/native-camera-csi-isp-boundary.md#trm-derived-csi-bridge-and-frame-size-candidate)
  and [evidence](EVIDENCE.md#pinned-csiisp-source-geometry-review--2026-12-12).

  **Current TRM confirmation (2026-12-12):** official ESP32-P4 TRM v1.0
  §39.7.2 p2155 confirms HADR is measured in 64-bit units; register 7.10
  p805 confirms `BLOCK_TS` is source-width transfer count minus one. The prior
  1280x720 RGB565 geometry candidate is unchanged, still DESIGN-only, and has
  no accepted extent/stride/cache validation. See the
  [v1.0 reconciliation](../audits/native-camera-csi-isp-boundary.md#current-official-trm-v10-follow-up-2026-12-12)
  and [evidence](EVIDENCE.md#current-esp32-p4-trm-v10-camera-procedure-reconciliation--2026-12-12).

  **2026-12-16 active-path follow-up:** CSI/ISP/DMA ran on the Tab5, but
  `STATUS0` was one 64-bit item short of the RGB565 capacity and the bridge
  retained depth 961. This does not validate extent, stride, cache publication,
  or safe teardown; UQ-031 remains open.
- [ ] **UQ-008 (Tab5 Peripheral Power & Reset Sequencing):** Exact `PI4IOE5V6408` I2C0 (GPIO31/GPIO32) expander I2C addresses and bit masks for LCD backlight, MIPI-DSI bridge (`ILI9881C` / `ST7123`), touch (`GT911` / `ST7123`), audio (`ES8388` / `ES7210`), and SD card slot power rails.
- [ ] **SDMMC native bring-up and media safety:** Verify Tab5 slot power routing,
  physical LDO4 voltage and cold power-on sequence, runtime ownership, and
  DMA/cache requirements. The boot-only RAM diagnostic completed `ACMD41`,
  obtained CID/RCA/CSD, selected the card and observed transfer-ready status.
  `CMD17` reported command/data completion without controller error bits, but
  128 PIO reads returned all zeroes and FIFO status remained non-empty (final
  count 128). A follow-up lowered RX_WMARK from 511 to 0 and observed RXDR,
  then acknowledged RXDR as W1C; reads remained zero and FIFO_COUNT was still
  inconsistent. `CTRL=0`, `BMOD=0`, `TCBCNT=0x200`, and `TBBCNT=0` were also
  captured, but do not explain the FIFO behavior. No sector was accepted or
  compared to an independent reference. A later RAM-only probe left RX_WMARK
  unchanged, masked interrupts, waited for DATA_OVER, then read all 128 words;
  they were still zero and FIFO_COUNT remained 128. Disassembly confirms the
  32-bit load targets `SDHOST_BASE+0x200`, so neither early reads nor an
  incorrect generated FIFO address explains the failure. The TRM-required
  `CARDTHRCTL` configuration was also explicitly set to zero; its value was
  already zero before the write and the failure was unchanged. Native read
  support is not established as a production driver. A later RAM-only
  IDMAC probe returned LBA 0 twice, LBA 1, and partition-start LBA 32768 twice.
  Ownership returned and `RI|NIS`/`DATA_OVER` were observed; LBA 32768 returned
  a FAT32 boot sector consistent with the MBR partition entry and repeated
  byte-for-byte. The strict runner accepted the known capacity. A subsequent
  probe checked both transfer counts at 512, read the FAT32 backup boot sector
  at LBA 32774 and matched all 512 bytes to the earlier primary-sector capture.
  Two CMD17 reads at LBA 32768 then 32774 have now also passed in one boot,
  with each transfer's 512-byte counters checked and both payloads identical.
  This was media redundancy through the same native path. A subsequent
  auxiliary Arduino/ESP-IDF firmware read LBAs 0, 1, 32768 and 32774 without
  mounting a filesystem; all 2048 bytes matched the validated native captures.
  Software-independent comparison is now established for those four LBAs,
  but another physical controller, broader coverage and removal/error handling
  remain untested. A boot-only MaiaRTOS CMD24 test later selected FAT32 cluster
  97, confirmed it was free in both mirrored FATs, compared the original sector
  at LBA 69318, wrote/read a temporary pattern, then restored and re-read the
  original 512 bytes successfully. This does not establish a general write
  driver; multi-block, runtime ownership, errors/removal and integration remain
  open. The auxiliary runtime is not linked into MaiaRTOS. See captures in
  `../../../maia-rtos-recovery/native-sdmmc-block0-idmac-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-block0-idmac-repeat-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-lba1-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-lba32768-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-fat32-backup-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-counts-lba0-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-vendor-reference-20261120/`,
  `../../../maia-rtos-recovery/native-sdmmc-block0-dto-drain-20261120/` and
  `../../../maia-rtos-recovery/native-sdmmc-block0-cardthrctl-20261120/`.
  The diagnostic only accepts
  inherited VO4 enabled in bypass, does not measure voltage, and forces card
  presence. CSD decoding and address checks remain host-tested. The owner
  confirmed the microSD is test media; do not format it. The one-block native
  CMD24 prototype was physically tested in a free cluster with byte-for-byte
  restoration. FatFs create/update/read/remove was later qualified on the
  device. MaiaVFS `/sd` files, directory enumeration and native shell/Newlib
  integration are now host- and Tab5-tested; the owner approved the shell-only
  LCD POC. Two-worker MaiaVFS stress and one-shot diskio write/read error
  recovery also passed on Tab5. A synced 512-byte file was then reread and
  compared after a clean warm reset; the app-region backup was restored and
  verified. The injected errors do not test physical transport faults, media
  removal or power-loss recovery, which remain untested, as does cold-boot
  qualification and complete POSIX support. The owner cannot remove the SD
  card with the keyboard installed, so physical removal is outside the
  current plan. Host MMIO and block-device mocks cover runtime timeouts and
  their error propagation separately, without proving physical removal or
  automatic recovery. See the latest storage section in `EVIDENCE.md`.
  The auxiliary test's full 16 MiB flash backup was read twice and verified;
  restoration matched all bytes before reboot. RTS reset did not resume the
  legacy firmware in that test; the official esptool watchdog reset did, and
  the owner confirmed desktop/keyboard recovery. Do not assume an RTS reset
  alone proves that the preserved application resumed.
- [x] **UQ-009 (Toolchain Installation & Verification — RESOLVED):** Verified `riscv32-esp-elf-gcc` (`esp-14.2.0_20241119`, `14.2.0`, SHA-256 `2bc6b93e97fbe3b5662655bafab65377a84c2850fff1f2abda97abeb91f5690b`) and `esptool.py` (`v4.12.0`, SHA-256 `8ec1e4d5736e97248bc0eac713d94fba5a002b725d74d9d4c850d570e50ded5a`) in `/Users/roberto/.espressif` and configured `cmake/toolchains/riscv32-esp32p4-elf.cmake`.
- [x] **UQ-010 (Hardware Recovery Path — RESOLVED):** Verified non-destructive RAM execution (`esptool.py load_ram`) and automatic USB-Serial/JTAG reset (`default_reset`) on `/dev/cu.usbmodem1301`, plus early watchdog disarm (`TIMG0_WDT`, `TIMG1_WDT`, `LP_WDT`, `SWD`) in `soc/espressif/esp32p4/soc_early_init.c`.
- [ ] **C6 STA RX data-path verification:** The configured esp-hosted-mcu 1.4.0 component pins commit `6040085eefe908de68fcd3438bf10b8ecd6de0c6`; its interface enum has `ESP_INVALID_IF=0` and `ESP_STA_IF=1`, and the slave copies that value into the SDIO packet header. The previous scan/event smoke tests left STA disconnected and did not capture a data frame. After a real STA association, capture one RX frame and verify `if_type=1` and the complete L2 packet format before feeding the lwIP netif. See [EVIDENCE.md](EVIDENCE.md#c6-sta-rx-interface-reference--2026-12-03).

- [ ] **UQ-011 (Native display parity):** Legacy boot selects ST7121 from touch firmware1; safe reset-release rule and active requested timings are documented in `../audits/display-baseline-audit.md`. Independently verify native bounded I2C identification/timebase, LDO/calibration, reset stages, cold PSRAM initialization, DMA-visible allocation/reservations, cache publication, refresh ownership and initialization failures. Native display remains NOT RUN in this audit; do not reuse fixed bands overlapping the diagnostic ROM-reserved interval.

- [ ] **UQ-012 (Native system-I2C runtime/cold-state contract):** Boot-exclusive GPIO/SYSTIMER transport and warm-reset status4/firmware1 reads are HARDWARE-TESTED, LIMITED; see `../audits/native-touch-identify.md`. Define runtime owner/locking and timer snapshot serialization before task use; prove cold supply/reset readiness and checked bit-preserving expander writes separately. Physical held-line and frozen-timebase tests are NOT RUN. Read-only identification at Idle is device-tested, not permission for arbitrary display commands or a complete ST7121 electrical specification.

- [ ] **UQ-013 (Native board reset sequence):** M5Unified PI4IO configuration model port and bounded8-bit-pointer I2C are verified for boot-only config reads and same-value OUT05 writes on both banks; see `../audits/native-expander-port.md`. Superseding checkpoint: `../audits/native-panel-reset.md` validates warm-boot P4/P5 register sequence, safe LCD direction/pull-up configuration and post-reset touch firmware1. Intermediate/failure states are host-tested. Physical waveform/voltage and cold supply sequencing remain open before a full display claim; LDO/DSI/PSRAM/DMA are separate gates.

- [ ] **UQ-014 (Native VO3 acquisition and power behavior):** Read-only chip1.3/block0.3 trims and native2500mV planner are verified; `../audits/native-ldo3-calibration.md`. Actual codes13/3 match an already-enabled inherited rail; no native power-write/ownership proof. Follow-up `../audits/native-ldo3-acquire.md` implements boot reservation/conflict rejection/masked configure and sticky failures; active matching adoption is hardware-tested, off programming/failures host-tested. Physical off->on is pending consumer quiesce (UQ-015). Physical voltage/settling/current-load/cold-boot behavior remain unmeasured; protect other rails/PMU fields. Camera follow-up must use shared runtime VO3 ownership and must not independently acquire/release or cycle the DSI supply; see [CSI/ISP boundary](../audits/native-camera-csi-isp-boundary.md).

  The private host-only lease model now distinguishes persistent VO3/MIPI/GDMA
  claims from operation-scoped buffer/IRQ claims. It shows that ordinary LCD
  refresh stop cannot make VO3 available, but its explicit teardown flag is
  synthetic and the model is not connected to DSI or VO3 control. It does not
  establish runtime ownership or shared-rail behavior.

  The DSI owner trace confirms that the product display reserves VO3 during
  boot-time DSI setup, before the LCD service task exists. The native VO3 API is
  fixed until reset and has no release/refcount; the LCD stream stop does not
  change that reservation. Any shared runtime manager must include this earlier
  display claim and hold it until a verified full teardown is implemented.
  Stopping refresh alone is not a camera VO3 handoff. See the [DSI owner trace](../audits/native-camera-csi-isp-boundary.md#native-dsi-runtime-owner-and-serialization-trace-2026-12-09).

  The proposed SoC boundary separates a pre-MMIO software reservation from the
  later physical LDO3 operation, whose current guards require MIPI clocks gated.
  This boundary does not prove voltage, permit rail cycling, or close UQ-014;
  see the [design contract](../audits/native-camera-csi-isp-boundary.md#proposed-soc-shared-resource-ownership-boundary--2026-12-10).

  Update 2026-12-10: the runtime SoC coordinator now reserves the display owner
  before native DSI/MIPI preparation and has no persistent release operation.
  It does not control VO3 or provide a camera claim; physical consumer ownership,
  teardown and rail behavior remain open. See the [implementation audit](../audits/native-camera-csi-isp-boundary.md#runtime-soc-owner-coordinator--2026-12-10).

- [ ] **UQ-015 (Inherited active MIPI/DMA state):** Native acquisition probe reads active MIPI clock enables after ROM load_ram: system0x0C0D5678, PHY0x2B3. RAM entry does not establish cold peripheral state or stopped DMA. Port ordered DSI/CSI/DMA quiesce with bounded failure/idle checks from primary SDK references before clearing clocks or toggling VO3. Do not reuse stale SDK object handles or infer native display initialization from a retained image. Native LDO active adoption is write-free; off->on hardware test remains pending this gate.

Follow-up to UQ-015: [native read-only MIPI state](../audits/native-mipi-state.md)
observes disabled DW-GDMA/global/channels, DSI host/bridge/DPI despite active
clocks on this ROM entry. CSI host skipped (bus gate off). This narrows the
unknown; it does not resolve ordered shutdown/AXI drain/PHY completion or justify
clock/power writes. No active-stream stop test has run.

Follow-up to UQ-015: [native VDMA stop](../audits/native-vdma-stop.md) uses TRM
v0.4 DMAC_CFG0 global EN completion (p349), with bounded channel-disable requests
and no clock/reset/abort writes. Target empty-controller arm/stop passes;
at that time active-transfer stop was HOST-TESTED only. Later owned-SRAM M2M
tests on channel0 and the camera-assigned channel1 passed on hardware; they do
not exercise CSI/peripheral traffic. PHY/bridge completion before clock gating
remains unverified. This does not establish the whole MIPI shutdown or retire
VO3/panel-reset guards.

Follow-up UQ-015: [active SRAM VDMA stop](../audits/native-vdma-transfer.md) now
hardware-tests channel0 single-block M2M: full32KiB copy, then genuine active
stop with1152B partial result, intact boundaries and stable post-stop memory.
Native memory/cache handling is fixture-specific (NOLOAD reservation/NC alias/
pinned ROM range operation), not a general allocator or PSRAM ownership solution.
DSI/CSI PHY/bridge stop, peripheral handshakes and clock/power gating remain open.

Follow-up UQ-015 (2026-12-19):
[camera-assigned channel stop](../audits/native-vdma-camera-channel-stop.md)
also hardware-tests Maia channel1 / DW-GDMA CH2 with active SRAM M2M. The
channel enable readback was set before the transfer witness; a disable request
produced the exact `CH_DISABLED` status in three polls and left a stable partial
prefix with guards/configuration restored. This does not start CSI/ISP or prove
the camera peripheral handshake, camera frame drain, live DSI coexistence or
PHY/bridge shutdown. UQ-015 remains open.

- [ ] **UQ-016 (Live MIPI/ISP shutdown vs boot parking):** current official
  ESP32-P4 TRM v1.0 §43.7.2 p2607 requires related VDMA channels disabled and
  observed disabled, then ISP reset and CSI-host reset. VDMA disable is
  asynchronous; `CH_DISABLED` follows the disable request and transfer drain
  (§7.5.7, pp789–790). Normal `DMA_TFR_DONE`/`BLOCK_TFR_DONE` completion is not
  the stop acknowledgement. The pinned software stop does not wait for
  `CH_DISABLED`, reset the CSI host, or explicitly clear `MIPI_DATA_EN` before
  ISP module clock-off. Shared ISP ownership/reset and live DSI/CSI/PHY drain
  remain open.

  **TRM stop/drain details reconciled (2026-12-14; DESIGN):** for a
  non-suspended channel, §7.5.7.2 says disable completes already-issued source
  AXI transfers, drains channel FIFO data to the destination, then raises
  `CH_DISABLED_INTSTAT` (subject to the TRM's partial-item caveat when
  `SRC_TR_WIDTH < DST_TR_WIDTH`); a suspended channel first requires
  `CH_SUSPENDED_INTSTAT`, then still requires `CH_DISABLED_INTSTAT`
  (§7.5.7.1). The P4 GDMA register definitions have no `FIFO_EMPTY` field,
  and the pinned LL says suspend does not guarantee current-transaction
  completion. Native design should request disable and wait boundedly for
  `CH_DISABLED_INTSTAT` plus disabled channel state; on timeout retain the
  channel/buffer in quarantine. The separate SRAM M2M channel tests do not
  implement or validate this integrated CSI/ISP procedure or its hardware
  timing. See the [source reconciliation](../audits/native-camera-csi-isp-boundary.md#trm-v10-reset-and-vdma-stopdrain-source-reconciliation--2026-12-14)
  and [evidence](EVIDENCE.md#trm-v10-csi-reset-and-vdma-stopdrain-reconciliation--2026-12-14).

  **Reset polarity resolved; combined placement open:** v1.0 p1162 says
  `RST_EN_CSI_BRG=1` is reset and `0` release; §39.7.1 p2154 specifies a
  `1`→`0` pulse, and integrated §39.7.5 p2156 refers to it. §43.7.1.1 p2607
  says `1` resets the Bridge/ISP but does not state where to release it in the
  combined sequence. This corrects the older v0.4 “release” wording.

  **Errata cross-check (2026-12-12):** official ESP32-P4 Series SoC Errata
  v1.6 (revision history dated 2026-12-11; summary Tables 3–4) lists no CSI/ISP
  reset correction. This does not resolve the TRM sequence. The integrated
  procedure does not specify whether to repeat, defer, or otherwise compose
  the §39.7.1 pulse with the later §43.7.1.1 reset assertion. Keep this
  question open; the software implementation does not resolve the TRM text.

  **LCD edit-lease safety note (2026-12-19):** the LCD service now has a
  host-tested abort path for a client edit lease. It returns healthy PSRAM
  ownership without scheduling a display swap and fails closed if the PSRAM
  window is already faulted. This does not implement or validate the required
  CSI/GDMA disable acknowledgement, reset order, or live camera teardown;
  UQ-016 remains open.

  **Parked access qualified (2026-12-12):** the bounded native port follows
  the pinned vendor driver for host reset release, bridge reset release and
  D-PHY configuration clock. It passed two Tab5 boots with continued LCD DMA.
  ISP is still in reset and CSI reception is off. This is separate from the
  integrated start/stop ambiguity; no vendor reply is needed to start the
  remaining port from the working reference. Active teardown remains open.
  [Hardware evidence](EVIDENCE.md#native-parked-csi-access-with-lcd-refresh--2026-12-12).

  **Current diagnostic source trace (2026-12-19):** after sensor stream-off,
  the RAW8 probe accepts a pre-existing terminal state (`DMA_DONE` without
  errors or `CH_DISABLED`) only with idle channel/ABORT state before a new
  disable request. If it requests disable, its bounded poll requires
  `CH_DISABLED` plus idle channel/ABORT
  state; a later `DMA_DONE` alone is not accepted. On timeout it returns before
  bridge disable or ISP stop/reset; after the terminal DMA condition it disables
  the bridge, then stops/resets the ISP. The shared gate is HOST-TESTED and the
  P4 product diagnostic builds, but this ordering has not been exercised with
  CSI camera traffic. It does not issue a CSI-host reset, establish active CSI
  drain, or close UQ-016/UQ-031. The outer diagnostic owner quarantines its MIPI
  claim after any capture attempt. See the
  [source trace](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19)
  and [host/hardware evidence](EVIDENCE.md#2026-12-19-bounded-camera-gdma-stop-gate-before-isp-teardown).

  **Limited active-stop hardware result (2026-12-19):** a separate owned-SRAM
  M2M test on camera-assigned DW-GDMA channel1 observed its active enable bit,
  requested disable and observed `CH_DISABLED` with a stable partial buffer.
  This validates only that channel's generic M2M stop path; it does not exercise
  the CSI-specific transfer, the ISP/CSI-host reset order or camera teardown.
  UQ-016 remains open. See the [test contract and capture](../audits/native-vdma-camera-channel-stop.md).

  **VDMA design selection:** CSI-specific §39.7.3 p2155 calls for linked-list
  mode; generic contiguous single-block mode is a separate procedure
  (§7.5.4.1 p783 / §7.7.4 p795). The design selects a one-entry CSI list with
  `SHADOWREG_OR_LLI_LAST=1` (§7.5.5 p786 / §7.7.3 pp794–795); if
  `CHn_SSTAT` and `CHn_DSTAT` write-back are off, the descriptor must not be in
  PSRAM (§7.5.5 p787), and its DMA-accessible internal region remains unverified.
  Pinned software still selects contiguous mode; this is a source difference,
  not a confirmed defect. v1.0 also requires waiting for host data/clock
  `STOPSTATE` before capture (§43.7.1.2 p2607); the pinned HAL/controller path
  has no explicit wait. The pinned ISP helper's input-gate-before-`ISP_EN`
  order differs from v1.0 §39.7.5.

  The private host-only model now distinguishes normal DMA completion from
  `CH_DISABLED` and quarantines ownership when acknowledgement is absent; it
  does not implement a bounded hardware wait or reset ordering. Next: port
  actual PHY/bridge setup, ISP and DMA from the pinned working path for a
  guarded single frame. Require measured write extent/cache handoff and
  observe `CH_DISABLED` separately before teardown/release. See the
  [lifecycle audit](../audits/native-camera-csi-isp-boundary.md#pinned-csiisp-lifecycle-audit-2026-12-12)
  and [official errata cross-check](../audits/native-camera-csi-isp-boundary.md#official-errata-cross-check-for-the-csiisp-reset-sequence--2026-12-12).
  [TRM evidence](EVIDENCE.md#current-esp32-p4-trm-v10-camera-procedure-reconciliation--2026-12-12)
  and [official errata cross-check](EVIDENCE.md#official-esp32-p4-errata-cross-check-for-csiisp-reset--2026-12-12).
  [Native boot reset parking](../audits/native-mipi-park.md) only accepts already-
  shutdown hosts/analog PHYs and inactive VDMA, with fresh checks and four digital
  control clears. Actual digital arm/park PASS; no live stream/analog shutdown
  test. CSI host clock was temporarily enabled for real inspection; no longer
  infer its reset state from unmeasured zeros. Verify boot ISP/consumer state
  before checked clock gating/power tests; do not relax existing VO3/reset guards.

  Camera follow-up: define runtime ownership for the shared VO3/MIPI/ISP and
  DW-GDMA channel/IRQ resources, including non-interference with the native DSI
  refresh and bounded active-stream teardown. Native display uses GDMA channel0;
  the boot-only `maia_esp32p4_vdma_stop_all` claims all four channels until reset.
  Partial (2026-12-10): the running LCD stream is now channel-0-local and masks
  only CSI/ISP CLKRST fields; the source-24 IRQ demultiplexes per channel
  (HOST-TESTED, product smoke only). Two simultaneous channels and the camera
  channel/handshake are unverified on hardware.
  Partial (2026-12-10): the SoC coordinator now models VO3/2500 mV as shared and
  DSI/CSI/ISP/MIPI clock-reset/GDMA channel0 as exclusive; the display settles to
  VO3/DSI/GDMA0 after boot setup. Runtime camera-channel availability, IRQ
  attachment, live teardown and release remain open; see
  [per-resource ownership](../audits/native-camera-csi-isp-boundary.md#per-resource-ownership-and-display-settle--2026-12-10).
  Pinned SDK handshake values DSI0/CSI1/ISP2 are not channel availability or
  runtime allocation. Do not invoke the boot park/gate/stop primitives as a
  camera runtime lifecycle. See [CSI/ISP boundary](../audits/native-camera-csi-isp-boundary.md)
  and [MIPI resource observations](../audits/native-mipi-state.md).
  Partial (2026-12-11): native owner policy reserves zero-based GDMA channel 1
  for camera after read-only scheduled-core0 verification of CSI/ISP reset/clock
  fields and channel-idle state. The pinned Espressif register definition for
  `DMAC_CH2_INTSIGNAL_ENABLE0_REG` (`+0x290`) marks all writable fields with
  reset default 1; the observed `0xFFFFFFFF` matches that state. The preflight
  now accepts either all writable signal bits at their documented default or
  all writable signal bits masked, and refuses mixed configurations. The source
  or stage that last left the default pattern cannot be attributed and is not
  evidence of an active channel owner.
  An opt-in product preflight after native LCD/touch ready returned
  `claim=0 cancel=0 core=0 reason=0x00000000 ch1_signal=0xFFFFFFFF`; the
  diagnostic marker followed with `effect=not-started`. The read-only path did
  not write MMIO, attach IRQ, transfer DMA, or activate CSI/ISP. App restoration
  was verified. This qualifies only the observed parked state under the native
  coordinator; external-producer quiescence, channel/IRQ availability under
  other owners, two-channel operation, live teardown and camera/display
  coexistence remain open.
  Update (2026-12-11): Tab5 attach/detach was tested on channel1 via active
  shared CLIC route `0x12`, masking/restoring only writable signal bits while
  channel state and pending status were idle; callback count remained zero.
  Host tests exercise a synthetic pending CH1 status and confirm detach refuses
  until it is serviced. A real CH1 pending hardware event and its CLIC delivery
  remain untested; no DMA event was generated. External-producer quiescence
  and camera/display coexistence remain open. The SDK's automatic first-free
  allocation is software policy evidence, not proof of general target channel
  availability or CSI handshake routing. See the
  [preflight evidence](EVIDENCE.md#camera-dma-channel-reservation-and-parked-state-preflight--2026-12-11)
  and [IRQ evidence](EVIDENCE.md#channel-1-dw-gdma-irq-attachdetach--2026-12-11).
  Update (latest captured run, runner artifact `20261212-06`): a bounded
  256-byte SRAM M2M transfer on DW-GDMA CH2 produced a real `DMA_TFR_DONE`
  status and one callback on CLIC route `0x12`, while the LCD channel was active.
  This proves the fixture's physical completion path only. It does not prove a
  CSI camera handshake, general channel availability, external-producer
  quiescence, continuous coexistence, or frame capture; the owner is quarantined
  until reset. See the [M2M/IRQ evidence](EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06).
  Source audit (2026-12-12): CSI handshake ID 1 is a peripheral ID, not the
  native zero-based channel 1 / hardware CH2 allocation. The TRM now gives a
  source-derived HADR/transfer-size candidate, but the pinned LL's direct pixel
  assignment and input-BPP sizing remain different and are not hardware
  validated. The M2M event is not evidence for the CSI handshake, HADR or frame
  extent; do not enable CSI/ISP until the live stop/drain contract is also
  source-grounded. See the [source audit](../audits/native-camera-csi-isp-boundary.md#trm-derived-csi-bridge-and-frame-size-candidate).
  The kernel task-to-task notification path is tested, but cross-core ISR
  contention remains unqualified. Before production camera interrupts are
  enabled, qualify the intended same-core ownership/notification path under
  its real workload or qualify an alternative.

  The host-only camera lease fixture now models persistent VO3/MIPI/GDMA
  claims separately from operation-scoped framebuffer/IRQ claims. A synthetic
  clean LCD refresh stop releases only the latter; camera acquisition remains
  `BUSY`. A caller-supplied verified-teardown assertion is needed to release
  the synthetic persistent claim, but this is not hardware evidence. The
  fixture does not select a GDMA channel or IRQ source, integrate with live
  DSI, prove compatibility, or qualify teardown; runtime ownership and
  hardware coexistence remain open.

  The source trace now identifies the display's two lifetimes: VO3/MIPI and the
  staged DSI GDMA configuration persist across `maia_lcd_output_request_stop()`
  and clean `maia_lcd_async_stop()`; the framebuffer/PSRAM claim and IRQ route
  are released after checked cleanup. `dpi_dma_state` remains `OWNED` for warm
  reuse. DSI context checks only hart0/interrupts-off and are not cross-core
  serialization. There is no verified runtime DSI close or DSI-to-CSI handoff.
  The SoC owner coordinator now serializes the persistent display claim before
  setup, but does not establish channel/IRQ availability or hardware
  coexistence. See the [DSI owner trace](../audits/native-camera-csi-isp-boundary.md#native-dsi-runtime-owner-and-serialization-trace-2026-12-09)
  and [coordinator audit](../audits/native-camera-csi-isp-boundary.md#runtime-soc-owner-coordinator--2026-12-10).

Follow-up UQ-015/UQ-016: [native reset-state clock gate](../audits/native-mipi-gate.md)
PASS holds shared ISP/CSI/DSI resets and clears all guarded MIPI clocks after native
park/VDMA guards. Actual ISP clock is on, but source/input controls are disconnected
(CNTL40002442/CAM4); no clock-on=idle inference. ISP function clock remains on with
reset held. No MIPI/ISP reads after reset/gating. Live-stream/shared runtime ownership,
internal/electrical reset/analog settling and PSRAM remain open. Existing VO3/reset
guards were not bypassed; compose only the verified boot path for subsequent tests.

The proposed [SoC ownership boundary](../audits/native-camera-csi-isp-boundary.md#proposed-soc-shared-resource-ownership-boundary--2026-12-10)
is now represented by a private host-only state model. Its tests cover
pre-effect claims, persistent conflict, and quarantine. It does not implement
runtime ownership or an SMP lock, verify full teardown, or resolve this
question. No CSI activation is authorized.

Follow-up UQ-014/UQ-015/UQ-016: [guarded VO3 cycle](../audits/native-vo3-cycle.md)
now passes actual off-control/native non-adopting acquire on Tab5 after verified
park/gate. This closes only the previously pending enable-path hardware test.
No voltage/discharge/stabilization/load measurement; matching analog/source
steps were no-ops. Cold DSI/PHY/panel/PSRAM and live stream shutdown remain open.
Inherited CSI bus/config clocks and reset bits vary after warm entry; establish
all access/reset prerequisites before reads. An earlier preparation faulted on
CSI RESETN before VO3 writes. Final guarded CSI reset/clock preparation and native
trap vector pass, preserving unrelated ISP reset. Do not assume cold defaults or
claim reset restores every unused peripheral; desktop recovery is functional proof.

Follow-up UQ-014/UQ-015/UQ-016: [native DSI config access](../audits/native-dsi-access.md)
now enables only DSI register/config clocks and releases only DSI bridge reset after
held-reset/gated MIPI and guarded VO3 acquisition. Actual shutdown controls verified;
STATUS1528 is not treated as lane/PLL readiness while PHY reset/shutdown is active.
Need native clock-provider/reference source and verified frequency before PHY PLL,
then bounded lock/stop waits, panel commands and framebuffer/PSRAM. No inference of
cold/native display success or electrical settling from readable host registers.

Follow-up UQ-014/UQ-015/UQ-016: [native DSI reference](../audits/native-dsi-reference.md)
passes actual reference-gate enable under unchanged matching inherited SPLL divider24
and source0/provider on. Nominal20MHz is computed, not measured; LP gate bits do
not establish PLL lock/stability, which remains a caller boot prerequisite. Cold
SPLL startup/power/calibration and actual nonzero source switching are unproven on
target. Mux supplies both config/reference: new native path gates config around
source changes and avoids DSI reads while off (host-tested branch). Next PHY PLL/
test-port programming, bounded lock/lane waits; no full display/PSRAM proof yet.

Follow-up UQ-014/UQ-015/UQ-016: [native PHY960](../audits/native-dsi-phy.md) now
programs actual two-lane PLL/test interface and observes lock+clock/data0/data1 stop
on Tab5 (STATUS15BD,7 bounded observations,16 stable later samples). This closes
only boot PHY bring-up at modeled960Mbps/reference20MHz; not physical frequency,
signal integrity, all rates, cold SPLL startup or runtime teardown. No packet/HS/
video request or panel initialization yet. Next command-mode clocks/timing/bounded
LP FIFO transfer, then panel DCS/video/framebuffer/PSRAM. Desktop remains baseline.

Follow-up UQ-014/UQ-015/UQ-016: [native command-host config](../audits/native-dsi-command.md)
now sets/checks actual command mode, dividers and timing on Tab5 with locked/stopped
PHY and idle generic FIFOs. No packet sent; successful setup does not prove panel
acceptance or bounded response. Counts0 disable hardware timeouts; future transfer
API must provide bounded software completion/errors, LP/VC selection and explicit
ACK/read policy. Next native LP short writes, then panel reset/DCS startup and
video/framebuffer/PSRAM. Nominal clock arithmetic remains unmeasured physically.

Follow-up UQ-014/UQ-015/UQ-016: [native LP DCS short transport](../audits/native-dsi-short.md)
now attempts16 actual VC0 NOPs with busy witnessed, bounded drain/stop and zero
observed errors on Tab5. No ACK requested: this does not establish panel receipt,
read response or display initialization. Header publication has no safe readback;
fast completion and silently ignored store can look alike without stronger evidence.
Error status reads may consume latches; sole-owner OR accumulation/sticky failure
prevents blind clear-and-retry. Next long payload path then panel-specific startup;
read/BTA/ACK policy, cold panel identity/reset integration and physical waveforms
remain unverified. Do not infer successful panel configuration from host FIFO idle.

Follow-up UQ-014/UQ-015/UQ-016: [native long transport](../audits/native-dsi-long.md)
now stages one actual NOP word then WC1/DCS39 header on Tab5, records busy and
requires front+internal buffers empty. First10015 observation motivated stronger
F007F=50015 completion; final retest passes, no ACK/panel reception inferred.
Multiword/lengths2..64 remain host-tested only;64 is policy, not FIFO capacity.

- [ ] Verify generic interface/internal payload FIFO depths and maximum safe
  pre-header staging for this chip revision from primary documentation and a
  separately scoped target fixture. Never infer capacity from full/empty flags,
  silently split DCS payloads or import SDK's unbounded prefill waits. Current
  full-before-complete request times out/poisons shared transport before header.
- [ ] Add bounded BTA/read response handling and establish panel identity/response
  before panel-specific reset/DCS startup and full video/framebuffer/PSRAM claims.

Follow-up UQ-014/UQ-015/UQ-016: [bounded RDDID/BTA](../audits/native-dsi-read.md)
API is HOST-TESTED, but two target loads reject ST0bit20 DPHY_ERRORS_4 at stage6
with RX data ready (FIFO50005), PHY15BD, no RX pop. The panel ID is UNREAD.
- [ ] Verify bit20 meaning and latch semantics specifically for ESP32-P4 rev1.3.
  Another vendor's identically named bit suggests Lane0 LP1 contention only; this
  is not P4 evidence. No DSI entry found in consulted Espressif errata summary.
- [ ] Distinguish BTA/turnaround configuration, retained panel state and electrical
  conditions from historical/consuming error latches. Preserve captures; do not
  mask/clear/ignore flags to make a success. No blind FIFO drain or retry.
- [ ] Verify four bounded error-free RDDID responses and host-control restoration
  on target before closing read gate. MRPS3/one FIFO word does not prove exact
  response length or model. Earlier short/long evidence remains host-completion
  evidence only. Panel startup/video/framebuffer/PSRAM still pending.

Follow-up UQ-014/UQ-015/UQ-016: [escape divider correction](../audits/native-dsi-bta-escape.md)
closes the bounded error-free response/restoration gate in the tested warm boot
conditions: two final loads/four responses each,00FBA080/errors0/preserved1.
Divider6->7 is the only functional setting change, based on official rounded
18MHz-target policy. No error flag ignored. Physical mechanism/P4 error20 detailed
meaning remain open; no scope/frequency measurement. Exact RX length/model cannot
be inferred from the stripped FIFO word. Next native quiet reset plus verified
variant-specific DCS startup; video/framebuffer/PSRAM/cold power remain pending.

Follow-up UQ-014/UQ-015/UQ-016: [quiet reset+DSI](../audits/native-dsi-reset.md)
now proves warm-entry reset under native MIPI gate+VO3, touch recovery and bounded
error-free responses afterwards (two final loads). Older standalone reset evidence
remains historically qualified. No cold supplies/pulse-voltage/native pixels claim.
Observed touch firmware1 selects ST7121 in preserved working BSP; firmware3 selects
ST7123. Audit the selected ST7121 startup table/driver provenance before vendor
commands; never substitute the ST7123 custom table or guess from DSI raw response.
Next bounded startup/delays, then video/framebuffer/PSRAM. Full desktop still legacy.

Follow-up UQ-014/UQ-015/UQ-016: [ST7121 program](../audits/native-st7121-program.md)
now sends the selected board recipe natively after quiet reset, including actual
61byte long packet; two final loads/all31 commands+1150ms waits+postRDDID pass.
First90015 refusal showed internal full is not generic-interface no-space: pinned
SDK uses front fullbit3. Completion still requires both buffer levels empty. Max
FIFO capacity/other lengths remain unproven. Opaque recipe bytes retain original
source semantics/lengths/delays; no undocumented register meaning fabricated.
- [ ] Read bounded panel state/configuration to prove effects of sleep-out/display
  commands, rather than infer them from host drain or unchanged RDDID.
- [ ] Native DPI video/framebuffer/PSRAM/cold startup still pending; no native
  desktop equivalence. Firmware1->ST7121 selection stays BSP policy.

Follow-up UQ-014/UQ-015/UQ-016: [RDDPM power readback](../audits/native-panel-power.md)
closes the limited sleep/display-state evidence gate: two final loads/four stable
reads per phase,08->9C/bit4 SleepOut0->1/bit2 DisplayOn0->1 after native program.
No register writes added by this read diagnostic, no assumed exact silicon suffix.
Color format/vendor-register/image output still unverified. Next audit matched
panel/DPI format, clock/timing and inactive DMA before video/framebuffer/PSRAM.
Cold power/full native desktop remain pending. No exact RX framing/length proof.

Follow-up UQ-014/UQ-015/UQ-016: [inactive DPI stage](../audits/native-dpi-stage.md)
now verifies19 host/bridge format/timing words with DMA/output/clock inactive on
two loads, retaining bounded panel-power reads. BSPrequest70MHz produces modeled
80MHz via pinnedPLL240/div3; use actual divider arithmetic when computing timing.
This is not running-clock or active-video proof. Pending before activation:
- [ ] Verify panel-format/readback contract against working host RGB565; do not
  infer transport format from lcd_dev_config.bits_per_pixel24 alone.
- [ ] Verify PLL240 source/provider readiness and enable DPI clock under inactive
  bridge/output/DMA; current route223 was already matching (switch host-only).
- [ ] Establish configuration update/latch, active video/ACK policy, DMA/memory/
  cache/framebuffer/PSRAM and actual pixels; do not treat staged readback as output.

Follow-up UQ-014/UQ-015/UQ-016: [format and clock](../audits/native-dpi-clock.md)
now reads initial00, selects3A55 via M5GFX-supported policy, verifies DBI color05,
enables DPI gate under private staged claim, and retains color05/power9C after it
(two final loads). Source/provider logical gates checked; no physical clock measure
or cold PLL startup. Actual provider240 was alreadyon; enable-off branch host-only.
- [ ] Verify actual wire format/pixels with guarded native test pattern: reported
  DBI16bpp does not establish pixel packet acceptance. ExactP suffix unknown;
  supplierP datatype table lists24-bit, while working BSP/M5GFX useRGB565.
- [ ] Establish latch/output/ACK strategy while DMA inactive, then memory/cache/
  framebuffer/PSRAM. No register-only visual claim. Full desktop remains legacy.

### Host-generated bars visible; bridge path remains unproven — 2026-11-14

Owner confirmed stable vertical bars after the native RAM test explicitly drove
GPIO22 HIGH. First attempt without illumination was black despite correct host
controls. See [pattern audit](../audits/native-dpi-pattern.md). Host VPG bypasses
bridge; next verify guarded config latch with bridge/output/DMA inactive, then
owned SRAM DMA-fed pixels. Backlight fixture is temporary DC HIGH, not production
PWM. Wire RGB565 from framebuffer, PSRAM, cold clocks and full native desktop
remain separate gates. No measured frequency/color accuracy claim.

Orientation acceptance: owner saw horizontal bars. Production software selects
LV_DISPLAY_ROTATION_90; validate physical direction and input mapping with an
asymmetric labeled native framebuffer pattern before desktop acceptance. Do not
replace panel720x1280 timings with logical1280x720 solely to rotate the UI.

### Bridge update requested; live application and DMA-fed pixels pending — 2026-11-14

[Native bridge preparation](../audits/native-dpi-bridge.md) verifies EN1 with
output/DMA off and continuing power9C replies. DPI_UPDATE+44 is WT: publication has
no readable completion ACK and a dropped trigger cannot be detected here. Verify
live timing/pixel path by actual transfer later. First specify source memory,
cache/DMA ownership, descriptors and bridge flow controls; stage inactive first.
Full720x1280 RGB565 frame1,843,200bytes exceeds the tested RAM-image window. Do not
assume PSRAM or unverified SRAM. Consider verified region capacity or a documented
repeating source. Preserve logical1280x720 rotation/input contract and horizontal
bar observation. Full native desktop/cold PLL/POSIX remain pending.

### Finite repeated-tile descriptors built; fetch/flow still pending — 2026-11-15

[Tile/list audit](../audits/native-dpi-dma-tile.md) verifies CPU-only construction
and readback in owned SRAM. Next stage channel/LLP/peripheral handshakes/bridge
flow controls inactive, then actual fetch, finite stop and visible pixels. Confirm
engine valid/LAST/LLP termination semantics despite SDK marker-helper shadow-only
comment versus its use in DPI linked-list setup. Address destination50105000.
No engine has accessed the tile/list; writeback/lifetime/stop/cache ownership must
be established before enabling. Full framebuffer/PSRAM/rotation/input/native apps
remain separate. No source/header/runtime FreeRTOS dependency introduced.

### Channel staging verified; solid transfer and optional-register behavior open — 2026-11-15

[Stage audit](../audits/native-dpi-dma-stage.md): reading50081148 optional destination
status address causes load fault on this device; source/destination status-address
registers excluded and fetch/writeback disabled. Explain SDK RW versus silicon
behavior separately; no need to access these unused optional registers now.
AWLEN requested16 reads15; final explicit15 verified, root cause/actual bus beats
unmeasured. Earlier tile LLI encoding with field16 is not an executed transfer.
Bridge count4bits cannot encode160 by SDK direct-count contract: initial channel
plan is one full-frame contiguous block with fixed8-byte source, no LLP. Do not
activate160LLIs directly. Next design guarded activation/update/underrun/completion
and early stop with source lifetime, then prove solid color pixels. PSRAM, bandwidth,
full framebuffer and production rotation/input remain independent gates.

### DMA frame complete; visual refresh and counter documentation open — 2026-11-15

[Frame audit](../audits/native-dpi-dma-frame.md): independent byte-verified8/64-bit
SRAM copies show raw completion counterN-1 on this board despite TRM/SDK count
wording. Explain revision/documentation applicability before generalizing. Display
accepts only activity + natural disable + DMA-done + exact qualified raw count +
FIFO drain/no latched errors; exposes normalized items separately. Single frame
completed/recovered, visible red unconfirmed. Next bounded refresh/color/underrun
qualification (existing discard threshold413 masks some startup-line reporting),
then full framebuffer/PSRAM and rotation/input acceptance. WT publication has no
ACK; dropped off-update/already-off disable may be unobservable. Source remains
immutable and one-shot claim consumed; continuous streaming not implemented.

### Solid red confirmed; spatial framebuffer acceptance next — 2026-11-15

[Bounded refresh](../audits/native-dpi-dma-refresh.md) now confirms stable red
visually after readiness handshake and400 individually completed/recovered frames.
No negative visual conclusion from the earlier brief test: user was not in front.
Remaining: owned finite SRAM pixel tile with source increment/spatial-color check,
then PSRAM/full framebuffer and native desktop/rotation-input. Diagnostic batch
uses boot exclusivity/IRQs off, not production scheduling or a continuous stream.
Prior counter documentation discrepancy, WT no-ACK and underrun threshold413
limits remain open. Do not activate unused160LLIs as one bridge frame.

### Fixed-source footprint and writable LLI lifecycle qualified in SRAM — 2026-11-15

[List audit](../audits/native-vdma-list.md): automatic ARLEN and source-fixed64bit
read8correct+24A5 per32byte group; explicit ARLEN_EN1/field0 yields exact8-byte
repetition on this board. Do not assume source-fixed alone limits memory footprint.
Earlier solid stage/image still automatic ARLEN; next display use must explicitly
qualify this source-length field/owned span. Existing red observation remains valid,
containing tile was owned and first many pixels red. LLI engine writes VALID0,
per-block count/completion even with SSTAT/DSTAT fetch0; maintain writable/exclusive
list and verify exact permitted writes before bounded rearm. General burst encoding
and hardware revision applicability remain open. Spatial pixels/PSRAM/full native
desktop still untested. Existing160-LLI bridge count limit unchanged.

### Five-block display accepted; incremental strip visual proof pending — 2026-11-15

[Spatial audit](../audits/native-dpi-dma-spatial.md) confirms400 finite frames,
five exact writable LLI completion records/rawE0FF/drain, no recorded errors,
source/tail/guards/recovery intact. Owner saw four large stable bands, did not
identify the narrow strip at the native display edge. Do not infer all incremental
pixels were visible. Next move marker toward center and increase thickness within
checked owned SRAM, preserving timing/native geometry/production rotation, then
fresh readiness/visual test. PSRAM/full framebuffer/native desktop and production
scheduler acceptance remain separate. Automatic-ARLEN legacy source footprint,
threshold413/WT no-ACK and counter documentation discrepancy remain open; spatial
profile explicitly constrains source ARLEN and uses only five finite descriptors.

### Central marker visually confirmed after clarification — 2026-11-15

[Central audit](../audits/native-dpi-dma-center.md): wider32-row marker at624–655,
400 finite frames, source/tail/guards/LLIs/cleanup all PASS. Owner first chose fault/
other and described small pieces; after explaining expected32x180colored segments,
confirmed stable/aligned center. Preserve both answers, not a repaired defect.
Qualitative incremental marker accepted; no instrumented all-pixel/tear-free/
production rotation-input acceptance. Next audit native PSRAM initialization and
cache/DMA ownership for full framebuffer before any register writes. Actual full
framebuffer/PSRAM/native desktop remain pending. Existing WT no-ACK/threshold413/
counter-doc and legacy solid automatic-ARLEN footprint limitations remain.

### PSRAM route correction and next initialization gate — 2026-11-15

Supersedes Octal shorthand in UQ-001/UQ-007: current preserved sdkconfig and actual
boot select P4 HEX/X16, not S3 Octal. [Native state](../audits/native-psram-state.md)
observes stable RCC/VO2/27 whitelisted controller words, access gates on/CMD0 but
AXI requests off/read-write command0. Do not access assumed48100000, infer live
200MHz or reuse inherited allocation. Need native bounded HEX mode-register ID,
VO2 calibration/ownership, clock/mode/DQS/DLL/tuning and MMU/cache/owned memory
proof. No cold PSRAM/full framebuffer acceptance. [LCD/touch delivery plan](../plans/LCD_TOUCH_NATIVE.md)
is current priority; touch coordinates/events and shared-bus task ownership pending.

### Native HEX mode-register identity established, initialization still open — 2026-11-15

[Identity audit](../audits/native-psram-identity.md) reads inherited configured device
AP/32MiB/X16 with direct bounded4040 command-port reads and exact restore. Raw
MR0/1 8D30, MR2/3 A0DF, MR4 20, MR8 4B repeated. No cold/default-latency, PSRAM
array ownership or usable-memory inference. Need checked native VO2/clock/mode/
DQS/DLL/tuning, cache/MMU and owned memory tests before full framebuffer. ROM SPI
configuration helper reference has unbounded idle wait/mutable callback; native
path avoids it. Same-value config-store/restore ACK and a busy edge are not claimed.
LCD continuous service and touch coordinates/events remain delivery targets.

### Warm XTAL PSRAM clock qualified, array/cold startup open — 2026-11-15

[Clock audit](../audits/native-psram-clock.md) confirms repeated identity at
nominal20MHz with native clock change/restoration; no array or cold-init claim.
VO2 XPD is bit8, bit7 software-owner; earlier description corrected, actual
old40200180 was powered. Need native VO2 supply startup, device modes, DQS/DLL/
tuning and bounds-checked reserved physical array test. Nonzero calibration
matching is not voltage measurement; no independent clock-edge/settling/bandwidth
measurement.20MHz diagnostic does not qualify full framebuffer throughput.
Cold power-up delay/reset protocol and missing-calibration fallback still require
primary evidence. Preserve known modes; do not invent reset opcodes or delays.

### Ported PSRAM data path: X8 succeeds; X16 raw-byte assumption refused — 2026-11-15

[Array audit](../audits/native-psram-array.md): native port of SDK64-byte chunk
algorithm passes four patterns across reserved4KiB after checked MR8 X8 switch;
original data/MR8 X16/clocks restored. InitialX16 raw byte-valued wire addresses
alias CA10, so old warm identity/clock success did not establish array addressing.
AP Memory rev1.2 p11 documents X16 word addressing and ignoredCA10; p16/p21 mode
access/switch protocol. Exact internal package PN not established by that family
reference. Do not use unqualified raw X16 offsets as linear byte addresses or
infer X16 upper-lane coverage. Need native power/startup, controller AXI/cache/
MMU, full memory capacity, high-speed/DQS and continuous framebuffer bandwidth.
No cold boot, mapped PSRAM capability/allocator or full-frame acceptance yet.


UQ-012 runtime checkpoint2026-11-16: native core0 try-ownership plus short UNIT0
capture exclusion and interruptible wire phases are now implemented. Two RAM
runs pass controller capabilities and295idle polls concurrent with101LCDframes
and real DMA/timer IRQs. [Touch input audit](../audits/native-touch-input.md).
Physical70byte contact reports, shared additional clients, bus teardown, held-wire/
frozen-timebase fault injection, cold-state and SMP remain open. Physical touch
readiness requested, test NOT RUN; do not equate idle polling with touch accuracy.


UQ-012 physical checkpoint2026-11-16: native70byte/full-slot reports under real
preemption now pass1148polls/826fresh reports with concurrent1211LCD DMAframes;
four-corner rotation/drag/release/visible cursor confirmed by owner. This resolves
the pending physical interaction/interruptible-report question for this warm
single-finger device. Additional clients, physical bus fault/recovery, cold state,
teardown, multi-master/SMP and full production integration remain open. See
[native touch acceptance](../audits/native-touch-input.md).


Native MPLL checkpoint2026-11-16: powered circuit native disable/enable/configure
now observes END0->END1 and passes subsequentPSRAM200MHz/DMA/LCD/input cycles.
[Evidence and two retained calibration refusals](../audits/native-mpll-initialize.md).
This removes reliance on an already-calibrated MPLL circuit, but supply/LDO2 and
PSRAM device modes remain warm prerequisites. Native PSRAM mode configuration,
cold supply/device boot, full capacity/margins and shared-clock clients remain open.


PSRAM mode checkpoint2026-11-16: native MR0/MR4/MR8 programming and original-profile
recovery pass alongside PSRAM200MHz/data/DMA/LCD. [Mode audit](../audits/native-psram-profile.md).
Physical entry was already the target profile; alternative/default fields only
host-tested. Native LDO2/supply/reset/power-on defaults remain unqualified before
claiming cold initialization; do not infer successful cold entry from readback.

VO2 checkpoint2026-11-16: [native calibrated supply configuration](../audits/native-psram-supply.md)
implements strict powered adoption and disabled-supply programming. Adoption and
downstream pipeline pass on Tab5; off-supply path is HOST-TESTED only. Before
any physical VO2 cycle, establish discharge/settling/device reset/power-on timing
from primary PSRAM/SoC documents and coordinate MPLL plus PSRAM consumer gates.
Digital XPD readback is not rail-off/ready evidence. No guessed delays, nominal
trim fallback, supply-off API or cold completion claim introduced.


Cold-start research2026-11-16: actual official5-sheet schematic visually confirms
ESP_LDO2 -> U1 pins72/59/67 and capacitive loading, separate flash LDO1. Product
Tab5.pdf is a17-page documentation export. SDK pmu_sleep.c documents consumer
stop before VO2 off, but supplies no discharge/settling specification for this
fitted AP32MiB HEX/SIP device. Generic Octal/AP256XXN timing must not substitute
for identified silicon. Need exact fitted memory electrical/reset requirements
or an applicable Espressif startup specification before physical supply cycling.
Native consumer park/resume/recalibration can be qualified with VO2 left on.


ROM-entry capture2026-11-16 now supplies a concrete VO2-off-enable state:
control40200000/analogA0000000, PERI C00C/core+PLL gates enabled, divider30103.
[Actual observation and limits](../audits/native-psram-boot-armed.md). Register
accessibility is not powered memory. Need native consumer gating/VO2 calibrated
enable/MPLL startup from this entry without weakening warm guards. This does
not establish rail voltage/discharge/device defaults or physical cold history.
No further operator button action pending; no arbitrary VO2-off pulse added.


Owner decision2026-11-16: manually synchronized power/button acceptance stays
NOT RUN; proceed without further chat-timing requests. [Native supply-to-mode
boot code](../audits/native-psram-native-boot.md) is now HOST-TESTED/NATIVE-BUILT:
calibrated VO2 enable, analog master preparation, MPLL400 calibration and target
200M/X16 modes. New target run remains NOT RUN, including electrical settling/
identity/data/DMA/LCD from this entry. No assumed physical defaults or invented
delays. Treat this as an explicit acceptance gap, not a blocker for continuing
remaining memory/drivers and not permission to weaken warm guards.

- [ ] **UQ-016 (ESP-IDF second-stage application image for native MaiaRTOS):**
  source-backed D/I window, 64 KiB alignment, descriptor placement and
  two-mapping segment requirements are now recorded in `EVIDENCE.md`; an
  installed v5.4.2 bootloader loaded both a minimal probe and a larger
  flash-mapped scheduler/two-task image. The latter passed 250 timer ticks and
  251 task switches; the original app was restored and the desktop returned.
  Probe-level boot/XIP compatibility is verified. Still open: product image
  and complete linker/heaps/services, true cold PSRAM startup and 10× cold
  repeated boot.

2026-11-19 follow-up: the native PSRAM initializer is now ordered before cache
bootstrap in the diagnostic. A warm-reset device run reached it and safely
returned `MAIA_PSRAM_BUSY` (`-5`, stage0, zero writes); it did not reach cache,
PSRAM data, DMA or LCD/touch. This is not a physical cold-start attempt and
does not identify the exact call-time guard. See the
[native PSRAM boot audit](../audits/native-psram-native-boot.md).

2026-11-20: the diagnostic now records the call-time snapshot and guard mask.
The warm-reset capture identified `VO2_ENABLED` and `DIVIDER_NOT_XTAL`
(`guards=0x500`, VO2 `0x40200180`, root1 `0x0000D00C`), with zero boot writes.
This explains the warm-state refusal only; it does not validate the required
cold-entry profile, electrical startup, PSRAM contents or the LCD/touch
pipeline. Keep the entry guards unchanged.

- [ ] **UQ-017 (Native SPI Flash KV qualification):** The Tab5 now passes
  functional read/set/erase/remove and reboot-persistence checks in the
  dedicated `0xC74000..0xC77FFF` region using the SRAM-resident ROM guard.
  `copilot_probe` was absent; the temporary `mkvp_221758` value was read back
  after reset, deleted, and confirmed absent after another reset. The runner
  restored and hash-verified the original app. Still open: single-core
  interrupt/tick latency and power-loss behavior; neither secure erase of the
  previous snapshot nor power-loss recovery is claimed. See the MaiaKV section
  in `EVIDENCE.md`.

- [x] **UQ-018 (Native MaiaScript compiler memory/complexity — resolved for the MaiaKV wrapper):** The original `import maia.kv` probe with `kv.contains`, `isError()`, and `42 + r.value()` compiled and returned 42 on a clean Tab5 image. The stall was caused by the L2 heap lacking a contiguous 8 KiB block when the assembly `stringstream` grew past 4 KiB, not by parser complexity or shell-stack exhaustion. A 49 KiB heap / 16 KiB shell-stack configuration passed the hardware probe; host compiler/AST tests and assembler tests passed. See the clean capture at `../../../maia-rtos-recovery/maia-kv-device-original-clean-heap49-20261122/`. Larger-module limits and broader resource qualification remain open; no PSRAM general-purpose-heap assumption is made.

- [ ] **UQ-019 (RX8130CE time initialization):** The read-only native driver
  reaches the physical RTC over the shared I2C bus, but the Tab5 returned
  `month=0x00` and weekday `0x0C` (multiple weekday bits), so the calendar is
  invalid; VLF is clear. Decide an authoritative time source/value before
  adding or invoking any RTC write path. No RTC registers were changed during
  the read probe; the original app was restored and hash-verified.

- [x] **UQ-020 — resolved by owner decision (2026-12-04):** follow ESP-IDF
  v5.4.2 application behavior: `LWIP_RAND` source is the ported `esp_random()`
  read path (`WDEV_RND_REG` + LP timer, no SAR ADC), classified
  pseudo-random and not for cryptographic keys. See
  [EVIDENCE.md](EVIDENCE.md#rng-nativo-portado-do-esp_random--2026-12-04).
  SAR-backed true entropy remains unqualified; the history below is retained.
  Update 2026-12-06: the owner authorized a SAR seed port for TLS only;
  `LWIP_RAND` is unchanged. Qualification is tracked in UQ-024.
  Original text:
  **UQ-020 (Native ESP32-P4 RNG entropy source):** Espressif's ESP-IDF
  v5.4.2 guide documents a P4 hardware RNG, but guarantees true random output
  only while the second-stage bootloader is active or while its SAR ADC entropy
  source is enabled. MaiaRTOS has no native RNG provider, and
  `network/lwip_port/include/lwipopts.h` does not define `LWIP_RAND`; do not
  infer continuous entropy from the hardware RNG's existence or use the
  ESP-IDF API/runtime. The v1.3 TRM RNG chapter refers ADC setup to Chapter 60,
  but Chapter 60 does not document the entropy route used by the pinned
  v5.4.2 `bootloader_random_esp32p4.c`. The source writes
  `ADC_XPD_SARx_FORCE=3`; the TRM lists only field values 0 and 1, but a later
  upstream ESP-IDF P4 helper explicitly maps 3 to "force power up" for
  `ADC_LL_POWER_SW_ON`. This clarifies Espressif's source intent, not the TRM's
  incomplete field description or hardware behavior on Tab5. The pinned source
  enables the ADC timer without a documented entropy-specific termination
  procedure; its `disable` function does not restore the timer or other changed
  state. The TRM also uses `PMU_PERIF_I2C_RST` in one HP procedure but
  `PMU_PERIF_I2C_RSTB` elsewhere, while the pinned register header defines
  `RSTB`. A later ESP-IDF P4 helper uses the same analog values and performs
  explicit cleanup, but does not explain the route electrically or restore a
  captured prior configuration. The later TRM v0.7 uses `RSTB` and documents
  `ADC_APB_ADC_EOF_NUM` termination, but it is not the v0.4 TRM used for the
  Tab5 v1.3 audit, and applicability to that silicon is unverified. Obtain
  revision-specific clarification for the route, reset, and timer behavior;
  do not apply the later manual or choose plausible values without confirming
  compatibility. The official ESP32-P4 Series SoC Errata v1.5 (2026-11-17)
  includes v1.3 in its affected-revision table but lists no ADC/RNG erratum;
  its I2C-308 item is about I2C slave non-FIFO reads, not analog REGI2C.
  Public ESP-IDF issue searches also returned no matching clarification. This
  does not specify the hardware procedure. Also, the v5.4.2 RNG guide says
  application startup normally has only pseudo-random output after disabling
  SAR entropy, while the v6.1.1 guide says the source is kept enabled by
  default; v6.1.1's own bootloader code calls `bootloader_random_disable()`
  and writes `ENT=0`. The v6.1.1 release lists v1.3 as supported, but no v6.1.1
  target run was performed. Treat this as a guide/source inconsistency, not
  proof of the chip's runtime state; keep UQ-020 open pending revision-specific
  clarification and target evidence.
  The current general ESP32-P4 TRM v1.0 (2026-11-16) documents `RSTB` and
  `ADC_APB_ADC_EOF_NUM`, but not the ESP-IDF entropy-route fields. The v3.x
  User Guide v1.1 says a separate RNG module was added in v3.x; the v1.3
  datasheet v1.2 confirms TRNG presence without documenting its setup. Do not
  assume the later general-TRM procedures apply to v1.3; obtain explicit
  vendor clarification for v1.3 before changing or testing the route.
  Two RAM-only Tab5 snapshots found all three RNG/ADC gates open, but do not
  establish analog routing, ADC ownership, entropy, or product/cold-boot state.
  Before implementation, define shared analog-bus and exclusive ADC ownership,
  bounded conversion waits, snapshots/restoration of every changed state on
  both success and failure, and the RNG data-read rate. Statistical tests alone
  do not establish a true-random source. Keep `LWIP_RAND`, DHCP, and DNS
  disabled until this is resolved. See the source-backed notes in
  [EVIDENCE.md](EVIDENCE.md#esp32-p4-rng-source-research--2026-12-04).

- [x] **UQ-021 (Tab5 PI4IOE5V6408 @0x43 P0 antenna-switch polarity):** The
  M5Stack BSP `bsp_set_ext_antenna_enable(true)` sets P0, and the reference
  app calls it before Wi-Fi connect; the native port does the same. Which
  level selects which RF path is not documented in a primary source.
  Closed 2026-12-04 by owner decision: the owner states this device has no
  external antenna, so no antenna choice will be exposed and the native port
  keeps the reference setting, which associated on hardware
  (`MONTEIRO_GSM BAHIA 2.4G`). The pin's exact electrical function remains
  unverified against a schematic; reopen only if an antenna option is added.

- [ ] **UQ-022 (STA 4-way-handshake timeout on owner test AP):** Native
  ESP-Hosted STA connect to SSID `Monteiro` (WPA2 mesh, ch 4) ends with
  `reason=15` even at -54 dBm with verified SSID/password on the C6, and the
  reference ESP-IDF/ESP-Hosted firmware did not log `connected`/`got IP` in a
  GUI connect capture either. Separate AP-side causes (mesh, PMF/WPA3
  transition) from C6/RF by testing a simple WPA2 AP (e.g. phone hotspot)
  and, if needed, capturing the reference with a reconnect loop. See
  [EVIDENCE.md](EVIDENCE.md#sta-association-follow-up-antenna-switch-diagnostics-reference-capture--2026-12-04).
  Update: the same native image associated with `MONTEIRO_GSM BAHIA 2.4G`
  (WPA/WPA2), so the native transport/RPC path is not the cause; what remains
  open is specific to the `Monteiro` mesh (security/PMF negotiation or AP).

- [x] **UQ-023 (C6 SDIO IRQ delivery to P4):** Resolved on the Tab5 by enabling
  the SDHOST global interrupt output (`CTRL.INT_ENABLE`, bit 4) together with
  the C6 slot mask (bit 17). In the protected IRQ-only run, snapshots changed
  from `CTRL=0`/`INTMASK=0` to `CTRL=0x10`/`INTMASK=0x00020000`; counters showed
  2 callbacks, 1 acknowledged latch, 2 successful notifications, and 2 task
  wakes with no errors/timeouts. INIT arrived and `wifi scan` found 6 APs with
  periodic polling disabled; no fatal marker and original-app restoration
  verified. The run did not capture the electrical waveform with a logic
  analyzer. Keep the default 100 ms fallback until its separate removal is
  evaluated. See [gate fix and hardware evidence](EVIDENCE.md#gate-global-de-irq-do-sdhost-no-tab5--2026-12-06).

- [ ] **UQ-024 (qualification of the SAR seed ported from the bootloader):** The native
  port of `bootloader_random_enable/disable` (ESP-IDF v5.4.2) enables the route,
  collects 64 bytes and exactly restores the 10 registers captured on Tab5
  v1.3 (2 RAM loads, 4 collections; see
  [evidence](EVIDENCE.md#fonte-de-entropia-sar-adc-portada-do-bootloader-esp-idf--2026-12-06)).
  Still open: electrical meaning and safety of `ENT_VDD_GRP1`/
  `DTEST_VDD_GRP1` on v1.3 (absent from the TRM); min-entropy per byte and
  LP timer contribution; NIST SP 800-90B statistical assessment; cold boot,
  temperature and voltage; coexistence with other SAR ADC users. Until then,
  use the output only as a seed for a standardized DRBG, with the label
  `VENDOR_PROCEDURE_UNQUALIFIED`; do not claim certified entropy.
  Update 2026-12-06: the product now seeds the Mbed TLS CTR_DRBG with
  256 SAR bytes at boot ([evidence](EVIDENCE.md#drbg-de-entropia-mbed-tls-semeado-pelo-sar-no-produto--2026-12-06));
  the stuck/repeated source checks do not estimate min-entropy and do not
  close this question. Also open: a runtime reseed source that does not
  conflict with SAR/REGI2C/PSRAM MPLL.

- [ ] **UQ-025 (cause of the C6 SDIO IRQ rearm failure):** an earlier
  capture recorded `SDIO IRQ route lost` during the first SNTP call
  to a local fixture, without recording which check of
  `maia_esp32p4_sdio_irq_rearm()` failed. The possible refusals are a route state
  not owned, a divergent source map, a divergent CLIC configuration
  or an IE bit that does not stay enabled after the write. The opt-in trace, with
  default polling kept, was exercised on Tab5 for 300 s with association,
  SNTP and HTTPS: 2 callbacks and `rearm_err=0`; the failure did not reproduce. On
  2026-12-08 the exact local fixture (UDP 18123, four requests, reply only to the
  fourth) was repeated with the trace image: `controlled_pass=true`, without
  `rearm-failure` or `SDIO IRQ route lost`. The failure remains unreproduced and
  without an identified cause. If it occurs again, compare the map and CLIC control
  `armed`/`rearm-failure` snapshots; if there is no visible
  difference, instrument the specific reason in the HAL. Keep the default fallback
  until the failure is captured or there is sufficient evidence to remove it.
  [Evidence](EVIDENCE.md#diagnóstico-da-rota-irq-sdio-do-c6--2026-12-08).

- [ ] **UQ-026 (origin of the C6 RX errors observed during HTTP keep-alive):**
  in the 2026-12-08 acceptance, `wifi status` showed `frames rx 86 err 0` before
  the GETs and `frames rx 523 err 32` after the disconnect. Both HTTP
  responses passed and no `SDIO IRQ route lost` was observed, but there was no
  sample between the requests; it is not possible to locate when the errors
  occurred nor attribute them to HTTP or to the IRQ route. The host instrumentation and the
  P4 build passed, but two later protected trials did not get to
  open HTTP: Tab5 obtained DHCP, but ping and TCP to the fixture host expired
  on both port 18080 and 8080 (three trials). The only final snapshots
  were 379/0, 366/0 and 382/0 (frames/errors); they are not valid staged samples.
  The original application was restored in all of them. A fourth trial, with the Mac
  pinging Tab5 during the run, obtained the staged samples: 2 RX errors
  appeared between DHCP bound and the first ping, before HTTP; keep-alive GETs
  and the disconnect did not add errors. Pending: (a) identify the type of
  frame rejected in the post-association/DHCP errors, correlating with
  transport/IRQ logs; (b) verify why Tab5 did not reach the host without traffic
  initiated by the Mac (hypothesis: outbound ARP resolution), with an ARP capture on the host.
  [Attempts](EVIDENCE.md#uq-026--tentativas-de-amostragem-sem-alcance-ao-host--2026-12-08);
  [samples](EVIDENCE.md#uq-026--amostragem-staged-obtida--2026-12-08).
  Update (b): with `wifi ps none` confirmed on the C6, Tab5 still did not
  reach the Mac without traffic initiated by it; the capture on the Mac saw no
  frame from Tab5, neither the DHCP broadcast the router received, nor ARP broadcasts
  from other devices. Modem-sleep ruled out as the cause; the suspicion became
  AP→Mac broadcast delivery (not distinguished between AP and Mac; requires monitor
  mode or another client).
  [Power save and reach](EVIDENCE.md#uq-026b--power-save-do-c6-e-alcance-tab5mac--2026-12-08).
  Update 2: the shell hang on `ping` was starvation of the tcpip thread
  (PRIO LOW under strict scheduling), fixed with `TCPIP_THREAD_PRIO 3`.
  After that Tab5 pings the gateway without help and pings the Mac 3/3 as soon as the
  Mac does ARP/ping first; without that the echoes do not reach the Mac. The open
  point of (b) was reduced to the delivery of Tab5's ARP broadcast to the Mac.
  [Evidence](EVIDENCE.md#uq-026b--prioridade-da-thread-tcpip-e-travamento-do-ping--2026-12-08).
  Update 3: after that fix, the HTTP keep-alive test passed on Tab5
  with the post-DHCP Mac ping as a workaround; Tab5 pinged the fixture, and `/ka1`
  and `/ka2` returned 200 over the same connection, without new RX errors. The
  inter-client ARP broadcast remains without a determined cause.
  [Evidence](EVIDENCE.md#http-keep-alive-after-tcpip-priority-fix--2026-12-08).
  Update 4: without a prior ping from the Mac, the second router `.2` replied
  5/6, the `.1` control 3/3 and the Mac `.31` 0/3. The investigation was postponed by the
  owner to implement the HTTP server and then the camera; Mac vs. AP not
  distinguished.
  [Evidence](EVIDENCE.md#tab5-ping-to-second-router--2026-12-08).

- [ ] **UQ-027 (SC2356 electrical preconditions; identification and no-GPIO36 reference path verified):**
  Historical context: before 2026-12-09 the read-only probe had not been
  invoked on the Tab5. A partial review of the official B08 schematic (sheets
  1-2; PDF metadata creation date 2025-06-09) found E1.P6 connected to
  `CAM_RST`; three `CAM_VDD1`/`2`/`3` regulator outputs sourced from
  `SOC_3.3V`; an onboard 24 MHz oscillator route through R103 and U35 to
  `CAM_MCLK_1V8`; and an alternate GPIO36 route through R27/R109 marked
  `NC`. The reset line is shown through R104 to `CAM_RST_1V8` with R105 to
  ground. These observations do not verify the actual resistor stuffing on
  the tested Tab5 or establish SC2356 reset polarity/timing or whether
  SCCB identification requires MCLK.

  The official M5Stack PinMap calls GPIO36 CAM_MCLK, and the preserved BSP
  reference configures a 24 MHz LEDC clock on GPIO36; that software does not
  resolve the schematic/assembly discrepancy. The current checked M5Stack
  factory firmware source (commit
  `fe8aa051beb9385468f7e46b909e764169df3f7a`) keeps that setup and passes
  `reset_pin = -1`/`pwdn_pin = -1`. The imported Espressif 0.7.1 driver has a
  conditional low-10-ms/high-10-ms reset implementation and reads the sensor
  ID after its generic power-on path; this is implementation evidence, not a
  SC2356 datasheet. A separately checked, MIT-licensed `esp-cpp/espp`
  component at commit `0f4653871749d6f172478c4f102fe25450afa612` describes
  CAM_RST as active-low on E1.P6, pulses it low for 10 ms, waits 20 ms after
  release, and then initializes the full `esp_video` CSI/ISP/sensor pipeline.
  This community software reference conflicts with the factory HAL's disabled
  reset pin and does not prove board stuffing or sensor electrical
  requirements. Its FreeRTOS/ESP-IDF and video-pipeline dependencies were not
  imported. The public Tab5 documentation does not list a SC2356 datasheet or
  identify the resistor population on the tested board.

  **Update 2026-12-09 (owner-directed reverse engineering):** the native
  `camera probe` placed only P6 in the factory BSP's steady state (pull-up,
  latch high, output) and read PID `0xEB52` on the physical Tab5 without the
  P4 driving GPIO36. Physical **identification is resolved** for this unit.
  At that point the streaming clock dependency and reset timing margins
  were unverified. A manual native
  `camera mclk on|off` control now exists; it uses LEDC timer 1/channel 0 while
  adjusting timer 0 to preserve the backlight's nominal frequency. This is
  host/build validated only, and has **not** been activated on hardware. See the
  [MCLK audit](../audits/native-camera-mclk.md) and
  [physical identification](EVIDENCE.md#sc2356-physical-identification-via-native-camera-probe--2026-12-09).
  See [evidence](EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08).

  **Update 2026-12-09:** the pinned 1280x720 RAW8 register table is now
  ported and host-tested, but was not applied to the physical sensor. Its
  profile specifies 24 MHz input; the warm standby profile and electrical
  margins still need native validation.
  [Mode-table evidence](EVIDENCE.md#native-sc2356-raw8-1280x720-mode-table--2026-12-09).

  **Update 2026-12-10:** the official Espressif Tab5 BSP v1.3.4, pinned to
  `esp-bsp` commit `850ee485e9b03c32bc2a2bbc433dbfe98c132a6d`, configures both
  GPIO XCLK and GPIO reset as not connected. It instead sets IO-expander pin 6
  high, waits 100 ms, then initializes `esp_video`. Since E1.P6 is `CAM_RST`
  in the official Tab5 map/schematic, this is software evidence for the
  existing steady-high state and for a camera path that does not generate MCLK
  from GPIO36. It supports, but does not prove, use of the onboard oscillator:
  no physical stuffing inspection or waveform measurement is available, and
  no SC2356 electrical document has been found. Do not drive GPIO36 or pulse
  CAM_RST based on this software precedent.
  [Pinned BSP evidence](EVIDENCE.md#official-espressif-tab5-camera-bsp-configuration-2026-12-10).

  **Functional reverse engineering, 2026-12-10 (updates the gate above):**
  the preserved desktop dequeued 30 and 120 frames on the attached Tab5.
  USB-JTAG confirmed GPIO36 output disabled and no LEDC route before, during
  and after the instrumented run. Thus the first native profile should leave
  GPIO36 untouched and undriven, without waiting for visual inspection.
  The MCLK waveform, exact component population, electrical reset
  margins and cold-start behavior remain unverified. **Update 2026-12-10:**
  the bounded MaiaRTOS warm standby probe passed on the tested unit: PI4IO
  configuration/output-latch readbacks for P6 matched the expected steady-high
  BSP values before and after, PID `0xEB52` was read, all 130 pinned mode writes
  were applied, and RAW8 1280x720 with stream-off was read back. No CAM_RST pin
  voltage was measured; the probe did not pulse CAM_RST, drive GPIO36, or start
  CSI/ISP/streaming. A separate read-only recovery check confirmed the
  preserved flash desktop returned to camera idle. This closes only the
  tested-unit warm-standby gate. Physical
  stuffing/clock route, MCLK waveform, electrical margins, and cold-start
  behavior remain open; do not run `camera mclk on|off` as part of this
  profile. Camera-specific DMA and runtime ownership remain separate gates.
  [Native probe evidence](EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10).
  [Reference capture evidence](EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10).

- [x] **UQ-028 (RESOLVED for the tested Tab5 reference profile; TRM/source discrepancy remains):**
  ESP32-P4 TRM v1.0 §43.5.2 Table 43.5-2 maps 550–599 Mbps to
  `hsfreqrange=0x17`; pinned ESP-IDF v5.4.2 commit
  `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` maps the same interval to
  `0x07`, then writes `0x0E` for test code `0x44`. The preserved reference
  firmware uses the 576 Mbps, one-lane sensor profile and successfully
  dequeued 30 and 120 frames on this Tab5. Its source path maps that profile's
  rate through the pinned table and HAL. This is sufficient to select `0x07`
  for that tested reference profile; it does not prove the electrical lane
  rate, resolve the TRM text, or validate native PHY readiness/capture. Keep
  the residual source discrepancy documented and do not generalize this
  selection to other profiles. See the [reference-capture correlation and
  limits](EVIDENCE.md#csi-d-phy-frequency-selection-correlated-with-reference-capture-2026-12-12).
  [TRM v1.0 §43.5.2, p.2595](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2595);
  [pinned frequency table](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/mipi_csi_periph.c#L27-L31);
  [pinned HAL write](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/mipi_csi_hal.c#L31-L60).

- [ ] **UQ-029 (CSI host access sequence and bridge state):** Protected Tab5
  probes using the pinned ESP-IDF v5.4.2 bridge reset pulse/release returned
  host version `0x3135302A` with `HOST_CTRL=0x00000002`
  (`CSI_ENABLECLK=0`, `CSI_CFG_CLK_EN=1`) and `HOST_CTRL=0x00000001`
  (`CSI_ENABLECLK=1`, `CSI_CFG_CLK_EN=0`). A third probe continued from the
  latter state, cleared `CSI_ENABLECLK`, read back `HOST_CTRL=0x00000000`, and
  again read host version `0x3135302A`. Thus both gates jointly off did not
  prevent host access in this tested profile and sequence. A fourth probe
  kept `HOST_CTRL=0`, cleared the D-PHY configuration clock, read
  `phy_clock=0x000002A3`, and again read host version `0x3135302A`. Module
  clocks and the bridge reset pulse/release remained present. These probes do
  not isolate which module-clock/reset states are required, nor reconcile the
  TRM v1.0 §43.7.1.1 reset instruction with the pinned driver order. They did
  not observe STOPSTATE or enable CSI reception, ISP, or camera DMA. Keep the
  UQ open; before any frame path, resolve this sequence discrepancy and
  UQ-016's integrated live-stop/reset contract. See the
  [bridge and D-PHY config-clock-off evidence](EVIDENCE.md#csi-host-access-with-bridge-and-d-phy-config-clocks-disabled--2026-12-14),
  [both-gates-off host-access evidence](EVIDENCE.md#csi-host-access-with-both-host_ctrl-clock-gates-disabled--2026-12-14),
  [configuration-clock-off host-access evidence](EVIDENCE.md#csi-host-access-with-configuration-clock-gate-disabled--2026-12-14),
  [clock-lane-off host-access evidence](EVIDENCE.md#csi-host-access-with-clock-lane-disabled--2026-12-14),
  [bridge-clock-only probe evidence](EVIDENCE.md#csi-bridge-module-clock-only-host-access-probe--2026-12-13),
  [D-PHY STOPSTATE evidence](EVIDENCE.md#native-d-phy-stopstate-from-source-sequence--2026-12-14),
  [pinned CSI creation order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_cam/csi/src/esp_cam_ctlr_csi.c#L105-L129),
  [bridge-claim helper](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L31-L45),
  and [camera boundary audit](../audits/native-camera-csi-isp-boundary.md#csi-host-access-with-bridge-and-d-phy-config-clocks-disabled--2026-12-14).
  [TRM v1.0 §39.7.1, p.2154](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2154);
  [TRM v1.0 §43.7.1.1–2, p.2607](https://documentation.espressif.com/esp32-p4_technical_reference_manual_en.pdf#page=2607);
  [pinned ESP-IDF v5.4.2 CSI clock/reset helpers](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/mipi_csi_ll.h#L34-L137);
  [pinned bridge-claim clock/reset order](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_hw_support/mipi_csi_share_hw_ctrl.c#L29-L43);
  [pinned peripheral address map](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/ld/esp32p4.peripherals.ld#L96-L99).
  A read-only parked-field follow-up on 2026-12-15 isolated the preflight
  rejection to `ISP=0x02800000` under mask `0x03800000`; `SYS`, `PHY`, and
  `NORST` were zero and all required reset bits were asserted. The diagnostic
  aborted with `write_attempted=0` and the factory app was hash-restored. The
  earlier native MIPI gate audit recorded the ISP function clock on while its
  module remained in reset. Reconcile the bit definitions and startup clock
  ownership before changing the parked-state requirement; do not retry the
  bridge reset yet. [Captured values and limits](EVIDENCE.md#parked-csi-bridge-reset-field-read-only-diagnosis-2026-12-15);
  [native MIPI gate audit](../audits/native-mipi-gate.md).
  The opt-in reset-only diagnostic is now implemented and host-tested. It uses
  the parked owner/GDMA preflight, which now requires the ISP camera-clock mask
  to be clear, then performs a read-only SC2356 PID/`0x0100` check. A separate
  coordinator operation revalidates the parked state under lock immediately
  before the first effect. The only MMIO writes are masked `RST_EN_CSI_BRG`
  updates: assert-state readback, §39.7.1 `1`→`0`, then restore/read back `1`.
  Pre-write abort cancels the logical claim; any write attempt quarantines the
  camera owner. It observes LCD progress for 120 post-action ticks after a
  fixed 2000-tick startup settle. No CSI/ISP/PHY clocks, host access, bridge
  data enable, DSI, GDMA writes, CAM_RST, GPIO36/MCLK, sensor writes, RX, or
  capture are in scope. Focused host CTests pass 27/27 and the selected
  flash-XIP P4 image builds. A Tab5 rev. v1.3 run on 2026-12-14 aborted before
  the reset write with `PARKED_FIELDS=0x4` and `write_attempted=0`; the LCD
  counter advanced 0x85→0x8D without reported errors, and the original app was
  hash-restored. That first run did not log individual masked values. A
  read-only follow-up on 2026-12-15 identified `ISP=0x02800000` as the sole
  failing field; `SYS=0`, `PHY=0`, `RESET=0x38000000`, and `NORST=0`. The
  snapshot task is complete, but the ISP selector mapping and initial clock
  owner are unresolved in UQ-030. Do not retry the reset until UQ-030 and the
  parked-state requirement is justified and all preflight fields pass. UQ-016
  still gates active capture. Captures:
  [`2026-12-14 probe`](../../../maia-rtos-recovery/native-camera-reset-field-20261214-2232/probe-boot-1.log),
  [`2026-12-15 follow-up`](../../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/probe-boot-1.log).
  This attempt does not show that the Tab5 accepted the pulse, prove reset
  propagation, or resolve UQ-029 for active capture; UQ-016/UQ-029 remain open.
  See the [implementation audit](../audits/native-camera-csi-isp-boundary.md#reset-only-experiment-design-design-not-run-2026-12-14) and
  [host/build evidence](EVIDENCE.md#parked-csi-bridge-reset-field-probe-design-2026-12-14).

- [ ] **UQ-030 (ISP clock-source encoding and native initial ownership):**
  The read-only Tab5 snapshot `ISP=0x02800000` decodes to
  `ISP_CLK_SRC_SEL=1` and `ISP_CLK_EN=1`. ESP32-P4 Chip Revision v1.3 TRM,
  Pre-release v0.4, Register 10.43 pp.689–690, confirms the v1.0 mapping:
  selector 1 -> `PLL_F240M_CLK`, 2 -> `PLL_F160M_CLK`. Pinned ESP-IDF v5.4.2
  (`f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`) maps
  `ISP_CLK_SRC_PLL160` to 1 and `ISP_CLK_SRC_PLL240` to 2. The official
  ESP32-P4 errata v1.6 summary has no selector-mapping correction, so the
  disagreement is confirmed but its authoritative interpretation is not.
  Do not infer the physical source. The earlier RAW8 probe kept ISP reset and
  did not start DMA; the later active-path attempt used the pinned reference
  clock encoding but did not validate a complete frame. Frame extent and
  bridge drain are tracked separately in UQ-031.
  [Protected run](EVIDENCE.md#raw8-csi-dma-start-and-stop-without-frame--2026-12-16).

  **2026-12-16 update:** the native ISP port programs `CTRL25` with the
  ESP-IDF v5.4.2 encoding (`src_sel=1`, `en`), equal to the inherited value.
  The active path reached DMA block completion, but later count and bridge
  depth readbacks did **not** validate a full RGB565 frame or safe bridge
  teardown; see [UQ-031](#uq-031) and the
  [measurement evidence](EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16).
  This does not establish the physical PLL identity; UQ-030 remains open.

  A read-only native product trace on 2026-12-15 measured the full word
  `0x02F82000` at `maia_boot_main` entry, immediately before
  `maia_display_init()`, and immediately after it; masked camera fields were
  `0x02800000` at each point. The value predates `maia_boot_main` and does not
  change through the observed native board/display startup. The inspected
  `start.S`/`maia_soc_early_init()` path does not write this register, but the
  earlier boot-stage or inherited-state owner remains unidentified.

  A read-only flash read at the configured second-stage offset `0x2000`
  returned the installed 23,136-byte bootloader image, byte-identical to both
  preserved build binaries (SHA-256
  `5d0feef7760570bdecbcb23220742b08a297e039062479d3b633ed53635233b5`).
  The build manifest identifies the corresponding `bootloader.elf`, and its
  sibling `bootloader.map` is present. Their hashes and static review are
  recorded in the
  [ELF/map follow-up](EVIDENCE.md#installed-second-stage-bootloader-elfmap-follow-up-for-uq-030--2026-12-15).
  The linked disassembly identifies `+0x14`/`+0x30` as MSPI clock accesses and
  `+0xA0`/`+0xA4` as ADC clock/divider accesses. No direct ISP `CTRL25`/`+0xA8`
  operation appears in the reviewed bootloader source or ELF executable
  sections. The earlier raw-segment `168(a0)` operand does not appear in that
  ELF disassembly and cannot be attributed to the ISP register.

  The SDK checkout's HEAD is
  `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`, with changes outside the
  reviewed bootloader/SoC/HAL directories; the build still identifies itself
  as `v5.4.2-dirty`, so a clean, exact source rebuild is not established. The
  ESP32-P4 TRM v1.0 Register 12.43 reset row records zero in ISP bits [25:23],
  unlike the observed `0x02800000`. This does not establish the v1.3 POR
  behavior or identify a writer. ROM, indirect access, or earlier inherited
  state remain hypotheses, not conclusions. A USB-JTAG attempt after USB
  reset timed out at the entry breakpoint without sampling `CTRL25`; the
  installed app subsequently booted without a flash write.
  [JTAG attempt](EVIDENCE.md#usb-jtag-boot-boundary-attempt-for-uq-030--2026-12-15).
  A corrected isolated hook later sampled `0x02f82000` both before and after
  `bootloader_init()` on `CHIP_USB_UART_RESET`. The first prototype's
  `before=0` is invalid because the value was kept in BSS, which
  `bootloader_init()` clears. The original full `0x6000`-byte bootloader
  region was restored and verified byte-for-byte; this is not a POR test and
  does not identify the pre-second-stage owner.
  [Direct-log capture and rollback](EVIDENCE.md#isolated-direct-log-bootloader-hook-capture-for-uq-030--2026-12-16).
  Keep the selector mapping and
  owner unresolved; do not enable/disable the ISP clock, relax the fail-closed
  guard, or retry the CSI Bridge reset.
  [Installed-image audit](EVIDENCE.md#read-only-installed-second-stage-bootloader-audit-for-uq-030-2026-12-15);
  [ELF/map follow-up](EVIDENCE.md#installed-second-stage-bootloader-elfmap-follow-up-for-uq-030--2026-12-15);
  [trace, sources, and capture](EVIDENCE.md#isp-clock-mask-decode-and-native-startup-trace-2026-12-15);
  [camera boundary audit](../audits/native-camera-csi-isp-boundary.md);
  [native MIPI gate audit](../audits/native-mipi-gate.md).

- [ ] **UQ-031 (CSI/ISP DMA frame extent and bridge drain):**
  On 2026-12-21 [CH2 memory copies](EVIDENCE.md#camera-channel-psram-extent)
  produced raw 0x383FF for an independently verified 1,843,200 bytes.
  A block eight bytes shorter produced 0x383FE. Check the live CSI destination
  and bridge independently before changing the capture acceptance rule.

  [Live CSI follow-up](EVIDENCE.md#live-csi-preview-coverage) found changes
  in all 230,400 items in each of 58 frames with raw 0x383FF and zero
  depth at all five checkpoints. All eight final bytes differed in 57
  frames. Verify row boundaries, guard regions and RGB565 content with
  a controlled input. Preserve the existing rejection of residual depth.

  [Guarded follow-up](EVIDENCE.md#guarded-csi-preview-and-archived-layout-measurements)
  found intact 128-byte boundaries on 58 captures. Four archived stimuli
  support 2560-byte rows and little-endian RGB565. Check bit 15 under
  brighter illumination, reference packing and active-stop behavior.

  [Two bright red attempts](EVIDENCE.md#bright-red-preview-counters)
  still did not exercise bit 15. Compare exposure, mosaic order and
  ISP configuration with the working reference. Keep packing open.

  [Native bridge byte order](EVIDENCE.md#csi-bridge-byte-order) matched
  the archived reference initialization in 27 enabled reads. Leave byte
  order unchanged while investigating intensity and white balance.

  A prior Tab5 readback
  after an active RAW8→ISP→RGB565 transfer recorded `BLOCK_TS=0x1C1FF`,
  `CTL0=0x221B14` (`SRC_TR_WIDTH=64 bits`), `CTL1=0xF87C0`,
  `STATUS0=0x383FF` (230,399 items), and `STATUS1=0`. The requested RGB565
  extent is 230,400 64-bit items (1,843,200 bytes); the original direct-count
  interpretation gave 1,843,192 bytes. The CSI bridge depth was zero before capture and 961
  afterward, so the fail-closed bridge restore did not pass. The runner
  rejected the frame and verified restoration of the original app. These
  observations do not establish whether the remaining uncertainty is in the
  reference's RAW8-derived `BLOCK_TS`, status semantics, output packing, bridge
  buffering, or another documented hardware rule.

  **Pinned-source and read-only follow-up (2026-12-16):** the ESP-IDF v5.4.2
  controller sets the bridge burst length to 512 and computes its transfer
  size from input BPP, but does not write `DMABLK_SIZE`. The pinned register
  header describes `DMABLK_SIZE` at `+0x30`, declared default `8191`, and
  `DMA_CFG_UPD_BY_BLK` at bit 12. The Tab5 read back `DMABLK_SIZE=0x1FFF`
  throughout; `DMA_REQ_CFG` changed `0x80`→`0x200` while bit 12 stayed zero.
  Two later boots sampled bridge flow/depth as `0x000003C0` (depth zero) at
  each teardown checkpoint and passed the existing bridge-register restore
  guard. An earlier diagnostic variant observed depth 961 and failed that
  guard. Because the variants differ in diagnostic logging timing, neither
  result explains the discrepancy or proves a generally safe drain. All runs
  still read `STATUS0=230399`, one item short of the RGB565 extent; both later
  runs reached `FRAME_VALIDATED` only for the short extent, emitted the failure
  marker, kept `capture_count=0`, and published no frame. See the
  [hardware readbacks](EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16)
  and the [boundary audit](../audits/native-camera-csi-isp-boundary.md).

  **Revision-specific source review (2026-12-16):** the chip rev. v1.3 TRM
  (pre-release v0.4) §34.5.5 p.1569 defines `DMABLK_SIZE` in VDMA bursts
  and recommends `0x1FFF` for a single-block frame. Register 34.129 p.1650
  says bit 12 value zero updates at each VDMA block completion and value one at frame end; this
  conflicts with the opposite polarity in the pinned ESP-IDF v5.4.2 register
  header. Register 5.27 p.375 defines `STATUS0` as the actual
  source-width item count from the previous block, so the readback is not
  merely the requested frame capacity. This source review narrows the
  interpretation but does not settle the silicon/header conflict or explain
  why the report is one item below the buffer capacity.

  **Destination tail experiment (2026-12-16):** with UART output deferred
  until after the DMA stop check, two boots passed the bridge restore guard
  and changed all 16 marked bytes at the end of the destination. The final
  eight are outside the `STATUS0`-derived extent. The count was unchanged
  and the probe did not accept a frame. Three live-UART boots stopped
  at the depth-961 restore guard before inspecting the tail. See
  [results and procedure](EVIDENCE.md#rgb565-destination-tail-and-uart-timing--2026-12-16).

  **Interior row telemetry (2026-12-16):** two boots logged 720 contiguous
  rows, with a unique CRC32 and nonconstant byte range for each row. However,
  only the tail was seeded; the row logs cannot distinguish DMA output from
  pre-existing LCD-buffer contents and do not establish camera data or
  interior write coverage. Both runs still rejected the frame with
  `capture_count=0` and restored the original app. See
  [row-probe results and limits](EVIDENCE.md#interior-rgb565-row-telemetry--2026-12-16).

  **Visual diagnostic (2026-12-16):** no pixel word remained equal to the
  full-buffer magenta sentinel. This strongly supports overwrite but cannot
  alone prove every pixel, since a camera pixel may equal the marker. The
  owner's brief observation found the rotated, unaccepted frame upright,
  unmirrored and close in color to the reference app. See
  [visual evidence](EVIDENCE.md#visual-diagnostic-frame-with-full-buffer-sentinel--2026-12-16).

  **64-byte tail sweep and timed readbacks (2026-12-17):** two one-boot runs
  used distinct deterministic patterns over the final 64 bytes. Every offset
  differed from its pattern in at least one run; all final eight bytes differed
  in both. At five teardown checkpoints, both runs consistently reported
  `STATUS0=0x383FF`, FIFO remaining zero and `BUF_FLOW_CTL=0x3C0`. This is
  evidence of writes beyond the count-derived extent and a stable counter
  during those sampled intervals, not a resolution of the count semantics or a
  general drain/reuse contract. Both captures remained rejected with
  `capture_count=0`, and the original app was restored. See
  [tail sweep evidence](EVIDENCE.md#64-byte-destination-tail-sweep-and-teardown-snapshots--2026-12-17).

  **Cross-reference to an existing on-chip count qualification
  (2026-12-17):** the LCD DPI work already measured byte-exact SRAM-to-SRAM
  DW-GDMA copies of 8/8/256/4096 items, at 8-bit and 64-bit widths, that
  reported raw `STATUS0 = N-1`
  ([DPI DMA frame audit](../audits/native-dpi-dma-frame.md#counter-qualification-before-accepting-completion)).
  Its accepted 230,400-item display frames also read `0x383FF`. The camera
  frame is 230,400 64-bit items = 1,843,200 bytes, so `0x383FF` matches that
  measured N-1 convention for a complete frame, consistent with the tail
  sweep. This is strong supporting evidence, not closure: the camera
  channel's handshake/flow-control configuration differs and has not been
  qualified under that convention. The acceptance gate remains unchanged
  until a camera-specific qualification. Scene-dependent tail evidence can
  use the [Maia Camera Validation Suite](../../tests/hardware/camera/README.md)
  and its native raw-frame SD export.

  **On-device scene tracking of the tail (2026-12-17):** three SD-exported
  captures (red, blue, red) logged the last 68 pixels. The 4 pixels in the
  final 8 bytes moved with their 64 neighbours in both directions (red→blue
  B +2.25 vs +2.73; blue→red B −2.00 vs −2.79) and stayed near zero in the
  red→red control. Frames were verified by on-device CRC sidecars across
  reference boots. This strongly supports `STATUS0=N-1` for a complete camera
  frame; it is limited to a dark scene, four pixels and three captures. See
  [on-device verification](EVIDENCE.md#on-device-sd-frame-verification-and-scene-tracking-tail--2026-12-17).

  **Remaining verification task:** determine why the destination tail changes
  beyond the `STATUS0`-derived extent and reconcile that observation with the
  TRM and reference setup. The owner deferred that investigation and the
  remaining general frame-qualification work until after the first complete
  desktop POC. Keep production frame acceptance closed. A diagnostic JPEG
  from one capture may proceed first, followed by diagnostic MJPEG only
  after qualifying safe channel and buffer reuse for consecutive captures.
  Do not change the disputed bridge bit, transfer geometry, or count
  heuristically.

### UQ-032

- [ ] **Native continuous CSI stream and frame-buffer ownership:**
  [Guarded burst results](EVIDENCE.md#native-csi-burst-rearm) on 2026-12-21
  establish 30 consecutive CH2 completions per stream-on with task polling.
  The worker discards intermediate output under a single exclusive lease.
  [Two-buffer polling](EVIDENCE.md#overlapping-csi-capture-and-preview)
  verified bounded drops during rendering on 2026-12-22. The
  [IRQ rearm test](EVIDENCE.md#ch2-interrupt-rearm) resolved the initial
  timeout by enabling signaling before CHEN. It verified bounded handoff
  and drops across seven two-buffer bursts. Still verify prolonged backpressure,
  layout, active stop and safe restoration before production streaming.

  The native MJPEG probe currently starts and stops sensor streaming, ISP and
  bridge around each single-block capture. The preserved camera application
  instead queues two buffers, starts V4L2 streaming once, and dequeues/processes/
  requeues buffers; pinned `esp_video` obtains the next DMA buffer in its
  transfer-completion callback and uses a backup buffer when none is queued.
  That application/controller flow is a design reference only. Its source uses
  FreeRTOS queues/ISR services, ESP-IDF GDMA and ESP cache APIs, none of which
  may become runtime dependencies. The controller's RAW8-input-derived
  transfer size also intersects UQ-031; do not copy it or alter native geometry
  as part of this question.

  **Verification task:** implement a bounded native buffer handoff/rearm path
  using MaiaRTOS scheduling, the existing shared DW-GDMA IRQ ownership and
  explicit cache/DMA ownership. Keep frame acceptance diagnostic and keep
  UQ-031 open. On the Tab5, verify at least 30 distinct completed transfers
  during one sensor-stream-on interval, bounded dropping/backpressure when the
  JPEG consumer is slower than the sensor, no DMA/bridge errors or buffer
  overwrite, and orderly stop/restore; report measured frame rate rather than
  claiming the sensor's configured nominal rate. No FreeRTOS/ESP-IDF runtime
  linkage is permitted. See the [source-only review](EVIDENCE.md#continuous-csi-stream-reference-and-native-port-boundary--2026-12-18)
  and [CSI/ISP audit](../audits/native-camera-csi-isp-boundary.md#continuous-csi-stream-reference-and-native-port-boundary).

  The boot-exclusive 8-MiB CPU PSRAM mapping prerequisite is now
  HARDWARE-TESTED; it does not establish camera-buffer ownership or resolve
  UQ-031 geometry. See the
  [PSRAM evidence](EVIDENCE.md#native-mapped-psram-window-extended-to-8-mib--2026-12-18).

  A HOST-TESTED half-open range-lease model now detects overlap and preserves
  quarantined ranges, but remains unconnected to firmware and does not assign
  a camera buffer. Its tests use synthetic addresses; UQ-031 still blocks
  selecting camera extent/count. See the
  [ownership audit](../audits/native-psram-buffer-ownership.md).

  A HOST-TESTED stream policy now composes buffer states with synthetic
  half-open range leases. It rejects overlap with a pre-existing display claim,
  rolls back earlier claims when initialization fails, and keeps claims through
  `STOP` until consumers drain and a separate caller-reported quiescence input
  permits release. Faulted ranges remain quarantined. Tests use synthetic
  64-byte frames/addresses; the teardown input is not a hardware observation.
  It is not integrated with the camera service, actual LCD/camera owners,
  DW-GDMA IRQ, cache, or sensor stream. UQ-031/UQ-016 and physical UQ-032
  acceptance remain open. See the
  [handoff audit](../audits/native-camera-stream-handoff.md).

  **Current native owner trace (2026-12-19):** the checked-in capture path is
  still a hardware diagnostic, not a camera service. It borrows the LCD edit
  backbuffer and performs a separate one-shot stream-on/off sequence for each
  frame in the diagnostic loop. The host capture-session and stream/range
  models are not called from this path. If DMA cache preparation fails after
  acquiring the LCD edit lease, the probe now calls
  `maia_lcd_output_edit_abort()` and logs its result. Healthy PSRAM ownership is
  returned without scheduling a display swap; a sticky PSRAM fault remains
  quarantined and fails closed. This closes only the stranded LCD edit-lease
  edge, not camera teardown. The teardown/owner limits are recorded in the
  [source trace](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).

### UQ-033

[Mixed AVI playback](EVIDENCE.md#tab5-hardware-mjpeg-playback)
verified both decode paths, including a 56970-byte scan container.
A visual comparison on real material and hardware encoding remain open.

The [guarded decoder](EVIDENCE.md#tab5-native-jpeg-decode-probe)
passed with generated bars and alternating PPA requests. Verify more
complex content, software comparison and encoding separately.

[Playback rotation](EVIDENCE.md#tab5-ppa-playback-rotation) now uses
DMA2D channel pair 0. Serialize JPEG with PPA and verify the LCD clock
guard and DMA2D reset policy for JPEG before submitting a scan.

- [ ] **Native JPEG and DMA2D ownership on ESP32-P4.** The
  [read-only snapshot](EVIDENCE.md#camera-studio-video-timing-and-p4-playback)
  observed all three engine clock bits clear. Determine the shared clock,
  reset, channel allocation, cache and interrupt preconditions for a
  [single guarded JPEG transaction](../plans/MULTIMEDIA_ACCELERATION.md#native-p4-video-path)
  without disturbing the display or storage. Verify idle, safe abort,
  handling of a partial MCU row and readback before returning any buffer.
  A successful software playback test cannot establish those properties.

### UQ-034

- [ ] **Intermittent Tab5 shell and desktop startup.** The owner reported
  a shell screen after restarting. USB commands timed out on the previous
  build even after a subsequent USB reset had loaded the desktop and
  initially answered commands. A USB prompt alone is inconclusive since
  the desktop also polls the shell. On recurrence preserve the boot log,
  check SD mount and startup script execution, and compare touch response
  with USB `mem` before resetting. See [console cleanup](EVIDENCE.md#tab5-console-video-cleanup).
  The owner identified power-button restart as the trigger. The
  [startup lookup and CLI changes](EVIDENCE.md#tab5-desktop-startup-lookup-and-boot-log)
  passed USB reset. A failing power-on log is still needed.
  Repeated failures showed no visible prompt or error. The SD desktop
  now [draws before polling input](EVIDENCE.md#tab5-desktop-first-frame).
  A reader-free warm reset reached first sync. A missing LCD prompt
  alone cannot establish that the shell has regained control.
