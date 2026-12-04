# Core lwIP real com `sys_arch` Maia no Tab5 — 2026-12-04

Estado: **HARDWARE-TESTED, LIMITED**. Esta auditoria registra a execução do
core lwIP 2.2.0d real (`NO_SYS=0`) e do adaptador
[`sys_arch.c`](../../network/lwip_port/sys_arch.c) sobre o scheduler SMP Maia
no ESP32-P4 rev v1.3, incluindo o adendo posterior de uma netif stub com
injeção Ethernet/IPv4/UDP por `tcpip_input`. Não testa Wi-Fi físico, DHCP, DNS,
tráfego externo ou integração ao produto. O provedor `LWIP_RAND` foi ligado
depois da primeira execução; seus resultados estão no
[adendo](#addendum-lwip_rand-nativo--2026-12-04).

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

## Limites da primeira execução

Na primeira execução documentada, ainda não havia netif nem
`ethernet_input` no alvo; o quadro sintético de entrada está validado na seção
seguinte. Continuam sem teste os timeouts do `tcpip_thread` sob carga, mailbox
cheia, `sys_arch_mbox_fetch` com timeout no hardware, várias threads lwIP,
chamadas de ISR, RX/TX STA, DHCP, DNS, contenção prolongada, WCET e boot frio.
O heap e as pilhas de 4 KiB bastaram para esse fluxo, sem medição de pico.
A UQ-020 foi fechada por decisão do owner de usar o pseudoaleatório do app
ESP-IDF; a rota SAR de true entropy permanece não qualificada.

## Quadro sintético Ethernet/IPv4 no Tab5 — 2026-12-04

O host e o alvo executam a mesma validação funcional com um quadro Ethernet
IPv4/UDP de 60 bytes, destino `192.0.2.1:12345`, origem
`192.0.2.2:40000` e payload `MAIA`. O host registra uma netif e um PCB UDP
na thread lwIP de teste; no Tab5, o setup e a limpeza da netif ocorrem via
`tcpip_callback_wait`, e a entrada é submetida pela função de entrada da netif
(`tcpip_input`), não chamada diretamente. A saída da netif é descartada por
um `linkoutput` stub; nenhum quadro foi transmitido.

O callback recebeu exatamente um datagrama no core 1, validou porta de origem e
payload e liberou sua referência do `pbuf`. O cliente manteve uma referência
adicional antes da submissão, aguardou a conclusão e observou `pbuf_ref=1`
antes de liberar essa referência. Captura:

```text
LWIP_SYS_ARCH init=1 tcpip_core=1 callback_wait=1 callbacks=2 lwip_rand=3754080147 ipv4_udp=1 payload_ok=1 pbuf_ref=1 errors=0
MAIA_NATIVE_LWIP_SYS_ARCH_PASS
```

Validação: macOS arm64, Apple Clang, preset `maia-host`; build do alvo
`lwip_sys_arch_test` e `ctest --preset maia-host -R '^lwip_sys_arch_test$'`
passaram (1/1). ESP RISC-V GCC `esp-14.2.0_20241119`: configuração isolada
`MAIA_NATIVE_PROBE_LWIP_SYS_ARCH=ON`, `MAIA_PRODUCT_SMP=OFF`, build de
`maia_sched_probe_ram` passou e o gate pós-link reportou ausência de símbolos
não resolvidos/estrangeiros. esptool 4.12.0 identificou ESP32-P4 rev v1.3 e
carregou os segmentos apenas em RAM. Runner: `run_native_scheduler_probe.py`,
captura de 12 s; terminou com `RAM native diagnostic: PASS`. Não foi emitido
comando de gravação de flash. O script anunciou reset para a aplicação
preservada, mas o estado do app após esse reset não foi verificado nesta
unidade.

Comandos de validação, da raiz do repositório:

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

Artefatos em `../../../maia-rtos-recovery/native-lwip-frame-20261204/`
(SHA-256):

| Arquivo | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `a866a80f913ea945898ff8ddfbfb1ab09cf9de0601ed8a6bf657983b81c3788b` |
| `maia_sched_probe_ram.elf` | `d26a977bc854b26a058cb28ba3f41960e2f0948e0473cfeec4557db7831a918b` |
| `maia_sched_probe_ram.bin` | `ffb5286f3ca9606bfab8e6392da32b0189bc1e773cd39f5e7e97c9e5b5f7ad86` |
| `maia_sched_probe.map` | `369b5ec5576cb0da60aa5d44f046d4ee6fe1978d35c35604f181537a141ae22a` |
| `lwip-frame.log` | `0001009fac93cf5a82f121d3c9cd74d146ad5f5e21bc41385fbd3928cbc8de7d` |

O quadro usa o bloco IPv4 `192.0.2.0/24`, reservado para documentação pelo
RFC 5737 §3 (https://datatracker.ietf.org/doc/html/rfc5737#section-3); esses
endereços existem somente no quadro sintético e não configuram uma interface
física. Não mede latência/WCET,
pressão de mailbox, conectividade, recebimento STA, DHCP, DNS, chamadas ISR,
boot frio ou uso de memória de pico. Nenhum endereço MMIO ou protocolo de
hardware novo foi assumido; fatos preexistentes de partida do core 1 e
SYSTIMER permanecem referenciados na seção de [core 1](../../hardware/EVIDENCE.md#hp-core-1-startup-reference--2026-11-26)
e de [SYSTIMER](../../hardware/EVIDENCE.md#native-systimer-base-address-verification).

Próxima unidade: validar conexão/autenticação e eventos STA no Tab5 com uma
rede real; integrar IPv4 somente depois de implementar e validar DHCP.
