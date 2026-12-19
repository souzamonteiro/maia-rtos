# Checklist — MaiaRTOS no Tab5 (ESP32-P4) sem FreeRTOS

Acompanhamento do porte dos drivers e do runtime para o MaiaRTOS nativo.
Cada item só é marcado com evidência (teste no host ou no device) e o commit
correspondente. Detalhes técnicos e evidências ficam em [STATUS.md](STATUS.md).

Legenda: `[x]` concluído · `[ ]` pendente · 🔧 em andamento · 👀 precisa de
conferência do dono (visual, som ou toque)

Escopo: somente o P4. O ESP32-C6 continua com o firmware da Espressif até a F10;
a migração dele é um projeto posterior (ver final).

## Já concluído (antes deste plano)

- [x] Kernel nativo: preempção por timer, FPU, interrupções (CLIC)
- [x] Primitivas: mutex, semáforos, filas, notificações
- [x] Console USB Serial/JTAG nativo
- [x] I²C nativo e expansores PI4IOE
- [x] Alimentação (LDO/PMU) e clocks
- [x] CPU a 360 MHz nativo (CPLL; MEM/SYS 180, APB 90), medido 359 ciclos/µs no Tab5; periféricos do boot sem regressão em log (17/12). Inspeção visual do dono ainda pendente. [Evidência](../hardware/EVIDENCE.md#native-cpu-root-clock-90-to-360-mhz--2026-12-17)
- [x] PSRAM a 200 MHz e DMA
- [x] LCD MIPI-DSI nativo com quadros repetidos e imagem visível 👀 (candidato de refresh contínuo estável em repouso; piscada observada a cada tecla)
- [x] Touch ST7121 nativo 👀 (device com firmware 1; GT911 não validado neste caminho)
- [x] 77 testes de host passando (`e018c2c`)

## F0 — Firmware nativo gravado na flash

🔧 **Em andamento:** o build padrão do produto agora usa XIP e o serviço LCD
nativo com framebuffer PSRAM. O dono confirmou visualmente o shell (`msh>`) e
executou comandos na imagem de teste. A tela ciano dos candidatos anteriores
ocorreu no caminho parcial de vídeo, que não usava o serviço LCD e o framebuffer
aprovados. O dono lembrou que as barras também piscavam: a imagem e o toque
foram confirmados. O candidato de refresh contínuo com buffer único ficou
estável parado, mas piscava a cada tecla. No candidato com double buffering,
o dono confirmou ausência de piscada ao teclar. Após corrigir o preenchimento
da margem inferior, confirmou também ausência da faixa suja (19/11).
O desktop completo ainda não
foi integrado. A validação atual usa o estado morno da PSRAM;
boot frio e recuperação segura de falhas continuam pendentes.

- [x] Imagem nativa no formato do app ESP-IDF, inicializada pelo bootloader de 2º estágio (probe, 17/11)
- [x] Kernel/scheduler e duas tarefas executando por XIP, com preempção por timer real (probe, 17/11; imagem de produto pendente)
- [x] Base de linker flash-XIP testada no probe (IROM/DROM + estado em SRAM; PSRAM apenas como janela runtime, 18/11)
- [x] Closure de inicialização PSRAM do probe colocada em segmento SRAM; referências relocáveis a XIP bloqueadas no link e imagem aceita no device (reset morno, 18/11; rotinas PSRAM não foram executadas)
- [x] ELF completo linkado com o linker XIP experimental e imagem validada: IROM `0x40000020`, descriptor DROM `0x400A0020`, 5 segmentos (18/11)
- [x] Boot XIP da imagem experimental do produto, 3 tarefas, timer e shell self-test até `msh>`; backup/restauração verificados (um reset morno, fallback de display em SRAM; PSRAM, desktop nativo e tela sem validação visual, 18/11)
- [x] Regressão LCD + touch nativos com o código atual (`7a9f24f` + alterações locais): quatro cantos, arraste e soltura; 843 relatórios, 0 erros; confirmação visual do dono (RAM, PSRAM morna, 18/11)
- [x] Validar visualmente o caminho de display do produto com framebuffer PSRAM e serviço LCD nativo: sem piscada ao teclar e sem faixa suja inferior, confirmado pelo dono (19/11; reset morno)
  - [x] Preparar imagem só com shell usando o framebuffer PSRAM e serviço LCD nativos (testes de host OK, 18/11)
  - [x] Observar essa imagem no device: cabeçalho e `msh>` em fundo preto, comandos executados (18/11)
  - [x] Tornar esse o caminho de vídeo padrão do produto XIP e excluir o driver legado em bandas SRAM do alvo padrão (build/imagem XIP validada, 18/11)
  - [x] Revalidar visualmente o binário do build padrão após a reorganização: cabeçalho, `msh>` e comandos visíveis (18/11)
  - [x] Implementar rearmamento do DMA na IRQ de conclusão sem desativar DPI/DSI entre quadros; atualizações e parada pausam no limite do quadro e só liberam o framebuffer depois do drain (84/84 testes host)
  - [x] Gerar e validar a imagem XIP candidata (801.200 bytes, 5 segmentos, entry `0x40000020`)
  - [x] Fazer boot eletrônico até `msh>` sem fatal e restaurar o firmware original com hash verificado
  - [x] Observar o candidato de refresh contínuo por 60 s: estável em repouso, mas pisca a cada tecla pressionada
  - [x] Implementar candidato com double buffering: desenho no buffer traseiro e troca no limite do quadro (84/84 testes host; imagem XIP de 801.488 bytes validada)
  - [x] Observar no device o double buffering: dono confirmou ausência de piscada ao teclar; relatou faixa suja de aproximadamente 5 pixels embaixo (19/11; boot e restauração verificados)
  - [x] Corrigir preenchimento incompleto da margem inferior nos dois caminhos de terminal: 22 linhas cobriam 704 dos 720 pixels; teste de raster reproduziu o defeito e passou após a correção (85/85 testes host; nova imagem XIP validada)
  - [x] Confirmar visualmente a eliminação da faixa inferior na nova imagem: dono confirmou “Sem piscada e sem faixa suja” (19/11; boot e restauração verificados)
  - [x] Comparar com o driver original: o painel DPI usa 1 framebuffer de scanout (`num_fbs = 1`), mas o LVGL desenha em 2 buffers de PSRAM (`double_buffer = true`) e copia no flush sem pausar o vídeo/DMA
  - Medição dos intervalos de refresh movida para [Pendências conhecidas](#pendências-conhecidas-para-o-final).
  - [x] Integrar o serviço de touch no produto XIP: dono confirmou cantos, arraste, soltura, teclado e ausência de piscada/faixa; boot e restauração verificados (19/11; reset morno, ST7121 fw1)
- [x] Integrar no produto o refresh/framebuffer nativo (double buffering observado sem piscada ao teclar e sem faixa inferior; 19/11)
- [x] Integrar no produto o serviço de touch ST7121 fw1 (validação física limitada, 19/11); PSRAM a frio e handoff cache/MMU continuam pendentes
- [x] Linker XIP do produto com closure crítica da PSRAM em SRAM; endereço do `cache_adopt` verificado e imagem aceita (20/11; boot morno, não qualifica cold boot)
- [x] Allocator multi-região — duas regiões SRAM exercitadas no probe XIP (18/11)
- [ ] Inicializar e registrar heap PSRAM após validar boot frio e mapeamento da CPU
- [x] Inicialização nativa da PSRAM no produto XIP após reset morno: cache-adopt, clock/modo e window-sync retornaram 0; serviço LCD anunciou framebuffer PSRAM pronto (20/11). Cold boot e integridade de dados ainda pendentes.
  - [x] Probe RAM-only separado continua recusando aquele snapshot (`VO2_ENABLED` + `DIVIDER_NOT_XTAL`, `0x500`); guard preservado. Não substitui o resultado do caminho canônico do produto nem é teste a frio.
- [x] Boot do produto XIP após cache/MMU: serviços LCD e touch iniciados, self-test do shell (`qtest`) passou e chegou a `msh>`; um reset morno, backup/restauração verificados (20/11).
- [x] LCD, touch e console iniciaram como serviços do produto (20/11); observação visual e interação touch foram confirmadas em execuções posteriores.
- [x] Observação visual do produto XIP por 60 s: dono confirmou tela correta e estável, sem ciano, piscada ou artefatos (reset morno, 20/11)
- [x] Interação touch no produto XIP atual: dono confirmou cruz seguindo o dedo e sumindo ao soltar (reset morno, 20/11)
- [x] Gravação com verificação e restauração pelo `maia-rtos-recovery` (`tests/hardware/run_f0_flash_probe.py`)
- [x] PSRAM/LCD robusto a reset morno: dispositivo já em X8 adotado com perfil verificado; 4 resets seguidos e Files → desktop na mesma sessão passaram (26/11)
- [x] Carregamento de `.mobj` sem gargalo: leitura do arquivo inteiro e liberação do buffer após a relocação; Files 16,8 s → 9 ms e desktop 24,9 s → 12 ms; abertura rápida confirmada pelo dono (26/11)
- [x] Desenho da calculadora MaiaScript com velocidade equivalente à referência (cópia só da região alterada entre framebuffers)
- [x] Imports `host_fs_*` do MaiaScript (Notes) e `strncpy` (Terminal) no loader nativo; Notes, calculadora, Files e Terminal validados no desktop
- [ ] Boot a frio repetido no device (10×) sem falha

## F1 — Biblioteca C/C++ sobre o kernel

- [x] Mutex do kernel protege aquisição/liberação contra preempção local (host tests + compilação RV32, 18/11)
- [x] Backend retargetable de locks da Newlib com mutex do kernel (host test, compilação RV32, contenção `std::mutex` no probe e link do produto XIP, 20/11)
- [x] Entradas Newlib `malloc/free/calloc/realloc` direcionadas ao heap Maia (host tests, compilação RV32, chamadas no probe e link do produto XIP, 20/11)
- [x] Smoke de runtime Newlib/gthread no Tab5: quatro boots por reset morno passaram; runner restaurou o app original e verificou o hash (sem display/PSRAM)
- [x] Syscalls/heap/tempo no device: `write`, `read` vazio (`EAGAIN`) e positivo (4 bytes `Maia` por USB Serial/JTAG, 4 boots), `clock_gettime`, `nanosleep`, `calloc/realloc/free` (20/11)
- [x] `reent` por tarefa: `errno` isolado e ponteiros `__getreent()` distintos; slot/ID reciclado com `errno` reinicializado e chave pthread limpa (4 boots mornos, 20/11)
- [x] Gthread no device: `std::mutex` com contenção, `pthread_key_t` isolado e destrutores ao retornar das tarefas
- [x] Construtores estáticos e guardas C++ no device: probe com construtor global e guarda local concorrente (4 boots mornos); produto XIP chegou a `msh>` (1 boot morno, restauração verificada, 20/11)
- [x] TLS estático local-exec por tarefa (`thread_local` ELF): isolamento em workers, inicialização no boot, inicialização zero, alinhamento de 64 bytes e reuso de slot; 4 boots mornos no Tab5 (20/11). TLS dinâmico e inicializadores/destrutores não triviais continuam pendentes.
- [x] Subconjunto `std::thread`: criação, `get_id`/`this_thread::get_id`, `join` e `detach`; stack liberada após estado `EXITED` e troca para a stack de IRQ; host com reuso de ID e 16 ciclos sequenciais (8 `join`, 8 `detach`) por boot, dois boots mornos no Tab5 (20/11)
- [x] Link e empacotamento do produto XIP com Newlib/gthread atuais (ELF e imagem passaram em 20/11; boot do produto registrado abaixo)
- [x] Boot morno do produto XIP no device: shell `msh>`, `qtest`, serviços LCD/touch; tela estável e interação touch confirmadas visualmente (20/11; cold boot pendente)
  - [x] Repetir boot eletrônico do produto XIP com o runtime TLS integrado: `msh>`, `qtest`, serviços LCD/touch; restauração verificada (20/11; 1 boot morno, sem nova observação visual)
- [x] Heap ampliado de 50 KB para ~257 KB (263.044 B): pool baixo 77 KB + área do bootloader de 2º estágio recuperada (76 KB, `0x4FF28000`) + 104 KB da SRAM alta (`0x4FF4B800`); pilhas da shell (agora 32 KB), LCD, terminal e touch movidas para a SRAM alta. Execução de código na SRAM alta confirmada por sonda no boot (exige writeback do L1D). Dois boots via USB com `mem`/`smp`, desktop 120 s sem fatal, app original restaurado/verificado (26/11). Opção CMake `MAIA_PRODUCT_HIGH_SRAM` (ON).
  - Falha `Native graphics transaction failed` ao abrir o desktop depois do Files movida para [Pendências conhecidas](#pendências-conhecidas-para-o-final).
- [x] Auditoria de símbolos/runtime no ELF e mapa de link do produto: zero nomes proibidos, zero símbolos indefinidos e zero caminhos de runtimes FreeRTOS/ESP-IDF (20/11; ELF, mapa e relatório preservados em `maia-rtos-recovery/native-product-xip-link-20261120/`)

## F2 — Armazenamento

- [x] Driver SDMMC host nativo para leitura e escrita de blocos; serviço de runtime integrado e leitura/escrita de dois setores verificada no Tab5 (21/11).
  - [x] Observação em RAM de alimentação/pinos/controlador passou em dois boots mornos, sem enviar comandos (20/11).
  - [x] Diagnóstico isolado em RAM configurou o slot 0 e executou `CMD0`/`CMD8`: conclusão de `CMD0` e resposta `CMD8` `0x1aa` em dois boots mornos (20/11). Ainda não lê setores nem está integrado ao produto.
- [x] Contrato C de dispositivo de blocos para leitura/escrita multi-setor, limites, progresso parcial e propagação de erros; CTest, ASan/UBSan, C++98 e compilação P4 passaram (21/11).
- [x] Backend SDMMC síncrono de runtime integrado ao boot do produto: DMA alinhado reservado no heap interno, serialização single-core e cache por região; serviço e leitura LBA0 validados no boot completo do produto, além da leitura/escrita física em tarefa MaiaRTOS (21/11).
- [x] Protocolo de cartão SD (inicialização, leitura, escrita)
  - [x] Base SDHC/SDXC: geometria CSD v2 e limites de endereço testados no host; inicialização, leitura IDMAC e escritas CMD24 de bloco único e do serviço de runtime qualificadas no Tab5. Produto XIP chegou a `msh>` após leitura LBA0 pelo serviço (21/11).
  - [x] Diagnóstico isolado em RAM identificou o SDHC (ACMD41, CID/RCA/CSD, seleção e estado pronto); a resposta de `CMD17` e `DATA_OVER` foram observados (20/11).
  - [x] Investigação PIO caracterizou a falha sem aceitar dados: RX_WMARK=0 tornou RXDR observável; acknowledgement W1C, espera por `DATA_OVER` e `CARDTHRCTL=0` não resolveram os 128 acessos zero/FIFO_COUNT=128; disassembly confirmou `lw` em `0x50083200` (20/11). Ver evidências de DTO/CARDTHRCTL.
  - [x] Sonda IDMAC somente de leitura passou em LBA 0 (duas vezes), LBA 1 e início da partição em LBA 32768 (duas vezes); os bytes de LBA 32768 coincidiram exatamente nas repetições e o BPB FAT32 concordou com a partição do MBR. Cache L1D foi sincronizado, ownership retornou e o runner validou capacidade e conclusão (20/11).
  - [x] O setor de boot FAT32 de backup em LBA 32774 coincidiu byte a byte com o setor principal em LBA 32768; a sonda passou a exigir 512 bytes nos dois contadores do host antes de publicar o bloco. Testes host rejeitaram 0, 511 e 513 bytes em cada contador, e a regressão física de LBA 0 passou (20/11).
  - [x] Duas leituras CMD17 consecutivas em um boot para LBA 32768 e 32774; cada transferência passou os contadores TCBCNT/TBBCNT e os buffers coincidiram byte a byte. A comparação é entre setores do mesmo cartão, não com leitor independente (20/11).
  - [x] Referência de software independente no próprio Tab5: firmware auxiliar Arduino/ESP-IDF leu os LBAs 0, 1, 32768 e 32774 sem montar filesystem; os 2048 bytes coincidiram com as capturas nativas. Flash integral restaurada/verificada; desktop e teclado confirmados pelo usuário. Mesmo controlador/cartão, sem teste com outro leitor físico (21/11).
  - [x] Validar no produto Tab5 a inicialização do serviço e leitura LBA0 pela tarefa do shell; boot chegou a `msh>` sem fatal (21/11).
  - [x] Validar o serviço de runtime em tarefa MaiaRTOS: leitura de dois setores contíguos em LBA 69318 e escrita/leitura de padrão nos mesmos dois setores; inicialização, sincronização DMA/cache e conclusão passaram (21/11).
  - [x] Qualificar fisicamente a escrita CMD24 de um bloco: protótipo boot-only passou em LBA 69318, num cluster FAT32 livre; comparação do original, gravação e releitura do padrão, restauração e releitura byte a byte passaram. Flash integral restaurada/verificada (21/11).
  - [x] Validar fisicamente escrita multi-setor pelo serviço de runtime, preservando e restaurando os dois setores originais; ambos os blocos foram confirmados prontos e a releitura coincidiu (21/11). O backend emite CMD24 por setor; CMD25 não foi implementado.
  - [x] Cobrir no host inicialização sticky, timeout simulado no segundo bloco de leitura e de escrita (1/2 concluído) e requisição sobreposta. Após timeout, leituras e escritas retornam `MAIA_SD_NOT_READY` sem novo acesso a MMIO; requisição sobreposta retorna `MAIA_SD_BUSY`. Testes focados e ASan/UBSan passaram (21/11).
  - [x] Cobrir no host a propagação de `MAIA_SD_TIMEOUT` e `MAIA_SD_NOT_READY` dos callbacks mock pelo diskio e MaiaVFS, incluindo erros em `sync`/`close`; o mock é restabelecido manualmente apenas para a limpeza do teste, não para provar recuperação do serviço real (21/11).
  - [x] Testar o boot do produto após falha de inicialização SDMMC: timeout **simulado em software** após CMD8 fez o serviço ficar indisponível, mas o boot chegou a `msh>` e `qtest PASS`; flash restaurada e comparada integralmente (21/11).
  - [x] Estresse concorrente no Tab5: dois workers MaiaRTOS fizeram 16 ciclos cada de escrita/sync/leitura/comparação de registros de 512 bytes, com contenção `BUSY` limitada e yield; arquivos removidos ao final (21/11).
  - [x] Recuperação de erros simulados no diskio: falha única de escrita durante sync seguida de retry e falha de leitura seguida de close/reopen; host e Tab5 passaram. A injeção ocorre antes do callback físico e não simula remoção ou perda de energia (21/11).
  - [x] Host: arquivo sincronizado, fechado, volume desmontado/remontado e conteúdo relido byte a byte; usa disco mock em RAM e não demonstra reboot ou perda real de energia (21/11).
  - [x] Tab5: registro de 512 bytes sincronizado/fechado, reset morno limpo por RTS e conteúdo/EOF verificados no boot seguinte; região de app restaurada e comparada byte a byte. Não testa cold boot, falha física nem perda de energia (21/11).
  - Falhas físicas de transporte, remoção do cartão e perda de energia movidas para [Pendências conhecidas](#pendências-conhecidas-para-o-final).
  - [x] Validar leitura e escrita no cartão de teste em um bloco: LBA 69318 preservado antes do teste; padrão escrito e comparado; setor original restaurado e comparado novamente. O backup dos bytes foi obtido pela referência de software no Tab5 (21/11).
  - [x] Leitura e escrita do serviço integradas e verificadas no Tab5 sem dependências Arduino/ESP-IDF/FreeRTOS; estresse concorrente de software e recuperação de falhas injetadas também passaram (21/11).
- [x] FatFs R0.15 integrado ao SDMMC nativo: montagem sem formatar; create/update/read/remove de arquivo testados no host e no Tab5 (21/11)
- [x] API MaiaVFS de arquivos em `/sd`: open/read/write/seek/sync/close/unlink, caminhos confinados e handles fixos; host, sanitizers, build P4 e diagnóstico no Tab5 passaram (21/11)
- [x] Listagem de diretórios e integração do VFS com shell/Newlib: `cd/pwd/ls`, `cat`, `echo >`/`>>`, `mkdir/rmdir/rm`; lifecycle de arquivo de 17 bytes verificado no Tab5 e POC shell/LCD sem desktop aprovada pelo dono (21/11). Estresse de dois workers, recuperação de falhas injetadas e persistência após reset morno passaram; falhas físicas e perda de energia permanecem pendentes.
- [ ] Configurações persistentes na flash
  - [x] Serviço C MaiaKV com snapshots alternados de 8 KiB, CRC e marcador de commit; falhas injetadas no host preservam a última cópia válida e a recuperação de estado vazio/corrompido é reportada explicitamente. CTest, ASan/UBSan e imagem P4 passaram; nenhuma gravação foi feita no Tab5.
  - [x] Expor `maia.kv` no perfil nativo Tab5, registrar os imports MaiaKV no ELF loader e testar `get/set/remove/contains` pelo compilador/emulador MaiaScript (33/33).
  - [x] Reduzir a reserva excessiva do vetor de tokens; testes host 33/33 e AST lifetime passaram, e um script mínimo compilou no Tab5 para ELF32 de 416 bytes com imagem limpa (22/11).
  - [x] Reduzir o uso temporário de memória no parser/CST, codegen e assembler; o fonte mínimo que importa `maia.kv` compilou no Tab5 para ELF32 de 2.224 bytes, e os testes do assembler passaram (22/11).
  - [x] Executar o módulo compilado no Tab5: corrigida a coerência de cache do loader (writeback L1D + invalidação L1I pela ROM, como `esp_cache_msync` no IDF) e a truncagem do `stdout`; `maiasc --run` imprimiu `MAIA_ENTRY_REACHED` e retornou 42.
  - [x] Qualificar o serviço MaiaKV e os imports nativos de flash no Tab5: chave temporária gravada (set=0), lida após reinicialização ("ok"), removida e confirmada ausente no boot seguinte; `copilot_probe` estava ausente. Runner USB restaurou o aplicativo original em cada etapa (22/11). Sem teste de perda de energia.
  - [x] Executar os wrappers de `import maia.kv` no Tab5: o probe original com `kv.contains`, `isError()` e `42 + r.value()` compilou e retornou 42 em imagem limpa. A investigação identificou o crescimento contíguo do `stringstream`; pool L2 ajustado para 49 KiB e pilha do shell para 16 KiB. Runner USB restaurou o app original e removeu os arquivos temporários (22/11). A cópia de `kv.ms` no SD foi conferida integralmente; sem gravação duplicada.
- [x] Teste de estresse multi-task de leitura/escrita no Tab5: 32 registros de 512 bytes verificados e removidos; recovery runner restaurou o firmware (21/11)
- [ ] Transferência de arquivos pelo `maia.py`
  - [x] Cliente host valida caminhos, confirma cada bloco por leitura de volta, não repete append após timeout e cobre arquivos vazios/erros com serial simulado (9 testes, incluindo abertura com DTR/RTS baixos).
    - [x] Validar `/sd/lib/maia/kv.ms` no Tab5 pelo cliente de transferência do `maia.py`: o arquivo já existia; pull completo de 1.259 bytes conferiu com o fonte local (SHA-256 `2ac4734b6bb1cea998fa5b49f1f742d0dee04ab341f80dba388ad2a35e8e60e0`). Não foi sobrescrito; app original restaurado pelo runner USB (22/11).

## F3 — Periféricos da placa

- [x] Teclado físico M5Stack A164 (STM32F030, 0x6D): entrada nativa na shell verificada com `ls` e `pwd` digitados no teclado (23/11); TCA8418 permanece como fallback sem validação física
- [x] RTC RX8130 — leitura nativa (ajuste de data/hora em [Pendências conhecidas](#pendências-conhecidas-para-o-final))
  - [x] Implementar leitura somente-leitura pelo I2C compartilhado; testes host validam BCD, calendário, weekday, VLF e erros
  - [x] Exercitar `rtc` no Tab5 por USB sem escrita; dados físicos inválidos detectados (`month=00`, `weekday=0x0C`), app original restaurada e hash verificado (23/11)
- [x] INA226 (consumo) — leitura nativa (qualificação sob carga em [Pendências conhecidas](#pendências-conhecidas-para-o-final))
  - [x] Serviço INA226 somente-leitura no I2C compartilhado; valida IDs TI, configuração, calibração e medições, sem escrever registradores nem ler Mask/Enable
  - [x] Teste host cobre ordem/decodificação, identidade, erros BUSY, ausência de escrita e cálculo pela tensão do shunt Tab5 de 5 mΩ sem depender de CAL
  - [x] Teste USB: modo contínuo e leitura de barramento/shunt confirmados; CAL veio zero, então corrente/potência são derivadas do shunt sem alterar o INA226; app original restaurada e hash verificado (23/11)
- [x] Bateria IP2326 — tensão e sinal bruto (semântica de carga em [Pendências conhecidas](#pendências-conhecidas-para-o-final))
  - [x] Comando `battery` lê a tensão pelo INA226 e informa o nível bruto do sinal P6 do expansor, sem afirmar estado de carga nem estimar percentual
  - [x] Teste USB no Tab5: `7987 mV`, sinal `LOW`; contenção BUSY foi tratada com retry limitado, touch não invalidou entrada e o app original foi restaurado/verificado (23/11)
- [x] Brilho da tela (LEDC)
  - [x] Teste USB `backlight 50`/`100`: LEDC duty `0x1FF0` e GPIO22 reassociado ao LEDC/GPIO; app original restaurado/verificado (23/11)
  - [x] Varredura visual `100→75→50→25→5→0→100` confirmada pelo dono ("Brilho funcionou."); app original restaurado/verificado (23/11)
- [x] Desligamento
  - [x] `maia_tab5_power_off` (porta nativa de `bsp_generate_poweroff_signal`): 3 pulsos de 100 ms em P4 do expansor 0x44, preservando os demais bits, retry em BUSY e P4 sempre devolvido a baixo em falha parcial; teste host `tab5_power_test`
  - [x] Comando shell `poweroff` apaga o backlight antes dos pulsos e informa se o aparelho continuar ligado
  - [x] Teste USB no Tab5: desligou com o USB conectado (confirmado pelo dono); após religar, app original restaurada com hash verificado e desktop de volta (23/11)
- [x] Sensor de movimento BMI270
  - [x] Identificação somente-leitura no endereço `0x68`: `imu id` leu CHIP_ID `0x24`; app original restaurada e verificada (23/11)
  - [x] `imu init` carregou a configuração Bosch e habilitou accel/gyro em 200 Hz; `imu read` retornou amostras brutas no Tab5; app original restaurada e verificada (23/11)

## F4 — Sistema utilizável sem FreeRTOS

- [ ] Shell completa sobre o kernel nativo
- [ ] Jobs e processos da shell
- [ ] Carregador `.mobj` (memória executável + sincronização de cache)
  - [x] `runelf <arquivo.mobj>` lê ELF por offsets sem buffer integral; testes host com ASan/UBSan (3/3) e probe USB abriram SciCalc de 57.256 bytes, alocaram 36.096 bytes e chegaram a `maia_module_main` (20 s sem marcador fatal; firmware original restaurado/verificado, 24/11). Isso valida o caminho de leitura/dispatch, não a interface.
  - [x] Adaptador nativo para `draw_*`, `host_bind_*`, `host_app_*` e `powf`; 6 testes host focados com ASan/UBSan e build P4 validados. O produto agora usa RV32IMAFC/ILP32F, compatível com os módulos MaiaScript single-float, e preserva o último estado de toque quando ainda não há amostra válida.
  - [x] Confirmar SciCalc nativa no Tab5: título/controles visíveis, toque e teclado produziram `2+3*4 = 14`, saída normal código 0 após encerramento pelo dono; firmware original restaurado/verificado (24/11). O runner encerrou antes dos 60 s solicitados por causa dessa saída normal.
- [ ] Compilador MaiaScript no device
  - [x] Suíte host compilador → assembler → emulador RV32: 33/33, incluindo lógica real da SciCalc (`2+3*4=14`, potência e divisão por zero); interface gráfica simulada, sem validação visual nativa (23/11)
- [ ] MNM (serviços nativos) sobre o kernel
  - [x] Ponte `sleep_ms` usa a espera do scheduler nativo e propaga falhas; regressões host e módulo MaiaScript no Tab5 (300 ms solicitados, 309 ms medidos; app original restaurada/verificada, 23/11)
  - [x] Preservar o host dos wrappers MNM em chamadas aninhadas e falhas de validação; testes host com/sem TLS e smoke no Tab5, com app original restaurada/verificada (23/11). O carregador ainda exige serialização.
  - [x] `write_fd` da shell retorna a contagem correta ou erro observável; testes host e módulo no Tab5 confirmaram stdout, stderr e redirecionamento, com app original restaurada/verificada (23/11). A saída atual é textual, sem NUL embutido, e o callback não confirma transmissão física.
  - [x] Impedir anúncio de framebuffer fixo não qualificado: gráficos MNM nativos são informados como indisponíveis e `fill_rect` retorna erro; teste host e smoke USB passaram (23/11).
  - 🔧 Integrar os callbacks gráficos ao serviço LCD sem violar a propriedade dos framebuffers
    - [x] Lease incremental, preservação do quadro e apresentação serializados pelo owner LCD; exclusividade aninhada e limpeza ao retorno de módulos (testes host focados).
    - [x] Build do firmware nativo P4 concluído.
      - [x] Criar e compilar fixture MNM que desenha quadro colorido e publica uma atualização parcial; runner USB usa gravação/restauração verificadas.
      - [x] Executar duas vezes o smoke gráfico no Tab5 via USB: dois lotes publicados, módulo retornou 0, shell viva, diretório temporário limpo e firmware original restaurado/verificado; na repetição, cada quadro ficou 8 s (24/11).
      - [x] Confirmar visualmente o quadro colorido e sua preservação após a atualização parcial; confirmação do usuário na repetição com quadros de 8 s (24/11).
      - [x] Confirmar SciCalc nativa com controles, toque, teclado e saída normal (24/11).
      - [x] Confirmar desktop nativo visualmente por 60 s, com elementos visíveis e estáveis, sem fatal; confirmação do usuário e restauração verificada (25/11).
- [x] Desktop nativo — abertura visual confirmada 👀
- [x] Desktop nativo — toque, abertura e retorno do app Banner confirmados pelo usuário (probe USB de 120 s, 25/11)
- [x] Files — execução direta, navegação, setas ↑/↓ sem fechar o app e fechamento no X confirmados no Tab5; o usuário confirmou tempo de resposta normal e setas funcionando. A API MNM normaliza as sequências ANSI do teclado; testes host passaram. O caminho de listagem VFS direta mediu `/sd` (74 entradas) em 130–137 ms e `/sd/DCIM` (2 entradas) em 59 ms, contra ~4,35 s na medição anterior de `/sd`. O loader registrou 16,75 s para carregar `files.mobj`; `/sd/apps` não foi cronometrado novamente.
- [x] Files — abertura pelo ícone do desktop nativo revalidada via USB com a imagem P4 sem diagnóstico (26/11). O usuário confirmou entrada quase instantânea em `/sd/apps`, navegação com ↑/↓ e retorno imediato ao desktop pelo X. A abertura levou ~15 s; firmware original restaurado e verificado.
- [ ] Validar abertura/retorno dos demais aplicativos a partir do desktop
- [ ] Validar funcionalidade completa dos apps: Alarm, Notes, Term, Editor, Clock, Sysinfo e Banner (Banner teve apenas abertura/retorno confirmados); operações de arquivos do Files também permanecem sem validação 👀
  - [x] Files: navegação por pastas, setas ↑/↓ e fechamento no X confirmados; ainda falta validar as operações de arquivos.
  - [x] SciCalc (`2+3*4=14`): desenho, toque, teclado e saída confirmados no firmware nativo (24/11)
- [x] Suíte host de transferências do `maia.py` passando (14/14, 24/11)
- [x] Restabelecer a suíte host após o primeiro desktop nativo: build limpo no Mac e 110/110 testes CTest aprovados, sem exclusões (25/11).

## F9 — Segundo núcleo (SMP)

- [x] Integrar a partida do core 1 ao produto
  - [x] Partida isolada via USB no Tab5: worker e pilha em SRAM interna, `hart=1`, 1.024 trocas atômicas verificadas e estacionamento confirmado em duas partidas; app original restaurado/verificado (26/11). Testes host positivos/negativos e validação da imagem passaram.
  - [x] Produto `maia_m0` liga o core 1 no boot (`[F9] MAIA_CORE1_ONLINE hart=1`), que fica online como worker em SRAM com heartbeat; comando `smp` e `cpuinfo` na shell. Duas partidas via USB: 3/3 pings OK por partida, heartbeat crescendo; desktop por 120 s sem fatal; app original restaurado/verificado (26/11).
  - [x] Executar tarefas do kernel no core 1: o scheduler roda nos dois núcleos; `maia_shell`, desktop e apps ficam no core 1 (afinidade 2, opção `MAIA_PRODUCT_SHELL_AFFINITY`); LCD, touch, telemetria e idle ficam no core 0. `ps` mostra `lcd` (CPU 0) e `maia_shell` (CPU 1) em RUN ao mesmo tempo (26/11).
- [x] Interrupções entre processadores (IPI): `FROM_CPU` 0/1 na linha CLIC 17 dos dois núcleos; tick de 1 kHz no core 0 dispara IPI de time-slice no core 1; acordar uma tarefa avisa o núcleo dela (26/11).
- [x] Filas de execução por núcleo: tarefa atual, idle e afinidade por núcleo no `ksched`; teste host `scheduler_smp_test` (26/11).
- [x] Spinlocks e revisão das seções críticas: `maia_arch_irq_save` agora também pega um lock global recursivo do kernel; trap mantém o lock entre commit e seleção (migração segura); não há seções só-locais nos drivers (26/11).
  - [x] Flash/KV a partir do core 1: a operação migra para o core 0 e o core 1 espera em SRAM durante o suspend do L2. Módulo KV no core 1: 234 operações, 234 freezes e 234 migrações, sem erro (26/11).
- [x] Desktop no core 1 com o dono no aparelho: Files, Notes e calculadora funcionando (26/11).
- [x] Desempenho dos apps MaiaScript igual à referência: apps desenham direto no framebuffer exibido, e o `display_sync` só faz writeback da área alterada, como na referência. Dono: "Está excelente! Parece mais rápido para carregar os apps" (26/11)
- [x] Estresse concorrente de 10 min no Tab5: 3.703 iterações no core 1, com leituras KV/SD e desenho direto via LCD/DMA; serviço touch ST7121 pronto no boot. 19 checkpoints, `MAIA_SMP_STRESS_PASS`, exit 0, sem fatal; módulo temporário removido e firmware de referência restaurado/verificado (26/11).

## F5 — Áudio

- [x] I2S com DMA
  - [x] Driver nativo I2S1 TX estéreo 48 kHz/16-bit com AHB-DMA; testes host e imagem P4 passaram. Tom de prova completado em dois boots no Tab5 (26/11).
  - [x] Captura I2S1 RX em TDM de quatro canais, 16 bits, 48 kHz nominal, com AHB-DMA. Dois boots receberam 24.000 frames cada e voltaram à reprodução sem erro (27/11). Captura e reprodução não são simultâneas.
- [x] Codecs ES8388 e ES7210
  - [x] ES8388 validado com saída acústica; ES7210 validado com amostras variáveis nos quatro slots. A gravação com tom conhecido foi ouvida e aprovada no Tab5 (29/11).
- [x] Amplificador NS4150B
  - [x] Controle de enable via PI4IOE1 e saída acústica confirmados no Tab5.
- [x] Beep e som de boot
  - [x] Implementar beep e chime de boot nativos com dreno que mantém o DMA alimentado até concluir os buffers pendentes.
  - [x] Corrigir o DMA TX: anel circular de descritores com reinício (reset do canal + START) a partir do buffer mais antigo apenas após underrun real; reset do canal DMA e do FIFO I2S antes de cada início. A variante one-shot causava tremor audível (~100 Hz) e foi descartada.
  - [x] Validado no Tab5 (29/11): chime + 5/5 beeps sem erro em dois ensaios protegidos; o dono ouviu os sons sem o tremor. Um leve ruído de "circuito ligando" ao final é semelhante ao da referência e foi considerado normal.
  - [x] Comparar com a referência usando gravação estéreo: a sequência de alturas corresponde (aprox. 520/660/780 Hz); a forma triangular nativa tem mais harmônicos e ficou cerca de 14 dB mais baixa na nota de 784 Hz nesta captação. O dono considera o resultado aceitável. Firmware original restaurado/verificado.
- [x] Reprodução e gravação de WAV
  - [x] Gravação WAV estéreo PCM 16-bit/48 kHz com captura DMA e escritor VFS em tarefas separadas; `rec /sd/MAIA-WAV-PROBE.wav 2` concluiu no Tab5 com 384.000 bytes, sem fatal e com restauração da aplicação original verificada (27/11).
  - [x] Leitura integral do SD pelo firmware de referência: 384.044 bytes, cabeçalho RIFF válido e 96.000 frames estéreo (27/11).
  - [x] Aumentar a tolerância do gravador: fila de 128 blocos (640 ms nominais), com 72 blocos adicionais alocados temporariamente no heap; falha de reserva reportada explicitamente. Testes host e build P4 passaram.
  - [x] Repetir gravação protegida após a correção: 4 s/768.000 bytes, pico da fila 7/128, maior escrita SD 38.943 µs, sem fatal e com firmware original restaurado/verificado (28/11). A execução não reproduziu a pausa de 290 ms.
  - [x] Compilar e executar a imagem de referência instrumentada (ESP-IDF 5.4.2, 28/11). A primeira leitura retornou `ESP_ERR_TIMEOUT` após 1 s, antes de qualquer frame; o TX também estava desabilitado (`ESP_ERR_INVALID_STATE`).
  - [x] Corrigir estado pendente do TX duplex: reabilitar um canal agora cancela seu desligamento adiado. Confirmado na placa sem warmup adicional: `rec` de 2 s gravou 384.000 bytes, sem erro de I2S; imagem original restaurada e flash conferida byte a byte.
  - [x] Validar gravação com tom conhecido: `rec /sd/MAIA-WAV-QUALITY-20261129.wav 4` capturou 768.000 bytes enquanto o host tocava 440 Hz; fila máxima 12/128 e maior escrita 55.827 µs. A reprodução do WAV no Tab5 foi ouvida e aprovada pelo usuário (29/11). Na primeira tentativa, `rec` chegou antes do áudio estar pronto e retornou `NOT_READY`; a repetição aguardou o sinal de inicialização.
  - [x] Implementar e validar a reprodução WAV nativa: `play /sd/MAIA-WAV-QUALITY-20261129.wav` concluiu no Tab5; firmware original restaurado/verificado após os testes (29/11).
- [x] MP3 (libhelix)
  - [x] Integrar decoder, comando `play` e avisos de licença; testes host e imagem P4 passaram.
  - [x] Validar no Tab5: fixture estéreo tocou até `Playback finished.` em dois ensaios protegidos, sem fatal e com firmware original restaurado/verificado (29/11).
  - [x] Confirmar saída acústica: no ensaio controlado, o dono ouviu os três MP3 e o beep de referência e considerou volume/timbre aceitáveis. A captura C920 não permitiu medição confiável de frequência (29/11).

## F6 — Pendrive USB

- [x] Selecionar a USB Host Library da Espressif + `usb_host_msc` para o P4; a configuração auditada não oferece TinyUSB host para esse alvo.
- [x] Primitivas bloqueantes nativas do MaiaRTOS: `mutex`, semáforo e filas com timeout; testes host, `qtest PASS` no boot do Tab5 e uso pelo serviço USB (01/12). Commit pendente.
- [x] Portar USB Host Library/HCD DWC, PHY/IRQ, VBUS e DMA sem FreeRTOS/ESP-IDF (por polling; IRQ fica nas pendências)
  - Sonda nativa em RAM: VBUS, conexão e reset da porta raiz passaram em dois boots no Tab5, com enlace de 480 Mb/s. [Evidência](../hardware/EVIDENCE.md#native-tab5-usb-a-root-port--2026-11-29).
  - [x] EP0 High Speed: dois boots em RAM validaram `SET_ADDRESS` e os descritores do dispositivo `13fe:6000` (SCSI/Bulk-Only); commit pendente. [Evidência](../hardware/EVIDENCE.md#native-tab5-usb-a-ep0-descriptors--2026-11-29).
  - [x] Completar a enumeração com seleção de configuração e integrar canais e ciclo de conexão ao HCD do produto ([soc_usb_host.c](../../soc/espressif/esp32p4/soc_usb_host.c), DMA por descritores na SRAM alta). O IRQ foi substituído por polling de 250 ms (ver pendências).
  - [x] Validar MSC read-only em sonda RAM: `INQUIRY`, `TEST UNIT READY`, capacidade e leitura de LBA 0 concluídas com a unidade SanDisk `0781:b155`; 512 bytes lidos (CRC32 `ac2c863e`), sem escrita. [Evidência](../hardware/EVIDENCE.md#native-tab5-usb-a-msc-read-only-probe--2026-11-30).
  - [ ] Driver de produto tolerante ao estado intermitente da SanDisk: timeouts em todas as transferências, recuperação BOT (reset MSC, CLEAR_FEATURE HALT, reset da porta), retentativas espaçadas para `02/3A/00` e `/usb` marcado como "sem mídia" sem travar o sistema.
    - [x] Camada MSC Bulk-Only/SCSI independente de hardware ([usb_msc.c](../../drivers/usb/usb_msc.c)): CBW/CSW, recuperação por CLEAR_FEATURE HALT e Bulk-Only Reset, REQUEST SENSE mapeado (sem mídia, não pronto, protegido contra escrita), `TEST UNIT READY` com retentativas limitadas, leitura/escrita em lotes de 64 blocos e exposição como block device do FatFs. Teste host com pendrive simulado e injeção de falhas (sem mídia, unit attention, stall, timeout, tag inválida, desconexão) passou com ASan/UBSan; compila no produto P4 (30/11).
    - [x] HCD DWC2 de produto implementando o transporte da camada MSC.
    - [x] Serviço [usb_storage.c](../../boards/m5stack/tab5/usb_storage.c): tarefa MaiaRTOS com hot-plug, retentativas espaçadas, estado `NO_MEDIA`, montagem/desmontagem de `/usb` e comando `usb status|rescan|eject` na shell (01/12).
    - [x] CSW após WRITE usa o timeout do comando (o pendrive só responde depois de gravar a flash); `cp`/`write` passam a verificar `fclose`/`ferror`. Regressão host com CSW atrasado (01/12).
  - Nota: o PID correto da SanDisk é `0781:55b1`; as entradas antigas "`0781:b155`" tinham os bytes invertidos.
  - Investigação do estado `13fe:6000`/`02/3A/00` e do stall pós-ciclo de VBUS movida para [Pendências conhecidas](#pendências-conhecidas-para-o-final); não bloqueia o porte. Histórico:
    - [x] Comparar `TEST UNIT READY` com CBW direction IN (referência) e OUT (sonda) no mesmo boot. No `13fe:6000`, ambos retornaram `02/3A/00`; na SanDisk `0781:b155`, ambos retornaram CSW `00` e LBA 0 passou (CRC32 `ac2c863e`) com CDB de 12 bytes, como na referência. Sem remover a unidade, o firmware de referência voltou a repetir `02/3A/00` após o reset; direção e comprimento do CDB não explicam a divergência.
    - [x] Confirmar que `13fe:6000` e `0781:b155` são estados de enumeração da mesma SanDisk, não pendrives diferentes.
    - [x] Testar ciclo de USB5V por software: após desligar/ligar VBUS por 1 s, a SanDisk voltou como `0781:b155`, pronta e com capacidade correta; em três tentativas, porém, `READ(10)` parou no bulk-IN. Sem ciclo, LBA 0 passou antes e depois. [Evidência](../hardware/EVIDENCE.md#native-usb5v-cycle-before-msc-read--2026-11-30).
- [x] Preparar FatFs/VFS para volumes independentes `/sd` (pdrv 0) e `/usb` (pdrv 1); teste host comprova montagem concorrente e arquivos homônimos isolados. O MSC nativo ainda não está conectado a esse caminho.
- [x] Portar MSC e integração FatFs/VFS sem FreeRTOS/ESP-IDF (01/12)
- [x] Montar, ler, escrever, desmontar e remontar pendrive físico (01/12)
  - SanDisk `0781:55b1`, High Speed, 488.914.944 blocos; `/usb` montado e listado no boot.
  - `write` + `cat`; `cp` de WAV (384.044 B) e BMP (1.843.266 B) do SD para `/usb`; `umount` → `usb rescan` → conteúdo persistido; cópia de volta para o SD com tamanho correto; `rm` dos arquivos de teste. 3.708 comandos MSC, 0 falhas, 0 timeouts. Firmware original restaurado/verificado. [Evidência](../hardware/EVIDENCE.md#native-usb-mass-storage-service--2026-12-01).
  - Heap reduzido de ~257 KB para ~252 KB para acomodar o DMA, a pilha do serviço e os buffers USB na SRAM alta.
  - Remoção/reinserção física a quente ainda não testada (ver pendências).

## F7 — Wi-Fi (C6 com firmware atual da Espressif)

- [x] SDIO host nativo (slot 1, 4 bits, 16 MHz, DMA; barramento compartilhado com o `/sd`)
- [ ] `esp_hosted` (lado host) sobre o kernel
  - [x] Handshake: abrir data path, evento INIT (chip `0x0D`), envio do host config
  - [x] Filas RX/TX limitadas a 4 pacotes, payload até 1524 B, APIs de cópia send/receive
  - [x] Parsing de cabeçalho, validação condicional de checksum e throttle START/STOP
  - [x] Leitura/ack do latch SDIO pelo handler, com status de contingência a cada 100 ms
  - [ ] Encaminhar IRQ SDIO ao kernel e eliminar o polling
    - [x] Rota da fonte SDIO do P4 para linha CLIC livre; ISR mascara a linha, limpa o latch e notifica `c6_link`.
    - [x] Tarefa drena o estado do C6 e rearma a IRQ; fallback de status permanece a cada 100 ms.
    - [x] Executar teste protegido IRQ-only no Tab5 (06/12): sem evento INIT em 5 s e `wifi scan` falhou; controle com polling encontrou 7 redes. App original restaurado/verificado. [Evidência](../hardware/EVIDENCE.md#teste-ab-do-perfil-irq-only-sdio-do-c6--2026-12-06).
    - [x] Instrumentar e repetir o perfil diagnóstico (06/12): 0 callbacks, 0 latches/notificações, 484 timeouts; `int_raw` inicial `0x00484800`. Não prova assertion elétrica nem valida a IRQ; fallback mantido. [Evidência](../hardware/EVIDENCE.md#contadores-do-perfil-irq-only-sdio-do-c6--2026-12-06).
    - [x] Corrigir gate global do SDHOST: ativar `CTRL.INT_ENABLE` (bit 4) junto à máscara do slot C6 (bit 17), preservando habilitações de outras fontes.
    - [x] Validar IRQ-only no Tab5 (06/12): 2 callbacks, 1 latch, 2 notificações/wakes, INIT e scan com 6 APs; sem polling periódico, fatal ou falha de restauração. [Evidência](../hardware/EVIDENCE.md#gate-global-de-irq-do-sdhost-no-tab5--2026-12-06).
    - [x] Adicionar trace opt-in do estado SDHOST/CLIC no erro de rearm e regressões host para deriva do mapa/controle. Tab5 (08/12): 2 callbacks, `rearm_err=0` durante SNTP/HTTPS; a perda anterior não se reproduziu, nem ao repetir a fixture SNTP local UDP 18123 (`controlled_pass=true`). HARDWARE-TESTED, LIMITED; causa ainda aberta em UQ-025. [Evidência](../hardware/EVIDENCE.md#diagnóstico-da-rota-irq-sdio-do-c6--2026-12-08).
    - [ ] Avaliar remoção do fallback de status de 100 ms no build padrão.
  - [ ] RPC (protobuf): init, modo, scan, conexão, eventos
    - [x] Confirmado o envelope: TLV `RPCRsp`/`RPCEvt` e campos protobuf `msg_type`, `msg_id`, `uid`.
    - [x] Cliente RPC serializado: init, modo STA, start, scan, configuração/conexão e disconnect; respostas correlacionadas por UID.
    - [x] Consulta do MAC STA via `GetMACAddress` (RPC 257), com resposta de seis bytes e status específico do protobuf; HOST-TESTED, sem consulta física nesta etapa.
    - [x] Confirmar no Tab5 o MAC STA com `wifi mac` (04/12): duas respostas iguais e válidas, argumento extra rejeitado, STA desconectada e app original restaurado. [Evidência](../hardware/EVIDENCE.md#tab5-native-sta-mac-query--2026-12-04).
    - [x] Eventos STA conectado/desconectado atualizam o estado assincronamente no RX SDIO; eventos tratados não ocupam a fila RPC/dados. Status diferencia connecting/associated/disconnected; IPv4 vem do netif lwIP (DHCP).
    - [x] Teste host de framing, configuração STA, scan, eventos, SSIDs não imprimíveis e pacote malformado com ASan/UBSan; build bare-metal P4 aprovado.
    - [x] Validar init/scan no Tab5: corrigidos `resp=0` omitido pelo protobuf e framing SDIO sem alinhamento entre quadros; `wifi scan` encontrou 21 redes (12 exibidas), sem `malformed RX stream`, e `wifi status` confirmou RPC inicializado. Sem fatal; app original restaurado/verificado (03/12).
    - [x] Smoke test protegido após integrar o callback RX: boot sem fatal, `wifi scan` encontrou 12 redes e `wifi status` confirmou link/RPC prontos e STA desconectada. Região de flash de 3 MiB restaurada com hash idêntico ao backup e boot original confirmado (03/12).
    - [ ] Validar conexão/autenticação e eventos STA no Tab5 com uma rede real; validar IPv4 somente após implementar DHCP.
      - [x] Preparar execução sem registrar credenciais e sem solicitar persistência Wi-Fi no C6; executado no Tab5: transporte e evento de desconexão (reason=15) OK, associação falhou no handshake com o AP (reason=15; referência ESP-IDF via GUI também não associou na captura). [Procedimento](../hardware/EVIDENCE.md#private-sta-association-test--run-association-failed-ap-handshake), [acompanhamento](../hardware/EVIDENCE.md#sta-association-follow-up-antenna-switch-diagnostics-reference-capture--2026-12-04).
      - [x] Portar o switch de antena do BSP (PI4IOE @0x43 P0), scan em todos os canais, log BSSID/RSSI e correção do marcador do runner; HOST-TESTED e executado no Tab5 (antena ativada, reason=15 persiste).
      - [x] Obter `StaConnected` real: associado a `MONTEIRO_GSM BAHIA 2.4G` (WPA/WPA2), status `associated` e disconnect explícito (reason=8). [Evidência](../hardware/EVIDENCE.md#native-sta-association-passes-on-a-second-ap--2026-12-04). Malha `Monteiro` ainda com reason=15 (UQ-022).
- [ ] lwIP com `sys_arch` do Maia
  - [x] Fixar o core lwIP 2.2.0d do fork Espressif no commit `fa4dffdfac52587a26c1f29258376df750cf8474`, mantendo `COPYING`; sem portar o adaptador FreeRTOS.
  - [x] Smoke host com `tcpip.c`, core/IPv4/Ethernet reais e `sys_arch.c`: callbacks, `pbuf` aceito/rejeitado e posse; build + CTest `lwip_sys_arch_test` passaram (1/1, 04/12). Usa APIs Maia simuladas e `TCPIP_THREAD_TEST`; não testa escalonador, concorrência real nem hardware.
  - [x] Validar as primitivas cross-core requeridas pelo `sys_arch` no Tab5 v1.3: probe RAM-only com filas bidirecionais, bloqueios/wakeups, semáforo, mutex e leituras de tempo/tick nos dois núcleos; 64 rodadas, 0 erros. Evidência limitada, sem core lwIP, `sys_arch`, DHCP/DNS/RNG ou tráfego de rede; detalhes na [auditoria](../audits/native-smp-sync-probe-2026-12-04.md) e [captura](../hardware/EVIDENCE.md#maia-primitivas-de-sincronizacao-smp-no-tab5--2026-12-04).
  - [x] Validar no Tab5 o `sys_arch` MaiaRTOS com o core lwIP real, sem FreeRTOS: probe RAM-only com `tcpip_thread` no core 1 e callbacks (`wait`, `callback`, `try_callback`) originados no core 0; `errors=0` (04/12). Evidência limitada: sem netif, DHCP/DNS/RNG, tráfego ou produto; [auditoria](../audits/native-lwip-sys-arch-probe-2026-12-04.md).
  - [x] Injetar quadro Ethernet/IPv4/UDP sintético por `tcpip_input` numa netif stub no Tab5: entrega UDP, payload `MAIA` e ownership do `pbuf` validados; RAM-only, sem Wi-Fi/DHCP/DNS ou gravação de flash (04/12). [Evidência](../hardware/EVIDENCE.md#quadro-sintetico-ethernetipv4-no-core-lwip-tab5--2026-12-04) e [auditoria](../audits/native-lwip-sys-arch-probe-2026-12-04.md#quadro-sintetico-ethernetipv4-no-tab5--2026-12-04).
  - [x] Provedor de números aleatórios nativo, igual ao ESP-IDF v5.4.2 (`esp_random`, origem do `LWIP_RAND` no ESP-IDF): leitura de `WDEV_RND_REG` com espera mínima e XOR com o LP timer, sem SAR ADC (pseudoaleatório, como no app ESP-IDF). Tab5 v1.3, 2 execuções RAM-only: 256 palavras, 0 repetições, ~50% de bits 1, espera respeitada; [evidência](../hardware/EVIDENCE.md#rng-nativo-portado-do-esp_random--2026-12-04). Não é fonte criptográfica.
  - [x] Ligar `LWIP_RAND` ao `maia_esp32p4_random` portado do ESP-IDF e validar no lwIP real no Tab5 v1.3: `tcpip_init` e chamada explícita completaram, `lwip_rand=2269761558`, callbacks cross-core e `errors=0`; host confirma que `tcpip_init` invoca a função configurada. RAM-only, sem flash, DHCP/DNS ainda desligados; [evidência](../hardware/EVIDENCE.md#lwip_rand-nativo-no-core-real-no-tab5--2026-12-04).
    - [x] Conferir mapa da revisão v1.3 e observar os gates de RNG/ADC em dois boots mornos em RAM; não comprova entropia. [Evidência](../hardware/EVIDENCE.md#esp32-p4-rng-source-research--2026-12-04).
    - [x] Auditar os estados alterados pelo bootloader ESP-IDF fixado e comparar com o TRM v1.3; registrar divergências de rota analógica, timer, `ADC_XPD_SARx_FORCE` e reset I2C. Sem driver SAR nem teste que qualifique entropia.
    - [x] Esclarecer a intenção do valor `ADC_XPD_SARx_FORCE=3` pelo helper P4 atual do ESP-IDF (`force power up`); o TRM ainda omite 2/3 e isso não valida o hardware.
    - [x] Comparar o helper ESP-IDF atual e o TRM v0.7: registram valores de rota/cleanup e `RSTB`/`EOF_NUM`, mas não provam aplicabilidade ao chip v1.3 do Tab5.
    - [x] Revisar ESP32-P4 Errata v1.5: v1.3 está na tabela, sem errata ADC/RNG; I2C-308 trata de slave non-FIFO, não do REGI2C analógico. Issue search sem esclarecimento; UQ-020 foi depois fechada pela decisão de não usar SAR.
    - [x] Comparar guias v5.4.2/v6.1.1 com as fontes do bootloader; a afirmação de v6.1.1 sobre manter a entropia ativa conflita com seu código de disable. Sem teste v6.1.1 no Tab5.
    - [x] Consultar TRM geral P4 v1.0 e guias/datasheets por revisão: passos recentes de ADC não explicam a rota de entropia; RNG separado é mudança listada para v3.x. Aplicabilidade ao v1.3 não confirmada.
    - [x] Por decisão do owner, não habilitar a rota SAR: manter o comportamento de app ESP-IDF v5.4.2 (pseudoaleatório, sem alegação de entropia criptográfica). A qualificação da rota de true entropy fica fora do escopo atual. Atualização 06/12: para semear TLS, o owner autorizou o porte SAR; ver item TLS/HTTPS abaixo e UQ-024.
  - [ ] Separar quadros STA Ethernet (`if_type=1`) do RPC e alimentar o netif.
    - [x] Roteamento para fila STA independente e limitada a 4 quadros; overflow contabilizado e descarte do quadro novo. Host test e build bare-metal P4 passaram (03/12); sem teste físico.
    - [x] Corrigir identificador do protocolo: `ESP_STA_IF=1`; `if_type=0` é inválido no esp-hosted-mcu 1.4.0. Fonte e validação física pendente registrados em [OPEN_QUESTIONS.md](../hardware/OPEN_QUESTIONS.md).
    - [x] Adaptador recebe quadro da fila, monta `PBUF_POOL` e chama `netif->input`; teste host com mocks cobre cópia, frame inválido e propriedade do pbuf. **HOST-TESTED/RV32 compilado**, ainda não linkado ao produto.
    - [x] Integrar o core lwIP e consumidor STA ao produto; validar recebimento Ethernet no Tab5: netif `st` com TX `if_type=1` e RX pela fila STA, heap/pools lwIP no heap do kernel. Tab5 (04/12): rx 192/tx 8 quadros, 0 erros (2 execuções). [Evidência](../hardware/EVIDENCE.md#native-lwip-sta-netif-with-dhcp-on-tab5--2026-12-04).
- [ ] Busca de redes, conexão e status
- [x] DHCP e DNS
  - [x] DHCP no produto: inicia ao associar, libera ao desconectar; `wifi status` mostra IPv4/máscara/gateway e contadores. Tab5 (04/12): `192.168.1.34/24 gw 192.168.1.1 (DHCP bound)`. Renovação de lease, reconexão espontânea e app GUI ainda não validados.
  - [x] DNS: servidor aprendido via DHCP; shell `nslookup`/`host` e `ifconfig`. Tab5 (05/12): `example.com has address 172.66.147.243`, dns 192.168.1.1. Caminhos NXDOMAIN/timeout ainda não exercitados no hardware. [Evidência](../hardware/EVIDENCE.md#native-dns-and-shell-network-commands-on-tab5--2026-12-05).
  - [x] ICMPv4 Echo: `ping <host> [1-10]` pelo lwIP RAW API. Tab5 (05/12): gateway `192.168.1.1`, 1/1 resposta, 0% perda, RTT 109.550 ms. Timeout/perda e nomes DNS diretamente no `ping` ainda não validados no hardware. [Evidência](../hardware/EVIDENCE.md#native-ipv4-icmp-echo-ping-on-tab5--2026-12-05).
- [x] SNTP: cliente lwIP nativo, servidor configurável, `date` em UTC e relógio civil em RAM ancorado ao monotônico MaiaRTOS. Tab5 (05/12): `pool.ntp.org` sincronizou e `date` avançou. Não persiste após reboot, não grava o RX8130 nem implementa `CLOCK_REALTIME`; falhas DNS ainda sem teste físico. [Evidência](../hardware/EVIDENCE.md#native-sntp-and-utc-date-on-tab5--2026-12-05).
  - [x] Permitir a primeira retransmissão do lwIP em vez de encerrar em 8 s: janela de 40 s após DNS. Host passou perda da primeira resposta e perda total; no Tab5, a imagem de produto manteve SNTP público, GET verificado (200/69 bytes) e recusa de certificado do controle. [Evidência](../hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).
  - [x] Observar recuperação na segunda sincronização no Tab5 com perda controlada. Terceira execução: fixture no mesmo SSID recebeu quatro pedidos; intervalos de 30,594 s e 29,984 s; primeira sincronização expirou com `date` inválido, a segunda sincronizou e produziu UTC. HTTPS MaiaPlatform 200/69 bytes, controle `example.com` recusado, sem fatal e restauração/hash/`msh>` verificados. Duas tentativas anteriores sem pedidos permanecem históricas; causa não confirmada. HARDWARE-TESTED, LIMITED; log também registrou fallback de polling após perda de rota IRQ SDIO. [Evidência](../hardware/EVIDENCE.md#janela-de-retransmissão-sntp-no-tab5--2026-12-07).
- [x] API BSD sockets do lwIP habilitada no produto nativo (`LWIP_NETCONN=1`, `LWIP_SOCKET=1`); etapa histórica `tcp-probe` fez DNS, HTTP/1.0 HEAD e fechamento de socket. Tab5 (05/12): `example.com:80`, 256 bytes; app original restaurado/verificado. O smoke foi substituído pelo cliente abaixo; não implica compatibilidade POSIX. [Evidência](../hardware/EVIDENCE.md#native-lwip-bsd-sockets-on-tab5--2026-12-05).
- [x] Cliente HTTP GET mínimo sobre sockets lwIP: `http-get <host> [path] [port]`, HTTP/1.0 sem TLS, redirect ou chunked; limite de corpo do shell 2.048 B e de cabeçalhos 1.024 B. Host regressions passaram (4/4). No Tab5, imagem `fe07b3ec...` recebeu status 200 e 577 bytes; app restaurado/verificado. A execução composta teve timeout SNTP, documentado separadamente; HTTP GET passou. [Evidência](../hardware/EVIDENCE.md#native-bounded-http-get-over-lwip-sockets-on-tab5--2026-12-05).
- [x] Download HTTP binário em streaming para MaiaVFS: `http-download <host> <path> <arquivo> [port]`, limite 64 KiB, destino existente recusado e limpeza do arquivo novo após falha. Regressões focadas 5/5 e build P4 passaram; no Tab5, a imagem final baixou 577 bytes, `cat` confirmou o readback completo e `rm`/`cat` confirmou a remoção. A segunda tentativa no destino existente foi recusada e os readbacks antes/depois permaneceram idênticos. Restauração do app de fábrica verificada. HARDWARE-TESTED para o caminho feliz e colisão; limite declarado e limpeza após resposta truncada foram validados na unidade abaixo. Demais falhas permanecem HOST-TESTED. [Evidência](../hardware/EVIDENCE.md#native-streamed-http-download-to-maiavfs-on-tab5--2026-12-05).
  - [x] Regressão host do comando real com falhas VFS injetadas: write após conteúdo parcial, sync e close; mensagens explícitas, retries de close e unlink foram verificados. Não simula FatFs/SD real; falhas físicas NOT RUN (06/12). [Evidência](../hardware/EVIDENCE.md#host-injected-http-download-vfs-failures--2026-12-06).
- [x] Aceitação física do limite de 64 KiB e limpeza após resposta truncada. No novo MaiaRTOS, a fixture recebeu ambas as requisições: 65.537 bytes declarados foram recusados; 1.024 de 2.048 bytes declarados produziram erro de resposta incompleta. `cat` confirmou ambos os destinos ausentes. `probe_pass`, restauração do app de fábrica/hash e shell restaurado passaram. HARDWARE-TESTED, LIMITED; demais falhas não qualificadas. [Evidência](../hardware/EVIDENCE.md#final-image-http-size-limit-and-truncated-body-acceptance--2026-12-05).
- [x] Overflow HTTP em corpo delimitado por EOF: resposta HTTP/1.0 de 65.537 bytes, sem `Content-Length`/`Transfer-Encoding`. No Tab5, o recebimento excedente retornou o erro de limite de 64 KiB e o arquivo novo foi removido; fixture recebeu `/close`, `probe_pass` e restauração passaram. HARDWARE-TESTED, LIMITED; outras falhas de transporte/VFS ainda não qualificadas. [Evidência](../hardware/EVIDENCE.md#close-delimited-http-body-overflow-on-tab5--2026-12-05).
- [x] TLS/HTTPS mínimo (GET verificado da MaiaPlatform no Tab5; escopo abaixo)
  - [x] Fonte de entropia SAR ADC portada do `bootloader_random` ESP-IDF v5.4.2, com captura/restauração verificada de 10 registradores, esperas limitadas e falha permanente se a restauração falhar. Host test PASS; Tab5 v1.3: 2 cargas RAM, 4 coletas de 64 bytes, todas restauradas e distintas; app da flash voltou ao `msh>`. Qualidade estatística NÃO qualificada (UQ-024). [Evidência](../hardware/EVIDENCE.md#fonte-de-entropia-sar-adc-portada-do-bootloader-esp-idf--2026-12-06).
  - [x] Interface genérica `maia_entropy_get_bytes` (`include/maia/services/entropy.h`) com CTR_DRBG AES-256 do Mbed TLS 3.6.8 LTS fixado; semeada uma vez no boot com 256 bytes SAR (4 chunks) após o init da PSRAM e antes das tarefas/core 1; SAR desligado em seguida; sem reseed em runtime (falha fechada). Host 128/128 PASS (inclui self-tests NIST AES/CTR_DRBG, equivalência com DRBG de referência e casos negativos). Tab5, imagem de produto, 2 boots: `seeded from SAR chunks=4`, amostras diferentes, `msh>`, sem fatal, restauração verificada. Qualidade da semente segue NÃO qualificada (UQ-024). [Evidência](../hardware/EVIDENCE.md#drbg-de-entropia-mbed-tls-semeado-pelo-sar-no-produto--2026-12-06).
  - [x] Cliente Mbed TLS 3.6.8 TLS 1.2 sobre sockets lwIP, sem runtime ESP-IDF/FreeRTOS; teste local válido passou, firmware P4 compilou e a imagem passou a validação estrutural. [Evidência](../hardware/EVIDENCE.md#cliente-https-verificado-sobre-lwip--2026-12-06).
  - [x] Âncora ISRG Root X1, SNI/verificação de hostname e recusa sem relógio SNTP: cenários host de sucesso e clock inválido passaram. Fingerprints e origem registrados na evidência.
  - [x] Cadeia X.509 com emissor P-384 e assinatura SHA-384: fixture equivalente à da MaiaPlatform não passava com a configuração antiga e passou com a nova. Âncora ISRG Root X1 e verificação obrigatória mantidas. **HOST-TESTED**, imagem P4 estruturalmente validada. [Evidência](../hardware/EVIDENCE.md#suporte-a-p-384sha-384-na-cadeia-x509--2026-12-07).
  - [x] **HARDWARE-TESTED, LIMITED:** em 07/12, o Tab5 sincronizou via SNTP e recebeu HTTP 200/69 bytes de `https://www.maiaplatform.org/robots.txt` com verificação obrigatória. `https://example.com/` foi recusado com a única âncora embarcada. App original restaurado, hash e `msh>` verificados. O prazo do shell é 45 s após DNS; o primeiro ensaio com a imagem final não chegou ao TLS por timeout SNTP. [Evidência](../hardware/EVIDENCE.md#aceitação-do-get-https-verificado-no-tab5--2026-12-07).
  - [x] Testes host negativos: CA desconhecida, hostname divergente e relógio inválido; o servidor fixture confirmou zero requisições HTTP nesses casos.
  - [x] Instrumentação TLS opt-in e cinco amostras no Tab5: 28,053–33,807 ms, mediana 28,213 ms; cinco GETs verificados e controle de certificado recusado. Corrigido falso negativo do parser serial CRLF; imagem normal sem marcador, restauração/hash e `msh>` verificados. **HARDWARE-TESTED, LIMITED; não é medida de pior caso.** [Evidência](../hardware/EVIDENCE.md#variabilidade-do-handshake-tls-no-tab5--2026-12-07).
- [ ] Redirects, transfer-encoding chunked, persistência de conexão e integração ao MaiaBrowser
  - [x] Decodificar resposta HTTP/1.1 `Transfer-Encoding: chunked` com limite do corpo, extensions e trailers; regressões positivas/negativas e imagem P4 passaram. **HARDWARE-TESTED, LIMITED:** Tab5 decodificou dois chunks com extensão e trailer, status 200/corpo 23 B; ping ICMP auxiliar expirou, mas o GET e a restauração passaram. [Evidência](../hardware/EVIDENCE.md#http-chunked-response-decoding-on-tab5--2026-12-08).
  - [x] Seguir 301/302/303/307/308 apenas na mesma origem, com até cinco saltos, deadline único, sem novo DNS e com nova verificação TLS por salto. Regressões HTTP/TLS e imagem P4 passaram. **HARDWARE-TESTED, LIMITED:** Tab5 seguiu HTTP 302 → 200 com corpo final de 23 B, sem o intermediário; hash e `msh>` do app restaurado verificados. Redirect HTTPS em hardware: NOT RUN. [Evidência](../hardware/EVIDENCE.md#redirect-http-same-origin-no-tab5--2026-12-08).
  - [x] Reutilizar a mesma conexão HTTP/1.1 em GETs sequenciais pela sessão caller-owned (`http-seq`). Regressões de cliente, runner, fixture e HTTPS passaram; build P4 passou o gate estrutural. **HARDWARE-TESTED, LIMITED:** `/ka1` e `/ka2` retornaram 200 e o mesmo ID de conexão no Tab5; app original restaurado/verificado. HTTPS persistente, concorrência e integração ao MaiaBrowser não testados. [Evidência](../hardware/EVIDENCE.md#sessão-http11-persistente-no-tab5--2026-12-08).
  - [x] Amostrar erros RX antes/depois de cada GET keep-alive (UQ-026): no Tab5, 2 erros surgiram entre DHCP e o primeiro ping, antes de HTTP; os GETs e a desconexão não adicionaram erros (uma execução). [Evidência](../hardware/EVIDENCE.md#uq-026--amostragem-staged-obtida--2026-12-08).
  - [ ] Identificar o tipo de quadro dos erros RX pós-DHCP (UQ-026a).
  - [x] Corrigir travamento do shell em `ping`: `tcpip_thread` em LOW era starvada pelas tarefas NORMAL; `TCPIP_THREAD_PRIO 3` (HIGH). Tab5 pinga o gateway 3/3 sem ajuda do Mac. [Evidência](../hardware/EVIDENCE.md#uq-026b--prioridade-da-thread-tcpip-e-travamento-do-ping--2026-12-08).
  - [x] Revalidar HTTP keep-alive com a prioridade corrigida: ping do Mac após DHCP, ping do Tab5 ao fixture, dois GETs HTTP 200 na mesma conexão, 0 erros RX e app original restaurado. **HARDWARE-TESTED, LIMITED**; workaround de ARP necessário. [Evidência](../hardware/EVIDENCE.md#http-keep-alive-after-tcpip-priority-fix--2026-12-08).
  - [ ] Investigar por que o Tab5 só alcança o host quando o Mac inicia tráfego (UQ-026b): restante = ARP broadcast do Tab5 não chega ao Mac; unicast funciona após o Mac fazer ARP.
    - [x] Expor power save do C6 (`wifi ps none|min|max`) e testar com `none`: não resolveu; modem-sleep descartado. [Evidência](../hardware/EVIDENCE.md#uq-026b--power-save-do-c6-e-alcance-tab5mac--2026-12-08).
    - [x] Captura ampla no Mac: nenhum quadro do Tab5 (nem broadcast DHCP aceito pelo roteador) e nenhum ARP broadcast de terceiros chegou ao Mac.
    - [ ] Distinguir AP vs. Mac na entrega de broadcast (modo monitor ou outro cliente na mesma rede).
    - [x] Testar outro roteador da LAN sem ping prévio do Mac: `.2` 5/6, `.1` 3/3, Mac `.31` 0/3; app original restaurado. Investigação restante adiada pelo dono para servidor HTTP e câmera. [Evidência](../hardware/EVIDENCE.md#tab5-ping-to-second-router--2026-12-08).
- [x] Servidor HTTP — **escopo aprovado somente leitura; HARDWARE-TESTED, LIMITED**.
  - [x] Painel/status, listagem da raiz `/sd` (até 32 entradas/8 KiB) e download binário até 1 MiB, com start/status/stop nativos. Sem upload, exclusão, TLS, autenticação ou câmera.
  - [x] Host: 7/7 relacionados, cinco repetições do teste HTTP, ASan/UBSan, C++98 e imagem P4 passaram. Tab5: 22 casos na imagem final, incluindo dez rejeições 431 completas, arquivo preservado, stop/restart na mesma tarefa e restauração verificada. [Evidência](../hardware/EVIDENCE.md#servidor-http-nativo-somente-leitura--2026-12-08).
  - [ ] Qualificar estabilidade: antes da bateria bem-sucedida, três downloads do dashboard foram truncados em 1.072/2.671 bytes e geraram erro explícito. Causa não determinada; não bloqueia o próximo porte SCCB/sensor, mas impede declarar estabilidade do servidor.

## F8 — Câmera e vídeo

- [x] Transporte SCCB nativo: leitura com endereço de registrador de 16 bits e repeated START, mais escrita de byte; serviço de I2C serializado. HOST-TESTED.
- [x] API de identificação somente leitura SC2356/SC202CS (`0x36`, PID `0xEB52`), testes host e build estrutural P4 (entrega inicial de 08/12; o teste físico e o shell foram concluídos depois, veja abaixo). [Evidência](../hardware/EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08).
- [x] Pesquisa do componente Tab5 `espp` (MIT, commit `0f465387`): referência de software para CAM_RST ativo-baixo e temporização 10 ms/20 ms; não confirma montagem nem especificação elétrica e inicia CSI/ISP. Nenhum código portado. [Evidência](../hardware/EVIDENCE.md#native-read-only-sccb-and-sc2356-probe-2026-12-08).
- [x] Identificação física do SC2356 pelo comando nativo `camera probe`: P6/CAM_RST no estado do BSP oficial e PID `0xEB52` lido no Tab5, sem GPIO36/CSI. Primeira tentativa no boot falhou com BUSY do I2C; app original restaurado. [Evidência](../hardware/EVIDENCE.md#sc2356-physical-identification-via-native-camera-probe--2026-12-09).
- [x] Controle manual nativo do MCLK: `camera mclk on|off`, LEDC timer 1/channel 0 e preservação nominal de 5 kHz no backlight; testes host e imagem P4 passaram. **NOT RUN no hardware**; não usar no perfil verificado sem GPIO36 (`off` também dirige o pino). [Auditoria](../audits/native-camera-mclk.md).
- [x] Tabela nativa SC2356 RAW8 1280x720 (130 escritas), comparação exata com o snapshot Espressif e testes host 3/3. **HARDWARE-TESTED apenas por probe RAM warm/standby:** PID, readbacks RAW8/1280x720/stream-off e bits de configuração/latch PI4IO esperados passaram; tensão física de CAM_RST não foi medida. O comando shell manual continua NOT RUN. MCLK, CSI/ISP e captura continuam fora do escopo. [Evidência](../hardware/EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10) e [auditoria](../audits/native-camera-raw8-mode.md).
- [x] Portar controle stream-on/off do sensor (`0x0100`) com readback e sincronização de cache PSRAM pré-DMA (**HOST-TESTED**, sem integração CSI/ISP/GDMA ou captura física; build/testes `tab5_camera_test` e `psram_window_test` passaram). Source stream Espressif `sc202cs.c` rev. `035775e81d911ebb6aee57e55fcb969c97331e54`, Apache-2.0; sem runtime externo. [Status](STATUS.md#base-de-source-para-a-captura-one-shot--host-tested-incompleta) e [auditoria](../audits/native-camera-csi-isp-boundary.md#host-tested-source-groundwork--not-frame-capture).
- [x] Engenharia reversa no desktop preservado: 30 e 120 quadros recebidos no Tab5, com GPIO36 verificado sem saída e sem LEDC antes, durante e depois do segundo teste. **HARDWARE-TESTED apenas na referência**; não é captura nativa. [Evidência](../hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10).
- [ ] UQ-027 (restante) — modo nativo warm/standby passou no probe isolado; permanecem sem validação a montagem/rota física, forma de onda MCLK, margens elétricas e boot frio. [Questões abertas](../hardware/OPEN_QUESTIONS.md) e [evidência](../hardware/EVIDENCE.md#native-sc2356-warm-standby-qualification--2026-12-10).
- [ ] Captura RAW8 one-shot com extensão completa (UQ-031): três boots iniciais pararam antes de habilitar GDMA; o terceiro localizou `CTL1` (`+0x1C`, pedido `0x00108840`, readback `0x000F87C0`). Em tentativa protegida posterior (19/12), 27 retornos MJPEG foram registrados com `0x383FF` itens frente a `0x38400`; a tolerância de um item é somente diagnóstica, o 28º não retornou e o AVI de 30 quadros não foi finalizado. Isso não qualifica a extensão completa nem o stop ativo; UQ-016/UQ-029/UQ-031 seguem abertas. [Evidência inicial](../hardware/EVIDENCE.md#protected-raw8-capture-probe-stopped-at-gdma-configuration--2026-12-14), [tentativa protegida](../hardware/EVIDENCE.md#2026-12-19-protected-csiisp-run-natural-completion-only) e [auditoria](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).
- [ ] UQ-014/UQ-016 — definir ownership runtime de VO3 e dos recursos MIPI/ISP/GDMA/IRQ, sem interferir no DSI ativo; os probes atuais são boot-only. [Auditoria](../audits/native-camera-csi-isp-boundary.md).
  - [x] Gate do destino DMA rejeita `DONE` com erro/canal ativo; `DONE` limpo ou `CH_DISABLED` já presente só passa com canal/ABORT inativos antes do pedido. Após pedido de disable, exige `CH_DISABLED` e canal/ABORT inativos (**HOST-TESTED; build P4 PASS**). [Auditoria](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).
  - [x] Reordenar teardown para aguardar condição terminal do GDMA antes de desabilitar a bridge e parar/resetar ISP; timeout retorna antes desses passos (**HOST-TESTED**; hardware validou apenas a conclusão natural, sem pedido de parada ativa). Não fecha reset CSI-host, drain CSI ativo, UQ-016 ou UQ-031. [Status](STATUS.md#stop-gdma-antes-do-teardown-ispbridge--2026-12-19) e [evidência](../hardware/EVIDENCE.md#2026-12-19-bounded-camera-gdma-stop-gate-before-isp-teardown).
    - [x] Registrar a tentativa protegida do caminho CSI/ISP: 28 amostras com `dma_state_before_stop=0`, `dma_stop_requested=0`, status `0xA` e `dma_drained=1`; 27 retornos e 27 quadros MJPEG antes da janela de 35 s terminar no 28º. **HARDWARE-TESTED limitado**; parada ativa permanece NOT RUN, AVI incompleto pode estar no SD, logs de restauração indicam USB sem mídia e limpeza não confirmada; app original restaurado/verificado. [Evidência](../hardware/EVIDENCE.md#2026-12-19-protected-csiisp-run-natural-completion-only).
  - [x] Ownership por recurso: VO3/2500 mV compartilhado; DSI, CSI, ISP, clock/reset MIPI e DW-GDMA canal 0 exclusivos. O display reserva tudo no boot e, depois do setup DSI, mantém só VO3/DSI/GDMA0; a câmera pode reservar VO3/CLKRST/CSI/ISP e cancelar antes do primeiro efeito (**HOST-TESTED**; boot do produto no Tab5 com LCD/toque/gráficos sem fatal e firmware original restaurado, 10/12). [Evidência](../hardware/EVIDENCE.md#native-mipi-per-resource-ownership-and-display-settle--2026-12-10).
  - [x] Stream do LCD local ao canal 0 do DW-GDMA e aos campos DSI do CLKRST: campos CSI/ISP de clock/reset podem mudar e outros canais podem rodar sem derrubar o LCD; IRQ 24 compartilhada com demux por `INTSTATUS0` e attach por canal (**HOST-TESTED**; smoke do produto no Tab5 com LCD/toque/gráficos sem fatal em 60 s e firmware original restaurado, 10/12; um M2M de 256 bytes no CH2 foi concluído com o LCD ativo, mas não é coexistência com captura). [Evidência](../hardware/EVIDENCE.md#channel-local-lcd-stream-and-shared-dw-gdma-irq--2026-12-10) e [prova M2M/IRQ](../hardware/EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06).
  - [x] Reservar canal Maia 1 (DW-GDMA CH2) e exigir claim da câmera em tarefa core0 agendada com readback read-only dos campos reset/clock CSI/ISP e idle do canal antes de qualquer escrita (**HOST-TESTED; build P4 PASS**). O canal 1 é uma política nativa de alocação, não decorre do handshake CSI=1.
  - [x] Classificar o readback `0xFFFFFFFF` do sinal CH1 pelos defaults do registrador Espressif; aceitar apenas bits graváveis uniformemente default-on ou mascarados, recusando estado parcial. No Tab5 o preflight read-only retornou `claim=0 cancel=0 reason=0`, sem efeito, IRQ ou transferência; app original restaurado e hash verificado. [Evidência](../hardware/EVIDENCE.md#camera-dma-channel-reservation-and-parked-state-preflight--2026-12-11).
  - [x] Qualificar attach/detach runtime do canal Maia 1 na rota IRQ compartilhada enquanto LCD/touch estão prontos: linha CLIC `0x12`, callback não disparou, sinal CH2 foi mascarado apenas com enable/suspend/abort/status/FIFO parados e restaurado após detach. **HARDWARE-TESTED limitado, sem DMA/CSI/ISP**; host cobre dispatch de pendência simulada e recusa de detach com status pendente. App original/hash restaurado. [Evidência](../hardware/EVIDENCE.md#channel-1-dw-gdma-irq-attachdetach--2026-12-11).
  - [x] Gerar uma pendência real e observar callback no canal Maia 1: cópia SRAM M2M de 256 bytes no CH2, status `DMA_TFR_DONE=0x2`, linha CLIC `0x12`, callback uma vez, com LCD ativo; configuração original restaurada e app original verificado. **HARDWARE-TESTED limitado**; não ativa CSI/ISP/sensor e o owner fica em quarentena até reset. [Evidência](../hardware/EVIDENCE.md#bounded-physical-ch2-dma-completion-irq-runner-artifact-20261212-06).
  - [x] Verificar parada ativa do canal Maia 1 com M2M SRAM isolado: `CHEN0=2`, pedido de disable, `CH_DISABLED=0x40000000` em três polls, prefixo parcial de 1.072 bytes, guardas/estabilidade/restauração PASS. **HARDWARE-TESTED limitado**; não é CSI/ISP nem teardown da câmera. [Auditoria e captura](../audits/native-vdma-camera-channel-stop.md).
  - [ ] Validar a rota/handshake de câmera e a disponibilidade frente a produtores externos; a pendência física acima veio de M2M SRAM, não de CSI. Coexistência durante captura, streaming e teardown pós-efeito seguem pendentes. [Questão aberta](../hardware/OPEN_QUESTIONS.md).
  - [ ] Teardown/release pós-efeito da câmera (UQ-015/UQ-016).
- [x] Identificação física do sensor e integração do driver SCCB via `camera probe`; PID `0xEB52` confirmado no Tab5. [Evidência](../hardware/EVIDENCE.md#sc2356-physical-identification-via-native-camera-probe--2026-12-09).
- [x] Definir a fronteira mínima CSI/ISP para uma captura única RGB565 1280x720 (**DESIGN**; sem código ou ativação física). [Auditoria](../audits/native-camera-csi-isp-boundary.md).
- [x] Definir o contrato de propriedade, estados, timeout e falha parcial da captura única (**DESIGN**; sem API ou implementação). [Auditoria](../audits/native-camera-csi-isp-boundary.md#proposed-one-shot-runtime-contract).
- [x] Implementar e testar o modelo privado host-only de transições da captura (**HOST-TESTED; não integrado ao firmware, sem MMIO**). [Auditoria](../audits/native-camera-csi-isp-boundary.md#host-only-capture-session-model--2026-12-09).
- [x] Implementar e testar o modelo host-only de leases lógicos (**HOST-TESTED; claims persistentes DSI/VO3/GDMA separadas de buffer/IRQ por operação; stop comum não libera claims persistentes; teardown precisa ser explicitamente marcado como verificado**). Sem integração runtime, canal GDMA, fonte IRQ ou MMIO; UQ-014/UQ-016 permanecem abertas. [Auditoria](../audits/native-camera-csi-isp-boundary.md#host-only-shared-resource-lease-model--2026-12-09).
- [x] Rastrear o owner/lifetime DSI antes de integrar leases: VO3/MIPI e a configuração GDMA DSI persistem após o stop do refresh; só buffer/PSRAM e rota IRQ são liberados no cleanup atual. **Auditoria de código; sem implementação ou teste físico.** UQ-014/UQ-016 continuam abertas. [Auditoria](../audits/native-camera-csi-isp-boundary.md#native-dsi-runtime-owner-and-serialization-trace-2026-12-09).
- [x] Implementar o coordenador SoC de ownership MIPI e reservar o display antes do setup nativo DSI. **HOST-TESTED; build P4 estrutural PASS.** O lock serializa somente o estado; reserva persistente sem release. Sem claim de câmera, CSI/ISP/DMA, canal/IRQ físico, teardown ou teste físico. UQ-014/UQ-015/UQ-016 continuam abertas. [Contrato e limites](../audits/native-camera-csi-isp-boundary.md#runtime-soc-owner-coordinator--2026-12-10).
- [x] Qualificar uma escrita M2M de quadro completo para destino PSRAM: 450 blocos/1.843.200 bytes, conteúdo, guardas, handoff de cache e restauração verificados no perfil warm nominal de 200 MHz (**HARDWARE-TESTED; não é captura de câmera**). UQ-007 permanece aberta para CSI/ISP, ownership runtime e coexistência com display. [Auditoria](../audits/native-psram-dma-write.md) e [evidência](../hardware/EVIDENCE.md#native-full-frame-psram-dma-destination-write--2026-12-10).
- [ ] MIPI CSI e ISP
  - [x] Auditar fontes fixadas: handshake CSI=1 é ID de periférico, não índice do canal; TRM v0.4 e HAL divergem sobre unidade HADR, e o caminho RAW8→RGB565 calcula tamanho GDMA com BPP diferente da capacidade da saída (**DESIGN; sem efeito ou teste físico**). [Auditoria](../audits/native-camera-csi-isp-boundary.md#pinned-csiisp-geometry-and-handshake-reconciliation--2026-12-12) e [evidência](../hardware/EVIDENCE.md#pinned-csiisp-source-geometry-review--2026-12-12).
  - [x] Derivar candidato de geometria a partir do TRM v0.4 para 1280x720 RGB565 compacto, sem padding entre linhas: HADR=320, 230.400 itens de 64 bits (`BLOCK_TS=230.399`) e 1.843.200 bytes (**DESIGN; não validado no hardware**). O driver fixado calcula metade do tamanho pela entrada RAW8; não tratar como prova de defeito. [Auditoria](../audits/native-camera-csi-isp-boundary.md#trm-derived-csi-bridge-and-frame-size-candidate) e [evidência](../hardware/EVIDENCE.md#pinned-csiisp-source-geometry-review--2026-12-12).
  - [x] Auditar start/stop contra TRM v0.4 e fontes fixadas (**DESIGN; sem efeito ou teste físico**): o TRM exige esperar `CH_DISABLED` antes de reset ISP/host; a referência não espera, usa ordem diferente e falha cleanup no primeiro erro. Registrada também a contradição do TRM `RST_EN_CSI_BRG`, a divergência linked-list/contiguous e a ordem `ISP_EN`/`MIPI_DATA_EN`. [Auditoria](../audits/native-camera-csi-isp-boundary.md#pinned-csiisp-lifecycle-audit-2026-12-12) e [evidência](../hardware/EVIDENCE.md#pinned-csiisp-lifecycle-source-comparison--2026-12-12).
  - [x] Reconciliar a fonte atual TRM v1.0 (**DESIGN; sem efeito físico**): polaridade `RST_EN_CSI_BRG` = 1 reset/0 release; usar o procedimento CSI específico linked-list, candidato one-entry `LAST=1` em memória interna; distinguir conclusão de bloco/DMA de `CH_DISABLED`; geometria anterior confirmada. O uso físico não foi testado. [Auditoria](../audits/native-camera-csi-isp-boundary.md#current-official-trm-v10-follow-up-2026-12-12) e [evidência](../hardware/EVIDENCE.md#current-esp32-p4-trm-v10-camera-procedure-reconciliation--2026-12-12).
  - [x] Reconciliar o stop/drain no TRM v1.0 (**DESIGN; sem implementação ou teste físico**): solicitar disable do canal e aguardar `CH_DISABLED_INTSTAT`; não usar `DMA_TFR_DONE`, `CH_SUSP` ou suposto `FIFO_EMPTY` como confirmação. Timeout/cleanup parcial exige quarentena do canal e buffer. UQ-016 segue aberta para implementação e validação; UQ-029 segue aberta para a posição/liberação do reset da ponte. [Auditoria](../audits/native-camera-csi-isp-boundary.md#trm-v10-reset-and-vdma-stopdrain-source-reconciliation--2026-12-14) e [evidência](../hardware/EVIDENCE.md#trm-v10-csi-reset-and-vdma-stopdrain-reconciliation--2026-12-14).
  - [x] Estender o modelo privado host-only para separar conclusão DMA, pedido de disable e confirmação `CH_DISABLED`; sem confirmação, mantém leases em quarentena. Build e CTest focado **PASS**; sem MMIO, sincronização de eventos, reset, captura ou validação física. [Auditoria](../audits/native-camera-csi-isp-boundary.md#host-only-dma-completion-and-stop-acknowledgement--2026-12-12).
  - [x] Portar acesso estacionado CSI da referência: host → ponte → clock de configuração do D-PHY. **HARDWARE-TESTED:** dois boots com versão `0x3135302A` e LCD 133→460 quadros, sem erro/timeout; app original restaurado e verificado. Corrigida a guarda PSRAM que derrubava o LCD ao liberar os resets CSI. Sem recepção, ISP ativo, DMA de câmera ou sensor em stream. [Evidência](../hardware/EVIDENCE.md#native-parked-csi-access-with-lcd-refresh--2026-12-12).
  - [x] Programar e ler o test port D-PHY seguindo ESP-IDF v5.4.2: código `0x44`, valor escrito `0x0E`, readback `dphy_test_dout=0x0E`; host 6/6, imagem P4 estrutural e dois boots Tab5 passaram com LCD 133→460 e restauração verificada. **PHY shutdown/reset assertados; CSI RX desabilitada.** [Evidência](../hardware/EVIDENCE.md#native-parked-d-phy-test-port-writereadback--2026-12-12).
  - [x] UQ-028 — correlação com a captura da referência no mesmo Tab5 valida a seleção `0x07` para o perfil de 576 Mbps/uma lane (**não** valida a taxa elétrica nem a prontidão nativa). A divergência textual com o TRM continua documentada; UQ-016 ainda rege o fluxo integrado de reset/stop. [Evidência e limites](../hardware/EVIDENCE.md#csi-d-phy-frequency-selection-correlated-with-reference-capture-2026-12-12) e [auditoria](../audits/native-camera-csi-isp-boundary.md#csi-d-phy-frequency-selection-correlation-2026-12-12).
  - [x] D-PHY alcançou STOPSTATE em um probe protegido seguindo a sequência de claim da ponte do ESP-IDF v5.4.2: host `0x3135302A`, STOPSTATE `0x00010001`, sensor em standby, ISP resetado, sem frame/DMA; restauração do app verificada. HARDWARE-TESTED apenas para prontidão do link. A divergência TRM/driver continua em UQ-029; foto/vídeo ainda não demonstrados. [Evidência](../hardware/EVIDENCE.md#native-d-phy-stopstate-from-source-sequence--2026-12-14).
  - [x] Isolar o clock de módulo da ponte: com esse clock ligado e bridge/ISP em reset, sem emitir escrita de habilitação do clock interno, a leitura do host travou em `stage=0x28`. O estado pré-existente do clock interno não foi lido. **HARDWARE-TESTED, resultado negativo**; `probe_pass=false`, sem fatal, app original restaurado/verificado. [Evidência](../hardware/EVIDENCE.md#csi-bridge-module-clock-only-host-access-probe--2026-12-13).
  - [x] Acessar o host CSI após pulso/liberação do reset com `CSI_ENABLECLK=0`: `HOST_CTRL=0x2` confirmou lane clock desligado e config clock ligado; host `0x3135302A`, LCD 32→61 sem erro, app original restaurado/verificado. **HARDWARE-TESTED apenas para acesso de registrador**; sem STOPSTATE, RX CSI, ISP ou DMA. UQ-029/UQ-016 permanecem abertas. [Evidência](../hardware/EVIDENCE.md#csi-host-access-with-clock-lane-disabled--2026-12-14).
  - [x] Acessar o host CSI após o pulso/liberação com `CSI_ENABLECLK=1` e `CSI_CFG_CLK_EN=0`: `HOST_CTRL=0x1`, versão `0x3135302A`, LCD 32→61 sem erros e app original restaurado. **HARDWARE-TESTED apenas para acesso a registrador**; este probe não combina os dois gates nem inicia STOPSTATE/RX/ISP/DMA. [Evidência](../hardware/EVIDENCE.md#csi-host-access-with-configuration-clock-gate-disabled--2026-12-14).
  - [x] Acessar o host CSI com os dois gates de `HOST_CTRL` desligados: após confirmar `HOST_CTRL=0x1`, limpar `CSI_ENABLECLK` resultou em `HOST_CTRL=0x0` e nova leitura da versão `0x3135302A`. **HARDWARE-TESTED apenas para acesso a registrador**; sem STOPSTATE, RX CSI, ISP ou DMA; app original restaurado/verificado. [Evidência](../hardware/EVIDENCE.md#csi-host-access-with-both-host_ctrl-clock-gates-disabled--2026-12-14).
  - [x] Com ambos os gates `HOST_CTRL` desligados, desligar o clock de configuração do D-PHY (`phy_clock=0x2A3`) e repetir a leitura do host: versão `0x3135302A`, app original restaurado. **HARDWARE-TESTED apenas para acesso ao registro de versão**; sem prontidão D-PHY, STOPSTATE, RX CSI, ISP ou DMA. [Evidência](../hardware/EVIDENCE.md#csi-host-access-with-bridge-and-d-phy-config-clocks-disabled--2026-12-14).
  - [x] Implementar e executar o runner reset-only da CSI Bridge (**HOST-TESTED / HARDWARE ATTEMPTED, ABORTED AT PREFLIGHT**): getter SC2356 somente-leitura para PID/`0x0100`; guarda ISP zerado no preflight estacionado; operação revalida owner/GDMA/clock/reset sob lock e faz apenas o pulso mascarado `RST_EN_CSI_BRG` `1`→`0` com restauração/readback `1`. Host `tab5_camera_test` + `esp32p4_mipi_owner_*`: **27/27 PASS**; imagem P4 flash-XIP: **build PASS**. No Tab5, `preflight=0x4` (`PARKED_FIELDS`), `write_attempted=0`; o getter e o pulso não foram alcançados. LCD avançou 0x85→0x8D sem erros; app original restaurado com hash verificado. [Auditoria](../audits/native-camera-csi-isp-boundary.md#reset-only-experiment-design-design-not-run-2026-12-14) e [evidência](../hardware/EVIDENCE.md#parked-csi-bridge-reset-field-probe-design-2026-12-14).
  - [x] Identificar por snapshot somente-leitura o campo que causou `PARKED_FIELDS=0x4`: `ISP=0x02800000` (máscara `0x03800000`); `SYS=0`, `PHY=0`, `RESET=0x38000000`, `NORST=0`. O probe abortou antes do getter/reset (`write_attempted=0`), LCD avançou sem erros e o app original foi restaurado/verificado. [Evidência](../hardware/EVIDENCE.md#parked-csi-bridge-reset-field-read-only-diagnosis-2026-12-15) e [captura do Tab5](../../../maia-rtos-recovery/native-camera-reset-field-20261215-1125/probe-boot-1.log).
  - [x] Decodificar `ISP=0x02800000` e rastrear o boot nativo. O TRM oficial do chip rev. v1.3 confirma o mapeamento do TRM v1.0; o ESP-IDF v5.4.2 fixado usa o mapeamento oposto. Nenhum writer foi encontrado no caminho nativo inspecionado. [Evidência](../hardware/EVIDENCE.md#isp-clock-mask-decode-and-native-startup-trace-2026-12-15).
  - [x] Capturar somente por leitura `HP_SYS_CLKRST+0xA8` na entrada do app e antes/depois de `maia_display_init()`: `0x02F82000` em todas as etapas, campos ISP `0x02800000`. O valor já estava presente na entrada do app; a origem pré-app segue desconhecida. O runner confirmou `probe_pass=true` e `restore_verified=true`. [Captura e limites](../hardware/EVIDENCE.md#isp-clock-mask-decode-and-native-startup-trace-2026-12-15).
  - [x] Auditar o segundo estágio instalado em `0x2000`: readback de 23.136 bytes, hash idêntico aos binários preservados; manifesto aponta para o ELF e o mapa irmão está no build. Disassembly simbolizada atribui `+0xA0/+0xA4` ao ADC e `+0x14/+0x30` ao MSPI; não há operação ISP direta `CTRL25`/`+0xA8` no ELF executável. O reset zero do TRM v1.0 não identifica o writer nem confirma POR da revisão v1.3; o SDK permanece `dirty`. [Readback](../hardware/EVIDENCE.md#read-only-installed-second-stage-bootloader-audit-for-uq-030-2026-12-15) e [ELF/mapa](../hardware/EVIDENCE.md#installed-second-stage-bootloader-elfmap-follow-up-for-uq-030--2026-12-15).
  - [x] Preservar e verificar toda a região do segundo estágio (`0x2000` a `0x7fff`); testar USB-JTAG sem gravação. Conexão e boot posterior confirmados; timeout no breakpoint, sem amostra de `CTRL25`. [Evidência](../hardware/EVIDENCE.md#usb-jtag-boot-boundary-attempt-for-uq-030--2026-12-15).
  - [x] Executar sonda isolada com log direto nos hooks antes/depois de `bootloader_init()`: `CTRL25=0x02f82000` em ambos no reset USB. Build `0x5b30`, disassembly sem escrita ao MMIO, backup/restauração de `0x6000` bytes idênticos e app original iniciado. A amostra inicial `before=0` foi inválida por BSS limpo pelo init e descartada. [Evidência](../hardware/EVIDENCE.md#isolated-direct-log-bootloader-hook-capture-for-uq-030--2026-12-16).
  - [ ] UQ-030: mapear a fonte física e a origem do estado pré-app (em aberto, não bloqueia a captura; a amostra não é POR). [UQ-030](../hardware/OPEN_QUESTIONS.md).
  - [x] Executar o diagnóstico RAW8 com configuração DW-GDMA aceita e parada confirmada no Tab5. **HARDWARE-TESTED para start/stop do canal; sem quadro** (`CH_DISABLED` sem `DMA_TFR_DONE`). [Evidência](../hardware/EVIDENCE.md#raw8-csi-dma-start-and-stop-without-frame--2026-12-16).
  - [x] Portar e exercitar no Tab5 a sequência ISP ativa da referência (RAW8 → RGB565, ESP-IDF v5.4.2 `f5c3654a` + `esp_video` da referência `bf044d3`): sensor, CSI, ISP e um bloco GDMA foram ativados; o canal concluiu e o app original foi restaurado. **Isso não valida um quadro completo.** Os marcadores PASS antigos foram reclassificados porque reportavam a capacidade do framebuffer, sem conferir a contagem real. [Evidência](../hardware/EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16).
  - [x] Revisar semânticas no TRM oficial ESP32-P4 v1.3: `STATUS0` informa itens realmente transferidos; o TRM e o comentário de `DMA_CFG_UPD_BY_BLK` no ESP-IDF v5.4.2 fixado descrevem polaridades opostas. **Auditoria de fontes; não resolve comportamento do silício nem valida quadro.** [Evidência](../hardware/EVIDENCE.md#native-isp-rgb565-single-frame-capture--2026-12-16) e [auditoria](../audits/native-camera-csi-isp-boundary.md#esp32-p4-v13-csi-bridge-semantics-vs-pinned-sdk-comments--2026-12-16).
  - [x] Conferir a cauda do destino no Tab5: com logs UART adiados, os 16 bytes marcados mudaram em dois boots, mesmo com `STATUS0=230399`. A guarda da ponte passou nesses boots e recusou a inspeção nos três com logs durante a captura. **HARDWARE-TESTED limitado, sem quadro aceito.** [Evidência](../hardware/EVIDENCE.md#rgb565-destination-tail-and-uart-timing--2026-12-16).
  - [x] Registrar e validar telemetria das 720 linhas em dois boots: índices contíguos, CRC distinto por linha e faixa de bytes não constante. **HARDWARE-TESTED limitado:** sem sentinelas internas, isso não prova cobertura do DMA nem conteúdo de câmera; quadro rejeitado e app original restaurado. [Evidência](../hardware/EVIDENCE.md#interior-rgb565-row-telemetry--2026-12-16).
  - [x] Testar sentinela magenta no buffer inteiro: nenhum pixel permaneceu igual ao marcador. Isso apoia a hipótese de overwrite, mas não prova cada pixel, pois um pixel da câmera pode coincidir com a sentinela. **HARDWARE-TESTED limitado**. [Evidência](../hardware/EVIDENCE.md#visual-diagnostic-frame-with-full-buffer-sentinel--2026-12-16).
  - [x] Mostrar um quadro diagnóstico girado na tela, sem aceite. Na observação do dono, ficou em pé, sem espelhamento e com cores próximas às da referência. **HARDWARE-TESTED visual limitado**: inspeção qualitativa e breve.
  - [x] Varredura de 64 bytes finais com dois padrões determinísticos e snapshots em cinco pontos do teardown: todos os offsets diferiram do padrão em ao menos um boot; os oito bytes finais diferiram em ambos; `STATUS0` ficou em `0x383FF`. **HARDWARE-TESTED limitado; sem aceitar quadro ou provar reuso seguro**. [Evidência](../hardware/EVIDENCE.md#64-byte-destination-tail-sweep-and-teardown-snapshots--2026-12-17).
  - [x] Maia Camera Validation Suite (`tests/hardware/camera/`): estímulos HTML locais, comparação A×A/B×B/A×B e analisador da cauda. **HOST-TESTED; sem execução em hardware**. [README](../../tests/hardware/camera/README.md).
  - [x] Gravação de quadros RGB565 brutos no SD pelo MaiaRTOS (`MAIA_DIAGNOSTIC_CAMERA_SD_FRAME`, `/sd/MCVS/frame_NNN.rgb565`, com releitura byte a byte) — **HARDWARE-TESTED** em 2026-12-17: `frame_000` (vermelho) e `frame_001` (azul) gravados e relidos, 1.843.200 bytes cada; logs em `maia-rtos-recovery/camera-sd-{red-20261217-1556,blue-20261217-1558}`
  - [x] Verificação no próprio aparelho: `.crc` por quadro conferido a cada boot e 68 pixels finais no serial. Os 4 pixels finais acompanharam a cena em vermelho→azul→vermelho, com `frame_002..004` intactos entre boots. **HARDWARE-TESTED limitado** (cena escura, 3 capturas). O `frame_001` antigo foi sobrescrito fora do MaiaRTOS. [Evidência](../hardware/EVIDENCE.md#on-device-sd-frame-verification-and-scene-tracking-tail--2026-12-17).
  - [ ] Exportar quadros RGB565 brutos completos para o Mac, tanto do MaiaRTOS quanto do firmware de referência, e rodar a suíte com o monitor (vermelho → azul → vermelho).
  - [ ] Explicar o item final que falta (`STATUS0=0x383FF`). Há evidência forte de N-1: no mesmo chip, cópias SRAM com todos os bytes conferidos retornaram `STATUS0=N-1`, mas isso ainda não foi qualificado no canal da câmera. Drenar a bridge com segurança antes de aceitar quadros e habilitar o preview contínuo.
  - [ ] Validar a extensão no interior do buffer, stride e formato RGB565 contra a referência funcional, e qualificar a drenagem da CSI Bridge com a captura completa. [UQ-031](../hardware/OPEN_QUESTIONS.md#uq-031).
  - [ ] Quadros consecutivos e preview orientado/rotacionado no LCD em produção, somente depois de UQ-031 aceitar um quadro completo.
  - [ ] Resolver/documentar a divergência de ordem TRM v1.0 §43.7.1.1 vs. claim da ponte na referência ESP-IDF v5.4.2 e fechar UQ-016 para teardown; a captura diagnóstica existente não fecha esses contratos. [UQ-029](../hardware/OPEN_QUESTIONS.md) e [UQ-016](../hardware/OPEN_QUESTIONS.md).
  - [ ] Resolver a posição/liberação do pulso de reset no fluxo combinado (§39.7.1/§39.7.5 versus §43.7.1.1). A errata v1.6 não resolve o texto, mas o porte segue a implementação de referência já usada para o acesso estacionado. [Auditoria](../audits/native-camera-csi-isp-boundary.md#official-errata-cross-check-for-the-csiisp-reset-sequence--2026-12-12) e [UQ-016](../hardware/OPEN_QUESTIONS.md).
  - [ ] Fechar UQ-031: provar a extensão de saída, stride, guardas/cache e drenagem da ponte; depois qualificar teardown/release sob UQ-016. O bloco DMA ativo foi exercitado, mas o quadro não foi aceito e a ponte reteve profundidade 961. [Questões abertas](../hardware/OPEN_QUESTIONS.md).
- [ ] PPA
- [x] JPEG nativo no Tab5: codificar uma captura diagnóstica RGB565, salvar no SD e copiar automaticamente apenas o novo JPEG para `/usb/Temp`. Conferir tamanho e CRC no destino, e abrir a foto no Mac em 1280×720. Preservar o SD se o USB falhar e não sinalizar exportação bem-sucedida. Feito: `photo_000.jpg`, 97.487 bytes, CRC `aaf244d7` idêntico no SD, no USB e no Mac. [Evidência](../hardware/EVIDENCE.md#native-jpeg-photo-from-sd-to-usb--2026-12-17).
- [x] Corrigir a cor da foto (dominante verde): AWB gray-world nativo aplicado na codificação; o dono confirmou cor natural, igual à referência FreeRTOS. [Evidência](../hardware/EVIDENCE.md#native-gray-world-white-balance-for-jpeg--2026-12-17). Para MJPEG, avaliar levar os ganhos ao CCM do ISP.
- [x] Corrigir `cp *.jpeg <diretório>` no shell nativo: duas origens do SD copiadas e relidas no pendrive no Tab5. [Evidência](../hardware/EVIDENCE.md#native-shell-wildcard-copy-from-sd-to-usb--2026-12-17).
- [x] Captura e visualização do clipe MJPEG: o dono assistiu e confirmou “O vídeo ficou bom.” A revisão é visual e não fecha a UQ-031.
- [x] Acelerar o JPEG para MJPEG: DCT por borboletas e quantização por recíproco, com saída bit a bit idêntica; ~0,36 s de codificação por quadro 1280×720. O orçamento de busy de escrita do SDMMC voltou à especificação (500 ms) depois da regressão exposta pelos 360 MHz (17/12). [Evidência](../hardware/EVIDENCE.md#fast-jpeg-dct-and-sdmmc-write-busy-budget--2026-12-17)
- [x] Gravar um clipe MJPEG diagnóstico no Tab5: 30 capturas no mesmo boot (reuso de canal/bridge/ISP/stream verificado), AVI 640×360 com ~0,91 fps, copiado para USB e validado no Mac com ffprobe/ffmpeg; o dono assistiu e confirmou que o vídeo ficou bom (18/12). A aceitação é diagnóstica e tolera 1 item DMA final (UQ-031). Isso não libera o preview de produção. [Evidência](../hardware/EVIDENCE.md#diagnostic-mjpeg-clip-with-30-same-boot-captures--2026-12-18)
- [x] Ampliar e validar no Tab5 a janela CPU da PSRAM para 8 MiB, incluindo teste integral de escrita/leitura, 128 entradas MMU e restauração. **HARDWARE-TESTED limitado**; cache/DMA concorrente, inicialização a frio, 32 MiB completos e buffers de câmera continuam pendentes. [Evidência](../hardware/EVIDENCE.md#native-mapped-psram-window-extended-to-8-mib--2026-12-18) e [auditoria](../audits/native-psram-window.md#8-mib-extension--2026-12-18).
- [x] Modelo host-only de ownership por intervalos de buffers PSRAM: rejeita overlap, overflow e reutilização de token obsoleto; quarantine retém a faixa (**HOST-TESTED**, endereços sintéticos; sem allocator ou integração runtime). [Auditoria](../audits/native-psram-buffer-ownership.md).
- [ ] Implementar stream CSI contínuo no MaiaRTOS: fila/rearmamento nativos, buffers com ownership/cache explícitos e backpressure/drop seguro; validar 30 transferências em um único stream no Tab5. UQ-031 permanece separada. [UQ-032](../hardware/OPEN_QUESTIONS.md#uq-032)
  - [x] Modelo host-only da política de handoff: buffers livres/prontos/em consumo, backup/drop sob pressão, tokens contra release obsoleto e decisão de stop no próximo boundary seguro. **HOST-TESTED**, frames sintéticos de 64 bytes; sem integração DMA/IRQ/task, cache real ou teste físico. [Auditoria](../audits/native-camera-stream-handoff.md).
  - [x] Compor o modelo com leases de intervalos: overlap com display rejeitado sem claims parciais; `STOP`/consumidores ativos não liberam memória; release exige quiescência reportada e preserva tokens antigos como stale. **HOST-TESTED**, endereços sintéticos; não integrado aos donos runtime nem aceito em hardware. [Auditoria](../audits/native-camera-stream-handoff.md).
  - [x] Rastrear o owner/buffer/teardown da captura nativa atual. **Auditoria de código:** probe one-shot toma o backbuffer do LCD; teardown não demonstra o ACK `CH_DISABLED` exigido e o owner MIPI fica em quarantine. [Rastreio](../audits/native-camera-csi-isp-boundary.md#existing-native-diagnostic-capture-owner-and-teardown-trace--2026-12-19).
  - [x] Implementar abort do lease LCD na falha de preparação cache/DMA: no caminho saudável devolve ownership sem apresentar o buffer e exige preservação completa antes de reutilizar; se PSRAM estiver faulted, retém recursos em fail-closed. **HOST-TESTED**, CTests focados 3/3 PASS. O link RAW8 continua 112 bytes acima de `SRAM_LOW`, igual ao baseline `b8555e0`; hardware **NOT RUN**. Isso não resolve UQ-016/UQ-031.
- [ ] Depois de validar o stream contínuo, adicionar preview no LCD durante a gravação.

## Pendências conhecidas (para o final)

Itens que não impedem o porte. Ficam registrados para serem tratados antes
ou durante a F10, depois que os drivers estiverem integrados.

**Câmera (F8)**
- [ ] Depois da primeira POC com desktop completo, retomar a investigação restante da [UQ-031](../hardware/OPEN_QUESTIONS.md#uq-031): semântica de `STATUS0`, extensão/stride contra a referência e aceitação geral de quadros. Isso não bloqueia o JPEG diagnóstico nem substitui a validação de reuso exigida para MJPEG.

**Display (F0)**
- [ ] Medir os intervalos de refresh no device; a piscada foi resolvida com double buffering, mas a causa original não foi medida.

**Runtime/Desktop (F1/F4)**
- [ ] Abrir o desktop depois do Files na mesma sessão falhava com `Native graphics transaction failed` (também no build sem SRAM alta); reconfirmar após as mudanças de 26/11, que já passaram Files → desktop num teste de reset morno.
- [ ] Confirmar que a demora de ~15 s entre o toque no ícone e a abertura do Files sumiu com a leitura integral do `.mobj` (Files 16,8 s → 9 ms, 26/11).

**SD (F2)**
- [ ] Falhas reais de transporte no Tab5: as simulações host e de diskio não substituem o teste físico.
- [ ] Remoção física do cartão: slot de difícil acesso com o teclado instalado. DET é NC: o driver não distingue remoção de outras falhas nem sinaliza `NO_MEDIA`.
- [ ] Perda de energia durante operações SD: exige autorização específica e plano de segurança para a mídia.

**Periféricos (F3)**
- [ ] RTC: definir fonte/valor de data e hora e autorizar a inicialização; não ajustar automaticamente.
- [ ] INA226: repetir sob carga conhecida para qualificar magnitude/direção de corrente e potência (dono sem carga de referência no momento).
- [ ] Bateria: confirmar polaridade/semântica do sinal de carga e definir método de estado de carga antes de exibir percentual.

**Pendrive USB (F6)**
- [ ] Explicar por que a mesma SanDisk às vezes enumera como `13fe:6000` e responde `02/3A/00` (mídia ausente) até ser removida e recolocada; o firmware de referência com FreeRTOS tem o mesmo comportamento.
  - Pista (30/11): nesse estado o INQUIRY retorna produto `2308 PRAM` rev. `1.00` e vendor em branco. Indica o controlador Phison PS2308 no modo mínimo da ROM, sem o firmware carregado da NAND. Hipótese a testar: rampa/corrente do VBUS na energização.
- [ ] Diagnosticar por que o `READ(10)` bulk-IN para após um ciclo de USB5V por software, embora INQUIRY, TEST UNIT READY e capacidade passem; não há prova de que o ciclo recupere o estado `13fe:6000`.
- [ ] Testar remoção e reinserção física a quente com o serviço de produto (exige o dono).
- [ ] Observar o estado `NO_MEDIA` (`13fe:6000`) no firmware nativo; não ocorreu nos ensaios de 01/12.
- [ ] Trocar o polling de 250 ms do HCD por IRQ do DWC2.

**Áudio (F5)**
- [ ] Chime de boot falha de forma intermitente com `stage=5, I2S error=4` (timeout de 100 ms ao obter buffer): 1 em 3 boots com e sem o serviço USB (controle sem a tarefa `usb_storage`, 01/12). Não é causado pelo USB; investigar a partida do DMA/I2S no boot.

## F10 — Entrega final do P4

- [ ] Auditoria ampla do ELF/link completo: nenhum código FreeRTOS ou runtime ESP-IDF (a varredura de símbolos e caminhos de arquivos passou; revisão ampla restante)
- [ ] Testes longos de estabilidade
- [ ] Documentação atualizada
- [ ] Build ESP-IDF aposentado
- [ ] Equivalência funcional com o firmware antigo confirmada 👀

## Projeto posterior — ESP32-C6

- [ ] Kernel portado para o C6 (RV32IMAC, sem FPU)
- [ ] Compilador MaiaScript com alvo sem FPU, acesso a registradores e interrupções
- [ ] SDIO slave nativo
- [ ] `esp_hosted` (lado slave) — parte em MaiaScript
- [ ] Tabela de adaptação do Wi-Fi (`wifi_osi_funcs_t`) em C
- [ ] Atualização por OTA mantida, com rollback para o firmware da Espressif
- [ ] Wi-Fi completo com o P4 sem alterações
