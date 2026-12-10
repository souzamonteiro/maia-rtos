# Native SC2356 RAW8 1280x720 mode table — 2026-12-09

## Scope and guardrails

This unit ports only Espressif's SC202CS/SC2356 1280x720 RAW8 mode register
data into the native MaiaRTOS I2C service. The write path is manual and
opt-in; it is not called during boot. It does not configure or measure MCLK,
change board reset or power, start sensor streaming, configure CSI/ISP, or
capture frames.

The source sequence begins with software reset (`0x0103=0x01`) and places the
sensor in standby (`0x0100=0x00`). A caller must first satisfy the documented
sensor power, identity, reset, and 24 MHz input-clock preconditions. The
[reference capture](../hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10)
supports testing the native table on this unit in a bounded warm standby
diagnostic without driving GPIO36 or pulsing E1.P6. The unqualified manual
command is not the acceptance test. UQ-027 remains open for cold-start and
electrical margins. A failed I2C transfer stops the sequence immediately;
previous writes are not rolled back.

## Source provenance

The 130 register/value pairs are from Espressif `esp_cam_sensor` 0.7.1,
`init_reglist_MIPI_1lane_raw8_1280x720_30fps[]`, in
[`sc202cs_settings.h`](https://github.com/espressif/esp-video-components/blob/035775e81d911ebb6aee57e55fcb969c97331e54/esp_cam_sensor/sensors/sc202cs/private_include/sc202cs_settings.h#L144-L212)
at `esp-video-components` revision
`035775e81d911ebb6aee57e55fcb969c97331e54`. The source is Apache-2.0; the
SPDX attribution is retained in `drivers/camera/sc2356_mode.c`, the full
license is in `LICENSES/Apache-2.0.txt`, and the provenance is recorded in
`LICENSES/THIRD_PARTY_NOTICES.md`.

The source profile comment declares 24 MHz input, 576 Mbps, one MIPI lane,
RAW8, 1280x720, and 30 fps. These are profile settings, not measured hardware
behavior. The native port uses the MaiaRTOS `maia_i2c_bus_write16()` service;
no ESP-IDF, FreeRTOS, Arduino, or `esp_cam_sensor` runtime dependency was
added.

## Native behavior

`maia_sc2356_apply_raw8_1280x720_30fps()` writes the sequence in source order
to SCCB address `0x36`. `writes_completed` is cleared before the first
transaction and counts only writes reported successful by the I2C service.
The function returns the first I2C error and does not retry or roll back.
The Tab5 wrapper uses the already-bound shared System I2C bus. The manual
shell command is `camera mode raw8-720p`; it reports the number of completed
writes or the I2C error and possible partial state.

The table was parsed and compared against the pinned source snapshot:

- Entries: 130; exact ordered register/value match.
- FNV-1a 64-bit over serialized `reg_hi, reg_lo, value` bytes:
  `2e28d3cea2a39687`.
- SHA-256 over the same serialized bytes:
  `5ba5d0cc617ed067f19c5b36f5d0cf721a524ec11e7cf1fa079c108a2f978b3e`.

## Validation and limitations

On macOS arm64:

```sh
cmake --preset maia-host
cmake --build --preset maia-host --target sc2356_mode_test tab5_camera_test sc2356_test -j4
ctest --preset maia-host --output-on-failure -R '^(sc2356_mode_test|tab5_camera_test|sc2356_test)$'
```

Result: all three focused tests passed. `sc2356_mode_test` checks invalid
arguments, the 130-write fingerprint and endpoints, absence of a stream-start
write, and early return/count after an injected failure on transaction 50.

The public sensor and board headers compiled as C++98 with
`-Wall -Wextra -Werror`; `git diff --check` passed.

```sh
cmake -S . -B build/maia-p4-sc2356-20261209 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build build/maia-p4-sc2356-20261209 --target maia_m0_image -j4
```

Result: `maia_m0_image` built; the image structural gate passed with six
segments and entry `0x40000020`. Image size: 1,258,816 bytes; SHA-256:
`3242f1ceab02b4aee01f12a325dc8b2c3230f650d9c77e9d6c09f1da8a7ea918`.
The build emitted warnings in unrelated existing functions; none identified
the new mode-table source or command.

**HOST-TESTED; NOT RUN on hardware.** No firmware was flashed, and
`camera mode raw8-720p` was not executed. No sensor register write, MCLK
measurement, CSI/ISP initialization, frame capture, or image-quality check
occurred. This unit proves source-table equivalence and native build/test
behavior only; it does not claim a working camera.
