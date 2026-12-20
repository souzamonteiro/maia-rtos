# First experimental stage: removing SMP from the legacy runtime

Date: 2026-11-10. **Partial experiment; not approved as default firmware.**
Complements the [initial survey](freertos-dependencies-2026-11-10.md).

## Requested comparison and history

The sources/configurations/documents of
`/Users/roberto/M5Tab5-UserDemo` and `/Users/roberto/M5Tab5-UserDemo-test` were compared, excluding
Git, builds and managed components. Among 2,029 common files examined,
only three differ: `platforms/tab5/main/app_main.cpp`, that component's CMake
and `idf_component.yml`. There are six additional headers of embedded font/modules.
The complete JSON was preserved in this stage's artifacts.

Both demos use ESP-IDF and FreeRTOS. The original demo runs `app::Update`
in a task with `vTaskDelay`. The `-test` variant replaces the supervisor with the
MaiaRTOS shell/desktop/loader/compiler and points its CMake to the sources of this
checkout. The compared BSP and HAL remain identical between the two demos. Therefore,
that variant is not an independent version ready to restore.

The owner identified `1775c0d` as the import of the platform folder.
The diff confirms that import. There are conditional FreeRTOS calls in the
shell header since `0c83028` (2026-11-06). This shows presence in the code, not which
image was installed or whether that branch was executed. The root target before
`1775c0d` remains the separate native target. A complete artifact equivalent
to the current desktop that could be certified as the last functional version
without FreeRTOS has not yet been identified. No checkout/reset of the tree was done.

The download in `/Users/roberto/esp-idf/FreeRTOS` declares **V11.3.3** in `task.h`.
The kernel actually used by the local SDK declares **V10.5.1**, with ESP-IDF
modifications. They are not interchangeable by simply swapping directories. No
source from the demos, SDK or FreeRTOS kernel was copied into the MaiaRTOS kernel.

## Why not delete the scheduler all at once

The current startup creates the main task and starts the scheduler; USB, events,
network, libc/C++ locks and other services block and wake through it.
Leaving those dependencies as they are and removing only the scheduler would prevent
the system from running. The native kernel needs to take over those contracts in stages.

In this first implementation an **opt-in** profile was created that disables the
foreign SMP, provisionally keeping the legacy runtime's tasks/queues/locks.
It does not deliver R-002 independence, does not introduce the native kernel into the desktop and
does not leave the secondary core available to start another kernel in parallel.
The local SDK even rejects inconsistent AMP combinations in
`components/freertos/app_startup.c`. No FreeRTOS shims were created in the kernel.

Primary reference: ESP-IDF **v5.4.2**, section
[Single-Core Mode](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/system/freertos_idf.html#single-core-mode).
It describes `CONFIG_FREERTOS_UNICORE` and the removal of SMP behavior in that
mode. This option is still FreeRTOS, not a replacement for the RTOS.

## Implementation

- `MAIA_TAB5_SINGLECORE_DRIVERS=OFF` keeps the default profile. The experiment requires
  another build directory: CMake rejects using `platforms/tab5/build` with the option.
- The experimental configuration resides in the build directory, in
  `sdkconfig.singlecore`. On the first configuration, it receives a copy of the known
  board options, changing the core policy. The original `sdkconfig`
  is not rewritten. To update that base in the future, use a new build.
- A second guard rejects configuring the profile without `CONFIG_FREERTOS_UNICORE`.
- Keyboard and background jobs choose core 0 when there is one core; they keep
  core 1 in the default two-core profile. USB already used core 0.
- The first heavy test exposed idle starvation by the priority-5 compiler.
  In the single-core profile, its worker was moved to idle priority, preserving the
  previous priority in the default profile. The watchdog remains enabled.
  The following test found another failure, described below; there is no certification
  of heavy compilation with this priority change.
- Added tests of the configuration guards and a real diagnostic of
  jobs/transfer/compilation/module execution through the `maia.py` interface.

Implementation files: `platforms/tab5/CMakeLists.txt`,
`platforms/tab5/main/CMakeLists.txt`, `sdkconfig.singlecore.defaults`,
`platforms/tab5/main/app_main.cpp` and `include/maia_shell/maia_shell.hpp`.
The kernel, parsers, MaiaScript libraries, modules and the owner's reference
directories were not changed.

## Build evidence

Experimental build:

```sh
cd platforms/tab5
source /Users/roberto/esp-idf/export.sh
idf.py -B /tmp/maia-tab5-singlecore-20261110 \
  -D MAIA_TAB5_SINGLECORE_DRIVERS=ON build
```

Result: build PASS. Generated configuration:

```text
CONFIG_ESP_SYSTEM_SINGLE_CORE_MODE=y
CONFIG_FREERTOS_UNICORE=y
CONFIG_FREERTOS_NUMBER_OF_CORES=1
```

20 configuration differences were identified, including derived values,
watchdogs/affinities of the removed core and legacy aliases. The board,
memory and peripheral settings were preserved; the diff is in the artifacts.
The ELF does not define `esp_startup_start_app_other_cores`,
`xTaskIncrementTickOtherCores` or `esp_ipc_call_blocking`. The variable
`port_xSchedulerRunning` has four bytes instead of eight. **The symbol
`vTaskStartScheduler` remains defined**, as expected for this partial stage.

The default profile was also rebuilt successfully:

```sh
idf.py -D MAIA_TAB5_SINGLECORE_DRIVERS=OFF build
```

Its `sdkconfig` and `sdkconfig.defaults` kept their initial hashes. The new
default binary was generated, but was not used as a substitute for the preserved copy
in the restoration. Existing SDK/configuration warnings remain.

| Stage artifact | SHA-256 |
|---|---|
| Initial experiment, before the priority adjustment | `00faa0eb3fcaf3ac9ab8b8789780115a737ed64fe1215e7dc63990a61da94b13` |
| Experiment after the priority adjustment | `5e98bfad5d3adb3eb7ae2ed83e7582aee17ea57ed766349c1d9d9e41f3cad264` |
| Rebuilt default profile | `138949eda7f5e97796e4d82ef1605b39ccd2cacca3504ffcffc901ee823fcb5d` |
| Preserved functional image, used to restore the device | `21bfb79ab701bbab592f8f95e26dd7b47896c1ca483bf7892fdc1d5719fb72dd` |

## Real tests and preserved failures

| Check | Result |
|---|---|
| `python3 tests/host/test_tab5_singlecore_profile.py` | PASS: default profile intact, isolated configuration, preservation of options and rejection of dangerous configurations |
| `python3 tests/host/test_maiascript_text.py` | PASS |
| `maiascript/bin/test_compiler` on the host | PASS: 32/32, also after this stage |
| Experimental build and default build | PASS |
| `test_maia_apps.py` in the initial experiment | PASS: shortcuts, calculations, domain error, 10 s timer, cancellation, return to desktop |
| Job `echo WORKER_BACKGROUND_OK &`, followed by `jobs` | PASS: job finishes with exit 0 in the single-core profile |
| Compile `/sd/alarm.ms` in the initial profile | FAIL: watchdog reports idle CPU0 not running while `maiasc_psram` occupies the CPU |
| Compile a program without includes, with 32 additions, after the priority adjustment | FAIL: load access fault in `xQueueSemaphoreTake`, coming from pthread/CST mutex destruction |
| Compile the same source on the preserved original image | FAIL: `assert failed: xQueueSemaphoreTake queue.c:1709 (( pxQueue ))` |

The experimental fault was symbolized with its ELF: `pthread_mutex_lock_internal`,
`pthread_mutex_destroy` and release of `std::shared_ptr<CSTNode>` appear in the
inspected path. The comparison with the original image shows a pre-existing failure
in that area, but does not prove an identical root cause for the two dumps.
It must not be automatically attributed to FreeRTOS, to SMP or to the priority
change. The previous audit's 32 compiler host tests did not exercise
that C++/pthread backend on the device.

The initial comparison collector classified the run as `INCONCLUSIVE`
because it only recognized the Guru/watchdog messages. The transcript actually
contains the assertion above and the entry into the GDB stub. The permanent diagnostic now
also recognizes `assert failed:`. The received logs were not edited.

The transport tests had to respect two existing limits: 63
pending characters in the keyboard ring and **62 useful characters** in the desktop
terminal line. Attempts with larger commands truncated the input; those
results were not treated as a compiler failure. The script now limits
commands, sends paced blocks and verifies the bytes of each transfer.

## Restoration, limitations and next step

Only the application at `0x10000` was written in the tests, via `idf.py app-flash`.
Bootloader and partition table were not replaced. After the failures,
esptool restored the preserved functional image and verified the written data.
The temporary files identified in the tests were removed at the end.
The restoration verification is in `maia-singlecore-restored-verification.log`.
It passed: shell echo, cleanup of the identified files, `2+3*4=14` and
return to the desktop. The experimental image was not left installed.

Logs, demo comparison, configurations, experimental ELF/map/binary and the
implementation diff were preserved in:

```text
../maia-rtos-recovery/bf044d3-20261110/experiments/singlecore-20261110/
```

Camera, network, USB storage, microphone, physical touch,
audio quality or latencies were not certified in the experimental profile. Compilation on the
device fails and prevents its promotion. The complete FreeRTOS scheduler and
its indirect dependencies have not yet been removed. This stage does not implement
native SMP, native timer/preemption or a complete port of the driver services.

Next small step: reproduce the compiler's mutex/ownership problem
in a minimal diagnostic, separating C++ library, parser and allocator. Preserve
ABI/grammar and test resource failures. Then validate the native contracts
of tasks/waits/IRQ and port the driver services individually, before
removing the last foreign scheduler from the complete desktop.
