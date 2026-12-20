# Runtime dependency audit — 2026-11-10

## Result and scope

**The functional version uses FreeRTOS as its effective runtime. The native MaiaRTOS
kernel is not part of the previously installed ELF.** This is not just a matter
of forgotten includes. Removing isolated calls does not satisfy R-002 and may
break functionality that currently depends on ESP-IDF tasks and drivers.

This stage performed a survey, comparison and isolated builds. No execution
code, configuration, module, binary of the functional version or device
content was changed. There was no serial port access, reset or flash.
The cause of the previous instabilities was not demonstrated.

Functional baseline: commit `bf044d37e43c3b8db2011d6cbf81c9df2d2e1649`
(`Fixed text wrapping in MaiaSCript apps`), tree initially clean.
Investigated reference: `../maia-rtos-temp`, with local changes preserved.
The owner's latest report confirms the appearance of the two applications.
The previous stage's hardware tests are in
[maiascript-panel-text.md](maiascript-panel-text.md); they were not repeated here.

## Preservation of the functional version

An independent copy was created in:

```text
/Volumes/External_SSD/Documentos/Projects/maia-rtos-recovery/bf044d3-20261110/
```

`manifest.json` records SHA-256 and size of the firmware, ELF, map, bootloader,
partition table, flash parameters, configurations and dependency lock.
It is a copy of the known local artifacts, not a full read of the flash
or a backup of the SD card files. Do not run flash as part of the audit.

| Artifact | SHA-256 |
|---|---|
| `m5stack_tab5.bin` | `21bfb79ab701bbab592f8f95e26dd7b47896c1ca483bf7892fdc1d5719fb72dd` |
| `m5stack_tab5.elf` | `f486955925d7fa85539d4f5b8381ea187a04c9d7bb5df37e175a7260f6f1e45c` |
| `m5stack_tab5.map` | `5b768d18c5becfbec61f9d98ad7075fff9cc98d912d90dd4b9f8a4fcb466679a` |

The existing build reports ESP-IDF `v5.4.2-dirty`, checkout at
`/Users/roberto/esp-idf`, HEAD `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0`.
The local SDK modifications were neither fully audited nor copied.
Therefore, the project commit alone does not guarantee bit-for-bit reproduction.

## Inventory method and limits

The versioned files, `compile_commands.json`, include dependencies
emitted by the compiler, `project_description.json`, link command,
ELF symbol table and retained/discarded sections of the map were cross-checked.
The relevant files and diffs of the temporary tree were also inspected.

The [per-file inventory](freertos-source-inventory-2026-11-10.tsv) records
lines, includes, identifiers and participation in the build. Comments and strings
are excluded from identifier searches. Textual presence within a
compiled file does not prove that the branch went through the preprocessor or link.
The inventory is a search for known patterns, not proof of absence of renamed
code, copied implementation or dependencies hidden in libraries.

Functional version data:

- 1,757 compilation entries; 863 translation units within the project.
- 136 named components in the build graph; 66 sources in the `main` component.
- 148 project files with recognized textual references, including
  headers and code outside the final firmware; 49 are build translation units.
- 1,748 dependency files found for the current commands; 497
  include FreeRTOS headers. No old depfiles outside the current list
  were used. Nine commands do not have the corresponding depfile available.
- 76 symbols recognized by the tasks/queues/semaphores/timers/port filter
  are defined in the ELF. They include functions and data, and represent neither the whole
  FreeRTOS kernel nor only public APIs.
- The cross-reference table cites 47 `.a` archives consuming those
  symbols. Only 41 also have members with non-empty sections retained in the map;
  even in a retained member, a specific function may have been discarded.
- No source from the project's `kernel/`, `arch/` or `boards/` enters this build.

The collector and the complete JSON were preserved in `audit/` inside the recovery
copy, along with the `nm`, link command, build descriptions and logs.
Reproduction, without compiling or accessing the device:

```sh
python3 ../maia-rtos-recovery/bf044d3-20261110/audit/collect.py \
  --root . --out /tmp/maia-freertos-inventory-20261110.json \
  --nm /Users/roberto/.espressif/tools/riscv32-esp-elf/esp-14.2.0_20241119/riscv32-esp-elf/bin/riscv32-esp-elf-nm
```

## Priority findings

**P0 — Initialization and scheduling belong to FreeRTOS.**
`platforms/tab5/CMakeLists.txt:3` includes ESP-IDF's `project.cmake`. The graph
compiles 15 sources of the FreeRTOS component, of which 11 archive members have
sections retained in the map. In the local SDK, `components/freertos/app_startup.c`
creates `main_task`, starts `vTaskStartScheduler` and calls `app_main` in that task.
The ELF contains `esp_startup_start_app`, `vTaskStartScheduler`, `vTaskDelay`,
`xTaskCreatePinnedToCore`, `pxPortInitialiseStack`, `xPortStartScheduler` and
`vPortYield`, in addition to the queue and lock implementations.

**P0 — The native kernel is another build product, still without equivalence.**
The root CMake selects the project's own kernel only in the `Generic` target.
`maia_sched_init`, `maia_task_create` and `_maia_trap_entry` are not in the functional
ELF. `CONFIG_FREERTOS_NUMBER_OF_CORES=2`, `main` configured on core 0
and the keyboard created on core 1 explain the current use of the cores by that runtime.
There is no evidence in this image of two schedulers, MaiaRTOS and FreeRTOS,
competing simultaneously. That hypothesis must not be turned into a diagnosis.

**P1 — There are essential indirect dependencies.**
Even replacing each visible call in the application, drivers, libc/C++, network,
events and storage keep requesting runtime services. The symbols
`esp_timer_get_time`, `esp_ipc_call_blocking`, `esp_crosscore_int_send_yield`,
`heap_caps_malloc`, `esp_psram_init`, `esp_cache_msync`, `pthread_mutex_lock`,
`_lock_acquire` and `_lock_acquire_recursive` remain in the ELF.

**P1 — The general regression coverage of the current tree is broken.**
A new host build fails in the shell contracts: tests use `MSH_O_READ`,
`MSH_O_WRITE`, `MSH_ERR_AGAIN` and other names absent from the current header, which exposes
`MSH_O_RDONLY`, `MSH_O_WRONLY` etc. The root native build reaches the C++ shell and fails
on `riscv_asm.hpp` not found. These failures were reproduced before any
runtime change in this stage. Fixing only the include will not certify the rest
of the freestanding integration. Do not change the current ABI to make old tests
pass without reconciling the contract and the consumers.

**P2 — Historical documentation contradicts the current artifacts.**
README, STATUS and ADR-010 described different states. The ADR accepts a vendor
backend, but cannot replace the R-002 independence requirement.
The temporary tree's reports describe a different firmware. Its text
about the failed flash image does not describe the current functional device.

## Map by subsystem

The rows below identify observed code and mechanisms; they do not constitute
a physical revalidation of each peripheral.

| Area | Main evidence | Work needed for independence |
|---|---|---|
| Boot, tasks and cores | Tab5 CMake; SDK `freertos/app_startup.c`; ELF and `sdkconfig` | Own startup, contexts, timer, IRQ, scheduling and IPI, with independent tests |
| Keyboard, serial and command execution | `main/app_main.cpp:1014`, `:3886`, `:3906` | Port I2C/console and define publication/consumption of events between tasks |
| Shell and background jobs | `include/maia_shell/maia_shell.hpp:1635` | Preserve semantics of jobs, completion, cancellation and buffer ownership |
| MaiaScript compilation on the device | Same header, `:2838` | Preserve the worker's large stack, completion signaling and creation failures |
| Module ABI and time | `components/exec/elf_loader.c:76`; `app_main.cpp:3242` | Implement native sleep/clock, keeping exports, calling conventions and errors |
| Executable memory, heap and cache | `elf_loader.c:208`; `heap_caps_*`, `esp_cache_msync` | Keep nested Desktop → App execution, alignment, permissions/capabilities and coherence |
| USB and removable storage | `app_main.cpp:1212`, `:3132`; BSP `m5stack_tab5.c:1772` | Replace queues, workers, callbacks, timeouts and the USB/VFS backend |
| SD/FAT and files | `bsp_sdcard_init`, `esp_vfs_fat_sdmmc_mount`; FATFS, SDMMC and VFS map | Own drivers and synchronization; preserve data and CLI transfer commands |
| Audio and microphone | `app_main.cpp:1349`; codec `esp_codec_dev_os.c`; I2S in the map | Port locks, DMA/I/O waits, buffers and audio services |
| Wi-Fi and transport | `esp_hosted/host/port/src/os_wrapper.c`; `sdio_wrapper.c`; lwIP | Port tasks, queues, mutexes, timers, events and SDIO; audit the coprocessor firmware separately |
| HTTP, camera and video | Application mutexes; `esp_video.c`, `esp_video_isp_device.c`, `esp_video_isp_pipeline.c` | Protect session/stream, cancellation, DMA and ISR callbacks; preserve HTTP contracts |
| Display and touch | `bsp_display_new_with_handles_to_st7123`, MIPI DSI LCD and ST7123 in the ELF | Port PSRAM/cache/DMA/I2C and verified sequences, preserving the framebuffer and UI |
| libc, C++ and logs | `newlib/locks.c`, `log_lock.c`, `cxx_guards.cpp`, pthread in the map | Provide native support for locks/TLS/reentrancy used by the libraries or replace the backends |

The keyboard ring (`app_main.cpp:622`) uses plain indices, and command
passing (`:116`, `:576`, `:3908`) uses a `volatile` flag and a shared buffer.
No explicit synchronization was found in these structures. It is a concurrency
review point before any migration; this inspection does not prove that it
caused the reported instability.

## Dependencies compiled but outside the final image

The local LVGL is **9.2.2**, although the platform README cites 8.4.0.
`CONFIG_LV_USE_OS=0`; the body of `src/osal/lv_freertos.c` is conditional.
Its object defines no symbols. There are no `lv_*` or `lvgl_port_*` symbols in the ELF,
nor retained sections of `liblvgl.a` or `liblvgl_port_lib.a` in the map.

The sources of `vendor_app/` and `main/hal/` enter the main component by glob,
but the only retained members of `libmain.a` are the application, loader/validator,
assembler/disassembler, compiler and regex/glob: 11 members. The demo panels,
duplicated HAL and its `TaskController_t` have no retained sections in that ELF.
The `chmorgan__esp-audio-player` MP3 player is also compiled, but its library
has no retained members. This does not eliminate the active audio dependency via the codec.

These items are candidates for a future cleanup of the compilation set,
verified by symbol/section comparison and desktop tests. They must not
be presented as active causes just because a textual search finds them.
A future application may reactivate them, so the entire checkout cannot be certified
as independent just by examining this image.

## Precompiled libraries and bootloader

The link command includes `libesp_ipa.a`, `libtinyh264.a` and `libopenh264.a`.
Import inspection of the complete archives, including possibly
discarded members, found:

- IPA: `esp_timer_get_time` and ESP-IDF log services, in addition to allocation.
- TinyH264: `heap_caps_*`, ESP-IDF log and allocation.
- OpenH264: `pthread_create/join`, mutexes, conditions and allocation.

This requires provenance and configuration review before certification. It does not
mean that all those imports are active in the current firmware; for example,
`pthread_create` is not defined in the final ELF, but `pthread_mutex_lock` is.
Absence of FreeRTOS names does not certify the independence of a binary archive.

No defined `xTask*`, `vTask*`, `xQueue*`, `vQueue*`
or `xSemaphore*` symbols were found in the bootloader ELF, with the applied filter. The existing bootloader
remains an artifact of the ESP-IDF build; this limited result is neither a
provenance audit nor approval of the complete independent boot contract.
It was not changed. The remote firmware used by ESP-Hosted was neither read nor tested.

## What to reuse from maia-rtos-temp

| Material | Decision of this audit |
|---|---|
| `docs/AGENT_HANDOFF.md`, audits and logs | Reuse evidence and limits; they belong to the experimental console, not to the current image |
| `scripts/check_runtime_contract.py` and negative tests | Good guard basis; extend scope to actually compiled sources, `.a` archives, image and provenance |
| Native console and ROM/RAM tool | Useful in an isolated experimental target; do not replace shell, desktop, VFS or module execution |
| CMake that disables the Tab5 platform | Do not transplant: it would prevent rebuilding the functional version before an equivalent substitute exists |
| Call replacements in `platforms/tab5/main/app_main.cpp` | Do not transplant: that application was excluded from the temporary build; the replacements have no integrated validation |
| `maia_sched_poll` and periodic tasks | Review in isolation: callbacks executed in the caller are not equivalent to preemptive tasks with their own context |
| Added mutexes, queues and waits | Do not use as SMP substitutes: unprotected access and timeouts counted in iterations do not demonstrate equivalence |
| ESP-Hosted/SDIO patches | Treat as separate retry/slot changes; they do not remove the runtime and need SD + network regression |

The temporary native build uses RV32IMAC/ILP32, while the functional firmware uses
RV32IMAFC/ILP32F. The inspected native trap saves integer registers, without
saving/restoring FP registers or FCSR. Before migrating the calculator and the
compiler, it is necessary to settle the ABI and FP context preservation, without taking the
execution of an entire console as evidence of support for those applications.

The temporary logs record `timer_irq=0`, display disabled after a stall
and secondary core parked. In this stage only host tests
and builds were repeated: the physical limitations remain unrevalidated historical evidence.

## Checks executed in this stage

All builds below use new directories in `/tmp`, not the builds of the functional
version. Environment: macOS arm64; local compilers; GCC RISC-V 14.2.0.

| Check | Actual result |
|---|---|
| Collector of sources, manifest, ELF and map | Completed; inventory and JSON preserved |
| `python3 tests/host/test_maiascript_text.py` on the current version | PASS: panel limits, line origins, blank/empty/null |
| `./bin/test_compiler` in current `maiascript/` | PASS: 32/32 |
| Current host CMake, full build | FAIL: incompatible shell test contract; full CTest not executed |
| Current `maia_m0.elf` target in an independent build | FAIL: `riscv_asm.hpp` not found |
| Temporary host CMake/CTest | PASS: 8/8, including negative cases of the checker |
| Temporary build `maia_ram_elf`, display OFF | PASS; RWX warnings and objcopy empty segments remain |
| Temporary checker against selected current sources | Expected FAIL: 19 diagnostics, some heuristic, not 19 distinct dependencies |
| Temporary checker against the current functional ELF | Expected FAIL; confirms incompatibility with the independence contract |
| Verification of hashes and changes of the functional firmware | No change |
| Hardware/serial in this stage | NOT RUN; device preserved |

Commands used from each checkout, with `current` or `temp` in the corresponding
output path:

```sh
cmake -S . -B /tmp/maia-freertos-current-host-20261110 -DMAIA_BUILD_HOST_TESTS=ON
cmake --build /tmp/maia-freertos-current-host-20261110 -j4
# The current build failed; CTest was only executed in the temporary checkout.
ctest --test-dir /tmp/maia-freertos-temp-host-20261110 --output-on-failure
cmake -S . -B /tmp/maia-freertos-current-native-20261110 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake
cmake --build /tmp/maia-freertos-current-native-20261110 --target maia_m0.elf -j4
# In maia-rtos-temp:
cmake -S . -B /tmp/maia-freertos-temp-native-20261110 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_TAB5_ENABLE_DISPLAY=OFF
cmake --build /tmp/maia-freertos-temp-native-20261110 --target maia_ram_elf -j4
```

`maia-freertos-*.log` logs are in `audit/` in the recovery copy. The checker
commands use the temporary tree's script, explicitly with `--root`
or `--elf` of the tree to be inspected. Its original scope excludes the
platform: passing that test does not mean that a complete desktop was ported.

## Recommended implementation sequence

1. **Re-establish checks without changing the runtime.** Reconcile tests with the current
   shell ABI, preserve parser/semantics and add a per-target dependency
   report. Independent kernel tests must reject FreeRTOS;
   the functional image must be explicitly marked as dependent. Do not
   turn conformance into a simple exclusion of directories from the search.
2. **Separate portable code from platform bindings.** Extract a minimal
   boundary for time, allocation, I/O and task execution, preserving exports and
   behavior. Do not create a FreeRTOS shim in the kernel. Keep the functional build
   reproducible and the native build as a distinct target during the migration.
3. **Validate native foundations in isolation.** Timer/IRQ with a task that does not yield
   voluntarily, contexts including FP, executable memory, waits and IPC.
   Define ownership, concurrency, deadlines and errors before porting services.
   Do not treat the temporary cooperative poll as proven preemption.
4. **Restore the complete experience on the native target.** Resolve PSRAM/cache/DMA,
   display, keyboard/touch, storage, full shell and loader; validate the same
   desktop, applications and `maia.py` interface, without replacing the UI with a console.
   Port audio/USB/camera/network with their own tests and no runtime import.
5. **Validate SMP and the final image.** After single-core correctness, verify secondary
   startup, IPI, atomics, ordering and concurrent stress with active drivers.
   Audit bootloader, libraries and remote firmware according to the agreed scope.
   Promote the firmware only with functional equivalence and evidence on the Tab5.

Each stage must be small and have its own acceptance criterion. For the substitute
image, the minimum list includes repeated boot, CLI, SD/transfer, desktop,
touch/keyboard, compilation and nested modules, `2+3*4=14`, FP functions, timer/alarm,
audio, USB, camera/network, resource failures and concurrent operation. A partial
stage cannot be presented as a complete substitute.

**Next small change:** recover the current shell contract tests and
define per-target verification, without changing the public ABI or the active firmware.
The runtime removals have not yet been implemented. This audit does not claim
real-time guarantees, native preemption, own SMP or completed independence.
