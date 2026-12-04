# lwIP source

This directory contains the `src/` tree from Espressif's lwIP fork at commit
`fa4dffdfac52587a26c1f29258376df750cf8474`, used by ESP-IDF v5.4.2. The
included core identifies itself as lwIP `2.2.0d`. The source is licensed under
BSD-3-Clause; see [`COPYING`](COPYING).

MaiaRTOS will build this source with its own `lwipopts.h`, compiler
configuration, and MaiaRTOS `sys_arch`. ESP-IDF ports, FreeRTOS adapters,
generated configuration, and ESP-IDF glue are intentionally not included.
