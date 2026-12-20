# M5Stack Tab5 Platform Support for MaiaRTOS

## Experimental migration profile (2026-11-10)

`MAIA_TAB5_SINGLECORE_DRIVERS` disables the legacy runtime's SMP in a separate
build. **It still uses FreeRTOS and is not approved as the default firmware:** the
apps/jobs passed, but on-device compilation hit a mutex failure that was
also reproduced on the original image. The device was restored to the
preserved image. See [results, limits and commands](../../docs/audits/tab5-singlecore-stage-1-2026-11-10.md).
The default profile is still selected without this option.

Update: the minimal compiler failure case was fixed by removing per-node mutexes
from the temporary CST. Compilation/execution of that case and app regressions
passed on the experimental profile; the remaining limits are still open.
See [the fix and the tests](../../docs/audits/maiascript-cst-ownership-2026-11-10.md).

This folder contains support for the **M5Stack Tab5** device (`ESP32-P4NRW32` dual-core RISC-V @ 360 MHz, 32 MB PSRAM @ 200 MHz, ST7121 MIPI-DSI 1280x720, ST7123 Touch, STM32 I2C 0x6D Keyboard, ES8388 Audio, MIPI CSI Camera and SD/USB VFS).

## Attribution and Licensing

- **Original Vendor Code**: [M5Stack Tab5 User Demo](https://github.com/m5stack/M5Tab5-UserDemo)
- **Third-Party License**: MIT License from M5Stack Technology Co., Ltd. (see [LICENSE-M5STACK.txt](file:///Volumes/External_SSD/Documentos/Projects/maia-rtos/platforms/tab5/LICENSE-M5STACK.txt)).
- **Imported Components**:
  - `components/`: Low-level Tab5 peripheral drivers (MIPI DSI ST7121, touch ST7123, SCCB/IPA/Video camera, audio and sensors).
  - `dependencies/`: Supporting graphics frameworks (LVGL v8.4.0, mooncake, smooth_ui_toolkit).
  - `vendor_app/`: M5Stack vendor reference applications and panels (used as demonstrators and HAL base).
  - `audio/`: Default sound effects embedded in the firmware.
- **MaiaRTOS Layer**:
  - `main/app_main.cpp`: Operating system supervisor, hardware initialization, 1280x720 graphical terminal in landscape mode (Rotation 3), native MaiaScript execution engine, ELF loader subsystem and peripheral bridge.

## How to Build

Make sure to load the ESP-IDF v5.4+ environment:

```bash
cd platforms/tab5
. $HOME/esp-idf/export.sh
idf.py build
```

## How to Flash

```bash
idf.py -p /dev/cu.usbmodem1301 flash
```
or using esptool directly:
```bash
python -m esptool --chip esp32p4 -p /dev/cu.usbmodem1301 -b 460800 write_flash 0x10000 build/m5stack_tab5.bin
```
