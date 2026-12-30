# Portable multimedia acceleration

**Camera Studio targets for 1.0.0 · 2026-12-27**

The owner selected **15 sustained fps at 640 × 360** for MJPEG recording
to SD on the M5Stack Tab5. Higher recording rates are optional after 1.0.0
and must not delay the release. This is a performance target, not a cap.
Keep the actual measured frame period in the AVI.

| Mode | Target | Measurement |
| --- | --- | --- |
| Live preview | Preserve approximately 29 fps | Count completed LCD views over elapsed preview time, including startup and shutdown. |
| Recording | Sustain 15 saved fps at 640 × 360 | Divide saved frames by elapsed recording time. Check the measured AVI period separately, about 66667 µs or less. |
| Playback | Follow the recorded cadence | Play the same file without an fps override. Check frame count, source period and elapsed time against the last scheduled display. |

Keep the current image quality, color correction and orientation. Preserve
bounded memory, Stop responsiveness and recovery from slow or failed
storage. Verify these on the desktop with repeated starts, physical Stop,
long clips and segment rollover. A short clip average alone cannot establish
sustained performance. Report elapsed time and dropped frames alongside fps.
Keep acceleration in the SoC backend and maintain the software paths.

Use the [counter-only rate check](../../tests/hardware/camera/README.md#studio-rate-check)
on matched inputs with the same card and encoder settings. Two
[58 s Tab5 tests](../hardware/EVIDENCE.md#studio-discard-recovery)
saved 10.14 and 9.96 fps. The second recovered from four incomplete CSI
transfers. At 15 fps the average budget is 66.7 ms per saved frame.
Packing took 42–43 ms, JPEG about 14 ms and SD writes 37–38 ms. Display
already overlaps storage. [Preparing the next frame during writes](../hardware/EVIDENCE.md#studio-live-preparation-during-writes)
advanced 48 of 360 rows on average over 58 seconds. The measured 99.8 ms
per saved frame leaves a 33.1 ms gap. Compare identical inputs and storage
loads before selecting the next optimization.

## Native P4 video path

**2026-12-26.** [Recording display and SD writes](../hardware/EVIDENCE.md#camera-studio-recording-and-sd-write-overlap)
began overlapping for hardware-encoded Studio clips. This baseline
still restarted the sensor per frame. The 2026-12-27 Studio build keeps
CSI running, shares packing between cores and releases the reader after
presentation when the JPEG fits in separate storage.

**2026-12-26.** [Tab5 hardware MJPEG recording](../hardware/EVIDENCE.md#tab5-hardware-mjpeg-recording)
uses the first-frame preview correction and the serialized encoder.
The PPA displays the balanced frame after storage in Camera Studio.
Measure the sensor path separately before tuning capture cadence.

**2026-12-26.** [Tab5 hardware MJPEG playback](../hardware/EVIDENCE.md#tab5-hardware-mjpeg-playback)
uses serial JPEG and PPA transactions on the camera worker. Only the
SD read for the next frame can overlap PPA presentation on this path.
Use `camera status` after playback to compare `hwjpeg` and `ppa` with
the frame count.

**2026-12-23.** The first [guarded JPEG decode](../hardware/EVIDENCE.md#tab5-native-jpeg-decode-probe)
test passed. JPEG and PPA use channel pair zero in sequence. The camera
worker owns the shared descriptors and clock transition.

**2026-12-23.** [Tab5 PPA preview presentation](../hardware/EVIDENCE.md#tab5-ppa-preview-presentation)
uses the same display worker after color correction during packing.
The synthetic comparison isolates processing costs. Capture still
starts and stops per frame. Continuous acquisition remains open.

**2026-12-23.** [Tab5 PPA playback rotation](../hardware/EVIDENCE.md#tab5-ppa-playback-rotation)
now uses DMA2D for two-slot SMP presentation. Only the decoded slot
being presented and the leased LCD rows participate. A future hardware
JPEG backend must serialize access with this path before enabling DMA2D.

**2026-12-22.** [Measured on Tab5](../hardware/EVIDENCE.md#camera-studio-video-timing-and-p4-playback).
The normal build now overlaps software decoding and display across the
two CPU cores. Two RGB565 slots each reserve 640 × 368 × 2 = 471040
bytes. The visible height stays 360. The remaining 901120 bytes of
camera staging hold a compressed frame read in blocks of up to 16 KiB.
A larger frame drains the display worker and switches to one slot for
the rest of the clip. The existing compressed frame limit is 1 MiB.
This baseline predates the PPA presentation lease.

**Hardware codec design.** Espressif's [P4 JPEG guide, v5.4.2](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/peripherals/jpeg.html)
describes baseline JPEG, RGB565 and a shared encode/decode engine.
Serialize codec ownership. Keep the software backend for unsupported
images and devices. At ESP-IDF revision f5c3654, study
[encoder input and descriptor setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_encode.c#L159-L242),
[decoder header processing](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_parse_marker.c#L95-L139),
[DMA2D decoder setup](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_decode.c#L359-L476)
and [block parameters](https://github.com/espressif/esp-idf/blob/f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0/components/esp_driver_jpeg/jpeg_param.c#L42-L61).
These Apache-2.0 sources are references only. No IDF queue, allocator,
clock manager or cache runtime is linked.

1. Establish exclusive JPEG and DMA2D clock/reset ownership and verified
   stop with the LCD and SD active. DMA2D is separate from CSI DW-GDMA.
2. Start with one generated 640×360 baseline 4:2:0 JPEG. Validate marker
   bounds and tables, then submit the scan and a guarded RGB565 output
   via a native DMA2D channel pair. For 16×16 MCUs expect 23 rows of
   blocks. Verify 368 lines of storage, crop the last eight, and compare
   color order and edge pixels against software. Reject faults before
   returning memory to the CPU. No automatic retry on a live DMA range.
3. For recording, validate a guarded RGB565 input, white balance and
   encoder handling of the final partial MCU row. Bound output including
   header and EOI. Reuse the AVI writer and measured frame period.
4. Evaluate [PPA scaling and rotation](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/peripherals/ppa.html)
   independently. Measure end-to-end throughput, including SD and waits,
   before enabling hardware in Camera Studio. UQ-031 and UQ-032 still
   constrain continuous recording.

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
Use the mode-specific targets above. Keep software fallback tests in host CI.

Use the [P4 datasheet, sections 4.2.1.1–4.2.1.7](https://documentation.espressif.com/esp32-p4_datasheet_en.pdf#page=62)
and [DSI framebuffer reference](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/lcd/dsi_lcd.html)
for the hardware study. Implement drivers on native MaiaRTOS primitives.
