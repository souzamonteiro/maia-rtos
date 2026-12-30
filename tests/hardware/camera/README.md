# Maia Camera Validation Suite

Status: **HARDWARE-TESTED for one native green-ramp capture and SD export**.
The copied raw frame matched the on-device CRC-32. The reference firmware
cannot yet export raw frames. See "MaiaRTOS SD export" and the
[green-ramp result](../../../docs/hardware/EVIDENCE.md#green-ramp-pixel-packing-check--2026-12-17).

Methodology for comparing the MaiaRTOS native camera path (B) with the working
reference desktop firmware (A, golden reference) under identical stimuli. It
also supplies scene-dependent evidence for UQ-031
([OPEN_QUESTIONS.md](../../../docs/hardware/OPEN_QUESTIONS.md)). The reference
is an experimental baseline, not pixel-exact truth: the ISP/AE/AWB state of
the two firmwares may differ.

## Files

| File | Purpose |
|---|---|
| `stimulus.html` | Local full-screen stimuli (no server or dependencies): red, green, blue, white, black, colour bars, gray ramp, checkerboard, numbered orientation corners, edge band and a black-to-full-green ramp (`G`). |
| `camframe.py` | Raw RGB565 loader and metrics: MAE, RMSE, PSNR, SSIM (8×8 luminance windows), histogram distance, per-row/per-column error, tail error, diff map (PGM). |
| `compare_frames.py` | A×A and B×B controls and A×B comparison, as a JSON report. |
| `analyze_dma_tail.py` | Checks whether the last N pixels follow the last-row neighbours across stimulus changes. |

Host regression: `tests/host/camera_validation_suite_test.py` (CTest
`camera_validation_suite_test`; requires NumPy, otherwise SKIP).

## Studio rate check

Use the Python standard library to analyze existing counters offline.
Save one `camera status` response immediately after recording and another
after complete playback of that file without a rate override. Optionally
include the IRQ line from a standalone timed preview. Keep one session per
file. Include the `Record`, `CSI` and `Play` lines with no timestamps or
prompt prefixes. No media files or USB connection are needed for analysis.

```sh
python3 -B tests/hardware/camera/studio_rates.py studio.log
```

Exit code 0 means both measured rates meet the optional 15 fps benchmark.
Code 1 means the clip missed this [deferred performance goal](../../../docs/plans/MULTIMEDIA_ACCELERATION.md)
and is expected for the accepted 1.0.0 baseline. Code 2 indicates invalid or
inconsistent counters. Preview is reported separately. Playback schedules
frame zero immediately, so the last deadline is `(n - 1) * src_us`.
The elapsed time beyond that deadline includes the final display drain
and file close. Inspect that difference and check for visible stalls.

On builds with CSI discard recovery, `short` counts isolated incomplete
transfers within `dropped`. The tool reports these as `incomplete_frames`.
A successful session must start and end with complete transfers and
cannot contain adjacent short transfers. Older logs omit this counter.

The optional `ahead` counter totals RGB565 rows prepared while the
previous JPEG write was pending. The first frame has no predecessor.
The tool reports `rows_prepared_per_transition` over the remaining
frames. A value of 360 means all rows were ready at every transition.
Compare saved fps with the same scene and SD card. A high row count
alone can also indicate slow storage.

The tool cannot establish image quality, file identity, resolution,
individual frame timing, memory stability or Stop latency from counters.
Validate those separately and repeat over long sessions. Host coverage
runs as `camera_studio_rates_test` without NumPy.

## Frame format

Raw camera buffer as written by DMA, **before** LCD rotation: 1280×720,
row-major, RGB565, little-endian (`--byteorder big` is available if the
reference buffer is proven to differ), exactly 1,843,200 bytes. The last
4 pixels are the final 8 DMA bytes (UQ-031). Any other file size is rejected.

## Layout check

From the repository root, run the following against the existing native exports.

```sh
python3 -B tests/hardware/camera/check_layout.py ../maia-rtos-recovery/MCVS/frame_{002,003,004,020}.rgb565
```

The tool requires exactly 1280 × 720 words and matching CRC sidecars.
Compare normalized RGB means for little-endian and byte-swapped RGB565
against known stimuli. The tool scores pixel lags 1272 through 1288 by
mean absolute channel difference on a common interval. A tie gives null.
The edge index is zero-based and reports the column before the largest
mean jump. Both metrics depend on scene content. They do not certify
packing, sensor orientation or buffer ownership.

## Procedure

1. Fix the Tab5 on a tripod facing the monitor; the monitor fills the field
   of view. Monitor brightness fixed, auto-brightness/night shift off, room
   lighting constant, no reflections.
2. Open `stimulus.html` in the Mac browser, press `F` (full screen) and `H`
   (hide HUD). Press `G` for the horizontal black-to-full-green ramp. Use
   `orientation corners` and `checkerboard` once to record geometry/orientation
   in the raw buffer.
3. Wait for exposure to settle after each stimulus change. Record exposure,
   gain and white balance; lock them when both firmwares allow it.
4. For each stimulus, capture several raw frames with firmware A, then
   reflash B without moving anything and repeat.
5. Tail test (UQ-031): full-screen `red → blue → red` (optionally green and
   white). Full-screen changes are preferred to the edge band because they do
   not depend on knowing which scene edge maps to the raw buffer end. Use the
   edge band only after the corner pattern has established that mapping.

```sh
python3 tests/hardware/camera/analyze_dma_tail.py \
  red=B/red_0.rgb565 blue=B/blue_0.rgb565 red=B/red_1.rgb565 --fill F81F
python3 tests/hardware/camera/compare_frames.py \
  --a A/red_*.rgb565 --b B/red_*.rgb565 --diff-dir out/red --out out/red.json
```

`analyze_dma_tail.py` exits 0 only for `TAIL_TRACKS_SCENE`; 1 for
`TAIL_NOT_TRACKING`/`INCONCLUSIVE`; 2 for invalid input. A transition counts
only when the neighbours change by at least `--min-change` (0..255 scale), and
the tail tracks when its colour change has cosine ≥ 0.8 with the neighbours'
change and 0.5–2× its magnitude. A tail equal to the `--fill` value fails.

## Interpretation limits

- A×B is meaningful only relative to A×A and B×B (`control_mae_bound`).
  `axb_mae_exceeds_controls=true` flags a difference; false does not prove
  correctness.
- RGB565 values such as `0xF800`, `0x07E0` and `0x001F` are ideal encodings,
  not expected sensor output for a red/green/blue monitor.
- A tracking tail is evidence that the final block carries scene data. It
  does not by itself explain the DMA counter, prove completion semantics or
  qualify channel reuse; the fail-closed acceptance gate is unchanged.
- Monitor PWM/refresh and rolling shutter can create bands; use several
  frames per stimulus.

## MaiaRTOS SD export

Configure `build-p4-reset-probe` with `-DMAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME=ON
-DMAIA_DIAGNOSTIC_CAMERA_SD_FRAME=ON` (requires the high-SRAM product layout;
configure fails otherwise). After the frame CRC and before any visual rotation,
the probe writes the unaccepted 1280x720 RGB565 little-endian frame (DMA byte
order, unrotated, 1,843,200 bytes) to the first free `/sd/MCVS/frame_NNN.rgb565`
(`CREATE_NEW`, 000-999), then reopens and compares every byte with memory.
Serial reports `camera.sd_frame: path=...`, `sd_frame_written`,
`sd_frame_verified` and `MAIA_CAMERA_SD_FRAME_SAVED` or `..._FAILED`. Export
never changes frame acceptance. File order equals capture order; record which
stimulus was shown for each boot.

Each saved frame also gets `frame_NNN.crc` (8 lowercase hex digits + newline,
CRC-32 of the whole file). On every boot, before saving, the probe re-reads all
existing frames and prints `camera.sd_check: frame_NNN size=... crc=...
expected=... OK|MISMATCH|NO_SIDECAR|READ_FAILED`, so external modification is
detected on the device. It also prints `camera.sd_frame_crc` and
`camera.tail_pixels:` (the last 68 pixels as RGB565 hex: 64 last-row neighbours
then the 4 pixels in the final 8 DMA bytes), allowing tail analysis from the
serial log alone. Hardware result: see
[EVIDENCE](../../../docs/hardware/EVIDENCE.md#on-device-sd-frame-verification-and-scene-tracking-tail--2026-12-17).

## Not implemented

- Full-frame A×A/B×B/A×B statistics on exported frames (tail tracking was done
  from serial logs only).
- Raw-frame export from the reference firmware; the method must be found and
  documented without altering its capture configuration.
- Versioned reference/MaiaRTOS capture directories.
