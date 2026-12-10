# Native opt-in Tab5 camera MCLK — 2026-12-09

## Scope and guardrails

This unit adds a native, manually invoked LEDC setup for nominal 24 MHz on
GPIO36. It does not configure camera power/reset, write sensor registers,
start CSI/ISP, capture frames, or run during boot. The API requires serialized
task-context calls and no active camera stream. Physical GPIO36-to-sensor
routing remains unverified, and the preserved desktop has now captured frames
with GPIO36 undriven. Do not use either `on` or `off` in the tested-unit native
camera profile: `off` actively drives the pad low. See
[reference capture evidence](../hardware/EVIDENCE.md#tab5-reference-capture-without-gpio36-output-2026-12-10).

## Source provenance

- The official [M5Stack Tab5 documentation](https://docs.m5stack.com/en/core/Tab5),
  PinMap → CAM, labels GPIO36 `CAM_MCLK`. The official
  [Tab5 B08 schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf),
  sheet 2, shows the onboard oscillator route to `CAM_MCLK_1V8` and the
  alternate GPIO36 route through R27/R109 marked `NC`. The PDF metadata date is
  2025-06-09. Neither source proves which components are populated on the
  tested board.
- The [M5Stack `M5Tab5-UserDemo` BSP](https://github.com/m5stack/M5Tab5-UserDemo/tree/fe8aa051beb9385468f7e46b909e764169df3f7a),
  revision `fe8aa051beb9385468f7e46b909e764169df3f7a`,
  `platforms/tab5/components/m5stack_tab5/m5stack_tab5.c` function
  `bsp_cam_osc_init()`, configures 24 MHz LEDC on GPIO36. This is software
  precedent, not board-assembly evidence.
- The official Espressif
  [`m5stack_tab5` BSP v1.3.4](https://github.com/espressif/esp-bsp/tree/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/bsp/m5stack_tab5),
  pinned to commit `850ee485e9b03c32bc2a2bbc433dbfe98c132a6d`, instead defines
  GPIO XCLK and GPIO reset as not connected, enables IO-expander pin 6, waits
  100 ms, and then initializes `esp_video`. This narrows the software
  precedent but does not verify the physical clock route or electrical
  requirements; see
  [hardware evidence](../hardware/EVIDENCE.md#official-espressif-tab5-camera-bsp-configuration-2026-12-10).
- The pinned [ESP-IDF](https://github.com/espressif/esp-idf/tree/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0)
  revision `f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0` was used only as a
  register/algorithm reference. In
  [`ledc_ll.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/hal/esp32p4/include/hal/ledc_ll.h),
  `ledc_ll_set_slow_clk_sel()` maps XTAL/RC_FAST/PLL_DIV to source values
  0/1/2, and the clock-divider API uses the timer's fractional divider.
  [`hp_sys_clkrst_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/hp_sys_clkrst_reg.h)
  names the LEDC source and enable fields in `PERI_CLK_CTRL22`.
  [`ledc_reg.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/register/soc/ledc_reg.h)
  defines `LEDC_CONF` source values and timer/channel register fields.
  [`clk_tree_defs.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/clk_tree_defs.h)
  identifies `SOC_MOD_CLK_PLL_F80M` and its nominal 80 MHz frequency.
  [`gpio_sig_map.h`](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/soc/esp32p4/include/soc/gpio_sig_map.h)
  identifies LEDC channel outputs 0/1 as signals 126/127.
  No ESP-IDF headers, runtime, or implementation bodies were imported.

## Native behavior

`camera mclk on` sets the global LEDC source to PLL_DIV, configures timer 1
with one-bit resolution and divider 427, and routes channel 0 to GPIO36. At a
nominal 80 MHz source this calculates to about 23.98 MHz; no physical
frequency is claimed. Because the LEDC source is global, timer 0's 10-bit
backlight divider is adjusted from 2000 to 4000 to retain a nominal 5 kHz
frequency. The existing backlight is LEDC channel 1 on timer 0.

`camera mclk off` disables channel 0, drives GPIO36 low, clears timer 1, and
restores the native XTAL-based timer 0 divider (2000) and LEDC source. Both
commands are opt-in; the MCLK is not automatically started at boot. Calls
must be serialized with other LEDC operations. The function checks that the
LEDC bus clock is enabled and its reset is deasserted before changing any
registers. This is a bounded register sequence, not a hard-real-time claim.

## Validation and limitations

On macOS arm64:

```sh
cmake --build --preset maia-host --target tab5_camera_clock_test -j4
ctest --preset maia-host -R '^(tab5_camera_clock_test|tab5_camera_test|sc2356_test)$'
printf '#include <maia/soc/esp32p4_board_io.h>\nint main() { return 0; }\n' |
  c++ -std=c++98 -Wall -Wextra -Werror -Iinclude -x c++ -fsyntax-only -
git diff --check
```

Result: the clock fixture built; 3/3 focused tests passed; the public header
compiled as C++98; `git diff --check` passed.

```sh
cmake -S . -B build/maia-p4-camera-mclk-20261209 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/riscv32-esp32p4-elf.cmake \
  -DMAIA_ESPTOOL_EXECUTABLE=/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py
cmake --build build/maia-p4-camera-mclk-20261209 --target maia_m0_image -j4
```

Result: `maia_m0_image` built, including `soc_camera_clock.c`, and passed its
image structural gate. Image SHA-256:
`0e1fc79aa1f2e4d8bf8e6778f246e0cbee16ed998a6252986f0041e16a7715f7`.
The build emitted warnings in unrelated existing functions; none point to the
new MCLK command or camera-clock source.

**NOT RUN on hardware.** No firmware was flashed, no `camera mclk on|off`
command was issued, no waveform was measured, and the backlight behavior
during source switching was not physically observed. Host tests validate
register intent and preservation of the known channel-1 values, not the
electrical clock, pin mux propagation, or board route. UQ-027 remains open.

Changed code is confined to the ESP32-P4 SoC layer, public board API, shell
command, CMake integration, and the host fixture. No FreeRTOS, Arduino, or
ESP-IDF runtime dependency was introduced.
