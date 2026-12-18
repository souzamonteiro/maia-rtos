#!/usr/bin/env python3
"""Decodes the native JPEG encoder fixtures with independent decoders."""
import math
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    print("SKIP: Pillow not available")
    sys.exit(77)


def load_rgb565(path, width, height):
    data = path.read_bytes()
    assert len(data) == width * height * 2, (path, len(data))
    pixels = []
    for i in range(0, len(data), 2):
        v = data[i] | (data[i + 1] << 8)
        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
        pixels.append(((r << 3) | (r >> 2), (g << 2) | (g >> 4),
                       (b << 3) | (b >> 2)))
    return pixels


def psnr(a, b):
    mse = sum((x - y) ** 2 for x, y in zip(a, b)) / len(a)
    return float("inf") if mse == 0 else 10 * math.log10(255 * 255 / mse)


def luma(rgb):
    return [0.299 * r + 0.587 * g + 0.114 * b for r, g, b in rgb]


def main():
    tool = sys.argv[1]
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        subprocess.run([tool, tmp], check=True)
        cases = {
            "bars_q85": (1280, 720, 30.0, "rgb"),
            "half_q85": (640, 360, 30.0, "rgb"),
            "red_q85": (64, 48, 40.0, "rgb"),
            "green_q85": (64, 48, 40.0, "rgb"),
            "blue_q85": (64, 48, 40.0, "rgb"),
            "awb_q85": (64, 48, 38.0, "rgb"),
            "noise_q100": (37, 23, 38.0, "luma"),
            "noise_q10": (37, 23, 0.0, "luma"),
        }
        djpeg = shutil.which("djpeg")
        for name, (width, height, minimum, metric) in cases.items():
            jpg = out / f"{name}.jpg"
            if djpeg:
                result = subprocess.run([djpeg, "-outfile", "/dev/null", jpg],
                                        capture_output=True, text=True)
                assert result.returncode == 0 and not result.stderr, (
                    name, result.stderr)
            with Image.open(jpg) as image:
                assert image.format == "JPEG" and image.size == (width, height)
                decoded = list(image.convert("RGB").getdata())
            source = load_rgb565(out / f"{name}.rgb565", width, height)
            if metric == "rgb":
                flat_s = [c for p in source for c in p]
                flat_d = [c for p in decoded for c in p]
                score = psnr(flat_s, flat_d)
            else:
                score = psnr(luma(source), luma(decoded))
            print(f"{name}: {metric} PSNR {score:.2f} dB (min {minimum})")
            assert score >= minimum, name
        check_clip(out / "clip.avi")
        return 0


def check_clip(path):
    """Walks the RIFF tree and decodes every frame; ffprobe/ffmpeg when
    installed must agree on codec, size and frame count."""
    data = path.read_bytes()
    assert data[:4] == b"RIFF" and data[8:12] == b"AVI "
    assert int.from_bytes(data[4:8], "little") == len(data) - 8
    frames = []
    movi_start = None
    pos = 12
    while pos < len(data):
        tag, size = data[pos:pos + 4], int.from_bytes(data[pos + 4:pos + 8],
                                                      "little")
        if tag == b"LIST" and data[pos + 8:pos + 12] == b"movi":
            movi_start = pos + 8
            sub = pos + 12
            while sub < pos + 8 + size:
                ctag = data[sub:sub + 4]
                csize = int.from_bytes(data[sub + 4:sub + 8], "little")
                assert ctag == b"00dc", ctag
                frames.append((sub - movi_start, data[sub + 8:sub + 8 + csize]))
                sub += 8 + csize + (csize & 1)
            assert sub == pos + 8 + size
        elif tag == b"idx1":
            entries = [data[pos + 8 + i:pos + 24 + i]
                       for i in range(0, size, 16)]
            assert len(entries) == len(frames)
            for entry, (offset, jpeg) in zip(entries, frames):
                assert entry[:4] == b"00dc"
                assert int.from_bytes(entry[8:12], "little") == offset
                assert int.from_bytes(entry[12:16], "little") == len(jpeg)
        pos += 8 + size + (size & 1)
    assert pos == len(data) and movi_start is not None and len(frames) == 6
    import io
    for _, jpeg in frames:
        with Image.open(io.BytesIO(jpeg)) as image:
            assert image.size == (640, 360)
            image.load()
    ffprobe = shutil.which("ffprobe")
    if ffprobe:
        result = subprocess.run(
            [ffprobe, "-v", "error", "-count_frames", "-select_streams", "v:0",
             "-show_entries",
             "stream=codec_name,width,height,nb_read_frames,r_frame_rate",
             "-of", "csv=p=0", str(path)],
            capture_output=True, text=True, check=True)
        assert result.stdout.strip() == "mjpeg,640,360,5/1,6", result.stdout
        assert not result.stderr, result.stderr
    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg:
        result = subprocess.run(
            [ffmpeg, "-v", "error", "-i", str(path), "-f", "null", "-"],
            capture_output=True, text=True)
        assert result.returncode == 0 and not result.stderr, result.stderr
    print(f"clip.avi: {len(frames)} frames, RIFF/idx1 consistent")


if __name__ == "__main__":
    sys.exit(main())
