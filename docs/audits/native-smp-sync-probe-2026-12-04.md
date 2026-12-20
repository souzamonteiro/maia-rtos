# Native SMP primitives for lwIP — 2026-12-04

Status: **HARDWARE-TESTED, LIMITED**. The probe demonstrates the Maia primitives
required by `sys_arch` between the two HP harts of the Tab5 v1.3. It does not run
the lwIP core or `network/lwip_port/sys_arch.c`, and does not enable network traffic.

## Scope

The opt-in profile `MAIA_NATIVE_PROBE_SMP_SYNC` is isolated from other
diagnostic profiles. The image starts core 1 and the Maia scheduler, with one task
pinned to each core, and validates:

- single-slot queues in both directions, content and sequence;
- send blocking on a full queue and remote wakeup;
- 62 consumer blocks/wakeups on an empty queue;
- blocking/wakeup by semaphore and mutex;
- repeated reads of `maia_time_us` and `maia_tick_get` on both cores.

On the RISC-V ESP32-P4 SMP backend, the tested operations go through
`maia_arch_irq_save/restore`, implemented with the global recursive lock in
`arch/riscv/klock.c`. Notifying a ready task calls the remote-core kick in
`soc/espressif/esp32p4/soc_smp.c`. The host test
`scheduler_smp_test` adds a regression for this notification path.
The public contract now explicitly limits these guarantees to the P4 backend;
ISR-initiated cross-core contention has not been qualified.

`maia_tick_get` reads the counter under the SMP lock. `maia_time_us` reads SYSTIMER
without that lock. The probe observed non-decreasing reads on each core, but does
not establish ordering of simultaneous snapshots, accuracy, WCET or behavior
of all ports. It introduces no new MMIO addresses or protocols; the primary
sources for core 1 startup and SYSTIMER remain in
[EVIDENCE.md: core 1](../hardware/EVIDENCE.md#hp-core-1-startup-reference--2026-11-26),
[SYSTIMER base](../hardware/EVIDENCE.md#native-systimer-base-address-verification)
and [SYSTIMER routing](../hardware/EVIDENCE.md#native-systimer-routing-verification).

## Validation

Host: macOS arm64, Apple Clang. `scheduler_smp_test` passed in CTest (1/1).
The negative configuration with `MAIA_NATIVE_PROBE_SMP_SYNC=ON` and
`MAIA_NATIVE_PROBE_QUEUE=ON` was rejected by CMake as expected.
The negative command was:

```sh
cmake -S . -B /tmp/maia-smp-sync-negative-20261204 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_SMP_SYNC=ON -DMAIA_NATIVE_PROBE_QUEUE=ON
```

It failed with `SMP synchronization probe requires an isolated diagnostic`,
as expected. `git diff --check` and
`c++ -std=c++98 -Wall -Wextra -Wpedantic -Werror -I include -x c++ -fsyntax-only include/maia/kernel.h`
also passed.

Tab5: ESP32-P4 rev v1.3, ESP RISC-V GCC `esp-14.2.0_20241119`, esptool
4.12.0. Clean RV32 build passed; the post-link gate accepted only project
objects and libgcc, with no unresolved/foreign symbols. The runner loaded
segments into RAM:

```text
SMP_SYNC rounds=64 clock_reads=8192 tick_reads=8192 send_blocks=1 recv_blocks=62 sem_blocks=1 mutex_blocks=1 errors=0
MAIA_NATIVE_SMP_SYNC_PASS
MAIA_NATIVE_PREEMPT_PASS
```

The link/objcopy still emits the known warnings about an RWX LOAD segment and
empty loadable segments. They did not prevent the build or the execution. The runner
finished with an RTS reset and issued no flash-write command. An attempt
at a `uname` query after reset timed out; therefore, the shell/desktop of the
restored application **were not confirmed** in this unit.

Artifacts and capture were preserved in
`../../../maia-rtos-recovery/native-smp-sync-20261204/`:

| File | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `bcde05d26c0ab1d0b73827d55800fb3158886b7574af5fb75294b79275c327ca` |
| `maia_sched_probe_ram.elf` | `6ee009beffd78e4f4d1357b6c3fdf862b0ebee7d4615d62968e5ca2ebb2a9647` |
| `maia_sched_probe_ram.bin` | `95c5c0f8eb8b662db84b61faf1d6ced97795f75d4acafa71425da4cdf8d9cc13` |
| `maia_sched_probe.map` | `0d31885de33ea136514457736af346651d86f03378d092f0087b39e3be1999f5` |
| `smp-sync-final.log` | `bf088dcba273794fbeae56c4fdac739fe76b7a10e44a13385fbdf480fe9da6d1` |

Reproduction from the repository root:

```sh
cmake -S . -B /tmp/maia-smp-sync-rv32-final-20261204 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_SMP_SYNC=ON -DMAIA_PRODUCT_SMP=OFF
cmake --build /tmp/maia-smp-sync-rv32-final-20261204 --target maia_sched_probe_ram -j4
PYTHONDONTWRITEBYTECODE=1 "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  -m esptool --chip esp32p4 elf2image \
  /tmp/maia-smp-sync-rv32-final-20261204/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 "$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python" \
  tests/hardware/run_native_scheduler_probe.py \
  --image /tmp/maia-smp-sync-rv32-final-20261204/maia_sched_probe_ram.bin \
  --log /tmp/maia-smp-sync-rv32-final-20261204/smp-sync-final.log \
  --capture-seconds 10
cmake --build build --target scheduler_smp_test -j4
ctest --test-dir build --output-on-failure -R '^scheduler_smp_test$'
```

## Limits and next unit

Not tested: lwIP core, `sys_arch`, real lwIP mailbox, adapter timeouts,
`sys_thread_new` affinity, STA RX/TX, DHCP, DNS, RNG, external traffic,
ISR-originated cross-core contention, or cold boot. The product firmware
still lacks the integrated lwIP core; UQ-020 remains open.

Next unit: run the real lwIP core with the Maia `sys_arch` in another RAM-only
profile, without DHCP/DNS/RNG or external traffic; keep that result separate from
the later product integration and from verification of the application after reset.
