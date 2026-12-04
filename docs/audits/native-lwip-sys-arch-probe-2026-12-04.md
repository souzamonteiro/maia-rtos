# Core lwIP real com `sys_arch` Maia no Tab5 — 2026-12-04

Estado: **HARDWARE-TESTED, LIMITED**. A primeira execução documentada aqui
executou o core lwIP 2.2.0d real (`NO_SYS=0`) e o adaptador
[`sys_arch.c`](../../network/lwip_port/sys_arch.c) sobre o scheduler SMP Maia
no ESP32-P4 rev v1.3. Não há netif, Wi-Fi, DHCP, DNS, `LWIP_RAND`, tráfego
externo nem integração ao produto. O provedor `LWIP_RAND` foi ligado depois;
seus resultados estão no [adendo](#addendum-lwip_rand-nativo--2026-12-04).

## Escopo

O perfil opt-in `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH` é mutuamente exclusivo com
os demais perfis de diagnóstico. Ele compila as fontes core/IPv4/Ethernet do
lwIP como objetos ([CMakeLists.txt](../../CMakeLists.txt)) e o
[probe](../../tests/hardware/native_lwip_sys_arch_probe.c), que:

- inicia o core 1 e o scheduler, com heap Maia estático de 32 KiB;
- cria `lwip_boot` fixada no core 1; ela chama `tcpip_init`, de modo que
  `sys_thread_new` cria o `tcpip_thread` real herdando a afinidade do criador;
- cria `lwip_client` no core 0, que espera o callback de inicialização e
  chama `tcpip_callback_wait`, `tcpip_callback` e `tcpip_try_callback`;
- verifica em cada callback que a execução ocorre no core 1 e que o token
  passado pela mailbox cross-core é o esperado.

Na execução inicial, o probe exigia por `#error` `NO_SYS=0`, IPv4, sem
IPv6/netconn/socket, sem DHCP/DNS, sem core locking, sem `LWIP_RAND` e sem
`TCPIP_THREAD_TEST`. O adendo documenta a alteração para exigir o provedor
Maia em vez de rejeitá-lo.

Correções necessárias para compilar o core real no alvo:

- `LWIP_PLATFORM_ASSERT` chama o hook `maia_lwip_platform_assert`, declarado
  `noreturn` em [cc.h](../../network/lwip_port/include/arch/cc.h); o probe
  imprime um marcador de falha e para, e o teste host encerra com falha.
- [sys_arch.h](../../network/lwip_port/include/arch/sys_arch.h) define
  `sys_msleep` para suprimir o fallback por semáforo de `sys.c`, mantendo a
  implementação Maia por `maia_task_delay_ticks` (antes: símbolo duplicado).

O gate pós-link [`check_native_probe.py`](../../scripts/check_native_probe.py)
recebeu `--allow-archive` explícito; somente este perfil permite `libc.a`.
Membros efetivamente linkados: `atoi`, `ctype_`, `errno`, `memcmp`, `memcpy`,
`memmove`, `memset`, `strlen`, `strncmp`, `strtol` — rotinas puras, sem
syscalls ou runtime externo. Os demais perfis mantêm apenas `libgcc.a`.

## Validação

Host (macOS arm64, Apple Clang 21, preset `maia-host`): build completo e
`ctest --preset maia-host` passaram (121/121), incluindo
`native_probe_gate` (aceita `libc.a` explícito, ainda rejeita
`libpthread.a`) e `lwip_sys_arch_test`.

Negativo: configurar `MAIA_NATIVE_PROBE_LWIP_SYS_ARCH=ON` junto de
`MAIA_NATIVE_PROBE_QUEUE=ON` falhou no CMake com
`The isolated SMP/lwIP probe conflicts with MAIA_NATIVE_PROBE_QUEUE`.

Tab5: ESP32-P4 rev v1.3, ESP RISC-V GCC `esp-14.2.0_20241119`, esptool
4.12.0. `maia_sched_probe_ram.elf`: text 39.252 B, data 16 B, bss 92.528 B.
Gate pós-link: `PASS (project objects + libc.a, libgcc.a; no
unresolved/foreign symbols)`. Captura real:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

O runner carregou apenas segmentos em RAM e reiniciou via RTS; não houve
comando de gravação de flash. O estado da aplicação flash após o reset não foi
consultado nesta unidade (**NOT VERIFIED**).

Artefatos em `../../../maia-rtos-recovery/native-lwip-sys-arch-20261204/`:

| Arquivo | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `73697a731a227ca9baa1f19e4bc2780299aa60e673cad50b7c48dcefc64f0150` |
| `maia_sched_probe_ram.elf` | `ffd30217875e05bdbf8aa33bb48ea5d0ce98348500dcff909724997d3d497ace` |
| `maia_sched_probe_ram.bin` | `90195fd4434180635f025e1ad7ae421085afe799cd82f9feb47a5a06947ac902` |
| `maia_sched_probe.map` | `c1c689e027b3fa3ea4d82008d3abcc14cfda4b7a7ee38b5de98137a02c132e5c` |
| `lwip-sys-arch.log` | `8874fbd8820bdf8184f46fa8520ee6b70cbc1aa80dfe86a9d5794b0eecb6d27f` |

Reprodução a partir da raiz do repositório:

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

## Addendum: `LWIP_RAND` nativo — 2026-12-04

`network/lwip_port/include/lwipopts.h` agora define
`LWIP_RAND maia_esp32p4_random`; o perfil RAM-only compila
[`soc_random.c`](../../soc/espressif/esp32p4/soc_random.c). O teste host usa
um stub determinístico no lugar de MMIO e confirma chamada do provedor durante
`tcpip_init()`. No alvo, o probe também chamou o macro configurado e imprimiu
um valor antes do sucesso.

Host: build + `ctest --preset maia-host`, 121/121. Tab5 v1.3, ESP RISC-V GCC
`esp-14.2.0_20241119`, esptool 4.12.0:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 lwip_rand=2269761558 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Gate pós-link PASS: objetos Maia + `libc.a` permitido neste perfil +
`libgcc.a`, sem símbolos estranhos/não resolvidos. Imagem carregada somente
em RAM, sem gravação de flash. A saída do provedor é pseudoaleatória, como no
app ESP-IDF v5.4.2 sem SAR; esta execução não qualifica entropia. DHCP/DNS,
netif, tráfego e integração de produto não foram exercitados. Artefatos e
hashes: [EVIDENCE.md](../hardware/EVIDENCE.md#lwip_rand-nativo-no-core-real-no-tab5--2026-12-04)
e `../../../maia-rtos-recovery/native-lwip-rand-20261204/`.

## Limites e próxima unidade

Não testados: netif/`ethernet_input` no alvo, timeouts do `tcpip_thread` sob
carga, mailbox cheia, `sys_arch_mbox_fetch` com timeout no hardware, várias
threads lwIP, chamadas de ISR, RX/TX STA, DHCP, DNS, contenção prolongada,
WCET e boot frio. O heap e as pilhas de 4 KiB bastaram para este fluxo, sem
medição de pico. A UQ-020 foi fechada por decisão do owner de usar o
pseudoaleatório do app ESP-IDF; a rota SAR de true entropy permanece não
qualificada.

Próxima unidade: no mesmo perfil RAM-only, registrar uma netif stub e injetar
um quadro Ethernet/IPv4 sintético por `tcpip_input`, ainda sem Wi-Fi ou
DHCP/DNS; a integração ao produto permanece separada.
