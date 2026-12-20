# Real lwIP core with Maia `sys_arch` on the Tab5 — 2026-12-04

Status: **HARDWARE-TESTED, LIMITED**. This audit records the execution of the
real lwIP 2.2.0d core (`NO_SYS=0`) and of the adapter
[`sys_arch.c`](../../network/lwip_port/sys_arch.c) on the Maia SMP scheduler
on the ESP32-P4 rev v1.3, including the later addendum of a stub netif with
Ethernet/IPv4/UDP injection through `tcpip_input`. It does not test physical Wi-Fi,
DHCP, DNS, external traffic or product integration. The `LWIP_RAND` provider was
enabled after the first run; its results are in the
[addendum](#addendum-native-lwip_rand--2026-12-04).

## Scope

The opt-in profile `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH` is mutually exclusive with
the other diagnostic profiles. It compiles the lwIP core/IPv4/Ethernet sources
as objects ([CMakeLists.txt](../../CMakeLists.txt)) and the
[probe](../../tests/hardware/native_lwip_sys_arch_probe.c), which:

- starts core 1 and the scheduler, with a static 32 KiB Maia heap;
- creates `lwip_boot` pinned to core 1; it calls `tcpip_init`, so that
  `sys_thread_new` creates the real `tcpip_thread` inheriting the creator's affinity;
- creates `lwip_client` on core 0, which waits for the initialization callback and
  calls `tcpip_callback_wait`, `tcpip_callback` and `tcpip_try_callback`;
- verifies in each callback that execution occurs on core 1 and that the token
  passed through the cross-core mailbox is the expected one.

In the initial run, the probe required via `#error` `NO_SYS=0`, IPv4, no
IPv6/netconn/socket, no DHCP/DNS, no core locking, no `LWIP_RAND` and no
`TCPIP_THREAD_TEST`. The addendum documents the change to require the Maia
provider instead of rejecting it.

Fixes required to compile the real core for the target:

- `LWIP_PLATFORM_ASSERT` calls the hook `maia_lwip_platform_assert`, declared
  `noreturn` in [cc.h](../../network/lwip_port/include/arch/cc.h); the probe
  prints a failure marker and halts, and the host test exits with failure.
- [sys_arch.h](../../network/lwip_port/include/arch/sys_arch.h) defines
  `sys_msleep` to suppress the semaphore fallback in `sys.c`, keeping the
  Maia implementation via `maia_task_delay_ticks` (before: duplicate symbol).

The post-link gate [`check_native_probe.py`](../../scripts/check_native_probe.py)
received an explicit `--allow-archive`; only this profile permits `libc.a`.
Members actually linked: `atoi`, `ctype_`, `errno`, `memcmp`, `memcpy`,
`memmove`, `memset`, `strlen`, `strncmp`, `strtol` — pure routines, with no
syscalls or external runtime. The other profiles keep only `libgcc.a`.

## Validation

Host (macOS arm64, Apple Clang 21, preset `maia-host`): full build and
`ctest --preset maia-host` passed (121/121), including
`native_probe_gate` (accepts explicit `libc.a`, still rejects
`libpthread.a`) and `lwip_sys_arch_test`.

Negative: configuring `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH=ON` together with
`MAIA_NATIVE_PROBE_QUEUE=ON` failed in CMake with
`The isolated SMP/lwIP probe conflicts with MAIA_NATIVE_PROBE_QUEUE`.

Tab5: ESP32-P4 rev v1.3, ESP RISC-V GCC `esp-14.2.0_20241119`, esptool
4.12.0. `maia_sched_probe_ram.elf`: text 39,252 B, data 16 B, bss 92,528 B.
Post-link gate: `PASS (project objects + libc.a, libgcc.a; no
unresolved/foreign symbols)`. Actual capture:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

The runner loaded only RAM segments and restarted via RTS; there was no
flash-write command. The state of the flash application after the reset was not
queried in this unit (**NOT VERIFIED**).

Artifacts in `../../../maia-rtos-recovery/native-lwip-sys-arch-20261204/`:

| File | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `73697a731a227ca9baa1f19e4bc2780299aa60e673cad50b7c48dcefc64f0150` |
| `maia_sched_probe_ram.elf` | `ffd30217875e05bdbf8aa33bb48ea5d0ce98348500dcff909724997d3d497ace` |
| `maia_sched_probe_ram.bin` | `90195fd4434180635f025e1ad7ae421085afe799cd82f9feb47a5a06947ac902` |
| `maia_sched_probe.map` | `c1c689e027b3fa3ea4d82008d3abcc14cfda4b7a7ee38b5de98137a02c132e5c` |
| `lwip-sys-arch.log` | `8874fbd8820bdf8184f46fa8520ee6b70cbc1aa80dfe86a9d5794b0eecb6d27f` |

Reproduction from the repository root:

```sh
cmake --preset maia-host && cmake --build --preset maia-host -j8
ctest --preset maia-host
B=/tmp/maia-lwip-sysarch-20261204
cmake -S . -B $B -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_LWIP_SYS_ARCH=ON -DMAIA_PRODUCT_SMP=OFF
cmake --build $B --target maia_sched_probe_ram -j8
PY="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python"
PYTHONDONTWRITEBYTECODE=1 $PY -m esptool --chip esp32p4 elf2image $B/maia_sched_probe_ram.elf
PYTHONDONTWRITEBYTECODE=1 $PY tests/hardware/run_native_scheduler_probe.py \
  --image $B/maia_sched_probe_ram.bin --log $B/lwip-sys-arch.log --capture-seconds 10 \
  --success-marker MAIA_NATIVE_LWIP_SYS_ARCH_PASS \
  --failure-marker MAIA_NATIVE_LWIP_SYS_ARCH_FAIL
```

<a id="addendum-lwip_rand-nativo--2026-12-04"></a>

## Addendum: native `LWIP_RAND` — 2026-12-04

`network/lwip_port/include/lwipopts.h` now defines
`LWIP_RAND maia_esp32p4_random`; the RAM-only profile compiles
[`soc_random.c`](../../soc/espressif/esp32p4/soc_random.c). The host test uses
a deterministic stub in place of MMIO and confirms the provider is called during
`tcpip_init()`. On the target, the probe also called the configured macro and printed
a value before success.

Host: build + `ctest --preset maia-host`, 121/121. Tab5 v1.3, ESP RISC-V GCC
`esp-14.2.0_20241119`, esptool 4.12.0:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 lwip_rand=2269761558 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Post-link gate PASS: Maia objects + `libc.a` permitted in this profile +
`libgcc.a`, with no foreign/unresolved symbols. Image loaded only
into RAM, with no flash write. The provider output is pseudorandom, as in the
ESP-IDF v5.4.2 app without SAR; this run does not qualify entropy. DHCP/DNS,
netif, traffic and product integration were not exercised. Artifacts and
hashes: [EVIDENCE.md](../hardware/EVIDENCE.md#lwip_rand-nativo-no-core-real-no-tab5--2026-12-04)
and `../../../maia-rtos-recovery/native-lwip-rand-20261204/`.

## Limits of the first run

In the first documented run, there was still no netif or
`ethernet_input` on the target; the synthetic input frame is validated in the
following section. Still untested: `tcpip_thread` timeouts under load, full
mailbox, `sys_arch_mbox_fetch` with timeout on hardware, multiple lwIP threads,
ISR calls, STA RX/TX, DHCP, DNS, prolonged contention, WCET and cold boot.
The heap and the 4 KiB stacks sufficed for this flow, without peak measurement.
UQ-020 was closed by the owner's decision to use the ESP-IDF app's
pseudorandom source; the SAR true-entropy route remains unqualified.

<a id="quadro-sintetico-ethernetipv4-no-tab5--2026-12-04"></a>

## Synthetic Ethernet/IPv4 frame on the Tab5 — 2026-12-04

The host and the target run the same functional validation with a 60-byte
Ethernet IPv4/UDP frame, destination `192.0.2.1:12345`, source
`192.0.2.2:40000` and payload `MAIA`. The host registers a netif and a UDP PCB
in the test lwIP thread; on the Tab5, netif setup and cleanup occur via
`tcpip_callback_wait`, and input is submitted through the netif input function
(`tcpip_input`), not called directly. Netif output is discarded by
a stub `linkoutput`; no frame was transmitted.

The callback received exactly one datagram on core 1, validated the source port and
payload and released its `pbuf` reference. The client held an additional
reference before submission, waited for completion and observed `pbuf_ref=1`
before releasing that reference. Capture:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 lwip_rand=3754080147 ipv4_udp=1 payload_ok=1 pbuf_ref=1 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Validation: macOS arm64, Apple Clang, preset `maia-host`; build of the target
`lwip_sys_arch_test` and `ctest --preset maia-host -R '^lwip_sys_arch_test$'`
passed (1/1). ESP RISC-V GCC `esp-14.2.0_20241119`: isolated configuration
`MAIA_NATIVE_PROBE_LWIP_SYS_ARCH=ON`, `MAIA_PRODUCT_SMP=OFF`, build of
`maia_sched_probe_ram` passed and the post-link gate reported no
unresolved/foreign symbols. esptool 4.12.0 identified ESP32-P4 rev v1.3 and
loaded the segments only into RAM. Runner: `run_native_scheduler_probe.py`,
12 s capture; it finished with `RAM native diagnostic: PASS`. No
flash-write command was issued. The script announced a reset to the preserved
application, but the app state after that reset was not verified in this
unit.

Validation commands, from the repository root:

```sh
cmake --build --preset maia-host --target lwip_sys_arch_test -j8
ctest --preset maia-host -R '^lwip_sys_arch_test$'
B=/tmp/maia-lwip-frame-20261204
cmake -S . -B "$B" -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_LWIP_SYS_ARCH=ON -DMAIA_PRODUCT_SMP=OFF
cmake --build "$B" --target maia_sched_probe_ram -j8
PY="$HOME/.espressif/python_env/idf5.4_py3.14_env/bin/python"
PYTHONDONTWRITEBYTECODE=1 "$PY" -m esptool --chip esp32p4 elf2image "$B/maia_sched_probe_ram.elf"
PYTHONDONTWRITEBYTECODE=1 "$PY" tests/hardware/run_native_scheduler_probe.py \
  --image "$B/maia_sched_probe_ram.bin" --log "$B/lwip-frame.log" \
  --capture-seconds 12 --success-marker MAIA_NATIVE_LWIP_SYS_ARCH_PASS \
  --failure-marker MAIA_NATIVE_LWIP_SYS_ARCH_FAIL
```

Artifacts in `../../../maia-rtos-recovery/native-lwip-frame-20261204/`
(SHA-256):

| File | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `a866a80f913ea945898ff8ddfbfb1ab09cf9de0601ed8a6bf657983b81c3788b` |
| `maia_sched_probe_ram.elf` | `d26a977bc854b26a058cb28ba3f41960e2f0948e0473cfeec4557db7831a918b` |
| `maia_sched_probe_ram.bin` | `ffb5286f3ca9606bfab8e6392da32b0189bc1e773cd39f5e7e97c9e5b5f7ad86` |
| `maia_sched_probe.map` | `369b5ec5576cb0da60aa5d44f046d4ee6fe1978d35c35604f181537a141ae22a` |
| `lwip-frame.log` | `0001009fac93cf5a82f121d3c9cd74d146ad5f5e21bc41385fbd3928cbc8de7d` |

The frame uses the IPv4 block `192.0.2.0/24`, reserved for documentation by
RFC 5737 §3 (https://datatracker.ietf.org/doc/html/rfc5737#section-3); these
addresses exist only in the synthetic frame and do not configure a physical
interface. It does not measure latency/WCET,
mailbox pressure, connectivity, STA reception, DHCP, DNS, ISR calls,
cold boot or peak memory use. No new MMIO address or hardware
protocol was assumed; pre-existing facts about core 1 startup and
SYSTIMER remain referenced in the [core 1](../../hardware/EVIDENCE.md#hp-core-1-startup-reference--2026-11-26)
and [SYSTIMER](../../hardware/EVIDENCE.md#native-systimer-base-address-verification) sections.

Next unit: validate STA connection/authentication and events on the Tab5 with a
real network; integrate IPv4 only after implementing and validating DHCP.
