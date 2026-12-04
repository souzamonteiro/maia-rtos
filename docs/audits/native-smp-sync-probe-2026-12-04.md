# Primitivas SMP nativas para o lwIP — 2026-12-04

Estado: **HARDWARE-TESTED, LIMITED**. O probe demonstra as primitivas Maia
requeridas pelo `sys_arch` entre os dois HP harts do Tab5 v1.3. Não executa o
core lwIP nem `network/lwip_port/sys_arch.c`, e não habilita tráfego de rede.

## Escopo

O perfil opt-in `MAIA_NATIVE_PROBE_SMP_SYNC` é isolado de outros perfis de
diagnóstico. A imagem inicia o core 1 e o scheduler Maia, com uma tarefa
fixada em cada core, e valida:

- filas de uma posição nos dois sentidos, conteúdo e sequência;
- bloqueio de envio por fila cheia e wakeup remoto;
- 62 bloqueios/wakeups do consumidor em fila vazia;
- bloqueio/wakeup por semáforo e mutex;
- leituras repetidas de `maia_time_us` e `maia_tick_get` em ambos os cores.

No backend RISC-V ESP32-P4 SMP, as operações testadas passam por
`maia_arch_irq_save/restore`, implementado com o lock recursivo global em
`arch/riscv/klock.c`. A notificação de uma tarefa pronta chama o kick do core
remoto em `soc/espressif/esp32p4/soc_smp.c`. O teste host
`scheduler_smp_test` acrescenta uma regressão para esse caminho de notificação.
O contrato público agora limita explicitamente essas garantias ao backend P4;
contenção cross-core iniciada em ISR não foi qualificada.

`maia_tick_get` lê o contador sob o lock SMP. `maia_time_us` lê o SYSTIMER sem
esse lock. O probe observou leituras não decrescentes em cada core, mas não
estabelece ordenação de snapshots simultâneos, precisão, WCET ou comportamento
de todos os ports. Não introduz endereços MMIO ou protocolos novos; as fontes
primárias para inicialização do core 1 e SYSTIMER permanecem em
[EVIDENCE.md: core 1](../hardware/EVIDENCE.md#hp-core-1-startup-reference--2026-11-26),
[SYSTIMER base](../hardware/EVIDENCE.md#native-systimer-base-address-verification)
e [rota SYSTIMER](../hardware/EVIDENCE.md#native-systimer-routing-verification).

## Validação

Host: macOS arm64, Apple Clang. `scheduler_smp_test` passou em CTest (1/1).
A configuração negativa com `MAIA_NATIVE_PROBE_SMP_SYNC=ON` e
`MAIA_NATIVE_PROBE_QUEUE=ON` foi rejeitada pelo CMake como esperado.
O comando negativo foi:

```sh
cmake -S . -B /tmp/maia-smp-sync-negative-20261204 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_NATIVE_PROBE_SMP_SYNC=ON -DMAIA_NATIVE_PROBE_QUEUE=ON
```

Ele falhou com `SMP synchronization probe requires an isolated diagnostic`,
como esperado. `git diff --check` e
`c++ -std=c++98 -Wall -Wextra -Wpedantic -Werror -I include -x c++ -fsyntax-only include/maia/kernel.h`
também passaram.

Tab5: ESP32-P4 rev v1.3, ESP RISC-V GCC `esp-14.2.0_20241119`, esptool
4.12.0. Build limpo RV32 passou; o gate pós-link aceitou somente objetos do
projeto e libgcc, sem símbolos não resolvidos/estrangeiros. O runner carregou
segmentos em RAM:

```text
SMP_SYNC rounds=64 clock_reads=8192 tick_reads=8192 send_blocks=1 recv_blocks=62 sem_blocks=1 mutex_blocks=1 errors=0
MAIA_NATIVE_SMP_SYNC_PASS
MAIA_NATIVE_PREEMPT_PASS
```

O link/objcopy ainda emite os avisos conhecidos de segmento LOAD RWX e
segmentos loadable vazios. Eles não impediram o build nem a execução. O runner
terminou com reset RTS e não emitiu comando de gravação de flash. Uma tentativa
de consulta `uname` após reset expirou; portanto, shell/desktop da aplicação
restaurada **não foram confirmados** nesta unidade.

Artefatos e captura foram preservados em
`../../../maia-rtos-recovery/native-smp-sync-20261204/`:

| Arquivo | SHA-256 |
|---|---|
| `maia_sched_probe.elf` | `bcde05d26c0ab1d0b73827d55800fb3158886b7574af5fb75294b79275c327ca` |
| `maia_sched_probe_ram.elf` | `6ee009beffd78e4f4d1357b6c3fdf862b0ebee7d4615d62968e5ca2ebb2a9647` |
| `maia_sched_probe_ram.bin` | `95c5c0f8eb8b662db84b61faf1d6ced97795f75d4acafa71425da4cdf8d9cc13` |
| `maia_sched_probe.map` | `0d31885de33ea136514457736af346651d86f03378d092f0087b39e3be1999f5` |
| `smp-sync-final.log` | `bf088dcba273794fbeae56c4fdac739fe76b7a10e44a13385fbdf480fe9da6d1` |

Reprodução a partir da raiz do repositório:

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

## Limites e próxima unidade

Não testados: lwIP core, `sys_arch`, mailbox real do lwIP, timeouts do adapter,
afinidade do `sys_thread_new`, RX/TX STA, DHCP, DNS, RNG, tráfego externo,
contenção cross-core originada em ISR, nem boot frio. O firmware do produto
continua sem o core lwIP integrado; UQ-020 permanece aberta.

Próxima unidade: executar o core lwIP real com o `sys_arch` Maia em outro perfil
RAM-only, sem DHCP/DNS/RNG ou tráfego externo; separar esse resultado da
integração posterior ao produto e da verificação da aplicação após reset.
