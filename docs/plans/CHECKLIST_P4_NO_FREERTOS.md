# Checklist — MaiaRTOS on Tab5 (ESP32-P4) without FreeRTOS

Tracking of the port of the drivers and runtime to native MaiaRTOS.
Each item is only checked with evidence (host or device test) and the
corresponding commit. Technical details and evidence are in [STATUS.md](STATUS.md).

Legend: `[x]` done · `[ ]` pending · 🔧 in progress · 👀 needs
owner verification (visual, sound or touch)

Scope: P4 only. The ESP32-C6 keeps the Espressif firmware until F10;
its migration is a later project (see the end).

## Already done (before this plan)

- [x] Native kernel: timer preemption, FPU, interrupts (CLIC)
- [x] Primitives: mutex, semaphores, queues, notifications
- [x] Native USB Serial/JTAG console
- [x] Native I²C and PI4IOE expanders
- [x] Power (LDO/PMU) and clocks
- [x] Native CPU at 360 MHz (CPLL; MEM/SYS 180, APB 90), measured 359 cycles/µs on Tab5; boot peripherals without regression in the log (17/12). Owner visual inspection still pending. [Evidence](../hardware/EVIDENCE.md#native-cpu-root-clock-90-to-360-mhz--2026-12-17)
- [x] PSRAM at 200 MHz and DMA
- [x] Native MIPI-DSI LCD with repeated frames and visible image 👀 (continuous-refresh candidate stable at rest; flicker observed on every keypress)
- [x] Native ST7121 touch 👀 (device with firmware 1; GT911 not validated on this path)
- [x] 77 host tests passing (`e018c2c`)

## F0 — Native firmware written to flash

🔧 **In progress:** the default product build now uses XIP and the native LCD
service with a PSRAM framebuffer. The owner visually confirmed the shell (`msh>`) and
ran commands on the test image. The cyan screen of the previous candidates
occurred on the partial video path, which did not use the approved LCD service and
framebuffer. The owner recalled that the bars also flickered: image and touch
were confirmed. The single-buffer continuous-refresh candidate was
stable when idle, but flickered on every keypress. On the double-buffering candidate,
the owner confirmed no flicker when typing. After fixing the fill
of the bottom margin, the owner also confirmed the absence of the dirty band (19/11).
The desktop now launches from the SD startup script (see F4).
The original display validation used the warm PSRAM state;
cold boot and safe failure recovery remain pending.

- [x] Native image in the ESP-IDF app format, started by the 2nd-stage bootloader (probe, 17/11)
- [x] Kernel/scheduler and two tasks running via XIP, with real timer preemption (probe, 17/11; product image pending)
- [x] Flash-XIP linker base tested on the probe (IROM/DROM + state in SRAM; PSRAM only as a runtime window, 18/11)
- [x] Probe PSRAM initialization closure placed in an SRAM segment; relocatable references to XIP blocked at link time and image accepted on the device (warm reset, 18/11; PSRAM routines were not executed)
- [x] Full ELF linked with the experimental XIP linker and image validated: IROM `0x40000020`, DROM descriptor `0x400A0020`, 5 segments (18/11)
- [x] XIP boot of the experimental product image, 3 tasks, timer and shell self-test up to `msh>`; backup/restore verified (one warm reset, display fallback in SRAM; PSRAM, native desktop and screen without visual validation, 18/11)
- [x] Native LCD + touch regression with the current code (`7a9f24f` + local changes): four corners, drag and release; 843 reports, 0 errors; owner visual confirmation (RAM, warm PSRAM, 18/11)
- [x] Visually validate the product display path with PSRAM framebuffer and native LCD service: no flicker when typing and no dirty bottom band, confirmed by the owner (19/11; warm reset)
  - [x] Prepare a shell-only image using the native PSRAM framebuffer and LCD service (host tests OK, 18/11)
  - [x] Observe this image on the device: header and `msh>` on a black background, commands executed (18/11)
  - [x] Make this the default video path of the XIP product and exclude the legacy SRAM-band driver from the default target (XIP build/image validated, 18/11)
  - [x] Visually revalidate the default-build binary after the reorganization: header, `msh>` and commands visible (18/11)
  - [x] Implement DMA rearming in the completion IRQ without disabling DPI/DSI between frames; updates and stop pause at the frame boundary and only release the framebuffer after the drain (84/84 host tests)
  - [x] Generate and validate the candidate XIP image (801.200 bytes, 5 segments, entry `0x40000020`)
  - [x] Electronically boot up to `msh>` without a fatal error and restore the original firmware with a verified hash
  - [x] Observe the continuous-refresh candidate for 60 s: stable at rest, but flickers on every keypress
  - [x] Implement a double-buffering candidate: drawing in the back buffer and swap at the frame boundary (84/84 host tests; 801.488-byte XIP image validated)
  - [x] Observe double buffering on the device: owner confirmed no flicker when typing; reported a dirty band of approximately 5 pixels at the bottom (19/11; boot and restore verified)
  - [x] Fix incomplete fill of the bottom margin in both terminal paths: 22 lines covered 704 of the 720 pixels; a raster test reproduced the defect and passed after the fix (85/85 host tests; new XIP image validated)
  - [x] Visually confirm the elimination of the bottom band in the new image: owner confirmed “Sem piscada e sem faixa suja” [“No flicker and no dirty band”] (19/11; boot and restore verified)
  - [x] Compare with the original driver: the DPI panel uses 1 scanout framebuffer (`num_fbs = 1`), but LVGL draws into 2 PSRAM buffers (`double_buffer = true`) and copies on flush without pausing video/DMA
  - Measurement of refresh intervals moved to [Known pending items](#known-pending-items-for-the-end).
  - [x] Integrate the touch service into the XIP product: owner confirmed corners, drag, release, keyboard and absence of flicker/band; boot and restore verified (19/11; warm reset, ST7121 fw1)
- [x] Integrate the native refresh/framebuffer into the product (double buffering observed without flicker when typing and without a bottom band; 19/11)
- [x] Integrate the ST7121 fw1 touch service into the product (limited physical validation, 19/11); cold PSRAM and cache/MMU handoff remain pending
- [x] Product XIP linker with the critical PSRAM closure in SRAM; `cache_adopt` address verified and image accepted (20/11; warm boot, does not qualify cold boot)
- [x] Multi-region allocator — two SRAM regions exercised on the XIP probe (18/11)
- [ ] Initialize and register the PSRAM heap after validating cold boot and CPU mapping
- [x] Native PSRAM initialization in the XIP product after a warm reset: cache-adopt, clock/mode and window-sync returned 0; LCD service announced PSRAM framebuffer ready (20/11). Cold boot and data integrity still pending.
  - [x] Separate RAM-only probe still refuses that snapshot (`VO2_ENABLED` + `DIVIDER_NOT_XTAL`, `0x500`); guard preserved. It does not replace the result of the canonical product path nor is it a cold test.
- [x] XIP product boot after cache/MMU: LCD and touch services started, shell self-test (`qtest`) passed and reached `msh>`; one warm reset, backup/restore verified (20/11).
- [x] LCD, touch and console started as product services (20/11); visual observation and touch interaction were confirmed in later runs.
- [x] Visual observation of the XIP product for 60 s: owner confirmed correct and stable screen, without cyan, flicker or artifacts (warm reset, 20/11)
- [x] Touch interaction on the current XIP product: owner confirmed the cross following the finger and disappearing on release (warm reset, 20/11)
- [x] Flashing with verification and restore through `maia-rtos-recovery` (`tests/hardware/run_f0_flash_probe.py`)
- [x] PSRAM/LCD robust to warm reset: device already in X8 adopted with verified profile; 4 consecutive resets and Files → desktop in the same session passed (26/11)
- [x] `.mobj` loading without bottleneck: reading the whole file and freeing the buffer after relocation; Files 16,8 s → 9 ms and desktop 24,9 s → 12 ms; fast opening confirmed by the owner (26/11)
- [x] MaiaScript calculator drawing at speed equivalent to the reference (copying only the changed region between framebuffers)
- [x] MaiaScript `host_fs_*` imports (Notes) and `strncpy` (Terminal) in the native loader; Notes, calculator, Files and Terminal validated on the desktop
- [ ] Repeated cold boot on the device (10×) without failure

## F1 — C/C++ library on top of the kernel

- [x] Kernel mutex protects acquire/release against local preemption (host tests + RV32 compilation, 18/11)
- [x] Newlib retargetable lock backend with kernel mutex (host test, RV32 compilation, `std::mutex` contention on the probe and XIP product link, 20/11)
- [x] Newlib `malloc/free/calloc/realloc` entry points directed to the Maia heap (host tests, RV32 compilation, calls on the probe and XIP product link, 20/11)
- [x] Newlib/gthread runtime smoke on Tab5: four warm-reset boots passed; runner restored the original app and verified the hash (no display/PSRAM)
- [x] Syscalls/heap/time on the device: `write`, empty `read` (`EAGAIN`) and positive (4 bytes `Maia` over USB Serial/JTAG, 4 boots), `clock_gettime`, `nanosleep`, `calloc/realloc/free` (20/11)
- [x] Per-task `reent`: isolated `errno` and distinct `__getreent()` pointers; recycled slot/ID with reinitialized `errno` and cleared pthread key (4 warm boots, 20/11)
- [x] Gthread on the device: `std::mutex` with contention, isolated `pthread_key_t` and destructors on task return
- [x] Static constructors and C++ guards on the device: probe with a global constructor and concurrent local guard (4 warm boots); XIP product reached `msh>` (1 warm boot, restore verified, 20/11)
- [x] Per-task static local-exec TLS (ELF `thread_local`): isolation in workers, initialization at boot, zero initialization, 64-byte alignment and slot reuse; 4 warm boots on Tab5 (20/11). Dynamic TLS and non-trivial initializers/destructors remain pending.
- [x] `std::thread` subset: creation, `get_id`/`this_thread::get_id`, `join` and `detach`; stack freed after the `EXITED` state and switch to the IRQ stack; host with ID reuse and 16 sequential cycles (8 `join`, 8 `detach`) per boot, two warm boots on Tab5 (20/11)
- [x] Link and packaging of the XIP product with current Newlib/gthread (ELF and image passed on 20/11; product boot recorded below)
- [x] Warm boot of the XIP product on the device: `msh>` shell, `qtest`, LCD/touch services; stable screen and touch interaction visually confirmed (20/11; cold boot pending)
  - [x] Repeat the electronic boot of the XIP product with the integrated TLS runtime: `msh>`, `qtest`, LCD/touch services; restore verified (20/11; 1 warm boot, no new visual observation)
- [x] Heap expanded from 50 KB to ~257 KB (263.044 B): low pool 77 KB + reclaimed 2nd-stage bootloader area (76 KB, `0x4FF28000`) + 104 KB of high SRAM (`0x4FF4B800`); shell (now 32 KB), LCD, terminal and touch stacks moved to high SRAM. Code execution in high SRAM confirmed by a boot probe (requires L1D writeback). Two boots over USB with `mem`/`smp`, desktop 120 s without fatal, original app restored/verified (26/11). CMake option `MAIA_PRODUCT_HIGH_SRAM` (ON).
  - Failure `Native graphics transaction failed` when opening the desktop after Files moved to [Known pending items](#known-pending-items-for-the-end).
- [x] Symbol/runtime audit of the product ELF and link map: zero prohibited names, zero undefined symbols and zero FreeRTOS/ESP-IDF runtime paths (20/11; ELF, map and report preserved in `maia-rtos-recovery/native-product-xip-link-20261120/`)

## F2 — Storage

- [x] Native SDMMC host driver for block read and write; runtime service integrated and two-sector read/write verified on Tab5 (21/11).
  - [x] RAM observation of power/pins/controller passed on two warm boots, without sending commands (20/11).
  - [x] Isolated RAM diagnostic configured slot 0 and executed `CMD0`/`CMD8`: `CMD0` completion and `CMD8` response `0x1aa` on two warm boots (20/11). It does not yet read sectors nor is it integrated into the product.
- [x] C block-device contract for multi-sector read/write, limits, partial progress and error propagation; CTest, ASan/UBSan, C++98 and P4 compilation passed (21/11).
- [x] Synchronous runtime SDMMC backend integrated into the product boot: aligned DMA reserved in the internal heap, single-core serialization and per-region cache; service and LBA0 read validated in the full product boot, in addition to physical read/write in a MaiaRTOS task (21/11).
- [x] SD card protocol (initialization, read, write)
  - [x] SDHC/SDXC base: CSD v2 geometry and address limits tested on the host; initialization, IDMAC read and single-block CMD24 writes and the runtime service qualified on Tab5. XIP product reached `msh>` after the LBA0 read by the service (21/11).
  - [x] Isolated RAM diagnostic identified the SDHC (ACMD41, CID/RCA/CSD, selection and ready state); the `CMD17` response and `DATA_OVER` were observed (20/11).
  - [x] PIO investigation characterized the failure without accepting data: RX_WMARK=0 made RXDR observable; W1C acknowledgement, waiting for `DATA_OVER` and `CARDTHRCTL=0` did not resolve the 128 zero accesses/FIFO_COUNT=128; disassembly confirmed `lw` at `0x50083200` (20/11). See DTO/CARDTHRCTL evidence.
  - [x] Read-only IDMAC probe passed at LBA 0 (twice), LBA 1 and partition start at LBA 32768 (twice); the LBA 32768 bytes matched exactly across repetitions and the FAT32 BPB agreed with the MBR partition. L1D cache was synchronized, ownership returned and the runner validated capacity and completion (20/11).
  - [x] The backup FAT32 boot sector at LBA 32774 matched byte for byte the primary sector at LBA 32768; the probe now requires 512 bytes in both host counters before publishing the block. Host tests rejected 0, 511 and 513 bytes in each counter, and the physical LBA 0 regression passed (20/11).
  - [x] Two consecutive CMD17 reads in one boot for LBA 32768 and 32774; each transfer passed the TCBCNT/TBBCNT counters and the buffers matched byte for byte. The comparison is between sectors of the same card, not with an independent reader (20/11).
  - [x] Independent software reference on the Tab5 itself: auxiliary Arduino/ESP-IDF firmware read LBAs 0, 1, 32768 and 32774 without mounting a filesystem; the 2048 bytes matched the native captures. Full flash restored/verified; desktop and keyboard confirmed by the user. Same controller/card, no test with another physical reader (21/11).
  - [x] Validate on the Tab5 product the service initialization and LBA0 read by the shell task; boot reached `msh>` without fatal (21/11).
  - [x] Validate the runtime service in a MaiaRTOS task: read of two contiguous sectors at LBA 69318 and pattern write/read on the same two sectors; initialization, DMA/cache synchronization and completion passed (21/11).
  - [x] Physically qualify the single-block CMD24 write: boot-only prototype passed at LBA 69318, in a free FAT32 cluster; comparison of the original, writing and rereading the pattern, restore and byte-for-byte reread passed. Full flash restored/verified (21/11).
  - [x] Physically validate multi-sector write through the runtime service, preserving and restoring the two original sectors; both blocks were confirmed ready and the reread matched (21/11). The backend issues CMD24 per sector; CMD25 was not implemented.
  - [x] Cover on the host sticky initialization, simulated timeout on the second read and write block (1/2 completed) and overlapping request. After a timeout, reads and writes return `MAIA_SD_NOT_READY` without new MMIO access; an overlapping request returns `MAIA_SD_BUSY`. Focused tests and ASan/UBSan passed (21/11).
  - [x] Cover on the host the propagation of `MAIA_SD_TIMEOUT` and `MAIA_SD_NOT_READY` from mock callbacks through diskio and MaiaVFS, including errors in `sync`/`close`; the mock is manually reestablished only for test cleanup, not to prove recovery of the real service (21/11).
  - [x] Test the product boot after an SDMMC initialization failure: a **software-simulated** timeout after CMD8 made the service unavailable, but the boot reached `msh>` and `qtest PASS`; flash restored and fully compared (21/11).
  - [x] Concurrent stress on Tab5: two MaiaRTOS workers each did 16 cycles of write/sync/read/compare of 512-byte records, with bounded `BUSY` contention and yield; files removed at the end (21/11).
  - [x] Recovery from simulated errors in diskio: a single write failure during sync followed by retry and a read failure followed by close/reopen; host and Tab5 passed. Injection occurs before the physical callback and does not simulate removal or power loss (21/11).
  - [x] Host: file synced, closed, volume unmounted/remounted and content reread byte for byte; uses a RAM mock disk and does not demonstrate reboot or real power loss (21/11).
  - [x] Tab5: 512-byte record synced/closed, clean warm reset via RTS and content/EOF verified on the next boot; app region restored and compared byte for byte. Does not test cold boot, physical failure or power loss (21/11).
  - Physical transport failures, card removal and power loss moved to [Known pending items](#known-pending-items-for-the-end).
  - [x] Validate read and write on the test card in one block: LBA 69318 preserved before the test; pattern written and compared; original sector restored and compared again. The byte backup was obtained by the software reference on Tab5 (21/11).
  - [x] Service read and write integrated and verified on Tab5 without Arduino/ESP-IDF/FreeRTOS dependencies; concurrent software stress and recovery from injected failures also passed (21/11).
- [x] FatFs R0.15 integrated with native SDMMC: mounting without formatting; file create/update/read/remove tested on the host and on Tab5 (21/11)
- [x] MaiaVFS file API in `/sd`: open/read/write/seek/sync/close/unlink, confined paths and fixed handles; host, sanitizers, P4 build and Tab5 diagnostic passed (21/11)
- [x] Directory listing and VFS integration with shell/Newlib: `cd/pwd/ls`, `cat`, `echo >`/`>>`, `mkdir/rmdir/rm`; 17-byte file lifecycle verified on Tab5 and shell/LCD POC without desktop approved by the owner (21/11). Two-worker stress, recovery from injected failures and persistence after warm reset passed; physical failures and power loss remain pending.
- [ ] Persistent settings in flash
  - [x] MaiaKV C service with alternating 8 KiB snapshots, CRC and commit marker; injected failures on the host preserve the last valid copy and recovery from an empty/corrupted state is reported explicitly. CTest, ASan/UBSan and P4 image passed; no write was made on Tab5.
  - [x] Expose `maia.kv` in the native Tab5 profile, register the MaiaKV imports in the ELF loader and test `get/set/remove/contains` through the MaiaScript compiler/emulator (33/33).
  - [x] Reduce the excessive reservation of the token vector; host tests 33/33 and AST lifetime passed, and a minimal script compiled on Tab5 to a 416-byte ELF32 with a clean image (22/11).
  - [x] Reduce temporary memory use in the parser/CST, codegen and assembler; the minimal source importing `maia.kv` compiled on Tab5 to a 2.224-byte ELF32, and the assembler tests passed (22/11).
  - [x] Run the compiled module on Tab5: fixed the loader's cache coherence (L1D writeback + L1I invalidation via ROM, like `esp_cache_msync` in IDF) and the `stdout` truncation; `maiasc --run` printed `MAIA_ENTRY_REACHED` and returned 42.
  - [x] Qualify the MaiaKV service and native flash imports on Tab5: temporary key written (set=0), read after reboot ("ok"), removed and confirmed absent on the next boot; `copilot_probe` was absent. USB runner restored the original application at each step (22/11). No power-loss test.
  - [x] Run the `import maia.kv` wrappers on Tab5: the original probe with `kv.contains`, `isError()` and `42 + r.value()` compiled and returned 42 on a clean image. The investigation identified the contiguous growth of the `stringstream`; L2 pool adjusted to 49 KiB and shell stack to 16 KiB. USB runner restored the original app and removed the temporary files (22/11). The `kv.ms` copy on SD was fully checked; no duplicate write.
- [x] Multi-task read/write stress test on Tab5: 32 records of 512 bytes verified and removed; recovery runner restored the firmware (21/11)
- [ ] File transfer through `maia.py`
  - [x] Host client validates paths, confirms each block by reading it back, does not repeat append after timeout and covers empty files/errors with a simulated serial (9 tests, including opening with DTR/RTS low).
    - [x] Validate `/sd/lib/maia/kv.ms` on Tab5 through the `maia.py` transfer client: the file already existed; full pull of 1.259 bytes matched the local source (SHA-256 `2ac4734b6bb1cea998fa5b49f1f742d0dee04ab341f80dba388ad2a35e8e60e0`). It was not overwritten; original app restored by the USB runner (22/11).

## F3 — Board peripherals

- [x] M5Stack A164 physical keyboard (STM32F030, 0x6D): native shell input verified with `ls` and `pwd` typed on the keyboard (23/11); TCA8418 remains as a fallback without physical validation
- [x] RTC RX8130 — native read (date/time setting in [Known pending items](#known-pending-items-for-the-end))
  - [x] Implement read-only access over the shared I2C; host tests validate BCD, calendar, weekday, VLF and errors
  - [x] Exercise `rtc` on Tab5 over USB without writing; invalid physical data detected (`month=00`, `weekday=0x0C`), original app restored and hash verified (23/11)
- [x] INA226 (consumption) — native read (qualification under load in [Known pending items](#known-pending-items-for-the-end))
  - [x] Read-only INA226 service on the shared I2C; validates TI IDs, configuration, calibration and measurements, without writing registers or reading Mask/Enable
  - [x] Host test covers order/decoding, identity, BUSY errors, absence of writes and calculation from the Tab5 5 mΩ shunt voltage without depending on CAL
  - [x] USB test: continuous mode and bus/shunt reading confirmed; CAL came back zero, so current/power are derived from the shunt without changing the INA226; original app restored and hash verified (23/11)
- [x] IP2326 battery — voltage and raw signal (charge semantics in [Known pending items](#known-pending-items-for-the-end))
  - [x] `battery` command reads the voltage through the INA226 and reports the raw level of the expander's P6 signal, without asserting charge state or estimating a percentage
  - [x] USB test on Tab5: `7987 mV`, signal `LOW`; BUSY contention was handled with bounded retry, touch did not invalidate input and the original app was restored/verified (23/11)
- [x] Screen brightness (LEDC)
  - [x] USB test `backlight 50`/`100`: LEDC duty `0x1FF0` and GPIO22 reassigned to LEDC/GPIO; original app restored/verified (23/11)
  - [x] Visual sweep `100→75→50→25→5→0→100` confirmed by the owner ("Brilho funcionou." ["Brightness worked."]); original app restored/verified (23/11)
- [x] Power-off
  - [x] `maia_tab5_power_off` (native port of `bsp_generate_poweroff_signal`): 3 pulses of 100 ms on P4 of expander 0x44, preserving the other bits, retry on BUSY and P4 always returned low on partial failure; host test `tab5_power_test`
  - [x] Shell command `poweroff` turns off the backlight before the pulses and reports if the device stays on
  - [x] USB test on Tab5: powered off with USB connected (confirmed by the owner); after powering back on, original app restored with verified hash and desktop back (23/11)
- [x] BMI270 motion sensor
  - [x] Read-only identification at address `0x68`: `imu id` read CHIP_ID `0x24`; original app restored and verified (23/11)
  - [x] `imu init` loaded the Bosch configuration and enabled accel/gyro at 200 Hz; `imu read` returned raw samples on Tab5; original app restored and verified (23/11)

## F4 — Usable system without FreeRTOS

- [ ] Full shell on top of the native kernel
- [ ] Shell jobs and processes
- [ ] `.mobj` loader (executable memory + cache synchronization)
  - [x] `runelf <file.mobj>` reads the ELF by offsets without a full buffer; host tests with ASan/UBSan (3/3) and USB probe opened the 57.256-byte SciCalc, allocated 36.096 bytes and reached `maia_module_main` (20 s without a fatal marker; original firmware restored/verified, 24/11). This validates the read/dispatch path, not the interface.
  - [x] Native adapter for `draw_*`, `host_bind_*`, `host_app_*` and `powf`; 6 focused host tests with ASan/UBSan and P4 build validated. The product now uses RV32IMAFC/ILP32F, compatible with the single-float MaiaScript modules, and preserves the last touch state when there is no valid sample yet.
  - [x] Confirm native SciCalc on Tab5: title/controls visible, touch and keyboard produced `2+3*4 = 14`, normal exit code 0 after being closed by the owner; original firmware restored/verified (24/11). The runner finished before the requested 60 s because of that normal exit.
- [ ] MaiaScript compiler on the device
  - [x] Host compiler → assembler → RV32 emulator suite: 33/33, including real SciCalc logic (`2+3*4=14`, power and division by zero); simulated graphical interface, without native visual validation (23/11)
- [ ] MNM (native services) on top of the kernel
  - [x] `sleep_ms` bridge uses the native scheduler wait and propagates failures; host regressions and MaiaScript module on Tab5 (300 ms requested, 309 ms measured; original app restored/verified, 23/11)
  - [x] Preserve the MNM wrappers' host across nested calls and validation failures; host tests with/without TLS and smoke on Tab5, with original app restored/verified (23/11). The loader still requires serialization.
  - [x] The shell's `write_fd` returns the correct count or an observable error; host tests and module on Tab5 confirmed stdout, stderr and redirection, with original app restored/verified (23/11). The current output is textual, without embedded NUL, and the callback does not confirm physical transmission.
  - [x] Prevent announcing an unqualified fixed framebuffer: native MNM graphics are reported as unavailable and `fill_rect` returns an error; host test and USB smoke passed (23/11).
  - 🔧 Integrate the graphics callbacks with the LCD service without violating framebuffer ownership
    - [x] Incremental lease, frame preservation and presentation serialized by the LCD owner; nested exclusivity and cleanup on module return (focused host tests).
    - [x] Native P4 firmware build completed.
      - [x] Create and compile an MNM fixture that draws a colored frame and publishes a partial update; USB runner uses verified flashing/restore.
      - [x] Run the graphics smoke twice on Tab5 over USB: two batches published, module returned 0, shell alive, temporary directory cleaned and original firmware restored/verified; on the repetition, each frame stayed 8 s (24/11).
      - [x] Visually confirm the colored frame and its preservation after the partial update; user confirmation on the repetition with 8 s frames (24/11).
      - [x] Confirm native SciCalc with controls, touch, keyboard and normal exit (24/11).
      - [x] Visually confirm the native desktop for 60 s, with visible and stable elements, without fatal; user confirmation and restore verified (25/11).
- [x] Serial CLI during desktop autostart from `/sd/.shrc` (19/12). Three boots, 90 echo replies and three verified binary transfers. [Scope and limitations](STATUS.md#serial-cli-during-desktop-startup--2026-12-19)
- [x] Native desktop — visual opening confirmed 👀
- [x] Native desktop — touch, opening and return of the Banner app confirmed by the user (120 s USB probe, 25/11)
- [x] Files — direct execution, navigation, ↑/↓ arrows without closing the app and closing via X confirmed on Tab5; the user confirmed normal response time and working arrows. The MNM API normalizes the keyboard's ANSI sequences; host tests passed. The direct VFS listing path measured `/sd` (74 entries) at 130–137 ms and `/sd/DCIM` (2 entries) at 59 ms, versus ~4,35 s in the previous `/sd` measurement. The loader recorded 16,75 s to load `files.mobj`; `/sd/apps` was not timed again.
- [x] Files — opening from the native desktop icon revalidated over USB with the P4 image without diagnostics (26/11). The user confirmed almost instant entry into `/sd/apps`, navigation with ↑/↓ and immediate return to the desktop via X. Opening took ~15 s; original firmware restored and verified.
- [x] Read SciCalc and Alarm manifests, apply the physical RGB565 wallpaper, query Wi-Fi status and round-trip text through the native module API on Tab5 (19/12, diagnostic shell). [Desktop test record](STATUS.md#native-desktop-applications--2026-12-19)
- [x] Owner tested the desktop applications and reported working windows and controls, with camera capture still pending (20/12).
- [x] [Time cached wallpaper restore and SciCalc callbacks on Tab5](STATUS.md#desktop-redraw-and-scicalc-latency--2026-12-20) (20/12).
- [x] [Verify wallpaper pixels before opening an app on three boots with USB storage](STATUS.md#first-wallpaper-draw-during-usb-mount--2026-12-20) (20/12).
- [x] Owner confirmed the wallpaper sweep disappeared. Initial SD load remains visible (20/12).
- [x] [Measure Calculate, timer start and expiry with the USB reader closed](STATUS.md#scicalc-and-alarm-with-the-usb-port-closed--2026-12-20) (20/12).
- [x] [Opt in to USB event logs for one MaiaScript launch](STATUS.md#optional-usb-event-logging--2026-12-20) (20/12).
- [ ] Confirm Calculate and Alarm from the desktop by touch with no CLI reader 👀
- [ ] Validate full app functionality: Alarm, Notes, Term, Editor, Clock, Sysinfo and Banner (Banner had only opening/return confirmed); Files file operations also remain unvalidated 👀
  - [x] Files: folder navigation, ↑/↓ arrows and closing via X confirmed; file operations still need validation.
  - [x] SciCalc (`2+3*4=14`): drawing, touch, keyboard and exit confirmed on the native firmware (24/11)
- [x] `maia.py` transfer host suite passing (14/14, 24/11)
- [x] Reestablish the host suite after the first native desktop: clean build on the Mac and 110/110 CTest tests passed, without exclusions (25/11).

## F9 — Second core (SMP)

- [x] Integrate core 1 startup into the product
  - [x] Isolated startup over USB on Tab5: worker and stack in internal SRAM, `hart=1`, 1.024 atomic swaps verified and parking confirmed in two startups; original app restored/verified (26/11). Positive/negative host tests and image validation passed.
  - [x] Product `maia_m0` starts core 1 at boot (`[F9] MAIA_CORE1_ONLINE hart=1`), which stays online as a worker in SRAM with a heartbeat; `smp` and `cpuinfo` commands in the shell. Two startups over USB: 3/3 pings OK per startup, heartbeat increasing; desktop for 120 s without fatal; original app restored/verified (26/11).
  - [x] Run kernel tasks on core 1: the scheduler runs on both cores; `maia_shell`, desktop and apps stay on core 1 (affinity 2, option `MAIA_PRODUCT_SHELL_AFFINITY`); LCD, touch, telemetry and idle stay on core 0. `ps` shows `lcd` (CPU 0) and `maia_shell` (CPU 1) in RUN at the same time (26/11).
- [x] Inter-processor interrupts (IPI): `FROM_CPU` 0/1 on CLIC line 17 of both cores; 1 kHz tick on core 0 triggers a time-slice IPI on core 1; waking a task notifies its core (26/11).
- [x] Per-core run queues: current task, idle and per-core affinity in `ksched`; host test `scheduler_smp_test` (26/11).
- [x] Spinlocks and review of critical sections: `maia_arch_irq_save` now also takes a recursive global kernel lock; the trap holds the lock between commit and selection (safe migration); there are no local-only sections in the drivers (26/11).
  - [x] Flash/KV from core 1: the operation migrates to core 0 and core 1 waits in SRAM during the L2 suspend. KV module on core 1: 234 operations, 234 freezes and 234 migrations, without error (26/11).
- [x] Desktop on core 1 with the owner at the device: Files, Notes and calculator working (26/11).
- [x] MaiaScript app performance equal to the reference: apps draw directly into the displayed framebuffer, and `display_sync` only writes back the changed area, as in the reference. Owner: "Está excelente! Parece mais rápido para carregar os apps" ["It's excellent! It seems faster to load the apps"] (26/11)
- [x] 10-min concurrent stress on Tab5: 3.703 iterations on core 1, with KV/SD reads and direct drawing via LCD/DMA; ST7121 touch service ready at boot. 19 checkpoints, `MAIA_SMP_STRESS_PASS`, exit 0, without fatal; temporary module removed and reference firmware restored/verified (26/11).

## F5 — Audio

- [x] I2S with DMA
  - [x] Native I2S1 TX stereo 48 kHz/16-bit driver with AHB-DMA; host tests and P4 image passed. Test tone completed on two boots on Tab5 (26/11).
  - [x] I2S1 RX capture in four-channel TDM, 16 bits, nominal 48 kHz, with AHB-DMA. Two boots received 24.000 frames each and returned to playback without error (27/11). Capture and playback are not simultaneous.
- [x] ES8388 and ES7210 codecs
  - [x] ES8388 validated with acoustic output; ES7210 validated with varying samples in all four slots. The recording of a known tone was heard and approved on Tab5 (29/11).
- [x] NS4150B amplifier
  - [x] Enable control via PI4IOE1 and acoustic output confirmed on Tab5.
- [x] Beep and boot sound
  - [x] Implement native beep and boot chime with a drain that keeps the DMA fed until the pending buffers complete.
  - [x] Fix the TX DMA: circular descriptor ring with restart (channel reset + START) from the oldest buffer only after a real underrun; DMA channel and I2S FIFO reset before each start. The one-shot variant caused audible tremor (~100 Hz) and was discarded.
  - [x] Validated on Tab5 (29/11): chime + 5/5 beeps without error in two protected trials; the owner heard the sounds without the tremor. A slight "circuit switching on" noise at the end is similar to the reference's and was considered normal.
  - [x] Compare with the reference using a stereo recording: the pitch sequence matches (approx. 520/660/780 Hz); the native triangular waveform has more harmonics and was about 14 dB lower on the 784 Hz note in this pickup. The owner considers the result acceptable. Original firmware restored/verified.
- [x] WAV playback and recording
  - [x] Stereo PCM 16-bit/48 kHz WAV recording with DMA capture and VFS writer in separate tasks; `rec /sd/MAIA-WAV-PROBE.wav 2` completed on Tab5 with 384.000 bytes, without fatal and with verified restore of the original application (27/11).
  - [x] Full SD read by the reference firmware: 384.044 bytes, valid RIFF header and 96.000 stereo frames (27/11).
  - [x] Increase the recorder's tolerance: 128-block queue (640 ms nominal), with 72 additional blocks temporarily allocated on the heap; reservation failure reported explicitly. Host tests and P4 build passed.
  - [x] Repeat the protected recording after the fix: 4 s/768.000 bytes, queue peak 7/128, largest SD write 38.943 µs, without fatal and with original firmware restored/verified (28/11). The run did not reproduce the 290 ms pause.
  - [x] Build and run the instrumented reference image (ESP-IDF 5.4.2, 28/11). The first read returned `ESP_ERR_TIMEOUT` after 1 s, before any frame; TX was also disabled (`ESP_ERR_INVALID_STATE`).
  - [x] Fix pending duplex TX state: re-enabling a channel now cancels its deferred shutdown. Confirmed on the board without additional warmup: 2 s `rec` recorded 384.000 bytes, without I2S error; original image restored and flash checked byte for byte.
  - [x] Validate recording with a known tone: `rec /sd/MAIA-WAV-QUALITY-20261129.wav 4` captured 768.000 bytes while the host played 440 Hz; maximum queue 12/128 and largest write 55.827 µs. WAV playback on Tab5 was heard and approved by the user (29/11). On the first attempt, `rec` arrived before audio was ready and returned `NOT_READY`; the repetition waited for the initialization signal.
  - [x] Implement and validate native WAV playback: `play /sd/MAIA-WAV-QUALITY-20261129.wav` completed on Tab5; original firmware restored/verified after the tests (29/11).
- [x] MP3 (libhelix)
  - [x] Integrate the decoder, `play` command and license notices; host tests and P4 image passed.
  - [x] Validate on Tab5: stereo fixture played until `Playback finished.` in two protected trials, without fatal and with original firmware restored/verified (29/11).
  - [x] Confirm acoustic output: in the controlled trial, the owner heard the three MP3s and the reference beep and considered volume/timbre acceptable. The C920 capture did not allow reliable frequency measurement (29/11).

## F6 — USB flash drive

- [x] Select the Espressif USB Host Library + `usb_host_msc` for the P4; the audited configuration does not offer TinyUSB host for this target.
- [x] Native MaiaRTOS blocking primitives: `mutex`, semaphore and queues with timeout; host tests, `qtest PASS` at Tab5 boot and use by the USB service (01/12). Commit pending.
- [x] Port USB Host Library/DWC HCD, PHY/IRQ, VBUS and DMA without FreeRTOS/ESP-IDF (via polling; IRQ is in the pending items)
  - Native RAM probe: VBUS, connection and root-port reset passed on two boots on Tab5, with a 480 Mb/s link. [Evidence](../hardware/EVIDENCE.md#native-tab5-usb-a-root-port--2026-11-29).
  - [x] EP0 High Speed: two RAM boots validated `SET_ADDRESS` and the descriptors of device `13fe:6000` (SCSI/Bulk-Only); commit pending. [Evidence](../hardware/EVIDENCE.md#native-tab5-usb-a-ep0-descriptors--2026-11-29).
  - [x] Complete enumeration with configuration selection and integrate channels and the connection cycle into the product HCD ([soc_usb_host.c](../../soc/espressif/esp32p4/soc_usb_host.c), descriptor-based DMA in high SRAM). The IRQ was replaced by 250 ms polling (see pending items).
  - [x] Validate read-only MSC on a RAM probe: `INQUIRY`, `TEST UNIT READY`, capacity and LBA 0 read completed with the SanDisk unit `0781:b155`; 512 bytes read (CRC32 `ac2c863e`), without writing. [Evidence](../hardware/EVIDENCE.md#native-tab5-usb-a-msc-read-only-probe--2026-11-30).
  - [ ] Product driver tolerant to the intermittent SanDisk state: timeouts on all transfers, BOT recovery (MSC reset, CLEAR_FEATURE HALT, port reset), spaced retries for `02/3A/00` and `/usb` marked as "no media" without hanging the system.
    - [x] Hardware-independent MSC Bulk-Only/SCSI layer ([usb_msc.c](../../drivers/usb/usb_msc.c)): CBW/CSW, recovery via CLEAR_FEATURE HALT and Bulk-Only Reset, mapped REQUEST SENSE (no media, not ready, write-protected), `TEST UNIT READY` with bounded retries, read/write in batches of 64 blocks and exposure as a FatFs block device. Host test with a simulated flash drive and fault injection (no media, unit attention, stall, timeout, invalid tag, disconnect) passed with ASan/UBSan; compiles in the P4 product (30/11).
    - [x] Product DWC2 HCD implementing the MSC layer's transport.
    - [x] Service [usb_storage.c](../../boards/m5stack/tab5/usb_storage.c): MaiaRTOS task with hot-plug, spaced retries, `NO_MEDIA` state, mount/unmount of `/usb` and `usb status|rescan|eject` command in the shell (01/12).
    - [x] CSW after WRITE uses the command timeout (the flash drive only responds after writing flash); `cp`/`write` now check `fclose`/`ferror`. Host regression with delayed CSW (01/12).
  - Note: the correct SanDisk PID is `0781:55b1`; the old "`0781:b155`" entries had the bytes swapped.
  - Investigation of the `13fe:6000`/`02/3A/00` state and of the post-VBUS-cycle stall moved to [Known pending items](#known-pending-items-for-the-end); it does not block the port. History:
    - [x] Compare `TEST UNIT READY` with CBW direction IN (reference) and OUT (probe) in the same boot. On `13fe:6000`, both returned `02/3A/00`; on the SanDisk `0781:b155`, both returned CSW `00` and LBA 0 passed (CRC32 `ac2c863e`) with a 12-byte CDB, as in the reference. Without removing the unit, the reference firmware again repeated `02/3A/00` after the reset; CDB direction and length do not explain the divergence.
    - [x] Confirm that `13fe:6000` and `0781:b155` are enumeration states of the same SanDisk, not different flash drives.
    - [x] Test a software USB5V cycle: after switching VBUS off/on for 1 s, the SanDisk came back as `0781:b155`, ready and with correct capacity; in three attempts, however, `READ(10)` stopped at bulk-IN. Without a cycle, LBA 0 passed before and after. [Evidence](../hardware/EVIDENCE.md#native-usb5v-cycle-before-msc-read--2026-11-30).
- [x] Prepare FatFs/VFS for independent volumes `/sd` (pdrv 0) and `/usb` (pdrv 1); host test proves concurrent mounting and isolated same-name files. The native MSC is not yet connected to this path.
- [x] Port MSC and FatFs/VFS integration without FreeRTOS/ESP-IDF (01/12)
- [x] Mount, read, write, unmount and remount a physical flash drive (01/12)
  - SanDisk `0781:55b1`, High Speed, 488.914.944 blocks; `/usb` mounted and listed at boot.
  - `write` + `cat`; `cp` of WAV (384.044 B) and BMP (1.843.266 B) from SD to `/usb`; `umount` → `usb rescan` → content persisted; copy back to SD with correct size; `rm` of the test files. 3.708 MSC commands, 0 failures, 0 timeouts. Original firmware restored/verified. [Evidence](../hardware/EVIDENCE.md#native-usb-mass-storage-service--2026-12-01).
  - Heap reduced from ~257 KB to ~252 KB to accommodate the DMA, the service stack and the USB buffers in high SRAM.
  - Physical hot removal/reinsertion not yet tested (see pending items).

## F7 — Wi-Fi (C6 with current Espressif firmware)

- [x] Native SDIO host (slot 1, 4 bits, 16 MHz, DMA; bus shared with `/sd`)
- [ ] `esp_hosted` (host side) on top of the kernel
  - [x] Handshake: open the data path, INIT event (chip `0x0D`), sending the host config
  - [x] RX/TX queues limited to 4 packets, payload up to 1524 B, copy send/receive APIs
  - [x] Header parsing, conditional checksum validation and START/STOP throttle
  - [x] SDIO latch read/ack by the handler, with contingency status every 100 ms
  - [ ] Forward the SDIO IRQ to the kernel and eliminate polling
    - [x] Route the P4 SDIO source to a free CLIC line; the ISR masks the line, clears the latch and notifies `c6_link`.
    - [x] Task drains the C6 state and rearms the IRQ; status fallback remains every 100 ms.
    - [x] Run a protected IRQ-only test on Tab5 (06/12): no INIT event in 5 s and `wifi scan` failed; control with polling found 7 networks. Original app restored/verified. [Evidence](../hardware/EVIDENCE.md#teste-ab-do-perfil-irq-only-sdio-do-c6--2026-12-06).
    - [x] Instrument and repeat the diagnostic profile (06/12): 0 callbacks, 0 latches/notifications, 484 timeouts; initial `int_raw` `0x00484800`. Does not prove electrical assertion nor validate the IRQ; fallback kept. [Evidence](../hardware/EVIDENCE.md#contadores-do-perfil-irq-only-sdio-do-c6--2026-12-06).
    - [x] Fix the SDHOST global gate: enable `CTRL.INT_ENABLE` (bit 4) together with the C6 slot mask (bit 17), preserving enables of other sources.
    - [x] Validate IRQ-only on Tab5 (06/12): 2 callbacks, 1 latch, 2 notifications/wakes, INIT and scan with 6 APs; without periodic polling, fatal or restore failure. [Evidence](../hardware/EVIDENCE.md#gate-global-de-irq-do-sdhost-no-tab5--2026-12-06).
    - [x] Add an opt-in trace of the SDHOST/CLIC state on rearm error and host regressions for map/control drift. Tab5 (08/12): 2 callbacks, `rearm_err=0` during SNTP/HTTPS; the previous loss did not reproduce, not even when repeating the local SNTP UDP 18123 fixture (`controlled_pass=true`). HARDWARE-TESTED, LIMITED; cause still open in UQ-025. [Evidence](../hardware/EVIDENCE.md#diagnóstico-da-rota-irq-sdio-do-c6--2026-12-08).
    - [ ] Evaluate removing the 100 ms status fallback in the default build.
  - [ ] RPC (protobuf): init, mode, scan, connection, events
    - [x] Envelope confirmed: TLV `RPCRsp`/`RPCEvt` and protobuf fields `msg_type`, `msg_id`, `uid`.
    - [x] Serialized RPC client: init, STA mode, start, scan, configuration/connection and disconnect; responses correlated by UID.
    - [x] STA MAC query via `GetMACAddress` (RPC 257), with a six-byte response and protobuf-specific status; HOST-TESTED, without physical query at this stage.
    - [x] Confirm the STA MAC on Tab5 with `wifi mac` (04/12): two identical and valid responses, extra argument rejected, STA disconnected and original app restored. [Evidence](../hardware/EVIDENCE.md#tab5-native-sta-mac-query--2026-12-04).
    - [x] STA connected/disconnected events update the state asynchronously in the SDIO RX; handled events do not occupy the RPC/data queue. Status distinguishes connecting/associated/disconnected; IPv4 comes from the lwIP netif (DHCP).
    - [x] Host test of framing, STA configuration, scan, events, non-printable SSIDs and a malformed packet with ASan/UBSan; P4 bare-metal build approved.
    - [x] Validate init/scan on Tab5: fixed `resp=0` omitted by protobuf and SDIO framing without inter-frame alignment; `wifi scan` found 21 networks (12 displayed), without `malformed RX stream`, and `wifi status` confirmed RPC initialized. Without fatal; original app restored/verified (03/12).
    - [x] Protected smoke test after integrating the RX callback: boot without fatal, `wifi scan` found 12 networks and `wifi status` confirmed link/RPC ready and STA disconnected. 3 MiB flash region restored with a hash identical to the backup and original boot confirmed (03/12).
    - [ ] Validate connection/authentication and STA events on Tab5 with a real network; validate IPv4 only after implementing DHCP.
      - [x] Prepare a run without recording credentials and without requesting Wi-Fi persistence on the C6; run on Tab5: transport and disconnect event (reason=15) OK, association failed in the handshake with the AP (reason=15; ESP-IDF reference via GUI also did not associate in the capture). [Procedure](../hardware/EVIDENCE.md#private-sta-association-test--run-association-failed-ap-handshake), [follow-up](../hardware/EVIDENCE.md#sta-association-follow-up-antenna-switch-diagnostics-reference-capture--2026-12-04).
      - [x] Port the BSP antenna switch (PI4IOE @0x43 P0), scan on all channels, BSSID/RSSI log and fix of the runner marker; HOST-TESTED and run on Tab5 (antenna enabled, reason=15 persists).
      - [x] Obtain a real `StaConnected`: associated to `MONTEIRO_GSM BAHIA 2.4G` (WPA/WPA2), status `associated` and explicit disconnect (reason=8). [Evidence](../hardware/EVIDENCE.md#native-sta-association-passes-on-a-second-ap--2026-12-04). `Monteiro` mesh still with reason=15 (UQ-022).
- [ ] lwIP with Maia's `sys_arch`
  - [x] Pin the lwIP 2.2.0d core of the Espressif fork at commit `fa4dffdfac52587a26c1f29258376df750cf8474`, keeping `COPYING`; without porting the FreeRTOS adapter.
  - [x] Host smoke with real `tcpip.c`, core/IPv4/Ethernet and `sys_arch.c`: callbacks, accepted/rejected `pbuf` and ownership; build + CTest `lwip_sys_arch_test` passed (1/1, 04/12). Uses simulated Maia APIs and `TCPIP_THREAD_TEST`; does not test the scheduler, real concurrency or hardware.
  - [x] Validate the cross-core primitives required by `sys_arch` on Tab5 v1.3: RAM-only probe with bidirectional queues, blocking/wakeups, semaphore, mutex and time/tick reads on both cores; 64 rounds, 0 errors. Limited evidence, without lwIP core, `sys_arch`, DHCP/DNS/RNG or network traffic; details in the [audit](../audits/native-smp-sync-probe-2026-12-04.md) and [capture](../hardware/EVIDENCE.md#maia-primitivas-de-sincronizacao-smp-no-tab5--2026-12-04).
  - [x] Validate on Tab5 the MaiaRTOS `sys_arch` with the real lwIP core, without FreeRTOS: RAM-only probe with `tcpip_thread` on core 1 and callbacks (`wait`, `callback`, `try_callback`) originating on core 0; `errors=0` (04/12). Limited evidence: without netif, DHCP/DNS/RNG, traffic or product; [audit](../audits/native-lwip-sys-arch-probe-2026-12-04.md).
  - [x] Inject a synthetic Ethernet/IPv4/UDP frame via `tcpip_input` into a stub netif on Tab5: UDP delivery, `MAIA` payload and `pbuf` ownership validated; RAM-only, without Wi-Fi/DHCP/DNS or flash writes (04/12). [Evidence](../hardware/EVIDENCE.md#quadro-sintetico-ethernetipv4-no-core-lwip-tab5--2026-12-04) and [audit](../audits/native-lwip-sys-arch-probe-2026-12-04.md#quadro-sintetico-ethernetipv4-no-tab5--2026-12-04).
  - [x] Native random number provider, identical to ESP-IDF v5.4.2 (`esp_random`, source of `LWIP_RAND` in ESP-IDF): read of `WDEV_RND_REG` with a minimum wait and XOR with the LP timer, without SAR ADC (pseudo-random, as in the ESP-IDF app). Tab5 v1.3, 2 RAM-only runs: 256 words, 0 repetitions, ~50% of 1 bits, wait respected; [evidence](../hardware/EVIDENCE.md#rng-nativo-portado-do-esp_random--2026-12-04). Not a cryptographic source.
  - [x] Wire `LWIP_RAND` to `maia_esp32p4_random` ported from ESP-IDF and validate on the real lwIP on Tab5 v1.3: `tcpip_init` and an explicit call completed, `lwip_rand=2269761558`, cross-core callbacks and `errors=0`; host confirms that `tcpip_init` invokes the configured function. RAM-only, without flash, DHCP/DNS still off; [evidence](../hardware/EVIDENCE.md#lwip_rand-nativo-no-core-real-no-tab5--2026-12-04).
    - [x] Check the v1.3 revision map and observe the RNG/ADC gates on two warm boots in RAM; does not prove entropy. [Evidence](../hardware/EVIDENCE.md#esp32-p4-rng-source-research--2026-12-04).
    - [x] Audit the states changed by the pinned ESP-IDF bootloader and compare with TRM v1.3; record divergences of analog route, timer, `ADC_XPD_SARx_FORCE` and I2C reset. No SAR driver nor test that qualifies entropy.
    - [x] Clarify the intent of the value `ADC_XPD_SARx_FORCE=3` via the current ESP-IDF P4 helper (`force power up`); the TRM still omits 2/3 and this does not validate the hardware.
    - [x] Compare the current ESP-IDF helper and TRM v0.7: they record route/cleanup values and `RSTB`/`EOF_NUM`, but do not prove applicability to the Tab5's v1.3 chip.
    - [x] Review ESP32-P4 Errata v1.5: v1.3 is in the table, without an ADC/RNG erratum; I2C-308 is about non-FIFO slave, not the analog REGI2C. Issue search without clarification; UQ-020 was later closed by the decision not to use SAR.
    - [x] Compare guides v5.4.2/v6.1.1 with the bootloader sources; the v6.1.1 statement about keeping entropy active conflicts with its disable code. No v6.1.1 test on Tab5.
    - [x] Consult the general P4 TRM v1.0 and guides/datasheets by revision: recent ADC steps do not explain the entropy route; a separate RNG is a change listed for v3.x. Applicability to v1.3 not confirmed.
    - [x] By owner decision, do not enable the SAR route: keep the ESP-IDF v5.4.2 app behavior (pseudo-random, without a cryptographic entropy claim). Qualification of the true-entropy route is outside the current scope. Update 06/12: to seed TLS, the owner authorized the SAR port; see the TLS/HTTPS item below and UQ-024.
  - [ ] Separate STA Ethernet frames (`if_type=1`) from RPC and feed the netif.
    - [x] Routing to an independent STA queue limited to 4 frames; overflow counted and the new frame dropped. Host test and P4 bare-metal build passed (03/12); no physical test.
    - [x] Fix the protocol identifier: `ESP_STA_IF=1`; `if_type=0` is invalid in esp-hosted-mcu 1.4.0. Source and pending physical validation recorded in [OPEN_QUESTIONS.md](../hardware/OPEN_QUESTIONS.md).
    - [x] Adapter receives a frame from the queue, builds a `PBUF_POOL` and calls `netif->input`; host test with mocks covers copying, invalid frame and pbuf ownership. **HOST-TESTED/RV32 compiled**, not yet linked into the product.
    - [x] Integrate the lwIP core and STA consumer into the product; validate Ethernet reception on Tab5: netif `st` with TX `if_type=1` and RX through the STA queue, lwIP heap/pools on the kernel heap. Tab5 (04/12): rx 192/tx 8 frames, 0 errors (2 runs). [Evidence](../hardware/EVIDENCE.md#native-lwip-sta-netif-with-dhcp-on-tab5--2026-12-04).
- [ ] Network scan, connection and status
- [x] DHCP and DNS
  - [x] DHCP in the product: starts on association, releases on disconnect; `wifi status` shows IPv4/mask/gateway and counters. Tab5 (04/12): `192.168.1.34/24 gw 192.168.1.1 (DHCP bound)`. Lease renewal, spontaneous reconnection and GUI app not yet validated.
  - [x] DNS: server learned via DHCP; shell `nslookup`/`host` and `ifconfig`. Tab5 (05/12): `example.com has address 172.66.147.243`, dns 192.168.1.1. NXDOMAIN/timeout paths not yet exercised on hardware. [Evidence](../hardware/EVIDENCE.md#native-dns-and-shell-network-commands-on-tab5--2026-12-05).
  - [x] ICMPv4 Echo: `ping <host> [1-10]` via the lwIP RAW API. Tab5 (05/12): gateway `192.168.1.1`, 1/1 reply, 0% loss, RTT 109.550 ms. Timeout/loss and DNS names directly in `ping` not yet validated on hardware. [Evidence](../hardware/EVIDENCE.md#native-ipv4-icmp-echo-ping-on-tab5--2026-12-05).
- [x] SNTP: native lwIP client, configurable server, `date` in UTC and civil clock in RAM anchored to the MaiaRTOS monotonic clock. Tab5 (05/12): `pool.ntp.org` synchronized and `date` advanced. Does not persist after reboot, does not write the RX8130 nor implement `CLOCK_REALTIME`; DNS failures still without physical test. [Evidence](../hardware/EVIDENCE.md#native-sntp-and-utc-date-on-tab5--2026-12-05).
  - [x] Allow lwIP's first retransmission instead of ending at 8 s: 40 s window after DNS. Host passed loss of the first reply and total loss; on Tab5, the product image kept public SNTP, verified GET (200/69 bytes) and the control certificate refusal. [Evidence](../hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).
  - [x] Observe recovery on the second synchronization on Tab5 with controlled loss. Third run: fixture on the same SSID received four requests; intervals of 30,594 s and 29,984 s; the first synchronization expired with an invalid `date`, the second synchronized and produced UTC. HTTPS MaiaPlatform 200/69 bytes, `example.com` control refused, without fatal and restore/hash/`msh>` verified. Two previous attempts without requests remain historical; cause not confirmed. HARDWARE-TESTED, LIMITED; the log also recorded a polling fallback after loss of the SDIO IRQ route. [Evidence](../hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).
- [x] lwIP BSD sockets API enabled in the native product (`LWIP_NETCONN=1`, `LWIP_SOCKET=1`); historical `tcp-probe` step did DNS, HTTP/1.0 HEAD and socket close. Tab5 (05/12): `example.com:80`, 256 bytes; original app restored/verified. The smoke was replaced by the client below; does not imply POSIX compatibility. [Evidence](../hardware/EVIDENCE.md#native-lwip-bsd-sockets-on-tab5--2026-12-05).
- [x] Minimal HTTP GET client over lwIP sockets: `http-get <host> [path] [port]`, HTTP/1.0 without TLS, redirect or chunked; shell body limit 2.048 B and header limit 1.024 B. Host regressions passed (4/4). On Tab5, image `fe07b3ec...` received status 200 and 577 bytes; app restored/verified. The composite run had an SNTP timeout, documented separately; HTTP GET passed. [Evidence](../hardware/EVIDENCE.md#native-bounded-http-get-over-lwip-sockets-on-tab5--2026-12-05).
- [x] Streaming binary HTTP download to MaiaVFS: `http-download <host> <path> <file> [port]`, 64 KiB limit, existing destination refused and cleanup of the new file after failure. Focused regressions 5/5 and P4 build passed; on Tab5, the final image downloaded 577 bytes, `cat` confirmed the full readback and `rm`/`cat` confirmed removal. The second attempt on the existing destination was refused and the before/after readbacks remained identical. Factory app restore verified. HARDWARE-TESTED for the happy path and collision; declared limit and cleanup after a truncated response were validated in the unit below. Other failures remain HOST-TESTED. [Evidence](../hardware/EVIDENCE.md#native-streamed-http-download-to-maiavfs-on-tab5--2026-12-05).
  - [x] Host regression of the real command with injected VFS failures: write after partial content, sync and close; explicit messages, close retries and unlink were verified. Does not simulate real FatFs/SD; physical failures NOT RUN (06/12). [Evidence](../hardware/EVIDENCE.md#host-injected-http-download-vfs-failures--2026-12-06).
- [x] Physical acceptance of the 64 KiB limit and cleanup after a truncated response. On the new MaiaRTOS, the fixture received both requests: 65.537 declared bytes were refused; 1.024 of 2.048 declared bytes produced an incomplete-response error. `cat` confirmed both destinations absent. `probe_pass`, factory app/hash restore and restored shell passed. HARDWARE-TESTED, LIMITED; other failures not qualified. [Evidence](../hardware/EVIDENCE.md#final-image-http-size-limit-and-truncated-body-acceptance--2026-12-05).
- [x] HTTP overflow in an EOF-delimited body: HTTP/1.0 response of 65.537 bytes, without `Content-Length`/`Transfer-Encoding`. On Tab5, the excess receipt returned the 64 KiB limit error and the new file was removed; fixture received `/close`, `probe_pass` and restore passed. HARDWARE-TESTED, LIMITED; other transport/VFS failures not yet qualified. [Evidence](../hardware/EVIDENCE.md#close-delimited-http-body-overflow-on-tab5--2026-12-05).
- [x] Minimal TLS/HTTPS (verified GET from MaiaPlatform on Tab5; scope below)
  - [x] SAR ADC entropy source ported from ESP-IDF v5.4.2 `bootloader_random`, with verified capture/restore of 10 registers, bounded waits and permanent failure if the restore fails. Host test PASS; Tab5 v1.3: 2 RAM loads, 4 collections of 64 bytes, all restored and distinct; the flash app returned to `msh>`. Statistical quality NOT qualified (UQ-024). [Evidence](../hardware/EVIDENCE.md#fonte-de-entropia-sar-adc-portada-do-bootloader-esp-idf--2026-12-06).
  - [x] Generic interface `maia_entropy_get_bytes` (`include/maia/services/entropy.h`) with AES-256 CTR_DRBG from pinned Mbed TLS 3.6.8 LTS; seeded once at boot with 256 SAR bytes (4 chunks) after PSRAM init and before the tasks/core 1; SAR turned off afterwards; no runtime reseed (fail closed). Host 128/128 PASS (includes NIST AES/CTR_DRBG self-tests, equivalence with a reference DRBG and negative cases). Tab5, product image, 2 boots: `seeded from SAR chunks=4`, different samples, `msh>`, without fatal, restore verified. Seed quality remains NOT qualified (UQ-024). [Evidence](../hardware/EVIDENCE.md#drbg-de-entropia-mbed-tls-semeado-pelo-sar-no-produto--2026-12-06).
  - [x] Mbed TLS 3.6.8 TLS 1.2 client over lwIP sockets, without ESP-IDF/FreeRTOS runtime; valid local test passed, P4 firmware compiled and the image passed structural validation. [Evidence](../hardware/EVIDENCE.md#cliente-https-verificado-sobre-lwip--2026-12-06).
  - [x] ISRG Root X1 anchor, SNI/hostname verification and refusal without an SNTP clock: host success and invalid-clock scenarios passed. Fingerprints and origin recorded in the evidence.
  - [x] X.509 chain with P-384 issuer and SHA-384 signature: a fixture equivalent to MaiaPlatform's did not pass with the old configuration and passed with the new one. ISRG Root X1 anchor and mandatory verification kept. **HOST-TESTED**, P4 image structurally validated. [Evidence](../hardware/EVIDENCE.md#suporte-a-p-384sha-384-na-cadeia-x509--2026-12-07).
  - [x] **HARDWARE-TESTED, LIMITED:** on 07/12, Tab5 synchronized via SNTP and received HTTP 200/69 bytes from `https://www.maiaplatform.org/robots.txt` with mandatory verification. `https://example.com/` was refused with the single embedded anchor. Original app restored, hash and `msh>` verified. The shell deadline is 45 s after DNS; the first trial with the final image did not reach TLS due to an SNTP timeout. [Evidence](../hardware/EVIDENCE.md#aceitação-do-get-https-verificado-no-tab5--2026-12-07).
  - [x] Negative host tests: unknown CA, mismatched hostname and invalid clock; the fixture server confirmed zero HTTP requests in these cases.
  - [x] Opt-in TLS instrumentation and five samples on Tab5: 28,053–33,807 ms, median 28,213 ms; five verified GETs and control certificate refused. Fixed a false negative of the CRLF serial parser; normal image without marker, restore/hash and `msh>` verified. **HARDWARE-TESTED, LIMITED; not a worst-case measurement.** [Evidence](../hardware/EVIDENCE.md#variabilidade-do-handshake-tls-no-tab5--2026-12-07).
- [ ] Redirects, chunked transfer-encoding, connection persistence and MaiaBrowser integration
  - [x] Decode HTTP/1.1 `Transfer-Encoding: chunked` responses with body limit, extensions and trailers; positive/negative regressions and P4 image passed. **HARDWARE-TESTED, LIMITED:** Tab5 decoded two chunks with an extension and trailer, status 200/body 23 B; auxiliary ICMP ping expired, but the GET and the restore passed. [Evidence](../hardware/EVIDENCE.md#http-chunked-response-decoding-on-tab5--2026-12-08).
  - [x] Follow 301/302/303/307/308 only on the same origin, with up to five hops, a single deadline, no new DNS and new TLS verification per hop. HTTP/TLS regressions and P4 image passed. **HARDWARE-TESTED, LIMITED:** Tab5 followed HTTP 302 → 200 with a final body of 23 B, without the intermediate one; hash and `msh>` of the restored app verified. HTTPS redirect on hardware: NOT RUN. [Evidence](../hardware/EVIDENCE.md#redirect-http-same-origin-no-tab5--2026-12-08).
  - [x] Reuse the same HTTP/1.1 connection for sequential GETs through the caller-owned session (`http-seq`). Client, runner, fixture and HTTPS regressions passed; P4 build passed the structural gate. **HARDWARE-TESTED, LIMITED:** `/ka1` and `/ka2` returned 200 and the same connection ID on Tab5; original app restored/verified. Persistent HTTPS, concurrency and MaiaBrowser integration not tested. [Evidence](../hardware/EVIDENCE.md#sessão-http11-persistente-no-tab5--2026-12-08).
  - [x] Sample RX errors before/after each keep-alive GET (UQ-026): on Tab5, 2 errors appeared between DHCP and the first ping, before HTTP; the GETs and the disconnect did not add errors (one run). [Evidence](../hardware/EVIDENCE.md#uq-026--amostragem-staged-obtida--2026-12-08).
  - [ ] Identify the frame type of the post-DHCP RX errors (UQ-026a).
  - [x] Fix shell hang on `ping`: `tcpip_thread` at LOW was starved by NORMAL tasks; `TCPIP_THREAD_PRIO 3` (HIGH). Tab5 pings the gateway 3/3 without help from the Mac. [Evidence](../hardware/EVIDENCE.md#uq-026b--prioridade-da-thread-tcpip-e-travamento-do-ping--2026-12-08).
  - [x] Revalidate HTTP keep-alive with the fixed priority: ping from the Mac after DHCP, ping from Tab5 to the fixture, two HTTP 200 GETs on the same connection, 0 RX errors and original app restored. **HARDWARE-TESTED, LIMITED**; ARP workaround required. [Evidence](../hardware/EVIDENCE.md#http-keep-alive-after-tcpip-priority-fix--2026-12-08).
  - [ ] Investigate why Tab5 only reaches the host when the Mac initiates traffic (UQ-026b): remaining = Tab5's ARP broadcast does not reach the Mac; unicast works after the Mac does ARP.
    - [x] Expose C6 power save (`wifi ps none|min|max`) and test with `none`: did not resolve; modem-sleep ruled out. [Evidence](../hardware/EVIDENCE.md#uq-026b--power-save-do-c6-e-alcance-tab5mac--2026-12-08).
    - [x] Broad capture on the Mac: no frame from Tab5 (not even a DHCP broadcast accepted by the router) and no third-party ARP broadcast reached the Mac.
    - [ ] Distinguish AP vs. Mac in broadcast delivery (monitor mode or another client on the same network).
    - [x] Test another LAN router without a prior ping from the Mac: `.2` 5/6, `.1` 3/3, Mac `.31` 0/3; original app restored. Remaining investigation postponed by the owner in favor of the HTTP server and camera. [Evidence](../hardware/EVIDENCE.md#tab5-ping-to-second-router--2026-12-08).
- [x] HTTP server — **approved read-only scope; HARDWARE-TESTED, LIMITED**.
  - [x] Dashboard/status, listing of the `/sd` root (up to 32 entries/8 KiB) and binary download up to 1 MiB, with native start/status/stop. No upload, deletion, TLS, authentication or camera.
  - [x] Host: 7/7 related, five repetitions of the HTTP test, ASan/UBSan, C++98 and P4 image passed. Tab5: 22 cases on the final image, including ten complete 431 rejections, file preserved, stop/restart in the same task and restore verified. [Evidence](../hardware/EVIDENCE.md#servidor-http-nativo-somente-leitura--2026-12-08).
  - [ ] Qualify stability: before the successful battery, three dashboard downloads were truncated at 1.072/2.671 bytes and generated an explicit error. Cause not determined; does not block the next SCCB/sensor port, but prevents declaring the server stable.

## F8 — Camera and video

- [x] Verify [timed continuous CSI preview](../hardware/EVIDENCE.md#timed-continuous-csi-preview) with two guarded targets for 2, 5 and 9 seconds on Tab5.
- [x] Measure [continuous PPA preview](../hardware/EVIDENCE.md#continuous-csi-with-ppa-presentation) with guarded CSI buffers and scheduler waits.
- [x] Reduce mean PPA draw time below one capture interval using [every third source row](../hardware/EVIDENCE.md#ppa-preview-row-spacing).
- [ ] Compare color, orientation and fine vertical detail between the CPU and PPA previews before choosing a default.

- [x] Integrate [continuous PPA preview with Camera Studio](../hardware/EVIDENCE.md#camera-studio-continuous-ppa-preview) behind a build option. Test deadline Stop and subsequent codec access.
- [x] Verify [overlapping hardware recording display and SD writes](../hardware/EVIDENCE.md#camera-studio-recording-and-sd-write-overlap) on generated frames.
- [x] Measure live Studio recording and playback after SD overlap. [19 frames at 4.87 fps source cadence](../hardware/EVIDENCE.md#camera-studio-recording-and-sd-write-overlap).
- [x] Keep CSI running during Studio recording with guarded reader ownership. [51 frames at 7.52 fps AVI cadence and full local playback](../hardware/EVIDENCE.md#camera-studio-continuous-csi-recording).
- [x] Add and host-test recording phase counters and [benchmark synthetic RGB565 packing on Tab5](../hardware/EVIDENCE.md#camera-studio-acquisition-timing).
- [x] Measure [live CSI wait, cache synchronization and parallel RGB565 packing](../hardware/EVIDENCE.md#camera-studio-parallel-rgb565-packing). Both runs played all 51 frames.
- [x] Verify [independent JPEG storage and early CSI reader release](../hardware/EVIDENCE.md#camera-studio-early-csi-reader-release) on Tab5 and simulate slow writes and oversized JPEGs on host.
- [x] Verify [bounded cache synchronization and CSI release before PPA](../hardware/EVIDENCE.md#studio-recording-surface-and-cache-handoffs) on short recordings with full playback.
- [x] Recover isolated short CSI transfers during recording. [Two 58 s tests with full playback and cleanup](../hardware/EVIDENCE.md#studio-discard-recovery) included four recovered discards.
- [ ] Determine why the bridge occasionally emits incomplete frames under load.
- [x] Check [all 46 RGB565 row splits on Tab5](../hardware/EVIDENCE.md#studio-rgb565-preparation-during-sd-writes) with synthetic input and host-test reader ownership.
- [x] Measure [live SD write overlap, playback and timed Stop](../hardware/EVIDENCE.md#studio-live-preparation-during-writes) against 09dc06c on the same card. Input sizes varied.

- [ ] Verify physical Stop, preview renewal after 60 seconds and recording segment rollover on Tab5.

- [x] Measure and optimize the native single-frame preview on Tab5. [88 frames in 17.371 seconds and DMA tail counters](../hardware/EVIDENCE.md#tab5-preview-timing-and-dma-tail), 21/12. Continuous capture remains open.

- [ ] Follow the [portable multimedia acceleration proposal](MULTIMEDIA_ACCELERATION.md) after the alpha. Start with continuous acquisition and validate buffer ownership before codec work.

- [x] Compare [Tab5 PPA preview presentation](../hardware/EVIDENCE.md#tab5-ppa-preview-presentation) with CPU rendering on generated frames.
- [ ] Verify live preview timing, color, Stop and a subsequent recording after enabling PPA.
- [x] Verify [Tab5 PPA playback rotation](../hardware/EVIDENCE.md#tab5-ppa-playback-rotation) with guarded pixels, SD playback and original cadence.
- [x] Connect [Camera Studio](STATUS.md#desktop-camera-studio--2026-12-20) to the native capture service. Standby and playback passed on Tab5. Generated frames passed preview, JPEG and AVI storage tests on Tab5.
- [x] Restore the foreground after native Tab5 console video commands. [Host pixel comparison and device error path](../hardware/EVIDENCE.md#tab5-console-video-cleanup) passed.
- [ ] Verify visual recovery after successful console playback and investigate [intermittent startup and USB response](../hardware/OPEN_QUESTIONS.md#uq-034).
- [x] Add [continuous preview and segmented recording](../hardware/EVIDENCE.md#camera-studio-stop-controls) to Camera Studio with stop controls. Timed hardware probe and host tests passed.
- [x] Confirm [on-screen STOP](../hardware/EVIDENCE.md#camera-studio-stop-controls) during preview, recording and playback. Owner verified all three on Tab5.
- [ ] Verify Esc and Space, short and held taps, file rollover and SD exhaustion on Tab5.
- [ ] Validate repeated real-scene preview, photo, recording and playback through the desktop, including return to the wallpaper and shell.

- [x] Native SCCB transport: read with a 16-bit register address and repeated START, plus byte write; serialized I2C service. HOST-TESTED.
- [x] Read-only identification API SC2356/SC202CS (`0x36`, PID `0xEB52`), host tests and P4 structural build (initial delivery on 08/12; the physical test and shell were completed later, see below). [Evidence](../hardware/EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08).
- [x] Research of the Tab5 `espp` component (MIT, commit `0f465387`): software reference for active-low CAM_RST and 10 ms/20 ms timing; does not confirm assembly nor electrical specification and starts CSI/ISP. No code ported. [Evidence](../hardware/EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08).
- [x] Physical identification of the SC2356 via the native `camera probe` command: P6/CAM_RST in the official BSP state and PID `0xEB52` read on Tab5, without GPIO36/CSI. The first attempt at boot failed with I2C BUSY; original app restored. [Evidence](../hardware/EVIDENCE.md#sc2356-physical-identification-via-native-camera-probe--2026-12-09).
- [x] Native manual MCLK control: `camera mclk on|off`, LEDC timer 1/channel 0 and nominal 5 kHz preservation on the backlight; host tests and P4 image passed. **NOT RUN on hardware**; do not use in the verified profile without GPIO36 (`off` also drives the pin). [Audit](../audits/native-camera-mclk.md).
- [x] Native SC2356 RAW8 1280x720 table (130 writes), exact comparison with the Espressif snapshot and host tests 3/3. **HARDWARE-TESTED only by a warm/standby RAM probe:** PID, RAW8/1280x720/stream-off readbacks and expected PI4IO configuration/latch bits passed; the physical CAM_RST voltage was not measured. The manual shell command remains NOT RUN. MCLK, CSI/ISP and capture remain out of scope. [Evidence](../hardware/EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10) and [audit](../audits/native-camera-raw8-mode.md).
- [x] Port the sensor stream-on/off control (`0x0100`) with readback and pre-DMA PSRAM cache synchronization (**HOST-TESTED**, without CSI/ISP/GDMA integration or physical capture; build/tests `tab5_camera_test` and `psram_window_test` passed). Espressif stream source `sc202cs.c` rev. `035775e81d911ebb6aee57e55fcb969c97331e54`, Apache-2.0; no external runtime. [Status](STATUS.md#base-de-source-para-a-captura-one-shot--host-tested-incompleta) and [audit](../audits/native-camera-csi-isp-boundary.md#host-tested-source-groundwork--not-frame-capture).
- [x] Reverse engineering on the preserved desktop: 30 and 120 frames received on Tab5, with GPIO36 verified without output and without LEDC before, during and after the second test. **HARDWARE-TESTED only on the reference**; not a native capture. [Evidence](../hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10).
- [ ] UQ-027 (remaining) — native warm/standby mode passed on the isolated probe; the physical assembly/route, MCLK waveform, electrical margins and cold boot remain unvalidated. [Open questions](../hardware/OPEN_QUESTIONS.md) and [evidence](../hardware/EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10).
- [ ] One-shot RAW8 capture with full extent (UQ-031): three initial boots stopped before enabling GDMA; the third located `CTL1` (`+0x1C`, request `0x00108840`, readback `0x000F87C0`). In a later protected attempt (19/12), 27 MJPEG returns were recorded with `0x383FF` items versus `0x38400`; the one-item tolerance is diagnostic only, the 28th did not return and the 30-frame AVI was not finalized. This does not qualify the full extent nor the active stop; UQ-016/UQ-029/UQ-031 remain open. [Initial evidence](../hardware/EVIDENCE.md#protected-raw8-capture-probe-stopped-at-gdma-configuration--2026-12-14), [protected attempt](../hardware/EVIDENCE.md#2026-12-19-protected-csiisp-run-natural-completion-only) and [audit](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).
- [ ] UQ-014/UQ-016 — define runtime ownership of VO3 and of the MIPI/ISP/GDMA/IRQ resources, without interfering with the active DSI; the current probes are boot-only. [Audit](../audits/native-camera-csi-isp-boundary.md).
  - [x] DMA destination gate rejects `DONE` with error/active channel; a clean `DONE` or an already present `CH_DISABLED` only passes with channel/ABORT inactive before the request. After a disable request, it requires `CH_DISABLED` and channel/ABORT inactive (**HOST-TESTED; P4 build PASS**). [Audit](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).
  - [x] Reorder teardown to wait for the GDMA terminal condition before disabling the bridge and stopping/resetting the ISP; a timeout returns before those steps (**HOST-TESTED**; hardware validated only natural completion, without an active stop request). Does not close CSI-host reset, active CSI drain, UQ-016 or UQ-031. [Status](STATUS.md#stop-gdma-antes-do-teardown-ispbridge--2026-12-19) and [evidence](../hardware/EVIDENCE.md#2026-12-19-bounded-camera-gdma-stop-gate-before-isp-teardown).
    - [x] Record the protected attempt of the CSI/ISP path: 28 samples with `dma_state_before_stop=0`, `dma_stop_requested=0`, status `0xA` and `dma_drained=1`; 27 returns and 27 MJPEG frames before the 35 s window ended at the 28th. **HARDWARE-TESTED limited**; active stop remains NOT RUN, an incomplete AVI may be on the SD, restore logs indicate USB without media and cleanup not confirmed; original app restored/verified. [Evidence](../hardware/EVIDENCE.md#2026-12-19-protected-csiisp-run-natural-completion-only).
  - [x] Per-resource ownership: VO3/2500 mV shared; DSI, CSI, ISP, MIPI clock/reset and DW-GDMA channel 0 exclusive. The display reserves everything at boot and, after the DSI setup, keeps only VO3/DSI/GDMA0; the camera can reserve VO3/CLKRST/CSI/ISP and cancel before the first effect (**HOST-TESTED**; product boot on Tab5 with LCD/touch/graphics without fatal and original firmware restored, 10/12). [Evidence](../hardware/EVIDENCE.md#native-mipi-per-resource-ownership-and-display-settle--2026-12-10).
  - [x] LCD stream local to DW-GDMA channel 0 and to the CLKRST DSI fields: CSI/ISP clock/reset fields may change and other channels may run without bringing down the LCD; shared IRQ 24 with demux by `INTSTATUS0` and per-channel attach (**HOST-TESTED**; product smoke on Tab5 with LCD/touch/graphics without fatal in 60 s and original firmware restored, 10/12; a 256-byte M2M on CH2 completed with the LCD active, but this is not coexistence with capture). [Evidence](../hardware/EVIDENCE.md#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10) and [M2M/IRQ proof](../hardware/EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06).
  - [x] Reserve Maia channel 1 (DW-GDMA CH2) and require the camera claim in a scheduled core0 task with a read-only readback of the CSI/ISP reset/clock fields and channel idle before any write (**HOST-TESTED; P4 build PASS**). Channel 1 is a native allocation policy, it does not derive from the CSI=1 handshake.
  - [x] Classify the `0xFFFFFFFF` readback of the CH1 signal by the Espressif register defaults; accept only writable bits uniformly default-on or masked, refusing a partial state. On Tab5 the read-only preflight returned `claim=0 cancel=0 reason=0`, without effect, IRQ or transfer; original app restored and hash verified. [Evidence](../hardware/EVIDENCE.md#camera-dma-channel-reservation-and-parked-state-preflight--2026-12-11).
  - [x] Qualify runtime attach/detach of Maia channel 1 on the shared IRQ route while LCD/touch are ready: CLIC line `0x12`, callback did not fire, CH2 signal was masked only with enable/suspend/abort/status/FIFO stopped and restored after detach. **HARDWARE-TESTED limited, without DMA/CSI/ISP**; host covers dispatch of a simulated pending event and refusal of detach with a pending status. Original app/hash restored. [Evidence](../hardware/EVIDENCE.md#channel-1-dw-gdma-irq-attachdetach--2026-12-11).
  - [x] Generate a real pending event and observe the callback on Maia channel 1: 256-byte SRAM M2M copy on CH2, status `DMA_TFR_DONE=0x2`, CLIC line `0x12`, callback once, with LCD active; original configuration restored and original app verified. **HARDWARE-TESTED limited**; does not activate CSI/ISP/sensor and the owner stays in quarantine until reset. [Evidence](../hardware/EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06).
  - [x] Verify active stop of Maia channel 1 with isolated SRAM M2M: `CHEN0=2`, disable request, `CH_DISABLED=0x40000000` in three polls, partial prefix of 1.072 bytes, guards/stability/restore PASS. **HARDWARE-TESTED limited**; it is not CSI/ISP nor camera teardown. [Audit and capture](../audits/native-vdma-camera-channel-stop.md).
  - [ ] Validate the camera route/handshake and availability against external producers; the physical pending event above came from SRAM M2M, not from CSI. Coexistence during capture, streaming and post-effect teardown remain pending. [Open question](../hardware/OPEN_QUESTIONS.md).
  - [ ] Post-effect camera teardown/release (UQ-015/UQ-016).
- [x] Physical identification of the sensor and integration of the SCCB driver via `camera probe`; PID `0xEB52` confirmed on Tab5. [Evidence](../hardware/EVIDENCE.md#sc2356-physical-identification-via-native-camera-probe--2026-12-09).
- [x] Define the minimal CSI/ISP boundary for a single RGB565 1280x720 capture (**DESIGN**; no code or physical activation). [Audit](../audits/native-camera-csi-isp-boundary.md).
- [x] Define the ownership, states, timeout and partial-failure contract of the single capture (**DESIGN**; no API or implementation). [Audit](../audits/native-camera-csi-isp-boundary.md#proposed-one-shot-runtime-contract).
- [x] Implement and test the private host-only capture transition model (**HOST-TESTED; not integrated into the firmware, no MMIO**). [Audit](../audits/native-camera-csi-isp-boundary.md#host-only-capture-session-model--2026-12-09).
- [x] Implement and test the host-only logical lease model (**HOST-TESTED; persistent DSI/VO3/GDMA claims separated from per-operation buffer/IRQ; a common stop does not release persistent claims; teardown must be explicitly marked as verified**). No runtime integration, GDMA channel, IRQ source or MMIO; UQ-014/UQ-016 remain open. [Audit](../audits/native-camera-csi-isp-boundary.md#host-only-shared-resource-lease-model--2026-12-09).
- [x] Trace the DSI owner/lifetime before integrating leases: VO3/MIPI and the DSI GDMA configuration persist after the refresh stop; only buffer/PSRAM and IRQ route are released in the current cleanup. **Code audit; no implementation or physical test.** UQ-014/UQ-016 remain open. [Audit](../audits/native-camera-csi-isp-boundary.md#native-dsi-runtime-owner-and-serialization-trace-2026-12-09).
- [x] Implement the SoC MIPI ownership coordinator and reserve the display before the native DSI setup. **HOST-TESTED; structural P4 build PASS.** The lock serializes only the state; persistent reservation without release. No camera claim, CSI/ISP/DMA, physical channel/IRQ, teardown or physical test. UQ-014/UQ-015/UQ-016 remain open. [Contract and limits](../audits/native-camera-csi-isp-boundary.md#runtime-soc-owner-coordinator--2026-12-10).
- [x] Qualify a full-frame M2M write to a PSRAM destination: 450 blocks/1.843.200 bytes, content, guards, cache handoff and restore verified on the nominal 200 MHz warm profile (**HARDWARE-TESTED; not a camera capture**). UQ-007 remains open for CSI/ISP, runtime ownership and coexistence with the display. [Audit](../audits/native-psram-dma-write.md) and [evidence](../hardware/EVIDENCE.md#native-full-frame-psram-dma-destination-write--2026-12-10).
- [ ] MIPI CSI and ISP
  - [x] Audit pinned sources: handshake CSI=1 is a peripheral ID, not the channel index; TRM v0.4 and HAL diverge on the HADR unit, and the RAW8→RGB565 path computes the GDMA size with a BPP different from the output capacity (**DESIGN; no effect or physical test**). [Audit](../audits/native-camera-csi-isp-boundary.md#pinned-csiisp-geometry-and-handshake-reconciliation--2026-12-12) and [evidence](../hardware/EVIDENCE.md#pinned-csiisp-source-geometry-review--2026-12-12).
  - [x] Derive a geometry candidate from TRM v0.4 for compact 1280x720 RGB565, without padding between lines: HADR=320, 230.400 64-bit items (`BLOCK_TS=230.399`) and 1.843.200 bytes (**DESIGN; not validated on hardware**). The pinned driver computes half the size from the RAW8 input; do not treat this as proof of a defect. [Audit](../audits/native-camera-csi-isp-boundary.md#trm-derived-csi-bridge-and-frame-size-candidate) and [evidence](../hardware/EVIDENCE.md#pinned-csiisp-source-geometry-review--2026-12-12).
  - [x] Audit start/stop against TRM v0.4 and pinned sources (**DESIGN; no effect or physical test**): the TRM requires waiting for `CH_DISABLED` before ISP/host reset; the reference does not wait, uses a different order and fails cleanup on the first error. Also recorded the TRM `RST_EN_CSI_BRG` contradiction, the linked-list/contiguous divergence and the `ISP_EN`/`MIPI_DATA_EN` order. [Audit](../audits/native-camera-csi-isp-boundary.md#pinned-csiisp-lifecycle-audit-2026-12-12) and [evidence](../hardware/EVIDENCE.md#pinned-csiisp-lifecycle-source-comparison--2026-12-12).
  - [x] Reconcile the current TRM v1.0 source (**DESIGN; no physical effect**): `RST_EN_CSI_BRG` polarity = 1 reset/0 release; use the CSI-specific linked-list procedure, one-entry `LAST=1` candidate in internal memory; distinguish block/DMA completion from `CH_DISABLED`; previous geometry confirmed. Physical use was not tested. [Audit](../audits/native-camera-csi-isp-boundary.md#current-official-trm-v10-follow-up-2026-12-12) and [evidence](../hardware/EVIDENCE.md#current-esp32-p4-trm-v10-camera-procedure-reconciliation--2026-12-12).
  - [x] Reconcile stop/drain in TRM v1.0 (**DESIGN; no implementation or physical test**): request channel disable and wait for `CH_DISABLED_INTSTAT`; do not use `DMA_TFR_DONE`, `CH_SUSP` or a supposed `FIFO_EMPTY` as confirmation. Timeout/partial cleanup requires quarantining the channel and buffer. UQ-016 remains open for implementation and validation; UQ-029 remains open for the position/release of the bridge reset. [Audit](../audits/native-camera-csi-isp-boundary.md#trm-v10-reset-and-vdma-stopdrain-source-reconciliation--2026-12-14) and [evidence](../hardware/EVIDENCE.md#trm-v10-csi-reset-and-vdma-stopdrain-reconciliation--2026-12-14).
  - [x] Extend the private host-only model to separate DMA completion, disable request and `CH_DISABLED` confirmation; without confirmation, it keeps leases in quarantine. Build and focused CTest **PASS**; no MMIO, event synchronization, reset, capture or physical validation. [Audit](../audits/native-camera-csi-isp-boundary.md#host-only-dma-completion-and-stop-acknowledgement--2026-12-12).
  - [x] Port parked CSI access from the reference: host → bridge → D-PHY configuration clock. **HARDWARE-TESTED:** two boots with version `0x3135302A` and LCD 133→460 frames, without error/timeout; original app restored and verified. Fixed the PSRAM guard that brought down the LCD when releasing the CSI resets. No reception, active ISP, camera DMA or streaming sensor. [Evidence](../hardware/EVIDENCE.md#native-parked-csi-access-with-lcd-refresh--2026-12-12).
  - [x] Program and read the D-PHY test port following ESP-IDF v5.4.2: code `0x44`, written value `0x0E`, readback `dphy_test_dout=0x0E`; host 6/6, structural P4 image and two Tab5 boots passed with LCD 133→460 and restore verified. **PHY shutdown/reset asserted; CSI RX disabled.** [Evidence](../hardware/EVIDENCE.md#native-parked-d-phy-test-port-writereadback--2026-12-12).
  - [x] UQ-028 — correlation with the reference capture on the same Tab5 validates the `0x07` selection for the 576 Mbps/one-lane profile (it does **not** validate the electrical rate nor native readiness). The textual divergence with the TRM remains documented; UQ-016 still governs the integrated reset/stop flow. [Evidence and limits](../hardware/EVIDENCE.md#csi-d-phy-frequency-selection-correlated-with-reference-capture-2026-12-12) and [audit](../audits/native-camera-csi-isp-boundary.md#csi-d-phy-frequency-selection-correlation-2026-12-12).
  - [x] D-PHY reached STOPSTATE in a protected probe following the ESP-IDF v5.4.2 bridge claim sequence: host `0x3135302A`, STOPSTATE `0x00010001`, sensor in standby, ISP reset, no frame/DMA; app restore verified. HARDWARE-TESTED only for link readiness. The TRM/driver divergence remains in UQ-029; photo/video not yet demonstrated. [Evidence](../hardware/EVIDENCE.md#native-d-phy-stopstate-from-source-sequence--2026-12-14).
  - [x] Isolate the bridge module clock: with this clock on and bridge/ISP in reset, without issuing the internal clock enable write, the host read hung at `stage=0x28`. The pre-existing state of the internal clock was not read. **HARDWARE-TESTED, negative result**; `probe_pass=false`, without fatal, original app restored/verified. [Evidence](../hardware/EVIDENCE.md#csi-bridge-module-clock-only-host-access-probe--2026-12-13).
  - [x] Access the CSI host after the reset pulse/release with `CSI_ENABLECLK=0`: `HOST_CTRL=0x2` confirmed lane clock off and config clock on; host `0x3135302A`, LCD 32→61 without error, original app restored/verified. **HARDWARE-TESTED only for register access**; no STOPSTATE, CSI RX, ISP or DMA. UQ-029/UQ-016 remain open. [Evidence](../hardware/EVIDENCE.md#csi-host-access-with-clock-lane-disabled--2026-12-14).
  - [x] Access the CSI host after the pulse/release with `CSI_ENABLECLK=1` and `CSI_CFG_CLK_EN=0`: `HOST_CTRL=0x1`, version `0x3135302A`, LCD 32→61 without errors and original app restored. **HARDWARE-TESTED only for register access**; this probe does not combine the two gates nor start STOPSTATE/RX/ISP/DMA. [Evidence](../hardware/EVIDENCE.md#csi-host-access-with-configuration-clock-gate-disabled--2026-12-14).
  - [x] Access the CSI host with both `HOST_CTRL` gates off: after confirming `HOST_CTRL=0x1`, clearing `CSI_ENABLECLK` resulted in `HOST_CTRL=0x0` and a new read of version `0x3135302A`. **HARDWARE-TESTED only for register access**; no STOPSTATE, CSI RX, ISP or DMA; original app restored/verified. [Evidence](../hardware/EVIDENCE.md#csi-host-access-with-both-host_ctrl-clock-gates-disabled--2026-12-14).
  - [x] With both `HOST_CTRL` gates off, turn off the D-PHY configuration clock (`phy_clock=0x2A3`) and repeat the host read: version `0x3135302A`, original app restored. **HARDWARE-TESTED only for access to the version register**; no D-PHY readiness, STOPSTATE, CSI RX, ISP or DMA. [Evidence](../hardware/EVIDENCE.md#csi-host-access-with-bridge-and-d-phy-config-clocks-disabled--2026-12-14).
  - [x] Implement and run the CSI Bridge reset-only runner (**HOST-TESTED / HARDWARE ATTEMPTED, ABORTED AT PREFLIGHT**): read-only SC2356 getter for PID/`0x0100`; ISP guard zeroed in the parked preflight; the operation revalidates owner/GDMA/clock/reset under lock and does only the masked `RST_EN_CSI_BRG` pulse `1`→`0` with restore/readback `1`. Host `tab5_camera_test` + `esp32p4_mipi_owner_*`: **27/27 PASS**; P4 flash-XIP image: **build PASS**. On Tab5, `preflight=0x4` (`PARKED_FIELDS`), `write_attempted=0`; the getter and the pulse were not reached. LCD advanced 0x85→0x8D without errors; original app restored with verified hash. [Audit](../audits/native-camera-csi-isp-boundary.md#reset-only-experiment-design-design-not-run-2026-12-14) and [evidence](../hardware/EVIDENCE.md#parked-csi-bridge-reset-field-probe-design-2026-12-14).
  - [x] Identify via a read-only snapshot the field that caused `PARKED_FIELDS=0x4`: `ISP=0x02800000` (mask `0x03800000`); `SYS=0`, `PHY=0`, `RESET=0x38000000`, `NORST=0`. The probe aborted before the getter/reset (`write_attempted=0`), LCD advanced without errors and the original app was restored/verified. [Evidence](../hardware/EVIDENCE.md#parked-csi-bridge-reset-field-read-only-diagnosis-2026-12-15) and [Tab5 capture](../../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/probe-boot-1.log).
  - [x] Decode `ISP=0x02800000` and trace the native boot. The official TRM for chip rev. v1.3 confirms the TRM v1.0 mapping; the pinned ESP-IDF v5.4.2 uses the opposite mapping. No writer was found on the inspected native path. [Evidence](../hardware/EVIDENCE.md#isp-clock-mask-decode-and-native-startup-trace-2026-12-15).
  - [x] Capture read-only `HP_SYS_CLKRST+0xA8` at app entry and before/after `maia_display_init()`: `0x02F82000` at all stages, ISP fields `0x02800000`. The value was already present at app entry; the pre-app origin remains unknown. The runner confirmed `probe_pass=true` and `restore_verified=true`. [Capture and limits](../hardware/EVIDENCE.md#isp-clock-mask-decode-and-native-startup-trace-2026-12-15).
  - [x] Audit the second stage installed at `0x2000`: readback of 23.136 bytes, hash identical to the preserved binaries; manifest points to the ELF and the sibling map is in the build. Symbolized disassembly attributes `+0xA0/+0xA4` to the ADC and `+0x14/+0x30` to MSPI; there is no direct ISP `CTRL25`/`+0xA8` operation in the executable ELF. The TRM v1.0 zero reset does not identify the writer nor confirm POR of revision v1.3; the SDK remains `dirty`. [Readback](../hardware/EVIDENCE.md#read-only-installed-second-stage-bootloader-audit-for-uq-030-2026-12-15) and [ELF/map](../hardware/EVIDENCE.md#installed-second-stage-bootloader-elfmap-follow-up-for-uq-030--2026-12-15).
  - [x] Preserve and verify the whole second-stage region (`0x2000` to `0x7fff`); test USB-JTAG without writing. Connection and subsequent boot confirmed; timeout at the breakpoint, no `CTRL25` sample. [Evidence](../hardware/EVIDENCE.md#usb-jtag-boot-boundary-attempt-for-uq-030--2026-12-15).
  - [x] Run an isolated probe with direct logging in the hooks before/after `bootloader_init()`: `CTRL25=0x02f82000` in both on USB reset. Build `0x5b30`, disassembly without MMIO writes, backup/restore of `0x6000` identical bytes and original app started. The initial sample `before=0` was invalid due to BSS cleared by init and was discarded. [Evidence](../hardware/EVIDENCE.md#isolated-direct-log-bootloader-hook-capture-for-uq-030--2026-12-16).
  - [ ] UQ-030: map the physical source and the origin of the pre-app state (open, does not block capture; the sample is not POR). [UQ-030](../hardware/OPEN_QUESTIONS.md).
  - [x] Run the RAW8 diagnostic with DW-GDMA configuration accepted and stop confirmed on Tab5. **HARDWARE-TESTED for channel start/stop; no frame** (`CH_DISABLED` without `DMA_TFR_DONE`). [Evidence](../hardware/EVIDENCE.md#raw8-csi-dma-start-and-stop-without-frame--2026-12-16).
  - [x] Port and exercise on Tab5 the reference active ISP sequence (RAW8 → RGB565, ESP-IDF v5.4.2 `f5c3654a` + reference `esp_video` `bf044d3`): sensor, CSI, ISP and one GDMA block were activated; the channel completed and the original app was restored. **This does not validate a full frame.** The old PASS markers were reclassified because they reported the framebuffer capacity, without checking the real count. [Evidence](../hardware/EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16).
  - [x] Review semantics in the official ESP32-P4 v1.3 TRM: `STATUS0` reports items actually transferred; the TRM and the `DMA_CFG_UPD_BY_BLK` comment in the pinned ESP-IDF v5.4.2 describe opposite polarities. **Source audit; does not resolve silicon behavior nor validate a frame.** [Evidence](../hardware/EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16) and [audit](../audits/native-camera-csi-isp-boundary.md#esp32-p4-v13-csi-bridge-semantics-vs-pinned-sdk-comments--2026-12-16).
  - [x] Check the destination tail on Tab5: with deferred UART logs, the 16 marked bytes changed on two boots, even with `STATUS0=230399`. The bridge guard passed on those boots and refused the inspection on the three with logs during the capture. **HARDWARE-TESTED limited, no accepted frame.** [Evidence](../hardware/EVIDENCE.md#rgb565-destination-tail-and-uart-timing--2026-12-16).
  - [x] Record and validate telemetry of the 720 lines on two boots: contiguous indices, distinct CRC per line and a non-constant byte range. **HARDWARE-TESTED limited:** without internal sentinels, this does not prove DMA coverage nor camera content; frame rejected and original app restored. [Evidence](../hardware/EVIDENCE.md#interior-rgb565-row-telemetry--2026-12-16).
  - [x] Test a magenta sentinel in the whole buffer: no pixel remained equal to the marker. This supports the overwrite hypothesis, but does not prove every pixel, since a camera pixel may coincide with the sentinel. **HARDWARE-TESTED limited**. [Evidence](../hardware/EVIDENCE.md#visual-diagnostic-frame-with-full-buffer-sentinel--2026-12-16).
  - [x] Show a rotated diagnostic frame on the screen, without acceptance. In the owner's observation, it was upright, without mirroring and with colors close to the reference's. **HARDWARE-TESTED visual limited**: qualitative and brief inspection.
  - [x] Sweep of the final 64 bytes with two deterministic patterns and snapshots at five teardown points: all offsets differed from the pattern on at least one boot; the final eight bytes differed on both; `STATUS0` stayed at `0x383FF`. **HARDWARE-TESTED limited; without accepting a frame or proving safe reuse**. [Evidence](../hardware/EVIDENCE.md#64-byte-destination-tail-sweep-and-teardown-snapshots--2026-12-17).
  - [x] Maia Camera Validation Suite (`tests/hardware/camera/`): local HTML stimuli, A×A/B×B/A×B comparison and tail analyzer. **HOST-TESTED; no hardware run**. [README](../../tests/hardware/camera/README.md).
  - [x] Writing raw RGB565 frames to SD by MaiaRTOS (`MAIA_DIAGNOSTIC_CAMERA_SD_FRAME`, `/sd/MCVS/frame_NNN.rgb565`, with byte-for-byte reread) — **HARDWARE-TESTED** on 2026-12-17: `frame_000` (red) and `frame_001` (blue) written and reread, 1.843.200 bytes each; logs in `maia-rtos-recovery/camera-sd-{red-20261217-1556,blue-20261217-1558}`
  - [x] On-device verification: per-frame `.crc` checked at each boot and 68 final pixels on the serial. The final 4 pixels tracked the scene in red→blue→red, with `frame_002..004` intact between boots. **HARDWARE-TESTED limited** (dark scene, 3 captures). The old `frame_001` was overwritten outside MaiaRTOS. [Evidence](../hardware/EVIDENCE.md#on-device-sd-frame-verification-and-scene-tracking-tail--2026-12-17).
  - [ ] Export full raw RGB565 frames to the Mac, from both MaiaRTOS and the reference firmware, and run the suite with the monitor (red → blue → red).
  - [x] Qualify STATUS0=N−1 on the camera channel with [66 checked SRAM copies on two boots](../hardware/EVIDENCE.md#camera-channel-sram-rearm), 21/12.
  - [x] Distinguish a full synthetic RGB565 block from an eight-byte short copy on CH2 in [200 MHz PSRAM](../hardware/EVIDENCE.md#camera-channel-psram-extent) on two Tab5 boots, 21/12.
  - [x] Check every 64-bit item and sample bridge depth at five teardown stages in [58 live preview frames](../hardware/EVIDENCE.md#live-csi-preview-coverage) across two Tab5 boots, 21/12.
  - [x] Check both adjacent 128-byte guard lines in 58 previews and compare RGB565 packing and row spacing on four CRC-verified [native captures](../hardware/EVIDENCE.md#guarded-csi-preview-and-archived-layout-measurements), 21/12.
  - [x] Collect aggregate red and bit-15 counters in [28 guarded frames](../hardware/EVIDENCE.md#bright-red-preview-counters). High-bit interpretation remains inconclusive.
  - [x] Compare [27 native bridge byte order reads](../hardware/EVIDENCE.md#csi-bridge-byte-order) with the preserved reference ELF initialization, 21/12. Both have byte swap disabled.
  - [ ] Confirm the live CSI/ISP extent and geometry behind STATUS0=0x383FF. Verify bridge drain before continuous preview.
  - [ ] Validate the extent in the buffer interior, stride and RGB565 format against the working reference, and qualify CSI Bridge draining with the full capture. [UQ-031](../hardware/OPEN_QUESTIONS.md#uq-031).
  - [ ] Consecutive frames and oriented/rotated preview on the LCD in production, only after UQ-031 accepts a full frame.
  - [ ] Resolve/document the order divergence TRM v1.0 §43.7.1.1 vs. the bridge claim in the ESP-IDF v5.4.2 reference and close UQ-016 for teardown; the existing diagnostic capture does not close these contracts. [UQ-029](../hardware/OPEN_QUESTIONS.md) and [UQ-016](../hardware/OPEN_QUESTIONS.md).
  - [ ] Resolve the position/release of the reset pulse in the combined flow (§39.7.1/§39.7.5 versus §43.7.1.1). Errata v1.6 does not resolve the text, but the port follows the reference implementation already used for parked access. [Audit](../audits/native-camera-csi-isp-boundary.md#official-errata-cross-check-for-the-csiisp-reset-sequence--2026-12-12) and [UQ-016](../hardware/OPEN_QUESTIONS.md).
  - [ ] Close UQ-031: prove the output extent, stride, guards/cache and bridge draining; then qualify teardown/release under UQ-016. The active DMA block was exercised, but the frame was not accepted and the bridge retained depth 961. [Open questions](../hardware/OPEN_QUESTIONS.md).
- [ ] PPA
- [x] [Measure native two-core playback and packed recording](../hardware/EVIDENCE.md#camera-studio-video-timing-and-p4-playback) on Tab5, 22/12. Normal timing follows the AVI header. Read-only JPEG/DMA2D/PPA clock snapshot verified.
- [x] Test [Tab5 hardware MJPEG playback](../hardware/EVIDENCE.md#tab5-hardware-mjpeg-playback) with SD input, pacing and per-frame software fallback.
- [x] Verify [guarded JPEG decode](../hardware/EVIDENCE.md#tab5-native-jpeg-decode-probe) and alternating PPA transactions on Tab5.
- [x] Verify [Tab5 hardware MJPEG recording](../hardware/EVIDENCE.md#tab5-hardware-mjpeg-recording) and guarded JPEG/DMA2D ownership on synthetic input.
- [ ] [UQ-033](../hardware/OPEN_QUESTIONS.md#uq-033) Compare live recording colors and throughput with software and verify interactive Stop on the accelerated build.
- [x] Native JPEG on Tab5: encode an RGB565 diagnostic capture, save it to SD and automatically copy only the new JPEG to `/usb/Temp`. Check size and CRC at the destination, and open the photo on the Mac at 1280×720. Preserve the SD if USB fails and do not signal a successful export. Done: `photo_000.jpg`, 97.487 bytes, CRC `aaf244d7` identical on SD, USB and Mac. [Evidence](../hardware/EVIDENCE.md#native-jpeg-photo-from-sd-to-usb--2026-12-17).
- [x] Fix the photo color (green cast): native gray-world AWB applied in encoding; the owner confirmed natural color, equal to the FreeRTOS reference. [Evidence](../hardware/EVIDENCE.md#native-gray-world-white-balance-for-jpeg--2026-12-17). For MJPEG, evaluate moving the gains to the ISP CCM.
- [x] Fix `cp *.jpeg <directory>` in the native shell: two SD sources copied and reread on the flash drive on Tab5. [Evidence](../hardware/EVIDENCE.md#native-shell-wildcard-copy-from-sd-to-usb--2026-12-17).
- [x] MJPEG clip capture and viewing: the owner watched and confirmed “O vídeo ficou bom.” [“The video looks good.”] The review is visual and does not close UQ-031.
- [x] Speed up JPEG for MJPEG: butterfly DCT and reciprocal quantization, with bit-for-bit identical output; ~0,36 s encoding per 1280×720 frame. The SDMMC write busy budget returned to the specification (500 ms) after the regression exposed by 360 MHz (17/12). [Evidence](../hardware/EVIDENCE.md#fast-jpeg-dct-and-sdmmc-write-busy-budget--2026-12-17)
- [x] Record a diagnostic MJPEG clip on Tab5: 30 captures in the same boot (channel/bridge/ISP/stream reuse verified), 640×360 AVI at ~0,91 fps, copied to USB and validated on the Mac with ffprobe/ffmpeg; the owner watched and confirmed that the video looks good (18/12). Acceptance is diagnostic and tolerates 1 final DMA item (UQ-031). This does not release the production preview. [Evidence](../hardware/EVIDENCE.md#diagnostic-mjpeg-clip-with-30-same-boot-captures--2026-12-18)
- [x] Extend and validate on Tab5 the PSRAM CPU window to 8 MiB, including a full write/read test, 128 MMU entries and restore. **HARDWARE-TESTED limited**; concurrent cache/DMA, cold initialization, full 32 MiB and camera buffers remain pending. [Evidence](../hardware/EVIDENCE.md#native-mapped-psram-window-extended-to-8-mib--2026-12-18) and [audit](../audits/native-psram-window.md#8-mib-extension--2026-12-18).
- [x] Host-only interval ownership model of PSRAM buffers: rejects overlap, overflow and reuse of a stale token; quarantine retains the range (**HOST-TESTED**, synthetic addresses; no allocator or runtime integration). [Audit](../audits/native-psram-buffer-ownership.md).
- [x] Verify 30 natural DMA completions per sensor start with a single guarded discard buffer on [two Tab5 boots](../hardware/EVIDENCE.md#native-csi-burst-rearm), 21/12. Only the final frame is displayed.
- [x] Measure [two guarded capture buffers with CPU rendering](../hardware/EVIDENCE.md#overlapping-csi-capture-and-preview) on Tab5, 22/12. Polling diagnostic only, 8.24 renders/s including setup and teardown. This run used task polling.
- [x] Verify [CH2 interrupt rearm](../hardware/EVIDENCE.md#ch2-interrupt-rearm) with one and two buffers on Tab5, 22/12. Each burst accepted one polled completion and 29 IRQ completions. The two-buffer diagnostic rendered 8.25 frames/s.
- [x] Profile and optimize [preview steps](../hardware/EVIDENCE.md#preview-phase-timings) on Tab5, 22/12. Two-buffer IRQ diagnostic rendered 11.37 frames/s across two boots. CPU drawing remains the largest measured cost.
- [ ] Implement a continuous CSI stream in MaiaRTOS: native queue/rearming, buffers with explicit ownership/cache and safe backpressure/drop; validate 30 transfers in a single stream on Tab5. UQ-031 remains separate. [UQ-032](../hardware/OPEN_QUESTIONS.md#uq-032)
  - [x] Host-only model of the handoff policy: free/ready/in-consumption buffers, backup/drop under pressure, tokens against stale release and stop decision at the next safe boundary. **HOST-TESTED**, synthetic 64-byte frames; no DMA/IRQ/task integration, real cache or physical test. [Audit](../audits/native-camera-stream-handoff.md).
  - [x] Compose the model with interval leases: overlap with the display rejected without partial claims; `STOP`/active consumers do not release memory; release requires reported quiescence and preserves old tokens as stale. **HOST-TESTED**, synthetic addresses; not integrated with the runtime owners nor accepted on hardware. [Audit](../audits/native-camera-stream-handoff.md).
  - [x] Trace the owner/buffer/teardown of the current native capture. **Code audit:** the one-shot probe takes the LCD backbuffer; teardown does not demonstrate the required `CH_DISABLED` ACK and the MIPI owner stays in quarantine. [Trace](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).
  - [x] Implement abort of the LCD lease on cache/DMA preparation failure: on the healthy path it returns ownership without presenting the buffer and requires full preservation before reuse; if PSRAM is faulted, it retains resources fail-closed. **HOST-TESTED**, focused CTests 3/3 PASS. The RAW8 link remains 112 bytes above `SRAM_LOW`, the same as baseline `b8555e0`; hardware **NOT RUN**. This does not resolve UQ-016/UQ-031.
- [ ] After validating the continuous stream, add LCD preview during recording.

## Known pending items (for the end)

Items that do not block the port. They are recorded to be handled before
or during F10, after the drivers are integrated.

**Application work after Camera Studio (owner priorities, 2026-12-20)**
- [x] [Inventory LVGL widget families, controls and event codes](MAIASCRIPT_LVGL.md) against the native P4 images and MaiaScript libraries.
- [x] [Run the current MaiaScript controls and three existing applications on macOS](../../maiascript/desktop/README.md) with automated RV32 and Tk interaction tests.
- [x] Exercise portable slider dragging, checkbox presses, Switch and Bar in the RV32 gallery and test native pointer dispatch on the host.
- [x] Run the [scripted Tab5 pointer checks](../hardware/EVIDENCE.md#maiascript-gallery-on-tab5) and live Tk tests with the new controls and ListView selection.
- [ ] Verify physical drag, toggles, list selection and close on Tab5. Check the touch read warning on interactive startup.
- [x] Add portable Dropdown, Roller, SpinBox and virtual ListView scrolling. Verify selection across the viewport with live Tk and [scripted Tab5 input](../hardware/EVIDENCE.md#maiascript-selectors-on-tab5).
- [ ] Check physical selector input and rendering using the [Tab5 procedure](../../maiascript/desktop/README.md#selectors-on-tab5).
- [x] Add Arc, LED, Spinner and Scale with optional timer periods. Validate on Tk and with [scripted input and a timed revolution on Tab5](../hardware/EVIDENCE.md#maiascript-meters-on-tab5).
- [x] Restore the suspended parent after nested USB direct drawing. Verify [four Tab5 exits](../hardware/EVIDENCE.md#serial-gui-return-on-tab5) and first-press handling in the host tests.
- [x] Verify Meters controls and X on the physical Tab5 over USB. The owner confirmed return to the desktop on [7319093](../hardware/EVIDENCE.md#serial-gui-return-on-tab5).
- [ ] Check the exact first gesture after cold boot and brightness and scale endpoints using the [Meters procedure](../../maiascript/desktop/README.md#meters-on-tab5).
- [x] Implement portable ButtonMatrix and Keyboard, integrate Notes and verify [scripted Tab5 input](../hardware/EVIDENCE.md#maiascript-touch-keyboard-on-tab5) and Mac editing.
- [ ] Verify physical key taps and cancellation using [Keys on Tab5](../../maiascript/desktop/README.md#keys-and-notes-on-tab5).
- [ ] Check global variable increment and decrement in the RISC-V code generator with focused compiler regressions.
- [x] Run the unchanged SciCalc RV32 module in the [C++ LVGL/SDL2 VM](../../maiascript/desktop/README.md#native-rv32-vm) on macOS. Verify mouse, keyboard, results and close.
- [x] Test the same SciCalc module on Apple Silicon and Intel macOS via Rosetta.
- [x] Verify the [VM workflow](https://github.com/souzamonteiro/maia-rtos/actions/runs/52841121046) on Linux and Windows and the MinGW build through Wine.
- [x] Test Alarm countdown, SDL dummy audio, reset and close on macOS and Wine.
- [ ] Verify audible output with the [interactive Alarm](../../maiascript/desktop/README.md#native-rv32-vm).
- [x] Extend the [host LVGL adapter](../../maiascript/desktop/README.md#widget-gallery-in-the-lvgl-vm) to gallery pointer gestures, line drawing and modal dialogs.
- [x] Exercise [Selectors, Meters, Keys and Notes](../../maiascript/desktop/README.md#selectors-meters-keys-and-notes) in the LVGL VM, including file isolation for Notes.
- [x] Exercise Keep editing and Discard in the native VM Notes close prompt with automated Cocoa button clicks.
- [x] Measure the [native LVGL label and button](MAIASCRIPT_LVGL.md#native-off-screen-measurement--2026-12-31) and verify off-screen input and teardown on the host.
- [x] Run the [off-screen probe on Tab5](../hardware/EVIDENCE.md#native-lvgl-off-screen-probe-on-tab5), check existing module return paths and verify Studio restoration.
- [x] Verify [physical touch, X and desktop return](../hardware/EVIDENCE.md#visible-lvgl-window-on-tab5) and retest Notes, Keys, Meters and Selectors.
- [ ] Retest Alarm and SciCalc on the compact window build and verify timeout recovery.
- [ ] Expose LVGL widgets, controls and events to MaiaScript while preserving existing applications.
- [x] Publish the [native MaiaScript manuals and checked examples](../../maiascript/docs/manual/README.md) using the MaiaRTOS implementation as the syntax baseline.
- [x] Fix the native compiler [control flow and expression regressions](../../maiascript/tests/control_flow.py), typed UI factories and qualified imports. Check [two compiled modules on Tab5](../hardware/EVIDENCE.md#native-maiascript-control-flow-on-tab5).
- [x] Check [on-device compilation and SD round trips](../hardware/EVIDENCE.md#on-device-maiascript-compilation-and-sd-round-trip) on Studio and the updated compact diagnostic image, including recovery after an invalid break.
- [x] Verify [native modinfo digests](../hardware/EVIDENCE.md#native-modinfo-sha-256-on-tab5), both compiler outputs and manifest diagnostics.
- [x] Inventory [module symbols](../../maiascript/docs/manual/bindings.md) and test [app.hasArg](../hardware/EVIDENCE.md#maiascript-launch-arguments-on-tab5).
- [x] Wrap timers, bounded file reads and beeps. Check [Tab5 services](../hardware/EVIDENCE.md#maiascript-timers-bounded-input-and-beep-on-tab5) and VM interactions.
- [x] Map [desktop /sd](STATUS.md#desktop-vm-mounted-sd-directories--2027-01-01) to an explicit host folder, including read-only and mounted exFAT tests.
- [ ] Confirm the Mac folder picker and Notes on removable media using a disposable test folder.
- [x] Support [persistent desktop MaiaKV](STATUS.md#persistent-desktop-maiakv--2027-01-01) and verify cross-process access, rollback and recovery.
- [x] Verify [native Result ownership](STATUS.md#native-maiascript-result-values--2027-01-01), propagation, deferred cleanup and repeated KV reads. Copies share pointer payloads.
- [x] Expose [byte length, comparison and prefixes](STATUS.md#maiascript-text-services--2027-01-01) on Tab5 and the desktop VM.
- [x] Check [binary buffer operations](STATUS.md#maiascript-byte-buffers--2027-01-01) on Tab5 and the VM, including overlap and VM memory limits.
- [x] Verify [console text and integer output](STATUS.md#maiascript-console-output--2027-01-01) on Tab5 and in the desktop VM.
- [x] Support [native printf float promotion and RV32 argument placement](../hardware/EVIDENCE.md#maiascript-floating-printf-on-tab5). Verify mixed integer and float output on Tab5.
- [x] Verify [clocks and blocking delays](../hardware/EVIDENCE.md#maiascript-clocks-on-tab5) on Tab5, the desktop VM and the compiler emulator.
- [x] Provide library declarations and desktop hooks for [all 54 current loader symbols](STATUS.md#maiascript-loader-coverage--2027-01-01), including strncpy and touch queries.
- [ ] Confirm [physical touch polling on Tab5](../hardware/EVIDENCE.md#maiascript-bounded-text-copy-and-touch-queries-on-tab5) during an actual press and release. Investigate persistent unavailable samples.
- [ ] Map the full public MaiaRTOS API to MaiaScript and test each binding.
- [ ] Complete the remaining [POSIX work](POSIX_MINIMAL.md).
- [ ] Locate the prior browser project. Evaluate an LVGL HTML widget and a MaiaScript browser using it.

**Camera (F8)**
- [ ] After the first POC with the full desktop, resume the remaining investigation of [UQ-031](../hardware/OPEN_QUESTIONS.md#uq-031): `STATUS0` semantics, extent/stride against the reference and general frame acceptance. This does not block the diagnostic JPEG nor replace the reuse validation required for MJPEG.

**Display (F0)**
- [ ] Measure the refresh intervals on the device; the flicker was resolved with double buffering, but the original cause was not measured.

**Runtime/Desktop (F1/F4)**
- [ ] Opening the desktop after Files in the same session failed with `Native graphics transaction failed` (also on the build without high SRAM); reconfirm after the 26/11 changes, which already passed Files → desktop in a warm-reset test.
- [ ] Confirm that the ~15 s delay between touching the icon and Files opening disappeared with the full `.mobj` read (Files 16,8 s → 9 ms, 26/11).

**SD (F2)**
- [ ] Real transport failures on Tab5: host and diskio simulations do not replace the physical test.
- [ ] Physical card removal: slot hard to access with the keyboard installed. DET is NC: the driver does not distinguish removal from other failures nor signal `NO_MEDIA`.
- [ ] Power loss during SD operations: requires specific authorization and a safety plan for the media.

**Peripherals (F3)**
- [ ] RTC: define the date/time source/value and authorize initialization; do not set it automatically.
- [ ] INA226: repeat under a known load to qualify current and power magnitude/direction (owner without a reference load at the moment).
- [ ] Battery: confirm polarity/semantics of the charge signal and define a state-of-charge method before displaying a percentage.

**USB flash drive (F6)**
- [ ] Explain why the same SanDisk sometimes enumerates as `13fe:6000` and responds `02/3A/00` (media absent) until it is removed and reinserted; the reference firmware with FreeRTOS has the same behavior.
  - Clue (30/11): in this state INQUIRY returns product `2308 PRAM` rev. `1.00` and a blank vendor. Indicates the Phison PS2308 controller in the ROM's minimal mode, without the firmware loaded from NAND. Hypothesis to test: VBUS ramp/current at power-up.
- [ ] Diagnose why the bulk-IN `READ(10)` stops after a software USB5V cycle, although INQUIRY, TEST UNIT READY and capacity pass; there is no proof that the cycle recovers the `13fe:6000` state.
- [ ] Test physical hot removal and reinsertion with the product service (requires the owner).
- [ ] Observe the `NO_MEDIA` state (`13fe:6000`) on the native firmware; it did not occur in the 01/12 trials.
- [ ] Replace the HCD's 250 ms polling with the DWC2 IRQ.

**Audio (F5)**
- [ ] The boot chime fails intermittently with `stage=5, I2S error=4` (100 ms timeout when obtaining a buffer): 1 in 3 boots with and without the USB service (control without the `usb_storage` task, 01/12). Not caused by USB; investigate the DMA/I2S startup at boot.

## F10 — Final P4 delivery

- [ ] Broad audit of the complete ELF/link: no FreeRTOS code or ESP-IDF runtime (the symbol and file path scan passed; broad review remaining)
- [ ] Long stability tests
- [ ] Documentation updated
- [ ] ESP-IDF build retired
- [ ] Functional equivalence with the old firmware confirmed 👀

## After 1.0.0 final — optional camera performance

Keep the [measured recording baseline](MULTIMEDIA_ACCELERATION.md) for 1.0.0.
Further throughput work was deferred by the owner on 2026-12-29.

- [ ] Revisit 15 saved fps at 640 × 360 while preserving image quality and source-paced playback.
- [ ] Compare early release against the original handoff with matched input and SD workload.
- [ ] Compare scheduling with identical generated inputs and JPEG sizes to isolate the effect of preparation during SD writes.

## Future release — power management

- [ ] Evaluate [system suspend and resume](ROADMAP.md#future-release--suspend-and-resume) on Tab5. Verify session retention, safe storage handling, wake sources, current consumption and wake latency.

## After 1.0.0 final — portable MaiaScript

- [ ] Resume the [WebAssembly backend and optional VM](MAIASCRIPT_WASM.md) after the [native release series](ROADMAP.md#maiartos-100-release-sequence). Validate portable execution on macOS, Linux and Windows, then evaluate embedded resource use.

## Later project — ESP32-C6

- [ ] Kernel ported to the C6 (RV32IMAC, no FPU)
- [ ] MaiaScript compiler with a no-FPU target, register access and interrupts
- [ ] Native SDIO slave
- [ ] `esp_hosted` (slave side) — partly in MaiaScript
- [ ] Wi-Fi adaptation table (`wifi_osi_funcs_t`) in C
- [ ] OTA update maintained, with rollback to the Espressif firmware
- [ ] Full Wi-Fi with the P4 unchanged
