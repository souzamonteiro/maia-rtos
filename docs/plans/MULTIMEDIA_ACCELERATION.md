# Portable multimedia acceleration

**Proposal for work after 1.0.0-alpha · 2026-12-20**

The first target is Camera Studio on the M5Stack Tab5. The owner observed
roughly one frame per second. The [earlier diagnostic](STATUS.md) recorded
30 frames in 32.9 seconds, including about 0.30 seconds per frame for encoding
and storage. Measure the desktop path separately. The current driver starts
and stops the stream for each frame, so a faster JPEG encoder alone cannot
resolve preview latency.

## Portable contract

Applications request a stream format, a preview surface, a still or a recording.
The service negotiates pixel format, dimensions, stride, orientation, frame
rate, buffer alignment and memory accessibility with each backend. Report
the actual configuration and available codecs. Keep SoC registers and DMA
descriptors behind the driver interface. Use the current software JPEG,
MJPEG and pixel paths where acceleration is unavailable. Return an explicit
unsupported result for a requested codec that has no implementation.
Keep this contract usable from C, C++ and future MaiaScript bindings.

## Tab5 data path

1. Keep CSI and the ISP running across frames. Transfer into dedicated DMA
   buffers in PSRAM. Reuse the existing ownership and stop tests in
   [F8](CHECKLIST_P4_NO_FREERTOS.md#f8--camera-and-video).
2. Publish a frame only after completion and required cache synchronization.
   Track producer ownership, outstanding readers and a generation number.
   Never overwrite a frame still being displayed or encoded. Drop a new
   frame when no destination is free. Count and report drops.
3. For fullscreen, share a completed buffer with display scanout only when
   layout, orientation, alignment and timing match. Switch at a safe display
   boundary. For a window, test PPA rotation and scaling into the inactive
   framebuffer, using DMA2D for region copies where needed. Preserve the
   surrounding desktop. Direct CSI-to-DSI streaming without RAM is unverified.
4. Let an independent consumer encode stills or MJPEG and send bounded output
   to SD or USB. Test JPEG decode for playback. Evaluate H.264 encoding later,
   including its input layout, container and independent playback support.
5. On stop, prevent new submissions, verify the hardware is idle, drain
   consumers and release leases. Quarantine buffers on uncertain DMA state.
   Resolve UQ-016 and UQ-031 before relying on continuous reuse.

## Measurements and gates

A 1280 × 720 RGB565 frame uses 1,843,200 bytes. Three capture buffers and
two display buffers require 9,216,000 bytes before wallpaper and codec
storage, exceeding the current 8 MiB CPU window. Start with a measured
memory map and investigate smaller frames or safe buffer sharing. At 30 fps
capture alone writes 55.3 MB/s. Measure concurrent scanout, CPU, cache,
storage and encoder traffic before choosing a buffer count.

Benchmark continuous capture first, then preview, then concurrent recording.
Track frame intervals, latency, frame integrity, drops, CPU load, memory
peak, stop time, repeated open/close and recovery after storage failures.
Evaluate 15 fps and then 30 fps for preview. Record achieved rates separately
for each mode. Keep software fallback tests in host CI.

Use the [P4 datasheet, sections 4.2.1.1–4.2.1.7](https://documentation.espressif.com/esp32-p4_datasheet_en.pdf#page=62)
and [DSI framebuffer reference](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/lcd/dsi_lcd.html)
for the hardware study. Implement drivers on native MaiaRTOS primitives.
