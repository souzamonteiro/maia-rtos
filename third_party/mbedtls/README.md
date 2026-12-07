# Mbed TLS source

This directory contains the unmodified `include/` and `library/` trees (sources
and private headers only; upstream build files omitted) and the `LICENSE` file
from the upstream Mbed TLS 3.6.8 LTS release:

- Release: <https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8>
  (published 2026-11-16), tag `v3.6.8` at commit
  `eea50bd0fe804a43caff1ff97318331a5dad28c0`.
- Archive: `mbedtls-3.6.8.tar.bz2`, SHA-256
  `bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b`
  (matches the checksum published with the release).
- License: Apache-2.0 OR GPL-2.0-or-later; MaiaRTOS uses it under Apache-2.0.
  Per-file SPDX headers are retained; see [`LICENSE`](LICENSE).

This is the upstream Mbed-TLS project, not Espressif's ESP-IDF fork. No
ESP-IDF, FreeRTOS, platform entropy, threading or file-system adapters are
used. MaiaRTOS selects features with its own configuration header,
`crypto/mbedtls_port/include/maia_mbedtls_config.h`, and compiles only the
modules it lists in `CMakeLists.txt`. Do not edit these files; update by
replacing the tree from a newer verified release and recording it here.
