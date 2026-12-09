# Third-party notices

## Espressif SC202CS/SC2356 mode data

The native MaiaRTOS camera driver adapts the 1280x720 RAW8 register sequence
from Espressif `esp_cam_sensor` 0.7.1, in
`platforms/tab5/components/esp_cam_sensor/sensors/sc202cs/private_include/sc202cs_settings.h`
at `esp-video-components` revision
`035775e81d911ebb6aee57e55fcb969c97331e54`. The register data is under
Apache-2.0; its SPDX attribution is retained in
`drivers/camera/sc2356_mode.c`, and the full license is available in
[`Apache-2.0.txt`](Apache-2.0.txt). Only the mode table was ported; no
ESP-IDF, FreeRTOS, or `esp_cam_sensor` runtime dependency is used.

## lwIP TCP/IP stack

The MaiaRTOS Wi-Fi stack uses the `src/` tree from Espressif's lwIP fork at
commit `fa4dffdfac52587a26c1f29258376df750cf8474`, under
`third_party/lwip/`. Its BSD-3-Clause license is retained in
[`third_party/lwip/COPYING`](../third_party/lwip/COPYING). The MaiaRTOS port
uses a project-owned `sys_arch`; ESP-IDF and FreeRTOS adapters are not used.

## Mbed TLS

The entropy service uses the CTR_DRBG and AES modules of upstream Mbed TLS
3.6.8 LTS (commit `eea50bd0fe804a43caff1ff97318331a5dad28c0`) from
`third_party/mbedtls/`, under Apache-2.0 (the project is dual-licensed
Apache-2.0 OR GPL-2.0-or-later). Its license is retained in
[`third_party/mbedtls/LICENSE`](../third_party/mbedtls/LICENSE) and the per-file
SPDX headers; see [`third_party/mbedtls/README.md`](../third_party/mbedtls/README.md).

## Helix MP3 decoder

The Tab5 product includes the Helix fixed-point MP3 decoder developed by
RealNetworks, Inc. The decoder sources are built directly from
`platforms/tab5/managed_components/chmorgan__esp-libhelix-mp3/libhelix-mp3/`;
the MaiaRTOS integration does not modify those upstream source files.

Copyright (c) 1995-2002 RealNetworks, Inc. All rights reserved.
Helix DNA Client technology included.

The decoder is licensed under the RealNetworks Public Source License 1.0
(RPSL). The complete license is provided in
[`RealNetworks-RPSL-1.0.txt`](RealNetworks-RPSL-1.0.txt), and the upstream
source remains available in the MaiaRTOS source tree at the path above.
The product shell's `licenses` command displays this notice and the source
location.

Before any external deployment or distribution, include the corresponding
decoder source and license, and satisfy the RPSL source-availability,
modification-notice, and object-code notice requirements for that release.
